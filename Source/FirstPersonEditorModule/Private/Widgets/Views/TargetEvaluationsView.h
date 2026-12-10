#pragma once

#include "CoreMinimal.h"
#include "Components/BehaviorComponent.h"
#include "Widgets/SCompoundWidget.h"

class SExpandableArea;
class SVerticalBox;

class STargetEvaluationRow : public SCompoundWidget
{
private:
    friend class FTargetPanelTest;
    // Observation snapshot; the widget does not retain the actor.
    FTargetPriorityEvaluation Snapshot;
    bool bEligible = false;
    bool bCurrentTarget = false;
    bool bPreferredTarget = false;
    bool bHasCurrentEvaluation = false;
    TWeakObjectPtr<AActor> Actor;
    double CurrentTime = 0.0;
    TSharedPtr<SExpandableArea> Area;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(STargetEvaluationRow) {}
    SLATE_END_ARGS()

    // Row display
    void Construct(const FArguments& InArgs);
    void Update(const FActorEvaluation& Evaluation, bool bIsEligible, bool bIsCurrentTarget, bool bIsPreferredTarget, double WorldTime);
    void MarkUnavailable(bool bIsCurrentTarget, bool bIsPreferredTarget, double WorldTime);
private:
    FText GetTitle() const;
    FText GetDetails() const;
};

class STargetEvaluationsView : public SCompoundWidget
{
private:
    friend class FTargetPanelTest;
    // Keep cached rows through observation and debugger gaps.
    TWeakObjectPtr<UBehaviorComponent> Source;
    TWeakObjectPtr<UBehaviorComponent> CachedSource;
    TMap<TWeakObjectPtr<AActor>, TSharedPtr<STargetEvaluationRow>> Rows;
    TArray<TWeakObjectPtr<AActor>> ActorOrder;
    TSharedPtr<SExpandableArea> Group;
    TSharedPtr<SVerticalBox> RowContainer;
    int32 EligibleCount = 0;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(STargetEvaluationsView) {}
    SLATE_END_ARGS()

    // Group display
    void Construct(const FArguments& InArgs);
    void Refresh(UBehaviorComponent* Behavior, AActor* CurrentTarget);
private:
    FText GetTitle() const;
    FText GetEmptyMessage() const;
    EVisibility GetEmptyVisibility() const;
};
