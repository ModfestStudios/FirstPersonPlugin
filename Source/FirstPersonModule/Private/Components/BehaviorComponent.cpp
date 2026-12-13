#include "Components/BehaviorComponent.h"
#include "AI/TargetEvaluationProfile.h"
#include "AI/ThreatEvaluationProfile.h"
#include "AI/FirstPersonAIController.h"
#include "Components/SensesComponent.h"
#include "Components/VitalsComponent.h"
#include "Engine/World.h"

FNeedMotivationRule::FNeedMotivationRule()
{
    DeactivateWhen.Comparison = EAIComparison::Less;
    DeactivateWhen.Threshold = 40;
}

//==================== LIFECYCLE ====================
UBehaviorComponent::UBehaviorComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.1f;
}

void UBehaviorComponent::BeginPlay()
{
    Super::BeginPlay();
    InitBehaviorTree();
}

void UBehaviorComponent::InitBehaviorTree()
{
    APawn* Pawn = Cast<APawn>(GetOwner());
    AFirstPersonAIController* Controller = Pawn ? Cast<AFirstPersonAIController>(Pawn->GetController()) : nullptr;

    if (CanEvaluate() && BehaviorTree && Controller)
        Controller->RunBehaviorTree(BehaviorTree);
}

void UBehaviorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!CanEvaluate())
        return;

    PruneEvaluations();
    RefreshMotivations();
    RefreshPreferredTarget();
}

//==================== TARGETS ====================
void UBehaviorComponent::EvaluateTargets(UTargetEvaluationProfile* TargetProfile, float DeltaTime)
{
    USensesComponent* Senses = GetOwningPawnSensesComponent();

    if (!CanEvaluate())
        return;

    PruneEvaluations();

    for (auto& Pair : EvaluatedActors)
        Pair.Value.TargetPriority = FTargetPriorityEvaluation();

    if (TargetProfile && Senses)
    {
        for (AActor* Actor : Senses->GetDetectedActors())
        {
            FActorEvaluation& Evaluation = EvaluatedActors.FindOrAdd(Actor);
            const FSensesEvaluation Observation = Senses->GetActorEvaluation(Actor);
            FTargetPriorityEvaluation& Score = Evaluation.TargetPriority;
            const float DistanceWeight = TargetProfile->Distance.GetEnabledWeight();
            const float HealthWeight = TargetProfile->ObservedHealth.GetEnabledWeight();
            const float ConfidenceWeight = TargetProfile->Confidence.GetEnabledWeight();
            const float TotalWeight = DistanceWeight + HealthWeight + ConfidenceWeight;

            if (!UpdateObservation(Actor, Evaluation))
                continue;

            if (Observation.bHasObservedVitals && ((Observation.ObservedLifeState == ECharacterLifeState::Incapacitated && !TargetProfile->bScoreIncapacitated) || (Observation.ObservedLifeState == ECharacterLifeState::Dead && !TargetProfile->bScoreDead)))
                continue;

            // Unknown health contributes zero without redistributing its weight to other factors.
            Score.Distance = TargetProfile->Distance.Evaluate(Evaluation.DistanceCm) * DistanceWeight;
            Score.Health = Observation.bHasObservedVitals ? TargetProfile->ObservedHealth.Evaluate(Observation.ObservedHealthFraction) * HealthWeight : 0;
            Score.Confidence = TargetProfile->Confidence.Evaluate(FMath::Clamp(Observation.SightStrength, 0.0f, 1.0f)) * ConfidenceWeight;
            Score.TotalScore = TotalWeight > 0 ? 100.0f * (Score.Distance + Score.Health + Score.Confidence) / TotalWeight : 0;
            Score.TotalWeight = TotalWeight;
            Score.EvaluatedProfileName = TargetProfile->GetName();
            Score.EvaluatedAt = GetWorld()->GetTimeSeconds();
        }
    }

    RefreshMotivations();
    RefreshPreferredTarget();
}

TArray<FActorEvaluation> UBehaviorComponent::GetRankedTargets() const
{
    TArray<FActorEvaluation> Results;

    for (const auto& Pair : EvaluatedActors)
    {
        if (IsTargetEligible(Pair.Value))
            Results.Add(Pair.Value);
    }
    Results.Sort([](const FActorEvaluation& A, const FActorEvaluation& B)
    {
        if (A.TargetPriority.TotalScore != B.TargetPriority.TotalScore)
            return A.TargetPriority.TotalScore > B.TargetPriority.TotalScore;
        return A.Actor->GetPathName() < B.Actor->GetPathName();
    });
    return Results;
}

