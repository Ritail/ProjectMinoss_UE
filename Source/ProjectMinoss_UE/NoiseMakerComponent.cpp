// NoiseMakerComponent.cpp
#include "NoiseMakerComponent.h"
#include "EnemyGameSettings.h"
#include "EnemyAIController.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AISense_Hearing.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<bool> CVarDebugForcedNoise(
	TEXT("ai.Noise.DebugForced"), false,
	TEXT("Draw a marker where forced (scripted) noises are sent to the enemies."));

UNoiseMakerComponent::UNoiseMakerComponent()
{
	// Tick only drives scrape detection. It is coarse and turned off when not needed.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UNoiseMakerComponent::BeginPlay()
{
	Super::BeginPlay();

	Body = Cast<UPrimitiveComponent>(GetOwner() ? GetOwner()->GetRootComponent() : nullptr);

	if (UPrimitiveComponent* B = Body.Get())
	{
		// "Simulation Generates Hit Events" must be on, or OnComponentHit never fires for physics.
		B->SetNotifyRigidBodyCollision(true);
		B->OnComponentHit.AddUniqueDynamic(this, &UNoiseMakerComponent::HandleHit);
	}
	else if (bNoiseOnImpact || bNoiseOnScrape)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("NoiseMakerComponent on %s: root is not a primitive, so impact/scrape noise is off. Manual noise still works."),
			*GetNameSafe(GetOwner()));
	}

	SetComponentTickEnabled(bNoiseOnScrape && Body.IsValid());
}

void UNoiseMakerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPrimitiveComponent* B = Body.Get())
	{
		B->OnComponentHit.RemoveDynamic(this, &UNoiseMakerComponent::HandleHit);
	}
	Super::EndPlay(EndPlayReason);
}

// --- Public API ---

void UNoiseMakerComponent::MakeNoiseHere(float Loudness, USoundBase* Sound)
{
	if (AActor* Owner = GetOwner())
	{
		MakeNoiseAt(Owner->GetActorLocation(), Loudness, Sound);
	}
}

void UNoiseMakerComponent::MakeNoiseAt(FVector Location, float Loudness, USoundBase* Sound)
{
	Emit(Location, Loudness, Sound, 1.f);
}

int32 UNoiseMakerComponent::ForceNoiseOnAllEnemies(UObject* WorldContextObject, FVector Location,
                                                  EForcedNoiseMode Mode, USoundBase* Sound)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World) return 0;

	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}

	int32 Count = 0;
	for (TActorIterator<AEnemyAIController> It(World); It; ++It)
	{
		It->HearForcedNoise(Location, Mode);
		++Count;
	}

	// Always logged: forced noises are rare and scripted, so the trace is worth having
	UE_LOG(LogTemp, Log, TEXT("[Noise] Forced noise (%s) from %s at %s -> %d enemy controller(s)"),
		Mode == EForcedNoiseMode::Summon ? TEXT("Summon") : TEXT("Investigate"),
		*GetNameSafe(WorldContextObject), *Location.ToCompactString(), Count);
	if (Count == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Noise] No AEnemyAIController in the world: nobody heard the forced noise."));
	}

#if ENABLE_DRAW_DEBUG
	if (CVarDebugForcedNoise.GetValueOnGameThread())
	{
	DrawDebugSphere(World, Location, 60.f, 12, FColor::Magenta, false, 3.f);
	DrawDebugString(World, Location + FVector(0, 0, 80),
		Mode == EForcedNoiseMode::Summon ? TEXT("FORCED NOISE (Summon)") : TEXT("FORCED NOISE"),
		nullptr, FColor::Magenta, 3.f);
	}
#endif

	return Count;
}

int32 UNoiseMakerComponent::ForceNoiseHere(EForcedNoiseMode Mode, USoundBase* Sound)
{
	AActor* Owner = GetOwner();
	return Owner ? ForceNoiseOnAllEnemies(this, Owner->GetActorLocation(), Mode, Sound) : 0;
}

void UNoiseMakerComponent::SetLastHandler(AActor* Handler)
{
	if (!Handler || !GetWorld()) return;
	LastHandler     = Handler;
	LastHandlerTime = GetWorld()->GetTimeSeconds();
}

AActor* UNoiseMakerComponent::GetNoiseInstigator() const
{
	if (Attribution == ENoiseAttribution::LastHandler && LastHandler.IsValid() && GetWorld())
	{
		if (GetWorld()->GetTimeSeconds() - LastHandlerTime <= HandlerMemorySeconds)
		{
			return LastHandler.Get();
		}
	}
	// Never report a null instigator: the perception system keys stimuli by source actor.
	return GetOwner();
}

