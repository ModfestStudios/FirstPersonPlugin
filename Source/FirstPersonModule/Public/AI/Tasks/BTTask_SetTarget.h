// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/Combat.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_SetTarget.generated.h"

/**
 * 
 */
UCLASS()
class FIRSTPERSONMODULE_API UBTTask_SetTarget : public UBTTask_BlackboardBase
{
    GENERATED_BODY()
public:

    /*selection*/
    UPROPERTY(EditAnywhere, Category = "Targeting", meta = (ShowOnlyInnerProperties))
        FTargetSelectionSettings Selection;

    /*blackboard*/
    UPROPERTY(EditAnywhere, Category = "Blackboard", meta = (DisplayName = "Copy Target to Blackboard Key", ToolTip = "Copy the selected target reference to the Blackboard key. Disabled for BlackboardKey, which reads FROM the key into the target instead."))
        bool bCopyTargetToBlackboardKey = false;

    //=============================================================================================================================
    //==========================================================FUNCTIONS==========================================================
    //=============================================================================================================================

    //==================== LIFECYCLE ====================
    UBTTask_SetTarget();
    virtual void PostLoad() override;
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;

    //==================== EDITOR ====================
#if WITH_EDITOR
    virtual bool CanEditChange(const FProperty* InProperty) const override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

    //==================== SELECTION ====================
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;

};
