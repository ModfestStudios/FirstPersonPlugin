// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharacterPreviewPawn.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API ACharacterPreviewPawn : public AActor
{
	GENERATED_BODY()
public:


	UPROPERTY(VisibleAnywhere, Category = "Mesh")
		USkeletalMeshComponent* Mesh;

private:
    // Visual components only: never duplicate gameplay item actors or inventory components.
    UPROPERTY(Transient)
    TMap<TWeakObjectPtr<USceneComponent>, TObjectPtr<USceneComponent>> AttachmentCopies;

	//================ PREVIEW ATTACHMENTS ================
public:
    void SyncEquipmentAttachments(class ACharacter* SourceCharacter, class USceneCaptureComponent2D* Capture);
    void ClearEquipmentAttachments(class USceneCaptureComponent2D* Capture);
    USceneComponent* GetAttachmentCopy(USceneComponent* Source) const;
	
public:	
	// Sets default values for this actor's properties
	ACharacterPreviewPawn(const FObjectInitializer& ObjectInitializer);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
