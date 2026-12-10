// Copyrighted Modfest Studios 2024


#include "Characters/FirstPersonCharacter.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/SkeletalMesh.h"
#include "Characters/CharacterPreviewPawn.h"
#include "Players/FirstPersonPlayerController.h"

/*animations*/
#include "Animations/FirstPersonArmsAnimInstance.h"
#include "Animations/ThirdPersonAnimInstance.h"
#include "Animation/AnimInstance.h"
/*curves*/
#include "Curves/CurveFloat.h"

/*clothing*/


/*components*/
#include "Components/SkeletalMeshComponent.h"
#include "Components/FirstPersonViewComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/VitalsComponent.h"
#include "Components/BehaviorComponent.h"
#include "Components/SensesComponent.h"
#include "Components/InventoryCaptureComponent.h"
#include "Components/RectLightComponent.h"

/*damages*/
#include "Damage/DamageType_FallDamage.h"

/*engine*/
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/TextureRenderTarget2D.h"

/*equipment*/


/*framwork*/
#include "GameFramework/DamageType.h"
#include "Engine/SkeletalMesh.h"

/*gore*/
#include "Components/GoreComponent.h"
#include "Subsystems/GoreSubsystem.h"

/*inventory*/
#include "Components/InventoryManagerComponent.h"
#include "Components/PlayerInventoryManagerComponent.h"
#include "Inventory/InventoryItem.h"
#include "Inventory/InventoryLoadout.h"
#include "Components/InventoryItemComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Weapons/Weapon.h"
#include "Weapons/Firearm.h"

/*interactives*/
#include "Components/InteractiveManagerComponent.h"

/*movement*/
#include "Components/FirstPersonMovementComponent.h"

/*first person*/
#include "Components/FirstPersonViewComponent.h"
#include "Animations/FirstPersonArmsAnimInstance.h"

/*input*/
#include "InputAction.h"
#include "Equipment/Flashlight.h"
#include "Components/InteractiveComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "InputMappingContext.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"

/*materials*/
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"

/*subsystems*/
#include "Subsystems/GameMasterSubsystem.h"
#include "Subsystems/CharacterSubsystem.h"
#include "Subsystems/AIBehaviorSubsystem.h"
#include "Subsystems/CombatSubsystem.h"


/*network*/
#include "Net/UnrealNetwork.h"

/*ui*/
#include "Blueprint/UserWidget.h"
#include "UI/Widgets/PlayerHUDWidget.h"

/*utilities*/
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"

void AFirstPersonCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFirstPersonCharacter, CharacterInfo);
    DOREPLIFETIME(AFirstPersonCharacter, BodyReaction);

	DOREPLIFETIME_CONDITION(AFirstPersonCharacter,bIsProne,COND_SimulatedOnly);
	DOREPLIFETIME_CONDITION(AFirstPersonCharacter, bIsSlowWalking, COND_SimulatedOnly);
	DOREPLIFETIME_CONDITION(AFirstPersonCharacter,bIsSprinting,COND_SimulatedOnly);
	DOREPLIFETIME_CONDITION(AFirstPersonCharacter,LeanState,COND_SimulatedOnly);
}

// Sets default values
AFirstPersonCharacter::AFirstPersonCharacter(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer.SetDefaultSubobjectClass<UFirstPersonMovementComponent>(CharacterMovementComponentName))
{
	FirstPersonView = ObjectInitializer.CreateDefaultSubobject<UFirstPersonViewComponent>(this, FirstPersonViewComponentName);
	if (FirstPersonView)
	{

		static ConstructorHelpers::FObjectFinder<USkeletalMesh> armMeshAsset(TEXT("/FirstPersonModule/Characters/Mesh/MaleMannequin_Quin_FirstPersonArms.MaleMannequin_Quin_FirstPersonArms"));
		if (armMeshAsset.Succeeded())
			FirstPersonView->SetFirstPersonArms(armMeshAsset.Object);

		FirstPersonView->bAllowZoom = true;
		FirstPersonView->bAllowFreeLook = true;
		FirstPersonView->bAutoCalcVerticalFreeLook = true;

		static ConstructorHelpers::FClassFinder<UPlayerHUDWidget> hudAsset(TEXT("/FirstPersonModule/UI/Blueprints/BP_DefaultPlayerHud"));
		if (hudAsset.Succeeded())
			FirstPersonView->HUDClass = hudAsset.Class;

		static ConstructorHelpers::FObjectFinder<UMaterial> ppAsset(TEXT("/FirstPersonModule/Materials/Overlays/PP_Overlay_RectangularVignette_SoftCenter_MasterMaterial"));
		static ConstructorHelpers::FObjectFinder<UCurveFloat> curveAsset(TEXT("/FirstPersonModule/Blueprints/Curves/RampUpDown"));
		if (ppAsset.Succeeded() && curveAsset.Succeeded())
		{
			UMaterialInterface* Material = ppAsset.Object.Get();
			UCurveFloat* Curve = curveAsset.Object.Get();

			FirstPersonView->DamageIndicators.Add(FDamageIndicator(Material,1.0f, 1.0f, Curve));
		}

	}

	VitalsComponent = ObjectInitializer.CreateDefaultSubobject<UVitalsComponent>(this, VitalsComponentName);
	if(VitalsComponent)
	{

	}


	InventoryManager = ObjectInitializer.CreateDefaultSubobject<UPlayerInventoryManagerComponent>(this, InventoryManagerComponentName);
	if (InventoryManager)
	{
		InventoryManager->bCheckForItemsInVicinityOnTick = true;
		InventoryManager->bCheckForManagersInVicinityOnTick = true;
		InventoryManager->SlotCapacity = 0;
	}

	InventoryPreviewPawnClass = ACharacterPreviewPawn::StaticClass();


	BehaviorComponent = ObjectInitializer.CreateDefaultSubobject<UBehaviorComponent>(this, FName("Behavior Component"));
	if (BehaviorComponent)
	{

	}

	SensesComponent = ObjectInitializer.CreateDefaultSubobject<USensesComponent>(this, FName("Senses Component"));
	if (SensesComponent)
	{
		SensesComponent->PrimaryComponentTick.bStartWithTickEnabled = false;
	}

	InteractiveManager = ObjectInitializer.CreateDefaultSubobject<UInteractiveManagerComponent>(this, InteractiveManagerComponentName);
	if (InteractiveManager)
	{

	}

	GoreComponent = ObjectInitializer.CreateDefaultSubobject<UGoreComponent>(this, GibComponentName);
	if (GoreComponent)
	{

	}

	if (GetMesh())
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> DefaultPlayerMeshRef(TEXT("/FirstPersonModule/Characters/Mesh/MaleMannequin_Quin"));
		if (DefaultPlayerMeshRef.Succeeded())
			GetMesh()->SetSkeletalMesh(DefaultPlayerMeshRef.Object);

		GetMesh()->SetRelativeLocation(FVector(0, 0, -90));
		GetMesh()->bOwnerNoSee = true;
	}

	/*default mapping inputs*/
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> DefaultMappingInputContextRef(TEXT("/FirstPersonModule/Blueprints/Input/Mappings/DefaultPlayerMapping"));
	if (DefaultMappingInputContextRef.Succeeded())
		PlayerInputMapping = DefaultMappingInputContextRef.Object;
	//forward
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ForwardMovement"));
		if (DefaultInputActionRef.Succeeded())
			ForwardMovementAction = DefaultInputActionRef.Object;
	}
	//sideways
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_SidewaysMovement"));
		if (DefaultInputActionRef.Succeeded())
			SidewaysMovementAction = DefaultInputActionRef.Object;
	}
	//lean left
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_LeanLeft"));
		if (DefaultInputActionRef.Succeeded())
			LeanLeftAction = DefaultInputActionRef.Object;
	}
	//lean right
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_LeanRight"));
		if (DefaultInputActionRef.Succeeded())
			LeanRightAction = DefaultInputActionRef.Object;
	}

	//jump
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_Jump"));
		if (DefaultInputActionRef.Succeeded())
			JumpAction = DefaultInputActionRef.Object;
	}
	//prone
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleProne"));
		if (DefaultInputActionRef.Succeeded())
			ToggleProneAction = DefaultInputActionRef.Object;
	}
	//crouch
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleCrouch"));
		if (DefaultInputActionRef.Succeeded())
			ToggleCrouchAction = DefaultInputActionRef.Object;
	}
	//begin sprint
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleSprint"));
		if (DefaultInputActionRef.Succeeded())
			ToggleSprintAction = DefaultInputActionRef.Object;
	}
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleSlowWalk"));
		if (DefaultInputActionRef.Succeeded())
			ToggleSlowWalkAction = DefaultInputActionRef.Object;
	}
	//pitch view
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_PitchView"));
		if (DefaultInputActionRef.Succeeded())
			PitchViewAction = DefaultInputActionRef.Object;
	}
	//rotate view
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_RotateView"));
		if (DefaultInputActionRef.Succeeded())
			RotateViewAction = DefaultInputActionRef.Object;
	}
	//zoom in view
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ZoomVision"));
		if (DefaultInputActionRef.Succeeded())
			ZoomVisionAction = DefaultInputActionRef.Object;
	}
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleFreeLook"));
		if (DefaultInputActionRef.Succeeded())
			ToggleFreeLookAction = DefaultInputActionRef.Object;
	}
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_FireWeapon"));
		if (DefaultInputActionRef.Succeeded())
			BeginFireAction = DefaultInputActionRef.Object;
	}
	//end fire
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_StopFiringWeapon"));
		if (DefaultInputActionRef.Succeeded())
			EndFireAction = DefaultInputActionRef.Object;
	}
	//begin interaction
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_BeginInteraction"));
		if (DefaultInputActionRef.Succeeded())
			BeginInteractionAction = DefaultInputActionRef.Object;
	}
	//end interaction
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_EndInteraction"));
		if (DefaultInputActionRef.Succeeded())
			EndInteractionAction = DefaultInputActionRef.Object;
	}
	//cycle interaction
	{
	static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_CycleInteractive"));
	if (DefaultInputActionRef.Succeeded())
		CycleInteractiveAction = DefaultInputActionRef.Object;
	}
	//inventory
	{
		static ConstructorHelpers::FObjectFinder<UInputAction> DefaultInputActionRef(TEXT("/FirstPersonModule/Blueprints/Input/Actions/IA_FirstPersonPlugin_ToggleInventoryMenu"));
		if (DefaultInputActionRef.Succeeded())
			ToggleInventoryAction = DefaultInputActionRef.Object;
	}




	PrimaryActorTick.bCanEverTick = true;
}