TArray<FActorEvaluation> UBehaviorComponent::GetTargetDebugEvaluations() const
{
    TArray<FActorEvaluation> Results;
    const auto CompareActors = [](const FActorEvaluation& A, const FActorEvaluation& B)
    {
        return A.Actor->GetPathName() < B.Actor->GetPathName();
    };

    for (const auto& Pair : EvaluatedActors)
    {
        if (Pair.Value.Actor.IsValid() && Pair.Value.TargetPriority.EvaluatedAt >= 0.0)
            Results.Add(Pair.Value);
    }

    Results.Sort(CompareActors);
    return Results;
}

AActor* UBehaviorComponent::GetPreferredTarget() const
{
    const FActorEvaluation* Evaluation = EvaluatedActors.Find(PreferredTarget);

    if (!RequiredTargetMotivation.IsNone() && !HasMotivation(RequiredTargetMotivation))
        return nullptr;
    return Evaluation && IsTargetEligible(*Evaluation) ? PreferredTarget.Get() : nullptr;
}

AActor* UBehaviorComponent::SelectTarget(ESetTargetType Selection, ESetTargetSubtype Subtype) const
{
    FTargetSelectionSettings Settings;

    Settings.Method = Selection;
    Settings.Subtype = Subtype;
    return SelectFromPool(Settings);
}

TArray<FTargetSelectionCandidate> UBehaviorComponent::GetSelectionPool(const FTargetSelectionSettings& Settings) const
{
    TArray<FActorEvaluation> Candidates;
    TArray<FTargetSelectionCandidate> Pool;
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const AFirstPersonAIController* Controller = Pawn ? Cast<AFirstPersonAIController>(Pawn->GetController()) : nullptr;
    const AActor* Excluded = Settings.bExcludeCurrentTarget && Controller ? Controller->GetTarget() : nullptr;
    const bool bThreat = Settings.Subtype == ESetTargetSubtype::Threat;
    const bool bRandom = Settings.Method == ESetTargetType::Random;
    const bool bDistance = Settings.Method == ESetTargetType::ShortestDistance || Settings.Method == ESetTargetType::GreatestDistance;
    const bool bAscending = Settings.Method == ESetTargetType::ShortestDistance || Settings.Method == ESetTargetType::LowestScored;
    const ETargetSelectionMode Mode = bRandom ? ETargetSelectionMode::Random : Settings.SelectionMode;
    double TotalWeight = 0;

    if (Settings.Method == ESetTargetType::BehaviorComponentDecides)
    {
        AActor* Preferred = GetPreferredTarget();

        if (Preferred)
        {
            FTargetSelectionCandidate& Candidate = Pool.AddDefaulted_GetRef();

            Candidate.Actor = Preferred;
            Candidate.ChancePercent = 100;
        }

        return Pool;
    }

    if (!Settings.UsesSubtype() || (Settings.Subtype != ESetTargetSubtype::Target && Settings.Subtype != ESetTargetSubtype::Threat))
        return Pool;

    if (!bRandom && (Settings.CandidatePoolSize < 0 || (Mode != ETargetSelectionMode::First && Mode != ETargetSelectionMode::Random && Mode != ETargetSelectionMode::WeightedRandom)))
        return Pool;

    if (Mode == ETargetSelectionMode::WeightedRandom && (!FMath::IsFinite(Settings.WeightBias) || Settings.WeightBias < 0 || Settings.WeightBias > 16))
        return Pool;

    for (const auto& Pair : EvaluatedActors)
    {
        const FActorEvaluation& Evaluation = Pair.Value;
        const bool bEligible = bThreat ? IsKnown(Evaluation) && IsFresh(Evaluation.Threat.EvaluatedAt) && FMath::IsFinite(Evaluation.Threat.GetThreatScore()) : IsTargetEligible(Evaluation) && FMath::IsFinite(Evaluation.TargetPriority.TotalScore);

        if (bEligible && Evaluation.Actor.Get() != Excluded && FMath::IsFinite(Evaluation.DistanceCm))
            Candidates.Add(Evaluation);
    }

    const auto CompareCandidates = [bThreat, bRandom, bDistance, bAscending](const FActorEvaluation& A, const FActorEvaluation& B)
    {
        const float ValueA = bDistance ? A.DistanceCm : bThreat ? A.Threat.GetThreatScore() : A.TargetPriority.TotalScore;
        const float ValueB = bDistance ? B.DistanceCm : bThreat ? B.Threat.GetThreatScore() : B.TargetPriority.TotalScore;

        if (!bRandom && ValueA != ValueB)
            return bAscending ? ValueA < ValueB : ValueA > ValueB;

        return A.Actor->GetPathName() < B.Actor->GetPathName();
    };

    Candidates.Sort(CompareCandidates);

    if (!bRandom && Settings.CandidatePoolSize > 0 && Candidates.Num() > Settings.CandidatePoolSize)
        Candidates.SetNum(Settings.CandidatePoolSize);

    for (int32 Index = 0; Index < Candidates.Num(); ++Index)
    {
        FTargetSelectionCandidate& Candidate = Pool.AddDefaulted_GetRef();
        double Weight = Mode == ETargetSelectionMode::First ? (Index == 0 ? 1.0 : 0.0) : 1.0;

        if (Mode == ETargetSelectionMode::WeightedRandom)
            Weight = FMath::Pow(double(Candidates.Num() - Index) / Candidates.Num(), double(Settings.WeightBias));

        Candidate.Actor = Candidates[Index].Actor.Get();
        Candidate.ChancePercent = Weight;
        TotalWeight += Weight;
    }

    for (FTargetSelectionCandidate& Candidate : Pool)
        Candidate.ChancePercent = 100.0 * Candidate.ChancePercent / TotalWeight;

    return Pool;
}

