// GameplayDebuggerCategory_EnemyAnim.h
#pragma once

#include "CoreMinimal.h"

#if WITH_GAMEPLAY_DEBUGGER
#include "GameplayDebuggerCategory.h"

class APlayerController;
class AActor;

/**
 * Gameplay Debugger category "EnemyAnim" (press ' in play, then the category's number key).
 * Shows the selected enemy's animation values: active state, montage, gait, turn, play rate, statuses.
 */
class FGameplayDebuggerCategory_EnemyAnim : public FGameplayDebuggerCategory
{
public:
	FGameplayDebuggerCategory_EnemyAnim();

	virtual void CollectData(APlayerController* OwnerPC, AActor* DebugActor) override;
	virtual void DrawData(APlayerController* OwnerPC, FGameplayDebuggerCanvasContext& CanvasContext) override;

	static TSharedRef<FGameplayDebuggerCategory> MakeInstance();

protected:
	/** Collected on the server/authority, replicated to the drawing client. */
	struct FRepData
	{
		bool    bHasEnemyAnim = false;
		FString ActorName;
		FString StateName;
		FString MontageName;
		float   Speed = 0.f;
		float   GaitBlend = 0.f;
		float   TurnBlend = 0.f;
		float   PlayRate = 1.f;
		bool    bStunned = false;
		bool    bRaging = false;
		bool    bBlinded = false;
		bool    bTurnExaggerated = false;

		void Serialize(FArchive& Ar);
	};

	FRepData DataPack;
};
#endif // WITH_GAMEPLAY_DEBUGGER
