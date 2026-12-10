#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Components/BehaviorComponent.h"

class SExpandableArea;
class SVerticalBox;
class SGridPanel;

class SThreatEvaluationRow : public SCompoundWidget
{
private:
    friend class FThreatPanelTest;
    // Stored evaluation and persistent expansion widget.
    FActorEvaluation Snapshot;
    FString ProfileName;
    double CurrentTime = 0.0;
    bool bEligible = false;
    bool bCurrentTarget = false;
    TSharedPtr<SExpandableArea> Area;
    TSharedPtr<SGridPanel> Contributions;
    int32 DisplayedContributionCount = INDEX_NONE;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(SThreatEvaluationRow) {}
    SLATE_END_ARGS()

    // Row display
    void Construct(const FArguments& InArgs);
    void Update(const FActorEvaluation& Evaluation, bool bIsEligible, bool bIsCurrentTarget, double WorldTime);
private:
    void RebuildContributions();
    FText GetTitle() const;
    FText GetMetadata() const;
    FText GetCell(int32 Index, int32 Column) const;
    FText GetTotal() const;
    FText GetHistory() const;
};

class SThreatEvaluationsView : public SCompoundWidget
{
private:
    friend class FThreatPanelTest;
    // Reuse actor widgets so refreshing values does not collapse expanded rows.
    TWeakObjectPtr<UBehaviorComponent> Source;
    TWeakObjectPtr<UBehaviorComponent> CachedSource;
    TMap<TWeakObjectPtr<AActor>, TSharedPtr<SThreatEvaluationRow>> Rows;
    TArray<TWeakObjectPtr<AActor>> ActorOrder;
    TSharedPtr<SExpandableArea> Group;
    TSharedPtr<SVerticalBox> RowContainer;
    int32 EligibleCount = 0;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(SThreatEvaluationsView) {}
    SLATE_END_ARGS()

    // Group display
    void Construct(const FArguments& InArgs);
    void Refresh(UBehaviorComponent* Behavior, AActor* CurrentTarget);
private:
    FText GetTitle() const;
    FText GetEmptyMessage() const;
    EVisibility GetEmptyVisibility() const;
};