// Called when the game starts or when spawned
void AFirstPersonCharacter::BeginPlay()
{
	Super::BeginPlay();

	InitializeCharacterAppearance();
	InitializeCharacterInventory();

	/*bind damage to new functions*/
	OnTakeAnyDamage.AddUniqueDynamic(this, &AFirstPersonCharacter::OnReceiveDamage);
	OnTakePointDamage.AddUniqueDynamic(this, &AFirstPersonCharacter::OnReceivePointDamage);
	OnTakeRadialDamage.AddUniqueDynamic(this, &AFirstPersonCharacter::OnReceiveRadialDamage);

	/*bind inventory manager*/
	if (InventoryManager)
	{
		InventoryManager->OnInventoryManagerOpened.AddUniqueDynamic(this, &AFirstPersonCharacter::OnInventoryManagerOpened);
		InventoryManager->OnInventoryManagerClosed.AddUniqueDynamic(this, &AFirstPersonCharacter::OnInventoryManagerClosed);
	}

	/*Possession can precede BeginPlay for a placed or newly spawned pawn.*/
	CreateInventoryPreview();

	if(UAIBehaviorSubsystem* BSS = GetWorld()->GetSubsystem<UAIBehaviorSubsystem>())
		BSS->RegisterActor(this);

}

void AFirstPersonCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ReleaseFlashlightInput();
	if (IsValid(CharacterInfo))
		CharacterInfo->OnAppearanceChanged.RemoveAll(this);

	DestroyInventoryPreview();
	Super::EndPlay(EndPlayReason);
}

void AFirstPersonCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if(FirstPersonView)
		FirstPersonView->UpdateFirstPersonVisibility();


	if (GetInventoryManager())
		GetInventoryManager()->OnOwnerPossessed(NewController);

	CreateInventoryPreview();
}

void AFirstPersonCharacter::UnPossessed()
{
    ReleaseFlashlightInput();
	DestroyInventoryPreview();
	Super::UnPossessed();

	if(FirstPersonView)
		FirstPersonView->UpdateFirstPersonVisibility();

	if (GetInventoryManager())
		GetInventoryManager()->OnOwnerUnPossessed();
}

void AFirstPersonCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged(); //caches the old controller in "PreviousController" variable

	if (FirstPersonView)
		FirstPersonView->UpdateFirstPersonVisibility();

	/*Also runs on the owning client when its replicated controller changes.*/
	DestroyInventoryPreview();
	CreateInventoryPreview();
}

void AFirstPersonCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	CreateInventoryPreview();
}

// Called every frame
void AFirstPersonCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
    TickBodyReaction(DeltaTime);
	if (bInventoryPreviewVisible && IsValid(InventoryPreviewPawn))
		InventoryPreviewPawn->SyncEquipmentAttachments(this, InventoryCaptureComponent);
	UpdateInventoryPreviewCamera(DeltaTime);
}

// Called to bind functionality to input
void AFirstPersonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);


	APlayerController* playerController = Cast<APlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);

	/*attach standard player movement context*/
	if (IsValid(playerController) && IsValid(PlayerInputMapping) && playerController->IsLocalPlayerController())
	{
		if (UEnhancedInputLocalPlayerSubsystem* inputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(playerController->GetLocalPlayer()))
		{
			inputSubsystem->AddMappingContext(PlayerInputMapping, 0);
		}
	}

	/*bind actions up*/
	Input->BindAction(ForwardMovementAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::MoveForward);
	Input->BindAction(SidewaysMovementAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::MoveRight);
	Input->BindAction(LeanLeftAction, ETriggerEvent::Started,this,&AFirstPersonCharacter::BeginLeanLeft);
	Input->BindAction(LeanLeftAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndLeanLeft);
	Input->BindAction(LeanLeftAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndLeanLeft);

	Input->BindAction(LeanRightAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::BeginLeanRight);
	Input->BindAction(LeanRightAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndLeanRight);
	Input->BindAction(LeanRightAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndLeanRight);

	Input->BindAction(JumpAction, ETriggerEvent::Started,this, &AFirstPersonCharacter::Jump);
	/*crouch*/
	Input->BindAction(ToggleCrouchAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::ToggleCrouch);
	//Input->BindAction(CrouchedReleasedAction, ETriggerEvent::Triggered, this, FName("EndCrouch"));
	/*prone*/
	Input->BindAction(ToggleProneAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::ToggleProne);
	//Input->BindAction(EndProneAction, ETriggerEvent::Triggered, this, FName("EndProne"));
	/*sprint*/
	Input->BindAction(ToggleSprintAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::BeginSprint);
	Input->BindAction(ToggleSprintAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndSprint);
	Input->BindAction(ToggleSprintAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndSprint);


	Input->BindAction(ToggleSlowWalkAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::BeginSlowWalk);
	Input->BindAction(ToggleSlowWalkAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndSlowWalk);
	Input->BindAction(ToggleSlowWalkAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndSlowWalk);
	/*pitch/rotate*/
	Input->BindAction(PitchViewAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::PitchView);
	Input->BindAction(RotateViewAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::RotateView);
	/*camera zoom*/
	Input->BindAction(ZoomVisionAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::ZoomVisionIn);
	Input->BindAction(ZoomVisionAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::ZoomVisionOut);
	Input->BindAction(ZoomVisionAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::ZoomVisionOut);

	/*free-look*/
	Input->BindAction(ToggleFreeLookAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::BeginFreeLook);
	Input->BindAction(ToggleFreeLookAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndFreeLook);
	Input->BindAction(ToggleFreeLookAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndFreeLook);

	/*weapon firing*/
	Input->BindAction(BeginFireAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::BeginFire);
	Input->BindAction(EndFireAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::EndFire);

	/*interactions*/
    ReleaseFlashlightInput();
    if (FlashlightToggleKey.IsValid())
    {
        FlashlightInputAction = NewObject<UInputAction>(this);
        FlashlightInputAction->ValueType = EInputActionValueType::Boolean;
        FlashlightInputMapping = NewObject<UInputMappingContext>(this);
        FlashlightInputMapping->MapKey(FlashlightInputAction, FlashlightToggleKey);
        Input->BindAction(FlashlightInputAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::ToggleHeldFlashlight);
        if (APlayerController* PC = Cast<APlayerController>(GetController()))
        {
            FlashlightInputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
            if (FlashlightInputSubsystem.IsValid())
                FlashlightInputSubsystem->AddMappingContext(FlashlightInputMapping, 0);
        }
    }
	Input->BindAction(BeginInteractionAction, ETriggerEvent::Started, this, &AFirstPersonCharacter::BeginInteraction);
    Input->BindAction(BeginInteractionAction, ETriggerEvent::Completed, this, &AFirstPersonCharacter::EndInteraction);
    Input->BindAction(BeginInteractionAction, ETriggerEvent::Canceled, this, &AFirstPersonCharacter::EndInteraction);
	Input->BindAction(EndInteractionAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::EndInteraction);
	Input->BindAction(CycleInteractiveAction, ETriggerEvent::Triggered,this, &AFirstPersonCharacter::CycleInteractiveActions);

	/*inventory*/
	Input->BindAction(ToggleInventoryAction, ETriggerEvent::Triggered, this, &AFirstPersonCharacter::ToggleInventory);
}

