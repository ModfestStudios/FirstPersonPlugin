// Copyright (c) Modfest Studios
#include "Characters/FirstPersonCharacter.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "Animations/RagdollWindow.h"
#include "Components/VitalsComponent.h"
#include "Components/FirstPersonViewComponent.h"
#include "Components/InteractiveManagerComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "AIController.h"
#include "BrainComponent.h"

namespace CharacterBodyReaction
{
const UThirdPersonAnimInstance* Settings(USkeletalMeshComponent* CharacterMesh)
{
    const UThirdPersonAnimInstance* Config = CharacterMesh && CharacterMesh->GetAnimClass() ? Cast<UThirdPersonAnimInstance>(CharacterMesh->GetAnimClass()->GetDefaultObject()) : nullptr;
    return Config ? Config : GetDefault<UThirdPersonAnimInstance>();
}
FVector AngularVelocity(const FQuat& Previous, const FQuat& Current, float DeltaSeconds)
{
    FQuat Delta = Current * Previous.Inverse();
    FVector Axis;
    float Angle;
    Delta.EnforceShortestArcWith(FQuat::Identity);
    Delta.ToAxisAndAngle(Axis, Angle);
    return Axis * Angle / FMath::Max(DeltaSeconds, KINDA_SMALL_NUMBER);
}
}

//=============================
//=====COLLAPSE / RECOVERY=====
//=============================
ECharacterBodyPhase AFirstPersonCharacter::GetBodyReactionPhase() const
{
    return BodyReaction.Phase;
}

bool AFirstPersonCharacter::BeginRecovery(float RestoredHealth)
{
    FTransform Placement;
    bool bFaceUp = false;
    const UThirdPersonAnimInstance* Config = CharacterBodyReaction::Settings(GetMesh());
    TArray<FReactionAnimation> Candidates;
    double Total = 0;
    double Choice;
    const USkeleton* Skeleton = GetMesh() && GetMesh()->GetSkeletalMeshAsset() ? GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;

    if (!HasAuthority() || !VitalsComponent || !VitalsComponent->IsIncapacitated() || BodyReaction.Phase != ECharacterBodyPhase::Settled || !FMath::IsFinite(RestoredHealth) || RestoredHealth <= 0 || !FindRecoveryPlacement(Placement, bFaceUp))
        return false;
    CapturePhysicsBodies();
    BodyReaction.RecoveryMontage = nullptr;
    BodyReaction.RecoveryPlayRate = 1;
    BodyReaction.DownedSequence = bFaceUp ? Config->Recovery.FaceUpDownedAnimation : Config->Recovery.FaceDownDownedAnimation;
    if (BodyReaction.DownedSequence && (BodyReaction.DownedSequence->GetSkeleton() != Skeleton || BodyReaction.DownedSequence->HasRootMotion()))
        BodyReaction.DownedSequence = nullptr;
    for (const FReactionAnimation& Entry : bFaceUp ? Config->Recovery.FaceUpGetUpAnimations : Config->Recovery.FaceDownGetUpAnimations)
    {
        if (UThirdPersonAnimInstance::IsUsableReactionAnimation(Entry, Skeleton, true))
        {
            Candidates.Add(Entry);
            Total += Entry.SelectionWeight;
        }
    }
    Choice = FMath::FRand() * Total;
    for (int32 Index = 0; Index < Candidates.Num(); ++Index)
    {
        Choice -= Candidates[Index].SelectionWeight;
        if (Choice <= 0 || Index == Candidates.Num() - 1)
        {
            BodyReaction.RecoveryMontage = Candidates[Index].Montage;
            BodyReaction.RecoveryPlayRate = Candidates[Index].PlayRate;
            break;
        }
    }
    BodyReaction.CapsuleTransform = Placement;
    BodyReaction.RestoredHealth = FMath::Clamp(RestoredHealth, 0.01f, VitalsComponent->GetMaxHealth());
    BodyReaction.SnapshotBlendTime = FMath::Max(0.05f, Config->Recovery.PoseSnapshotBlendTime);
    BodyReaction.RecoveryDuration = BodyReaction.RecoveryMontage ? BodyReaction.RecoveryMontage->GetPlayLength() / (BodyReaction.RecoveryPlayRate * BodyReaction.RecoveryMontage->RateScale) : BodyReaction.SnapshotBlendTime;
    BodyReaction.RecoveryDuration = FMath::Max(BodyReaction.RecoveryDuration, BodyReaction.SnapshotBlendTime);
    BodyReaction.Phase = Config->Recovery.bReviveToDowned && BodyReaction.DownedSequence ? ECharacterBodyPhase::Downed : ECharacterBodyPhase::Recovering;
    BodyReaction.PhaseStartTime = GetReactionServerTime();
    ++BodyReaction.Generation;
    OnRep_BodyReaction();
    ForceNetUpdate();
    return true;
}

