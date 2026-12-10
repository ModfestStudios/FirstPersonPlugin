// Copyright (c) Modfest Studios
#pragma once
#include "CoreMinimal.h"
#include "Equipment/Equipment.h"
#include "Flashlight.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API AFlashlight : public AEquipment
{
    GENERATED_BODY()
public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rendering")
    class USkeletalMeshComponent* Mesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Flashlight")
    class USpotLightComponent* Beam;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Temporary Attachment")
    bool bUseTemporaryChestAttachment = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Temporary Attachment")
    FName ChestSocket = TEXT("spine_03");
    // Forward/right/up displacement in character space, in centimeters.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Temporary Attachment")
    FVector ChestOffset = FVector(35, 12, 0);
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Temporary Attachment")
    float FallbackChestHeight = 45;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Temporary Attachment")
    FRotator HeldRotationOffset = FRotator::ZeroRotator;

    //=====LIFECYCLE=====
    AFlashlight(const FObjectInitializer& ObjectInitializer);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    //=====FLASHLIGHT=====
    UFUNCTION(BlueprintPure, Category="Flashlight")
    bool IsFlashlightOn() const { return bFlashlightOn; }
    UFUNCTION(BlueprintPure, Category="Flashlight")
    class AFirstPersonCharacter* GetHoldingCharacter() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Flashlight")
    bool ToggleFlashlight(class AFirstPersonCharacter* User);
    UFUNCTION(BlueprintPure, Category="Flashlight")
    class UInventoryAttachmentComponent* GetBatterySlot() const;
protected:
    UPROPERTY(ReplicatedUsing=OnRep_FlashlightOn)
    bool bFlashlightOn = false;
    UFUNCTION()
    void OnRep_FlashlightOn();
    void UpdateFlashlightPresentation();
    void TurnOff();
    //=====INVENTORY LIFECYCLE=====
    virtual void NativeOnItemStored(AActor* StorageActor) override;
    virtual void NativeOnEquippingCompleted(AFirstPersonCharacter* User, UInventoryItemComponent* Component, UInventoryManagerComponent* Manager) override;
    virtual void NativeOnItemDropped(AActor* RejectingActor) override;
};
