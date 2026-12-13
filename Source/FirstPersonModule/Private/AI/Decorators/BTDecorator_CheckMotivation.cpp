#include "AI/Decorators/BTDecorator_CheckMotivation.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UBTDecorator_CheckMotivation::UBTDecorator_CheckMotivation()
{
    NodeName = "Check Motivation";
}

bool UBTDecorator_CheckMotivation::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    return Behavior && Behavior->HasMotivation(Motivation);
}

FString UBTDecorator_CheckMotivation::GetStaticDescription() const
{
    return BTDescription::Wrap(FString::Printf(TEXT("%sMotivated:\n%s"), IsInversed() ? TEXT("NOT ") : TEXT(""), *Motivation.ToString()));
}
