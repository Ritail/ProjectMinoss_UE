// EnemyAnimInstance.h
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "EnemyAnimInstance.generated.h"

class AEnemyCharacter;
class UCharacterMovementComponent;
class UStatusEffectComponent;

/**
 * C++ parent class for the enemy Animation Blueprint.
 *
 * Each frame it copies the values the AnimGraph needs out of the character
 * (speed, status effects) into plain variables. The AnimGraph only reads these
 * variables: it never talks to the AI controller or the Blackboard.
 *
 * Attacks are NOT represented here: they are montages played through the
 * DefaultSlot node, which sits after the state machine in the AnimGraph.
 */
UCLASS()
class PROJECTMINOSS_UE_API UEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	// --- Read-only access for debugging tools (Gameplay Debugger "EnemyAnim" category) ---
	float GetSpeed() const              { return Speed; }
	float GetGaitBlend() const          { return GaitBlend; }
	float GetTurnBlend() const          { return TurnBlend; }
	float GetLocomotionPlayRate() const { return LocomotionPlayRate; }
	bool  IsStunned() const             { return bIsStunned; }
	bool  IsRaging() const              { return bIsRaging; }
	bool  IsBlinded() const             { return bIsBlinded; }
	FName GetDebugStateMachineName() const { return DebugStateMachineName; }
	bool  IsTurnExaggerated() const     { return bDebugExaggerateTurn; }

	protected:
	// --- Locomotion ---

	/** Horizontal speed in cm/s. Drives the locomotion blendspace. */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Locomotion")
	float Speed = 0.f;

	/** True when Speed is above MoveThreshold. Use for Idle <-> Move transitions. */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Locomotion")
	bool bShouldMove = false;

	/** Speeds below this count as standing still (filters tiny drift). */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Locomotion", meta=(ClampMin="0.0"))
	float MoveThreshold = 3.f;

	/**
	 * Unit-less gait value for the locomotion Blend Space (horizontal axis 0..2):
	 *   0 = idle, 1 = walk (EnemyMoveSpeedWalk), 2 = run (EnemyMoveSpeedChase).
	 * Computed from UEnemyGameSettings, so changing speeds in Project Settings
	 * never requires editing the Blend Space. Rage is removed before mapping,
	 * so a raging walk still reads as "walk" here.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Locomotion")
	float GaitBlend = 0.f;

	/**
	 * Play rate for the locomotion Blend Space Player. 1 normally; scales up to
	 * RageSpeedMultiplier while raging (and above 1 if moving faster than chase speed),
	 * so the feet keep up with the extra speed instead of sliding.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Locomotion")
	float LocomotionPlayRate = 1.f;

	// --- Turning (read-only: rotation itself is still driven by code) ---

	/**
	 * How fast the body is turning, for the Blend Space vertical axis:
	 * -1 = turning left at MaxTurnRate or faster, 0 = not turning, +1 = turning right.
	 * Measured from the actor's yaw change each frame, so whatever rotates the
	 * enemy (Look Around task, controller focus) drives it automatically.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Turning")
	float TurnBlend = 0.f;

	/** Turn speed (degrees/second) that maps to a full turn animation (TurnBlend = +/-1). */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="1.0"))
	float MaxTurnRate = 180.f;

	/** How quickly TurnBlend follows the measured turn speed. Higher = snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="0.0"))
	float TurnSmoothingSpeed = 8.f;

	/**
	 * A single-frame yaw change larger than this is treated as a teleport or snap
	 * (e.g. a level reset) and ignored, instead of triggering a turn animation.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="1.0"))
	float TurnSnapIgnoreDegrees = 45.f;

	/**
	 * Turns weaker than this (as a fraction of MaxTurnRate, 0..1) count as no turn.
	 * Stops tiny rotations from making the legs twitch.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="0.0", ClampMax="0.9"))
	float TurnDeadZone = 0.05f;

	/**
	 * Shapes the response curve. 1 = linear. Below 1 boosts slow turns
	 * (0.5 turns a 0.25 turn into 0.5), so the turn animation shows up sooner and stronger.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="0.1", ClampMax="2.0"))
	float TurnResponseExponent = 1.f;

	/**
	 * Extra play rate at a full turn while standing still (1 = no change, 2 = legs step twice as fast).
	 * Faded out automatically once the enemy walks or runs.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning", meta=(ClampMin="1.0", ClampMax="4.0"))
	float TurnPlayRateBoost = 1.f;

	/**
	 * DEBUG: any turn above the dead zone plays the turn animation at full strength
	 * and double speed. Use it to confirm the turn animation plays at all, then turn it off.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Turning|Debug")
	bool bDebugExaggerateTurn = false;

	// --- Status effects (mirrored from UStatusEffectComponent) ---

	/** State.Debuff.Stunned is active. Drives the global transition into the Stunned state. */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Status")
	bool bIsStunned = false;

	/** State.Buff.Rage is active. Selects the rage locomotion set (Blend Poses by Bool). */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Status")
	bool bIsRaging = false;

	/** State.Debuff.Blinded is active. Optional: e.g. a groping/blinded additive. */
	UPROPERTY(BlueprintReadOnly, Category="Enemy|Status")
	bool bIsBlinded = false;

	// --- Debug ---

	/** Name of the main state machine in the AnimGraph; the Gameplay Debugger shows its active state. */
	UPROPERTY(EditDefaultsOnly, Category="Enemy|Debug")
	FName DebugStateMachineName = TEXT("Ground Locomotion");

	private:
	/** Finds the owning enemy and its components. Safe to call repeatedly. */
	void CacheReferences();

	/** Fills GaitBlend and LocomotionPlayRate from Speed, bIsRaging and the game settings. */
	void UpdateGait();

	/** Fills TurnBlend from the actor's yaw change since last frame. */
	void UpdateTurn(float DeltaSeconds);

	float LastYaw = 0.f;
	bool  bHasLastYaw = false;

	UPROPERTY(Transient)
	TObjectPtr<AEnemyCharacter> EnemyCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> MovementComponent;

	UPROPERTY(Transient)
	TObjectPtr<UStatusEffectComponent> StatusComponent;
};
