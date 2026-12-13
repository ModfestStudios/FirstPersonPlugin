#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Characters/FirstPersonCharacter.h"
#include "AI/FirstPersonAIController.h"
#include "AI/TargetEvaluationProfile.h"
#include "AI/ThreatEvaluationProfile.h"
#include "AI/SensesEvaluationProfile.h"
#include "AI/Tasks/BTTask_SetTarget.h"
#include "AI/Tasks/BTTask_ClearTarget.h"
#include "AI/Tasks/BTTask_SetVitals.h"
#include "AI/Services/BTService_EvaluateThreats.h"
#include "AI/Decorators/BTDecorator_CheckVitals.h"
#include "AI/Decorators/BTDecorator_HasTarget.h"
#include "AI/Decorators/BTDecorator_IsTargetDead.h"
#include "AI/Decorators/BTDecorator_HasThreat.h"
#include "AI/Decorators/BTDecorator_CheckEvaluation.h"
#include "Components/BehaviorComponent.h"
#include "Components/SensesComponent.h"
#include "Components/VitalsComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Subsystems/AIBehaviorSubsystem.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "UObject/UnrealType.h"
#include <limits>

namespace AIFoundationTests
{
struct FFixture
{
    UWorld* World;
    AFirstPersonCharacter* Pawn;
    AFirstPersonAIController* Controller;
    UBehaviorComponent* Behavior;
    USensesComponent* Senses;
    USensesEvaluationProfile* SenseProfile;
    UTargetEvaluationProfile* TargetProfile;
    UThreatEvaluationProfile* ThreatProfile;

