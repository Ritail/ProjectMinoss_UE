// PatrolRouteComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PatrolRouteComponent.generated.h"

class APatrolPoint;
class UPuzzleZoneSubsystem;

/**
 * Patrol route made of ordered majors, each with optional minors.
 *
 * Player-aware patrol: when the player is within PlayerAttractRadius of a major's area
 * (the major and its minors), that major becomes the focus and the enemy loops inside
 * that area, starting with the point closest to the player. The focus is kept until the
 * player is further than PlayerReleaseRadius, then the normal route resumes.
 * Focus is evaluated each time a new patrol point is picked, so by default the enemy
 * finishes its current point before being redirected.
 */
UCLASS(ClassGroup=(Enemy), meta=(BlueprintSpawnableComponent))
class PROJECTMINOSS_UE_API UPatrolRouteComponent : public UActorComponent
{
	GENERATED_BODY()

	public:
	UPatrolRouteComponent();

	/** Ordered majors. Minors are discovered via each major's MinorPoints array. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Patrol")
	TArray<TObjectPtr<APatrolPoint>> Majors;

	/** Returns the next non-completed patrol point, or nullptr when all are exhausted. */
	APatrolPoint* GetNextPoint(const UPuzzleZoneSubsystem* Zones);

	void ResetIndex();

	/** Re-evaluates which major area (if any) the player is in. Returns true if the focus changed. */
	bool UpdatePlayerFocus(const UPuzzleZoneSubsystem* Zones);

	/** The major whose area the enemy is looping in because of the player, or null. */
	UFUNCTION(BlueprintPure, Category="Patrol")
	APatrolPoint* GetFocusMajor() const { return FocusMajor; }

	private:
	UPROPERTY(Transient)
	TObjectPtr<APatrolPoint> CurrentMajor;

	UPROPERTY(Transient)
	TObjectPtr<APatrolPoint> CurrentPoint;

	int32 CurrentMajorIdx = INDEX_NONE;
	int32 CurrentMinorIdx = INDEX_NONE;

	APatrolPoint* AdvanceMinor(const UPuzzleZoneSubsystem* Zones);
	APatrolPoint* AdvanceMajor(const UPuzzleZoneSubsystem* Zones);

	// --- Player focus ---

	UPROPERTY(Transient)
	TObjectPtr<APatrolPoint> FocusMajor;

	/** True right after the focus changes: the next pick is the area point closest to the player. */
	bool bFocusJustStarted = false;

	/** Patrollable points of a major's area: its non-completed minors, or the major itself if it has none. */
	void GatherAreaPoints(APatrolPoint* Major, const UPuzzleZoneSubsystem* Zones, TArray<APatrolPoint*>& Out) const;

	/** Squared distance from a location to the closest point of a major's area. MAX_dbl if the area is empty. */
	double AreaDistSq(APatrolPoint* Major, const FVector& Location, const UPuzzleZoneSubsystem* Zones) const;

	/** Next point of the looping focus area. Keeps the normal route indices in sync with it. */
	APatrolPoint* AdvanceFocusLoop(const UPuzzleZoneSubsystem* Zones);

	bool GetPlayerLocation(FVector& Out) const;
};
