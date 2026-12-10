// Copyrighted Modfest Studios 2024

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Damage/DamageCondition.h"
#include "Characters/CharacterInfo.h"
#include "Animations/CharacterReactionTypes.h"
#include "Animation/PoseSnapshot.h"
#include "FirstPersonCharacter.generated.h"

/*collection of info used to replicate a death*/
USTRUCT(BlueprintType)
struct FDeathInfo
{
	GENERATED_USTRUCT_BODY()
public:

	UPROPERTY()
		UDamageType* DamageType = nullptr;
	UPROPERTY()
		AActor* DamageCauser = nullptr;
	UPROPERTY()
		AController* DamageInstigator = nullptr;
	/*pass a death animation in if you wish to override the Animation Blueprint*/
	UPROPERTY()
		UAnimMontage* DeathAnimation = nullptr;

	FDeathInfo() {}
	FDeathInfo(UDamageType* DamageType, AActor* DamageCauser, AController* DamageInstigator)
	{
		this->DamageType = DamageType;
		this->DamageCauser = DamageCauser;
		this->DamageInstigator = DamageInstigator;
	}
};

USTRUCT(BlueprintType)
struct FBodyCondition
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "General")
		float DamageTaken = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "General")
		TArray<UDamageCondition*> Conditions;
};


UENUM(BlueprintType)
enum class ELeanState : uint8
{
	None	UMETA(DisplayName = "None"),
	Left	UMETA(DisplayName = "Left"),
	Right	UMETA(DisplayName = "Right")
};


UCLASS()
class FIRSTPERSONMODULE_API AFirstPersonCharacter : public ACharacter
{
	GENERATED_BODY()
public:

	friend class UFirstPersonMovementComponent;

public:
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Body Sockets")
		FName HeadCameraSocket = "HeadCameraSocket";

	UPROPERTY(ReplicatedUsing = OnRep_CharacterInfo, BlueprintReadOnly, Category = "Character")
		TObjectPtr<ACharacterInfo> CharacterInfo;

private:
	TWeakObjectPtr<ACharacterInfo> InitializedInventoryCharacterInfo;




	//***********************
	//*******INVENTORY*******
	//***********************

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
		FName InventoryManagerComponentName = "InventoryManagerComponent";
protected:
	/*inventory manager component*/
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
		class UPlayerInventoryManagerComponent* InventoryManager;

protected:
	/*Created only for the locally possessed player's preview.*/
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Inventory|Preview")
		TObjectPtr<class UInventoryCaptureComponent> InventoryCaptureComponent;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		TObjectPtr<class UTextureRenderTarget2D> InventoryPreviewRenderTarget;
	/*Relative to the preview mesh: in front of it, looking back at torso height.*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		FTransform InventoryPreviewCameraTransform = FTransform(FRotator(-6.0f, 180.0f, 0.0f), FVector(200.0f, 0.0f, 128.0f));
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "deg"))
		float InventoryPreviewCameraFOV = 45.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		FName InventoryPreviewHeadSocket = TEXT("head");
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		FVector InventoryPreviewFaceOffset = FVector(0.0f, 0.0f, 5.0f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview", meta = (ClampMin = "30.0", Units = "cm"))
		float InventoryPreviewCloseDistance = 65.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview", meta = (ClampMin = "0.01", ClampMax = "1.0"))
		float InventoryPreviewZoomStep = 0.1f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview", meta = (ClampMin = "0.1"))
		float InventoryPreviewZoomSpeed = 12.0f;
	float InventoryPreviewYaw = 0.0f;
	float InventoryPreviewZoom = 0.0f;
	float InventoryPreviewTargetZoom = 0.0f;
	bool bInventoryPreviewVisible = false;
	/*Relative to the capture camera; positive X moves the light toward the preview.*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		FTransform InventoryPreviewLightTransform = FTransform(FRotator::ZeroRotator, FVector(15.4f, 0.0f, 0.0f));
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		TSubclassOf<class ACharacterPreviewPawn> InventoryPreviewPawnClass;
	/*Applied to the character mesh's relative transform, behind the character by default.*/
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Preview")
		FTransform InventoryPreviewTransform = FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(-300.0f, 0.0f, 0.0f));
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Inventory|Preview")
		TObjectPtr<ACharacterPreviewPawn> InventoryPreviewPawn;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Inventory|Preview")
		TObjectPtr<USkeletalMeshComponent> InventoryPreviewMesh;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Inventory|Preview")
		TObjectPtr<class URectLightComponent> InventoryPreviewLight;




	//************************
	//***********AI***********
	//************************
