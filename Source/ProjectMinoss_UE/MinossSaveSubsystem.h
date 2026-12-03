// MinossSaveSubsystem.h
// Game-wide save manager. Lives on the game instance, so it survives level changes.
//
// Saves happen:
//  - when the player calls SaveToSlot / SaveCurrentGame (pause menu),
//  - automatically, one frame after a puzzle zone is completed (bAutosaveOnZoneCompleted),
//  - when a gameplay level is left or the game quits (bSaveOnLevelExit).
// Loading always reopens the saved level, then applies the save once the level has started
// (AMinossGameMode::StartPlay calls OnGameplayWorldStarted).
//
// "Current slot": the slot of the game in progress. StartNewGame, LoadFromSlot and SaveToSlot set it.
// Autosaves and exit saves write to it. When nothing set it (playing a level straight from the
// editor), the slot is UEnemyGameSettings::DefaultSaveSlot.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "MinossSaveGame.h"
#include "MinossSaveSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMinossGameSaved, const FString&, SlotName, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMinossGameLoaded, const FString&, SlotName);

UCLASS()
class PROJECTMINOSS_UE_API UMinossSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** C++ shortcut. In Blueprint use the "Get Minoss Save Subsystem" node. */
	static UMinossSaveSubsystem* Get(const UObject* WorldContextObject);

	// --- Saving ---

	/** Saves the current level to a named slot and makes it the current slot.
	 *  DisplayName is what menus show; empty keeps the slot's previous name (or the slot name). */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool SaveToSlot(const FString& SlotName, const FString& DisplayName);

	/** Saves to the current slot. */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool SaveCurrentGame();

	// --- Loading ---

	/** Opens the slot's level and restores the save there. Returns false if the slot does not exist. */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool LoadFromSlot(const FString& SlotName);

	/** Loads the current slot again (used on player death). False unless that slot was saved or
	 *  loaded during this session, so a stale save from an earlier session is never picked up. */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool ReloadCurrentGame();

	/** Starts a fresh game in a level, writing to SlotName from now on (an existing slot of that name
	 *  is overwritten at the first save). */
	UFUNCTION(BlueprintCallable, Category="Save")
	void StartNewGame(const FString& SlotName, const FString& DisplayName, FName LevelName);

	// --- Slots ---

	/** All slots, newest first. For a save/load menu. */
	UFUNCTION(BlueprintCallable, Category="Save")
	TArray<FMinossSaveSlotInfo> GetSaveSlots();

	/** Newest slot, for a "Continue" button. False if there are no saves. */
	UFUNCTION(BlueprintCallable, Category="Save")
	bool GetMostRecentSave(FMinossSaveSlotInfo& OutInfo);

	UFUNCTION(BlueprintPure, Category="Save")
	bool DoesSaveExist(const FString& SlotName) const;

	UFUNCTION(BlueprintCallable, Category="Save")
	bool DeleteSave(const FString& SlotName);

	UFUNCTION(BlueprintPure, Category="Save")
	FString GetCurrentSlot() const;

	/** Changes where autosaves and exit saves go, without saving now. */
	UFUNCTION(BlueprintCallable, Category="Save")
	void SetCurrentSlot(const FString& SlotName, const FString& DisplayName);

	// --- Leaving ---

	/** Saves, then opens another level (e.g. back to the main menu). */
	UFUNCTION(BlueprintCallable, Category="Save")
	void SaveAndOpenLevel(FName LevelName);

	/** Saves, then quits the game. Use this for the pause menu's Quit button. */
	UFUNCTION(BlueprintCallable, Category="Save")
	void SaveAndQuitGame();

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category="Save")
	FOnMinossGameSaved OnGameSaved;

	/** Fires after a save has been applied to the freshly opened level. */
	UPROPERTY(BlueprintAssignable, Category="Save")
	FOnMinossGameLoaded OnGameLoaded;

	/** True while a save is being applied. Gameplay reacting to restored state can check it. */
	UFUNCTION(BlueprintPure, Category="Save")
	bool IsApplyingLoad() const { return bApplyingLoad; }

	/** Called by AMinossGameMode at the end of StartPlay: tracks the level's saveable actors
	 *  and applies a pending load. Levels with another game mode (main menu) are never saved. */
	void OnGameplayWorldStarted(UWorld* World);

private:
	UFUNCTION()
	void HandleZoneCompleted(FGameplayTag ZoneId);

	UFUNCTION()
	void HandleSaveableActorDestroyed(AActor* DestroyedActor);

	void HandleWorldBeginTearDown(UWorld* World);
	void Autosave();

	bool WriteSave(const FString& SlotName, const FString& DisplayName);
	void ApplySave(UWorld* World, const UMinossSaveGame& Save);

	UMinossSaveIndex* LoadOrCreateIndex() const;
	void UpdateIndex(const FMinossSaveSlotInfo& Info, bool bRemove);
	bool IsPlayerDead(UWorld* World) const;
	void OpenLevelByPath(const FString& LevelPath);

	FString CurrentSlot;
	FString CurrentDisplayName;

	/** Save waiting for its level to start. */
	UPROPERTY(Transient)
	TObjectPtr<UMinossSaveGame> PendingLoad;

	/** The running level that uses AMinossGameMode, if any. */
	TWeakObjectPtr<UWorld> GameplayWorld;

	/** Names of the saveable actors placed in the level, and which of them were destroyed. */
	TSet<FName> PlacedSaveables;
	TSet<FName> DestroyedActors;

	bool bApplyingLoad = false;

	/** True once the current slot has been saved or loaded in this session. */
	bool bCurrentSlotHasSessionSave = false;

	/** Set when this subsystem itself leaves the level (load, new game, save-and-leave),
	 *  so the exit save does not overwrite the slot. Reset when the next level starts. */
	bool bSuppressExitSave = false;

	FDelegateHandle TearDownHandle;
};