//================================================
//============CHARACTER INITIALIZATION============
//================================================

void AFirstPersonCharacter::AssignCharacterInfo(ACharacterInfo* NewCharacterInfo)
{
	ACharacterInfo* PreviousCharacterInfo = CharacterInfo;

	if (!HasAuthority() || !IsValid(NewCharacterInfo) || CharacterInfo == NewCharacterInfo)
		return;

	CharacterInfo = NewCharacterInfo;
	OnRep_CharacterInfo(PreviousCharacterInfo);
	if (HasActorBegunPlay())
		InitializeCharacterInventory();
	ForceNetUpdate();
}

void AFirstPersonCharacter::OnRep_CharacterInfo(ACharacterInfo* PreviousCharacterInfo)
{
	if (IsValid(PreviousCharacterInfo))
		PreviousCharacterInfo->OnAppearanceChanged.RemoveAll(this);

	if (!IsValid(CharacterInfo))
		return;

	CharacterInfo->OnAppearanceChanged.RemoveAll(this);
	CharacterInfo->OnAppearanceChanged.AddUObject(this, &AFirstPersonCharacter::InitializeCharacterAppearance);
	InitializeCharacterAppearance();
}

void AFirstPersonCharacter::InitializeCharacterAppearance()
{
	if (!IsValid(CharacterInfo))
		return;

	InitializeCharacterMesh();
}

void AFirstPersonCharacter::InitializeCharacterMesh()
{
	if (!GetMesh() || !IsValid(CharacterInfo->BodyMesh))
		return;

	GetMesh()->SetSkeletalMesh(CharacterInfo->BodyMesh);
	RefreshInventoryPreview();
}

void AFirstPersonCharacter::InitializeCharacterInventory()
{
	AInventoryLoadout* Loadout = IsValid(CharacterInfo) ? CharacterInfo->Loadout : nullptr;

	if (!HasAuthority() || !InventoryManager || !IsValid(Loadout) || InitializedInventoryCharacterInfo == CharacterInfo)
		return;

	// An empty generated loadout leaves the pawn's default inventory intact for now.
	if (Loadout->Items.IsEmpty() && !Loadout->PrimaryWeapon.ItemClass && !Loadout->SecondaryWeapon.ItemClass && !Loadout->AlternativeWeapon.ItemClass)
		return;

	InitializedInventoryCharacterInfo = CharacterInfo;
	InventoryManager->SpawnInventoryFromLoadout(Loadout, true);
}

//================================================
//==================FIRST PERSON==================
//================================================

UFirstPersonViewComponent* AFirstPersonCharacter::GetFirstPersonView()
{
	return FirstPersonView;
}

//================================================
//=====================HEALTH=====================
//================================================

const float AFirstPersonCharacter::GetHealth() const
{
	return VitalsComponent ? VitalsComponent->GetHealth() : 0.0f;
}

const float AFirstPersonCharacter::GetBloodLevel() const
{
	return BloodLevel;
}

void AFirstPersonCharacter::SetHealth(float NewHealth)
{
    if (VitalsComponent)
        VitalsComponent->SetHealth(NewHealth);
}

float AFirstPersonCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    FCharacterDamageContext Context;

    if (!HasAuthority() || !CanBeDamaged() || !FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f)
        return 0.0f;
    Context.Damage = DamageAmount;
    Context.DamageType = DamageEvent.DamageTypeClass ? DamageEvent.DamageTypeClass.Get() : UDamageType::StaticClass();
    Context.DamageCauser = DamageCauser;
    Context.Instigator = EventInstigator;
    if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
    {
        const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
        Context.bHasHit = true;
        Context.Hit = Point.HitInfo;
        Context.TravelDirection = Point.ShotDirection.GetSafeNormal();
    }
    else if (DamageEvent.IsOfType(FRadialDamageEvent::ClassID))
    {
        const FRadialDamageEvent& Radial = static_cast<const FRadialDamageEvent&>(DamageEvent);
        double ClosestDistance = DBL_MAX;
        for (const FHitResult& Hit : Radial.ComponentHits)
        {
            const double Distance = FVector::DistSquared(Hit.ImpactPoint, Radial.Origin);
            if (Distance < ClosestDistance)
            {
                ClosestDistance = Distance;
                Context.Hit = Hit;
                Context.bHasHit = true;
            }
        }
        Context.TravelDirection = ((Context.bHasHit ? Context.Hit.ImpactPoint : GetActorLocation()) - Radial.Origin).GetSafeNormal();
    }
    TGuardValue<FCharacterDamageContext> ContextScope(ActiveDamageContext, Context);
    return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void AFirstPersonCharacter::HandleVitalsChanged(const FCharacterVitalsState& PreviousState, const FCharacterVitalsState& CurrentState)
{
    UDamageType* DamageType = CurrentState.DamageType ? CurrentState.DamageType.GetDefaultObject() : GetMutableDefault<UDamageType>();
    if (PreviousState.LifeState != CurrentState.LifeState)
    {
        if (CurrentState.LifeState != ECharacterLifeState::Alive)
            LockBodyActions();
        else
            RestoreBodyAfterRecovery();
        if (PendingHitReaction.LifeStateRevision < CurrentState.LifeStateRevision || (PendingHitReaction.LifeStateRevision == CurrentState.LifeStateRevision && CurrentState.LifeState != ECharacterLifeState::Alive))
            PendingHitReaction = FSelectedCharacterReaction();
        if (UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint())
            Anim->StopHitReaction();
        if (HasAuthority() && CurrentState.LifeState == ECharacterLifeState::Alive)
        {
            SelectedCollapseReaction = FSelectedCharacterReaction();
            LastHitReactionTime = -DBL_MAX;
        }
    }


    if (CurrentState.Health < PreviousState.Health && IsLocallyControlled() && FirstPersonView)
        FirstPersonView->FlashDamageIndicator(DamageType->GetClass());
    if (CurrentState.LifeState == ECharacterLifeState::Dead && PreviousState.LifeState != ECharacterLifeState::Dead)
    {
        const FDeathInfo DeathInfo(DamageType, CurrentState.DamageCauser, CurrentState.DamageInstigator);

        OnDeath(DeathInfo, CurrentState.DamageCauser, CurrentState.DamageInstigator);
    }
}

