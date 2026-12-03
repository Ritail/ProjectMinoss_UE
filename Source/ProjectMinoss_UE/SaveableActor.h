// SaveableActor.h
// Opt-in interface for actors whose state goes into save files.
//
// What gets saved for an actor that implements it:
//  - every UPROPERTY marked SaveGame (in C++: UPROPERTY(SaveGame); in Blueprint: variable
//    details > Advanced > SaveGame),
//  - its transform, if ShouldSaveTransform returns true (physics props such as crates),
//  - its destruction, if it was placed in the level and destroyed during play (picked-up keys).
// Only actors placed in the level are restored; actors spawned at runtime are not.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveableActor.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class USaveableActor : public UInterface
{
	GENERATED_BODY()
};

class PROJECTMINOSS_UE_API ISaveableActor
{
	GENERATED_BODY()

public:
	/** Called just before the actor is written. Copy runtime-only state into SaveGame properties here. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Save")
	void OnBeforeSave();
	virtual void OnBeforeSave_Implementation() {}

	/** Called after every saved actor has its transform and SaveGame properties back.
	 *  Snap visuals to the restored state here (door angle, button depth...). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Save")
	void OnAfterLoad();
	virtual void OnAfterLoad_Implementation() {}

	/** Return true to save and restore the actor's transform (movable or physics actors). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Save")
	bool ShouldSaveTransform() const;
	virtual bool ShouldSaveTransform_Implementation() const { return false; }
};
