// Copyright (c) 2022 Pocket Sized Animations

/*inventory*/
#include "Components/InventoryManagerComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UObject/GarbageCollection.h"
#include "Inventory/InventoryItem.h"
#include "Components/InventoryItemComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Subsystems/LootSubsystem.h"
#include "Inventory/InventoryLoadout.h"
#include "Inventory/InventoryItemSlot.h"

/*logging*/
#include "../Logging.h"

/*replication*/
#include "Net/UnrealNetwork.h"
#include "Engine/ActorChannel.h"


/*players*/
#include "Players/FirstPersonPlayerController.h"
#include "Characters/FirstPersonCharacter.h"

/*subsystems*/
#include "Subsystems/InventorySubsystem.h"

/*ui*/
#include "Blueprint/UserWidget.h"
#include "UI/Widgets/InventoryWidget.h"

/*setup replication*/

void UInventoryManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UInventoryManagerComponent, EquippedItem);
	//DOREPLIFETIME(UInventoryManagerComponent, Inventory);
	DOREPLIFETIME(UInventoryManagerComponent, InventorySlots);
	DOREPLIFETIME(UInventoryManagerComponent, EquipmentSlots);
    DOREPLIFETIME(UInventoryManagerComponent, MaxItemSize);
}

bool UInventoryManagerComponent::ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch, FReplicationFlags* RepFlags)
{
	bool bReplicationOccured = Super::ReplicateSubobjects(Channel, Bunch, RepFlags);
	
	for (UInventoryItemSlot* Item : InventorySlots)
	{
		if (IsValid(Item))
			bReplicationOccured |= Channel->ReplicateSubobject(Item, *Bunch, *RepFlags);
	}

	return bReplicationOccured;
}

// Sets default values for this component's properties
UInventoryManagerComponent::UInventoryManagerComponent()
{
	Quickslots.Init(nullptr, 11);
	EquipmentSlotComponentClass = UInventoryAttachmentComponent::StaticClass();
	bCanEquipItems = true;

	/*replication*/
	SetIsReplicatedByDefault(true);

	/*ticking*/
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = 0.15f;
}

#if WITH_EDITOR
void UInventoryManagerComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

}
#endif

#if WITH_EDITOR
void UInventoryManagerComponent::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);

	const FName MemberName = PropertyChangedEvent.PropertyChain.GetActiveMemberNode()
		? PropertyChangedEvent.PropertyChain.GetActiveMemberNode()->GetValue()->GetFName()
		: NAME_None;

	const FName PropertyName = PropertyChangedEvent.Property
		? PropertyChangedEvent.Property->GetFName()
		: NAME_None;

	if (MemberName == GET_MEMBER_NAME_CHECKED(UInventoryManagerComponent, DefaultItems))
	{
		const int32 Index = PropertyChangedEvent.GetArrayIndex(GET_MEMBER_NAME_STRING_CHECKED(UInventoryManagerComponent, DefaultItems));

		if (DefaultItems.IsValidIndex(Index))
		{
			//FInventoryItemSpawnParams& Entry = DefaultItems[Index];

			if (PropertyName == GET_MEMBER_NAME_CHECKED(FInventoryItemSpawnParams, ItemClass))
			{
				DefaultItems[Index].DisplayName = DefaultItems[Index].ItemClass
					? DefaultItems[Index].ItemClass->GetName()
					: TEXT("None");
			}
		}
	}
}
#endif

// Called when the game starts
void UInventoryManagerComponent::BeginPlay()
{
    Super::BeginPlay();
    RegisterInventoryManager();
    if (GetOwner()->HasAuthority())
    {
        InitializeEquipmentSlots();
        SpawnDefaultInventory();
    }
}

void UInventoryManagerComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    const bool bCanAccessWorld = !IsGarbageCollecting() && !HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) && IsValid(World) && !World->bIsTearingDown;

    // Gameplay transfers are only appropriate when removing a live component, not during PIE/GC teardown.
    if (bCanAccessWorld && !bDestroyingHierarchy && IsValid(Owner) && !Owner->IsActorBeingDestroyed() && Owner->HasAuthority())
    {
        ClearInventory();
        for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
            if (IsValid(Slot) && Slot->GetAttachedItem())
                DropItem(Slot->GetAttachedItem());
    }

    if (!IsGarbageCollecting())
        for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
            if (IsValid(Slot))
                Slot->DestroyComponent();
    EquipmentSlots.Empty();

    if (bCanAccessWorld)
        if (UInventorySubsystem* Subsystem = World->GetSubsystem<UInventorySubsystem>())
            Subsystem->UnregisterInventoryManager(this);

    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UInventoryManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		
	if (AFirstPersonCharacter* OwningChar = GetOwner<AFirstPersonCharacter>())
	{
		if (OwningChar->IsLocallyControlled() || GetNetMode() < NM_Client)
		{
			if (bCheckForItemsInVicinityOnTick)
				UpdateInventoryItemsInVicinity();
			if (bCheckForManagersInVicinityOnTick)
				UpdateInventoryManagersInVicinity();
		}
	}
}

void UInventoryManagerComponent::OnOwnerPossessed(AController* NewController)
{
	if (!NewController)
		return;

	if (NewController->IsLocalPlayerController())
	{
		UInventoryManagerComponent* DefaultInventoryManager = GetOwner()->GetClass()->GetDefaultObject<AActor>()->GetComponentByClass<UInventoryManagerComponent>();
		bool bDefaultItemCheck = DefaultInventoryManager ? DefaultInventoryManager->bCheckForItemsInVicinityOnTick : false;
		bool bDefaultManagerCheck = DefaultInventoryManager ? DefaultInventoryManager->bCheckForManagersInVicinityOnTick : false;
		
		bCheckForItemsInVicinityOnTick = bDefaultItemCheck;
		bCheckForManagersInVicinityOnTick = bDefaultManagerCheck;
	}
}

void UInventoryManagerComponent::OnOwnerUnPossessed()
{	
	if (AFirstPersonCharacter* OwningChar = GetOwner<AFirstPersonCharacter>())
	{
		if (OwningChar->IsLocallyControlled())
		{
			bCheckForItemsInVicinityOnTick = false;
			bCheckForManagersInVicinityOnTick = false;
		}
	}
}

//================================================
//===================INVENTORY====================
//================================================

void UInventoryManagerComponent::SpawnDefaultInventory()
{
	/*server check*/
	if (GetNetMode() == NM_Client)
		return;

	if (DefaultItems.IsEmpty() == false)
		SpawnInventoryItems(DefaultItems);
}

void UInventoryManagerComponent::SpawnInventoryFromLoadout(AInventoryLoadout* Loadout, bool bClearExisting)
{
    if (!IsValid(Loadout) || !GetOwner() || !GetOwner()->HasAuthority())
        return;
    if (bClearExisting) ClearInventory();

    SpawnInventoryItems(Loadout->Items);
}

