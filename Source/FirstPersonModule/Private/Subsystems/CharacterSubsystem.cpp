// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/CharacterSubsystem.h"
#include "Characters/FirstPersonCharacter.h"
#include "Characters/CharacterNameAsset.h"
#include "Characters/CharacterSpawnProfile.h"
#include "Inventory/InventoryLoadout.h"
#include "Engine/World.h"
#include "Players/FirstPersonPlayerController.h"
#include "Players/FirstPersonPlayerState.h"
#include "GameModes/FirstPersonGame.h"
#include "GameModes/FirstPersonGameState.h"
#include "Misc/Guid.h"

void UCharacterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	/*initialize the default Character Names asset*/
	static const FString NameAssetPath = TEXT("/FirstPersonModule/Blueprints/DataAssets/CharacterNames.CharacterNames");

	// Use a fresh seed for each PIE/game instance without relying on the global RNG.
	CharacterSpawnRandomStream.Initialize(static_cast<int32>(GetTypeHash(FGuid::NewGuid())));
	CharacterNames = Cast<UCharacterNameAsset>(StaticLoadObject(UCharacterNameAsset::StaticClass(), nullptr, *NameAssetPath));	
	
	Super::Initialize(Collection);
}

void UCharacterSubsystem::InitCharacters(TArray<class ACharacterInfo*> CharacterList)
{
	Characters.Empty();
	Characters = CharacterList;

	NotifyOfCharacterChange();
}

void UCharacterSubsystem::AddCharacter(ACharacterInfo* CharacterInfo)
{
	Characters.AddUnique(CharacterInfo);
	NotifyOfCharacterChange();	
}

void UCharacterSubsystem::AddCharacterFromAsset(UCharacterAsset* Character)
{
	if (!Character)
	{
		UE_LOG(LogTemp, Warning, TEXT("UCharacterSubsystem::AddCharacterFromAsset() - Invalid Character found"));
		return;
	}

	ACharacterInfo* NewCharacter = CreateCharacterInfoFromAsset(Character);
	AddCharacter(NewCharacter);
}

TArray<class ACharacterInfo*> UCharacterSubsystem::GetAllCharacters()
{
	return Characters;
}

TArray<class ACharacterInfo*> UCharacterSubsystem::GetUnselectedCharacters()
{
	TArray<ACharacterInfo*> UnselectedCharacters;

	for (ACharacterInfo* CharInfo : GetAllCharacters())
	{
		if (CharInfo->IsSelected() == false)
			UnselectedCharacters.AddUnique(CharInfo);
	}

	return UnselectedCharacters;	
}

ACharacterInfo* UCharacterSubsystem::CreateCharacterInfo(APlayerController* Owner)
{
	/*init*/
	ACharacterInfo* Character = nullptr;
	FActorSpawnParameters SpawnParams;	
	SpawnParams.Owner = Owner;

#if WITH_EDITOR
	SpawnParams.bHideFromSceneOutliner = true;
#endif

	/*spawn*/
	Character = GetWorld()->SpawnActor<ACharacterInfo>(SpawnParams);
	ECharacterGender Gender = (FMath::RandRange(0, 1) == 0) ? ECharacterGender::Male : ECharacterGender::Female;

	/*randomize name*/
	Character->FirstName = GetRandomFirstName(Gender);
	Character->LastName = GetRandomLastName();
	Character->Callsign = GetRandomCallsign();

	AddCharacter(Character);
	
	return Character;
}

ACharacterInfo* UCharacterSubsystem::CreateCharacterInfoFromAsset(UCharacterAsset* CharacterAsset, APlayerController* Owner)
{
	ACharacterInfo* Character = CreateCharacterInfo(Owner);

	if(Character)
		Character->InitFromAsset(CharacterAsset);

	return Character;
}

