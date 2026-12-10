#include "Widgets/Views/ThreatEvaluationsView.h"
#include "AI/ThreatEvaluationProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

// Row display
void SThreatEvaluationRow::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Area, SExpandableArea).InitiallyCollapsed(true).AllowAnimatedTransition(false).Padding(10)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &SThreatEvaluationRow::GetTitle).AutoWrapText(true)
        ]
        .BodyContent()
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
            [
                SNew(STextBlock).Text(this, &SThreatEvaluationRow::GetMetadata).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SAssignNew(Contributions, SGridPanel).FillColumn(0, 1).FillColumn(1, 1).FillColumn(3, 1)
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 8)
            [
                SNew(STextBlock).Text(this, &SThreatEvaluationRow::GetTotal).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(STextBlock).Text(this, &SThreatEvaluationRow::GetHistory).AutoWrapText(true)
            ]
        ]
    ];
}

void SThreatEvaluationRow::Update(const FActorEvaluation& Evaluation, bool bIsEligible, bool bIsCurrentTarget, double WorldTime)
{
    Snapshot = Evaluation;
    ProfileName = GetNameSafe(Evaluation.Threat.EvaluatedProfile.Get());
    Snapshot.Threat.EvaluatedProfile = nullptr;
    bEligible = bIsEligible;
    bCurrentTarget = bIsCurrentTarget;
    CurrentTime = WorldTime;

    if (DisplayedContributionCount != Snapshot.Threat.DebugContributions.Num())
        RebuildContributions();
}

void SThreatEvaluationRow::RebuildContributions()
{
    const TArray<FString> Headers = {TEXT("Contribution"), TEXT("Input at evaluation"), TEXT("Score"), TEXT("Status")};

    Contributions->ClearChildren();
    DisplayedContributionCount = Snapshot.Threat.DebugContributions.Num();

    if (DisplayedContributionCount == 0)
        return;

    for (int32 Column = 0; Column < Headers.Num(); ++Column)
    {
        Contributions->AddSlot(Column, 0).Padding(0, 0, 12, 8)[SNew(STextBlock).Text(FText::FromString(Headers[Column])).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).AutoWrapText(true)];
    }

    for (int32 Index = 0; Index < DisplayedContributionCount; ++Index)
    {
        for (int32 Column = 0; Column < Headers.Num(); ++Column)
        {
            Contributions->AddSlot(Column, Index + 1).Padding(0, 0, 12, 6)[SNew(STextBlock).Text(this, &SThreatEvaluationRow::GetCell, Index, Column).AutoWrapText(true)];
        }
    }
}

FText SThreatEvaluationRow::GetTitle() const
{
    const FString ActorName = Snapshot.Actor.IsValid() ? Snapshot.Actor->GetActorLabel() : TEXT("Actor unavailable");
    const FString Score = Snapshot.Threat.EvaluatedAt >= 0.0 ? FString::Printf(TEXT("Total: %.2f"), Snapshot.Threat.GetThreatScore()) : TEXT("No current score");

    return FText::FromString(FString::Printf(TEXT("%s%s | %s%s"), *ActorName, bCurrentTarget ? TEXT(" [Current Target]") : TEXT(""), *Score, bEligible ? TEXT("") : TEXT(" | Not currently eligible")));
}

FText SThreatEvaluationRow::GetMetadata() const
{
    if (Snapshot.Threat.EvaluatedAt < 0.0)
        return FText::FromString(TEXT("No current threat evaluation. This entry contains retained damage history."));

    return FText::FromString(FString::Printf(TEXT("Profile: %s\nEvaluation age: %.2f s | %s"), *ProfileName, FMath::Max(0.0, CurrentTime - Snapshot.Threat.EvaluatedAt), bEligible ? TEXT("Eligible threat") : TEXT("Inactive snapshot - not selectable")));
}

FText SThreatEvaluationRow::GetCell(int32 Index, int32 Column) const
{
    if (!Snapshot.Threat.DebugContributions.IsValidIndex(Index))
        return FText::GetEmpty();

    const FThreatScoreDebugContribution& Contribution = Snapshot.Threat.DebugContributions[Index];

    switch (Column)
    {
    case 0: return FText::FromString(Contribution.Name);
    case 1: return FText::FromString(Contribution.bHasInput ? FString::Printf(TEXT("%s: %.2f"), *Contribution.InputLabel, Contribution.InputValue) : TEXT("No recorded hit"));
    case 2: return FText::FromString(FString::Printf(TEXT("%.2f"), Contribution.Score));
    case 3: return FText::FromString(Contribution.Status);
    default: return FText::GetEmpty();
    }
}

