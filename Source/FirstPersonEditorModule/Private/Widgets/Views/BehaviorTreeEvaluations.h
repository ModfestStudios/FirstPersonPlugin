#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Widgets/SCompoundWidget.h"

class FBehaviorTreeEditor;
class FTabManager;
class UBehaviorTree;
class UBehaviorTreeComponent;
class AActor;

namespace BehaviorTreeEvaluations
{
    // Resolve the public debugger label without accessing private engine debugger state.
    UBehaviorTreeComponent* ResolveDebugInstance(UBehaviorTree* Tree, const FString& DebugLabel, AActor* SelectedActor, bool& bAmbiguous);
}

class SEvaluationsPanel : public SCompoundWidget
{
private:
    // Editor connection; never keep PIE actors alive.
    TWeakPtr<FBehaviorTreeEditor> Editor;
    TWeakObjectPtr<UBehaviorTreeComponent> DebugInstance;
    FText StatusText;
    FText ConnectionText;
    TSharedPtr<class SThreatEvaluationsView> ThreatsView;
    TSharedPtr<class STargetEvaluationsView> TargetsView;
    TSharedPtr<class SSensesEvaluationsView> SensesView;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    SLATE_BEGIN_ARGS(SEvaluationsPanel) {}
        SLATE_ARGUMENT(TWeakPtr<FBehaviorTreeEditor>, Editor)
    SLATE_END_ARGS()

    // Lifecycle and connection display
    void Construct(const FArguments& InArgs);
private:
    EActiveTimerReturnType RefreshConnection(double CurrentTime, float DeltaTime);
    FText GetStatusText() const;
    FText GetConnectionText() const;
};

class FBehaviorTreeEvaluationsExtension
{
private:
    // Per-editor tab registration and lifetime.
    FTSTicker::FDelegateHandle TickHandle;
    TArray<TWeakPtr<FTabManager>> TabManagers;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================
public:
    // Registration
    void Startup();
    void Shutdown();
    void AttachEditor(const TSharedRef<FBehaviorTreeEditor>& Editor);
private:
    bool Tick(float DeltaTime);
};
