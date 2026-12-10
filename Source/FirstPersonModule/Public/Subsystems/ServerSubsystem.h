// Copyright Modfest Studios
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "OnlineSessionSettings.h"
#include "Online/ServerTypes.h"
#include "ServerSubsystem.generated.h"

class UServerBrowserSearchResult;
struct FWorldContext;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnServerBrowserUpdate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnServerOperationCompleted, const FServerOperationResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnServerStateChanged, EServerState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnServerSearchStateChanged, EServerSearchState, State);

// Kept for existing Blueprint pins. New callers can use GetServerSessionInfo().
USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FSessionInfo
{
	GENERATED_BODY()
public:
	//*******************
	//******SESSION******
	//*******************
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		FString ServerName;
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		FString SessionType;
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		int32 OpenConnections = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		int32 MaxConnections = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		bool bIsAdvertising = false;
	UPROPERTY(BlueprintReadOnly, Category = "Session Info")
		FString ServerStatus;
};

UCLASS()
class FIRSTPERSONMODULE_API UServerSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	friend class FServerDiscoveryAutomationTest;
	friend class FServerLifecycleAutomationTest;

private:
	//*************************
	//******LEGACY INPUTS******
	//*************************
	/** Default name used only by the deprecated HostLANSession wrapper. Prefer FServerHostSettings. */
	UPROPERTY(BlueprintGetter = GetServerName, BlueprintSetter = SetServerName, Category = "Server Subsystem|Legacy Settings", meta = (AllowPrivateAccess = "true"))
		FString ServerName = TEXT("A Really Cool Server");
	/** Reserved legacy password input. A nonempty value rejects hosting until authentication is implemented. */
	UPROPERTY(BlueprintGetter = GetPassword, BlueprintSetter = SetPassword, Category = "Server Subsystem|Legacy Settings", meta = (AllowPrivateAccess = "true"))
		FString Password;
	/** Endpoint used by the deprecated join wrapper when no browser result is selected. */
	UPROPERTY(BlueprintGetter = GetDirectConnectURL, BlueprintSetter = SetDirectConnectURL, Category = "Server Subsystem|Legacy Settings", meta = (AllowPrivateAccess = "true"))
		FString DirectConnectURL;

	//*************************
	//******BROWSER STATE******
	//*************************
	/** True while the provider still owns a search, including cancellation in progress. */
	UPROPERTY(BlueprintGetter = IsSearchingForServers, Category = "Server Subsystem|Browsing", meta = (AllowPrivateAccess = "true"))
		bool bSearchingForServers = false;
	/** Current search lifecycle; independent of the hosting/connection lifecycle. */
	UPROPERTY(BlueprintGetter = GetSearchState, Category = "Server Subsystem|Browsing", meta = (AllowPrivateAccess = "true"))
		EServerSearchState SearchState = EServerSearchState::Idle;
	/** Outcome of the most recently completed search, including cancellation and timeout. */
	UPROPERTY(BlueprintGetter = GetLastSearchResult, Category = "Server Subsystem|Browsing", meta = (AllowPrivateAccess = "true"))
		FServerOperationResult LastSearchResult;
	/** Private cache storage. Blueprints must call GetSearchResults rather than read this property. */
	UPROPERTY()
		TArray<UServerBrowserSearchResult*> SearchResults;
	/** Selected cache entry; cleared when that entry expires or browser modes change. */
	UPROPERTY()
		TObjectPtr<UServerBrowserSearchResult> ServerToJoin;

	//****************************
	//******SEARCH OWNERSHIP******
	//****************************
	IOnlineSessionPtr SearchInterface; // Provider that owns the current search/cancellation callbacks.
	TSharedPtr<FOnlineSessionSearch> SessionSearch; // Kept alive until the provider releases the search.
	UPROPERTY()
		FServerSearchSettings ActiveSearchSettings; // Immutable settings for the in-flight request.
	UPROPERTY()
		FServerSearchSettings RequestedSearchSettings; // Settings to use for the next manual/coalesced refresh.
	UPROPERTY()
		FGuid ActiveSearchId; // Rejects callbacks belonging to an older search.
	UPROPERTY()
		FName SearchProvider = NAME_None; // Part of each cached result's identity.
	UPROPERTY()
		EServerError PendingSearchError = EServerError::None; // Final reason to report after cancellation completes.
	UPROPERTY()
		double SearchStartedAt = 0.0; // Monotonic watchdog start time.
	UPROPERTY()
		bool bRefreshPending = false; // Coalesces multiple refresh calls into one follow-up search.
	UPROPERTY()
		bool bPublishingSearchResult = false; // Prevents recursive provider searches inside UI callbacks.

	//*******************
	//******HOSTING******
	//*******************
	/** Editable draft retained for this game instance. Does not change an active session or start hosting. */
	UPROPERTY(BlueprintGetter = GetRequestedHostSettings, BlueprintSetter = SetRequestedHostSettings, Category = "Server Subsystem|Sessions", meta = (AllowPrivateAccess = "true"))
		FServerHostSettings RequestedHostSettings;

	//******************
	//******SOCIAL******
	//******************
	IOnlineSessionPtr SocialInterface;
	IOnlineExternalUIPtr SocialUI;
	FDelegateHandle OverlayHandle;
	FDelegateHandle InviteAcceptedHandle;
	FDelegateHandle FindFriendHandle;
	TArray<FUniqueNetIdRef> FriendsToSearch;
	UPROPERTY()
		int32 NextFriendIndex = 0;
	UPROPERTY()
		bool bFriendQueryPending = false;
	UPROPERTY()
		bool bReadingFriends = false;
	UPROPERTY()
		bool bSteamOverlayOpen = false;
	/** Accepted Steam invite retained until the current search/transition releases ownership. */
	UPROPERTY()
		TObjectPtr<UServerBrowserSearchResult> PendingInvite;

	//*****************************
	//******SESSION OWNERSHIP******
	//*****************************
	/** Current hosting, connection, leaving or recovery state. TravelPending is not success. */
	UPROPERTY(BlueprintGetter = GetServerState, Category = "Server Subsystem|Sessions", meta = (AllowPrivateAccess = "true"))
		EServerState ServerState = EServerState::Idle;
	IOnlineSessionPtr SessionInterface; // Provider selected for the active host/join lifecycle.
	UPROPERTY()
		FServerHostSettings ActiveHostSettings; // Hosting settings retained across map travel.
	UPROPERTY()
		FGuid SessionRequestId; // Identity of the operation that owns session callbacks.
	UPROPERTY()
		FGuid PendingLeaveRequestId; // Separate leave identity while an uncancellable create/join finishes.
	UPROPERTY()
		FString PendingMapURL; // Sanitized host map to load after successful session creation.
	UPROPERTY()
		EServerConnectionType ActiveConnectionType = EServerConnectionType::Direct;
	UPROPERTY()
		EServerOperation ActiveOperation = EServerOperation::Host;
	UPROPERTY()
		FName ActiveProvider = NAME_None; // None for direct connections.
	UPROPERTY()
		double OperationStartedAt = 0.0; // Monotonic session-operation watchdog start time.
	UPROPERTY()
		bool bSessionAbandoned = false; // Late create/join completion must clean up instead of travel.
	UPROPERTY()
		bool bOwnsSession = false; // Resolving a shared interface alone never grants cleanup ownership.
	UPROPERTY()
		bool bReturningToMenu = false; // Waiting for a fresh standalone world after cleanup.
	UPROPERTY()
		bool bOperationReported = false; // Ensures one completion notification per accepted operation.
	UPROPERTY()
		bool bServerStateDirty = false; // Defers state broadcasts until the ticker finishes its mutations.
	UPROPERTY()
		TWeakObjectPtr<UWorld> TravelSourceWorld; // Distinguishes completed map travel from the source world.

	//***************************
	//******QUEUED REQUESTS******
	//***************************
	/** Keeps the selected result alive while leaving the previous connection. */
	UPROPERTY()
		FServerJoinRequest QueuedJoinRequest;
	UPROPERTY()
		FServerHostSettings QueuedHostSettings; // Host request to execute after leaving completes.
	UPROPERTY()
		bool bHostQueued = false;
	UPROPERTY()
		bool bJoinQueued = false;

	//*********************************
	//******CALLBACK REGISTRATION******
	//*********************************
	FDelegateHandle FindDelegateHandle;
	FDelegateHandle CancelFindDelegateHandle;
	FDelegateHandle CreateDelegateHandle;
	FDelegateHandle JoinDelegateHandle;
	FDelegateHandle DestroyDelegateHandle;
	FDelegateHandle WorldTearDownHandle;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	FTSTicker::FDelegateHandle DiscoveryTickerHandle; // Survives map travel; drives discovery and session recovery.
	UPROPERTY()
		bool bDeinitializing = false; // Rejects requests and late callbacks during subsystem shutdown.

