#include "AI/Decorators/BTDecorator_HasTarget.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

//==================== LIFECYCLE ====================
UBTDecorator_HasTarget::UBTDecorator_HasTarget()
{
    NodeName = "Has Target";
}

void UBTDecorator_HasTarget::PostLoad()
{
    Super::PostLoad();

    if (!bCheckCurrentTarget && Check == ETargetCheckType::CurrentTarget)
        Check = ETargetCheckType::AnyEvaluatedTarget;

    bCheckCurrentTarget = true;
}

//==================== CONDITIONS ====================
bool UBTDecorator_HasTarget::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    switch (Check)
    {
    case ETargetCheckType::CurrentTarget:
        return Controller && Controller->HasTarget();
    case ETargetCheckType::CurrentOrEvaluated:
        return (Controller && Controller->HasTarget()) || (Behavior && !Behavior->GetRankedTargets().IsEmpty());
    case ETargetCheckType::AnyEvaluatedTarget:
        return Behavior && !Behavior->GetRankedTargets().IsEmpty();
    default:
        return false;
    }
}

FString UBTDecorator_HasTarget::GetStaticDescription() const
{
    const FString CheckName = StaticEnum<ETargetCheckType>()->GetDisplayNameTextByValue(int64(Check)).ToString();

    return BTDescription::Wrap(FString::Printf(TEXT("%s%s"), IsInversed() ? TEXT("NOT ") : TEXT(""), *CheckName));
}

void UBTDecorator_HasTarget::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    if (Check == ETargetCheckType::CurrentTarget || Check == ETargetCheckType::CurrentOrEvaluated)
    {
        Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Target: %s"), *GetNameSafe(Controller ? Controller->GetTarget() : nullptr))));
    }

    if (Check == ETargetCheckType::AnyEvaluatedTarget || Check == ETargetCheckType::CurrentOrEvaluated)
    {
        Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Eligible targets: %d"), Behavior ? Behavior->GetRankedTargets().Num() : 0)));
    }
}
