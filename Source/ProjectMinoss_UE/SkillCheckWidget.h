// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillCheckWidget.generated.h"

class UWidget;
class UProgressBar;
class AGeneratorPuzzleActor;

/**
 * Affiche la progression du générateur et la barre de skill check.
 * Ne contient AUCUNE logique de jeu : tout est lu depuis AGeneratorPuzzleActor.
 *
 * Hiérarchie attendue dans le Widget Blueprint (noms exacts) :
 *   [Canvas Panel]
 *     ├─ RepairProgressBar   (ProgressBar, optionnel)
 *     └─ SkillCheckPanel     (Size Box, ex. 400 x 30)
 *          └─ Overlay
 *               ├─ Track          (Image, Fill / Fill)   -> fond de la barre
 *               ├─ SuccessZone    (Image, Fill / Fill)   -> zone à viser
 *               └─ CursorMarker   (Image, Left / Fill, largeur ~4 px) -> curseur
 */
UCLASS(Abstract)
class PROJECTMINOSS_UE_API USkillCheckWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGenerator(AGeneratorPuzzleActor* InGenerator);

	/** À implémenter dans le Widget Blueprint pour un feedback (anim flash vert/rouge...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "SkillCheck")
	void OnSkillCheckResult(bool bSuccess);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SkillCheckPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Track;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SuccessZone;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CursorMarker;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> RepairProgressBar;

private:
	TWeakObjectPtr<AGeneratorPuzzleActor> Generator;
};
