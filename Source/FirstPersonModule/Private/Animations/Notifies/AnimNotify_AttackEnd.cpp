// Copyrighted : Modfest Studios 2025-2026

#include "Animations/Notifies/AnimNotify_AttackEnd.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Subsystems/CombatSubsystem.h"

// Attack window
UAnimNotify_AttackEnd::UAnimNotify_AttackEnd()
{
	bIsNativeBranchingPoint = true;
}

FString UAnimNotify_AttackEnd::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Attack End: %s"), *VolumeName.ToString());
}

void UAnimNotify_AttackEnd::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	const UE::Anim::FAnimNotifyMontageInstanceContext* Context = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
	UCombatSubsystem* Combat = World && World->IsGameWorld() ? World->GetSubsystem<UCombatSubsystem>() : nullptr;

	if (Combat && Context)
		Combat->SetAttackVolumeWindow(MeshComp, Context->MontageInstanceID, VolumeName, false);
}

void UAnimNotify_AttackEnd::BranchingPointNotify(FBranchingPointNotifyPayload& Payload)
{
	UWorld* World = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetWorld() : nullptr;
	UCombatSubsystem* Combat = World && World->IsGameWorld() ? World->GetSubsystem<UCombatSubsystem>() : nullptr;

	if (Combat)
		Combat->SetAttackVolumeWindow(Payload.SkelMeshComponent, Payload.MontageInstanceID, VolumeName, false);
}
