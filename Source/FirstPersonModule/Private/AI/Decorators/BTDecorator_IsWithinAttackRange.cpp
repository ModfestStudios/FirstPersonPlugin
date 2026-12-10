#include "AI/Decorators/BTDecorator_IsWithinAttackRange.h"
#include "AI/FirstPersonAIController.h"
#include "AI/Tasks/BTTask_Attack.h"
#include "Combat/AttackAsset.h"
#include "Components/BehaviorComponent.h"
#include "Components/SensesComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"

// Lifecycle
UBTDecorator_IsWithinAttackRange::UBTDecorator_IsWithinAttackRange()
{
    NodeName = "Is Within Attack Range";
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_IsWithinAttackRange, BlackboardKey), AActor::StaticClass());
}

void UBTDecorator_IsWithinAttackRange::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (Asset.BlackboardAsset)
        BlackboardKey.ResolveSelectedKey(*Asset.BlackboardAsset);
}

// Conditions and descriptions
bool UBTDecorator_IsWithinAttackRange::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    double Distance = 0.0;
    FVector2D Range;
    FString Description;

    return GetRangeCheckData(OwnerComp, Distance, Range, Description) && MatchesRange(Distance, Range);
}

FString UBTDecorator_IsWithinAttackRange::GetStaticDescription() const
{
    const UAttackAsset* Attack = ResolveAttackAsset();
    const FString Mode = StaticEnum<EAttackRangeCheck>()->GetDisplayNameTextByValue(static_cast<int64>(RangeCheck)).ToString();
    const FString TargetName = Target == ECheckTargetType::AIController ? TEXT("AI Controller target") : FString::Printf(TEXT("Blackboard: %s"), *BlackboardKey.SelectedKeyName.ToString());

    return FString::Printf(TEXT("%s%s | %s\nAttack task asset when attached; otherwise: %s\nResolved range: %s"), IsInversed() ? TEXT("NOT ") : TEXT(""), *Mode, *TargetName, *GetNameSafe(AttackAsset), Attack ? *FString::Printf(TEXT("%.2f - %.2f cm"), Attack->Range.X, Attack->Range.Y) : TEXT("No attack asset"));
}

void UBTDecorator_IsWithinAttackRange::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    double Distance = 0.0;
    FVector2D Range;
    FString Description;
    const bool bValid = GetRangeCheckData(OwnerComp, Distance, Range, Description);
    const bool bRawResult = bValid && MatchesRange(Distance, Range);
    const bool bResult = IsInversed() ? !bRawResult : bRawResult;

    Values.Add(Description);

    if (bValid)
        Values.Add(FString::Printf(TEXT("Observed distance: %.2f cm | Range: %.2f - %.2f cm"), Distance, Range.X, Range.Y));

    Values.Add(bResult ? TEXT("Result: Pass") : TEXT("Result: Fail"));
}

const UAttackAsset* UBTDecorator_IsWithinAttackRange::ResolveAttackAsset() const
{
    const UBTTask_Attack* Task = Cast<UBTTask_Attack>(GetMyNode());

    return Task ? Task->Attack : AttackAsset.Get();
}

bool UBTDecorator_IsWithinAttackRange::GetRangeCheckData(const UBehaviorTreeComponent& OwnerComp, double& Distance, FVector2D& Range, FString& Description) const
{
    const UAttackAsset* Attack = ResolveAttackAsset();
    const AAIController* Controller = OwnerComp.GetAIOwner();
    const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const AFirstPersonAIController* FirstPersonController = Cast<AFirstPersonAIController>(Controller);
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    AActor* Actor = Target == ECheckTargetType::AIController ? (FirstPersonController ? FirstPersonController->GetTarget() : nullptr) : (Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(BlackboardKey.SelectedKeyName)) : nullptr);
    const USensesComponent* Senses = Pawn ? Pawn->FindComponentByClass<USensesComponent>() : nullptr;
    const UBehaviorComponent* Behavior = Pawn ? Pawn->FindComponentByClass<UBehaviorComponent>() : nullptr;

    if (!IsValid(Attack))
    {
        Description = TEXT("No attack asset assigned to the attached Attack task or manual fallback.");
        return false;
    }

    Range = Attack->Range;

    if (!FMath::IsFinite(Range.X) || !FMath::IsFinite(Range.Y) || Range.X < 0.0 || Range.Y < Range.X)
    {
        Description = TEXT("Invalid attack range: require finite 0 <= Min <= Max.");
        return false;
    }

    if (!IsValid(Pawn) || !IsValid(Actor) || Actor == Pawn || !Senses || !Behavior || !OwnerComp.GetWorld())
    {
        Description = TEXT("Missing pawn, target, or observation components.");
        return false;
    }

    const FSensesEvaluation Observation = Senses->GetActorEvaluation(Actor);
    const double Age = OwnerComp.GetWorld()->GetTimeSeconds() - Observation.LastSeenTime;

    if (Observation.LastSeenTime < 0.0f || !FMath::IsFinite(Age) || Age < 0.0 || Age > FMath::Max(0.01f, Behavior->EvaluationLifetime) || Observation.LastSeenLocation.ContainsNaN())
    {
        Description = TEXT("No fresh observed target location.");
        return false;
    }

    Distance = FVector::Distance(Pawn->GetActorLocation(), Observation.LastSeenLocation);
    Description = FString::Printf(TEXT("%s | %s | Target: %s"), Cast<UBTTask_Attack>(GetMyNode()) ? TEXT("Attached Attack task") : TEXT("Manual asset"), *GetNameSafe(Attack), *GetNameSafe(Actor));
    return FMath::IsFinite(Distance);
}

bool UBTDecorator_IsWithinAttackRange::MatchesRange(double Distance, const FVector2D& Range) const
{
    switch (RangeCheck)
    {
    case EAttackRangeCheck::WithinRange: return Distance >= Range.X && Distance <= Range.Y;
    case EAttackRangeCheck::TooClose: return Distance < Range.X;
    case EAttackRangeCheck::TooFar: return Distance > Range.Y;
    default: return false;
    }
}
