// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "DoorActor.h"
#include "ButtonActor.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ButtonDoorControllerActor.generated.h"
class ADoorActor;
class AButtonActor;

UCLASS()
class PROJECTMINOSS_UE_API AButtonDoorControllerActor : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AButtonDoorControllerActor();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(EditInstanceOnly, Category="Puzzle")
	TArray<TObjectPtr<AButtonActor>> Buttons;

	UPROPERTY(EditInstanceOnly, Category="Puzzle")
	TObjectPtr<ADoorActor> Door;

	/** Zone complétée quand tous les boutons sont enfoncés. Vide : aucune zone. */
	UPROPERTY(EditInstanceOnly, Category="Puzzle", meta=(Categories="Puzzle"))
	FGameplayTag ZoneId;

private:
	void CheckButtons();

	bool bDoorOpened = false;

};
