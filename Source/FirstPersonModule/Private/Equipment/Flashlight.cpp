// Copyright (c) Modfest Studios
#include "Equipment/Flashlight.h"
#include "Characters/FirstPersonCharacter.h"
#include "Components/InventoryManagerComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Components/InventoryItemComponent.h"
#include "Components/VitalsComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Inventory/Items/Battery.h"
#include "Net/UnrealNetwork.h"

//=====LIFECYCLE=====
AFlashlight::AFlashlight(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    FInventoryEquipmentSlotConfig BatterySlot;

    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    Mesh = ObjectInitializer.CreateDefaultSubobject<USkeletalMeshComponent>(this, TEXT("Mesh"));
    Mesh->SetupAttachment(GetRootComponent());
    Beam = ObjectInitializer.CreateDefaultSubobject<USpotLightComponent>(this, TEXT("FlashlightBeam"));
    Beam->SetupAttachment(GetRootComponent());
    Beam->SetMobility(EComponentMobility::Movable);
    Beam->SetIntensityUnits(ELightUnits::Lumens);
    Beam->SetIntensity(1200);
    Beam->SetAttenuationRadius(2500);
    Beam->SetInnerConeAngle(12);
    Beam->SetOuterConeAngle(25);
    Beam->SetRelativeLocation(FVector(15,0,0));
    Beam->SetVisibility(false);
    BatterySlot.SlotID = TEXT("Battery");
    BatterySlot.DisplayName = NSLOCTEXT("Flashlight", "BatterySlot", "Battery");
    BatterySlot.AcceptedItemClass = ABattery::StaticClass();
    InventoryManager->EquipmentSlotConfigs.Add(BatterySlot);
}

void AFlashlight::BeginPlay()
{
    Super::BeginPlay();
    UpdateFlashlightPresentation();
}

void AFlashlight::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority() && bFlashlightOn && !GetHoldingCharacter())
        TurnOff();
    UpdateFlashlightPresentation();
}

void AFlashlight::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFlashlight, bFlashlightOn);
}

//=====FLASHLIGHT=====
AFirstPersonCharacter* AFlashlight::GetHoldingCharacter() const
{
    UInventoryItemComponent* Item = FindComponentByClass<UInventoryItemComponent>();
    UInventoryAttachmentComponent* Slot = Item ? Item->GetAttachmentSlot() : nullptr;

    if (!Item || Item->GetItemPresence() != EItemPresence::Attached || Item->GetEquipState() != EEquipState::Equipped || !IsValid(Slot) || Slot->GetAttachedItem() != this || (Slot->Config.SlotKind != EInventoryEquipmentSlotKind::MainHand && Slot->Config.SlotKind != EInventoryEquipmentSlotKind::OffHand))
        return nullptr;
    return Cast<AFirstPersonCharacter>(Slot->GetOwner());
}

bool AFlashlight::ToggleFlashlight(AFirstPersonCharacter* User)
{
    if (!HasAuthority() || !IsValid(User) || GetHoldingCharacter() != User || User->GetBodyReactionPhase() != ECharacterBodyPhase::Active || !User->GetVitalsComponent() || User->GetVitalsComponent()->GetLifeState() != ECharacterLifeState::Alive)
        return false;
    bFlashlightOn = !bFlashlightOn;
    OnRep_FlashlightOn();
    ForceNetUpdate();
    return true;
}

UInventoryAttachmentComponent* AFlashlight::GetBatterySlot() const
{
    return InventoryManager ? InventoryManager->GetEquipmentSlot(TEXT("Battery")) : nullptr;
}

void AFlashlight::OnRep_FlashlightOn()
{
    UpdateFlashlightPresentation();
}

void AFlashlight::UpdateFlashlightPresentation()
{
    AFirstPersonCharacter* Character = GetHoldingCharacter();
    USkeletalMeshComponent* CharacterMesh = Character ? Character->GetMesh() : nullptr;

    if (Character && bUseTemporaryChestAttachment)
    {
        const bool bHasChest = CharacterMesh && CharacterMesh->DoesSocketExist(ChestSocket);
        USceneComponent* Parent = bHasChest ? CharacterMesh : Character->GetRootComponent();
        const FName Socket = bHasChest ? ChestSocket : NAME_None;
        const FVector ChestPosition = bHasChest ? CharacterMesh->GetSocketLocation(ChestSocket) : Character->GetActorLocation() + FVector(0,0,FallbackChestHeight);
        const FVector Position = ChestPosition + Character->GetActorQuat().RotateVector(ChestOffset);
        if (GetRootComponent()->GetAttachParent() != Parent || GetRootComponent()->GetAttachSocketName() != Socket)
            AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform, Socket);
        SetActorLocationAndRotation(Position, Character->GetBaseAimRotation().Quaternion() * HeldRotationOffset.Quaternion(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    Beam->SetVisibility(bFlashlightOn && Character && !IsHidden());
}

void AFlashlight::TurnOff()
{
    if (HasAuthority() && bFlashlightOn)
    {
        bFlashlightOn = false;
        ForceNetUpdate();
    }
    Beam->SetVisibility(false);
}

//=====INVENTORY LIFECYCLE=====
void AFlashlight::NativeOnItemStored(AActor* StorageActor)
{
    Super::NativeOnItemStored(StorageActor);
    TurnOff();
}

void AFlashlight::NativeOnEquippingCompleted(AFirstPersonCharacter* User, UInventoryItemComponent* Component, UInventoryManagerComponent* Manager)
{
    Super::NativeOnEquippingCompleted(User, Component, Manager);
    UpdateFlashlightPresentation();
}

void AFlashlight::NativeOnItemDropped(AActor* RejectingActor)
{
    Super::NativeOnItemDropped(RejectingActor);
    TurnOff();
}
