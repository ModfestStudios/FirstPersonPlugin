// Copyright Modfest Studios
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Online/ServerTypes.h"
#include "ServerSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Server Settings"))
class FIRSTPERSONMODULE_API UServerSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	//*************************
	//******CONFIGURATION******
	//*************************
	// Editable project configuration, unlike the subsystem's private runtime state.
	// LAN always uses NULL; Phase 4 implements Steam for Online sessions.
	/** Online provider configured for session discovery and joining. Phase 4 supports STEAM. */
	UPROPERTY(Config, EditAnywhere, Category = "Online Sessions")
		FName OnlineProvider = TEXT("STEAM");
	/** Watchdog duration for hosting, joining, leaving, and map travel. */
	UPROPERTY(Config, EditAnywhere, Category = "Sessions", meta = (ClampMin = "5.0"))
		float OperationTimeoutSeconds = 60.0f;
	// Empty uses the project game default map. Choose a standalone menu map.
	/** Configured standalone return map. An empty path uses the project game default map. */
	UPROPERTY(Config, EditAnywhere, Category = "Sessions", meta = (AllowedClasses = "/Script/Engine.World"))
		FSoftObjectPath ReturnMap;
	/** Initial requested search settings. SearchType selects LAN, Public, or Friends. */
	UPROPERTY(Config, EditAnywhere, Category = "Server Browser")
		FServerSearchSettings DefaultSearchSettings;
	/** Age at which an unseen browser result is marked stale. */
	UPROPERTY(Config, EditAnywhere, Category = "Server Browser", meta = (ClampMin = "0.1"))
		float StaleAfterSeconds = 12.0f;
	/** Age at which an unseen result is removed; runtime uses at least StaleAfterSeconds. */
	UPROPERTY(Config, EditAnywhere, Category = "Server Browser", meta = (ClampMin = "1.0"))
		float ExpireAfterSeconds = 30.0f;

	//=========================
	//======CONFIGURATION======
	//=========================
	/** Online provider configured for session discovery and joining. Phase 4 supports STEAM. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		FName GetOnlineProvider() const;
	/** Watchdog duration for hosting, joining, leaving, and map travel. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		float GetOperationTimeoutSeconds() const;
	/** Configured standalone return map. An empty path uses the project game default map. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		FSoftObjectPath GetReturnMap() const;
	/** Initial requested search settings. SearchType selects LAN, Public, or Friends. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		FServerSearchSettings GetDefaultSearchSettings() const;
	/** Age at which an unseen browser result is marked stale. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		float GetStaleAfterSeconds() const;
	/** Age at which an unseen result is removed; runtime uses at least StaleAfterSeconds. */
	UFUNCTION(BlueprintPure, Category = "Server Settings")
		float GetExpireAfterSeconds() const;
};