void UInventoryManagerComponent::SpawnInventoryItems(TArray<FInventoryItemSpawnParams> Inventory)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
        return;
    // Equipped containers must exist before ordinary default items need storage.
    const auto SortDefaultItems = [](const FInventoryItemSpawnParams& A, const FInventoryItemSpawnParams& B)
    {
        auto AutoEquip = [](const FInventoryItemSpawnParams& Entry)
        {
            const AInventoryItem* Default = Entry.ItemClass ? Entry.ItemClass->GetDefaultObject<AInventoryItem>() : nullptr;
            const UInventoryItemComponent* Item = Default ? Default->FindComponentByClass<UInventoryItemComponent>() : nullptr;

            return Entry.bEquipOnSpawn || (Item && Item->bAutoEquip);
        };
        auto Rank = [&AutoEquip](const FInventoryItemSpawnParams& Entry)
        {
            if (!AutoEquip(Entry))
                return 2;

            const AInventoryItem* Default = Entry.ItemClass ? Entry.ItemClass->GetDefaultObject<AInventoryItem>() : nullptr;
            const UInventoryManagerComponent* Container = Default ? Default->FindComponentByClass<UInventoryManagerComponent>() : nullptr;

            return Container && (Container->SlotCapacity > 0 || !Container->EquipmentSlotConfigs.IsEmpty()) ? 0 : 1;
        };
        return Rank(A) < Rank(B);
    };

    Inventory.StableSort(SortDefaultItems);
    for (const FInventoryItemSpawnParams& Params : Inventory)
        for (int32 Index = 0; Index < Params.Quantity; ++Index)
        {
            AInventoryItem* Item = SpawnInventoryItem(Params.ItemClass);

            if (!Item) continue;

            UInventoryItemComponent* Component = GetItemComponent(Item);

            if (Component) Component->Condition = Params.Condition;

            const bool bAutoEquip = !Params.EquipmentSlotID.IsNone() || Params.bEquipOnSpawn || (Component && Component->bAutoEquip);
            const bool bEquipped = bAutoEquip && (Params.EquipmentSlotID.IsNone() ? TryEquipItem(Item) : CommitEquipment(Item, GetEquipmentSlot(Params.EquipmentSlotID)));

            if (!bEquipped && !AddItem(Item))
                UE_LOG(LogInventoryModule, Warning, TEXT("%s: default item %s could not fit; left in the world."), *GetNameSafe(GetOwner()), *GetNameSafe(Item));
        }
}

void UInventoryManagerComponent::SpawnInventory(TArray<TSubclassOf<AInventoryItem>> Items, bool bClearExisting)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
        return;
    if (bClearExisting) ClearInventory();

    TArray<FInventoryItemSpawnParams> Entries;

    for (TSubclassOf<AInventoryItem> ItemClass : Items)
    {
        FInventoryItemSpawnParams Entry;

        Entry.ItemClass = ItemClass;
        Entries.Add(Entry);
    }
    SpawnInventoryItems(Entries);
}

AInventoryItem* UInventoryManagerComponent::SpawnInventoryItem(TSubclassOf<AInventoryItem> ItemClass)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ItemClass)
        return nullptr;
    // Prevent recursive default loadouts from spawning endlessly.
    int32 ContainerDepth = 0;
    TSet<AActor*> Parents;

    for (AActor* Parent = GetOwner(); Parent; Parent = Parent->GetOwner())
    {
        if (Parents.Contains(Parent))
            return nullptr;
        Parents.Add(Parent);
        if (Cast<AInventoryItem>(Parent) && ++ContainerDepth > 2)
        {
            UE_LOG(LogInventoryModule, Warning, TEXT("Default inventory nesting exceeds supported depth."));
            return nullptr;
        }
    }

    FActorSpawnParameters Params;

    Params.Owner = GetOwner();
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return GetWorld()->SpawnActor<AInventoryItem>(ItemClass, GetOwner()->GetActorTransform(), Params);
}

void UInventoryManagerComponent::ClearInventory()
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
        return;

    TArray<AInventoryItem*> Items;

    for (UInventoryItemSlot* Slot : InventorySlots)
        if (Slot && Slot->InventoryItem.IsValid()) Items.Add(Slot->InventoryItem.Get());
    for (AInventoryItem* Item : Items) DropItem(Item);
    // Clear entries that represented unspawned items.
    InventorySlots.Empty();
    NativeOnInventoryUpdated();
}

AInventoryItem* UInventoryManagerComponent::GetEquippedItem()
{
    for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
        if (IsValid(Slot) && Slot->Config.SlotKind == EInventoryEquipmentSlotKind::MainHand)
            return Slot->GetAttachedItem();
    return nullptr;
}

//================================================
//====================VICINITY====================
//================================================

void UInventoryManagerComponent::UpdateInventoryItemsInVicinity()
{
	if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
	{		
		const FVector OwnerLocation = GetOwner() ? GetOwner()->GetActorLocation() : FVector(0);		
		TArray<AInventoryItem*> NewItemList = ISS->GetInventoryItemsInVicinity(OwnerLocation, MaxVicinityItemDistance);
				
		/*make sure there is a difference*/
		if (!ISS->AreInventoryItemListsIdentical(ItemsInVicinity, NewItemList))
		{
			ItemsInVicinity = NewItemList;

			if (OnInventoryItemsInVicinityUpdated.IsBound())
				OnInventoryItemsInVicinityUpdated.Broadcast();
		}
	}
}

TArray<AInventoryItem*> UInventoryManagerComponent::GetInventoryItemsInVicinity()
{
	return ItemsInVicinity;
}

void UInventoryManagerComponent::UpdateInventoryManagersInVicinity()
{
	if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
	{		
		FVector OwnerLocation = GetOwner()->GetActorLocation();
		FInventoryManagerVicinityCheckParameters VicinityCheckParams;

		VicinityCheckParams.IgnoredActors.Add(GetOwner());
        VicinityCheckParams.bAutoIgnoreRecursive = true;

		TArray<UInventoryManagerComponent*> NewManagerList = ISS->GetInventoryManagersNearby(OwnerLocation, MaxVicinityItemDistance, VicinityCheckParams);
		
		/*check for differences*/
		if (!ISS->AreInventoryManagerListsIdentical(ManagersInVicinity, NewManagerList))
		{
			ManagersInVicinity = NewManagerList;

			if (OnInventoryManagersInVicinityUpdated.IsBound())
				OnInventoryManagersInVicinityUpdated.Broadcast();
		}
	}
}

TArray< UInventoryManagerComponent*> UInventoryManagerComponent::GetInventoryManagersInVicinity()
{
	return ManagersInVicinity;
}

//================================================
//================EQUIPMENT SLOTS=================
//================================================

