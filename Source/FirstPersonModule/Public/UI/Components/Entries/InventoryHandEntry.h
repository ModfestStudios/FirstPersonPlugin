// Copyright (c) Modfest Studios
#pragma once

#include "CoreMinimal.h"
#include "UI/Components/Entries/InventoryItemSlotEntry.h"
#include "InventoryHandEntry.generated.h"

/** Native drop target and live item display for the player's active hand. */
UCLASS()
class FIRSTPERSONMODULE_API UInventoryHandEntry : public UInventoryItemSlotEntry
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hands")
    FName HandSlotID = TEXT("MainHand");

    // WIDGET LIFECYCLE
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // HAND INTERACTION
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
    virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
    virtual bool IsItemEquipped() override;
    UFUNCTION(BlueprintCallable, Category = "Hands")
    void RefreshHandItem();

private:
    TWeakObjectPtr<class UInventoryAttachmentComponent> HandSlot;
    TWeakObjectPtr<class AInventoryItem> DisplayedItem;
    bool bRefreshDisplay = true;
};
