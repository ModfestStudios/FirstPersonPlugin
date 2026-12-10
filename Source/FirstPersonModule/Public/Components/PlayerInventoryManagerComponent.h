// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/InventoryManagerComponent.h"
#include "PlayerInventoryManagerComponent.generated.h"



/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UPlayerInventoryManagerComponent : public UInventoryManagerComponent
{
	GENERATED_BODY()
public:


	//===================================================================================================================================================================================
	//=====================================================================================FUNCTIONS=====================================================================================
	//===================================================================================================================================================================================

	UPlayerInventoryManagerComponent();

    // INVENTORY
    virtual void SpawnInventoryFromLoadout(AInventoryLoadout* Loadout, bool bClearExisting) override;
	
};
