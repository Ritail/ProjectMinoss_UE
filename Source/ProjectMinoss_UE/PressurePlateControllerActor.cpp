// PressurePlateControllerActor.cpp
#include "PressurePlateControllerActor.h"
#include "PressurePlateActor.h"
#include "PuzzleZoneSubsystem.h"

APressurePlateControllerActor::APressurePlateControllerActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void APressurePlateControllerActor::BeginPlay()
{
	Super::BeginPlay();

	for (APressurePlateActor* Plate : Plates)
	{
		if (Plate)
		{
			Plate->OnStateChanged.AddUObject(this, &APressurePlateControllerActor::CheckPlates);
		}
	}

	// Une plaque peut déjà être enfoncée au lancement (caisse posée dessus dans le niveau)
	CheckPlates();
}

bool APressurePlateControllerActor::IsSolved() const
{
	const UPuzzleZoneSubsystem* Zones = GetWorld() ? GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>() : nullptr;
	return Zones && ZoneId.IsValid() && Zones->IsZoneCompleted(ZoneId);
}

void APressurePlateControllerActor::CheckPlates()
{
	// L'état "terminé" vit dans le sous-système de zones (et donc dans la sauvegarde) :
	// une fois la zone complétée, plus rien à faire, même si une plaque remonte.
	if (!ZoneId.IsValid() || Plates.Num() == 0 || IsSolved())
	{
		return;
	}

	for (const APressurePlateActor* Plate : Plates)
	{
		if (!Plate || !Plate->IsPressed())
		{
			return;
		}
	}

	if (UPuzzleZoneSubsystem* Zones = GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>())
	{
		Zones->MarkZoneCompleted(ZoneId);
	}
}
