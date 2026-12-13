#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/BehaviorEvaluationTypes.h"
#include "Combat/Combat.h"
#include "BehaviorComponent.generated.h"

class USensesComponent;

UENUM(BlueprintType)
enum class EActorRelationship : uint8 { Unknown, Friendly, Neautral, Enemy };

USTRUCT(BlueprintType)
struct FTargetPriorityEvaluation
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float Distance = 0;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float Health = 0;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float Confidence = 0;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float TotalScore = 0;
    // Debug metadata captured alongside the weighted score.
    UPROPERTY()
    float TotalWeight = 0;
    UPROPERTY()
    FString EvaluatedProfileName;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    double EvaluatedAt = -1;
};

// Snapshot of one score contribution for read-only evaluation debugging.
USTRUCT()
struct FThreatScoreDebugContribution
{
    GENERATED_BODY()
    UPROPERTY()
    FString Name;
    UPROPERTY()
    FString InputLabel;
    UPROPERTY()
    bool bHasInput = true;
    UPROPERTY()
    float InputValue = 0.0f;
    UPROPERTY()
    float Score = 0.0f;
    UPROPERTY()
    FString Status;
};

USTRUCT(BlueprintType)
struct FIRSTPERSONMODULE_API FThreatEvaluation
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float Distance = 0;
    // Score contribution, not elapsed seconds.
    UPROPERTY(BlueprintReadOnly, Category = "Evaluation")
    float TimeSinceLastDamage = 0.0f;
    UPROPERTY()
    TObjectPtr<class UThreatEvaluationProfile> EvaluatedProfile = nullptr;
    UPROPERTY()
    TArray<FThreatScoreDebugContribution> DebugContributions;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    double EvaluatedAt = -1;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    // Threat scoring
    float GetThreatScore() const
    {
        return Distance + TimeSinceLastDamage;
    }
};

USTRUCT(BlueprintType)
struct FActorEvaluation
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    TWeakObjectPtr<AActor> Actor;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    EActorRelationship Relationship = EActorRelationship::Unknown;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    float DistanceCm = 0;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    FVector KnownLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    double ObservedAt = -1;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    FThreatEvaluation Threat;
    UPROPERTY(BlueprintReadOnly, Category="Evaluation")
    FTargetPriorityEvaluation TargetPriority;

    // Damage received from this actor; retained while the actor exists, independently of sight.
    UPROPERTY(BlueprintReadOnly, Category = "Evaluation|Damage")
    double LastDamageTimestamp = -1.0;
    UPROPERTY(BlueprintReadOnly, Category = "Evaluation|Damage")
    float HighestDamageAmount = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Evaluation|Damage")
    float TotalAccumulatedDamage = 0.0f;

};

USTRUCT(BlueprintType)
struct FNeedMotivationRule
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motivation")
    FName Motivation = "SeekingFood";
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motivation")
    EVitalType Vital = EVitalType::Hunger;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motivation")
    FAIValueCondition ActivateWhen;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motivation")
    FAIValueCondition DeactivateWhen;

    FNeedMotivationRule();
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBehaviorDecisionChanged);

UCLASS(ClassGroup=(ArtificialIntelligences), meta=(BlueprintSpawnableComponent))
class FIRSTPERSONMODULE_API UBehaviorComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Behavior Tree")
        class UBehaviorTree* BehaviorTree = nullptr;

    // Eligibility and preferences belong to this AI, never to scoring profiles.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets")
        TArray<EActorRelationship> EligibleRelationships = { EActorRelationship::Unknown, EActorRelationship::Neautral, EActorRelationship::Enemy };
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets")
        bool bRequireObservedAlive = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets", meta=(ClampMin="0", ClampMax="100"))
        float MinimumTargetScore = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets", meta=(ClampMin="0"))
        float TargetSwitchMargin = 10;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets", meta=(ClampMin="0", Units="s"))
        float MinimumTargetCommitment = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets", meta=(ClampMin="0", Units="s", ToolTip="Clear Current Target after this many seconds without any sense refreshing it. Independent of evaluation freshness."))
        float TargetLostTimeout = 5.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Knowledge", meta=(ClampMin="0.01", Units="s"))
        float EvaluationLifetime = 2;
    
    // Empty means no motivation gate. This is not an attack permission/hostility flag.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Targets")
        FName RequiredTargetMotivation = NAME_None;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Behavior|Needs")
        TArray<FNeedMotivationRule> NeedMotivations;
    UPROPERTY(BlueprintAssignable, Category="Behavior")
        FBehaviorDecisionChanged OnDecisionChanged;

