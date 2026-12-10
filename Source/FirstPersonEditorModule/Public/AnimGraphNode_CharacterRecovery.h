#pragma once
#include "CoreMinimal.h"
#include "AnimGraphNode_Base.h"
#include "Animations/AnimNode_CharacterRecovery.h"
#include "AnimGraphNode_CharacterRecovery.generated.h"

UCLASS()
class FIRSTPERSONEDITORMODULE_API UAnimGraphNode_CharacterRecovery : public UAnimGraphNode_Base
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category=Settings)
    FAnimNode_CharacterRecovery Node;
    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override { return FText::FromString(TEXT("Character Ragdoll Recovery")); }
    virtual FText GetTooltipText() const override { return FText::FromString(TEXT("Suspends the source graph during ragdoll and blends the saved pose into recovery.")); }
    virtual FString GetNodeCategory() const override { return TEXT("Character Reactions"); }
};
