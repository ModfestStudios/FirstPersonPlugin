// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Damage/CharacterDamageContext.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "VitalsComponent.generated.h"




UENUM(BlueprintType)
enum class EEnergyCondition : uint8 { Critical, Low, Medium, High };

UENUM(BlueprintType)
enum class ESetVitalType : uint8
{
    Health,
    StomachFullness UMETA(DisplayName = "Stomach Fullness"),
    Energy,
    Hydration,
    Stamina,
    ReserveStamina UMETA(DisplayName = "Reserve Stamina"),
    Temperature,
    Fatigue
};

// Remaining stomach contents; nutrients are absorbed in proportion to the volume digested.
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FStomachContent
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Digestion", meta = (ClampMin = "0"))
    float RemainingVolume = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Digestion", meta = (ClampMin = "0"))
    float RemainingCalories = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Digestion", meta = (ClampMin = "0"))
    float RemainingWater = 0.0f;
    // Multiplies this entry's equal share of the base digestion rate; zero pauses this entry.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals|Digestion", meta = (ClampMin = "0", ToolTip = "Multiplies this entry's share of the base digestion rate. 0 pauses digestion, 0.5 is half speed, 1 is normal, and 2 is double speed. All entries at 1 share one base rate."))
    float DigestionRateMultiplier = 1.0f;
};

UENUM(BlueprintType)
enum class ECharacterLifeState : uint8 { Alive, Incapacitated, Dead };

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FCharacterVitalsState
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    float Health = 100.0f;
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    int32 LifeStateRevision = 0;
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    ECharacterLifeState LifeState = ECharacterLifeState::Alive;
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    TSubclassOf<class UDamageType> DamageType;
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    TObjectPtr<AActor> DamageCauser = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Vitals")
    TObjectPtr<AController> DamageInstigator = nullptr;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVitalsChanged, FCharacterVitalsState, PreviousState, FCharacterVitalsState, CurrentState);

UENUM(BlueprintType)
enum class ETemperatureState : uint8
{
	Hyperthermic,
	Overheating,
	Warm,
	Regulated,
	Cold,
	Freezing,
	Hypothermic
	
};


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class FIRSTPERSONMODULE_API UVitalsComponent : public UActorComponent
{
	GENERATED_BODY()
public:


//=============================
//=======HEALTH / LIFE=========
//=============================
protected:
    UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadOnly, Category="Vitals|Health", meta=(ClampMin="1.0"))
    float MaxHealth = 100.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vitals|Health", meta=(ClampMin="0.01"))
    float InitialHealth = 100.0f;
    // Disabled preserves the existing lethal damage behavior. Further damage while incapacitated is fatal.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vitals|Life State")
    bool bCanBeIncapacitated = false;
    UPROPERTY(ReplicatedUsing=OnRep_VitalsState)
    FCharacterVitalsState VitalsState;
public:
    UPROPERTY(BlueprintAssignable, Category="Vitals")
    FVitalsChanged OnVitalsChanged;
    // Last accepted hit on the authority. Selected reaction messages carry their own context to clients.
    UPROPERTY(Transient, BlueprintReadOnly, Category="Vitals|Damage")
    FCharacterDamageContext LastDamageContext;

/*********/
/*stamina*/
/*********/
    //==================== NEEDS ====================
protected:
    // Legacy Blueprint getter token. Gameplay hunger is derived from energy deficit and stomach emptiness, not this transient field.
    UPROPERTY(Transient, BlueprintGetter=GetHunger, Category="Vitals|Needs")
    float Hunger = 0;

    UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category="Vitals|Needs", meta=(ClampMin="0", ClampMax="100"))
    float Fatigue = 0;


    /*********************/
    /******DIGESTION*****/
    /*********************/
