// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Components/Entries/InventoryAttachmentCompEntry.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Components/InventoryManagerComponent.h"
#include "GameFramework/Pawn.h"
#include "Inventory/InventoryItem.h"
#include "Subsystems/InventorySubsystem.h"
#include "Engine/World.h"
#include "UI/InventoryDropHelpers.h"
#include "UI/InventoryDragHelpers.h"

void UInventoryAttachmentCompEntry::NativeOnInitialized()
{
    RefreshAttachmentComponent();
    Super::NativeOnInitialized();
}

void UInventoryAttachmentCompEntry::NativeConstruct()
{
    if (bAutoInitialize && !bUsesListItemBinding && !IsValid(AttachmentComponent))
        RefreshAttachmentComponent();

    Super::NativeConstruct();
    InventoryDropHelpers::EnableEquipmentDropTarget(this);
    InventoryDragHelpers::BindEquipmentButton(this);
}

void UInventoryAttachmentCompEntry::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    // Stop searching once bound; list entries are assigned by their list instead.
    if (bAutoInitialize && !bUsesListItemBinding && !IsValid(AttachmentComponent))
        RefreshAttachmentComponent();

    Super::NativeTick(MyGeometry, InDeltaTime);
}

FReply UInventoryAttachmentCompEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    return InventoryDragHelpers::Detect(this, AttachmentComponent, InMouseEvent);
}

void UInventoryAttachmentCompEntry::SelectEquipmentOnClick()
{
    APawn* Pawn = GetOwningPlayerPawn();
    UInventoryManagerComponent* Manager = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    if (IsValid(Manager) && IsValid(AttachmentComponent) && AttachmentComponent->InventoryManager == Manager && Manager->EquipmentSlots.Contains(AttachmentComponent) && Subsystem)
        Subsystem->SetSelectedEquipmentSlot(AttachmentComponent);
}

void UInventoryAttachmentCompEntry::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
    InventoryDragHelpers::Create(this, AttachmentComponent, OutOperation);
}

bool UInventoryAttachmentCompEntry::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    return InventoryDropHelpers::Equip(this, AttachmentComponent, InOperation);
}

void UInventoryAttachmentCompEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    UInventoryAttachmentComponent* NewAttachment = Cast<UInventoryAttachmentComponent>(ListItemObject);

    bUsesListItemBinding = true;
    SetAttachmentComponent(IsValid(NewAttachment) ? NewAttachment : nullptr);
    Execute_OnListItemObjectSet(this, ListItemObject);
}

bool UInventoryAttachmentCompEntry::RefreshAttachmentComponent()
{
    if (!bAutoInitialize || bUsesListItemBinding)
        return false;

    APawn* Pawn = GetOwningPlayerPawn();
    UInventoryManagerComponent* Inventory = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    UInventoryAttachmentComponent* MatchingAttachment = nullptr;

    if (!IsValid(Inventory))
        return false;

    if (!AttachmentID.IsNone())
        MatchingAttachment = Inventory->GetEquipmentSlot(AttachmentID);
    else if (ItemType)
        MatchingAttachment = Inventory->GetEquipmentSlotByClass(ItemType);

    if (!IsValid(MatchingAttachment))
        return false;

    SetAttachmentComponent(MatchingAttachment);
    return true;
}

void UInventoryAttachmentCompEntry::SetAttachmentComponent(UInventoryAttachmentComponent* NewAttachment)
{
    if (AttachmentComponent == NewAttachment)
        return;

    AttachmentComponent = NewAttachment;
    OnAttachmentComponentChanged();
}

bool UInventoryAttachmentCompEntry::HasValidAttachedItem() const
{
    if (!IsValid(AttachmentComponent))
        return false;

    return AttachmentComponent->IsItemEquipped();
}

bool UInventoryAttachmentCompEntry::IsSelectedEquipmentSlot() const
{
    UWorld* World = GetWorld();
    UInventorySubsystem* Subsystem = World ? World->GetSubsystem<UInventorySubsystem>() : nullptr;

    return IsValid(AttachmentComponent) && IsValid(Subsystem) && Subsystem->GetSelectedEquipmentSlot() == AttachmentComponent;
}

void UInventoryAttachmentCompEntry::OnAttachmentComponentChanged()
{
    BP_OnAttachmentComponentChanged();
}

//================ DRAG UTILITIES ================

bool UInventoryAttachmentCompEntry::IsDraggingInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggingInventoryItem();
}

AInventoryItem* UInventoryAttachmentCompEntry::GetDraggedInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetDraggedInventoryItem() : nullptr;
}

UDragDropOperation* UInventoryAttachmentCompEntry::GetInventoryDragOperation() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetInventoryDragOperation() : nullptr;
}

bool UInventoryAttachmentCompEntry::IsDraggedItemCompatibleWithInventory(UInventoryManagerComponent* Inventory) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(Inventory);
}

bool UInventoryAttachmentCompEntry::IsDraggedItemCompatibleWithSelectedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithSelectedInventory();
}
