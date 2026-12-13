// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/VitalsComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/DamageType.h"

#include "Characters/FirstPersonCharacter.h"

/*components*/
#include "Components/TemperatureComponent.h"
#include "Components/FirstPersonMovementComponent.h"

/*engine*/
#include "Engine/World.h"
#include "GameModes/FirstPersonWorldSettings.h"
#include "Subsystems/WeatherSubsystem.h"
#include "Subsystems/WorldSubsystem.h"

// Sets default values for this component's properties
UVitalsComponent::UVitalsComponent()
{	
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.025f;
}

void UVitalsComponent::InitializeComponent()
{
	Super::InitializeComponent();

	OwningCharacter = Cast<AFirstPersonCharacter>(GetOwner());
}


// Called when the game starts
void UVitalsComponent::BeginPlay()
{
	Super::BeginPlay();

    if (HasAuthority())
    {
        MaxHealth = FMath::IsFinite(MaxHealth) ? FMath::Max(1.0f, MaxHealth) : 100.0f;
        MaxEnergy = FMath::IsFinite(MaxEnergy) ? FMath::Max(1.0f, MaxEnergy) : 5000.0f;
        MaxStomachCapacity = FMath::IsFinite(MaxStomachCapacity) ? FMath::Max(1.0f, MaxStomachCapacity) : 2000.0f;
        VitalsState.Health = FMath::IsFinite(InitialHealth) ? FMath::Clamp(InitialHealth, 0.01f, MaxHealth) : MaxHealth;
        
        /*initialize energy*/
        if (bRandomizeEnergy)
        {
            /*initialize & clamp*/
            const float MinEnergy = FMath::Clamp(EnergyRange.X, 0.0f, MaxEnergy);
            const float MaxStartingEnergy = FMath::Clamp(EnergyRange.Y, MinEnergy, MaxEnergy);

            /*apply random energy*/
            Energy = FMath::FRandRange(MinEnergy, MaxStartingEnergy);
        }
        else
        {
            Energy = FMath::Clamp(Energy, 0.0f, MaxEnergy);
        }

        // Initialize nutrient-free starting volume.
        if (bRandomizeStomachFullness)
        {
            const float MinFullness = FMath::IsFinite(StomachFullnessRange.X) ? float(FMath::Clamp(StomachFullnessRange.X, 0.0, double(MaxStomachCapacity))) : 0.0f;
            const float MaxFullness = FMath::IsFinite(StomachFullnessRange.Y) ? float(FMath::Clamp(StomachFullnessRange.Y, double(MinFullness), double(MaxStomachCapacity))) : MinFullness;

            StomachFullness = FMath::FRandRange(MinFullness, MaxFullness);
        }
        else
        {
            StomachFullness = FMath::IsFinite(StomachFullness) ? FMath::Clamp(StomachFullness, 0.0f, MaxStomachCapacity) : 0.0f;
        }

        InitialStomachFullness = StomachFullness;
    }

	if(!OwningCharacter)
		OwningCharacter = Cast<AFirstPersonCharacter>(GetOwner());
}


// Called every frame
void UVitalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	/*calculate first*/			
    CalculateTemperature(DeltaTime); //we calculate our body's temperature first
    CalculateHydration(DeltaTime); //then how hydrated we are
    CalculateEnergy(DeltaTime); //3rd how much energy we're consuming
    CalculateStamina(DeltaTime); //4th then how much stamina we're currently burning through

    /*process stomach content*/
    DigestStomach(DeltaTime);
    
	/*apply damages based on conditions*/
	ApplyDamageFromTemperature(DeltaTime);
}

//=============================
//=======HEALTH / LIFE=========
//=============================
void UVitalsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UVitalsComponent, VitalsState);
    DOREPLIFETIME(UVitalsComponent, MaxHealth);
    DOREPLIFETIME(UVitalsComponent, Energy);
    DOREPLIFETIME(UVitalsComponent, StomachFullness);
    DOREPLIFETIME(UVitalsComponent, MaxStomachCapacity);
    DOREPLIFETIME(UVitalsComponent, Hydration);
    DOREPLIFETIME(UVitalsComponent, Fatigue);
}

float UVitalsComponent::GetHealth() const
{
    return VitalsState.Health;
}

float UVitalsComponent::GetMaxHealth() const
{
    return MaxHealth;
}