public:
	//******************************
	//******ADVERTISEMENT KEYS******
	//******************************
	// Native protocol constants, not mutable gameplay settings or Blueprint state.
	static const FName SERVER_NAME;
	static const FName GAME_VERSION;
	static const FName GAME_MODE;

	//******************
	//******EVENTS******
	//******************
	/** Re-read GetSearchResults when entries are added, updated, expired, or cleared. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerBrowserUpdate OnSearchResultsUpdated;
	/** Search entered Searching, Cancelling, or Idle. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerSearchStateChanged OnSearchStateChanged;
	/** A provider search completed, including successful empty results, cancellation, or failure. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerOperationCompleted OnSessionSearchCompleted;
	/** Validation, connection, search, or cleanup failure suitable for a UI error message. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerOperationCompleted OnServerOperationFailed;
	/** Hosting/connection state changed; broadcast at the end of the subsystem tick. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerStateChanged OnServerStateChanged;
	/** An accepted host/join/leave/stop operation finished, failed, or was cancelled. */
	UPROPERTY(BlueprintAssignable, Category = "Server Subsystem|Events")
		FOnServerOperationCompleted OnServerOperationCompleted;




	//==========================
	//======INITIALIZATION======
	//==========================
	public:
	/** Engine lifecycle override: registers the discovery ticker and world/network failure callbacks. Not a gameplay Blueprint action. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	/** Engine lifecycle override: stops discovery, unbinds callbacks, releases transport ownership, and cleans up owned sessions. */
	virtual void Deinitialize() override;

	//===========================
	//======LEGACY SETTINGS======
	//===========================
	/** Read the legacy ServerName input; this does not describe an active session. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Legacy Settings")
		FString GetServerName() const;
	/** Set the legacy ServerName input. Does not update an active session. */
	UFUNCTION(BlueprintSetter, Category = "Server Subsystem|Legacy Settings")
		void SetServerName(const FString& Value);
	/** Read the legacy Password input; this does not describe an active session. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Legacy Settings")
		FString GetPassword() const;
	/** Set the legacy Password input. Does not update an active session. */
	UFUNCTION(BlueprintSetter, Category = "Server Subsystem|Legacy Settings")
		void SetPassword(const FString& Value);
	/** Read the legacy DirectConnectURL input; this does not describe an active session. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Legacy Settings")
		FString GetDirectConnectURL() const;
	/** Set the legacy DirectConnectURL input. Does not update an active session. */
	UFUNCTION(BlueprintSetter, Category = "Server Subsystem|Legacy Settings")
		void SetDirectConnectURL(const FString& Value);


	//====================
	//======SESSIONS======
	//====================

	/** Legacy snapshot for existing Blueprint pins. Prefer GetServerSessionInfo for the typed connection mode. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Sessions")
		FSessionInfo GetCurrentSessionInfo();
	/** Read advertised session details and the current connection mode. Use GetServerState to determine connection status. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Sessions")
		FServerSessionInfo GetServerSessionInfo() const;
	/** Read available discovery providers and online login readiness. Availability does not guarantee a successful connection. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Sessions")
		FServerCapabilities GetServerCapabilities() const;
	/** Current session lifecycle state. Hosting/Connected indicate established connections. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Sessions")
		EServerState GetServerState() const;
	// Legacy interface-availability query; not an active-session test.
	/** Legacy provider-interface check only. This does not mean the player is connected; use GetServerState. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Sessions")
		bool IsSessionValid();

	//===================
	//======HOSTING======
	//===================

	/** Return a copy of the pre-hosting draft. Pass it to StartServer when ready to host. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Sessions")
		FServerHostSettings GetRequestedHostSettings() const;
	/** Store the pre-hosting draft only. Validation occurs in StartServer; active and queued sessions are unchanged. */
	UFUNCTION(BlueprintSetter, Category = "Server Subsystem|Sessions")
		void SetRequestedHostSettings(const FServerHostSettings& Settings);
	/** Host Settings.Map, or the selected ModuleSubsystem module when empty, using LAN, Direct, or Online. If connected, leave first and queue the captured request. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions")
		void StartServer(const FServerHostSettings& Settings);
	/** Legacy LAN host wrapper using the stored ServerName. Prefer StartServer with explicit host settings. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions|LAN", meta = (DeprecatedFunction, DeprecationMessage = "Use StartServer with LAN connection type."))
		void HostLANSession();
private:
	/** Translate the requested visibility into provider flags. */
	void ApplyHostVisibility(const FServerHostSettings& Settings, FOnlineSessionSettings& OnlineSettings) const;
	/** Provider callback: reject stale requests, clean up abandoned creates, or begin loading the listen map. */
	UFUNCTION()
		void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful, FGuid RequestId);

	//==============================
	//======LEAVING & RECOVERY======
	//==============================