AFirstPersonCharacter* UCharacterSubsystem::SpawnRandomCharacter(TSubclassOf<APawn> PawnClass, UCharacterSpawnProfile* Profile, const FTransform& SpawnTransform, AController* Controller, ACharacterInfo* ExistingCharacterInfo)
{
	UWorld* World = GetWorld();
	AFirstPersonGame* GameMode = World ? World->GetAuthGameMode<AFirstPersonGame>() : nullptr;
	FActorSpawnParameters PawnSpawnParams;
	FActorSpawnParameters InfoSpawnParams;
	AFirstPersonCharacter* Character = nullptr;
	ACharacterInfo* CharacterInfo = IsValid(ExistingCharacterInfo) ? ExistingCharacterInfo : nullptr;
	TArray<USkeletalMesh*> BodyOptions;

	if (!GameMode || !IsValid(Controller) || !PawnClass || !PawnClass->IsChildOf(AFirstPersonCharacter::StaticClass()) || !IsValid(Profile))
		return nullptr;

	PawnSpawnParams.Owner = Controller;
	PawnSpawnParams.Instigator = GameMode->GetInstigator();
	PawnSpawnParams.ObjectFlags |= RF_Transient;
	PawnSpawnParams.bDeferConstruction = true;
	Character = World->SpawnActor<AFirstPersonCharacter>(PawnClass, SpawnTransform, PawnSpawnParams);
	if (!Character)
		return nullptr;

	if (!CharacterInfo)
	{
		const TArray<USkeletalMesh*>* GenderBodies = nullptr;

		InfoSpawnParams.Owner = GameMode->bRandomizeCharactersOnRespawn ? static_cast<AActor*>(Character) : Controller;
		InfoSpawnParams.ObjectFlags |= RF_Transient;
		InfoSpawnParams.bDeferConstruction = true;
		CharacterInfo = World->SpawnActor<ACharacterInfo>(GameMode->CharacterInfoClass ? GameMode->CharacterInfoClass.Get() : ACharacterInfo::StaticClass(), FTransform::Identity, InfoSpawnParams);
		if (!CharacterInfo)
		{
			Character->Destroy();
			return nullptr;
		}

		if (Profile->bRandomizeGender)
			CharacterInfo->Gender = CharacterSpawnRandomStream.RandRange(0, 1) == 1 ? ECharacterGender::Female : ECharacterGender::Male;

		GenderBodies = CharacterInfo->Gender == ECharacterGender::Female ? &Profile->FemaleBodies : &Profile->MaleBodies;

		for (USkeletalMesh* Body : *GenderBodies)
		{
			if (IsValid(Body))
				BodyOptions.Add(Body);
		}

		if (!BodyOptions.IsEmpty())
			CharacterInfo->BodyMesh = BodyOptions[CharacterSpawnRandomStream.RandRange(0, BodyOptions.Num() - 1)];

		// Choose gender before BeginPlay generates the gender-dependent name.
		CharacterInfo->FinishSpawning(FTransform::Identity);
		InfoSpawnParams.Owner->OnDestroyed.AddUniqueDynamic(CharacterInfo, &ACharacterInfo::OnSpawnOwnerDestroyed);
	}

	Character->AssignCharacterInfo(CharacterInfo);
	Character->FinishSpawning(SpawnTransform);
	if (!IsValid(Character))
	{
		if (IsValid(CharacterInfo) && CharacterInfo != ExistingCharacterInfo)
		{
			if (IsValid(CharacterInfo->Loadout))
				CharacterInfo->Loadout->Destroy();
			CharacterInfo->Destroy();
		}
		return nullptr;
	}

	if (AFirstPersonPlayerState* PlayerState = Controller->GetPlayerState<AFirstPersonPlayerState>())
		PlayerState->SetCharacterInfo(CharacterInfo);

	return Character;
}

void UCharacterSubsystem::SetHoveredCharacter(ACharacterInfo* Character)
{
	if (Character != nullptr && HoveredCharacter != Character)
	{
		HoveredCharacter = Character;
	}
}

ACharacterInfo* UCharacterSubsystem::GetHoveredCharacter()
{
	return HoveredCharacter;
}

void UCharacterSubsystem::SetSelectedCharacter(ACharacterInfo* Character)
{
	if (Character != nullptr && Character != SelectedCharacter)
	{
		SelectedCharacter = Character;

		if (OnCharacterSelectionChanged.IsBound())
			OnCharacterSelectionChanged.Broadcast();
	}
}

void UCharacterSubsystem::UnselectCharacter(ACharacterInfo* Character)
{
	if (!Character)
		SelectedCharacter = nullptr;

	else if (SelectedCharacter == Character)
		SelectedCharacter = nullptr;
}