ECharacterLifeState UVitalsComponent::GetLifeState() const
{
    return VitalsState.LifeState;
}

bool UVitalsComponent::IsDead() const
{
    return GetLifeState() == ECharacterLifeState::Dead;
}

bool UVitalsComponent::IsIncapacitated() const
{
    return GetLifeState() == ECharacterLifeState::Incapacitated;
}

int32 UVitalsComponent::GetLifeStateRevision() const
{
    return VitalsState.LifeStateRevision;
}

void UVitalsComponent::SetHealth(float NewHealth)
{
    const FCharacterVitalsState PreviousState = VitalsState;

    if (!HasAuthority() || !FMath::IsFinite(NewHealth) || GetLifeState() != ECharacterLifeState::Alive)
        return;
    if (NewHealth <= 0.0f)
    {
        ApplyDamage(VitalsState.Health, GetDefault<UDamageType>(), nullptr, nullptr);
        return;
    }
    VitalsState.Health = FMath::Clamp(NewHealth, 0.0f, MaxHealth);
    if (VitalsState.Health != PreviousState.Health)
        NotifyVitalsChanged(PreviousState);
}

bool UVitalsComponent::ApplyDamage(float Damage, const UDamageType* DamageType, AActor* DamageCauser, AController* Instigator)
{
    FCharacterDamageContext Context;

    Context.Damage = Damage;
    Context.DamageType = DamageType ? DamageType->GetClass() : UDamageType::StaticClass();
    Context.DamageCauser = DamageCauser;
    Context.Instigator = Instigator;
    return ApplyDamageContext(Context);
}

bool UVitalsComponent::ApplyDamageContext(const FCharacterDamageContext& Context)
{
    const FCharacterVitalsState PreviousState = VitalsState;
    AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner());

    if (!HasAuthority() || !FMath::IsFinite(Context.Damage) || Context.Damage <= 0.0f || IsDead())
        return false;
    LastDamageContext = Context;
    if (!LastDamageContext.DamageType)
        LastDamageContext.DamageType = UDamageType::StaticClass();
    if (LastDamageContext.TravelDirection.ContainsNaN())
        LastDamageContext.TravelDirection = FVector::ZeroVector;
    if (Character)
        Character->ResolveDamageContext(LastDamageContext);
    VitalsState.DamageType = LastDamageContext.DamageType;
    VitalsState.DamageCauser = Context.DamageCauser;
    VitalsState.DamageInstigator = Context.Instigator;
    VitalsState.Health = FMath::Max(0.0f, VitalsState.Health - Context.Damage);
    if (IsIncapacitated())
        VitalsState.LifeState = ECharacterLifeState::Dead;
    else if (VitalsState.Health <= 0.0f)
        VitalsState.LifeState = bCanBeIncapacitated ? ECharacterLifeState::Incapacitated : ECharacterLifeState::Dead;
    NotifyVitalsChanged(PreviousState);
    if (Character)
        Character->HandleDamageReaction(LastDamageContext);
    return true;
}

bool UVitalsComponent::Kill(const UDamageType* DamageType, AActor* DamageCauser, AController* Instigator)
{
    const FCharacterVitalsState PreviousState = VitalsState;

    if (!HasAuthority() || IsDead())
        return false;

    LastDamageContext = FCharacterDamageContext();
    LastDamageContext.Damage = VitalsState.Health;
    LastDamageContext.DamageType = DamageType ? DamageType->GetClass() : UDamageType::StaticClass();
    LastDamageContext.DamageCauser = DamageCauser;
    LastDamageContext.Instigator = Instigator;
    VitalsState.Health = 0.0f;
    VitalsState.LifeState = ECharacterLifeState::Dead;
    VitalsState.DamageType = DamageType ? DamageType->GetClass() : UDamageType::StaticClass();
    VitalsState.DamageCauser = DamageCauser;
    VitalsState.DamageInstigator = Instigator;
    NotifyVitalsChanged(PreviousState);

    if (AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner()))
        Character->HandleDamageReaction(LastDamageContext);
    return true;
}

bool UVitalsComponent::Incapacitate()
{
    const FCharacterVitalsState PreviousState = VitalsState;

    if (!HasAuthority() || !bCanBeIncapacitated || GetLifeState() != ECharacterLifeState::Alive)
        return false;
    LastDamageContext = FCharacterDamageContext();
    VitalsState = FCharacterVitalsState();
    VitalsState.Health = 0.0f;
    VitalsState.LifeState = ECharacterLifeState::Incapacitated;
    NotifyVitalsChanged(PreviousState);
    if (AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner()))
        Character->HandleDamageReaction(LastDamageContext);
    return true;
}