public:
	/** Leave a client or hosted session and return to the configured standalone menu. Cancels any queued host/join request. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions")
		void LeaveSession();
	/** Stop a hosted server and return to the standalone menu. Clients should use LeaveSession. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions")
		void StopServer();
private:
	/** Start leave/stop cleanup, or wait for an uncancellable create/join callback before destroying its result. */
	UFUNCTION()
		void BeginLeave(EServerOperation Operation);
	/** Destroy only the session this subsystem owns. Retain ownership until the provider confirms completion. */
	UFUNCTION()
		void DestroyActiveSession();
	/** Provider callback: release a successfully destroyed session or expose RecoveryFailed so cleanup can be retried. */
	UFUNCTION()
		void OnDestroySessionComplete(FName SessionName, bool bWasSuccessful, FGuid RequestId);
	/** Release session/transport references and request absolute standalone travel. Idle waits for the new menu world. */
	UFUNCTION()
		void ReturnToMenu();
	/** Publish one completion outcome for the active operation; failures also notify OnServerOperationFailed. */
	UFUNCTION()
		void FinishSessionOperation(EServerError Error);
	/** Record a connection/travel failure and begin cleanup. An outstanding provider create/join must finish before destruction. */
	UFUNCTION()
		void FailSessionOperation(EServerError Error);
	/** Handle game/pending connection failures belonging to this Game Instance; ignore other worlds and beacon drivers. */
	void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Message);
	/** Handle this Game Instance's map-travel failure, including a failed return to the menu. */
	void OnTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Message);

	//=====================
	//======SEARCHING======
	//=====================

