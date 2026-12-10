#include "Widgets/Views/TargetEvaluationsView.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

// Row display
void STargetEvaluationRow::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Area, SExpandableArea).InitiallyCollapsed(true).AllowAnimatedTransition(false).Padding(10)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &STargetEvaluationRow::GetTitle).AutoWrapText(true)
        ]
        .BodyContent()
        [
            SNew(STextBlock).Text(this, &STargetEvaluationRow::GetDetails).AutoWrapText(true)
        ]
    ];
}

void STargetEvaluationRow::Update(const FActorEvaluation& Evaluation, bool bIsEligible, bool bIsCurrentTarget, bool bIsPreferredTarget, double WorldTime)
{
    Snapshot = Evaluation.TargetPriority;
    bHasCurrentEvaluation = true;
    Actor = Evaluation.Actor;
    bEligible = bIsEligible;
    bCurrentTarget = bIsCurrentTarget;
    bPreferredTarget = bIsPreferredTarget;
    CurrentTime = WorldTime;
}

void STargetEvaluationRow::MarkUnavailable(bool bIsCurrentTarget, bool bIsPreferredTarget, double WorldTime)
{
    bHasCurrentEvaluation = false;
    bEligible = false;
    bCurrentTarget = bIsCurrentTarget;
    bPreferredTarget = bIsPreferredTarget;
    CurrentTime = WorldTime;
}

FText STargetEvaluationRow::GetTitle() const
{
    const FString Name = Actor.IsValid() ? Actor->GetActorLabel() : TEXT("Actor unavailable");

    return FText::FromString(FString::Printf(TEXT("%s%s%s | Total: %.2f%s"), *Name, bCurrentTarget ? TEXT(" [Current Target]") : TEXT(""), bPreferredTarget ? TEXT(" [Preferred Target]") : TEXT(""), Snapshot.TotalScore, !bHasCurrentEvaluation ? TEXT(" | Previous evaluation - awaiting update") : bEligible ? TEXT("") : TEXT(" | Not currently eligible")));
}

FText STargetEvaluationRow::GetDetails() const
{
    // Display contributions on the same scale as the stored total.
    const float ScoreScale = Snapshot.TotalWeight > 0.0f ? 100.0f / Snapshot.TotalWeight : 0.0f;

    return FText::FromString(FString::Printf(TEXT("Profile: %s\nEvaluation age: %.2f s | %s\n\nDistance Score: %.2f\nObserved Health Score: %.2f\nConfidence Score: %.2f\n\nTotal Target Score: %.2f"), *Snapshot.EvaluatedProfileName, FMath::Max(0.0, CurrentTime - Snapshot.EvaluatedAt), bEligible ? TEXT("Eligible target") : TEXT("Inactive snapshot - not selectable"), Snapshot.Distance * ScoreScale, Snapshot.Health * ScoreScale, Snapshot.Confidence * ScoreScale, Snapshot.TotalScore));
}

// Group display
void STargetEvaluationsView::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Group, SExpandableArea).InitiallyCollapsed(false).AllowAnimatedTransition(false).Padding(6)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &STargetEvaluationsView::GetTitle).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
        ]
        .BodyContent()
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(6)
            [
                SNew(STextBlock).Text(this, &STargetEvaluationsView::GetEmptyMessage).Visibility(this, &STargetEvaluationsView::GetEmptyVisibility).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SAssignNew(RowContainer, SVerticalBox)
            ]
        ]
    ];
}

void STargetEvaluationsView::Refresh(UBehaviorComponent* Behavior, AActor* CurrentTarget)
{
    TArray<TWeakObjectPtr<AActor>> NewOrder;
    const bool bSourceChanged = IsValid(Behavior) && CachedSource.Get() != Behavior;

    Source = Behavior;
    EligibleCount = 0;

    if (bSourceChanged || !CachedSource.IsValid())
    {
        CachedSource = Behavior;
        Rows.Reset();
    }

    for (auto It = Rows.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid())
            It.RemoveCurrent();
    }

    if (bSourceChanged || !IsValid(Behavior))
    {
        ActorOrder.Reset();
        RowContainer->ClearChildren();
    }

    if (!IsValid(Behavior))
        return;

    const double WorldTime = Behavior->GetWorld()->GetTimeSeconds();
    const TArray<FActorEvaluation> EligibleTargets = Behavior->GetRankedTargets();
    const AActor* PreferredTarget = Behavior->GetPreferredTarget();

    EligibleCount = EligibleTargets.Num();

    for (const auto& Pair : Rows)
    {
        Pair.Value->MarkUnavailable(Pair.Key.Get() == CurrentTarget, Pair.Key.Get() == PreferredTarget, WorldTime);
    }

    for (const FActorEvaluation& Evaluation : Behavior->GetTargetDebugEvaluations())
    {
        const TWeakObjectPtr<AActor> Key = Evaluation.Actor.Get();
        TSharedPtr<STargetEvaluationRow>& Row = Rows.FindOrAdd(Key);
        const auto MatchesActor = [Key](const FActorEvaluation& Candidate)
        {
            return Candidate.Actor == Key;
        };
        const bool bEligible = EligibleTargets.ContainsByPredicate(MatchesActor);

        if (!Row)
            Row = SNew(STargetEvaluationRow);

        Row->Update(Evaluation, bEligible, Key.Get() == CurrentTarget, Key.Get() == PreferredTarget, WorldTime);
    }

    // Keep the last snapshot visible while a live actor has no current evaluation.
    Rows.GetKeys(NewOrder);
    const auto CompareActors = [](const TWeakObjectPtr<AActor>& Left, const TWeakObjectPtr<AActor>& Right)
    {
        return Left->GetPathName() < Right->GetPathName();
    };

    NewOrder.Sort(CompareActors);

    if (NewOrder != ActorOrder)
    {
        ActorOrder = NewOrder;
        RowContainer->ClearChildren();

        for (const TWeakObjectPtr<AActor>& Key : ActorOrder)
        {
            RowContainer->AddSlot().AutoHeight().Padding(0, 3)[Rows[Key].ToSharedRef()];
        }
    }
}

FText STargetEvaluationsView::GetTitle() const
{
    return FText::FromString(FString::Printf(TEXT("Targets (%d entries, %d eligible)"), ActorOrder.Num(), EligibleCount));
}

FText STargetEvaluationsView::GetEmptyMessage() const
{
    return FText::FromString(Source.IsValid() ? TEXT("No target evaluations recorded for this AI.") : TEXT("Select a live debug AI with a Behavior Component to inspect targets."));
}

EVisibility STargetEvaluationsView::GetEmptyVisibility() const
{
    return ActorOrder.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
}