bool AFirstPersonCharacter::RequestGetUp()
{
    FTransform Placement;
    bool bFaceUp;

    if (!HasAuthority())
    {
        if (IsLocallyControlled() && BodyReaction.Phase == ECharacterBodyPhase::Downed)
            ServerRequestGetUp();
        return false;
    }
    if (!VitalsComponent || !VitalsComponent->IsIncapacitated() || BodyReaction.Phase != ECharacterBodyPhase::Downed || !FindRecoveryPlacement(Placement, bFaceUp))
        return false;
    // Recheck clearance; use the already aligned capsule to avoid moving the downed pose twice.
    BodyReaction.CapsuleTransform = GetActorTransform();
    BodyReaction.Phase = ECharacterBodyPhase::Recovering;
    BodyReaction.PhaseStartTime = GetReactionServerTime();
    ++BodyReaction.Generation;
    OnRep_BodyReaction();
    ForceNetUpdate();
    return true;
}

void AFirstPersonCharacter::ServerRequestGetUp_Implementation()
{
    RequestGetUp();
}

bool AFirstPersonCharacter::FindRagdollWindow(const UAnimMontage* Montage, float& Start, float& End)
{
    float MarkerStart = -1;
    float MarkerEnd = -1;

    Start = End = 0;
    if (!Montage)
        return false;
    for (const FAnimNotifyEvent& Event : Montage->Notifies)
    {
        if (Cast<UAnimNotifyState_RagdollWindow>(Event.NotifyStateClass))
        {
            Start = Event.GetTriggerTime();
            End = Start + Event.GetDuration();
            if (FMath::IsFinite(Start) && FMath::IsFinite(End) && Start >= 0 && End >= Start && End <= Montage->GetPlayLength())
                return true;
        }
        if (Cast<UAnimNotify_RagdollStart>(Event.Notify) || Event.NotifyName == TEXT("RagdollStart"))
            MarkerStart = Event.GetTriggerTime();
        if (Cast<UAnimNotify_RagdollEnd>(Event.Notify) || Event.NotifyName == TEXT("RagdollEnd"))
            MarkerEnd = Event.GetTriggerTime();
    }
    if (FMath::IsFinite(MarkerStart) && FMath::IsFinite(MarkerEnd) && MarkerStart >= 0 && MarkerEnd >= MarkerStart && MarkerEnd <= Montage->GetPlayLength())
    {
        Start = MarkerStart;
        End = MarkerEnd;
        return true;
    }
    Start = End = Montage->GetPlayLength();
    return false;
}

void AFirstPersonCharacter::StartBodyReaction(const FSelectedCharacterReaction& Selection)
{
    float Start = 0;
    float End = 0;
    const ECharacterBodyPhase PreviousPhase = BodyReaction.Phase;
    const double PreviousStart = BodyReaction.PhaseStartTime;
    const float PreviousDelay = BodyReaction.RagdollDelay;
    const FSelectedCharacterReaction PreviousSelection = BodyReaction.Selection;

    if (!HasAuthority())
        return;
    LockBodyActions();
    BodyReaction.Selection = Selection;
    BodyReaction.LifeStateRevision = Selection.LifeStateRevision;
    BodyReaction.InitialVelocity = PreviousPhase == ECharacterBodyPhase::Active || PreviousPhase == ECharacterBodyPhase::Collapsing ? ReactionEntryVelocity : FVector::ZeroVector;
    BodyReaction.PhaseStartTime = Selection.ServerStartTime;
    BodyReaction.CapsuleTransform = GetActorTransform();
    BodyReaction.RecoveryMontage = nullptr;
    BodyReaction.DownedSequence = nullptr;
    ++BodyReaction.Generation;
    if (PreviousPhase == ECharacterBodyPhase::Collapsing || (PreviousPhase == ECharacterBodyPhase::Settled && !PreviousSelection.bUseRagdoll))
    {
        BodyReaction.Selection.Montage = PreviousSelection.Montage;
        BodyReaction.Selection.PlayRate = PreviousSelection.PlayRate;
        BodyReaction.Selection.bUseRagdoll = PreviousSelection.bUseRagdoll;
        BodyReaction.Selection.bTransferMomentumOnRagdoll = PreviousSelection.bTransferMomentumOnRagdoll;
        BodyReaction.PhaseStartTime = PreviousStart;
        BodyReaction.RagdollDelay = PreviousDelay;
    }
    else if (PreviousPhase != ECharacterBodyPhase::Active)
    {
        BodyReaction.Selection.bUseRagdoll = true;
        BodyReaction.Phase = ECharacterBodyPhase::Ragdoll;
        BodyReaction.RagdollDelay = 0;
    }
    else
    {
        if (Selection.bUseRagdoll)
            FindRagdollWindow(Selection.Montage, Start, End);
        else if (Selection.Montage)
            Start = End = Selection.Montage->GetPlayLength();
        BodyReaction.RagdollDelay = Selection.Montage ? FMath::FRandRange(Start, End) / (Selection.PlayRate * Selection.Montage->RateScale) : 0;
        BodyReaction.Phase = BodyReaction.RagdollDelay > 0 ? ECharacterBodyPhase::Collapsing : (Selection.bUseRagdoll ? ECharacterBodyPhase::Ragdoll : ECharacterBodyPhase::Settled);
    }
    SelectedCollapseReaction = BodyReaction.Selection;
    OnRep_CollapseReaction();
    OnRep_BodyReaction();
    ForceNetUpdate();
}

