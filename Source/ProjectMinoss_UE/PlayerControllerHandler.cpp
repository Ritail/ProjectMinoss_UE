// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerControllerHandler.h"
#include "InventoryActorComponent.h"


APlayerControllerHandler::APlayerControllerHandler()
{
	bShouldPerformFullTickWhenPaused = true;
}

void APlayerControllerHandler::BeginPlay()
{
	Super::BeginPlay();
	
	if (UInventoryActorComponent* Inventory = UInventoryActorComponent::FindInventory(PlayerState))
	{
		Inventory->OnKeyAdded.AddDynamic(this,&APlayerControllerHandler::HandleKeyAdded);
		Inventory->OnKeyUsed.AddDynamic(this,&APlayerControllerHandler::HandleKeyUsed);
	}
	else
	{

		UE_LOGFMT(LogTemp, Warning, "{0} : pas d'inventaire sur le PlayerState", GetName());
	}
	
	if (!IsLocalController())
	{

		return;
	}
	
	if (!DefaultMappingContext)
	{

		UE_LOGFMT(LogTemp, Error, "{0} : DefaultMappingContext non assigné", GetName());
		return;
	}
	
	// Plus besoin de remonter Pawn -> Controller : on EST le controller
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
	ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>
	(GetLocalPlayer()))
	{

		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
	
	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport();
		}
	}
}

void APlayerControllerHandler::HandleKeyAdded(FGameplayTag KeyTag)
{
	ShowHUDMessage(FText::FromString(
	FString::Printf(TEXT("Clé %s ramassée"), *KeyTag.ToString())), 3.f);
}

void APlayerControllerHandler::HandleKeyUsed(FGameplayTag KeyTag)
{
	ShowHUDMessage(FText::FromString(
	FString::Printf(TEXT("Clé %s utilisée !"), *KeyTag.ToString())), 3.f);
}

void APlayerControllerHandler::PauseSetup()
{
	const bool bPaused = !IsPaused();
	SetPause(bPaused);
	OnPauseChanged(bPaused);
}

void APlayerControllerHandler::ShowHUDMessage(const FText& Message, float Duration)
{
	if (HUDWidget)
	{
		HUDWidget->ShowMessage(Message, Duration);
	}
}

void APlayerControllerHandler::SetupInputComponent()
{
	Super::SetupInputComponent();
	
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Input->BindAction(PauseAction,ETriggerEvent::Triggered,this,&APlayerControllerHandler::PauseSetup);
	}
}
