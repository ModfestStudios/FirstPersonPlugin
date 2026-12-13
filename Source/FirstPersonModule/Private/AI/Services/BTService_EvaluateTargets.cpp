// Copyrighted : Modfest Studios 2025-2026


#include "AI/Services/BTService_EvaluateTargets.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/TargetEvaluationProfile.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"

UBTService_EvaluateTargets::UBTService_EvaluateTargets()
{
	NodeName = "Evaluate Targets";
	bNotifyTick = true;
	bCreateNodeInstance = false;
}

void UBTService_EvaluateTargets::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);


	AFirstPersonAIController* AIController = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());	
	UBehaviorComponent* BehaviorComponent = AIController ? AIController->GetPawnBehaviorComponent() : nullptr;

	if (!AIController || !BehaviorComponent)
		return;

	BehaviorComponent->EvaluateTargets(TargetProfile, DeltaSeconds);
}

void UBTService_EvaluateTargets::OnSearchStart(FBehaviorTreeSearchData& SearchData)
{
	
}

void UBTService_EvaluateTargets::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{

}

// Descriptions
FString UBTService_EvaluateTargets::GetStaticDescription() const
{
    return BTDescription::Wrap(GetStaticServiceDescription());
}

void UBTService_EvaluateTargets::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    /*AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    if (!Behavior)
        return;
    Values.Add(FString::Printf(TEXT("Profile: %s | Preferred: %s"), *GetNameSafe(TargetProfile), *GetNameSafe(Behavior->GetPreferredTarget())));
    for (const FActorEvaluation& Evaluation : Behavior->GetRankedTargets())
        Values.Add(FString::Printf(TEXT("%s: %.1f | cm %.0f | weighted distance %.2f, health %.2f, confidence %.2f"), *GetNameSafe(Evaluation.Actor.Get()), Evaluation.TargetPriority.TotalScore, Evaluation.DistanceCm, Evaluation.TargetPriority.Distance, Evaluation.TargetPriority.Health, Evaluation.TargetPriority.Confidence));*/
}
