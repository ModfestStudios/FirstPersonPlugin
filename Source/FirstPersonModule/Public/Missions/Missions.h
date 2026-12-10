// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Missions.generated.h"

UENUM(BlueprintType)
enum class EMissionListType : uint8
{
	AllMissions,
	Training,
	Stealth
};

UENUM(BlueprintType)
enum class EMissionType : uint8
{
	Training,
	Assault,
	Recon,
	Stealth
};