protected:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Digestion")
        bool bRandomizeStomachFullness = false;
         /*min-max stomach fullness to randomize between when using bRandomizeStomachFullness */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Digestion", meta = (ClampMin = "0", EditCondition = "bRandomizeStomachFullness", EditConditionHides))
        FVector2D StomachFullnessRange = FVector2D(0.0f, 1500.0f);

    /*current stomach fill*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Vitals|Digestion", meta = (ClampMin = "0", EditCondition = "!bRandomizeStomachFullness"))
        float StomachFullness = 1400.0f;

    /* starting stomach fullness used when spawning in (just so the stomach isn't empty on spawn); digestion removes it without absorbing nutrients.*/
    UPROPERTY()
        float InitialStomachFullness = 0.0f;
  

    /*max volume of content that exist in the stomach*/
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "Vitals|Digestion", meta = (ClampMin = "1"))
        float MaxStomachCapacity = 2000.0f;
    /*the content sitting in the stomach to be digested*/
    UPROPERTY()
        TArray<FStomachContent> StomachContent; 


    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion", meta = (ClampMin = "0"))
        float DigestionBaseRate = 1.7f;


    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion|States", meta = (ClampMin = "0"))
        float StomachEmptyThreshold = 100.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion|States", meta = (ClampMin = "0"))
        float StomachPeckishThreshold = 500.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion|States", meta = (ClampMin = "0"))
        float StomachSatiatedThreshold = 1000.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion|States", meta = (ClampMin = "0"))
        float StomachFullThreshold = 1500.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Digestion|States", meta = (ClampMin = "0"))
        float StomachStuffedThreshold = 1800.0f;  

public:

    /**************/
    /****ENERGY****/
    /**************/
protected:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Energy")
        bool bRandomizeEnergy = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals|Energy", meta = (EditCondition = "bRandomizeEnergy", EditConditionHides))
        FVector2D EnergyRange = FVector2D(2500.0f,3500.0f);

    /*character's current energy level*/
    UPROPERTY(Replicated, SaveGame, EditAnywhere, BlueprintReadOnly, Category = "Vitals|Energy", meta = (ClampMin = "0", EditCondition = "!bRandomizeEnergy", EditConditionHides))
        float Energy = 3500.0f;
public:
    /*max amount of energy the body can store at a given time*/
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy", meta = (ClampMin = "1"))
        float MaxEnergy = 5000.0f;

    // Inclusive lower bounds; each range ends at the next higher state.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|States", meta = (ClampMin = "0"))
        float HighEnergy = 3500.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|States", meta = (ClampMin = "0"))
        float MediumEnergy = 800.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|States", meta = (ClampMin = "0"))
        float LowEnergy = 300.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|States", meta = (ClampMin = "0", ToolTip = "Explicit lower bound of Critical energy. Values below this bound also remain Critical; this does not raise the stored energy minimum."))
        float CriticalEnergy = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Depletion", meta = (ClampMin = "0"))
        float EnergyLossRate = 0.01f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Depletion", meta = (ClampMin = "0"))
        float EnergyWalkingLossRate = 0.10f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Depletion", meta = (ClampMin = "0"))
        float EnergyJoggingLossRate = 0.30f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Depletion", meta = (ClampMin = "0"))
        float EnergySprintingLossRate = 0.60f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Conditions", meta = (ClampMin = "0"))
        float EnergyColdPenalty = 0.2f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Conditions", meta = (ClampMin = "0"))
        float EnergyFreezingPenalty = 0.35f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Energy|Conditions", meta = (ClampMin = "0"))
        float EnergyHypothermiaPenalty = 0.45f;


    /******************/
    /****HYDRATIONS****/
    /******************/
