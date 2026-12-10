#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryCharacterPreviewWidget.generated.h"

/*Mouse controls for the inventory's render-target preview only.*/
UCLASS()
class FIRSTPERSONMODULE_API UInventoryCharacterPreviewWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Preview", meta = (ClampMin = "1.0"))
	float RotationDegreesPerWidth = 180.0f;
	bool bDraggingCharacter = false;

	//===================
	//=====LIFECYCLE=====
	//===================
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	//===================
	//=======INPUT=======
	//===================
	virtual FReply NativeOnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
};
