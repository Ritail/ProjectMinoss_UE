// EnemyAIController.h
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GameplayTagContainer.h"
#include "Perception/AIPerceptionTypes.h"
#include "StatusEffectComponent.h"
#include "NoiseTypes.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "EnemyAIController.generated.h"

class UBehaviorTree;
class UBlackboardData;
class UBehaviorTreeComponent;
class AEnemyCharacter;
class UNoiseQueueComponent;
class UAnimMontage;

UCLASS()
class PROJECTMINOSS_UE_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

	public:
	AEnemyAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual FGenericTeamId GetGenericTeamId() const override { return TeamId; }

	/** Cached flag, updated by sight stimuli. */
	bool CanSeeTarget() const { return bCanSeeTarget; }

	/** True while the SoundOverload status is active. */
	bool HasSoundOverload() const;

	/** The actor the enemy is currently tracking, or null. Reads the TargetActor key. */
	AActor* GetTargetActor() const;

	/**
	 * True while the enemy is in pursuit: it has a target and either sees it
	 * or is overloaded by noise. Used by the Chase gate and the LKL service.
	 */
	bool IsPursuing() const;

	/** Writes the StateTag key and recalculates movement speed. */
	void SetAIState(FGameplayTag NewState);

	AEnemyCharacter* GetEnemyCharacter() const;

	static constexpr uint8 PlayerTeamId = 1;
	static constexpr uint8 EnemyTeamId  = 2;

	/** GameMode calls this first. */
	void PrepareForReset();

	/** GameMode calls this after player + zones are reset. */
	void ResumeAfterReset();

	/**
	 * A scripted noise this enemy hears wherever it is. Bypasses perception and the noise queue.
	 * The point is protected: ordinary noises cannot move or clear it until the Investigate
	 * branch clears InvestigateLocation (or the game resets).
	 * Usually called through UNoiseMakerComponent::ForceNoiseOnAllEnemies.
	 */
	UFUNCTION(BlueprintCallable, Category="AI|Noise")
	void HearForcedNoise(FVector Location, EForcedNoiseMode Mode = EForcedNoiseMode::Investigate);

	/** True while a forced noise owns InvestigateLocation. */
	UFUNCTION(BlueprintPure, Category="AI|Noise")
	bool HasForcedInvestigation() const { return bForcedInvestigation; }

	protected:
	UPROPERTY(EditDefaultsOnly, Category="AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	UPROPERTY(EditDefaultsOnly, Category="AI")
	TObjectPtr<UBlackboardData> BlackboardAsset;

	UPROPERTY(EditDefaultsOnly, Category="AI")
	FGenericTeamId TeamId = FGenericTeamId(EnemyTeamId);

	private:
	bool bCanSeeTarget = false;
	float BaseSightRadius = 0.f;

	/** Location of the noise being pushed into the queue. Used when an overload has no huntable source. */
	FVector LastHeardNoiseLocation = FVector::ZeroVector;

	/** True for actors implementing IKillable in C++ or in Blueprint (Cast<IKillable> misses the latter). */
	static bool IsKillable(const AActor* Actor);

	/** Nearest walkable navmesh point to a noise. Noise sources often sit inside a mesh that cuts the
	 *  navmesh (generator, crate); aiming at them makes Move To fail at once and the branch loop. */
	FVector ProjectToNavigation(const FVector& Location) const;

	/** Set by HearForcedNoise. Cleared when InvestigateLocation is cleared, whoever clears it. */
	bool bForcedInvestigation = false;

	/** Blackboard observer on InvestigateLocation, to release the forced point once it's done. */
	EBlackboardNotificationResult OnInvestigateKeyChanged(const UBlackboardComponent& BB, FBlackboard::FKey Key);

	/** Optional: redirects a patrolling enemy as soon as the player enters a major's area
	 *  (EnemyGameSettings::bInterruptPatrolForPlayerArea). Otherwise the redirect waits for the next patrol point. */
	FTimerHandle PlayerAreaTimer;
	void CheckPlayerArea();

	UPROPERTY()
	TObjectPtr<UNoiseQueueComponent> NoiseQueueComp;

	void ConfigurePerception();
	void SetSightEnabled(bool bEnabled);
	void RecalculateSightRange();
	void ApplyRageIfThresholdMet();

	/** Single write path for TargetActor. Passing null clears it. */
	void SetTargetActor(AActor* Target);

	void BindPawnDelegates();
	void UnbindPawnDelegates();

	UBehaviorTreeComponent* GetBTComponent() const;

	// --- Rage intro (one-shot montage when Rage is applied) ---

	/** True while the rage montage plays and the behaviour tree is paused for it. */
	bool bRageIntroActive = false;

	/** Pauses the tree, stops movement and plays the character's RageMontage. */
	void PlayRageIntro();

	/** Stops the rage montage early and resumes the tree. Safe to call any time. */
	void CancelRageIntro();

	/** Montage end callback: resumes the tree where it left off. */
	void HandleRageIntroEnded(UAnimMontage* Montage, bool bInterrupted);

	UFUNCTION()
	void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	UFUNCTION()
	void HandleZoneCompleted(FGameplayTag ZoneId);

	void HandleStatusAdded(FGameplayTag Tag, UObject* MyInstigator);
	void HandleStatusRemoved(FGameplayTag Tag, EStatusRemovalReason Reason);
	void HandleNoiseOverload(AActor* MyInstigator);
	void HandleInvestigateLocationChanged(FVector Location, bool bValid);
};
