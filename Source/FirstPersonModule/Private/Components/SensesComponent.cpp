// Fill out your copyright notice in the Description page of Project Settings.


#include "Components/SensesComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "Components/VitalsComponent.h"
#include "AI/SensesEvaluationProfile.h"

/*characters*/
#include "Characters/FirstPersonCharacter.h"

/*curves*/
#include "Curves/CurveFloat.h"
#include "Curves/RichCurve.h"

/*engine*/
#include "Engine/World.h"

/*framework*/
#include "GameFramework/Actor.h"

/*players*/
#include "AI/FirstPersonAIController.h"

/*subsystems*/
#include "Subsystems/AIBehaviorSubsystem.h"
#include "Subsystems/CharacterSubsystem.h"

// Sets default values for this component's properties
USensesComponent::USensesComponent()
{	
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
}


// Called when the game starts
void USensesComponent::BeginPlay()
{
	Super::BeginPlay();


	if (GetWorld())
		GetWorld()->GetSubsystem<UAIBehaviorSubsystem>()->RegisterSensesComponent(this);
}


// Called every frame
void USensesComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (auto It = LastSensedTimes.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
			It.RemoveCurrent();
	}
}

void USensesComponent::EvaluateSenses(USensesEvaluationProfile* SensesProfile, float DeltaTime)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !SensesProfile)
		return;

	if (const TSet<AActor*>* ActorsToEvaluate = GetActorsToEvaluate())
	{
		for (AActor* Actor : *ActorsToEvaluate)
		{
			if (!IsValid(Actor) || Actor == GetOwner() || SensedActors.Contains(Actor))
				continue;

			// Collect nearby candidates; EvaluateVision performs the visibility trace once.
			if (SensesProfile->bHasVision && IsWithinDistance(Actor, SensesProfile->MaxVisionDistance))
			{
				FSensesEvaluation ActorEvaluation;

				ActorEvaluation.Actor = Actor;
				ActorEvaluation.TimeInSightToDetect = FMath::FRandRange(SensesProfile->VisualDetectionDelayRange.X, SensesProfile->VisualDetectionDelayRange.Y);
				SensedActors.Add(Actor, ActorEvaluation);
			}
		}
	}

	for (auto It = SensedActors.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
			It.RemoveCurrent();
	}

	if (SensesProfile->bHasVision)
		EvaluateVision(SensesProfile, DeltaTime);
	else
		SensedActors.Empty();
}

void USensesComponent::EvaluateVision(USensesEvaluationProfile* SensesProfile, float DeltaTime)
{
	for (TPair<TWeakObjectPtr<AActor>, FSensesEvaluation>& Pair : SensedActors)
	{
		AActor* Actor = Pair.Key.Get();
		FSensesEvaluation& Evaluation = Pair.Value;

		if (!IsValid(Actor))
			continue;

		const bool bVisible = IsWithinDistance(Actor, SensesProfile->MaxVisionDistance) && HasLineOfSightOf(Actor);

		if (bVisible)
		{
			Evaluation.TimeInSight += DeltaTime;
			Evaluation.TimeSinceSightLost = 0.0f;
			Evaluation.bCurrentlySeen = HasActorExceededVisualDetectionTime(Actor);

			if (Evaluation.bCurrentlySeen)
				Evaluation.AwarenessState = EActorAwarenessState::Detected;
		}
		else
		{
			Evaluation.TimeSinceSightLost += DeltaTime;
			Evaluation.bCurrentlySeen = false;

			if (Evaluation.AwarenessState >= EActorAwarenessState::Detected)
				Evaluation.AwarenessState = EActorAwarenessState::Lost;

			// Preserve detection progress through brief interruptions.
			if (Evaluation.TimeSinceSightLost > SensesProfile->TimeBeforeSightReset)
				Evaluation.TimeInSight = 0.0f;
		}

		Evaluation.SightStrength = bVisible ? GetVisualStrengthAgainstActor(Actor, SensesProfile->VisualFalloff, SensesProfile->MaxVisionDistance) : 0.0f;

		// Only confirmed visual observations refresh remembered position and vitals.
		if (Evaluation.bCurrentlySeen)
		{
			const UVitalsComponent* Vitals = Actor->FindComponentByClass<UVitalsComponent>();

			Evaluation.LastSeenTime = GetWorld()->GetTimeSeconds();
			Evaluation.LastSeenLocation = Actor->GetActorLocation();
			Evaluation.bHasObservedVitals = Vitals != nullptr;
			Evaluation.ObservedLifeState = Vitals ? Vitals->GetLifeState() : ECharacterLifeState::Alive;
			Evaluation.bObservedAlive = Evaluation.ObservedLifeState == ECharacterLifeState::Alive;
			Evaluation.ObservedHealthFraction = Vitals ? FMath::Clamp(Vitals->GetHealth() / FMath::Max(1.0f, Vitals->GetMaxHealth()), 0.0f, 1.0f) : 1.0f;
		}

		// Keep the observation for debugging, but exclude it from detection and stimulus refresh.
		if (Evaluation.bHasObservedVitals && ((Evaluation.ObservedLifeState == ECharacterLifeState::Incapacitated && !SensesProfile->bScoreIncapacitated) || (Evaluation.ObservedLifeState == ECharacterLifeState::Dead && !SensesProfile->bScoreDead)))
		{
			Evaluation.bCurrentlySeen = false;
			Evaluation.AwarenessState = EActorAwarenessState::Unaware;
			Evaluation.SightStrength = 0.0f;
		}
		else if (bVisible)
		{
			RecordActorSensed(Actor);
		}

		if (Evaluation.LastSeenTime >= 0.0f)
			Evaluation.Distance = FVector::Distance(GetOwner()->GetActorLocation(), Evaluation.LastSeenLocation);
	}
}

