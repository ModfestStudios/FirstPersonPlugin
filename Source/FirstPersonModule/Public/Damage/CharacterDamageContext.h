#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "GameFramework/DamageType.h"
#include "CharacterDamageContext.generated.h"

UENUM(BlueprintType)
enum class EReactionDirection : uint8 { Any, Front, Back, Left, Right, Above, Below };

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FCharacterDamageContext
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    float Damage = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    TSubclassOf<UDamageType> DamageType;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    TObjectPtr<AActor> DamageCauser = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    TObjectPtr<AController> Instigator = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    bool bHasHit = false;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    FHitResult Hit;
    // World-space direction the attack travels, not the impact surface normal.
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    FVector TravelDirection = FVector::ZeroVector;
    // Direction toward the source in the victim's local frame at impact.
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    FVector LocalIncomingDirection = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    EReactionDirection IncomingDirection = EReactionDirection::Any;
    UPROPERTY(BlueprintReadOnly, Category="Damage")
    FName BodyRegion = NAME_None;
};
