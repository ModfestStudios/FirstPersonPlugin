// Copyrighted : Modfest Studios 2025-2026


#include "UI/Components/Lists/ServerSearchResultsList.h"
#include "Subsystems/ServerSubsystem.h"
#include "Engine/GameInstance.h"

//=====================
//======LIFECYCLE======
//=====================
UServerSearchResultsList::UServerSearchResultsList(const FObjectInitializer& ObjectInitializer)
	:Super(ObjectInitializer)
{
	
}

void UServerSearchResultsList::NativeConstruct()
{
	Super::NativeConstruct();
	if(!GetGameInstance())
		return;

	if (bAutoBindToServerResults)
	{
		if (UServerSubsystem* SSS = GetGameInstance()->GetSubsystem<UServerSubsystem>())
		{
			SSS->OnSearchResultsUpdated.AddUniqueDynamic(this, &UServerSearchResultsList::NativeOnSearchResultsUpdated);
			NativeOnSearchResultsUpdated();
		}
	}	
}

void UServerSearchResultsList::NativeDestruct()
{
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UServerSubsystem* Server = Instance->GetSubsystem<UServerSubsystem>())
			Server->OnSearchResultsUpdated.RemoveDynamic(this, &UServerSearchResultsList::NativeOnSearchResultsUpdated);
	}
	SearchResults.Reset();
	Super::NativeDestruct();
}

//===================
//======RESULTS======
//===================
void UServerSearchResultsList::NativeOnSearchResultsUpdated()
{
	SearchResults.Reset();
	if (UServerSubsystem* SSS = GetGameInstance() ? GetGameInstance()->GetSubsystem<UServerSubsystem>() : nullptr)
	{
		SearchResults = SSS->GetSearchResults();
	}
	
	BP_OnSearchResultsUpdated();
}