void UInventoryManagerComponent::InitializeEquipmentSlots()
{
    if (bEquipmentInitialized || !GetOwner() || !GetOwner()->HasAuthority())
        return;
    bEquipmentInitialized = true;

    TSet<FName> IDs;

    for (const FInventoryEquipmentSlotConfig& Entry : EquipmentSlotConfigs)
    {
        if (Entry.SlotID.IsNone() || IDs.Contains(Entry.SlotID))
        {
            UE_LOG(LogInventoryModule, Warning, TEXT("Ignoring empty or duplicate equipment slot ID."));
            continue;
        }
        IDs.Add(Entry.SlotID);

        UClass* SlotClass = EquipmentSlotComponentClass ? EquipmentSlotComponentClass.Get() : UInventoryAttachmentComponent::StaticClass();
        UInventoryAttachmentComponent* Slot = NewObject<UInventoryAttachmentComponent>(GetOwner(), SlotClass, MakeUniqueObjectName(GetOwner(), SlotClass, Entry.SlotID), RF_Transient);

        Slot->Config = Entry;
        Slot->InventoryManager = this;
        if (Slot->Config.SlotKind == EInventoryEquipmentSlotKind::MainHand && Slot->Config.AttachmentSocket.IsNone())
            if (AFirstPersonCharacter* Character = Cast<AFirstPersonCharacter>(GetOwner()))
                Slot->Config.AttachmentSocket = Character->RightHandSocketName;
        EquipmentSlots.Add(Slot);
        Slot->RegisterComponent();
    }
    // Registration never spawns items; only this manager owns default initialization.
    for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
        if (Slot->Config.DefaultItemClass)
        {
            AInventoryItem* Item = SpawnInventoryItem(Slot->Config.DefaultItemClass);

            if (Item && !CommitEquipment(Item, Slot) && !AddItem(Item))
                UE_LOG(LogInventoryModule, Warning, TEXT("Default equipment %s could not fit; left in world."), *GetNameSafe(Item));
        }
}

UInventoryAttachmentComponent* UInventoryManagerComponent::FindEquipmentSlot(AInventoryItem* Item, bool bIncludeHands) const
{
    if (!IsValid(Item))
        return nullptr;
    // Specialized slots across this manager and its directly equipped containers come before hands.
    for (UInventoryManagerComponent* Manager : GetSearchManagers())
        if (Manager->bCanEquipItems && !Manager->WouldCreateContainmentCycle(Item))
            for (UInventoryAttachmentComponent* Slot : Manager->EquipmentSlots)
                if (IsValid(Slot) && Slot->Config.SlotKind == EInventoryEquipmentSlotKind::Equipment && Slot->CanAcceptItem(Item))
                    return Slot;
    if (bIncludeHands && bCanEquipItems && !WouldCreateContainmentCycle(Item))
        for (EInventoryEquipmentSlotKind Kind : {EInventoryEquipmentSlotKind::MainHand, EInventoryEquipmentSlotKind::OffHand})
            for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
                if (IsValid(Slot) && Slot->Config.SlotKind == Kind && Slot->CanAcceptItem(Item))
                    return Slot;
    return nullptr;
}

UInventoryAttachmentComponent* UInventoryManagerComponent::GetEquipmentSlot(FName ID)
{
    for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
        if (IsValid(Slot) && Slot->Config.SlotID == ID)
            return Slot;
    return nullptr;
}

UInventoryAttachmentComponent* UInventoryManagerComponent::GetEquipmentSlotByClass(TSubclassOf<AInventoryItem> ItemClass)
{
    if (!ItemClass)
        return nullptr;
    for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
        if (IsValid(Slot) && Slot->AcceptsItemClass(ItemClass->GetDefaultObject<AInventoryItem>()))
            return Slot;
    return nullptr;
}

//================================================
//===================EQUIPPING====================
//================================================

void UInventoryManagerComponent::Equip(AInventoryItem* Item)
{
    TryEquipItem(Item);
}

void UInventoryManagerComponent::EquipToEquipmentSlot(AInventoryItem* Item, UInventoryAttachmentComponent* EquipmentSlot)
{
    CommitEquipment(Item, EquipmentSlot);
}

/*callback function - should be triggered by the item itself*/
void UInventoryManagerComponent::OnEquipFinished(AInventoryItem* Item)
{
    if (!IsValid(Item))
        return;

    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component || !Component->AttachmentSlot)
        return;
    if (Component->AttachmentSlot->Config.SlotKind == EInventoryEquipmentSlotKind::MainHand)
        EquippedItem = Item;
    PendingEquip = nullptr;
    OnItemEquipped.Broadcast(Item);
}

void UInventoryManagerComponent::Unequip(AInventoryItem* Item)
{
    TryPutAwayItem(Item);
}

void UInventoryManagerComponent::OnUnequipFinished(AInventoryItem* Item)
{
    if (EquippedItem == Item) EquippedItem = nullptr;
    NativeOnInventoryUpdated();
}

bool UInventoryManagerComponent::ShouldAutoEquip(AInventoryItem* Item, bool bItemPickedUp)
{
	if (!Item)
		return false;

	if (UInventoryItemComponent* ItemComp = GetItemComponent(Item))
	{
		if (ItemComp->bAutoEquip)
			return true;
	}

	return false;
}

bool UInventoryManagerComponent::TryEquipItem(AInventoryItem* Item)
{
    UInventoryAttachmentComponent* Slot = FindEquipmentSlot(Item);

    return Slot && Slot->InventoryManager && Slot->InventoryManager->CommitEquipment(Item, Slot, Cast<AFirstPersonCharacter>(GetOwner()));
}

bool UInventoryManagerComponent::TryPutAwayItem(AInventoryItem* Item)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
        return false;

    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component || !Component->AttachmentSlot)
        return false;

    const TArray<UInventoryManagerComponent*> Accessible = GetSearchManagers();
    UInventoryManagerComponent* Destination = Component->PreviousStorage.Get();

    if (!Accessible.Contains(Destination) || !IsValid(Destination) || !Destination->CanStoreLocally(Item))
        Destination = FindStorageForItem(Item);
    if (!Destination)
        return false;
    // A successful put-away releases the equipment slot only after a destination has been validated.
    UInventoryManagerComponent* Holder = Component->InventoryManager;
    IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item);
    AFirstPersonCharacter* User = Cast<AFirstPersonCharacter>(GetOwner());

    if (Interface) Interface->StartUnequipping(User, Component, Holder);

    const bool bStored = Destination->CommitStorage(Item);

    if (Interface) Interface->StopUnequipping(User, Component, Holder, bStored ? EInventoryItemOperationEndReason::Completed : EInventoryItemOperationEndReason::Interrupted);
    if (bStored) NativeOnInventoryUpdated();
    return bStored;
}

bool UInventoryManagerComponent::CommitEquipment(AInventoryItem* Item, UInventoryAttachmentComponent* Slot, AFirstPersonCharacter* User)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !bCanEquipItems || !IsValid(Slot) ||
        Slot->InventoryManager != this || !EquipmentSlots.Contains(Slot) || !Slot->CanAcceptItem(Item) ||
        WouldCreateContainmentCycle(Item))
        return false;

    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component)
        return false;

    UInventoryManagerComponent* Previous = Component->InventoryManager;

    if (Previous) Previous->ReleaseItem(Item);
    RegisterItem(Item);
    Slot->AttachedItem = Item;
    Component->AttachmentSlot = Slot;
    Component->SetItemPresence(EItemPresence::Attached);
    Component->DisableCollision();
    Slot->ApplyAttachment();
    if (Slot->Config.SlotKind == EInventoryEquipmentSlotKind::MainHand) EquippedItem = Item;
    if (Previous && Previous != this) Previous->NativeOnInventoryUpdated();
    Component->BeginEquip(User);
    NativeOnInventoryUpdated();
    return true;
}

//================================================
//===================QUICKSLOTS===================
//================================================

