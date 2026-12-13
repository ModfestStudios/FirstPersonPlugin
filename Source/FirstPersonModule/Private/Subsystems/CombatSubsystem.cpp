// Copyrighted : Modfest Studios 2025-2026


#include "Subsystems/CombatSubsystem.h"
#include "Combat/Combat.h"
#include "Combat/AttackAsset.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

/*debug*/
#include "DrawDebugHelpers.h"


void UCombatSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	PruneAttackHistory();

	/*process our remaining attacks*/
	if(Attacks.Num() > 0)
		ProcessAttacks(DeltaTime);
	

}

//void UCombatSubsystem::ProcessAttacks(float DeltaTime)
//{
//	/*loop backwards so attacks can safely be removed*/
//	for (int32 AttackIndex = Attacks.Num() - 1; AttackIndex >= 0; --AttackIndex)
//	{
//		FActiveAttack& Attack = Attacks[AttackIndex];
//
//		/*safety check*/
//		if (!IsValid(Attack.AttackAsset) || !IsValid(Attack.Attacker))
//		{
//			RemoveAttack(AttackIndex);
//			continue;
//		}
//
//		/*advance attack time*/
//		Attack.ElapsedTime += DeltaTime;
//
//		/*attack has completely finished*/
//		if (Attack.ElapsedTime >= Attack.EndTime)
//		{
//			RemoveAttack(AttackIndex);
//			continue;
//		}
//
//		/*cache values used by all hit volumes*/
//		AActor* Attacker = Attack.Attacker;
//		const FTransform ActorTransform = Attacker->GetActorTransform();
//		const float ElapsedTime = Attack.ElapsedTime;
//
//		/*process active hit volumes*/
//		for (const FAttackHitVolume& Volume : Attack.HitVolumes)
//		{
//			const float StartTime = Volume.StartDelay;
//			const float EndTime = Volume.StartDelay + Volume.Duration;
//
//			/*volume isn't active right now*/
//			if (ElapsedTime < StartTime || ElapsedTime >= EndTime)
//				continue;
//
//			const FVector SweepStart = ActorTransform.TransformPosition(Volume.StartOffset);
//			const FVector SweepDirection = Volume.Direction;
//			const float SweepRange = Volume.Range;
//			const EAttackTraceShape TraceShape = Volume.TraceShape;
//			const FVector TraceExtent = Volume.ShapeExtent;
//			const FRotator ShapeRotation = Volume.ShapeRotation;
//
//			TArray<AActor*> IgnoredActors;
//
//			PerformMeleeTrace(SweepStart,SweepDirection,SweepRange,TraceShape,TraceExtent,ShapeRotation,Attacker,IgnoredActors,Attack.bDebugging
//			);
//		}
//	}
//}

