#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BuildInfoLibrary.generated.h"

/** Identity of a successful target build, retained for the lifetime of this process. */
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FFirstPersonBuildInfo
{
	GENERATED_BODY()

	//*****************
	//******BUILD******
	//*****************
	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	bool bIsValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	FString BuildId;

	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	FString BuildUtc;

	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	FString Target;

	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	FString Configuration;

	UPROPERTY(BlueprintReadOnly, Category = "First Person|Build")
	FString Platform;
};

UCLASS()
class FIRSTPERSONMODULE_API UBuildInfoLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	//=================
	//======BUILD======
	//=================
	/** Returns an invalid structure if the stamp is missing or malformed. */
	UFUNCTION(BlueprintPure, Category = "First Person|Build")
	static FFirstPersonBuildInfo GetBuildInfo();

	/** Full identity for exact comparison. Empty when no valid stamp exists. */
	UFUNCTION(BlueprintPure, Category = "First Person|Build", meta = (DisplayName = "Get Build ID"))
	static FString GetBuildId();

	/** Full identity for multiplayer testing, or an explicit unstamped label. */
	UFUNCTION(BlueprintPure, Category = "First Person|Build")
	static FText GetBuildDisplayText();

	//===================
	//======PROJECT======
	//===================
	/** Reads Project Settings > Description > Project Version. Empty if unavailable. */
	UFUNCTION(BlueprintPure, Category = "First Person|Build")
	static FString GetProjectVersion();
};
