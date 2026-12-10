// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Components/Lists/InventoryItemList.h"
#include "Inventory/InventoryItemSlot.h"
#include "Components/InventoryItemComponent.h"
#include "Components/InventoryManagerComponent.h"
#include "Subsystems/InventorySubsystem.h"
#include "UI/InventoryDropHelpers.h"

void UInventoryItemList::NativeConstruct()
{
    Super::NativeConstruct();
}

bool UInventoryItemList::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    return bListItemsInVicinity ? InventoryDropHelpers::Drop(this, InOperation) : InventoryDropHelpers::Store(this, InventoryManager, InOperation);
}

void UInventoryItemList::SetInventoryManagerComponent(UInventoryManagerComponent* NewInventoryManager, bool bSetListVicinityItems)
{
    if (InventoryManager == NewInventoryManager && bListItemsInVicinity == bSetListVicinityItems)
        return;

    if (IsValid(InventoryManager))
    {
        InventoryManager->OnInventoryUpdated.RemoveDynamic(this, &UInventoryItemList::OnInventoryItemListUpdated);
        InventoryManager->OnInventoryItemsInVicinityUpdated.RemoveDynamic(this, &UInventoryItemList::OnInventoryItemListUpdated);
    }
    InventoryManager = NewInventoryManager;
    bListItemsInVicinity = bSetListVicinityItems;
    if (IsValid(InventoryManager))
    {
        if (bListItemsInVicinity)
            InventoryManager->OnInventoryItemsInVicinityUpdated.AddUniqueDynamic(this, &UInventoryItemList::OnInventoryItemListUpdated);
        else
            InventoryManager->OnInventoryUpdated.AddUniqueDynamic(this, &UInventoryItemList::OnInventoryItemListUpdated);
    }
    OnInventoryItemListUpdated();
}

void UInventoryItemList::OnInventoryItemListUpdated()
{

    /*cleanup old list*/
    /*for (UInventoryItemSlot* ItemSlot : InventorySlots)
    {
        ItemSlot->BeginDestroy();
    }*/

    InventorySlots.Empty();

    /*populate the slots from surrounding items*/
    if (IsValid(InventoryManager) && bListItemsInVicinity)
    {
        if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
        {
            InventorySlots = ISS->CreateInventorySlotsFromItems(InventoryManager->GetInventoryItemsInVicinity());
        }
    }
    /*then we can just grab the slots directly*/
    else if (IsValid(InventoryManager))
    {
        InventorySlots = InventoryManager->GetInventorySlots();
    }
    

    BP_OnInventoryItemListUpdated();
}

const TArray<class UInventoryItemSlot*> UInventoryItemList::GetInventorySlots() const
{
    return InventorySlots;
}

const TArray<class UInventoryItemSlot*> UInventoryItemList::GetInventorySlotsOfSize(EItemSize Size) const
{
    TArray<UInventoryItemSlot*> ItemSlots;

    for (auto Item : InventorySlots)
    {
        if (Item->GetItemSize() == Size)
            ItemSlots.Add(Item);
    }

    return ItemSlots;
}


//================ DRAG UTILITIES ================

bool UInventoryItemList::IsDraggingInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggingInventoryItem();
}

AInventoryItem* UInventoryItemList::GetDraggedInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetDraggedInventoryItem() : nullptr;
}

UDragDropOperation* UInventoryItemList::GetInventoryDragOperation() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetInventoryDragOperation() : nullptr;
}

bool UInventoryItemList::IsDraggedItemCompatibleWithInventory(UInventoryManagerComponent* Inventory) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(Inventory);
}

bool UInventoryItemList::IsDraggedItemCompatibleWithSelectedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithSelectedInventory();
}

bool UInventoryItemList::IsDraggedItemCompatibleWithDisplayedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return !bListItemsInVicinity && Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(InventoryManager);
}

bool UInventoryItemList::IsDraggedItemSize(EItemSize Size) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemSize(Size);
}
