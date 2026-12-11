#pragma once

#include "CoreMinimal.h"
#include "U06SkillTypes.h"
#include "U06SkillDataAsset.h"

// Data-driven Kiếm Vũ profession catalog (10 base skills + 2 specializations = 14 definitions).
// Exact baseline numbers from Docs/U06/SKILLS_SPEC.md §1 & §4.
namespace AnimeMMORPG::U06
{
namespace KiemVuCode
{
    static constexpr uint32 HuTram     = 4001u;
    static constexpr uint32 PhaThe     = 4002u;
    static constexpr uint32 TruyPhong  = 4003u;
    static constexpr uint32 PhanKiem   = 4004u;
    static constexpr uint32 LienTram   = 4005u;
    static constexpr uint32 HoanhTao   = 4006u;
    static constexpr uint32 ThoatThan  = 4007u;
    static constexpr uint32 PhaGiap    = 4008u;
    static constexpr uint32 KiemKhi    = 4009u;
    static constexpr uint32 ChanKiem   = 4010u;

    // SpecA: Phản Công (Tĩnh Kiếm)
    static constexpr uint32 NghichTram = 4101u; // replaces PhanKiem
    static constexpr uint32 DichBo     = 4102u; // replaces TruyPhong

    // SpecB: Truy Kích (Liệt Phong)
    static constexpr uint32 XungPhong  = 4201u; // replaces PhanKiem
    static constexpr uint32 DoanMach   = 4202u; // replaces ThoatThan
}

ANIMEMMORPG_API TArray<FSkillDefinition> BuildKiemVuCatalog();
ANIMEMMORPG_API void RegisterKiemVuCatalog(FSkillRegistry& Registry);
ANIMEMMORPG_API TArray<FSkillId> DefaultKiemVuSlots(ESpecTag Spec = ESpecTag::Base);
}