void AFirstPersonCharacter::TickBodyReaction(float DeltaSeconds)
{
    const UThirdPersonAnimInstance* Config = CharacterBodyReaction::Settings(GetMesh());
    const double Now = GetReactionServerTime();
    const double Elapsed = Now - BodyReaction.PhaseStartTime;
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();

    if (BodyReaction.Phase == ECharacterBodyPhase::Active)
        return;
    if (AppliedBodyGeneration != BodyReaction.Generation || AppliedBodyPhase != BodyReaction.Phase)
        OnRep_BodyReaction();
    if (BodyReaction.Phase == ECharacterBodyPhase::Collapsing)
    {
        SampleAnimatedBodies(DeltaSeconds);
        if (Elapsed >= BodyReaction.RagdollDelay)
        {
            if (HasAuthority())
            {
                BodyReaction.Phase = BodyReaction.Selection.bUseRagdoll ? ECharacterBodyPhase::Ragdoll : ECharacterBodyPhase::Settled;
                BodyReaction.PhaseStartTime = Now;
                OnRep_BodyReaction();
                ForceNetUpdate();
            }
            else if (BodyReaction.Selection.bUseRagdoll)
                EnterBodyRagdoll();
        }
    }
    else if (BodyReaction.Phase == ECharacterBodyPhase::Ragdoll || (BodyReaction.Phase == ECharacterBodyPhase::Settled && BodyReaction.Selection.bUseRagdoll))
    {
        if (HasAuthority())
        {
            bool bStill = true;
            CapturePhysicsBodies();
            for (const FCharacterPhysicsBodyPose& Pose : BodyReaction.Bodies)
                bStill &= Pose.LinearVelocity.Size() <= Config->RagdollSettings.SettleLinearSpeed && Pose.AngularVelocity.Size() <= Config->RagdollSettings.SettleAngularSpeed;
            BodyStillTime = bStill ? BodyStillTime + DeltaSeconds : 0;
            if (BodyReaction.Phase == ECharacterBodyPhase::Ragdoll && BodyStillTime >= FMath::Max(0.1f, Config->RagdollSettings.SettleDuration))
            {
                BodyReaction.Phase = ECharacterBodyPhase::Settled;
                BodyReaction.PhaseStartTime = Now;
                OnRep_BodyReaction();
                ForceNetUpdate();
            }
            else if (BodyReaction.Phase == ECharacterBodyPhase::Settled && !bStill)
            {
                BodyReaction.Phase = ECharacterBodyPhase::Ragdoll;
                BodyReaction.PhaseStartTime = Now;
                OnRep_BodyReaction();
                ForceNetUpdate();
            }
            if (BodyReaction.Phase == ECharacterBodyPhase::Ragdoll && Now - LastPhysicsPublishTime >= 1.0 / FMath::Clamp(Config->RagdollSettings.NetworkPoseRate, 1.0f, 30.0f))
            {
                LastPhysicsPublishTime = Now;
                ForceNetUpdate();
            }
            if (!BodyReaction.Bodies.IsEmpty())
            {
                const FCharacterPhysicsBodyPose* Pelvis = BodyReaction.Bodies.FindByPredicate([&](const FCharacterPhysicsBodyPose& Pose){ return Pose.Bone == Config->RagdollSettings.PelvisBone; });
                SetActorLocation(Pelvis ? FVector(Pelvis->Position) : FVector(BodyReaction.Bodies[0].Position), false, nullptr, ETeleportType::TeleportPhysics);
            }
        }
        else
            CorrectClientPhysics(DeltaSeconds, false);
        if (bRagdollSnapshotPending)
        {
            CaptureRagdollSnapshot();
            bRagdollSnapshotPending = false;
        }
    }
    else if (BodyReaction.Phase == ECharacterBodyPhase::Recovering || BodyReaction.Phase == ECharacterBodyPhase::Downed)
    {
        if (Anim)
            Anim->RecoverySnapshotAlpha = 1.0f - FMath::Clamp(float(Elapsed) / FMath::Max(0.05f, BodyReaction.SnapshotBlendTime), 0.0f, 1.0f);
        SampleAnimatedBodies(DeltaSeconds);
        if (HasAuthority() && BodyReaction.Phase == ECharacterBodyPhase::Recovering && Elapsed >= BodyReaction.RecoveryDuration)
        {
            // Clearance may change during get-up. Do not enable a capsule inside another object.
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RecoveryCompletion), false, this);
            TArray<AActor*> Attachments;
            GetAttachedActors(Attachments, true, true);
            Params.AddIgnoredActors(Attachments);
            const FCollisionShape Shape = FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius(), GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            if (!GetWorld()->OverlapBlockingTestByChannel(GetActorLocation(), GetActorQuat(), GetCapsuleComponent()->GetCollisionObjectType(), Shape, Params, FCollisionResponseParams(GetCapsuleComponent()->GetCollisionResponseToChannels())))
            {
                BodyReaction.Phase = ECharacterBodyPhase::Active;
                BodyReaction.PhaseStartTime = Now;
                ++BodyReaction.Generation;
                if (VitalsComponent->CompleteRevival(BodyReaction.RestoredHealth))
                {
                    BodyReaction.LifeStateRevision = VitalsComponent->GetLifeStateRevision();
                    BodyReaction.Selection = FSelectedCharacterReaction();
                    BodyReaction.Bodies.Reset();
                    OnRep_BodyReaction();
                    ForceNetUpdate();
                }
            }
            else
            {
                BodyReaction.Phase = ECharacterBodyPhase::Ragdoll;
                BodyReaction.PhaseStartTime = Now;
                BodyReaction.InitialVelocity = FVector::ZeroVector;
                BodyStillTime = 0;
                ++BodyReaction.Generation;
                OnRep_BodyReaction();
                ForceNetUpdate();
            }
        }
    }
}

