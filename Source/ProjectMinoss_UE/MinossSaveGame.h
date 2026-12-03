// MinossSaveGame.h
// Data written to disk. One UMinossSaveGame per named slot, plus one UMinossSaveIndex
// that lists the slots for menus (Unreal cannot enumerate save files on every platform).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "MinossSaveGame.generated.h"

/** Saved state of one level-placed actor that implements ISaveableActor. */
USTRUCT()
struct FMinossActorRecord
{
	GENERATED_BODY()

	UPROPERTY()
	bool bHasTransform = false;

	UPROPERTY()
	FTransform Transform;

	/** The actor's SaveGame properties, serialized. */
	UPROPERTY()
	TArray<uint8> Data;
};

/** What a menu needs to show a slot. */
USTRUCT(BlueprintType)
struct FMinossSaveSlotInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Save")
	FString SlotName;

	UPROPERTY(BlueprintReadOnly, Category="Save")
	FString DisplayName;

	/** Short level name, e.g. Lvl_Main. */
	UPROPERTY(BlueprintReadOnly, Category="Save")
	FString LevelName;

	UPROPERTY(BlueprintReadOnly, Category="Save")
	FDateTime Timestamp;

	UPROPERTY(BlueprintReadOnly, Category="Save")
	int32 CompletedZones = 0;

	UPROPERTY(BlueprintReadOnly, Category="Save")
	int32 TotalZones = 0;
};

UCLASS()
class PROJECTMINOSS_UE_API UMinossSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Bump when the format changes in a way old saves cannot be read with. */
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 SaveVersion = CurrentVersion;

	UPROPERTY()
	FMinossSaveSlotInfo Info;

	/** Long package name of the level, e.g. /Game/Levels/Lvl_Main. */
	UPROPERTY()
	FString LevelPath;

	// --- Player ---

	UPROPERTY()
	bool bHasPlayer = false;

	UPROPERTY()
	FTransform PlayerTransform;

	UPROPERTY()
	FRotator ControlRotation = FRotator::ZeroRotator;

	UPROPERTY()
	FGameplayTagContainer Keys;

	// --- Progress ---

	UPROPERTY()
	TArray<FGameplayTag> CompletedZones;

	UPROPERTY()
	bool bRunFinished = false;

	// --- World ---

	/** Keyed by the actor's name in the level, which is stable between sessions for placed actors. */
	UPROPERTY()
	TMap<FName, FMinossActorRecord> Actors;

	/** Level-placed saveable actors that were destroyed (keys picked up...). */
	UPROPERTY()
	TArray<FName> DestroyedActors;
};

UCLASS()
class PROJECTMINOSS_UE_API UMinossSaveIndex : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FMinossSaveSlotInfo> Slots;
};
