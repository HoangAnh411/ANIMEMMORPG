#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "U09/U09Types.h"
#include "U09PvPActors.generated.h"

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PvPFighterRep
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") FString Name;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") uint8 Profession = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") int32 HP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") int32 MaxHP = 1000;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") bool bDead = false;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") bool bDisconnected = false;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") double DisconnectGraceEndServerSeconds = 0.0;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PvPClientResultRep
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09|PvP") FU09PvPResultSummary Summary;
};

// Replicated PvP 1v1 Match State synchronized to both Duelists for HUD, countdowns, grace notice, and Result Widget.
UCLASS()
class ANIMEMMORPG_API AU09PvPStateActor : public AActor
{
    GENERATED_BODY()
public:
    AU09PvPStateActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") FString InstanceId;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") EU09PvPMatchState MatchState = EU09PvPMatchState::WaitingForPlayers;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") double PhaseEndServerSeconds = 0.0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") FU09PvPFighterRep FighterA;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") FU09PvPFighterRep FighterB;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") FString StatusBannerText;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="U09|PvP") TArray<FU09PvPClientResultRep> FighterResults;

    const FU09PvPResultSummary* FindResultForCharacter(const FString& CharacterId) const;
};