void AFirstPersonCharacter::OnRep_BodyReaction()
{
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();
    const bool bChanged = AppliedBodyGeneration != BodyReaction.Generation || AppliedBodyPhase != BodyReaction.Phase;
    const double Elapsed = GetReactionServerTime() - BodyReaction.PhaseStartTime;

    if (VitalsComponent && VitalsComponent->GetLifeStateRevision() > BodyReaction.LifeStateRevision)
        return;
    if (BodyReaction.Phase == ECharacterBodyPhase::Active)
    {
        RestoreBodyAfterRecovery();
        AppliedBodyGeneration = BodyReaction.Generation;
        AppliedBodyPhase = BodyReaction.Phase;
        return;
    }
    if (!GetMesh() || !GetMesh()->GetSkeletalMeshAsset())
        return;
    LockBodyActions();
    if (!HasAuthority() && SelectedCollapseReaction.Sequence != BodyReaction.Selection.Sequence)
    {
        SelectedCollapseReaction = BodyReaction.Selection;
        OnRep_CollapseReaction();
    }
    if (BodyReaction.Phase == ECharacterBodyPhase::Collapsing && bChanged)
    {
        if (Anim)
        {
            GetMesh()->bPauseAnims = false;
            Anim->bReactionGraphInactive = false;
            Anim->RecoverySnapshotAlpha = 0;
            if (BodyReaction.Selection.Montage && (!BodyReaction.Selection.bUseRagdoll || Elapsed < BodyReaction.RagdollDelay))
            {
                const float Position = FMath::Min(float(FMath::Max(0.0, Elapsed)) * BodyReaction.Selection.PlayRate * BodyReaction.Selection.Montage->RateScale, BodyReaction.Selection.Montage->GetPlayLength() - KINDA_SMALL_NUMBER);
                Anim->Montage_Play(BodyReaction.Selection.Montage, BodyReaction.Selection.PlayRate, EMontagePlayReturnType::MontageLength, Position, true);
                if (!BodyReaction.Selection.bUseRagdoll)
                    if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(BodyReaction.Selection.Montage))
                        Instance->bEnableAutoBlendOut = false;
            }
        }
        if (BodyReaction.Selection.bUseRagdoll && Elapsed >= BodyReaction.RagdollDelay)
            EnterBodyRagdoll();
    }
    else if (BodyReaction.Phase == ECharacterBodyPhase::Settled && !BodyReaction.Selection.bUseRagdoll)
    {
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (bChanged && Anim && BodyReaction.Selection.Montage)
        {
            GetMesh()->bPauseAnims = false;
            Anim->Montage_Play(BodyReaction.Selection.Montage, BodyReaction.Selection.PlayRate);
            if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(BodyReaction.Selection.Montage))
            {
                Instance->bEnableAutoBlendOut = false;
                Instance->SetPosition(BodyReaction.Selection.Montage->GetPlayLength() - KINDA_SMALL_NUMBER);
                Instance->SetWeight(1);
            }
            GetMesh()->TickAnimation(0, false);
            GetMesh()->RefreshBoneTransforms();
            GetMesh()->bPauseAnims = true;
        }
    }
    else if (BodyReaction.Phase == ECharacterBodyPhase::Ragdoll || BodyReaction.Phase == ECharacterBodyPhase::Settled)
    {
        EnterBodyRagdoll();
        if (!HasAuthority())
            CorrectClientPhysics(0, bChanged || BodyReaction.Phase == ECharacterBodyPhase::Settled);
        if (BodyReaction.Phase == ECharacterBodyPhase::Settled)
        {
            GetMesh()->PutAllRigidBodiesToSleep();
            bRagdollSnapshotPending = true;
        }
    }
    else if (bChanged)
        EnterBodyRecovery();
    AppliedBodyGeneration = BodyReaction.Generation;
    AppliedBodyPhase = BodyReaction.Phase;
}

