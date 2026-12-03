// PatrolRouteComponent.cpp
#include "PatrolRouteComponent.h"
#include "PatrolPoint.h"
#include "PuzzleZoneSubsystem.h"
#include "EnemyGameSettings.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

UPatrolRouteComponent::UPatrolRouteComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

APatrolPoint* UPatrolRouteComponent::GetNextPoint(const UPuzzleZoneSubsystem* Zones)
{
    if (!Zones) return nullptr;

    // 0. Player-aware patrol: if the player is near a major's area, loop inside it.
    UpdatePlayerFocus(Zones);
    if (FocusMajor)
    {
        if (APatrolPoint* Focused = AdvanceFocusLoop(Zones))
        {
            return Focused;
        }
    }

    // 1. Try to advance within the current major's minors.
    if (CurrentMajor && CurrentMajor->MinorPoints.Num() > 0)
    {
        if (APatrolPoint* Next = AdvanceMinor(Zones))
        {
            CurrentPoint = Next;
            return Next;
        }
    }

    // 2. Advance to the next valid major.
    if (APatrolPoint* NextMajor = AdvanceMajor(Zones))
    {
        CurrentMajor = NextMajor;
        CurrentMinorIdx = INDEX_NONE;

        // Take the first valid minor if the major has any.
        if (APatrolPoint* FirstMinor = AdvanceMinor(Zones))
        {
            CurrentPoint = FirstMinor;
            return FirstMinor;
        }
        CurrentPoint = NextMajor;
        return NextMajor;
    }

    // 3. No valid majors remain.
    return nullptr;
}

APatrolPoint* UPatrolRouteComponent::AdvanceMinor(const UPuzzleZoneSubsystem* Zones)
{
    if (!CurrentMajor) return nullptr;

    const int32 NumMinors = CurrentMajor->MinorPoints.Num();
    for (int32 Step = 1; Step <= NumMinors; ++Step)
    {
        const int32 Idx = CurrentMinorIdx + Step;
        if (Idx < 0 || Idx >= NumMinors) continue;
        APatrolPoint* Candidate = CurrentMajor->MinorPoints[Idx];
        if (Candidate && !Zones->IsZoneCompleted(Candidate->ZoneId))
        {
            CurrentMinorIdx = Idx;
            return Candidate;
        }
    }
    return nullptr;
}

APatrolPoint* UPatrolRouteComponent::AdvanceMajor(const UPuzzleZoneSubsystem* Zones)
{
    const int32 Num = Majors.Num();
    if (Num == 0) return nullptr;

    const int32 Start = (CurrentMajorIdx < 0) ? -1 : CurrentMajorIdx;
    for (int32 Step = 1; Step <= Num; ++Step)
    {
        const int32 Idx = (Start + Step + Num) % Num;
        APatrolPoint* Candidate = Majors[Idx];
        if (Candidate && !Zones->IsZoneCompleted(Candidate->ZoneId))
        {
            CurrentMajorIdx = Idx;
            return Candidate;
        }
    }
    return nullptr;
}

void UPatrolRouteComponent::ResetIndex()
{
    CurrentMajor = nullptr;
    CurrentPoint = nullptr;
    CurrentMajorIdx = INDEX_NONE;
    CurrentMinorIdx = INDEX_NONE;
    FocusMajor = nullptr;
    bFocusJustStarted = false;
}

// --- Player focus ---

bool UPatrolRouteComponent::GetPlayerLocation(FVector& Out) const
{
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Player) return false;
    Out = Player->GetActorLocation();
    return true;
}

void UPatrolRouteComponent::GatherAreaPoints(
    APatrolPoint* Major, const UPuzzleZoneSubsystem* Zones, TArray<APatrolPoint*>& Out) const
{
    Out.Reset();
    if (!Major || !Zones) return;

    for (APatrolPoint* Minor : Major->MinorPoints)
    {
        if (Minor && !Zones->IsZoneCompleted(Minor->ZoneId))
        {
            Out.Add(Minor);
        }
    }

    // Same rule as the normal route: a major with no usable minors is patrolled itself.
    if (Out.Num() == 0 && !Zones->IsZoneCompleted(Major->ZoneId))
    {
        Out.Add(Major);
    }
}