void AFirstPersonCharacter::OnReceiveDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
    FCharacterDamageContext Context = ActiveDamageContext;

    Context.Damage = Damage;
    Context.DamageType = DamageType ? DamageType->GetClass() : UDamageType::StaticClass();
    Context.DamageCauser = DamageCauser;
    Context.Instigator = InstigatedBy;

    if (BehaviorComponent)
        BehaviorComponent->RecordDamage(InstigatedBy, DamageCauser, Damage);

    if (VitalsComponent)
        VitalsComponent->ApplyDamageContext(Context);
}

void AFirstPersonCharacter::OnReceivePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation, UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser)
{

	FString DamageText = FString::Printf(TEXT("OnReceivePOINTDamage(%f,%s,%s,%s,%s)"), Damage, *GetNameSafe(InstigatedBy), *HitLocation.ToString(), *GetNameSafe(FHitComponent), *BoneName.ToString());

	//UE_LOG(LogTemp, Log, TEXT("%s::OnReceivePointDamage(DAMAGE: %f, INSTIGATOR: %s, HITLOCATION: %s, COMPONENT: %s, BONE: %s)"), *GetName(), Damage, *GetNameSafe(InstigatedBy), *HitLocation.ToString(), *GetNameSafe(FHitComponent), *BoneName.ToString());
	//GEngine->AddOnScreenDebugMessage(627, 1.0f, FColor::Emerald, DamageText);

}

void AFirstPersonCharacter::OnReceiveRadialDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, FVector Origin, const FHitResult& HitInfo, AController* InstigatedBy, AActor* DamageCauser)
{
	//UE_LOG(LogTemp, Log, TEXT("%s::OnReceiveRadialDamage()"), *GetName());
	//FString DamageText = FString::Printf(TEXT("OnReceiveRADIALdamage(% f)"), Damage);
	//GEngine->AddOnScreenDebugMessage(628, 1.0f, FColor::Emerald, DamageText);
}

float AFirstPersonCharacter::CalculateFallDamage(const FHitResult& Hit) const
{
	const float ImpactSpeed = FMath::Max(0.0f,-FVector::DotProduct(GetVelocity(),Hit.ImpactNormal));

	if(ImpactSpeed <= MinFallDamageSpeed)
		return 0.0f;

	const float DamageAlpha = FMath::Clamp((ImpactSpeed - MinFallDamageSpeed) /	(LethalFallDamageSpeed - MinFallDamageSpeed),0.0f,1.0f);

	const float CurvedDamageAlpha =
		FMath::Pow(DamageAlpha, 2.0f);

	return MaxFallDamage * CurvedDamageAlpha;
}

UVitalsComponent* AFirstPersonCharacter::GetVitalsComponent()
{
	return VitalsComponent;
}

//=============================
//==========REACTIONS==========
//=============================
void AFirstPersonCharacter::ResolveDamageContext(FCharacterDamageContext& Context) const
{
    const UThirdPersonAnimInstance* Config = GetReactionConfiguration();

    if (Config)
        Config->ResolveDamageContext(Context, GetActorTransform());
    else
        GetDefault<UThirdPersonAnimInstance>()->ResolveDamageContext(Context, GetActorTransform());
}

void AFirstPersonCharacter::HandleDamageReaction(const FCharacterDamageContext& Context)
{
    const UThirdPersonAnimInstance* Config = GetReactionConfiguration();
    const USkeleton* Skeleton = GetMesh() && GetMesh()->GetSkeletalMeshAsset() ? GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
    FSelectedCharacterReaction Selection;
    FRandomStream Random(FMath::Rand());
    double Now = GetReactionServerTime();
    ECharacterReactionKind Kind;

    if (!HasAuthority() || !VitalsComponent)
        return;
    Kind = VitalsComponent->IsDead() ? ECharacterReactionKind::Death : (VitalsComponent->IsIncapacitated() ? ECharacterReactionKind::Incapacitation : ECharacterReactionKind::Hit);
    if (Kind == ECharacterReactionKind::Hit && (!Config || Now - LastHitReactionTime < FMath::Max(0.0f, Config->MinimumHitReactionInterval)))
        return;
    Selection.Kind = Kind;
    Selection.DamageContext = Context;
    if (Config)
        Config->SelectReaction(Context, Kind, Skeleton, Random, Selection);
    Selection.Sequence = ++NextReactionSequence;
    Selection.LifeStateRevision = VitalsComponent->GetLifeStateRevision();
    Selection.ServerStartTime = Now;
    if (Kind == ECharacterReactionKind::Hit)
    {
        if (!Selection.Montage)
            return;
        LastHitReactionTime = Now;
        MulticastHitReaction(Selection);
    }
    else
    {
        StartBodyReaction(Selection);
    }
}

void AFirstPersonCharacter::TryPlayPendingHitReaction()
{
    UThirdPersonAnimInstance* Anim = GetThirdPersonAnimBlueprint();
    const int32 Revision = VitalsComponent ? VitalsComponent->GetLifeStateRevision() : 0;
    const double Elapsed = GetReactionServerTime() - PendingHitReaction.ServerStartTime;

    if (!PendingHitReaction.Montage || !VitalsComponent || BodyReaction.Phase != ECharacterBodyPhase::Active)
        return;
    if (Revision > PendingHitReaction.LifeStateRevision || Elapsed * PendingHitReaction.PlayRate * PendingHitReaction.Montage->RateScale >= PendingHitReaction.Montage->GetPlayLength())
    {
        PendingHitReaction = FSelectedCharacterReaction();
        return;
    }
    // Wait for the matching life-state update if the RPC arrived before component replication.
    if (Revision < PendingHitReaction.LifeStateRevision || !Anim)
        return;
    if (VitalsComponent->GetLifeState() == ECharacterLifeState::Alive)
        Anim->PlayHitReaction(PendingHitReaction, FMath::Max(0.0, Elapsed));
    PendingHitReaction = FSelectedCharacterReaction();
}

FSelectedCharacterReaction AFirstPersonCharacter::GetSelectedCollapseReaction() const
{
    return BodyReaction.Selection;
}

const UThirdPersonAnimInstance* AFirstPersonCharacter::GetReactionConfiguration() const
{
    UClass* AnimClass = GetMesh() ? GetMesh()->GetAnimClass() : nullptr;
    return AnimClass ? Cast<UThirdPersonAnimInstance>(AnimClass->GetDefaultObject()) : nullptr;
}