public:
	/** True while a provider owns a search or cancellation request. Includes cancellation still owned by the provider. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Browsing")
		bool IsSearchingForServers();
	/** Current search state, including cancellation still owned by the provider. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Browsing")
		EServerSearchState GetSearchState() const;
	/** Copy of the most recently completed search outcome. */
	UFUNCTION(BlueprintGetter, Category = "Server Subsystem|Browsing")
		FServerOperationResult GetLastSearchResult() const;
	/** Copy of the current or most recently started search settings. Check GetSearchState to determine whether a search is in flight. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		FServerSearchSettings GetActiveSearchSettings() const;
	/** Copy of the latest accepted search settings used by the next manual or coalesced refresh. May differ from the in-flight settings. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		FServerSearchSettings GetRequestedSearchSettings() const;
	/** Store a search draft without starting discovery. SearchType determines the provider. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void SetRequestedSearchSettings(const FServerSearchSettings& Settings);

	/** Count cached browser entries, including stale entries that have not expired. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		int32 GetNumOfServersFound();

	// C++ receives a read-only array reference; Blueprints receive an array copy.
	/** Read cached browser entries. C++ gets a const array reference; Blueprints receive an array copy. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		const TArray<UServerBrowserSearchResult*>& GetSearchResults() const;

	/** Search LAN or Online with explicit settings. Calls during an existing search coalesce into one follow-up refresh; Direct has no browser. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void FindSessions(const FServerSearchSettings& Settings);
	/** Repeat the last requested search settings. Multiple calls during a search coalesce into one follow-up request. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void RefreshSessions();
	/** Cancel the current search and discard any coalesced refresh request. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void CancelSessionSearch();

	//===================
	//======JOINING======
	//===================
public:
	/** Join a cached LAN/Online result or a Direct address. The result's provider must match its requested mode. Travel success is asynchronous. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions")
		void JoinSession(const FServerJoinRequest& Request);
	/** Legacy wrapper: join the selected browser entry, or use DirectConnectURL when no entry is selected. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions|LAN", meta = (DeprecatedFunction, DeprecationMessage = "Use JoinSession."))
		void JoinLANSession();
	/** Legacy direct-IP convenience wrapper. Prefer JoinSession with Direct connection type and an Address. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Sessions", meta = (DeprecatedFunction, DeprecationMessage = "Use JoinSession with Direct connection type and an Address."))
		void JoinDirectConnect(FString ServerURL);
	/** True when the selected entry still belongs to this browser cache and contains valid provider session data. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		bool HasSelectedServerToJoin();
	/** Read the selected browser entry, or null when nothing is selected. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Browsing")
		UServerBrowserSearchResult* GetSelectedServer();
	/** Select an entry from this subsystem's current browser cache. Foreign or invalid entries are ignored. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void SetServerSelection(UServerBrowserSearchResult* SearchResult);
	/** Clear the selected entry without changing search results or cancelling discovery. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void ClearServerSelection();
	/** Clear cached entries and selection, then notify the UI. Does not cancel a provider search already in progress. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Browsing")
		void ClearServerBrowserResults();

private:
	/** Provider callback: translate join failures or resolve the connection address and begin client travel. */
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result, FGuid RequestId);


	//==================
	//======SOCIAL======
	//==================
