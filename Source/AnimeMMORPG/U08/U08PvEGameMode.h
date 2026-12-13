#pragma once

#include "CoreMinimal.h"
#include "U03/U03Encounter.h"
#include "U08PvEGameMode.generated.h"

// Dedicated GameMode for /Game/AnimeMMORPG/Maps/L_U08_PvESlice.
// Inherits U07 two-phase auth (PreLogin HMAC / PostLogin claim / Logout release) without C2 4-station encounters.
UCLASS()
class ANIMEMMORPG_API AU08PvEGameMode : public AU03EncounterGameMode
{
    GENERATED_BODY()
public:
    AU08PvEGameMode();

    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
};