double AFirstPersonCharacter::GetReactionServerTime() const
{
    const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void AFirstPersonCharacter::MulticastHitReaction_Implementation(const FSelectedCharacterReaction& Reaction)
{
    if (Reaction.Sequence <= LastReceivedHitSequence)
        return;
    LastReceivedHitSequence = Reaction.Sequence;
    if (VitalsComponent && (Reaction.LifeStateRevision < VitalsComponent->GetLifeStateRevision() || (Reaction.LifeStateRevision == VitalsComponent->GetLifeStateRevision() && VitalsComponent->GetLifeState() != ECharacterLifeState::Alive)))
        return;
    OnReactionSelected.Broadcast(Reaction);
    if (GetNetMode() == NM_DedicatedServer)
        return;
    PendingHitReaction = Reaction;
    TryPlayPendingHitReaction();
}

void AFirstPersonCharacter::ServerBeginFire_Implementation()
{
    BeginFire();
}

void AFirstPersonCharacter::ServerEndFire_Implementation()
{
    EndFire();
}

void AFirstPersonCharacter::OnRep_CollapseReaction()
{
    if (SelectedCollapseReaction.Sequence > 0)
        OnReactionSelected.Broadcast(SelectedCollapseReaction);
}

//================================================
//====================STAMINA=====================
//================================================

float AFirstPersonCharacter::GetStamina() const
{
	if(VitalsComponent)
		return VitalsComponent->GetCurrentStamina();
	else
		return 0.0f;
}

float AFirstPersonCharacter::GetMaxStamina() const
{
	if(VitalsComponent)
		return VitalsComponent->GetMaxStamina();
	else
		return 0.0f;
}

float AFirstPersonCharacter::GetReserveStamina() const
{
	if (VitalsComponent)
		return VitalsComponent->GetReserveStamina();
	else
		return 0.0f;
}

//================================================
//=====================ENERGY=====================
//================================================

const float AFirstPersonCharacter::GetEnergyLevel() const
{
	return Energy;
}

const float AFirstPersonCharacter::GetHydrationLevel() const
{
	return Hydration;
}

//================================================
//==================TEMPERATURE===================
//================================================

const float AFirstPersonCharacter::GetTemperature() const
{
	return VitalsComponent->GetPlayerTemperature();;
}

//================================================
//=====================DEATH======================
//================================================

bool AFirstPersonCharacter::IsPlayerDead()
{
	return VitalsComponent && VitalsComponent->IsDead();
}

void AFirstPersonCharacter::Kill(const UDamageType* DamageType, AActor* DamageCauser, AController* DamageInstigator)
{
    if (VitalsComponent)
        VitalsComponent->Kill(DamageType, DamageCauser, DamageInstigator);
}

/* OnDeath() - Called once when Vitals transitions to Dead locally or through replication.
* this is the safe version of "Kill" where we can modify what happens to a character upon death
*
*
*/
void AFirstPersonCharacter::OnDeath(const FDeathInfo DeathInfo, AActor* DamageCauser, AController* DamageInstigator)
{

    LockBodyActions();

	/*if this was a player-controlled pawn - notify Character so it can provide an event*/
	if (IsPlayerControlled() && GetGameInstance())
		GetGameInstance()->GetSubsystem<UCharacterSubsystem>()->OnNotifiedOfPlayerDeath(GetFirstPersonController(), this, DamageCauser, DamageInstigator,DeathInfo.DamageType);

	//if (GetFirstPersonController() && GetNetMode() < NM_Client)
		//GetFirstPersonController()->EnterSpectatorMode();

	/*call the local blueprint event*/
	BP_OnDeath(DeathInfo, DamageCauser,DamageInstigator);
}

void AFirstPersonCharacter::Ragdoll()
{
    if (HasAuthority() && VitalsComponent && VitalsComponent->GetLifeState() != ECharacterLifeState::Alive)
    {
        BodyReaction.Phase = ECharacterBodyPhase::Ragdoll;
        BodyReaction.PhaseStartTime = GetReactionServerTime();
        OnRep_BodyReaction();
        ForceNetUpdate();
    }
}

void AFirstPersonCharacter::EnableCapsuleCollision()
{
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

void AFirstPersonCharacter::DisableCapsuleCollision()
{
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

//================================================
//===================INVENTORY====================
//================================================

bool AFirstPersonCharacter::HasItemEquipped()
{
	if (InventoryManager)
	{
		if (IsValid(InventoryManager->GetEquippedItem()))
			return true;
	}

	return false;
}

AInventoryItem* AFirstPersonCharacter::GetEquippedItem()
{
	if (IsValid(InventoryManager))
	{
		if(AInventoryItem* Item = InventoryManager->GetEquippedItem())
			return IsValid(Item) ? Item : nullptr;
	}

	return nullptr;
}

void AFirstPersonCharacter::ToggleInventory()
{
	if (InventoryManager)
	{
		if (InventoryManager->IsInventoryWidgetOpen())
			InventoryManager->CloseInventoryWidget();
		else
			InventoryManager->OpenInventoryWidget();
	}
}

float AFirstPersonCharacter::GetEncumbrance()
{
	return Encumbrance;
}

float AFirstPersonCharacter::GetMaxEncumbrance()
{
	return MaxEncumbrance;
}

void AFirstPersonCharacter::CreateInventoryPreview()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	FActorSpawnParameters SpawnParameters;

	if (!HasActorBegunPlay() || GetNetMode() == NM_DedicatedServer || !PlayerController || !PlayerController->IsLocalPlayerController() || IsValid(InventoryPreviewPawn) || !InventoryPreviewPawnClass || !GetMesh())
		return;

	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.bDeferConstruction = true;
	SpawnParameters.ObjectFlags |= RF_Transient;
	InventoryPreviewPawn = GetWorld()->SpawnActor<ACharacterPreviewPawn>(InventoryPreviewPawnClass, GetActorTransform(), SpawnParameters);
	if (!IsValid(InventoryPreviewPawn))
		return;

	InventoryPreviewPawn->SetReplicates(false);
	InventoryPreviewPawn->SetActorEnableCollision(false);
	InventoryPreviewPawn->SetActorHiddenInGame(true);
	InventoryPreviewPawn->FinishSpawning(GetActorTransform());
	if (!IsValid(InventoryPreviewPawn) || !IsValid(InventoryPreviewPawn->Mesh))
	{
		DestroyInventoryPreview();
		return;
	}

	InventoryPreviewPawn->SetReplicates(false);
	InventoryPreviewPawn->SetActorEnableCollision(false);
	InventoryPreviewPawn->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	InventoryPreviewMesh = InventoryPreviewPawn->Mesh;
	InventoryPreviewMesh->SetSimulatePhysics(false);
	InventoryPreviewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InventoryPreviewMesh->SetGenerateOverlapEvents(false);
	InventoryPreviewMesh->SetOwnerNoSee(false);
	InventoryPreviewMesh->SetOnlyOwnerSee(true);
	InventoryPreviewMesh->SetVisibleInSceneCaptureOnly(true);
	InventoryPreviewMesh->SetCastShadow(false);
	InventoryPreviewMesh->SetLightingChannels(false, false, true);
	InventoryPreviewMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	/*Owned by the player character for owner-only rendering, attached to the preview for positioning.*/
	InventoryCaptureComponent = NewObject<UInventoryCaptureComponent>(this, NAME_None, RF_Transient);
	InventoryCaptureComponent->SetupAttachment(InventoryPreviewMesh);
	InventoryCaptureComponent->SetRelativeTransform(InventoryPreviewCameraTransform);
	InventoryCaptureComponent->FOVAngle = InventoryPreviewCameraFOV;
	InventoryCaptureComponent->TextureTarget = InventoryPreviewRenderTarget;
	InventoryCaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	InventoryCaptureComponent->bCaptureEveryFrame = false;
	InventoryCaptureComponent->bCaptureOnMovement = false;
	InventoryCaptureComponent->ShowOnlyComponent(InventoryPreviewMesh);
	InventoryCaptureComponent->RegisterComponent();

	InventoryPreviewLight = NewObject<URectLightComponent>(this, NAME_None, RF_Transient);
	InventoryPreviewLight->SetupAttachment(InventoryCaptureComponent);
	InventoryPreviewLight->SetRelativeTransform(InventoryPreviewLightTransform);
	InventoryPreviewLight->SetMobility(EComponentMobility::Movable);
	InventoryPreviewLight->SetIntensityUnits(ELightUnits::Unitless);
	InventoryPreviewLight->SetIntensity(2500.0f);
	InventoryPreviewLight->SetAttenuationRadius(300.0f);
	InventoryPreviewLight->SetSourceWidth(64.0f);
	InventoryPreviewLight->SetSourceHeight(120.0f);
	InventoryPreviewLight->SetBarnDoorAngle(32.4f);
	InventoryPreviewLight->SetBarnDoorLength(20.0f);
	InventoryPreviewLight->SetCastShadows(false);
	InventoryPreviewLight->SetLightingChannels(false, false, true);
	InventoryPreviewLight->SetVisibility(false);
	InventoryPreviewLight->RegisterComponent();

	RefreshInventoryPreview();
	HideInventoryPreview();
	if (InventoryManager && InventoryManager->IsInventoryWidgetOpen())
		ShowInventoryPreview();
}

void AFirstPersonCharacter::DestroyInventoryPreview()
{
	HideInventoryPreview();
	if (InventoryCaptureComponent && InventoryPreviewMesh)
		InventoryCaptureComponent->RemoveShowOnlyComponent(InventoryPreviewMesh);

	if (IsValid(InventoryPreviewLight))
		InventoryPreviewLight->DestroyComponent();

	if (IsValid(InventoryCaptureComponent))
		InventoryCaptureComponent->DestroyComponent();

	if (IsValid(InventoryPreviewPawn))
		InventoryPreviewPawn->Destroy();

	InventoryPreviewLight = nullptr;
	InventoryCaptureComponent = nullptr;
	InventoryPreviewMesh = nullptr;
	InventoryPreviewPawn = nullptr;
}

void AFirstPersonCharacter::RefreshInventoryPreview()
{
	USkeletalMeshComponent* SourceMesh = GetMesh();

	if (!IsValid(InventoryPreviewPawn) || !IsValid(InventoryPreviewMesh) || !SourceMesh)
		return;

	InventoryPreviewPawn->SetActorRelativeTransform(SourceMesh->GetRelativeTransform() * InventoryPreviewTransform);
	InventoryPreviewMesh->SetSkeletalMesh(SourceMesh->GetSkeletalMeshAsset());
	InventoryPreviewMesh->EmptyOverrideMaterials();
	for (int32 MaterialIndex = 0; MaterialIndex < SourceMesh->GetNumMaterials(); ++MaterialIndex)
		InventoryPreviewMesh->SetMaterial(MaterialIndex, SourceMesh->GetMaterial(MaterialIndex));
	InventoryPreviewPawn->SyncEquipmentAttachments(this, InventoryCaptureComponent);

	if (IsValid(InventoryPreviewLight))
	{
		const FBoxSphereBounds PreviewBounds = InventoryPreviewMesh->CalcBounds(InventoryPreviewMesh->GetComponentTransform());
		const FVector LightToPreview = PreviewBounds.Origin - InventoryPreviewLight->GetComponentLocation();
		const float RequiredLightRadius = LightToPreview.Size() + PreviewBounds.SphereRadius;

		/*Cover the preview at the configured camera distance without overriding the relative light transform.*/
		InventoryPreviewLight->SetAttenuationRadius(FMath::Max(300.0f, RequiredLightRadius * 1.5f));
	}
}

void AFirstPersonCharacter::ShowInventoryPreview()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	if (!PlayerController || !PlayerController->IsLocalPlayerController() || !IsValid(InventoryPreviewPawn) || !IsValid(InventoryPreviewMesh))
		return;

	RefreshInventoryPreview();
	bInventoryPreviewVisible = true;
	UpdateInventoryPreviewCamera(0.0f);
	InventoryPreviewPawn->SetActorHiddenInGame(false);
	InventoryPreviewMesh->SetVisibility(true);
	InventoryPreviewMesh->SetComponentTickEnabled(true);
	if (InventoryPreviewLight)
		InventoryPreviewLight->SetVisibility(true);

	if (InventoryCaptureComponent)
	{
		InventoryCaptureComponent->bCaptureEveryFrame = true;
		InventoryCaptureComponent->SetComponentTickEnabled(true);
	}
}

void AFirstPersonCharacter::HideInventoryPreview()
{
	bInventoryPreviewVisible = false;
	if (IsValid(InventoryPreviewPawn))
		InventoryPreviewPawn->ClearEquipmentAttachments(InventoryCaptureComponent);
	InventoryPreviewTargetZoom = InventoryPreviewZoom;
	if (InventoryCaptureComponent)
	{
		InventoryCaptureComponent->bCaptureEveryFrame = false;
		InventoryCaptureComponent->bCaptureOnMovement = false;
		InventoryCaptureComponent->SetComponentTickEnabled(false);
	}

	if (IsValid(InventoryPreviewPawn))
		InventoryPreviewPawn->SetActorHiddenInGame(true);

	if (IsValid(InventoryPreviewMesh))
		InventoryPreviewMesh->SetComponentTickEnabled(false);

	if (IsValid(InventoryPreviewLight))
		InventoryPreviewLight->SetVisibility(false);
}

void AFirstPersonCharacter::RotateInventoryPreview(float DeltaDegrees)
{
	if (!bInventoryPreviewVisible || !FMath::IsFinite(DeltaDegrees))
		return;

	InventoryPreviewYaw = FMath::UnwindDegrees(InventoryPreviewYaw + DeltaDegrees);
	UpdateInventoryPreviewCamera(0.0f);
}

void AFirstPersonCharacter::ZoomInventoryPreview(float WheelDelta)
{
	if (!bInventoryPreviewVisible || !FMath::IsFinite(WheelDelta))
		return;

	InventoryPreviewTargetZoom = FMath::Clamp(InventoryPreviewTargetZoom + WheelDelta * InventoryPreviewZoomStep, 0.0f, 1.0f);
}

void AFirstPersonCharacter::UpdateInventoryPreviewCamera(float DeltaTime)
{
	if (!bInventoryPreviewVisible || !IsValid(InventoryCaptureComponent) || !IsValid(InventoryPreviewMesh))
		return;

	const FVector BasePosition = InventoryPreviewCameraTransform.GetLocation();
	const FVector BaseForward = InventoryPreviewCameraTransform.GetRotation().GetForwardVector();
	const float BaseDistance = FMath::Max(1.0f, BasePosition.Size2D() / FMath::Max(BaseForward.Size2D(), 0.01f));
	const FVector BaseFocus = BasePosition + BaseForward * BaseDistance;
	const FBoxSphereBounds LocalBounds = InventoryPreviewMesh->CalcBounds(FTransform::Identity);
	FVector FaceFocus = LocalBounds.Origin + FVector(0.0f, 0.0f, LocalBounds.BoxExtent.Z * 0.85f);
	FVector Focus;
	FVector CameraOffset;
	float Distance;

	if (InventoryPreviewMesh->DoesSocketExist(InventoryPreviewHeadSocket))
		FaceFocus = InventoryPreviewMesh->GetSocketTransform(InventoryPreviewHeadSocket, RTS_Component).GetLocation();

	FaceFocus += InventoryPreviewFaceOffset;
	InventoryPreviewZoom = FMath::FInterpTo(InventoryPreviewZoom, InventoryPreviewTargetZoom, DeltaTime, InventoryPreviewZoomSpeed);
	Focus = FMath::Lerp(BaseFocus, FaceFocus, InventoryPreviewZoom);
	Distance = FMath::Lerp(BaseDistance, FMath::Clamp(InventoryPreviewCloseDistance, 30.0f, FMath::Max(30.0f, BaseDistance)), InventoryPreviewZoom);
	CameraOffset = (-BaseForward * Distance).RotateAngleAxis(InventoryPreviewYaw, FVector::UpVector);
	InventoryCaptureComponent->SetRelativeLocationAndRotation(Focus + CameraOffset, (-CameraOffset).Rotation());
}

//================================================
//===================EQUIPMENT====================
//================================================

UInventoryAttachmentComponent* AFirstPersonCharacter::GetEquipmentSlot(TSubclassOf<AInventoryItem> ItemType)
{
    return InventoryManager ? InventoryManager->GetEquipmentSlotByClass(ItemType) : nullptr;
}

UInventoryAttachmentComponent* AFirstPersonCharacter::GetEquipmentSlotByID(FName EquipmentID)
{
    return InventoryManager ? InventoryManager->GetEquipmentSlot(EquipmentID) : nullptr;
}

void AFirstPersonCharacter::OnInventoryManagerOpened()
{
	ShowInventoryPreview();
	/*hide the player hud*/
	if (FirstPersonView)
		FirstPersonView->HidePlayerHUD();

}

void AFirstPersonCharacter::OnInventoryManagerClosed()
{
	HideInventoryPreview();

	if (FirstPersonView)
		FirstPersonView->ShowPlayerHUD();
}

//================================================
//==================INTERACTIVES==================
//================================================

void AFirstPersonCharacter::BeginInteraction()
{
    if (!CanMove())
        return;
    bInteractionPressUsedForFlashlight = TryToggleHeldFlashlight(true);
    if (!bInteractionPressUsedForFlashlight && GetInteractionsManager())
        GetInteractionsManager()->BeginInteractionPress();
}

void AFirstPersonCharacter::EndInteraction()
{
    if (!bInteractionPressUsedForFlashlight && GetInteractionsManager())
        GetInteractionsManager()->EndInteractionPress();
    bInteractionPressUsedForFlashlight = false;
}

void AFirstPersonCharacter::CycleInteractiveActions(const FInputActionValue& Value)
{
	const float ScrollValue = Value.Get<float>();

	if(FMath::IsNearlyZero(ScrollValue) || !GetInteractionsManager())
		return;

	if(ScrollValue > 0.0)
		GetInteractionsManager()->PreviousPendingAction();
	else
		GetInteractionsManager()->NextPendingAction();
}

void AFirstPersonCharacter::ToggleHeldFlashlight()
{
    TryToggleHeldFlashlight(false);
}

AFlashlight* AFirstPersonCharacter::GetHeldFlashlight() const
{
    if (!InventoryManager)
        return nullptr;
    for (EInventoryEquipmentSlotKind Kind : {EInventoryEquipmentSlotKind::MainHand, EInventoryEquipmentSlotKind::OffHand})
        for (UInventoryAttachmentComponent* Slot : InventoryManager->GetEquipmentSlots())
            if (IsValid(Slot) && Slot->Config.SlotKind == Kind)
                if (AFlashlight* Flashlight = Cast<AFlashlight>(Slot->GetAttachedItem()))
                    if (Flashlight->GetHoldingCharacter() == this)
                        return Flashlight;
    return nullptr;
}

bool AFirstPersonCharacter::TryToggleHeldFlashlight(bool bRequireNoFocus)
{
    AFlashlight* Flashlight = GetHeldFlashlight();

    if (!CanMove() || !Flashlight || (bRequireNoFocus && GetInteractionsManager() && IsValid(GetInteractionsManager()->GetFocusedInteractive())))
        return false;
    if (HasAuthority())
        return Flashlight->ToggleFlashlight(this);
    if (!IsLocallyControlled())
        return false;
    ServerToggleHeldFlashlight(Flashlight, bRequireNoFocus);
    return true;
}

void AFirstPersonCharacter::ServerToggleHeldFlashlight_Implementation(AFlashlight* ExpectedFlashlight, bool bRequireNoFocus)
{
    if (IsValid(ExpectedFlashlight) && ExpectedFlashlight == GetHeldFlashlight())
        TryToggleHeldFlashlight(bRequireNoFocus);
}

void AFirstPersonCharacter::ReleaseFlashlightInput()
{
    if (FlashlightInputSubsystem.IsValid() && FlashlightInputMapping)
        FlashlightInputSubsystem->RemoveMappingContext(FlashlightInputMapping);
    FlashlightInputSubsystem.Reset();
}

//================================================
//====================ATTACKS=====================
//================================================

void AFirstPersonCharacter::Attack(UAttackAsset* Attack)
{
	if(!Attack)
		return;

	if (UCombatSubsystem* CSS = GetWorld()->GetSubsystem<UCombatSubsystem>())
	{
		CSS->InitiateAttack(Attack,this);
	}
}

bool AFirstPersonCharacter::CanPerformAttack(UAttackAsset* Attack)
{
	return false;
}

void AFirstPersonCharacter::PerformAttacK(UAttackAsset* Attack)
{

}

//================================================
//====================WEAPONS=====================
//================================================

void AFirstPersonCharacter::BeginFire()
{
    if (!CanMove())
        return;
    if (!HasAuthority())
    {
        if (IsLocallyControlled())
            ServerBeginFire();
        return;
    }
    if (InventoryManager)
    {
        if (AFirearm* Firearm = Cast<AFirearm>(InventoryManager->GetEquippedItem()))
            Firearm->BeginFire();
    }
}

void AFirstPersonCharacter::EndFire()
{
    if (!HasAuthority())
    {
        if (IsLocallyControlled())
            ServerEndFire();
        return;
    }
    if (InventoryManager)
    {
        if (AFirearm* Firearm = Cast<AFirearm>(InventoryManager->GetEquippedItem()))
            Firearm->EndFire();
    }
}

bool AFirstPersonCharacter::HasWeaponEquipped()
{
	if (InventoryManager)
	{
		if (AActor* InHand = InventoryManager->GetEquippedItem())
		{
			if (InHand->IsA<AWeapon>())
				return true;
		}
	}

	return false;
}

//================================================
//===================ANIMATIONS===================
//================================================

UThirdPersonAnimInstance* AFirstPersonCharacter::GetThirdPersonAnimBlueprint()
{
	if (GetMesh() == nullptr)
		return nullptr;

	return Cast<UThirdPersonAnimInstance>(GetMesh()->GetAnimInstance());
}

//================================================
//====================MOVEMENT====================
//================================================

void AFirstPersonCharacter::MoveForward(const FInputActionValue& Value)
{
	if (!CanMove())
		return;

	/*initialize*/
	float inputValue = Value.Get<float>();

	/*safety check*/
	if (inputValue == 0.0f || GetCharacterMovement() == NULL)
		return;

	FVector inputVector = GetActorForwardVector() * inputValue;

	GetCharacterMovement()->AddInputVector(inputVector);
}

void AFirstPersonCharacter::MoveRight(const FInputActionValue& Value)
{
	if (!CanMove())
		return;

	/*initialization*/
	float inputValue = Value.Get<float>();

	/*safety check*/
	if (inputValue == 0.0f || GetCharacterMovement() == nullptr)
		return;

	FVector inputVector = GetActorRightVector() * inputValue;

	GetCharacterMovement()->AddInputVector(inputVector);
}

bool AFirstPersonCharacter::IsStrafing() const
{
	return !FMath::IsNearlyZero(GetStrafeDirection(), 0.05f);
}

float AFirstPersonCharacter::GetStrafeDirection() const
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();

	if (!Movement)
		return 0.0f;

	const FVector Acceleration = Movement->GetCurrentAcceleration();

	if (Acceleration.IsNearlyZero())
		return 0.0f;

	const FVector HorizontalAcceleration(Acceleration.X, Acceleration.Y, 0.0f);

	if (HorizontalAcceleration.IsNearlyZero())
		return 0.0f;

	const FVector ForwardDirection = GetActorForwardVector().GetSafeNormal2D();
	const FVector RightDirection = GetActorRightVector().GetSafeNormal2D();

	const FVector InputDirection = HorizontalAcceleration.GetSafeNormal();

	const float ForwardAmount =
		FVector::DotProduct(InputDirection, ForwardDirection);

	const float StrafeAmount =
		FVector::DotProduct(InputDirection, RightDirection);


	constexpr float DirectionTolerance = 0.05f;

	/*no meaningful left/right input*/
	if (FMath::Abs(StrafeAmount) <= DirectionTolerance)
		return 0.0f;


	/*get left/right sign*/
	const float StrafeDirection =
		FMath::Sign(StrafeAmount);


	/*
	 * If we're also moving meaningfully forward/backward,
	 * reduce the strafe lean to half strength.
	 */
	if (FMath::Abs(ForwardAmount) > DirectionTolerance)
	{
		return StrafeDirection * 0.5f;
	}


	/*pure strafe gets full strength*/
	return StrafeDirection;
}

