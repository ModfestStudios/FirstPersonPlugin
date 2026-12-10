#pragma once
#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "Combat/Combat.h"
#include "BTDecorator_CheckEvaluation.generated.h"

UENUM()
enum class EEvaluationValue : uint8 { TargetScore, ThreatScore, DistanceCm };

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_CheckEvaluation : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Check the actor already chosen by Set Target, including random/Blackboard selections.
    UPROPERTY(EditAnywhere, Category="Evaluation")
    bool bCheckCurrentTarget = false;
    UPROPERTY(EditAnywhere, Category="Evaluation", meta=(EditCondition="!bCheckCurrentTarget", EditConditionHides, InvalidEnumValues="BlackboardKey,Random"))
    ESetTargetType Selection = ESetTargetType::HighestScored;
    UPROPERTY(EditAnywhere, Category="Evaluation", meta=(EditCondition="!bCheckCurrentTarget && Selection != ESetTargetType::BehaviorComponentDecides", EditConditionHides))
    ESetTargetSubtype Subtype = ESetTargetSubtype::Target;
    UPROPERTY(EditAnywhere, Category="Evaluation")
    EEvaluationValue Value = EEvaluationValue::TargetScore;
    UPROPERTY(EditAnywhere, Category="Evaluation")
    FAIValueCondition Condition;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    //==================== LIFECYCLE ====================
    UBTDecorator_CheckEvaluation();

    //==================== CONDITIONS ====================
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
private:
    bool ReadValue(const UBehaviorTreeComponent& OwnerComp, float& Result) const;
};
