// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Components/Entries/InventoryEquipmentSlotEntry.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Subsystems/InventorySubsystem.h"
#include "Engine/World.h"
#include "UI/InventoryDropHelpers.h"
#include "UI/InventoryDragHelpers.h"

#include "Characters/FirstPersonCharacter.h"

/*inventory*/
#include "Components/InventoryManagerComponent.h"
#include "Components/PlayerInventoryManagerComponent.h"

/*utilities*/
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InputCoreTypes.h"
#include "GameFramework/InputSettings.h"

bool UInventoryAttachmentComponentEntry::IsItemEquipped()
{
    if (!EquipmentSlot)
        return false;
    else
        return EquipmentSlot->IsItemEquipped();
}

bool UInventoryAttachmentComponentEntry::IsSelectedEquipmentSlot() const
{
    UWorld* World = GetWorld();
    UInventorySubsystem* Subsystem = World ? World->GetSubsystem<UInventorySubsystem>() : nullptr;

    return IsValid(EquipmentSlot) && IsValid(Subsystem) && Subsystem->GetSelectedEquipmentSlot() == EquipmentSlot;
}

UInventoryAttachmentComponent* UInventoryAttachmentComponentEntry::GetEquipmentSlot()
{
    return EquipmentSlot;
}

void UInventoryAttachmentComponentEntry::SetEquipmentSlot(UInventoryAttachmentComponent* NewEquipmentSlot)
{
    EquipmentSlot = NewEquipmentSlot;

}

void UInventoryAttachmentComponentEntry::NativeOnInitialized()
{
    /*auto-*/
    if (bAutoInitializeSlot && !EquipmentSlotID.IsNone())
    {
        /*if a first person character*/
        if (AFirstPersonCharacter* Char = GetOwningPlayerPawn<AFirstPersonCharacter>())
        {
            EquipmentSlot = Char->GetInventoryManager()->GetEquipmentSlot(EquipmentSlotID);
        }
    }

    Super::NativeOnInitialized();
}

void UInventoryAttachmentComponentEntry::NativeConstruct()
{
    Super::NativeConstruct();
    InventoryDropHelpers::EnableEquipmentDropTarget(this);
    InventoryDragHelpers::BindEquipmentButton(this);
}

FReply UInventoryAttachmentComponentEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    return InventoryDragHelpers::Detect(this, EquipmentSlot, InMouseEvent);
}

void UInventoryAttachmentComponentEntry::SelectEquipmentOnClick()
{
    APawn* Pawn = GetOwningPlayerPawn();
    UInventoryManagerComponent* Manager = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    if (IsValid(Manager) && IsValid(EquipmentSlot) && EquipmentSlot->InventoryManager == Manager && Manager->EquipmentSlots.Contains(EquipmentSlot) && Subsystem)
        Subsystem->SetSelectedEquipmentSlot(EquipmentSlot);
}

void UInventoryAttachmentComponentEntry::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
    InventoryDragHelpers::Create(this, EquipmentSlot, OutOperation);
}

bool UInventoryAttachmentComponentEntry::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    return InventoryDropHelpers::Equip(this, EquipmentSlot, InOperation);
}

void UInventoryAttachmentComponentEntry::NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
}

void UInventoryAttachmentComponentEntry::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
}

void UInventoryAttachmentComponentEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    if (ListItemObject->IsA<UInventoryAttachmentComponent>())
        SetEquipmentSlot(Cast<UInventoryAttachmentComponent>(ListItemObject));

    Execute_OnListItemObjectSet(Cast<UObject>(this), ListItemObject);
}

void UInventoryAttachmentComponentEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    Execute_BP_OnItemSelectionChanged(Cast<UObject>(this), bIsSelected);

}

//================ DRAG UTILITIES ================

bool UInventoryAttachmentComponentEntry::IsDraggingInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggingInventoryItem();
}

AInventoryItem* UInventoryAttachmentComponentEntry::GetDraggedInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetDraggedInventoryItem() : nullptr;
}

UDragDropOperation* UInventoryAttachmentComponentEntry::GetInventoryDragOperation() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetInventoryDragOperation() : nullptr;
}

bool UInventoryAttachmentComponentEntry::IsDraggedItemCompatibleWithInventory(UInventoryManagerComponent* Inventory) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(Inventory);
}

bool UInventoryAttachmentComponentEntry::IsDraggedItemCompatibleWithSelectedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithSelectedInventory();
}
