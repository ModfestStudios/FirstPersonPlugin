#include "AI/Decorators/BTDecorator_HasThreat.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "Components/BehaviorComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

// Lifecycle
UBTDecorator_HasThreat::UBTDecorator_HasThreat()
{
    NodeName = "Has Threat";
}

// Condition evaluation and descriptions
bool UBTDecorator_HasThreat::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    int32 KnownCount = 0;
    TArray<float> Scores;
    float TotalScore = 0.0f;

    if (!ReadThreats(OwnerComp, KnownCount, Scores))
        return false;

    switch (Check)
    {
    case EThreatCheck::AnyThreat:
        return !Scores.IsEmpty();
    case EThreatCheck::ThreatCount:
        return MatchesCount(Scores.Num());
    case EThreatCheck::IndividualThreatScore:
        for (float Score : Scores)
        {
            if (ScoreCondition.Matches(Score))
                return true;
        }

        return false;
    case EThreatCheck::CombinedThreatScore:
        for (float Score : Scores)
        {
            TotalScore += Score;
        }

        return ScoreCondition.Matches(TotalScore);
    default:
        return false;
    }
}

FString UBTDecorator_HasThreat::GetStaticDescription() const
{
    const TCHAR* Prefix = IsInversed() ? TEXT("NOT ") : TEXT("");
    FString Description;

    switch (Check)
    {
    case EThreatCheck::AnyThreat:
        Description = TEXT("Any matching threat");
        break;
    case EThreatCheck::IndividualThreatScore:
        Description = TEXT("Any threat score\n") + ScoreCondition.Describe();
        break;
    case EThreatCheck::CombinedThreatScore:
        Description = TEXT("Combined score\n") + ScoreCondition.Describe();
        break;
    case EThreatCheck::ThreatCount:
    {
        const TCHAR* Operator = CountComparison == EAIComparison::Greater ? TEXT(">") : CountComparison == EAIComparison::GreaterOrEqual ? TEXT(">=") : CountComparison == EAIComparison::Less ? TEXT("<") : TEXT("<=");

        Description = CountComparison == EAIComparison::BetweenInclusive ? FString::Printf(TEXT("Count: %d - %d inclusive"), CountThreshold, UpperCountThreshold) : FString::Printf(TEXT("Count %s %d"), Operator, CountThreshold);
        break;
    }
    default:
        Description = TEXT("Invalid threat check");
        break;
    }

    return BTDescription::Wrap(FString::Printf(TEXT("%s%s\n%s"), Prefix, *Description, *ThreatFilter.Describe()));
}

void UBTDecorator_HasThreat::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    int32 KnownCount = 0;
    TArray<float> Scores;
    float TotalScore = 0.0f;

    if (!ReadThreats(OwnerComp, KnownCount, Scores))
    {
        Values.Add(BTDescription::Wrap(TEXT("Threat query unavailable")));
        return;
    }

    /*if we're trying to find at least one actor who scores according to our condition*/
    if (Check == EThreatCheck::IndividualThreatScore)
    {
        /*display how many threats are known*/
        Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Known: %d\nMatching: %d"), KnownCount, Scores.Num())));

        if (Scores.IsEmpty())
        {
            Values.Add(BTDescription::Wrap(TEXT("Closest Score: None")));
            return;
        }

        float ClosestScore = Scores[0];

        /*display info based on type of comparison we're doing*/
        switch (ScoreCondition.Comparison)
        {
            /*if the score is set to greater/equal then we want the highest score*/
        case EAIComparison::Greater:
        case EAIComparison::GreaterOrEqual:
            for (float Score : Scores)
            {
                ClosestScore = FMath::Max(ClosestScore, Score);
            }

            break;
            /*if we're doing less/equal - then we want the lowest score*/
        case EAIComparison::Less:
        case EAIComparison::LessOrEqual:
            for (float Score : Scores)
            {
                ClosestScore = FMath::Min(ClosestScore, Score);
            }

            break;
            /*if we're doing a between-inclusive then we really just want the closest score*/
        case EAIComparison::BetweenInclusive:
        {
            if (ScoreCondition.Threshold > ScoreCondition.UpperThreshold)
            {
                Values.Add(BTDescription::Wrap(TEXT("Invalid score range")));
                return;
            }

            float ClosestDistance = FMath::Abs(ClosestScore - FMath::Clamp(ClosestScore, ScoreCondition.Threshold, ScoreCondition.UpperThreshold));

            for (float Score : Scores)
            {
                const float Distance = FMath::Abs(Score - FMath::Clamp(Score, ScoreCondition.Threshold, ScoreCondition.UpperThreshold));

                // In-range scores have zero distance. Prefer the lower score on ties for stable output.
                if (Distance < ClosestDistance || (Distance == ClosestDistance && Score < ClosestScore))
                {
                    ClosestScore = Score;
                    ClosestDistance = Distance;
                }
            }

            break;
        }
        /*if we have no score - then we just ignore*/
        default:
            Values.Add(BTDescription::Wrap(TEXT("Invalid comparison")));
            return;
        }


        Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Closest Score: %.2f\n%s"), ClosestScore, ScoreCondition.Matches(ClosestScore) ? TEXT("Match") : TEXT("No match"))));
        return;
    }

    for (float Score : Scores)
    {
        TotalScore += Score;
    }

    Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Known: %d\nMatching: %d\nCombined score: %.2f"), KnownCount, Scores.Num(), TotalScore)));
}

bool UBTDecorator_HasThreat::ReadThreats(const UBehaviorTreeComponent& OwnerComp, int32& KnownCount, TArray<float>& Scores) const
{
    AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const UBehaviorComponent* Behavior = Controller ? Controller->GetPawnBehaviorComponent() : nullptr;

    KnownCount = 0;
    Scores.Reset();

    if (!Behavior)
        return false;

    KnownCount = Controller->GetThreats().Num();

    for (AActor* Actor : Controller->GetThreatsFiltered(ThreatFilter))
    {
        FActorEvaluation Evaluation;

        if (Behavior->GetEvaluation(Actor, Evaluation))
            Scores.Add(Evaluation.Threat.GetThreatScore());
    }

    return true;
}

bool UBTDecorator_HasThreat::MatchesCount(int32 Count) const
{
    switch (CountComparison)
    {
    case EAIComparison::Greater: return Count > CountThreshold;
    case EAIComparison::GreaterOrEqual: return Count >= CountThreshold;
    case EAIComparison::Less: return Count < CountThreshold;
    case EAIComparison::LessOrEqual: return Count <= CountThreshold;
    case EAIComparison::BetweenInclusive: return Count >= CountThreshold && Count <= UpperCountThreshold;
    default: return false;
    }
}