void UInventoryManagerComponent::AssignToQuickslot(AInventoryItem* ActorToAssign, EQuickslot Quickslot)
{
	/*safety check*/
	if (ActorToAssign == nullptr)
		return;

	Quickslots[(uint8)Quickslot] = ActorToAssign;
}

void UInventoryManagerComponent::EquipQuickslot(EQuickslot Quickslot)
{
	if (Quickslots[(uint8)Quickslot] != nullptr)
		Equip(Quickslots[(uint8)Quickslot]);
}

AInventoryItem* UInventoryManagerComponent::GetQuickslotItem(EQuickslot Quickslot)
{
	return Quickslots[(uint8)Quickslot];
}

//================================================
//================ITEM MANAGEMENT=================
//================================================

//const TArray<AInventoryItem*> UInventoryManagerComponent::GetInventory() const
//{
//	return Inventory;
//}
const TArray<class UInventoryItemSlot*> UInventoryManagerComponent::GetInventorySlots() const
{
	return InventorySlots;
}

const TArray<class UInventoryItemSlot*> UInventoryManagerComponent::GetInventorySlotsOfSize(EItemSize ItemSize)
{
	TArray<UInventoryItemSlot*> FilteredItems;

	for (UInventoryItemSlot* Item : InventorySlots)
	{
		if (!Item)
			continue;

		if (UInventoryItemComponent* ItemComp = Item->ItemClass->GetDefaultObject<AInventoryItem>()->GetItemComponent())
		{
			/*check size*/
			if (ItemComp->Size == ItemSize)
				FilteredItems.Add(Item);
		}
	}

	return FilteredItems;
}

bool UInventoryManagerComponent::ContainsItem(AInventoryItem* Item)
{
	/*safety check*/
	if (!Item)
		return false;

	/*look through items and check to see if this item exists*/
	for (UInventoryItemSlot* ItemSlot : InventorySlots)
	{
		if (!IsValid(ItemSlot))
			continue;

		if (ItemSlot->InventoryItem == Item)
			return true;
	}
	
	return false;
}

bool UInventoryManagerComponent::AddItem(AInventoryItem* Item)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
        return false;

    UInventoryManagerComponent* Destination = FindStorageForItem(Item);

    return Destination && Destination->CommitStorage(Item);
}

bool UInventoryManagerComponent::RemoveItem(AInventoryItem* Item)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValid(Item))
        return false;

    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component || Component->InventoryManager != this)
        return false;
    ReleaseItem(Item);
    Component->SetItemPresence(EItemPresence::World);
    Component->EquipState = EEquipState::NONE;
    Item->SetOwner(nullptr);
    NativeOnInventoryUpdated();
    return true;
}

UInventoryAttachmentComponent* UInventoryManagerComponent::FindPickupHandSlot(AInventoryItem* Item) const
{
    if (!bCanEquipItems || !IsValid(Item) || WouldCreateContainmentCycle(Item))
        return nullptr;
    // A held pickup deliberately targets hands, including an occupied hand for a safe swap.
    for (EInventoryEquipmentSlotKind Kind : {EInventoryEquipmentSlotKind::MainHand, EInventoryEquipmentSlotKind::OffHand})
        for (UInventoryAttachmentComponent* Slot : EquipmentSlots)
            if (IsValid(Slot) && Slot->InventoryManager == this && Slot->Config.SlotKind == Kind && Slot->AcceptsItemClass(Item))
                return Slot;
    return nullptr;
}

bool UInventoryManagerComponent::CanPickup(AInventoryItem* Item, bool bLongHeld)
{
    if (!IsValid(Item))
        return false;

    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component || Component->GetItemPresence() != EItemPresence::World ||
        !IInventoryItemInterface::Execute_CanBePickedUp(Item))
        return false;
    if (bLongHeld)
        return FindPickupHandSlot(Item) != nullptr;
    return FindEquipmentSlot(Item, false) != nullptr || FindStorageForItem(Item) != nullptr;
}

bool UInventoryManagerComponent::PickupItem(AInventoryItem* Item, const FInteractionContext& Context)
{
    UInventoryAttachmentComponent* Slot = nullptr;
    bool bPickedUp = false;

    if (!GetOwner() || !GetOwner()->HasAuthority() || !CanPickup(Item, Context.bLongHeld))
        return false;
    if (Context.bLongHeld)
    {
        Slot = FindPickupHandSlot(Item);
        bPickedUp = Slot && TryEquipDraggedItem(Item, Slot, nullptr, Slot->GetAttachedItem());
    }
    else
    {
        // Ordinary pickup fills an empty specialized slot before trying carried storage.
        // Never use the drag/swap path or displace an existing item automatically.
        Slot = FindEquipmentSlot(Item, false);
        if (Slot && IsValid(Slot->InventoryManager))
            bPickedUp = Slot->InventoryManager->CommitEquipment(Item, Slot, Cast<AFirstPersonCharacter>(GetOwner()));
        if (!bPickedUp)
            bPickedUp = AddItem(Item);
    }
    if (!bPickedUp)
        return false;
    OnItemPickedUp.Broadcast(this, GetOwner(), Item);
    if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item))
        Interface->OnItemPickedUp(GetOwner(), Context);
    NativeOnInventoryUpdated();
    return true;
}

void UInventoryManagerComponent::DropItem(AInventoryItem* Item)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValid(Item))
        return;

    UInventoryItemComponent* Component = GetItemComponent(Item);
    UInventoryManagerComponent* Source = Component ? Component->InventoryManager : nullptr;
    AActor* DropActor = GetOwner();
    FTransform DropTransform;

    if (!Component || !IsValid(Source) || !GetSearchManagers().Contains(Source))
        return;
    while (Cast<AInventoryItem>(DropActor) && DropActor->GetOwner())
        DropActor = DropActor->GetOwner();
    if (!Item->FindSafeDropTransform(DropActor, DropTransform))
        return;
    Item->PrepareDropTransform(DropTransform);
    if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item))
        Interface->StartDrop(Cast<AFirstPersonCharacter>(DropActor), Component, Source);
    if (!Source->RemoveItem(Item))
        return;
    if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item))
    {
        Interface->OnItemDropped(DropActor);
        Interface->StopDrop(Cast<AFirstPersonCharacter>(DropActor), Component, Source, EInventoryItemOperationEndReason::Completed);
    }
    if (UInventorySubsystem* Subsystem = GetWorld()->GetSubsystem<UInventorySubsystem>())
        Subsystem->RegisterInventoryItem(Item);
    UpdateInventoryItemsInVicinity();
    NativeOnInventoryUpdated();
}

bool UInventoryManagerComponent::RequestEquipDraggedItem(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource)
{
    if (!IsValid(GetOwner()) || !IsValid(Target) || !IsValid(Item))
        return false;
    if (GetOwner()->HasAuthority())
        return TryEquipDraggedItem(Item, Target, ExpectedSource, Target->GetAttachedItem());
    ServerEquipDraggedItem(Item, Target, ExpectedSource, Target->GetAttachedItem());
    return true; // Accepted for server validation, not an optimistic inventory mutation.
}

bool UInventoryManagerComponent::RequestDropDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource)
{
    if (!IsValid(GetOwner()) || !IsValid(Item))
        return false;
    if (GetOwner()->HasAuthority())
        return TryDropDraggedItem(Item, ExpectedSource);
    ServerDropDraggedItem(Item, ExpectedSource);
    return true;
}

