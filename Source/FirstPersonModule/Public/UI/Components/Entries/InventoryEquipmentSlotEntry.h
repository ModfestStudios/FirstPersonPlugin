// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "InventoryEquipmentSlotEntry.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UInventoryAttachmentComponentEntry : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()
public:


protected:
	/*if enabled - will automatically grab the matching Equipment Slot from the owning Inventory Manager*/
	UPROPERTY(EditAnywhere, Category = "Equipment Slot")
		bool bAutoInitializeSlot = true;
	UPROPERTY(EditAnywhere, Category = "Equipment Slot")
		FName EquipmentSlotID;
	UPROPERTY(BlueprintReadOnly, Category = "Equipment Slot")
		class UInventoryAttachmentComponent* EquipmentSlot;

	//===============================================================================================================================================
	//===================================================================FUNCTIONS===================================================================
	//===============================================================================================================================================

public:

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Equipment Slot")
		virtual bool IsItemEquipped();
	UFUNCTION(BlueprintPure, Category = "Equipment Slot")
		bool IsSelectedEquipmentSlot() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Equipment Slot")
		class UInventoryAttachmentComponent* GetEquipmentSlot();

	UFUNCTION(BlueprintCallable, Category = "Equipment Slot")
		virtual void SetEquipmentSlot(class UInventoryAttachmentComponent* NewEquipmentSlot);



	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/*drag and drop functionality*/
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    UFUNCTION()
    void SelectEquipmentOnClick();
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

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