void AFirstPersonCharacter::BeginLeanLeft()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->BeginLeanLeft();
}

void AFirstPersonCharacter::EndLeanLeft()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->EndLeanLeft();
}

void AFirstPersonCharacter::BeginLeanRight()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->BeginLeanRight();
}

void AFirstPersonCharacter::EndLeanRight()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->EndLeanRight();
}

bool AFirstPersonCharacter::IsLeaning() const
{
	return LeanState != ELeanState::None;
}

ELeanState AFirstPersonCharacter::GetLeanState() const
{
	return LeanState;
}

void AFirstPersonCharacter::SetLeanState(const ELeanState InLeanState)
{
	LeanState = InLeanState;
}

void AFirstPersonCharacter::OnRep_LeanState()
{
	if (UFirstPersonMovementComponent* Movement = GetCharacterMovement<UFirstPersonMovementComponent>())
	{
		Movement->bWantsToLeanLeft = LeanState == ELeanState::Left;
		Movement->bWantsToLeanRight = LeanState == ELeanState::Right;
	}
}

void AFirstPersonCharacter::ToggleCrouch()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->ToggleCrouch();
}

bool AFirstPersonCharacter::IsProne() const
{
	return bIsProne;
}

void AFirstPersonCharacter::SetIsProne(const bool bInIsProne)
{
	bIsProne = bInIsProne;
}

