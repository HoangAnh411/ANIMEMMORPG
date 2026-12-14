#pragma once

#include "CoreMinimal.h"
#include "U03/U03Encounter.h"
#include "U09PvPGameMode.generated.h"

// Dedicated GameMode for /Game/AnimeMMORPG/Maps/L_U09_PvPArena (Unranked 1v1 PvP).
// Enforces 4-layer PvE<->PvP isolation, preserves disconnected Pawn during active grace window,
// and restores valid PvE state upon departure.
UCLASS()
class ANIMEMMORPG_API AU09PvPGameMode : public AU03EncounterGameMode
{
    GENERATED_BODY()
public:
    AU09PvPGameMode();

    virtual void BeginPlay() override;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* Controller) override;
    virtual void CompleteU07PlayerHydration(APlayerController* PC, const FU07CharacterSnapshot& Snapshot) override;
    virtual void Logout(AController* Exiting) override;
};
