// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat.h"
#include "AttackAsset.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UAttackAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:


	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		FName Name = FName("Generic Attack");
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		EAttackCategory Category = EAttackCategory::Melee;
	// Damage is applied once per actor during each execution of this attack.
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		bool bRandomizeDamage = false;
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", EditCondition = "!bRandomizeDamage", EditConditionHides))
		float Damage = 10.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "2147483647", EditCondition = "bRandomizeDamage", EditConditionHides, ToolTip = "Inclusive whole-number damage range, rolled once per victim per attack execution. Bounds round to the nearest nonnegative integer. Reversed bounds use the minimum for both ends."))
		FVector2D DamageRange = FVector2D(5.0, 15.0);

		/*the min/max range of the attack*/
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		FVector2D Range = FVector2D(50, 150);
		/*cooldown time before this attack can be used again*/
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		float Cooldown = 0.5f;
		/*how much stamina does this action cost*/
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		float StaminaDrain = 23.0f;


	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		bool bDebugAttack = false;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
		TArray<FAttackHitVolume> HitVolumes;



		/*the animation montage that'll play this attack*/
	UPROPERTY(EditDefaultsOnly, Category = "Animations")
		TObjectPtr<class UAnimMontage> AttackAnimation;
	
};
