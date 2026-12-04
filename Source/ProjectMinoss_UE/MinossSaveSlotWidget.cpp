#include "MinossSaveSlotWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "MinossSaveSubsystem.h"

void UMinossSaveSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	LoadButton->OnClicked.AddDynamic(this, &UMinossSaveSlotWidget::HandleClicked);
}

void UMinossSaveSlotWidget::Setup(const FMinossSaveSlotInfo& Info)
{
	SlotName = Info.SlotName;

	SlotText->SetText(FText::FromString(FString::Printf(
		TEXT("%s - %s - %d/%d zones - %s"),
		*Info.DisplayName,
		*Info.LevelName,
		Info.CompletedZones,
		Info.TotalZones,
		*Info.Timestamp.ToString(TEXT("%d/%m/%Y %H:%M")))));

	LoadButton->SetIsEnabled(!SlotName.IsEmpty());
}

void UMinossSaveSlotWidget::HandleClicked()
{
	UMinossSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UMinossSaveSubsystem>();
	if (Saves && !Saves->LoadFromSlot(SlotName))
	{
		UE_LOG(LogTemp, Warning, TEXT("Chargement impossible : %s"), *SlotName);
	}
}