bool UInventoryManagerComponent::RequestStoreDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource)
{
    if (!IsValid(GetOwner()) || !IsValid(Target) || !IsValid(Item))
        return false;
    if (GetOwner()->HasAuthority())
        return TryStoreDraggedItem(Item, Target, ExpectedSource);
    ServerStoreDraggedItem(Item, Target, ExpectedSource);
    return true; // The server decides whether the transfer can commit.
}

bool UInventoryManagerComponent::TryEquipDraggedItem(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource, AInventoryItem* ExpectedEquipment)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bProcessingDragRequest || !bCanEquipItems || !IsValid(Target) || !EquipmentSlots.Contains(Target) || Target->InventoryManager != this || !CanAccessDragSource(Item, ExpectedSource, true) || WouldCreateContainmentCycle(Item))
        return false;

    AInventoryItem* Displaced = Target->GetAttachedItem();
    UInventoryItemComponent* IncomingComponent = GetItemComponent(Item);
    UInventoryItemComponent* DisplacedComponent = GetItemComponent(Displaced);
    UInventoryItemSlot* SourceEntry = nullptr;
    AFirstPersonCharacter* User = Cast<AFirstPersonCharacter>(GetOwner());

    if (Displaced != ExpectedEquipment || Displaced == Item)
        return false;
    if (IsValid(Displaced) && (!DisplacedComponent || DisplacedComponent->InventoryManager != this || DisplacedComponent->AttachmentSlot != Target))
        return false;

    // Compatible drops equip/swap. A mismatched item targets the inventory of the
    // exact equipped occupant observed by the request, never another container.
    if (!Target->AcceptsItemClass(Item))
    {
        UInventoryManagerComponent* Storage = Target->GetAttachedInventoryManager();

        return IsValid(Storage) && TryStoreDraggedItem(Item, Storage, ExpectedSource);
    }

    TGuardValue<bool> RequestGuard(bProcessingDragRequest, true);

    if (!Displaced)
    {
        const bool bEquipped = CommitEquipment(Item, Target, User);

        if (bEquipped)
            UpdateInventoryItemsInVicinity();
        return bEquipped;
    }

    if (IncomingComponent->GetItemPresence() == EItemPresence::Attached)
    {
        UInventoryAttachmentComponent* SourceSlot = IncomingComponent->AttachmentSlot;
        const bool bSwapSlots = SourceSlot->AcceptsItemClass(Displaced);
        UInventoryManagerComponent* Storage = bSwapSlots ? nullptr : FindStorageForItem(Displaced);
        UInventoryItemSlot* StorageEntry = nullptr;

        if (!bSwapSlots && !Storage)
            return false;
        if (!bSwapSlots)
        {
            StorageEntry = NewObject<UInventoryItemSlot>(Storage);
            if (!StorageEntry)
                return false;
            StorageEntry->InventoryItem = Displaced;
            StorageEntry->ItemClass = Displaced->GetClass();
            StorageEntry->SetOwner(Storage);
        }
        // Both destinations were validated before either source is released.
        ReleaseItem(Item);
        ReleaseItem(Displaced);
        RegisterItem(Item);
        Target->AttachedItem = Item;
        IncomingComponent->AttachmentSlot = Target;
        IncomingComponent->SetItemPresence(EItemPresence::Attached);
        IncomingComponent->DisableCollision();
        Target->ApplyAttachment();
        if (bSwapSlots)
        {
            RegisterItem(Displaced);
            SourceSlot->AttachedItem = Displaced;
            DisplacedComponent->AttachmentSlot = SourceSlot;
            DisplacedComponent->SetItemPresence(EItemPresence::Attached);
            DisplacedComponent->DisableCollision();
            SourceSlot->ApplyAttachment();
        }
        else
        {
            Storage->InventorySlots.Add(StorageEntry);
            Storage->RegisterItem(Displaced);
            DisplacedComponent->EquipState = EEquipState::NONE;
            DisplacedComponent->SetItemPresence(EItemPresence::Storage);
            DisplacedComponent->DisableCollision();
        }
        EquippedItem = GetEquippedItem();
        if (bSwapSlots)
            DisplacedComponent->BeginEquip(User);
        else if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Displaced))
        {
            Interface->StartUnequipping(User, DisplacedComponent, this);
            Interface->OnItemStored(Storage->GetOwner());
            Interface->StopUnequipping(User, DisplacedComponent, this, EInventoryItemOperationEndReason::Completed);
        }
        IncomingComponent->BeginEquip(User);
        if (Storage && Storage != this)
            Storage->NativeOnInventoryUpdated();
        NativeOnInventoryUpdated();
        return true;
    }

    if (!ExpectedSource)
    {
        // Ground pickup swaps use the same floor search and DropItem lifecycle as a manual drop.
        FTransform DropTransform;

        if (!Displaced->FindSafeDropTransform(GetOwner(), DropTransform))
            return false;
        DropItem(Displaced);
        if (Displaced->GetItemPresence() != EItemPresence::World || Target->IsItemEquipped())
            return false;
        const bool bEquipped = CommitEquipment(Item, Target, User);

        UpdateInventoryItemsInVicinity();
        return bEquipped;
    }

    // Reject containment cycles (e.g. exchanging a backpack with an item inside that backpack).
    if (ExpectedSource->WouldCreateContainmentCycle(Displaced) || ExpectedSource->SlotCapacity == 0 || !ExpectedSource->IsItemSizeAllowed(Displaced->GetItemSize()))
        return false;

    int32 UsedSlots = 0;
    int32 ExtraSmallCount = 0;

    for (UInventoryItemSlot* Entry : ExpectedSource->InventorySlots)
    {
        if (!IsValid(Entry))
            continue;
        if (Entry->InventoryItem == Item)
            SourceEntry = Entry;
        const EItemSize Size = Entry->InventoryItem == Item ? Displaced->GetItemSize() : Entry->GetItemSize();

        if (Size == EItemSize::ExtraSmall)
            ++ExtraSmallCount;
        else
            UsedSlots += GetItemSlotSize(Size);
    }
    if (!SourceEntry || UsedSlots + ExtraSmallCount / INVENTORY_XS_ITEMS_PER_SLOT > ExpectedSource->SlotCapacity)
        return false;

    UInventoryItemSlot* ReplacementEntry = NewObject<UInventoryItemSlot>(ExpectedSource);

    if (!ReplacementEntry)
        return false;
    ReplacementEntry->InventoryItem = Displaced;
    ReplacementEntry->ItemClass = Displaced->GetClass();
    ReplacementEntry->SetOwner(ExpectedSource);
    // Commit both ownership changes before notifying gameplay/UI listeners.
    ExpectedSource->ReleaseItem(Item);
    ReleaseItem(Displaced);
    ExpectedSource->InventorySlots.Add(ReplacementEntry);
    ExpectedSource->RegisterItem(Displaced);
    DisplacedComponent->SetItemPresence(EItemPresence::Storage);
    DisplacedComponent->EquipState = EEquipState::NONE;
    DisplacedComponent->DisableCollision();
    RegisterItem(Item);
    Target->AttachedItem = Item;
    IncomingComponent->AttachmentSlot = Target;
    IncomingComponent->SetItemPresence(EItemPresence::Attached);
    IncomingComponent->DisableCollision();
    Target->ApplyAttachment();
    if (Target->Config.SlotKind == EInventoryEquipmentSlotKind::MainHand)
        EquippedItem = Item;
    if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Displaced))
    {
        Interface->StartUnequipping(User, DisplacedComponent, this);
        Interface->OnItemStored(ExpectedSource->GetOwner());
        Interface->StopUnequipping(User, DisplacedComponent, this, EInventoryItemOperationEndReason::Completed);
    }
    IncomingComponent->BeginEquip(User);
    ExpectedSource->NativeOnInventoryUpdated();
    NativeOnInventoryUpdated();
    return true;
}