void AFirstPersonCharacter::ToggleProne()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->ToggleProne();
}

void AFirstPersonCharacter::OnRep_IsProne()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->bWantsToProne = bIsProne;
}

bool AFirstPersonCharacter::CanMove()
{
	if (BodyReaction.Phase != ECharacterBodyPhase::Active || (VitalsComponent && VitalsComponent->GetLifeState() != ECharacterLifeState::Alive))
		return false;


	return true;
}

void AFirstPersonCharacter::BeginSprint()
{
	//GetCharacterMovement<UFirstPersonMovementComponent>()->ToggleSprintingFlag(true);
	GetCharacterMovement<UFirstPersonMovementComponent>()->BeginSprint();
}

void AFirstPersonCharacter::EndSprint()
{
	//GetCharacterMovement<UFirstPersonMovementComponent>()->ToggleSprintingFlag(false);
	GetCharacterMovement<UFirstPersonMovementComponent>()->EndSprint();
}

void AFirstPersonCharacter::BeginSlowWalk()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->BeginSlowWalk();
}

void AFirstPersonCharacter::EndSlowWalk()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->EndSlowWalk();
}

void AFirstPersonCharacter::SetIsSlowWalking(const bool bInIsSlowWalking)
{
	bIsSlowWalking = bInIsSlowWalking;
}