public:
	/** Open Steam's invite dialog for the current Online lobby. Returns whether the overlay opened. */
	UFUNCTION(BlueprintCallable, Category = "Server Subsystem|Steam")
		bool ShowSteamInviteUI();
private:
	/** Bind Steam invite acceptance independently of any active session. */
	UFUNCTION()
		void BindSteamInvites();
	UFUNCTION()
		void OnSteamOverlayChanged(bool bOpen);
	void OnSteamInviteAccepted(bool bWasSuccessful, int32 LocalUserNum, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& Result);
	void OnFriendsRead(int32 LocalUserNum, bool bWasSuccessful, const FString& ListName, const FString& Error, FGuid RequestId);
	void OnFriendSessionFound(int32 LocalUserNum, bool bWasSuccessful, const TArray<FOnlineSessionSearchResult>& Results, FGuid RequestId);
	/** Advance one friend lookup at a time; Steam supports only one provider search. */
	UFUNCTION()
		void TickFriendsSearch();

	//===============================
	//======DISCOVERY CALLBACKS======
	//===============================


	/** Provider callback: ignore stale search IDs and finish the search using its success or pending cancellation reason. */
	UFUNCTION()
		void OnFindSessionsComplete(bool bWasSuccessful, FGuid RequestId);
	/** Provider callback: release search ownership only when cancellation succeeds; otherwise await the original search callback. */
	UFUNCTION()
		void OnCancelFindSessionsComplete(bool bWasSuccessful, FGuid RequestId);
	/** Request provider cancellation and retain ownership until completion, preserving the requested cancellation/timeout reason. */
	UFUNCTION()
		void CancelActiveSearch(EServerError Reason);
	/** Merge successful provider results, release search ownership, and publish browser/search events. */
	UFUNCTION()
		void CompleteSearch(FGuid RequestId, EServerError Error);
	/** Unbind search delegates and discard the active provider request. Does not clear cached browser entries. */
	UFUNCTION()
		void ReleaseSearch();
	/** Merge returned sessions by provider, connection mode, and session ID, preserving existing entry objects and selection. */
	UFUNCTION()
		void MergeSearchResults(double Now);
	/** Mark unseen entries stale and expire old entries using monotonic time. Returns whether the visible cache changed. */
	UFUNCTION()
		bool AgeSearchResults(double Now);
	/** Core ticker callback: advance travel/recovery, enforce timeouts, age results, run coalesced refreshes, and flush state events. */
	UFUNCTION()
		bool TickDiscovery(float DeltaSeconds);
	/** Stop discovery when this Game Instance's world begins teardown. Session state survives intentional map travel. */
	UFUNCTION()
		void OnWorldTearDown(UWorld* World);

	//=====================
	//======UTILITIES======
	//=====================
