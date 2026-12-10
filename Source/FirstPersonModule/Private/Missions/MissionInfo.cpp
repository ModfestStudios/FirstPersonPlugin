// Fill out your copyright notice in the Description page of Project Settings.


#include "Missions/MissionInfo.h"
#include "Missions/MissionAsset.h"

AMissionInfo::AMissionInfo()
{

	bReplicates = true;
}

void AMissionInfo::InitializeFromAsset(UMissionAsset* Asset)
{
	if(!Asset)
		return;

	MissionName = Asset->MissionName;
	MissionType = Asset->MissionType;
	Description = Asset->Description;
	PosterImage = Asset->PosterImage;
}
