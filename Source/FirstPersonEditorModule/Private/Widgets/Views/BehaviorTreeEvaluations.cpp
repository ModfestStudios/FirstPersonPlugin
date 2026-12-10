#include "Widgets/Views/BehaviorTreeEvaluations.h"
#include "Widgets/Views/ThreatEvaluationsView.h"
#include "Widgets/Views/SensesEvaluationsView.h"
#include "Widgets/Views/TargetEvaluationsView.h"
#include "AI/FirstPersonAIController.h"
#include "BehaviorTreeEditor.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Components/BehaviorComponent.h"
#include "Components/SensesComponent.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/UObjectIterator.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

namespace BehaviorTreeEvaluations
{
const FName TabId(TEXT("FirstPerson.BehaviorTree.Evaluations"));

UBehaviorTreeComponent* ResolveDebugInstance(UBehaviorTree* Tree, const FString& DebugLabel, AActor* SelectedActor, bool& bAmbiguous)
{
    TArray<UBehaviorTreeComponent*> Matches;
    UBehaviorTreeComponent* SelectedMatch = nullptr;
    int32 SelectedMatchCount = 0;

    bAmbiguous = false;

    if (!IsValid(Tree) || DebugLabel.IsEmpty())
        return nullptr;

    for (TObjectIterator<UBehaviorTreeComponent> It; It; ++It)
    {
        UBehaviorTreeComponent* Component = *It;
        AActor* Owner = Component->GetOwner();
        AController* Controller = Cast<AController>(Owner);
        UWorld* World = Component->GetWorld();
        bool bMatchesTree = Component->GetRootTree() == Tree || Component->GetCurrentTree() == Tree;

        if (!IsValid(Component) || !IsValid(Owner) || !World || World->WorldType != EWorldType::PIE)
            continue;

        if (!bMatchesTree)
        {
            const auto FindTree = [Tree, &bMatchesTree](UBTTaskNode& Task, const FBehaviorTreeInstance& Instance, int32 InstanceIndex)
            {
                if (Instance.RootNode && Instance.RootNode->GetTreeAsset() == Tree)
                    bMatchesTree = true;
            };

            Component->ForEachChildTask(FindTree);
        }

        if (!bMatchesTree || DebugLabel != (Controller ? Controller->GetName() : Owner->GetActorLabel()))
            continue;

        Matches.Add(Component);

        // The standard debugger dropdown selects its pawn in the editor as well.
        if (SelectedActor && (Owner == SelectedActor || (Controller && Controller->GetPawn() == SelectedActor)))
        {
            SelectedMatch = Component;
            ++SelectedMatchCount;
        }
    }

    if (Matches.Num() == 1)
        return Matches[0];

    if (SelectedMatchCount == 1)
        return SelectedMatch;

    bAmbiguous = Matches.Num() > 1;
    return nullptr;
}
}

// Lifecycle and connection display
void SEvaluationsPanel::Construct(const FArguments& InArgs)
{
    Editor = InArgs._Editor;
    ChildSlot
    [
        SNew(SBorder).Padding(16)
        [
            SNew(SScrollBox)
            + SScrollBox::Slot()
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
                [
                    SNew(STextBlock).Text(FText::FromString(TEXT("Evaluations"))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
                [
                    SNew(STextBlock).Text(this, &SEvaluationsPanel::GetStatusText).AutoWrapText(true)
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
                [
                    SNew(STextBlock).Text(this, &SEvaluationsPanel::GetConnectionText).AutoWrapText(true)
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SAssignNew(SensesView, SSensesEvaluationsView)
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SAssignNew(ThreatsView, SThreatEvaluationsView)
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SAssignNew(TargetsView, STargetEvaluationsView)
                ]
            ]
        ]
    ];
    RefreshConnection(0.0, 0.0f);
    RegisterActiveTimer(0.25f, FWidgetActiveTimerDelegate::CreateSP(this, &SEvaluationsPanel::RefreshConnection));
}

EActiveTimerReturnType SEvaluationsPanel::RefreshConnection(double CurrentTime, float DeltaTime)
{
    const TSharedPtr<FBehaviorTreeEditor> PinnedEditor = Editor.Pin();
    bool bAmbiguous = false;

    DebugInstance.Reset();
    ConnectionText = FText::GetEmpty();

    if (!PinnedEditor)
    {
        StatusText = FText::FromString(TEXT("Behavior Tree editor closed."));
        ThreatsView->Refresh(nullptr, nullptr);
        TargetsView->Refresh(nullptr, nullptr);
        SensesView->Refresh(nullptr);
        return EActiveTimerReturnType::Stop;
    }

    if (!GEditor || !GEditor->PlayWorld)
    {
        StatusText = FText::FromString(TEXT("Start Play or Simulate to connect to a debug AI."));
        ThreatsView->Refresh(nullptr, nullptr);
        TargetsView->Refresh(nullptr, nullptr);
        SensesView->Refresh(nullptr);
        return EActiveTimerReturnType::Continue;
    }

    if (!PinnedEditor->IsDebuggerReady())
    {
        StatusText = FText::FromString(TEXT("Waiting for a debug AI. Select an instance in the Behavior Tree debug dropdown."));
        ThreatsView->Refresh(nullptr, nullptr);
        TargetsView->Refresh(nullptr, nullptr);
        SensesView->Refresh(nullptr);
        return EActiveTimerReturnType::Continue;
    }

    AActor* SelectedActor = GEditor->GetSelectedActors() ? GEditor->GetSelectedActors()->GetTop<AActor>() : nullptr;
    UBehaviorTreeComponent* Component = BehaviorTreeEvaluations::ResolveDebugInstance(PinnedEditor->GetBehaviorTree(), PinnedEditor->GetDebuggerActorDesc().ToString(), SelectedActor, bAmbiguous);
    AController* Controller = Component ? Cast<AController>(Component->GetOwner()) : nullptr;
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    AActor* Subject = Pawn ? static_cast<AActor*>(Pawn) : Component ? Component->GetOwner() : nullptr;
    const AFirstPersonAIController* FirstPersonController = Cast<AFirstPersonAIController>(Controller);

    if (!IsValid(Component) || !IsValid(Subject))
    {
        StatusText = FText::FromString(bAmbiguous ? TEXT("Multiple PIE instances share this debug name. Reselect the AI in the Behavior Tree debug dropdown to identify its world.") : TEXT("The selected debug AI is unavailable or was destroyed. Select a live instance."));
        ThreatsView->Refresh(nullptr, nullptr);
        TargetsView->Refresh(nullptr, nullptr);
        SensesView->Refresh(nullptr);
        return EActiveTimerReturnType::Continue;
    }

    DebugInstance = Component;
    SensesView->Refresh(Subject->FindComponentByClass<USensesComponent>());
    ThreatsView->Refresh(Subject->FindComponentByClass<UBehaviorComponent>(), FirstPersonController ? FirstPersonController->GetTarget() : nullptr);
    TargetsView->Refresh(Subject->FindComponentByClass<UBehaviorComponent>(), FirstPersonController ? FirstPersonController->GetTarget() : nullptr);
    StatusText = FText::FromString(PinnedEditor->IsDebuggerPaused() ? TEXT("Connected - PIE paused (live state, not historical debugger steps).") : TEXT("Connected - following the Behavior Tree debug selection."));
    ConnectionText = FText::FromString(FString::Printf(TEXT("Behavior Tree: %s\nAI: %s\nController: %s\nWorld: %s\nBehavior Component: %s\nSenses Component: %s"), *GetNameSafe(PinnedEditor->GetBehaviorTree()), *Subject->GetActorLabel(), *GetNameSafe(Controller), *Component->GetWorld()->GetPathName(), Subject->FindComponentByClass<UBehaviorComponent>() ? TEXT("Available") : TEXT("Unavailable"), Subject->FindComponentByClass<USensesComponent>() ? TEXT("Available") : TEXT("Unavailable")));
    return EActiveTimerReturnType::Continue;
}

FText SEvaluationsPanel::GetStatusText() const
{
    return StatusText;
}

FText SEvaluationsPanel::GetConnectionText() const
{
    return ConnectionText;
}

// Registration
void FBehaviorTreeEvaluationsExtension::Startup()
{
    if (!IsRunningCommandlet())
        TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FBehaviorTreeEvaluationsExtension::Tick), 0.5f);
}

