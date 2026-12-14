#include "U09Types.h"

namespace AnimeMMORPG::U09
{
FU09Catalog::FU09Catalog()
{
    // 5 U09 Dungeon items (100% synced with Docs/U09/catalog_manifest_v3.json & DUNGEON_PVP_SPEC.md §5)
    // Zero move-speed or animation-speed modifiers (Description.md §3), 0% into PvP (Description.md §13).
    Items = {
        { TEXT("WPN_KV_U09_DUNGEON_03"), TEXT("Kiếm Lõi Cơ Giới"), TEXT("equipment"), TEXT("rare"), 0, 1, true, false, 0x01, 80, 0.18, 0.0, 0.04 },
        { TEXT("WPN_CX_U09_DUNGEON_03"), TEXT("Súng Lõi Cơ Giới"), TEXT("equipment"), TEXT("rare"), 0, 1, true, false, 0x02, 80, 0.18, 0.0, 0.04 },
        { TEXT("EQ_U09_DUNGEON_BODY_01"), TEXT("Giáp Lõi Hộ Vệ"), TEXT("equipment"), TEXT("rare"), 2, 1, true, false, 0x03, 180, 0.0, 16.0, 0.0 },
        { TEXT("EQ_U09_DUNGEON_CHARM_01"), TEXT("Bùa Cộng Hưởng Hầm Ngục"), TEXT("equipment"), TEXT("rare"), 6, 1, true, false, 0x03, 100, 0.10, 0.0, 0.06 },
        { TEXT("MAT_DUNGEON_CORE_01"), TEXT("Mảnh Lõi Hầm Ngục"), TEXT("material"), TEXT("rare"), -1, 999, false, true, 0x03, 0, 0.0, 0.0, 0.0 },
    };

    // 2 Boss / Mechanic Core archetypes (synced with DUNGEON_PVP_SPEC.md §2)
    Monsters = {
        { TEXT("U09_BOSS_CORE_WARDEN"), TEXT("Thủ Vệ Lõi Cơ Giới [Boss]"), true, 18000, 360.0, 4000.0, 4500.0, 0.0, 600, 250, TEXT("MAT_DUNGEON_CORE_01"), 2, TEXT(""), { 8001u, 8002u, 8003u, 8004u, 8005u, 8006u }, true },
        { TEXT("U09_BOSS_RESONANCE_CORE"), TEXT("Lõi Cộng Hưởng [Cơ Chế]"), false, 800, 0.0, 0.0, 0.0, 0.0, 0, 0, TEXT(""), 0, TEXT(""), {}, true },
    };

    // 4 U09 Respawn / Spawn Anchors (synced with catalog_manifest_v3.json)
    Anchors = {
        { TEXT("U09_DUNGEON_START"), TEXT("/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice"), TEXT("Sảnh Chuẩn Bị Hầm Ngục"), FVector(-3600.0, 0.0, 98.15), 0.f },
        { TEXT("U09_DUNGEON_MID"), TEXT("/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice"), TEXT("Tiền Sảnh Trước Phòng Boss"), FVector(1700.0, 0.0, 98.15), 0.f },
        { TEXT("U09_PVP_SPAWN_A"), TEXT("/Game/AnimeMMORPG/Maps/L_U09_PvPArena"), TEXT("Khoang Đấu Sĩ A"), FVector(-1600.0, 0.0, 98.15), 0.f },
        { TEXT("U09_PVP_SPAWN_B"), TEXT("/Game/AnimeMMORPG/Maps/L_U09_PvPArena"), TEXT("Khoang Đấu Sĩ B"), FVector(1600.0, 0.0, 98.15), 180.f },
    };
}

const FU09Catalog& FU09Catalog::Get()
{
    static const FU09Catalog Instance;
    return Instance;
}

const U08::FU08ItemDefinition* FU09Catalog::FindItem(const FString& ItemDefId) const
{
    return Items.FindByPredicate([&](const U08::FU08ItemDefinition& D) { return D.ItemDefId == ItemDefId; });
}

const U08::FU08MonsterArchetypeDef* FU09Catalog::FindMonster(const FString& ArchetypeId) const
{
    return Monsters.FindByPredicate([&](const U08::FU08MonsterArchetypeDef& D) { return D.ArchetypeId == ArchetypeId; });
}

const U08::FU08RespawnAnchorDef* FU09Catalog::FindAnchor(const FString& AnchorId) const
{
    return Anchors.FindByPredicate([&](const U08::FU08RespawnAnchorDef& D) { return D.AnchorId == AnchorId; });
}

FU09DungeonModeProfile FU09Catalog::GetDungeonModeProfile(EU09DungeonMode Mode)
{
    FU09DungeonModeProfile P;
    if (Mode == EU09DungeonMode::StorySolo)
    {
        P.Mode = EU09DungeonMode::StorySolo;
        P.MaxPlayers = 1;
        P.HpScale = 0.35;
        P.DamageScale = 0.65;
        P.StaggerScale = 0.40;
        P.ResonanceCoreCount = 1;
        P.ResonanceCoreMaxHP = 300;
        P.ClearXp = 300;
        P.ClearGold = 120;
        P.CoreMaterialQty = 1;
        P.bGrantsRareEquipment = false;
        return P;
    }
    P.Mode = EU09DungeonMode::Group4;
    P.MaxPlayers = 4;
    P.HpScale = 1.0;
    P.DamageScale = 1.0;
    P.StaggerScale = 1.0;
    P.ResonanceCoreCount = 2;
    P.ResonanceCoreMaxHP = 800;
    P.ClearXp = 600;
    P.ClearGold = 250;
    P.CoreMaterialQty = 2;
    P.bGrantsRareEquipment = true;
    return P;
}

int64 FU09Catalog::GetPvPRewardXp(EU09PvPMatchOutcome Outcome)
{
    switch (Outcome)
    {
    case EU09PvPMatchOutcome::Win_KO:
    case EU09PvPMatchOutcome::Win_TimeoutHP:
    case EU09PvPMatchOutcome::Win_Forfeit:
    case EU09PvPMatchOutcome::Win_DisconnectTimeout:
        return 80;
    case EU09PvPMatchOutcome::Draw_Timeout:
    case EU09PvPMatchOutcome::Draw_SimultaneousKO:
        return 50;
    case EU09PvPMatchOutcome::Loss_KO:
    case EU09PvPMatchOutcome::Loss_TimeoutHP:
        return 30;
    default:
        return 0;
    }
}

FString FU09Catalog::GetRareDungeonEquipmentForProfession(U06::EProfession Prof, int32 MemberIndex)
{
    const int32 Mod = FMath::Abs(MemberIndex) % 3;
    if (Mod == 0)
    {
        return (Prof == U06::EProfession::CoXa) ? TEXT("WPN_CX_U09_DUNGEON_03") : TEXT("WPN_KV_U09_DUNGEON_03");
    }
    if (Mod == 1) return TEXT("EQ_U09_DUNGEON_BODY_01");
    return TEXT("EQ_U09_DUNGEON_CHARM_01");
}

FString FU09Catalog::BuildDungeonClearIdempotencyKey(const FString& InstanceId, const FString& CharacterId)
{
    return FString::Printf(TEXT("dungeon:%s:clear:char:%s"), *InstanceId, *CharacterId);
}

FString FU09Catalog::BuildPvPResultIdempotencyKey(const FString& InstanceId, const FString& CharacterId)
{
    return FString::Printf(TEXT("pvp:%s:result:char:%s"), *InstanceId, *CharacterId);
}

const U08::FU08ItemDefinition* FindU09ItemDefinition(const FString& ItemDefId)
{
    return FU09Catalog::Get().FindItem(ItemDefId);
}
}
