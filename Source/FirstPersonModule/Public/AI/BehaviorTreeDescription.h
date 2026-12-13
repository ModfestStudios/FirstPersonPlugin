#pragma once

#include "CoreMinimal.h"

namespace BTDescription
{
// Bound node width without losing asset names, actor names, or authored values.
inline FString Wrap(const FString& Text)
{
    constexpr int32 MaxWidth = 44;
    TArray<FString> Lines;
    TArray<FString> Wrapped;

    Text.ParseIntoArrayLines(Lines, false);

    for (FString Line : Lines)
    {
        while (Line.Len() > MaxWidth)
        {
            int32 Split = MaxWidth;

            for (int32 Index = MaxWidth - 1; Index >= MaxWidth / 2; --Index)
            {
                if (FChar::IsWhitespace(Line[Index]) || Line[Index] == TEXT('_'))
                {
                    Split = Index + 1;
                    break;
                }
            }

            Wrapped.Add(Line.Left(Split).TrimEnd());
            Line = Line.Mid(Split).TrimStart();
        }

        Wrapped.Add(Line);
    }

    return FString::Join(Wrapped, TEXT("\n"));
}
}
