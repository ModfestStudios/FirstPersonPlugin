// Fill out your copyright notice in the Description page of Project Settings.


#include "Inventory/InventoryItem.h"
#include "Components/InventoryItemComponent.h"
#include "Components/InventoryManagerComponent.h"
#include "Inventory/Inventory.h"
#include "Components/SceneComponent.h"
#include "Components/InteractiveComponent.h"
#include "Components/InventoryAttachmentComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/MeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Components/PlayerInventoryManagerComponent.h"
#include "Characters/FirstPersonCharacter.h"

/*actions*/
#include "Interactives/Actions/PickupAction.h"
#include "Interactives/Actions/DropAction.h"


//===================GROUND PLACEMENT===================
bool AInventoryItem::FindSafeDropTransform(AActor* DroppingActor, FTransform& OutTransform) const
{
    if (!IsValid(DroppingActor) || !GetWorld())
        return false;

    const FQuat Rotation = FRotator(0.0, DroppingActor->GetActorRotation().Yaw, 0.0).Quaternion();
    const FTransform PlacementFrame(Rotation, FVector::ZeroVector, GetActorScale3D());
    FBox Bounds(ForceInit);
    TArray<UMeshComponent*> Meshes;
    FVector Feet = DroppingActor->GetActorLocation();
    FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(InventoryDropFloor), false, this);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(InventoryDropClearance), false, this);
    TArray<AActor*> AttachedActors;

    GetComponents(Meshes);
    for (UMeshComponent* Mesh : Meshes)
    {
        const FTransform Relative = Mesh->GetComponentTransform().GetRelativeTransform(GetActorTransform());
        const FBox MeshBounds = Mesh->CalcBounds(Relative * PlacementFrame).GetBox();

        if (!MeshBounds.GetExtent().IsNearlyZero())
            Bounds += MeshBounds;
    }
    if (!Bounds.IsValid)
        Bounds = FBox(FVector(-10.0), FVector(10.0));
    if (const UCapsuleComponent* Capsule = DroppingActor->FindComponentByClass<UCapsuleComponent>())
        Feet.Z = Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
    FloorQuery.AddIgnoredActor(DroppingActor);
    DroppingActor->GetAttachedActors(AttachedActors, true, true);
    FloorQuery.AddIgnoredActors(AttachedActors);

    const FVector Extent = Bounds.GetExtent().ComponentMax(FVector(1.0));
    const FVector Offset = Bounds.GetCenter();
    const float BaseRadius = FMath::Max(75.0, FMath::Max(Extent.X, Extent.Y) + 50.0);

    if (BaseRadius > 200.0f)
        return false;

    for (int32 Ring = 0; Ring < 3; ++Ring)
        for (int32 Direction = 0; Direction < 8; ++Direction)
        {
            const double Angle = FMath::DegreesToRadians(DroppingActor->GetActorRotation().Yaw + Direction * 45.0);
            const FVector Candidate = Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (BaseRadius + Ring * 45.0);
            FHitResult Floor;

            if (!GetWorld()->LineTraceSingleByChannel(Floor, Candidate + FVector(0, 0, 50), Candidate - FVector(0, 0, 150), ECC_Visibility, FloorQuery) || Floor.ImpactNormal.Z < 0.7 || Floor.ImpactPoint.Z > Feet.Z + 20.0)
                continue;

            const FVector Center(Candidate.X, Candidate.Y, Floor.ImpactPoint.Z + Extent.Z + 4.0);
            bool bSupported = true;

            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                const FVector Foot = FVector(Candidate.X + ((Corner & 1) ? 1 : -1) * Extent.X, Candidate.Y + ((Corner & 2) ? 1 : -1) * Extent.Y, Floor.ImpactPoint.Z);
                FHitResult Support;

                if (!GetWorld()->LineTraceSingleByChannel(Support, Foot + FVector(0, 0, 12), Foot - FVector(0, 0, 12), ECC_Visibility, FloorQuery) || Support.ImpactNormal.Z < 0.7 || FMath::Abs(Support.ImpactPoint.Z - Floor.ImpactPoint.Z) > 6.0)
                {
                    bSupported = false;
                    break;
                }
            }
            if (!bSupported || GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(Extent + FVector(2.0)), ClearanceQuery) || GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_WorldDynamic, FCollisionShape::MakeBox(Extent + FVector(2.0)), ClearanceQuery))
                continue;

            OutTransform = FTransform(Rotation, Center - Offset, GetActorScale3D());
            return true;
        }
    return false;
}

void AInventoryItem::PrepareDropTransform(const FTransform& Transform)
{
    PendingDropTransform = Transform;
}

// Sets default values

AInventoryItem::AInventoryItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetRootComponent(ObjectInitializer.CreateDefaultSubobject<USceneComponent>(this, TEXT("ItemRoot")));
	InteractiveComponent = ObjectInitializer.CreateDefaultSubobject<UInteractiveComponent>(this, TEXT("Interactive Component"));
	if (InteractiveComponent)
	{
		InteractiveComponent->SetupAttachment(GetRootComponent());
		InteractiveComponent->ActionConfigs.Add(FInteractiveActionConfig(UPickupAction::StaticClass()));
		InteractiveComponent->ActionConfigs.Add(FInteractiveActionConfig(UDropAction::StaticClass()));
	}


	ItemComponent = ObjectInitializer.CreateDefaultSubobject<UInventoryItemComponent>(this, TEXT("ItemComp"));
	if (ItemComponent)
	{
		AddOwnedComponent(ItemComponent);

		ItemComponent->bAutoEquip = false;
	}



	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
}

