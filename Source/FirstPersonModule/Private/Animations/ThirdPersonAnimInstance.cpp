// Copyright (c) Modfest Studios
#include "Animations/ThirdPersonAnimInstance.h"
#include "Animation/Skeleton.h"
#include "Characters/FirstPersonCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

//=============================
//=======REACTION RUNTIME======
//=============================
void UThirdPersonAnimInstance::ResolveDamageContext(FCharacterDamageContext& Context, const FTransform& VictimTransform) const
{
    const FVector TowardSource = -Context.TravelDirection.GetSafeNormal();
    FVector Axis;

    Context.BodyRegion = NAME_None;
    Context.LocalIncomingDirection = VictimTransform.InverseTransformVectorNoScale(TowardSource).GetSafeNormal();
    Context.IncomingDirection = EReactionDirection::Any;
    if (Context.bHasHit && !Context.Hit.BoneName.IsNone())
    {
        for (const FReactionBodyRegion& Mapping : BodyRegionMappings)
        {
            if (Mapping.Bones.Contains(Context.Hit.BoneName))
            {
                Context.BodyRegion = Mapping.Region;
                break;
            }
        }
    }
    if (!Context.LocalIncomingDirection.IsNearlyZero())
    {
        Axis = Context.LocalIncomingDirection.GetAbs();
        if (Axis.Z > Axis.X && Axis.Z > Axis.Y)
            Context.IncomingDirection = Context.LocalIncomingDirection.Z > 0 ? EReactionDirection::Above : EReactionDirection::Below;
        else if (Axis.X >= Axis.Y)
            Context.IncomingDirection = Context.LocalIncomingDirection.X > 0 ? EReactionDirection::Front : EReactionDirection::Back;
        else
            Context.IncomingDirection = Context.LocalIncomingDirection.Y > 0 ? EReactionDirection::Right : EReactionDirection::Left;
    }
}