public:
	/** True for an authority world, including standalone play. Use GetServerState to check whether an online/LAN server is actually hosted. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Utilities")
		bool IsServer();
	/** Get this world's FirstPersonGame authority GameMode, or null on a client or when another GameMode type is used. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Utilities")
		class AFirstPersonGame* GetGameMode();
	/** Get this world's FirstPersonGameState, or null if unavailable or a different type is used. */
	UFUNCTION(BlueprintPure, Category = "Server Subsystem|Utilities")
		class AFirstPersonGameState* GetGameState();
private:
	/** Resolve the world-aware Null session provider explicitly, regardless of the game's default online service. */
	IOnlineSessionPtr ResolveLANInterface() const;
	/** Check that this subsystem is idle in a valid standalone world where discovery may run. */
	UFUNCTION()
		bool CanSearchSessions() const;
	/** Derive the native transport from the single search routing input. */
	UFUNCTION()
		EServerConnectionType GetSearchConnectionType(EServerSearchType SearchType) const;
	/** Resolve the requested session provider. Direct uses no provider; unsupported Online providers return null. */
	IOnlineSessionPtr ResolveSessionInterface(EServerConnectionType Type, FName Provider = NAME_None) const;
	/** Check that local user 0 is signed in to the supported Online provider and has a platform identity. */
	UFUNCTION()
		bool IsOnlineUserReady(FName Provider) const;
	/** Temporarily select IP or SteamSockets for upcoming travel. Refuse competing ownership and incompatible socket/driver overrides. */
	UFUNCTION()
		bool AcquireTransport(EServerConnectionType Type);
	/** Restore the previous GameNetDriver definition only if this subsystem owns the temporary selection. */
	UFUNCTION()
		void ReleaseTransport();
	/** Install the new request identity, mode, and watchdog, and reset completion/recovery flags before starting provider work. */
	UFUNCTION()
		void BeginSessionOperation(FGuid RequestId, EServerOperation Operation, EServerConnectionType Type);
	/** Load a fresh listen map for hosting, or request client travel to the resolved server endpoint. */
	UFUNCTION()
		void BeginSessionTravel(const FString& URL);
	/** Unbind create/join/destroy callbacks from the active provider without altering the provider session itself. */
	UFUNCTION()
		void ClearSessionDelegates();
	/** Update internal session state and defer its Blueprint event until the ticker finishes mutations. */
	UFUNCTION()
		void SetServerState(EServerState State);
	/** Update internal search flags and broadcast the new search state. */
	UFUNCTION()
		void SetSearchState(EServerSearchState State);
	/** Build the Blueprint-facing request outcome and localized message from an operation/error pair. */
	UFUNCTION()
		FServerOperationResult MakeOperationResult(FGuid RequestId, EServerOperation Operation, EServerError Error) const;
	/** Log and broadcast a rejected request or cleanup error without starting a new operation. */
	UFUNCTION()
		void ReportFailure(FGuid RequestId, EServerOperation Operation, EServerError Error);
};
