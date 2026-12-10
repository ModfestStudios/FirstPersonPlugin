#pragma once

#include "CoreMinimal.h"
#include "Components/SensesComponent.h"
#include "Widgets/SCompoundWidget.h"

class SExpandableArea;
class SVerticalBox;

class SSensesEvaluationRow : public SCompoundWidget
{
private:
    friend class FSensesPanelTest;
    // Observation snapshot; the widget does not retain the actor.
    FSensesEvaluation Snapshot;
    TWeakObjectPtr<AActor> Actor;
    double CurrentTime = 0.0;
    TSharedPtr<SExpandableArea> Area;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(SSensesEvaluationRow) {}
    SLATE_END_ARGS()

    // Row display
    void Construct(const FArguments& InArgs);
    void Update(const FSensesEvaluation& Evaluation, double WorldTime);
private:
    FText GetTitle() const;
    FText GetDetails() const;
};

class SSensesEvaluationsView : public SCompoundWidget
{
private:
    friend class FSensesPanelTest;
    // Keep cached rows through observation and debugger gaps.
    TWeakObjectPtr<USensesComponent> Source;
    TWeakObjectPtr<USensesComponent> CachedSource;
    TMap<TWeakObjectPtr<AActor>, TSharedPtr<SSensesEvaluationRow>> Rows;
    TArray<TWeakObjectPtr<AActor>> ActorOrder;
    TSharedPtr<SExpandableArea> Group;
    TSharedPtr<SVerticalBox> RowContainer;
    int32 SeenCount = 0;
    int32 DetectedCount = 0;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(SSensesEvaluationsView) {}
    SLATE_END_ARGS()

    // Group display
    void Construct(const FArguments& InArgs);
    void Refresh(USensesComponent* Senses);
private:
    FText GetTitle() const;
    FText GetEmptyMessage() const;
    EVisibility GetEmptyVisibility() const;
};