void UCombatSubsystem::ProcessAttacks(float DeltaTime)
{
	TArray<TFunction<void()>> PendingDamage;

	if (GetWorld()->GetNetMode() == NM_Client)
		return;

	/*loop backwards so we can safely remove attacks*/
	for (int32 AttackIndex = Attacks.Num() - 1; AttackIndex >= 0; --AttackIndex)
	{
		FActiveAttack& Attack = Attacks[AttackIndex];

		if (Attack.Execution->bFinished)
		{
			RemoveAttack(AttackIndex);
			continue;
		}

		/*safety check*/
		if (!IsValid(Attack.AttackAsset) || !IsValid(Attack.Attacker) || !Attack.Attacker->HasAuthority())
		{
			RemoveAttack(AttackIndex);
			continue;
		}

		if (Attack.Execution->MontageInstanceID != INDEX_NONE)
		{
			UAnimInstance* Anim = Attack.Execution->AnimInstance.Get();
			FAnimMontageInstance* Instance = Anim ? Anim->GetMontageInstanceForID(Attack.Execution->MontageInstanceID) : nullptr;
			const ACharacter* Character = Cast<ACharacter>(Attack.Attacker);

			if (!Instance || !Character || !Character->GetMesh() || Character->GetMesh()->GetAnimInstance() != Anim)
			{
				RemoveAttack(AttackIndex);
				continue;
			}

			// Stop tracing immediately during blend-out; callbacks decide success/interruption.
			if (Instance->IsStopped())
				continue;
		}

		Attack.ElapsedTime += DeltaTime;

		AActor* Attacker = Attack.Attacker;
		const FTransform ActorTransform = Attacker->GetActorTransform();

		bool bAttackFinished = true;

		for (FActiveAttackVolume& ActiveVolume : Attack.HitVolumes)
		{
			const FAttackHitVolume& Volume = ActiveVolume.Volume;

			if (ActiveVolume.bEnded)
				continue;

			/*waiting for activation*/
			if (!ActiveVolume.bActivated)
			{
				bAttackFinished = false;
				continue;
			}

			const float StartTime = ActiveVolume.ActivationTime;
			const bool bAnimEvent = Volume.AttackTiming == EAttackTiming::AnimEvent;
			const float EndTime = StartTime + Volume.Duration;

			/*volume still has lifetime remaining*/
			if (bAnimEvent || Attack.ElapsedTime < EndTime)
			{
				bAttackFinished = false;
			}

			/*not currently inside this volume's active window*/
			if (Attack.ElapsedTime < StartTime || (!bAnimEvent && Attack.ElapsedTime >= EndTime))
			{
				continue;
			}

			const FVector SweepStart = Attacker->GetActorLocation() + Attacker->GetActorQuat().RotateVector(Volume.StartOffset);
			const FVector SweepDirection =
				ActorTransform.TransformVectorNoScale(Volume.Direction).GetSafeNormal();

			const FQuat WorldShapeRotation =
				Attacker->GetActorQuat() * Volume.ShapeRotation.Quaternion();

			const FRotator ShapeRotation = WorldShapeRotation.Rotator();

			TArray<AActor*> IgnoredActors;

			const TArray<FHitResult> HitResults = PerformMeleeTrace(SweepStart, SweepDirection, Volume.Range, Volume.TraceShape, Volume.ShapeExtent, ShapeRotation, Attacker, IgnoredActors, Attack.bDebugging);

			ProcessAttackHits(Attack, HitResults, SweepDirection, PendingDamage);
		}

		// Montage attacks finish with the montage, even if all hit windows ended earlier.
		if (Attack.Execution->MontageInstanceID == INDEX_NONE && bAttackFinished)
		{
			Attack.Execution->bFinished = true;
			Attack.Execution->bSucceeded = true;
			RemoveAttack(AttackIndex);
		}
	}

	// Damage callbacks may start another attack or destroy an actor.
	for (TFunction<void()>& ApplyDamage : PendingDamage)
	{
		ApplyDamage();
	}
}

