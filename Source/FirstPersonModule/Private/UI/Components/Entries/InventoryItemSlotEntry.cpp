// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Components/Entries/InventoryItemSlotEntry.h"
#include "Inventory/InventoryItemSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Subsystems/InventorySubsystem.h"


/*utilities*/
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InputCoreTypes.h"
#include "GameFramework/InputSettings.h"

FText UInventoryItemSlotEntry::GetItemName() const
{
    if (InventoryItemSlot)
        return InventoryItemSlot->GetItemName();
    else
        return FText();
}

UMaterialInterface* UInventoryItemSlotEntry::GetItemIcon() const
{
    if (InventoryItemSlot)
        return InventoryItemSlot->GetItemIcon();
    else
        return nullptr;
}

bool UInventoryItemSlotEntry::IsItemEquipped()
{
	return false;
}

void UInventoryItemSlotEntry::SetInventorySlot(UInventoryItemSlot* ItemSlot)
{
    InventoryItemSlot = ItemSlot;
}


void UInventoryItemSlotEntry::NativeOnInitialized()
{
}

FReply UInventoryItemSlotEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    FReply Reply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    if (!Reply.IsEventHandled() && DragPreviewClass && IsValid(InventoryItemSlot))
        return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;

    return Reply;
}

void UInventoryItemSlotEntry::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
    Super::NativeOnDragDetected(InGeometry, InMouseEvent, OutOperation);

    if (!IsValid(OutOperation) && DragPreviewClass && IsValid(InventoryItemSlot))
    {
        UInventoryItemSlotEntry* NewPreview = CreateWidget<UInventoryItemSlotEntry>(this, DragPreviewClass);

        if (IsValid(NewPreview))
        {
            OutOperation = NewObject<UDragDropOperation>(this);
            OutOperation->Payload = InventoryItemSlot;
            OutOperation->DefaultDragVisual = NewPreview;
            OutOperation->Pivot = EDragPivot::MouseDown;
        }
    }

    if (!IsValid(OutOperation))
        return;

    if (UInventorySubsystem* Subsystem = GetWorld()->GetSubsystem<UInventorySubsystem>())
        Subsystem->BeginInventoryDrag(OutOperation, this);

    UInventoryItemSlotEntry* Preview = Cast<UInventoryItemSlotEntry>(OutOperation->DefaultDragVisual);
    UInventoryItemSlot* DraggedSlot = Cast<UInventoryItemSlot>(OutOperation->Payload);

    if (!IsValid(Preview) || Preview == this || !IsValid(DraggedSlot))
        return;

    Preview->SetInventorySlot(DraggedSlot);
    // The temporary visual is a snapshot. Populate it even if its Blueprint brush binding was renamed.
    if (UTextBlock* Name = Cast<UTextBlock>(Preview->GetWidgetFromName(TEXT("TextBlock_47"))))
        Name->SetText(Preview->GetItemName());
    if (UImage* Icon = Cast<UImage>(Preview->GetWidgetFromName(TEXT("IMG_Item"))))
    {
        Icon->BrushDelegate.Unbind();
        Icon->SetBrushFromMaterial(Preview->GetItemIcon());
    }

    const FVector2D ScreenSize = InGeometry.GetAbsoluteSize();
    const float ViewportScale = UWidgetLayoutLibrary::GetViewportScale(this);

    if (ScreenSize.X <= 0.0 || ScreenSize.Y <= 0.0 || ViewportScale <= 0.0f)
        return;

    const FVector2D PreviewSize = ScreenSize / ViewportScale;
    USizeBox* PreviewBounds = NewObject<USizeBox>(OutOperation);
    UScaleBox* PreviewScale = NewObject<UScaleBox>(OutOperation);

    // UMG's drag decorator reapplies viewport DPI. Preserve the source's inherited layout scale
    // without applying DPI twice, and scale the entire card (including text and icons).
    PreviewBounds->SetWidthOverride(PreviewSize.X);
    PreviewBounds->SetHeightOverride(PreviewSize.Y);
    PreviewBounds->SetVisibility(ESlateVisibility::HitTestInvisible);
    PreviewScale->SetStretch(EStretch::ScaleToFit);
    PreviewScale->SetStretchDirection(EStretchDirection::Both);
    PreviewScale->AddChild(Preview);
    PreviewBounds->AddChild(PreviewScale);
    OutOperation->DefaultDragVisual = PreviewBounds;
}

//FReply UInventoryItemSlotEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
//{
//    return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
//    //if (InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
//    //{
//    //    UDragDropOperation* DragDropOp = NewObject<UDragDropOperation>();
//    //    DragDropOp->DefaultDragVisual = this; // Set this widget as the visual.
//    //    DragDropOp->Payload = this; // Attach any data you need (e.g., item reference).
//
//    //    return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
//    //}
//
//    //return FReply::Unhandled();
//}
//
//void UInventoryItemSlotEntry::NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
//{
//    Super::NativeOnDragEnter(InGeometry, InDragDropEvent, InOperation);
//}
//
//void UInventoryItemSlotEntry::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
//{
//    Super::NativeOnDragLeave(InDragDropEvent, InOperation);
//}

void UInventoryItemSlotEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    if (ListItemObject->IsA<UInventoryItemSlot>())
        SetInventorySlot(Cast<UInventoryItemSlot>(ListItemObject));

    Execute_OnListItemObjectSet(Cast<UObject>(this), ListItemObject);
}

void UInventoryItemSlotEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
}

//================ DRAG UTILITIES ================

bool UInventoryItemSlotEntry::IsDraggingInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggingInventoryItem();
}

AInventoryItem* UInventoryItemSlotEntry::GetDraggedInventoryItem() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetDraggedInventoryItem() : nullptr;
}

UDragDropOperation* UInventoryItemSlotEntry::GetInventoryDragOperation() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetInventoryDragOperation() : nullptr;
}

bool UInventoryItemSlotEntry::IsDraggedItemCompatibleWithInventory(UInventoryManagerComponent* Inventory) const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithInventory(Inventory);
}

bool UInventoryItemSlotEntry::IsDraggedItemCompatibleWithSelectedInventory() const
{
    UInventorySubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UInventorySubsystem>() : nullptr;

    return Subsystem && Subsystem->IsDraggedItemCompatibleWithSelectedInventory();
}