bool UVitalsComponent::Revive(float RestoredHealth)
{
    if (!HasAuthority() || !IsIncapacitated() || !FMath::IsFinite(RestoredHealth) || RestoredHealth <= 0)
        return false;
    if (AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner()))
        return Character->BeginRecovery(RestoredHealth);
    return CompleteRevival(RestoredHealth);
}

bool UVitalsComponent::CompleteRevival(float RestoredHealth)
{
    const FCharacterVitalsState PreviousState = VitalsState;

    if (!HasAuthority() || !IsIncapacitated() || !FMath::IsFinite(RestoredHealth) || RestoredHealth <= 0.0f)
        return false;
    VitalsState = FCharacterVitalsState();
    VitalsState.Health = FMath::Clamp(RestoredHealth, 0.01f, MaxHealth);
    NotifyVitalsChanged(PreviousState);
    return true;
}

bool UVitalsComponent::HasAuthority() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

void UVitalsComponent::OnRep_VitalsState(FCharacterVitalsState PreviousState)
{
    NotifyVitalsChanged(PreviousState);
}

void UVitalsComponent::NotifyVitalsChanged(const FCharacterVitalsState& PreviousState)
{
    AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner());

    if (HasAuthority() && PreviousState.LifeState != VitalsState.LifeState)
        VitalsState.LifeStateRevision = PreviousState.LifeStateRevision + 1;
    if (Character)
        Character->HandleVitalsChanged(PreviousState, VitalsState);
    OnVitalsChanged.Broadcast(PreviousState, VitalsState);
    if (HasAuthority())
        GetOwner()->ForceNetUpdate();
}

//==================== NEEDS ====================
bool UVitalsComponent::TryGetVitalValue(EVitalType Vital, bool bPercentOfMaximum, float& Value) const
{
    Value = 0;
    switch (Vital)
    {
    case EVitalType::Health: Value = bPercentOfMaximum ? GetHealth() * 100 / FMath::Max(1.0f, MaxHealth) : GetHealth(); break;
    case EVitalType::Stamina: Value = bPercentOfMaximum ? GetCurrentStamina() * 100 / FMath::Max(1.0f, GetMaxStamina()) : GetCurrentStamina(); break;
    case EVitalType::Hunger: Value = GetHunger(); break;
    case EVitalType::Hydration: Value = Hydration; break;
    case EVitalType::Fatigue: Value = Fatigue; break;
    case EVitalType::Energy: Value = bPercentOfMaximum ? GetEnergyReservePercent() : Energy; break;
    case EVitalType::StomachVolume: Value = bPercentOfMaximum ? GetStomachCapacityPercent() : GetStomachFullness(); break;
    case EVitalType::Temperature:
        if (bPercentOfMaximum)
            return false;
        Value = Temperature;
        break;
    default: return false;
    }
    return FMath::IsFinite(Value);
}

bool UVitalsComponent::SetNeedValue(EVitalType Vital, float Value)
{
    if (!HasAuthority() || !FMath::IsFinite(Value))
        return false;

    Value = FMath::Clamp(Value, 0.0f, Vital == EVitalType::Hydration && FMath::IsFinite(MaxHydration) ? FMath::Max(0.0f, MaxHydration) : 100.0f);
    switch (Vital)
    {
    case EVitalType::Hunger: return SetEnergyReserve(float(double(MaxEnergy) * (100.0 - Value) / 100.0));
    case EVitalType::Hydration: Hydration = Value; break;
    case EVitalType::Fatigue: Fatigue = Value; break;
    default: return false;
    }
    GetOwner()->ForceNetUpdate();
    return true;
}


