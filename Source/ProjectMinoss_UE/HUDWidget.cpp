// Fill out your copyright notice in the Description page of Project Settings.


#include "HUDWidget.h"

void UHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (MessageText)
	{
		MessageText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UHUDWidget::ShowMessage(const FText& Message, float Duration)
{
	if (!MessageText) return;

	MessageText->SetText(Message);
	MessageText->SetVisibility(ESlateVisibility::HitTestInvisible);

	// Relance le timer si un message est déjà affiché
	GetWorld()->GetTimerManager().SetTimer(
		HideTimer, this, &UHUDWidget::HideMessage, Duration, false);
}

void UHUDWidget::HideMessage()
{
	if (MessageText)
	{
		MessageText->SetVisibility(ESlateVisibility::Collapsed);
	}
}
