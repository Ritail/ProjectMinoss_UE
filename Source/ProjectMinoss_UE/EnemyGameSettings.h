// EnemyGameSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "EnemyGameSettings.generated.h"

UCLASS(config=Game, defaultconfig, BlueprintType, meta=(DisplayName="Enemy Game Settings"))
class PROJECTMINOSS_UE_API UEnemyGameSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UEnemyGameSettings();

    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    static const UEnemyGameSettings* Get() { return GetDefault<UEnemyGameSettings>(); }

    /** Blueprint access to the settings (read-only properties). Thread-safe so it can be used in Anim BP thread-safe update. */
    UFUNCTION(BlueprintPure, Category="Enemy|Settings", meta=(DisplayName="Get Enemy Game Settings", BlueprintThreadSafe))
    static UEnemyGameSettings* GetEnemyGameSettings() { return GetMutableDefault<UEnemyGameSettings>(); }

    // --- Zone configuration (source of truth for total count) ---
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Zones", meta=(Categories="Puzzle"))
    TArray<FGameplayTag> ZoneIds;

    // --- Rage ---
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Rage", meta=(ClampMin="0.0", ClampMax="1.0"))
    float RageThresholdRatio = 0.6667f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Rage", meta=(ClampMin="1.0"))
    float RageSpeedMultiplier = 1.4f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Rage", meta=(ClampMin="1.0"))
    float RageSightMultiplier = 1.3f;

    // --- Noise ---
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Noise", meta=(ClampMin="1"))
    int32 NoiseThreshold = 3;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Noise", meta=(ClampMin="0.1"))
    float NoiseWindowSeconds = 4.f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Noise", meta=(ClampMin="0.1"))
    float NoiseOverloadSeconds = 6.f;

    // --- Player-aware patrol ---

    /** The enemy "senses" which part of the map the player is in and patrols that major's area on loop. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Patrol")
    bool bPlayerAwarePatrol = true;

    /** Player within this distance (cm) of a major or one of its minors: that area becomes the focus. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Patrol", meta=(ClampMin="0", Units="cm", EditCondition="bPlayerAwarePatrol"))
    float PlayerAttractRadius = 1500.f;

    /** The focus is kept until the player is further than this (cm). Keep it above the attract radius. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Patrol", meta=(ClampMin="0", Units="cm", EditCondition="bPlayerAwarePatrol"))
    float PlayerReleaseRadius = 2000.f;

    /** Off: the enemy finishes its current patrol point before heading to the player's area.
     *  On: it re-paths at once when the player enters an area (needs "Observe Blackboard Value" on the patrol Move To). */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Patrol", meta=(EditCondition="bPlayerAwarePatrol"))
    bool bInterruptPatrolForPlayerArea = false;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Patrol", meta=(ClampMin="0.1", Units="s", EditCondition="bPlayerAwarePatrol && bInterruptPatrolForPlayerArea"))
    float PlayerAreaCheckInterval = 0.5f;

    // --- Save ---

    /** Save to the current slot one frame after each puzzle zone is completed. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Save")
    bool bAutosaveOnZoneCompleted = true;

    /** Save to the current slot when a gameplay level is left or the game quits. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Save")
    bool bSaveOnLevelExit = true;

    /** On player death, reload the current slot instead of resetting the level to its start.
     *  Falls back to the reset when the slot has never been saved. */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Save")
    bool bLoadLastSaveOnDeath = true;

    /** Slot used when no game was started or loaded through the menu (e.g. Play in Editor). */
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Save")
    FString DefaultSaveSlot = TEXT("Autosave");

    // --- Baseline enemy stats ---
    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Stats", meta=(ClampMin="0.0"))
    float EnemyMoveSpeedWalk = 200.f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Stats", meta=(ClampMin="0.0"))
    float EnemyMoveSpeedChase = 500.f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Stats", meta=(ClampMin="0.0"))
    float EnemySightRadius = 1500.f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Stats", meta=(ClampMin="0.0"))
    float EnemySightFOVDegrees = 70.f;

    UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category="Stats", meta=(ClampMin="0.0"))
    float EnemyHearingRange = 2500.f;
};
