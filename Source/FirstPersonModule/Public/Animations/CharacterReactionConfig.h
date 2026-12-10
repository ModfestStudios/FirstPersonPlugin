#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/DamageType.h"
#include "Damage/CharacterDamageContext.h"
#include "CharacterReactionConfig.generated.h"

UENUM(BlueprintType)
enum class ECollapseOutcome : uint8 { Both, Incapacitation, Death };

UENUM(BlueprintType)
enum class EHitReactionInterruption : uint8 { PreserveActions, ReplaceHitReaction, InterruptActions };

// Montage slot tracks and blend settings remain authoritative on the montage asset.
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FReactionAnimation
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
    TObjectPtr<UAnimMontage> Montage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin="0.0"))
    float SelectionWeight = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin="0.01"))
    float PlayRate = 1.0f;
    // Used only for incapacitation/death; hit and recovery animations ignore these options.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll")
    bool bUseRagdoll = true;
    // Transfer sampled animation and character movement velocity. Impact push is independent.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(EditCondition="bUseRagdoll"))
    bool bTransferMomentumOnRagdoll = true;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FReactionCriteria
{
    GENERATED_BODY()
    // Unset accepts any damage type. Configured types also match derived damage types.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Criteria")
    TSubclassOf<UDamageType> DamageType;
    // None accepts any region, including unknown capsule hits.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Criteria")
    FName BodyRegion = NAME_None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Criteria")
    EReactionDirection IncomingDirection = EReactionDirection::Any;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Criteria")
    int32 Priority = 0;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FReactionBodyRegion
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
    FName Region = NAME_None;
    // Explicit bone names; no implicit skeleton traversal.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
    TArray<FName> Bones;
};

// Non-incapacitating damage: flinches while the character remains alive and active.
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FHitReactionRule
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Reaction")
    FReactionCriteria Criteria;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Reaction", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> Animations;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Reaction", meta=(ClampMin="0.0", ClampMax="1.0"))
    float BlendStrength = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Reaction")
    EHitReactionInterruption Interruption = EHitReactionInterruption::PreserveActions;
};

// Collapse reactions for incapacitation or death, ultimately handing off to ragdoll.
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FIncapacitationDeathReactionRule
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Incapacitation and Death Reaction")
    ECollapseOutcome Outcome = ECollapseOutcome::Both;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Incapacitation and Death Reaction")
    FReactionCriteria Criteria;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Incapacitation and Death Reaction", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> Animations;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FRecoveryAnimationConfig
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> FaceUpGetUpAnimations;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> FaceDownGetUpAnimations;
    // Optional downed loops played through DefaultSlot before the get-up montage.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery")
    TObjectPtr<UAnimSequence> FaceUpDownedAnimation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery")
    TObjectPtr<UAnimSequence> FaceDownDownedAnimation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(ClampMin="0.0"))
    float PoseSnapshotBlendTime = 0.35f;
    // If a matching downed loop exists, revival waits there until RequestGetUp succeeds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery")
    bool bReviveToDowned = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery")
    FVector LocalBodyFacingAxis = FVector(0,1,0);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(ClampMin="10.0"))
    float FloorSearchDistance = 250.0f;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FCharacterRagdollConfig
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll")
    FName PelvisBone = TEXT("pelvis");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="1.0", ClampMax="30.0"))
    float NetworkPoseRate = 10.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="0.0"))
    float SettleLinearSpeed = 8.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="0.0"))
    float SettleAngularSpeed = 0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="0.1"))
    float SettleDuration = 0.75f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="0.0"))
    float ImpactVelocity = 100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="1.0"))
    float MaximumLinearSpeed = 1500.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ragdoll", meta=(ClampMin="1.0"))
    float MaximumAngularSpeed = 25.0f;
};
