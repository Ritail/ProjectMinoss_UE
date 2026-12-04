// PressurePlateControllerActor.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "PressurePlateControllerActor.generated.h"

class APressurePlateActor;

/**
 * Regroupe des plaques de pression en un seul puzzle.
 * Le puzzle est terminé la première fois que toutes les plaques sont enfoncées en même temps.
 * Il reste terminé même si des caisses sont retirées ensuite.
 * Les plaques continuent d'ouvrir et fermer leur propre porte comme avant.
 */
UCLASS()
class PROJECTMINOSS_UE_API APressurePlateControllerActor : public AActor
{
	GENERATED_BODY()

public:
	APressurePlateControllerActor();

	/** Vrai une fois la zone complétée. */
	UFUNCTION(BlueprintPure, Category="Puzzle")
	bool IsSolved() const;

protected:
	virtual void BeginPlay() override;

	/** Les plaques qui doivent être enfoncées ensemble. */
	UPROPERTY(EditInstanceOnly, Category="Puzzle")
	TArray<TObjectPtr<APressurePlateActor>> Plates;

	/** Zone complétée quand toutes les plaques sont enfoncées en même temps. Vide : aucune zone. */
	UPROPERTY(EditInstanceOnly, Category="Puzzle", meta=(Categories="Puzzle"))
	FGameplayTag ZoneId;

private:
	void CheckPlates();
};
