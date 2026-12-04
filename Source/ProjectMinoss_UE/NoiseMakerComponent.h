// NoiseMakerComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NoiseTypes.h"
#include "NoiseMakerComponent.generated.h"

class UPrimitiveComponent;
class USoundBase;

/** Who the enemy believes made the noise. Only matters for SoundOverload, which hunts the source. */
UENUM(BlueprintType)
enum class ENoiseAttribution : uint8
{
	/** The object itself is the source. The enemy investigates the spot but never hunts the player
	 *  because of it. Use for distractions (a thrown bottle). */
	Self,

	/** The last player pawn that held or bumped the object is blamed, if that was recent.
	 *  Otherwise the object itself. Use for clumsiness (knocking over boxes). */
	LastHandler
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnNoiseMade, FVector, Location, float, Loudness, AActor*, NoiseInstigator);

/**
 * Gives any actor the ability to make noise the enemy can hear (AI Perception / Hearing).
 *
 * Three ways to make noise:
 *  - Impact: the physics body is hit hard enough (dropped, thrown, kicked).
 *  - Scrape: the body slides along a surface (boxes being shoved or dragged).
 *  - Manual: call MakeNoiseHere / MakeNoiseAt from C++ or Blueprint (a creaking door, a lever...).
 *
 * Impact and scrape listen to the actor's root component, which must be a primitive.
 * Loudness scales the enemy's hearing range: 1.0 = full range, 0.5 = half the range.
 */
UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent))
class PROJECTMINOSS_UE_API UNoiseMakerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNoiseMakerComponent();

	/** Makes a noise at the owner's location. Sound is optional (played for the player to hear). */
	UFUNCTION(BlueprintCallable, Category="Noise")
	void MakeNoiseHere(float Loudness = 1.f, USoundBase* Sound = nullptr);

	/** Makes a noise at a given world location. Sound is optional. */
	UFUNCTION(BlueprintCallable, Category="Noise")
	void MakeNoiseAt(FVector Location, float Loudness = 1.f, USoundBase* Sound = nullptr);

	/**
	 * Scripted noise: every enemy in the level hears it, whatever the distance or walls.
	 * Skips perception and the noise queue. Use for puzzles and scripted scenes.
	 * Sound is optional and played once at the location. Returns how many enemies were told.
	 */
	UFUNCTION(BlueprintCallable, Category="Noise", meta=(WorldContext="WorldContextObject"))
	static int32 ForceNoiseOnAllEnemies(UObject* WorldContextObject, FVector Location,
		EForcedNoiseMode Mode = EForcedNoiseMode::Investigate, USoundBase* Sound = nullptr);

	/** ForceNoiseOnAllEnemies at this component's owner. */
	UFUNCTION(BlueprintCallable, Category="Noise")
	int32 ForceNoiseHere(EForcedNoiseMode Mode = EForcedNoiseMode::Investigate, USoundBase* Sound = nullptr);

	/** Remembers who touched this object last (grab, release, throw). Used by LastHandler attribution. */
	UFUNCTION(BlueprintCallable, Category="Noise")
	void SetLastHandler(AActor* Handler);

	/** The actor that will be reported as the noise instigator right now. Never null while the owner exists. */
	UFUNCTION(BlueprintPure, Category="Noise")
	AActor* GetNoiseInstigator() const;

	/** Fires every time this component reports a noise to the AI. Handy for VFX, UI or debugging. */
	UPROPERTY(BlueprintAssignable, Category="Noise")
	FOnNoiseMade OnNoiseMade;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

public:
	// Settings are public so an owner can set defaults in its constructor (see ACrateActor).

	// --- General ---

	/** Hard cap on how far the noise carries (cm). 0 = only limited by the enemy's hearing range x loudness. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise", meta=(ClampMin="0", Units="cm"))
	float MaxRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise")
	ENoiseAttribution Attribution = ENoiseAttribution::Self;

	/** How long the last handler stays to blame after letting go or bumping the object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise",
		meta=(ClampMin="0", Units="s", EditCondition="Attribution == ENoiseAttribution::LastHandler", EditConditionHides))
	float HandlerMemorySeconds = 5.f;

	/** Optional tag passed with the noise event (readable from the stimulus). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise")
	FName NoiseTag = NAME_None;

	/** Minimum time between two noises from this object, so one crash with many contacts is one noise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise", meta=(ClampMin="0", Units="s"))
	float NoiseCooldown = 0.25f;

	// --- Impact ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact")
	bool bNoiseOnImpact = true;

	/** Change in speed caused by a hit (cm/s) below which nothing is heard. Mass-independent,
	 *  so the same value works for a bottle and a crate. A body resting on the floor stays near 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact", meta=(ClampMin="0", EditCondition="bNoiseOnImpact"))
	float MinImpactSpeed = 150.f;

	/** Change in speed (cm/s) at which the impact reaches LoudImpactLoudness. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact", meta=(ClampMin="0", EditCondition="bNoiseOnImpact"))
	float LoudImpactSpeed = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact", meta=(ClampMin="0", EditCondition="bNoiseOnImpact"))
	float QuietImpactLoudness = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact", meta=(ClampMin="0", EditCondition="bNoiseOnImpact"))
	float LoudImpactLoudness = 1.f;

	/** Optional. Leave empty if the actor already plays its own impact sound (ACrateActor does). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Impact", meta=(EditCondition="bNoiseOnImpact"))
	TObjectPtr<USoundBase> ImpactSound;

	// --- Scrape ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Scrape")
	bool bNoiseOnScrape = true;

	/** Horizontal speed (cm/s) above which sliding on a surface makes noise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Scrape", meta=(ClampMin="0", EditCondition="bNoiseOnScrape"))
	float MinScrapeSpeed = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Scrape", meta=(ClampMin="0", EditCondition="bNoiseOnScrape"))
	float ScrapeLoudness = 0.35f;

	/** One scrape noise every this many seconds while sliding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Scrape", meta=(ClampMin="0.05", Units="s", EditCondition="bNoiseOnScrape"))
	float ScrapeInterval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Scrape", meta=(EditCondition="bNoiseOnScrape"))
	TObjectPtr<USoundBase> ScrapeSound;

	// --- Debug ---

	/** Draws a sphere showing how far each noise carries (based on EnemyHearingRange x loudness). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Noise|Debug")
	bool bDrawDebug = false;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	               FVector NormalImpulse, const FHitResult& Hit);

	/** Single path to the AI: cooldown, sound, ReportNoiseEvent, delegate, debug. */
	void Emit(const FVector& Location, float Loudness, USoundBase* Sound, float Volume);

	/** True if the body touched something very recently, or has a surface just below it. */
	bool IsTouchingSurface(const UPrimitiveComponent& InBody, double Now) const;

	TWeakObjectPtr<UPrimitiveComponent> Body;
	TWeakObjectPtr<AActor> LastHandler;

	double LastHandlerTime = -1.0e9;
	double LastNoiseTime   = -1.0e9;
	double LastContactTime = -1.0e9;
	double LastScrapeTime  = -1.0e9;
};
