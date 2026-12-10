#include "AI/Tasks/BTTask_SetTarget.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "UObject/UnrealType.h"

//==================== LIFECYCLE ====================
UBTTask_SetTarget::UBTTask_SetTarget()
{
    NodeName = "Set Target";
    Selection.Method = ESetTargetType::ShortestDistance;
    Selection.Subtype = ESetTargetSubtype::Threat;
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_SetTarget, BlackboardKey), AActor::StaticClass());
    BlackboardKey.AllowNoneAsValue(true);
}

void UBTTask_SetTarget::PostLoad()
{
    Super::PostLoad();

    if (Selection.Method == ESetTargetType::BlackboardKey)
        bCopyTargetToBlackboardKey = false;
}

void UBTTask_SetTarget::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (Selection.Method == ESetTargetType::BlackboardKey)
        bCopyTargetToBlackboardKey = false;
}

//==================== EDITOR ====================
#if WITH_EDITOR
bool UBTTask_SetTarget::CanEditChange(const FProperty* InProperty) const
{
    if (InProperty && InProperty->GetFName() == GET_MEMBER_NAME_CHECKED(UBTTask_SetTarget, bCopyTargetToBlackboardKey) && Selection.Method == ESetTargetType::BlackboardKey)
        return false;

    return Super::CanEditChange(InProperty);
}

void UBTTask_SetTarget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    if (Selection.Method == ESetTargetType::BlackboardKey)
        bCopyTargetToBlackboardKey = false;

    Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

//==================== SELECTION ====================
EBTNodeResult::Type UBTTask_SetTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    /*initialize*/
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;
    UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    const bool bReadFromKey = Selection.Method == ESetTargetType::BlackboardKey;
    const bool bCopyToKey = !bReadFromKey && bCopyTargetToBlackboardKey;
    const bool bUsesKey = bReadFromKey || bCopyToKey;
    AActor* NewTarget = nullptr;


    /*ensure controller authority for safety*/
    if (!Controller || !Controller->HasAuthority())
        return EBTNodeResult::Failed;

    // Stop any previous output binding without modifying its key, especially a new input key.
    Controller->SetTargetOutputKey(NAME_None);

    /*validation check when using Blackboard key*/
    if (bUsesKey && (!Blackboard || BlackboardKey.GetSelectedKeyID() == FBlackboard::InvalidKey))
    {
        Controller->SetTarget(nullptr);
        return EBTNodeResult::Failed;
    }

    NewTarget = bReadFromKey ? Cast<AActor>(Blackboard->GetValueAsObject(BlackboardKey.SelectedKeyName)) : Behavior ? Behavior->SelectFromPool(Selection) : nullptr;
    
    if (!IsValid(NewTarget) || NewTarget == Controller->GetPawn())
        NewTarget = nullptr;

    Controller->SetTargetOutputKey(bCopyToKey ? BlackboardKey.SelectedKeyName : NAME_None);
    Controller->SetTarget(NewTarget);

    return NewTarget ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

FString UBTTask_SetTarget::GetStaticDescription() const
{
    const FString Description = Selection.Describe();
    const bool bReadFromKey = Selection.Method == ESetTargetType::BlackboardKey;
    const bool bCopyToKey = !bReadFromKey && bCopyTargetToBlackboardKey;
    const TCHAR* Direction = bReadFromKey ? TEXT(" | Blackboard -> Target: ") : bCopyToKey ? TEXT(" | Target -> Blackboard: ") : TEXT("");

    return FString::Printf(TEXT("Set Target: %s%s%s"), *Description, Direction, bReadFromKey || bCopyToKey ? *BlackboardKey.SelectedKeyName.ToString() : TEXT(""));
}

void UBTTask_SetTarget::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;
    const TArray<FTargetSelectionCandidate> Pool = Behavior ? Behavior->GetSelectionPool(Selection) : TArray<FTargetSelectionCandidate>();

    Values.Add(TEXT("Next selection pool (no draw):"));

    for (const FTargetSelectionCandidate& Candidate : Pool)
        Values.Add(FString::Printf(TEXT("%s: %.2f%%"), *GetNameSafe(Candidate.Actor), Candidate.ChancePercent));
}