    FFixture()
    {
        const UWorld::InitializationValues Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(true).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        Pawn = Spawn(0);
        Controller = World->SpawnActor<AFirstPersonAIController>();
        Controller->Possess(Pawn);
        Behavior = Pawn->GetBehaviorComponent();
        Senses = Pawn->GetSensesComponent();
        SenseProfile = NewObject<USensesEvaluationProfile>();
        SenseProfile->VisualDetectionDelayRange = FVector2D::ZeroVector;
        TargetProfile = NewObject<UTargetEvaluationProfile>();
        ThreatProfile = NewObject<UThreatEvaluationProfile>();
        ThreatProfile->bEvaluateDistance = true;
        ThreatProfile->DistanceScore.GetRichCurve()->AddKey(0, 0);
        ThreatProfile->DistanceScore.GetRichCurve()->AddKey(2400, 100);
    }
    ~FFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }
    AFirstPersonCharacter* Spawn(float X)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AFirstPersonCharacter* Actor = World->SpawnActor<AFirstPersonCharacter>(FVector(X, 0, 0), FRotator::ZeroRotator, Params);
        TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);

        // Scoring fixtures line actors up; keep them from occluding each other.
        for (UPrimitiveComponent* Primitive : Primitives)
            Primitive->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

        World->GetSubsystem<UAIBehaviorSubsystem>()->RegisterActor(Actor);
        return Actor;
    }
    void Evaluate()
    {
        Senses->EvaluateSenses(SenseProfile, 0.1f);
        Behavior->EvaluateTargets(TargetProfile, 0.1f);
        Behavior->EvaluateThreats(ThreatProfile, 0.1f);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISetVitalsTest, "FirstPerson.AI.SetVitals", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISetVitalsTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetVitals* Task = NewObject<UBTTask_SetVitals>();
    UVitalsComponent* Vitals = F.Pawn->GetVitalsComponent();
    TArray<FStomachContent>& Contents = *FindFProperty<FArrayProperty>(UVitalsComponent::StaticClass(), TEXT("StomachContent"))->ContainerPtrToValuePtr<TArray<FStomachContent>>(Vitals);
    FCharacterVitalsState* State = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("VitalsState"))->ContainerPtrToValuePtr<FCharacterVitalsState>(Vitals);
    FStomachContent Food;
    float ReadValue = 0.0f;
    const auto Set = [&](ESetVitalType Vital, float Value)
    {
        Task->Vital = Vital;
        Task->Value = Value;
        return Task->ExecuteTask(*BT, nullptr);
    };

    BT->RegisterComponent();
    TestFalse(TEXT("Exact mode defaults on"), Task->bRandomizeValue);
    TestEqual(TEXT("Fullness cannot precede initialization"), Set(ESetVitalType::StomachFullness, 500), EBTNodeResult::Failed);
    F.Pawn->DispatchBeginPlay();
    TestEqual(TEXT("Energy task succeeds"), Set(ESetVitalType::Energy, 3500), EBTNodeResult::Succeeded);
    Vitals->TryGetVitalValue(EVitalType::Energy, false, ReadValue);
    TestEqual(TEXT("Energy uses raw units"), ReadValue, 3500.0f);
    Set(ESetVitalType::Health, 50);
    TestEqual(TEXT("Health applies through setter"), Vitals->GetHealth(), 50.0f);
    Set(ESetVitalType::Health, 500);
    TestEqual(TEXT("Health clamps at maximum"), Vitals->GetHealth(), Vitals->GetMaxHealth());
    Set(ESetVitalType::Hydration, 2500);
    Vitals->TryGetVitalValue(EVitalType::Hydration, false, ReadValue);
    TestEqual(TEXT("Hydration uses raw units"), ReadValue, 2500.0f);
    Set(ESetVitalType::Fatigue, 150);
    Vitals->TryGetVitalValue(EVitalType::Fatigue, false, ReadValue);
    TestEqual(TEXT("Fatigue clamps at 100"), ReadValue, 100.0f);
    Set(ESetVitalType::Temperature, 38.5f);
    Vitals->TryGetVitalValue(EVitalType::Temperature, false, ReadValue);
    TestEqual(TEXT("Temperature retains decimals"), ReadValue, 38.5f);
    Set(ESetVitalType::ReserveStamina, 30);
    Set(ESetVitalType::Stamina, 80);
    TestEqual(TEXT("Stamina respects reserve"), Vitals->GetCurrentStamina(), 30.0f);
    Set(ESetVitalType::ReserveStamina, 100);
    Set(ESetVitalType::Stamina, 80);
    TestEqual(TEXT("Stamina can be restored after reserve"), Vitals->GetCurrentStamina(), 80.0f);
    Set(ESetVitalType::StomachFullness, 500);
    Food.RemainingVolume = 200;
    Food.RemainingCalories = 400;
    Food.RemainingWater = 100;
    TestTrue(TEXT("Food still fits after synthetic fullness"), Vitals->AddStomachContent(Food));
    Set(ESetVitalType::StomachFullness, 600);
    TestEqual(TEXT("Fullness setter sets total, not extra volume"), Vitals->GetStomachFullness(), 600.0f);
    TestEqual(TEXT("Synthetic fullness adjusts around food"), FindFProperty<FFloatProperty>(UVitalsComponent::StaticClass(), TEXT("InitialStomachFullness"))->GetPropertyValue_InContainer(Vitals), 400.0f);
    Set(ESetVitalType::StomachFullness, 0);
    TestEqual(TEXT("Real food cannot be erased by fullness setter"), Vitals->GetStomachFullness(), 200.0f);
    TestEqual(TEXT("Food calories preserved"), Contents[0].RemainingCalories, 400.0f);
    Task->Vital = ESetVitalType::Temperature;
    Task->bRandomizeValue = true;
    Task->ValueRange = FVector2D(39, 37);

    for (int32 Index = 0; Index < 32; ++Index)
    {
        TestEqual(TEXT("Random range succeeds"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
        Vitals->TryGetVitalValue(EVitalType::Temperature, false, ReadValue);
        TestTrue(TEXT("Reversed range is reordered"), ReadValue >= 37 && ReadValue <= 39);
    }

    Task->ValueRange = FVector2D(38.25, 38.25);
    Task->ExecuteTask(*BT, nullptr);
    Vitals->TryGetVitalValue(EVitalType::Temperature, false, ReadValue);
    TestEqual(TEXT("Equal endpoints give exact value"), ReadValue, 38.25f);
    Task->ValueRange.X = std::numeric_limits<double>::quiet_NaN();
    TestEqual(TEXT("Nonfinite range rejected"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    Task->bRandomizeValue = false;
    TestEqual(TEXT("Invalid inactive range ignored"), Set(ESetVitalType::Energy, 1234), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Nonfinite exact value rejected"), Set(ESetVitalType::Energy, std::numeric_limits<float>::quiet_NaN()), EBTNodeResult::Failed);
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    TestEqual(TEXT("Client pawn cannot mutate vitals"), Set(ESetVitalType::Energy, 10), EBTNodeResult::Failed);
    F.Pawn->SetRole(ROLE_Authority);
    Vitals->TryGetVitalValue(EVitalType::Energy, false, ReadValue);
    TestEqual(TEXT("Rejected assignments preserve energy"), ReadValue, 1234.0f);
    State->LifeState = ECharacterLifeState::Incapacitated;
    TestEqual(TEXT("Health task cannot revive incapacitated owner"), Set(ESetVitalType::Health, 100), EBTNodeResult::Failed);
    State->LifeState = ECharacterLifeState::Dead;
    TestEqual(TEXT("Dead owner cannot be restored through task"), Set(ESetVitalType::Health, 100), EBTNodeResult::Failed);
    F.Controller->UnPossess();
    TestEqual(TEXT("Missing pawn fails"), Set(ESetVitalType::Energy, 100), EBTNodeResult::Failed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIProfileLifeStateFiltersTest, "FirstPerson.AI.ProfileLifeStateFilters", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIProfileLifeStateFiltersTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Target = F.Spawn(100);
    UVitalsComponent* Vitals = Target->GetVitalsComponent();
    FCharacterVitalsState* State = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("VitalsState"))->ContainerPtrToValuePtr<FCharacterVitalsState>(Vitals);
    FActorEvaluation Evaluation;

    TestFalse(TEXT("Senses defaults exclude incapacitated and dead"), F.SenseProfile->bScoreIncapacitated || F.SenseProfile->bScoreDead);
    TestFalse(TEXT("Threat defaults exclude incapacitated and dead"), F.ThreatProfile->bScoreIncapacitated || F.ThreatProfile->bScoreDead);
    TestFalse(TEXT("Target defaults exclude incapacitated and dead"), F.TargetProfile->bScoreIncapacitated || F.TargetProfile->bScoreDead);
    F.Behavior->bRequireObservedAlive = false;
    F.Controller->SetTarget(Target);
    F.Behavior->RecordDamage(nullptr, Target, 10.0f);

    for (ECharacterLifeState LifeState : { ECharacterLifeState::Alive, ECharacterLifeState::Incapacitated, ECharacterLifeState::Dead })
    {
        State->LifeState = LifeState;

        for (int32 Mask = 0; Mask < 4; ++Mask)
        {
            const bool bIncapacitated = (Mask & 1) != 0;
            const bool bDead = (Mask & 2) != 0;
            const bool bExpected = LifeState == ECharacterLifeState::Alive || (LifeState == ECharacterLifeState::Incapacitated && bIncapacitated) || (LifeState == ECharacterLifeState::Dead && bDead);

            F.SenseProfile->bScoreIncapacitated = bIncapacitated;
            F.SenseProfile->bScoreDead = bDead;
            F.ThreatProfile->bScoreIncapacitated = true;
            F.ThreatProfile->bScoreDead = true;
            F.TargetProfile->bScoreIncapacitated = true;
            F.TargetProfile->bScoreDead = true;
            F.Evaluate();
            TestEqual(TEXT("Senses filter controls detected pool"), F.Senses->GetDetectedActors().Contains(Target), bExpected);
            TestEqual(TEXT("Senses filter gates downstream threats"), F.Behavior->GetThreats().Contains(Target), bExpected);
            TestEqual(TEXT("Senses filter gates downstream targets"), !F.Behavior->GetRankedTargets().IsEmpty(), bExpected);

            F.SenseProfile->bScoreIncapacitated = true;
            F.SenseProfile->bScoreDead = true;
            F.ThreatProfile->bScoreIncapacitated = bIncapacitated;
            F.ThreatProfile->bScoreDead = bDead;
            F.Evaluate();
            TestEqual(TEXT("Threat filter applies independently"), F.Behavior->GetThreats().Contains(Target), bExpected);
            TestFalse(TEXT("Threat filtering preserves target scoring"), F.Behavior->GetRankedTargets().IsEmpty());

            F.ThreatProfile->bScoreIncapacitated = true;
            F.ThreatProfile->bScoreDead = true;
            F.TargetProfile->bScoreIncapacitated = bIncapacitated;
            F.TargetProfile->bScoreDead = bDead;
            F.Evaluate();
            TestEqual(TEXT("Target filter applies independently"), !F.Behavior->GetRankedTargets().IsEmpty(), bExpected);
            TestTrue(TEXT("Target filtering preserves threat scoring"), F.Behavior->GetThreats().Contains(Target));
            TestEqual(TEXT("Observation distinguishes life states"), F.Senses->GetActorEvaluation(Target).ObservedLifeState, LifeState);
            TestTrue(TEXT("Evaluation filters never clear Current Target"), F.Controller->GetTarget() == Target);
        }
    }

    F.Behavior->bRequireObservedAlive = true;
    F.Evaluate();
    TestTrue(TEXT("Behavior alive requirement still excludes allowed dead targets"), F.Behavior->GetRankedTargets().IsEmpty());
    F.Behavior->bRequireObservedAlive = false;
    F.ThreatProfile->bScoreDead = false;
    F.TargetProfile->bScoreDead = false;
    F.Evaluate();
    TestTrue(TEXT("Damage history remains available"), F.Behavior->GetEvaluation(Target, Evaluation));
    TestEqual(TEXT("Filtering preserves accumulated damage"), Evaluation.TotalAccumulatedDamage, 10.0f);
    TestTrue(TEXT("Filtered threat score is invalidated immediately"), Evaluation.Threat.EvaluatedAt < 0);
    TestTrue(TEXT("Filtered target score is invalidated immediately"), Evaluation.TargetPriority.EvaluatedAt < 0);

    // An unseen life-state change must not leak into profile scoring.
    State->LifeState = ECharacterLifeState::Alive;
    F.Evaluate();
    State->LifeState = ECharacterLifeState::Dead;
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    F.Behavior->EvaluateThreats(F.ThreatProfile, 0.1f);
    TestFalse(TEXT("Targets use observed life state until senses refresh"), F.Behavior->GetRankedTargets().IsEmpty());
    TestTrue(TEXT("Threats use observed life state until senses refresh"), F.Behavior->GetThreats().Contains(Target));
    F.Evaluate();
    TestTrue(TEXT("Fresh death observation filters targets"), F.Behavior->GetRankedTargets().IsEmpty());
    TestFalse(TEXT("Fresh death observation filters threats"), F.Behavior->GetThreats().Contains(Target));
    State->LifeState = ECharacterLifeState::Alive;
    F.SenseProfile->bScoreDead = false;
    F.Evaluate();
    TestTrue(TEXT("Recovery restores detection"), F.Senses->GetDetectedActors().Contains(Target));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIIsTargetDeadTest, "FirstPerson.AI.IsTargetDead", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIIsTargetDeadTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTDecorator_IsTargetDead* Decorator = NewObject<UBTDecorator_IsTargetDead>();
    AFirstPersonCharacter* Target = F.Spawn(100);
    AActor* WithoutVitals = F.World->SpawnActor<AActor>();
    UVitalsComponent* Vitals = Target->FindComponentByClass<UVitalsComponent>();
    FCharacterVitalsState* State = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("VitalsState"))->ContainerPtrToValuePtr<FCharacterVitalsState>(Vitals);
    TArray<FString> Values;

    BT->RegisterComponent();
    TestEqual(TEXT("Default includes incapacitated and dead"), Decorator->Check, ETargetLifeStateCheck::IsIncapacitatedOrDead);
    TestFalse(TEXT("No current target fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    F.Controller->SetTarget(WithoutVitals);
    TestFalse(TEXT("Target without vitals fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    F.Controller->SetTarget(Target);
    TestFalse(TEXT("Living target fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    State->LifeState = ECharacterLifeState::Incapacitated;
    TestTrue(TEXT("Default includes incapacitated target"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    State->LifeState = ECharacterLifeState::Dead;
    TestTrue(TEXT("Dead current target passes"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, Values);
    TestTrue(TEXT("Runtime description reports death"), !Values.IsEmpty() && Values.Last().Contains(TEXT("Dead")));
    TestTrue(TEXT("Checking death preserves current target"), F.Controller->GetTarget() == Target);

    for (ETargetLifeStateCheck Check : { ETargetLifeStateCheck::IsAlive, ETargetLifeStateCheck::IsIncapacitated, ETargetLifeStateCheck::IsIncapacitatedOrDead, ETargetLifeStateCheck::IsDead })
    {
        Decorator->Check = Check;
        F.Controller->SetTarget(nullptr);
        TestFalse(TEXT("Every check fails without target"), Decorator->CalculateRawConditionValue(*BT, nullptr));
        F.Controller->SetTarget(WithoutVitals);
        TestFalse(TEXT("Every check requires vitals"), Decorator->CalculateRawConditionValue(*BT, nullptr));
        F.Controller->SetTarget(Target);

        for (ECharacterLifeState LifeState : { ECharacterLifeState::Alive, ECharacterLifeState::Incapacitated, ECharacterLifeState::Dead })
        {
            const bool bExpected = (Check == ETargetLifeStateCheck::IsAlive && LifeState == ECharacterLifeState::Alive) || (Check == ETargetLifeStateCheck::IsIncapacitated && LifeState == ECharacterLifeState::Incapacitated) || (Check == ETargetLifeStateCheck::IsIncapacitatedOrDead && LifeState != ECharacterLifeState::Alive) || (Check == ETargetLifeStateCheck::IsDead && LifeState == ECharacterLifeState::Dead);

            State->LifeState = LifeState;
            TestEqual(FString::Printf(TEXT("Check %d against life state %d"), static_cast<int32>(Check), static_cast<int32>(LifeState)), Decorator->CalculateRawConditionValue(*BT, nullptr), bExpected);
        }

        TestTrue(TEXT("Description shows selected check"), Decorator->GetStaticDescription().Contains(StaticEnum<ETargetLifeStateCheck>()->GetDisplayNameTextByValue(static_cast<int64>(Check)).ToString()));
    }

    F.Controller->SetTarget(WithoutVitals);
    TestFalse(TEXT("Old dead target does not affect replacement"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    F.Controller->SetTarget(Target);
    Target->Destroy();
    TestFalse(TEXT("Destroyed target fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIHasTargetChecksTest, "FirstPerson.AI.HasTargetChecks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIHasTargetChecksTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Actor = F.Spawn(100);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTDecorator_HasTarget* Decorator = NewObject<UBTDecorator_HasTarget>();
    FBoolProperty* LegacyCheck = FindFProperty<FBoolProperty>(UBTDecorator_HasTarget::StaticClass(), TEXT("bCheckCurrentTarget"));
    TArray<FString> Values;
    const auto CheckModes = [&](bool bCurrent, bool bEvaluated)
    {
        Decorator->Check = ETargetCheckType::CurrentTarget;
        TestEqual(TEXT("Current target mode"), Decorator->CalculateRawConditionValue(*BT, nullptr), bCurrent);
        Decorator->Check = ETargetCheckType::CurrentOrEvaluated;
        TestEqual(TEXT("Current or evaluated mode"), Decorator->CalculateRawConditionValue(*BT, nullptr), bCurrent || bEvaluated);
        Decorator->Check = ETargetCheckType::AnyEvaluatedTarget;
        TestEqual(TEXT("Any evaluated target mode"), Decorator->CalculateRawConditionValue(*BT, nullptr), bEvaluated);
    };

    BT->RegisterComponent();
    TestEqual(TEXT("Default remains current target"), Decorator->Check, ETargetCheckType::CurrentTarget);
    CheckModes(false, false);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    CheckModes(false, false);
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    CheckModes(false, true);
    TestNull(TEXT("Checks never assign a target"), F.Controller->GetTarget());
    F.Controller->SetTarget(Actor);
    CheckModes(true, true);
    Decorator->Check = ETargetCheckType::CurrentOrEvaluated;
    Decorator->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, Values);
    TestEqual(TEXT("Either mode describes both sources"), Values.Num(), 2);
    TestTrue(TEXT("Description uses dropdown wording"), Decorator->GetStaticDescription().Contains(TEXT("Current or Evaluated")));
    F.Behavior->SetRelationship(Actor, EActorRelationship::Friendly);
    CheckModes(true, false);
    F.Controller->SetTarget(nullptr);
    CheckModes(false, false);
    F.Behavior->SetRelationship(Actor, EActorRelationship::Enemy);
    F.Evaluate();
    CheckModes(false, true);

    for (int32 Index = 0; Index < 40; ++Index)
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);

    CheckModes(false, false);
    F.Evaluate();
    F.Controller->SetTarget(Actor);
    Actor->Destroy();
    CheckModes(false, false);
    Decorator->Check = static_cast<ETargetCheckType>(255);
    TestFalse(TEXT("Invalid check fails closed"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    F.Controller->UnPossess();
    F.Controller->SetTarget(nullptr);
    CheckModes(false, false);
    Decorator->Check = ETargetCheckType::CurrentTarget;
    LegacyCheck->SetPropertyValue_InContainer(Decorator, false);
    Decorator->PostLoad();
    TestEqual(TEXT("Legacy unchecked migrates to evaluated"), Decorator->Check, ETargetCheckType::AnyEvaluatedTarget);
    Decorator->Check = ETargetCheckType::CurrentTarget;
    Decorator->PostLoad();
    TestEqual(TEXT("Migration does not override later current choice"), Decorator->Check, ETargetCheckType::CurrentTarget);
    Decorator->Check = ETargetCheckType::CurrentOrEvaluated;
    Decorator->PostLoad();
    TestEqual(TEXT("New either choice survives loading"), Decorator->Check, ETargetCheckType::CurrentOrEvaluated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIScoringTest, "FirstPerson.AI.ScoringAndSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIScoringTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Near = F.Spawn(150);
    AFirstPersonCharacter* Wounded = F.Spawn(800);
    AFirstPersonCharacter* Far = F.Spawn(1500);
    FActorEvaluation Evaluation;

    Wounded->GetVitalsComponent()->SetHealth(10);
    F.Evaluate();
    TestEqual(TEXT("All observed actors ranked"), F.Behavior->GetRankedTargets().Num(), 3);
    TestEqual(TEXT("Default distance profile prefers near"), F.Behavior->SelectTarget(ESetTargetType::HighestScored), static_cast<AActor*>(Near));
    TestEqual(TEXT("Highest threat updates running score"), F.Behavior->GetHighestThreat(), static_cast<AActor*>(Far));
    TestEqual(TEXT("Lowest threat updates running score"), F.Behavior->GetLowestThreat(), static_cast<AActor*>(Near));
    TestEqual(TEXT("Closest uses distance, not threat curve"), F.Behavior->GetClosestThreat(), static_cast<AActor*>(Near));
    F.ThreatProfile->DistanceScore.GetRichCurve()->Reset();
    F.ThreatProfile->DistanceScore.GetRichCurve()->AddKey(0, 100);
    F.ThreatProfile->DistanceScore.GetRichCurve()->AddKey(2400, 0);
    F.Behavior->EvaluateThreats(F.ThreatProfile, 0.1f);
    TestEqual(TEXT("Inverse curve highest"), F.Behavior->GetHighestThreat(), static_cast<AActor*>(Near));
    TestEqual(TEXT("Inverse curve lowest"), F.Behavior->GetLowestThreat(), static_cast<AActor*>(Far));
    TestEqual(TEXT("Inverse curve still physically closest"), F.Behavior->GetClosestThreat(), static_cast<AActor*>(Near));
    F.TargetProfile->ObservedHealth.bEnabled = true;
    F.TargetProfile->ObservedHealth.Weight = 10;
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    TestEqual(TEXT("Weight change favors wounded"), F.Behavior->SelectTarget(ESetTargetType::HighestScored), static_cast<AActor*>(Wounded));
    TestEqual(TEXT("Commitment preserves preferred independently of raw score"), F.Behavior->GetPreferredTarget(), static_cast<AActor*>(Near));
    F.Behavior->MinimumTargetCommitment = 0;
    F.Behavior->TargetSwitchMargin = 100;
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    TestEqual(TEXT("Margin prevents a switch"), F.Behavior->GetPreferredTarget(), static_cast<AActor*>(Near));
    F.Behavior->TargetSwitchMargin = 0;
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    TestEqual(TEXT("Preferred can switch"), F.Behavior->GetPreferredTarget(), static_cast<AActor*>(Wounded));
    F.Behavior->GetEvaluation(Wounded, Evaluation);
    TestTrue(TEXT("Breakdown is inspectable"), Evaluation.TargetPriority.Health > Evaluation.TargetPriority.Distance);
    F.Behavior->SetRelationship(Wounded, EActorRelationship::Friendly);
    TestNotEqual(TEXT("Friend excluded immediately"), F.Behavior->SelectTarget(ESetTargetType::HighestScored), static_cast<AActor*>(Wounded));
    F.TargetProfile->Distance.bEnabled = false;
    F.TargetProfile->ObservedHealth.bEnabled = false;
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    AActor* ExpectedTie = Near->GetPathName() < Far->GetPathName() ? Near : Far;
    TestEqual(TEXT("Ties use stable actor path"), F.Behavior->SelectTarget(ESetTargetType::HighestScored), ExpectedTie);
    F.ThreatProfile->bEvaluateDistance = false;
    F.Behavior->EvaluateThreats(F.ThreatProfile, 0.1f);
    F.Behavior->GetEvaluation(Near, Evaluation);
    TestEqual(TEXT("Disabled factor clears old threat contribution"), Evaluation.Threat.Distance, 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITargetRetentionTest, "FirstPerson.AI.CurrentTargetRetention", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAITargetRetentionTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Target = F.Spawn(100);
    AFirstPersonCharacter* Replacement = F.Spawn(5000);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetTarget* Select = NewObject<UBTTask_SetTarget>();
    UBTTask_ClearTarget* Clear = NewObject<UBTTask_ClearTarget>();
    UBlackboardData* Data = NewObject<UBlackboardData>();
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBlackboardComponent* Blackboard = nullptr;
    FBlackboardEntry Entry;
    const auto Advance = [&](float Seconds)
    {
        float Remaining = Seconds;

        // World settings clamp large frame deltas; advance in exact, ordinary-sized steps.
        while (Remaining > 0.0f)
        {
            const float Step = FMath::Min(Remaining, 0.125f);

            F.World->Tick(LEVELTICK_TimeOnly, Step);
            F.Behavior->TickComponent(Step, LEVELTICK_All, nullptr);
            F.Controller->Tick(Step);
            Remaining -= Step;
        }
    };

    Entry.EntryName = TEXT("Target");
    Entry.KeyType = NewObject<UBlackboardKeyType_Object>(Data);
    Cast<UBlackboardKeyType_Object>(Entry.KeyType)->BaseClass = AActor::StaticClass();
    Data->Keys.Add(Entry);

    Entry.EntryName = TEXT("SavedTarget");
    Data->Keys.Add(Entry);
    Tree->BlackboardAsset = Data;

    if (!TestTrue(TEXT("Retention Blackboard initialized"), F.Controller->UseBlackboard(Data, Blackboard)))
        return false;

    BT->RegisterComponent();
    F.Behavior->TargetLostTimeout = 2.0f;
    F.Behavior->EvaluationLifetime = 0.1f;
    F.Evaluate();
    F.Controller->SetTargetOutputKey(TEXT("Target"));
    F.Controller->SetTarget(Target);
    F.Controller->Tick(0.0f);
    Advance(0.75f);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.75f);
    F.Controller->Tick(0.75f);
    TestTrue(TEXT("Expired scores leave selection pool"), F.Behavior->GetRankedTargets().IsEmpty());
    TestEqual(TEXT("Fresh sensing retains target without fresh scores"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    Select->Selection.Method = ESetTargetType::HighestScored;
    Select->Selection.Subtype = ESetTargetSubtype::Target;
    TestEqual(TEXT("No candidates fails selection"), Select->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Failed selection retains current target"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    TestEqual(TEXT("Failed selection retains output value"), Blackboard->GetValueAsObject(TEXT("Target")), static_cast<UObject*>(Target));
    Target->SetActorLocation(FVector(5000, 0, 0));
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    Advance(1.0f);
    TestEqual(TEXT("Brief loss retains target"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    F.Senses->RecordActorSensed(Target);
    TestFalse(TEXT("Nonvisual stimulus does not fake vision"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    Advance(1.5f);
    TestEqual(TEXT("Any new stimulus resets timeout"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    Advance(0.5f);
    TestNull(TEXT("Continuous unsensed interval expires target at boundary"), F.Controller->GetTarget());
    TestNull(TEXT("Timeout still clears bound output after failed selection"), Blackboard->GetValueAsObject(TEXT("Target")));

    F.Controller->SetTarget(Target);
    F.Controller->Tick(0.0f);
    TestEqual(TEXT("Clear Target task succeeds"), Clear->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestNull(TEXT("Explicit task clears immediately"), F.Controller->GetTarget());
    TestEqual(TEXT("Unchecked clear preserves Blackboard"), Blackboard->GetValueAsObject(TEXT("Target")), static_cast<UObject*>(Target));
    TestFalse(TEXT("Clear Blackboard defaults off"), Clear->bClearBlackboardKey);
    F.Controller->SetTargetOutputKey(TEXT("Target"));
    F.Controller->SetTarget(Target);
    Clear->bClearBlackboardKey = true;
    TestEqual(TEXT("Missing selected key fails without mutation"), Clear->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Invalid key preserves Current Target"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    TestEqual(TEXT("Invalid key preserves bound output"), Blackboard->GetValueAsObject(TEXT("Target")), static_cast<UObject*>(Target));
    Clear->BlackboardKey.SelectedKeyName = TEXT("SavedTarget");
    Clear->InitializeFromAsset(*Tree);
    Blackboard->SetValueAsObject(TEXT("SavedTarget"), Replacement);
    TestEqual(TEXT("Checked clear succeeds"), Clear->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestNull(TEXT("Checked clear removes Current Target"), F.Controller->GetTarget());
    TestNull(TEXT("Checked clear removes selected key"), Blackboard->GetValueAsObject(TEXT("SavedTarget")));
    TestEqual(TEXT("Checked clear preserves different previously bound key"), Blackboard->GetValueAsObject(TEXT("Target")), static_cast<UObject*>(Target));
    F.Controller->Tick(0.0f);
    F.Controller->SetTargetOutputKey(TEXT("Target"));
    F.Controller->SetTarget(Target);
    F.Controller->Tick(0.0f);
    Advance(1.5f);
    F.Controller->SetTarget(Replacement);
    F.Controller->Tick(0.0f);
    Advance(1.0f);
    TestEqual(TEXT("Replacement receives its own grace period"), F.Controller->GetTarget(), static_cast<AActor*>(Replacement));
    Replacement->Destroy();
    F.Controller->Tick(0.0f);
    TestNull(TEXT("Destroyed target clears without waiting for timeout"), F.Controller->GetTarget());
    TestNull(TEXT("Destroyed target clears output"), Blackboard->GetValueAsObject(TEXT("Target")));

    F.Controller->SetTarget(Target);
    F.Controller->Tick(0.0f);
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    F.Controller->SetRole(ROLE_SimulatedProxy);
    Advance(3.0f);
    F.Senses->RecordActorSensed(Target);
    TestEqual(TEXT("Client cannot clear target task"), Clear->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Client retention does not mutate target"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    F.Pawn->SetRole(ROLE_Authority);
    F.Controller->SetRole(ROLE_Authority);
    F.Controller->Tick(0.0f);
    TestNull(TEXT("Client stimulus cannot refresh server timeout"), F.Controller->GetTarget());

    F.Controller->SetTarget(Target);

    for (int32 Index = 0; Index < 24; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.125f);
        F.Behavior->TickComponent(0.125f, LEVELTICK_All, nullptr);
        F.Behavior->EvaluateTargets(F.TargetProfile, 0.125f);
        F.Behavior->EvaluateThreats(F.ThreatProfile, 0.125f);
    }

    TestEqual(TEXT("Evaluations never clear current target even after timeout"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    F.Controller->Tick(0.0f);
    TestNull(TEXT("Only controller retention expires the target"), F.Controller->GetTarget());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIKnowledgeTest, "FirstPerson.AI.KnowledgeExpiryAndAuthority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIKnowledgeTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Actor = F.Spawn(100);
    FActorEvaluation Evaluation;

    F.Evaluate();
    F.Controller->SetTarget(Actor);
    Actor->SetActorLocation(FVector(5000, 0, 0));
    Actor->GetVitalsComponent()->SetHealth(5);
    F.Behavior->EvaluateTargets(F.TargetProfile, 0.1f);
    F.Behavior->GetEvaluation(Actor, Evaluation);
    TestEqual(TEXT("Scoring does not read live hidden position"), Evaluation.DistanceCm, 100.0f);
    TestEqual(TEXT("Scoring does not read live unobserved health"), F.Senses->GetActorEvaluation(Actor).ObservedHealthFraction, 1.0f);
    F.Evaluate();
    TestTrue(TEXT("Lost actor leaves active pool"), F.Behavior->GetRankedTargets().IsEmpty());
    TestEqual(TEXT("Sight loss retains current target during grace period"), F.Controller->GetTarget(), static_cast<AActor*>(Actor));
    Actor->SetActorLocation(FVector(100, 0, 0));
    F.Evaluate();
    TestNotNull(TEXT("Reacquisition works"), F.Behavior->GetPreferredTarget());
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    F.Behavior->EvaluateTargets(nullptr, 0.1f);
    TestNotNull(TEXT("Client evaluation cannot mutate pool"), F.Behavior->GetPreferredTarget());
    F.Pawn->SetRole(ROLE_Authority);
    for (int32 Index = 0; Index < 40; ++Index)
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    TestNull(TEXT("Stopped services cannot leave selectable stale scores"), F.Behavior->GetPreferredTarget());
    F.Evaluate();
    Actor->Destroy();
    TestNull(TEXT("Destroyed actor cannot be selected"), F.Behavior->SelectTarget(ESetTargetType::HighestScored));
    F.Behavior->EvaluateTargets(nullptr, 0.1f);
    TestTrue(TEXT("Missing profile clears target results"), F.Behavior->GetRankedTargets().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAINeedsTest, "FirstPerson.AI.NeedsMotivationAndVitalsConditions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAINeedsTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UVitalsComponent* Vitals = F.Pawn->GetVitalsComponent();
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTDecorator_CheckVitals* Hunger = NewObject<UBTDecorator_CheckVitals>();
    UBTDecorator_CheckVitals* Hydration = NewObject<UBTDecorator_CheckVitals>();
    UBTDecorator_CheckVitals* Temperature = NewObject<UBTDecorator_CheckVitals>();
    float Value = 0;

    BT->RegisterComponent();
    F.Behavior->NeedMotivations.Add(FNeedMotivationRule());
    F.Behavior->RequiredTargetMotivation = "SeekingFood";
    F.Spawn(200);
    F.Evaluate();
    TestNull(TEXT("No motivation, no preferred target"), F.Behavior->GetPreferredTarget());
    TestNotNull(TEXT("Raw score is independent of motivation"), F.Behavior->SelectTarget(ESetTargetType::HighestScored));
    FindFProperty<FFloatProperty>(UVitalsComponent::StaticClass(), TEXT("StomachFullness"))->SetPropertyValue_InContainer(Vitals, 0.0f);
    Vitals->SetNeedValue(EVitalType::Hunger, 60);
    // Use the calculated float boundary so this checks strict comparison, not rounding in the hunger formula.
    F.Behavior->NeedMotivations[0].ActivateWhen.Threshold = Vitals->GetHunger();
    F.Behavior->RefreshMotivations();
    TestFalse(TEXT("Strict enter threshold"), F.Behavior->HasMotivation("SeekingFood"));
    Vitals->SetNeedValue(EVitalType::Hunger, 61);
    F.Evaluate();
    TestTrue(TEXT("Hunger activates motivation"), F.Behavior->HasMotivation("SeekingFood"));
    TestNotNull(TEXT("Motivation enables preference"), F.Behavior->GetPreferredTarget());
    Hydration->Vital = EVitalType::Hydration;
    Hydration->Condition.Threshold = 50;
    Temperature->Vital = EVitalType::Temperature;
    Temperature->Condition.Comparison = EAIComparison::BetweenInclusive;
    Temperature->Condition.Threshold = 36;
    Temperature->Condition.UpperThreshold = 38;
    TestTrue(TEXT("Three independent vital conditions pass"), Hunger->CalculateRawConditionValue(*BT, nullptr) && Hydration->CalculateRawConditionValue(*BT, nullptr) && Temperature->CalculateRawConditionValue(*BT, nullptr));
    Vitals->SetNeedValue(EVitalType::Hydration, 20);
    TestFalse(TEXT("One failed vital blocks combination"), Hunger->CalculateRawConditionValue(*BT, nullptr) && Hydration->CalculateRawConditionValue(*BT, nullptr) && Temperature->CalculateRawConditionValue(*BT, nullptr));
    Vitals->SetNeedValue(EVitalType::Hunger, 50);
    F.Behavior->RefreshMotivations();
    TestTrue(TEXT("Motivation hysteresis"), F.Behavior->HasMotivation("SeekingFood"));
    Vitals->SetNeedValue(EVitalType::Hunger, 39);
    F.Behavior->RefreshMotivations();
    TestFalse(TEXT("Satiation exits motivation"), F.Behavior->HasMotivation("SeekingFood"));
    TestNull(TEXT("Preference getter respects changed motivation immediately"), F.Behavior->GetPreferredTarget());
    Vitals->SetNeedValue(EVitalType::Fatigue, 500);
    Vitals->TryGetVitalValue(EVitalType::Fatigue, false, Value);
    TestEqual(TEXT("Need setter clamps"), Value, 100.0f);
    TestFalse(TEXT("NaN needs rejected"), Vitals->SetNeedValue(EVitalType::Hunger, std::numeric_limits<float>::quiet_NaN()));
    TestFalse(TEXT("Setter cannot mutate unrelated vitals"), Vitals->SetNeedValue(EVitalType::Health, 0));
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client need mutation rejected"), Vitals->SetNeedValue(EVitalType::Hunger, 100));
    F.Pawn->SetRole(ROLE_Authority);
    F.Controller->UnPossess();
    TestFalse(TEXT("Missing pawn fails condition"), Hunger->CalculateRawConditionValue(*BT, nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITaskTest, "FirstPerson.AI.SetTargetTaskAndEvaluationDecorator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAITaskTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Target = F.Spawn(300);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetTarget* Task = NewObject<UBTTask_SetTarget>();
    UBTDecorator_CheckEvaluation* Check = NewObject<UBTDecorator_CheckEvaluation>();
    UBTDecorator_HasTarget* HasTarget = NewObject<UBTDecorator_HasTarget>();

    BT->RegisterComponent();
    F.Evaluate();
    Task->Selection.Subtype = ESetTargetSubtype::Target;
    Task->Selection.Method = ESetTargetType::HighestScored;
    TestEqual(TEXT("Task succeeds on candidate"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Task forwards selection"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    TestTrue(TEXT("Current target condition"), HasTarget->CalculateRawConditionValue(*BT, nullptr));
    Check->Condition.Threshold = 50;
    TestTrue(TEXT("Evaluation threshold"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->Value = EEvaluationValue::DistanceCm;
    Check->Condition.Comparison = EAIComparison::Less;
    Check->Condition.Threshold = 200;
    TestFalse(TEXT("Distance is not score"), Check->CalculateRawConditionValue(*BT, nullptr));
    F.Behavior->EvaluateTargets(nullptr, 0.1f);
    TestEqual(TEXT("Task clean failure without candidates"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Selection failure preserves current target"), F.Controller->GetTarget(), static_cast<AActor*>(Target));
    TestFalse(TEXT("Missing evaluation fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIBlackboardTest, "FirstPerson.AI.BlackboardSelectionAndCleanup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIBlackboardTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Candidate = F.Spawn(200);
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBlackboardData* Data = NewObject<UBlackboardData>(Tree);
    UBlackboardComponent* Blackboard = nullptr;
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetTarget* Task = NewObject<UBTTask_SetTarget>(Tree);
    FBlackboardEntry Entry;

    Entry.EntryName = "Target";
    Entry.KeyType = NewObject<UBlackboardKeyType_Object>(Data);
    Cast<UBlackboardKeyType_Object>(Entry.KeyType)->BaseClass = AActor::StaticClass();
    Data->Keys.Add(Entry);
    Tree->BlackboardAsset = Data;
    TestTrue(TEXT("Controller initializes Blackboard"), F.Controller->UseBlackboard(Data, Blackboard));
    BT->RegisterComponent();
    Task->Selection.Subtype = ESetTargetSubtype::Target;
    Task->Selection.Method = ESetTargetType::HighestScored;
    Task->bCopyTargetToBlackboardKey = true;
    FindFProperty<FStructProperty>(UBTTask_SetTarget::StaticClass(), TEXT("BlackboardKey"))->ContainerPtrToValuePtr<FBlackboardKeySelector>(Task)->SelectedKeyName = "Target";
    Task->InitializeFromAsset(*Tree);
    F.Evaluate();
    TestEqual(TEXT("Scored task writes configured output"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Blackboard receives candidate"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(Candidate));
    Candidate->SetActorLocation(FVector(5000, 0, 0));
    F.Evaluate();
    TestEqual(TEXT("Knowledge loss retains controller during grace period"), F.Controller->GetTarget(), static_cast<AActor*>(Candidate));
    TestEqual(TEXT("Knowledge loss retains bound Blackboard"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(Candidate));
    Task->Selection.Subtype = ESetTargetSubtype::Target;
    Task->Selection.Method = ESetTargetType::BlackboardKey;
    Blackboard->SetValueAsObject("Target", Candidate);
    TestEqual(TEXT("Explicit Blackboard input remains available"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Explicit selection has no hidden scoring requirement"), F.Controller->GetTarget(), static_cast<AActor*>(Candidate));
    TestEqual(TEXT("Input key is preserved when former output becomes input"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(Candidate));
    F.Controller->SetTarget(nullptr);
    TestEqual(TEXT("Input key is not a maintained output binding"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(Candidate));
    Blackboard->SetValueAsObject("Target", F.Pawn);
    TestEqual(TEXT("Self input is rejected"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Rejected input does not write null back"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(F.Pawn));
    Blackboard->ClearValue("Target");
    TestEqual(TEXT("Missing Blackboard input fails"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestNull(TEXT("Missing input clears old current target"), F.Controller->GetTarget());

    Candidate->SetActorLocation(FVector(200, 0, 0));
    F.Evaluate();
    Task->Selection.Method = ESetTargetType::HighestScored;
    Task->bCopyTargetToBlackboardKey = true;
    TestEqual(TEXT("Copy output can be reenabled"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    Blackboard->SetValueAsObject("Target", F.Pawn);
    Task->bCopyTargetToBlackboardKey = false;
    TestEqual(TEXT("Unchecked still selects target"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Unchecked does not clear or overwrite previous output"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(F.Pawn));
    F.Controller->SetTarget(nullptr);
    TestEqual(TEXT("Unchecked detached previous binding"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(F.Pawn));
    Candidate->SetActorLocation(FVector(5000, 0, 0));
    F.Evaluate();
    TestEqual(TEXT("Unchecked failed selection"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("Unchecked failure leaves Blackboard unchanged"), Blackboard->GetValueAsObject("Target"), static_cast<UObject*>(F.Pawn));
    return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIBlackboardEditorTest, "FirstPerson.AI.BlackboardCopyEditorState", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIBlackboardEditorTest::RunTest(const FString& Parameters)
{
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBTTask_SetTarget* Task = NewObject<UBTTask_SetTarget>(Tree);
    FProperty* CopyProperty = FindFProperty<FProperty>(UBTTask_SetTarget::StaticClass(), GET_MEMBER_NAME_CHECKED(UBTTask_SetTarget, bCopyTargetToBlackboardKey));
    FProperty* SelectionProperty = FindFProperty<FProperty>(UBTTask_SetTarget::StaticClass(), GET_MEMBER_NAME_CHECKED(UBTTask_SetTarget, Selection));
    FProperty* MethodProperty = FindFProperty<FProperty>(FTargetSelectionSettings::StaticStruct(), GET_MEMBER_NAME_CHECKED(FTargetSelectionSettings, Method));
    FEditPropertyChain Chain;
    FPropertyChangedEvent Event(MethodProperty, EPropertyChangeType::ValueSet);

    if (!TestNotNull(TEXT("Copy property"), CopyProperty) || !TestNotNull(TEXT("Selection property"), SelectionProperty) || !TestNotNull(TEXT("Method property"), MethodProperty))
        return false;

    Task->Selection.Method = ESetTargetType::HighestScored;
    Task->bCopyTargetToBlackboardKey = true;
    TestTrue(TEXT("Copy editable for ordinary selections"), Task->CanEditChange(CopyProperty));
    Chain.AddTail(SelectionProperty);
    Chain.AddTail(MethodProperty);
    Chain.SetActiveMemberPropertyNode(SelectionProperty);
    Chain.SetActivePropertyNode(MethodProperty);
    Task->Selection.Method = ESetTargetType::BlackboardKey;
    FPropertyChangedChainEvent ChainEvent(Chain, Event);

    Task->PostEditChangeChainProperty(ChainEvent);
    TestFalse(TEXT("Nested method change unchecks copy"), Task->bCopyTargetToBlackboardKey);
    TestFalse(TEXT("Copy disabled for input mode"), Task->CanEditChange(CopyProperty));
    Task->Selection.Method = ESetTargetType::HighestScored;
    Task->PostEditChangeChainProperty(ChainEvent);
    TestTrue(TEXT("Leaving input mode reenables copy editing"), Task->CanEditChange(CopyProperty));
    TestFalse(TEXT("Leaving input mode does not silently recheck copy"), Task->bCopyTargetToBlackboardKey);
    Task->Selection.Method = ESetTargetType::BlackboardKey;
    Task->bCopyTargetToBlackboardKey = true;
    Tree->BlackboardAsset = NewObject<UBlackboardData>(Tree);
    Task->InitializeFromAsset(*Tree);
    TestFalse(TEXT("Asset initialization clears stale copy flag"), Task->bCopyTargetToBlackboardKey);
    TestTrue(TEXT("Description identifies input direction"), Task->GetStaticDescription().Contains(TEXT("Blackboard -> Target")));
    return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIObserverTest, "FirstPerson.AI.StackedDecoratorsAbortAndReenter", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIObserverTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBTComposite_Selector* Root = NewObject<UBTComposite_Selector>(Tree);
    UBTTask_Wait* Hunt = NewObject<UBTTask_Wait>(Tree, "Hunt");
    UBTTask_Wait* Roam = NewObject<UBTTask_Wait>(Tree, "Roam");
    UBTDecorator_CheckVitals* Hunger = NewObject<UBTDecorator_CheckVitals>(Tree);
    UBTDecorator_CheckVitals* Hydration = NewObject<UBTDecorator_CheckVitals>(Tree);
    UBTDecorator_CheckVitals* Temperature = NewObject<UBTDecorator_CheckVitals>(Tree);
    UBehaviorTreeComponent* BT = nullptr;
    AFirstPersonCharacter* SecondPawn = F.Spawn(1000);
    AFirstPersonAIController* SecondController = F.World->SpawnActor<AFirstPersonAIController>();
    UBehaviorTreeComponent* SecondBT = nullptr;

    Tree->BlackboardAsset = NewObject<UBlackboardData>(Tree);
    Tree->RootNode = Root;
    Root->InitializeFromAsset(*Tree);
    Hunt->WaitTime = 1000;
    Roam->WaitTime = 1000;
    Hunt->InitializeFromAsset(*Tree);
    Roam->InitializeFromAsset(*Tree);
    Root->Children.AddDefaulted(2);
    Root->Children[0].ChildTask = Hunt;
    Root->Children[1].ChildTask = Roam;
    Hydration->Vital = EVitalType::Hydration;
    Hydration->Condition.Threshold = 50;
    Temperature->Vital = EVitalType::Temperature;
    Temperature->Condition.Comparison = EAIComparison::BetweenInclusive;
    Temperature->Condition.Threshold = 36;
    Temperature->Condition.UpperThreshold = 38;
    Root->Children[0].Decorators = { Hunger, Hydration, Temperature };
    for (UBTDecorator* Decorator : Root->Children[0].Decorators)
        Decorator->InitializeFromAsset(*Tree);
    FindFProperty<FFloatProperty>(UVitalsComponent::StaticClass(), TEXT("StomachFullness"))->SetPropertyValue_InContainer(F.Pawn->GetVitalsComponent(), 0.0f);
    F.Pawn->GetVitalsComponent()->SetNeedValue(EVitalType::Hunger, 80);
    TestTrue(TEXT("Tree starts"), F.Controller->RunBehaviorTree(Tree));
    BT = Cast<UBehaviorTreeComponent>(F.Controller->GetBrainComponent());
    if (!TestNotNull(TEXT("BT component"), BT))
        return false;
    SecondController->Possess(SecondPawn);
    TestTrue(TEXT("Second AI starts the same shared tree"), SecondController->RunBehaviorTree(Tree));
    SecondBT = Cast<UBehaviorTreeComponent>(SecondController->GetBrainComponent());
    if (!TestNotNull(TEXT("Second BT component"), SecondBT))
        return false;
    const auto TickTree = [&]()
    {
        for (int32 Index = 0; Index < 6; ++Index)
        {
            BT->TickComponent(0.1f, LEVELTICK_All, nullptr);
            SecondBT->TickComponent(0.1f, LEVELTICK_All, nullptr);
        }
    };
    TickTree();
    TestTrue(TEXT("Stacked conditions enter hunting"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == "Hunt");
    TestTrue(TEXT("Satiated second AI roams independently"), SecondBT->GetActiveNode() && SecondBT->GetActiveNode()->GetFName() == "Roam");
    F.Pawn->GetVitalsComponent()->SetNeedValue(EVitalType::Hydration, 20);
    TickTree();
    TestTrue(TEXT("Changed vital aborts active hunting"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == "Roam");
    F.Pawn->GetVitalsComponent()->SetNeedValue(EVitalType::Hydration, 90);
    TickTree();
    TestTrue(TEXT("Lower-priority abort restores hunting"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == "Hunt");
    TestTrue(TEXT("First AI changes do not change second AI"), SecondBT->GetActiveNode() && SecondBT->GetActiveNode()->GetFName() == "Roam");
    BT->StopTree(EBTStopMode::Forced);
    SecondBT->StopTree(EBTStopMode::Forced);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISelectionModesTest, "FirstPerson.AI.SelectionMethodsAndSubtypes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISelectionModesTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Near = F.Spawn(100);
    AFirstPersonCharacter* Far = F.Spawn(1000);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetTarget* Task = NewObject<UBTTask_SetTarget>();
    UBTDecorator_HasTarget* HasTarget = NewObject<UBTDecorator_HasTarget>();
    UBTDecorator_CheckEvaluation* Check = NewObject<UBTDecorator_CheckEvaluation>();
    const TArray<ESetTargetType> Methods = { ESetTargetType::HighestScored, ESetTargetType::LowestScored, ESetTargetType::ShortestDistance, ESetTargetType::GreatestDistance, ESetTargetType::Random };

    BT->RegisterComponent();
    F.Evaluate();
    HasTarget->Check = ETargetCheckType::AnyEvaluatedTarget;
    Check->bCheckCurrentTarget = true;
    Check->Value = EEvaluationValue::DistanceCm;
    Check->Condition.Comparison = EAIComparison::BetweenInclusive;
    Check->Condition.Threshold = 100;
    Check->Condition.UpperThreshold = 1000;

    for (ESetTargetSubtype Subtype : { ESetTargetSubtype::Target, ESetTargetSubtype::Threat })
    {
        for (ESetTargetType Method : Methods)
        {
            const bool bThreat = Subtype == ESetTargetSubtype::Threat;
            AActor* Expected = Method == ESetTargetType::GreatestDistance || (Method == ESetTargetType::HighestScored && bThreat) || (Method == ESetTargetType::LowestScored && !bThreat) ? Far : Near;
            AActor* Selected = F.Behavior->SelectTarget(Method, Subtype);

            if (Method == ESetTargetType::Random)
                TestTrue(TEXT("Uniform selection belongs to requested pool"), Selected == Near || Selected == Far);
            else
                TestEqual(TEXT("Both score and distance directions respect subtype"), Selected, Expected);

            Task->Selection.Method = Method;
            Task->Selection.Subtype = Subtype;
            TestEqual(TEXT("Task routes all subtype methods"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
            TestTrue(TEXT("Current evaluation follows chosen actor"), Check->CalculateRawConditionValue(*BT, nullptr));
            TestTrue(TEXT("Evaluated-target availability is independent of selection settings"), HasTarget->CalculateRawConditionValue(*BT, nullptr));
        }
    }

    Check->bCheckCurrentTarget = false;
    Check->Selection = ESetTargetType::GreatestDistance;
    Check->Subtype = ESetTargetSubtype::Threat;
    Check->Condition.Threshold = 1000;
    TestTrue(TEXT("Evaluation queries farthest threat"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->Selection = ESetTargetType::Random;
    TestFalse(TEXT("Conditions never reroll"), Check->CalculateRawConditionValue(*BT, nullptr));
    TestEqual(TEXT("Behavior decision retains preference"), F.Behavior->SelectTarget(ESetTargetType::BehaviorComponentDecides), static_cast<AActor*>(Near));
    TestNull(TEXT("Blackboard belongs to task"), F.Behavior->SelectTarget(ESetTargetType::BlackboardKey));
    TestNull(TEXT("Invalid method fails closed"), F.Behavior->SelectTarget(static_cast<ESetTargetType>(255)));
    TestNull(TEXT("Invalid subtype fails closed"), F.Behavior->SelectTarget(ESetTargetType::HighestScored, static_cast<ESetTargetSubtype>(255)));
    F.Behavior->SetRelationship(Far, EActorRelationship::Friendly);
    TestEqual(TEXT("Target eligibility retained"), F.Behavior->SelectTarget(ESetTargetType::GreatestDistance), static_cast<AActor*>(Near));
    TestEqual(TEXT("Threat knowledge independent of target eligibility"), F.Behavior->SelectTarget(ESetTargetType::GreatestDistance, ESetTargetSubtype::Threat), static_cast<AActor*>(Far));
    F.Behavior->EvaluateTargets(nullptr, 0.1f);
    TestNull(TEXT("Target pool needs target evaluation"), F.Behavior->SelectTarget(ESetTargetType::Random));
    TestNotNull(TEXT("Threat pool independent of target evaluation"), F.Behavior->SelectTarget(ESetTargetType::Random, ESetTargetSubtype::Threat));
    F.Evaluate();
    F.Behavior->EvaluateThreats(nullptr, 0.1f);
    TestNull(TEXT("Threat pool needs threat evaluation"), F.Behavior->SelectTarget(ESetTargetType::Random, ESetTargetSubtype::Threat));

    for (int32 Index = 0; Index < 40; ++Index)
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);

    for (ESetTargetType Method : Methods)
        TestNull(TEXT("Expired pool cannot select"), F.Behavior->SelectTarget(Method));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISelectionPoolsTest, "FirstPerson.AI.CandidatePoolsAndNormalizedWeights", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISelectionPoolsTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Near = F.Spawn(100);
    AFirstPersonCharacter* Middle = F.Spawn(500);
    AFirstPersonCharacter* Far = F.Spawn(1000);
    FTargetSelectionSettings Settings;
    TArray<FTargetSelectionCandidate> Pool;
    TArray<int32> Counts = { 0, 0, 0 };
    double TotalChance = 0;

    F.Evaluate();
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestEqual(TEXT("Default is Top 1"), Pool.Num(), 1);
    TestEqual(TEXT("Top 1 is best target"), F.Behavior->SelectFromPool(Settings), static_cast<AActor*>(Near));
    Settings.CandidatePoolSize = 3;
    Settings.SelectionMode = ETargetSelectionMode::WeightedRandom;
    Pool = F.Behavior->GetSelectionPool(Settings);

    if (!TestEqual(TEXT("Top 3 contains three actors"), Pool.Num(), 3))
        return false;

    TestTrue(TEXT("Rank 1 is 50 percent"), FMath::IsNearlyEqual(Pool[0].ChancePercent, 50.0));
    TestTrue(TEXT("Rank 2 is one third"), FMath::IsNearlyEqual(Pool[1].ChancePercent, 100.0 / 3.0));
    TestTrue(TEXT("Rank 3 is one sixth"), FMath::IsNearlyEqual(Pool[2].ChancePercent, 100.0 / 6.0));

    for (const FTargetSelectionCandidate& Candidate : Pool)
    {
        TotalChance += Candidate.ChancePercent;
        TestTrue(TEXT("Chance bounded 0 to 100"), Candidate.ChancePercent >= 0 && Candidate.ChancePercent <= 100);
    }

    TestTrue(TEXT("Weights sum to 100 percent"), FMath::IsNearlyEqual(TotalChance, 100.0));
    TestEqual(TEXT("Lower endpoint chooses first"), UBehaviorComponent::DrawFromPool(Pool, 0), static_cast<AActor*>(Near));
    TestEqual(TEXT("Below boundary stays in first interval"), UBehaviorComponent::DrawFromPool(Pool, Pool[0].ChancePercent / 100.0 - 1e-12), static_cast<AActor*>(Near));
    TestEqual(TEXT("Above boundary starts next interval"), UBehaviorComponent::DrawFromPool(Pool, Pool[0].ChancePercent / 100.0 + 1e-12), static_cast<AActor*>(Middle));
    TestEqual(TEXT("Upper endpoint chooses last"), UBehaviorComponent::DrawFromPool(Pool, 1), static_cast<AActor*>(Far));

    for (int32 Index = 0; Index < 600; ++Index)
    {
        AActor* Draw = UBehaviorComponent::DrawFromPool(Pool, (Index + 0.5) / 600.0);

        Counts[Draw == Near ? 0 : Draw == Middle ? 1 : 2]++;
    }

    TestEqual(TEXT("Deterministic uniform rolls honor rank 1 probability"), Counts[0], 300);
    TestEqual(TEXT("Deterministic uniform rolls honor rank 2 probability"), Counts[1], 200);
    TestEqual(TEXT("Deterministic uniform rolls honor rank 3 probability"), Counts[2], 100);
    Settings.WeightBias = 0;
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestTrue(TEXT("Zero bias is uniform"), FMath::IsNearlyEqual(Pool[0].ChancePercent, Pool[2].ChancePercent));
    Settings.WeightBias = 2;
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestTrue(TEXT("Greater bias increases first-rank chance"), Pool[0].ChancePercent > 50);
    Settings.SelectionMode = ETargetSelectionMode::Random;
    Settings.CandidatePoolSize = 2;
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestEqual(TEXT("Top 2 truncates before normalization"), Pool.Num(), 2);
    TestTrue(TEXT("Random Top 2 has equal chances"), Pool[0].ChancePercent == 50 && Pool[1].ChancePercent == 50);
    Settings.SelectionMode = ETargetSelectionMode::First;
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestTrue(TEXT("First mode assigns all chance to first"), Pool[0].ChancePercent == 100 && Pool[1].ChancePercent == 0);
    Settings.CandidatePoolSize = 0;
    TestEqual(TEXT("Zero means All"), F.Behavior->GetSelectionPool(Settings).Num(), 3);
    Settings.CandidatePoolSize = 999;
    TestEqual(TEXT("Oversized pool clamps to candidates"), F.Behavior->GetSelectionPool(Settings).Num(), 3);
    Settings.CandidatePoolSize = -1;
    TestTrue(TEXT("Negative size fails closed"), F.Behavior->GetSelectionPool(Settings).IsEmpty());
    Settings.CandidatePoolSize = 3;
    Settings.SelectionMode = ETargetSelectionMode::WeightedRandom;
    Settings.WeightBias = std::numeric_limits<float>::quiet_NaN();
    TestTrue(TEXT("Non-finite bias rejected"), F.Behavior->GetSelectionPool(Settings).IsEmpty());
    Settings.Method = ESetTargetType::Random;
    Settings.CandidatePoolSize = 1;
    Pool = F.Behavior->GetSelectionPool(Settings);
    TestEqual(TEXT("Unranked Random uses all, ignoring hidden ranked settings"), Pool.Num(), 3);
    TestTrue(TEXT("Unranked Random is uniform"), FMath::IsNearlyEqual(Pool[0].ChancePercent, Pool[2].ChancePercent));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISelectionExclusionTest, "FirstPerson.AI.ExcludeCurrentBeforePoolAndTaskRouting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISelectionExclusionTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Near = F.Spawn(100);
    AFirstPersonCharacter* Far = F.Spawn(500);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTTask_SetTarget* Task = NewObject<UBTTask_SetTarget>();
    UBTDecorator_HasTarget* HasTarget = NewObject<UBTDecorator_HasTarget>();
    TArray<FString> DebugValues;

    BT->RegisterComponent();
    F.Evaluate();
    F.Controller->SetTarget(Near);
    Task->Selection.Method = ESetTargetType::HighestScored;
    Task->Selection.Subtype = ESetTargetSubtype::Target;
    Task->Selection.bExcludeCurrentTarget = true;
    HasTarget->Check = ETargetCheckType::AnyEvaluatedTarget;
    TestEqual(TEXT("Exclusion happens before Top 1 truncation"), F.Behavior->SelectFromPool(Task->Selection), static_cast<AActor*>(Far));
    TestTrue(TEXT("Availability sees replacement"), HasTarget->CalculateRawConditionValue(*BT, nullptr));
    Task->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, DebugValues);
    TestEqual(TEXT("Debug inspection leaves current target untouched"), F.Controller->GetTarget(), static_cast<AActor*>(Near));
    TestEqual(TEXT("Task selects replacement"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("New target is replacement"), F.Controller->GetTarget(), static_cast<AActor*>(Far));
    Near->Destroy();
    TestTrue(TEXT("Evaluated check includes the current target regardless of task exclusions"), HasTarget->CalculateRawConditionValue(*BT, nullptr));
    TestEqual(TEXT("No replacement fails cleanly"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    TestEqual(TEXT("No replacement retains current target"), F.Controller->GetTarget(), static_cast<AActor*>(Far));
    Task->Selection.bExcludeCurrentTarget = false;
    Task->Selection.SelectionMode = ETargetSelectionMode::WeightedRandom;
    TestEqual(TEXT("Single weighted candidate succeeds"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Succeeded);
    TestEqual(TEXT("Single weighted candidate chosen"), F.Controller->GetTarget(), static_cast<AActor*>(Far));
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    F.Controller->SetRole(ROLE_SimulatedProxy);
    TestEqual(TEXT("Client task cannot set target"), Task->ExecuteTask(*BT, nullptr), EBTNodeResult::Failed);
    F.Controller->SetRole(ROLE_Authority);
    F.Pawn->SetRole(ROLE_Authority);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAINutritionConditionsTest, "FirstPerson.AI.NutritionVitalsConditions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAINutritionConditionsTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UVitalsComponent* Vitals = F.Pawn->GetVitalsComponent();
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTDecorator_CheckVitals* Check = NewObject<UBTDecorator_CheckVitals>();
    TArray<FString> Description;
    float Value = 0;

    BT->RegisterComponent();
    Check->Vital = EVitalType::Energy;
    Check->Condition.Comparison = EAIComparison::Less;
    Check->Condition.Threshold = 1000;
    Vitals->SetEnergyReserve(999);
    TestTrue(TEXT("Raw energy below threshold"), Check->CalculateRawConditionValue(*BT, nullptr));
    Vitals->SetEnergyReserve(1000);
    TestFalse(TEXT("Strict raw energy boundary"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bPercentOfMaximum = true;
    Check->Condition.Comparison = EAIComparison::BetweenInclusive;
    Check->Condition.Threshold = 20;
    Check->Condition.UpperThreshold = 20;
    TestTrue(TEXT("Energy percentage inclusive boundary"), Check->CalculateRawConditionValue(*BT, nullptr));
    FindFProperty<FFloatProperty>(UVitalsComponent::StaticClass(), TEXT("StomachFullness"))->SetPropertyValue_InContainer(Vitals, 1000);
    Check->Vital = EVitalType::StomachVolume;
    Check->Condition.Threshold = 50;
    Check->Condition.UpperThreshold = 50;
    TestTrue(TEXT("Stomach percent uses capacity"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bPercentOfMaximum = false;
    Check->Condition.Threshold = 1000;
    Check->Condition.UpperThreshold = 1000;
    TestTrue(TEXT("Stomach raw mL"), Check->CalculateRawConditionValue(*BT, nullptr));
    TestTrue(TEXT("Raw stomach description has units"), Check->GetStaticDescription().Contains(TEXT("mL")));
    Check->Check = static_cast<EVitalsCheck>(2);
    TestFalse(TEXT("Removed stomach condition fails closed"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->Check = EVitalsCheck::EnergyCondition;
    Check->EnergyCondition = EEnergyCondition::Critical;
    Vitals->SetEnergyReserve(299);
    TestTrue(TEXT("Starving matches while stomach empty"), Check->CalculateRawConditionValue(*BT, nullptr));
    Vitals->SetEnergyReserve(300);
    TestFalse(TEXT("Exact Low boundary exits Critical"), Check->CalculateRawConditionValue(*BT, nullptr));
    Vitals->SetEnergyReserve(525);
    TestFalse(TEXT("Recovery exits starving"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->EnergyCondition = EEnergyCondition::Low;
    TestTrue(TEXT("Depleted matches after recovery"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, Description);
    TestTrue(TEXT("Runtime description uses named condition"), Description.Last().Contains(TEXT("Low")));
    F.Behavior->NeedMotivations.Add(FNeedMotivationRule());
    F.Behavior->NeedMotivations.Last().Vital = EVitalType::Energy;
    F.Behavior->NeedMotivations.Last().ActivateWhen.Comparison = EAIComparison::Less;
    F.Behavior->NeedMotivations.Last().ActivateWhen.Threshold = 1000;
    F.Behavior->RefreshMotivations();
    TestTrue(TEXT("New raw vital works in shared motivation rules"), F.Behavior->HasMotivation("SeekingFood"));
    TestFalse(TEXT("Legacy need setter cannot mutate energy directly"), Vitals->SetNeedValue(EVitalType::Energy, 100));
    TestFalse(TEXT("Invalid vital fails closed"), Vitals->TryGetVitalValue(static_cast<EVitalType>(255), false, Value));
    F.Controller->UnPossess();
    TestFalse(TEXT("Missing pawn fails named condition"), Check->CalculateRawConditionValue(*BT, nullptr));
    return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIThreatFilterTest, "FirstPerson.AI.ThreatFiltersAndDecorator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIThreatFilterTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Near = F.Spawn(150);
    AFirstPersonCharacter* Middle = F.Spawn(800);
    AFirstPersonCharacter* Far = F.Spawn(1500);
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBTDecorator_HasThreat* Decorator = NewObject<UBTDecorator_HasThreat>();
    FThreatFilter Filter;
    FActorEvaluation MiddleEvaluation;
    float TotalScore = 0.0f;

    BT->RegisterComponent();
    TestEqual(TEXT("No evaluations yields no threats"), F.Controller->GetThreats().Num(), 0);
    F.Evaluate();
    TestEqual(TEXT("All known threats returned"), F.Controller->GetThreats().Num(), 3);
    TestEqual(TEXT("Disabled bounds return all threats"), F.Controller->GetThreatsFiltered(Filter).Num(), 3);
    F.Behavior->GetEvaluation(Middle, MiddleEvaluation);
    Filter.bUseMinimumDistance = true;
    Filter.MinimumDistance = MiddleEvaluation.DistanceCm;
    TestEqual(TEXT("Minimum distance includes boundary"), F.Controller->GetThreatsFiltered(Filter).Num(), 2);
    Filter.bUseMaximumDistance = true;
    Filter.MaximumDistance = MiddleEvaluation.DistanceCm;
    TestTrue(TEXT("Equal distance bounds retain boundary actor"), F.Controller->GetThreatsFiltered(Filter).Contains(Middle));
    TestEqual(TEXT("Distance interval isolates middle"), F.Controller->GetThreatsFiltered(Filter).Num(), 1);
    Filter.bUseMinimumScore = true;
    Filter.MinimumScore = MiddleEvaluation.Threat.GetThreatScore();
    Filter.bUseMaximumScore = true;
    Filter.MaximumScore = Filter.MinimumScore;
    TestEqual(TEXT("Inclusive score and distance bounds combine"), F.Controller->GetThreatsFiltered(Filter).Num(), 1);
    Filter.MinimumScore += 1;
    TestTrue(TEXT("Inverted score interval is empty"), F.Controller->GetThreatsFiltered(Filter).IsEmpty());
    Filter = FThreatFilter();
    Filter.bUseMaximumDistance = true;
    Filter.MaximumDistance = 1000;
    Decorator->ThreatFilter = Filter;
    TestTrue(TEXT("Any matching threat"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->Check = EThreatCheck::ThreatCount;
    Decorator->CountThreshold = 2;
    TestTrue(TEXT("Filtered count includes two actors"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->CountThreshold = 3;
    TestFalse(TEXT("Filtered count excludes far actor"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->CountComparison = EAIComparison::BetweenInclusive;
    Decorator->CountThreshold = 2;
    Decorator->UpperCountThreshold = 2;
    TestTrue(TEXT("Count range includes both boundaries"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->Check = EThreatCheck::IndividualThreatScore;
    Decorator->ScoreCondition.Comparison = EAIComparison::GreaterOrEqual;
    Decorator->ScoreCondition.Threshold = MiddleEvaluation.Threat.GetThreatScore();
    TestTrue(TEXT("Individual score comparison includes boundary"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->ScoreCondition.Comparison = EAIComparison::Greater;
    TestFalse(TEXT("High-scoring actor outside filter cannot satisfy check"), Decorator->CalculateRawConditionValue(*BT, nullptr));

    for (AActor* Actor : F.Controller->GetThreatsFiltered(Filter))
    {
        FActorEvaluation Evaluation;

        F.Behavior->GetEvaluation(Actor, Evaluation);
        TotalScore += Evaluation.Threat.GetThreatScore();
    }

    Decorator->Check = EThreatCheck::CombinedThreatScore;
    Decorator->ScoreCondition.Comparison = EAIComparison::GreaterOrEqual;
    Decorator->ScoreCondition.Threshold = TotalScore;
    TestTrue(TEXT("Combined score uses only filtered actors"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->ScoreCondition.Threshold = TotalScore + 1;
    TestFalse(TEXT("Combined score does not include excluded actor"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->ThreatFilter.bUseMinimumDistance = true;
    Decorator->ThreatFilter.MinimumDistance = 2000;
    Decorator->ScoreCondition.Comparison = EAIComparison::Less;
    Decorator->ScoreCondition.Threshold = 1;
    TestTrue(TEXT("Empty combined score is zero"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->Check = EThreatCheck::IndividualThreatScore;
    TestFalse(TEXT("Empty individual score check fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->Check = EThreatCheck::AnyThreat;
    TestFalse(TEXT("Empty any-threat check fails"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    Decorator->Check = EThreatCheck::ThreatCount;
    Decorator->CountComparison = EAIComparison::Less;
    Decorator->CountThreshold = 1;
    TestTrue(TEXT("Empty count is zero"), Decorator->CalculateRawConditionValue(*BT, nullptr));

    Middle->SetActorLocation(FVector(5000, 0, 0));
    TestTrue(TEXT("Filter uses cached observed distance"), F.Controller->GetThreatsFiltered(Filter).Contains(Middle));
    F.Behavior->EvaluateThreats(nullptr, 0.1f);
    TestTrue(TEXT("Missing threat evaluations are excluded"), F.Controller->GetThreats().IsEmpty());
    F.Evaluate();
    Far->Destroy();
    TestFalse(TEXT("Destroyed actor excluded"), F.Controller->GetThreats().Contains(Far));
    // Advance in small steps because the engine clamps a single large frame delta.
    for (int32 Index = 0; Index < 40; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    }

    TestTrue(TEXT("Expired evaluations excluded"), F.Controller->GetThreats().IsEmpty());
    F.Controller->UnPossess();
    TestTrue(TEXT("Missing pawn returns empty threats"), F.Controller->GetThreats().IsEmpty());
    TestFalse(TEXT("Unavailable query fails even for count less than one"), Decorator->CalculateRawConditionValue(*BT, nullptr));
    return true;
}
#endif


#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIDamageHistoryTest, "FirstPerson.AI.DamageHistory", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIDamageHistoryTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Attacker = F.Spawn(5000);
    AFirstPersonAIController* AttackerController = F.World->SpawnActor<AFirstPersonAIController>();
    AActor* Trap = F.World->SpawnActor<AActor>();
    FActorEvaluation History;
    double FirstTimestamp = -1.0;

    AttackerController->Possess(Attacker);
    F.Pawn->OnReceiveDamage(F.Pawn, 10, nullptr, AttackerController, Trap);
    TestTrue(TEXT("Unknown instigator creates damage history"), F.Behavior->GetDamageHistory(Attacker, History));
    TestEqual(TEXT("First hit maximum"), History.HighestDamageAmount, 10.0f);
    TestEqual(TEXT("First hit total"), History.TotalAccumulatedDamage, 10.0f);
    TestEqual(TEXT("Timestamp uses world time"), History.LastDamageTimestamp, F.World->GetTimeSeconds());
    FirstTimestamp = History.LastDamageTimestamp;
    TestFalse(TEXT("Instigator takes precedence over causer"), F.Behavior->GetDamageHistory(Trap, History));
    TestFalse(TEXT("Damage does not create a visual observation"), F.Behavior->GetEvaluation(Attacker, History));
    TestTrue(TEXT("Damage alone does not select a threat"), F.Controller->GetThreats().IsEmpty());
    F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    F.Pawn->OnReceiveDamage(F.Pawn, 30, nullptr, AttackerController, Trap);
    F.Pawn->OnReceiveDamage(F.Pawn, 5, nullptr, AttackerController, Trap);
    F.Behavior->GetDamageHistory(Attacker, History);
    TestEqual(TEXT("Largest single hit retained"), History.HighestDamageAmount, 30.0f);
    TestEqual(TEXT("Hits accumulated once"), History.TotalAccumulatedDamage, 45.0f);
    TestTrue(TEXT("Latest timestamp advances"), History.LastDamageTimestamp > FirstTimestamp);
    TestEqual(TEXT("Normal health processing preserved"), F.Pawn->GetVitalsComponent()->GetHealth(), 55.0f);
    F.Pawn->OnReceiveDamage(F.Pawn, 2, nullptr, nullptr, Trap);
    TestTrue(TEXT("Environment causer gets independent history"), F.Behavior->GetDamageHistory(Trap, History));
    TestEqual(TEXT("Environment hit total"), History.TotalAccumulatedDamage, 2.0f);
    AttackerController->UnPossess();
    F.Behavior->RecordDamage(AttackerController, Trap, 3);
    F.Behavior->GetDamageHistory(Trap, History);
    TestEqual(TEXT("Controller without pawn falls back to causer"), History.TotalAccumulatedDamage, 5.0f);
    F.Behavior->RecordDamage(nullptr, Trap, 0);
    F.Behavior->RecordDamage(nullptr, Trap, -5);
    F.Behavior->RecordDamage(nullptr, Trap, std::numeric_limits<float>::quiet_NaN());
    F.Behavior->RecordDamage(nullptr, Trap, std::numeric_limits<float>::infinity());
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    F.Behavior->RecordDamage(nullptr, Trap, 20);
    F.Pawn->SetRole(ROLE_Authority);
    F.Behavior->GetDamageHistory(Trap, History);
    TestEqual(TEXT("Invalid and client damage ignored"), History.TotalAccumulatedDamage, 5.0f);
    F.Behavior->RecordDamage(nullptr, F.Pawn, 10);
    F.Behavior->RecordDamage(nullptr, nullptr, 10);
    TestFalse(TEXT("Self damage ignored"), F.Behavior->GetDamageHistory(F.Pawn, History));
    TestFalse(TEXT("Missing source ignored"), F.Behavior->GetDamageHistory(nullptr, History));
    Attacker->SetActorLocation(FVector(800, 0, 0));
    F.Evaluate();
    TestTrue(TEXT("Normal detection adds observation to retained record"), F.Behavior->GetEvaluation(Attacker, History));
    TestEqual(TEXT("Reevaluation preserves damage total"), History.TotalAccumulatedDamage, 45.0f);
    F.Controller->SetTarget(Attacker);
    Attacker->SetActorLocation(FVector(5000, 0, 0));
    F.Evaluate();
    TestEqual(TEXT("Sight loss retains current target with damage history"), F.Controller->GetTarget(), static_cast<AActor*>(Attacker));

    for (int32 Index = 0; Index < 40; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    }

    F.Behavior->EvaluateThreats(nullptr, 0.1f);
    TestTrue(TEXT("Damage history survives perception expiry"), F.Behavior->GetDamageHistory(Attacker, History));
    TestEqual(TEXT("History total survives cleanup"), History.TotalAccumulatedDamage, 45.0f);
    F.Behavior->RecordDamage(nullptr, Attacker, 0.25f);
    F.Behavior->GetDamageHistory(Attacker, History);
    TestEqual(TEXT("Fractional positive damage accumulates after expiry"), History.TotalAccumulatedDamage, 45.25f);
    TestEqual(TEXT("Smaller damage does not replace maximum"), History.HighestDamageAmount, 30.0f);
    Attacker->Destroy();
    F.Behavior->EvaluateThreats(nullptr, 0.1f);
    TestFalse(TEXT("Destroyed source history removed"), F.Behavior->GetDamageHistory(Attacker, History));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIThreatDamageRecencyTest, "FirstPerson.AI.ThreatDamageRecency", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIThreatDamageRecencyTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Attacker = F.Spawn(800);
    AFirstPersonCharacter* Other = F.Spawn(1500);
    FActorEvaluation Evaluation;
    FRichCurve* Curve = F.ThreatProfile->TimeSinceLastDamageScore.GetRichCurve();
    const TArray<float> Times = {0, 5, 10, 65, 120, 200};
    const TArray<float> Expected = {60, 60, 60, 45, 30, 30};

    Curve->AddKey(0, 60);
    Curve->AddKey(10, 60);
    Curve->AddKey(120, 30);

    for (int32 Index = 0; Index < Times.Num(); ++Index)
    {
        TestTrue(TEXT("Curve plateau, interpolation and final endpoint"), FMath::IsNearlyEqual(F.Behavior->GetCurveScore(F.ThreatProfile->TimeSinceLastDamageScore, Times[Index]), Expected[Index], 0.001f));
    }

    F.Behavior->RecordDamage(nullptr, Attacker, 10);
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("New scoring is disabled by default"), Evaluation.Threat.TimeSinceLastDamage, 0.0f);
    F.ThreatProfile->bEvaluateTimeSinceLastDamage = true;
    F.ThreatProfile->DistanceScore.GetRichCurve()->Reset();
    F.ThreatProfile->DistanceScore.GetRichCurve()->AddKey(0, 80);
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("Immediate hit contribution"), Evaluation.Threat.TimeSinceLastDamage, 60.0f);
    TestEqual(TEXT("Contributions add without a 100-point cap"), Evaluation.Threat.GetThreatScore(), 140.0f);
    F.Behavior->GetEvaluation(Other, Evaluation);
    TestEqual(TEXT("No damage history contributes zero"), Evaluation.Threat.TimeSinceLastDamage, 0.0f);
    TestEqual(TEXT("Distance still contributes without history"), Evaluation.Threat.GetThreatScore(), 80.0f);

    for (int32 Index = 0; Index < 650; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    }

    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestTrue(TEXT("Elapsed world time drives damage score"), FMath::IsNearlyEqual(Evaluation.Threat.TimeSinceLastDamage, 45.0f, 0.02f));

    for (int32 Index = 0; Index < 650; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    }

    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("Beyond final key retains score"), Evaluation.Threat.TimeSinceLastDamage, 30.0f);
    Curve->AddKey(130, 0);
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestTrue(TEXT("Authored zero endpoint can end contribution"), FMath::IsNearlyZero(Evaluation.Threat.TimeSinceLastDamage, 0.02f));
    F.Behavior->RecordDamage(nullptr, Attacker, 1);
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("New damage resets elapsed time"), Evaluation.Threat.TimeSinceLastDamage, 60.0f);
    F.ThreatProfile->bEvaluateDistance = false;
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("Damage score works independently of distance"), Evaluation.Threat.GetThreatScore(), 60.0f);
    F.ThreatProfile->bEvaluateTimeSinceLastDamage = false;
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("Disabling curve clears previous contribution"), Evaluation.Threat.TimeSinceLastDamage, 0.0f);
    F.ThreatProfile->bEvaluateTimeSinceLastDamage = true;
    Curve->Reset();
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Evaluation);
    TestEqual(TEXT("Empty curve contributes zero"), Evaluation.Threat.TimeSinceLastDamage, 0.0f);
    Curve->AddKey(0, 60);
    Attacker->SetActorLocation(FVector(5000, 0, 0));
    F.Evaluate();
    TestFalse(TEXT("Damage history does not override detection eligibility"), F.Controller->GetThreats().Contains(Attacker));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIThreatDebugTest, "FirstPerson.AI.ThreatDebugSnapshots", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIThreatDebugTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Attacker = F.Spawn(800);
    FActorEvaluation Before;
    FActorEvaluation After;

    F.ThreatProfile->bEvaluateTimeSinceLastDamage = true;
    F.ThreatProfile->TimeSinceLastDamageScore.GetRichCurve()->AddKey(0, 60);
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, Before);
    TestEqual(TEXT("Missing damage history status captured"), Before.Threat.DebugContributions[1].Status, FString(TEXT("No damage history")));
    TestFalse(TEXT("Missing damage input distinguished from zero"), Before.Threat.DebugContributions[1].bHasInput);
    F.Behavior->RecordDamage(nullptr, Attacker, 10);
    F.Evaluate();
    F.Controller->SetTarget(Attacker);
    F.Behavior->GetEvaluation(Attacker, Before);
    F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    F.Behavior->RecordDamage(nullptr, Attacker, 5);
    Attacker->SetActorLocation(FVector(900, 0, 0));
    F.ThreatProfile->bEvaluateDistance = false;
    F.ThreatProfile->TimeSinceLastDamageScore.GetRichCurve()->Reset();
    const TArray<FActorEvaluation> Debug = F.Behavior->GetThreatDebugEvaluations();

    TestEqual(TEXT("Debug snapshots remain available to panel"), Debug.Num(), 1);
    TestEqual(TEXT("Stored observed distance"), Debug[0].Threat.DebugContributions[0].InputValue, 800.0f);
    TestEqual(TEXT("Stored elapsed input"), Debug[0].Threat.DebugContributions[1].InputValue, 0.0f);
    TestEqual(TEXT("Stored damage score survives profile edit"), Debug[0].Threat.DebugContributions[1].Score, 60.0f);
    F.Behavior->GetEvaluation(Attacker, After);
    TestEqual(TEXT("Debug read does not refresh timestamp"), Before.Threat.EvaluatedAt, After.Threat.EvaluatedAt);
    TestEqual(TEXT("Debug read does not change score"), Before.Threat.GetThreatScore(), After.Threat.GetThreatScore());
    TestEqual(TEXT("Debug read does not change target"), F.Controller->GetTarget(), static_cast<AActor*>(Attacker));
    F.Evaluate();
    F.Behavior->GetEvaluation(Attacker, After);
    TestEqual(TEXT("Disabled metric status retained"), After.Threat.DebugContributions[0].Status, FString(TEXT("Disabled")));
    TestEqual(TEXT("Empty curve status retained"), After.Threat.DebugContributions[1].Status, FString(TEXT("Empty curve")));
    Attacker->SetActorLocation(FVector(5000, 0, 0));
    F.Evaluate();
    const TArray<FActorEvaluation> History = F.Behavior->GetThreatDebugEvaluations();

    TestEqual(TEXT("Damage history still inspectable"), History.Num(), 1);
    TestTrue(TEXT("History has no current threat score"), History[0].Threat.EvaluatedAt < 0.0);
    TestEqual(TEXT("History damage retained"), History[0].TotalAccumulatedDamage, 15.0f);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "AI/Decorators/BTDecorator_IsWithinAttackRange.h"
#include "AI/Tasks/BTTask_Attack.h"
#include "Combat/AttackAsset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIAttackRangeTest, "FirstPerson.AI.AttackRange", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIAttackRangeTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Actor = F.Spawn(100);
    UBTDecorator_IsWithinAttackRange* Check = NewObject<UBTDecorator_IsWithinAttackRange>();
    UAttackAsset* Asset = NewObject<UAttackAsset>();
    UAttackAsset* TaskAsset = NewObject<UAttackAsset>();
    UBTTask_Attack* Task = NewObject<UBTTask_Attack>();
    UBTComposite_Selector* Parent = NewObject<UBTComposite_Selector>();
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UBlackboardData* Data = NewObject<UBlackboardData>();
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBlackboardComponent* Blackboard = nullptr;
    FBlackboardEntry Entry;
    TArray<FString> Description;

    Entry.EntryName = TEXT("AttackTarget");
    Entry.KeyType = NewObject<UBlackboardKeyType_Object>(Data);
    Cast<UBlackboardKeyType_Object>(Entry.KeyType)->BaseClass = AActor::StaticClass();
    Data->Keys.Add(Entry);
    F.Controller->UseBlackboard(Data, Blackboard);
    BT->RegisterComponent();
    Tree->BlackboardAsset = Data;
    Check->BlackboardKey.SelectedKeyName = Entry.EntryName;
    Check->InitializeFromAsset(*Tree);
    Check->AttackAsset = Asset;
    Asset->Range = FVector2D(50, 150);
    F.Evaluate();
    F.Controller->SetTarget(Actor);
    TestTrue(TEXT("Defaults to controller target and inclusive range"), Check->CalculateRawConditionValue(*BT, nullptr));

    for (const float Distance : {49.0f, 50.0f, 150.0f, 151.0f})
    {
        Actor->SetActorLocation(FVector(Distance, 0, 0));
        F.Evaluate();
        Check->RangeCheck = EAttackRangeCheck::WithinRange;
        TestEqual(TEXT("Inclusive bounds"), Check->CalculateRawConditionValue(*BT, nullptr), Distance >= 50 && Distance <= 150);
        Check->RangeCheck = EAttackRangeCheck::TooClose;
        TestEqual(TEXT("Strict minimum"), Check->CalculateRawConditionValue(*BT, nullptr), Distance < 50);
        Check->RangeCheck = EAttackRangeCheck::TooFar;
        TestEqual(TEXT("Strict maximum"), Check->CalculateRawConditionValue(*BT, nullptr), Distance > 150);
    }

    Check->RangeCheck = EAttackRangeCheck::WithinRange;
    Actor->SetActorLocation(FVector(100, 0, 0));
    F.Evaluate();
    Actor->SetActorLocation(FVector(5000, 0, 0));
    TestTrue(TEXT("Uses observed location, not hidden live location"), Check->CalculateRawConditionValue(*BT, nullptr));
    F.Pawn->SetActorLocation(FVector(0, 0, 200));
    TestFalse(TEXT("Uses owning pawn position and 3D distance"), Check->CalculateRawConditionValue(*BT, nullptr));
    F.Pawn->SetActorLocation(FVector::ZeroVector);
    Check->Target = ECheckTargetType::BlackboardKey;
    TestFalse(TEXT("Empty Blackboard target fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    Blackboard->SetValueAsObject(Entry.EntryName, Actor);
    F.Controller->SetTarget(nullptr);
    TestTrue(TEXT("Blackboard target independent of controller target"), Check->CalculateRawConditionValue(*BT, nullptr));
    Parent->Children.AddDefaulted_GetRef().ChildTask = Task;
    Check->InitializeNode(Parent, 1, 0, 1);
    Check->InitializeParentLink(0);
    TestFalse(TEXT("Attached attack missing asset does not use fallback"), Check->CalculateRawConditionValue(*BT, nullptr));
    TaskAsset->Range = FVector2D(200, 300);
    Task->Attack = TaskAsset;
    TestFalse(TEXT("Attached attack overrides manual range"), Check->CalculateRawConditionValue(*BT, nullptr));
    TaskAsset->Range = FVector2D(100, 100);
    TestTrue(TEXT("Reads updated task range each check; equal endpoints allowed"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, Description);
    TestTrue(TEXT("Runtime shows automatic asset source"), Description[0].Contains(TEXT("Attached Attack task")));
    Parent->Children[0].ChildTask = NewObject<UBTTask_Wait>();
    TestTrue(TEXT("Non-attack task uses manual asset"), Check->CalculateRawConditionValue(*BT, nullptr));
    Parent->Children[0].ChildTask = nullptr;
    Parent->Children[0].ChildComposite = NewObject<UBTComposite_Selector>();
    TestTrue(TEXT("Composite uses manual asset"), Check->CalculateRawConditionValue(*BT, nullptr));
    Asset->Range = FVector2D(150, 50);
    TestFalse(TEXT("Inverted range fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    Asset->Range = FVector2D(-1, 150);
    TestFalse(TEXT("Negative range fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    Asset->Range = FVector2D(50, 150);
    Check->AttackAsset = nullptr;
    TestFalse(TEXT("Missing fallback fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->AttackAsset = Asset;
    // World ticks clamp large deltas; advance with ordinary steps to expire memory.
    for (int32 Step = 0; Step < 30; ++Step)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    }

    TestFalse(TEXT("Stale observation fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    Blackboard->SetValueAsObject(Entry.EntryName, F.Spawn(100));
    TestFalse(TEXT("Unobserved target fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    F.Controller->UnPossess();
    TestFalse(TEXT("Missing pawn fails"), Check->CalculateRawConditionValue(*BT, nullptr));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Subsystems/CombatSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/GameModeBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIAttackDamageTest, "FirstPerson.AI.AttackDamage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIAttackDamageTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* First = F.Spawn(100);
    AFirstPersonCharacter* Second = F.Spawn(150);
    UCombatSubsystem* Combat = F.World->GetSubsystem<UCombatSubsystem>();
    UAttackAsset* Asset = NewObject<UAttackAsset>();
    FAttackHitVolume Volume;
    FActorEvaluation History;
    const float InitialFirst = First->GetVitalsComponent()->GetHealth();
    const float InitialSecond = Second->GetVitalsComponent()->GetHealth();
    const float InitialOwner = F.Pawn->GetVitalsComponent()->GetHealth();

    // This isolated fixture does not run BeginPlay's damage delegate bindings.
    AGameModeBase* Mode = F.World->SpawnActor<AGameModeBase>();

    FindFProperty<FObjectProperty>(UWorld::StaticClass(), TEXT("AuthorityGameMode"))->SetObjectPropertyValue_InContainer(F.World, Mode);
    First->OnTakeAnyDamage.AddUniqueDynamic(First, &AFirstPersonCharacter::OnReceiveDamage);
    Second->OnTakeAnyDamage.AddUniqueDynamic(Second, &AFirstPersonCharacter::OnReceiveDamage);
    First->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Second->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    First->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Overlap);
    Second->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Overlap);
    First->GetMesh()->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Overlap);
    Second->GetMesh()->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Overlap);
    Asset->Damage = 7;
    Volume.Duration = 1;
    Asset->HitVolumes.Add(Volume);
    Asset->HitVolumes.Add(Volume);
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Repeated sweeps and duplicate volumes damage first actor once"), First->GetVitalsComponent()->GetHealth(), InitialFirst - 7);
    TestEqual(TEXT("Separate victim damaged once"), Second->GetVitalsComponent()->GetHealth(), InitialSecond - 7);
    TestEqual(TEXT("Attacker ignored"), F.Pawn->GetVitalsComponent()->GetHealth(), InitialOwner);
    TestTrue(TEXT("Damage attributed to attacking pawn"), First->GetBehaviorComponent()->GetDamageHistory(F.Pawn, History));
    TestEqual(TEXT("Recorded total matches one hit"), History.TotalAccumulatedDamage, 7.0f);
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("New execution can hit same actor again"), First->GetVitalsComponent()->GetHealth(), InitialFirst - 14);
    Combat->Tick(1.0f);
    First->SetCanBeDamaged(false);
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Invulnerable actor skipped"), First->GetVitalsComponent()->GetHealth(), InitialFirst - 14);
    Combat->Tick(1.0f);
    First->SetCanBeDamaged(true);
    Asset->Damage = 0;
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Zero damage does not apply damage"), First->GetVitalsComponent()->GetHealth(), InitialFirst - 14);
    Combat->Tick(1.0f);
    Asset->Damage = 7;
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Non-authority attacker cannot deal damage"), First->GetVitalsComponent()->GetHealth(), InitialFirst - 14);

    F.Pawn->SetRole(ROLE_Authority);
    Combat->Tick(1.0f);
    Asset->bRandomizeDamage = true;
    Asset->Damage = 99.0f;

    const TArray<FVector2D> DamageRanges = { FVector2D(5.0, 9.0), FVector2D(7.0, 7.0), FVector2D(9.0, 5.0), FVector2D(-5.0, 4.0), FVector2D(-5.0, -1.0), FVector2D(5.2, 8.6), FVector2D(6.5, 6.5), FVector2D(std::numeric_limits<double>::quiet_NaN(), 9.0), FVector2D(5.0, std::numeric_limits<double>::infinity()) };
    const TArray<FVector2D> ExpectedRanges = { FVector2D(5.0, 9.0), FVector2D(7.0, 7.0), FVector2D(9.0, 9.0), FVector2D(0.0, 4.0), FVector2D(0.0, 0.0), FVector2D(5.0, 9.0), FVector2D(7.0, 7.0), FVector2D(0.0, 0.0), FVector2D(0.0, 0.0) };

    for (int32 Index = 0; Index < DamageRanges.Num(); ++Index)
    {
        float FirstDamage = 0.0f;
        float SecondDamage = 0.0f;

        First->GetVitalsComponent()->SetHealth(100.0f);
        Second->GetVitalsComponent()->SetHealth(100.0f);
        Asset->DamageRange = DamageRanges[Index];
        Combat->InitiateAttack(Asset, F.Pawn);
        Combat->Tick(0.1f);
        FirstDamage = 100.0f - First->GetVitalsComponent()->GetHealth();
        SecondDamage = 100.0f - Second->GetVitalsComponent()->GetHealth();
        TestEqual(TEXT("First victim receives whole-number damage"), FirstDamage, FMath::RoundToFloat(FirstDamage));
        TestEqual(TEXT("Second victim receives whole-number damage"), SecondDamage, FMath::RoundToFloat(SecondDamage));
        TestTrue(TEXT("First victim damage uses sanitized range"), FirstDamage >= ExpectedRanges[Index].X && FirstDamage <= ExpectedRanges[Index].Y);
        TestTrue(TEXT("Second victim damage uses sanitized range"), SecondDamage >= ExpectedRanges[Index].X && SecondDamage <= ExpectedRanges[Index].Y);
        Combat->Tick(0.1f);
        TestEqual(TEXT("Repeated overlaps cannot reroll first victim"), First->GetVitalsComponent()->GetHealth(), 100.0f - FirstDamage);
        TestEqual(TEXT("Repeated overlaps cannot reroll second victim"), Second->GetVitalsComponent()->GetHealth(), 100.0f - SecondDamage);
        Combat->Tick(1.0f);
    }

    Asset->DamageRange = FVector2D(5.0, 9.0);
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Random damage also requires authority"), First->GetVitalsComponent()->GetHealth(), 100.0f);
    F.Pawn->SetRole(ROLE_Authority);
    Asset->bRandomizeDamage = false;
    Asset->Damage = 3.5f;
    Asset->DamageRange = FVector2D(std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity());
    Combat->InitiateAttack(Asset, F.Pawn);
    Combat->Tick(0.1f);
    TestEqual(TEXT("Fixed mode preserves fractional damage and ignores hidden range"), First->GetVitalsComponent()->GetHealth(), 96.5f);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "AI/Decorators/BTDecorator_CanAttack.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAICanAttackTest, "FirstPerson.AI.CanAttack", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAICanAttackTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UCombatSubsystem* Combat = F.World->GetSubsystem<UCombatSubsystem>();
    UBTDecorator_CanAttack* Check = NewObject<UBTDecorator_CanAttack>();
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    UAttackAsset* First = NewObject<UAttackAsset>();
    UAttackAsset* Second = NewObject<UAttackAsset>();
    UBTTask_Attack* Task = NewObject<UBTTask_Attack>();
    UBTComposite_Selector* Parent = NewObject<UBTComposite_Selector>();
    AFirstPersonCharacter* Other = F.Spawn(500);
    double Timestamp = -1.0;
    double AfterRead = -1.0;
    TArray<FString> Values;

    BT->RegisterComponent();
    Check->AttackAsset = First;
    First->Cooldown = 1;
    TestEqual(TEXT("Default lower priority abort mode"), Check->GetFlowAbortMode(), EBTFlowAbortMode::LowerPriority);
    TestTrue(TEXT("Unused attack ready without target"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckAttackUsedRecently = true;
    Check->RecencyThreshold = 1;
    TestTrue(TEXT("Never used satisfies not-recent"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->RecencyRequirement = EAttackRecencyRequirement::UsedRecently;
    TestFalse(TEXT("Never used fails recent"), Check->CalculateRawConditionValue(*BT, nullptr));
    Combat->InitiateAttack(First, F.Pawn);
    TestTrue(TEXT("Accepted miss records history"), Combat->GetLastAttackUseTime(F.Pawn, First, false, Timestamp));
    TestFalse(TEXT("Cooldown blocks immediately"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckAttackCooldown = false;
    TestTrue(TEXT("Recent use passes independently"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->RecencyRequirement = EAttackRecencyRequirement::NotUsedRecently;
    TestFalse(TEXT("Not-recent blocks independently"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->RecencyRequirement = EAttackRecencyRequirement::UsedRecently;
    Check->DescribeRuntimeValues(*BT, nullptr, EBTDescriptionVerbosity::Detailed, Values);
    Combat->GetLastAttackUseTime(F.Pawn, First, false, AfterRead);
    TestEqual(TEXT("Inspection does not change history"), AfterRead, Timestamp);
    Check->AttackAsset = Second;
    TestFalse(TEXT("This Attack excludes other assets"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->RecencyScope = EAttackRecencyScope::AnyAttack;
    TestTrue(TEXT("Any Attack includes other assets"), Check->CalculateRawConditionValue(*BT, nullptr));
    TestFalse(TEXT("Different creature has independent history"), Combat->GetLastAttackUseTime(Other, First, true, AfterRead));
    Other->SetRole(ROLE_SimulatedProxy);
    Combat->InitiateAttack(First, Other);
    TestFalse(TEXT("Rejected attack not recorded"), Combat->GetLastAttackUseTime(Other, First, true, AfterRead));
    Other->SetRole(ROLE_Authority);
    Combat->InitiateAttack(Second, Other);
    TestTrue(TEXT("Other creature records its own attack"), Combat->GetLastAttackUseTime(Other, Second, false, AfterRead));
    TestFalse(TEXT("Other creature does not affect this creature"), Combat->GetLastAttackUseTime(F.Pawn, Second, false, AfterRead));
    F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
    Check->AttackAsset = First;
    Check->RecencyScope = EAttackRecencyScope::ThisAttack;
    First->Cooldown = F.World->GetTimeSeconds() - Timestamp;
    Check->RecencyThreshold = First->Cooldown;
    Check->bCheckAttackCooldown = true;
    Check->RecencyRequirement = EAttackRecencyRequirement::NotUsedRecently;
    TestTrue(TEXT("Equality passes cooldown and not-recent"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->RecencyRequirement = EAttackRecencyRequirement::UsedRecently;
    TestFalse(TEXT("Equality is not recent"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckAttackUsedRecently = false;
    Parent->Children.AddDefaulted_GetRef().ChildTask = Task;
    Check->InitializeNode(Parent, 1, 0, 1);
    Check->InitializeParentLink(0);
    TestFalse(TEXT("Missing attached asset does not fall back"), Check->CalculateRawConditionValue(*BT, nullptr));
    Task->Attack = Second;
    TestTrue(TEXT("Task selects its unused asset"), Check->CalculateRawConditionValue(*BT, nullptr));
    Task->Attack = First;
    First->Cooldown = 10;
    TestFalse(TEXT("Task asset change reflected immediately"), Check->CalculateRawConditionValue(*BT, nullptr));
    Parent->Children[0].ChildTask = NewObject<UBTTask_Wait>();
    Check->AttackAsset = Second;
    TestTrue(TEXT("Other node uses manual fallback"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckAttackCooldown = false;
    F.Controller->UnPossess();
    TestTrue(TEXT("Disabled checks need only valid asset"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckAttackCooldown = true;
    TestFalse(TEXT("Enabled checks require attacker"), Check->CalculateRawConditionValue(*BT, nullptr));
    Other->Destroy();
    Combat->Tick(0.1f);
    TestFalse(TEXT("Destroyed creature history unavailable"), Combat->GetLastAttackUseTime(Other, Second, true, AfterRead));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Animation/AnimMontage.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "Animations/Notifies/AnimNotify_AttackBegin.h"
#include "Animations/Notifies/AnimNotify_AttackEnd.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIAttackMontageTest, "FirstPerson.AI.AttackMontageLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIAttackMontageTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UCombatSubsystem* Combat = F.World->GetSubsystem<UCombatSubsystem>();
    UAttackAsset* Asset = NewObject<UAttackAsset>();
    USkeletalMeshComponent* Mesh = F.Pawn->GetMesh();
    UAnimNotify_AttackBegin* Begin = NewObject<UAnimNotify_AttackBegin>();
    UAnimNotify_AttackEnd* End = NewObject<UAnimNotify_AttackEnd>();
    USkeletalMesh* CreatureMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Mesh/SK_Creature_SBJ3008_Faceless.SK_Creature_SBJ3008_Faceless"));
    UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Creatures/SBJ-3008-Faceless/Animations/Idle/Sequences/AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard.AS_Creature_Entity_SBJ3008_Faceless_Idle_Standard"));
    FAttackHitVolume Volume;
    double Timestamp = -1;

    if (!TestNotNull(TEXT("Fixture mesh"), CreatureMesh) || !TestNotNull(TEXT("Fixture sequence"), Sequence))
        return false;

    Mesh->SetSkeletalMesh(CreatureMesh);
    Mesh->SetAnimInstanceClass(UThirdPersonAnimInstance::StaticClass());
    UAnimInstance* Anim = Mesh->GetAnimInstance();
    TArray<FActiveAttack>* Active = FindFProperty<FArrayProperty>(UCombatSubsystem::StaticClass(), TEXT("Attacks"))->ContainerPtrToValuePtr<TArray<FActiveAttack>>(Combat);
    const EVisibilityBasedAnimTickOption PreviousTick = Mesh->VisibilityBasedAnimTickOption;

    if (!TestNotNull(TEXT("Fixture animation instance"), Anim))
        return false;

    Volume.AttackTiming = EAttackTiming::AnimEvent;
    Volume.VolumeName = TEXT("Claw");
    Volume.Duration = 0.01f;
    Asset->HitVolumes.Add(Volume);
    TestFalse(TEXT("Anim Event without montage rejected"), Combat->StartAttack(Asset, F.Pawn).IsValid());
    TestFalse(TEXT("Rejected attack does not record cooldown"), Combat->GetLastAttackUseTime(F.Pawn, Asset, false, Timestamp));
    Asset->AttackAnimation = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"));
    TSharedPtr<FAttackExecutionState> State = Combat->StartAttack(Asset, F.Pawn);

    if (!TestTrue(TEXT("Montage attack accepted"), State.IsValid()))
        return false;

    TestTrue(TEXT("Attack montage plays"), Anim->Montage_IsPlaying(Asset->AttackAnimation));
    TestEqual(TEXT("Server animation ticks even offscreen"), Mesh->VisibilityBasedAnimTickOption, EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);
    Combat->Tick(0.1f);
    TestFalse(TEXT("Volume waits for Begin"), (*Active)[0].HitVolumes[0].bActivated);
    Begin->VolumeName = TEXT("WrongName");
    FBranchingPointNotifyPayload Payload(Mesh, Asset->AttackAnimation, nullptr, State->MontageInstanceID);

    Begin->BranchingPointNotify(Payload);
    TestFalse(TEXT("Wrong name ignored"), (*Active)[0].HitVolumes[0].bActivated);
    Begin->VolumeName = Volume.VolumeName;
    Payload.MontageInstanceID += 1000;
    Begin->BranchingPointNotify(Payload);
    TestFalse(TEXT("Unrelated montage ignored"), (*Active)[0].HitVolumes[0].bActivated);
    Payload.MontageInstanceID = State->MontageInstanceID;
    Begin->BranchingPointNotify(Payload);
    TestTrue(TEXT("Begin opens matching window"), (*Active)[0].HitVolumes[0].bActivated);
    Combat->Tick(0.2f);
    TestFalse(TEXT("Anim Event ignores timed duration"), State->bFinished);
    End->VolumeName = Volume.VolumeName;
    End->BranchingPointNotify(Payload);
    TestTrue(TEXT("End closes matching window"), (*Active)[0].HitVolumes[0].bEnded);
    Begin->BranchingPointNotify(Payload);
    TestTrue(TEXT("Repeated Begin cannot reopen used window"), (*Active)[0].HitVolumes[0].bEnded);
    Combat->Tick(0.1f);
    TestFalse(TEXT("Task waits for montage after hit window"), State->bFinished);

    // Advance actual montage playback to dispatch its natural completion callback.
    for (int32 Index = 0; Index < 300 && !State->bFinished; ++Index)
    {
        Anim->UpdateAnimation(0.1f, false);
        Anim->DispatchQueuedAnimEvents();
        Combat->Tick(0.1f);
    }

    TestTrue(TEXT("Natural montage completion succeeds"), State->bFinished && State->bSucceeded);
    TestEqual(TEXT("Completed attack removed"), Active->Num(), 0);
    TestEqual(TEXT("Mesh tick option restored"), Mesh->VisibilityBasedAnimTickOption, PreviousTick);
    State = Combat->StartAttack(Asset, F.Pawn);
    Anim->Montage_Stop(0.1f, Asset->AttackAnimation);
    Anim->DispatchQueuedAnimEvents();
    Combat->Tick(0.1f);
    TestTrue(TEXT("Interruption fails waiting attack"), State->bFinished && !State->bSucceeded);
    TestEqual(TEXT("Missing Begin does not leak attack"), Active->Num(), 0);
    State = Combat->StartAttack(Asset, F.Pawn);
    const TSharedPtr<FAttackExecutionState> Replacement = Combat->StartAttack(Asset, F.Pawn);

    TestTrue(TEXT("Replacement cancels old execution"), State->bFinished && !State->bSucceeded);
    End->BranchingPointNotify(Payload);
    TestFalse(TEXT("Old notify cannot end replacement window"), (*Active)[0].HitVolumes[0].bEnded);
    Combat->CancelAttack(Replacement);
    TestTrue(TEXT("Explicit cancellation completes as failure"), Replacement->bFinished && !Replacement->bSucceeded);
    TestEqual(TEXT("Cancellation removes attack"), Active->Num(), 0);
    F.Pawn->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client cannot start damaging montage attack"), Combat->StartAttack(Asset, F.Pawn).IsValid());
    F.Pawn->SetRole(ROLE_Authority);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAIAttackTaskCompletionTest, "FirstPerson.AI.AttackTaskCompletion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAIAttackTaskCompletionTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBTComposite_Sequence* Root = NewObject<UBTComposite_Sequence>(Tree);
    UBTTask_Attack* Task = NewObject<UBTTask_Attack>(Tree, TEXT("AttackUnderTest"));
    UBTTask_Wait* Finished = NewObject<UBTTask_Wait>(Tree, TEXT("AfterAttack"));
    UAttackAsset* Asset = NewObject<UAttackAsset>();
    UCombatSubsystem* Combat = F.World->GetSubsystem<UCombatSubsystem>();
    FAttackHitVolume Volume;

    Volume.Duration = 0.2f;
    Asset->HitVolumes.Add(Volume);
    Task->Attack = Asset;
    Finished->WaitTime = 1000;
    Tree->BlackboardAsset = NewObject<UBlackboardData>(Tree);
    Tree->RootNode = Root;
    Root->Children.AddDefaulted(2);
    Root->Children[0].ChildTask = Task;
    Root->Children[1].ChildTask = Finished;
    TestTrue(TEXT("Attack tree starts"), F.Controller->RunBehaviorTree(Tree));
    UBehaviorTreeComponent* BT = Cast<UBehaviorTreeComponent>(F.Controller->GetBrainComponent());

    if (!TestNotNull(TEXT("Attack tree component"), BT))
        return false;

    for (int32 Index = 0; Index < 10; ++Index)
    {
        BT->TickComponent(0.1f, LEVELTICK_All, nullptr);
        Combat->Tick(0.1f);
    }

    TestTrue(TEXT("Completed attack advances to next task"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == TEXT("AfterAttack"));
    BT->StopTree(EBTStopMode::Forced);
    Asset->HitVolumes[0].Duration = 100;
    BT->StartTree(*Tree);

    for (int32 Index = 0; Index < 5; ++Index)
        BT->TickComponent(0.1f, LEVELTICK_All, nullptr);

    TArray<FActiveAttack>* Active = FindFProperty<FArrayProperty>(UCombatSubsystem::StaticClass(), TEXT("Attacks"))->ContainerPtrToValuePtr<TArray<FActiveAttack>>(Combat);

    TestEqual(TEXT("Long attack is running"), Active->Num(), 1);
    BT->StopTree(EBTStopMode::Safe);
    TestEqual(TEXT("Aborting task cancels its execution"), Active->Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAICanAttackAbortsTest, "FirstPerson.AI.CanAttackAborts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAICanAttackAbortsTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBTComposite_Selector* Root = NewObject<UBTComposite_Selector>(Tree);
    UBTTask_Attack* Task = NewObject<UBTTask_Attack>(Tree, TEXT("ObservedAttack"));
    UBTTask_Wait* Wait = NewObject<UBTTask_Wait>(Tree, TEXT("WaitingForAttack"));
    UBTDecorator_CanAttack* Check = NewObject<UBTDecorator_CanAttack>(Tree);
    UAttackAsset* Asset = NewObject<UAttackAsset>();
    UCombatSubsystem* Combat = F.World->GetSubsystem<UCombatSubsystem>();
    FByteProperty* AbortMode = FindFProperty<FByteProperty>(UBTDecorator::StaticClass(), TEXT("FlowAbortMode"));
    AFirstPersonCharacter* Target = F.Spawn(100);
    FAttackHitVolume Volume;

    Tree->BlackboardAsset = NewObject<UBlackboardData>(Tree);
    Tree->RootNode = Root;
    Root->Children.AddDefaulted(2);
    Root->Children[0].ChildTask = Task;
    Root->Children[0].Decorators.Add(Check);
    Root->Children[1].ChildTask = Wait;
    Task->Attack = Asset;
    Wait->WaitTime = 1000;
    Check->bCheckIsWithinRange = true;
    Asset->Range = FVector2D(0, 200);
    Asset->Cooldown = 1;
    Volume.Duration = 100;
    Asset->HitVolumes.Add(Volume);
    F.Controller->SetTarget(Target);
    Check->InitializeNode(Root, 1, 0, 1);
    Check->InitializeParentLink(0);

    for (EBTFlowAbortMode::Type Mode : { EBTFlowAbortMode::None, EBTFlowAbortMode::Self, EBTFlowAbortMode::LowerPriority, EBTFlowAbortMode::Both })
    {
        AbortMode->SetPropertyValue_InContainer(Check, Mode);
        Check->PostLoad();
        TestEqual(TEXT("Loading preserves None and migrates self-aborting modes"), Check->GetFlowAbortMode(), Mode == EBTFlowAbortMode::None ? EBTFlowAbortMode::None : EBTFlowAbortMode::LowerPriority);
        TestTrue(TEXT("Resulting mode is valid under selector"), Check->IsFlowAbortModeValid());
    }

    // Lower Priority observes readiness while waiting without cancelling a committed attack.
    Combat->CancelAttack(Combat->StartAttack(Asset, F.Pawn));
    TestTrue(TEXT("Observed attack tree starts"), F.Controller->RunBehaviorTree(Tree));
    UBehaviorTreeComponent* BT = Cast<UBehaviorTreeComponent>(F.Controller->GetBrainComponent());

    if (!TestNotNull(TEXT("Observed attack tree component"), BT))
        return false;

    for (int32 Index = 0; Index < 4; ++Index)
        BT->TickComponent(0.1f, LEVELTICK_All, nullptr);

    TestTrue(TEXT("Cooldown selects lower priority wait"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == TEXT("WaitingForAttack"));

    for (int32 Index = 0; Index < 16; ++Index)
    {
        F.World->Tick(LEVELTICK_TimeOnly, 0.1f);
        BT->TickComponent(0.1f, LEVELTICK_All, nullptr);
    }

    TestTrue(TEXT("Cooldown expiry interrupts wait and own cooldown does not cancel attack"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == TEXT("ObservedAttack"));
    Target->SetActorLocation(FVector(1000, 0, 0));

    for (int32 Index = 0; Index < 5; ++Index)
        BT->TickComponent(0.1f, LEVELTICK_All, nullptr);

    TestTrue(TEXT("Leaving range does not abort the committed attack"), BT->GetActiveNode() && BT->GetActiveNode()->GetFName() == TEXT("ObservedAttack"));
    const TArray<FActiveAttack>* Active = FindFProperty<FArrayProperty>(UCombatSubsystem::StaticClass(), TEXT("Attacks"))->ContainerPtrToValuePtr<TArray<FActiveAttack>>(Combat);

    TestEqual(TEXT("Combat execution remains active"), Active->Num(), 1);
    BT->StopTree(EBTStopMode::Forced);
    TestEqual(TEXT("Explicit tree stop still cancels execution"), Active->Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISensesVisionTest, "FirstPerson.AI.SensesVision", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISensesVisionTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* Target = F.Spawn(200);
    AActor* Wall = F.World->SpawnActor<AActor>();
    UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
    FSensesEvaluation Observed;
    FSensesEvaluation Lost;

    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10, 50, 200));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(100, 0, 30));
    F.SenseProfile->MaxVisionDistance = 200;
    F.SenseProfile->VisualDetectionDelayRange = FVector2D(0.5f, 0.5f);
    F.SenseProfile->TimeBeforeSightReset = 1.0f;
    F.Senses->EvaluateSenses(F.SenseProfile, 0.5f);
    Observed = F.Senses->GetActorEvaluation(Target);
    TestEqual(TEXT("Candidate retains actor identity"), Observed.Actor.Get(), static_cast<AActor*>(Target));
    TestFalse(TEXT("Wall prevents initial detection"), Observed.bCurrentlySeen);
    TestEqual(TEXT("Blocked candidate has no detection progress"), Observed.TimeInSight, 0.0f);
    TestEqual(TEXT("Never seen position remains unknown"), Observed.Distance, -1.0f);
    TestEqual(TEXT("Blocked strength is zero"), Observed.SightStrength, 0.0f);

    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.25f);
    TestFalse(TEXT("Clear LOS still requires detection delay"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    TestEqual(TEXT("Unconfirmed sight does not sample vitals"), F.Senses->GetActorEvaluation(Target).LastSeenTime, -1.0f);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.25f);
    Observed = F.Senses->GetActorEvaluation(Target);
    TestTrue(TEXT("Detection completes at inclusive distance boundary"), Observed.bCurrentlySeen);
    TestEqual(TEXT("Visible strength defaults to one"), Observed.SightStrength, 1.0f);

    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Target->SetActorLocation(FVector(180, 0, 0));
    Target->GetVitalsComponent()->SetHealth(5);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.6f);
    Lost = F.Senses->GetActorEvaluation(Target);
    TestEqual(TEXT("Occlusion changes detected to lost"), Lost.AwarenessState, EActorAwarenessState::Lost);
    TestFalse(TEXT("Occlusion clears current visibility"), Lost.bCurrentlySeen);
    TestEqual(TEXT("Lost sight has zero strength"), Lost.SightStrength, 0.0f);
    TestEqual(TEXT("Hidden movement does not refresh memory"), Lost.LastSeenLocation, Observed.LastSeenLocation);
    TestEqual(TEXT("Hidden health does not refresh memory"), Lost.ObservedHealthFraction, Observed.ObservedHealthFraction);
    TestEqual(TEXT("Hidden timestamp does not refresh"), Lost.LastSeenTime, Observed.LastSeenTime);
    TestEqual(TEXT("Lost distance uses remembered position"), Lost.Distance, 200.0f);

    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    TestTrue(TEXT("Brief interruption allows immediate reacquisition"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    TestEqual(TEXT("Visible interval resets loss timer"), F.Senses->GetActorEvaluation(Target).TimeSinceSightLost, 0.0f);
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.6f);
    TestTrue(TEXT("Separate interruptions do not accumulate"), F.Senses->GetActorEvaluation(Target).TimeInSight > 0.0f);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.5f);
    TestEqual(TEXT("Long interruption resets detection progress"), F.Senses->GetActorEvaluation(Target).TimeInSight, 0.0f);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.25f);
    TestFalse(TEXT("Long loss requires detection again"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    F.Senses->EvaluateSenses(F.SenseProfile, 0.25f);
    TestTrue(TEXT("Reacquisition after full delay"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);

    // Raise the mesh eye bone above the wall while the root remains blocked.
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    F.Senses->EyeSocketName = F.Pawn->GetMesh()->GetBoneName(0);
    TestFalse(TEXT("Eye bone exists"), F.Senses->EyeSocketName.IsNone());
    F.Pawn->GetMesh()->SetRelativeLocation(FVector(0, 0, 1000));
    F.Senses->EvaluateSenses(F.SenseProfile, 0.5f);
    TestTrue(TEXT("Evaluation traces from eye bone above wall"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    F.Senses->EyeSocketName = TEXT("MissingEye");
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    TestFalse(TEXT("Missing eye falls back to blocked root"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);

    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Target->SetActorLocation(FVector(201, 0, 0));
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    TestFalse(TEXT("Clear actor outside distance remains unseen"), F.Senses->GetActorEvaluation(Target).bCurrentlySeen);
    Target->SetActorLocation(FVector::ZeroVector);
    F.SenseProfile->VisualFalloff.GetRichCurve()->AddKey(0, 1);
    TestEqual(TEXT("Zero distance limit avoids division by zero"), F.Senses->GetVisualStrengthAgainstActor(Target, F.SenseProfile->VisualFalloff, 0), 1.0f);
    TestFalse(TEXT("Compatibility range wrapper rejects self"), F.Senses->IsWithinVisualRange(F.Pawn, 200));
    F.SenseProfile->bHasVision = false;
    F.Senses->EvaluateSenses(F.SenseProfile, 0.1f);
    TestEqual(TEXT("Disabled vision clears observations"), F.Senses->GetNumOfActorsSensing(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAICanAttackSpatialTest, "FirstPerson.AI.CanAttackSpatial", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAICanAttackSpatialTest::RunTest(const FString& Parameters)
{
    AIFoundationTests::FFixture F;
    AFirstPersonCharacter* TargetActor = F.Spawn(200);
    UBTDecorator_CanAttack* Check = NewObject<UBTDecorator_CanAttack>();
    UAttackAsset* Attack = NewObject<UAttackAsset>();
    UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(F.Controller);
    AActor* Wall = F.World->SpawnActor<AActor>();
    UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
    UBlackboardData* Data = NewObject<UBlackboardData>();
    UBehaviorTree* Tree = NewObject<UBehaviorTree>();
    UBlackboardComponent* Blackboard = nullptr;
    FBlackboardEntry Entry;

    TestTrue(TEXT("Max distance inclusive"), F.Senses->IsWithinDistance(TargetActor, 200));
    TestFalse(TEXT("Outside distance"), F.Senses->IsWithinDistance(TargetActor, 199));
    TestTrue(TEXT("Equal min/max inclusive"), F.Senses->IsWithinRange(TargetActor, 200, 200));
    TestFalse(TEXT("Inverted bounds fail"), F.Senses->IsWithinRange(TargetActor, 201, 200));
    TestFalse(TEXT("Negative bounds fail"), F.Senses->IsWithinRange(TargetActor, -1, 200));
    TestFalse(TEXT("Null target fails"), F.Senses->IsWithinDistance(nullptr, 200));
    TestFalse(TEXT("Self target fails"), F.Senses->HasLineOfSightOf(F.Pawn));
    F.Senses->EyeSocketName = TEXT("MissingEye");
    TestTrue(TEXT("Missing eye socket uses root"), F.Senses->GetEyeTransform().Equals(F.Pawn->GetRootComponent()->GetComponentTransform()));
    F.Senses->EyeSocketName = F.Pawn->GetMesh()->GetBoneName(0);
    TestFalse(TEXT("Fixture has a real skeletal bone"), F.Senses->EyeSocketName.IsNone());
    TestTrue(TEXT("Socket/bone location and rotation resolved"), F.Senses->GetEyeTransform().Equals(F.Pawn->GetMesh()->GetSocketTransform(F.Senses->EyeSocketName)));
    F.Senses->EyeSocketName = NAME_None;
    TestTrue(TEXT("Clear LOS"), F.Senses->HasLineOfSightOf(TargetActor));
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10, 50, 200));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(100, 0, 30));
    TestFalse(TEXT("Wall blocks LOS"), F.Senses->HasLineOfSightOf(TargetActor));
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Entry.EntryName = TEXT("SpatialTarget");
    Entry.KeyType = NewObject<UBlackboardKeyType_Object>(Data);
    Cast<UBlackboardKeyType_Object>(Entry.KeyType)->BaseClass = AActor::StaticClass();
    Data->Keys.Add(Entry);
    F.Controller->UseBlackboard(Data, Blackboard);
    BT->RegisterComponent();
    Tree->BlackboardAsset = Data;
    Check->BlackboardKey.SelectedKeyName = Entry.EntryName;
    Check->InitializeFromAsset(*Tree);
    Check->AttackAsset = Attack;
    Attack->Range = FVector2D(100, 200);
    Check->bCheckAttackCooldown = false;
    Check->bCheckIsWithinRange = true;
    Check->bCheckIsFacingTarget = true;
    Check->bCheckHasLineOfSight = true;
    F.Controller->SetTarget(TargetActor);
    TestTrue(TEXT("All spatial checks pass at max range"), Check->CalculateRawConditionValue(*BT, nullptr));
    TargetActor->SetActorLocation(FVector(100, 100, 0));
    TestTrue(TEXT("Facing angle boundary inclusive"), Check->CalculateRawConditionValue(*BT, nullptr));
    TargetActor->SetActorLocation(FVector(-150, 0, 0));
    TestFalse(TEXT("Behind target fails facing"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->bCheckIsFacingTarget = false;
    TestTrue(TEXT("Facing toggle independent"), Check->CalculateRawConditionValue(*BT, nullptr));
    Check->Target = ECheckTargetType::BlackboardKey;
    TestFalse(TEXT("Missing Blackboard actor fails spatial checks"), Check->CalculateRawConditionValue(*BT, nullptr));
    Blackboard->SetValueAsObject(Entry.EntryName, TargetActor);
    F.Controller->SetTarget(nullptr);
    TestTrue(TEXT("Blackboard target independent of controller"), Check->CalculateRawConditionValue(*BT, nullptr));
    TestEqual(TEXT("Queries do not populate observation memory"), F.Senses->GetSensesDebugEvaluations().Num(), 0);
    TestEqual(TEXT("Spatial checks default to lower priority abort"), Check->GetFlowAbortMode(), EBTFlowAbortMode::LowerPriority);
    return true;
}
#endif