bool UVitalsComponent::SetVitalValue(ESetVitalType Vital, float Value)
{
    if (!HasAuthority() || !FMath::IsFinite(Value) || IsDead())
        return false;

    switch (Vital)
    {
    case ESetVitalType::Health:
        if (GetLifeState() != ECharacterLifeState::Alive || !FMath::IsFinite(MaxHealth) || MaxHealth <= 0.0f)
            return false;

        SetHealth(Value);
        return true;
    case ESetVitalType::StomachFullness:
    {
        float FoodVolume = 0.0f;

        if (!HasBegunPlay() || !FMath::IsFinite(MaxStomachCapacity) || MaxStomachCapacity <= 0.0f)
            return false;

        for (const FStomachContent& Content : StomachContent)
            FoodVolume += Content.RemainingVolume;

        if (!FMath::IsFinite(FoodVolume) || FoodVolume < 0.0f || FoodVolume > MaxStomachCapacity)
            return false;

        StomachFullness = FMath::Clamp(Value, FoodVolume, MaxStomachCapacity);
        InitialStomachFullness = StomachFullness - FoodVolume;
        break;
    }
    case ESetVitalType::Energy:
        return SetEnergyReserve(Value);
    case ESetVitalType::Hydration:
        if (!FMath::IsFinite(MaxHydration) || MaxHydration < 0.0f)
            return false;

        Hydration = FMath::Clamp(Value, 0.0f, MaxHydration);
        break;
    case ESetVitalType::Stamina:
    case ESetVitalType::ReserveStamina:
        if (!FMath::IsFinite(MaxStamina) || MaxStamina < 0.0f || !FMath::IsFinite(ReserveStamina))
            return false;

        if (Vital == ESetVitalType::ReserveStamina)
        {
            ReserveStamina = FMath::Clamp(Value, 0.0f, MaxStamina);
            Stamina = FMath::Clamp(Stamina, 0.0f, ReserveStamina);
        }
        else
        {
            Stamina = FMath::Clamp(Value, 0.0f, FMath::Clamp(ReserveStamina, 0.0f, MaxStamina));
        }

        break;
    case ESetVitalType::Temperature:
        Temperature = Value;
        break;
    case ESetVitalType::Fatigue:
        Fatigue = FMath::Clamp(Value, 0.0f, 100.0f);
        break;
    default:
        return false;
    }

    GetOwner()->ForceNetUpdate();
    return true;
}

/*GetHunger() -  Multiplies energy deficit by stomach emptiness, then scales the result to 0-100 hunger
* Hunger is a calculated property - determined by how much energy + stomach content is missing
* If one is full, and the other is empty we're still satiated
* We multiply our Energy/StomachFullness (both between 0 and 1) by each other then by 100 to determine our hunger from 0-100
* For example: half energy (0.5) and half-full stomach (0.5) gives us 25% hunger
* Full energy or full stomach gives 0% hunger; no energy and an empty stomach gives 100%
*/
float UVitalsComponent::GetHunger() const
{
    const float EnergyDeficit = GetEnergyDeficitNormalized();
    const float StomachEmptiness = 1.0f - GetStomachFullnessNormalized();

    return FMath::Clamp(EnergyDeficit * StomachEmptiness * 100.0f, 0.0f, 100.0f);
}

float UVitalsComponent::GetHungerNormalized() const
{
    return GetHunger() / 100.0f;
}

//==================== DIGESTION ====================
void UVitalsComponent::DigestStomach(float DeltaTime)
{
    int32 ContentCount = InitialStomachFullness > 0.0f ? 1 : 0;
    float RemainingStomachVolume = 0.0f;
    float AbsorbedCalories = 0.0f;
    float AbsorbedWater = 0.0f;

    if (!HasAuthority() || IsDead() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0.0f)
        return;

    const float DigestionRate = GetDigestionRate();

    // Share the base rate across nonempty entries.
    for (const FStomachContent& Content : StomachContent)
    {
        if (Content.RemainingVolume > 0.0f)
            ++ContentCount;
    }

    const float VolumePerEntry = ContentCount > 0 ? FMath::Max(0.0f, DigestionRate) * DeltaTime / ContentCount : 0.0f;

    // Starting volume shares the same rate as one normal food entry.
    InitialStomachFullness = FMath::Max(0.0f, InitialStomachFullness - VolumePerEntry);
    RemainingStomachVolume = InitialStomachFullness;

    for (FStomachContent& Content : StomachContent)
    {
        const float Volume = FMath::Max(0.0f, Content.RemainingVolume);
        const float Calories = FMath::Max(0.0f, Content.RemainingCalories);
        const float Water = FMath::Max(0.0f, Content.RemainingWater);
        const float DigestedVolume = FMath::Clamp(VolumePerEntry * FMath::Max(0.0f, Content.DigestionRateMultiplier), 0.0f, Volume);
        const float DigestedFraction = Volume > 0.0f ? DigestedVolume / Volume : 0.0f;

        // Absorb only the nutrients represented by the volume actually digested.
        AbsorbedCalories += Calories * DigestedFraction;
        AbsorbedWater += Water * DigestedFraction;
        Content.RemainingVolume = FMath::Max(0.0f, Volume - DigestedVolume);
        Content.RemainingCalories = FMath::Max(0.0f, Calories * (1.0f - DigestedFraction));
        Content.RemainingWater = FMath::Max(0.0f, Water * (1.0f - DigestedFraction));
        RemainingStomachVolume += Content.RemainingVolume;
    }

    const auto IsDigested = [](const FStomachContent& Content)
    {
        return Content.RemainingVolume <= 0.0f;
    };

    /*remove content that's been digsted already*/
    StomachContent.RemoveAll(IsDigested);

    /*update our calculated volume */
    StomachFullness = FMath::Clamp(RemainingStomachVolume, 0.0f, MaxStomachCapacity);
    /*increase energy*/
    Energy = FMath::Clamp(Energy + AbsorbedCalories, 0.0f, FMath::Max(0.0f, MaxEnergy));
    /*increase hydration*/
    Hydration = FMath::Clamp(Hydration + AbsorbedWater, 0.0f, FMath::Max(0.0f, MaxHydration));
}