protected:
    UPROPERTY(Transient)
        TMap<TWeakObjectPtr<AActor>, FActorEvaluation> EvaluatedActors;
    UPROPERTY(Transient)
        TMap<TWeakObjectPtr<AActor>, EActorRelationship> Relationships;
    UPROPERTY(Transient)
        TSet<FName> ActiveMotivations;
    UPROPERTY(Transient)
        TWeakObjectPtr<AActor> PreferredTarget;
    
    double PreferredSince = -1;

    //=====================================================================================
    //=====================================FUNCTIONS=======================================
    //=====================================================================================

    //==================== LIFECYCLE ====================
public:
    UBehaviorComponent();
protected:
    virtual void BeginPlay() override;
    UFUNCTION()
    virtual void InitBehaviorTree();
public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    //==================== TARGETS ====================
    UFUNCTION(BlueprintCallable, Category="Targets")
    virtual void EvaluateTargets(class UTargetEvaluationProfile* TargetProfile, float DeltaTime);
    UFUNCTION(BlueprintPure, Category="Targets")
    TArray<FActorEvaluation> GetRankedTargets() const;
    // Read-only snapshots, including currently ineligible evaluated targets.
    TArray<FActorEvaluation> GetTargetDebugEvaluations() const;
    UFUNCTION(BlueprintPure, Category="Targets")
    AActor* GetPreferredTarget() const;
    UFUNCTION(BlueprintCallable, BlueprintPure = false, Category="Targets")
    AActor* SelectTarget(ESetTargetType Selection, ESetTargetSubtype Subtype = ESetTargetSubtype::Target) const;
    UFUNCTION(BlueprintPure, Category="Targets")
    TArray<FTargetSelectionCandidate> GetSelectionPool(const FTargetSelectionSettings& Settings) const;
    UFUNCTION(BlueprintCallable, BlueprintPure = false, Category="Targets")
    AActor* SelectFromPool(const FTargetSelectionSettings& Settings) const;
    static AActor* DrawFromPool(const TArray<FTargetSelectionCandidate>& Pool, double Fraction);
    UFUNCTION(BlueprintPure, Category="Evaluation")
    bool GetEvaluation(AActor* Actor, FActorEvaluation& Result) const;
    UFUNCTION(BlueprintCallable, Category="Behavior|Relationships")
    void SetRelationship(AActor* Actor, EActorRelationship Relationship);
protected:
    void RefreshPreferredTarget();
    bool IsTargetEligible(const FActorEvaluation& Evaluation) const;

    //==================== THREATS ====================
public:
    UFUNCTION(BlueprintCallable, Category="Threats")
    virtual void EvaluateThreats(class UThreatEvaluationProfile* ThreatProfile, float DeltaTime);
    UFUNCTION(BlueprintCallable, Category="Threats")
    virtual float GetCurveScore(const FRuntimeFloatCurve& CurveProfile, float InputValue);
    UFUNCTION(BlueprintPure, Category="Threats")
    virtual AActor* GetHighestThreat();
    UFUNCTION(BlueprintPure, Category="Threats")
    virtual AActor* GetLowestThreat();
    UFUNCTION(BlueprintPure, Category="Threats")
    virtual AActor* GetClosestThreat();

    UFUNCTION(BlueprintPure, Category = "Threats")
    TArray<AActor*> GetThreats() const;
    UFUNCTION(BlueprintPure, Category = "Threats")
    TArray<AActor*> GetThreatsFiltered(const FThreatFilter& Filter) const;

    // Read-only snapshots, including retained damage history outside the active threat pool.
    TArray<FActorEvaluation> GetThreatDebugEvaluations() const;

    //============================
    //=======DAMAGE HISTORY=======
    //============================
public:
    /*records a damage event to track damage done to owning actor by others*/
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Behavior|Damage")
        void RecordDamage(AController* InstigatedBy, AActor* DamageCauser, float DamageAmount);
    // Returns a retained damage record even when its observation/evaluation is no longer current.
    UFUNCTION(BlueprintPure, Category = "Behavior|Damage")
        bool GetDamageHistory(AActor* Actor, FActorEvaluation& Result) const;

    //==================== NEEDS ====================
    UFUNCTION(BlueprintCallable, Category="Behavior|Needs")
    void RefreshMotivations();
    UFUNCTION(BlueprintPure, Category="Behavior|Needs")
    bool HasMotivation(FName Motivation) const;

    //==================== UTILITIES ====================
    UFUNCTION()
    USensesComponent* GetOwningPawnSensesComponent() const;
protected:
    bool CanEvaluate() const;
    bool IsFresh(double Timestamp) const;
    bool IsKnown(const FActorEvaluation& Evaluation) const;
    void PruneEvaluations();
    bool UpdateObservation(AActor* Actor, FActorEvaluation& Evaluation);
};
