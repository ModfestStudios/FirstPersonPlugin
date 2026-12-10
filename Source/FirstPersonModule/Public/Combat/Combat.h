// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "Combat.generated.h"



/*The desired Target Type the AI sets*/
UENUM(BlueprintType)
enum class ESetTargetType : uint8
{
    BehaviorComponentDecides,
    BlackboardKey,
    HighestScored,
    LowestScored,
    ShortestDistance,
    GreatestDistance,
    Random
};

UENUM(BlueprintType)
enum class ESetTargetSubtype : uint8
{
    Target,
    Threat
};

UENUM(BlueprintType)
enum class ETargetSelectionMode : uint8
{
    First,
    Random,
    WeightedRandom
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FTargetSelectionSettings
{
    GENERATED_BODY()

    /*selection*/
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection")
    ESetTargetType Method = ESetTargetType::HighestScored;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection", meta = (EditCondition = "Method != ESetTargetType::BehaviorComponentDecides && Method != ESetTargetType::BlackboardKey", EditConditionHides))
    ESetTargetSubtype Subtype = ESetTargetSubtype::Target;

    /*candidate pool*/
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection", meta = (EditCondition = "Method != ESetTargetType::BehaviorComponentDecides && Method != ESetTargetType::BlackboardKey && Method != ESetTargetType::Random", EditConditionHides))
    ETargetSelectionMode SelectionMode = ETargetSelectionMode::First;
    // Zero includes all candidates; positive values take the first N after ranking and exclusion.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection", meta = (ClampMin = "0", DisplayAfter = "SelectionMode", EditCondition = "Method != ESetTargetType::BehaviorComponentDecides && Method != ESetTargetType::BlackboardKey && Method != ESetTargetType::Random && (SelectionMode == ETargetSelectionMode::Random || SelectionMode == ETargetSelectionMode::WeightedRandom)", EditConditionHides))
    int32 CandidatePoolSize = 1;
    // Weight = ((pool size - rank index) / pool size)^bias. Zero is uniform; larger values favor earlier ranks.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection", meta = (ToolTip = "Controls rank-based weighting within the candidate pool. 0 gives equal chances, 1 gives a linear preference, and higher values favor the top-ranked candidates more strongly. Chances are normalized to total 100%.", ClampMin = "0", ClampMax = "16", EditCondition = "Method != ESetTargetType::BehaviorComponentDecides && Method != ESetTargetType::BlackboardKey && Method != ESetTargetType::Random && SelectionMode == ETargetSelectionMode::WeightedRandom", EditConditionHides))
    float WeightBias = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection", meta = (EditCondition = "Method != ESetTargetType::BehaviorComponentDecides && Method != ESetTargetType::BlackboardKey", EditConditionHides))
    bool bExcludeCurrentTarget = false;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    /*selection*/
    bool UsesSubtype() const;
    FString Describe() const;
};

USTRUCT(BlueprintType)
struct FTargetSelectionCandidate
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Selection")
    TObjectPtr<AActor> Actor = nullptr;
    UPROPERTY(BlueprintReadOnly, Category = "Selection")
    double ChancePercent = 0;
};

UENUM(BlueprintType)
enum class EAttackCategory : uint8
{
	Melee,
	Ranged,
	Special,
	Attack
};


UENUM()
enum class ECheckTargetType : uint8
{
	AIController,
	BlackboardKey
};

USTRUCT(BlueprintType)
struct FAttackCheckCriteria
{
	GENERATED_BODY()
public:


	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Criteria")
		bool bCheckRange = true;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Criteria")
		bool bCheckCooldown = true;
};


UENUM(BlueprintType)
enum class EAttackTraceShape : uint8
{
	Box,
	Sphere,
	Capsule,
	Cone
};

UENUM(BlueprintType)
enum class EAttackTiming : uint8
{
	Timed,
	AnimEvent
};

USTRUCT(BlueprintType)
struct FAttackHitVolume
{
	GENERATED_BODY()

public:

	/*used to help ID the volume when activating/deactiving it*/
	UPROPERTY(EditDefaultsOnly)
		FName VolumeName = NAME_None;
	UPROPERTY(EditDefaultsOnly)
		EAttackTraceShape TraceShape = EAttackTraceShape::Box;

	UPROPERTY(EditDefaultsOnly)
		FRotator ShapeRotation = FRotator::ZeroRotator;

	UPROPERTY(EditDefaultsOnly)
		FVector ShapeExtent = FVector(45.0f, 45.0f, 90.0f);

	UPROPERTY(EditDefaultsOnly)
		FVector Direction = FVector(1.0f, 0.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly)
		FVector StartOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly)
		float Range = 200.0f;

	UPROPERTY(EditDefaultsOnly)
		EAttackTiming AttackTiming = EAttackTiming::Timed;

	UPROPERTY(EditDefaultsOnly, meta = (EditCondition = "AttackTiming == EAttackTiming::Timed", EditConditionHides))
		float StartDelay = 0.0f;

	UPROPERTY(EditDefaultsOnly, meta = (EditCondition = "AttackTiming == EAttackTiming::Timed", EditConditionHides))
		float Duration = 0.35f;
};

USTRUCT()
struct FActiveAttackVolume
{
	GENERATED_BODY()

		UPROPERTY()
		FAttackHitVolume Volume;

	UPROPERTY()
		bool bActivated = false;

	UPROPERTY()
		bool bEnded = false;

	UPROPERTY()
		float ActivationTime = -1.0f;
};

// Shared by an execution and its task; never stored on the attack asset.
struct FAttackExecutionState
{
	bool bFinished = false;
	bool bSucceeded = false;
	TWeakObjectPtr<class UAnimInstance> AnimInstance;
	int32 MontageInstanceID = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct FActiveAttack
{
	GENERATED_BODY()

public:

	TSharedPtr<FAttackExecutionState> Execution;

	UPROPERTY()
		AActor* Attacker = nullptr;

	UPROPERTY()
		class UAttackAsset* AttackAsset = nullptr;

	UPROPERTY()
		float ExecutionTimestamp = -1.0f;

	UPROPERTY()
		float ElapsedTime = 0.0f;

	UPROPERTY()
		bool bDebugging = false;

	UPROPERTY()
		TArray<FActiveAttackVolume> HitVolumes;

	UPROPERTY()
		TSet<TWeakObjectPtr<AActor>> ActorsHit;

	// Restore off-screen animation ticking after this montage execution ends.
	uint8 PreviousVisibilityTickOption = 0;
};
