#pragma once

#include "CoreMinimal.h"
#include "U03/U03Encounter.h"
#include "U09DungeonGameMode.generated.h"

// Dedicated GameMode for /Game/AnimeMMORPG/Maps/L_U09_DungeonSlice (Group4 & StorySolo).
// Preserves U07 two-phase auth (PreLogin HMAC / PostLogin claim / Logout release) without C2 4-station limit.
UCLASS()
class ANIMEMMORPG_API AU09DungeonGameMode : public AU03EncounterGameMode
{
    GENERATED_BODY()
public:
    AU09DungeonGameMode();

    virtual void BeginPlay() override;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* Controller) override;
    virtual void CompleteU07PlayerHydration(APlayerController* PC, const FU07CharacterSnapshot& Snapshot) override;
    virtual void Logout(AController* Exiting) override;
};
