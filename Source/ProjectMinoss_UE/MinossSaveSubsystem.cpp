// MinossSaveSubsystem.cpp
#include "MinossSaveSubsystem.h"
#include "SaveableActor.h"
#include "PuzzleZoneSubsystem.h"
#include "InventoryActorComponent.h"
#include "LoanGameStateBase.h"
#include "HealthComponent.h"
#include "EnemyGameSettings.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/PrimitiveComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace MinossSave
{
	/** Reserved slot that lists the other slots. */
	static const TCHAR* IndexSlotName = TEXT("MinossSaveIndex");
	static constexpr int32 UserIndex = 0;

	bool IsSaveable(const AActor* Actor)
	{
		return Actor && Actor->GetClass()->ImplementsInterface(USaveableActor::StaticClass());
	}

	/** Writes only the properties flagged SaveGame. */
	void WriteSaveGameProperties(UObject* Object, TArray<uint8>& OutBytes)
	{
		FMemoryWriter MemWriter(OutBytes, /*bIsPersistent=*/true);
		FObjectAndNameAsStringProxyArchive Ar(MemWriter, /*bInLoadIfFindFails=*/true);
		Ar.ArIsSaveGame = true;
		Ar.ArNoDelta = true;   // write values even when they equal the defaults
		Object->Serialize(Ar);
	}

	void ReadSaveGameProperties(UObject* Object, const TArray<uint8>& InBytes)
	{
		FMemoryReader MemReader(InBytes, /*bIsPersistent=*/true);
		FObjectAndNameAsStringProxyArchive Ar(MemReader, /*bInLoadIfFindFails=*/true);
		Ar.ArIsSaveGame = true;
		Ar.ArNoDelta = true;
		Object->Serialize(Ar);
	}

	FString GetLevelPath(const UWorld* World)
	{
		// PIE worlds are named UEDPIE_0_Lvl_Main; the save must store the real package.
		return UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	}
}

// --- Lifetime ---

void UMinossSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(
		this, &UMinossSaveSubsystem::HandleWorldBeginTearDown);
}

void UMinossSaveSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	Super::Deinitialize();
}

UMinossSaveSubsystem* UMinossSaveSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMinossSaveSubsystem>() : nullptr;
}

// --- Level start / end ---

void UMinossSaveSubsystem::OnGameplayWorldStarted(UWorld* World)
{
	if (!World) return;

	GameplayWorld = World;
	bSuppressExitSave = false;
	PlacedSaveables.Reset();
	DestroyedActors.Reset();

	// Everything that exists now was placed in the level (StartPlay runs before anything is spawned
	// by gameplay). Only these can be matched by name when the level is opened again.
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (MinossSave::IsSaveable(Actor))
		{
			PlacedSaveables.Add(Actor->GetFName());
			Actor->OnDestroyed.AddUniqueDynamic(this, &UMinossSaveSubsystem::HandleSaveableActorDestroyed);
		}
	}

	if (UPuzzleZoneSubsystem* Zones = World->GetSubsystem<UPuzzleZoneSubsystem>())
	{
		Zones->OnZoneCompleted.AddUniqueDynamic(this, &UMinossSaveSubsystem::HandleZoneCompleted);
	}

	if (UMinossSaveGame* Save = PendingLoad)
	{
		PendingLoad = nullptr;

		if (Save->LevelPath != MinossSave::GetLevelPath(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Save] Slot '%s' is for %s but %s was opened. Save not applied."),
				*Save->Info.SlotName, *Save->LevelPath, *MinossSave::GetLevelPath(World));
			return;
		}

		ApplySave(World, *Save);
		OnGameLoaded.Broadcast(CurrentSlot);
	}
}

void UMinossSaveSubsystem::HandleWorldBeginTearDown(UWorld* World)
{
	if (!World || World != GameplayWorld.Get()) return;

	const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
	if (!bSuppressExitSave && Settings && Settings->bSaveOnLevelExit)
	{
		WriteSave(GetCurrentSlot(), CurrentDisplayName);
	}

	GameplayWorld.Reset();
	PlacedSaveables.Reset();
	DestroyedActors.Reset();
}

void UMinossSaveSubsystem::HandleSaveableActorDestroyed(AActor* DestroyedActor)
{
	const UWorld* World = DestroyedActor ? DestroyedActor->GetWorld() : nullptr;
	if (!World || World->bIsTearingDown) return;

	if (PlacedSaveables.Contains(DestroyedActor->GetFName()))
	{
		DestroyedActors.Add(DestroyedActor->GetFName());
	}
}

