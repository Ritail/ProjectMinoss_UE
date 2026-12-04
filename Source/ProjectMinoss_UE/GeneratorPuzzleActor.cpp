// Fill out your copyright notice in the Description page of Project Settings.

#include "GeneratorPuzzleActor.h"

#include "SkillCheckWidget.h"
#include "PuzzleZoneSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AISense_Hearing.h"
#include "TimerManager.h"

AGeneratorPuzzleActor::AGeneratorPuzzleActor()
{
	// Le Tick n'est activé que pendant la réparation
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// Dans le Blueprint : vérifier que le Mesh répond "Block" au canal Interaction,
	// sinon le trace du joueur ne le trouvera pas.
}

void AGeneratorPuzzleActor::BeginPlay()
{
	Super::BeginPlay();
	SpeedMultiplier = 1.f;
}

void AGeneratorPuzzleActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Si le générateur disparaît pendant une réparation, on libère le joueur
	StopRepair();
	Super::EndPlay(EndPlayReason);
}

// ============================================================
// IInteractable
// ============================================================

void AGeneratorPuzzleActor::Interact_Implementation(AActor* InteractingActor)
{
	StartRepair(InteractingActor);
}

void AGeneratorPuzzleActor::StopInteract_Implementation(AActor* InteractingActor)
{
	if (!bRepairing || InteractingActor != Repairer.Get())
	{
		return;
	}

	// Empêche de lâcher la touche pour esquiver un skill check
	if (bSkillCheckActive && bReleaseDuringSkillCheckFails)
	{
		ResolveSkillCheck(false);
	}

	StopRepair();
}

FText AGeneratorPuzzleActor::GetInteractionText_Implementation() const
{
	if (IsRepaired())
	{
		return NSLOCTEXT("Generator", "Repaired", "Générateur réparé");
	}

	return FText::Format(
		NSLOCTEXT("Generator", "Repair", "Réparer le générateur ({0}%)"),
		FText::AsNumber(FMath::FloorToInt(Progress * 100.f)));
}

// ============================================================
// Réparation
// ============================================================

void AGeneratorPuzzleActor::StartRepair(AActor* InRepairer)
{
	if (!InRepairer || bRepairing || IsRepaired())
	{
		return;
	}

	bRepairing = true;
	Repairer = InRepairer;

	SetActorTickEnabled(true);
	ShowWidget();
	ScheduleNextSkillCheck();
}

void AGeneratorPuzzleActor::StopRepair()
{
	if (!bRepairing)
	{
		return;
	}

	bRepairing = false;
	bSkillCheckActive = false;

	GetWorldTimerManager().ClearTimer(SkillCheckTimer);
	SetActorTickEnabled(false);
	HideWidget();
	Repairer.Reset();

	// Le joueur écoute cet event pour récupérer ses mouvements
	OnRepairStopped.Broadcast(this);
}

void AGeneratorPuzzleActor::CompleteRepair()
{
	Progress = 1.f;
	
	UGameplayStatics::PlaySoundAtLocation(this, SkillCheckWarningSound, GetActorLocation());
	UAISense_Hearing::ReportNoiseEvent(this,this->GetTransform().GetLocation(),1,this,0);
	
	StopRepair();
	OnRepaired.Broadcast();

	// Puzzle terminé : la zone est complétée pour de bon
	if (ZoneId.IsValid())
	{
		if (UPuzzleZoneSubsystem* Zones = GetWorld()->GetSubsystem<UPuzzleZoneSubsystem>())
		{
			Zones->MarkZoneCompleted(ZoneId);
		}
	}
}

void AGeneratorPuzzleActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Sécurité : le réparateur a été détruit
	if (!bRepairing || !Repairer.IsValid())
	{
		StopRepair();
		return;
	}

	Progress = FMath::Min(1.f, Progress + (DeltaTime / RepairDuration) * SpeedMultiplier);

	if (bSkillCheckActive)
	{
		CursorPosition += CursorSpeed * DeltaTime;
		if (CursorPosition >= 1.f)
		{
			// Le curseur a dépassé la barre sans appui : échec
			ResolveSkillCheck(false);
		}
	}

	if (IsRepaired())
	{
		CompleteRepair();
	}
}

