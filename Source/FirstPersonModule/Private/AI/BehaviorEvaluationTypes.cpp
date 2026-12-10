#include "AI/BehaviorEvaluationTypes.h"

bool FAIValueCondition::Matches(float Value) const
{
    if (!FMath::IsFinite(Value) || !FMath::IsFinite(Threshold))
        return false;
    switch (Comparison)
    {
    case EAIComparison::Greater: return Value > Threshold;
    case EAIComparison::GreaterOrEqual: return Value >= Threshold;
    case EAIComparison::Less: return Value < Threshold;
    case EAIComparison::LessOrEqual: return Value <= Threshold;
    case EAIComparison::BetweenInclusive: return FMath::IsFinite(UpperThreshold) && Value >= Threshold && Value <= UpperThreshold;
    default: return false;
    }
}

FString FAIValueCondition::Describe() const
{
    const TCHAR* Operator = Comparison == EAIComparison::Greater ? TEXT(">") : Comparison == EAIComparison::GreaterOrEqual ? TEXT(">=") : Comparison == EAIComparison::Less ? TEXT("<") : TEXT("<=");

    if (Comparison == EAIComparison::BetweenInclusive)
        return FString::Printf(TEXT("between %.2f and %.2f (inclusive)"), Threshold, UpperThreshold);
    return FString::Printf(TEXT("%s %.2f"), Operator, Threshold);
}

// Filter evaluation and description
bool FThreatFilter::Matches(float DistanceCm, float Score) const
{
    if (bUseMinimumDistance && !(DistanceCm >= MinimumDistance))
        return false;

    if (bUseMaximumDistance && !(DistanceCm <= MaximumDistance))
        return false;

    if (bUseMinimumScore && !(Score >= MinimumScore))
        return false;

    if (bUseMaximumScore && !(Score <= MaximumScore))
        return false;

    return true;
}

FString FThreatFilter::Describe() const
{
    TArray<FString> Bounds;

    if (bUseMinimumDistance)
        Bounds.Add(FString::Printf(TEXT("Distance >= %.2f cm"), MinimumDistance));

    if (bUseMaximumDistance)
        Bounds.Add(FString::Printf(TEXT("Distance <= %.2f cm"), MaximumDistance));

    if (bUseMinimumScore)
        Bounds.Add(FString::Printf(TEXT("Score >= %.2f"), MinimumScore));

    if (bUseMaximumScore)
        Bounds.Add(FString::Printf(TEXT("Score <= %.2f"), MaximumScore));

    if ((bUseMinimumDistance && bUseMaximumDistance && MinimumDistance > MaximumDistance) || (bUseMinimumScore && bUseMaximumScore && MinimumScore > MaximumScore))
        Bounds.Add(TEXT("Invalid range: no matches"));

    return Bounds.IsEmpty() ? TEXT("All known threats (no filters)") : FString::Join(Bounds, TEXT("; "));
}

float FWeightedEvaluationMetric::Evaluate(float Input) const
{
    const FRichCurve* Curve = Response.GetRichCurveConst();
    float Min = 0.0f;
    float Max = 0.0f;
    float Value = 0.0f;

    if (GetEnabledWeight() <= 0 || !FMath::IsFinite(Input) || !Curve || Curve->IsEmpty())
        return 0;
    Curve->GetTimeRange(Min, Max);
    Value = Curve->Eval(FMath::Clamp(Input, Min, Max));
    return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0f, 1.0f) : 0.0f;
}

float FWeightedEvaluationMetric::GetEnabledWeight() const
{
    return bEnabled && FMath::IsFinite(Weight) ? FMath::Max(0.0f, Weight) : 0.0f;
}