void AFirstPersonCharacter::OnRep_IsSlowWalking()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->bWantsToSlowWalk = bIsSlowWalking;
}

bool AFirstPersonCharacter::IsSprinting() const
{
	return bIsSprinting;
}

void AFirstPersonCharacter::SetIsSprinting(const bool bInIsSprinting)
{
	bIsSprinting = bInIsSprinting;
}

void AFirstPersonCharacter::OnRep_IsSprinting()
{
	GetCharacterMovement<UFirstPersonMovementComponent>()->bWantsToSprint = bIsSprinting;
}

void AFirstPersonCharacter::Jump()
{
	if (VitalsComponent)
	{
		float JumpStaminaCost = VitalsComponent->GetStaminaCostForJump();
		float CurrentStamina = VitalsComponent->GetCurrentStamina();

		/*block the jump if it's too much*/
		if(JumpStaminaCost > CurrentStamina)
			return;
	}

	Super::Jump();
}

void AFirstPersonCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();

	if (VitalsComponent)
	{
		float JumpStaminaCost = VitalsComponent->GetStaminaCostForJump();

		VitalsComponent->ConsumeStamina(JumpStaminaCost);
	}
}

void AFirstPersonCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	/*initiation*/
	const float ImpactSpeed = FMath::Max(0.0f, -FVector::DotProduct(GetVelocity(), Hit.ImpactNormal));




	float FallDamage = CalculateFallDamage(Hit);

	if (FallDamage > 0.0f)
	{
		UGameplayStatics::ApplyDamage(this, FallDamage,GetController(),this,UDamageType_FallDamage::StaticClass());
		GetFirstPersonView()->PlayFallDamageCameraAnimation();

		/*apply stamina cost*/
		if (VitalsComponent)
			VitalsComponent->ConsumeStamina(VitalsComponent->GetStaminaCostForDamagingLanding());
	}
	else
	{
		/*play an animation if we've hit hard enough*/
		if (ImpactSpeed >= MinLandingCameraImpactSpeed)
		{
			GetFirstPersonView()->PlayLandedCameraAnimation();

			/*apply stamina cost*/
			if(VitalsComponent)
				VitalsComponent->ConsumeStamina(VitalsComponent->GetStaminaCostForSoftLanding());
		}

	}
}

bool AFirstPersonCharacter::IsFalling() const
{
	if(GetCharacterMovement())
		return GetCharacterMovement()->IsFalling();
	else
		return false;
}

//================================================
//======================VIEW======================
//================================================

void AFirstPersonCharacter::PitchView(const FInputActionValue& Value)
{
	if (!CanMoveCamera())
		return;

	/*initialize*/
	float inputValue = Value.Get<float>();

	/*sensitivity hack*/
	inputValue *= 1.0f;

	if (inputValue == 0.0f || GetFirstPersonView() == nullptr)
		return;

	GetFirstPersonView()->PitchView(inputValue);
}

void AFirstPersonCharacter::RotateView(const FInputActionValue& Value)
{
	if (!CanMoveCamera())
		return;


	/*initialize*/
	float inputValue = Value.Get<float>();

	/*sensitivity hack*/
	inputValue *= 1.0f;

	if (inputValue == 0.0f || GetFirstPersonView() == nullptr)
		return;

	GetFirstPersonView()->RotateView(inputValue);
}

void AFirstPersonCharacter::ZoomVisionIn()
{
	if (GetFirstPersonView())
		GetFirstPersonView()->ZoomInVision();
}

void AFirstPersonCharacter::ZoomVisionOut()
{
	if (GetFirstPersonView())
		GetFirstPersonView()->ZoomOutVision();
}

bool AFirstPersonCharacter::CanMoveCamera()
{
	if (BodyReaction.Phase != ECharacterBodyPhase::Active || (VitalsComponent && VitalsComponent->GetLifeState() != ECharacterLifeState::Alive))
		return false;

	return true;
}

void AFirstPersonCharacter::BeginFreeLook()
{
	if (UFirstPersonViewComponent* FPV = GetFirstPersonView())
		FPV->EnableFreeLook();
}

void AFirstPersonCharacter::EndFreeLook()
{
	if (UFirstPersonViewComponent* FPV = GetFirstPersonView())
		FPV->DisableFreeLook();
}

float AFirstPersonCharacter::GetDesiredEyeHeight() const
{
	if (IsCrouched())
		return CrouchedEyeHeight;
	if (IsProne())
		return ProneEyeHeight;

	return BaseEyeHeight;
}

//================================================
//===================CONTROLLER===================
//================================================

AFirstPersonPlayerController* AFirstPersonCharacter::GetFirstPersonController()
{
	return Cast<AFirstPersonPlayerController>(GetController());
}

//================================================
//=======================AI=======================
//================================================

UBehaviorComponent* AFirstPersonCharacter::GetBehaviorComponent()
{
	return BehaviorComponent;
}

USensesComponent* AFirstPersonCharacter::GetSensesComponent()
{
	return SensesComponent;
}
