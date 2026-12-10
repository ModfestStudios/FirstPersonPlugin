#pragma once
#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BTDecorator_ObservedCondition.generated.h"

// Shared condition observation, with state in node memory rather than on the shared node UObject.
UCLASS(Abstract)
class FIRSTPERSONMODULE_API UBTDecorator_ObservedCondition : public UBTDecorator
{
    GENERATED_BODY()
public:
    UBTDecorator_ObservedCondition();
    virtual uint16 GetInstanceMemorySize() const override;
protected:
    virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
