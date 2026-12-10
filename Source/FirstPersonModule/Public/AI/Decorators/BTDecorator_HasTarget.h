// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "Combat/Combat.h"
#include "BTDecorator_HasTarget.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_HasTarget : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
    public:
    // Preserve existing nodes' current-target behavior. Disable to query a candidate pool.
    UPROPERTY(EditAnywhere, Category="Target")
    bool bCheckCurrentTarget = true;
    UPROPERTY(EditAnywhere, Category="Target", meta=(EditCondition="!bCheckCurrentTarget", EditConditionHides))
    FTargetSelectionSettings Selection;

    //=============================================================================================================================================================================================================================================
    //==================================================================================================================FUNCTIONS==================================================================================================================
    //=============================================================================================================================================================================================================================================

public:
    //==================== LIFECYCLE ====================
    UBTDecorator_HasTarget();

    //==================== CONDITIONS ====================
    bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
};
