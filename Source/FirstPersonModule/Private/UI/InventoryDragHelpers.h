#pragma once
#include "UI/InventoryUISettings.h"
#include "UI/InventoryDropHelpers.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InputCoreTypes.h"
#include "Subsystems/InventorySubsystem.h"

namespace InventoryDragHelpers
{
inline void BindEquipmentButton(UUserWidget* Widget)
{
    if (UButton* Button = Cast<UButton>(Widget->GetWidgetFromName(TEXT("BTN_Slot"))))
    {
        FScriptDelegate Click;

        Button->SetAllowDragDrop(true);
        Button->SetClickMethod(EButtonClickMethod::DownAndUp);
        // The old Blueprint selected on Released, including capture loss at drag start.
        Button->OnReleased.Clear();
        Button->OnClicked.Clear();
        Click.BindUFunction(Widget, TEXT("SelectEquipmentOnClick"));
        Button->OnClicked.AddUnique(Click);
        // Route the button's native Slate drag event through its owning user widget.
        // Selection runs only on a completed click, never on drag capture loss.
        const auto OnDrag = [Widget](const FGeometry& Geometry, const FPointerEvent& Event)
        {
            return Widget->TakeWidget()->OnDragDetected(Geometry, Event);
        };
        Button->OnButtonDragDetected.BindWeakLambda(Widget, OnDrag);
    }
}

inline FReply Detect(UUserWidget* Widget, UInventoryAttachmentComponent* Slot, const FPointerEvent& Event)
{
    if (IsValid(Slot) && Slot->IsItemEquipped())
        return UWidgetBlueprintLibrary::DetectDragIfPressed(Event, Widget, EKeys::LeftMouseButton).NativeReply;
    return FReply::Unhandled();
}

inline UClass* PreviewClass(EItemSize Size)
{
    const UInventoryUISettings* Settings = GetDefault<UInventoryUISettings>();

    if (Size == EItemSize::Medium)
        return Settings->MediumDragPreview.LoadSynchronous();
    if (Size == EItemSize::Large || Size == EItemSize::ExtraLarge)
        return Settings->LargeDragPreview.LoadSynchronous();
    return Settings->SmallDragPreview.LoadSynchronous();
}

inline void Create(UUserWidget* Widget, UInventoryAttachmentComponent* Slot, UDragDropOperation*& OutOperation)
{
    APawn* Pawn = Widget->GetOwningPlayerPawn();
    UInventoryManagerComponent* Manager = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    AInventoryItem* Item = IsValid(Slot) ? Slot->GetAttachedItem() : nullptr;
    UClass* VisualClass;
    UInventoryItemSlotEntry* Preview;
    UInventoryItemSlot* Payload;

    if (!IsValid(Item) || !IsValid(Manager) || Slot->InventoryManager != Manager || !Manager->EquipmentSlots.Contains(Slot))
        return;
    VisualClass = PreviewClass(Item->GetItemSize());
    if (!VisualClass)
        return;
    Preview = CreateWidget<UInventoryItemSlotEntry>(Widget, VisualClass);
    if (!Preview)
        return;
    OutOperation = NewObject<UDragDropOperation>(Widget);
    Payload = NewObject<UInventoryItemSlot>(OutOperation);
    Payload->InventoryItem = Item;
    Payload->ItemClass = Item->GetClass();
    Payload->SetOwner(Manager);
    Preview->SetInventorySlot(Payload);
    if (UTextBlock* Name = Cast<UTextBlock>(Preview->GetWidgetFromName(TEXT("TextBlock_47"))))
        Name->SetText(Preview->GetItemName());
    if (UImage* Icon = Cast<UImage>(Preview->GetWidgetFromName(TEXT("IMG_Item"))))
    {
        Icon->BrushDelegate.Unbind();
        Icon->SetBrushFromMaterial(Preview->GetItemIcon());
    }
    Preview->SetVisibility(ESlateVisibility::HitTestInvisible);
    // Use the selected preview's own layout and viewport DPI, not the equipment-card bounds.
    OutOperation->Payload = Payload;
    OutOperation->DefaultDragVisual = Preview;
    OutOperation->Pivot = EDragPivot::MouseDown;
    if (UInventorySubsystem* Subsystem = Widget->GetWorld()->GetSubsystem<UInventorySubsystem>())
        Subsystem->BeginInventoryDrag(OutOperation, Widget);
}
}