void AFirstPersonCharacter::LockBodyActions()
{
    USkeletalMeshComponent* CharacterMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    AAIController* AI = Cast<AAIController>(GetController());

    if (bReactionLocked || !CharacterMesh || !Movement)
        return;
    bReactionLocked = true;
    SavedReactionNetUpdateFrequency = GetNetUpdateFrequency();
    SetNetUpdateFrequency(FMath::Clamp(CharacterBodyReaction::Settings(CharacterMesh)->RagdollSettings.NetworkPoseRate, 1.0f, 30.0f));
    ReactionEntryVelocity = GetVelocity();
    SavedReactionMeshRelative = CharacterMesh->GetRelativeTransform();
    SavedReactionMeshProfile = CharacterMesh->GetCollisionProfileName();
    SavedReactionMeshResponses = CharacterMesh->GetCollisionResponseToChannels();
    SavedReactionMeshObjectType = CharacterMesh->GetCollisionObjectType();
    SavedReactionMeshCollision = CharacterMesh->GetCollisionEnabled();
    SavedReactionCapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();
    SavedReactionMovementMode = uint8(Movement->MovementMode);
    bSavedMovementTick = Movement->IsComponentTickEnabled();
    SavedReactionVisibilityTick = uint8(CharacterMesh->VisibilityBasedAnimTickOption);
    bSavedReactionPauseAnims = CharacterMesh->bPauseAnims;
    bSavedReactionOwnerNoSee = CharacterMesh->bOwnerNoSee;
    CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    CharacterMesh->SetOwnerNoSee(false);
    Movement->StopMovementImmediately();
    Movement->DisableMovement();
    Movement->SetComponentTickEnabled(false);
    EndFire();
    if (GetInteractionsManager())
        GetInteractionsManager()->CancelAllInteractions();
    if (AI)
    {
        AI->StopMovement();
        ReactionBrain = AI->GetBrainComponent();
        if (ReactionBrain.IsValid() && ReactionBrain->IsRunning() && !ReactionBrain->IsPaused())
        {
            ReactionBrain->PauseLogic(TEXT("Character incapacitated or dead"));
            bPausedBrainForReaction = true;
        }
    }
    if (FirstPersonView && FirstPersonView->GetCameraComponent() && IsPlayerControlled())
    {
        FirstPersonView->AttachCameraToHead();
        if (FirstPersonView->GetArmsMeshComponent())
            FirstPersonView->GetArmsMeshComponent()->SetVisibility(false);
    }
    PreviousAnimatedBodies.Reset();
    AnimatedLinearVelocities.Reset();
    AnimatedAngularVelocities.Reset();
    SampleAnimatedBodies(0);
}

void AFirstPersonCharacter::SampleAnimatedBodies(float DeltaSeconds)
{
    USkeletalMeshComponent* CharacterMesh = GetMesh();
    const UPhysicsAsset* Asset = CharacterMesh ? CharacterMesh->GetPhysicsAsset() : nullptr;

    if (!Asset || bLocalRagdoll)
        return;
    for (const USkeletalBodySetup* Setup : Asset->SkeletalBodySetups)
    {
        const int32 BoneIndex = CharacterMesh->GetBoneIndex(Setup->BoneName);
        if (BoneIndex == INDEX_NONE)
            continue;
        const FTransform Current = CharacterMesh->GetBoneTransform(BoneIndex);
        const FTransform* Previous = PreviousAnimatedBodies.Find(Setup->BoneName);
        if (Previous && DeltaSeconds > KINDA_SMALL_NUMBER)
        {
            AnimatedLinearVelocities.Add(Setup->BoneName, (Current.GetLocation() - Previous->GetLocation()) / DeltaSeconds);
            AnimatedAngularVelocities.Add(Setup->BoneName, CharacterBodyReaction::AngularVelocity(Previous->GetRotation(), Current.GetRotation(), DeltaSeconds));
        }
        PreviousAnimatedBodies.Add(Setup->BoneName, Current);
    }
}

