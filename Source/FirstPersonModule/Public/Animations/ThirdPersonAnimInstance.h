// Copyright (c) Modfest Studios
#pragma once

#include "CoreMinimal.h"
#include "Animations/FirstPersonAnimInstance.h"
#include "Animations/CharacterReactionConfig.h"
#include "Animations/CharacterReactionTypes.h"
#include "Animation/PoseSnapshot.h"
#include "ThirdPersonAnimInstance.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API UThirdPersonAnimInstance : public UFirstPersonAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Body Regions", meta=(TitleProperty="Region"))
    TArray<FReactionBodyRegion> BodyRegionMappings;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Hit Reactions")
    TArray<FHitReactionRule> HitReactionRules;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Hit Reactions", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> GenericHitReactions;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Hit Reactions", meta=(ClampMin="0.0"))
    float MinimumHitReactionInterval = 0.15f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Incapacitation and Death Reactions")
    TArray<FIncapacitationDeathReactionRule> IncapacitationAndDeathReactionRules;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Incapacitation and Death Reactions", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> GenericIncapacitationReactions;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Incapacitation and Death Reactions", meta=(TitleProperty="Montage"))
    TArray<FReactionAnimation> GenericDeathReactions;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Recovery")
    FRecoveryAnimationConfig Recovery;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reactions|Incapacitation and Death Reactions")
    FCharacterRagdollConfig RagdollSettings;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Reactions|Recovery")
    FPoseSnapshot RecoveryPoseSnapshot;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Reactions|Recovery")
    float RecoverySnapshotAlpha = 0;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Reactions|Recovery")
    bool bReactionGraphInactive = false;
    //=============================
    //=======REACTION RUNTIME======
    //=============================
    // Resolves explicit bone mappings and source-facing direction at hit time.
    void ResolveDamageContext(FCharacterDamageContext& Context, const FTransform& VictimTransform) const;
    bool SelectReaction(const FCharacterDamageContext& Context, ECharacterReactionKind Kind, const USkeleton* Skeleton, FRandomStream& Random, FSelectedCharacterReaction& OutReaction) const;
    static bool IsUsableReactionAnimation(const FReactionAnimation& Animation, const USkeleton* Skeleton, bool bLiveHit);
    static bool MatchesCriteria(const FReactionCriteria& Criteria, const FCharacterDamageContext& Context);
    // Returns false if incompatible with current actions; caller consumes the cosmetic event either way.
    bool PlayHitReaction(const FSelectedCharacterReaction& Reaction, float ElapsedSeconds);
    void StopHitReaction(float BlendOutTime = 0.1f);
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(Transient, BlueprintReadOnly, Category="Reactions|Hit Reactions")
    bool bHitReactionPlaying = false;
    // Informational: applied to the montage weight natively, do not multiply it again in the AnimGraph.
    UPROPERTY(Transient, BlueprintReadOnly, Category="Reactions|Hit Reactions")
    float ActiveHitReactionStrength = 0.0f;
private:
    int32 ActiveHitMontageInstanceID = INDEX_NONE;
};
