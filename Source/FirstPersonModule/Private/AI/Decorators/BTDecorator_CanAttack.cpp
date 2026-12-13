#include "AI/Decorators/BTDecorator_CanAttack.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/Tasks/BTTask_Attack.h"
#include "Combat/AttackAsset.h"
#include "Subsystems/CombatSubsystem.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "AIController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "AI/FirstPersonAIController.h"
#include "Components/SensesComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"

// Lifecycle
UBTDecorator_CanAttack::UBTDecorator_CanAttack()
{
    NodeName = "Can Attack";
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_CanAttack, BlackboardKey), AActor::StaticClass());
    FlowAbortMode = EBTFlowAbortMode::LowerPriority;
    bAllowAbortNone = true;
    bAllowAbortLowerPri = true;
    bAllowAbortChildNodes = false;
}

void UBTDecorator_CanAttack::PostLoad()
{
    Super::PostLoad();

    // Preserve None while migrating modes that could cancel the committed attack.
    if (FlowAbortMode == EBTFlowAbortMode::Self || FlowAbortMode == EBTFlowAbortMode::Both)
        FlowAbortMode = EBTFlowAbortMode::LowerPriority;
}

void UBTDecorator_CanAttack::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (Asset.BlackboardAsset)
        BlackboardKey.ResolveSelectedKey(*Asset.BlackboardAsset);
}

// Conditions and descriptions
bool UBTDecorator_CanAttack::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    return EvaluateChecks(OwnerComp, nullptr);
}

FString UBTDecorator_CanAttack::GetStaticDescription() const
{
    const FString Scope = StaticEnum<EAttackRecencyScope>()->GetDisplayNameTextByValue(static_cast<int64>(RecencyScope)).ToString();
    const FString Requirement = StaticEnum<EAttackRecencyRequirement>()->GetDisplayNameTextByValue(static_cast<int64>(RecencyRequirement)).ToString();

    TArray<FString> Lines;

    Lines.Add(IsInversed() ? TEXT("NOT Can Attack") : TEXT("Can Attack"));
    Lines.Add(Cast<UBTTask_Attack>(GetMyNode()) ? TEXT("Asset: attached Attack task") : FString::Printf(TEXT("Asset: %s"), *GetNameSafe(AttackAsset)));

    if (bCheckAttackCooldown)
        Lines.Add(TEXT("Check cooldown"));

    if (bCheckAttackUsedRecently)
        Lines.Add(FString::Printf(TEXT("%s:\n%s\nWindow: %.2f s"), *Scope, *Requirement, RecencyThreshold));

    if (bCheckIsFacingTarget)
        Lines.Add(FString::Printf(TEXT("Facing <= %.1f degrees"), MaximumFacingAngle));

    if (bCheckIsWithinRange)
        Lines.Add(TEXT("Check attack range"));

    if (bCheckHasLineOfSight)
        Lines.Add(TEXT("Check line of sight"));

    if (bCheckIsFacingTarget || bCheckIsWithinRange || bCheckHasLineOfSight)
        Lines.Add(FString::Printf(TEXT("Target: %s"), Target == ECheckTargetType::AIController ? TEXT("Current Target") : *BlackboardKey.SelectedKeyName.ToString()));

    return BTDescription::Wrap(FString::Join(Lines, TEXT("\n")));
}

void UBTDecorator_CanAttack::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    const bool bRawResult = EvaluateChecks(OwnerComp, &Values);
    const bool bResult = IsInversed() ? !bRawResult : bRawResult;

    Values.Add(BTDescription::Wrap(bResult ? TEXT("Can Attack: Pass") : TEXT("Can Attack: Fail")));
}

const UAttackAsset* UBTDecorator_CanAttack::ResolveAttackAsset() const
{
    const UBTTask_Attack* Task = Cast<UBTTask_Attack>(GetMyNode());

    return Task ? Task->Attack : AttackAsset.Get();
}