protected:
    /*character's current hydration levels */
    UPROPERTY(Replicated, BlueprintReadOnly, EditAnywhere, Category = "Vitals|Hydration")        
        float Hydration = 3700.0f;
        /*the max amount of hydration the body can store at a given time*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration")
        float MaxHydration = 5000.0f;
    /*anything above this is considered properly hydrated - no effect*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|States")
        float NormalHydration = 3000.0f;
    /*values between this and NormalHydration are considered in Mild Dehydration*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|States")
        float MildDehydration = 2000.0f;
    /*values between this and Mild Dehydration are considered Moderate Dehydration*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|States")
        float ModerateDehydration = 1200.0f;
    /*values between this and Moderate are considered Severe Dehydration*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|States")
        float SevereDehydration = 600.0f;

    /*mL loss per-second*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Activities")
        float HydrationLossRate = 0.01f;
    /*Total loss per second while walking; replaces the idle rate. Native name retained for saved property compatibility.*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Activities", meta = (DisplayName = "Hydration Walking Loss Rate", ClampMin = "0"))
        float HydrationWalkingLossRate = 0.10f;
    /*Total loss per second while jogging; replaces the idle rate. Native name retained for saved property compatibility.*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Activities", meta = (DisplayName = "Hydration Jogging Loss Rate", ClampMin = "0"))
        float HydrationJoggingLossRate = 0.30f;
    /*Total loss per second while sprinting; replaces the idle rate. Native name retained for saved property compatibility.*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Activities", meta = (DisplayName = "Hydration Sprinting Loss Rate", ClampMin = "0"))
        float HydrationSprintingLossRate = 0.60f;

    /*additional per-second penalty applied when too warm*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Temperature")
        float HydrationWarmPenalty = 0.20f;
    /*additional per-second penalty applied when hot*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Temperature")
        float HydrationHotPenalty = 0.40f;
    /*additional per-second penalty applied when over-heating*/
    UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Vitals|Hydration|Depletion|Temperature")
        float HydrationHyperthermiaPenalty = 0.60f;



        

protected:

UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina")
	float Stamina = 100.0f;
UPROPERTY(BLueprintReadOnly, EditAnywhere, Category = "Stamina")
	float MaxStamina = 100.0f;
UPROPERTY(BLueprintReadOnly, EditAnywhere, Category = "Stamina")
	float ReserveStamina = 100.0f;
	/*the rate at which we gain stamina back (per second)*/
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina")
	float StaminaRecoveryRate = 7.65f;
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina")
	float ReserveStaminaRecoveryRate = .065f;


UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina|Consumption")
	float JumpingStaminaDrain = 12.0f;
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina|Consumption")
	float SoftLandStaminaDrain = 6.0f;
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina|Consumption")
	float DamagingLandStaminaDrain = 23.0f;
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina|Consumption")
	float SprintingStaminaBaseDrainRate = 6.45f;
UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Stamina|Consumption")
	float SprintingEffectiveStaminaDrainRate = 3.45f; 

	





/*************/
/*temperature*/
/*************/
protected:
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Vitals|Temperature")
		float Temperature = 37.0f;

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals|Temperature")
		float RegulatedTemperatureThreshold = 37.0f;

	/*hyper-thermia (overheating)*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hyperthermia")
		float WarmThreshold = 37.5f;	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hyperthermia")
		float HotThreshold = 38.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hyperthermia")
		float HyperthermiaThreshold = 39.5f;
    /*hyper-thermia damages*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hyperthermia")
		float HyperthermiaDamageMin = 0.1f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hyperthermia")
		float HyperthermiaDamageMax = 0.22f;


	/*hypo-thermia (freezing)*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hypothermia")
		float ColdThreshold = 36.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hypothermia")
		float FreezingThreshold = 35.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hypothermia")
		float HypothermiaThreshold = 32.0f;
    /*hyp-thermia damages*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hypothermia")
		float HypothermiaDamageMin = 0.14f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Temperature|Hypothermia")
		float HypothermiaDamageMax = 0.28f;

protected:

	/*any source that may affect our temperature*/
	UPROPERTY()
		TArray<class UTemperatureComponent*> TemperatureInfluences;

	/*rate of the characterr heating us up*/
	UPROPERTY()
		float HeatGain;	
	/*rate of the character cooling us down*/
	UPROPERTY()
		float HeatLoss;
	/*amount of exposure to hyperthermia conditions*/
	UPROPERTY()
		float HeatExposure;
	/*amuount of exposure to hypothermia conditions*/
	UPROPERTY()
		float ColdExposure;