/*GetDigestionRate() - Just gets the Base Digestion Rate unless we later decide to add conditions that modify digestion*/
float UVitalsComponent::GetDigestionRate()
{
    return DigestionBaseRate;
}


bool UVitalsComponent::AddStomachContent(const FStomachContent& Content)
{
    if (!HasAuthority() || !HasBegunPlay() || IsDead())
        return false;

    if (!FMath::IsFinite(Content.RemainingVolume) || Content.RemainingVolume <= 0.0f || !FMath::IsFinite(Content.RemainingCalories) || Content.RemainingCalories < 0.0f || !FMath::IsFinite(Content.RemainingWater) || Content.RemainingWater < 0.0f || !FMath::IsFinite(Content.DigestionRateMultiplier) || Content.DigestionRateMultiplier < 0.0f)
        return false;

    if (!FMath::IsFinite(StomachFullness) || !FMath::IsFinite(MaxStomachCapacity) || Content.RemainingVolume > FMath::Max(0.0f, MaxStomachCapacity - StomachFullness))
        return false;

    StomachContent.Add(Content);
    StomachFullness += Content.RemainingVolume;
    GetOwner()->ForceNetUpdate();
    return true;
}

float UVitalsComponent::GetStomachFullness() const
{
    return FMath::Max(0.0f, StomachFullness);
}

float UVitalsComponent::GetStomachFullnessNormalized() const
{
    return FMath::Clamp(GetStomachFullness() / FMath::Max(StomachFullThreshold, 1.0f), 0.0f, 1.0f);
}

float UVitalsComponent::GetStomachCapacityNormalized() const
{
    if (StomachFullThreshold <= 0.0f)
        return 0.0f;

    return FMath::Clamp(StomachFullness / StomachFullThreshold, 0.0f, 1.0f);
}

float UVitalsComponent::GetStomachCapacityPercent() const
{
    if (MaxStomachCapacity <= 0.0f)
        return 0.0f;

    return FMath::Clamp(StomachFullness / MaxStomachCapacity, 0.0f, 1.0f) * 100.0f;
}

//=======================
//=========ENERGY========
//=======================

