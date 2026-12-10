#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

namespace
{
struct FConditionMemory
{
    float UntilCheck = 0;
    bool bLastResult = false;
};
}

UBTDecorator_ObservedCondition::UBTDecorator_ObservedCondition()
{
    bNotifyBecomeRelevant = true;
    bNotifyTick = true;
    FlowAbortMode = EBTFlowAbortMode::Both;
}

uint16 UBTDecorator_ObservedCondition::GetInstanceMemorySize() const
{
    return sizeof(FConditionMemory);
}

void UBTDecorator_ObservedCondition::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FConditionMemory* Memory = reinterpret_cast<FConditionMemory*>(NodeMemory);

    Memory->UntilCheck = 0;
    Memory->bLastResult = CalculateRawConditionValue(OwnerComp, NodeMemory);
}

void UBTDecorator_ObservedCondition::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    FConditionMemory* Memory = reinterpret_cast<FConditionMemory*>(NodeMemory);
    bool bResult = false;

    Memory->UntilCheck -= DeltaSeconds;
    if (Memory->UntilCheck > 0)
        return;
    Memory->UntilCheck = 0.1f;
    bResult = CalculateRawConditionValue(OwnerComp, NodeMemory);
    if (bResult != Memory->bLastResult)
    {
        Memory->bLastResult = bResult;
        ConditionalFlowAbort(OwnerComp, EBTDecoratorAbortRequest::ConditionResultChanged);
    }
}