void AFirstPersonCharacter::EnterBodyRagdoll()
{
    USkeletalMeshComponent* CharacterMesh = GetMesh();
    const UThirdPersonAnimInstance* Config = CharacterBodyReaction::Settings(CharacterMesh);
    const UPhysicsAsset* Asset = CharacterMesh ? CharacterMesh->GetPhysicsAsset() : nullptr;
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();

    if (bLocalRagdoll || !CharacterMesh)
        return;
    bLocalRagdoll = true;
    BodyStillTime = 0;
    if (Anim)
    {
        CharacterMesh->SnapshotPose(Anim->RecoveryPoseSnapshot);
        Anim->Montage_Stop(0);
        Anim->bReactionGraphInactive = true;
        Anim->RecoverySnapshotAlpha = 1;
    }
    CharacterMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CharacterMesh->SetCollisionProfileName(TEXT("Ragdoll"));
    CharacterMesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    if (Asset && !Asset->SkeletalBodySetups.IsEmpty())
    {
        CharacterMesh->SetAllBodiesSimulatePhysics(true);
        CharacterMesh->SetSimulatePhysics(true);
        CharacterMesh->SetAllBodiesPhysicsBlendWeight(1);
        for (const USkeletalBodySetup* Setup : Asset->SkeletalBodySetups)
        {
            FBodyInstance* Body = CharacterMesh->GetBodyInstance(Setup->BoneName);
            FVector Linear = BodyReaction.Selection.bTransferMomentumOnRagdoll ? AnimatedLinearVelocities.FindRef(Setup->BoneName) + BodyReaction.InitialVelocity : FVector::ZeroVector;
            FVector Angular = BodyReaction.Selection.bTransferMomentumOnRagdoll ? AnimatedAngularVelocities.FindRef(Setup->BoneName) : FVector::ZeroVector;
            const FTransform* Bone = PreviousAnimatedBodies.Find(Setup->BoneName);
            if (!Body)
                continue;
            if (Bone)
                Linear += FVector::CrossProduct(Angular, Body->GetCOMPosition() - Bone->GetLocation());
            if (Setup->BoneName == BodyReaction.Selection.DamageContext.Hit.BoneName)
                Linear += BodyReaction.Selection.DamageContext.TravelDirection * Config->RagdollSettings.ImpactVelocity;
            Body->SetLinearVelocity(Linear.GetClampedToMaxSize(Config->RagdollSettings.MaximumLinearSpeed), false);
            Body->SetAngularVelocityInRadians(Angular.GetClampedToMaxSize(Config->RagdollSettings.MaximumAngularSpeed), false);
        }
        CharacterMesh->WakeAllRigidBodies();
    }
    CharacterMesh->bPauseAnims = true;
    if (HasAuthority())
        CapturePhysicsBodies();
}

void AFirstPersonCharacter::CapturePhysicsBodies()
{
    const UPhysicsAsset* Asset = GetMesh() ? GetMesh()->GetPhysicsAsset() : nullptr;

    if (!Asset || !bLocalRagdoll)
        return;
    BodyReaction.Bodies.Reset();
    for (const USkeletalBodySetup* Setup : Asset->SkeletalBodySetups)
    {
        FBodyInstance* Body = GetMesh()->GetBodyInstance(Setup->BoneName);
        if (!Body || !Body->IsValidBodyInstance())
            continue;
        FCharacterPhysicsBodyPose& Pose = BodyReaction.Bodies.AddDefaulted_GetRef();
        const FTransform Transform = Body->GetUnrealWorldTransform();
        Pose.Bone = Setup->BoneName;
        Pose.Position = Transform.GetLocation();
        Pose.Rotation = Transform.Rotator();
        Pose.LinearVelocity = Body->GetUnrealWorldVelocity();
        Pose.AngularVelocity = Body->GetUnrealWorldAngularVelocityInRadians();
        if (BodyReaction.Bodies.Num() >= 64)
            break;
    }
}

void AFirstPersonCharacter::CorrectClientPhysics(float DeltaSeconds, bool bSnap)
{
    if (!GetMesh() || !bLocalRagdoll)
        return;
    for (const FCharacterPhysicsBodyPose& Pose : BodyReaction.Bodies)
    {
        FBodyInstance* Body = GetMesh()->GetBodyInstance(Pose.Bone);
        if (!Body || !Body->IsValidBodyInstance())
            continue;
        const FTransform Current = Body->GetUnrealWorldTransform();
        const float Alpha = bSnap || FVector::DistSquared(Current.GetLocation(), Pose.Position) > FMath::Square(100.0f) ? 1.0f : FMath::Clamp(DeltaSeconds * 20, 0.0f, 1.0f);
        const FTransform Corrected(FQuat::Slerp(Current.GetRotation(), Pose.Rotation.Quaternion(), Alpha), FMath::Lerp(Current.GetLocation(), FVector(Pose.Position), Alpha));
        Body->SetBodyTransform(Corrected, ETeleportType::TeleportPhysics, BodyReaction.Phase != ECharacterBodyPhase::Settled);
        Body->SetLinearVelocity(Pose.LinearVelocity, false, BodyReaction.Phase != ECharacterBodyPhase::Settled);
        Body->SetAngularVelocityInRadians(Pose.AngularVelocity, false, BodyReaction.Phase != ECharacterBodyPhase::Settled);
    }
}

