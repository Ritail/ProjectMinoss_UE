// MinossGameMode.h
// The single game mode for the project. Merges the former AEnemyGameMode (enemy, zones,
// death and world reset) and ALoanGameModeBase (player classes, run start).
// Old Blueprints parented to either class are redirected here (see DefaultEngine.ini, [CoreRedirects]).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MinossGameMode.generated.h"

class ALoanGameStateBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGameReset);

UCLASS()
class PROJECTMINOSS_UE_API AMinossGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** Sets the project's classes as defaults: APlayerCharacterHandler, APlayerControllerHandler,
	 *  APlayerStateHandler and ALoanGameStateBase. A Blueprint subclass swaps in the BP versions. */
	AMinossGameMode();

	// --- Reset (enemy side) ---

	/** Full reset of the enemy, the player, zones and the run. Safe to call repeatedly.
	 *  Runs automatically when the player's HealthComponent reports death. */
	UFUNCTION(BlueprintCallable, Category="Game")
	void ResetGame();

	/** Fires exactly once at the end of ResetGame. UI/audio/VFX bind here. */
	UPROPERTY(BlueprintAssignable, Category="Game")
	FOnGameReset OnGameReset;

	/** If true, a reset also restarts the run on the game state (bRunFinished back to false). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Game|Run")
	bool bRestartRunOnReset = true;

	// --- Run (Loan side) ---

	/** Marks the run as finished on the game state (win condition, end of level...). */
	UFUNCTION(BlueprintCallable, Category="Game|Run")
	void FinishRun();

	UFUNCTION(BlueprintPure, Category="Game|Run")
	bool IsRunFinished() const;

	/** Typed access to the game state. Null if GameStateClass is not ALoanGameStateBase. */
	ALoanGameStateBase* GetRunState() const;

	// --- Debug ---

	/** Console: Debug_CompleteZone Puzzle.Generator */
	UFUNCTION(Exec)
	void Debug_CompleteZone(FName ZoneTagName);

protected:
	virtual void StartPlay() override;

	/** Called whenever a player pawn is spawned or restarted: binds its death and remembers its start pose. */
	virtual void SetPlayerDefaults(APawn* PlayerPawn) override;

	/** Called by the player's HealthComponent death delegate. Reloads the last save
	 *  (bLoadLastSaveOnDeath) or, without one, runs ResetGame. */
	UFUNCTION()
	void HandlePlayerDied(AActor* Killer);

	/** Override in a BP subclass to reset inventory / world items. Default: revives the player. */
	UFUNCTION(BlueprintNativeEvent, Category="Game")
	void ResetPlayerAndWorld(APawn* PlayerPawn);
	virtual void ResetPlayerAndWorld_Implementation(APawn* PlayerPawn);

private:
	void BindPlayerDeath(APawn* PlayerPawn);

	UPROPERTY()
	FVector CachedPlayerStartLocation = FVector::ZeroVector;

	UPROPERTY()
	FRotator CachedPlayerStartRotation = FRotator::ZeroRotator;

	bool bHasCachedPlayerStart = false;
};