ACharacterInfo* UCharacterSubsystem::GetSelectedCharacter()
{
	return SelectedCharacter;
}

FString UCharacterSubsystem::GetRandomFirstName(ECharacterGender Gender)
{	
	if (Gender == ECharacterGender::Male)
	{
		if (CharacterNames && CharacterNames->MaleFirstNames.Num() > 0)
		{
			float randomIndex = FMath::RandRange(0, CharacterNames->MaleFirstNames.Num() - 1);
			return CharacterNames->MaleFirstNames[randomIndex];
		}

		else
			return "John";
		
	}
	else
	{
		if (CharacterNames && CharacterNames->FemaleFirstNames.Num() > 0)
		{
			float randomIndex = FMath::RandRange(0, CharacterNames->FemaleFirstNames.Num() - 1);
			return CharacterNames->FemaleFirstNames[randomIndex];
		}

		else
			return "Jane";		
	}
}

FString UCharacterSubsystem::GetRandomLastName()
{
	if (CharacterNames && CharacterNames->LastNames.Num() > 0)
	{
		float randomIndex = FMath::RandRange(0, CharacterNames->LastNames.Num() - 1);
		return CharacterNames->LastNames[randomIndex];
	}

	else
		return "Doe";
}

FString UCharacterSubsystem::GetRandomCallsign()
{
	if (CharacterNames && CharacterNames->Callsigns.Num() > 0)
	{
		float randomIndex = FMath::RandRange(0, CharacterNames->Callsigns.Num() - 1);
		return CharacterNames->Callsigns[randomIndex];
	}
	else
		return "Meat Gibs";
}


void UCharacterSubsystem::RegisterPlayerController(AFirstPersonPlayerController* Controller)
{
	PlayerControllers.AddUnique(Controller);
}

void UCharacterSubsystem::OnNotifiedOfPlayerDeath(AFirstPersonPlayerController* PlayerController, AFirstPersonCharacter* PlayerPawn, class AActor* DamageCauser, class AController* DamageInstigator, const UDamageType* DamageType)
{
	/*server check*/
	if (IsServer())
	{
		if (AFirstPersonGame* GM = GetWorld()->GetAuthGameMode<AFirstPersonGame>())
			GM->OnPlayerDeath(PlayerPawn, DamageCauser, DamageInstigator, DamageType);
	}


	if (OnPlayerDeath.IsBound())
		OnPlayerDeath.Broadcast(PlayerController, PlayerPawn);
}

TArray<AFirstPersonCharacter*> UCharacterSubsystem::GetAllPlayerPawns()
{
	TArray<AFirstPersonCharacter*> Pawns;
	for (AFirstPersonPlayerController* PC : PlayerControllers)
	{
		if (AFirstPersonCharacter* Pawn = Cast<AFirstPersonCharacter>(PC->GetPawn()))
			Pawns.Add(Pawn);
	}

	return Pawns;
}

//==========================================
//=================LOADOUTS=================
//==========================================

AInventoryLoadout* UCharacterSubsystem::GetCharacterLoadout()
{
	if (SelectedCharacter)
		return SelectedCharacter->Loadout;

	return nullptr;
}



//=========================================
//================UTILITIES================
//=========================================
ECharacterCreationType UCharacterSubsystem::GetCharacterCreationType() const
{
	const UWorld* World = GetWorld();
	const AFirstPersonGame* GameMode = World ? World->GetAuthGameMode<AFirstPersonGame>() : nullptr;

	return GameMode ? GameMode->CharacterCreationType : ECharacterCreationType::DefaultPawn;
}

void UCharacterSubsystem::NotifyOfCharacterChange()
{	
	if (IsServer() && GetWorld())
	{
		/*push update to clients the character changes*/
		if(AFirstPersonGameState* GS = GetWorld()->GetGameState<AFirstPersonGameState>())
			GS->SyncCharacterList();
	}

	if (OnCharacterListChanged.IsBound())
		OnCharacterListChanged.Broadcast();
}

bool UCharacterSubsystem::IsServer()
{
	if (!GetWorld())
		return false;

	return GetWorld()->GetNetMode() < NM_Client;
}