void UMinossSaveSubsystem::HandleZoneCompleted(FGameplayTag /*ZoneId*/)
{
	if (bApplyingLoad) return;   // restoring zones is not progress

	const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
	UWorld* World = GameplayWorld.Get();
	if (!World || !Settings || !Settings->bAutosaveOnZoneCompleted) return;

	// Next frame: whatever completed the zone (door opening, generator finishing...) has settled.
	World->GetTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateUObject(this, &UMinossSaveSubsystem::Autosave));
}

void UMinossSaveSubsystem::Autosave()
{
	SaveCurrentGame();
}

// --- Saving ---

bool UMinossSaveSubsystem::SaveToSlot(const FString& SlotName, const FString& DisplayName)
{
	return WriteSave(SlotName, DisplayName);
}

bool UMinossSaveSubsystem::SaveCurrentGame()
{
	return WriteSave(GetCurrentSlot(), CurrentDisplayName);
}

bool UMinossSaveSubsystem::WriteSave(const FString& SlotName, const FString& DisplayName)
{
	UWorld* World = GameplayWorld.Get();
	if (!World)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Save] Nothing to save: no gameplay level is running."));
		return false;
	}
	if (SlotName.IsEmpty() || SlotName == MinossSave::IndexSlotName)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Save] Invalid slot name '%s'."), *SlotName);
		return false;
	}
	if (IsPlayerDead(World))
	{
		// Never write a save the player would load straight into death.
		UE_LOG(LogTemp, Log, TEXT("[Save] Skipped: the player is dead."));
		return false;
	}

	UMinossSaveGame* Save = Cast<UMinossSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UMinossSaveGame::StaticClass()));
	if (!Save) return false;

	// --- Slot info ---
	Save->LevelPath = MinossSave::GetLevelPath(World);
	Save->Info.SlotName  = SlotName;
	Save->Info.LevelName = FPackageName::GetShortName(Save->LevelPath);
	Save->Info.Timestamp = FDateTime::Now();

	FString NameToShow = DisplayName;
	if (NameToShow.IsEmpty())
	{
		// Keep the name the slot already had.
		if (const UMinossSaveIndex* Index = LoadOrCreateIndex())
		{
			if (const FMinossSaveSlotInfo* Existing = Index->Slots.FindByPredicate(
				[&SlotName](const FMinossSaveSlotInfo& Info) { return Info.SlotName == SlotName; }))
			{
				NameToShow = Existing->DisplayName;
			}
		}
	}
	Save->Info.DisplayName = NameToShow.IsEmpty() ? SlotName : NameToShow;

	// --- Progress ---
	if (const UPuzzleZoneSubsystem* Zones = World->GetSubsystem<UPuzzleZoneSubsystem>())
	{
		Save->CompletedZones = Zones->GetCompletedZones();
		Save->Info.CompletedZones = Save->CompletedZones.Num();
		Save->Info.TotalZones = Zones->GetTotalZoneCount();
	}
	if (const ALoanGameStateBase* RunState = World->GetGameState<ALoanGameStateBase>())
	{
		Save->bRunFinished = RunState->IsRunFinished();
	}

	// --- Player ---
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		Save->bHasPlayer = true;
		Save->PlayerTransform = Pawn->GetActorTransform();
		if (const AController* Controller = Pawn->GetController())
		{
			Save->ControlRotation = Controller->GetControlRotation();
		}
		if (const UInventoryActorComponent* Inventory = UInventoryActorComponent::FindInventory(Pawn))
		{
			Save->Keys = Inventory->GetKeys();
		}
	}

	// --- Saveable actors ---
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!MinossSave::IsSaveable(Actor) || !PlacedSaveables.Contains(Actor->GetFName())) continue;

		ISaveableActor::Execute_OnBeforeSave(Actor);

		FMinossActorRecord& Record = Save->Actors.Add(Actor->GetFName());
		Record.bHasTransform = ISaveableActor::Execute_ShouldSaveTransform(Actor);
		if (Record.bHasTransform)
		{
			Record.Transform = Actor->GetActorTransform();
		}
		MinossSave::WriteSaveGameProperties(Actor, Record.Data);
	}
	Save->DestroyedActors = DestroyedActors.Array();

	// --- Write ---
	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, MinossSave::UserIndex);
	if (bSaved)
	{
		UpdateIndex(Save->Info, /*bRemove=*/false);
		CurrentSlot = SlotName;
		CurrentDisplayName = Save->Info.DisplayName;
		bCurrentSlotHasSessionSave = true;
		UE_LOG(LogTemp, Log, TEXT("[Save] Saved '%s' (%d actors, %d/%d zones)."),
			*SlotName, Save->Actors.Num(), Save->Info.CompletedZones, Save->Info.TotalZones);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Save] Writing slot '%s' failed."), *SlotName);
	}

	OnGameSaved.Broadcast(SlotName, bSaved);
	return bSaved;
}

// --- Loading ---