// ============================================================
// Skill check
// ============================================================

void AGeneratorPuzzleActor::ScheduleNextSkillCheck()
{
	const float MinDelay = FMath::Min(SkillCheckMinDelay, SkillCheckMaxDelay);
	const float MaxDelay = FMath::Max(SkillCheckMinDelay, SkillCheckMaxDelay);

	GetWorldTimerManager().SetTimer(
		SkillCheckTimer, this, &AGeneratorPuzzleActor::StartSkillCheck,
		FMath::FRandRange(MinDelay, MaxDelay), false);
}

void AGeneratorPuzzleActor::StartSkillCheck()
{
	if (!bRepairing)
	{
		return;
	}

	CursorPosition = 0.f;

	const float MaxStart = FMath::Max(ZoneMinStart, ZoneMaxEnd - SuccessZoneSize);
	ZoneStart = FMath::FRandRange(ZoneMinStart, MaxStart);

	bSkillCheckActive = true;
	CursorSpeed =  FMath::FRandRange(MinCursorSpeed, MaxCursorSpeed);

	if (SkillCheckWarningSound)
	{
		UGameplayStatics::PlaySound2D(this, SkillCheckWarningSound);
	}
}

void AGeneratorPuzzleActor::SubmitSkillCheck(AActor* Submitter)
{
	if (!bSkillCheckActive || Submitter != Repairer.Get())
	{
		return;
	}

	const bool bSuccess = CursorPosition >= ZoneStart
		&& CursorPosition <= ZoneStart + SuccessZoneSize;

	ResolveSkillCheck(bSuccess);
}

void AGeneratorPuzzleActor::ResolveSkillCheck(bool bSuccess)
{
	if (!bSkillCheckActive)
	{
		return;
	}
	bSkillCheckActive = false;

	if (bSuccess)
	{
		SpeedMultiplier = FMath::Min(SpeedMultiplier + BonusPerSuccess, MaxSpeedMultiplier);
	}
	else
	{
		ApplyFailure();
	}

	if (ActiveWidget)
	{
		ActiveWidget->OnSkillCheckResult(bSuccess);
	}
	OnSkillCheckResolved.Broadcast(bSuccess);

	if (bRepairing && !IsRepaired())
	{
		ScheduleNextSkillCheck();
	}
}

void AGeneratorPuzzleActor::ApplyFailure()
{
	Progress = FMath::Max(0.f, Progress - FailProgressPenalty);

	// Bruit audible par le joueur
	if (FailSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FailSound, GetActorLocation());
		UAISense_Hearing::ReportNoiseEvent(this,this->GetTransform().GetLocation(),1,this,0);
	}

	// Bruit "gameplay" pour l'IA (AIPerceptionComponent + AISenseConfig_Hearing)
	UAISense_Hearing::ReportNoiseEvent(
		this, GetActorLocation(), FailNoiseLoudness, Repairer.Get(), FailNoiseRange);
}

// ============================================================
// Widget
// ============================================================

void AGeneratorPuzzleActor::ShowWidget()
{
	if (!SkillCheckWidgetClass || ActiveWidget)
	{
		return;
	}
	
	const APawn* Pawn = Cast<APawn>(Repairer.Get());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	
	ActiveWidget = CreateWidget<USkillCheckWidget>(PC, SkillCheckWidgetClass);
	if (ActiveWidget)
	{
		ActiveWidget->SetGenerator(this);
		ActiveWidget->AddToViewport();
	}
}

void AGeneratorPuzzleActor::HideWidget()
{
	if (ActiveWidget)
	{
		ActiveWidget->RemoveFromParent();
		ActiveWidget = nullptr;
	}
}
