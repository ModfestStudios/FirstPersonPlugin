#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "RagdollWindow.generated.h"

// Author on the collapse montage timeline. Native code reads the window, rather than relying on notify delivery.
UCLASS(meta=(DisplayName="Ragdoll Window (RagdollStart to RagdollEnd)"))
class FIRSTPERSONMODULE_API UAnimNotifyState_RagdollWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    virtual FString GetNotifyName_Implementation() const override { return TEXT("RagdollStart -> RagdollEnd"); }
};
UCLASS(meta=(DisplayName="RagdollStart"))
class FIRSTPERSONMODULE_API UAnimNotify_RagdollStart : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual FString GetNotifyName_Implementation() const override { return TEXT("RagdollStart"); }
};
UCLASS(meta=(DisplayName="RagdollEnd"))
class FIRSTPERSONMODULE_API UAnimNotify_RagdollEnd : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual FString GetNotifyName_Implementation() const override { return TEXT("RagdollEnd"); }
};
