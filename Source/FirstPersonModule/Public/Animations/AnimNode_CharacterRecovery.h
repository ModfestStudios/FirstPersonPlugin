#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/PoseSnapshot.h"
#include "AnimNode_CharacterRecovery.generated.h"

// Wrap the final locomotion/action/slot pose. Reads immutable game-thread copies for worker evaluation.
USTRUCT(BlueprintInternalUseOnly)
struct FIRSTPERSONMODULE_API FAnimNode_CharacterRecovery : public FAnimNode_Base
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=Links)
    FPoseLink SourcePose;
    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& Context) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* Instance) override;
    virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
    virtual void Evaluate_AnyThread(FPoseContext& Output) override;
private:
    FPoseSnapshot Snapshot;
    float Alpha = 0;
    bool bInactive = false;
    TArray<FName> TargetBoneNames;
};
