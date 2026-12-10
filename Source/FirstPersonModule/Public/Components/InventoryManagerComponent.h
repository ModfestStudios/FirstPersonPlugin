// Copyright (c) 2022 Pocket Sized Animations

#pragma once

#include "CoreMinimal.h"
#include "Inventory/Inventory.h"
#include "Interactives/Interactives.h"
#include "Components/ActorComponent.h"
#include "InventoryManagerComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnItemAdded, UInventoryManagerComponent*, InventoryManager, class AActor*, OwningActor, class AInventoryItem*, InventoryItem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnItemEquipped, class AInventoryItem*, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryManagerOpened);


UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent), HideCategories = (Sockets, ComponentTick, ComponentReplication, Activation, Cooking, Collision, AssetUserData))
class FIRSTPERSONMODULE_API UInventoryManagerComponent : public UActorComponent
{
	friend class UInventoryItemComponent;
	

	GENERATED_BODY()
protected:
	/*what's currently active for this manager*/
	UPROPERTY(Replicated)
		class AInventoryItem* EquippedItem;
private:
	/*used to track an item that wants to be equipped but waiting on an action to complete*/
	UPROPERTY()
		class AInventoryItem* PendingEquip;

public:
	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (MustImplement = "/Script/FirstPersonModule.InventoryItemInterface", DisplayName = "Inventory", TitleProperty = "DisplayName"))
		TArray<FInventoryItemSpawnParams> DefaultItems;

	UPROPERTY(EditAnywhere, Category = "Inventory")
		uint8 SlotCapacity = 20;

    /** Largest item that fits in this manager's storage, independently of slot capacity. */
    UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "Inventory", meta = (DisplayName = "Max Item Size"))
    EItemSize MaxItemSize = EItemSize::Medium;


	/*the name of this inventory manager name (typically representing the container's name itself) used for UI*/
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
		FText InventoryManagerName = NSLOCTEXT("Inventory", "DefaultInventoryManagerName", "Unnamed Inventory Manager");

	/*equipment that can be attached to this inventory item*/
    UPROPERTY(EditAnywhere, Category="Inventory|Equipment", meta=(TitleProperty="SlotID"))
    TArray<FInventoryEquipmentSlotConfig> EquipmentSlotConfigs;

    UPROPERTY(EditAnywhere, Category="Inventory|Equipment")
    TSubclassOf<class UInventoryAttachmentComponent> EquipmentSlotComponentClass;

    UPROPERTY(Transient, ReplicatedUsing=OnRep_InventoryContents, BlueprintReadOnly, Category="Inventory|Equipment")
    TArray<class UInventoryAttachmentComponent*> EquipmentSlots;


	//=========================
	//=====INVENTORY ITEMS=====
	//=========================


protected:
	//UPROPERTY(Replicated)
	//	TArray<class AInventoryItem*> Inventory;

	UPROPERTY(ReplicatedUsing=OnRep_InventoryContents)
		TArray<TObjectPtr<class UInventoryItemSlot>> InventorySlots;

	UPROPERTY()
		TArray<class AInventoryItem*> Quickslots;

	//===================
	//=====EQUIPMENT=====
	//===================


protected:
	UPROPERTY(EditDefaultsOnly, Category = "Configuration")
		bool bCanEquipItems;


	//==================
	//=====VICINITY=====
	//==================
public:
	/*Controls discovery in the nearby container list; does not hide the owning pickup item or disable storage.*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Vicinity", meta = (DisplayName = "Show In Vicinity"))
		bool bShowInVicinity = true;

	/*enables tick-based item vicinity checking*/
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Vicinity")
		bool bCheckForItemsInVicinityOnTick = false;
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Vicinity")
		bool bCheckForManagersInVicinityOnTick = false;

protected:	
	UPROPERTY()
		TArray<class AInventoryItem*> ItemsInVicinity;
	UPROPERTY()
		TArray<class UInventoryManagerComponent*> ManagersInVicinity;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Tracing")
		float MaxVicinityItemDistance = 250.0f;

	//============
	//=====UI=====
	//============

protected:
	/*ui*/
	UPROPERTY(EditDefaultsOnly, Category = "UI")
		class UMaterialInterface* PrestineInventoryIcon;
	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (DisplayName = "Inventory UI Class"))
		TSubclassOf<class UInventoryWidget> InventoryWidgetClass;	
	UPROPERTY()
		class UInventoryWidget* InventoryWidget;

	//==============
	//=====GRID=====
	//==============

