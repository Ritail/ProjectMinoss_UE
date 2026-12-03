// NoiseTypes.h
#pragma once

#include "CoreMinimal.h"
#include "NoiseTypes.generated.h"

/** How a forced (scripted) noise affects the enemy. Forced noises ignore distance, walls and hearing range. */
UENUM(BlueprintType)
enum class EForcedNoiseMode : uint8
{
	/** Sets the investigate point. The enemy goes there as soon as Investigate is its best option:
	 *  a chase or a search in progress finishes first. */
	Investigate,

	/** Drops the current chase, search and SoundOverload, then investigates the point right away.
	 *  If the enemy can still see the player, it re-acquires them on the next sight update. */
	Summon
};
