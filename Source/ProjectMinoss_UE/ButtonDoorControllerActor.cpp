// Fill out your copyright notice in the Description page of Project Settings.


#include "ButtonDoorControllerActor.h"
#include "ButtonActor.h"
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
	ButtonIndex = 0;
}

void AButtonDoorControllerActor::CheckButtons(AButtonActor* PressedButton)
{
	// Séquence déjà terminée, ou index hors limites : rien à faire
	if (bDoorOpened || !Buttons.IsValidIndex(ButtonIndex))
	{
		return;
	}

	if (Buttons[ButtonIndex] == PressedButton)
	{
		++ButtonIndex;

		if (ButtonIndex >= Buttons.Num())
		{
			// Puzzle terminé : tous les boutons enfoncés dans l'ordre
			bDoorOpened = true;
			if (Door)
			{
				Door->Open();
			}
			
			if (APlayerControllerHandler* PC = Cast<APlayerControllerHandler>(
		UGameplayStatics::GetPlayerController(this, 0)))
			{
				PC->ShowHUDMessage(FText::FromString(TEXT("Tache Termine")), 3.f);
			}

			// La zone est complétée pour de bon (Rage, patrouille, sauvegarde)
			if (ZoneId.IsValid())
			{
				if (UPuzzleZoneSubsystem* Zones = GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>())
				{
					Zones->MarkZoneCompleted(ZoneId);
				}
			}
		}
	}
	else
	{
		PressedButton->ResetButton();
		if (APlayerControllerHandler* PC = Cast<APlayerControllerHandler>(
		UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->ShowHUDMessage(FText::FromString(TEXT("Pas le bon ordre de Button")), 3.f);
		}
	}
}