public:
	/*the current registered Grid Key*/
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Grid")
		FIntPoint RegisteredGridKey;


	//================
	//=====EVENTS=====
	//================

public:	
	/*called whenever this inventory manager's list of items has been updated (added, removed, sorted) */
	UPROPERTY(BlueprintAssignable)
		FOnInventoryUpdated OnInventoryUpdated;

	/*called whenever this inventory manager's list of items in the vicinity has updated*/
	UPROPERTY(BlueprintAssignable)
		FOnInventoryUpdated OnInventoryItemsInVicinityUpdated;
	UPROPERTY(BlueprintAssignable)
		FOnInventoryUpdated OnInventoryManagersInVicinityUpdated;

	UPROPERTY(BlueprintAssignable)
		FOnItemEquipped OnItemEquipped;
	UPROPERTY(BlueprintAssignable)
		FOnItemAdded OnItemAdded;
	UPROPERTY(BlueprintAssignable)
		FOnItemAdded OnItemPickedUp;
	UPROPERTY(BlueprintAssignable)
		FOnInventoryManagerOpened OnInventoryManagerOpened;
	UPROPERTY(BlueprintAssignable)
		FOnInventoryManagerOpened OnInventoryManagerClosed;


	//===============================================================================================================================================================================================
	//===========================================================================================FUNCTIONS===========================================================================================
	//===============================================================================================================================================================================================

public:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch, FReplicationFlags* RepFlags) override;

	// Sets default values for this component's properties
	UInventoryManagerComponent();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
	UFUNCTION()
		virtual void OnOwnerPossessed(class AController* NewController);
	UFUNCTION()
		virtual void OnOwnerUnPossessed();


	//=====================================
	//==============INVENTORY==============
	//=====================================


protected:
	UFUNCTION()
		virtual void SpawnDefaultInventory();
public:
	UFUNCTION(BlueprintCallable, Category = "Inventory")
		virtual void SpawnInventoryFromLoadout(class AInventoryLoadout* Loadout, bool bClearExisting);
protected:
	UFUNCTION(BlueprintCallable, Category = "Inventory")
		virtual void SpawnInventoryItems(TArray<FInventoryItemSpawnParams> Inventory);
	UFUNCTION(BlueprintCallable, Category = "Spawning")
		virtual void SpawnInventory(TArray<TSubclassOf<class AInventoryItem>> Items, bool bClearExisting = true);

	UFUNCTION()		
		virtual class AInventoryItem* SpawnInventoryItem(TSubclassOf<AInventoryItem> ItemClass);
public:
	UFUNCTION()
		virtual void ClearInventory();
public:
	UFUNCTION(BlueprintPure, Category = "Inventory")
		class AInventoryItem* GetEquippedItem();

	//======================================
	//===============VICINITY===============
	//======================================

public:
	UFUNCTION(BlueprintCallable, Category = "Inventory")
		virtual void UpdateInventoryItemsInVicinity();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		TArray<class AInventoryItem*> GetInventoryItemsInVicinity();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Vicinity")
		virtual void UpdateInventoryManagersInVicinity();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Vicinity")
		TArray<class UInventoryManagerComponent*> GetInventoryManagersInVicinity();


	//=====================================
	//===========EQUIPMENT SLOTS===========
	//=====================================


public:
    UFUNCTION(BlueprintCallable, Category="Inventory|Equipment")
    void InitializeEquipmentSlots();
    UFUNCTION(BlueprintPure, Category="Inventory|Equipment")
    const TArray<UInventoryAttachmentComponent*> GetEquipmentSlots() const { return EquipmentSlots; }
    UFUNCTION(BlueprintPure, Category="Inventory|Equipment")
    UInventoryAttachmentComponent* FindEquipmentSlot(AInventoryItem* Item, bool bIncludeHands = true) const;

/*gets the slot by ID*/
	UFUNCTION(BlueprintCallable, Category = "Inventory|Equipment Slots")
		class UInventoryAttachmentComponent* GetEquipmentSlot(FName ID);


	/*returns the first equipment slot matching the template*/
	UFUNCTION(BlueprintCallable, Category = "Inventory|Equipment Slots")
		class UInventoryAttachmentComponent* GetEquipmentSlotByClass(TSubclassOf<AInventoryItem> ItemClass);
	template <typename T>
	class UInventoryAttachmentComponent* GetEquipmentSlot()
	{
		return GetEquipmentSlotByClass(T::StaticClass());
	}

