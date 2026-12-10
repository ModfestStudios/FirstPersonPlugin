// Copyright (c) Modfest Studios
#include "UI/Components/Entries/InventoryHandEntry.h"
#include "UI/InventoryDropHelpers.h"
#include "UI/InventoryDragHelpers.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "InputCoreTypes.h"

void UInventoryHandEntry::NativeConstruct()
{
    Super::NativeConstruct();
    bRefreshDisplay = true;
    SetVisibility(ESlateVisibility::Visible);
    RefreshHandItem();
}

void UInventoryHandEntry::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    // Also resolves slots that arrive after widget creation through replication.
    RefreshHandItem();
}

FReply UInventoryHandEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    RefreshHandItem();
    if (InventoryItemSlot && InventoryItemSlot->InventoryItem.IsValid())
        return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UInventoryHandEntry::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
    RefreshHandItem();
    InventoryDragHelpers::Create(this, HandSlot.Get(), OutOperation);
}

bool UInventoryHandEntry::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    RefreshHandItem();
    const bool bHandled = InventoryDropHelpers::Equip(this, HandSlot.Get(), InOperation);

    RefreshHandItem();
    return bHandled;
}

bool UInventoryHandEntry::IsItemEquipped()
{
    RefreshHandItem();
    return HandSlot.IsValid() && HandSlot->IsItemEquipped();
}

void UInventoryHandEntry::RefreshHandItem()
{
    APawn* Pawn = GetOwningPlayerPawn();
    UInventoryManagerComponent* Manager = IsValid(Pawn) ? Pawn->FindComponentByClass<UInventoryManagerComponent>() : nullptr;
    UInventoryAttachmentComponent* ResolvedHand = IsValid(Manager) ? Manager->GetEquipmentSlot(HandSlotID) : nullptr;
    AInventoryItem* Item = nullptr;

    if (IsValid(ResolvedHand) && ResolvedHand->Config.SlotKind != EInventoryEquipmentSlotKind::MainHand && ResolvedHand->Config.SlotKind != EInventoryEquipmentSlotKind::OffHand)
        ResolvedHand = nullptr;
    HandSlot = ResolvedHand;
    Item = IsValid(ResolvedHand) ? ResolvedHand->GetAttachedItem() : nullptr;
    if (!bRefreshDisplay && DisplayedItem.Get() == Item && IsValid(InventoryItemSlot) == IsValid(Item))
        return;
    bRefreshDisplay = false;
    DisplayedItem = Item;
    InventoryItemSlot = IsValid(Item) ? NewObject<UInventoryItemSlot>(this) : nullptr;
    if (InventoryItemSlot)
    {
        InventoryItemSlot->InventoryItem = Item;
        InventoryItemSlot->ItemClass = Item->GetClass();
        InventoryItemSlot->SetOwner(Manager);
    }
    if (UTextBlock* Name = Cast<UTextBlock>(GetWidgetFromName(TEXT("TextBlock_47"))))
        Name->SetText(Item ? GetItemName() : NSLOCTEXT("Inventory", "EmptyHands", "Hands — Empty"));
    if (UImage* Icon = Cast<UImage>(GetWidgetFromName(TEXT("IMG_Item"))))
    {
        Icon->BrushDelegate.Unbind();
        Icon->SetBrushFromMaterial(GetItemIcon());
        Icon->SetVisibility(Item ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
    if (UTextBlock* Detail = Cast<UTextBlock>(GetWidgetFromName(TEXT("TXT_Subtext"))))
        Detail->SetText(Item ? NSLOCTEXT("Inventory", "InHands", "In hands") : NSLOCTEXT("Inventory", "DropIntoHands", "Drag an item here"));
    if (UTextBlock* Weight = Cast<UTextBlock>(GetWidgetFromName(TEXT("TXT_Subtext_1"))))
        Weight->SetText(FText::GetEmpty());
}