void AFirstPersonCharacter::CaptureRagdollSnapshot()
{
    USkeletalMeshComponent* CharacterMesh = GetMesh();
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();
    TArray<FTransform> BoneWorld;

    if (!CharacterMesh || !CharacterMesh->GetSkeletalMeshAsset())
        return;
    CharacterMesh->SnapshotPose(RagdollPoseSnapshot);
    const FReferenceSkeleton& Skeleton = CharacterMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    if (RagdollPoseSnapshot.LocalTransforms.Num() != Skeleton.GetNum())
        RagdollPoseSnapshot.LocalTransforms = Skeleton.GetRefBonePose();
    RagdollPoseSnapshot.BoneNames.Reset();
    BoneWorld.SetNum(Skeleton.GetNum());
    for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
    {
        const FName Bone = Skeleton.GetBoneName(Index);
        const int32 Parent = Skeleton.GetParentIndex(Index);
        const FTransform ParentWorld = Parent == INDEX_NONE ? CharacterMesh->GetComponentTransform() : BoneWorld[Parent];
        const FCharacterPhysicsBodyPose* Body = BodyReaction.Bodies.FindByPredicate([&](const FCharacterPhysicsBodyPose& Pose){ return Pose.Bone == Bone; });
        const FTransform AnimatedWorld = RagdollPoseSnapshot.LocalTransforms[Index] * ParentWorld;
        BoneWorld[Index] = Body ? FTransform(Body->Rotation, Body->Position, AnimatedWorld.GetScale3D()) : AnimatedWorld;
        RagdollPoseSnapshot.LocalTransforms[Index] = BoneWorld[Index].GetRelativeTransform(ParentWorld);
        RagdollPoseSnapshot.BoneNames.Add(Bone);
    }
    RagdollPoseSnapshot.SkeletalMeshName = CharacterMesh->GetSkeletalMeshAsset()->GetFName();
    RagdollPoseSnapshot.bIsValid = true;
    if (Anim)
        Anim->RecoveryPoseSnapshot = RagdollPoseSnapshot;
}

bool AFirstPersonCharacter::FindRecoveryPlacement(FTransform& Placement, bool& bFaceUp) const
{
    const UThirdPersonAnimInstance* Config = CharacterBodyReaction::Settings(GetMesh());
    const FCharacterPhysicsBodyPose* Pelvis = BodyReaction.Bodies.FindByPredicate([&](const FCharacterPhysicsBodyPose& Pose){ return Pose.Bone == Config->RagdollSettings.PelvisBone; });
    const FVector BodyLocation = Pelvis ? FVector(Pelvis->Position) : GetActorLocation();
    const FQuat BodyRotation = Pelvis ? Pelvis->Rotation.Quaternion() : GetActorQuat();
    const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CharacterRecovery), false, this);
    FHitResult Floor;
    TArray<AActor*> Attachments;
    FVector Facing = BodyRotation.RotateVector(Config->Recovery.LocalBodyFacingAxis);
    FVector Center;
    FRotator Yaw;

    GetAttachedActors(Attachments, true, true);
    Params.AddIgnoredActors(Attachments);
    bFaceUp = FVector::DotProduct(Facing, FVector::UpVector) >= 0;
    Facing.Z = 0;
    Yaw = Facing.IsNearlyZero() ? FRotator(0, GetActorRotation().Yaw, 0) : FRotator(0, Facing.Rotation().Yaw, 0);
    if (!GetWorld()->LineTraceSingleByChannel(Floor, BodyLocation + FVector(0,0,HalfHeight), BodyLocation - FVector(0,0,FMath::Max(10.0f, Config->Recovery.FloorSearchDistance)), ECC_Visibility, Params) || Floor.ImpactNormal.Z < GetCharacterMovement()->GetWalkableFloorZ())
        return false;
    Center = Floor.ImpactPoint + FVector(0,0,HalfHeight + 2);
    if (GetWorld()->OverlapBlockingTestByChannel(Center, Yaw.Quaternion(), GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params, FCollisionResponseParams(GetCapsuleComponent()->GetCollisionResponseToChannels())))
        return false;
    Placement = FTransform(Yaw, Center, GetActorScale3D());
    return true;
}

