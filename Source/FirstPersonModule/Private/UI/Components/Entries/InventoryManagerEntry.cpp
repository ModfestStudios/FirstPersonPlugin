// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Components/Entries/InventoryManagerEntry.h"
#include "Subsystems/InventorySubsystem.h"
#include "Components/InventoryManagerComponent.h"

void UInventoryManagerEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	if (UInventoryManagerComponent* InventoryManagerComp = Cast<UInventoryManagerComponent>(ListItemObject))
	{
		InventoryManager = InventoryManagerComp;
	}

	/*call Blueprint version*/
	Execute_OnListItemObjectSet(Cast<UObject>(this), ListItemObject);
}

FText UInventoryManagerEntry::GetInventoryManagerName()
{
	if (InventoryManager)
		return InventoryManager->GetInventoryManagerName();

	return FText();
}

UMaterialInterface* UInventoryManagerEntry::GetInventoryIcon()
{
	if (InventoryManager)
		return InventoryManager->GetInventoryIcon();

	return nullptr;
}

//================ DRAG UTILITIES ================

bool UInventoryManagerEntry::IsDraggingInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggingInventoryItem();
}

AInventoryItem* UInventoryManagerEntry::GetDraggedInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetDraggedInventoryItem() : nullptr;
}

UDragDropOperation* UInventoryManagerEntry::GetInventoryDragOperation() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetInventoryDragOperation() : nullptr;
}

bool UInventoryManagerEntry::IsDraggedItemCompatibleWithInventory(UInventoryManagerComponent* Inventory) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(Inventory);
}

bool UInventoryManagerEntry::IsDraggedItemCompatibleWithSelectedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithSelectedInventory();
}
