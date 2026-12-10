#include "AI/Decorators/BTDecorator_HasTarget.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

//==================== LIFECYCLE ====================
UBTDecorator_HasTarget::UBTDecorator_HasTarget()
{
    NodeName = "Has Target";
    Selection.Method = ESetTargetType::BehaviorComponentDecides;
}

//==================== CONDITIONS ====================
bool UBTDecorator_HasTarget::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    return bCheckCurrentTarget ? Controller && Controller->HasTarget() : Behavior && !Behavior->GetSelectionPool(Selection).IsEmpty();
}

FString UBTDecorator_HasTarget::GetStaticDescription() const
{
    return FString::Printf(TEXT("%sHas Target: %s"), IsInversed() ? TEXT("NOT ") : TEXT(""), bCheckCurrentTarget ? TEXT("Current Target") : *Selection.Describe());
}

void UBTDecorator_HasTarget::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    if (bCheckCurrentTarget)
    {
        Values.Add(FString::Printf(TEXT("Target: %s"), *GetNameSafe(Controller ? Controller->GetTarget() : nullptr)));
        return;
    }

    Values.Add(FString::Printf(TEXT("Available candidates: %d (no draw)"), Behavior ? Behavior->GetSelectionPool(Selection).Num() : 0));
}