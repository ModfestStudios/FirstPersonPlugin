#pragma once

#include "Blueprint/DragDropOperation.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "Components/InventoryManagerComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Inventory/InventoryItemSlot.h"
#include "Inventory/InventoryItem.h"
#include "Components/Button.h"

namespace InventoryDropHelpers
{
inline void EnableEquipmentDropTarget(UUserWidget* Widget)
{
    // The legacy empty-slot binding disabled BTN_Slot, preventing drag/drop hit testing.
    if (UButton* Button = Cast<UButton>(Widget->GetWidgetFromName(TEXT("BTN_Slot"))))
    {
        Button->bIsEnabledDelegate.Unbind();
        Button->SetIsEnabled(true);
    }
}

inline bool Equip(UUserWidget* Widget, UInventoryAttachmentComponent* Target, UDragDropOperation* Operation)
{
    UInventoryItemSlot* Payload = IsValid(Operation) ? Cast<UInventoryItemSlot>(Operation->Payload) : nullptr;
    APawn* Pawn = Widget->GetOwningPlayerPawn();
    UInventoryManagerComponent* PlayerInventory = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    AInventoryItem* Item = IsValid(Payload) ? Payload->InventoryItem.Get() : nullptr;

    if (!IsValid(PlayerInventory) || !IsValid(Target) || !IsValid(Item))
        return false;
    return PlayerInventory->RequestEquipDraggedItem(Item, Target, Payload->GetOwner());
}

inline bool Store(UUserWidget* Widget, UInventoryManagerComponent* Target, UDragDropOperation* Operation)
{
    UInventoryItemSlot* Payload = IsValid(Operation) ? Cast<UInventoryItemSlot>(Operation->Payload) : nullptr;
    APawn* Pawn = Widget->GetOwningPlayerPawn();
    UInventoryManagerComponent* PlayerInventory = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;

    if (!IsValid(PlayerInventory) || !IsValid(Target) || !IsValid(Payload) || !Payload->InventoryItem.IsValid())
        return false;
    return PlayerInventory->RequestStoreDraggedItem(Payload->InventoryItem.Get(), Target, Payload->GetOwner());
}

inline bool Drop(UUserWidget* Widget, UDragDropOperation* Operation)
{
    UInventoryItemSlot* Payload = IsValid(Operation) ? Cast<UInventoryItemSlot>(Operation->Payload) : nullptr;
    APawn* Pawn = Widget->GetOwningPlayerPawn();
    UInventoryManagerComponent* PlayerInventory = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;

    if (!IsValid(PlayerInventory) || !IsValid(Payload) || !Payload->InventoryItem.IsValid() || !IsValid(Payload->GetOwner()))
        return false;
    return PlayerInventory->RequestDropDraggedItem(Payload->InventoryItem.Get(), Payload->GetOwner());
}
}
