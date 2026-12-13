// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ThreatEvaluationProfile.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UThreatEvaluationProfile : public UDataAsset
{
	GENERATED_BODY()
public:
    // Life-state filters
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life State")
    bool bScoreIncapacitated = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life State")
    bool bScoreDead = false;


	UPROPERTY(EditAnywhere, Category = "Threat Scoring", meta = (InlineEditConditionToggle))
		bool bEvaluateDistance = false;
	UPROPERTY(EditAnywhere, Category = "Threat Scoring", meta = (EditCondition="bEvaluateDistance", ToolTip="X (Time) = Distance (cm) | Y (Value) = Threat Score"))
		FRuntimeFloatCurve DistanceScore;

	UPROPERTY(EditAnywhere, Category = "Threat Scoring", meta = (InlineEditConditionToggle))
		bool bEvaluateTimeSinceLastDamage = false;
	UPROPERTY(EditAnywhere, Category = "Threat Scoring", meta = (EditCondition = "bEvaluateTimeSinceLastDamage", ToolTip = "X = Seconds since this actor last damaged us. Y = Threat score contribution. Values outside the curve's time range use the nearest endpoint. Actors with no damage history contribute zero."))
		FRuntimeFloatCurve TimeSinceLastDamageScore;
};
