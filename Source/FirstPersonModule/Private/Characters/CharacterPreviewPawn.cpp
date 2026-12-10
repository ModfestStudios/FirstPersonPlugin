// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/CharacterPreviewPawn.h"

/*components*/
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/Character.h"
#include "Inventory/InventoryItem.h"

//================ PREVIEW ATTACHMENTS ================

void ACharacterPreviewPawn::SyncEquipmentAttachments(ACharacter* SourceCharacter, USceneCaptureComponent2D* Capture)
{
    TArray<AActor*> AttachedActors;
    TSet<USceneComponent*> ActiveSources;
    TFunction<USceneComponent*(USceneComponent*)> Mirror;

    if (!IsValid(SourceCharacter) || !IsValid(SourceCharacter->GetMesh()) || !IsValid(Mesh) || !IsValid(Capture))
    {
        ClearEquipmentAttachments(Capture);
        return;
    }

    // Mirror the actual attachment hierarchy, including item roots, child meshes and nested items.
    // This preserves the socket and the already-composed slot/item offsets exactly once.
    Mirror = [&](USceneComponent* Source) -> USceneComponent*
    {
        USceneComponent* Copy;
        USceneComponent* Parent;
        const bool bCharacterComponent = IsValid(Source) && Source->GetOwner() == SourceCharacter;

        if (!IsValid(Source) || Source == SourceCharacter->GetMesh())
            return Mesh;
        if (ActiveSources.Contains(Source))
            return GetAttachmentCopy(Source);
        ActiveSources.Add(Source);
        Parent = bCharacterComponent ? Mesh : Mirror(Source->GetAttachParent());
        Copy = GetAttachmentCopy(Source);
        if (!Copy)
        {
            if (!bCharacterComponent && Source->IsA<UStaticMeshComponent>())
                Copy = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            else if (!bCharacterComponent && Source->IsA<USkeletalMeshComponent>())
                Copy = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
            else
                Copy = NewObject<USceneComponent>(this, NAME_None, RF_Transient);
            Copy->SetMobility(EComponentMobility::Movable);
            AttachmentCopies.Add(Source, Copy);
            if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Copy))
            {
                Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Primitive->SetGenerateOverlapEvents(false);
                Primitive->SetOwnerNoSee(false);
                Primitive->SetOnlyOwnerSee(true);
                Primitive->SetVisibleInSceneCaptureOnly(true);
                Primitive->SetCastShadow(false);
                Primitive->SetLightingChannels(false, false, true);
                Capture->ShowOnlyComponent(Primitive);
            }
            Copy->RegisterComponent();
        }
        const FName Socket = bCharacterComponent ? NAME_None : Source->GetAttachSocketName();

        if (Copy->GetAttachParent() != Parent || Copy->GetAttachSocketName() != Socket)
            Copy->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
        Copy->SetRelativeTransform(bCharacterComponent ? Source->GetComponentTransform().GetRelativeTransform(SourceCharacter->GetMesh()->GetComponentTransform()) : Source->GetRelativeTransform());
        Copy->SetVisibility(Source->IsVisible() && !Source->bHiddenInGame && !Source->GetOwner()->IsHidden());

        if (UStaticMeshComponent* StaticCopy = Cast<UStaticMeshComponent>(Copy))
        {
            UStaticMeshComponent* StaticSource = CastChecked<UStaticMeshComponent>(Source);

            if (StaticCopy->GetStaticMesh() != StaticSource->GetStaticMesh())
                StaticCopy->SetStaticMesh(StaticSource->GetStaticMesh());
        }
        if (USkeletalMeshComponent* SkeletalCopy = Cast<USkeletalMeshComponent>(Copy))
        {
            USkeletalMeshComponent* SkeletalSource = CastChecked<USkeletalMeshComponent>(Source);
            USkinnedMeshComponent* Leader = SkeletalSource->LeaderPoseComponent.Get() == SourceCharacter->GetMesh() ? Mesh : SkeletalSource;

            if (SkeletalCopy->GetSkeletalMeshAsset() != SkeletalSource->GetSkeletalMeshAsset())
                SkeletalCopy->SetSkeletalMesh(SkeletalSource->GetSkeletalMeshAsset());
            if (SkeletalCopy->LeaderPoseComponent.Get() != Leader)
                SkeletalCopy->SetLeaderPoseComponent(Leader);
        }
        if (UMeshComponent* MeshCopy = Cast<UMeshComponent>(Copy))
        {
            UMeshComponent* MeshSource = CastChecked<UMeshComponent>(Source);

            if (MeshCopy->GetNumMaterials() != MeshSource->GetNumMaterials())
                MeshCopy->EmptyOverrideMaterials();
            for (int32 Index = 0; Index < MeshSource->GetNumMaterials(); ++Index)
                if (MeshCopy->GetMaterial(Index) != MeshSource->GetMaterial(Index))
                    MeshCopy->SetMaterial(Index, MeshSource->GetMaterial(Index));
        }
        return Copy;
    };

    SourceCharacter->GetAttachedActors(AttachedActors, true, true);
    for (AActor* Actor : AttachedActors)
    {
        AInventoryItem* Item = Cast<AInventoryItem>(Actor);
        TInlineComponentArray<UMeshComponent*> Components;
        AActor* Ancestor = Item;

        if (!IsValid(Item) || Item->GetItemPresence() != EItemPresence::Attached || Item->IsHidden())
            continue;
        while (IsValid(Ancestor) && Ancestor != SourceCharacter)
        {
            AInventoryItem* ParentItem = Cast<AInventoryItem>(Ancestor);

            if (!ParentItem || ParentItem->GetItemPresence() != EItemPresence::Attached || ParentItem->IsHidden())
                break;
            Ancestor = Ancestor->GetAttachParentActor();
        }
        // A nested equipped attachment inside a stored/hidden container is not worn equipment.
        if (Ancestor != SourceCharacter)
            continue;
        Item->GetComponents(Components);
        for (UMeshComponent* Component : Components)
            if (Component->IsA<UStaticMeshComponent>() || Component->IsA<USkeletalMeshComponent>())
                Mirror(Component);
    }
    for (auto It = AttachmentCopies.CreateIterator(); It; ++It)
    {
        if (It.Key().IsValid() && ActiveSources.Contains(It.Key().Get()))
            continue;
        if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(It.Value()))
            Capture->RemoveShowOnlyComponent(Primitive);
        if (IsValid(It.Value()))
            It.Value()->DestroyComponent();
        It.RemoveCurrent();
    }
}

void ACharacterPreviewPawn::ClearEquipmentAttachments(USceneCaptureComponent2D* Capture)
{
    for (auto& Pair : AttachmentCopies)
    {
        if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Pair.Value))
            if (IsValid(Capture))
                Capture->RemoveShowOnlyComponent(Primitive);
        if (IsValid(Pair.Value))
            Pair.Value->DestroyComponent();
    }
    AttachmentCopies.Empty();
}

USceneComponent* ACharacterPreviewPawn::GetAttachmentCopy(USceneComponent* Source) const
{
    const TObjectPtr<USceneComponent>* Copy = AttachmentCopies.Find(Source);

    return Copy && IsValid(*Copy) ? Copy->Get() : nullptr;
}

// Sets default values
ACharacterPreviewPawn::ACharacterPreviewPawn(const FObjectInitializer& ObjectInitializer)
{
 	
	Mesh = ObjectInitializer.CreateDefaultSubobject<USkeletalMeshComponent>(this, TEXT("Mesh"));
	if (Mesh)
	{
		SetRootComponent(Mesh);
	}

	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = false;
	bOnlyRelevantToOwner = false;
}

// Called when the game starts or when spawned
void ACharacterPreviewPawn::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ACharacterPreviewPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