void UCombatSubsystem::ProcessAttackHits(FActiveAttack& Attack, const TArray<FHitResult>& Hits, const FVector& Direction, TArray<TFunction<void()>>& PendingDamage)
{
	float MinDamage = 0.0f;
	float MaxDamage = 0.0f;
	int64 MinRandomDamage = 0;
	int64 MaxRandomDamage = 0;
	const APawn* Pawn = Cast<APawn>(Attack.Attacker);
	const TWeakObjectPtr<AActor> Causer = Attack.Attacker;
	const TWeakObjectPtr<AController> Instigator = Pawn ? Pawn->GetController() : Attack.Attacker->GetInstigatorController();

	if (Attack.AttackAsset->bRandomizeDamage)
	{
		const FVector2D& Range = Attack.AttackAsset->DamageRange;

		if (!FMath::IsFinite(Range.X) || !FMath::IsFinite(Range.Y))
			return;

		// Bound conversion and use int64 rolls so the inclusive integer range cannot overflow.
		MinRandomDamage = FMath::RoundToInt64(FMath::Clamp(Range.X, 0.0, double(MAX_int32)));
		MaxRandomDamage = FMath::Max(MinRandomDamage, FMath::RoundToInt64(FMath::Clamp(Range.Y, 0.0, double(MAX_int32))));
		MinDamage = float(MinRandomDamage);
		MaxDamage = float(MaxRandomDamage);
	}
	else
	{
		if (!FMath::IsFinite(Attack.AttackAsset->Damage))
			return;

		MinDamage = FMath::Max(0.0f, Attack.AttackAsset->Damage);
		MaxDamage = MinDamage;
	}

	if (MaxDamage <= 0.0f)
		return;

	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();

		if (!IsValid(Actor) || Actor == Attack.Attacker || !Actor->CanBeDamaged() || Attack.ActorsHit.Contains(Actor))
			continue;

		const float Damage = Attack.AttackAsset->bRandomizeDamage ? float(FMath::RandRange(MinRandomDamage, MaxRandomDamage)) : MinDamage;
		const TWeakObjectPtr<AActor> Victim = Actor;

		// Consume the hit even when the roll is zero, so later overlaps cannot reroll it.
		Attack.ActorsHit.Add(Actor);

		if (Damage <= 0.0f)
			continue;

		const auto DispatchDamage = [Victim, Causer, Instigator, Damage, Direction, Hit]()
		{
			if (Victim.IsValid() && Causer.IsValid() && Causer->HasAuthority())
				UGameplayStatics::ApplyPointDamage(Victim.Get(), Damage, Direction, Hit, Instigator.Get(), Causer.Get(), nullptr);
		};

		PendingDamage.Add(DispatchDamage);
	}
}

void UCombatSubsystem::InitiateAttack(UAttackAsset* Attack, AActor* Attacker)
{
	StartAttack(Attack, Attacker);
}

void UCombatSubsystem::ActivateAttackVolume(AActor* Attacker, FName VolumeName)
{
	for (FActiveAttack& Attack : Attacks)
	{
		if (Attack.Attacker != Attacker || Attack.Execution->bFinished || VolumeName.IsNone())
			continue;

		for (FActiveAttackVolume& Volume : Attack.HitVolumes)
		{
			if (Volume.Volume.VolumeName == VolumeName && Volume.Volume.AttackTiming == EAttackTiming::AnimEvent && !Volume.bActivated && !Volume.bEnded)
			{
				Volume.bActivated = true;
				Volume.ActivationTime = Attack.ElapsedTime;
			}
		}
	}
}

TSharedPtr<FAttackExecutionState> UCombatSubsystem::StartAttack(UAttackAsset* Attack, AActor* Attacker)
{
	if (!IsValid(Attack) || !IsValid(Attacker) || !Attacker->HasAuthority() || GetWorld()->GetNetMode() == NM_Client)
		return nullptr;

	ACharacter* Character = Cast<ACharacter>(Attacker);
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	bool bRequiresMontage = false;

	for (const FAttackHitVolume& Volume : Attack->HitVolumes)
	{
		if (Volume.AttackTiming == EAttackTiming::AnimEvent)
		{
			bRequiresMontage = true;

			if (Volume.VolumeName.IsNone())
				return nullptr;
		}
	}

	if ((bRequiresMontage && !Attack->AttackAnimation) || (Attack->AttackAnimation && !Anim))
		return nullptr;

	if (Attack->AttackAnimation)
	{
		// Retire the prior montage execution before replacing its animation.
		for (int32 Index = Attacks.Num() - 1; Index >= 0; --Index)
		{
			if (Attacks[Index].Attacker == Attacker && Attacks[Index].Execution->MontageInstanceID != INDEX_NONE)
				CancelAttack(Attacks[Index].Execution);
		}

		if (Anim->Montage_Play(Attack->AttackAnimation) <= 0.0f)
			return nullptr;
	}

	TSharedPtr<FAttackExecutionState> Execution = AddAttack(Attack, Attacker);

	if (Attack->AttackAnimation)
	{
		FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Attack->AttackAnimation);

		if (!Instance)
		{
			CancelAttack(Execution);
			return nullptr;
		}

		const TWeakPtr<FAttackExecutionState> WeakExecution = Execution;
		const auto OnEnded = [WeakExecution](UAnimMontage* Montage, bool bInterrupted)
		{
			if (const TSharedPtr<FAttackExecutionState> State = WeakExecution.Pin())
			{
				if (!State->bFinished)
				{
					State->bFinished = true;
					State->bSucceeded = !bInterrupted;
				}
			}
		};
		const auto OnBlendingOut = [WeakExecution](UAnimMontage* Montage, bool bInterrupted)
		{
			if (bInterrupted)
			{
				if (const TSharedPtr<FAttackExecutionState> State = WeakExecution.Pin())
				{
					State->bFinished = true;
					State->bSucceeded = false;
				}
			}
		};

		Execution->AnimInstance = Anim;
		Execution->MontageInstanceID = Instance->GetInstanceID();
		Instance->OnMontageEnded.BindLambda(OnEnded);
		Instance->OnMontageBlendingOutStarted.BindLambda(OnBlendingOut);
		Attacks.Last().PreviousVisibilityTickOption = static_cast<uint8>(Mesh->VisibilityBasedAnimTickOption);
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}

	return Execution;
}