bool UInventoryManagerComponent::TryDropDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bProcessingDragRequest || !IsValid(ExpectedSource) || !GetSearchManagers().Contains(ExpectedSource) || !CanAccessDragSource(Item, ExpectedSource, true))
        return false;

    TGuardValue<bool> RequestGuard(bProcessingDragRequest, true);

    DropItem(Item);
    return IsValid(Item) && Item->GetItemPresence() == EItemPresence::World;
}

bool UInventoryManagerComponent::TryStoreDraggedItem(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || bProcessingDragRequest || !IsValid(Target) || !GetSearchManagers().Contains(Target) || !CanAccessDragSource(Item, ExpectedSource, true))
        return false;
    if (Target == ExpectedSource && Item->GetItemPresence() == EItemPresence::Storage)
        return true;

    TGuardValue<bool> RequestGuard(bProcessingDragRequest, true);

    // Store in the displayed container only; never silently redirect to another pocket.
    if (!Target->CommitStorage(Item))
        return false;
    if (!ExpectedSource)
    {
        OnItemPickedUp.Broadcast(this, GetOwner(), Item);
        if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item))
            Interface->OnItemPickedUp(GetOwner(), FInteractionContext(false));
    }
    UpdateInventoryItemsInVicinity();
    NativeOnInventoryUpdated();
    return true;
}

void UInventoryManagerComponent::ServerEquipDraggedItem_Implementation(AInventoryItem* Item, UInventoryAttachmentComponent* Target, UInventoryManagerComponent* ExpectedSource, AInventoryItem* ExpectedEquipment)
{
    TryEquipDraggedItem(Item, Target, ExpectedSource, ExpectedEquipment);
}

void UInventoryManagerComponent::ServerDropDraggedItem_Implementation(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource)
{
    TryDropDraggedItem(Item, ExpectedSource);
}

void UInventoryManagerComponent::ServerStoreDraggedItem_Implementation(AInventoryItem* Item, UInventoryManagerComponent* Target, UInventoryManagerComponent* ExpectedSource)
{
    TryStoreDraggedItem(Item, Target, ExpectedSource);
}

bool UInventoryManagerComponent::CanAccessDragSource(AInventoryItem* Item, UInventoryManagerComponent* ExpectedSource, bool bAllowEquippedItems) const
{
    UInventoryItemComponent* Component = IsValid(Item) ? Item->GetItemComponent() : nullptr;

    if (!Component || !GetOwner() || Component->InventoryManager != ExpectedSource || Component->EquipState == EEquipState::Equipping || Component->EquipState == EEquipState::Unequipping)
        return false;
    if (!ExpectedSource)
        return Component->GetItemPresence() == EItemPresence::World && IInventoryItemInterface::Execute_CanBePickedUp(Item) && FVector::DistSquared(Item->GetActorLocation(), GetOwner()->GetActorLocation()) <= FMath::Square(MaxVicinityItemDistance);
    if (bAllowEquippedItems && ExpectedSource == this && Component->GetItemPresence() == EItemPresence::Attached)
    {
        UInventoryAttachmentComponent* Hand = Component->AttachmentSlot;

        return IsValid(Hand) && EquipmentSlots.Contains(Hand) && Hand->InventoryManager == this && Hand->GetAttachedItem() == Item;
    }
    // Only the player's carried storage is accepted; never pull items from another player's inventory.
    return IsValid(ExpectedSource) && GetSearchManagers().Contains(ExpectedSource) && Component->GetItemPresence() == EItemPresence::Storage && ExpectedSource->ContainsItem(Item);
}

void UInventoryManagerComponent::StoreItem(AInventoryItem* Item)
{
    AddItem(Item);
}

void UInventoryManagerComponent::RegisterItem(AInventoryItem* Item)
{
    if (UInventoryItemComponent* Component = GetItemComponent(Item))
    {
        Item->SetOwner(GetOwner());
        Component->InventoryManager = this;
    }
}

UInventoryManagerComponent* UInventoryManagerComponent::FindStorageForItem(AInventoryItem* Item) const
{
    for (UInventoryManagerComponent* Manager : GetSearchManagers())
        if (IsValid(Manager) && Manager->CanStoreLocally(Item))
            return Manager;
    return nullptr;
}

bool UInventoryManagerComponent::CanStoreLocally(AInventoryItem* Item) const
{
    if (!IsValid(Item) || !Item->FindComponentByClass<UInventoryItemComponent>() || !IsItemSizeAllowed(Item->GetItemSize()) || WouldCreateContainmentCycle(Item))
        return false;
    for (UInventoryItemSlot* Slot : InventorySlots)
        if (Slot && Slot->InventoryItem == Item)
            return true;
    return GetRemainingItemCountForSize(Item->GetItemSize()) > 0;
}

bool UInventoryManagerComponent::IsItemSizeAllowed(EItemSize Size) const
{
    // Reject invalid enum values as well as sizes above the configured maximum.
    const auto Rank = [](EItemSize Value) -> int32
    {
        switch (Value)
        {
            case EItemSize::ExtraSmall: return 0;
            case EItemSize::Small: return 1;
            case EItemSize::Medium: return 2;
            case EItemSize::Large: return 3;
            case EItemSize::ExtraLarge: return 4;
            default: return INDEX_NONE;
        }
    };
    const int32 ItemRank = Rank(Size);
    const int32 LimitRank = Rank(MaxItemSize);

    return ItemRank != INDEX_NONE && LimitRank != INDEX_NONE && ItemRank <= LimitRank;
}

bool UInventoryManagerComponent::WouldCreateContainmentCycle(AInventoryItem* Item) const
{
    TSet<const UInventoryManagerComponent*> Visited;
    const UInventoryManagerComponent* Current = this;

    while (Current)
    {
        if (Visited.Contains(Current) || Current->GetOwner() == Item)
            return true;
        Visited.Add(Current);

        const AInventoryItem* Parent = Cast<AInventoryItem>(Current->GetOwner());
        const UInventoryItemComponent* ParentItem = Parent ? Parent->FindComponentByClass<UInventoryItemComponent>() : nullptr;

        Current = ParentItem ? ParentItem->InventoryManager : nullptr;
    }
    return false;
}

UInventoryItemComponent* UInventoryManagerComponent::GetItemComponent(AInventoryItem* Item)
{
	if (!Item)
		return nullptr;

	return IsValid(Item) ? Item->FindComponentByClass<UInventoryItemComponent>() : nullptr;
}

