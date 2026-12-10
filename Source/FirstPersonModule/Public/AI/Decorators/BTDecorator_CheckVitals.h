#pragma once
#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "Components/VitalsComponent.h"
#include "BTDecorator_CheckVitals.generated.h"

UENUM(BlueprintType)
enum class EVitalsCheck : uint8 { NumericValue, EnergyCondition };

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_CheckVitals : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Check settings
    UPROPERTY(EditAnywhere, Category="Vitals")
    EVitalsCheck Check = EVitalsCheck::NumericValue;
    UPROPERTY(EditAnywhere, Category="Vitals", meta=(EditCondition="Check == EVitalsCheck::NumericValue", EditConditionHides))
    EVitalType Vital = EVitalType::Hunger;
    UPROPERTY(EditAnywhere, Category="Vitals", meta=(EditCondition="Check == EVitalsCheck::NumericValue && (Vital == EVitalType::Health || Vital == EVitalType::Stamina || Vital == EVitalType::Energy || Vital == EVitalType::StomachVolume)", EditConditionHides, ToolTip="Compare 0-100 percent of the current maximum instead of raw points or stomach volume in mL."))
    bool bPercentOfMaximum = false;
    UPROPERTY(EditAnywhere, Category="Vitals", meta=(EditCondition="Check == EVitalsCheck::NumericValue", EditConditionHides))
    FAIValueCondition Condition;
    UPROPERTY(EditAnywhere, Category="Vitals", meta=(EditCondition="Check == EVitalsCheck::EnergyCondition", EditConditionHides, ToolTip="Match the current energy condition, using the configured exact ranges. Use Inverse Condition for not equal."))
    EEnergyCondition EnergyCondition = EEnergyCondition::Medium;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Condition evaluation and descriptions
    UBTDecorator_CheckVitals();
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
};