void UCombatSubsystem::CancelAttack(const TSharedPtr<FAttackExecutionState>& Execution)
{
	// Copy the handle before removing an array entry that may own the caller's reference.
	const TSharedPtr<FAttackExecutionState> State = Execution;

	if (!State.IsValid())
		return;

	State->bFinished = true;
	State->bSucceeded = false;

	if (UAnimInstance* Anim = State->AnimInstance.Get())
	{
		if (FAnimMontageInstance* Instance = Anim->GetMontageInstanceForID(State->MontageInstanceID))
			Instance->Stop(FAlphaBlend(0.1f), true);
	}

	for (int32 Index = Attacks.Num() - 1; Index >= 0; --Index)
	{
		if (Attacks[Index].Execution == State)
			RemoveAttack(Index);
	}
}

void UCombatSubsystem::SetAttackVolumeWindow(USkeletalMeshComponent* Mesh, int32 MontageInstanceID, FName VolumeName, bool bBegin)
{
	if (!Mesh || !Mesh->GetOwner() || !Mesh->GetOwner()->HasAuthority() || GetWorld()->GetNetMode() == NM_Client || MontageInstanceID == INDEX_NONE || VolumeName.IsNone())
		return;

	for (FActiveAttack& Attack : Attacks)
	{
		const TSharedPtr<FAttackExecutionState>& State = Attack.Execution;

		if (State->bFinished || Attack.Attacker != Mesh->GetOwner() || State->AnimInstance.Get() != Mesh->GetAnimInstance() || State->MontageInstanceID != MontageInstanceID)
			continue;

		for (FActiveAttackVolume& Volume : Attack.HitVolumes)
		{
			if (Volume.Volume.AttackTiming != EAttackTiming::AnimEvent || Volume.Volume.VolumeName != VolumeName)
				continue;

			if (bBegin && !Volume.bActivated && !Volume.bEnded)
			{
				Volume.bActivated = true;
				Volume.ActivationTime = Attack.ElapsedTime;
			}
			else if (!bBegin)
			{
				Volume.bEnded = true;
			}
		}
	}
}