AActor* UBehaviorComponent::SelectFromPool(const FTargetSelectionSettings& Settings) const
{
    const TArray<FTargetSelectionCandidate> Pool = GetSelectionPool(Settings);
    const bool bRandom = Settings.Method == ESetTargetType::Random || (Settings.UsesSubtype() && Settings.SelectionMode != ETargetSelectionMode::First);

    if (Pool.IsEmpty())
        return nullptr;

    return DrawFromPool(Pool, bRandom && Pool.Num() > 1 ? FMath::FRand() : 0.0);
}

AActor* UBehaviorComponent::DrawFromPool(const TArray<FTargetSelectionCandidate>& Pool, double Fraction)
{
    double Cumulative = 0;
    AActor* LastCandidate = nullptr;
    const double Roll = FMath::Clamp(Fraction, 0.0, 1.0) * 100.0;

    if (!FMath::IsFinite(Fraction))
        return nullptr;

    for (const FTargetSelectionCandidate& Candidate : Pool)
    {
        if (!IsValid(Candidate.Actor) || !FMath::IsFinite(Candidate.ChancePercent) || Candidate.ChancePercent <= 0)
            continue;

        LastCandidate = Candidate.Actor;
        Cumulative += Candidate.ChancePercent;

        if (Roll < Cumulative)
            return Candidate.Actor;
    }

    return LastCandidate;
}

bool UBehaviorComponent::GetEvaluation(AActor* Actor, FActorEvaluation& Result) const
{
    const FActorEvaluation* Evaluation = EvaluatedActors.Find(Actor);

    Result = FActorEvaluation();
    if (!Evaluation || !IsKnown(*Evaluation))
        return false;
    Result = *Evaluation;
    return true;
}

void UBehaviorComponent::SetRelationship(AActor* Actor, EActorRelationship Relationship)
{
    if (!CanEvaluate() || !IsValid(Actor) || Actor == GetOwner())
        return;
    Relationships.Add(Actor, Relationship);
    if (FActorEvaluation* Evaluation = EvaluatedActors.Find(Actor))
        Evaluation->Relationship = Relationship;
    RefreshPreferredTarget();
}

void UBehaviorComponent::RefreshPreferredTarget()
{
    const TArray<FActorEvaluation> Candidates = GetRankedTargets();
    const FActorEvaluation* Current = EvaluatedActors.Find(PreferredTarget);
    const bool bMotivated = RequiredTargetMotivation.IsNone() || HasMotivation(RequiredTargetMotivation);
    AActor* Next = Candidates.IsEmpty() || !bMotivated ? nullptr : Candidates[0].Actor.Get();

    if (Next && Current && IsTargetEligible(*Current) && PreferredTarget != Next)
    {
        if (GetWorld()->GetTimeSeconds() - PreferredSince < FMath::Max(0.0f, MinimumTargetCommitment) || Candidates[0].TargetPriority.TotalScore <= Current->TargetPriority.TotalScore + FMath::Max(0.0f, TargetSwitchMargin))
            Next = PreferredTarget.Get();
    }
    if (PreferredTarget != Next)
    {
        PreferredTarget = Next;
        PreferredSince = GetWorld()->GetTimeSeconds();
        OnDecisionChanged.Broadcast();
    }
}

