#pragma once

#include "CoreMinimal.h"
#include "U06/U06SkillTypes.h"
#include "U08/U08PvETypes.h"
#include "U09Types.generated.h"

UENUM(BlueprintType)
enum class EU09DungeonMode : uint8
{
    Group4 = 0,
    StorySolo = 1
};

UENUM(BlueprintType)
enum class EU09PvPMatchState : uint8
{
    WaitingForPlayers = 0,
    PrepCountdown = 1,
    Active = 2,
    Finished = 3,
    Closing = 4
};

UENUM(BlueprintType)
enum class EU09PvPMatchOutcome : uint8
{
    None = 0,
    Win_KO = 1,
    Loss_KO = 2,
    Win_TimeoutHP = 3,
    Loss_TimeoutHP = 4,
    Draw_Timeout = 5,
    Draw_SimultaneousKO = 6,
    Win_Forfeit = 7,
    Loss_Forfeit = 8,
    Win_DisconnectTimeout = 9,
    Loss_DisconnectTimeout = 10,
    Canceled_NoShow = 11
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PartyMemberInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString CharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString Name;
    UPROPERTY(BlueprintReadOnly, Category="U09") uint8 Profession = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") bool bIsLeader = false;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PartyInviteInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString InviteId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString PartyId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString FromCharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString FromName;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString ExpiresAtUtc;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PartySnapshot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString PartyId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString LeaderCharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 MaxSize = 4;
    UPROPERTY(BlueprintReadOnly, Category="U09") TArray<FU09PartyMemberInfo> Members;
    UPROPERTY(BlueprintReadOnly, Category="U09") TArray<FU09PartyInviteInfo> PendingInvites;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09InstanceAssignment
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") bool bHasAssignment = false;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString Mode; // group4 | story_solo | pvp_1v1
    UPROPERTY(BlueprintReadOnly, Category="U09") FString PartyId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString ServerId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString ServerAddress;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString State;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PvPQueueStatus
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString Status = TEXT("idle"); // idle | queued | matched
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 QueuePosition = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString ServerAddress;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString TargetServerId;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09PvPResultSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") EU09PvPMatchOutcome Outcome = EU09PvPMatchOutcome::None;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString WinnerCharacterId;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString WinnerName;
    UPROPERTY(BlueprintReadOnly, Category="U09") FString ReasonLabel;
    UPROPERTY(BlueprintReadOnly, Category="U09") double MatchDurationSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 DamageDealt = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 DamageTaken = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 BlocksCount = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 ParriesCount = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 InterruptsCount = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int64 RewardXp = 0;
};

USTRUCT(BlueprintType)
struct ANIMEMMORPG_API FU09DungeonResultSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="U09") FString InstanceId;
    UPROPERTY(BlueprintReadOnly, Category="U09") EU09DungeonMode Mode = EU09DungeonMode::Group4;
    UPROPERTY(BlueprintReadOnly, Category="U09") bool bCleared = false;
    UPROPERTY(BlueprintReadOnly, Category="U09") double ClearDurationSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 WipeCount = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int32 RevivesCount = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int64 RewardXp = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") int64 RewardGold = 0;
    UPROPERTY(BlueprintReadOnly, Category="U09") TArray<FString> RewardItemIds;
    UPROPERTY(BlueprintReadOnly, Category="U09") bool bAnyOverflow = false;
};

namespace AnimeMMORPG::U09
{
struct FU09DungeonModeProfile
{
    EU09DungeonMode Mode = EU09DungeonMode::Group4;
    int32 MaxPlayers = 4;
    double HpScale = 1.0;
    double DamageScale = 1.0;
    double StaggerScale = 1.0;
    int32 ResonanceCoreCount = 2;
    int32 ResonanceCoreMaxHP = 800;
    int64 ClearXp = 600;
    int64 ClearGold = 250;
    int32 CoreMaterialQty = 2;
    bool bGrantsRareEquipment = true;
};

class ANIMEMMORPG_API FU09Catalog
{
public:
    static constexpr int32 MaxPartyMembers = 4;
    static constexpr double ReviveChannelSeconds = 5.0;
    static constexpr double ReviveRangeCm = 250.0;
    static constexpr double ReviveHealthFraction = 0.30;
    static constexpr double PvPWaitingTimeoutSeconds = 30.0;
    static constexpr double PvPPrepDurationSeconds = 20.0;
    static constexpr double PvPMaxMatchDurationSeconds = 300.0;
    static constexpr double PvPDisconnectGraceSeconds = 45.0;
    static constexpr double PvPResultDisplaySeconds = 10.0;

    static const FU09Catalog& Get();

    const U08::FU08ItemDefinition* FindItem(const FString& ItemDefId) const;
    const U08::FU08MonsterArchetypeDef* FindMonster(const FString& ArchetypeId) const;
    const U08::FU08RespawnAnchorDef* FindAnchor(const FString& AnchorId) const;

    const TArray<U08::FU08ItemDefinition>& GetU09Items() const { return Items; }
    const TArray<U08::FU08MonsterArchetypeDef>& GetU09Monsters() const { return Monsters; }
    const TArray<U08::FU08RespawnAnchorDef>& GetU09Anchors() const { return Anchors; }

    static FU09DungeonModeProfile GetDungeonModeProfile(EU09DungeonMode Mode);
    static int64 GetPvPRewardXp(EU09PvPMatchOutcome Outcome);
    static FString GetRareDungeonEquipmentForProfession(U06::EProfession Prof, int32 MemberIndex = 0);

    static FString BuildDungeonClearIdempotencyKey(const FString& InstanceId, const FString& CharacterId);
    static FString BuildPvPResultIdempotencyKey(const FString& InstanceId, const FString& CharacterId);

private:
    FU09Catalog();
    TArray<U08::FU08ItemDefinition> Items;
    TArray<U08::FU08MonsterArchetypeDef> Monsters;
    TArray<U08::FU08RespawnAnchorDef> Anchors;
};

ANIMEMMORPG_API const U08::FU08ItemDefinition* FindU09ItemDefinition(const FString& ItemDefId);
}