void AFirstPersonCharacter::EnterBodyRecovery()
{
    USkeletalMeshComponent* CharacterMesh = GetMesh();
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();
    const FTransform OldMeshWorld = CharacterMesh->GetComponentTransform();
    const double Elapsed = FMath::Max(0.0, GetReactionServerTime() - BodyReaction.PhaseStartTime);

    if (bLocalRagdoll || (AppliedBodyPhase == ECharacterBodyPhase::Active && !BodyReaction.Bodies.IsEmpty()))
        CaptureRagdollSnapshot();
    else
    {
        CharacterMesh->SnapshotPose(RagdollPoseSnapshot);
        if (Anim)
            Anim->RecoveryPoseSnapshot = RagdollPoseSnapshot;
    }
    CharacterMesh->SetAllBodiesSimulatePhysics(false);
    CharacterMesh->SetSimulatePhysics(false);
    CharacterMesh->SetAllBodiesPhysicsBlendWeight(0);
    bLocalRagdoll = false;
    SetActorTransform(BodyReaction.CapsuleTransform, false, nullptr, ETeleportType::TeleportPhysics);
    CharacterMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
    CharacterMesh->SetRelativeTransform(SavedReactionMeshRelative);
    if (SavedReactionMeshProfile != TEXT("Custom"))
        CharacterMesh->SetCollisionProfileName(SavedReactionMeshProfile);
    CharacterMesh->SetCollisionObjectType(SavedReactionMeshObjectType);
    CharacterMesh->SetCollisionResponseToChannels(SavedReactionMeshResponses);
    CharacterMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CharacterMesh->bPauseAnims = false;
    if (RagdollPoseSnapshot.bIsValid && !RagdollPoseSnapshot.LocalTransforms.IsEmpty())
        RagdollPoseSnapshot.LocalTransforms[0] = (RagdollPoseSnapshot.LocalTransforms[0] * OldMeshWorld).GetRelativeTransform(CharacterMesh->GetComponentTransform());
    if (Anim)
    {
        Anim->Montage_Stop(0);
        Anim->RecoveryPoseSnapshot = RagdollPoseSnapshot;
        Anim->bReactionGraphInactive = false;
        Anim->RecoverySnapshotAlpha = 1.0f - FMath::Clamp(float(Elapsed) / FMath::Max(0.05f, BodyReaction.SnapshotBlendTime), 0.0f, 1.0f);
        if (BodyReaction.Phase == ECharacterBodyPhase::Downed && BodyReaction.DownedSequence)
            Anim->PlaySlotAnimationAsDynamicMontage(BodyReaction.DownedSequence, TEXT("DefaultSlot"), 0.1f, 0.1f, 1, MAX_int32);
        else if (BodyReaction.RecoveryMontage && Elapsed < BodyReaction.RecoveryDuration)
            Anim->Montage_Play(BodyReaction.RecoveryMontage, BodyReaction.RecoveryPlayRate, EMontagePlayReturnType::MontageLength, Elapsed * BodyReaction.RecoveryPlayRate * BodyReaction.RecoveryMontage->RateScale, true);
    }
    PreviousAnimatedBodies.Reset();
    SampleAnimatedBodies(0);
}

void AFirstPersonCharacter::RestoreBodyAfterRecovery()
{
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();

    if (!bReactionLocked)
        return;
    GetMesh()->SetAllBodiesSimulatePhysics(false);
    GetMesh()->SetSimulatePhysics(false);
    GetMesh()->SetAllBodiesPhysicsBlendWeight(0);
    GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
    GetMesh()->SetRelativeTransform(SavedReactionMeshRelative);
    if (SavedReactionMeshProfile != TEXT("Custom"))
        GetMesh()->SetCollisionProfileName(SavedReactionMeshProfile);
    GetMesh()->SetCollisionObjectType(SavedReactionMeshObjectType);
    GetMesh()->SetCollisionResponseToChannels(SavedReactionMeshResponses);
    GetMesh()->SetCollisionEnabled(SavedReactionMeshCollision);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption(SavedReactionVisibilityTick);
    GetMesh()->bPauseAnims = bSavedReactionPauseAnims;
    GetMesh()->SetOwnerNoSee(bSavedReactionOwnerNoSee);
    GetCapsuleComponent()->SetCollisionEnabled(SavedReactionCapsuleCollision);
    GetCharacterMovement()->SetComponentTickEnabled(bSavedMovementTick);
    GetCharacterMovement()->SetMovementMode(EMovementMode(SavedReactionMovementMode));
    if (Anim)
    {
        Anim->Montage_Stop(0.15f);
        Anim->RecoverySnapshotAlpha = 0;
        Anim->bReactionGraphInactive = false;
    }
    if (FirstPersonView && FirstPersonView->GetCameraComponent())
        FirstPersonView->RestoreCameraAfterReaction();
    if (bPausedBrainForReaction && ReactionBrain.IsValid() && ReactionBrain->IsPaused())
        ReactionBrain->ResumeLogic(TEXT("Character recovered"));
    bPausedBrainForReaction = false;
    ReactionBrain.Reset();
    SetNetUpdateFrequency(SavedReactionNetUpdateFrequency);
    bReactionLocked = false;
    bLocalRagdoll = false;
    BodyStillTime = 0;
    RagdollPoseSnapshot = FPoseSnapshot();
}