//TArray<FActorEvaluation> USensesComponent::GetAllKnownActors()
//{
//	return SensedActors;
//}

int32 USensesComponent::GetNumOfActorsSensing()
{
	return SensedActors.Num();
}

void USensesComponent::RecordActorSensed(AActor* Actor)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !GetWorld() || !IsValid(Actor) || Actor == GetOwner())
		return;

	LastSensedTimes.Add(Actor, GetWorld()->GetTimeSeconds());
}

double USensesComponent::GetLastSensedTime(AActor* Actor) const
{
	const double* Timestamp = IsValid(Actor) ? LastSensedTimes.Find(Actor) : nullptr;

	return Timestamp ? *Timestamp : -1.0;
}

FSensesEvaluation USensesComponent::GetActorEvaluation(AActor* Actor) const
{
	if(const FSensesEvaluation* Evalation = SensedActors.Find(Actor))
		return *SensedActors.Find(Actor);
	else
		return FSensesEvaluation();
}

TArray<FSensesEvaluation> USensesComponent::GetSensesDebugEvaluations() const
{
	TArray<FSensesEvaluation> Evaluations;
	const auto SortByActor = [](const FSensesEvaluation& Left, const FSensesEvaluation& Right)
	{
		return Left.Actor->GetPathName() < Right.Actor->GetPathName();
	};

	for (const auto& Pair : SensedActors)
	{
		if (!Pair.Key.IsValid())
			continue;

		// The map key owns actor identity; runtime observations may leave Actor unset.
		FSensesEvaluation& Evaluation = Evaluations.Add_GetRef(Pair.Value);
		Evaluation.Actor = Pair.Key.Get();
	}

	Evaluations.Sort(SortByActor);
	return Evaluations;
}

float USensesComponent::GetDistanceToActor(AActor* Actor)
{
	if (!Actor || !GetOwner())
		return 0.0f;

	return GetOwner()->GetDistanceTo(Actor);
}

bool USensesComponent::IsWithinVisualRange(AActor* Actor, float MaxVisionDistance)
{
	return IsWithinDistance(Actor, MaxVisionDistance);
}

bool USensesComponent::HasActorExceededVisualDetectionTime(AActor* Actor)
{
	if (const auto& Evaluation = SensedActors.Find(Actor))
	{
		return Evaluation->TimeInSight >= Evaluation->TimeInSightToDetect;
	}

	return false;
}

float USensesComponent::GetVisualStrengthAgainstActor(AActor* Actor, FRuntimeFloatCurve VisualFallofCurve, float MaxVisionDistance)
{
	if (!IsWithinDistance(Actor, MaxVisionDistance))
		return 0.0f;

	const FRichCurve* VisualCurve = VisualFallofCurve.GetRichCurveConst();

	if (VisualCurve && !VisualCurve->IsEmpty())
	{
		const float NormalizedDistance = MaxVisionDistance > 0.0f ? FMath::Clamp(GetDistanceToActor(Actor) / MaxVisionDistance, 0.0f, 1.0f) : 0.0f;
		float VisualStrength = VisualCurve->Eval(NormalizedDistance);

		/*truncate to two decimal places*/
		VisualStrength *= 100;
		VisualStrength = FMath::TruncToFloat(VisualStrength);
		VisualStrength /= 100;
		
		return VisualStrength;
	}
	else
		return 1.0f;	
}

