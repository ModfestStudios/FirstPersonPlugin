// Copyright (c) 2022 Pocket Sized Animations

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Damage/DamageType_Bullet.h"
#include "ProjectileInfo.generated.h"

/**
 *
 */
UCLASS(BlueprintType)
class FIRSTPERSONMODULE_API UProjectileInfo : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "General")
		bool bUseVariableDamage;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "General")
		float Damage = 25.0f;
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="General")
    TSubclassOf<UDamageType> DamageType = UDamageType_Bullet::StaticClass();
	/*damage percentage based on dinstance traveled in meters*/
	UPROPERTY(EditAnywhere, Category = "General", meta = (EditCondition = "bUseVariableDamage", EditConditionHides))
		FRuntimeFloatCurve DamageCurve;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "General", meta = (Units = "m/s"))
		float Velocity = 922.0f;
	/*how many meters can this projectile go before Gravity effects it*/
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "General", meta = (Units = "m/s"))
		float EffectiveRange = 800.0f;





	UFUNCTION()
		float GetDamage();

};
