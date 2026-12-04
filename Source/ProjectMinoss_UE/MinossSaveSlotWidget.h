#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MinossSaveGame.h"
#include "MinossSaveSlotWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class PROJECTMINOSS_UE_API UMinossSaveSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Save")
	void Setup(const FMinossSaveSlotInfo& Info);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> LoadButton;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> SlotText;

private:
	UFUNCTION()
	void HandleClicked();

	FString SlotName;
};