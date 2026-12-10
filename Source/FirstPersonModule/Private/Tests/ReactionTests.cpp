// Copyright (c) Modfest Studios
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ReactionTestObserver.h"
#include "Animations/RagdollWindow.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "Damage/DamageType_Bullet.h"
#include "Components/VitalsComponent.h"
#include "Characters/FirstPersonCharacter.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/GameModeBase.h"
#include "UObject/UnrealType.h"

namespace ReactionTests
{
FReactionAnimation Animation(USkeleton* Skeleton)
{
    FReactionAnimation Entry;
    Entry.Montage = NewObject<UAnimMontage>();
    Entry.Montage->SetSkeleton(Skeleton);
    Entry.Montage->SetCompositeLength(2.0f);
    Entry.Montage->SlotAnimTracks.Reset();
    Entry.Montage->SlotAnimTracks.AddDefaulted();
    Entry.Montage->SlotAnimTracks[0].SlotName = TEXT("DefaultSlot");
    return Entry;
}
struct FFixture
{
    UWorld* World;
    AFirstPersonCharacter* Character;
    UThirdPersonAnimInstance* Config;
    TArray<FReactionAnimation> OldFallbacks;
    TArray<FHitReactionRule> OldRules;
    TArray<FReactionBodyRegion> OldRegions;
    TArray<FReactionAnimation> OldCollapse;
    FRecoveryAnimationConfig OldRecovery;
    FFixture()
    {
        const UWorld::InitializationValues Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        AGameModeBase* Mode = World->SpawnActor<AGameModeBase>();
        FindFProperty<FObjectProperty>(UWorld::StaticClass(), TEXT("AuthorityGameMode"))->SetObjectPropertyValue_InContainer(World, Mode);
        Character = World->SpawnActor<AFirstPersonCharacter>();
        Character->OnTakeAnyDamage.AddUniqueDynamic(Character, &AFirstPersonCharacter::OnReceiveDamage);
        Character->OnTakePointDamage.AddUniqueDynamic(Character, &AFirstPersonCharacter::OnReceivePointDamage);
        Character->OnTakeRadialDamage.AddUniqueDynamic(Character, &AFirstPersonCharacter::OnReceiveRadialDamage);
        Config = GetMutableDefault<UThirdPersonAnimInstance>();
        OldCollapse = Config->GenericIncapacitationReactions;
        OldRecovery = Config->Recovery;
        Config->GenericIncapacitationReactions.Reset();
        Config->Recovery = FRecoveryAnimationConfig();
        OldFallbacks = Config->GenericHitReactions;
        OldRules = Config->HitReactionRules;
        OldRegions = Config->BodyRegionMappings;
        Config->GenericHitReactions.Reset();
        Config->HitReactionRules.Reset();
        Config->BodyRegionMappings.Reset();
    }
    ~FFixture()
    {
        Config->GenericIncapacitationReactions = OldCollapse;
        Config->Recovery = OldRecovery;
        Config->GenericHitReactions = OldFallbacks;
        Config->HitReactionRules = OldRules;
        Config->BodyRegionMappings = OldRegions;
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }
    void SetupMesh()
    {
        USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Mesh/SK_Creature_SBJ3008_Faceless.SK_Creature_SBJ3008_Faceless"));
        Character->GetMesh()->SetSkeletalMesh(Mesh);
        Character->GetMesh()->SetAnimInstanceClass(UThirdPersonAnimInstance::StaticClass());
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionContextTest, "FirstPerson.Reactions.ContextAndCriteria", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionContextTest::RunTest(const FString& Parameters)
{
    UThirdPersonAnimInstance* Config = NewObject<UThirdPersonAnimInstance>(NewObject<USkeletalMeshComponent>());
    FCharacterDamageContext Context;
    FReactionBodyRegion Region;
    FReactionCriteria Criteria;

    Region.Region = TEXT("Chest");
    Region.Bones.Add(TEXT("spine_03"));
    Config->BodyRegionMappings.Add(Region);
    Context.bHasHit = true;
    Context.Hit.BoneName = TEXT("spine_03");
    Context.DamageType = UDamageType_Bullet::StaticClass();
    Context.TravelDirection = FVector(-1,0,0);
    Config->ResolveDamageContext(Context, FTransform::Identity);
    TestEqual(TEXT("Shot traveling backward came from front"), Context.IncomingDirection, EReactionDirection::Front);
    TestEqual(TEXT("Explicit bone map"), Context.BodyRegion, FName("Chest"));
    Criteria.DamageType = UFirstPersonDamageType::StaticClass();
    Criteria.BodyRegion = TEXT("Chest");
    Criteria.IncomingDirection = EReactionDirection::Front;
    TestTrue(TEXT("Damage subclasses match"), Config->MatchesCriteria(Criteria, Context));
    Config->ResolveDamageContext(Context, FTransform(FRotator(0,180,0)));
    TestEqual(TEXT("Direction relative to victim"), Context.IncomingDirection, EReactionDirection::Back);
    TestFalse(TEXT("Mismatched direction rejected"), Config->MatchesCriteria(Criteria, Context));
    Context.TravelDirection = FVector(0,-1,0);
    Config->ResolveDamageContext(Context, FTransform::Identity);
    TestEqual(TEXT("Right incoming"), Context.IncomingDirection, EReactionDirection::Right);
    Context.TravelDirection = FVector(0,0,-1);
    Config->ResolveDamageContext(Context, FTransform::Identity);
    TestEqual(TEXT("Above incoming"), Context.IncomingDirection, EReactionDirection::Above);
    Context.Hit.BoneName = NAME_None;
    Context.TravelDirection = FVector::ZeroVector;
    Config->ResolveDamageContext(Context, FTransform::Identity);
    TestEqual(TEXT("Capsule is unknown region"), Context.BodyRegion, NAME_None);
    TestEqual(TEXT("Unknown direction uses wildcard only"), Context.IncomingDirection, EReactionDirection::Any);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionSelectionTest, "FirstPerson.Reactions.SelectionAndFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionSelectionTest::RunTest(const FString& Parameters)
{
    UThirdPersonAnimInstance* Config = NewObject<UThirdPersonAnimInstance>(NewObject<USkeletalMeshComponent>());
    USkeleton* Skeleton = NewObject<USkeleton>();
    FReactionAnimation Generic = ReactionTests::Animation(Skeleton);
    FReactionAnimation Specific = ReactionTests::Animation(Skeleton);
    FHitReactionRule Broad;
    FHitReactionRule Exact;
    FCharacterDamageContext Context;
    FSelectedCharacterReaction Selected;
    FRandomStream Random(123);
    FIncapacitationDeathReactionRule Collapse;

    Config->GenericHitReactions.Add(Generic);
    Context.DamageType = UDamageType_Bullet::StaticClass();
    Context.BodyRegion = TEXT("Chest");
    Context.IncomingDirection = EReactionDirection::Front;
    Broad.Animations.Add(Generic);
    Exact.Criteria.BodyRegion = TEXT("Chest");
    Exact.Criteria.IncomingDirection = EReactionDirection::Front;
    Exact.Animations.Add(Specific);
    Exact.BlendStrength = 0.4f;
    Config->HitReactionRules = {Broad, Exact};
    TestTrue(TEXT("Selection exists"), Config->SelectReaction(Context, ECharacterReactionKind::Hit, Skeleton, Random, Selected));
    TestEqual(TEXT("Specific wins tied priority"), Selected.Montage.Get(), Specific.Montage.Get());
    TestEqual(TEXT("Rule strength carried"), Selected.BlendStrength, 0.4f);
    Config->HitReactionRules[0].Criteria.Priority = 10;
    Config->SelectReaction(Context, ECharacterReactionKind::Hit, Skeleton, Random, Selected);
    TestEqual(TEXT("Explicit priority wins"), Selected.Montage.Get(), Generic.Montage.Get());
    Config->HitReactionRules[0].Animations[0].SelectionWeight = 0;
    Config->HitReactionRules[1].Animations[0].Montage = nullptr;
    Config->SelectReaction(Context, ECharacterReactionKind::Hit, Skeleton, Random, Selected);
    TestEqual(TEXT("Invalid rules fall back"), Selected.Montage.Get(), Generic.Montage.Get());
    Config->GenericHitReactions[0].PlayRate = 0;
    TestFalse(TEXT("Invalid fallback safely yields no reaction"), Config->SelectReaction(Context, ECharacterReactionKind::Hit, Skeleton, Random, Selected));
    Collapse.Outcome = ECollapseOutcome::Death;
    Collapse.Animations.Add(Specific);
    Config->IncapacitationAndDeathReactionRules.Add(Collapse);
    Config->GenericIncapacitationReactions.Add(Generic);
    Config->SelectReaction(Context, ECharacterReactionKind::Incapacitation, Skeleton, Random, Selected);
    TestEqual(TEXT("Incapacitation excludes death-only rule"), Selected.Montage.Get(), Generic.Montage.Get());
    Config->SelectReaction(Context, ECharacterReactionKind::Death, Skeleton, Random, Selected);
    TestEqual(TEXT("Death selects death rule"), Selected.Montage.Get(), Specific.Montage.Get());
    TestFalse(TEXT("Foreign skeleton rejected"), Config->IsUsableReactionAnimation(Generic, NewObject<USkeleton>(), true));
    Config->HitReactionRules.Reset();
    Config->GenericHitReactions = {Generic, Specific};
    Config->GenericHitReactions[1].SelectionWeight = 3.0f;
    bool bSelectedGeneric = false;
    bool bSelectedSpecific = false;
    for (int32 Index = 0; Index < 64; ++Index)
    {
        Config->SelectReaction(Context, ECharacterReactionKind::Hit, Skeleton, Random, Selected);
        bSelectedGeneric |= Selected.Montage == Generic.Montage;
        bSelectedSpecific |= Selected.Montage == Specific.Montage;
    }
    TestTrue(TEXT("Weighted pool can choose both valid variations"), bSelectedGeneric && bSelectedSpecific);
    Generic.Montage->CompositeSections.AddDefaulted();
    Generic.Montage->CompositeSections[0].SectionName = TEXT("Loop");
    Generic.Montage->CompositeSections[0].NextSectionName = TEXT("Loop");
    TestFalse(TEXT("Looping reaction rejected"), Config->IsUsableReactionAnimation(Generic, Skeleton, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionDamagePipelineTest, "FirstPerson.Reactions.DamagePipeline", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionDamagePipelineTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    AFirstPersonCharacter* Character = Fixture.Character;
    UVitalsComponent* Vitals = Character->GetVitalsComponent();
    FPointDamageEvent Point;
    FRadialDamageEvent Radial;
    FDamageEvent Generic;
    FReactionBodyRegion Region;
    AActor* Causer = Fixture.World->SpawnActor<AActor>();
    FBoolProperty* CanIncapacitate = FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"));

    Fixture.SetupMesh();
    Region.Region = TEXT("Chest");
    Region.Bones.Add(TEXT("spine_03"));
    Fixture.Config->BodyRegionMappings.Add(Region);
    Point.DamageTypeClass = UDamageType_Bullet::StaticClass();
    Point.HitInfo = FHitResult(Character, Character->GetMesh(), FVector(20,0,50), FVector::ForwardVector);
    Point.HitInfo.BoneName = TEXT("spine_03");
    Point.ShotDirection = FVector(-1,0,0);
    Character->TakeDamage(10, Point, nullptr, Causer);
    TestEqual(TEXT("Point damage applied exactly once"), Vitals->GetHealth(), 90.0f);
    TestEqual(TEXT("Hit bone retained"), Vitals->LastDamageContext.Hit.BoneName, FName("spine_03"));
    TestEqual(TEXT("Resolved chest region retained"), Vitals->LastDamageContext.BodyRegion, FName("Chest"));
    TestEqual(TEXT("Bullet type retained"), Vitals->LastDamageContext.DamageType.Get(), UDamageType_Bullet::StaticClass());
    TestEqual(TEXT("Causer retained"), Vitals->LastDamageContext.DamageCauser.Get(), Causer);
    Character->TakeDamage(5, Generic, nullptr, Causer);
    TestFalse(TEXT("Generic hit cannot inherit prior point hit"), Vitals->LastDamageContext.bHasHit);
    TestEqual(TEXT("Generic hit clears prior bone region"), Vitals->LastDamageContext.BodyRegion, NAME_None);
    Radial.Origin = FVector(100,0,0);
    Radial.Params = FRadialDamageParams(5,5,1000,1000,1);
    Character->TakeDamage(5, Radial, nullptr, Causer);
    TestEqual(TEXT("Radial source resolves front"), Vitals->LastDamageContext.IncomingDirection, EReactionDirection::Front);
    TestFalse(TEXT("Radial without hit data is explicit unknown"), Vitals->LastDamageContext.bHasHit);
    Character->SetRole(ROLE_SimulatedProxy);
    TestEqual(TEXT("Client cannot submit damage"), Character->TakeDamage(50, Point, nullptr, Causer), 0.0f);
    Character->SetRole(ROLE_Authority);
    CanIncapacitate->SetPropertyValue_InContainer(Vitals, true);
    Character->TakeDamage(200, Point, nullptr, Causer);
    TestTrue(TEXT("Lethal hit incapacitates"), Vitals->IsIncapacitated());
    TestEqual(TEXT("Collapse selection records outcome even without animation"), Character->GetSelectedCollapseReaction().Kind, ECharacterReactionKind::Incapacitation);
    TestEqual(TEXT("Collapse carries hit context"), Character->GetSelectedCollapseReaction().DamageContext.BodyRegion, FName("Chest"));
    TestEqual(TEXT("Life transition revision increments"), Vitals->GetLifeStateRevision(), 1);
    TestFalse(TEXT("Revival waits for settled body and safe floor"), Vitals->Revive());
    TestEqual(TEXT("Rejected revival preserves life revision"), Vitals->GetLifeStateRevision(), 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionPlaybackTest, "FirstPerson.Reactions.PlaybackAndInterruption", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionPlaybackTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Idle/Sequences/AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard.AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard"));
    FSelectedCharacterReaction Reaction;
    UThirdPersonAnimInstance* Anim;
    UAnimMontage* Action;

    Fixture.SetupMesh();
    Anim = Fixture.Character->GetThirdPersonAnimBlueprint();
    if (!TestNotNull(TEXT("Native animation instance"), Anim) || !TestNotNull(TEXT("Fixture sequence"), Sequence))
        return false;
    Reaction.Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"));
    Reaction.BlendStrength = 0.35f;
    Action = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"));
    TestFalse(TEXT("Expired messages do not replay old flinches"), Anim->PlayHitReaction(Reaction, Sequence->GetPlayLength() + 1));
    TestTrue(TEXT("Valid montage plays"), Anim->PlayHitReaction(Reaction, 0.1f));
    TestTrue(TEXT("Playback state exposed"), Anim->bHitReactionPlaying);
    TestEqual(TEXT("Strength applied to montage weight"), Anim->GetActiveInstanceForMontage(Reaction.Montage)->GetDesiredWeight(), 0.35f);
    TestEqual(TEXT("Late playback seeks into montage"), Anim->Montage_GetPosition(Reaction.Montage), 0.1f);
    TestFalse(TEXT("Preserve policy does not restart current hit"), Anim->PlayHitReaction(Reaction, 0));
    Reaction.Interruption = EHitReactionInterruption::ReplaceHitReaction;
    TestTrue(TEXT("Replace policy replaces hit"), Anim->PlayHitReaction(Reaction, 0));
    Anim->Montage_Play(Action);
    TestFalse(TEXT("Replace-hit policy protects an action in same group"), Anim->PlayHitReaction(Reaction, 0));
    TestTrue(TEXT("Action still active"), Anim->Montage_IsPlaying(Action));
    Reaction.Interruption = EHitReactionInterruption::InterruptActions;
    TestTrue(TEXT("Explicit action interruption"), Anim->PlayHitReaction(Reaction, 0));
    Anim->StopHitReaction();
    TestFalse(TEXT("Stop clears exposed active flag"), Anim->bHitReactionPlaying);
    USkeleton* Skeleton = Sequence->GetSkeleton();
    Skeleton->SetSlotGroupName(TEXT("ReactionAutomationSlot"), TEXT("ReactionAutomationGroup"));
    UAnimMontage* SeparateHit = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("ReactionAutomationSlot"));
    Anim->Montage_Play(Action);
    Reaction.Montage = SeparateHit;
    Reaction.Interruption = EHitReactionInterruption::PreserveActions;
    TestTrue(TEXT("Hit in independent group can overlap action"), Anim->PlayHitReaction(Reaction, 0));
    TestTrue(TEXT("Independent action remains playing"), Anim->Montage_IsPlaying(Action));
    Anim->StopHitReaction(0);
    Skeleton->RemoveSlotName(TEXT("ReactionAutomationSlot"));
    Skeleton->RemoveSlotGroup(TEXT("ReactionAutomationGroup"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionDeliveryTest, "FirstPerson.Reactions.CooldownAndDelivery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionDeliveryTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    UReactionTestObserver* Observer = NewObject<UReactionTestObserver>();
    UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Idle/Sequences/AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard.AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard"));
    FReactionAnimation Entry;
    FCharacterDamageContext Context;
    FSelectedCharacterReaction Message;
    FStructProperty* StateProperty = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("VitalsState"));
    FStructProperty* PendingProperty = FindFProperty<FStructProperty>(AFirstPersonCharacter::StaticClass(), TEXT("PendingHitReaction"));
    UFunction* Receive = Fixture.Character->FindFunction(TEXT("MulticastHitReaction"));

    Fixture.SetupMesh();
    Entry.Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"));
    Fixture.Config->GenericHitReactions.Add(Entry);
    Fixture.Character->OnReactionSelected.AddDynamic(Observer, &UReactionTestObserver::Record);
    Context.Damage = 1;
    Fixture.Character->GetVitalsComponent()->ApplyDamageContext(Context);
    TestEqual(TEXT("Accepted damage delivers server choice"), Observer->Count, 1);
    Fixture.Character->GetVitalsComponent()->ApplyDamageContext(Context);
    TestEqual(TEXT("Cooldown suppresses redundant cosmetic messages"), Observer->Count, 1);
    TestEqual(TEXT("Cooldown does not suppress damage"), Fixture.Character->GetHealth(), 98.0f);
    TestTrue(TEXT("Transport is unreliable multicast"), Receive->HasAllFunctionFlags(FUNC_Net | FUNC_NetMulticast) && !Receive->HasAnyFunctionFlags(FUNC_NetReliable));
    Message = Observer->Last;
    Fixture.Character->ProcessEvent(Receive, &Message);
    TestEqual(TEXT("Duplicate sequence ignored"), Observer->Count, 1);
    Message.Sequence += 1;
    Message.LifeStateRevision = 2;
    Fixture.Character->ProcessEvent(Receive, &Message);
    TestEqual(TEXT("Future lifecycle hit waits for state replication"), PendingProperty->ContainerPtrToValuePtr<FSelectedCharacterReaction>(Fixture.Character)->Sequence, Message.Sequence);
    FCharacterVitalsState* State = StateProperty->ContainerPtrToValuePtr<FCharacterVitalsState>(Fixture.Character->GetVitalsComponent());
    State->LifeStateRevision = 2;
    Fixture.Character->TryPlayPendingHitReaction();
    TestEqual(TEXT("Matching lifecycle consumes pending hit"), PendingProperty->ContainerPtrToValuePtr<FSelectedCharacterReaction>(Fixture.Character)->Sequence, 0);
    State->LifeStateRevision = 3;
    Message.Sequence += 1;
    Fixture.Character->ProcessEvent(Receive, &Message);
    TestEqual(TEXT("Stale lifecycle is discarded"), PendingProperty->ContainerPtrToValuePtr<FSelectedCharacterReaction>(Fixture.Character)->Sequence, 0);
    return true;
}

namespace ReactionTests
{
FReplicatedCharacterBodyState& BodyState(AFirstPersonCharacter* Character)
{
    return *FindFProperty<FStructProperty>(AFirstPersonCharacter::StaticClass(), TEXT("BodyReaction"))->ContainerPtrToValuePtr<FReplicatedCharacterBodyState>(Character);
}
void Settle(FFixture& Fixture)
{
    Fixture.Character->GetMesh()->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
    Fixture.Character->GetMesh()->SetAllPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    for (int32 Index = 0; Index < 12; ++Index)
        Fixture.Character->Tick(0.1f);
}
UBoxComponent* Floor(FFixture& Fixture)
{
    AActor* Actor = Fixture.World->SpawnActor<AActor>();
    UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
    Actor->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(2000,2000,10));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->RegisterComponent();
    Actor->SetActorLocation(FVector(0,0,-100));
    return Box;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionWindowTest, "FirstPerson.Reactions.RagdollWindowsAndAuthoredFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionWindowTest::RunTest(const FString& Parameters)
{
    UAnimMontage* Montage = ReactionTests::Animation(NewObject<USkeleton>()).Montage;
    float Start, End;
    TestFalse(TEXT("Missing window uses montage end"), AFirstPersonCharacter::FindRagdollWindow(Montage, Start, End));
    TestEqual(TEXT("Fallback end"), End, 2.0f);
    FAnimNotifyEvent& First = Montage->Notifies.AddDefaulted_GetRef();
    First.NotifyName = TEXT("RagdollStart");
    First.Link(Montage, 0.5f);
    FAnimNotifyEvent& Last = Montage->Notifies.AddDefaulted_GetRef();
    Last.NotifyName = TEXT("RagdollEnd");
    Last.Link(Montage, 1.5f);
    TestTrue(TEXT("Named pair is recognized"), AFirstPersonCharacter::FindRagdollWindow(Montage, Start, End));
    TestEqual(TEXT("Start time"), Start, 0.5f);
    TestEqual(TEXT("End time"), End, 1.5f);
    UAnimMontage* Authored = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Deaths/Montages/AM_Faceless_Collapse"));
    TestNotNull(TEXT("Faceless collapse saved"), Authored);
    if (Authored)
    {
        FReactionAnimation Entry;
        Entry.Montage = Authored;
        TestTrue(TEXT("Authored window valid"), AFirstPersonCharacter::FindRagdollWindow(Authored, Start, End));
        TestTrue(TEXT("Authored montage selectable"), UThirdPersonAnimInstance::IsUsableReactionAnimation(Entry, Authored->GetSkeleton(), false));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionRecoveryTest, "FirstPerson.Reactions.SettleAndRecovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionRecoveryTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    Fixture.SetupMesh();
    UVitalsComponent* Vitals = Fixture.Character->GetVitalsComponent();
    FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Vitals, true);
    TestTrue(TEXT("Incapacitate accepted"), Vitals->Incapacitate());
    TestEqual(TEXT("No montage immediately ragdolls"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Ragdoll);
    TestTrue(TEXT("Animation paused during physics"), Fixture.Character->GetMesh()->bPauseAnims);
    TestEqual(TEXT("Movement locked"), Fixture.Character->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    ReactionTests::Settle(Fixture);
    TestEqual(TEXT("Body settles"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Settled);
    TestTrue(TEXT("Final snapshot valid"), Fixture.Character->GetThirdPersonAnimBlueprint()->RecoveryPoseSnapshot.bIsValid);
    TestFalse(TEXT("No floor rejects revive"), Vitals->Revive(30));
    ReactionTests::Floor(Fixture);
    TestTrue(TEXT("Safe floor accepts revive"), Vitals->Revive(30));
    TestEqual(TEXT("Recovering first"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Recovering);
    TestTrue(TEXT("Vitals remain incapacitated until animation finishes"), Vitals->IsIncapacitated());
    TestEqual(TEXT("Recovery remains damage-queryable"), Fixture.Character->GetMesh()->GetCollisionEnabled(), ECollisionEnabled::QueryOnly);
    ReactionTests::BodyState(Fixture.Character).PhaseStartTime -= 10;
    Fixture.Character->Tick(0.1f);
    TestEqual(TEXT("Recovery completes"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Active);
    TestEqual(TEXT("Health restored at completion"), Vitals->GetHealth(), 30.0f);
    TestFalse(TEXT("Animation resumed"), Fixture.Character->GetMesh()->bPauseAnims);
    TestFalse(TEXT("Graph resumed"), Fixture.Character->GetThirdPersonAnimBlueprint()->bReactionGraphInactive);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionDownedTest, "FirstPerson.Reactions.DownedAndInterruptedRecovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionDownedTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    Fixture.SetupMesh();
    ReactionTests::Floor(Fixture);
    UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Idle/Sequences/AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard"));
    Fixture.Config->Recovery.FaceUpDownedAnimation = Sequence;
    Fixture.Config->Recovery.FaceDownDownedAnimation = Sequence;
    UVitalsComponent* Vitals = Fixture.Character->GetVitalsComponent();
    FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Vitals, true);
    Vitals->Incapacitate();
    ReactionTests::Settle(Fixture);
    TestTrue(TEXT("Revive to downed"), Vitals->Revive());
    TestEqual(TEXT("Downed animation phase"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Downed);
    TestTrue(TEXT("Get-up request accepted"), Fixture.Character->RequestGetUp());
    Vitals->ApplyDamage(1, nullptr, nullptr, nullptr);
    TestTrue(TEXT("Damage during recovery is fatal"), Vitals->IsDead());
    TestEqual(TEXT("Interrupted recovery returns to ragdoll"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Ragdoll);
    TestFalse(TEXT("Dead cannot revive"), Vitals->Revive());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionMomentumTest, "FirstPerson.Reactions.MomentumAndReplicatedBody", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionMomentumTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    Fixture.SetupMesh();
    Fixture.Character->GetCharacterMovement()->Velocity = FVector(200,0,0);
    FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Fixture.Character->GetVitalsComponent(), true);
    Fixture.Character->GetVitalsComponent()->Incapacitate();
    const FReplicatedCharacterBodyState State = ReactionTests::BodyState(Fixture.Character);
    TestFalse(TEXT("Physics bodies captured"), State.Bodies.IsEmpty());
    if (!State.Bodies.IsEmpty())
        TestTrue(TEXT("Movement momentum transferred"), State.Bodies[0].LinearVelocity.X > 100);
    AFirstPersonCharacter* Client = Fixture.World->SpawnActor<AFirstPersonCharacter>(FVector(500,0,0), FRotator::ZeroRotator);
    Client->GetMesh()->SetSkeletalMesh(Fixture.Character->GetMesh()->GetSkeletalMeshAsset());
    Client->GetMesh()->SetAnimInstanceClass(UThirdPersonAnimInstance::StaticClass());
    Client->SetRole(ROLE_SimulatedProxy);
    ReactionTests::BodyState(Client) = State;
    Client->ProcessEvent(Client->FindFunctionChecked(TEXT("OnRep_BodyReaction")), nullptr);
    TestTrue(TEXT("Late proxy enters physics"), Client->GetMesh()->bPauseAnims);
    TestEqual(TEXT("Replicated body phase applied"), Client->GetBodyReactionPhase(), ECharacterBodyPhase::Ragdoll);
    Client->SetRole(ROLE_Authority);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionBlockedRecoveryTest, "FirstPerson.Reactions.BlockedRecovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionBlockedRecoveryTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    Fixture.SetupMesh();
    ReactionTests::Floor(Fixture);
    UVitalsComponent* Vitals = Fixture.Character->GetVitalsComponent();
    FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Vitals, true);
    Vitals->Incapacitate();
    ReactionTests::Settle(Fixture);
    TestTrue(TEXT("Initially clear recovery"), Vitals->Revive());
    UBoxComponent* Obstacle = ReactionTests::Floor(Fixture);
    Obstacle->SetBoxExtent(FVector(100,100,100));
    Obstacle->GetOwner()->SetActorLocation(Fixture.Character->GetActorLocation());
    ReactionTests::BodyState(Fixture.Character).PhaseStartTime -= 10;
    Fixture.Character->Tick(0.1f);
    TestEqual(TEXT("Blocked get-up returns safely to physics"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Ragdoll);
    TestTrue(TEXT("Blocked get-up does not restore health"), Vitals->IsIncapacitated());
    TestEqual(TEXT("Capsule stays disabled"), Fixture.Character->GetCapsuleComponent()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionHandoffTest, "FirstPerson.Reactions.CollapseHandoff", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionHandoffTest::RunTest(const FString& Parameters)
{
    ReactionTests::FFixture Fixture;
    Fixture.SetupMesh();
    FReactionAnimation Entry;
    Entry.Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Deaths/Montages/AM_Faceless_Collapse"));
    Fixture.Config->GenericIncapacitationReactions.Add(Entry);
    FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Fixture.Character->GetVitalsComponent(), true);
    Fixture.Character->GetVitalsComponent()->Incapacitate();
    TestEqual(TEXT("Montage plays before ragdoll"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Collapsing);
    float Start, End;
    AFirstPersonCharacter::FindRagdollWindow(Entry.Montage, Start, End);
    FReplicatedCharacterBodyState& State = ReactionTests::BodyState(Fixture.Character);
    TestTrue(TEXT("Server chooses handoff inside authored window"), State.RagdollDelay >= Start && State.RagdollDelay <= End);
    Fixture.Character->GetMesh()->AddWorldRotation(FRotator(0,10,0));
    Fixture.Character->GetMesh()->AddWorldOffset(FVector(10,0,0));
    State.PhaseStartTime -= 10;
    Fixture.Character->Tick(0.1f);
    TestEqual(TEXT("Window deadline hands off to physics"), Fixture.Character->GetBodyReactionPhase(), ECharacterBodyPhase::Ragdoll);
    bool bAngularMomentum = false;
    for (const FCharacterPhysicsBodyPose& Body : State.Bodies)
    {
        bAngularMomentum |= Body.AngularVelocity.Size() > 0.1;
        TestTrue(TEXT("Velocity bounded"), Body.LinearVelocity.Size() <= Fixture.Config->RagdollSettings.MaximumLinearSpeed + 1);
    }
    TestTrue(TEXT("Animated angular movement transferred"), bAngularMomentum);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactionRagdollOptionsTest, "FirstPerson.Reactions.PerAnimationRagdollOptions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReactionRagdollOptionsTest::RunTest(const FString& Parameters)
{
    for (bool bUseRagdoll : {false, true})
    {
        ReactionTests::FFixture Fixture;
        FReactionAnimation Entry;
        Fixture.SetupMesh();
        ReactionTests::Floor(Fixture);
        Entry.Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Deaths/Montages/AM_Faceless_Collapse"));
        if (!TestNotNull(TEXT("Authored collapse montage exists"), Entry.Montage.Get()))
            return false;
        Entry.bUseRagdoll = bUseRagdoll;
        Entry.bTransferMomentumOnRagdoll = false;
        Fixture.Config->GenericIncapacitationReactions.Add(Entry);
        FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"))->SetPropertyValue_InContainer(Fixture.Character->GetVitalsComponent(), true);
        Fixture.Character->GetCharacterMovement()->Velocity = FVector(200,0,0);
        Fixture.Character->GetVitalsComponent()->Incapacitate();
        FReplicatedCharacterBodyState& State = ReactionTests::BodyState(Fixture.Character);
        TestEqual(TEXT("Selected ragdoll option propagates"), State.Selection.bUseRagdoll, bUseRagdoll);
        TestFalse(TEXT("Selected momentum option propagates"), State.Selection.bTransferMomentumOnRagdoll);
        if (!bUseRagdoll)
            TestEqual(TEXT("Animation-only waits for montage end"), State.RagdollDelay, Entry.Montage->GetPlayLength() / Entry.Montage->RateScale);
        Fixture.Character->GetMesh()->AddWorldRotation(FRotator(0,10,0));
        Fixture.Character->GetMesh()->AddWorldOffset(FVector(10,0,0));
        State.PhaseStartTime -= 10;
        Fixture.Character->Tick(0.1f);
        if (bUseRagdoll)
        {
            TestEqual(TEXT("Momentum-off still enters ragdoll"), State.Phase, ECharacterBodyPhase::Ragdoll);
            TestFalse(TEXT("Physics bodies captured"), State.Bodies.IsEmpty());
            for (const FCharacterPhysicsBodyPose& Body : State.Bodies)
            {
                TestTrue(TEXT("No inherited linear velocity"), Body.LinearVelocity.IsNearlyZero());
                TestTrue(TEXT("No inherited angular velocity"), Body.AngularVelocity.IsNearlyZero());
            }
        }
        else
        {
            TestEqual(TEXT("Animation-only settles without physics"), State.Phase, ECharacterBodyPhase::Settled);
            TestTrue(TEXT("No ragdoll body replication"), State.Bodies.IsEmpty());
            TestFalse(TEXT("Mesh does not simulate"), Fixture.Character->GetMesh()->IsSimulatingPhysics(TEXT("b_Hip")));
            TestTrue(TEXT("Final animation pose held"), Fixture.Character->GetMesh()->bPauseAnims);
            Fixture.Character->Tick(1);
            TestEqual(TEXT("Animation-only stays settled"), State.Phase, ECharacterBodyPhase::Settled);
            TestTrue(TEXT("Animation-only incapacitation can recover"), Fixture.Character->GetVitalsComponent()->Revive());
        }
    }
    return true;
}

#endif