bool UBehaviorComponent::IsTargetEligible(const FActorEvaluation& Evaluation) const
{
    const USensesComponent* Senses = GetOwningPawnSensesComponent();
    const FSensesEvaluation Observation = Senses ? Senses->GetActorEvaluation(Evaluation.Actor.Get()) : FSensesEvaluation();

    if (!IsKnown(Evaluation) || !IsFresh(Evaluation.TargetPriority.EvaluatedAt) || !EligibleRelationships.Contains(Evaluation.Relationship) || Evaluation.TargetPriority.TotalScore < MinimumTargetScore)
        return false;
    return !bRequireObservedAlive || (Observation.bHasObservedVitals && Observation.bObservedAlive);
}

//==================== THREATS ====================
void UBehaviorComponent::EvaluateThreats(UThreatEvaluationProfile* ThreatProfile, float DeltaTime)
{
    USensesComponent* Senses = GetOwningPawnSensesComponent();

    if (!CanEvaluate())
        return;

    const double CurrentTime = GetWorld()->GetTimeSeconds();

    PruneEvaluations();

    for (auto& Pair : EvaluatedActors)
        Pair.Value.Threat = FThreatEvaluation();

    if (!ThreatProfile || !Senses)
        return;

    for (AActor* Actor : Senses->GetDetectedActors())
    {
        FActorEvaluation& Evaluation = EvaluatedActors.FindOrAdd(Actor);
        FThreatScoreDebugContribution DistanceDebug;
        FThreatScoreDebugContribution DamageDebug;
        const bool bHasDamageHistory = Evaluation.LastDamageTimestamp >= 0.0;
        const FSensesEvaluation Observation = Senses->GetActorEvaluation(Actor);

        if (!UpdateObservation(Actor, Evaluation))
            continue;

        if (Observation.bHasObservedVitals && ((Observation.ObservedLifeState == ECharacterLifeState::Incapacitated && !ThreatProfile->bScoreIncapacitated) || (Observation.ObservedLifeState == ECharacterLifeState::Dead && !ThreatProfile->bScoreDead)))
            continue;

        Evaluation.Threat.Distance = ThreatProfile->bEvaluateDistance ? GetCurveScore(ThreatProfile->DistanceScore, Evaluation.DistanceCm) : 0.0f;

        if (ThreatProfile->bEvaluateTimeSinceLastDamage && Evaluation.LastDamageTimestamp >= 0.0)
        {
            const float SecondsSinceLastDamage = FMath::Max(0.0f, float(CurrentTime - Evaluation.LastDamageTimestamp));

            Evaluation.Threat.TimeSinceLastDamage = GetCurveScore(ThreatProfile->TimeSinceLastDamageScore, SecondsSinceLastDamage);
        }

        // Capture the inputs and settings used for these scores, not later live values.
        DistanceDebug.Name = TEXT("Distance");
        DistanceDebug.InputLabel = TEXT("Observed distance (cm)");
        DistanceDebug.InputValue = Evaluation.DistanceCm;
        DistanceDebug.Score = Evaluation.Threat.Distance;
        DistanceDebug.Status = !ThreatProfile->bEvaluateDistance ? TEXT("Disabled") : ThreatProfile->DistanceScore.GetRichCurveConst()->IsEmpty() ? TEXT("Empty curve") : TEXT("Enabled");
        DamageDebug.Name = TEXT("Recent Damage");
        DamageDebug.InputLabel = TEXT("Seconds since last hit");
        DamageDebug.bHasInput = bHasDamageHistory;
        DamageDebug.InputValue = bHasDamageHistory ? FMath::Max(0.0f, float(CurrentTime - Evaluation.LastDamageTimestamp)) : -1.0f;
        DamageDebug.Score = Evaluation.Threat.TimeSinceLastDamage;
        DamageDebug.Status = !ThreatProfile->bEvaluateTimeSinceLastDamage ? TEXT("Disabled") : !bHasDamageHistory ? TEXT("No damage history") : ThreatProfile->TimeSinceLastDamageScore.GetRichCurveConst()->IsEmpty() ? TEXT("Empty curve") : TEXT("Enabled");
        Evaluation.Threat.EvaluatedProfile = ThreatProfile;
        Evaluation.Threat.DebugContributions = {DistanceDebug, DamageDebug};
        Evaluation.Threat.EvaluatedAt = CurrentTime;
    }
}

