#include "AI/Decorators/BTDecorator_CheckVitals.h"
#include "AI/BehaviorTreeDescription.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Components/VitalsComponent.h"

namespace
{
bool IsScalableVital(EVitalType Vital)
{
    return Vital == EVitalType::Health || Vital == EVitalType::Stamina || Vital == EVitalType::Energy || Vital == EVitalType::StomachVolume;
}
}

// Condition evaluation and descriptions
UBTDecorator_CheckVitals::UBTDecorator_CheckVitals()
{
    NodeName = "Check Vitals";
}

bool UBTDecorator_CheckVitals::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
    const UVitalsComponent* Vitals = Pawn ? Pawn->FindComponentByClass<UVitalsComponent>() : nullptr;
    float Value = 0;

    if (!Vitals)
        return false;

    switch (Check)
    {
    case EVitalsCheck::NumericValue: return Vitals->TryGetVitalValue(Vital, bPercentOfMaximum && IsScalableVital(Vital), Value) && Condition.Matches(Value);
    case EVitalsCheck::EnergyCondition: return Vitals->GetEnergyCondition() == EnergyCondition;
    default: return false;
    }
}

FString UBTDecorator_CheckVitals::GetStaticDescription() const
{
    const TCHAR* Prefix = IsInversed() ? TEXT("NOT ") : TEXT("");
    const bool bScalable = IsScalableVital(Vital);
    const TCHAR* Units = Vital == EVitalType::Temperature ? TEXT("Celsius") : Vital == EVitalType::Hydration || (Vital == EVitalType::StomachVolume && !bPercentOfMaximum) ? TEXT("mL") : bScalable ? (bPercentOfMaximum ? TEXT("% max") : TEXT("points")) : TEXT("0..100");

    switch (Check)
    {
    case EVitalsCheck::NumericValue: return BTDescription::Wrap(FString::Printf(TEXT("%s%s\n%s [%s]"), Prefix, *StaticEnum<EVitalType>()->GetDisplayNameTextByValue(int64(Vital)).ToString(), *Condition.Describe(), Units));
    case EVitalsCheck::EnergyCondition: return BTDescription::Wrap(FString::Printf(TEXT("%sEnergy: %s"), Prefix, *StaticEnum<EEnergyCondition>()->GetDisplayNameTextByValue(int64(EnergyCondition)).ToString()));
    default: return BTDescription::Wrap(TEXT("Invalid vitals check"));
    }
}

void UBTDecorator_CheckVitals::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    const APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
    const UVitalsComponent* Vitals = Pawn ? Pawn->FindComponentByClass<UVitalsComponent>() : nullptr;
    float Value = 0;

    if (!Vitals)
    {
        Values.Add(BTDescription::Wrap(TEXT("Vitals unavailable")));
        return;
    }

    switch (Check)
    {
    case EVitalsCheck::NumericValue:
        Values.Add(BTDescription::Wrap(Vitals->TryGetVitalValue(Vital, bPercentOfMaximum && IsScalableVital(Vital), Value) ? FString::Printf(TEXT("Current: %.2f"), Value) : TEXT("Vital unavailable")));
        break;
    case EVitalsCheck::EnergyCondition:
        Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Current: %s"), *StaticEnum<EEnergyCondition>()->GetDisplayNameTextByValue(int64(Vitals->GetEnergyCondition())).ToString())));
        break;
    default:
        Values.Add(BTDescription::Wrap(TEXT("Invalid vitals check")));
        break;
    }
}
