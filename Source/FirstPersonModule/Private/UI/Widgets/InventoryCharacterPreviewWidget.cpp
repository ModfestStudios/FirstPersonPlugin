#include "UI/Widgets/InventoryCharacterPreviewWidget.h"
#include "Characters/FirstPersonCharacter.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

//===================
//=====LIFECYCLE=====
//===================
void UInventoryCharacterPreviewWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	bDraggingCharacter = false;
}

void UInventoryCharacterPreviewWidget::NativeDestruct()
{
	bDraggingCharacter = false;
	if (HasMouseCapture() && FSlateApplication::IsInitialized())
		FSlateApplication::Get().ReleaseAllPointerCapture();
	Super::NativeDestruct();
}

//===================
//=======INPUT=======
//===================
FReply UInventoryCharacterPreviewWidget::NativeOnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && GetOwningPlayerPawn<AFirstPersonCharacter>())
	{
		bDraggingCharacter = true;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return Super::NativeOnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply UInventoryCharacterPreviewWidget::NativeOnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bDraggingCharacter && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDraggingCharacter = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnMouseButtonUp(MyGeometry, MouseEvent);
}

FReply UInventoryCharacterPreviewWidget::NativeOnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	AFirstPersonCharacter* Character = GetOwningPlayerPawn<AFirstPersonCharacter>();
	const FVector2D CurrentPosition = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D PreviousPosition = MyGeometry.AbsoluteToLocal(MouseEvent.GetLastScreenSpacePosition());
	const float Width = FMath::Max(1.0f, MyGeometry.GetLocalSize().X);

	if (bDraggingCharacter && HasMouseCapture() && Character)
	{
		if (!MouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
		{
			bDraggingCharacter = false;
			return FReply::Handled().ReleaseMouseCapture();
		}
		Character->RotateInventoryPreview(-(CurrentPosition.X - PreviousPosition.X) / Width * RotationDegreesPerWidth);
		return FReply::Handled();
	}
	return Super::NativeOnMouseMove(MyGeometry, MouseEvent);
}

FReply UInventoryCharacterPreviewWidget::NativeOnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	AFirstPersonCharacter* Character = GetOwningPlayerPawn<AFirstPersonCharacter>();

	if (Character)
	{
		Character->ZoomInventoryPreview(MouseEvent.GetWheelDelta());
		return FReply::Handled();
	}
	return Super::NativeOnMouseWheel(MyGeometry, MouseEvent);
}

void UInventoryCharacterPreviewWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	bDraggingCharacter = false;
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
}
