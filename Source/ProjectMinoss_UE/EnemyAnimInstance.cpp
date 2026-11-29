// EnemyAnimInstance.cpp
#include "EnemyAnimInstance.h"
#include "EnemyCharacter.h"
#include "EnemyGameplayTags.h"
#include "EnemyGameSettings.h"
#include "StatusEffectComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

void UEnemyAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    CacheReferences();
}

void UEnemyAnimInstance::CacheReferences()
{
    // In the AnimBP editor preview the owner is a preview actor, not an enemy,
    // so these stay null there and the variables keep their defaults.
    EnemyCharacter = Cast<AEnemyCharacter>(TryGetPawnOwner());
    if (!EnemyCharacter) return;

    MovementComponent = EnemyCharacter->GetCharacterMovement();
    StatusComponent   = EnemyCharacter->GetStatusComponent();
}

void UEnemyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    // Re-try if initialization ran before the pawn was fully set up.
    if (!EnemyCharacter)
    {
        CacheReferences();
        if (!EnemyCharacter) return;
    }

    // --- Locomotion ---
    if (MovementComponent)
    {
        Speed = MovementComponent->Velocity.Size2D();
    }
    bShouldMove = Speed > MoveThreshold;

    // --- Status effects ---
    // Polling HasStatus is a TMap lookup: cheap enough to do every frame,
    // and it can never drift out of sync with the component.
    if (StatusComponent)
    {
        bIsStunned = StatusComponent->HasStatus(EnemyTags::Status_Stunned);
        bIsRaging  = StatusComponent->HasStatus(EnemyTags::Status_Rage);
        bIsBlinded = StatusComponent->HasStatus(EnemyTags::Status_Blinded);
    }
    else
    {
        bIsStunned = bIsRaging = bIsBlinded = false;
    }

    UpdateGait();
    UpdateTurn(DeltaSeconds);
}

void UEnemyAnimInstance::UpdateTurn(float DeltaSeconds)
{
    const float Yaw = EnemyCharacter->GetActorRotation().Yaw;

    float TargetTurn = 0.f;
    if (bHasLastYaw && DeltaSeconds > KINDA_SMALL_NUMBER && !bIsStunned)
    {
        // Shortest signed angle, so crossing 180/-180 does not look like a full spin.
        const float DeltaYaw = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);

        if (FMath::Abs(DeltaYaw) <= TurnSnapIgnoreDegrees)
        {
            const float TurnRate   = DeltaYaw / DeltaSeconds;   // deg/s, positive = right
            const float Normalized = TurnRate / MaxTurnRate;
            float Strength = FMath::Clamp(FMath::Abs(Normalized), 0.f, 1.f);

            if (Strength < TurnDeadZone)
            {
                Strength = 0.f;
            }
            else if (bDebugExaggerateTurn)
            {
                Strength = 1.f;
            }
            else
            {
                // Response curve: exponent < 1 lifts slow turns toward full strength.
                Strength = FMath::Pow(Strength, TurnResponseExponent);
            }

            TargetTurn = FMath::Sign(Normalized) * Strength;
        }
    }

    LastYaw = Yaw;
    bHasLastYaw = true;

    // Smooth it so per-frame jitter and short snaps don't flicker the legs.
    TurnBlend = (TurnSmoothingSpeed > 0.f)
        ? FMath::FInterpTo(TurnBlend, TargetTurn, DeltaSeconds, TurnSmoothingSpeed)
        : TargetTurn;

    // Speed the legs up while turning in place, so the steps are easy to see.
    // Runs after UpdateGait, so it multiplies the play rate computed there.
    const float BoostMax = bDebugExaggerateTurn ? FMath::Max(TurnPlayRateBoost, 1.f) * 2.f : TurnPlayRateBoost;
    const float InPlace  = 1.f - FMath::Clamp(GaitBlend, 0.f, 1.f);   // 1 standing, 0 walking
    LocomotionPlayRate  *= FMath::Lerp(1.f, BoostMax, FMath::Abs(TurnBlend) * InPlace);
}

void UEnemyAnimInstance::UpdateGait()
{
    const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
    const float WalkSpeed  = Settings ? Settings->EnemyMoveSpeedWalk  : 200.f;
    const float ChaseSpeed = Settings ? Settings->EnemyMoveSpeedChase : 500.f;
    const float RageMult   = (Settings && bIsRaging) ? Settings->RageSpeedMultiplier : 1.f;

    // Guard against bad settings (zero or chase <= walk) so we never divide by zero.
    if (WalkSpeed <= KINDA_SMALL_NUMBER || ChaseSpeed <= WalkSpeed)
    {
        GaitBlend = bShouldMove ? 1.f : 0.f;
        LocomotionPlayRate = 1.f;
        return;
    }

    // Undo the rage multiplier: this is the speed the gait "would" have without rage.
    const float BaseSpeed = Speed / FMath::Max(RageMult, 1.f);

    // Piecewise mapping: [0, Walk] -> [0, 1], [Walk, Chase] -> [1, 2], clamped at 2.
    if (BaseSpeed <= WalkSpeed)
    {
        GaitBlend = BaseSpeed / WalkSpeed;
    }
    else
    {
        GaitBlend = 1.f + FMath::Min((BaseSpeed - WalkSpeed) / (ChaseSpeed - WalkSpeed), 1.f);
    }

    // Rage speeds the animation up, but only once moving (an idle stays at normal rate).
    const float MoveAlpha = FMath::Clamp(GaitBlend, 0.f, 1.f);
    float Rate = FMath::Lerp(1.f, RageMult, MoveAlpha);

    // Faster than chase speed for any other reason: speed the run up to match.
    if (BaseSpeed > ChaseSpeed)
    {
        Rate *= BaseSpeed / ChaseSpeed;
    }
    LocomotionPlayRate = Rate;
}