bool UThirdPersonAnimInstance::SelectReaction(const FCharacterDamageContext& Context, ECharacterReactionKind Kind, const USkeleton* Skeleton, FRandomStream& Random, FSelectedCharacterReaction& OutReaction) const
{
    struct FCandidate
    {
        const FReactionAnimation* Animation;
        float Strength;
        EHitReactionInterruption Interruption;
    };
    TArray<FCandidate> Candidates;
    int32 BestPriority = MIN_int32;
    int32 BestSpecificity = -1;
    double TotalWeight = 0.0;
    const bool bLiveHit = Kind == ECharacterReactionKind::Hit;
    const auto AddRule = [&](const FReactionCriteria& Criteria, const TArray<FReactionAnimation>& Animations, float Strength, EHitReactionInterruption Interruption, int32 OutcomeSpecificity)
    {
        const int32 Specificity = int32(Criteria.DamageType != nullptr) + int32(!Criteria.BodyRegion.IsNone()) + int32(Criteria.IncomingDirection != EReactionDirection::Any) + OutcomeSpecificity;
        bool bHasUsable = false;

        if (!MatchesCriteria(Criteria, Context) || !FMath::IsFinite(Strength) || Strength <= 0.0f)
            return;
        for (const FReactionAnimation& Animation : Animations)
            bHasUsable |= IsUsableReactionAnimation(Animation, Skeleton, bLiveHit);
        if (!bHasUsable || Criteria.Priority < BestPriority || (Criteria.Priority == BestPriority && Specificity < BestSpecificity))
            return;
        if (Criteria.Priority > BestPriority || Specificity > BestSpecificity)
        {
            Candidates.Reset();
            BestPriority = Criteria.Priority;
            BestSpecificity = Specificity;
        }
        for (const FReactionAnimation& Animation : Animations)
        {
            if (IsUsableReactionAnimation(Animation, Skeleton, bLiveHit))
                Candidates.Add({ &Animation, FMath::Clamp(Strength, 0.0f, 1.0f), Interruption });
        }
    };

    OutReaction = FSelectedCharacterReaction();
    OutReaction.Kind = Kind;
    OutReaction.DamageContext = Context;
    if (bLiveHit)
    {
        for (const FHitReactionRule& Rule : HitReactionRules)
            AddRule(Rule.Criteria, Rule.Animations, Rule.BlendStrength, Rule.Interruption, 0);
    }
    else
    {
        for (const FIncapacitationDeathReactionRule& Rule : IncapacitationAndDeathReactionRules)
        {
            if (Rule.Outcome == ECollapseOutcome::Both || (Kind == ECharacterReactionKind::Death && Rule.Outcome == ECollapseOutcome::Death) || (Kind == ECharacterReactionKind::Incapacitation && Rule.Outcome == ECollapseOutcome::Incapacitation))
                AddRule(Rule.Criteria, Rule.Animations, 1.0f, EHitReactionInterruption::InterruptActions, int32(Rule.Outcome != ECollapseOutcome::Both));
        }
    }
    if (Candidates.IsEmpty())
    {
        const TArray<FReactionAnimation>& Fallback = bLiveHit ? GenericHitReactions : (Kind == ECharacterReactionKind::Death ? GenericDeathReactions : GenericIncapacitationReactions);
        for (const FReactionAnimation& Animation : Fallback)
        {
            if (IsUsableReactionAnimation(Animation, Skeleton, bLiveHit))
                Candidates.Add({ &Animation, 1.0f, EHitReactionInterruption::PreserveActions });
        }
    }
    if (Candidates.IsEmpty())
        return false;
    for (const FCandidate& Candidate : Candidates)
        TotalWeight += Candidate.Animation->SelectionWeight;
    double Choice = Random.FRand() * TotalWeight;
    for (int32 Index = 0; Index < Candidates.Num(); ++Index)
    {
        const FCandidate& Candidate = Candidates[Index];
        Choice -= Candidate.Animation->SelectionWeight;
        if (Choice <= 0.0 || Index == Candidates.Num() - 1)
        {
            OutReaction.Montage = Candidate.Animation->Montage;
            OutReaction.PlayRate = Candidate.Animation->PlayRate;
            OutReaction.bUseRagdoll = Candidate.Animation->bUseRagdoll;
            OutReaction.bTransferMomentumOnRagdoll = Candidate.Animation->bTransferMomentumOnRagdoll;
            OutReaction.BlendStrength = Candidate.Strength;
            OutReaction.Interruption = Candidate.Interruption;
            return true;
        }
    }
    return false;
}

bool UThirdPersonAnimInstance::IsUsableReactionAnimation(const FReactionAnimation& Animation, const USkeleton* Skeleton, bool bLiveHit)
{
    const UAnimMontage* Montage = Animation.Montage;
    TSet<FName> Slots;

    if (!Montage || !Skeleton || Montage->GetSkeleton() != Skeleton || Montage->GetPlayLength() <= 0.0f || Montage->SlotAnimTracks.IsEmpty())
        return false;
    if (!FMath::IsFinite(Animation.SelectionWeight) || Animation.SelectionWeight <= 0.0f || !FMath::IsFinite(Animation.PlayRate) || Animation.PlayRate <= 0.0f || !FMath::IsFinite(Montage->RateScale) || Montage->RateScale <= 0.0f)
        return false;
    if (Montage->HasRootMotion())
        return false;
    for (const FSlotAnimationTrack& Track : Montage->SlotAnimTracks)
    {
        if (Track.SlotName.IsNone() || Slots.Contains(Track.SlotName))
            return false;
        Slots.Add(Track.SlotName);
    }
    // Linear, non-looping timelines make timestamp seeking deterministic.
    for (int32 Index = 0; Index < Montage->CompositeSections.Num(); ++Index)
    {
        const FName ExpectedNext = Montage->CompositeSections.IsValidIndex(Index + 1) ? Montage->CompositeSections[Index + 1].SectionName : NAME_None;
        if (Montage->CompositeSections[Index].NextSectionName != ExpectedNext)
            return false;
    }
    return true;
}

