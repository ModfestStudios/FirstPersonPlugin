// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CharacterSpawnProfile.generated.h"

/** Configuration for generating a character on spawn. */
UCLASS()
class FIRSTPERSONMODULE_API UCharacterSpawnProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:


	UPROPERTY(EditAnywhere, Category = "Gender")
		bool bRandomizeGender = false;
	UPROPERTY(EditAnywhere, Category = "Gender|Males", meta = (EditCondition = bRandomizeGender))
		TArray<class USkeletalMesh*> MaleBodies;
	UPROPERTY(EditAnywhere, Category = "Gender|Males", meta = (EditCondition = bRandomizeGender))
		TArray<class USkeletalMesh*> MaleHeads;

	UPROPERTY(EditAnywhere, Category = "Gender|Females", meta = (EditCondition = bRandomizeGender))
		TArray<class USkeletalMesh*> FemaleBodies;
	UPROPERTY(EditAnywhere, Category = "Gender|Females", meta = (EditCondition = bRandomizeGender))
		TArray<class USkeletalMesh*> FemaleHeads;


};
