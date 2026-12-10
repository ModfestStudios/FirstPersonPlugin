#pragma once
#include "CoreMinimal.h"
#include "Animations/CharacterReactionTypes.h"
#include "ReactionTestObserver.generated.h"

UCLASS(Transient, NotBlueprintable)
class UReactionTestObserver : public UObject
{
    GENERATED_BODY()
public:
    int32 Count = 0;
    UPROPERTY()
    FSelectedCharacterReaction Last;
    UFUNCTION()
    void Record(FSelectedCharacterReaction Reaction)
    {
        ++Count;
        Last = Reaction;
    }
};