private:
    bool bEquipmentInitialized = false;

	//=====================================
	//==============EQUIPPING==============
	//=====================================
public:
	UFUNCTION(BlueprintCallable, Category = "Equipping/Unequipping")
		virtual void Equip(class AInventoryItem* Item);
protected:
	UFUNCTION()
		virtual void EquipToEquipmentSlot(class AInventoryItem* Item, class UInventoryAttachmentComponent* EquipmentSlot);

protected:
	UFUNCTION()
		virtual void OnEquipFinished(class AInventoryItem* Item);
public:
	UFUNCTION(BlueprintCallable, Category = "Equipping/Unequipping")
		virtual void Unequip(class AInventoryItem* Item);
protected:
	UFUNCTION()
		virtual void OnUnequipFinished(class AInventoryItem* Item);

	UFUNCTION()
		virtual bool ShouldAutoEquip(class AInventoryItem* Item, bool bItemPickedUp = false);

public:
    UFUNCTION(BlueprintCallable, Category="Inventory|Equipment")
    bool TryEquipItem(AInventoryItem* Item);
    UFUNCTION(BlueprintCallable, Category="Inventory|Equipment")
    bool TryPutAwayItem(AInventoryItem* Item);

private:
    bool CommitEquipment(AInventoryItem* Item, UInventoryAttachmentComponent* Slot, class AFirstPersonCharacter* User = nullptr);

	//====================================
	//=============QUICKSLOTS=============
	//====================================

public:
	UFUNCTION(BlueprintCallable, Category = "Quickslots")
		virtual void AssignToQuickslot(class AInventoryItem* ActorToAssign, EQuickslot Quickslot);
	UFUNCTION(BlueprintCallable, Category = "Quickslots")
		virtual void EquipQuickslot(EQuickslot Quickslot);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Quickslots")
		virtual class AInventoryItem* GetQuickslotItem(EQuickslot Quickslot);

	//=======================================
	//============ITEM MANAGEMENT============
	//=======================================
public:	

	/*returns a copy of the inventory (in-order) - however any modifications to this will not affect the actual Inventory within the Manager for safety reasons*/
	//UFUNCTION(BlueprintPure, Category = "Inventory")
	//	const TArray<class AInventoryItem*> GetInventory() const;
	UFUNCTION(BlueprintPure, Category = "Inventory")
		const TArray<class UInventoryItemSlot*> GetInventorySlots() const;
	UFUNCTION(BlueprintPure, Category = "Inventory")
		const TArray<class UInventoryItemSlot*> GetInventorySlotsOfSize(EItemSize ItemSize);


	UFUNCTION(BlueprintPure, Category = "Inventory")
		bool ContainsItem(class AInventoryItem* Item);
	UFUNCTION(BlueprintCallable, Category = "Inventory|Item Management")
		bool AddItem(class AInventoryItem* Item);

	UFUNCTION(BlueprintCallable, Category = "Inventory|Item Management")
		bool RemoveItem(class AInventoryItem* Item);

private:
    UInventoryAttachmentComponent* FindPickupHandSlot(AInventoryItem* Item) const;
public:
	UFUNCTION(BlueprintPure, Category = "Interaction")
		bool CanPickup(class AInventoryItem* Item, bool bLongHeld = false);
	UFUNCTION(BlueprintCallable, Category = "Interaction")
		bool PickupItem(class AInventoryItem* Item, const FInteractionContext& Context);
	UFUNCTION(BlueprintCallable, Category = "Inventory|Item Management")
		void DropItem(class AInventoryItem* Item);

	// UI requests are routed through the player's owned manager; authority validates the source again.
	UFUNCTION(BlueprintCallable, Category="Inventory|Drag and Drop")
	bool RequestEquipDraggedItem(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource);
	UFUNCTION(BlueprintCallable, Category="Inventory|Drag and Drop")
	bool RequestDropDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource);
	UFUNCTION(BlueprintCallable, Category="Inventory|Drag and Drop")
	bool RequestStoreDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource);
	bool TryEquipDraggedItem(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource, AInventoryItem* ExpectedEquipment);
	bool TryDropDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource);

	bool TryStoreDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource);

