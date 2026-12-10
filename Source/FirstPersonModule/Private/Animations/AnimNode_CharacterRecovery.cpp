#include "Animations/AnimNode_CharacterRecovery.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

void FAnimNode_CharacterRecovery::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    SourcePose.Initialize(Context);
}
void FAnimNode_CharacterRecovery::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    SourcePose.CacheBones(Context);
}
void FAnimNode_CharacterRecovery::PreUpdate(const UAnimInstance* Instance)
{
    const UThirdPersonAnimInstance* Anim = Cast<UThirdPersonAnimInstance>(Instance);
    const USkeletalMesh* Mesh = Instance->GetSkelMeshComponent() ? Instance->GetSkelMeshComponent()->GetSkeletalMeshAsset() : nullptr;

    Alpha = Anim ? FMath::Clamp(Anim->RecoverySnapshotAlpha, 0.0f, 1.0f) : 0;
    bInactive = Anim && Anim->bReactionGraphInactive;
    Snapshot = Anim && Alpha > 0 ? Anim->RecoveryPoseSnapshot : FPoseSnapshot();
    TargetBoneNames.Reset();
    if (Mesh && Alpha > 0)
    {
        for (int32 Index = 0; Index < Mesh->GetRefSkeleton().GetNum(); ++Index)
            TargetBoneNames.Add(Mesh->GetRefSkeleton().GetBoneName(Index));
    }
}
void FAnimNode_CharacterRecovery::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    if (!bInactive)
        SourcePose.Update(Context);
}
void FAnimNode_CharacterRecovery::Evaluate_AnyThread(FPoseContext& Output)
{
    if (bInactive)
        Output.ResetToRefPose();
    else
        SourcePose.Evaluate(Output);
    if (!Snapshot.bIsValid || Alpha <= 0)
        return;
    for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
    {
        const int32 MeshIndex = Output.Pose.GetBoneContainer().MakeMeshPoseIndex(Bone).GetInt();
        const int32 SnapshotIndex = TargetBoneNames.IsValidIndex(MeshIndex) ? Snapshot.BoneNames.IndexOfByKey(TargetBoneNames[MeshIndex]) : INDEX_NONE;
        if (Snapshot.LocalTransforms.IsValidIndex(SnapshotIndex))
        {
            FTransform Blended;
            Blended.Blend(Output.Pose[Bone], Snapshot.LocalTransforms[SnapshotIndex], Alpha);
            Blended.NormalizeRotation();
            Output.Pose[Bone] = Blended;
        }
    }
}