void UVitalsComponent::CalculateEnergy(float DeltaTime)
{
    const AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner());
    const UFirstPersonMovementComponent* Movement = Character ? Cast<UFirstPersonMovementComponent>(Character->GetCharacterMovement()) : nullptr;
    float ActivityLossRate = EnergyLossRate;
    float TemperatureLoss = 0.0f;
    double LossRate = 0.0;

    if (!HasAuthority() || IsDead() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0)
        return;

    /*adjust base loss rate if we're moving and based on how intense we're moving*/
    if (Movement && Movement->IsMovingOnGround() && Movement->Velocity.SizeSquared2D() > 1.0f)
    {
        if (Character->IsSprinting())
            ActivityLossRate = EnergySprintingLossRate;
        else if (Movement->IsSlowWalking() || Movement->IsCrouching() || Movement->IsProne() || Movement->Velocity.Size2D() <= FMath::Max(0.0f, Movement->MaxSlowWalkSpeed))
            ActivityLossRate = EnergyWalkingLossRate;
        else
            ActivityLossRate = EnergyJoggingLossRate;
    }

    /*applies cold penalties if the character is cooling in some way*/
    if (FMath::IsFinite(Temperature))
    {
        if (Temperature <= HypothermiaThreshold)
            TemperatureLoss = EnergyHypothermiaPenalty;
        else if (Temperature <= FreezingThreshold)
            TemperatureLoss = EnergyFreezingPenalty;
        else if (Temperature <= ColdThreshold)
            TemperatureLoss = EnergyColdPenalty;
    }

    /*quick validation for safety*/
    if (!FMath::IsFinite(Energy) || !FMath::IsFinite(MaxEnergy) || !FMath::IsFinite(ActivityLossRate) || !FMath::IsFinite(TemperatureLoss))
        return;

    /*clamps to ensure we don't go negative*/
    ActivityLossRate = FMath::Max(0.0f, ActivityLossRate);
    TemperatureLoss = FMath::Max(0.0f, TemperatureLoss);

    /*calculate our lossage rate*/
    LossRate = double(ActivityLossRate) + TemperatureLoss;
    
    /*apply lossage*/
    Energy = float(FMath::Clamp(double(Energy) - LossRate * DeltaTime, 0.0, double(FMath::Max(0.0f, MaxEnergy))));    
}

EEnergyCondition UVitalsComponent::GetEnergyCondition() const
{
    const float Critical = FMath::Max(0.0f, CriticalEnergy);
    const float Low = FMath::Max(Critical, LowEnergy);
    const float Medium = FMath::Max(Low, MediumEnergy);
    const float High = FMath::Max(Medium, HighEnergy);

    if (Energy >= High)
        return EEnergyCondition::High;

    if (Energy >= Medium)
        return EEnergyCondition::Medium;

    if (Energy >= Low)
        return EEnergyCondition::Low;

    return EEnergyCondition::Critical;
}

float UVitalsComponent::GetEnergyReservePercent() const
{
    if (!FMath::IsFinite(Energy) || !FMath::IsFinite(MaxEnergy) || MaxEnergy <= 0.0f)
        return 0.0f;

    return float(FMath::Clamp(100.0 * Energy / MaxEnergy, 0.0, 100.0));
}

bool UVitalsComponent::SetEnergyReserve(float Value)
{
    if (!HasAuthority() || !FMath::IsFinite(Value) || !FMath::IsFinite(MaxEnergy))
        return false;

    Energy = FMath::Clamp(Value, 0.0f, FMath::Max(0.0f, MaxEnergy));
    GetOwner()->ForceNetUpdate();
    return true;
}

float UVitalsComponent::GetEnergyDeficitNormalized() const
{
    return 1.0f - FMath::Clamp(Energy / FMath::Max(MaxEnergy, 1.0f), 0.0f, 1.0f);
}

float UVitalsComponent::GetEnergyNormalized() const
{
    return FMath::Clamp(GetEnergyPercent() / 100.0f, 0.0f, 1.0f);
}

float UVitalsComponent::GetEnergyPercent() const
{
    if (!FMath::IsFinite(Energy) || !FMath::IsFinite(HighEnergy) || HighEnergy <= 0)
        return 0.0f;

    return float(FMath::Clamp(100.0 * double(Energy) / double(HighEnergy), 0.0, double(MAX_flt)));
}

//=======================
//=======HYDRATION=======
//=======================

