// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/FirstPersonAIController.h"
#include "BehaviorTree/BlackboardComponent.h"

/*character*/
#include "Characters/FirstPersonCharacter.h"

/*components*/
#include "Components/BehaviorComponent.h"
#include "Components/SensesComponent.h"

/*engine*/
#include "Engine/World.h"

/*subsystems*/
#include "Subsystems/GameMasterSubsystem.h"
#include "Subsystems/AIBehaviorSubsystem.h"

AFirstPersonAIController::AFirstPersonAIController(const FObjectInitializer& ObjectInitializer)
	:Super(ObjectInitializer)
{

}

void AFirstPersonAIController::BeginPlay()
{
	Super::BeginPlay();

	if (GetWorld())
	{
		GetWorld()->GetSubsystem<UAIBehaviorSubsystem>()->RegisterAIController(this);
	}
}

void AFirstPersonAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
		UpdateCurrentTargetRetention();
}

void AFirstPersonAIController::Attack(UAttackAsset* Attack)
{
	/*safety check*/
	if(!Attack)
		return;

	/*forward request to Character*/
	if (AFirstPersonCharacter* Char = GetFirstPersonCharacter())
	{
		Char->Attack(Attack);
	}
}

//===========================
//==========TARGETS==========
//===========================

bool AFirstPersonAIController::HasTarget()
{
	return IsValid(CurrentTarget);
}

void AFirstPersonAIController::SetTarget(AActor* NewTarget)
{
	/*cancel if invalid*/
	if (NewTarget && !IsValid(NewTarget))
		return;

	/*mark our last known target*/
	if (CurrentTarget != nullptr)
		PreviousTarget = CurrentTarget;

	// Re-selecting the same actor does not fake a new sensory stimulus.
	if (NewTarget != CurrentTarget)
		LastCurrentTargetSensedTime = NewTarget && GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;

	/*set target to new one*/
	CurrentTarget = NewTarget;

    if (!TargetOutputKey.IsNone() && GetBlackboardComponent())
        GetBlackboardComponent()->SetValueAsObject(TargetOutputKey, NewTarget);
}

void AFirstPersonAIController::SetTargetOutputKey(FName Key)
{
    // Changing direction/binding must not overwrite a previous output or a new Blackboard input.
    TargetOutputKey = Key;
}

AActor* AFirstPersonAIController::GetTarget() const
{
	return CurrentTarget;
}

void AFirstPersonAIController::UpdateCurrentTargetRetention()
{
	const USensesComponent* Senses = GetPawnSensesComponent();
	const UBehaviorComponent* Behavior = GetPawnBehaviorComponent();
	const double Now = GetWorld()->GetTimeSeconds();
	const double LastSensedTime = Senses ? Senses->GetLastSensedTime(CurrentTarget) : -1.0;
	const double Timeout = Behavior && FMath::IsFinite(Behavior->TargetLostTimeout) ? FMath::Max(0.0f, Behavior->TargetLostTimeout) : 5.0;

	if (!IsValid(CurrentTarget))
	{
		if (CurrentTarget)
			SetTarget(nullptr);

		return;
	}

	if (FMath::IsFinite(LastSensedTime) && LastSensedTime >= 0.0 && LastSensedTime <= Now)
		LastCurrentTargetSensedTime = FMath::Max(LastCurrentTargetSensedTime, LastSensedTime);

	// Cached visibility and expired scores cannot extend or shorten this timer.
	if (Now > LastCurrentTargetSensedTime && Now - LastCurrentTargetSensedTime >= Timeout)
		SetTarget(nullptr);
}

AActor* AFirstPersonAIController::GetClosestThreat()
{
	if(AFirstPersonCharacter* Char = GetPawn<AFirstPersonCharacter>())
		if(UBehaviorComponent* BehaviorComponent = Char->GetBehaviorComponent())
			return BehaviorComponent->GetClosestThreat();

	
		return nullptr;
}

//=========================
//=========THREATS=========
//=========================

AActor* AFirstPersonAIController::GetHighestThreat()
{
	if (AFirstPersonCharacter* Char = GetPawn<AFirstPersonCharacter>())
		if (UBehaviorComponent* BehaviorComponent = Char->GetBehaviorComponent())
			return BehaviorComponent->GetHighestThreat();


	return nullptr;
}

AActor* AFirstPersonAIController::GetLowestThreat()
{
	if (AFirstPersonCharacter* Char = GetPawn<AFirstPersonCharacter>())
		if (UBehaviorComponent* BehaviorComponent = Char->GetBehaviorComponent())
			return BehaviorComponent->GetLowestThreat();


	return nullptr;
}

TArray<AActor*> AFirstPersonAIController::GetThreats()
{
	return GetThreatsFiltered(FThreatFilter());
}

TArray<AActor*> AFirstPersonAIController::GetThreatsFiltered(const FThreatFilter& Filter)
{
	const UBehaviorComponent* Behavior = GetPawnBehaviorComponent();

	return Behavior ? Behavior->GetThreatsFiltered(Filter) : TArray<AActor*>();
}

//====================
//========PAWN========	
//====================

AFirstPersonCharacter* AFirstPersonAIController::GetFirstPersonCharacter()
{
	return GetPawn<AFirstPersonCharacter>();
}

USensesComponent* AFirstPersonAIController::GetPawnSensesComponent()
{
	if (AFirstPersonCharacter* Char = GetPawn<AFirstPersonCharacter>())
		return Char->GetSensesComponent();

	return nullptr;
}

UBehaviorComponent* AFirstPersonAIController::GetPawnBehaviorComponent()
{
	if (AFirstPersonCharacter* Char = GetPawn<AFirstPersonCharacter>())
		return Char->GetBehaviorComponent();

	return nullptr;
}
