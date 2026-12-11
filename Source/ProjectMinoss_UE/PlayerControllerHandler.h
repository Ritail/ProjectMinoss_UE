// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputMappingContext.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerState.h"
#include "InputAction.h"
#include "HUDWidget.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "PlayerControllerHandler.generated.h"
class UHUDWidget;

/**
 * 
 */
UCLASS()
class PROJECTMINOSS_UE_API APlayerControllerHandler : public APlayerController
{
	GENERATED_BODY()
	
protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	// Pas de corps en C++ : il est implémenté dans le graph Blueprint
	UFUNCTION(BlueprintImplementableEvent, Category="Pause")
	void OnPauseChanged(bool bIsPaused);
	
	// Le même pour tous les joueurs : réglé une fois dans le Blueprint
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	TObjectPtr<UInputAction> RestartAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;
	
	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UHUDWidget> HUDWidgetClass;

	UPROPERTY()
	TObjectPtr<UHUDWidget> HUDWidget;
public:
	APlayerControllerHandler();
	UFUNCTION(BlueprintCallable,Category= "Pause")
	void PauseSetup();
	void ShowHUDMessage(const FText& Message, float Duration = 3.f);
	
private: 
	UFUNCTION()
	void HandleKeyAdded(FGameplayTag KeyTag);
	
	UFUNCTION()
	void HandleKeyUsed(FGameplayTag KeyTag);
};
