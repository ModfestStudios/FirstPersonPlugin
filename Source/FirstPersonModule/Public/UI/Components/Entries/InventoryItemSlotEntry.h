// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "InventoryItemSlotEntry.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UInventoryItemSlotEntry : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()
public:


	UPROPERTY(BlueprintReadOnly, Category = "Inventory Slot")
		class UInventoryItemSlot* InventoryItemSlot;

	// Optional native drag setup for cards without a Blueprint drag operation.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory Slot|Drag and Drop")
		TSubclassOf<UInventoryItemSlotEntry> DragPreviewClass;

	//===============================================================================================================================================
	//===================================================================FUNCTIONS===================================================================
	//===============================================================================================================================================


	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory Slot")
		FText GetItemName() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory Slot")
		class UMaterialInterface* GetItemIcon() const;



	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Equipment Slot")
		virtual bool IsItemEquipped();

	UFUNCTION(BlueprintCallable, Category = "Equipment Slot")
		virtual void SetInventorySlot(class UInventoryItemSlot* ItemSlot);



	virtual void NativeOnInitialized() override;

	/*drag and drop functionality*/
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	//virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//virtual void NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	//virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	/*object is passed in - should be converted to UMapInfo and setse MapInfo*/
	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
	/*selection state*/
	virtual void NativeOnItemSelectionChanged(bool bIsSelected) override;
	

public:
    // Drag utilities delegate to the shared subsystem; no widget-owned drag state.
    UFUNCTION(BlueprintPure, Category="Inventory|Drag")
    bool IsDraggingInventoryItem() const;
    UFUNCTION(BlueprintPure, Category="Inventory|Drag")
    class AInventoryItem* GetDraggedInventoryItem() const;
    UFUNCTION(BlueprintPure, Category="Inventory|Drag")
    class UDragDropOperation* GetInventoryDragOperation() const;
    UFUNCTION(BlueprintPure, Category="Inventory|Drag")
    bool IsDraggedItemCompatibleWithInventory(class UInventoryManagerComponent* Inventory) const;
    UFUNCTION(BlueprintPure, Category="Inventory|Drag")
    bool IsDraggedItemCompatibleWithSelectedInventory() const;
};
