// Copyrighted : Modfest Studios 2025-2026


#include "Combat/Combat.h"

//==================== SELECTION ====================
bool FTargetSelectionSettings::UsesSubtype() const
{
    return Method == ESetTargetType::HighestScored || Method == ESetTargetType::LowestScored || Method == ESetTargetType::ShortestDistance || Method == ESetTargetType::GreatestDistance || Method == ESetTargetType::Random;
}

FString FTargetSelectionSettings::Describe() const
{
    const FString MethodName = StaticEnum<ESetTargetType>()->GetDisplayNameTextByValue(int64(Method)).ToString();
    const FString SubtypeName = StaticEnum<ESetTargetSubtype>()->GetDisplayNameTextByValue(int64(Subtype)).ToString();
    const FString PoolName = CandidatePoolSize == 0 ? TEXT("All") : FString::Printf(TEXT("Top %d"), CandidatePoolSize);
    const FString ModeName = StaticEnum<ETargetSelectionMode>()->GetDisplayNameTextByValue(int64(SelectionMode)).ToString();
    const FString Bias = SelectionMode == ETargetSelectionMode::WeightedRandom ? FString::Printf(TEXT("\nBias: %.2f"), WeightBias) : TEXT("");
    const TCHAR* Exclusion = bExcludeCurrentTarget ? TEXT("\nExclude Current Target") : TEXT("");

    if (!UsesSubtype())
        return MethodName;

    if (Method == ESetTargetType::Random)
        return FString::Printf(TEXT("Random %s\nPool: All (uniform)%s"), *SubtypeName, Exclusion);

    return FString::Printf(TEXT("%s %s\nPool: %s\nSelection: %s%s%s"), *MethodName, *SubtypeName, *PoolName, *ModeName, *Bias, Exclusion);
}
