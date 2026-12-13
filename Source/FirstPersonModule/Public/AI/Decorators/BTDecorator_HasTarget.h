// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "BTDecorator_HasTarget.generated.h"

UENUM(BlueprintType)
enum class ETargetCheckType : uint8
{
    CurrentTarget UMETA(DisplayName = "Current Target"),
    CurrentOrEvaluated UMETA(DisplayName = "Current or Evaluated"),
    AnyEvaluatedTarget UMETA(DisplayName = "Any Evaluated Target")
};

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_HasTarget : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Evaluated targets must satisfy the Behavior Component's freshness and eligibility rules.
    UPROPERTY(EditAnywhere, Category="Target")
    ETargetCheckType Check = ETargetCheckType::CurrentTarget;

protected:
    // Hidden legacy value, consumed and reset during loading of existing nodes.
    UPROPERTY()
    bool bCheckCurrentTarget = true;

    //=============================================================================================================================================================================================================================================
    //==================================================================================================================FUNCTIONS==================================================================================================================
    //=============================================================================================================================================================================================================================================

public:
    //==================== LIFECYCLE ====================
    UBTDecorator_HasTarget();
    virtual void PostLoad() override;

    //==================== CONDITIONS ====================
    bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
};