TSharedPtr<FAttackExecutionState> UCombatSubsystem::AddAttack(UAttackAsset* Attack, AActor* Attacker)
{
	FActiveAttack NewAttack;

	NewAttack.Attacker = Attacker;
	NewAttack.AttackAsset = Attack;
	NewAttack.Execution = MakeShared<FAttackExecutionState>();
	NewAttack.ExecutionTimestamp = GetWorld()->GetTimeSeconds();
	NewAttack.bDebugging = Attack->bDebugAttack;

	for (const FAttackHitVolume& Volume : Attack->HitVolumes)
	{
		FActiveAttackVolume ActiveVolume;

		ActiveVolume.Volume = Volume;

		if (Volume.AttackTiming == EAttackTiming::Timed)
		{
			ActiveVolume.bActivated = true;
			ActiveVolume.ActivationTime = Volume.StartDelay;
		}

		NewAttack.HitVolumes.Add(ActiveVolume);
	}

	const TSharedPtr<FAttackExecutionState> Execution = NewAttack.Execution;

	Attacks.Add(MoveTemp(NewAttack));
	RecordAttackUse(Attacker, Attack);
	return Execution;
}

void UCombatSubsystem::RemoveAttack(int32 AttackIndex)
{
	if (!Attacks.IsValidIndex(AttackIndex))
		return;

	FActiveAttack& Attack = Attacks[AttackIndex];
	const TSharedPtr<FAttackExecutionState> State = Attack.Execution;

	State->bFinished = true;

	if (UAnimInstance* Anim = State->AnimInstance.Get())
	{
		if (USkeletalMeshComponent* Mesh = Anim->GetSkelMeshComponent())
			Mesh->VisibilityBasedAnimTickOption = static_cast<EVisibilityBasedAnimTickOption>(Attack.PreviousVisibilityTickOption);
	}

	Attacks.RemoveAtSwap(AttackIndex);
}

TArray<FHitResult> UCombatSubsystem::PerformMeleeTrace(FVector TraceStart, FVector Direction, float Range, EAttackTraceShape TraceShape, FVector ShapeExtent, FRotator ShapeRotation, AActor* Instigator, const TArray<AActor*>& IgnoredActors, bool bDebug)
{
	/*initialize*/
	TArray<FHitResult> HitResults;
	ShapeExtent = ShapeExtent.GetAbs(); //santiization
	Direction = Direction.GetSafeNormal(); //normalize just in-case it's not 0-1 unit range
	FVector TraceEnd = TraceStart + (Direction * Range);
	ECollisionChannel TraceChannel = ECollisionChannel::ECC_GameTraceChannel3; //designated melee channel
	FCollisionQueryParams CollisionParams(SCENE_QUERY_STAT(PerformMeleeTrace), false);
	CollisionParams.AddIgnoredActor(Instigator);		
	CollisionParams.AddIgnoredActors(IgnoredActors);
	bool bBlockingHit = false;	
	FCollisionShape CollisionShape;

	switch (TraceShape)
	{
	case EAttackTraceShape::Box:
		CollisionShape = FCollisionShape::MakeBox(ShapeExtent);
		break;

	case EAttackTraceShape::Sphere:
		CollisionShape = FCollisionShape::MakeSphere(ShapeExtent.X);
		break;

	case EAttackTraceShape::Capsule:
		CollisionShape = FCollisionShape::MakeCapsule(ShapeExtent.X, ShapeExtent.Z);
		break;

	default:
		CollisionShape = FCollisionShape::MakeBox(ShapeExtent);
		break;
	}

	if(bDebug)
		UE_LOG(LogTemp, Log, TEXT("UCombatSubsystem::PerformMeleeTrace()"));

	/*perform trace*/
	bBlockingHit = GetWorld()->SweepMultiByChannel(HitResults, TraceStart, TraceEnd, ShapeRotation.Quaternion(), TraceChannel, CollisionShape, CollisionParams);
	
	
	if (bDebug)
	{
		/*line to show direction*/
		DrawDebugLine(GetWorld(), TraceStart, TraceEnd, FColor::Yellow, false, 2.0f,1,3.0f);	

		for (FHitResult Hit : HitResults)
		{
			if(Hit.GetActor())
				UE_LOG(LogTemp,Log,TEXT("\t HIT ACTOR (%s)"), *GetNameSafe(Hit.GetActor()));
			if(Hit.GetComponent())
				UE_LOG(LogTemp, Log, TEXT("\t HIT COMPONENT (%s)"), *GetNameSafe(Hit.GetComponent()));
		}

		FColor InactiveColor = FColor::Silver;
		FColor StartColor = FColor::Turquoise;
		FColor HitColor = FColor::Orange;
		FColor MissedColor = FColor::Yellow;
		bool bHit = HitResults.Num() > 0;

		if (TraceShape == EAttackTraceShape::Box)
		{
			DrawDebugBox(
				GetWorld(),
				TraceStart,
				ShapeExtent,
				StartColor,
				false,
				2.0f);
			
			DrawDebugBox(GetWorld(),
			TraceEnd,
			ShapeExtent,
			ShapeRotation.Quaternion(),
			bHit ? HitColor : MissedColor, 
			false, bHit ? 4.0f : 2.0f,
			bHit ? 1 : 2, 
			bHit ? 3.0f : 1.0f);
		}
		else if (TraceShape == EAttackTraceShape::Capsule)
		{
			DrawDebugCapsule(
				GetWorld(),
				TraceStart,
				ShapeExtent.Z,
				ShapeExtent.X,
				ShapeRotation.Quaternion(),
				StartColor,
				false,
				2.0f
			);

			DrawDebugCapsule(
				GetWorld(),
				TraceEnd,
				ShapeExtent.Z,
				ShapeExtent.X,
				ShapeRotation.Quaternion(),
				bHit ? HitColor : MissedColor,
				false,
				bHit ? 4.0f : 2.0f,
				bHit ? 1 : 2,
				bHit ? 3.0f : 1.0f
			);
		}
		else if (TraceShape == EAttackTraceShape::Sphere)
		{
			DrawDebugSphere(
				GetWorld(),
				TraceStart,
				ShapeExtent.X,
				12,
				StartColor,
				false,
				2.0f
			);

			DrawDebugSphere(
				GetWorld(),
				TraceEnd,
				ShapeExtent.X,
				12,
				bHit ? HitColor : MissedColor,
				false,
				bHit ? 4.0f : 2.0f,
				bHit ? 1 : 2,
				bHit ? 3.0f : 1.0f
			);
		}
	}

	/*return results*/
	return HitResults;
}

