#pragma once

#include "CoreMinimal.h"
#include "U06SkillTypes.h"
#include "U06SkillDataAsset.h"

// Data-driven Cơ Xạ profession catalog (1 basic shot + 10 base skills + 2 specializations = 15 definitions).
// Exact baseline numbers from Docs/U06/SKILLS_SPEC.md §2 & §4.
// Hard guarantee (U06.08): bHasGuard = false, bHasParry = false, all shots/traps/zones/grenades have bParryable = false.
namespace AnimeMMORPG::U06
{
namespace CoXaCode
{
    static constexpr uint32 BanThuong   = 5000u; // Normal LMB 3D projectile (1 ammo)
    static constexpr uint32 XuyenGiap   = 5001u; // Q
    static constexpr uint32 LienXa      = 5002u; // E
    static constexpr uint32 TruotLui    = 5003u; // R
    static constexpr uint32 BayGiamToc  = 5004u; // F
    static constexpr uint32 DanNo       = 5005u; // 1
    static constexpr uint32 NapNhanh    = 5006u; // 2
    static constexpr uint32 VungCam     = 5007u; // 3
    static constexpr uint32 BayChoang   = 5008u; // 4
    static constexpr uint32 BanChum     = 5009u; // Reserve 9
    static constexpr uint32 DanChay     = 5010u; // Reserve 10

    // SpecA: Cơ Động (Du Kích)
    static constexpr uint32 NhayBat     = 5101u; // replaces BayChoang
    static constexpr uint32 TapKichChay = 5102u; // replaces VungCam

    // SpecB: Bẫy (Cơ Giới Sư)
    static constexpr uint32 BayKep      = 5201u; // replaces TruotLui
    static constexpr uint32 VungMin     = 5202u; // replaces LienXa
}

ANIMEMMORPG_API TArray<FSkillDefinition> BuildCoXaCatalog();
ANIMEMMORPG_API void RegisterCoXaCatalog(FSkillRegistry& Registry);
ANIMEMMORPG_API TArray<FSkillId> DefaultCoXaSlots(ESpecTag Spec = ESpecTag::Base);
}