private:
	UFUNCTION(Server, Reliable)
	void ServerEquipDraggedItem(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource, AInventoryItem* ExpectedEquipment);
	UFUNCTION(Server, Reliable)
	void ServerDropDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource);
	UFUNCTION(Server, Reliable)
	void ServerStoreDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource);
	bool CanAccessDragSource(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource, bool bAllowEquippedItems = false) const;
	bool bProcessingDragRequest = false;


private:
	UFUNCTION(BlueprintCallable, Category = "Inventory|Items")
		void StoreItem(class AInventoryItem* Item);
	UFUNCTION()
		void RegisterItem(class AInventoryItem* Item);


public:
    UFUNCTION(BlueprintPure, Category="Inventory")
    UInventoryManagerComponent* FindStorageForItem(AInventoryItem* Item) const;
    UFUNCTION(BlueprintPure, Category="Inventory")
    bool CanStoreLocally(AInventoryItem* Item) const;
    UFUNCTION(BlueprintPure, Category="Inventory")
    bool IsItemSizeAllowed(EItemSize Size) const;
    UFUNCTION(BlueprintPure, Category="Inventory")
    bool WouldCreateContainmentCycle(AInventoryItem* Item) const;

public:
	UFUNCTION(BlueprintPure, Category = "Inventory|Items")
		virtual UInventoryItemComponent* GetItemComponent(class AInventoryItem* Item);

protected:
	UFUNCTION()
		virtual void NativeOnInventoryUpdated();
	UFUNCTION()
		void OnRep_InventoryContents();

private:
    TArray<UInventoryManagerComponent*> GetSearchManagers() const;
    bool CommitStorage(AInventoryItem* Item);
    void ReleaseItem(AInventoryItem* Item);

	//===================
	//=======SLOTS=======
	//===================

public:
	UFUNCTION(BlueprintCallable, Category = "Inventory|Inventory Slots")
		virtual void MoveInventorySlotToInventory(class UInventoryItemSlot* InventorySlot);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Invnetory|Inventory Slots")
		virtual bool CanInventorySlotFitInInventory(class UInventoryItemSlot* InventorySlot);
protected:
	UFUNCTION()
		virtual void AddInventorySlotToInventory(class UInventoryItemSlot* InventorySlot);
	UFUNCTION()
		virtual void RemoveInventorySlotFromInventory(class UInventoryItemSlot* InventorySlot);
	

	/*slots*/
public:

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetMaxSlotCapacity() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetRemainingSlotCapacity() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetUsedSlotCapacity() const;

	/*item counts*/
public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetMaxItemCountForSize(EItemSize Size) const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetRemainingItemCountForSize(EItemSize Size) const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetUsedItemCountForSize(EItemSize Size) const;

public:
	/*Fixed cost for non-XS items. XS returns zero; use GetRemainingItemCountForSize for admission checks.*/
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Items")
		int32 GetItemSlotSize(EItemSize Size) const;


protected:	
	class UInventoryItemSlot* CreateInventoryItemSlot(FInventoryItemSpawnParams ItemSpawnParams, bool bSpawnInstance = false);
	class UInventoryItemSlot* CreateInventorySlot(TSubclassOf<class AInventoryItem> ItemClass);


	//==============================
	//=============GRID=============
	//==============================


public:
	UFUNCTION()
		void UpdateGridKey(FIntPoint NewGridKey);


	//==============================
	//==============UI==============
	//==============================
public:
	UFUNCTION(BlueprintCallable, Category = "UI")
		virtual void InitializeInventoryWidget(class APlayerController* Controller);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		FText GetInventoryManagerName();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
		class UMaterialInterface* GetInventoryIcon();

	UFUNCTION(BlueprintCallable, Category = "UI")
		virtual void OpenInventoryWidget();
	UFUNCTION(BlueprintCallable, Category = "UI")
		virtual void CloseInventoryWidget();
	UFUNCTION(BlueprintPure, Category = "UI", meta = (DisplayName = "Is Inventory UI Open"))
		virtual bool IsInventoryWidgetOpen();


	//==================================
	//===========REGISTRATION===========
	//==================================
	private:
		/*registers itself with the Inventory Subsystem*/
		UFUNCTION()
			virtual void RegisterInventoryManager();
};
