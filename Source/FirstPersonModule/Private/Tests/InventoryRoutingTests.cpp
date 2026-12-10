// Copyright (c) Modfest Studios
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Engine/EngineBaseTypes.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Components/InventoryManagerComponent.h"
#include "Components/InventoryItemComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Inventory/Items/Battery.h"
#include "Inventory/InventoryLoadout.h"
#include "Weapons/Pistol.h"
#include "Weapons/AssaultRifle.h"
#include "Equipment/Equipment.h"
#include "Equipment/Flashlight.h"
#include "Components/SpotLightComponent.h"
#include "Components/VitalsComponent.h"
#include "Inventory/InventoryItemSlot.h"
#include "Characters/FirstPersonCharacter.h"
#include "Characters/CharacterPreviewPawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PlayerInventoryManagerComponent.h"
#include "Components/InteractiveManagerComponent.h"
#include "Components/InteractiveComponent.h"
#include "Interactives/Actions/PickupAction.h"
#include "UObject/UnrealType.h"
#include "InteractionContextTestReceiver.h"
#include "UI/Components/Entries/InventoryAttachmentCompEntry.h"
#include "UI/Components/Entries/InventoryItemSlotEntry.h"
#include "UI/Components/Entries/InventoryHandEntry.h"
#include "UI/InventoryUISettings.h"
#include "UI/InventoryDragHelpers.h"
#include "Components/Button.h"
#include "UI/Components/Lists/InventoryItemList.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Materials/Material.h"
#include "Subsystems/InventorySubsystem.h"
#include "UObject/StrongObjectPtr.h"

