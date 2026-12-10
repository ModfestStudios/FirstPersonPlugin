#pragma once
#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "BehaviorEvaluationTypes.generated.h"

UENUM(BlueprintType)
enum class EVitalType : uint8 { Health, Stamina, Hunger, Hydration, Fatigue, Temperature, Energy, StomachVolume };

UENUM(BlueprintType)
enum class EAIComparison : uint8 { Greater, GreaterOrEqual, Less, LessOrEqual, BetweenInclusive };

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FAIValueCondition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Condition")
    EAIComparison Comparison = EAIComparison::Greater;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Condition")
    float Threshold = 60.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Condition", meta=(EditCondition="Comparison == EAIComparison::BetweenInclusive", EditConditionHides))
    float UpperThreshold = 100.0f;

    bool Matches(float Value) const;
    FString Describe() const;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FThreatFilter
{
    GENERATED_BODY()

    // Distance bounds use observed distance in centimetres. Enabled bounds are inclusive.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance", meta = (InlineEditConditionToggle))
    bool bUseMinimumDistance = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance", meta = (EditCondition = "bUseMinimumDistance", ClampMin = "0", Units = "cm"))
    float MinimumDistance = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance", meta = (InlineEditConditionToggle))
    bool bUseMaximumDistance = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance", meta = (EditCondition = "bUseMaximumDistance", ClampMin = "0", Units = "cm"))
    float MaximumDistance = 2000.0f;

    // Score bounds use the threat profile's score, not a normalized percentage.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Threat Score", meta = (InlineEditConditionToggle))
    bool bUseMinimumScore = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Threat Score", meta = (EditCondition = "bUseMinimumScore"))
    float MinimumScore = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Threat Score", meta = (InlineEditConditionToggle))
    bool bUseMaximumScore = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Threat Score", meta = (EditCondition = "bUseMaximumScore"))
    float MaximumScore = 100.0f;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Filter evaluation and description
    bool Matches(float DistanceCm, float Score) const;
    FString Describe() const;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FWeightedEvaluationMetric
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring")
    bool bEnabled = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(ClampMin="0", EditCondition="bEnabled"))
    float Weight = 1.0f;
    // Input units depend on the metric; output is clamped to 0..1. Empty curves contribute zero.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(EditCondition="bEnabled"))
    FRuntimeFloatCurve Response;

    float Evaluate(float Input) const;
    float GetEnabledWeight() const;
};
