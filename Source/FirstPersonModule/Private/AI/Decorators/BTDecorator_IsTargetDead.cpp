#include "AI/Decorators/BTDecorator_IsTargetDead.h"
#include "AI/BehaviorTreeDescription.h"
#include "AI/FirstPersonAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Components/VitalsComponent.h"

// Lifecycle
UBTDecorator_IsTargetDead::UBTDecorator_IsTargetDead()
{
    NodeName = "Is Target Dead";
}

// Conditions and descriptions
bool UBTDecorator_IsTargetDead::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const AActor* Target = Controller ? Controller->GetTarget() : nullptr;
    const UVitalsComponent* Vitals = IsValid(Target) ? Target->FindComponentByClass<UVitalsComponent>() : nullptr;

    if (!IsValid(Vitals))
        return false;

    const ECharacterLifeState LifeState = Vitals->GetLifeState();

    switch (Check)
    {
    case ETargetLifeStateCheck::IsAlive:
        return LifeState == ECharacterLifeState::Alive;
    case ETargetLifeStateCheck::IsIncapacitated:
        return LifeState == ECharacterLifeState::Incapacitated;
    case ETargetLifeStateCheck::IsIncapacitatedOrDead:
        return LifeState == ECharacterLifeState::Incapacitated || LifeState == ECharacterLifeState::Dead;
    case ETargetLifeStateCheck::IsDead:
        return LifeState == ECharacterLifeState::Dead;
    default:
        return false;
    }
}

FString UBTDecorator_IsTargetDead::GetStaticDescription() const
{
    const FString CheckName = StaticEnum<ETargetLifeStateCheck>()->GetDisplayNameTextByValue(static_cast<int64>(Check)).ToString();

    return BTDescription::Wrap(FString::Printf(TEXT("%sCurrent Target\n%s"), IsInversed() ? TEXT("NOT ") : TEXT(""), *CheckName));
}

void UBTDecorator_IsTargetDead::DescribeRuntimeValues(const UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTDescriptionVerbosity::Type Verbosity, TArray<FString>& Values) const
{
    const AFirstPersonAIController* Controller = Cast<AFirstPersonAIController>(OwnerComp.GetAIOwner());
    const AActor* Target = Controller ? Controller->GetTarget() : nullptr;
    const UVitalsComponent* Vitals = IsValid(Target) ? Target->FindComponentByClass<UVitalsComponent>() : nullptr;

    Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Current Target: %s"), *GetNameSafe(Target))));

    if (!IsValid(Vitals))
    {
        Values.Add(BTDescription::Wrap(TEXT("Target/vitals unavailable")));
        return;
    }

    Values.Add(BTDescription::Wrap(FString::Printf(TEXT("Life State: %s"), *StaticEnum<ECharacterLifeState>()->GetDisplayNameTextByValue(static_cast<int64>(Vitals->GetLifeState())).ToString())));
}