namespace InventoryRoutingTests
{
struct FWorldFixture
{
    UWorld* World;
    UBoxComponent* Floor = nullptr;
    FWorldFixture(bool bCreateFloor = true)
    {
        const UWorld::InitializationValues Values = UWorld::InitializationValues()
            .AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
            .CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        if (bCreateFloor)
        {
            AActor* FloorActor = SpawnOwner();

            Floor = NewObject<UBoxComponent>(FloorActor);
            Floor->SetupAttachment(FloorActor->GetRootComponent());
            Floor->SetBoxExtent(FVector(5000, 5000, 10));
            Floor->SetRelativeLocation(FVector(0, 0, -50));
            Floor->SetCollisionProfileName(TEXT("BlockAll"));
            Floor->RegisterComponent();
        }
    }
    ~FWorldFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    AActor* SpawnOwner()
    {
        AActor* Actor = World->SpawnActor<AActor>();
        USceneComponent* Root = NewObject<USceneComponent>(Actor);
        Actor->SetRootComponent(Root);
        Root->RegisterComponent();
        return Actor;
    }
    ABattery* SpawnItem() { return World->SpawnActor<ABattery>(); }
    UInventoryManagerComponent* Manager(AActor* Owner, uint8 Capacity,
        TArray<FInventoryEquipmentSlotConfig> Slots = {})
    {
        UInventoryManagerComponent* Result = NewObject<UInventoryManagerComponent>(Owner);
        Result->SlotCapacity = Capacity;
        Result->MaxItemSize = EItemSize::ExtraLarge; // Existing routing fixtures accept every size unless a test restricts them.
        Result->EquipmentSlotConfigs = Slots;
        Result->RegisterComponent();
        Result->InitializeEquipmentSlots();
        return Result;
    }
};
FInventoryEquipmentSlotConfig Slot(FName ID, EInventoryEquipmentSlotKind Kind)
{
    FInventoryEquipmentSlotConfig Result;
    Result.SlotID = ID;
    Result.SlotKind = Kind;
    if (Kind == EInventoryEquipmentSlotKind::Equipment)
        Result.AcceptedItemClass = ABattery::StaticClass();
    return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryRoutingTest,
    "FirstPersonModule.Inventory.RoutingAndAtomicTransfers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryRoutingTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Player = Fixture.SpawnOwner();
    UInventoryManagerComponent* Root = Fixture.Manager(Player, 0, {
        Slot("Backpack", EInventoryEquipmentSlotKind::Equipment),
        Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    ABattery* Backpack = Fixture.SpawnItem();
    UInventoryManagerComponent* Bag = Fixture.Manager(Backpack, 2, {
        Slot("Grenade", EInventoryEquipmentSlotKind::Equipment)});
    TestTrue(TEXT("short pickup equips a compatible container"), Root->PickupItem(Backpack, FInteractionContext(false)));
    TestEqual(TEXT("container occupies backpack slot"), Root->GetEquipmentSlot("Backpack")->GetAttachedItem(),
              static_cast<AInventoryItem*>(Backpack));
    TestEqual(TEXT("player has no own storage"), Root->GetInventorySlots().Num(), 0);

    ABattery* Grenade = Fixture.SpawnItem();
    TestTrue(TEXT("nested specialized equipment precedes hands"), Root->PickupItem(Grenade, FInteractionContext(false)));
    TestEqual(TEXT("grenade occupies container's slot"), Bag->GetEquipmentSlot("Grenade")->GetAttachedItem(),
              static_cast<AInventoryItem*>(Grenade));
    TestNull(TEXT("main hand is still empty"), Root->GetEquippedItem());

    ABattery* Held = Fixture.SpawnItem();
    TestTrue(TEXT("long press targets main hand"), Root->PickupItem(Held, FInteractionContext(true)));
    TestEqual(TEXT("held item is not stored"), Root->GetInventorySlots().Num(), 0);
    ABattery* Rejected = Fixture.SpawnItem();
    const FTransform Before = Rejected->GetActorTransform();
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestFalse(TEXT("unsafe hand swap rejects long press"), Root->PickupItem(Rejected, FInteractionContext(true)));
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    TestEqual(TEXT("failed pickup preserves presence"), Rejected->GetItemComponent()->GetItemPresence(), EItemPresence::World);
    TestTrue(TEXT("failed pickup preserves transform"), Rejected->GetActorTransform().Equals(Before));
    TestNull(TEXT("failed pickup preserves owner"), Rejected->GetOwner());
    TestFalse(TEXT("failed pickup preserves visibility"), Rejected->IsHidden());

    Root->DropItem(Held);
    TestNull(TEXT("drop clears hand slot"), Root->GetEquippedItem());
    TestEqual(TEXT("drop restores world presence"), Held->GetItemComponent()->GetItemPresence(), EItemPresence::World);

    ABattery* Stored = Fixture.SpawnItem();
    TestTrue(TEXT("short press stores in equipped container"), Root->PickupItem(Stored, FInteractionContext(false)));
    TestEqual(TEXT("stored item's actual manager is the bag"), Stored->GetItemComponent()->GetInventoryManager(), Bag);
    TestTrue(TEXT("base stored item is hidden"), Stored->IsHidden());
    TestNull(TEXT("short press does not use a hand"), Root->GetEquippedItem());
    TestTrue(TEXT("equipping releases storage capacity"), Root->TryEquipItem(Stored));
    TestEqual(TEXT("storage entry removed when held"), Bag->GetInventorySlots().Num(), 0);
    TestEqual(TEXT("previous storage remembered"), Stored->GetItemComponent()->GetPreviousStorage(), Bag);
    TestTrue(TEXT("put away returns to previous storage"), Root->TryPutAwayItem(Stored));
    TestEqual(TEXT("restored to original manager"), Stored->GetItemComponent()->GetInventoryManager(), Bag);

    TestTrue(TEXT("equip stored item again"), Root->TryEquipItem(Stored));
    ABattery* FillOne = Fixture.SpawnItem();
    ABattery* FillTwo = Fixture.SpawnItem();
    TestTrue(TEXT("first item fills container"), Root->PickupItem(FillOne, FInteractionContext(false)));
    TestTrue(TEXT("second item fills container"), Root->PickupItem(FillTwo, FInteractionContext(false)));
    TestFalse(TEXT("no room rejects put away without releasing hand"), Root->TryPutAwayItem(Stored));
    TestEqual(TEXT("failed put away keeps item in hand"), Root->GetEquippedItem(), static_cast<AInventoryItem*>(Stored));
    TestFalse(TEXT("full inventory rejects short press"), Root->PickupItem(Rejected, FInteractionContext(false)));
    TestEqual(TEXT("rejected short press leaves item in world"), Rejected->GetItemComponent()->GetItemPresence(), EItemPresence::World);

    Root->DropItem(Backpack);
    TestEqual(TEXT("container contents stay inside dropped container"), Bag->GetInventorySlots().Num(), 2);
    TestEqual(TEXT("attached grenade travels with container"), Bag->GetEquipmentSlot("Grenade")->GetAttachedItem(),
              static_cast<AInventoryItem*>(Grenade));
    TestNull(TEXT("removed container no longer contributes storage"), Root->FindStorageForItem(Rejected));
    TestFalse(TEXT("previous storage on removed bag cannot be used"), Root->TryPutAwayItem(Stored));
    TestEqual(TEXT("failed return keeps held item"), Root->GetEquippedItem(), static_cast<AInventoryItem*>(Stored));

    TestTrue(TEXT("cycle prevention rejects self"), Bag->WouldCreateContainmentCycle(Backpack));
    TestFalse(TEXT("container cannot store itself"), Bag->AddItem(Backpack));
    // Reattach bag, then try inserting an ancestor into its descendant.
    TestTrue(TEXT("container can be re-equipped"), Root->PickupItem(Backpack, FInteractionContext(false)));
    UInventoryManagerComponent* GrenadeContainer = Fixture.Manager(Grenade, 20);
    TestFalse(TEXT("automatic searches do not use third-level storage"), Root->PickupItem(Rejected, FInteractionContext(false)));
    TestTrue(TEXT("cycle prevention rejects ancestor"), GrenadeContainer->WouldCreateContainmentCycle(Backpack));
    TestFalse(TEXT("ancestor insertion is rejected"), GrenadeContainer->AddItem(Backpack));

    UInventoryAttachmentComponent* RuntimeSlot = Root->GetEquipmentSlot("Backpack");
    Root->DestroyComponent();
    TestFalse(TEXT("runtime slots destroyed with manager"), IsValid(RuntimeSlot));
    TestTrue(TEXT("slot cleanup does not destroy container"), IsValid(Backpack));
    TestEqual(TEXT("slot cleanup preserves container contents"), Bag->GetInventorySlots().Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryExtraSmallCapacityTest, "FirstPersonModule.Inventory.ExtraSmallCapacity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryExtraSmallCapacityTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Inventory = Fixture.Manager(Fixture.SpawnOwner(), 2);
    UInventoryManagerComponent* Source = Fixture.Manager(Fixture.SpawnOwner(), 1);
    UInventoryManagerComponent* Zero = Fixture.Manager(Fixture.SpawnOwner(), 0);
    TArray<ABattery*> Batteries;
    ABattery* SmallOne = Fixture.SpawnItem();
    ABattery* SmallTwo = Fixture.SpawnItem();
    UInventoryItemSlot* CandidateSlot = NewObject<UInventoryItemSlot>(Inventory);

    for (int32 Index = 0; Index < 8; ++Index)
    {
        ABattery* Battery = Fixture.SpawnItem();

        Battery->GetItemComponent()->Size = EItemSize::ExtraSmall;
        Batteries.Add(Battery);
    }
    CandidateSlot->InventoryItem = Batteries[3];
    CandidateSlot->ItemClass = ABattery::StaticClass();
    TestEqual(TEXT("two slots hold at most eleven XS items"), Inventory->GetMaxItemCountForSize(EItemSize::ExtraSmall), 11);
    TestEqual(TEXT("zero capacity has no XS allowance"), Zero->GetMaxItemCountForSize(EItemSize::ExtraSmall), 0);
    TestFalse(TEXT("zero capacity rejects XS pickup"), Zero->PickupItem(Batteries[0], FInteractionContext(false)));
    TestFalse(TEXT("zero capacity rejects slot admission"), Zero->CanInventorySlotFitInInventory(CandidateSlot));
    TestTrue(TEXT("first Small fits"), Inventory->AddItem(SmallOne));
    for (int32 Index = 0; Index < 3; ++Index)
        TestTrue(TEXT("first three XS fit free"), Inventory->PickupItem(Batteries[Index], FInteractionContext(false)));
    TestEqual(TEXT("three XS do not consume a slot"), Inventory->GetUsedSlotCapacity(), 1);
    TestTrue(TEXT("second Small still fits"), Inventory->AddItem(SmallTwo));
    TestEqual(TEXT("fourth XS cannot fit"), Inventory->GetRemainingItemCountForSize(EItemSize::ExtraSmall), 0);
    TestFalse(TEXT("slot admission rejects fourth XS"), Inventory->CanInventorySlotFitInInventory(CandidateSlot));
    TestTrue(TEXT("source accepts fourth battery"), Source->AddItem(Batteries[3]));
    TestFalse(TEXT("full destination rejects transfer"), Inventory->AddItem(Batteries[3]));
    TestTrue(TEXT("rejected transfer preserves source"), Source->ContainsItem(Batteries[3]));
    Inventory->DropItem(SmallTwo);
    TestTrue(TEXT("fourth XS transfers after space is freed"), Inventory->AddItem(Batteries[3]));
    TestFalse(TEXT("successful transfer releases source"), Source->ContainsItem(Batteries[3]));
    TestEqual(TEXT("four XS consume one slot"), Inventory->GetUsedSlotCapacity(), 2);
    TestEqual(TEXT("full container allows three more XS"), Inventory->GetRemainingItemCountForSize(EItemSize::ExtraSmall), 3);
    for (int32 Index = 4; Index < 7; ++Index)
        TestTrue(TEXT("next three XS fit free"), Inventory->AddItem(Batteries[Index]));
    TestFalse(TEXT("eighth XS requires another slot"), Inventory->AddItem(Batteries[7]));
    for (int32 Index = 6; Index >= 3; --Index)
        Inventory->DropItem(Batteries[Index]);
    TestEqual(TEXT("dropping below four frees one slot"), Inventory->GetUsedSlotCapacity(), 1);
    TestTrue(TEXT("Small can use the freed slot"), Inventory->AddItem(SmallTwo));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryNearbyManagersTest,
    "FirstPersonModule.Inventory.NearbyManagerOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryNearbyManagersTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Player = Fixture.SpawnOwner();
    UInventoryManagerComponent* Root = Fixture.Manager(Player, 0, {Slot("Backpack", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* Backpack = Fixture.SpawnItem();
    UInventoryManagerComponent* Bag = Fixture.Manager(Backpack, 0, {Slot("Nested", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* NestedItem = Fixture.SpawnItem();
    UInventoryManagerComponent* Nested = Fixture.Manager(NestedItem, 1);
    UInventoryManagerComponent* WorldContainer = Fixture.Manager(Fixture.SpawnOwner(), 1);
    UInventoryManagerComponent* OtherPlayer = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("Backpack", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* OtherBackpack = Fixture.SpawnItem();
    UInventoryManagerComponent* OtherBag = Fixture.Manager(OtherBackpack, 1);
    ABattery* WorldPickup = Fixture.SpawnItem();
    UInventoryManagerComponent* PickupManager = Fixture.Manager(WorldPickup, 1);
    UInventorySubsystem* Subsystem = Fixture.World->GetSubsystem<UInventorySubsystem>();
    FInventoryManagerVicinityCheckParameters Query;
    TArray<UInventoryManagerComponent*> Nearby;

    TestTrue(TEXT("player equips backpack"), Root->TryEquipItem(Backpack));
    TestTrue(TEXT("backpack equips nested container"), Bag->TryEquipItem(NestedItem));
    TestTrue(TEXT("other player equips backpack"), OtherPlayer->TryEquipItem(OtherBackpack));
    for (UInventoryManagerComponent* Inventory : {Root, Bag, Nested, WorldContainer, OtherPlayer, OtherBag})
        Subsystem->RegisterInventoryManager(Inventory);
    Query.IgnoredActors.Add(Player);
    TestFalse(TEXT("recursive ignore is opt-in"), Query.bAutoIgnoreRecursive);
    Nearby = Subsystem->GetInventoryManagersNearby(Player->GetActorLocation(), 1000.0f, Query);
    TestFalse(TEXT("generic query ignores explicit player"), Nearby.Contains(Root));
    TestTrue(TEXT("generic query retains equipped backpack by default"), Nearby.Contains(Bag));
    TestTrue(TEXT("generic query retains nested equipment by default"), Nearby.Contains(Nested));
    Query.bAutoIgnoreRecursive = true;
    Nearby = Subsystem->GetInventoryManagersNearby(Player->GetActorLocation(), 1000.0f, Query);
    TestFalse(TEXT("player inventory excluded"), Nearby.Contains(Root));
    TestFalse(TEXT("equipped backpack inventory excluded"), Nearby.Contains(Bag));
    TestFalse(TEXT("nested equipped inventory excluded"), Nearby.Contains(Nested));
    TestTrue(TEXT("world container remains nearby"), Nearby.Contains(WorldContainer));
    TestTrue(TEXT("other player's equipment remains nearby"), Nearby.Contains(OtherBag));
    FindFProperty<FFloatProperty>(UInventoryManagerComponent::StaticClass(), "MaxVicinityItemDistance")->SetPropertyValue_InContainer(Root, 1000.0f);
    Root->UpdateInventoryManagersInVicinity();
    TestFalse(TEXT("widget vicinity cache excludes equipped backpack"), Root->GetInventoryManagersInVicinity().Contains(Bag));
    TestFalse(TEXT("widget vicinity cache excludes nested equipment"), Root->GetInventoryManagersInVicinity().Contains(Nested));
    TestTrue(TEXT("widget vicinity cache retains world container"), Root->GetInventoryManagersInVicinity().Contains(WorldContainer));
    Root->DropItem(Backpack);
    Nearby = Subsystem->GetInventoryManagersNearby(Player->GetActorLocation(), 1000.0f, Query);
    TestTrue(TEXT("dropped backpack becomes nearby"), Nearby.Contains(Bag));
    TestTrue(TEXT("dropped backpack's nested inventory becomes nearby"), Nearby.Contains(Nested));
    TestTrue(TEXT("ordinary managers are visible by default"), WorldContainer->bShowInVicinity);
    TestFalse(TEXT("equipment managers are hidden by default"), GetDefault<AEquipment>()->GetComponentByClass<UInventoryManagerComponent>()->bShowInVicinity);
    Bag->bShowInVicinity = false;
    WorldContainer->bShowInVicinity = false;
    Nearby = Subsystem->GetInventoryManagersNearby(Player->GetActorLocation(), 1000.0f, Query);
    TestFalse(TEXT("hidden dropped equipment manager is excluded"), Nearby.Contains(Bag));
    TestFalse(TEXT("hidden world container is excluded"), Nearby.Contains(WorldContainer));
    TestTrue(TEXT("other visible managers remain discoverable"), Nearby.Contains(OtherBag));
    Subsystem->RegisterInventoryItem(WorldPickup);
    Subsystem->RegisterInventoryManager(PickupManager);
    TestTrue(TEXT("world pickup is visible before hiding its manager"), Subsystem->GetInventoryItemsInVicinity(Player->GetActorLocation(), 1000.0f).Contains(WorldPickup));
    PickupManager->bShowInVicinity = false;
    TestFalse(TEXT("pickup manager is hidden"), Subsystem->GetInventoryManagersNearby(Player->GetActorLocation(), 1000.0f, Query).Contains(PickupManager));
    TestTrue(TEXT("hiding its manager does not hide the pickup item"), Subsystem->GetInventoryItemsInVicinity(Player->GetActorLocation(), 1000.0f).Contains(WorldPickup));
    Root->UpdateInventoryManagersInVicinity();
    TestFalse(TEXT("widget cache removes hidden manager"), Root->GetInventoryManagersInVicinity().Contains(WorldContainer));
    WorldContainer->bShowInVicinity = true;
    Root->UpdateInventoryManagersInVicinity();
    TestTrue(TEXT("manager can opt back into vicinity without re-registering"), Root->GetInventoryManagersInVicinity().Contains(WorldContainer));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryDropSwapTest, "FirstPersonModule.Inventory.EquipmentDropAndSwap", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryDropSwapTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Player = Fixture.Manager(Fixture.SpawnOwner(), 1, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment)});
    UInventoryAttachmentComponent* Target = Player->GetEquipmentSlot("Equipment");
    ABattery* Original = Fixture.SpawnItem();
    ABattery* Incoming = Fixture.SpawnItem();
    ABattery* GroundItem = Fixture.SpawnItem();
    AFlashlight* WrongClass = Fixture.World->SpawnActor<AFlashlight>();

    TestFalse(TEXT("wrong item class is rejected"), Player->TryEquipDraggedItem(WrongClass, Target, nullptr, nullptr));
    TestTrue(TEXT("world item equips into exact empty target"), Player->TryEquipDraggedItem(Original, Target, nullptr, nullptr));
    TestEqual(TEXT("equip lifecycle completes"), Original->GetItemComponent()->GetEquipState(), EEquipState::Equipped);
    TestTrue(TEXT("incoming item fills source storage"), Player->AddItem(Incoming));
    TestTrue(TEXT("occupied equipment swaps with full source inventory"), Player->TryEquipDraggedItem(Incoming, Target, Player, Original));
    TestEqual(TEXT("requested item occupies the target"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    TestTrue(TEXT("displaced item occupies the source storage"), Player->ContainsItem(Original));
    TestFalse(TEXT("equipped item is no longer stored"), Player->ContainsItem(Incoming));
    TestEqual(TEXT("swap preserves used capacity"), Player->GetUsedSlotCapacity(), 1);
    TestFalse(TEXT("stale expected source is rejected"), Player->TryEquipDraggedItem(Original, Target, nullptr, Incoming));
    TestFalse(TEXT("changed target equipment rejects stale request"), Player->TryEquipDraggedItem(Original, Target, Player, GroundItem));

    Incoming->GetItemComponent()->Size = EItemSize::Large;
    TestFalse(TEXT("displaced item that will not fit rejects swap"), Player->TryEquipDraggedItem(Original, Target, Player, Incoming));
    TestTrue(TEXT("capacity failure preserves source"), Player->ContainsItem(Original));
    TestEqual(TEXT("capacity failure preserves equipped item"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    Incoming->GetItemComponent()->Size = EItemSize::Small;

    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestFalse(TEXT("ground swap without floor is rejected"), Player->TryEquipDraggedItem(GroundItem, Target, nullptr, Incoming));
    TestEqual(TEXT("failed ground swap preserves equipment"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    TestEqual(TEXT("failed ground swap leaves incoming item in world"), GroundItem->GetItemPresence(), EItemPresence::World);
    TestFalse(TEXT("manual drop without floor is rejected"), Player->TryDropDraggedItem(Original, Player));
    TestTrue(TEXT("failed drop preserves storage"), Player->ContainsItem(Original));
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

    TestTrue(TEXT("ground swap drops displaced equipment safely"), Player->TryEquipDraggedItem(GroundItem, Target, nullptr, Incoming));
    TestEqual(TEXT("ground pickup equips the requested item"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(GroundItem));
    TestEqual(TEXT("displaced item is in the world"), Incoming->GetItemPresence(), EItemPresence::World);
    TestTrue(TEXT("displaced equipment moved away from player origin"), Incoming->GetActorLocation().Size2D() >= 70.0);
    TestTrue(TEXT("stored item drops onto vicinity"), Player->TryDropDraggedItem(Original, Player));
    TestFalse(TEXT("dropped item releases capacity"), Player->ContainsItem(Original));
    TestTrue(TEXT("dropped item appears in refreshed vicinity"), Player->GetInventoryItemsInVicinity().Contains(Original));
    TestFalse(TEXT("repeated drop with stale source is rejected"), Player->TryDropDraggedItem(Original, Player));
    Original->SetActorLocation(FVector(100000, 0, 0));
    TestFalse(TEXT("distant world item cannot be equipped"), Player->TryEquipDraggedItem(Original, Target, nullptr, GroundItem));

    UInventoryManagerComponent* Other = Fixture.Manager(Fixture.SpawnOwner(), 1, {Slot("OtherEquipment", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* OtherItem = Fixture.SpawnItem();

    TestTrue(TEXT("other player stores their item"), Other->AddItem(OtherItem));
    TestFalse(TEXT("cannot equip from another player's storage"), Player->TryEquipDraggedItem(OtherItem, Target, Other, GroundItem));
    TestFalse(TEXT("cannot drop another player's stored item"), Player->TryDropDraggedItem(OtherItem, Other));
    TestFalse(TEXT("cannot target another player's equipment slot"), Player->TryEquipDraggedItem(Incoming, Other->GetEquipmentSlot("OtherEquipment"), nullptr, nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryGroundPlacementTest, "FirstPersonModule.Inventory.SafeGroundPlacement", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryGroundPlacementTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Player = Fixture.SpawnOwner();
    ABattery* Item = Fixture.SpawnItem();
    UStaticMeshComponent* Mesh = Item->FindComponentByClass<UStaticMeshComponent>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    FTransform Placement;

    if (!TestNotNull(TEXT("test mesh exists"), Cube))
        return false;
    Mesh->SetStaticMesh(Cube);
    Mesh->SetRelativeScale3D(FVector(0.2, 0.4, 0.6));
    Mesh->SetRelativeLocation(FVector(10, 5, 20));
    Item->SetActorEnableCollision(false); // Stored/attached items have collision disabled during placement search.
    TestTrue(TEXT("mesh bounds find floor placement while stored"), Item->FindSafeDropTransform(Player, Placement));

    const FBox PlacedBounds = Mesh->CalcBounds(Mesh->GetComponentTransform().GetRelativeTransform(Item->GetActorTransform()) * Placement).GetBox();
    AActor* ObstacleActor = Fixture.SpawnOwner();
    UBoxComponent* Obstacle = NewObject<UBoxComponent>(ObstacleActor);

    TestTrue(TEXT("mesh bottom clears floor despite offset pivot"), PlacedBounds.Min.Z >= -40.0 && PlacedBounds.Min.Z <= -34.0);
    Obstacle->SetupAttachment(ObstacleActor->GetRootComponent());
    Obstacle->SetBoxExtent(FVector(30, 30, 100));
    Obstacle->SetRelativeLocation(FVector(75, 0, 0));
    Obstacle->SetCollisionProfileName(TEXT("BlockAll"));
    Obstacle->RegisterComponent();
    TestTrue(TEXT("blocked first candidate finds another nearby position"), Item->FindSafeDropTransform(Player, Placement));
    TestTrue(TEXT("alternative placement moves around the obstacle"), FMath::Abs(Placement.GetLocation().Y + 5.0) > 30.0);
    Obstacle->SetRelativeLocation(FVector::ZeroVector);
    Obstacle->SetBoxExtent(FVector(500, 500, 500), true);
    TestFalse(TEXT("blocked floor area has no valid placement"), Item->FindSafeDropTransform(Player, Placement));
    Obstacle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Fixture.Floor->SetBoxExtent(FVector(20, 20, 10), true);
    TestFalse(TEXT("unsupported ledge is rejected"), Item->FindSafeDropTransform(Player, Placement));
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestFalse(TEXT("missing floor is rejected"), Item->FindSafeDropTransform(Player, Placement));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryWidgetDropTest, "FirstPersonModule.Inventory.NativeWidgetDropRouting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryWidgetDropTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* Manager = Fixture.Manager(Pawn, 1, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment)});
    UInventoryAttachmentCompEntry* Entry = NewObject<UInventoryAttachmentCompEntry>(Fixture.World);
    UInventoryItemList* Vicinity = NewObject<UInventoryItemList>(Fixture.World);
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    ABattery* Item = Fixture.SpawnItem();
    ABattery* Stored = Fixture.SpawnItem();
    FDragDropEvent DragEvent{FPointerEvent(), TSharedPtr<FDragDropOperation>()};
    FBoolProperty* VicinityFlag = FindFProperty<FBoolProperty>(UInventoryItemList::StaticClass(), TEXT("bListItemsInVicinity"));

    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    Entry->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    Vicinity->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    Entry->SetAttachmentComponent(Manager->GetEquipmentSlot("Equipment"));
    Payload->InventoryItem = Item;
    Operation->Payload = Payload;
    TestTrue(TEXT("equipment widget accepts item payload and equips"), Entry->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("widget routes to represented slot"), Manager->GetEquipmentSlot("Equipment")->GetAttachedItem(), static_cast<AInventoryItem*>(Item));
    TestTrue(TEXT("second item enters storage"), Manager->AddItem(Stored));
    Operation->Payload = Manager->GetInventorySlots()[0];
    TestTrue(TEXT("equipment widget swaps stored item"), Entry->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Operation->Payload = Manager->GetInventorySlots()[0];
    TestFalse(TEXT("ordinary inventory list does not drop items on ground"), Vicinity->NativeOnDrop(FGeometry(), DragEvent, Operation));
    if (TestNotNull(TEXT("vicinity list flag exists"), VicinityFlag))
    {
        VicinityFlag->SetPropertyValue_InContainer(Vicinity, true);
        TestTrue(TEXT("vicinity widget routes stored item to safe drop"), Vicinity->NativeOnDrop(FGeometry(), DragEvent, Operation));
        TestEqual(TEXT("widget drop puts item in world"), Item->GetItemPresence(), EItemPresence::World);
    }
    Operation->Payload = nullptr;
    TestFalse(TEXT("invalid drop payload is rejected"), Entry->NativeOnDrop(FGeometry(), DragEvent, Operation));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventorySelectionRestoreTest, "FirstPersonModule.Inventory.EquipmentSelectionRestore", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySelectionRestoreTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventorySubsystem* Subsystem = Fixture.World->GetSubsystem<UInventorySubsystem>();
    UInventoryManagerComponent* Player = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("Mask", EInventoryEquipmentSlotKind::Equipment), Slot("Vest", EInventoryEquipmentSlotKind::Equipment), Slot("Backpack", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* Mask = Fixture.SpawnItem();
    ABattery* Vest = Fixture.SpawnItem();
    ABattery* Backpack = Fixture.SpawnItem();
    Fixture.Manager(Mask, 0);
    UInventoryManagerComponent* VestStorage = Fixture.Manager(Vest, 1);
    UInventoryManagerComponent* BackpackStorage = Fixture.Manager(Backpack, 1);
    ABattery* Contents = Fixture.SpawnItem();

    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestNull(TEXT("empty equipment has no selected storage"), Subsystem->GetSelectedEquipmentSlot());
    TestTrue(TEXT("equip zero-capacity mask"), Player->PickupItem(Mask, FInteractionContext(false)));
    TestTrue(TEXT("equip vest"), Player->PickupItem(Vest, FInteractionContext(false)));
    TestTrue(TEXT("equip backpack"), Player->PickupItem(Backpack, FInteractionContext(false)));
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("initial selection skips zero-capacity equipment"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Vest"));

    Subsystem->SetSelectedEquipmentSlot(Player->GetEquipmentSlot("Backpack"));
    Player->CloseInventoryWidget();
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("reopening preserves the manually selected backpack"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Backpack"));
    Contents->GetItemComponent()->Size = EItemSize::Small;
    TestTrue(TEXT("fill the selected backpack"), BackpackStorage->PickupItem(Contents, FInteractionContext(false)));
    TestEqual(TEXT("selected backpack has no free space"), BackpackStorage->GetRemainingSlotCapacity(), 0);
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("a full selected container remains selected"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Backpack"));

    Player->DropItem(Backpack);
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("removed backpack falls back to equipped vest"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Vest"));
    VestStorage->SlotCapacity = 0;
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestNull(TEXT("no remaining capacity clears the selection"), Subsystem->GetSelectedEquipmentSlot());
    VestStorage->SlotCapacity = 1;
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("storage becoming available selects it on next open"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Vest"));

    UInventoryManagerComponent* OtherPlayer = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("Backpack", EInventoryEquipmentSlotKind::Equipment)});

    TestTrue(TEXT("another player equips the previous backpack"), OtherPlayer->PickupItem(Backpack, FInteractionContext(false)));
    Subsystem->SetSelectedEquipmentSlot(OtherPlayer->GetEquipmentSlot("Backpack"));
    Subsystem->RestoreEquipmentInventorySelection(Player);
    TestEqual(TEXT("selection from another owner is not restored"), Subsystem->GetSelectedEquipmentSlot(), Player->GetEquipmentSlot("Vest"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryDragPreviewTest, "FirstPersonModule.Inventory.DragPreviewItemData", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryDragPreviewTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    ABattery* Item = Fixture.SpawnItem();
    UInventoryItemSlot* Slot = NewObject<UInventoryItemSlot>();
    UMaterial* IconMaterial = NewObject<UMaterial>();
    UInventoryItemSlotEntry* Source = NewObject<UInventoryItemSlotEntry>(Fixture.World);
    UInventoryItemSlotEntry* Preview = NewObject<UInventoryItemSlotEntry>(Fixture.World);
    UWidgetTree* Tree = NewObject<UWidgetTree>(Preview);
    UVerticalBox* Root = Tree->ConstructWidget<UVerticalBox>();
    UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("IMG_Item"));
    UTextBlock* Name = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TextBlock_47"));
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();

    Item->GetItemComponent()->ItemName = FText::FromString(TEXT("Dragged test battery"));
    Item->GetItemComponent()->PrestineItemIcon = IconMaterial;
    Slot->InventoryItem = Item;
    Slot->ItemClass = Item->GetClass();
    Preview->WidgetTree = Tree;
    Tree->RootWidget = Root;
    Root->AddChild(Image);
    Root->AddChild(Name);
    Operation->Payload = Slot;
    Operation->DefaultDragVisual = Preview;
    Source->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
    TestEqual(TEXT("preview receives the drag payload slot"), Preview->InventoryItemSlot, Slot);
    TestEqual(TEXT("preview shows the dragged item name"), Name->GetText().ToString(), FString(TEXT("Dragged test battery")));
    TestTrue(TEXT("preview uses the dragged item material"), Image->GetBrush().GetResourceObject() == IconMaterial);
    TestTrue(TEXT("drag payload remains unchanged"), Operation->Payload == Slot);
    Item->GetItemComponent()->ItemName = FText::FromString(TEXT("Updated dragged item"));
    Item->GetItemComponent()->PrestineItemIcon = nullptr;
    Source->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
    TestEqual(TEXT("preview does not retain a stale name"), Name->GetText().ToString(), FString(TEXT("Updated dragged item")));
    TestNull(TEXT("missing item icon clears the previous preview image"), Image->GetBrush().GetResourceObject());
    for (const float LayoutScale : {0.5f, 1.0f, 1.5f})
    {
        const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(240.0, 120.0), FSlateLayoutTransform(LayoutScale));
        const float ViewportScale = UWidgetLayoutLibrary::GetViewportScale(Source);

        Operation->DefaultDragVisual = Preview;
        Source->NativeOnDragDetected(Geometry, FPointerEvent(), Operation);
        USizeBox* Bounds = Cast<USizeBox>(Operation->DefaultDragVisual);
        UScaleBox* Scale = Bounds ? Cast<UScaleBox>(Bounds->GetContent()) : nullptr;

        if (TestNotNull(TEXT("drag preview has explicit display bounds"), Bounds))
        {
            TestTrue(TEXT("decorator width matches source after viewport DPI"), FMath::IsNearlyEqual(Bounds->GetWidthOverride() * ViewportScale, 240.0f * LayoutScale));
            TestTrue(TEXT("decorator height matches source after viewport DPI"), FMath::IsNearlyEqual(Bounds->GetHeightOverride() * ViewportScale, 120.0f * LayoutScale));
        }
        if (TestNotNull(TEXT("preview contents scale with its bounds"), Scale))
        {
            TestTrue(TEXT("scaling preserves the item preview"), Scale->GetContent() == Preview);
            TestTrue(TEXT("card contents preserve their aspect ratio"), Scale->GetStretch() == EStretch::ScaleToFit);
            Scale->RemoveChild(Preview);
        }
        TestTrue(TEXT("sizing leaves the drag payload unchanged"), Operation->Payload == Slot);
    }
    Operation = nullptr;
    Source->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
    TestNull(TEXT("a drag without an operation stays unhandled"), Operation);
    Source->Initialize();
    Source->SetInventorySlot(Slot);
    Source->DragPreviewClass = UInventoryItemSlotEntry::StaticClass();
    Source->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
    if (TestNotNull(TEXT("configured cards create a native drag operation"), Operation))
    {
        UInventoryItemSlotEntry* NativePreview = Cast<UInventoryItemSlotEntry>(Operation->DefaultDragVisual);

        TestTrue(TEXT("native drag carries the source item slot"), Operation->Payload == Slot);
        TestTrue(TEXT("native drag uses the Small preview mouse pivot"), Operation->Pivot == EDragPivot::MouseDown);
        if (TestNotNull(TEXT("native drag creates the configured preview class"), NativePreview))
            TestEqual(TEXT("native preview receives item data"), NativePreview->InventoryItemSlot, Slot);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryAttachmentEntryTest,
    "FirstPersonModule.Inventory.AttachmentEntryBindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryAttachmentEntryTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Inventory = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    UInventoryAttachmentComponent* Attachment = Inventory->GetEquipmentSlot("MainHand");
    ABattery* Item = Fixture.SpawnItem();
    TStrongObjectPtr<UInventoryAttachmentCompEntry> Entry(NewObject<UInventoryAttachmentCompEntry>());

    TestFalse(TEXT("unbound entry is safe and empty"), Entry->HasValidAttachedItem());
    Entry->SetAttachmentComponent(Attachment);
    TestEqual(TEXT("first attachment assignment succeeds"), Entry->AttachmentComponent, Attachment);
    TestFalse(TEXT("empty runtime slot is safe"), Entry->HasValidAttachedItem());
    TestTrue(TEXT("item equips into the runtime slot"), Inventory->PickupItem(Item, FInteractionContext(true)));
    TestTrue(TEXT("entry detects its equipped item"), Entry->HasValidAttachedItem());
    Entry->NativeOnListItemObjectSet(nullptr);
    TestNull(TEXT("null list item clears the old binding"), Entry->AttachmentComponent);
    TestFalse(TEXT("cleared entry is safe"), Entry->HasValidAttachedItem());
    Entry->NativeOnListItemObjectSet(Attachment);
    TestTrue(TEXT("list item binds the occupied runtime slot"), Entry->HasValidAttachedItem());
    Entry->NativeOnListItemObjectSet(Item);
    TestNull(TEXT("incompatible list item clears the old binding"), Entry->AttachmentComponent);

    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* DelayedInventory = NewObject<UInventoryManagerComponent>(Pawn);
    TStrongObjectPtr<UInventoryAttachmentCompEntry> DelayedEntry(NewObject<UInventoryAttachmentCompEntry>());

    DelayedInventory->EquipmentSlotConfigs = {Slot("Underwear", EInventoryEquipmentSlotKind::Equipment)};
    DelayedInventory->RegisterComponent();
    DelayedEntry->bAutoInitialize = true;
    DelayedEntry->AttachmentID = "Underwear";
    DelayedEntry->NativeOnInitialized();
    TestNull(TEXT("early initialization tolerates missing owning player"), DelayedEntry->AttachmentComponent);
    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    DelayedEntry->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    DelayedEntry->NativeTick(FGeometry(), 0.01f);
    TestNull(TEXT("automatic entry waits for runtime slots"), DelayedEntry->AttachmentComponent);
    DelayedInventory->InitializeEquipmentSlots();
    DelayedEntry->NativeTick(FGeometry(), 0.01f);
    TestEqual(TEXT("automatic entry binds when its runtime slot becomes available"), DelayedEntry->AttachmentComponent, DelayedInventory->GetEquipmentSlot("Underwear"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryTeardownTest,
    "FirstPersonModule.Inventory.ComponentTeardown",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryTeardownTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Owner = Fixture.SpawnOwner();
    UInventoryManagerComponent* Inventory = Fixture.Manager(Owner, 1);
    ABattery* Item = Fixture.SpawnItem();
    TStrongObjectPtr<UInteractionContextTestReceiver> Receiver(NewObject<UInteractionContextTestReceiver>());

    Inventory->OnInventoryUpdated.AddDynamic(Receiver.Get(), &UInteractionContextTestReceiver::RecordInventoryUpdated);
    TestTrue(TEXT("live inventory accepts the item"), Inventory->AddItem(Item));
    TestTrue(TEXT("live inventory still broadcasts updates"), Receiver->InventoryUpdateCount > 0);
    Receiver->InventoryUpdateCount = 0;

    Fixture.World->bIsTearingDown = true;
    Inventory->DestroyComponent();
    TestEqual(TEXT("teardown does not broadcast gameplay updates"), Receiver->InventoryUpdateCount, 0);
    TestEqual(TEXT("teardown does not perform a gameplay drop"), Item->GetItemComponent()->GetItemPresence(), EItemPresence::Storage);
    TestEqual(TEXT("teardown leaves item ownership untouched"), Item->GetOwner(), Owner);
    Fixture.World->bIsTearingDown = false;

    // Reproduce late destruction with a valid owning actor but no world, as in the PIE crash.
    TStrongObjectPtr<AActor> WorldlessOwner(NewObject<AActor>());
    UInventoryManagerComponent* WorldlessInventory = NewObject<UInventoryManagerComponent>(WorldlessOwner.Get());

    WorldlessInventory->OnInventoryUpdated.AddDynamic(Receiver.Get(), &UInteractionContextTestReceiver::RecordInventoryUpdated);
    WorldlessInventory->ProcessEvent(WorldlessInventory->FindFunctionChecked("NativeOnInventoryUpdated"), nullptr);
    TestEqual(TEXT("worldless inventory does not broadcast updates"), Receiver->InventoryUpdateCount, 0);
    WorldlessInventory->OnComponentCreated();
    WorldlessInventory->ConditionalBeginDestroy();
    TestTrue(TEXT("late component destruction completes without accessing world subsystems"), WorldlessInventory->HasAnyFlags(RF_BeginDestroyed));
    return true;
}

struct FInventoryHoldState
{
    TSharedPtr<InventoryRoutingTests::FWorldFixture> Fixture;
    FAutomationTestBase* Test = nullptr;
    TStrongObjectPtr<UInteractionContextTestReceiver> Receiver;
    AFirstPersonCharacter* Player = nullptr;
    ABattery* Item = nullptr;
    UInteractiveManagerComponent* Input = nullptr;
    UInteractiveComponent* Interactive = nullptr;
    UInteractiveAction* Action = nullptr;
};

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckInventoryLongPress, TSharedPtr<FInventoryHoldState>, State);
bool FCheckInventoryLongPress::Update()
{
    // Advance game time without actor ticks, then explicitly exercise the manager tick.
    State->Fixture->World->Tick(LEVELTICK_TimeOnly, 0.1f);
    State->Input->TickComponent(0.1f, LEVELTICK_All, nullptr);
    State->Test->TestFalse(TEXT("tick before threshold does not start pickup"), State->Interactive->IsActionInProgress(State->Action));
    State->Fixture->World->Tick(LEVELTICK_TimeOnly, 0.2f);
    State->Input->TickComponent(0.2f, LEVELTICK_All, nullptr);
    State->Test->TestTrue(TEXT("threshold classifies the press as long"), State->Input->GetInteractionContext(State->Interactive, State->Action).bLongHeld);
    State->Test->TestTrue(TEXT("long press starts its longer animation duration"),
        FMath::IsNearlyEqual(State->Interactive->ActiveInteractionDuration, 0.5f));
    State->Test->TestTrue(TEXT("Started delegate receives long intent"), State->Receiver->Started.bLongHeld);
    State->Input->TickComponent(0.15f, LEVELTICK_All, nullptr);
    State->Test->TestTrue(TEXT("continued hold keeps the same action active"), State->Interactive->IsActionInProgress(State->Action));
    State->Input->EndInteractionPress();
    State->Test->TestTrue(TEXT("releasing long press does not trigger a second short interaction"),
        State->Interactive->IsActionInProgress(State->Action));
    State->Test->TestEqual(TEXT("item untouched until animation completes"),
        State->Item->GetItemComponent()->GetItemPresence(), EItemPresence::World);
    State->Interactive->NativeOnStopInteraction(State->Player, State->Action, EInteractionEndReason::Completed, State->Input->GetInteractionContext(State->Interactive, State->Action));
    State->Test->TestTrue(TEXT("completion retains long intent after manager clears context"), State->Receiver->Ended.bLongHeld);
    State->Test->TestFalse(TEXT("successful completion is not interrupted"), State->Receiver->Ended.bInterrupted);
    State->Test->TestEqual(TEXT("completed long press equips to hand"),
        State->Player->GetInventoryManager()->GetEquippedItem(), static_cast<AInventoryItem*>(State->Item));
    State->Test->TestEqual(TEXT("equipped item is not stored"),
        State->Player->GetInventoryManager()->GetInventorySlots().Num(), 0);
    State->Player->GetInventoryManager()->DropItem(State->Item);
    State->Input->BeginInteractionPress();
    State->Fixture->World->Tick(LEVELTICK_TimeOnly, 0.3f);
    State->Input->EndInteractionPress();
    State->Test->TestTrue(TEXT("release after threshold between manager ticks is still long"),
        State->Input->GetInteractionContext(State->Interactive, State->Action).bLongHeld);
    State->Interactive->NativeOnStopInteraction(State->Player, State->Action, EInteractionEndReason::Canceled, State->Input->GetInteractionContext(State->Interactive, State->Action));
    State->Test->TestEqual(TEXT("canceled release leaves the item in the world"),
        State->Item->GetItemComponent()->GetItemPresence(), EItemPresence::World);
    // Manual animation notifies must dispatch completion/cancellation, not just clear ActiveUser.
    FInteractiveActionConfig ManualConfig(UPickupAction::StaticClass());
    ManualConfig.InteractionType = EInteractionType::Manual;
    UInteractiveAction* Manual = NewObject<UPickupAction>(State->Interactive);
    Manual->Initialize(State->Interactive, ManualConfig);
    State->Interactive->RuntimeActions.Add(Manual);
    State->Input->StartInteraction(State->Interactive, Manual, FInteractionContext(true));
    State->Test->TestTrue(TEXT("manual pickup stays active"), State->Interactive->IsActionInProgress(Manual));
    State->Test->TestTrue(TEXT("manual pickup does not auto-complete on long duration"),
        FMath::IsNearlyZero(State->Interactive->ActiveInteractionDuration));
    struct FNotifyParameters { AFirstPersonCharacter* User; const UInteractiveAction* Action; };
    FNotifyParameters Notify{State->Player, Manual};
    State->Interactive->ProcessEvent(State->Interactive->FindFunctionChecked("CompleteInteraction"), &Notify);
    State->Test->TestEqual(TEXT("manual completion performs pickup"),
        State->Player->GetInventoryManager()->GetEquippedItem(), static_cast<AInventoryItem*>(State->Item));
    State->Player->GetInventoryManager()->DropItem(State->Item);
    State->Input->StartInteraction(State->Interactive, Manual, FInteractionContext(true));
    State->Interactive->ProcessEvent(State->Interactive->FindFunctionChecked("CancelInteraction"), &Notify);
    State->Test->TestEqual(TEXT("manual cancellation leaves item in world"),
        State->Item->GetItemComponent()->GetItemPresence(), EItemPresence::World);
    State->Test->TestNull(TEXT("manual cancellation leaves hand empty"),
        State->Player->GetInventoryManager()->GetEquippedItem());
    State->Test->TestTrue(TEXT("explicit cancellation retains long intent"), State->Receiver->Ended.bLongHeld);
    State->Test->TestFalse(TEXT("explicit cancellation is not an interruption"), State->Receiver->Ended.bInterrupted);

    FInteractionContext StartContext(true);
    StartContext.bInterrupted = true; // A new attempt must clear terminal flags.
    State->Input->StartInteraction(State->Interactive, Manual, StartContext);
    State->Test->TestFalse(TEXT("start sanitizes the interruption flag"), State->Receiver->Started.bInterrupted);
    FInteractionContext StopContext; // Stop cannot change the accepted long-press intent.
    StopContext.bInterrupted = true;
    State->Input->StopInteraction(State->Interactive, Manual, StopContext);
    State->Test->TestTrue(TEXT("interruption retains the accepted long intent"), State->Receiver->Ended.bLongHeld);
    State->Test->TestTrue(TEXT("interruption reaches end context"), State->Receiver->Ended.bInterrupted);
    State->Test->TestEqual(TEXT("end reason matches interruption context"), State->Receiver->EndReason, EInteractionEndReason::Interrupted);
    State->Test->TestEqual(TEXT("identity remains separate from context"), State->Receiver->LastAction, static_cast<const UInteractiveAction*>(Manual));
    State->Test->TestFalse(TEXT("manager clears completed context"), State->Input->GetInteractionContext(State->Interactive, Manual).bLongHeld);

    State->Input->StartInteraction(State->Interactive, Manual, FInteractionContext());
    State->Test->TestFalse(TEXT("next short attempt does not inherit long intent"), State->Receiver->Started.bLongHeld);
    State->Input->StopInteraction(State->Interactive, Manual, FInteractionContext());
    State->Test->TestFalse(TEXT("short cancellation context is not long"), State->Receiver->Ended.bLongHeld);
    State->Test->TestFalse(TEXT("next cancellation does not inherit interruption"), State->Receiver->Ended.bInterrupted);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryPressTest,
    "FirstPersonModule.Inventory.PressIntentAndCompletionRevalidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryPressTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    TSharedPtr<FInventoryHoldState> State = MakeShared<FInventoryHoldState>();
    State->Fixture = MakeShared<FWorldFixture>();
    State->Test = this;
    State->Player = State->Fixture->World->SpawnActor<AFirstPersonCharacter>();
    UPlayerInventoryManagerComponent* Inventory = State->Player->GetInventoryManager();
    Inventory->InitializeEquipmentSlots();
    Inventory->SlotCapacity = 1; // A generic local container for this input test.
    State->Item = State->Fixture->SpawnItem();
    State->Input = State->Player->GetInteractionsManager();
    State->Interactive = State->Item->InteractiveComponent;
    State->Receiver.Reset(NewObject<UInteractionContextTestReceiver>());
    State->Interactive->OnInteractionBegin.AddDynamic(State->Receiver.Get(), &UInteractionContextTestReceiver::RecordStart);
    State->Interactive->OnInteractionEnd.AddDynamic(State->Receiver.Get(), &UInteractionContextTestReceiver::RecordEnd);
    FInteractiveActionConfig Config(UPickupAction::StaticClass(), 0.1f);
    Config.LongHeldActionDuration = 0.5f;
    State->Action = NewObject<UPickupAction>(State->Interactive);
    State->Action->Initialize(State->Interactive, Config);
    State->Interactive->RuntimeActions.Add(State->Action);
    FindFProperty<FObjectProperty>(UInteractiveManagerComponent::StaticClass(), "FocusedInteractive")
        ->SetObjectPropertyValue_InContainer(State->Input, State->Interactive);
    FindFProperty<FObjectProperty>(UInteractiveManagerComponent::StaticClass(), "PendingAction")
        ->SetObjectPropertyValue_InContainer(State->Input, State->Action);
    // The fixture player has no local controller; seed its traced focus for manager ticks.
    FindFProperty<FArrayProperty>(UInteractiveManagerComponent::StaticClass(), "TracedInteractives")
        ->ContainerPtrToValuePtr<TArray<UInteractiveComponent*>>(State->Input)->Add(State->Interactive);
    State->Input->BeginInteractionPress();
    TestFalse(TEXT("button down does not start pickup before classification"),
        State->Interactive->IsActionInProgress(State->Action));
    State->Input->EndInteractionPress();
    TestFalse(TEXT("quick release is short press"), State->Input->GetInteractionContext(State->Interactive, State->Action).bLongHeld);
    TestTrue(TEXT("short press starts storage animation"), State->Interactive->IsActionInProgress(State->Action));
    ABattery* Filler = State->Fixture->SpawnItem();
    TestTrue(TEXT("another item can take the remaining capacity"), Inventory->PickupItem(Filler, FInteractionContext(false)));
    State->Interactive->NativeOnStopInteraction(State->Player, State->Action, EInteractionEndReason::Completed, State->Input->GetInteractionContext(State->Interactive, State->Action));
    TestEqual(TEXT("completion rechecks space and leaves original item untouched"),
        State->Item->GetItemComponent()->GetItemPresence(), EItemPresence::World);
    TestNull(TEXT("failed completion leaves original owner unchanged"), State->Item->GetOwner());
    Inventory->DropItem(Filler);
    State->Input->BeginInteractionPress();
    ADD_LATENT_AUTOMATION_COMMAND(FCheckInventoryLongPress(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryWeaponSlotsTest,
    "FirstPersonModule.Inventory.PlayerWeaponEquipmentSlots",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryWeaponSlotsTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Owner = Fixture.SpawnOwner();
    UPlayerInventoryManagerComponent* Player = NewObject<UPlayerInventoryManagerComponent>(Owner);
    UInventoryManagerComponent* Generic = Fixture.Manager(Fixture.SpawnOwner(), 4);
    AInventoryLoadout* Loadout = Fixture.World->SpawnActor<AInventoryLoadout>();
    UInventoryAttachmentComponent* Primary;
    UInventoryAttachmentComponent* Secondary;
    UInventoryAttachmentComponent* Alternative;
    AInventoryItem* Equipped;

    Player->RegisterComponent();
    Player->InitializeEquipmentSlots();
    TestEqual(TEXT("generic manager has no implicit equipment slots"), Generic->EquipmentSlots.Num(), 0);
    TestEqual(TEXT("Primary is first"), Player->EquipmentSlots[0]->Config.SlotID, FName("Primary"));
    TestEqual(TEXT("Secondary is second"), Player->EquipmentSlots[1]->Config.SlotID, FName("Secondary"));
    TestEqual(TEXT("Alternative is third"), Player->EquipmentSlots[2]->Config.SlotID, FName("Alternative"));
    Primary = Player->GetEquipmentSlot("Primary");
    Secondary = Player->GetEquipmentSlot("Secondary");
    Alternative = Player->GetEquipmentSlot("Alternative");
    TestTrue(TEXT("Primary accepts rifles"), Primary->AcceptsItemClass(GetDefault<AAssaultRifle>()));
    TestFalse(TEXT("Primary rejects pistols"), Primary->AcceptsItemClass(GetDefault<APistol>()));
    TestTrue(TEXT("Secondary accepts pistols"), Secondary->AcceptsItemClass(GetDefault<APistol>()));
    TestFalse(TEXT("Secondary rejects rifles"), Secondary->AcceptsItemClass(GetDefault<AAssaultRifle>()));
    TestFalse(TEXT("Alternative rejects ordinary batteries"), Alternative->AcceptsItemClass(GetDefault<ABattery>()));
    TestEqual(TEXT("class lookup observes interface filters"), Player->GetEquipmentSlotByClass(APistol::StaticClass()), Secondary);

    Loadout->AlternativeWeapon.ItemClass = AInventoryWeaponSlotTestItem::StaticClass();
    Player->SpawnInventoryFromLoadout(Loadout, false);
    Equipped = Alternative->GetAttachedItem();
    TestNotNull(TEXT("loadout goes to exact Alternative slot despite matching Primary"), Equipped);
    TestNull(TEXT("Primary remains empty"), Primary->GetAttachedItem());
    TestNull(TEXT("holstered weapon does not become active hand item"), Player->GetEquippedItem());
    if (Equipped)
    {
        TestTrue(TEXT("equipment interface remains valid while occupied"), Alternative->AcceptsItemClass(Equipped));
        TestFalse(TEXT("occupied slot cannot accept another item"), Alternative->CanAcceptItem(Equipped));
        Player->DropItem(Equipped);
        TestNull(TEXT("drop clears equipment ownership"), Alternative->GetAttachedItem());
    }
    Generic->SpawnInventoryFromLoadout(Loadout, false);
    TestEqual(TEXT("generic loadout does not invent player weapon slots"), Generic->EquipmentSlots.Num(), 0);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryStorageDropTest, "FirstPersonModule.Inventory.NativeStorageDropRouting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryStorageDropTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* Player = Fixture.Manager(Pawn, 0, {Slot("Bag", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* BagItem = Fixture.SpawnItem();
    UInventoryManagerComponent* Bag = Fixture.Manager(BagItem, 1);
    UInventoryManagerComponent* Other = Fixture.Manager(Fixture.SpawnOwner(), 10);
    UInventoryItemList* List = NewObject<UInventoryItemList>(Fixture.World);
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    ABattery* Item = Fixture.SpawnItem();
    ABattery* Second = Fixture.SpawnItem();
    FDragDropEvent DragEvent{FPointerEvent(), TSharedPtr<FDragDropOperation>()};
    struct FBindParameters { UInventoryManagerComponent* Manager; bool bVicinity; };
    FBindParameters Binding{Bag, false};

    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    List->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    TestTrue(TEXT("container is equipped on player"), Player->TryEquipItem(BagItem));
    Item->GetItemComponent()->Size = EItemSize::Small;
    Second->GetItemComponent()->Size = EItemSize::Small;
    List->ProcessEvent(List->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    Payload->InventoryItem = Item;
    Operation->Payload = Payload;
    Item->SetActorLocation(FVector(1000, 0, 0));
    TestFalse(TEXT("out-of-range ground drop rejected"), List->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Item->SetActorLocation(FVector::ZeroVector);
    TestTrue(TEXT("native list stores vicinity item without Blueprint OnDrop"), List->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("item is stored in displayed equipped container"), Item->GetItemComponent()->GetInventoryManager(), Bag);
    TestEqual(TEXT("item leaves world presence"), Item->GetItemPresence(), EItemPresence::Storage);
    TestFalse(TEXT("stale world payload rejected"), List->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Payload->InventoryItem = Second;
    TestFalse(TEXT("full displayed container rejects drop"), List->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("rejected item stays in world"), Second->GetItemPresence(), EItemPresence::World);
    TestFalse(TEXT("foreign target rejected"), Player->RequestStoreDraggedItem(Second, Other, nullptr));
    TestTrue(TEXT("foreign inventory can hold test item"), Other->AddItem(Second));
    TestFalse(TEXT("foreign source rejected"), Player->RequestStoreDraggedItem(Second, Bag, Other));
    Binding.Manager = nullptr;
    List->ProcessEvent(List->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    TestNull(TEXT("clearing list clears destination"), FindFProperty<FObjectProperty>(UInventoryItemList::StaticClass(), "InventoryManager")->GetObjectPropertyValue_InContainer(List));
    TestFalse(TEXT("unbound list rejects drop"), List->NativeOnDrop(FGeometry(), DragEvent, Operation));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryHandDropTest, "FirstPersonModule.Inventory.NativeHandDropRouting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryHandDropTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* Manager = Fixture.Manager(Pawn, 2, {Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    UInventoryHandEntry* Hand = NewObject<UInventoryHandEntry>(Fixture.World);
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    ABattery* Item = Fixture.SpawnItem();
    ABattery* Stored = Fixture.SpawnItem();
    UInventoryItemList* Destination = NewObject<UInventoryItemList>(Fixture.World);
    UDragDropOperation* HandDrag = nullptr;
    struct FHandBindParameters { UInventoryManagerComponent* Manager; bool bVicinity; };
    FHandBindParameters Binding{Manager, false};
    UTextBlock* Label;
    UImage* Icon;
    UVerticalBox* Root;
    FDragDropEvent DragEvent{FPointerEvent(), TSharedPtr<FDragDropOperation>()};

    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    Hand->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    Hand->WidgetTree = NewObject<UWidgetTree>(Hand);
    Root = Hand->WidgetTree->ConstructWidget<UVerticalBox>();
    Hand->WidgetTree->RootWidget = Root;
    Label = Hand->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "TextBlock_47");
    Icon = Hand->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), "IMG_Item");
    Root->AddChild(Label);
    Root->AddChild(Icon);
    Hand->RefreshHandItem();
    TestFalse(TEXT("empty hand reports no item"), Hand->IsItemEquipped());
    TestTrue(TEXT("empty hand clears placeholder icon"), Icon->GetVisibility() == ESlateVisibility::Hidden);
    Payload->InventoryItem = Item;
    Operation->Payload = Payload;
    TestTrue(TEXT("ground item drops into hand"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("hand drop sets active item"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Item));
    TestEqual(TEXT("hand display shows actual name"), Label->GetText().ToString(), Hand->GetItemName().ToString());
    TestTrue(TEXT("hand display references item"), Hand->InventoryItemSlot && Hand->InventoryItemSlot->InventoryItem == Item);
    TestTrue(TEXT("stored item added"), Manager->AddItem(Stored));
    Operation->Payload = Manager->GetInventorySlots()[0];
    TestTrue(TEXT("stored item swaps into hand"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("stored item becomes active"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Stored));
    TestTrue(TEXT("displaced hand item returns to source storage"), Manager->ContainsItem(Item));
    Destination->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    Destination->ProcessEvent(Destination->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    Hand->NativeOnDragDetected(FGeometry(), FPointerEvent(), HandDrag);
    if (!TestNotNull(TEXT("hand creates native drag without Blueprint preview class"), HandDrag))
        return false;
    TestEqual(TEXT("drag carries held item payload"), CastChecked<UInventoryItemSlot>(HandDrag->Payload)->InventoryItem.Get(), static_cast<AInventoryItem*>(Stored));
    TestEqual(TEXT("hand registers active drag in subsystem"), Fixture.World->GetSubsystem<UInventorySubsystem>()->GetInventoryDragOperation(), HandDrag);
    TestEqual(TEXT("hand widget reads shared item"), Hand->GetDraggedInventoryItem(), static_cast<AInventoryItem*>(Stored));
    UInventoryItemSlotEntry* Preview = Cast<UInventoryItemSlotEntry>(HandDrag->DefaultDragVisual);
    if (TestNotNull(TEXT("hand has native item preview"), Preview))
    {
        TestEqual(TEXT("preview name follows held item"), Preview->GetItemName().ToString(), Hand->GetItemName().ToString());
        TestEqual(TEXT("preview overlay is translucent"), Preview->GetWidgetFromName("Overlay_0")->GetRenderOpacity(), 0.65f);
    }
    Item->GetItemComponent()->Size = EItemSize::Small;
    Stored->GetItemComponent()->Size = EItemSize::Small;
    Manager->SlotCapacity = 1;
    TestFalse(TEXT("full storage rejects held item"), Destination->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestEqual(TEXT("rejected store keeps held item"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Stored));
    Manager->SlotCapacity = 2;
    TestTrue(TEXT("native hand drag stores in same manager"), Destination->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestNull(TEXT("successful store clears active hand"), Manager->GetEquippedItem());
    TestTrue(TEXT("stored held item belongs to inventory"), Manager->ContainsItem(Stored));
    TestTrue(TEXT("stored item can equip again"), Manager->RequestEquipDraggedItem(Stored, Manager->GetEquipmentSlot("MainHand"), Manager));
    Hand->RefreshHandItem();
    HandDrag = nullptr;
    Hand->NativeOnDragDetected(FGeometry(), FPointerEvent(), HandDrag);
    Binding.bVicinity = true;
    Destination->ProcessEvent(Destination->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestFalse(TEXT("unsafe ground rejects held drop"), Destination->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestEqual(TEXT("unsafe drop keeps held item"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Stored));
    Fixture.Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    TestTrue(TEXT("native hand drag drops into vicinity"), Destination->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestEqual(TEXT("held item now in world"), Stored->GetItemPresence(), EItemPresence::World);
    TestFalse(TEXT("stale hand payload rejected after drop"), Destination->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    Hand->NativeTick(FGeometry(), 0.01f);
    TestNull(TEXT("external drop clears hand card"), Hand->InventoryItemSlot);
    TestFalse(TEXT("external drop clears equipped flag"), Hand->IsItemEquipped());
    Operation->Payload = nullptr;
    TestFalse(TEXT("invalid payload rejected"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Hand->HandSlotID = "MissingHand";
    Operation->Payload = Payload;
    TestFalse(TEXT("missing hand rejects drop"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryEquipmentDragOutTest, "FirstPersonModule.Inventory.EquipmentDragOut", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryEquipmentDragOutTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* Manager = Fixture.Manager(Pawn, 8, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment), Slot("SelectedStorage", EInventoryEquipmentSlotKind::Equipment)});
    UInventoryManagerComponent* Foreign = Fixture.Manager(Fixture.SpawnOwner(), 8);
    UClass* EntryClass = LoadClass<UInventoryAttachmentCompEntry>(nullptr, TEXT("/Game/UI/Components/Entries/ENTRY_Inventory_EquipmentSlot.ENTRY_Inventory_EquipmentSlot_C"));
    UInventoryAttachmentCompEntry* Entry;
    ABattery* Item = Fixture.SpawnItem();
    UInventoryAttachmentComponent* Equipment = Manager->GetEquipmentSlot("Equipment");
    ABattery* BagItem = Fixture.SpawnItem();
    UInventoryManagerComponent* Bag = Fixture.Manager(BagItem, 8);
    UInventoryAttachmentComponent* Selected = Manager->GetEquipmentSlot("SelectedStorage");
    UInventorySubsystem* Subsystem = Fixture.World->GetSubsystem<UInventorySubsystem>();
    const EItemSize Sizes[] = { EItemSize::ExtraSmall, EItemSize::Small, EItemSize::Medium, EItemSize::Large, EItemSize::ExtraLarge };
    const UInventoryUISettings* Settings = GetDefault<UInventoryUISettings>();

    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    if (!TestNotNull(TEXT("project equipment card class loads"), EntryClass))
        return false;
    TestTrue(TEXT("selected storage container equips"), Manager->RequestEquipDraggedItem(BagItem, Selected, nullptr));
    Entry = CreateWidget<UInventoryAttachmentCompEntry>(Controller, EntryClass);
    Entry->SetAttachmentComponent(Equipment);
    Entry->TakeWidget();
    UButton* Button = Cast<UButton>(Entry->GetWidgetFromName("BTN_Slot"));
    if (TestNotNull(TEXT("equipment button exists"), Button))
    {
        TestTrue(TEXT("button routes drag through native handler"), Button->OnButtonDragDetected.IsBound());
        Subsystem->SetSelectedEquipmentSlot(Selected);
        Button->OnReleased.Broadcast();
        TestEqual(TEXT("release/capture loss preserves selected container"), Subsystem->GetSelectedEquipmentSlot(), Selected);
        Button->OnClicked.Broadcast();
        TestEqual(TEXT("completed click selects represented slot"), Subsystem->GetSelectedEquipmentSlot(), Equipment);
        Subsystem->SetSelectedEquipmentSlot(Selected);
    }
    for (EItemSize Size : Sizes)
    {
        UDragDropOperation* Operation = nullptr;
        UClass* ExpectedClass = Size == EItemSize::Medium ? Settings->MediumDragPreview.LoadSynchronous() : ((Size == EItemSize::Large || Size == EItemSize::ExtraLarge) ? Settings->LargeDragPreview.LoadSynchronous() : Settings->SmallDragPreview.LoadSynchronous());
        UInventoryItemSlotEntry* Preview;

        Item->GetItemComponent()->Size = Size;
        TestTrue(TEXT("item equips in non-hand slot"), Manager->TryEquipItem(Item));
        Entry->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
        if (Button)
            Button->OnReleased.Broadcast();
        TestEqual(TEXT("dragging does not change container selection"), Subsystem->GetSelectedEquipmentSlot(), Selected);
        if (!TestNotNull(TEXT("equipped item creates drag"), Operation))
            return false;
        TestEqual(TEXT("equipment registers shared operation"), Subsystem->GetInventoryDragOperation(), Operation);
        TestEqual(TEXT("equipment registers source attachment"), Subsystem->GetDragSourceEquipmentSlot(), Equipment);
        Preview = Cast<UInventoryItemSlotEntry>(Operation->DefaultDragVisual);
        if (!TestNotNull(TEXT("sized item preview exists"), Preview))
            return false;
        TestEqual(TEXT("preview follows actual item size"), Preview->GetClass(), ExpectedClass);
        TestEqual(TEXT("preview carries equipment item"), Preview->InventoryItemSlot->InventoryItem.Get(), static_cast<AInventoryItem*>(Item));
        TestFalse(TEXT("foreign manager cannot take equipped item"), Foreign->RequestStoreDraggedItem(Item, Foreign, Manager));
        Bag->SlotCapacity = 0;
        TestFalse(TEXT("no storage leaves equipment in slot"), Manager->RequestStoreDraggedItem(Item, Bag, Manager));
        TestEqual(TEXT("failed storage preserves slot"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Item));
        Bag->SlotCapacity = 8;
        TestTrue(TEXT("equipped item stores through native helper"), InventoryDropHelpers::Store(Entry, Bag, Operation));
        TestNull(TEXT("storage clears equipment slot"), Equipment->GetAttachedItem());
        TestTrue(TEXT("stored item equips again"), Manager->TryEquipItem(Item));
        TestTrue(TEXT("equipped item drops through native helper"), InventoryDropHelpers::Drop(Entry, Operation));
        TestNull(TEXT("drop clears equipment slot"), Equipment->GetAttachedItem());
    }
    UDragDropOperation* EmptyOperation = nullptr;
    Entry->NativeOnDragDetected(FGeometry(), FPointerEvent(), EmptyOperation);
    TestNull(TEXT("empty slot does not create drag"), EmptyOperation);
    UInventoryManagerComponent* ItemStorage = Fixture.Manager(Item, 8);
    TestTrue(TEXT("container equips"), Manager->TryEquipItem(Item));
    TestFalse(TEXT("container cannot be stored inside itself"), Manager->RequestStoreDraggedItem(Item, ItemStorage, Manager));
    TestEqual(TEXT("containment rejection preserves equipment"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Item));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryEquipmentToHandsTest, "FirstPersonModule.Inventory.EquipmentToHands", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryEquipmentToHandsTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    UInventoryManagerComponent* Manager = Fixture.Manager(Pawn, 0, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment), Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    UInventoryAttachmentComponent* Equipment = Manager->GetEquipmentSlot("Equipment");
    UInventoryAttachmentComponent* MainHand = Manager->GetEquipmentSlot("MainHand");
    UInventoryAttachmentCompEntry* EquipmentCard = NewObject<UInventoryAttachmentCompEntry>(Fixture.World);
    UDragDropOperation* HandDrag = nullptr;
    UInventoryHandEntry* Hand = NewObject<UInventoryHandEntry>(Fixture.World);
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    ABattery* Incoming = Fixture.SpawnItem();
    ABattery* Replacement = Fixture.SpawnItem();
    AFlashlight* Held = Fixture.World->SpawnActor<AFlashlight>();
    FDragDropEvent DragEvent{FPointerEvent(), TSharedPtr<FDragDropOperation>()};

    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    Hand->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    Hand->WidgetTree = NewObject<UWidgetTree>(Hand);
    EquipmentCard->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    EquipmentCard->SetAttachmentComponent(Equipment);
    TestTrue(TEXT("incoming item equips"), Manager->TryEquipItem(Incoming));
    Payload->InventoryItem = Incoming;
    Payload->SetOwner(Manager);
    Operation->Payload = Payload;
    TestTrue(TEXT("equipment drops into empty hands"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestNull(TEXT("moving into hands clears old equipment slot"), Equipment->GetAttachedItem());
    TestEqual(TEXT("hands hold equipment item"), MainHand->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    Hand->NativeOnDragDetected(FGeometry(), FPointerEvent(), HandDrag);
    if (!TestNotNull(TEXT("held item creates reverse drag"), HandDrag))
        return false;
    TestTrue(TEXT("hand drag attaches into empty equipment card"), EquipmentCard->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestNull(TEXT("attaching clears hands"), MainHand->GetAttachedItem());
    TestEqual(TEXT("item returns to equipment"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    TestTrue(TEXT("equipment can move back to hand"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Manager->DropItem(Incoming);
    TestTrue(TEXT("incoming item equips again"), Manager->TryEquipItem(Incoming));
    TestTrue(TEXT("incompatible held item enters hands"), Manager->TryEquipItem(Held));
    TestFalse(TEXT("occupied hands reject when no destination exists"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("rejection leaves equipment unchanged"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    TestEqual(TEXT("rejection leaves hands unchanged"), MainHand->GetAttachedItem(), static_cast<AInventoryItem*>(Held));
    Manager->SlotCapacity = 8;
    TestTrue(TEXT("occupied hands stow incompatible displaced item"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestTrue(TEXT("displaced held item enters storage"), Manager->ContainsItem(Held));
    TestTrue(TEXT("replacement item equips"), Manager->TryEquipItem(Replacement));
    Payload->InventoryItem = Replacement;
    TestTrue(TEXT("compatible held item swaps into vacated slot"), Hand->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("replacement moves to hands"), MainHand->GetAttachedItem(), static_cast<AInventoryItem*>(Replacement));
    TestEqual(TEXT("previous held item moves to equipment"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    HandDrag = nullptr;
    Hand->NativeOnDragDetected(FGeometry(), FPointerEvent(), HandDrag);
    TestTrue(TEXT("hand drag swaps occupied equipment card"), EquipmentCard->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestEqual(TEXT("held item attaches to equipment"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Replacement));
    TestEqual(TEXT("displaced equipment moves into hands"), MainHand->GetAttachedItem(), static_cast<AInventoryItem*>(Incoming));
    TestFalse(TEXT("stale target rejects reverse request"), Manager->TryEquipDraggedItem(Incoming, Equipment, Manager, nullptr));
    Manager->DropItem(Incoming);
    TestTrue(TEXT("flashlight moves from storage into hand"), Manager->RequestEquipDraggedItem(Held, MainHand, Manager));
    HandDrag = nullptr;
    Hand->NativeOnDragDetected(FGeometry(), FPointerEvent(), HandDrag);
    TestFalse(TEXT("incompatible hand item cannot attach"), EquipmentCard->NativeOnDrop(FGeometry(), DragEvent, HandDrag));
    TestEqual(TEXT("incompatible item stays in hand"), MainHand->GetAttachedItem(), static_cast<AInventoryItem*>(Held));
    TestEqual(TEXT("incompatible drop preserves equipment"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Replacement));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryEquipmentStorageFallbackTest, "FirstPersonModule.Inventory.EquipmentStorageFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryEquipmentStorageFallbackTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    APawn* Pawn = Fixture.World->SpawnActor<APawn>();
    APlayerController* Controller = Fixture.World->SpawnActor<APlayerController>();
    TStrongObjectPtr<ULocalPlayer> LocalPlayer(NewObject<ULocalPlayer>(GEngine));
    FInventoryEquipmentSlotConfig PantsConfig = Slot("Pants", EInventoryEquipmentSlotKind::Equipment);
    FInventoryEquipmentSlotConfig JacketConfig = Slot("Jacket", EInventoryEquipmentSlotKind::Equipment);
    UInventoryManagerComponent* Player;
    AFlashlight* Pants = Fixture.World->SpawnActor<AFlashlight>();
    AFlashlight* Jacket = Fixture.World->SpawnActor<AFlashlight>();
    UInventoryManagerComponent* PantsStorage = Pants->FindComponentByClass<UInventoryManagerComponent>();
    UInventoryManagerComponent* JacketStorage = Jacket->FindComponentByClass<UInventoryManagerComponent>();
    UInventoryAttachmentCompEntry* TargetCard = NewObject<UInventoryAttachmentCompEntry>(Fixture.World);
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    ABattery* Item = Fixture.SpawnItem();
    AFlashlight* Replacement = Fixture.World->SpawnActor<AFlashlight>();
    UInventoryManagerComponent* Foreign = Fixture.Manager(Fixture.SpawnOwner(), 4);
    UInventoryAttachmentComponent* Target;
    FDragDropEvent DragEvent{FPointerEvent(), TSharedPtr<FDragDropOperation>()};

    PantsConfig.AcceptedItemClass = AFlashlight::StaticClass();
    JacketConfig.AcceptedItemClass = AFlashlight::StaticClass();
    Player = Fixture.Manager(Pawn, 0, {PantsConfig, JacketConfig, Slot("Mask", EInventoryEquipmentSlotKind::Equipment), Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    Target = Player->GetEquipmentSlot("Jacket");
    Controller->Player = LocalPlayer.Get();
    LocalPlayer->PlayerController = Controller;
    Controller->SetPawn(Pawn);
    TargetCard->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), Fixture.World));
    TargetCard->SetAttachmentComponent(Target);
    PantsStorage->SlotCapacity = 4;
    JacketStorage->SlotCapacity = 4;
    Item->GetItemComponent()->Size = EItemSize::Small;
    Payload->InventoryItem = Item;
    Operation->Payload = Payload;
    TestFalse(TEXT("mismatch on empty slot cannot store"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestTrue(TEXT("pants equip"), Player->RequestEquipDraggedItem(Pants, Player->GetEquipmentSlot("Pants"), nullptr));
    TestTrue(TEXT("jacket equips"), Player->RequestEquipDraggedItem(Jacket, Target, nullptr));
    TestTrue(TEXT("vicinity item stores via mismatched equipment card"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestTrue(TEXT("jacket receives ground item"), JacketStorage->ContainsItem(Item));
    TestEqual(TEXT("jacket remains equipped"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(Jacket));
    TestTrue(TEXT("move item into pants"), Player->RequestStoreDraggedItem(Item, PantsStorage, JacketStorage));
    Operation->Payload = PantsStorage->GetInventorySlots()[0];
    TestTrue(TEXT("pants to jacket transfer via card"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestFalse(TEXT("pants releases transferred item"), PantsStorage->ContainsItem(Item));
    TestNull(TEXT("transfer never passes through hands"), Player->GetEquippedItem());
    TestTrue(TEXT("item equips into hands"), Player->RequestEquipDraggedItem(Item, Player->GetEquipmentSlot("MainHand"), JacketStorage));
    Payload->SetOwner(Player);
    Operation->Payload = Payload;
    TestTrue(TEXT("held item stores via mismatched card"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestNull(TEXT("fallback clears hand"), Player->GetEquippedItem());
    TestTrue(TEXT("item equips into mask slot"), Player->RequestEquipDraggedItem(Item, Player->GetEquipmentSlot("Mask"), JacketStorage));
    JacketStorage->SlotCapacity = 0;
    TestFalse(TEXT("zero storage rejects fallback"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("rejection leaves source equipped"), Player->GetEquipmentSlot("Mask")->GetAttachedItem(), static_cast<AInventoryItem*>(Item));
    JacketStorage->SlotCapacity = 4;
    TestFalse(TEXT("changed occupant rejects stale request"), Player->TryEquipDraggedItem(Item, Target, Player, Pants));
    TestTrue(TEXT("equipped mask stores into jacket"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestNull(TEXT("mask slot clears after storage"), Player->GetEquipmentSlot("Mask")->GetAttachedItem());
    TestTrue(TEXT("item moves into foreign storage for rejection test"), Foreign->AddItem(Item));
    Payload->SetOwner(Foreign);
    TestFalse(TEXT("foreign inventory cannot feed fallback"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    Payload->InventoryItem = Replacement;
    Payload->SetOwner(nullptr);
    TestTrue(TEXT("compatible item equips rather than entering storage"), TargetCard->NativeOnDrop(FGeometry(), DragEvent, Operation));
    TestEqual(TEXT("compatible replacement occupies equipment"), Target->GetAttachedItem(), static_cast<AInventoryItem*>(Replacement));
    TestFalse(TEXT("compatible replacement was not stored"), JacketStorage->ContainsItem(Replacement));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryMaxItemSizeTest, "FirstPersonModule.Inventory.MaxItemSize", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryMaxItemSizeTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Default = NewObject<UInventoryManagerComponent>(Fixture.SpawnOwner());
    UInventoryManagerComponent* Player = Fixture.Manager(Fixture.SpawnOwner(), 20, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment), Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    UInventoryAttachmentComponent* Equipment = Player->GetEquipmentSlot("Equipment");
    ABattery* Large = Fixture.SpawnItem();
    ABattery* Small = Fixture.SpawnItem();
    const EItemSize Sizes[] = {EItemSize::ExtraSmall, EItemSize::Small, EItemSize::Medium, EItemSize::Large, EItemSize::ExtraLarge};

    TestEqual(TEXT("native default maximum is Medium"), Default->MaxItemSize, EItemSize::Medium);
    TestEqual(TEXT("XS is first reflected enum entry"), StaticEnum<EItemSize>()->GetNameStringByIndex(0), FString("ExtraSmall"));
    TestTrue(TEXT("XS compares below Medium"), EItemSize::ExtraSmall < EItemSize::Medium);
    TestEqual(TEXT("item component default remains Small after enum renumbering"), GetDefault<UInventoryItemComponent>()->Size, EItemSize::Small);
    TestTrue(TEXT("Small compares below Medium"), EItemSize::Small < EItemSize::Medium);
    for (int32 Limit = 0; Limit < 5; ++Limit)
    {
        Default->MaxItemSize = Sizes[Limit];
        TestEqual(TEXT("size enum values are sequential from zero"), static_cast<uint8>(Sizes[Limit]), static_cast<uint8>(Limit));
        for (int32 ItemIndex = 0; ItemIndex < 5; ++ItemIndex)
            TestEqual(TEXT("maximum uses logical size order"), Default->IsItemSizeAllowed(Sizes[ItemIndex]), ItemIndex <= Limit);
    }
    Player->MaxItemSize = EItemSize::Medium;
    Large->GetItemComponent()->Size = EItemSize::Large;
    Small->GetItemComponent()->Size = EItemSize::Small;
    TestEqual(TEXT("20-slot Medium container exposes no Large allowance"), Player->GetRemainingItemCountForSize(EItemSize::Large), 0);
    TestEqual(TEXT("Large maximum count respects filter"), Player->GetMaxItemCountForSize(EItemSize::Large), 0);
    TestFalse(TEXT("oversize world item cannot enter storage"), Player->CanStoreLocally(Large));
    TestFalse(TEXT("oversize native storage drag rejected"), Player->RequestStoreDraggedItem(Large, Player, nullptr));
    TestEqual(TEXT("oversize rejection leaves item in world"), Large->GetItemPresence(), EItemPresence::World);
    TestTrue(TEXT("storage filter does not block pickup into empty equipment"), Player->PickupItem(Large, FInteractionContext(false)));
    TestTrue(TEXT("small item enters storage"), Player->AddItem(Small));
    TestFalse(TEXT("equipment swap cannot displace Large into Medium storage"), Player->RequestEquipDraggedItem(Small, Equipment, Player));
    TestEqual(TEXT("rejected swap preserves equipped item"), Equipment->GetAttachedItem(), static_cast<AInventoryItem*>(Large));
    TestTrue(TEXT("rejected swap preserves stored item"), Player->ContainsItem(Small));
    TestFalse(TEXT("equipped Large cannot store in Medium container"), Player->RequestStoreDraggedItem(Large, Player, Player));
    Player->MaxItemSize = EItemSize::Large;
    TestTrue(TEXT("raising maximum permits storage"), Player->RequestStoreDraggedItem(Large, Player, Player));
    Player->MaxItemSize = EItemSize::Medium;
    TestEqual(TEXT("lowering limit does not erase existing capacity usage"), Player->GetUsedSlotCapacity(), 5);
    Player->DropItem(Large);
    TestEqual(TEXT("oversize existing item can still leave storage"), Large->GetItemPresence(), EItemPresence::World);
    Player->SlotCapacity = 0;
    Player->MaxItemSize = EItemSize::ExtraSmall;
    TestEqual(TEXT("zero capacity still blocks XS"), Player->GetRemainingItemCountForSize(EItemSize::ExtraSmall), 0);
    TestFalse(TEXT("invalid size rejected"), Player->IsItemSizeAllowed(static_cast<EItemSize>(255)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryDragContextTest, "FirstPersonModule.Inventory.SubsystemDragContext", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryDragContextTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventorySubsystem* Subsystem = Fixture.World->GetSubsystem<UInventorySubsystem>();
    UInventoryManagerComponent* Player = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("Bag", EInventoryEquipmentSlotKind::Equipment)});
    ABattery* BagItem = Fixture.SpawnItem();
    UInventoryManagerComponent* Bag = Fixture.Manager(BagItem, 1);
    ABattery* Item = Fixture.SpawnItem();
    UInventoryItemSlotEntry* Entry = NewObject<UInventoryItemSlotEntry>(Fixture.World);
    UInventoryItemList* List = NewObject<UInventoryItemList>(Fixture.World);
    UInventoryItemSlot* Payload = NewObject<UInventoryItemSlot>();
    UDragDropOperation* Operation = NewObject<UDragDropOperation>();
    UDragDropOperation* Replacement = NewObject<UDragDropOperation>();
    struct FBindParameters { UInventoryManagerComponent* Manager; bool bVicinity; };
    FBindParameters Binding{Bag, false};

    TestFalse(TEXT("initially idle"), Subsystem->IsDraggingInventoryItem());
    TestFalse(TEXT("no drag does not match Small"), List->IsDraggedItemSize(EItemSize::Small));
    TestFalse(TEXT("idle compatibility is false"), List->IsDraggedItemCompatibleWithSelectedInventory());
    TestTrue(TEXT("equip selected container"), Player->TryEquipItem(BagItem));
    Subsystem->SetSelectedEquipmentSlot(Player->GetEquipmentSlot("Bag"));
    List->ProcessEvent(List->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    Item->GetItemComponent()->Size = EItemSize::Small;
    Bag->MaxItemSize = EItemSize::Medium;
    Payload->InventoryItem = Item;
    Payload->ItemClass = Item->GetClass();
    Operation->Payload = Payload;
    // Register even when an operation has no compatible preview visual.
    Entry->NativeOnDragDetected(FGeometry(), FPointerEvent(), Operation);
    TestTrue(TEXT("native card registers drag"), List->IsDraggingInventoryItem());
    TestEqual(TEXT("underlying actor exposed"), List->GetDraggedInventoryItem(), static_cast<AInventoryItem*>(Item));
    TestEqual(TEXT("operation exposed"), Entry->GetInventoryDragOperation(), Operation);
    TestEqual(TEXT("payload exposed"), Subsystem->GetInventoryDragPayload(), static_cast<UObject*>(Payload));
    TestEqual(TEXT("source widget exposed"), Subsystem->GetDragSourceWidget(), static_cast<UUserWidget*>(Entry));
    TestNull(TEXT("world source has no inventory"), Subsystem->GetDragSourceInventory());
    TestTrue(TEXT("selected equipped storage accepts small"), List->IsDraggedItemCompatibleWithSelectedInventory());
    TestTrue(TEXT("displayed storage accepts small"), List->IsDraggedItemCompatibleWithDisplayedInventory());
    for (EItemSize DraggedSize : {EItemSize::ExtraSmall, EItemSize::Small, EItemSize::Medium, EItemSize::Large, EItemSize::ExtraLarge})
    {
        Item->GetItemComponent()->Size = DraggedSize;
        for (EItemSize GroupSize : {EItemSize::ExtraSmall, EItemSize::Small, EItemSize::Medium, EItemSize::Large, EItemSize::ExtraLarge})
        {
            TestEqual(TEXT("subsystem matches only the exact live item size"), Subsystem->IsDraggedItemSize(GroupSize), DraggedSize == GroupSize);
            TestEqual(TEXT("list forwards exact size comparison"), List->IsDraggedItemSize(GroupSize), DraggedSize == GroupSize);
        }
    }
    Item->GetItemComponent()->Size = EItemSize::Large;
    TestFalse(TEXT("size limit reflected live"), List->IsDraggedItemCompatibleWithDisplayedInventory());
    Item->GetItemComponent()->Size = EItemSize::Small;
    Bag->SlotCapacity = 0;
    TestFalse(TEXT("capacity limit reflected live"), List->IsDraggedItemCompatibleWithSelectedInventory());
    TestTrue(TEXT("size still matches when capacity rejects item, allowing red group feedback"), List->IsDraggedItemSize(EItemSize::Small));
    Bag->SlotCapacity = 1;
    Binding.bVicinity = true;
    List->ProcessEvent(List->FindFunctionChecked("SetInventoryManagerComponent"), &Binding);
    TestFalse(TEXT("vicinity is not a storage destination"), List->IsDraggedItemCompatibleWithDisplayedInventory());
    Replacement->Payload = Payload;
    Subsystem->BeginInventoryDrag(Replacement, Entry);
    Operation->DragCancelled(FPointerEvent());
    TestEqual(TEXT("late old cancellation preserves new drag"), Subsystem->GetInventoryDragOperation(), Replacement);
    Replacement->Drop(FPointerEvent());
    TestFalse(TEXT("completed drop clears state"), Subsystem->IsDraggingInventoryItem());
    TestNull(TEXT("completed drop clears payload"), Subsystem->GetInventoryDragPayload());
    Subsystem->BeginInventoryDrag(Operation, Entry);
    Operation->DragCancelled(FPointerEvent());
    TestNull(TEXT("cancel clears actor"), Subsystem->GetDraggedInventoryItem());
    TestFalse(TEXT("cancel clears group highlight"), List->IsDraggedItemSize(EItemSize::Small));
    Subsystem->BeginInventoryDrag(Operation, Entry);
    Player->CloseInventoryWidget();
    TestFalse(TEXT("inventory close clears state"), Subsystem->IsDraggingInventoryItem());
    TestTrue(TEXT("player stores world item"), Player->RequestStoreDraggedItem(Item, Bag, nullptr));
    Payload->SetOwner(Bag);
    Subsystem->BeginInventoryDrag(Operation, Entry);
    TestEqual(TEXT("storage source captured"), Subsystem->GetDragSourceInventory(), Bag);
    TestTrue(TEXT("same storage needs no extra capacity"), Subsystem->IsDraggedItemCompatibleWithInventory(Bag));
    Subsystem->ClearInventoryDrag();
    Payload->InventoryItem = BagItem;
    Payload->SetOwner(Player);
    Subsystem->BeginInventoryDrag(Operation, Entry);
    TestEqual(TEXT("equipment source captured"), Subsystem->GetDragSourceEquipmentSlot(), Player->GetEquipmentSlot("Bag"));
    TestFalse(TEXT("self containment rejected"), Subsystem->IsDraggedItemCompatibleWithInventory(Bag));
    Subsystem->ClearInventoryDrag();
    Payload->InventoryItem = Item;
    Payload->SetOwner(Bag);
    Subsystem->BeginInventoryDrag(Operation, Entry);
    Item->Destroy();
    TestFalse(TEXT("destroyed actor ends drag"), Subsystem->IsDraggingInventoryItem());
    TestNull(TEXT("destroyed actor releases operation"), Subsystem->GetInventoryDragOperation());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventorySocketAttachmentTest, "FirstPersonModule.Inventory.SocketAttachment", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySocketAttachmentTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AActor* Owner = Fixture.SpawnOwner();
    UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Owner, TEXT("EquipmentMesh"));
    UStaticMesh* MeshAsset = NewObject<UStaticMesh>();
    UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(MeshAsset);
    FInventoryEquipmentSlotConfig Config = Slot("Bag", EInventoryEquipmentSlotKind::Equipment);
    UInventoryManagerComponent* Manager;
    UInventoryAttachmentComponent* Attachment;
    ABattery* Item = Fixture.SpawnItem();
    const UPlayerInventoryManagerComponent* Defaults = GetDefault<UPlayerInventoryManagerComponent>();

    for (const FInventoryEquipmentSlotConfig& Default : Defaults->EquipmentSlotConfigs)
    {
        const FName Expected = (Default.SlotID == "Primary" || Default.SlotID == "Secondary" || Default.SlotID == "Alternative") ? FName(*(Default.SlotID.ToString() + TEXT("Weapon"))) : Default.SlotID;

        TestTrue(TEXT("player slots enable socket attachment"), Default.bAttachToSocket);
        TestEqual(TEXT("player socket names follow slot names with weapon suffix"), Default.AttachmentSocket, Expected);
    }
    TestFalse(TEXT("generic configuration leaves sockets opt-in"), Config.bAttachToSocket);
    Socket->SocketName = "Bag";
    Socket->RelativeLocation = FVector(10, 20, 30);
    Socket->RelativeRotation = FRotator(0, 90, 0);
    MeshAsset->Sockets.Add(Socket);
    Mesh->SetStaticMesh(MeshAsset);
    Mesh->SetupAttachment(Owner->GetRootComponent());
    Mesh->SetRelativeLocation(FVector(0, 0, 100));
    Mesh->RegisterComponent();
    Config.bAttachToSocket = true;
    Config.AttachmentSocket = "Bag";
    Config.AttachmentTransform = FTransform(FRotator(0, 30, 0), FVector(5, 0, 0));
    Item->GetItemComponent()->AttachmentOffset = FTransform(FRotator(10, 0, 0), FVector(0, 2, 3), FVector(0.75));
    Manager = Fixture.Manager(Owner, 10, {Config});
    Attachment = Manager->GetEquipmentSlot("Bag");
    TestTrue(TEXT("equip routes to configured slot"), Manager->TryEquipItem(Item));
    TestEqual(TEXT("equipped item attaches to component containing socket"), Item->GetRootComponent()->GetAttachParent(), static_cast<USceneComponent*>(Mesh));
    TestEqual(TEXT("equipped item uses configured socket"), Item->GetRootComponent()->GetAttachSocketName(), FName("Bag"));
    const FTransform Relative = Item->GetItemComponent()->AttachmentOffset * Config.AttachmentTransform;
    const FTransform ExpectedWorld = Relative * Mesh->GetSocketTransform("Bag");
    TestTrue(TEXT("item offset composes with slot offset"), Item->GetRootComponent()->GetRelativeTransform().Equals(Relative));
    TestTrue(TEXT("equip transforms item to socket including offsets"), Item->GetActorTransform().Equals(ExpectedWorld));
    Attachment->ApplyAttachment();
    TestTrue(TEXT("reapplying does not accumulate offsets"), Item->GetActorTransform().Equals(ExpectedWorld));
    Attachment->Config.bAttachToSocket = false;
    Attachment->ApplyAttachment();
    TestEqual(TEXT("disabled sockets use owner root"), Item->GetRootComponent()->GetAttachParent(), Owner->GetRootComponent());
    TestEqual(TEXT("disabled socket name is ignored"), Item->GetRootComponent()->GetAttachSocketName(), NAME_None);
    Attachment->Config.AttachmentComponentName = Mesh->GetFName();
    Attachment->ApplyAttachment();
    TestEqual(TEXT("explicit component still works without sockets"), Item->GetRootComponent()->GetAttachParent(), static_cast<USceneComponent*>(Mesh));
    Attachment->Config.AttachmentComponentName = NAME_None;
    Attachment->Config.bAttachToSocket = true;
    Attachment->Config.AttachmentSocket = "MissingSocket";
    Attachment->ApplyAttachment();
    TestEqual(TEXT("missing socket safely falls back to root"), Item->GetRootComponent()->GetAttachParent(), Owner->GetRootComponent());
    TestEqual(TEXT("missing socket does not become bogus attachment name"), Item->GetRootComponent()->GetAttachSocketName(), NAME_None);
    Attachment->Config.AttachmentSocket = "Bag";
    Attachment->ProcessEvent(Attachment->FindFunctionChecked("OnRep_AttachedItem"), nullptr);
    TestEqual(TEXT("replicated config reapplies socket attachment"), Item->GetRootComponent()->GetAttachSocketName(), FName("Bag"));
    TestTrue(TEXT("equipped item can move back into storage"), Manager->RequestStoreDraggedItem(Item, Manager, Manager));
    TestNull(TEXT("storage clears slot ownership"), Item->GetItemComponent()->GetAttachmentSlot());
    TestEqual(TEXT("storage leaves socket attachment"), Item->GetRootComponent()->GetAttachSocketName(), NAME_None);
    TestTrue(TEXT("stored item reequips"), Manager->TryEquipItem(Item));
    TestTrue(TEXT("reequip restores offsets without accumulating them"), Item->GetActorTransform().Equals(ExpectedWorld));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventorySafePickupTest, "FirstPersonModule.Inventory.SafeEquipmentPickup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySafePickupTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Manager = Fixture.Manager(Fixture.SpawnOwner(), 1, {Slot("First", EInventoryEquipmentSlotKind::Equipment), Slot("Second", EInventoryEquipmentSlotKind::Equipment), Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    ABattery* First = Fixture.SpawnItem();
    ABattery* Second = Fixture.SpawnItem();
    ABattery* Stored = Fixture.SpawnItem();
    ABattery* Rejected = Fixture.SpawnItem();
    const FTransform OriginalTransform = Rejected->GetActorTransform();
    FBoolProperty* CanEquipProperty = FindFProperty<FBoolProperty>(UInventoryManagerComponent::StaticClass(), TEXT("bCanEquipItems"));

    First->GetItemComponent()->Size = EItemSize::Small;
    Second->GetItemComponent()->Size = EItemSize::Small;
    Stored->GetItemComponent()->Size = EItemSize::Small;
    Rejected->GetItemComponent()->Size = EItemSize::Small;
    TestTrue(TEXT("empty equipment makes pickup available"), Manager->CanPickup(First));
    TestTrue(TEXT("short pickup prefers empty equipment over storage"), Manager->PickupItem(First, FInteractionContext(false)));
    TestEqual(TEXT("first compatible equipment receives first item"), Manager->GetEquipmentSlot("First")->GetAttachedItem(), static_cast<AInventoryItem*>(First));
    TestEqual(TEXT("equipment pickup consumes no storage"), Manager->GetUsedSlotCapacity(), 0);
    TestTrue(TEXT("pickup skips occupied slot to use another empty compatible slot"), Manager->PickupItem(Second, FInteractionContext(false)));
    TestEqual(TEXT("second slot receives second item"), Manager->GetEquipmentSlot("Second")->GetAttachedItem(), static_cast<AInventoryItem*>(Second));
    TestTrue(TEXT("occupied equipment falls back to storage"), Manager->PickupItem(Stored, FInteractionContext(false)));
    TestTrue(TEXT("fallback item is stored"), Manager->ContainsItem(Stored));
    TestNull(TEXT("short pickup does not use empty hands as equipment fallback"), Manager->GetEquippedItem());
    TestFalse(TEXT("occupied equipment and full storage disable pickup"), Manager->CanPickup(Rejected));
    TestFalse(TEXT("pickup never swaps when storage is full"), Manager->PickupItem(Rejected, FInteractionContext(false)));
    TestEqual(TEXT("first equipped item preserved"), Manager->GetEquipmentSlot("First")->GetAttachedItem(), static_cast<AInventoryItem*>(First));
    TestEqual(TEXT("second equipped item preserved"), Manager->GetEquipmentSlot("Second")->GetAttachedItem(), static_cast<AInventoryItem*>(Second));
    TestTrue(TEXT("stored item preserved"), Manager->ContainsItem(Stored));
    TestEqual(TEXT("rejected item remains in world"), Rejected->GetItemPresence(), EItemPresence::World);
    TestNull(TEXT("rejected item retains world ownership"), Rejected->GetOwner());
    TestTrue(TEXT("rejected item remains at original location"), Rejected->GetActorTransform().Equals(OriginalTransform));
    Manager->DropItem(Second);
    TestTrue(TEXT("empty equipment permits pickup even with full storage"), Manager->CanPickup(Rejected));
    TestTrue(TEXT("full storage does not block empty equipment"), Manager->PickupItem(Rejected, FInteractionContext(false)));
    Manager->DropItem(Stored);
    Manager->MaxItemSize = EItemSize::ExtraSmall;
    TestFalse(TEXT("occupied equipment does not bypass maximum storage size"), Manager->PickupItem(Stored, FInteractionContext(false)));
    Manager->MaxItemSize = EItemSize::Small;
    Manager->DropItem(First);
    if (!TestNotNull(TEXT("equipping permission property exists"), CanEquipProperty))
        return false;
    CanEquipProperty->SetPropertyValue_InContainer(Manager, false);
    TestTrue(TEXT("disabled equipping falls back to storage"), Manager->PickupItem(First, FInteractionContext(false)));
    TestTrue(TEXT("disabled-equipping fallback stores item"), Manager->ContainsItem(First));
    TestNull(TEXT("disabled equipment slot remains empty"), Manager->GetEquipmentSlot("First")->GetAttachedItem());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryHeldPickupTest, "FirstPersonModule.Inventory.LongHoldHandsOnly", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryHeldPickupTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    UInventoryManagerComponent* Manager = Fixture.Manager(Fixture.SpawnOwner(), 10, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment), Slot("MainHand", EInventoryEquipmentSlotKind::MainHand)});
    ABattery* First = Fixture.SpawnItem();
    ABattery* Second = Fixture.SpawnItem();
    ABattery* Third = Fixture.SpawnItem();
    UInventoryManagerComponent* NoHands = Fixture.Manager(Fixture.SpawnOwner(), 10, {Slot("Equipment", EInventoryEquipmentSlotKind::Equipment)});
    UInventoryManagerComponent* OffHandOnly = Fixture.Manager(Fixture.SpawnOwner(), 0, {Slot("OffHand", EInventoryEquipmentSlotKind::OffHand)});

    TestTrue(TEXT("long pickup is available with compatible hand"), Manager->CanPickup(First, true));
    TestTrue(TEXT("long pickup takes item into hand"), Manager->PickupItem(First, FInteractionContext(true)));
    TestEqual(TEXT("main hand receives item"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(First));
    TestNull(TEXT("long pickup ignores empty compatible equipment"), Manager->GetEquipmentSlot("Equipment")->GetAttachedItem());
    TestEqual(TEXT("long pickup ignores available storage"), Manager->GetInventorySlots().Num(), 0);
    TestTrue(TEXT("occupied hand still offers long pickup"), Manager->CanPickup(Second, true));
    TestTrue(TEXT("long hold swaps only the held item"), Manager->PickupItem(Second, FInteractionContext(true)));
    TestEqual(TEXT("new item replaces held item"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Second));
    TestEqual(TEXT("old hand item safely drops into world"), First->GetItemPresence(), EItemPresence::World);
    TestNull(TEXT("old hand item ownership clears"), First->GetOwner());
    TestNull(TEXT("hand swap does not fill equipment"), Manager->GetEquipmentSlot("Equipment")->GetAttachedItem());
    TestEqual(TEXT("hand swap does not store the old item"), Manager->GetInventorySlots().Num(), 0);
    TestTrue(TEXT("short pickup still equips specialized slot"), Manager->PickupItem(Third, FInteractionContext(false)));
    TestEqual(TEXT("short pickup leaves held item alone"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Second));
    TestEqual(TEXT("short pickup fills specialized equipment"), Manager->GetEquipmentSlot("Equipment")->GetAttachedItem(), static_cast<AInventoryItem*>(Third));
    TestFalse(TEXT("no hands blocks long pickup despite free equipment/storage"), NoHands->CanPickup(First, true));
    TestFalse(TEXT("long pickup never falls back to equipment/storage"), NoHands->PickupItem(First, FInteractionContext(true)));
    TestEqual(TEXT("no-hand rejection leaves item in world"), First->GetItemPresence(), EItemPresence::World);
    TestTrue(TEXT("configured off hand is supported"), OffHandOnly->PickupItem(First, FInteractionContext(true)));
    TestEqual(TEXT("off hand receives item"), OffHandOnly->GetEquipmentSlot("OffHand")->GetAttachedItem(), static_cast<AInventoryItem*>(First));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryPreviewAttachmentsTest, "FirstPersonModule.Inventory.PreviewAttachments", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryPreviewAttachmentsTest::RunTest(const FString& Parameters)
{
    using namespace InventoryRoutingTests;
    FWorldFixture Fixture;
    AFirstPersonCharacter* Character = Fixture.World->SpawnActor<AFirstPersonCharacter>();
    ACharacterPreviewPawn* Preview = Fixture.World->SpawnActor<ACharacterPreviewPawn>();
    USceneCaptureComponent2D* Capture = NewObject<USceneCaptureComponent2D>(Character);
    UInventoryManagerComponent* Manager = Character->GetInventoryManager();
    ABattery* Item = Fixture.SpawnItem();
    UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(Item);
    USkeletalMeshComponent* SkeletalVisual = NewObject<USkeletalMeshComponent>(Item);
    UBoxComponent* CollisionOnly = NewObject<UBoxComponent>(Item);
    ABattery* NestedItem = Fixture.SpawnItem();
    UInventoryManagerComponent* NestedManager = Fixture.Manager(Item, 0, {Slot("Attachment", EInventoryEquipmentSlotKind::Equipment)});
    UStaticMeshComponent* NestedVisual = NewObject<UStaticMeshComponent>(NestedItem);
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UMaterial* Material = NewObject<UMaterial>();
    UMaterial* ReplacementMaterial = NewObject<UMaterial>();
    UStaticMeshComponent* Copy;
    USkeletalMeshComponent* SkeletalCopy;
    USceneComponent* RootCopy;
    int32 CopyCount;

    Preview->Mesh->SetSkeletalMesh(Character->GetMesh()->GetSkeletalMeshAsset());
    Manager->InitializeEquipmentSlots();
    Manager->SlotCapacity = 2;
    Item->GetItemComponent()->Size = EItemSize::Small;
    Visual->SetupAttachment(Item->GetRootComponent());
    Visual->SetStaticMesh(Cube);
    Visual->SetMaterial(0, Material);
    Visual->SetRelativeTransform(FTransform(FRotator(0, 20, 0), FVector(2, 3, 4), FVector(0.4)));
    Visual->RegisterComponent();
    SkeletalVisual->SetupAttachment(Item->GetRootComponent());
    SkeletalVisual->SetLeaderPoseComponent(Character->GetMesh());
    SkeletalVisual->RegisterComponent();
    CollisionOnly->SetupAttachment(Item->GetRootComponent());
    CollisionOnly->RegisterComponent();
    Capture->ShowOnlyComponent(Preview->Mesh);
    TestTrue(TEXT("source equips in hands"), Manager->PickupItem(Item, FInteractionContext(true)));
    // Represent the actual socket attachment; copying it must not rerun item equip logic.
    Item->AttachToComponent(Character->GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("MainHand"));
    Item->SetActorRelativeTransform(FTransform(FRotator(0, 40, 0), FVector(10, 15, 20)));
    NestedVisual->SetupAttachment(NestedItem->GetRootComponent());
    NestedVisual->SetStaticMesh(Cube);
    NestedVisual->RegisterComponent();
    TestTrue(TEXT("nested equipment attaches to held item"), NestedManager->TryEquipItem(NestedItem));
    NestedItem->AttachToComponent(Visual, FAttachmentTransformRules::KeepRelativeTransform);
    Preview->SyncEquipmentAttachments(Character, Capture);
    Copy = Cast<UStaticMeshComponent>(Preview->GetAttachmentCopy(Visual));
    SkeletalCopy = Cast<USkeletalMeshComponent>(Preview->GetAttachmentCopy(SkeletalVisual));
    RootCopy = Preview->GetAttachmentCopy(Item->GetRootComponent());
    if (!TestNotNull(TEXT("static visual has separate copy"), Copy) || !TestNotNull(TEXT("item root is mirrored"), RootCopy) || !TestNotNull(TEXT("skeletal visual has separate copy"), SkeletalCopy))
        return false;
    TestTrue(TEXT("copy is a separate component"), Copy != Visual);
    TestEqual(TEXT("copy is owned by preview only"), Copy->GetOwner(), static_cast<AActor*>(Preview));
    TestEqual(TEXT("root uses preview mesh"), RootCopy->GetAttachParent(), static_cast<USceneComponent*>(Preview->Mesh));
    TestEqual(TEXT("socket name preserved"), RootCopy->GetAttachSocketName(), FName("MainHand"));
    TestTrue(TEXT("item attachment offset preserved exactly"), RootCopy->GetRelativeTransform().Equals(Item->GetRootComponent()->GetRelativeTransform()));
    TestTrue(TEXT("child mesh transform preserved"), Copy->GetRelativeTransform().Equals(Visual->GetRelativeTransform()));
    TestTrue(TEXT("visual mesh asset copied"), Copy->GetStaticMesh() == Cube);
    TestEqual(TEXT("material override copied"), Copy->GetMaterial(0), static_cast<UMaterialInterface*>(Material));
    TestEqual(TEXT("clothing follows preview pose"), SkeletalCopy->LeaderPoseComponent.Get(), static_cast<USkinnedMeshComponent*>(Preview->Mesh));
    TestEqual(TEXT("copy has no collision"), Copy->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
    TestTrue(TEXT("copy is capture only"), Copy->bVisibleInSceneCaptureOnly);
    TestTrue(TEXT("capture includes copy"), Capture->ShowOnlyComponents.Contains(Copy));
    TestNull(TEXT("collision helper is not copied"), Preview->GetAttachmentCopy(CollisionOnly));
    TestNotNull(TEXT("nested equipment visual is copied"), Preview->GetAttachmentCopy(NestedVisual));
    TestEqual(TEXT("nested root attaches to copied parent mesh"), Preview->GetAttachmentCopy(NestedItem->GetRootComponent())->GetAttachParent(), static_cast<USceneComponent*>(Copy));
    TestEqual(TEXT("real item ownership is unchanged"), Item->GetItemComponent()->GetInventoryManager(), Manager);
    TestEqual(TEXT("real equipped item is unchanged"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Item));
    CopyCount = Capture->ShowOnlyComponents.Num();
    Visual->SetMaterial(0, ReplacementMaterial);
    Visual->SetRelativeLocation(FVector(6, 7, 8));
    Preview->SyncEquipmentAttachments(Character, Capture);
    TestEqual(TEXT("refresh reuses copy"), Preview->GetAttachmentCopy(Visual), static_cast<USceneComponent*>(Copy));
    TestEqual(TEXT("refresh does not duplicate capture entries"), Capture->ShowOnlyComponents.Num(), CopyCount);
    TestEqual(TEXT("material changes refresh"), Copy->GetMaterial(0), static_cast<UMaterialInterface*>(ReplacementMaterial));
    TestTrue(TEXT("component transform changes refresh"), Copy->GetRelativeTransform().Equals(Visual->GetRelativeTransform()));
    Visual->SetVisibility(false);
    Preview->SyncEquipmentAttachments(Character, Capture);
    TestFalse(TEXT("hidden source visual stays hidden"), Copy->IsVisible());
    TestTrue(TEXT("held item moves into storage"), Manager->RequestStoreDraggedItem(Item, Manager, Manager));
    Preview->SyncEquipmentAttachments(Character, Capture);
    TestNull(TEXT("stored item removes visual copy"), Preview->GetAttachmentCopy(Visual));
    TestNull(TEXT("nested equipment inside storage is not shown"), Preview->GetAttachmentCopy(NestedVisual));
    TestEqual(TEXT("removed visuals leave capture list"), Capture->ShowOnlyComponents.Num(), 1);
    TestTrue(TEXT("stored item can re-equip"), Manager->TryEquipItem(Item));
    Preview->SyncEquipmentAttachments(Character, Capture);
    TestNotNull(TEXT("reequip creates visual again"), Preview->GetAttachmentCopy(Visual));
    Preview->ClearEquipmentAttachments(Capture);
    TestNull(TEXT("close clears visual copies"), Preview->GetAttachmentCopy(Visual));
    TestEqual(TEXT("close preserves body in capture list"), Capture->ShowOnlyComponents.Num(), 1);
    TestEqual(TEXT("clearing preview leaves real item equipped"), Manager->GetEquippedItem(), static_cast<AInventoryItem*>(Item));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashlightInputTest, "FirstPersonModule.Inventory.FlashlightInputAndLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFlashlightInputTest::RunTest(const FString& Parameters)
{
    InventoryRoutingTests::FWorldFixture Fixture;
    AFirstPersonCharacter* Player = Fixture.World->SpawnActor<AFirstPersonCharacter>();
    AFirstPersonCharacter* Stranger = Fixture.World->SpawnActor<AFirstPersonCharacter>();
    UInventoryManagerComponent* Manager = Player->GetInventoryManager();
    AFlashlight* Flashlight = Fixture.World->SpawnActor<AFlashlight>();
    UInteractiveComponent* Focus = NewObject<UInteractiveComponent>(Fixture.SpawnOwner());
    FObjectProperty* FocusProperty = FindFProperty<FObjectProperty>(UInteractiveManagerComponent::StaticClass(), TEXT("FocusedInteractive"));

    Manager->InitializeEquipmentSlots();
    TestFalse(TEXT("World flashlight cannot toggle"), Flashlight->ToggleFlashlight(Player));
    TestTrue(TEXT("Equip flashlight to hands"), Manager->RequestEquipDraggedItem(Flashlight, Manager->GetEquipmentSlot(TEXT("MainHand")), nullptr));
    TestEqual(TEXT("Player resolves held flashlight"), Player->GetHeldFlashlight(), Flashlight);
    TestFalse(TEXT("Other player cannot toggle it"), Flashlight->ToggleFlashlight(Stranger));
    TestEqual(TEXT("Dedicated key defaults to L"), Player->FlashlightToggleKey, EKeys::L);
    Player->ToggleHeldFlashlight();
    TestTrue(TEXT("L toggles on without a battery"), Flashlight->IsFlashlightOn());
    TestTrue(TEXT("Beam visible"), Flashlight->Beam->IsVisible());
    Player->ProcessEvent(Player->FindFunctionChecked(TEXT("BeginInteraction")), nullptr);
    Player->ProcessEvent(Player->FindFunctionChecked(TEXT("EndInteraction")), nullptr);
    TestFalse(TEXT("F with no focus toggles once"), Flashlight->IsFlashlightOn());
    FocusProperty->SetObjectPropertyValue_InContainer(Player->GetInteractionsManager(), Focus);
    Player->ProcessEvent(Player->FindFunctionChecked(TEXT("BeginInteraction")), nullptr);
    Player->ProcessEvent(Player->FindFunctionChecked(TEXT("EndInteraction")), nullptr);
    TestFalse(TEXT("F preserves focused interaction"), Flashlight->IsFlashlightOn());
    Player->ToggleHeldFlashlight();
    TestTrue(TEXT("L ignores focused interaction"), Flashlight->IsFlashlightOn());
    Flashlight->Tick(0.016f);
    TestEqual(TEXT("Temporary attachment stays on character"), Flashlight->GetAttachParentActor(), static_cast<AActor*>(Player));
    TestTrue(TEXT("Temporary placement offset outward"), Flashlight->GetActorLocation().X > Player->GetActorLocation().X + 30);
    Flashlight->SetRole(ROLE_SimulatedProxy);
    TestFalse(TEXT("Client cannot mutate authoritative state directly"), Flashlight->ToggleFlashlight(Player));
    Flashlight->SetRole(ROLE_Authority);
    Manager->SlotCapacity = 4;
    TestTrue(TEXT("Held flashlight can store"), Manager->RequestStoreDraggedItem(Flashlight, Manager, Manager));
    TestFalse(TEXT("Storing turns light off"), Flashlight->IsFlashlightOn());
    TestFalse(TEXT("Stored beam hidden"), Flashlight->Beam->IsVisible());
    Player->ToggleHeldFlashlight();
    TestFalse(TEXT("Stored flashlight cannot toggle"), Flashlight->IsFlashlightOn());
    TestTrue(TEXT("Reequip stored flashlight"), Manager->RequestEquipDraggedItem(Flashlight, Manager->GetEquipmentSlot(TEXT("MainHand")), Manager));
    Player->ToggleHeldFlashlight();
    TestTrue(TEXT("Reequipped flashlight works"), Flashlight->IsFlashlightOn());
    TestTrue(TEXT("Drop flashlight"), Manager->RequestDropDraggedItem(Flashlight, Manager));
    TestFalse(TEXT("Dropping turns off"), Flashlight->IsFlashlightOn());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashlightBatteryTest, "FirstPersonModule.Inventory.FlashlightBatterySlot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFlashlightBatteryTest::RunTest(const FString& Parameters)
{
    InventoryRoutingTests::FWorldFixture Fixture;
    AFirstPersonCharacter* Player = Fixture.World->SpawnActor<AFirstPersonCharacter>();
    AFlashlight* Flashlight = Fixture.World->SpawnActor<AFlashlight>();
    ABattery* Battery = Fixture.SpawnItem();
    ABattery* Second = Fixture.SpawnItem();
    AFlashlight* WrongType = Fixture.World->SpawnActor<AFlashlight>();
    UInventoryManagerComponent* Manager = Player->GetInventoryManager();

    Manager->InitializeEquipmentSlots();
    Flashlight->InventoryManager->InitializeEquipmentSlots();
    UInventoryAttachmentComponent* Slot = Flashlight->GetBatterySlot();
    if (!TestNotNull(TEXT("Battery slot exists"), Slot))
        return false;
    TestTrue(TEXT("Battery accepted"), Slot->AcceptsItemClass(Battery));
    TestFalse(TEXT("Other equipment rejected"), Slot->AcceptsItemClass(WrongType));
    TestTrue(TEXT("Hold flashlight"), Manager->RequestEquipDraggedItem(Flashlight, Manager->GetEquipmentSlot(TEXT("MainHand")), nullptr));
    TestTrue(TEXT("Short pickup inserts battery into held flashlight"), Manager->PickupItem(Battery, FInteractionContext(false)));
    TestEqual(TEXT("Battery occupies exact slot"), Slot->GetAttachedItem(), static_cast<AInventoryItem*>(Battery));
    TestFalse(TEXT("Full battery slot cannot silently replace"), Manager->PickupItem(Second, FInteractionContext(false)));
    TestEqual(TEXT("Original battery preserved"), Slot->GetAttachedItem(), static_cast<AInventoryItem*>(Battery));
    Player->ToggleHeldFlashlight();
    TestTrue(TEXT("Installed battery flashlight toggles"), Flashlight->IsFlashlightOn());
    Player->GetVitalsComponent()->Kill(nullptr, nullptr, nullptr);
    TestFalse(TEXT("Dead holder cannot toggle"), Flashlight->ToggleFlashlight(Player));
    return true;
}

#endif