// --- Impact ---

void UNoiseMakerComponent::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                     UPrimitiveComponent* /*OtherComp*/, FVector NormalImpulse,
                                     const FHitResult& Hit)
{
	UWorld* World = GetWorld();
	if (!World || !HitComponent) return;

	const double Now = World->GetTimeSeconds();
	LastContactTime = Now;

	// A player walking into the object counts as handling it (kicked bottle, shoved box).
	if (const APawn* Pawn = Cast<APawn>(OtherActor))
	{
		if (Pawn->IsPlayerControlled())
		{
			SetLastHandler(OtherActor);
		}
	}

	if (!bNoiseOnImpact || !HitComponent->IsSimulatingPhysics()) return;

	// Impulse / mass = change in speed. Same thresholds work for any mass.
	const float Mass = HitComponent->GetMass();
	if (Mass <= KINDA_SMALL_NUMBER) return;
	const float DeltaSpeed = NormalImpulse.Size() / Mass;

	if (DeltaSpeed < MinImpactSpeed) return;   // resting contact, gentle nudge

	const float Alpha = FMath::GetMappedRangeValueClamped(
		FVector2D(MinImpactSpeed, FMath::Max(LoudImpactSpeed, MinImpactSpeed + 1.f)),
		FVector2D(0.f, 1.f), DeltaSpeed);

	const float Loudness = FMath::Lerp(QuietImpactLoudness, LoudImpactLoudness, Alpha);
	const float Volume   = FMath::Lerp(0.2f, 1.f, Alpha);
	const FVector Where  = Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : HitComponent->GetComponentLocation();

	Emit(Where, Loudness, ImpactSound, Volume);
}

// --- Scrape ---

void UNoiseMakerComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                         FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UPrimitiveComponent* B = Body.Get();
	UWorld* World = GetWorld();
	if (!bNoiseOnScrape || !B || !World || !B->IsSimulatingPhysics()) return;

	const float Speed2D = B->GetPhysicsLinearVelocity().Size2D();
	if (Speed2D < MinScrapeSpeed) return;

	const double Now = World->GetTimeSeconds();
	if (Now - LastScrapeTime < ScrapeInterval) return;

	// Moving fast but in the air (thrown) is not a scrape.
	if (!IsTouchingSurface(*B, Now)) return;

	LastScrapeTime = Now;
	const float Volume = FMath::GetMappedRangeValueClamped(
		FVector2D(MinScrapeSpeed, MinScrapeSpeed * 4.f), FVector2D(0.3f, 1.f), Speed2D);

	Emit(B->GetComponentLocation(), ScrapeLoudness, ScrapeSound, Volume);
}

bool UNoiseMakerComponent::IsTouchingSurface(const UPrimitiveComponent& InBody, double Now) const
{
	if (Now - LastContactTime < 0.2) return true;

	// Hit events are not guaranteed every frame for a sliding body, so also probe just below it.
	const FBoxSphereBounds& Bounds = InBody.Bounds;
	const FVector Start = Bounds.Origin;
	const FVector End   = Start - FVector(0.f, 0.f, Bounds.BoxExtent.Z + 5.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(NoiseMakerScrape), false, GetOwner());
	return GetWorld()->LineTraceTestByChannel(Start, End, ECC_Visibility, Params);
}

// --- Emission ---

void UNoiseMakerComponent::Emit(const FVector& Location, float Loudness, USoundBase* Sound, float Volume)
{
	UWorld* World = GetWorld();
	if (!World || Loudness <= 0.f) return;

	const double Now = World->GetTimeSeconds();
	if (Now - LastNoiseTime < NoiseCooldown) return;
	LastNoiseTime = Now;

	// What the player hears.
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Volume);
	}

	// What the enemy hears.
	AActor* NoiseInstigator = GetNoiseInstigator();
	UAISense_Hearing::ReportNoiseEvent(this, Location, Loudness, NoiseInstigator, MaxRange, NoiseTag);

	OnNoiseMade.Broadcast(Location, Loudness, NoiseInstigator);

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
		float Radius = (Settings ? Settings->EnemyHearingRange : 2500.f) * Loudness;
		if (MaxRange > 0.f) Radius = FMath::Min(Radius, MaxRange);

		const FColor Color = (NoiseInstigator == GetOwner()) ? FColor::Cyan : FColor::Orange;
		DrawDebugSphere(World, Location, Radius, 24, Color, false, 1.5f);
		DrawDebugString(World, Location + FVector(0, 0, 30),
			FString::Printf(TEXT("%.2f  %s"), Loudness, *GetNameSafe(NoiseInstigator)), nullptr, Color, 1.5f);
	}
#endif
}