bool UBTDecorator_CanAttack::EvaluateChecks(const UBehaviorTreeComponent& OwnerComp, TArray<FString>* Values) const
{
    const UAttackAsset* Attack = ResolveAttackAsset();
    const UBTTask_Attack* Task = Cast<UBTTask_Attack>(GetMyNode());
    const AAIController* Controller = OwnerComp.GetAIOwner();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const UWorld* World = OwnerComp.GetWorld();
    const UCombatSubsystem* Combat = World ? World->GetSubsystem<UCombatSubsystem>() : nullptr;
    bool bPass = true;

    if (!IsValid(Attack))
    {
        if (Values)
            Values->Add(BTDescription::Wrap(TEXT("No attack asset assigned.")));

        return false;
    }

    if (Values)
        Values->Add(BTDescription::Wrap(FString::Printf(TEXT("%s:\n%s"), Cast<UBTTask_Attack>(GetMyNode()) ? TEXT("Attached Attack task") : TEXT("Manual asset"), *Attack->GetName())));

    bPass = EvaluateSpatialChecks(OwnerComp, Attack, Values);

    // Starting the attached attack records history; its entry gates must not cancel that attack.
    if (Task && OwnerComp.GetTaskStatus(Task) == EBTTaskStatus::Active)
    {
        if (Values)
            Values->Add(BTDescription::Wrap(TEXT("Running: entry checks skipped")));

        return bPass;
    }

    if (!bCheckAttackCooldown && !bCheckAttackUsedRecently)
        return bPass;

    if (!IsValid(Pawn) || !Combat || World->GetNetMode() == NM_Client || !Pawn->HasAuthority())
    {
        if (Values)
            Values->Add(BTDescription::Wrap(TEXT("Attacker/history unavailable")));

        return false;
    }

    const double Now = World->GetTimeSeconds();
    double LastUse = -1.0;

    if (bCheckAttackCooldown)
    {
        const bool bUsed = Combat->GetLastAttackUseTime(Pawn, Attack, false, LastUse);
        const double Elapsed = Now - LastUse;
        const double Cooldown = FMath::Max(Attack->Cooldown, 0.0f);
        const bool bReady = FMath::IsFinite(Attack->Cooldown) && (!bUsed || (Elapsed >= 0.0 && Elapsed >= Cooldown));

        bPass &= bReady;

        if (Values)
            Values->Add(BTDescription::Wrap(FString::Printf(TEXT("Cooldown: %s\nRemaining: %.2f s"), bReady ? TEXT("Ready") : TEXT("Not ready"), bUsed ? FMath::Max(0.0, Cooldown - Elapsed) : 0.0)));
    }

    if (bCheckAttackUsedRecently)
    {
        const bool bUsed = Combat->GetLastAttackUseTime(Pawn, Attack, RecencyScope == EAttackRecencyScope::AnyAttack, LastUse);
        const double Elapsed = Now - LastUse;
        const bool bRecent = bUsed && Elapsed >= 0.0 && Elapsed < RecencyThreshold;
        const bool bMatches = FMath::IsFinite(RecencyThreshold) && RecencyThreshold >= 0.0f && (!bUsed || Elapsed >= 0.0) && (RecencyRequirement == EAttackRecencyRequirement::UsedRecently ? bRecent : !bRecent);

        bPass &= bMatches;

        if (Values)
            Values->Add(BTDescription::Wrap(FString::Printf(TEXT("Recency: %s\nLast use: %s"), bMatches ? TEXT("Pass") : TEXT("Fail"), bUsed ? *FString::Printf(TEXT("%.2f s ago"), Elapsed) : TEXT("Never"))));
    }

    return bPass;
}


bool UBTDecorator_CanAttack::EvaluateSpatialChecks(const UBehaviorTreeComponent& OwnerComp, const UAttackAsset* Attack, TArray<FString>* Values) const
{
    if (!bCheckIsFacingTarget && !bCheckIsWithinRange && !bCheckHasLineOfSight)
        return true;

    const AAIController* Controller = OwnerComp.GetAIOwner();
    const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const AFirstPersonAIController* FirstPersonController = Cast<AFirstPersonAIController>(Controller);
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    const USensesComponent* Senses = Pawn ? Pawn->FindComponentByClass<USensesComponent>() : nullptr;
    AActor* Actor = Target == ECheckTargetType::AIController ? (FirstPersonController ? FirstPersonController->GetTarget() : nullptr) : (Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(BlackboardKey.SelectedKeyName)) : nullptr);
    bool bPass = true;

    if (!IsValid(Pawn) || !IsValid(Actor) || Pawn == Actor || !Senses)
    {
        if (Values)
            Values->Add(BTDescription::Wrap(TEXT("Spatial checks unavailable")));

        return false;
    }

    if (bCheckIsFacingTarget)
    {
        const FTransform Eyes = Senses->GetEyeTransform();
        const FVector TowardTarget = (Actor->GetActorLocation() - Eyes.GetLocation()).GetSafeNormal2D();
        const FVector Forward = Eyes.GetRotation().GetForwardVector().GetSafeNormal2D();
        const double Angle = TowardTarget.IsNearlyZero() ? 0.0 : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, TowardTarget), -1.0, 1.0)));
        const bool bFacing = !Forward.IsNearlyZero() && FMath::IsFinite(MaximumFacingAngle) && MaximumFacingAngle >= 0.0f && MaximumFacingAngle <= 180.0f && Angle <= MaximumFacingAngle + UE_SMALL_NUMBER;

        bPass &= bFacing;

        if (Values)
            Values->Add(BTDescription::Wrap(FString::Printf(TEXT("Facing: %s\nAngle: %.2f / %.2f degrees"), bFacing ? TEXT("Pass") : TEXT("Fail"), Angle, MaximumFacingAngle)));
    }

    if (bCheckIsWithinRange)
    {
        const bool bInRange = Senses->IsWithinRange(Actor, Attack->Range.X, Attack->Range.Y);

        bPass &= bInRange;

        if (Values)
            Values->Add(BTDescription::Wrap(FString::Printf(TEXT("Range: %s\nDistance: %.2f cm\nLimits: %.2f - %.2f cm"), bInRange ? TEXT("Pass") : TEXT("Fail"), Pawn->GetDistanceTo(Actor), Attack->Range.X, Attack->Range.Y)));
    }

    if (bCheckHasLineOfSight)
    {
        const bool bVisible = Senses->HasLineOfSightOf(Actor);

        bPass &= bVisible;

        if (Values)
            Values->Add(BTDescription::Wrap(bVisible ? TEXT("Line of Sight: Pass") : TEXT("Line of Sight: Blocked")));
    }

    return bPass;
}
