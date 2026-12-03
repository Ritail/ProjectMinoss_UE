// MinossGameMode.cpp
#include "MinossGameMode.h"
#include "EnemyAIController.h"
#include "PuzzleZoneSubsystem.h"
#include "HealthComponent.h"
#include "LoanGameStateBase.h"
#include "PlayerCharacterHandler.h"
#include "PlayerControllerHandler.h"
#include "PlayerStateHandler.h"
#include "MinossSaveSubsystem.h"
#include "EnemyGameSettings.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Logging/StructuredLog.h"

AMinossGameMode::AMinossGameMode()
{
    PrimaryActorTick.bCanEverTick = false;

    // C++ defaults. BP_LoanGameModeBase (or its renamed copy) overrides these with the BP classes.
    DefaultPawnClass      = APlayerCharacterHandler::StaticClass();
    PlayerControllerClass = APlayerControllerHandler::StaticClass();
    PlayerStateClass      = APlayerStateHandler::StaticClass();
    GameStateClass        = ALoanGameStateBase::StaticClass();
}

// --- Startup ---

void AMinossGameMode::StartPlay()
{
    Super::StartPlay();

    // Run (from ALoanGameModeBase).
    if (ALoanGameStateBase* RunState = GetRunState())
    {
        RunState->StartRun();
    }
    else
    {
        UE_LOGFMT(LogTemp, Error, "{0}: Game State Class is not ALoanGameStateBase, the run cannot start.", GetName());
    }

    // Player death (from AEnemyGameMode). SetPlayerDefaults normally did this already;
    // this catches a pawn placed in the level and possessed without going through RestartPlayer.
    if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
    {
        BindPlayerDeath(Pawn);
    }

    // Saves: track this level's saveable actors and apply a save if one is being loaded.
    // Last, so the run, the player and every actor's BeginPlay are already in place.
    if (UMinossSaveSubsystem* Saves = UMinossSaveSubsystem::Get(this))
    {
        Saves->OnGameplayWorldStarted(GetWorld());
    }
}

void AMinossGameMode::SetPlayerDefaults(APawn* PlayerPawn)
{
    Super::SetPlayerDefaults(PlayerPawn);
    BindPlayerDeath(PlayerPawn);
}

void AMinossGameMode::BindPlayerDeath(APawn* PlayerPawn)
{
    if (!PlayerPawn) return;

    // The reset sends the player back where it first started.
    if (!bHasCachedPlayerStart)
    {
        CachedPlayerStartLocation = PlayerPawn->GetActorLocation();
        CachedPlayerStartRotation = PlayerPawn->GetActorRotation();
        bHasCachedPlayerStart = true;
    }

    if (UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>())
    {
        // AddUnique: safe to call from both SetPlayerDefaults and StartPlay.
        Health->OnDied.AddUniqueDynamic(this, &AMinossGameMode::HandlePlayerDied);
    }
    else
    {
        UE_LOGFMT(LogTemp, Warning,
            "AMinossGameMode: player pawn '{0}' has no UHealthComponent, so player death will not "
            "trigger a reset. Add UHealthComponent and implement IKillable::Kill to call Health->Die().",
            PlayerPawn->GetName());
    }
}

void AMinossGameMode::HandlePlayerDied(AActor* /*Killer*/)
{
    // Back to the last save when there is one; otherwise the level resets to its start.
    const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
    if (Settings && Settings->bLoadLastSaveOnDeath)
    {
        if (UMinossSaveSubsystem* Saves = UMinossSaveSubsystem::Get(this))
        {
            if (Saves->ReloadCurrentGame())
            {
                return;   // the level reopens next frame
            }
        }
    }
    ResetGame();
}

// --- Reset ---

void AMinossGameMode::ResetGame()
{
    UWorld* World = GetWorld();
    if (!World) return;

    // Find the single enemy controller (the game has exactly one, per design).
    AEnemyAIController* EnemyAI = nullptr;
    for (TActorIterator<AEnemyAIController> It(World); It; ++It)
    {
        EnemyAI = *It;
        break;
    }

    // Steps 1-6: enemy stop, clear statuses, clear noise, forget perception, clear BB, teleport.
    if (EnemyAI)
    {
        EnemyAI->PrepareForReset();
    }

    // Step 7: player teleport + inventory/world items.
    APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (PlayerPawn && bHasCachedPlayerStart)
    {
        PlayerPawn->SetActorLocation(CachedPlayerStartLocation, /*bSweep=*/false, nullptr,
                                     ETeleportType::TeleportPhysics);
        PlayerPawn->SetActorRotation(CachedPlayerStartRotation, ETeleportType::TeleportPhysics);
    }
    if (PlayerPawn)
    {
        ResetPlayerAndWorld(PlayerPawn);
    }

    // Step 8: zones (fires OnZonesReset internally).
    if (UPuzzleZoneSubsystem* Zones = World->GetSubsystem<UPuzzleZoneSubsystem>())
    {
        Zones->Reset();
    }

    // Step 8b: the run starts over.
    if (bRestartRunOnReset)
    {
        if (ALoanGameStateBase* RunState = GetRunState())
        {
            RunState->StartRun();
        }
    }

    // Step 9: clean BT start (after zones so patrol sees fresh completion state).
    if (EnemyAI)
    {
        EnemyAI->ResumeAfterReset();
    }

    // Step 10: broadcast LAST.
    OnGameReset.Broadcast();
}

void AMinossGameMode::ResetPlayerAndWorld_Implementation(APawn* PlayerPawn)
{
    if (UHealthComponent* Health = PlayerPawn ? PlayerPawn->FindComponentByClass<UHealthComponent>() : nullptr)
    {
        Health->Revive();
    }
}

// --- Run ---

ALoanGameStateBase* AMinossGameMode::GetRunState() const
{
    return GetGameState<ALoanGameStateBase>();
}

void AMinossGameMode::FinishRun()
{
    if (ALoanGameStateBase* RunState = GetRunState())
    {
        RunState->FinishRun();
    }
}

bool AMinossGameMode::IsRunFinished() const
{
    const ALoanGameStateBase* RunState = GetRunState();
    return RunState && RunState->IsRunFinished();
}

// --- Debug ---

void AMinossGameMode::Debug_CompleteZone(FName ZoneTagName)
{
    UPuzzleZoneSubsystem* Zones = GetWorld() ? GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>() : nullptr;
    if (!Zones) return;

    const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(ZoneTagName, /*ErrorIfNotFound=*/false);
    if (!Tag.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("[Debug] Unknown zone tag: %s"), *ZoneTagName.ToString());
        return;
    }

    Zones->MarkZoneCompleted(Tag);
    UE_LOG(LogTemp, Log, TEXT("[Debug] Completed zone %s. Completed: %d / %d"),
        *ZoneTagName.ToString(), Zones->GetCompletedCount(), Zones->GetTotalZoneCount());
}