float UBehaviorComponent::GetCurveScore(const FRuntimeFloatCurve& CurveProfile, float InputValue)
{
    const FRichCurve* Curve = CurveProfile.GetRichCurveConst();
    float Min = 0;
    float Max = 0;
    float Score = 0;

    if (!Curve || Curve->IsEmpty() || !FMath::IsFinite(InputValue))
        return 0;

    Curve->GetTimeRange(Min, Max);
    Score = Curve->Eval(FMath::Clamp(InputValue, Min, Max));
    return FMath::IsFinite(Score) ? Score : 0;
}

AActor* UBehaviorComponent::GetHighestThreat()
{
    return SelectTarget(ESetTargetType::HighestScored, ESetTargetSubtype::Threat);
}

AActor* UBehaviorComponent::GetLowestThreat()
{
    return SelectTarget(ESetTargetType::LowestScored, ESetTargetSubtype::Threat);
}

AActor* UBehaviorComponent::GetClosestThreat()
{
    return SelectTarget(ESetTargetType::ShortestDistance, ESetTargetSubtype::Threat);
}

TArray<AActor*> UBehaviorComponent::GetThreats() const
{
    return GetThreatsFiltered(FThreatFilter());
}

TArray<AActor*> UBehaviorComponent::GetThreatsFiltered(const FThreatFilter& Filter) const
{
    TArray<AActor*> Threats;

    for (const auto& Pair : EvaluatedActors)
    {
        const FActorEvaluation& Evaluation = Pair.Value;
        const float Score = Evaluation.Threat.GetThreatScore();

        if (IsKnown(Evaluation) && IsFresh(Evaluation.Threat.EvaluatedAt) && FMath::IsFinite(Score) && FMath::IsFinite(Evaluation.DistanceCm) && Filter.Matches(Evaluation.DistanceCm, Score))
            Threats.Add(Evaluation.Actor.Get());
    }

    return Threats;
}

TArray<FActorEvaluation> UBehaviorComponent::GetThreatDebugEvaluations() const
{
    TArray<FActorEvaluation> Results;
    const auto CompareActors = [](const FActorEvaluation& A, const FActorEvaluation& B)
    {
        return A.Actor->GetPathName() < B.Actor->GetPathName();
    };

    for (const auto& Pair : EvaluatedActors)
    {
        if (Pair.Value.Actor.IsValid())
            Results.Add(Pair.Value);
    }

    Results.Sort(CompareActors);
    return Results;
}

/* RecordDamage() - Used to record a damage event so that the Threat System can keep track of how much/when last damage was done to our owning actor for evaluations
* Currently only called from the First Person Character's OnReceivedDamage() event so must be a positive number of damage
*
*
*/
void UBehaviorComponent::RecordDamage(AController* InstigatedBy, AActor* DamageCauser, float DamageAmount)
{
    AActor* SourceActor = IsValid(InstigatedBy) ? InstigatedBy->GetPawn() : nullptr;

    if (!CanEvaluate() || !FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f)
        return;

    if (!IsValid(SourceActor))
        SourceActor = DamageCauser;

    if (!IsValid(SourceActor) || SourceActor == GetOwner())
        return;

    FActorEvaluation& Evaluation = EvaluatedActors.FindOrAdd(SourceActor);

    Evaluation.Actor = SourceActor;
    Evaluation.LastDamageTimestamp = GetWorld()->GetTimeSeconds();
    Evaluation.HighestDamageAmount = FMath::Max(Evaluation.HighestDamageAmount, DamageAmount);
    // Saturate rather than overflowing the accumulated history after extreme damage inputs.
    Evaluation.TotalAccumulatedDamage += FMath::Min(DamageAmount, TNumericLimits<float>::Max() - Evaluation.TotalAccumulatedDamage);
}


bool UBehaviorComponent::GetDamageHistory(AActor* Actor, FActorEvaluation& Result) const
{
    const FActorEvaluation* Evaluation = EvaluatedActors.Find(Actor);

    Result = FActorEvaluation();

    if (!IsValid(Actor) || !Evaluation || Evaluation->LastDamageTimestamp < 0.0)
        return false;

    Result = *Evaluation;
    return true;
}

