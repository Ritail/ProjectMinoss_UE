// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "PushButtonDataAsset.generated.h"
class UStaticMesh;

/**
 * 
 */
UCLASS(BlueprintType)
class PROJECTMINOSS_UE_API UPushButtonDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Button")
	FText DisplayName;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Button")
	FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Button")
	TObjectPtr<UStaticMesh> Mesh;
};
