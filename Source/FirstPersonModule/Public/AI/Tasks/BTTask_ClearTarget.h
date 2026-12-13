// Copyrighted : Modfest Studios 2025-2026

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_ClearTarget.generated.h"

UCLASS()
class FIRSTPERSONMODULE_API UBTTask_ClearTarget : public UBTTaskNode
{
    GENERATED_BODY()

public:
    // Blackboard
    UPROPERTY(EditAnywhere, Category = "Blackboard", meta = (DisplayName = "Clear Blackboard Key"))
    bool bClearBlackboardKey = false;

    UPROPERTY(EditAnywhere, Category = "Blackboard", meta = (EditCondition = "bClearBlackboardKey"))
    FBlackboardKeySelector BlackboardKey;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

public:
    // Lifecycle
    UBTTask_ClearTarget();
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;

    // Target clearing
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;
};