bool UMinossSaveSubsystem::LoadFromSlot(const FString& SlotName)
{
	if (SlotName.IsEmpty() || SlotName == MinossSave::IndexSlotName) return false;

	UMinossSaveGame* Save = Cast<UMinossSaveGame>(
		UGameplayStatics::LoadGameFromSlot(SlotName, MinossSave::UserIndex));
	if (!Save)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Save] Slot '%s' not found or not a Minoss save."), *SlotName);
		return false;
	}
	if (Save->SaveVersion != UMinossSaveGame::CurrentVersion)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Save] Slot '%s' is version %d, current is %d. Loading anyway."),
			*SlotName, Save->SaveVersion, UMinossSaveGame::CurrentVersion);
	}

	PendingLoad = Save;
	CurrentSlot = SlotName;
	CurrentDisplayName = Save->Info.DisplayName;
	bCurrentSlotHasSessionSave = true;

	OpenLevelByPath(Save->LevelPath);
	return true;
}

bool UMinossSaveSubsystem::ReloadCurrentGame()
{
	const FString Slot = GetCurrentSlot();
	return bCurrentSlotHasSessionSave && DoesSaveExist(Slot) && LoadFromSlot(Slot);
}

void UMinossSaveSubsystem::StartNewGame(const FString& SlotName, const FString& DisplayName, FName LevelName)
{
	PendingLoad = nullptr;
	SetCurrentSlot(SlotName, DisplayName);
	bCurrentSlotHasSessionSave = false;   // a death before the first save restarts the level, not an old save
	OpenLevelByPath(LevelName.ToString());
}

void UMinossSaveSubsystem::OpenLevelByPath(const FString& LevelPath)
{
	// Leaving on purpose: the level being left must not overwrite the slot on its way out.
	bSuppressExitSave = true;
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*LevelPath));
}

