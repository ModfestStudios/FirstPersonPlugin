// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_AttackEnd.generated.h"

UCLASS(const, HideCategories = Object, CollapseCategories, meta = (DisplayName = "Attack End"))
class FIRSTPERSONMODULE_API UAnimNotify_AttackEnd : public UAnimNotify
{
	GENERATED_BODY()

public:
	// Matches an Anim Event hit volume in the executing Attack Asset.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
		FName VolumeName = NAME_None;

	//=====================================================================================
	//=====================================FUNCTIONS=======================================
	//=====================================================================================

	// Attack window
	UAnimNotify_AttackEnd();
	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
};
