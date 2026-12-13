#pragma once

#include "CoreMinimal.h"
#include "AI/Decorators/BTDecorator_ObservedCondition.h"
#include "Combat/Combat.h"
#include "BTDecorator_CanAttack.generated.h"

class UAttackAsset;

UENUM()
enum class EAttackRecencyScope : uint8 { ThisAttack, AnyAttack };

UENUM()
enum class EAttackRecencyRequirement : uint8 { NotUsedRecently, UsedRecently };

UCLASS()
class FIRSTPERSONMODULE_API UBTDecorator_CanAttack : public UBTDecorator_ObservedCondition
{
    GENERATED_BODY()
public:
    // Attack selection
    UPROPERTY(EditAnywhere, Category = "Attack", meta = (ToolTip = "Fallback for other nodes. An attached Attack task always supplies its own asset."))
    TObjectPtr<UAttackAsset> AttackAsset = nullptr;

    // Entry conditions
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (DisplayName = "Check Attack Cooldown"))
    bool bCheckAttackCooldown = true;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (DisplayName = "Check Attack Used Recently"))
    bool bCheckAttackUsedRecently = false;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (EditCondition = "bCheckAttackUsedRecently", EditConditionHides))
    EAttackRecencyScope RecencyScope = EAttackRecencyScope::ThisAttack;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (EditCondition = "bCheckAttackUsedRecently", EditConditionHides))
    EAttackRecencyRequirement RecencyRequirement = EAttackRecencyRequirement::NotUsedRecently;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (EditCondition = "bCheckAttackUsedRecently", EditConditionHides, ClampMin = "0", Units = "s", ToolTip = "Used Recently means elapsed seconds < this threshold. Not Used Recently includes equality and attacks never used."))
    float RecencyThreshold = 1.0f;

    // Spatial conditions
    UPROPERTY(EditAnywhere, Category = "Target")
    ECheckTargetType Target = ECheckTargetType::AIController;
    UPROPERTY(EditAnywhere, Category = "Target", meta = (EditCondition = "Target == ECheckTargetType::BlackboardKey", EditConditionHides))
    FBlackboardKeySelector BlackboardKey;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (DisplayName = "Check Is Facing Target"))
    bool bCheckIsFacingTarget = false;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (EditCondition = "bCheckIsFacingTarget", EditConditionHides, ClampMin = "0", ClampMax = "180", Units = "deg"))
    float MaximumFacingAngle = 45.0f;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (DisplayName = "Check Is Within Range"))
    bool bCheckIsWithinRange = false;
    UPROPERTY(EditAnywhere, Category = "Checks", meta = (DisplayName = "Check Has Line of Sight"))
    bool bCheckHasLineOfSight = false;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Lifecycle
    UBTDecorator_CanAttack();
    virtual void PostLoad() override;
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;

    // Conditions and descriptions
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;
    virtual void DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const override;
private:
    const UAttackAsset* ResolveAttackAsset() const;
    bool EvaluateChecks(const UBehaviorTreeComponent& OwnerComp, TArray<FString>* Values) const;
    bool EvaluateSpatialChecks(const UBehaviorTreeComponent& OwnerComp, const UAttackAsset* Attack, TArray<FString>* Values) const;
};