private:
	UPROPERTY(VisibleAnywhere, Category = "AI")
		class UBehaviorComponent* BehaviorComponent;
	UPROPERTY(VisibleAnywhere, Category = "AI")
		class USensesComponent* SensesComponent;










	/*interactions manager component*/
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactives")
		class UInteractiveManagerComponent* InteractiveManager;
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interactives")
		FName InteractiveManagerComponentName = "InteractiveManagerComponent";

	//**********************
	//*****FIRST PERSON*****
	//**********************

public:
	/*first person view component*/
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "First Person View")
		class UFirstPersonViewComponent* FirstPersonView;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person View|Camera")
		float MinLandingCameraImpactSpeed = 600.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person View|Camera")
		float ProneEyeHeight = 20.0f;
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "First Person View")
		FName FirstPersonViewComponentName = "FirstPersonViewComponent";


protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gore")
		class UGoreComponent* GoreComponent;
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gore")
		FName GibComponentName = "GibComponent";



	/*health/damage*/
protected:
	UPROPERTY(Transient, BlueprintGetter = GetHealth, Category = "Health", meta = (DeprecatedProperty, DeprecationMessage = "Use GetHealth or the Vitals component."))
		// Compatibility token for existing Blueprint property nodes; BlueprintGetter reads Vitals.
		float Health = 100.0f;
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Health|Fall Damage")
		float MinFallDamageSpeed = 800.0f;
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Health|Fall Damage")
		float LethalFallDamageSpeed = 1800.0f;
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Health|Fall Damage")
		float MaxFallDamage = 100.0f;



public:	
	/*body parts*/
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition Head;	
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition RightEye;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition LeftEye;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition Chest;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition Back;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition RightArm;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition LeftArm;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition RightHand;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition LeftHand;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition RightLeg;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition LeftLeg;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition RightFoot;
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition LeftFoot;

	/*additional parts*/
	UPROPERTY(BlueprintReadOnly, Category = "Heath|Body Damage")
		FBodyCondition Vision;

	UPROPERTY(BlueprintReadOnly, Category = "Health")
		float Stamina = 100.0f;	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
		float MaxStamina = 100.0f;
	



	UPROPERTY(BlueprintReadOnly, Category = "Health")
		float Encumbrance = 0.0f;	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
		float MaxEncumbrance = 180.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
		float BloodLevel = 5000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
		float Hydration = 5000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
		float Energy = 7500.0f;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Vitals")
		class UVitalsComponent* VitalsComponent;
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Vitals")
		FName VitalsComponentName = "Vitals Component";


//====================
//======MOVEMENT======
//====================
protected:
	UPROPERTY(ReplicatedUsing= OnRep_IsProne, VisibleInstanceOnly, BlueprintReadOnly, Category = "Movement")
		bool bIsProne = false;
	UPROPERTY(ReplicatedUsing = OnRep_IsSlowWalking, VisibleInstanceOnly, BlueprintReadOnly, Category = "Movement")
		bool bIsSlowWalking = false;
	UPROPERTY(ReplicatedUsing = OnRep_IsSprinting, VisibleInstanceOnly, BlueprintReadOnly, Category = "Movement")
		bool bIsSprinting = false;
	UPROPERTY(ReplicatedUsing = OnRep_LeanState, VisibleInstanceOnly, BlueprintReadOnly, Category = "Movement")
		ELeanState LeanState = ELeanState::None;


//=================
//======INPUT======
//=================