bool UThirdPersonAnimInstance::MatchesCriteria(const FReactionCriteria& Criteria, const FCharacterDamageContext& Context)
{
    return (!Criteria.DamageType || (Context.DamageType && Context.DamageType->IsChildOf(Criteria.DamageType)))
        && (Criteria.BodyRegion.IsNone() || Criteria.BodyRegion == Context.BodyRegion)
        && (Criteria.IncomingDirection == EReactionDirection::Any || Criteria.IncomingDirection == Context.IncomingDirection);
}

bool UThirdPersonAnimInstance::PlayHitReaction(const FSelectedCharacterReaction& Reaction, float ElapsedSeconds)
{
    FReactionAnimation Animation;
    USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    const USkeleton* Skeleton = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
    float Position = 0.0f;
    FAnimMontageInstance* PlayingHit = GetMontageInstanceForID(ActiveHitMontageInstanceID);
    FAnimMontageInstance* NewInstance = nullptr;

    Animation.Montage = Reaction.Montage;
    Animation.PlayRate = Reaction.PlayRate;
    if (Reaction.Kind != ECharacterReactionKind::Hit || !IsUsableReactionAnimation(Animation, Skeleton, true) || !FMath::IsFinite(ElapsedSeconds) || !FMath::IsFinite(Reaction.BlendStrength) || Reaction.BlendStrength <= 0.0f)
        return false;
    Position = FMath::Max(0.0f, ElapsedSeconds) * Reaction.PlayRate * Reaction.Montage->RateScale;
    if (Position >= Reaction.Montage->GetPlayLength())
        return false;
    if (Reaction.Interruption == EHitReactionInterruption::PreserveActions && PlayingHit && PlayingHit->IsActive())
        return false;
    if (Reaction.Interruption != EHitReactionInterruption::InterruptActions)
    {
        for (const FAnimMontageInstance* Instance : MontageInstances)
        {
            if (Instance && Instance->IsActive() && Instance != PlayingHit && Instance->Montage->GetGroupName() == Reaction.Montage->GetGroupName())
                return false;
        }
    }
    if (PlayingHit && PlayingHit->IsActive())
        StopHitReaction();
    if (Montage_Play(Reaction.Montage, Reaction.PlayRate, EMontagePlayReturnType::MontageLength, Position, Reaction.Interruption == EHitReactionInterruption::InterruptActions) <= 0.0f)
        return false;
    NewInstance = GetActiveInstanceForMontage(Reaction.Montage);
    if (!NewInstance)
        return false;
    ActiveHitMontageInstanceID = NewInstance->GetInstanceID();
    ActiveHitReactionStrength = FMath::Clamp(Reaction.BlendStrength, 0.0f, 1.0f);
    NewInstance->SetDesiredWeight(ActiveHitReactionStrength);
    bHitReactionPlaying = true;
    return true;
}

void UThirdPersonAnimInstance::StopHitReaction(float BlendOutTime)
{
    FAnimMontageInstance* Instance = GetMontageInstanceForID(ActiveHitMontageInstanceID);

    if (Instance && Instance->IsActive())
        Instance->Stop(FAlphaBlend(FMath::Max(0.0f, BlendOutTime)));
    ActiveHitMontageInstanceID = INDEX_NONE;
    bHitReactionPlaying = false;
    ActiveHitReactionStrength = 0.0f;
}

void UThirdPersonAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    FAnimMontageInstance* Instance = nullptr;

    Super::NativeUpdateAnimation(DeltaSeconds);
    if (Character)
        Character->TryPlayPendingHitReaction();
    Instance = GetMontageInstanceForID(ActiveHitMontageInstanceID);
    if (!Instance || !Instance->IsActive())
    {
        bHitReactionPlaying = false;
        ActiveHitReactionStrength = 0.0f;
        ActiveHitMontageInstanceID = INDEX_NONE;
    }
}