void UVitalsComponent::CalculateHydration(float DeltaTime)
{
    const AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner());
    const UFirstPersonMovementComponent* Movement = Character ? Cast<UFirstPersonMovementComponent>(Character->GetCharacterMovement()) : nullptr;
    float ActivityLossRate = HydrationLossRate;
    float TemperatureLoss = 0.0f;
    double LossRate = 0.0;

    if (!HasAuthority() || IsDead() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0)
        return;

    /*adjust base loss rate if we're moving and based on how intense we're moving*/
    if (Movement && Movement->IsMovingOnGround() && Movement->Velocity.SizeSquared2D() > 1.0f)
    {
        if (Character->IsSprinting())
            ActivityLossRate = HydrationSprintingLossRate;
        else if (Movement->IsSlowWalking() || Movement->IsCrouching() || Movement->IsProne() || Movement->Velocity.Size2D() <= FMath::Max(0.0f, Movement->MaxSlowWalkSpeed))
            ActivityLossRate = HydrationWalkingLossRate;
        else
            ActivityLossRate = HydrationJoggingLossRate;
    }

    /*applies heat penalties if the character is over-heating in some way*/
    if (FMath::IsFinite(Temperature))
    {
        if (Temperature >= HyperthermiaThreshold)
            TemperatureLoss = HydrationHyperthermiaPenalty;
        else if (Temperature >= HotThreshold)
            TemperatureLoss = HydrationHotPenalty;
        else if (Temperature >= WarmThreshold)
            TemperatureLoss = HydrationWarmPenalty;
    }

    /*quick validation for safety*/
    if (!FMath::IsFinite(Hydration) || !FMath::IsFinite(MaxHydration) || !FMath::IsFinite(ActivityLossRate) || !FMath::IsFinite(TemperatureLoss))
        return;

    /*clamps to ensure we don't go negative*/
    ActivityLossRate = FMath::Max(0.0f, ActivityLossRate);
    TemperatureLoss = FMath::Max(0.0f, TemperatureLoss);

    /*calculate our lossage rate*/
    LossRate = double(ActivityLossRate) + TemperatureLoss;
    
    /*apply lossage*/
    Hydration = float(FMath::Clamp(double(Hydration) - LossRate * DeltaTime, 0.0, double(FMath::Max(0.0f, MaxHydration))));
}

/*Returns a normalized Hydration level between 0.0f and 1.0f*/
float UVitalsComponent::GetHydrationNormalized() const
{
    return FMath::Clamp(GetHydrationPercent() / 100.0f, 0.0f, 1.0f);
}

float UVitalsComponent::GetHydrationPercent() const
{
    if (!FMath::IsFinite(Hydration) || !FMath::IsFinite(NormalHydration) || NormalHydration <= 0)
        return 0.0f;

    return float(FMath::Clamp(100.0 * double(Hydration) / double(NormalHydration), 0.0, double(MAX_flt)));
}

//==================== STAMINA ====================
bool UVitalsComponent::HasStamina() const
{
	return GetCurrentStamina() > 0.0f;
}

float UVitalsComponent::GetCurrentStamina() const
{
	return FMath::Min(Stamina, GetMaxStamina());
}

float UVitalsComponent::GetMaxStamina() const
{
	return MaxStamina;
}

float UVitalsComponent::GetReserveStamina() const
{
	return ReserveStamina;
}

void UVitalsComponent::CalculateStamina(float DeltaTime)
{	
	float StaminaConsumption = 0.0f;
	float StaminaRecovery = StaminaRecoveryRate * DeltaTime;
	float EffectiveRecovery = ReserveStaminaRecoveryRate * DeltaTime;
	
	
	StaminaConsumption += GetStaminaCostForSprinting() * DeltaTime;
	Stamina = FMath::Min(Stamina, GetMaxStamina());

	/*apply affect if we've consumed stmaina*/
	if(StaminaConsumption > 0.0f)
		ConsumeStamina(StaminaConsumption);
	else
	{
		/*prevent stamina regeneration while falling as it feels weird to jump and immedietely recover while still in the air*/
		if(GetOwningCharacter() && GetOwningCharacter()->IsFalling())
			return;

		if(FMath::IsNearlyEqual(GetReserveStamina(), GetMaxStamina()))
			RecoverStamina(StaminaRecovery);
		else
		{
			RecoverReserveStamina(EffectiveRecovery);
			RecoverStamina(StaminaRecovery * 0.65f); //penalty applied			
		}
	}		
}

void UVitalsComponent::ConsumeStamina(float StaminaConsumption)
{
	if (StaminaConsumption <= 0.0f)
		return;

	const float StaminaConsumed = FMath::Min(Stamina, StaminaConsumption);

	Stamina -= StaminaConsumed;
	StaminaConsumption -= StaminaConsumed;

	/*we've exceeded our immediate stamina, begin over-exerting*/
	if (StaminaConsumption > 0.0f)
	{
		ReserveStamina = FMath::Max(0.0f,ReserveStamina - StaminaConsumption);
	}
}

void UVitalsComponent::RecoverStamina(float StaminaRecovery)
{	
	if(StaminaRecovery <= 0.0f)
		return;

	Stamina = FMath::Min(FMath::Min(GetReserveStamina(), GetMaxStamina()), Stamina + StaminaRecovery);
	
}

