#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "BTDecorator_IsTargetDead.generated.h"

UENUM(BlueprintType)
enum class ETargetLifeStateCheck : uint8
{
    IsAlive UMETA(DisplayName = "Is Alive"),
    IsIncapacitated UMETA(DisplayName = "Is Incapacitated"),
    IsIncapacitatedOrDead UMETA(DisplayName = "Is Incapacitated or Dead"),
    IsDead UMETA(DisplayName = "Is Dead")
};

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_IsTargetDead : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()

public:
    // Target life state
    UPROPERTY(EditAnywhere, Category = "Target")
    ETargetLifeStateCheck Check = ETargetLifeStateCheck::IsIncapacitatedOrDead;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

public:
    // Lifecycle
    UBTDecorator_IsTargetDead();

    // Conditions and descriptions
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
};
