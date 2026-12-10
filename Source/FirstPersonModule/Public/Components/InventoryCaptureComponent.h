// Copyrighted Modfest Studios 2024

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneCaptureComponent2D.h"
#include "InventoryCaptureComponent.generated.h"

/*Uses the owning character as the view owner so owner-only preview meshes render.*/
UCLASS()
class FIRSTPERSONMODULE_API UInventoryCaptureComponent : public USceneCaptureComponent2D
{
	GENERATED_BODY()

public:
	virtual const AActor* GetViewOwner() const override;
};
