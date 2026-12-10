#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UI/Components/Entries/InventoryItemSlotEntry.h"
#include "InventoryUISettings.generated.h"

/** Shared visual classes for equipment/hand drag operations. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Inventory UI"))
class FIRSTPERSONMODULE_API UInventoryUISettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Drag Previews")
    TSoftClassPtr<UInventoryItemSlotEntry> SmallDragPreview;
    UPROPERTY(Config, EditAnywhere, Category="Drag Previews")
    TSoftClassPtr<UInventoryItemSlotEntry> MediumDragPreview;
    UPROPERTY(Config, EditAnywhere, Category="Drag Previews")
    TSoftClassPtr<UInventoryItemSlotEntry> LargeDragPreview;
};