void UVitalsComponent::RecoverReserveStamina(float StaminaRecovery)
{
	if(StaminaRecovery <= 0.0f)
		return;

	ReserveStamina = FMath::Min(GetMaxStamina(), ReserveStamina + StaminaRecovery);
}

float UVitalsComponent::GetStaminaCostForSprinting() const
{
	if (GetOwningCharacter() && GetOwningCharacter()->IsSprinting())
	{
		if(GetCurrentStamina() > 0.0f)
			return SprintingStaminaBaseDrainRate;
		else
			return SprintingEffectiveStaminaDrainRate;
	}
		
	else
		return 0.0f;
}

float UVitalsComponent::GetStaminaCostForSoftLanding() const
{
	return SoftLandStaminaDrain;
}

float UVitalsComponent::GetStaminaCostForDamagingLanding() const
{
	return DamagingLandStaminaDrain;
}

float UVitalsComponent::GetStaminaCostForJump() const
{
	return JumpingStaminaDrain;
}


//===========================
//========TEMPERATURE========
//===========================



void UVitalsComponent::CalculateTemperature(float DeltaTime)
{
	//grab the overall exterior temperature of the world first
	float Gain = 0.0f;
	float Loss = 0.0f;
	float AmbientRate = GetWeatherSubsystem() ? GetWeatherSubsystem()->GetAmbientTemperatureEffectRate() : 0.0f;

	AmbientRate < 0.0f ? Loss += AmbientRate : Gain += AmbientRate;

	// add/subtract local influences


	//add/subtract based on medical conditions

	//update total heat gain or heat loss
	HeatGain = Gain;
	HeatLoss = Loss;

	Temperature += GetHeatChange() * DeltaTime;
}

void UVitalsComponent::ApplyDamageFromTemperature(float DeltaTime)
{
	
}

float UVitalsComponent::GetPlayerTemperature()
{
	return Temperature;
}

ETemperatureState UVitalsComponent::GetTemperatureState()
{
	/*properly regulated range*/
	if (Temperature < WarmThreshold && Temperature > ColdThreshold)
		return ETemperatureState::Regulated;

	/*hypo-thermia (being cold)*/
	if (Temperature <= ColdThreshold)
	{
		if (Temperature <= HypothermiaThreshold)
			return ETemperatureState::Hypothermic;
		if (Temperature <= FreezingThreshold)
			return ETemperatureState::Freezing;
		else
			return ETemperatureState::Cold;
	}

	/*hyper-thermia (being hot)*/
	if (Temperature >= WarmThreshold)
	{
		if (Temperature >= HyperthermiaThreshold)
			return ETemperatureState::Hyperthermic;
		if (Temperature >= HotThreshold)
			return ETemperatureState::Overheating;
		else
			return ETemperatureState::Warm;
	}
	
	return ETemperatureState::Regulated;
}

float UVitalsComponent::GetAmbientTemperature()
{
	if (TemperatureInfluences.Num() > 0)
		return TemperatureInfluences[0]->AmbientTemperature;
	
	
	if (UWorld* World = GetWorld())
	{
		if (UWeatherSubsystem* WSS = GetWorld()->GetSubsystem<UWeatherSubsystem>())
			return WSS->GetTempatureAsCelsius();

			/*if (AFirstPersonWorldSettings* WorldSettings = Cast<AFirstPersonWorldSettings>(World->GetWorldSettings()))
			return WorldSettings->GetAmbientTemperature();*/
	}

	/*otherwise return a calm 85.00 degrees because everything is broken*/	
	return 37.0f;
}

float UVitalsComponent::GetHeatChange()
{
	return FMath::Abs(HeatGain) - FMath::Abs(HeatLoss);
}

void UVitalsComponent::AddTemperatureInfluence(UTemperatureComponent* Source)
{
	TemperatureInfluences.AddUnique(Source);
}

void UVitalsComponent::RemoveTemperatureInfluence(UTemperatureComponent* Source)
{
	TemperatureInfluences.Remove(Source);
}

AFirstPersonCharacter* UVitalsComponent::GetOwningCharacter() const
{
	return OwningCharacter;
}

UWeatherSubsystem* UVitalsComponent::GetWeatherSubsystem()
{
	if (GetWorld())
	{
		return GetWorld()->GetSubsystem<UWeatherSubsystem>();
	}

	return nullptr;
}

