// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"
#include "HUDWidget.generated.h"

class UTextBlock;
/**
 * 
 */
UCLASS()
class PROJECTMINOSS_UE_API UHUDWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category="HUD")
	void ShowMessage(const FText& Message, float Duration = 3.f);

protected:
	virtual void NativeConstruct() override;

	// Doit avoir EXACTEMENT ce nom dans le Widget Blueprint
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> MessageText;

private:
	FTimerHandle HideTimer;
	void HideMessage();
};
