// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "TargetEvaluationProfile.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UTargetEvaluationProfile : public UDataAsset
{
	GENERATED_BODY()
public:
    // Input: distance in cm, observed health and confidence as fractions 0..1.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric Distance;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric ObservedHealth;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric Confidence;

    UTargetEvaluationProfile();

	
};
