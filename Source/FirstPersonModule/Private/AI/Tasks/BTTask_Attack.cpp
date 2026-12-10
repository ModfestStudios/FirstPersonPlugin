// Copyrighted : Modfest Studios 2025-2026


#include "AI/Tasks/BTTask_Attack.h"
#include "AI/FirstPersonAIController.h"
#include "Subsystems/CombatSubsystem.h"
#include "Engine/World.h"

UBTTask_Attack::UBTTask_Attack()
{
    NodeName = "Attack";
    bCreateNodeInstance = true;
    bNotifyTick = true;
    bNotifyTaskFinished = true;

    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_Attack, BlackboardKey), AActor::StaticClass());
}

EBTNodeResult::Type UBTTask_Attack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* Controller = OwnerComp.GetAIOwner();
    UCombatSubsystem* Combat = OwnerComp.GetWorld()->GetSubsystem<UCombatSubsystem>();

    Execution.Reset();

    if (!Attack || !Controller || !Combat)
        return EBTNodeResult::Failed;

    Execution = Combat->StartAttack(Attack, Controller->GetPawn());

    return Execution.IsValid() ? EBTNodeResult::InProgress : EBTNodeResult::Failed;
}

void UBTTask_Attack::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    if (Execution.IsValid() && !Execution->bFinished)
        return;

    const EBTNodeResult::Type Result = Execution.IsValid() && Execution->bSucceeded ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;

    Execution.Reset();
    FinishLatentTask(OwnerComp, Result);
}

EBTNodeResult::Type UBTTask_Attack::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    if (UCombatSubsystem* Combat = OwnerComp.GetWorld()->GetSubsystem<UCombatSubsystem>())
        Combat->CancelAttack(Execution);

    Execution.Reset();
    return EBTNodeResult::Aborted;
}

void UBTTask_Attack::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    if (Execution.IsValid() && !Execution->bFinished)
    {
        if (UCombatSubsystem* Combat = OwnerComp.GetWorld()->GetSubsystem<UCombatSubsystem>())
            Combat->CancelAttack(Execution);
    }

    Execution.Reset();
    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

FString UBTTask_Attack::GetStaticDescription() const
{
    return FString();
}

void UBTTask_Attack::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
}
