// Fill out your copyright notice in the Description page of Project Settings.


#include "ButtonDoorControllerActor.h"
#include "PuzzleZoneSubsystem.h"

// Sets default values
AButtonDoorControllerActor::AButtonDoorControllerActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

// Called when the game starts or when spawned
void AButtonDoorControllerActor::BeginPlay()
{
	Super::BeginPlay();
	
	for (AButtonActor* Button : Buttons)
	{
		if (Button)
		{
			Button->OnStateChanged.AddUObject(this, &AButtonDoorControllerActor::CheckButtons);
		}
	}
}

void AButtonDoorControllerActor::CheckButtons()
{
	// Pas de porte : la zone peut quand même être complétée
	if (Buttons.Num() == 0)
	{
		return;
	}

	bool bAllPressed = true;
	for (const AButtonActor* Button : Buttons)
	{
		if (!Button || !Button->IsPressed())
		{
			bAllPressed = false;
			break;
		}
	}
	
	if (bAllPressed != bDoorOpened)
	{
		bDoorOpened = bAllPressed;
		if (bDoorOpened)
		{
			if (Door)
			{
				Door->Open();
			}

			// Puzzle terminé (les boutons ne peuvent plus être relâchés)
			if (ZoneId.IsValid())
			{
				if (UPuzzleZoneSubsystem* Zones = GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>())
				{
					Zones->MarkZoneCompleted(ZoneId);
				}
			}
		}
	}
}




