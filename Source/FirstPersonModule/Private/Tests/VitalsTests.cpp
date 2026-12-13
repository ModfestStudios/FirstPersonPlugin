// Copyright (c) Modfest Studios
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/VitalsComponent.h"
#include "Characters/FirstPersonCharacter.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "GameFramework/DamageType.h"
#include "Engine/DamageEvents.h"
#include "UObject/UnrealType.h"
#include <limits>

namespace VitalsTests
{
struct FFixture
{
    UWorld* World;
    AActor* Owner;
    UVitalsComponent* Vitals;
    FFixture()
    {
        const UWorld::InitializationValues Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        Owner = World->SpawnActor<AActor>();
        Vitals = NewObject<UVitalsComponent>(Owner);
        Vitals->RegisterComponent();
    }
    ~FFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsDamageTest, "FirstPerson.Vitals.DamageAndAuthority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsDamageTest::RunTest(const FString& Parameters)
{
    VitalsTests::FFixture Fixture;
    UVitalsComponent* Vitals = Fixture.Vitals;
    AActor* Causer = Fixture.World->SpawnActor<AActor>();
    const FStructProperty* StateProperty = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("VitalsState"));

    TestTrue(TEXT("Component replicates"), Vitals->GetIsReplicated());
    TestFalse(TEXT("Negative damage rejected"), Vitals->ApplyDamage(-25, nullptr, nullptr, nullptr));
    TestFalse(TEXT("Non-finite damage rejected"), Vitals->ApplyDamage(std::numeric_limits<float>::quiet_NaN(), nullptr, nullptr, nullptr));
    Vitals->SetHealth(500);
    TestEqual(TEXT("Healing clamps at maximum"), Vitals->GetHealth(), 100.0f);
    TestTrue(TEXT("Positive damage accepted"), Vitals->ApplyDamage(25, nullptr, Causer, nullptr));
    TestEqual(TEXT("Exactly one subtraction"), Vitals->GetHealth(), 75.0f);
    Fixture.Owner->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client damage rejected"), Vitals->ApplyDamage(100, nullptr, nullptr, nullptr));
    Vitals->SetHealth(1);
    TestFalse(TEXT("Client kill rejected"), Vitals->Kill(nullptr, nullptr, nullptr));
    TestEqual(TEXT("Client cannot change health"), Vitals->GetHealth(), 75.0f);
    Fixture.Owner->SetRole(ROLE_Authority);
    TestTrue(TEXT("Lethal damage accepted"), Vitals->ApplyDamage(100, nullptr, Causer, nullptr));
    TestTrue(TEXT("Default lethal outcome is Dead"), Vitals->IsDead());
    TestEqual(TEXT("Health clamps at zero"), Vitals->GetHealth(), 0.0f);
    TestFalse(TEXT("Repeated kill rejected"), Vitals->Kill(nullptr, nullptr, nullptr));
    TestFalse(TEXT("Dead cannot revive"), Vitals->Revive());
    Vitals->SetHealth(100);
    TestEqual(TEXT("SetHealth cannot resurrect"), Vitals->GetHealth(), 0.0f);
    if (TestNotNull(TEXT("Replicated state reflected"), StateProperty))
    {
        const FCharacterVitalsState* State = StateProperty->ContainerPtrToValuePtr<FCharacterVitalsState>(Vitals);
        TestEqual(TEXT("Actual damage causer preserved"), State->DamageCauser.Get(), Causer);
        TestEqual(TEXT("Missing damage type gets generic fallback"), State->DamageType.Get(), UDamageType::StaticClass());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsRecoveryTest, "FirstPerson.Vitals.IncapacitationAndRecovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsRecoveryTest::RunTest(const FString& Parameters)
{
    VitalsTests::FFixture Fixture;
    UVitalsComponent* Vitals = Fixture.Vitals;
    FBoolProperty* CanIncapacitate = FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bCanBeIncapacitated"));

    TestFalse(TEXT("Incapacitation opt-in"), Vitals->Incapacitate());
    if (!TestNotNull(TEXT("Configuration exists"), CanIncapacitate))
        return false;
    CanIncapacitate->SetPropertyValue_InContainer(Vitals, true);
    Vitals->ApplyDamage(200, nullptr, nullptr, nullptr);
    TestTrue(TEXT("Lethal hit incapacitates when enabled"), Vitals->IsIncapacitated());
    TestFalse(TEXT("Incapacitation is not death"), Vitals->IsDead());
    TestFalse(TEXT("Zero-health revive rejected"), Vitals->Revive(0));
    Vitals->SetHealth(100);
    TestTrue(TEXT("Healing does not bypass explicit revive"), Vitals->IsIncapacitated());
    Fixture.Owner->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client revive rejected"), Vitals->Revive());
    Fixture.Owner->SetRole(ROLE_Authority);
    TestTrue(TEXT("Revival accepted"), Vitals->Revive(25));
    TestEqual(TEXT("Revival returns Alive"), Vitals->GetLifeState(), ECharacterLifeState::Alive);
    TestEqual(TEXT("Restored health"), Vitals->GetHealth(), 25.0f);
    TestTrue(TEXT("Can incapacitate again"), Vitals->Incapacitate());
    Vitals->ApplyDamage(1, nullptr, nullptr, nullptr);
    TestTrue(TEXT("Further damage is fatal"), Vitals->IsDead());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsFacadeTest, "FirstPerson.Vitals.CharacterFacadeAndConfig", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsFacadeTest::RunTest(const FString& Parameters)
{
    VitalsTests::FFixture Fixture;
    AFirstPersonCharacter* Character = Fixture.World->SpawnActor<AFirstPersonCharacter>();
    const UThirdPersonAnimInstance* Defaults = GetDefault<UThirdPersonAnimInstance>();
    const FProperty* HealthProperty = FindFProperty<FProperty>(AFirstPersonCharacter::StaticClass(), TEXT("Health"));
    FPointDamageEvent Hit;
    const FProperty* Rules = FindFProperty<FProperty>(UThirdPersonAnimInstance::StaticClass(), TEXT("HitReactionRules"));

    Character->SetHealth(60);
    TestEqual(TEXT("Character getter forwards to Vitals"), Character->GetHealth(), 60.0f);
    TestEqual(TEXT("Vitals owns health"), Character->GetVitalsComponent()->GetHealth(), 60.0f);
    Character->OnTakeAnyDamage.AddUniqueDynamic(Character, &AFirstPersonCharacter::OnReceiveDamage);
    Character->OnTakePointDamage.AddUniqueDynamic(Character, &AFirstPersonCharacter::OnReceivePointDamage);
    // Exercise Engine point/any-damage dispatch without the Pawn GameMode gate in this isolated world.
    Hit.DamageTypeClass = UDamageType::StaticClass();
    Hit.Damage = 15.0f;
    Character->AActor::TakeDamage(15.0f, Hit, nullptr, Fixture.Owner);
    TestEqual(TEXT("Point damage goes through one health subtraction"), Character->GetHealth(), 45.0f);
    Character->GetVitalsComponent()->ApplyDamage(10, nullptr, nullptr, nullptr);
    TestEqual(TEXT("Component mutation visible through facade"), Character->GetHealth(), 35.0f);
    TestFalse(TEXT("Alive facade"), Character->IsPlayerDead());
    if (TestNotNull(TEXT("Legacy Health property retained"), HealthProperty))
        TestFalse(TEXT("Legacy field no longer replicates"), HealthProperty->HasAnyPropertyFlags(CPF_Net));
    if (TestNotNull(TEXT("Reaction rules reflected"), Rules))
        TestTrue(TEXT("Rules editable on class defaults only"), Rules->HasAllPropertyFlags(CPF_Edit | CPF_DisableEditOnInstance));
    TestTrue(TEXT("No preselected montage assets"), Defaults->GenericDeathReactions.IsEmpty());
    TestTrue(TEXT("No slot override on animation config"), FindFProperty<FProperty>(FReactionAnimation::StaticStruct(), TEXT("SlotName")) == nullptr);
    return true;
}
#endif



#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/VitalsComponent.h"
#include "Characters/FirstPersonCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include <limits>

namespace VitalsNeedsTests
{
struct FFixture
{
    UWorld* World;
    AFirstPersonCharacter* Character;
    UVitalsComponent* Vitals;

    FFixture()
    {
        const UWorld::InitializationValues Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);

        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        Character = World->SpawnActor<AFirstPersonCharacter>();
        Vitals = Character->GetVitalsComponent();
    }

    ~FFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    float Read(EVitalType Vital)
    {
        float Value = 0;

        Vitals->TryGetVitalValue(Vital, false, Value);
        return Value;
    }

    void Calculate(const TCHAR* Function, float Seconds)
    {
        Vitals->ProcessEvent(Vitals->FindFunctionChecked(Function), &Seconds);
    }

    void SetProperty(const TCHAR* Name, float Value)
    {
        FindFProperty<FFloatProperty>(UVitalsComponent::StaticClass(), Name)->SetPropertyValue_InContainer(Vitals, Value);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsNeedsRangesTest, "FirstPerson.Vitals.NeedsRangesAndScaffold", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsNeedsRangesTest::RunTest(const FString& Parameters)
{
    VitalsNeedsTests::FFixture F;
    const TArray<float> Energies = {0, 299, 300, 799, 800, 3499, 3500, 5000};
    const TArray<EEnergyCondition> States = {EEnergyCondition::Critical, EEnergyCondition::Critical, EEnergyCondition::Low, EEnergyCondition::Low, EEnergyCondition::Medium, EEnergyCondition::Medium, EEnergyCondition::High, EEnergyCondition::High};

    for (int32 Index = 0; Index < Energies.Num(); ++Index)
    {
        F.Vitals->SetEnergyReserve(Energies[Index]);
        TestEqual(TEXT("Exact energy range"), F.Vitals->GetEnergyCondition(), States[Index]);
        TestEqual(TEXT("Removed nutrition penalties do not reduce stamina"), F.Vitals->GetCurrentStamina(), 100.0f);
    }

    F.Vitals->SetEnergyReserve(1750);
    TestEqual(TEXT("Energy UI half"), F.Vitals->GetEnergyNormalized(), 0.5f);
    F.Vitals->SetEnergyReserve(5000);
    TestEqual(TEXT("Energy UI clamps"), F.Vitals->GetEnergyNormalized(), 1.0f);
    TestTrue(TEXT("Energy percent allows excess"), F.Vitals->GetEnergyPercent() > 100);
    F.Vitals->SetNeedValue(EVitalType::Hydration, 1500);
    TestEqual(TEXT("Hydration UI half"), F.Vitals->GetHydrationNormalized(), 0.5f);
    F.SetProperty(TEXT("HighEnergy"), 0);
    TestEqual(TEXT("Invalid energy reference"), F.Vitals->GetEnergyPercent(), 0.0f);
    F.SetProperty(TEXT("NormalHydration"), 0);
    TestEqual(TEXT("Invalid hydration reference"), F.Vitals->GetHydrationPercent(), 0.0f);
    TestEqual(TEXT("User stomach fill preserved"), F.Vitals->GetStomachFullness(), 1400.0f);
    TestEqual(TEXT("Stomach percentage uses scalar scaffold"), F.Vitals->GetStomachCapacityPercent(), 70.0f);
    F.SetProperty(TEXT("Energy"), 1000);
    F.SetProperty(TEXT("StomachFullness"), 0);
    TestEqual(TEXT("Empty stomach exposes energy deficit as hunger"), F.Read(EVitalType::Hunger), 80.0f);
    F.SetProperty(TEXT("StomachFullness"), 750);
    TestEqual(TEXT("Half-full stomach halves hunger"), F.Read(EVitalType::Hunger), 40.0f);
    F.SetProperty(TEXT("StomachFullness"), 1500);
    TestEqual(TEXT("Full stomach suppresses hunger"), F.Read(EVitalType::Hunger), 0.0f);
    F.SetProperty(TEXT("StomachFullness"), 2000);
    TestEqual(TEXT("Overfull stomach does not create negative hunger"), F.Read(EVitalType::Hunger), 0.0f);
    F.SetProperty(TEXT("StomachFullness"), 0);
    F.SetProperty(TEXT("Energy"), 5000);
    TestEqual(TEXT("Full energy suppresses hunger with an empty stomach"), F.Read(EVitalType::Hunger), 0.0f);
    F.SetProperty(TEXT("Energy"), 0);
    TestEqual(TEXT("Empty energy and stomach reach maximum hunger"), F.Read(EVitalType::Hunger), 100.0f);
    F.Vitals->TickComponent(2, LEVELTICK_All, nullptr);
    TestEqual(TEXT("Digestion synchronizes empty contents to zero fill"), F.Vitals->GetStomachFullness(), 0.0f);
    F.SetProperty(TEXT("Energy"), 299);
    F.Character->SetRole(ROLE_SimulatedProxy);
    TestEqual(TEXT("Client derives condition from replicated energy without cache"), F.Vitals->GetEnergyCondition(), EEnergyCondition::Critical);
    TestFalse(TEXT("Client energy setter blocked"), F.Vitals->SetEnergyReserve(1000));
    F.Character->SetRole(ROLE_Authority);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsNeedsDepletionTest, "FirstPerson.Vitals.NeedsActivityAndTemperature", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsNeedsDepletionTest::RunTest(const FString& Parameters)
{
    VitalsNeedsTests::FFixture F;
    UCharacterMovementComponent* Movement = F.Character->GetCharacterMovement();
    const auto CheckLoss = [&](const TCHAR* Label, float Expected)
    {
        F.Vitals->SetEnergyReserve(1000);
        F.Vitals->SetNeedValue(EVitalType::Hydration, 1000);
        F.Calculate(TEXT("CalculateEnergy"), 10);
        F.Calculate(TEXT("CalculateHydration"), 10);
        TestTrue(Label, FMath::IsNearlyEqual(F.Read(EVitalType::Energy), 1000 - Expected, 0.002f));
        TestTrue(Label, FMath::IsNearlyEqual(F.Read(EVitalType::Hydration), 1000 - Expected, 0.002f));
    };

    Movement->SetMovementMode(MOVE_Walking);
    Movement->Velocity = FVector::ZeroVector;
    F.SetProperty(TEXT("Temperature"), 37);
    CheckLoss(TEXT("Idle rates"), 0.1f);
    F.Character->SetIsSprinting(true);
    CheckLoss(TEXT("Stationary sprint uses idle"), 0.1f);
    F.Character->SetIsSprinting(false);
    Movement->Velocity = FVector(100, 0, 0);
    CheckLoss(TEXT("Walking rates"), 1.0f);
    Movement->Velocity = FVector(280, 0, 0);
    CheckLoss(TEXT("Jogging rates"), 3.0f);
    F.Character->SetIsSprinting(true);
    Movement->Velocity = FVector(850, 0, 0);
    CheckLoss(TEXT("Sprinting rates"), 6.0f);
    const TArray<float> Temperatures = {F.Vitals->ColdThreshold, F.Vitals->FreezingThreshold, F.Vitals->HypothermiaThreshold, F.Vitals->WarmThreshold, F.Vitals->HotThreshold, F.Vitals->HyperthermiaThreshold};
    const TArray<float> Losses = {8, 9.5f, 10.5f, 8, 10, 12};

    for (int32 Index = 0; Index < Temperatures.Num(); ++Index)
    {
        F.SetProperty(TEXT("Temperature"), Temperatures[Index]);
        F.Vitals->SetEnergyReserve(1000);
        F.Vitals->SetNeedValue(EVitalType::Hydration, 1000);
        F.Calculate(Index < 3 ? TEXT("CalculateEnergy") : TEXT("CalculateHydration"), 10);
        TestTrue(TEXT("Only highest applicable temperature penalty"), FMath::IsNearlyEqual(F.Read(Index < 3 ? EVitalType::Energy : EVitalType::Hydration), 1000 - Losses[Index], 0.002f));
    }

    F.Vitals->SetEnergyReserve(1000);
    F.Character->SetRole(ROLE_SimulatedProxy);
    F.Calculate(TEXT("CalculateEnergy"), 10);
    TestEqual(TEXT("Client depletion blocked"), F.Read(EVitalType::Energy), 1000.0f);
    F.Character->SetRole(ROLE_Authority);
    F.Calculate(TEXT("CalculateEnergy"), std::numeric_limits<float>::quiet_NaN());
    TestEqual(TEXT("Invalid delta ignored"), F.Read(EVitalType::Energy), 1000.0f);
    F.Vitals->SetHealth(0);
    F.Calculate(TEXT("CalculateEnergy"), 10);
    TestEqual(TEXT("Dead depletion blocked"), F.Read(EVitalType::Energy), 1000.0f);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsDigestionTest, "FirstPerson.Vitals.DigestionProcessing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsDigestionTest::RunTest(const FString& Parameters)
{
    VitalsNeedsTests::FFixture F;
    FArrayProperty* ContentsProperty = FindFProperty<FArrayProperty>(UVitalsComponent::StaticClass(), TEXT("StomachContent"));
    TArray<FStomachContent>& Contents = *ContentsProperty->ContainerPtrToValuePtr<TArray<FStomachContent>>(F.Vitals);
    FStomachContent Food;

    Food.RemainingVolume = 100;
    Food.RemainingCalories = 200;
    Food.RemainingWater = 300;

    for (int32 Count = 1; Count <= 4; ++Count)
    {
        Contents.Init(Food, Count);
        F.SetProperty(TEXT("Energy"), 1000);
        F.SetProperty(TEXT("Hydration"), 1000);
        F.Calculate(TEXT("DigestStomach"), 1);

        for (const FStomachContent& Content : Contents)
        {
            TestTrue(TEXT("Equal share of one base rate"), FMath::IsNearlyEqual(Content.RemainingVolume, 100.0f - 1.7f / Count, 0.001f));
        }

        TestTrue(TEXT("Stomach fill follows contents"), FMath::IsNearlyEqual(F.Vitals->GetStomachFullness(), Count * 100.0f - 1.7f, 0.001f));
        TestTrue(TEXT("Proportional calories absorbed"), FMath::IsNearlyEqual(F.Read(EVitalType::Energy), 1003.4f, 0.001f));
        TestTrue(TEXT("Proportional water absorbed"), FMath::IsNearlyEqual(F.Read(EVitalType::Hydration), 1005.1f, 0.001f));
    }

    Contents.Init(Food, 1);
    Contents[0].DigestionRateMultiplier = 0.5f;
    F.Calculate(TEXT("DigestStomach"), 1);
    TestTrue(TEXT("Single slow entry retains half speed"), FMath::IsNearlyEqual(Contents[0].RemainingVolume, 99.15f, 0.001f));
    Contents.Init(Food, 2);
    Contents[0].DigestionRateMultiplier = 0.5f;
    Contents[1].DigestionRateMultiplier = 2.0f;
    F.Calculate(TEXT("DigestStomach"), 1);
    TestTrue(TEXT("Half-speed share"), FMath::IsNearlyEqual(Contents[0].RemainingVolume, 99.575f, 0.001f));
    TestTrue(TEXT("Double-speed share"), FMath::IsNearlyEqual(Contents[1].RemainingVolume, 98.3f, 0.001f));

    Contents.Init(Food, 1);
    Contents[0].DigestionRateMultiplier = 0;
    F.Calculate(TEXT("DigestStomach"), 10);
    TestEqual(TEXT("Zero multiplier pauses entry"), Contents[0].RemainingVolume, 100.0f);
    Contents[0].DigestionRateMultiplier = 1;
    F.SetProperty(TEXT("DigestionBaseRate"), -1);
    F.Calculate(TEXT("DigestStomach"), 10);
    TestEqual(TEXT("Negative rate clamped"), Contents[0].RemainingVolume, 100.0f);
    F.SetProperty(TEXT("DigestionBaseRate"), 1.7f);
    F.Calculate(TEXT("DigestStomach"), -1);
    F.Calculate(TEXT("DigestStomach"), 0);
    TestEqual(TEXT("Invalid delta ignored"), Contents[0].RemainingVolume, 100.0f);
    F.Character->SetRole(ROLE_SimulatedProxy);
    F.Calculate(TEXT("DigestStomach"), 1);
    TestEqual(TEXT("Client digestion blocked"), Contents[0].RemainingVolume, 100.0f);
    F.Character->SetRole(ROLE_Authority);

    Contents.Init(Food, 1);
    F.SetProperty(TEXT("Energy"), 1000);
    F.SetProperty(TEXT("Hydration"), 1000);
    F.Calculate(TEXT("DigestStomach"), 1000);
    TestTrue(TEXT("Completed entry removed"), Contents.IsEmpty());
    TestEqual(TEXT("Entire calorie content absorbed"), F.Read(EVitalType::Energy), 1200.0f);
    TestEqual(TEXT("Entire water content absorbed"), F.Read(EVitalType::Hydration), 1300.0f);
    F.Calculate(TEXT("DigestStomach"), 1000);
    TestEqual(TEXT("No double absorption"), F.Read(EVitalType::Energy), 1200.0f);
    TestEqual(TEXT("Empty stomach fill"), F.Vitals->GetStomachFullness(), 0.0f);
    Contents.Init(Food, 1);
    F.SetProperty(TEXT("Energy"), 4999);
    F.SetProperty(TEXT("Hydration"), 4999);
    F.Calculate(TEXT("DigestStomach"), 1000);
    TestEqual(TEXT("Energy storage cap"), F.Read(EVitalType::Energy), 5000.0f);
    TestEqual(TEXT("Water storage cap"), F.Read(EVitalType::Hydration), 5000.0f);
    Contents.Init(Food, 1);
    F.Vitals->SetHealth(0);
    F.Calculate(TEXT("DigestStomach"), 1);
    TestEqual(TEXT("Dead digestion blocked"), Contents[0].RemainingVolume, 100.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsStartingFullnessTest, "FirstPerson.Vitals.StartingFullnessAndFood", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsStartingFullnessTest::RunTest(const FString& Parameters)
{
    VitalsNeedsTests::FFixture F;
    FStomachContent Food;
    FArrayProperty* ContentsProperty = FindFProperty<FArrayProperty>(UVitalsComponent::StaticClass(), TEXT("StomachContent"));
    TArray<FStomachContent>& Contents = *ContentsProperty->ContainerPtrToValuePtr<TArray<FStomachContent>>(F.Vitals);

    Food.RemainingVolume = 200.0f;
    Food.RemainingCalories = 400.0f;
    Food.RemainingWater = 600.0f;
    F.SetProperty(TEXT("StomachFullness"), 800.0f);
    F.SetProperty(TEXT("Energy"), 1000.0f);
    F.SetProperty(TEXT("Hydration"), 1000.0f);
    F.SetProperty(TEXT("DigestionBaseRate"), 20.0f);
    TestFalse(TEXT("Food before initialization rejected"), F.Vitals->AddStomachContent(Food));
    F.Character->DispatchBeginPlay();
    TestEqual(TEXT("Configured fullness retained at spawn"), F.Vitals->GetStomachFullness(), 800.0f);
    TestTrue(TEXT("Starting fullness needs no food entries"), Contents.IsEmpty());
    F.Calculate(TEXT("DigestStomach"), 1.0f);
    TestEqual(TEXT("Starting fullness digests gradually"), F.Vitals->GetStomachFullness(), 780.0f);
    TestEqual(TEXT("Starting volume grants no energy"), F.Read(EVitalType::Energy), 1000.0f);
    TestEqual(TEXT("Starting volume grants no water"), F.Read(EVitalType::Hydration), 1000.0f);
    TestTrue(TEXT("Food accepted"), F.Vitals->AddStomachContent(Food));
    TestEqual(TEXT("Food increases total immediately"), F.Vitals->GetStomachFullness(), 980.0f);
    F.Calculate(TEXT("DigestStomach"), 1.0f);
    TestEqual(TEXT("Initial volume and food share one base rate"), F.Vitals->GetStomachFullness(), 960.0f);
    TestEqual(TEXT("Food receives half of digestion rate"), Contents[0].RemainingVolume, 190.0f);
    TestEqual(TEXT("Only food grants energy"), F.Read(EVitalType::Energy), 1020.0f);
    TestEqual(TEXT("Only food grants water"), F.Read(EVitalType::Hydration), 1030.0f);
    Food.RemainingVolume = 1041.0f;
    TestFalse(TEXT("Oversized portion rejected"), F.Vitals->AddStomachContent(Food));
    TestEqual(TEXT("Rejected portion leaves fullness unchanged"), F.Vitals->GetStomachFullness(), 960.0f);
    Food.RemainingVolume = 1040.0f;
    TestTrue(TEXT("Exact remaining capacity accepted"), F.Vitals->AddStomachContent(Food));
    TestEqual(TEXT("Total includes initial volume at capacity"), F.Vitals->GetStomachFullness(), 2000.0f);
    F.Character->SetRole(ROLE_SimulatedProxy);
    F.Calculate(TEXT("DigestStomach"), 1000.0f);
    TestEqual(TEXT("Client cannot digest initial volume"), F.Vitals->GetStomachFullness(), 2000.0f);
    F.Character->SetRole(ROLE_Authority);
    F.Calculate(TEXT("DigestStomach"), 1000.0f);
    TestEqual(TEXT("All volume eventually empties"), F.Vitals->GetStomachFullness(), 0.0f);
    TestTrue(TEXT("All food entries removed"), Contents.IsEmpty());
    F.Character->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client cannot add food"), F.Vitals->AddStomachContent(Food));
    F.Character->SetRole(ROLE_Authority);
    Food.RemainingVolume = std::numeric_limits<float>::quiet_NaN();
    TestFalse(TEXT("Invalid volume rejected"), F.Vitals->AddStomachContent(Food));
    Food.RemainingVolume = 100.0f;
    Food.RemainingCalories = -1.0f;
    TestFalse(TEXT("Negative nutrients rejected"), F.Vitals->AddStomachContent(Food));
    Food.RemainingCalories = 0.0f;
    Food.DigestionRateMultiplier = std::numeric_limits<float>::infinity();
    TestFalse(TEXT("Invalid digestion multiplier rejected"), F.Vitals->AddStomachContent(Food));
    Food.DigestionRateMultiplier = 1.0f;
    F.Vitals->SetHealth(0.0f);
    TestFalse(TEXT("Dead owner cannot add food"), F.Vitals->AddStomachContent(Food));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVitalsFullnessSpawnRangeTest, "FirstPerson.Vitals.FullnessSpawnRanges", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVitalsFullnessSpawnRangeTest::RunTest(const FString& Parameters)
{
    const TArray<FVector2D> Ranges = { FVector2D(300.0, 700.0), FVector2D(6000.0, 7000.0), FVector2D(900.0, 100.0), FVector2D(-200.0, -100.0), FVector2D(std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()) };
    const TArray<FVector2D> ExpectedRanges = { FVector2D(300.0, 700.0), FVector2D(2000.0, 2000.0), FVector2D(900.0, 900.0), FVector2D(0.0, 0.0), FVector2D(0.0, 0.0) };

    for (int32 Index = 0; Index < Ranges.Num(); ++Index)
    {
        VitalsNeedsTests::FFixture F;
        FStructProperty* RangeProperty = FindFProperty<FStructProperty>(UVitalsComponent::StaticClass(), TEXT("StomachFullnessRange"));
        FBoolProperty* RandomizeProperty = FindFProperty<FBoolProperty>(UVitalsComponent::StaticClass(), TEXT("bRandomizeStomachFullness"));

        *RangeProperty->ContainerPtrToValuePtr<FVector2D>(F.Vitals) = Ranges[Index];
        RandomizeProperty->SetPropertyValue_InContainer(F.Vitals, true);
        F.Character->DispatchBeginPlay();
        TestTrue(TEXT("Spawn fullness stays in sanitized range"), F.Vitals->GetStomachFullness() >= ExpectedRanges[Index].X && F.Vitals->GetStomachFullness() <= ExpectedRanges[Index].Y);
        F.Calculate(TEXT("DigestStomach"), 0.0f);
        TestTrue(TEXT("Zero elapsed time retains starting fullness"), F.Vitals->GetStomachFullness() >= ExpectedRanges[Index].X && F.Vitals->GetStomachFullness() <= ExpectedRanges[Index].Y);
    }

    return true;
}
#endif
