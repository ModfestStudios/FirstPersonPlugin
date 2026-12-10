#pragma once
#include "CoreMinimal.h"
#include "Animations/CharacterReactionConfig.h"
#include "CharacterReactionTypes.generated.h"

UENUM(BlueprintType)
enum class ECharacterReactionKind : uint8 { Hit, Incapacitation, Death };

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FSelectedCharacterReaction
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    int32 Sequence = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    int32 LifeStateRevision = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    ECharacterReactionKind Kind = ECharacterReactionKind::Hit;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    TObjectPtr<UAnimMontage> Montage = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    double ServerStartTime = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float PlayRate = 1.0f;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    bool bUseRagdoll = true;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    bool bTransferMomentumOnRagdoll = true;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float BlendStrength = 1.0f;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    EHitReactionInterruption Interruption = EHitReactionInterruption::PreserveActions;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    FCharacterDamageContext DamageContext;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCharacterReactionSelected, FSelectedCharacterReaction, Reaction);

UENUM(BlueprintType)
enum class ECharacterBodyPhase : uint8 { Active, Collapsing, Ragdoll, Settled, Downed, Recovering };

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FCharacterPhysicsBodyPose
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Ragdoll")
    FName Bone;
    UPROPERTY(BlueprintReadOnly, Category="Ragdoll")
    FVector_NetQuantize100 Position;
    UPROPERTY(BlueprintReadOnly, Category="Ragdoll")
    FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(BlueprintReadOnly, Category="Ragdoll")
    FVector_NetQuantize10 LinearVelocity;
    UPROPERTY(BlueprintReadOnly, Category="Ragdoll")
    FVector_NetQuantize10 AngularVelocity;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FReplicatedCharacterBodyState
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    int32 Generation = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    int32 LifeStateRevision = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    ECharacterBodyPhase Phase = ECharacterBodyPhase::Active;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    FSelectedCharacterReaction Selection;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    double PhaseStartTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float RagdollDelay = 0;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    FVector InitialVelocity = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    FTransform CapsuleTransform;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    TArray<FCharacterPhysicsBodyPose> Bodies;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    TObjectPtr<UAnimMontage> RecoveryMontage = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    TObjectPtr<UAnimSequence> DownedSequence = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float RecoveryPlayRate = 1;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float RecoveryDuration = 0.35f;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float SnapshotBlendTime = 0.35f;
    UPROPERTY(BlueprintReadOnly, Category="Reaction")
    float RestoredHealth = 25;
};
