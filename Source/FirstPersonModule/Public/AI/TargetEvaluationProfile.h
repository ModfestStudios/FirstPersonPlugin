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
    // Life-state filters
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life State")
    bool bScoreIncapacitated = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life State")
    bool bScoreDead = false;

    // Input: distance in cm, observed health and confidence as fractions 0..1.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric Distance;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric ObservedHealth;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target Scoring")
    FWeightedEvaluationMetric Confidence;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    UTargetEvaluationProfile();

	
};
