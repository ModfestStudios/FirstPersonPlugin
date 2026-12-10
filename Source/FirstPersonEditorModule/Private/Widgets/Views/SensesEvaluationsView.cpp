#include "Widgets/Views/SensesEvaluationsView.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

// Row display
void SSensesEvaluationRow::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Area, SExpandableArea).InitiallyCollapsed(true).AllowAnimatedTransition(false).Padding(10)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &SSensesEvaluationRow::GetTitle).AutoWrapText(true)
        ]
        .BodyContent()
        [
            SNew(STextBlock).Text(this, &SSensesEvaluationRow::GetDetails).AutoWrapText(true)
        ]
    ];
}

void SSensesEvaluationRow::Update(const FSensesEvaluation& Evaluation, double WorldTime)
{
    Snapshot = Evaluation;
    Actor = Evaluation.Actor.Get();
    Snapshot.Actor = nullptr;
    CurrentTime = WorldTime;
}

FText SSensesEvaluationRow::GetTitle() const
{
    const FString Name = Actor.IsValid() ? Actor->GetActorLabel() : TEXT("Actor unavailable");
    const FString State = StaticEnum<EActorAwarenessState>()->GetDisplayNameTextByValue(static_cast<int64>(Snapshot.AwarenessState)).ToString();

    return FText::FromString(FString::Printf(TEXT("%s | %s | %s"), *Name, *State, Snapshot.bCurrentlySeen ? TEXT("Currently seen") : TEXT("Not currently seen")));
}

FText SSensesEvaluationRow::GetDetails() const
{
    const FString LastSeen = Snapshot.LastSeenTime >= 0.0f ? FString::Printf(TEXT("%.2f s ago (world time %.2f s)"), FMath::Max(0.0, CurrentTime - Snapshot.LastSeenTime), Snapshot.LastSeenTime) : TEXT("Never");
    const FString Location = Snapshot.LastSeenTime >= 0.0f ? Snapshot.LastSeenLocation.ToString() : TEXT("Unknown");
    const FString Distance = Snapshot.Distance >= 0.0f ? FString::Printf(TEXT("%.2f cm"), Snapshot.Distance) : TEXT("Unknown");
    const FString Vitals = Snapshot.bHasObservedVitals ? FString::Printf(TEXT("%s | Health: %.1f%%"), Snapshot.bObservedAlive ? TEXT("Alive") : TEXT("Dead"), Snapshot.ObservedHealthFraction * 100.0f) : TEXT("Unknown (not observed)");

    return FText::FromString(FString::Printf(TEXT("Vision\nSight strength: %.3f\nTime in sight: %.2f s / %.2f s required\nTime since sight lost (recorded): %.2f s\nLast seen: %s\n\nRecorded spatial information\nDistance to last seen location: %s\nLast seen location: %s\n\nObserved vitals\n%s"), Snapshot.SightStrength, Snapshot.TimeInSight, Snapshot.TimeInSightToDetect, Snapshot.TimeSinceSightLost, *LastSeen, *Distance, *Location, *Vitals));
}

// Group display
void SSensesEvaluationsView::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SAssignNew(Group, SExpandableArea).InitiallyCollapsed(false).AllowAnimatedTransition(false).Padding(6)
        .HeaderContent()
        [
            SNew(STextBlock).Text(this, &SSensesEvaluationsView::GetTitle).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
        ]
        .BodyContent()
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(6)
            [
                SNew(STextBlock).Text(this, &SSensesEvaluationsView::GetEmptyMessage).Visibility(this, &SSensesEvaluationsView::GetEmptyVisibility).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SAssignNew(RowContainer, SVerticalBox)
            ]
        ]
    ];
}

void SSensesEvaluationsView::Refresh(USensesComponent* Senses)
{
    TArray<TWeakObjectPtr<AActor>> NewOrder;
    const bool bSourceChanged = IsValid(Senses) && CachedSource.Get() != Senses;

    Source = Senses;
    SeenCount = 0;
    DetectedCount = 0;

    if (bSourceChanged || !CachedSource.IsValid())
    {
        CachedSource = Senses;
        Rows.Reset();
    }

    for (auto It = Rows.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid())
            It.RemoveCurrent();
    }

    if (bSourceChanged || !IsValid(Senses))
    {
        ActorOrder.Reset();
        RowContainer->ClearChildren();
    }

    if (!IsValid(Senses))
        return;

    const double WorldTime = Senses->GetWorld()->GetTimeSeconds();

    for (const FSensesEvaluation& Evaluation : Senses->GetSensesDebugEvaluations())
    {
        const TWeakObjectPtr<AActor> Key = Evaluation.Actor.Get();
        TSharedPtr<SSensesEvaluationRow>& Row = Rows.FindOrAdd(Key);

        if (!Row)
            Row = SNew(SSensesEvaluationRow);

        Row->Update(Evaluation, WorldTime);
        NewOrder.Add(Key);
        SeenCount += Evaluation.bCurrentlySeen ? 1 : 0;
        DetectedCount += Evaluation.AwarenessState == EActorAwarenessState::Detected ? 1 : 0;
    }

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

FText SSensesEvaluationsView::GetTitle() const
{
    return FText::FromString(FString::Printf(TEXT("Senses (%d entries, %d seen, %d detected)"), ActorOrder.Num(), SeenCount, DetectedCount));
}

FText SSensesEvaluationsView::GetEmptyMessage() const
{
    return FText::FromString(Source.IsValid() ? TEXT("No recorded senses observations for this AI.") : TEXT("Select a live debug AI with a Senses Component to inspect observations."));
}

EVisibility SSensesEvaluationsView::GetEmptyVisibility() const
{
    return ActorOrder.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
}