// Attack history
bool UCombatSubsystem::GetLastAttackUseTime(AActor* Attacker, const UAttackAsset* Attack, bool bAnyAttack, double& Timestamp) const
{
    const FAttackUseHistory* History = IsValid(Attacker) ? AttackHistory.Find(Attacker) : nullptr;

    Timestamp = -1.0;

    if (!History)
        return false;

    if (bAnyAttack)
    {
        Timestamp = History->LastAnyAttackTime;
        return Timestamp >= 0.0;
    }

    const double* LastUse = IsValid(Attack) ? History->LastUseByAttack.Find(Attack) : nullptr;

    if (!LastUse)
        return false;

    Timestamp = *LastUse;
    return true;
}

void UCombatSubsystem::RecordAttackUse(AActor* Attacker, UAttackAsset* Attack)
{
    FAttackUseHistory& History = AttackHistory.FindOrAdd(Attacker);
    const double Now = GetWorld()->GetTimeSeconds();

    History.LastAnyAttackTime = Now;
    History.LastUseByAttack.Add(Attack, Now);
}

void UCombatSubsystem::PruneAttackHistory()
{
    for (auto ActorIt = AttackHistory.CreateIterator(); ActorIt; ++ActorIt)
    {
        if (!ActorIt.Key().IsValid())
        {
            ActorIt.RemoveCurrent();
            continue;
        }

        for (auto AttackIt = ActorIt.Value().LastUseByAttack.CreateIterator(); AttackIt; ++AttackIt)
        {
            if (!AttackIt.Key().IsValid())
                AttackIt.RemoveCurrent();
        }
    }
}
