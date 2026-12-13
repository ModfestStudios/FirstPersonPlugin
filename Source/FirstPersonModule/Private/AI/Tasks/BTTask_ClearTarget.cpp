// Copyrighted : Modfest Studios 2025-2026

#include "AI/Tasks/BTTask_ClearTarget.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"

// Lifecycle
UBTTask_ClearTarget::UBTTask_ClearTarget()
{
    NodeName = "Clear Target";
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_ClearTarget, BlackboardKey), AActor::StaticClass());
    BlackboardKey.AllowNoneAsValue(true);
}

void UBTTask_ClearTarget::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (Asset.BlackboardAsset)
        BlackboardKey.ResolveSelectedKey(*Asset.BlackboardAsset);
}

// Target clearing
EBTNodeResult::Type UBTTask_ClearTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();

    if (!Controller || !Controller->HasAuthority())
        return EBTNodeResult::Failed;

    if (bClearBlackboardKey && (!Blackboard || BlackboardKey.GetSelectedKeyID() == FBlackboard::InvalidKey))
        return EBTNodeResult::Failed;

    // Clearing this task's selected key is explicit; do not clear a previously bound output.
    Controller->SetTargetOutputKey(NAME_None);
    Controller->SetTarget(nullptr);

    if (bClearBlackboardKey)
        Blackboard->ClearValue(BlackboardKey.GetSelectedKeyID());

    return EBTNodeResult::Succeeded;
}

FString UBTTask_ClearTarget::GetStaticDescription() const
{
    return BTDescription::Wrap(bClearBlackboardKey ? FString::Printf(TEXT("Clear Current Target\nClear Blackboard: %s"), *BlackboardKey.SelectedKeyName.ToString()) : TEXT("Clear Current Target"));
}