protected:
	/*input*/
	UPROPERTY(EditDefaultsOnly, Category = "Input")
		class UInputMappingContext* PlayerInputMapping;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* ForwardMovementAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* SidewaysMovementAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* LeanLeftAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* LeanRightAction;
	

	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* JumpAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* ToggleProneAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* ToggleCrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* ToggleSprintAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Movement")
		class UInputAction* ToggleSlowWalkAction;



	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|View")
		class UInputAction* PitchViewAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|View")
		class UInputAction* RotateViewAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|View")
		class UInputAction* ZoomVisionAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|View")
		class UInputAction* ZoomVisionOutAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|View")
		class UInputAction* ToggleFreeLookAction;



	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Weapons")
		class UInputAction* BeginFireAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Weapons")
		class UInputAction* EndFireAction;

	UPROPERTY(EditDefaultsonly, Category = "Input|Actions|Interactives")
		class UInputAction* BeginInteractionAction;
	UPROPERTY(EditDefaultsonly, Category = "Input|Actions|Interactives")
		class UInputAction* EndInteractionAction;
	UPROPERTY(EditDefaultsonly, Category = "Input|Actions|Interactives")
		class UInputAction* CycleInteractiveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Inventory")
		class UInputAction* ToggleInventoryAction;

public:
	UPROPERTY(VisibleAnywhere, Category = "Third Person Mesh")
		FName RightHandSocketName = "RightHandSocket";
	UPROPERTY(VisibleAnywhere, Category = "Third Person Mesh")
		FName LeftHandSocketName = "LeftHandSocket";


	//=========================================================================================================================================================
	//========================================================================FUNCTIONS========================================================================
	//=========================================================================================================================================================
public:
	// Sets default values for this character's properties
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	AFirstPersonCharacter(const FObjectInitializer& ObjectInitializer);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void NotifyControllerChanged() override;
	virtual void PawnClientRestart() override;
	


public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	//======================================
	//=======CHARACTER INITIALIZATION=======
	//======================================
public:
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Character")
		void AssignCharacterInfo(ACharacterInfo* NewCharacterInfo);
protected:
	UFUNCTION()
		void OnRep_CharacterInfo(ACharacterInfo* PreviousCharacterInfo);
	virtual void InitializeCharacterAppearance();
	virtual void InitializeCharacterMesh();
	virtual void InitializeCharacterInventory();

	//========================
	//======FIRST PERSON======
	//========================