//==================== NEEDS ====================
void UBehaviorComponent::RefreshMotivations()
{
    const UVitalsComponent* Vitals = GetOwner() ? GetOwner()->FindComponentByClass<UVitalsComponent>() : nullptr;
    TSet<FName> Next;

    if (!CanEvaluate())
        return;
    for (const FNeedMotivationRule& Rule : NeedMotivations)
    {
        float Value = 0;
        bool bActive = ActiveMotivations.Contains(Rule.Motivation);

        if (Rule.Motivation.IsNone() || Next.Contains(Rule.Motivation) || !Vitals || !Vitals->TryGetVitalValue(Rule.Vital, false, Value))
            continue;
        // Exit wins on overlapping thresholds, so malformed rules cannot oscillate.
        if (Rule.DeactivateWhen.Matches(Value))
            bActive = false;
        else if (Rule.ActivateWhen.Matches(Value))
            bActive = true;
        if (bActive)
            Next.Add(Rule.Motivation);
    }
    if (Next.Num() != ActiveMotivations.Num() || Next.Difference(ActiveMotivations).Num() > 0)
    {
        ActiveMotivations = MoveTemp(Next);
        OnDecisionChanged.Broadcast();
    }
}

bool UBehaviorComponent::HasMotivation(FName Motivation) const
{
    return !Motivation.IsNone() && ActiveMotivations.Contains(Motivation);
}

//==================== UTILITIES ====================
USensesComponent* UBehaviorComponent::GetOwningPawnSensesComponent() const
{
    return GetOwner() ? GetOwner()->FindComponentByClass<USensesComponent>() : nullptr;
}

bool UBehaviorComponent::CanEvaluate() const
{
    return GetOwner() && GetOwner()->HasAuthority() && GetWorld();
}

bool UBehaviorComponent::IsFresh(double Timestamp) const
{
    return GetWorld() && Timestamp >= 0 && GetWorld()->GetTimeSeconds() >= Timestamp && GetWorld()->GetTimeSeconds() - Timestamp <= FMath::Max(0.01f, EvaluationLifetime);
}

bool UBehaviorComponent::IsKnown(const FActorEvaluation& Evaluation) const
{
    const USensesComponent* Senses = GetOwningPawnSensesComponent();
    const FSensesEvaluation Observation = Senses ? Senses->GetActorEvaluation(Evaluation.Actor.Get()) : FSensesEvaluation();

    return Evaluation.Actor.IsValid() && Evaluation.Actor != GetOwner() && Senses && Observation.bCurrentlySeen && Observation.AwarenessState == EActorAwarenessState::Detected && IsFresh(Evaluation.ObservedAt) && IsFresh(Observation.LastSeenTime);
}

void UBehaviorComponent::PruneEvaluations()
{
    for (auto It = EvaluatedActors.CreateIterator(); It; ++It)
    {
        FActorEvaluation& Evaluation = It.Value();

        if (!IsKnown(Evaluation) || (!IsFresh(Evaluation.TargetPriority.EvaluatedAt) && !IsFresh(Evaluation.Threat.EvaluatedAt)))
        {
            if (!Evaluation.Actor.IsValid() || Evaluation.LastDamageTimestamp < 0.0)
                It.RemoveCurrent();
            else
            {
                // Preserve damage history without leaving stale scores available for selection.
                Evaluation.TargetPriority = FTargetPriorityEvaluation();
                Evaluation.Threat = FThreatEvaluation();
            }
        }
    }

    for (auto It = Relationships.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid())
            It.RemoveCurrent();
    }
}

bool UBehaviorComponent::UpdateObservation(AActor* Actor, FActorEvaluation& Evaluation)
{
    const USensesComponent* Senses = GetOwningPawnSensesComponent();
    const FSensesEvaluation Observation = Senses ? Senses->GetActorEvaluation(Actor) : FSensesEvaluation();

    if (!IsValid(Actor) || Actor == GetOwner() || !Senses || !Observation.bCurrentlySeen || !IsFresh(Observation.LastSeenTime))
        return false;
    Evaluation.Actor = Actor;
    Evaluation.KnownLocation = Observation.LastSeenLocation;
    Evaluation.DistanceCm = FVector::Distance(GetOwner()->GetActorLocation(), Evaluation.KnownLocation);
    Evaluation.ObservedAt = Observation.LastSeenTime;
    Evaluation.Relationship = Relationships.FindRef(Actor);
    return true;
}
