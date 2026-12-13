// Copyrighted : Modfest Studios 2025-2026


#include "AI/Decorators/BTDecorator_HasDetectedActor.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "Characters/FirstPersonCharacter.h"
#include "Components/SensesComponent.h"

UBTDecorator_HasDetectedActor::UBTDecorator_HasDetectedActor()
{
	NodeName = "Has Detected Actor";
	//bNotifyTick = true;
	//bCreateNodeInstance = false;
}

bool UBTDecorator_HasDetectedActor::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	/*initialize*/
	AFirstPersonAIController* AIController = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
	AFirstPersonCharacter* Pawn = AIController ? AIController->GetPawn<AFirstPersonCharacter>() : nullptr;
	USensesComponent* SensesComponent = Pawn ? Pawn->GetSensesComponent() : nullptr;

	/*safety check*/
	if (!AIController || !Pawn || !SensesComponent)
		return false;

	int32 NumActorsDetected = SensesComponent->GetNumberOfDetectedActors();
	
	if(DetectionCriteria == EActorDetectionCriteria::Any && NumActorsDetected > 0)
		return true;
	if(DetectionCriteria == EActorDetectionCriteria::EqualTo && NumActorsDetected == NumberOfActors)
		return true;
	if(DetectionCriteria == EActorDetectionCriteria::LessThan && NumActorsDetected > 0 && (NumActorsDetected < NumberOfActors))
		return true;
	if(DetectionCriteria == EActorDetectionCriteria::GreaterThan && NumActorsDetected > NumberOfActors)
		return true;

	/*otherwise return false*/
	return false;
}

FString UBTDecorator_HasDetectedActor::GetStaticDescription() const
{
	if (DetectionCriteria == EActorDetectionCriteria::Any)
		return IsInversed() ? TEXT("NOT Detected > 0") : TEXT("Detected > 0");

	if (DetectionCriteria == EActorDetectionCriteria::EqualTo)
		return FString::Printf(TEXT("%sDetected = %d"), IsInversed() ? TEXT("NOT ") : TEXT(""), NumberOfActors);

	if (DetectionCriteria == EActorDetectionCriteria::LessThan)
		return FString::Printf(TEXT("%sDetected: 0 < count < %d"), IsInversed() ? TEXT("NOT ") : TEXT(""), NumberOfActors);

	if (DetectionCriteria == EActorDetectionCriteria::GreaterThan)
		return FString::Printf(TEXT("%sDetected > %d"), IsInversed() ? TEXT("NOT ") : TEXT(""), NumberOfActors);

	else
		return BTDescription::Wrap("");
	
}

void UBTDecorator_HasDetectedActor::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
	AFirstPersonAIController* AIController = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
	AFirstPersonCharacter* Pawn = AIController ? AIController->GetPawn<AFirstPersonCharacter>() : nullptr;
	USensesComponent* SensesComponent = Pawn ? Pawn->GetSensesComponent() : nullptr;

	if(!AIController || !Pawn || !SensesComponent)
		return;

	int32 NumActorsDetected = SensesComponent->GetNumberOfDetectedActors();
	FString RuntimeString = "Detected: " + FString::FromInt(NumActorsDetected);

	Values.Add(BTDescription::Wrap(RuntimeString));	
}
