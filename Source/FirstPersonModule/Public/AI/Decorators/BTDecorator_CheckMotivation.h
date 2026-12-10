#pragma once
#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "BTDecorator_CheckMotivation.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_CheckMotivation : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Behavior")
    FName Motivation = "SeekingFood";

    UBTDecorator_CheckMotivation();
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
};
