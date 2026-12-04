// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "NoiseMakerComponent.h"
#include "GameFramework/Actor.h"
#include "SaveableActor.h"
#include "CrateActor.generated.h"

class UStaticMeshComponent;
class USoundBase;
class UNoiseMakerComponent;

UCLASS()
class PROJECTMINOSS_UE_API ACrateActor : public AActor, public ISaveableActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ACrateActor();
	virtual void OnConstruction(const FTransform& Transform) override;

	// Sauvegarde : la position de la caisse est restaurée (les plaques se remettent à jour seules)
	virtual bool ShouldSaveTransform_Implementation() const override { return true; }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere, Category = "Crate")
	bool bFragile = false;
	// Grisé tant que la caisse n'est pas fragile
	UPROPERTY(EditAnywhere, Category = "Crate", meta = (EditCondition =

	"bFragile", ClampMin = "0"))
	float BreakImpulse = 25000.f;
	// Son d'impact : joué par le composant Noise (le joueur l'entend, l'ennemi aussi)
	UPROPERTY(EditDefaultsOnly, Category = "Crate|Sound")
	TObjectPtr<USoundBase> ImpactSound;
	// En dessous : contact au repos, pas de dégâts ni de casse
	UPROPERTY(EditDefaultsOnly, Category = "Crate|Damage", meta =(ClampMin = "0"))
	float MinImpactImpulse = 3000.f;

	// Bruit entendu par l'ennemi : impacts, glissements quand on la pousse, casse.
	// Seuils, son et attribution se règlent sur ce composant dans le Blueprint.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crate|Sound")
	TObjectPtr<UNoiseMakerComponent> Noise;
	// Utilisé seulement si l'acteur touché a un UHealthComponent (TP 5 bis, Défi 4)

	UPROPERTY(EditDefaultsOnly, Category = "Crate|Damage", meta = (ClampMin = "0"))
	float DamagePerImpulse = 0.001f;

private:

	UFUNCTION()
	void OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const

	FHitResult& Hit);
	
	UPROPERTY(VisibleAnywhere, Category = "Crate")
	TObjectPtr<UStaticMeshComponent> Mesh;
	// Chaque caisse du niveau peut avoir sa propre masse
	UPROPERTY(EditAnywhere, Category = "Crate", meta = (ClampMin = "0.1",Units = "kg"))

	float MassKg = 20.f;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;
};
