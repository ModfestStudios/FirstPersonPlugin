// Copyright (c) Modfest Studios
#include "Components/InventoryAttachmentComponent.h"
#include "Components/InventoryManagerComponent.h"
#include "Components/InventoryItemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Inventory/InventoryItem.h"
#include "Components/SceneComponent.h"
#include "Net/UnrealNetwork.h"
#include "Subsystems/InventorySubsystem.h"
#include "Engine/World.h"

UInventoryAttachmentComponent::UInventoryAttachmentComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UInventoryAttachmentComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UInventoryAttachmentComponent, Config);
    DOREPLIFETIME(UInventoryAttachmentComponent, InventoryManager);
    DOREPLIFETIME(UInventoryAttachmentComponent, AttachedItem);
}

AInventoryItem* UInventoryAttachmentComponent::GetAttachedItem() const { return AttachedItem; }

UInventoryManagerComponent* UInventoryAttachmentComponent::GetAttachedInventoryManager() const
{
    return IsValid(AttachedItem) ? AttachedItem->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
}

bool UInventoryAttachmentComponent::IsItemEquipped() const { return IsValid(AttachedItem); }

bool UInventoryAttachmentComponent::CanAcceptItem(const AInventoryItem* Item) const
{
    return !IsItemEquipped() && AcceptsItemClass(Item);
}

bool UInventoryAttachmentComponent::AcceptsItemClass(const AInventoryItem* Item) const
{
    if (!IsValid(Item))
        return false;
    if (Config.AcceptedItemClass && !Item->IsA(Config.AcceptedItemClass))
        return false;
    if (Config.AcceptedItemInterface && !Item->GetClass()->ImplementsInterface(Config.AcceptedItemInterface))
        return false;
    // Specialized slots need at least one filter; unfiltered hands accept any item.
    return Config.AcceptedItemClass || Config.AcceptedItemInterface || Config.SlotKind != EInventoryEquipmentSlotKind::Equipment;
}

void UInventoryAttachmentComponent::ApplyAttachment()
{
    USceneComponent* Target = GetAttachmentTarget();
    UInventoryItemComponent* ItemComponent = IsValid(AttachedItem) ? AttachedItem->GetItemComponent() : nullptr;

    if (!IsValid(AttachedItem) || !IsValid(Target))
        return;

    const FName Socket = Config.bAttachToSocket && Target->DoesSocketExist(Config.AttachmentSocket) ? Config.AttachmentSocket : NAME_None;
    const FTransform ItemOffset = IsValid(ItemComponent) ? ItemComponent->AttachmentOffset : FTransform::Identity;

    if (AttachedItem->AttachToComponent(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket))
        AttachedItem->SetActorRelativeTransform(ItemOffset * Config.AttachmentTransform);
}

USceneComponent* UInventoryAttachmentComponent::GetAttachmentTarget() const
{
    TArray<USceneComponent*> Components;
    ACharacter* Character = Cast<ACharacter>(GetOwner());

    if (!GetOwner())
        return nullptr;

    GetOwner()->GetComponents(Components);
    // Explicit component selection takes precedence; disabling sockets retains component attachment.
    if (!Config.AttachmentComponentName.IsNone())
    {
        for (USceneComponent* Component : Components)
            if (Component->GetFName() == Config.AttachmentComponentName)
                return Component;
        return GetOwner()->GetRootComponent();
    }
    if (!Config.bAttachToSocket || Config.AttachmentSocket.IsNone())
        return GetOwner()->GetRootComponent();
    // Prefer the character's third-person mesh when multiple meshes have matching sockets.
    if (Character && Character->GetMesh() && Character->GetMesh()->DoesSocketExist(Config.AttachmentSocket))
        return Character->GetMesh();
    for (USceneComponent* Component : Components)
        if (Component->DoesSocketExist(Config.AttachmentSocket))
            return Component;
    return GetOwner()->GetRootComponent();
}

void UInventoryAttachmentComponent::OnRep_AttachedItem()
{
    ApplyAttachment();
    if (IsValid(InventoryManager))
        InventoryManager->OnInventoryUpdated.Broadcast();
    if (UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr)
        if (Subsystem->GetSelectedEquipmentSlot() == this)
            Subsystem->SetSelectedEquipmentSlot(this);
}

