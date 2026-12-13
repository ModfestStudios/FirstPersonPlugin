#include "AI/Decorators/BTDecorator_CheckEvaluation.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Engine/World.h"

//==================== LIFECYCLE ====================
UBTDecorator_CheckEvaluation::UBTDecorator_CheckEvaluation()
{
    NodeName = "Check Evaluation";
}

//==================== CONDITIONS ====================
bool UBTDecorator_CheckEvaluation::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    float Result = 0;

    return ReadValue(OwnerComp, Result) && Condition.Matches(Result);
}

FString UBTDecorator_CheckEvaluation::GetStaticDescription() const
{
    FTargetSelectionSettings Settings;

    Settings.Method = Selection;
    Settings.Subtype = Subtype;

    return BTDescription::Wrap(FString::Printf(TEXT("%s%s\n%s\n%s"), IsInversed() ? TEXT("NOT ") : TEXT(""), bCheckCurrentTarget ? TEXT("Current Target") : *Settings.Describe(), *StaticEnum<EEvaluationValue>()->GetDisplayNameTextByValue(int64(Value)).ToString(), *Condition.Describe()));
}

void UBTDecorator_CheckEvaluation::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    float Result = 0;
    const bool bValid = ReadValue(OwnerComp, Result);

    Values.Add(BTDescription::Wrap(bValid ? FString::Printf(TEXT("Current: %.2f"), Result) : TEXT("No fresh evaluation")));
}

bool UBTDecorator_CheckEvaluation::ReadValue(const UBehaviorTreeComponent& OwnerComp, float& Result) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;
    FActorEvaluation Evaluation;
    double Timestamp = -1;
    AActor* Actor = nullptr;

    if (!Behavior || (!bCheckCurrentTarget && (Selection == ESetTargetType::Random || Selection == ESetTargetType::BlackboardKey)))
        return false;

    Actor = bCheckCurrentTarget ? Controller->GetTarget() : Behavior->SelectTarget(Selection, Subtype);

    if (!Behavior->GetEvaluation(Actor, Evaluation))
        return false;

    switch (Value)
    {
    case EEvaluationValue::TargetScore: Result = Evaluation.TargetPriority.TotalScore; Timestamp = Evaluation.TargetPriority.EvaluatedAt; break;
    case EEvaluationValue::ThreatScore: Result = Evaluation.Threat.GetThreatScore(); Timestamp = Evaluation.Threat.EvaluatedAt; break;
    case EEvaluationValue::DistanceCm: Result = Evaluation.DistanceCm; Timestamp = Evaluation.ObservedAt; break;
    default: return false;
    }

    return Timestamp >= 0 && OwnerComp.GetWorld()->GetTimeSeconds() - Timestamp <= FMath::Max(0.01f, Behavior->EvaluationLifetime);
}