// Called when the game starts or when spawned
void AInventoryItem::BeginPlay()
{
	Super::BeginPlay();	
}

// Called every frame
void AInventoryItem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

//================================================
//==================INTERACTION===================
//================================================

void AInventoryItem::NativeOnInteractionStarted(AFirstPersonCharacter* User, UInteractiveComponent* Interactive, const UInteractiveAction* Action, const FInteractionContext& Context)
{
    if (IsValid(User) && Action && Action->IsA<UPickupAction>() && ItemComponent)
        StartPickup(User, ItemComponent, User->GetInventoryManager(), Context);
}

void AInventoryItem::NativeOnInteractionCompleted(AFirstPersonCharacter* User, UInteractiveComponent* Interactive, const UInteractiveAction* Action, const FInteractionContext& Context)
{
    if (!IsValid(User) || !IsValid(Action) || !User->HasAuthority() || !ItemComponent)
		return;

	UInventoryManagerComponent* Receiving = User->GetInventoryManager();

    if (!Receiving)
		return;


    if (Action->IsA<UPickupAction>())
    {
        const bool bSucceeded = Receiving->PickupItem(this, Context);

        StopPickup(User, ItemComponent, Receiving, Context, bSucceeded ? EInventoryItemOperationEndReason::Completed : EInventoryItemOperationEndReason::Interrupted);
    }
    else if (Action->IsA<UDropAction>())
    {
        if (UInventoryManagerComponent* Holder = ItemComponent->GetInventoryManager())
            Holder->DropItem(this);
    }
}

void AInventoryItem::NativeOnInteractionCanceled(AFirstPersonCharacter* User, UInteractiveComponent* Interactive, const UInteractiveAction* Action, const FInteractionContext& Context)
{
    if (Action && Action->IsA<UPickupAction>() && ItemComponent)
        StopPickup(User, ItemComponent, IsValid(User) ? User->GetInventoryManager() : nullptr, Context, Context.bInterrupted ? EInventoryItemOperationEndReason::Interrupted : EInventoryItemOperationEndReason::Canceled);
}

bool AInventoryItem::IsActionAvailable_Implementation(const AFirstPersonCharacter* User, const UInteractiveComponent* Interactive, const UInteractiveAction* Action) const
{
	if (!Action || !ItemComponent)
		return false;

	const bool bInWorld = ItemComponent->GetItemPresence() == EItemPresence::World;

	if (Action->IsA<UPickupAction>())
	{
		return bInWorld && IInventoryItemInterface::Execute_CanBePickedUp(this);
	}
	if (Action->IsA<UDropAction>())
	{
		return !bInWorld;
	}

	return false;
}

FText AInventoryItem::GetItemName()
{
	return GetItemComponent()->GetItemName();
}

UMaterialInterface* AInventoryItem::GetItemIcon()
{
	return ItemComponent->GetItemIcon();
}

EItemSize AInventoryItem::GetItemSize()
{
	if (ItemComponent)
		return ItemComponent->GetItemSize();
	else
		return EItemSize::Small;
}

EItemPresence AInventoryItem::GetItemPresence()
{
	return ItemComponent->GetItemPresence();
}

bool AInventoryItem::CanBePickedUp_Implementation() const
{
	if (!ItemComponent || ItemComponent->GetItemPresence() != EItemPresence::World)
		return false;

	return true;
}

void AInventoryItem::NativeOnItemStored(AActor* StorageActor)
{
    if (!IsValid(StorageActor) || !ItemComponent)
        return;

    TArray<UPrimitiveComponent*> Primitives;

    GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives)
        Primitive->SetSimulatePhysics(false);
    AttachToActor(StorageActor, FAttachmentTransformRules::KeepWorldTransform);
    SetActorHiddenInGame(true);
}

void AInventoryItem::NativeOnEquippingCompleted(AFirstPersonCharacter* User, UInventoryItemComponent* Component, UInventoryManagerComponent* Manager)
{
    TArray<UPrimitiveComponent*> Primitives;

    GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives) Primitive->SetSimulatePhysics(false);
    if (Component && Component->GetAttachmentSlot()) Component->GetAttachmentSlot()->ApplyAttachment();
    SetActorHiddenInGame(false);
}

void AInventoryItem::NativeOnItemPickedUp(AActor* ReceivingActor, const FInteractionContext& Context)
{

}

void AInventoryItem::NativeOnItemDropped(AActor* RejectingActor)
{
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

    if (HasAuthority() && PendingDropTransform.IsSet())
    {
        SetActorTransform(PendingDropTransform.GetValue(), false, nullptr, ETeleportType::TeleportPhysics);
        PendingDropTransform.Reset();
        ForceNetUpdate();
    }

    SetActorHiddenInGame(false);

    if (ItemComponent)
        ItemComponent->EnableCollision();
    else
        SetActorEnableCollision(true);
}

UInventoryItemComponent* AInventoryItem::GetItemComponent()
{
	return ItemComponent;
}

//================================================
//==================ATTACHMENTS===================
//================================================

void AInventoryItem::OnItemAttached(AInventoryItem* Item, UInventoryAttachmentComponent* AttachedComponent)
{

}

//================================================
//====================MANAGER=====================
//================================================

UInventoryManagerComponent* AInventoryItem::GetInventoryManager()
{
    return FindComponentByClass<UInventoryManagerComponent>();
}

//================================================
//======================GRID======================
//================================================

void AInventoryItem::UpdateGridKey(FIntPoint NewGridKey)
{
	RegisteredGridKey = NewGridKey;
}