void UInventoryManagerComponent::NativeOnInventoryUpdated()
{
    UWorld* World = GetWorld();

    // World subsystems and Blueprint/UI listeners may already be gone during component destruction.
    if (IsGarbageCollecting() || HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) || !IsValid(World) || World->bIsTearingDown)
        return;

    if (UInventorySubsystem* Subsystem = World->GetSubsystem<UInventorySubsystem>())
    {
        Subsystem->NativeOnSelectedInventoryManagerUpdated(this);
        UInventoryAttachmentComponent* Selected = Subsystem->GetSelectedEquipmentSlot();

        if (IsValid(Selected) && Selected->InventoryManager == this)
            Subsystem->SetSelectedEquipmentSlot(Selected);
    }

    if (OnInventoryUpdated.IsBound())
        OnInventoryUpdated.Broadcast();
}

void UInventoryManagerComponent::OnRep_InventoryContents()
{
    NativeOnInventoryUpdated();
}

TArray<UInventoryManagerComponent*> UInventoryManagerComponent::GetSearchManagers() const
{
    TArray<UInventoryManagerComponent*> Result;
    TArray<UInventoryAttachmentComponent*> Ordered = EquipmentSlots;

    const auto SortSlotsByPriority = [](const UInventoryAttachmentComponent& A, const UInventoryAttachmentComponent& B)
    {
        return A.Config.StoragePriority > B.Config.StoragePriority;
    };

    Result.Add(const_cast<UInventoryManagerComponent*>(this));
    Ordered.RemoveAll([](UInventoryAttachmentComponent* Slot) { return !IsValid(Slot); });
    Ordered.StableSort(SortSlotsByPriority);
    for (UInventoryAttachmentComponent* Slot : Ordered)
        if (IsValid(Slot))
            if (UInventoryManagerComponent* Child = Slot->GetAttachedInventoryManager())
                Result.AddUnique(Child);
    return Result;
}

bool UInventoryManagerComponent::CommitStorage(AInventoryItem* Item)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !CanStoreLocally(Item))
        return false;
    if (ContainsItem(Item))
        return true;

    UInventoryItemComponent* Component = GetItemComponent(Item);
    UInventoryManagerComponent* Previous = Component->InventoryManager;

    // Allocate destination before releasing the source. No failure paths mutate the item.
    UInventoryItemSlot* Entry = NewObject<UInventoryItemSlot>(this);

    if (!Entry)
        return false;
    Entry->InventoryItem = Item;
    Entry->ItemClass = Item->GetClass();
    Entry->SetOwner(this);

    if (Previous) Previous->ReleaseItem(Item);
    InventorySlots.Add(Entry);
    RegisterItem(Item);
    Component->EquipState = EEquipState::NONE;
    Component->SetItemPresence(EItemPresence::Storage);
    Component->DisableCollision();
    if (IInventoryItemInterface* Interface = Cast<IInventoryItemInterface>(Item))
        Interface->OnItemStored(GetOwner());
    if (Previous && Previous != this) Previous->NativeOnInventoryUpdated();
    NativeOnInventoryUpdated();
    return true;
}

void UInventoryManagerComponent::ReleaseItem(AInventoryItem* Item)
{
    UInventoryItemComponent* Component = GetItemComponent(Item);

    if (!Component || Component->InventoryManager != this)
        return;
    if (Component->ItemPresence == EItemPresence::Storage)
        Component->PreviousStorage = this;
    for (int32 Index = InventorySlots.Num() - 1; Index >= 0; --Index)
        if (InventorySlots[Index] && InventorySlots[Index]->InventoryItem == Item)
        {
            InventorySlots[Index]->SetOwner(nullptr);
            InventorySlots.RemoveAt(Index);
        }
    if (Component->AttachmentSlot)
    {
        Component->AttachmentSlot->AttachedItem = nullptr;
        Component->AttachmentSlot = nullptr;
    }
    if (EquippedItem == Item) EquippedItem = nullptr;
    Component->InventoryManager = nullptr;
}

//================================================
//=====================SLOTS======================
//================================================

void UInventoryManagerComponent::MoveInventorySlotToInventory(UInventoryItemSlot* InventorySlot)
{
    if (!InventorySlot || !GetOwner() || !GetOwner()->HasAuthority())
        return;
    if (InventorySlot->InventoryItem.IsValid())
    {
        AddItem(InventorySlot->InventoryItem.Get());
        return;
    }
    if (!CanInventorySlotFitInInventory(InventorySlot))
        return;

    UInventoryManagerComponent* Previous = InventorySlot->GetOwner();

    if (Previous == this)
        return;
    if (Previous) Previous->RemoveInventorySlotFromInventory(InventorySlot);
    AddInventorySlotToInventory(InventorySlot);
}

bool UInventoryManagerComponent::CanInventorySlotFitInInventory(UInventoryItemSlot* InventorySlot)
{
	if (!InventorySlot)
		return false;

	return GetRemainingItemCountForSize(InventorySlot->GetItemSize()) > 0;
}

void UInventoryManagerComponent::AddInventorySlotToInventory(UInventoryItemSlot* InventorySlot)
{
    if (!InventorySlot || !GetOwner() || !GetOwner()->HasAuthority())
        return;
    if (InventorySlot->InventoryItem.IsValid())
    {
        AddItem(InventorySlot->InventoryItem.Get());
        return;
    }
    if (InventorySlots.Contains(InventorySlot) || !CanInventorySlotFitInInventory(InventorySlot))
        return;
    InventorySlots.Add(InventorySlot);
    InventorySlot->SetOwner(this);
    InventorySlot->OnAddedToInventoryManager(this);
    NativeOnInventoryUpdated();
}

void UInventoryManagerComponent::RemoveInventorySlotFromInventory(UInventoryItemSlot* InventorySlot)
{
	if (!InventorySlot || !GetOwner() || !GetOwner()->HasAuthority())
		return;

	
	InventorySlots.Remove(InventorySlot);

	/*unregister the inventory manager from this item slot*/
	if (InventorySlot->GetOwner() == this)
		InventorySlot->SetOwner(nullptr);

	InventorySlot->OnRemovedFromInventoryManager(this);

	NativeOnInventoryUpdated();	
}

int32 UInventoryManagerComponent::GetMaxSlotCapacity() const
{
	return SlotCapacity;
}

int32 UInventoryManagerComponent::GetRemainingSlotCapacity() const
{	
	return FMath::Max(0, SlotCapacity - GetUsedSlotCapacity());
}

int32 UInventoryManagerComponent::GetUsedSlotCapacity() const
{
	int32 UsedSlots = 0;
	
	for (UInventoryItemSlot* ItemSlot : InventorySlots)
	{
        if (!IsValid(ItemSlot)) continue;

		const int32 ItemSize = GetItemSlotSize(ItemSlot->GetItemSize());

		UsedSlots += ItemSize;
	}

	return UsedSlots + GetUsedItemCountForSize(EItemSize::ExtraSmall) / INVENTORY_XS_ITEMS_PER_SLOT;
}