protected:
	UPROPERTY(Transient)
		class AFirstPersonCharacter* OwningCharacter;
	

	//===========================================================================================================================================
	//=================================================================FUNCTIONS=================================================================
	//===========================================================================================================================================



public:	
	// Sets default values for this component's properties
	UVitalsComponent();
	virtual void InitializeComponent() override;


protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:		
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;


    //=============================
    //=======HEALTH / LIFE=========
    //=============================
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UFUNCTION(BlueprintPure, Category="Vitals|Health")
    float GetHealth() const;
    UFUNCTION(BlueprintPure, Category="Vitals|Health")
    float GetMaxHealth() const;
    UFUNCTION(BlueprintPure, Category="Vitals|Life State")
    ECharacterLifeState GetLifeState() const;
    UFUNCTION(BlueprintPure, Category="Vitals|Life State")
    bool IsDead() const;
    UFUNCTION(BlueprintPure, Category="Vitals|Life State")
    bool IsIncapacitated() const;
    UFUNCTION(BlueprintPure, Category="Vitals|Life State")
    int32 GetLifeStateRevision() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Health")
    void SetHealth(float NewHealth);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Health")
    bool ApplyDamage(float Damage, const UDamageType* DamageType, AActor* DamageCauser, AController* Instigator);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Damage")
    bool ApplyDamageContext(const FCharacterDamageContext& Context);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Life State")
    bool Kill(const UDamageType* DamageType, AActor* DamageCauser, AController* Instigator);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Life State")
    bool Incapacitate();
    // Character owners route through safe ragdoll recovery; state changes to Alive only on completion.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Life State")
    bool Revive(float RestoredHealth = 25.0f);
protected:
    friend class AFirstPersonCharacter;
    bool CompleteRevival(float RestoredHealth);
    bool HasAuthority() const;
    UFUNCTION()
    void OnRep_VitalsState(FCharacterVitalsState PreviousState);
    void NotifyVitalsChanged(const FCharacterVitalsState& PreviousState);

    //==================== NEEDS ====================
public:
    // Health/stamina/energy/stomach: raw or percent of maximum. Hydration: mL. Hunger/fatigue: 0..100. Temperature: Celsius.
    UFUNCTION(BlueprintPure, Category="Vitals")
    bool TryGetVitalValue(EVitalType Vital, bool bPercentOfMaximum, float& Value) const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals|Needs")
    bool SetNeedValue(EVitalType Vital, float Value);

    // Raw units. Fullness preserves real food; stamina cannot exceed its reserve.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Vitals")
    bool SetVitalValue(ESetVitalType Vital, float Value);

    UFUNCTION(BlueprintGetter, Category = "Vitals|Needs")
    float GetHunger() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Needs")
    float GetHungerNormalized() const;

    //===============================
    //===========DIGESTION===========
    //===============================
protected:
    /*digestion simulation*/
    UFUNCTION()
        virtual void DigestStomach(float DeltaTime);
    UFUNCTION()
        virtual float GetDigestionRate();
public:
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vitals|Digestion")
        bool AddStomachContent(const FStomachContent& Content);
    UFUNCTION(BlueprintPure, Category = "Vitals|Digestion")
        float GetStomachFullness() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Digestion", meta = (ToolTip = "Stomach fullness from 0 (empty) to 1 (at or above StomachFullThreshold). Uses a minimum reference volume of 1."))
        float GetStomachFullnessNormalized() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Digestion", meta = (ToolTip = "Stomach fill relative to StomachFullThreshold, clamped to 0-1. At or above full returns 1."))
        float GetStomachCapacityNormalized() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Digestion")
        float GetStomachCapacityPercent() const;

    //================================
    //=============ENERGY=============
    //================================
protected:
    UFUNCTION()
        virtual void CalculateEnergy(float DeltaTime);

