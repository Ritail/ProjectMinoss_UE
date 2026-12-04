// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "NoiseMakerComponent.h"
#include "NoiseTypes.h"
#include "SaveableActor.h"
#include "GameplayTagContainer.h"
#include "GeneratorPuzzleActor.generated.h"

class UStaticMeshComponent;
class USkillCheckWidget;
class USoundBase;
class AGeneratorPuzzleActor;
class UNoiseMakerComponent;

// Diffusé dès que la réparation s'arrête (relâchement, réparation terminée, générateur détruit...)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGeneratorRepairStopped, AGeneratorPuzzleActor*, Generator);
// Diffusé à la fin de chaque skill check
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGeneratorSkillCheckResolved, bool, bSuccess);
// Diffusé quand le générateur atteint 100 %
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGeneratorRepaired);

/**
 * Générateur façon Dead by Daylight :
 * le joueur maintient la touche d'interaction pour réparer, et des skill checks apparaissent
 * aléatoirement. Réussite = réparation plus rapide. Échec = progression perdue + gros bruit (entendu par l'IA).
 *
 * Le générateur est la seule source de vérité (curseur, zone, résultat).
 * Le widget ne fait qu'afficher ces valeurs.
 */
UCLASS()
class PROJECTMINOSS_UE_API AGeneratorPuzzleActor : public AActor, public IInteractable, public ISaveableActor
{
	GENERATED_BODY()

public:
	AGeneratorPuzzleActor();

	virtual void Tick(float DeltaTime) override;

	// --- IInteractable ---
	virtual void Interact_Implementation(AActor* InteractingActor) override;
	virtual void StopInteract_Implementation(AActor* InteractingActor) override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Le joueur appuie sur la touche de skill check. Ignoré si ce n'est pas le réparateur. */
	UFUNCTION(BlueprintCallable, Category = "Generator")
	void SubmitSkillCheck(AActor* Submitter);

	// --- Lecture (widget, HUD, Blueprint) ---
	UFUNCTION(BlueprintPure, Category = "Generator")
	bool IsRepaired() const { return Progress >= 1.f; }

	UFUNCTION(BlueprintPure, Category = "Generator")
	bool IsBeingRepaired() const { return bRepairing; }

	UFUNCTION(BlueprintPure, Category = "Generator")
	float GetProgressRatio() const { return Progress; }

	UFUNCTION(BlueprintPure, Category = "Generator")
	bool IsSkillCheckActive() const { return bSkillCheckActive; }

	float GetCursorPosition() const { return CursorPosition; }
	float GetZoneStart() const { return ZoneStart; }
	float GetZoneSize() const { return SuccessZoneSize; }

	// --- Événements ---
	UPROPERTY(BlueprintAssignable, Category = "Generator")
	FOnGeneratorRepairStopped OnRepairStopped;

	UPROPERTY(BlueprintAssignable, Category = "Generator")
	FOnGeneratorSkillCheckResolved OnSkillCheckResolved;

	UPROPERTY(BlueprintAssignable, Category = "Generator")
	FOnGeneratorRepaired OnRepaired;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// ---------- Réparation ----------
	/** Temps (s) pour une réparation complète sans aucun bonus. */
	UPROPERTY(EditAnywhere, Category = "Generator|Repair", meta = (ClampMin = "1.0"))
	float RepairDuration = 80.f;

	/** Multiplicateur de vitesse ajouté à chaque skill check réussi (0.1 = +10 %). */
	UPROPERTY(EditAnywhere, Category = "Generator|Repair", meta = (ClampMin = "0.0"))
	float BonusPerSuccess = 0.1f;

	/** Multiplicateur de vitesse maximal. */
	UPROPERTY(EditAnywhere, Category = "Generator|Repair", meta = (ClampMin = "1.0"))
	float MaxSpeedMultiplier = 2.f;

	/** Progression perdue en cas d'échec (0.05 = 5 %). */
	UPROPERTY(EditAnywhere, Category = "Generator|Repair", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FailProgressPenalty = 0.05f;

	// ---------- Skill check ----------
	/** Vitesse minimal du curseur, en "barres par seconde" (1 = traverse la barre en 1 s). */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.1"))
	float MinCursorSpeed = .9f;
	
	/** Vitesse maximal du curseur, en "barres par seconde" (1 = traverse la barre en 1 s). */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.1"))
	float MaxCursorSpeed = 1.2f;

	/** Largeur de la zone de réussite (fraction de la barre). */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.02", ClampMax = "0.5"))
	float SuccessZoneSize = 0.12f;

	/** La zone ne commence jamais avant ce point (laisse le temps de réagir). */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ZoneMinStart = 0.4f;

	/** La zone ne finit jamais après ce point. */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ZoneMaxEnd = 0.95f;

	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.5"))
	float SkillCheckMinDelay = 3.f;

	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck", meta = (ClampMin = "0.5"))
	float SkillCheckMaxDelay = 8.f;

	/** Lâcher la touche pendant un skill check compte comme un échec (comme dans DbD). */
	UPROPERTY(EditAnywhere, Category = "Generator|SkillCheck")
	bool bReleaseDuringSkillCheckFails = true;

	// ---------- Feedback ----------
	UPROPERTY(EditAnywhere, Category = "Generator|Feedback")
	TSubclassOf<USkillCheckWidget> SkillCheckWidgetClass;

	/** Petit "ding" joué quand un skill check apparaît. */
	UPROPERTY(EditAnywhere, Category = "Generator|Feedback")
	TObjectPtr<USoundBase> SkillCheckWarningSound;

	/** Le "gros bruit" joué dans le monde en cas d'échec. */
	UPROPERTY(EditAnywhere, Category = "Generator|Feedback")
	TObjectPtr<USoundBase> FailSound;

	/** Un échec fait un bruit global : tous les ennemis l'entendent, où qu'ils soient.
	 *  Investigate : l'ennemi vient au générateur dès qu'il n'a rien de plus urgent (poursuite, recherche).
	 *  Summon : il abandonne tout et vient tout de suite. */
	UPROPERTY(EditAnywhere, Category = "Generator|Feedback")
	EForcedNoiseMode FailNoiseMode = EForcedNoiseMode::Investigate;

	// ---------- Puzzle ----------
	/** Zone complétée quand ce générateur est réparé (Rage, patrouille, sauvegarde). Vide : aucune zone. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Generator|Puzzle", meta = (Categories = "Puzzle"))
	FGameplayTag ZoneId;

private:
	void StartRepair(AActor* InRepairer);
	void StopRepair();
	void CompleteRepair();

	void ScheduleNextSkillCheck();
	void StartSkillCheck();
	void ResolveSkillCheck(bool bSuccess);
	void ApplyFailure();

	void ShowWidget();
	void HideWidget();

	// Sauvegardé : la réparation reprend où elle en était
	UPROPERTY(SaveGame)
	float Progress = 0.f;            // 0..1
	float SpeedMultiplier = 1.f;
	bool bRepairing = false;
	float CursorSpeed = 1.f;

	bool bSkillCheckActive = false;
	float CursorPosition = 0.f;      // 0..1
	float ZoneStart = 0.f;           // 0..1

	TWeakObjectPtr<AActor> Repairer;

	UPROPERTY(Transient)
	TObjectPtr<USkillCheckWidget> ActiveWidget;

	FTimerHandle SkillCheckTimer;
};
