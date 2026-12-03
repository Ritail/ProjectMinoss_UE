// Fill out your copyright notice in the Description page of Project Settings.

#include "SkillCheckWidget.h"

#include "GeneratorPuzzleActor.h"
#include "Components/ProgressBar.h"
#include "Components/Widget.h"

void USkillCheckWidget::SetGenerator(AGeneratorPuzzleActor* InGenerator)
{
	Generator = InGenerator;
}

void USkillCheckWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Le widget ne doit jamais capter la souris ni le focus : le joueur reste en mode Game
	SetVisibility(ESlateVisibility::HitTestInvisible);

	// La zone s'étire depuis son bord gauche (et pas depuis son centre)
	SuccessZone->SetRenderTransformPivot(FVector2D(0.f, 0.5f));

	SkillCheckPanel->SetVisibility(ESlateVisibility::Hidden);
}

void USkillCheckWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const AGeneratorPuzzleActor* Gen = Generator.Get();
	if (!Gen)
	{
		return;
	}

	if (RepairProgressBar)
	{
		RepairProgressBar->SetPercent(Gen->GetProgressRatio());
	}

	const bool bActive = Gen->IsSkillCheckActive();

	// Hidden (et pas Collapsed) : la barre garde sa taille, donc sa géométrie reste valide
	SkillCheckPanel->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (!bActive)
	{
		return;
	}

	const float TrackWidth = Track->GetCachedGeometry().GetLocalSize().X;

	SuccessZone->SetRenderTranslation(FVector2D(Gen->GetZoneStart() * TrackWidth, 0.f));
	SuccessZone->SetRenderScale(FVector2D(Gen->GetZoneSize(), 1.f));

	CursorMarker->SetRenderTranslation(FVector2D(Gen->GetCursorPosition() * TrackWidth, 0.f));
}