public:
    UFUNCTION(BlueprintPure, Category = "Vitals|Energy")
        EEnergyCondition GetEnergyCondition() const;
    // Legacy name retained for existing Blueprint callers; returns percentage of MaxEnergy.
    UFUNCTION(BlueprintPure, Category = "Vitals|Energy")
        float GetEnergyReservePercent() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vitals|Energy")
        bool SetEnergyReserve(float Value);
    UFUNCTION(BlueprintPure, Category = "Vitals|Energy", meta = (ToolTip = "Missing energy relative to MaxEnergy, from 0 (full energy) to 1 (no energy). Uses a minimum reference energy of 1."))
        float GetEnergyDeficitNormalized() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Energy", meta = (ToolTip = "Energy relative to HighEnergy, clamped to 0-1. High energy and above return 1. Invalid values or nonpositive HighEnergy return 0."))
        float GetEnergyNormalized() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Energy", meta = (ToolTip = "Energy as a percentage of HighEnergy: HighEnergy is 100%, and stored reserves can exceed 100%. Invalid values or nonpositive HighEnergy return 0."))
        float GetEnergyPercent() const;


	//===============================
    //===========HYDRATION===========
    //===============================
protected:
    UFUNCTION()
        virtual void CalculateHydration(float DeltaTime);

public:    
    UFUNCTION(BlueprintPure, Category = "Vitals|Hydration", meta = (ToolTip = "Hydration relative to NormalHydration, clamped to 0-1. Normal hydration and above return 1. Invalid values or a nonpositive NormalHydration return 0."))
        float GetHydrationNormalized() const;
    UFUNCTION(BlueprintPure, Category = "Vitals|Hydration", meta = (ToolTip = "Hydration as a percentage of NormalHydration: normal is 100%, and excess hydration can exceed 100%. Invalid values or a nonpositive NormalHydration return 0."))
        float GetHydrationPercent() const;


    //=========================
	//=========STAMINA=========
	//=========================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual bool HasStamina() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetCurrentStamina() const;
	/* the max stamina a character can have */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetMaxStamina() const;
	/*the max-stamina htis character has (effected by conditions)*/
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetReserveStamina() const;



protected:
	UFUNCTION()
		virtual void CalculateStamina(float DeltaTime);
public:
		/*one-time event that'll consume stamina instantly*/
	UFUNCTION(BlueprintCallable, Category = "Vitals|Stamina")
		virtual void ConsumeStamina(float StaminaConsumption);
	UFUNCTION(BlueprintCallable, Category = "Vitals|Stamina")
		virtual void RecoverStamina(float StaminaRecovery);
	UFUNCTION(BlueprintCallable, Category = "Vitals|Stamina")
		virtual void RecoverReserveStamina(float StaminaRecovery);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetStaminaCostForJump() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetStaminaCostForSprinting() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetStaminaCostForSoftLanding() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Stamina")
		virtual float GetStaminaCostForDamagingLanding() const;

	//===========================
	//========TEMPERATURE========
	//===========================
protected:
	UFUNCTION()
		virtual void CalculateTemperature(float DeltaTime);
	UFUNCTION()
		virtual void ApplyDamageFromTemperature(float DeltaTime);


public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Temperature")
		float GetPlayerTemperature();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Temperature")
		ETemperatureState GetTemperatureState();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Temperature")
		float GetAmbientTemperature();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Temperature")
		float GetHeatChange();
	



	UFUNCTION(BlueprintCallable, Category = "Vitals|Temperature")
		void AddTemperatureInfluence(class UTemperatureComponent* Source);
	UFUNCTION(BlueprintCallable, Category = "Vitals|Temperature")
		void RemoveTemperatureInfluence(class UTemperatureComponent* Source);

	//=============================
	//==========UTILITIES==========
	//=============================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Vitals|Utilities")
		virtual class AFirstPersonCharacter* GetOwningCharacter() const;
protected:
		
	UFUNCTION()
		class UWeatherSubsystem* GetWeatherSubsystem();

		
};
