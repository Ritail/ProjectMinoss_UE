// GameplayDebuggerCategory_EnemyAnim.cpp
#include "GameplayDebuggerCategory_EnemyAnim.h"

#if WITH_GAMEPLAY_DEBUGGER
#include "EnemyAnimInstance.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"

namespace
{
	/** Text bar for a -1..1 value, e.g. "[-------|===------]". */
	FString MakeSignedBar(float Value, int32 HalfWidth = 10)
	{
		const int32 Filled = FMath::RoundToInt(FMath::Clamp(FMath::Abs(Value), 0.f, 1.f) * HalfWidth);
		FString Left, Right;
		for (int32 i = HalfWidth; i > 0; --i) { Left  += (Value < 0.f && i <= Filled) ? TEXT("=") : TEXT("-"); }
		for (int32 i = 1; i <= HalfWidth; ++i) { Right += (Value > 0.f && i <= Filled) ? TEXT("=") : TEXT("-"); }
		return FString::Printf(TEXT("[%s|%s]"), *Left, *Right);
	}

	const TCHAR* YesNo(bool b) { return b ? TEXT("{green}yes") : TEXT("{grey}no"); }
}

FGameplayDebuggerCategory_EnemyAnim::FGameplayDebuggerCategory_EnemyAnim()
{
	SetDataPackReplication<FRepData>(&DataPack);
}

TSharedRef<FGameplayDebuggerCategory> FGameplayDebuggerCategory_EnemyAnim::MakeInstance()
{
	return MakeShareable(new FGameplayDebuggerCategory_EnemyAnim());
}

void FGameplayDebuggerCategory_EnemyAnim::FRepData::Serialize(FArchive& Ar)
{
	Ar << bHasEnemyAnim;
	Ar << ActorName;
	Ar << StateName;
	Ar << MontageName;
	Ar << Speed;
	Ar << GaitBlend;
	Ar << TurnBlend;
	Ar << PlayRate;
	Ar << bStunned;
	Ar << bRaging;
	Ar << bBlinded;
	Ar << bTurnExaggerated;
}

void FGameplayDebuggerCategory_EnemyAnim::CollectData(APlayerController* /*OwnerPC*/, AActor* DebugActor)
{
	DataPack = FRepData();

	const ACharacter* Character = Cast<ACharacter>(DebugActor);
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UEnemyAnimInstance* Anim = Mesh ? Cast<UEnemyAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!Anim) return;

	DataPack.bHasEnemyAnim = true;
	DataPack.ActorName = DebugActor->GetName();
	DataPack.Speed     = Anim->GetSpeed();
	DataPack.GaitBlend = Anim->GetGaitBlend();
	DataPack.TurnBlend = Anim->GetTurnBlend();
	DataPack.PlayRate  = Anim->GetLocomotionPlayRate();
	DataPack.bStunned  = Anim->IsStunned();
	DataPack.bRaging   = Anim->IsRaging();
	DataPack.bBlinded  = Anim->IsBlinded();
	DataPack.bTurnExaggerated = Anim->IsTurnExaggerated();

	const int32 MachineIndex = Anim->GetStateMachineIndex(Anim->GetDebugStateMachineName());
	DataPack.StateName = (MachineIndex != INDEX_NONE)
		? Anim->GetCurrentStateName(MachineIndex).ToString()
		: FString::Printf(TEXT("(no state machine named '%s')"), *Anim->GetDebugStateMachineName().ToString());

	const UAnimMontage* Montage = Anim->GetCurrentActiveMontage();
	DataPack.MontageName = Montage ? Montage->GetName() : TEXT("none");
}

void FGameplayDebuggerCategory_EnemyAnim::DrawData(APlayerController* /*OwnerPC*/, FGameplayDebuggerCanvasContext& CanvasContext)
{
	if (!DataPack.bHasEnemyAnim)
	{
		CanvasContext.Printf(TEXT("{red}Selected actor has no EnemyAnimInstance (aim at an enemy)."));
		return;
	}

	CanvasContext.Printf(TEXT("Enemy: {yellow}%s"), *DataPack.ActorName);
	CanvasContext.Printf(TEXT("State: {yellow}%s{white}    Montage: {yellow}%s"), *DataPack.StateName, *DataPack.MontageName);
	CanvasContext.Printf(TEXT("Speed: {yellow}%.0f{white}    Gait: {yellow}%.2f{white}    Play rate: {yellow}%.2f"),
		DataPack.Speed, DataPack.GaitBlend, DataPack.PlayRate);
	CanvasContext.Printf(TEXT("Turn:  {yellow}%+.2f  %s{white}  (left / right)%s"),
		DataPack.TurnBlend, *MakeSignedBar(DataPack.TurnBlend),
		DataPack.bTurnExaggerated ? TEXT("  {red}[DEBUG EXAGGERATED]") : TEXT(""));
	CanvasContext.Printf(TEXT("Stunned: %s{white}    Raging: %s{white}    Blinded: %s"),
		YesNo(DataPack.bStunned), YesNo(DataPack.bRaging), YesNo(DataPack.bBlinded));
}
#endif // WITH_GAMEPLAY_DEBUGGER
