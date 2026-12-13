#pragma once

#include "CoreMinimal.h"
#include "U06/U06SkillTypes.h"
#include "U07/U07PersistenceTypes.h"

// Pure C++ authoritative PvE catalog, level 1-10 progression math, quest sharing rules,
// and user-facing Vietnamese error formatter for U08.01-U08.07.
// Zero UObject/World/Network dependency; 100% testable in headless Automation.
namespace AnimeMMORPG::U08
{
enum class EErrorSeverity : uint8
{
    Info = 0,
    Warning = 1,
    Error = 2,
    NetworkDisconnect = 3
};

struct FU08ItemDefinition
{
    FString ItemDefId;
    FString DisplayName;
    FString Category; // equipment | material | quest_item
    FString Rarity;   // common | uncommon | rare
    int32 EquipSlot = -1;
    int32 MaxStack = 1;
    bool bBindOnEquip = false;
    bool bTradable = true;
    uint8 AllowedProfessionMask = 0x03; // bit 0 = KiemVu, bit 1 = CoXa

    // PvE-only stat bonuses (Description.md §3: 0% move speed or animation speedup; §13: 0% into PvP).
    int32 BonusMaxHP = 0;
    double BonusAttackFactor = 0.0;
    double BonusDefense = 0.0;
    double BonusCritChance = 0.0;

    bool AllowsProfession(U06::EProfession Prof) const
    {
        const uint8 Bit = (Prof == U06::EProfession::KiemVu) ? 0x01u : (Prof == U06::EProfession::CoXa ? 0x02u : 0x00u);
        return (AllowedProfessionMask & Bit) != 0;
    }
};

struct FU08QuestObjectiveDef
{
    FString Key;
    FString Description;
    int32 RequiredCount = 1;
};

struct FU08QuestDefinition
{
    FString QuestDefId;
    FString Title;
    FString Summary;
    FString PrereqQuestId;
    TArray<FU08QuestObjectiveDef> Objectives;
    int64 RewardXp = 0;
    int64 RewardGold = 0;
    TArray<TPair<FString, int32>> RewardItems;
    FString ProfessionRewardWeaponKV;
    FString ProfessionRewardWeaponCX;
};

struct FU08MonsterArchetypeDef
{
    FString ArchetypeId;
    FString DisplayName;
    bool bIsElite = false;
    int32 MaxHP = 600;
    double MoveSpeedCmPerSec = 300.0;
    double AggroRadiusCm = 1000.0;
    double LeashRadiusCm = 1500.0;
    double RespawnSeconds = 20.0;
    int64 RewardXp = 60;
    int64 DropGold = 12;
    FString PrimaryDropItemDefId;
    int32 PrimaryDropQty = 1;
    FString SecondaryDropItemDefId;
    TArray<uint32> SkillCodes;
    bool bImmuneGrabLaunch = false;
};

struct FU08RespawnAnchorDef
{
    FString AnchorId;
    FString MapPath;
    FString DisplayName;
    FVector FallbackPosCm = FVector::ZeroVector;
    float FallbackYaw = 0.f;
};

struct FU08EffectiveStats
{
    int32 MaxHP = 1000;
    double AttackFactor = 1.0;
    double Defense = 0.0;
    double BaseCritChance = 0.05;
    int32 EquippedValidCount = 0;
    int32 EquippedIncompatibleCount = 0;
};

struct FU08QuestShareCandidate
{
    FString CharacterId;
    bool bHasActiveQuest = false;
    bool bSameInstance = true;
    bool bAlive = true;
    bool bInSafeHub = false;
    bool bSameSquad = false;
    bool bDealtValidDamage = false;
    double DistanceCm = 0.0;
};

struct FU08QuestShareDecision
{
    bool bEligible = false;
    FString RejectCode;
};

class ANIMEMMORPG_API FU08PvECatalog
{
public:
    static constexpr int32 ClosedTestLevelCap = 10;
    static constexpr int32 MaxSkillRank = 3;
    static constexpr double QuestShareRadiusCm = 3000.0; // 30 m (Description.md §9)
    static constexpr double RespawnCooldownSeconds = 5.0; // 5 s (Description.md §19)
    static constexpr double BaseCritChanceDefault = 0.05;
    static constexpr double MaxCritChanceCap = 0.75;

    static const FU08PvECatalog& Get();

    const FU08ItemDefinition* FindItem(const FString& ItemDefId) const;
    const FU08QuestDefinition* FindQuest(const FString& QuestDefId) const;
    const FU08MonsterArchetypeDef* FindMonster(const FString& ArchetypeId) const;
    const FU08RespawnAnchorDef* FindAnchor(const FString& AnchorId) const;

    const TArray<FU08ItemDefinition>& GetAllItems() const { return Items; }
    const TArray<FU08QuestDefinition>& GetAllQuests() const { return Quests; }
    const TArray<FU08MonsterArchetypeDef>& GetAllMonsters() const { return Monsters; }
    const TArray<FU08RespawnAnchorDef>& GetAllAnchors() const { return Anchors; }

    static int32 XpToNextLevel(int32 Level);
    static int32 TotalSkillPointsForLevel(int32 Level);
    static double SkillRankPvEMultiplier(int32 SkillRank, U06::ERuleSet RuleSet);

    // Pure server-side stats calculator enforcing strict PvE/PvP isolation (Description.md §3, §10, §13).
    static FU08EffectiveStats ComputeEffectiveStats(
        int32 Level,
        U06::EProfession Profession,
        const TArray<FU07ItemInstance>& Items,
        U06::ERuleSet RuleSet);

    // Pure quest sharing eligibility check (Description.md §9, U08.06).
    static FU08QuestShareDecision EvaluateQuestShareEligibility(const FU08QuestShareCandidate& Candidate);

private:
    FU08PvECatalog();
    TArray<FU08ItemDefinition> Items;
    TArray<FU08QuestDefinition> Quests;
    TArray<FU08MonsterArchetypeDef> Monsters;
    TArray<FU08RespawnAnchorDef> Anchors;
};

// Maps U07/U08 error codes into clear Vietnamese UI messages with non-color-only prefixes and secret redaction (U08.07).
ANIMEMMORPG_API FString FormatUserErrorMessage(
    const FString& ErrorCode,
    const FString& RawDetail = FString(),
    const TArray<FString>& SecretsToRedact = TArray<FString>());
}