FText SThreatEvaluationRow::GetTotal() const
{
    return Snapshot.Threat.EvaluatedAt >= 0.0 ? FText::FromString(FString::Printf(TEXT("Total Threat Score: %.2f"), Snapshot.Threat.GetThreatScore())) : FText::GetEmpty();
}

FText SThreatEvaluationRow::GetHistory() const
{
    if (Snapshot.LastDamageTimestamp < 0.0)
        return FText::FromString(TEXT("Damage history: no recorded hits."));

    return FText::FromString(FString::Printf(TEXT("Damage history | Highest hit: %.2f | Accumulated: %.2f\nLast hit: %.2f s ago"), Snapshot.HighestDamageAmount, Snapshot.TotalAccumulatedDamage, FMath::Max(0.0, CurrentTime - Snapshot.LastDamageTimestamp)));
}

// Group display
void SThreatEvaluationsView::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Group, SExpandableArea).InitiallyCollapsed(false).AllowAnimatedTransition(false).Padding(6)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &SThreatEvaluationsView::GetTitle).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
        ]
        .BodyContent()
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(6)
            [
                SNew(STextBlock).Text(this, &SThreatEvaluationsView::GetEmptyMessage).Visibility(this, &SThreatEvaluationsView::GetEmptyVisibility).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SAssignNew(RowContainer, SVerticalBox)
            ]
        ]
    ];
}

void SThreatEvaluationsView::Refresh(UBehaviorComponent* Behavior, AActor* CurrentTarget)
{
    TArray<TWeakObjectPtr<AActor>> NewOrder;
    const bool bSourceChanged = IsValid(Behavior) && CachedSource.Get() != Behavior;

    Source = Behavior;

    if (bSourceChanged || !CachedSource.IsValid())
    {
        CachedSource = Behavior;
        Rows.Reset();
    }

    // Keep valid actor widgets through temporary evaluation or debugger gaps.
    for (auto It = Rows.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid())
            It.RemoveCurrent();
    }

    if (bSourceChanged || !IsValid(Behavior))
    {
        ActorOrder.Reset();
        RowContainer->ClearChildren();
        EligibleCount = 0;
    }

    if (!IsValid(Behavior))
        return;

    const TArray<AActor*> EligibleThreats = Behavior->GetThreats();
    const double WorldTime = Behavior->GetWorld()->GetTimeSeconds();

    EligibleCount = EligibleThreats.Num();

    for (const FActorEvaluation& Evaluation : Behavior->GetThreatDebugEvaluations())
    {
        if (!Evaluation.Actor.IsValid() || (Evaluation.Threat.EvaluatedAt < 0.0 && Evaluation.LastDamageTimestamp < 0.0))
            continue;

        TSharedPtr<SThreatEvaluationRow>& Row = Rows.FindOrAdd(Evaluation.Actor);

        if (!Row)
            Row = SNew(SThreatEvaluationRow);

        Row->Update(Evaluation, EligibleThreats.Contains(Evaluation.Actor.Get()), Evaluation.Actor.Get() == CurrentTarget, WorldTime);
        NewOrder.Add(Evaluation.Actor);
    }

    if (NewOrder != ActorOrder)
    {
        ActorOrder = NewOrder;
        RowContainer->ClearChildren();

        for (const TWeakObjectPtr<AActor>& Actor : ActorOrder)
        {
            RowContainer->AddSlot().AutoHeight().Padding(0, 3)[Rows[Actor].ToSharedRef()];
        }
    }
}

FText SThreatEvaluationsView::GetTitle() const
{
    return FText::FromString(FString::Printf(TEXT("Threats (%d entries, %d eligible)"), ActorOrder.Num(), EligibleCount));
}

FText SThreatEvaluationsView::GetEmptyMessage() const
{
    return FText::FromString(Source.IsValid() ? TEXT("No threat evaluations or damage history recorded for this AI.") : TEXT("Select a live debug AI with a Behavior Component to inspect threats."));
}

EVisibility SThreatEvaluationsView::GetEmptyVisibility() const
{
    return ActorOrder.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
}
