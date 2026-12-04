// Killable.h
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Killable.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UKillable : public UInterface
{
	GENERATED_BODY()
};

class PROJECTMINOSS_UE_API IKillable
{
	GENERATED_BODY()

	public:
	/** Called by the enemy when it successfully lands a kill on this actor. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Killable")
	void Kill(AActor* Instigator);

	/** Called when the enemy starts its kill sequence (kill montage begins).
	 *  The target should stop moving. Optional: does nothing by default. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Killable")
	void OnKillStarted(AActor* Killer);
	virtual void OnKillStarted_Implementation(AActor* Killer) {}

	/** Called when a started kill does not land (enemy stunned, tree aborted, reset, target out of range).
	 *  The target can move again. Optional: does nothing by default. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Killable")
	void OnKillCancelled(AActor* Killer);
	virtual void OnKillCancelled_Implementation(AActor* Killer) {}
};