void FBehaviorTreeEvaluationsExtension::Shutdown()
{
    FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);

    for (const TWeakPtr<FTabManager>& WeakManager : TabManagers)
    {
        const TSharedPtr<FTabManager> Manager = WeakManager.Pin();

        if (!Manager)
            continue;

        const TSharedPtr<SDockTab> Tab = Manager->FindExistingLiveTab(BehaviorTreeEvaluations::TabId);

        if (Tab)
            Tab->RequestCloseTab();

        Manager->UnregisterTabSpawner(BehaviorTreeEvaluations::TabId);
    }

    TabManagers.Reset();
}

void FBehaviorTreeEvaluationsExtension::AttachEditor(const TSharedRef<FBehaviorTreeEditor>& Editor)
{
    const TSharedPtr<FTabManager> Manager = Editor->GetTabManager();
    const TWeakPtr<FBehaviorTreeEditor> WeakEditor = Editor;
    const auto SpawnTab = [WeakEditor](const FSpawnTabArgs& Args) -> TSharedRef<SDockTab>
    {
        return SNew(SDockTab).TabRole(ETabRole::PanelTab)[SNew(SEvaluationsPanel).Editor(WeakEditor)];
    };

    if (!Manager || Manager->HasTabSpawner(BehaviorTreeEvaluations::TabId))
        return;

    Manager->RegisterTabSpawner(BehaviorTreeEvaluations::TabId, FOnSpawnTab::CreateLambda(SpawnTab)).SetDisplayName(FText::FromString(TEXT("Evaluations"))).SetTooltipText(FText::FromString(TEXT("Inspect the AI selected in this Behavior Tree's debugger."))).SetGroup(Manager->GetLocalWorkspaceMenuRoot());
    TabManagers.Add(Manager);
    Manager->TryInvokeTab(BehaviorTreeEvaluations::TabId);
}

bool FBehaviorTreeEvaluationsExtension::Tick(float DeltaTime)
{
    UAssetEditorSubsystem* Editors = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
    const auto IsExpired = [](const TWeakPtr<FTabManager>& Manager)
    {
        return !Manager.IsValid();
    };

    TabManagers.RemoveAll(IsExpired);

    if (!Editors)
        return true;

    // Run after toolkit construction: this also handles editors already open when the module loads.
    for (UObject* Asset : Editors->GetAllEditedAssets())
    {
        IAssetEditorInstance* Instance = Editors->FindEditorForAsset(Asset, false);

        if (!Cast<UBehaviorTree>(Asset) || !Instance || Instance->GetEditorName() != FName(TEXT("Behavior Tree")))
            continue;

        FBehaviorTreeEditor* Editor = static_cast<FBehaviorTreeEditor*>(Instance);
        AttachEditor(StaticCastSharedRef<FBehaviorTreeEditor>(Editor->AsShared()));
    }

    return true;
}