void UMinossSaveSubsystem::ApplySave(UWorld* World, const UMinossSaveGame& Save)
{
	TGuardValue<bool> ApplyingGuard(bApplyingLoad, true);

	TMap<FName, AActor*> ActorsByName;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (MinossSave::IsSaveable(*It))
		{
			ActorsByName.Add(It->GetFName(), *It);
		}
	}

	// 1. Actors that were gone (keys already picked up...).
	for (const FName& Name : Save.DestroyedActors)
	{
		if (AActor* Actor = ActorsByName.FindRef(Name))
		{
			Actor->Destroy();   // HandleSaveableActorDestroyed records it again for the next save
			ActorsByName.Remove(Name);
		}
		DestroyedActors.Add(Name);
	}

	// 2. Transforms first: moving crates fires plate overlaps, which may open or close doors.
	for (const TPair<FName, FMinossActorRecord>& Pair : Save.Actors)
	{
		AActor* Actor = ActorsByName.FindRef(Pair.Key);
		if (!Actor || !Pair.Value.bHasTransform) continue;

		Actor->SetActorTransform(Pair.Value.Transform, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
		{
			if (Root->IsSimulatingPhysics())
			{
				Root->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Root->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
		}
	}

	// 3. Then the saved properties, so they win over anything step 2 triggered.
	for (const TPair<FName, FMinossActorRecord>& Pair : Save.Actors)
	{
		if (AActor* Actor = ActorsByName.FindRef(Pair.Key))
		{
			MinossSave::ReadSaveGameProperties(Actor, Pair.Value.Data);
		}
	}

	// 4. Zones. Broadcasts OnZoneCompleted, so the enemy re-applies Rage if the threshold is met
	//    and patrol skips completed zones. Autosave ignores it while bApplyingLoad is set.
	if (UPuzzleZoneSubsystem* Zones = World->GetSubsystem<UPuzzleZoneSubsystem>())
	{
		for (const FGameplayTag& Zone : Save.CompletedZones)
		{
			Zones->MarkZoneCompleted(Zone);
		}
	}

	// 5. Player.
	if (Save.bHasPlayer)
	{
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			Pawn->SetActorTransform(Save.PlayerTransform, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
			if (AController* Controller = Pawn->GetController())
			{
				Controller->SetControlRotation(Save.ControlRotation);
			}
			if (UInventoryActorComponent* Inventory = UInventoryActorComponent::FindInventory(Pawn))
			{
				Inventory->RestoreKeys(Save.Keys);
			}
		}
	}

	// 6. Run.
	if (ALoanGameStateBase* RunState = World->GetGameState<ALoanGameStateBase>())
	{
		if (Save.bRunFinished)
		{
			RunState->FinishRun();
		}
	}

	// 7. Let each actor snap its visuals to the restored state.
	for (const TPair<FName, FMinossActorRecord>& Pair : Save.Actors)
	{
		if (AActor* Actor = ActorsByName.FindRef(Pair.Key))
		{
			ISaveableActor::Execute_OnAfterLoad(Actor);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Save] Loaded '%s' (%d actors, %d destroyed, %d zones)."),
		*Save.Info.SlotName, Save.Actors.Num(), Save.DestroyedActors.Num(), Save.CompletedZones.Num());
}

// --- Slots ---

FString UMinossSaveSubsystem::GetCurrentSlot() const
{
	if (!CurrentSlot.IsEmpty()) return CurrentSlot;
	const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
	return Settings && !Settings->DefaultSaveSlot.IsEmpty() ? Settings->DefaultSaveSlot : FString(TEXT("Autosave"));
}

void UMinossSaveSubsystem::SetCurrentSlot(const FString& SlotName, const FString& DisplayName)
{
	if (SlotName != CurrentSlot)
	{
		bCurrentSlotHasSessionSave = false;
	}
	CurrentSlot = SlotName;
	CurrentDisplayName = DisplayName;
}

bool UMinossSaveSubsystem::DoesSaveExist(const FString& SlotName) const
{
	return !SlotName.IsEmpty() && SlotName != MinossSave::IndexSlotName
		&& UGameplayStatics::DoesSaveGameExist(SlotName, MinossSave::UserIndex);
}

bool UMinossSaveSubsystem::DeleteSave(const FString& SlotName)
{
	if (SlotName.IsEmpty() || SlotName == MinossSave::IndexSlotName) return false;

	const bool bDeleted = UGameplayStatics::DeleteGameInSlot(SlotName, MinossSave::UserIndex);

	FMinossSaveSlotInfo Info;
	Info.SlotName = SlotName;
	UpdateIndex(Info, /*bRemove=*/true);

	if (GetCurrentSlot() == SlotName)
	{
		CurrentSlot.Reset();
		CurrentDisplayName.Reset();
		bCurrentSlotHasSessionSave = false;
	}
	return bDeleted;
}

TArray<FMinossSaveSlotInfo> UMinossSaveSubsystem::GetSaveSlots()
{
	TArray<FMinossSaveSlotInfo> Result;
	if (const UMinossSaveIndex* Index = LoadOrCreateIndex())
	{
		for (const FMinossSaveSlotInfo& Info : Index->Slots)
		{
			// Drop entries whose file was removed outside the game.
			if (DoesSaveExist(Info.SlotName))
			{
				Result.Add(Info);
			}
		}
	}
	Result.Sort([](const FMinossSaveSlotInfo& A, const FMinossSaveSlotInfo& B) { return A.Timestamp > B.Timestamp; });
	return Result;
}

bool UMinossSaveSubsystem::GetMostRecentSave(FMinossSaveSlotInfo& OutInfo)
{
	const TArray<FMinossSaveSlotInfo> Slots = GetSaveSlots();
	if (Slots.Num() == 0) return false;
	OutInfo = Slots[0];
	return true;
}

UMinossSaveIndex* UMinossSaveSubsystem::LoadOrCreateIndex() const
{
	if (UMinossSaveIndex* Index = Cast<UMinossSaveIndex>(
		UGameplayStatics::LoadGameFromSlot(MinossSave::IndexSlotName, MinossSave::UserIndex)))
	{
		return Index;
	}
	return Cast<UMinossSaveIndex>(UGameplayStatics::CreateSaveGameObject(UMinossSaveIndex::StaticClass()));
}

void UMinossSaveSubsystem::UpdateIndex(const FMinossSaveSlotInfo& Info, bool bRemove)
{
	UMinossSaveIndex* Index = LoadOrCreateIndex();
	if (!Index) return;

	Index->Slots.RemoveAll([&Info](const FMinossSaveSlotInfo& Existing) { return Existing.SlotName == Info.SlotName; });
	if (!bRemove)
	{
		Index->Slots.Add(Info);
	}
	UGameplayStatics::SaveGameToSlot(Index, MinossSave::IndexSlotName, MinossSave::UserIndex);
}

// --- Leaving ---

void UMinossSaveSubsystem::SaveAndOpenLevel(FName LevelName)
{
	SaveCurrentGame();
	PendingLoad = nullptr;
	OpenLevelByPath(LevelName.ToString());
}

void UMinossSaveSubsystem::SaveAndQuitGame()
{
	SaveCurrentGame();
	bSuppressExitSave = true;

	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	UKismetSystemLibrary::QuitGame(World, PC, EQuitPreference::Quit, /*bIgnorePlatformRestrictions=*/false);
}

// --- Helpers ---

bool UMinossSaveSubsystem::IsPlayerDead(UWorld* World) const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
	const UHealthComponent* Health = Pawn ? Pawn->FindComponentByClass<UHealthComponent>() : nullptr;
	return Health && Health->IsDead();
}
