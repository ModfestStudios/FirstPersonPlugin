#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CharacterList.generated.h"

class UCharacterAsset;

UENUM(BlueprintType)
enum class ECharacterSortType : uint8
{
	AsDefined UMETA(DisplayName = "As Defined"),
	AlphabeticallyFirstName UMETA(DisplayName = "Alphabetically First Name"),
	AlphabeticallyLastName UMETA(DisplayName = "Alphabetically Last Name")
};

/** An authored list of character assets used to initialize playable characters. */
UCLASS(BlueprintType)
class FIRSTPERSONMODULE_API UCharacterList : public UDataAsset
{
	GENERATED_BODY()
public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Characters")
		ECharacterSortType SortType = ECharacterSortType::AsDefined;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Characters")
		TArray<UCharacterAsset*> Characters;
};
