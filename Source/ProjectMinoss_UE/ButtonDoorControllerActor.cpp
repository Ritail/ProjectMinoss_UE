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
}

void AButtonDoorControllerActor::CheckButtons(AButtonActor* PressedButton)
{
	// Pas de porte : la zone peut quand même être complétée
	if (Buttons.Num() == 0)
	{
		return;
	}

	if (Buttons[ButtonIndex] == PressedButton)
	{
		++ButtonIndex;

		if (ButtonIndex >= Buttons.Num())
		{
			bDoorOpened = true;
			Door->Open();
			if (APlayerControllerHandler* PC = Cast<APlayerControllerHandler>(
		UGameplayStatics::GetPlayerController(this, 0)))
			{
				PC->ShowHUDMessage(FText::FromString(TEXT("Porte Ouverte")), 3.f);
			}
		}
	}
	else
	{
		PressedButton->ResetButton();
		if (APlayerControllerHandler* PC = Cast<APlayerControllerHandler>(
		UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->ShowHUDMessage(FText::FromString(TEXT("Pas le bon Button")), 3.f);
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