int32 UInventoryManagerComponent::GetMaxItemCountForSize(EItemSize Size) const
{
	const int32 InventoryCapacity = SlotCapacity;
	const int32 ItemSlotSize = GetItemSlotSize(Size);

	if (InventoryCapacity == 0 || !IsItemSizeAllowed(Size))
		return 0;
	if (Size == EItemSize::ExtraSmall)
		return InventoryCapacity * INVENTORY_XS_ITEMS_PER_SLOT + INVENTORY_XS_ITEMS_PER_SLOT - 1;

	return InventoryCapacity / ItemSlotSize;
}

int32 UInventoryManagerComponent::GetRemainingItemCountForSize(EItemSize Size) const
{
	const int32 RemainingSlots = GetRemainingSlotCapacity();
	const int32 ItemSlotSize = GetItemSlotSize(Size);

	if (SlotCapacity == 0 || !IsItemSizeAllowed(Size) || GetUsedSlotCapacity() > SlotCapacity)
		return 0;
	if (Size == EItemSize::ExtraSmall)
		return RemainingSlots * INVENTORY_XS_ITEMS_PER_SLOT + INVENTORY_XS_ITEMS_PER_SLOT - 1 - GetUsedItemCountForSize(Size) % INVENTORY_XS_ITEMS_PER_SLOT;

	if (ItemSlotSize == 0)
	{
		return 0;
	}

	return RemainingSlots / ItemSlotSize;
}

int32 UInventoryManagerComponent::GetUsedItemCountForSize(EItemSize Size) const
{	
	int32 ConsumedCapacity = 0;

	for (UInventoryItemSlot* ItemSlot : InventorySlots)
	{
		if (!IsValid(ItemSlot))
			continue;

		if (ItemSlot->GetItemSize() == Size)
		{
			ConsumedCapacity += 1;
		}
	}
	
	return ConsumedCapacity;
}

int32 UInventoryManagerComponent::GetItemSlotSize(EItemSize Size) const
{
	switch (Size)
	{
		case EItemSize::ExtraSmall:
			return 0; // Charged by complete groups in GetUsedSlotCapacity.
		case EItemSize::Small:
			return INVENTORY_SLOT_SIZE_SM;			
		case EItemSize::Medium:
			return INVENTORY_SLOT_SIZE_MD;			
		case EItemSize::Large:
			return INVENTORY_SLOT_SIZE_LG;			
		case EItemSize::ExtraLarge:
			return INVENTORY_SLOT_SIZE_XLG;			
		default:
			return INVENTORY_SLOT_SIZE_SM;			
	}
}

/* CreateInventoryItemSlot() - Creates an Inventory Item Slot
*
*
*
*
*/
UInventoryItemSlot* UInventoryManagerComponent::CreateInventoryItemSlot(FInventoryItemSpawnParams ItemSpawnParams, bool bSpawnInstance)
{
    if (!ItemSpawnParams.ItemClass || !GetOwner() || !GetOwner()->HasAuthority())
        return nullptr;

    UInventoryItemSlot* Entry = NewObject<UInventoryItemSlot>(this);

    Entry->ItemClass = ItemSpawnParams.ItemClass;
    if (bSpawnInstance || ItemSpawnParams.bEquipOnSpawn)
    {
        AInventoryItem* Item = SpawnInventoryItem(ItemSpawnParams.ItemClass);

        if (!Item)
            return nullptr;
        Entry->InventoryItem = Item;
        if (ItemSpawnParams.bEquipOnSpawn) TryEquipItem(Item);
    }
    return Entry;
}

UInventoryItemSlot* UInventoryManagerComponent::CreateInventorySlot(TSubclassOf<class AInventoryItem> ItemClass)
{
	/*safety check*/
	if (GetNetMode() == NM_Client)
		return nullptr;

	UInventoryItemSlot* NewItem = NewObject<UInventoryItemSlot>(this);

	NewItem->ItemClass = ItemClass;

	return NewItem;
}

//================================================
//======================GRID======================
//================================================

void UInventoryManagerComponent::UpdateGridKey(FIntPoint NewGridKey)
{
	RegisteredGridKey = NewGridKey;
}

//================================================
//=======================UI=======================
//================================================

void UInventoryManagerComponent::InitializeInventoryWidget(APlayerController* Controller)
{
	if (InventoryWidgetClass == nullptr)
	{
		//UE_LOG(LogTemp, Warning, TEXT("%s::InitializeInventoryWidget() - !!! InventoryWidgetClass Missing! Please set class inside the Inventory Manager Component !!!"), *GetNameSafe());
		return;
	}

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		InventoryWidget = CreateWidget<UInventoryWidget>(PC, InventoryWidgetClass,"InventoryWidget");

	/*	if (InventoryWidget)
			InventoryWidget->InitializeInventoryWidget(this);*/
	}
}

FText UInventoryManagerComponent::GetInventoryManagerName()
{
	return InventoryManagerName;
}

UMaterialInterface* UInventoryManagerComponent::GetInventoryIcon()
{
	return PrestineInventoryIcon;
}

void UInventoryManagerComponent::OpenInventoryWidget()
{
	if (InventoryWidget)
	{
		InventoryWidget->AddToPlayerScreen();
		InventoryWidget->SetFocus();

		if (AFirstPersonCharacter* Character = GetOwner<AFirstPersonCharacter>())
		{
			if (AFirstPersonPlayerController* PC = Character->GetController<AFirstPersonPlayerController>())
			{
				PC->bShowMouseCursor = true;
				PC->SetInputMode(FInputModeUIOnly::FInputModeUIOnly());
			}
		}

		UpdateInventoryManagersInVicinity();
		UpdateInventoryItemsInVicinity();

		if (OnInventoryManagerOpened.IsBound())
			OnInventoryManagerOpened.Broadcast();

		if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
			ISS->RestoreEquipmentInventorySelection(this);
	}
}

void UInventoryManagerComponent::CloseInventoryWidget()
{
	if (InventoryWidget)
	{
		InventoryWidget->RemoveFromParent();		

		if (AFirstPersonCharacter* Character = GetOwner<AFirstPersonCharacter>())
		{
			if (AFirstPersonPlayerController* PC = Character->GetController<AFirstPersonPlayerController>())
			{
				PC->bShowMouseCursor = false;
				PC->SetInputMode(FInputModeGameOnly::FInputModeGameOnly());
			}
		}

		if (OnInventoryManagerClosed.IsBound())
			OnInventoryManagerClosed.Broadcast();
	}

	if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
	{
		ISS->ClearSelectedInventoryManager();
        if (ISS->GetInventoryDragOperation() && UWidgetBlueprintLibrary::GetDragDroppingContent() == ISS->GetInventoryDragOperation())
            UWidgetBlueprintLibrary::CancelDragDrop();
		ISS->ClearInventoryDrag();
		ISS->ClearHoveredInventoryManager();
	}

}

bool UInventoryManagerComponent::IsInventoryWidgetOpen()
{
	if (!InventoryWidget)
		return false;	

	return InventoryWidget->IsInViewport();
}

//================================================
//==================REGISTRATION==================
//================================================

/*register ourselves with the Inventory Subsystem so they know we exist*/
void UInventoryManagerComponent::RegisterInventoryManager()
{
	if (UInventorySubsystem* ISS = GetWorld()->GetSubsystem<UInventorySubsystem>())
	{
		ISS->RegisterInventoryManager(this);
	}
}

