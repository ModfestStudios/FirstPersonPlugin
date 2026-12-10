#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "Combat/Combat.h"
#include "BTDecorator_IsWithinAttackRange.generated.h"

class UAttackAsset;

UENUM()
enum class EAttackRangeCheck : uint8
{
    WithinRange UMETA(DisplayName = "Within Range (Inclusive)"),
    TooClose,
    TooFar
};

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_IsWithinAttackRange : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Target selection
    UPROPERTY(EditAnywhere, Category = "Target")
    ECheckTargetType Target = ECheckTargetType::AIController;
    UPROPERTY(EditAnywhere, Category = "Target", meta = (EditCondition = "Target == ECheckTargetType::BlackboardKey", EditConditionHides))
    FBlackboardKeySelector BlackboardKey;

    // Attack range
    UPROPERTY(EditAnywhere, Category = "Attack Range", meta = (ToolTip = "Fallback for nodes other than an Attack task. An attached Attack task always supplies its own asset, even when unassigned."))
    TObjectPtr<UAttackAsset> AttackAsset = nullptr;
    UPROPERTY(EditAnywhere, Category = "Attack Range")
    EAttackRangeCheck RangeCheck = EAttackRangeCheck::WithinRange;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Lifecycle
    UBTDecorator_IsWithinAttackRange();
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;

    // Conditions and descriptions
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
private:
    const UAttackAsset* ResolveAttackAsset() const;
    bool GetRangeCheckData(const UBehaviorTreeComponent& OwnerComp, double& Distance, FVector2D& Range, FString& Description) const;
    bool MatchesRange(double Distance, const FVector2D& Range) const;
};