double UPatrolRouteComponent::AreaDistSq(
    APatrolPoint* Major, const FVector& Location, const UPuzzleZoneSubsystem* Zones) const
{
    if (!Major || Zones->IsZoneCompleted(Major->ZoneId)) return MAX_dbl;

    TArray<APatrolPoint*> Area;
    GatherAreaPoints(Major, Zones, Area);
    if (Area.Num() == 0) return MAX_dbl;

    // The major itself always counts as part of its area for distance.
    double Best = FVector::DistSquared(Major->GetActorLocation(), Location);
    for (const APatrolPoint* P : Area)
    {
        Best = FMath::Min(Best, FVector::DistSquared(P->GetActorLocation(), Location));
    }
    return Best;
}

bool UPatrolRouteComponent::UpdatePlayerFocus(const UPuzzleZoneSubsystem* Zones)
{
    const UEnemyGameSettings* Settings = UEnemyGameSettings::Get();
    if (!Zones || !Settings) return false;

    APatrolPoint* const Previous = FocusMajor;

    FVector PlayerLoc;
    if (!Settings->bPlayerAwarePatrol || !GetPlayerLocation(PlayerLoc))
    {
        FocusMajor = nullptr;
        return Previous != nullptr;
    }

    // Hysteresis: keep the current area until the player is clearly out of it,
    // so standing on the edge does not flip the enemy back and forth.
    const double ReleaseSq = FMath::Square(FMath::Max(Settings->PlayerReleaseRadius, Settings->PlayerAttractRadius));
    if (FocusMajor && AreaDistSq(FocusMajor, PlayerLoc, Zones) <= ReleaseSq)
    {
        return false;
    }

    // Closest major area within the attract radius, if any.
    const double AttractSq = FMath::Square(Settings->PlayerAttractRadius);
    APatrolPoint* Best = nullptr;
    double BestSq = AttractSq;
    for (APatrolPoint* Major : Majors)
    {
        const double DistSq = AreaDistSq(Major, PlayerLoc, Zones);
        if (DistSq <= BestSq)
        {
            BestSq = DistSq;
            Best = Major;
        }
    }

    FocusMajor = Best;
    if (FocusMajor != Previous)
    {
        bFocusJustStarted = (FocusMajor != nullptr);
        UE_LOG(LogTemp, Log, TEXT("%s patrol focus: %s"),
            *GetNameSafe(GetOwner()), FocusMajor ? *FocusMajor->GetName() : TEXT("none (normal route)"));
        return true;
    }
    return false;
}

APatrolPoint* UPatrolRouteComponent::AdvanceFocusLoop(const UPuzzleZoneSubsystem* Zones)
{
    TArray<APatrolPoint*> Area;
    GatherAreaPoints(FocusMajor, Zones, Area);
    if (Area.Num() == 0)
    {
        FocusMajor = nullptr;
        return nullptr;
    }

    int32 Idx = INDEX_NONE;

    if (bFocusJustStarted)
    {
        // "Instinct": head first for the part of the area the player is closest to.
        bFocusJustStarted = false;
        FVector PlayerLoc;
        if (GetPlayerLocation(PlayerLoc))
        {
            double BestSq = MAX_dbl;
            for (int32 i = 0; i < Area.Num(); ++i)
            {
                const double DistSq = FVector::DistSquared(Area[i]->GetActorLocation(), PlayerLoc);
                if (DistSq < BestSq) { BestSq = DistSq; Idx = i; }
            }
        }
    }

    if (Idx == INDEX_NONE)
    {
        // Loop: next point after the current one, wrapping around.
        const int32 CurrentIdx = Area.IndexOfByKey(CurrentPoint.Get());
        Idx = (CurrentIdx == INDEX_NONE) ? 0 : (CurrentIdx + 1) % Area.Num();
    }

    // Keep the normal route in sync, so it resumes from this area when the focus ends.
    CurrentPoint    = Area[Idx];
    CurrentMajor    = FocusMajor;
    CurrentMajorIdx = Majors.IndexOfByKey(FocusMajor.Get());
    CurrentMinorIdx = FocusMajor->MinorPoints.IndexOfByKey(CurrentPoint.Get());   // INDEX_NONE if it's the major

    return CurrentPoint;
}
