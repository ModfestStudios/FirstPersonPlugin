#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "Components/VitalsComponent.h"
#include "BTTask_SetVitals.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API UBTTask_SetVitals : public UBTTaskNode
{
    GENERATED_BODY()

public:
    // Vital and value
    UPROPERTY(EditAnywhere, Category = "Vitals")
    ESetVitalType Vital = ESetVitalType::Energy;

    UPROPERTY(EditAnywhere, Category = "Vitals")
    bool bRandomizeValue = false;

    UPROPERTY(EditAnywhere, Category = "Vitals", meta = (EditCondition = "!bRandomizeValue", EditConditionHides, ToolTip = "Raw vital units, not a percentage. Temperature is Celsius; Fatigue is 0-100. Values clamp to the vital's limits. Stomach fullness preserves existing food; Stamina cannot exceed Reserve Stamina."))
    float Value = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Vitals", meta = (EditCondition = "bRandomizeValue", EditConditionHides, ToolTip = "Random floating-point value in raw vital units, rolled once per execution. Reversed endpoints are reordered. The result clamps to the vital's limits."))
    FVector2D ValueRange = FVector2D(0.0, 100.0);

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Lifecycle
    UBTTask_SetVitals();

    // Vital assignment
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;
};
