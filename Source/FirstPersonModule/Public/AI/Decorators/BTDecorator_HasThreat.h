#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "BTDecorator_HasThreat.generated.h"

UENUM(BlueprintType)
enum class EThreatCheck : uint8 { AnyThreat, IndividualThreatScore, ThreatCount, CombinedThreatScore };

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_HasThreat : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Threat query and condition
    UPROPERTY(EditAnywhere, Category = "Threats")
        EThreatCheck Check = EThreatCheck::AnyThreat;
    UPROPERTY(EditAnywhere, Category = "Threats", meta = (ToolTip = "Optional inclusive bounds. Disable every bound to check all eligible known threats."))
        FThreatFilter ThreatFilter;
    UPROPERTY(EditAnywhere, Category = "Threats", meta = (EditCondition = "Check == EThreatCheck::IndividualThreatScore || Check == EThreatCheck::CombinedThreatScore", EditConditionHides))
        FAIValueCondition ScoreCondition;
    UPROPERTY(EditAnywhere, Category = "Threats", meta = (EditCondition = "Check == EThreatCheck::ThreatCount", EditConditionHides))
        EAIComparison CountComparison = EAIComparison::GreaterOrEqual;
    UPROPERTY(EditAnywhere, Category = "Threats", meta = (EditCondition = "Check == EThreatCheck::ThreatCount", EditConditionHides, ClampMin = "0"))
        int32 CountThreshold = 1;
    UPROPERTY(EditAnywhere, Category = "Threats", meta = (EditCondition = "Check == EThreatCheck::ThreatCount && CountComparison == EAIComparison::BetweenInclusive", EditConditionHides, ClampMin = "0"))
        int32 UpperCountThreshold = 3;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Lifecycle
    UBTDecorator_HasThreat();

    // Condition evaluation and descriptions
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
private:
    bool ReadThreats(const UBehaviorTreeComponent& OwnerComp, int32& KnownCount, TArray<float>& Scores) const;
    bool MatchesCount(int32 Count) const;
};