public:
	UFUNCTION()
		class UFirstPersonViewComponent* GetFirstPersonView();
		

	//======================
	//========HEALTH========
	//======================
	UFUNCTION(BlueprintGetter, Category = "Health & Stats")
		const float GetHealth() const;
	UFUNCTION(BlueprintPure, Category = "Health & Stats")
		const float GetBloodLevel() const;
	/*set the character's health directly*/
	UFUNCTION(BlueprintCallable, Category = "Health & Stats")
		virtual void SetHealth(float NewHealth);
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
    void HandleVitalsChanged(const struct FCharacterVitalsState& PreviousState, const struct FCharacterVitalsState& CurrentState);

	UFUNCTION()
		virtual void OnReceiveDamage(AActor* DamagedActor, float Damage, const class UDamageType* DamageType, class AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION()
		virtual void OnReceivePointDamage(AActor* DamagedActor, float Damage, class AController* InstigatedBy, FVector HitLocation, class UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection, const class UDamageType* DamageType, AActor* DamageCauser);
	UFUNCTION()
		virtual void OnReceiveRadialDamage(AActor* DamagedActor, float Damage, const class UDamageType* DamageType, FVector Origin, const FHitResult& HitInfo, class AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health & Stats")
		virtual float CalculateFallDamage(const FHitResult& Hit) const;
	UFUNCTION(BlueprintPure, Category = "Health & Stats")
		class UVitalsComponent* GetVitalsComponent();

    //=============================
    //==========REACTIONS==========
    //=============================
public:
    void ResolveDamageContext(FCharacterDamageContext& Context) const;
    void HandleDamageReaction(const FCharacterDamageContext& Context);
    void TryPlayPendingHitReaction();
    UFUNCTION(BlueprintPure, Category="Reactions")
    FSelectedCharacterReaction GetSelectedCollapseReaction() const;
    UPROPERTY(BlueprintAssignable, Category="Reactions")
    FCharacterReactionSelected OnReactionSelected;
protected:
    const class UThirdPersonAnimInstance* GetReactionConfiguration() const;
    double GetReactionServerTime() const;
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastHitReaction(const FSelectedCharacterReaction& Reaction);
    UFUNCTION(Server, Unreliable)
    void ServerBeginFire();
    UFUNCTION(Server, Reliable)
    void ServerEndFire();
    UFUNCTION()
    void OnRep_CollapseReaction();
    UPROPERTY(Transient)
    FSelectedCharacterReaction SelectedCollapseReaction;
    UPROPERTY(Transient)
    FSelectedCharacterReaction PendingHitReaction;
    // Scoped while Engine dispatches point/radial + generic damage callbacks.
    FCharacterDamageContext ActiveDamageContext;
    int32 NextReactionSequence = 0;
    int32 LastReceivedHitSequence = 0;
    double LastHitReactionTime = -DBL_MAX;
public:

    //=============================
    //=====COLLAPSE / RECOVERY=====
    //=============================
public:
    UFUNCTION(BlueprintPure, Category="Reactions")
    ECharacterBodyPhase GetBodyReactionPhase() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Reactions|Recovery")
    bool BeginRecovery(float RestoredHealth = 25.0f);
    UFUNCTION(BlueprintCallable, Category="Reactions|Recovery")
    bool RequestGetUp();
    UFUNCTION(Server, Reliable)
    void ServerRequestGetUp();
    static bool FindRagdollWindow(const UAnimMontage* Montage, float& Start, float& End);
protected:
    void StartBodyReaction(const FSelectedCharacterReaction& Selection);
    void TickBodyReaction(float DeltaSeconds);
    UFUNCTION()
    void OnRep_BodyReaction();
    void LockBodyActions();
    void SampleAnimatedBodies(float DeltaSeconds);
    void EnterBodyRagdoll();
    void CapturePhysicsBodies();
    void CorrectClientPhysics(float DeltaSeconds, bool bSnap);
    void CaptureRagdollSnapshot();
    bool FindRecoveryPlacement(FTransform& Placement, bool& bFaceUp) const;
    void EnterBodyRecovery();
    void RestoreBodyAfterRecovery();
    UPROPERTY(ReplicatedUsing=OnRep_BodyReaction)
    FReplicatedCharacterBodyState BodyReaction;
    UPROPERTY(Transient)
    FPoseSnapshot RagdollPoseSnapshot;
    TMap<FName, FTransform> PreviousAnimatedBodies;
    TMap<FName, FVector> AnimatedLinearVelocities;
    TMap<FName, FVector> AnimatedAngularVelocities;
    float SavedReactionNetUpdateFrequency = 100;
    FVector ReactionEntryVelocity = FVector::ZeroVector;
    FTransform SavedReactionMeshRelative;
    FName SavedReactionMeshProfile;
    FCollisionResponseContainer SavedReactionMeshResponses;
    ECollisionChannel SavedReactionMeshObjectType = ECC_Pawn;
    ECollisionEnabled::Type SavedReactionMeshCollision = ECollisionEnabled::QueryOnly;
    ECollisionEnabled::Type SavedReactionCapsuleCollision = ECollisionEnabled::QueryAndPhysics;
    uint8 SavedReactionMovementMode = 1;
    uint8 SavedReactionVisibilityTick = 0;
    bool bSavedReactionOwnerNoSee = false;
    bool bSavedReactionPauseAnims = false;
    bool bSavedMovementTick = true;
    bool bReactionLocked = false;
    bool bLocalRagdoll = false;
    bool bPausedBrainForReaction = false;
    TWeakObjectPtr<class UBrainComponent> ReactionBrain;
    int32 AppliedBodyGeneration = INDEX_NONE;
    ECharacterBodyPhase AppliedBodyPhase = ECharacterBodyPhase::Active;
    double LastPhysicsPublishTime = -DBL_MAX;
    float BodyStillTime = 0;
    bool bRagdollSnapshotPending = false;
public:

	//=======================
	//========STAMINA========
	//=======================
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Stamina")
		virtual float GetStamina() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Stamina")
		virtual float GetMaxStamina() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Stamina")
		virtual float GetReserveStamina() const;
	
	//======================
	//========ENERGY========
	//======================
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Energy")
		const float GetEnergyLevel() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Energy")
		const float GetHydrationLevel() const;

	//=========================
	//=======TEMPERATURE=======
	//=========================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Stats|Temperature")
		const float GetTemperature() const;

	//===========================
	//========GIBS & GORE========
	//===========================
	public:
		//UFUNCTION()
			//virtual void GibCharacter();

	//=======================
	//=========DEATH=========
	//=======================

public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health")
		bool IsPlayerDead();

protected:
    friend class UVitalsComponent;
	/*this function will actually kill the player if they're not already dead, do some internal stuff, then call OnDeath for animations and visuals*/
	UFUNCTION(BlueprintCallable, Category = "Health")
		void Kill(const class UDamageType* DamageType, AActor* DamageCauser, AController* DamageInstigator);

	/*called by Killed() from the Server or from OnRep_ReceiveDeathInfo() for clients
	which handles the animations and visual side of things - dont' call directly*/
	UFUNCTION()
		virtual void OnDeath(const FDeathInfo DeathInfo, AActor* DamageCauser, AController* DamageInstigator);
protected:
	/*blueprint hook - called from OnDeath() at the end of its chain*/
	UFUNCTION(BlueprintImplementableEvent, Category = "Health", meta=(DisplayName = "On Death"))
		void BP_OnDeath(const FDeathInfo DeathInfo, AActor* DamageCauser, AController* DamageInstigator);


	UFUNCTION(BlueprintCallable, Category = "Health")
		void Ragdoll();

	UFUNCTION()
		void EnableCapsuleCollision();
	UFUNCTION()
		void DisableCapsuleCollision();



	//=========================
	//========INVENTORY========
	//=========================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		UPlayerInventoryManagerComponent* GetInventoryManager() { return InventoryManager; };
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		virtual bool HasItemEquipped();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		virtual class AInventoryItem* GetEquippedItem();
	UFUNCTION(BlueprintCallable, Category = "Inventory")
		void ToggleInventory();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		float GetEncumbrance();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		float GetMaxEncumbrance();

protected:
		void CreateInventoryPreview();
		void DestroyInventoryPreview();
public:
	UFUNCTION(BlueprintCallable, Category = "Inventory|Preview")
		void RefreshInventoryPreview();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Preview")
		void ShowInventoryPreview();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Preview")
		void HideInventoryPreview();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Preview")
		void RotateInventoryPreview(float DeltaDegrees);
	UFUNCTION(BlueprintCallable, Category = "Inventory|Preview")
		void ZoomInventoryPreview(float WheelDelta);
protected:
		void UpdateInventoryPreviewCamera(float DeltaTime);

	//===========================
	//=========EQUIPMENT=========
	//===========================
public:
	/*returns the first equipment component for the desired itemtype*/
	UFUNCTION(BlueprintCallable, Category = "Inventory|Equipment")
		virtual class UInventoryAttachmentComponent* GetEquipmentSlot(TSubclassOf<AInventoryItem> ItemType);
	UFUNCTION(BlueprintCallable, Category = "Inventory|Equipment")
		virtual class UInventoryAttachmentComponent* GetEquipmentSlotByID(FName EquipmentID);

public:
	UFUNCTION()
		void OnInventoryManagerOpened();
	UFUNCTION()
		void OnInventoryManagerClosed();

	//============================
	//========INTERACTIVES========
	//============================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Interactions")
		UInteractiveManagerComponent* GetInteractionsManager() { return InteractiveManager; }
protected:
	UFUNCTION()
		virtual void BeginInteraction();
	UFUNCTION()
		virtual void EndInteraction();
	UFUNCTION()
		virtual void CycleInteractiveActions(const FInputActionValue& Value);
public:
    UFUNCTION(BlueprintCallable, Category="Flashlight")
    void ToggleHeldFlashlight();
    UFUNCTION(BlueprintPure, Category="Flashlight")
    class AFlashlight* GetHeldFlashlight() const;
    UPROPERTY(EditDefaultsOnly, Category="Input|Flashlight")
    FKey FlashlightToggleKey = EKeys::L;
protected:
    bool TryToggleHeldFlashlight(bool bRequireNoFocus);
    UFUNCTION(Server, Reliable)
    void ServerToggleHeldFlashlight(class AFlashlight* ExpectedFlashlight, bool bRequireNoFocus);
    void ReleaseFlashlightInput();
    UPROPERTY(Transient)
    TObjectPtr<class UInputAction> FlashlightInputAction;
    UPROPERTY(Transient)
    TObjectPtr<class UInputMappingContext> FlashlightInputMapping;
    TWeakObjectPtr<class UEnhancedInputLocalPlayerSubsystem> FlashlightInputSubsystem;
    bool bInteractionPressUsedForFlashlight = false;



	//=======================
	//========ATTACKS========
	//=======================
public:
	UFUNCTION(BlueprintCallable, Category = "Attacking")
		virtual void Attack(class UAttackAsset* Attack);
	UFUNCTION(BlueprintCallable, Category = "Attacking")
		virtual bool CanPerformAttack(class UAttackAsset* Attack);
protected:
	UFUNCTION()
		virtual void PerformAttacK(class UAttackAsset* Attack);



	//=========================
	//========WEAPONS==========
	//=========================
public:
	UFUNCTION()
		virtual void BeginFire();
	UFUNCTION()
		virtual void EndFire();
	UFUNCTION()
		virtual bool HasWeaponEquipped();

	//==========================
	//========ANIMATIONS========
	//==========================
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Third Person")
		class UThirdPersonAnimInstance* GetThirdPersonAnimBlueprint();


	//========================
	//========MOVEMENT========
	//========================
private:
	UFUNCTION()
		virtual void MoveForward(const struct FInputActionValue& Value);
	UFUNCTION()
		virtual void MoveRight(const struct FInputActionValue& Value);
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
		bool IsStrafing() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
		float GetStrafeDirection() const;
protected:
	UFUNCTION()
		virtual void BeginLeanLeft();
	UFUNCTION()
		virtual void EndLeanLeft();
	UFUNCTION()
		virtual void BeginLeanRight();
	UFUNCTION()
		virtual void EndLeanRight();
public:
	UFUNCTION()
		virtual bool IsLeaning() const;
	UFUNCTION()
		virtual ELeanState GetLeanState() const;
	UFUNCTION()
		virtual void SetLeanState(const ELeanState InLeanState);
	UFUNCTION()
		virtual void OnRep_LeanState();

	UFUNCTION()
		virtual void ToggleCrouch();
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
		virtual bool IsProne() const;
	UFUNCTION()
		virtual void SetIsProne(const bool bInIsProne);
protected:
	UFUNCTION()
		virtual void ToggleProne();

	UFUNCTION()
		virtual void OnRep_IsProne();

	UFUNCTION()
		virtual bool CanMove();

	UFUNCTION()
		virtual void BeginSprint();
	UFUNCTION()
		virtual void EndSprint();
	UFUNCTION()
		virtual void BeginSlowWalk();
	UFUNCTION()
		virtual void EndSlowWalk();
	UFUNCTION()
		virtual void SetIsSlowWalking(const bool bInIsSlowWalking);
	UFUNCTION()
		virtual void OnRep_IsSlowWalking();
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
		virtual bool IsSprinting() const;
	UFUNCTION()
		virtual void SetIsSprinting(const bool bInIsSprinting);
	UFUNCTION()
		virtual void OnRep_IsSprinting();


	public:
		virtual void Jump() override;
		virtual void OnJumped_Implementation() override;
		virtual void Landed(const FHitResult& Hit) override;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
		virtual bool IsFalling() const;
	

	//========================
	//==========VIEW==========
	//========================
		
	UFUNCTION()
		virtual void PitchView(const struct FInputActionValue& Value);
	UFUNCTION()
		virtual void RotateView(const struct FInputActionValue& Value);
	UFUNCTION()
		virtual void ZoomVisionIn();
	UFUNCTION()
		virtual void ZoomVisionOut();
	UFUNCTION()
		virtual bool CanMoveCamera();
	UFUNCTION()
		virtual void BeginFreeLook();
	UFUNCTION()
		virtual void EndFreeLook();

	virtual float GetDesiredEyeHeight() const;

	//==========================
	//========CONTROLLER========
	//==========================
	UFUNCTION()
		class AFirstPersonPlayerController* GetFirstPersonController();

	//========================
	//=============AI=========
	//========================
public:
	UFUNCTION(BlueprintPure, BlueprintCallable, Category = "AI")
		class UBehaviorComponent* GetBehaviorComponent();
	UFUNCTION(BlueprintPure, BlueprintCallable, Category = "AI")
		class USensesComponent* GetSensesComponent();
};


