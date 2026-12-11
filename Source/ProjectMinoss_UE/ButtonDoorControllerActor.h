// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "DoorActor.h"
#include "Kismet/GameplayStatics.h"
#include "PlayerControllerHandler.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "SaveableActor.h"
#include "ButtonDoorControllerActor.generated.h"
class ADoorActor;
class AButtonActor;

UCLASS()
class PROJECTMINOSS_UE_API AButtonDoorControllerActor : public AActor, public ISaveableActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AButtonDoorControllerActor();
	void CheckButtons(AButtonActor* PressedButton);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere, Category="Puzzle")
	TArray<TObjectPtr<AButtonActor>> Buttons;

	UPROPERTY(EditInstanceOnly, Category="Puzzle")
	TObjectPtr<ADoorActor> Door;

	/** Zone complétée quand tous les boutons sont enfoncés. Vide : aucune zone. */
	UPROPERTY(EditInstanceOnly, Category="Puzzle", meta=(Categories="Puzzle"))
	FGameplayTag ZoneId;

private:

	// Sauvegardés : une séquence commencée reprend au bon bouton après un chargement
	UPROPERTY(SaveGame)
	int32 ButtonIndex = 0;

	UPROPERTY(SaveGame)
	bool bDoorOpened = false;
	
	UPROPERTY()
	UGameplayStatics* PlayerController;

};