TArray<AActor*> USensesComponent::GetDetectedActors() const
{
	if(SensedActors.Num() <= 0)
		return TArray<AActor*>();

	TArray<AActor*> DetectedActors;
	for (const auto& Pair : SensedActors)
	{
		const AActor* Actor = Pair.Key.Get();
		const FSensesEvaluation& Evaluation = Pair.Value;

		/*skip invalid entries*/
		if(!Actor)
			continue;

		if(Evaluation.AwarenessState == EActorAwarenessState::Detected)
			DetectedActors.Add(const_cast<AActor*>(Actor));
	}

	return DetectedActors;
}

int32 USensesComponent::GetNumberOfDetectedActors() const
{
	if (SensedActors.Num() <= 0)
		return 0;

	int32 NumOfDetectedActors = 0;
	for (const auto& Pair : SensedActors)
	{
		const AActor* Actor = Pair.Key.Get();
		const FSensesEvaluation& Evaluation = Pair.Value;

		/*skip invalid entries*/
		if (!Actor)
			continue;

		if (Evaluation.AwarenessState == EActorAwarenessState::Detected)
			NumOfDetectedActors++;
	}

	return NumOfDetectedActors;
}



const TSet<AActor*>* USensesComponent::GetActorsToEvaluate() const
{
	if (UAIBehaviorSubsystem* BSS = GetWorld()->GetSubsystem<UAIBehaviorSubsystem>())
		return &BSS->GetRegisteredActors();
	else
		return nullptr;
}

//TArray<AActor*> USensesComponent::GetActorsToEvaluate()
//{
//	TArray<AActor*> Actors;
//
//	if (UCharacterSubsystem* CSS = GetWorld()->GetGameInstance()->GetSubsystem<UCharacterSubsystem>())
//	{
//		for (AActor* PlayerPawn : CSS->GetAllPlayerPawns())
//		{
//			Actors.AddUnique(PlayerPawn);
//		}
//	}
//
//	return Actors;
//}


// Spatial queries (do not modify observation memory)
FTransform USensesComponent::GetEyeTransform() const
{
    const AActor* Owner = GetOwner();
    const ACharacter* Character = Cast<ACharacter>(Owner);
    const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;

    if (!IsValid(Owner))
        return FTransform::Identity;

    if (!EyeSocketName.IsNone() && Mesh && Mesh->DoesSocketExist(EyeSocketName))
        return Mesh->GetSocketTransform(EyeSocketName, RTS_World);

    const USceneComponent* Root = Owner->GetRootComponent();

    return Root ? Root->GetComponentTransform() : Owner->GetActorTransform();
}

bool USensesComponent::IsWithinDistance(AActor* ActorToCheck, float Distance) const
{
    return IsWithinRange(ActorToCheck, 0.0f, Distance);
}

bool USensesComponent::IsWithinRange(AActor* ActorToCheck, float MinDistance, float MaxDistance) const
{
    const AActor* Owner = GetOwner();

    if (!IsValid(Owner) || !IsValid(ActorToCheck) || Owner == ActorToCheck || !FMath::IsFinite(MinDistance) || !FMath::IsFinite(MaxDistance) || MinDistance < 0.0f || MaxDistance < MinDistance)
        return false;

    const double Distance = FVector::Distance(Owner->GetActorLocation(), ActorToCheck->GetActorLocation());

    return Distance >= MinDistance && Distance <= MaxDistance;
}

bool USensesComponent::HasLineOfSightOf(AActor* ActorToCheck) const
{
    const AActor* Owner = GetOwner();
    UWorld* World = GetWorld();
    FVector TargetEyes;
    FRotator TargetRotation;
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SensesLineOfSight), false);

    if (!IsValid(Owner) || !IsValid(ActorToCheck) || Owner == ActorToCheck || !World)
        return false;

    const FVector EyeLocation = GetEyeTransform().GetLocation();

    ActorToCheck->GetActorEyesViewPoint(TargetEyes, TargetRotation);
    Params.AddIgnoredActor(Owner);

    if (EyeLocation.ContainsNaN() || TargetEyes.ContainsNaN())
        return false;

    const bool bBlocked = World->LineTraceSingleByChannel(Hit, EyeLocation, TargetEyes, ECC_Visibility, Params);

    return !bBlocked || Hit.GetActor() == ActorToCheck;
}
