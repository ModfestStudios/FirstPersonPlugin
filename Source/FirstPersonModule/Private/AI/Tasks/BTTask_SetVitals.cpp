#include "AI/Tasks/BTTask_SetVitals.h"
#include "AI/BehaviorTreeDescription.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Pawn.h"

// Lifecycle
UBTTask_SetVitals::UBTTask_SetVitals()
{
    NodeName = "Set Vitals";
}

// Vital assignment
EBTNodeResult::Type UBTTask_SetVitals::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    const AAIController* Controller = OwnerComp.GetAIOwner();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    UVitalsComponent* Vitals = IsValid(Pawn) ? Pawn->FindComponentByClass<UVitalsComponent>() : nullptr;
    float SelectedValue = Value;

    if (!Controller || !Controller->HasAuthority() || !IsValid(Vitals))
        return EBTNodeResult::Failed;

    if (bRandomizeValue)
    {
        if (!FMath::IsFinite(ValueRange.X) || !FMath::IsFinite(ValueRange.Y) || FMath::Abs(ValueRange.X) > MAX_flt || FMath::Abs(ValueRange.Y) > MAX_flt)
            return EBTNodeResult::Failed;

        SelectedValue = static_cast<float>(FMath::FRandRange(FMath::Min(ValueRange.X, ValueRange.Y), FMath::Max(ValueRange.X, ValueRange.Y)));
    }

    return Vitals->SetVitalValue(Vital, SelectedValue) ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

FString UBTTask_SetVitals::GetStaticDescription() const
{
    const FString VitalName = StaticEnum<ESetVitalType>()->GetDisplayNameTextByValue(static_cast<int64>(Vital)).ToString();
    const FString ValueDescription = bRandomizeValue ? FString::Printf(TEXT("Random %.2f - %.2f"), FMath::Min(ValueRange.X, ValueRange.Y), FMath::Max(ValueRange.X, ValueRange.Y)) : FString::Printf(TEXT("%.2f"), Value);

    return BTDescription::Wrap(FString::Printf(TEXT("Set Own %s\n%s (raw units)"), *VitalName, *ValueDescription));
}
