#include "U06KiemVuCatalog.h"
#include "Foundation/UnitsAndTime.h"

namespace AnimeMMORPG::U06
{
namespace
{
using AnimeMMORPG::Foundation::MetersToCentimeters;

FDeliverySpec MakeBox(double LenM, double WidM, double HgtM)
{
    FDeliverySpec D;
    D.Kind = EDeliveryKind::MeleeBox;
    const double HalfX = MetersToCentimeters(LenM) * 0.5;
    const double HalfY = MetersToCentimeters(WidM) * 0.5;
    const double HalfZ = MetersToCentimeters(HgtM) * 0.5;
    D.HalfExtentsCm = FVector(HalfX, HalfY, HalfZ);
    D.CenterFromFeetCm = FVector(HalfX, 0., HalfZ);
    return D;
}

FSkillDefinition MakeKiemVuBase(
    const TCHAR* Name, uint32 Code, ESpecTag Spec,
    const TCHAR* DisplayName, const TCHAR* ShortSummary, const TCHAR* MontageKey,
    double Duration, double Energy, double Cooldown, bool bCanFeint)
{
    FSkillDefinition S;
    S.Id = {FName(Name), Code};
    S.Version = 1;
    S.Profession = EProfession::KiemVu;
    S.Spec = Spec;
    S.Duration = Duration;
    S.EnergyCost = Energy;
    S.Cooldown = Cooldown;
    S.Policy.bCanFeint = bCanFeint;
    S.Policy.bInterruptibleStartup = true;
    S.Policy.bCanCancelNormalRecovery = true;
    S.Policy.bCanCancelByDodgeInStartup = true;
    S.Policy.bCanCancelByGuardInStartup = true;
    S.Policy.bSupportsBuffer = false;
    S.Policy.bAllowAirborne = false;
    S.Policy.CastMoveSpeedMultiplier = 0.;
    S.Policy.bCountsAsHostile = true;
    S.DisplayName = DisplayName;
    S.ShortSummary = ShortSummary;
    S.MontageKey = MontageKey;
    return S;
}

FSkillWindow MakeMeleeWindow(uint16 HitIndex, double Start, double End, int32 Raw, const FDeliverySpec& Box, bool bBlock = true, bool bParry = true, bool bInterrupt = false)
{
    FSkillWindow W;
    W.HitIndex = HitIndex;
    W.ActiveStart = Start;
    W.ActiveEnd = End;
    W.RawDamage = Raw;
    W.Delivery = Box;
    W.bBlockable = bBlock;
    W.bParryable = bParry;
    W.bInterrupt = bInterrupt;
    return W;
}
}

TArray<FSkillDefinition> BuildKiemVuCatalog()
{
    TArray<FSkillDefinition> Out;
    Out.Reserve(14);

    // 1. KV_HuTram (Q) — U03 parity, Feint enabled
    {
        auto S = MakeKiemVuBase(TEXT("KV_HuTram"), KiemVuCode::HuTram, ESpecTag::Base,
            TEXT("Hư Trảm"), TEXT("Đòn chém áp lực có thể hủy giả đòn (Feint) trong startup."),
            TEXT("KV_HuTram"), 0.80, 20., 4.0, true);
        S.LegacyActionId = 3;
        S.Windows.Add(MakeMeleeWindow(0, 0.30, 0.40, 100, MakeBox(2.0, 1.2, 1.8), true, true, false));
        Out.Add(MoveTemp(S));
    }

    // 2. KV_PhaThe (E) — U03 parity, direct-hit Interrupt
    {
        auto S = MakeKiemVuBase(TEXT("KV_PhaThe"), KiemVuCode::PhaThe, ESpecTag::Base,
            TEXT("Phá Thế"), TEXT("Đòn đâm ngắt startup và nạp đạn đối thủ khi trúng trực tiếp."),
            TEXT("KV_PhaThe"), 0.75, 25., 6.0, false);
        S.LegacyActionId = 4;
        S.Windows.Add(MakeMeleeWindow(0, 0.25, 0.35, 80, MakeBox(2.0, 1.2, 1.8), true, true, true));
        Out.Add(MoveTemp(S));
    }

    // 3. KV_TruyPhong (R) — Gap closer 5.0m dash
    {
        auto S = MakeKiemVuBase(TEXT("KV_TruyPhong"), KiemVuCode::TruyPhong, ESpecTag::Base,
            TEXT("Truy Phong"), TEXT("Lướt áp sát 5,0 m rồi chém cắt góc đối thủ."),
            TEXT("KV_TruyPhong"), 0.70, 25., 7.0, false);
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.08;
        S.Motion.EndOffsetSeconds = 0.28;
        S.Motion.DistanceCm = MetersToCentimeters(5.0);
        S.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        S.Motion.bStopOnPawnContact = true;
        S.Windows.Add(MakeMeleeWindow(0, 0.20, 0.32, 90, MakeBox(2.2, 1.3, 1.8), true, true, false));
        Out.Add(MoveTemp(S));
    }

    // 4. KV_PhanKiem (F) — ParryCounter exploit (base weak 65 / enhanced 135 PvE, 115 PvP + Slow, unparryable)
    {
        auto S = MakeKiemVuBase(TEXT("KV_PhanKiem"), KiemVuCode::PhanKiem, ESpecTag::Base,
            TEXT("Phản Kiếm"), TEXT("Tiêu thụ ParryCounterReady để phản công nhanh, không thể parry và làm chậm."),
            TEXT("KV_PhanKiem"), 0.75, 20., 5.0, false);
        const auto Box = MakeBox(2.2, 1.5, 1.8);
        S.Windows.Add(MakeMeleeWindow(0, 0.26, 0.34, 65, Box, true, true, false));

        S.TagEnhancement.bEnabled = true;
        S.TagEnhancement.ConsumeTag = ESkillTag::ParryCounterReady;
        S.TagEnhancement.Duration = 0.67;
        auto EnhW = MakeMeleeWindow(0, 0.18, 0.26, 135, Box, true, false, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.30;
        Slow.DurationSeconds = 1.5;
        Slow.SourceKey = KiemVuCode::PhanKiem;
        EnhW.OnHitTargetEffects.Add(Slow);
        S.TagEnhancement.Windows.Add(MoveTemp(EnhW));
        S.TagEnhancement.PvPOverride.bHasOverride = true;
        S.TagEnhancement.PvPOverride.WindowRawDamages = {115};
        S.TagEnhancement.PvPOverride.SlowFraction = 0.25;
        S.TagEnhancement.PvPOverride.SlowDurationSeconds = 1.2;
        S.TagEnhancement.PvPOverride.SummaryNote = TEXT("PvP (có Parry): Raw 115, Slow 25% / 1,2s.");
        Out.Add(MoveTemp(S));
    }

    // 5. KV_LienTram (1) — 3-hit pressure (40 + 45 + 65 = 150)
    {
        auto S = MakeKiemVuBase(TEXT("KV_LienTram"), KiemVuCode::LienTram, ESpecTag::Base,
            TEXT("Liên Trảm"), TEXT("Chuỗi 3 nhát liên hoàn ép mạnh Posture khi đối thủ đỡ."),
            TEXT("KV_LienTram"), 0.95, 30., 8.0, false);
        const auto Box = MakeBox(2.0, 1.4, 1.8);
        S.Windows.Add(MakeMeleeWindow(0, 0.22, 0.28, 40, Box, true, true, false));
        S.Windows.Add(MakeMeleeWindow(1, 0.36, 0.42, 45, Box, true, true, false));
        S.Windows.Add(MakeMeleeWindow(2, 0.52, 0.60, 65, Box, true, true, false));
        Out.Add(MoveTemp(S));
    }

    // 6. KV_HoanhTao (2) — 180-deg wide sweep cone R=2.4m, Feint enabled
    {
        auto S = MakeKiemVuBase(TEXT("KV_HoanhTao"), KiemVuCode::HoanhTao, ESpecTag::Base,
            TEXT("Hoành Tảo"), TEXT("Quét cung ngang 180 độ bán kính 2,4 m, cho phép Feint trong startup."),
            TEXT("KV_HoanhTao"), 0.90, 25., 7.5, true);
        FDeliverySpec Cone;
        Cone.Kind = EDeliveryKind::MeleeCone;
        Cone.RadiusCm = MetersToCentimeters(2.4);
        Cone.HalfAngleDeg = 90.;
        Cone.HeightCm = MetersToCentimeters(1.8);
        S.Windows.Add(MakeMeleeWindow(0, 0.35, 0.47, 110, Cone, true, true, false));
        Out.Add(MoveTemp(S));
    }

    // 7. KV_ThoatThan (3) — Disengage slash + 4.0m backward motion
    {
        auto S = MakeKiemVuBase(TEXT("KV_ThoatThan"), KiemVuCode::ThoatThan, ESpecTag::Base,
            TEXT("Thoát Thân Trảm"), TEXT("Chém chặn ngắn rồi nhảy lùi 4,0 m thoát bẫy hoặc vị trí bất lợi (0 i-frame)."),
            TEXT("KV_ThoatThan"), 0.62, 20., 9.0, false);
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.20;
        S.Motion.EndOffsetSeconds = 0.44;
        S.Motion.DistanceCm = MetersToCentimeters(4.0);
        S.Motion.DirectionMode = EMotionDirectionMode::AimBackward;
        S.Motion.bStopOnPawnContact = true;
        S.Windows.Add(MakeMeleeWindow(0, 0.16, 0.24, 55, MakeBox(1.6, 1.4, 1.8), true, true, false));
        Out.Add(MoveTemp(S));
    }

    // 8. KV_PhaGiap (4) — Guard-piercing unblockable/unparryable thrust, Feint enabled
    {
        auto S = MakeKiemVuBase(TEXT("KV_PhaGiap"), KiemVuCode::PhaGiap, ESpecTag::Base,
            TEXT("Phá Giáp Kiếm"), TEXT("Đòn đâm dài xuyên đỡ và không thể parry; startup chậm 0,46s, Feint được."),
            TEXT("KV_PhaGiap"), 1.02, 30., 10.0, true);
        S.Windows.Add(MakeMeleeWindow(0, 0.46, 0.56, 115, MakeBox(2.6, 0.9, 1.8), false, false, false));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.WindowRawDamages = {100};
        S.PvPOverride.SummaryNote = TEXT("PvP: Raw 100.");
        Out.Add(MoveTemp(S));
    }

    // 9. KV_KiemKhi (Reserve) — Horizontal sword-wave projectile 16 m/s, 10m range, R=0.45m, blockable, non-parryable
    {
        auto S = MakeKiemVuBase(TEXT("KV_KiemKhi"), KiemVuCode::KiemKhi, ESpecTag::Base,
            TEXT("Kiếm Khí Xung"), TEXT("Phóng luồng kiếm khí ngang tầm 10 m, tường chặn, đỡ được nhưng không thể parry."),
            TEXT("KV_KiemKhi"), 0.78, 25., 8.0, false);
        FDeliverySpec Proj;
        Proj.Kind = EDeliveryKind::Projectile;
        Proj.SpeedCmPerSec = MetersToCentimeters(16.0);
        Proj.MaxRangeCm = MetersToCentimeters(10.0);
        Proj.ProjectileRadiusCm = MetersToCentimeters(0.45);
        Proj.MaxPierce = 1;
        Proj.bHorizontalProjectile = true;
        S.Windows.Add(MakeMeleeWindow(0, 0.32, 0.36, 75, Proj, true, false, false));
        Out.Add(MoveTemp(S));
    }

    // 10. KV_ChanKiem (Reserve) — Short hilt strike + Stun 0.90s PvE / 0.70s PvP
    {
        auto S = MakeKiemVuBase(TEXT("KV_ChanKiem"), KiemVuCode::ChanKiem, ESpecTag::Base,
            TEXT("Chấn Kiếm"), TEXT("Đập chuôi kiếm tầm gần gây Choáng 0,90s khi trúng trực tiếp (đỡ chặn được)."),
            TEXT("KV_ChanKiem"), 0.80, 30., 12.0, false);
        auto W = MakeMeleeWindow(0, 0.30, 0.38, 50, MakeBox(1.7, 1.1, 1.8), true, true, false);
        FEffectSpec Stun;
        Stun.Kind = EEffectKind::HardCC;
        Stun.HardCC = U03::EHardCC::Stun;
        Stun.DurationSeconds = 0.90;
        Stun.SourceKey = KiemVuCode::ChanKiem;
        W.OnHitTargetEffects.Add(Stun);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.CCDurationSeconds = 0.70;
        S.PvPOverride.SummaryNote = TEXT("PvP: Stun 0,70s.");
        Out.Add(MoveTemp(S));
    }

    // 11. SpecA (Phản Công): KV_NghichTram — replaces KV_PhanKiem
    {
        auto S = MakeKiemVuBase(TEXT("KV_NghichTram"), KiemVuCode::NghichTram, ESpecTag::SpecA,
            TEXT("Nghịch Trảm"), TEXT("[Phản Công] Tiêu thụ ParryCounterReady chém 2 nhát không thể parry, nhát 1 hồi 15 Energy."),
            TEXT("KV_NghichTram"), 0.85, 20., 6.5, false);
        S.ReplacesSkillId = {FName(TEXT("KV_PhanKiem")), KiemVuCode::PhanKiem};
        const auto Box = MakeBox(2.2, 1.5, 1.8);
        S.Windows.Add(MakeMeleeWindow(0, 0.34, 0.42, 60, Box, true, true, false));

        S.TagEnhancement.bEnabled = true;
        S.TagEnhancement.ConsumeTag = ESkillTag::ParryCounterReady;
        S.TagEnhancement.Duration = 0.78;
        auto EnhW0 = MakeMeleeWindow(0, 0.18, 0.25, 75, Box, true, false, false);
        FEffectSpec Restore;
        Restore.Kind = EEffectKind::EnergyRestore;
        Restore.bTargetSelf = true;
        Restore.Magnitude = 15.;
        Restore.SourceKey = KiemVuCode::NghichTram;
        EnhW0.OnHitSelfEffects.Add(Restore);
        auto EnhW1 = MakeMeleeWindow(1, 0.32, 0.40, 85, Box, true, false, false);
        S.TagEnhancement.Windows.Add(MoveTemp(EnhW0));
        S.TagEnhancement.Windows.Add(MoveTemp(EnhW1));
        S.TagEnhancement.PvPOverride.bHasOverride = true;
        S.TagEnhancement.PvPOverride.WindowRawDamages = {65, 75};
        S.TagEnhancement.PvPOverride.SummaryNote = TEXT("PvP (có Parry): 65+75 (140).");
        Out.Add(MoveTemp(S));
    }

    // 12. SpecA (Phản Công): KV_DichBo — replaces KV_TruyPhong
    {
        auto S = MakeKiemVuBase(TEXT("KV_DichBo"), KiemVuCode::DichBo, ESpecTag::SpecA,
            TEXT("Dịch Bộ Phản Thế"), TEXT("[Phản Công] Lướt ngắn 3,0 m, chém và tạo Khiên 120 trong 2,0s."),
            TEXT("KV_DichBo"), 0.64, 25., 7.5, false);
        S.ReplacesSkillId = {FName(TEXT("KV_TruyPhong")), KiemVuCode::TruyPhong};
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.06;
        S.Motion.EndOffsetSeconds = 0.24;
        S.Motion.DistanceCm = MetersToCentimeters(3.0);
        S.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        S.Motion.bStopOnPawnContact = true;
        S.Windows.Add(MakeMeleeWindow(0, 0.16, 0.26, 70, MakeBox(2.0, 1.3, 1.8), true, true, false));
        FEffectSpec Shield;
        Shield.Kind = EEffectKind::Shield;
        Shield.bTargetSelf = true;
        Shield.Magnitude = 120.;
        Shield.DurationSeconds = 2.0;
        Shield.SourceKey = KiemVuCode::DichBo;
        S.OnCastSelfEffects.Add(Shield);
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.ShieldCapacity = 90;
        S.PvPOverride.ShieldDurationSeconds = 1.8;
        S.PvPOverride.SummaryNote = TEXT("PvP: Khiên 90 / 1,8s.");
        Out.Add(MoveTemp(S));
    }

    // 13. SpecB (Truy Kích): KV_XungPhong — replaces KV_PhanKiem
    {
        auto S = MakeKiemVuBase(TEXT("KV_XungPhong"), KiemVuCode::XungPhong, ESpecTag::SpecB,
            TEXT("Xung Phong Trảm"), TEXT("[Truy Kích] Lướt đuổi 4,0 m và chém gây làm chậm 35% trong 1,5s."),
            TEXT("KV_XungPhong"), 0.72, 25., 6.5, false);
        S.ReplacesSkillId = {FName(TEXT("KV_PhanKiem")), KiemVuCode::PhanKiem};
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.08;
        S.Motion.EndOffsetSeconds = 0.26;
        S.Motion.DistanceCm = MetersToCentimeters(4.0);
        S.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        S.Motion.bStopOnPawnContact = true;
        auto W = MakeMeleeWindow(0, 0.24, 0.34, 85, MakeBox(2.2, 1.3, 1.8), true, true, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.35;
        Slow.DurationSeconds = 1.5;
        Slow.SourceKey = KiemVuCode::XungPhong;
        W.OnHitTargetEffects.Add(Slow);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.SlowFraction = 0.25;
        S.PvPOverride.SlowDurationSeconds = 1.2;
        S.PvPOverride.SummaryNote = TEXT("PvP: Slow 25% / 1,2s.");
        Out.Add(MoveTemp(S));
    }

    // 14. SpecB (Truy Kích): KV_DoanMach — replaces KV_ThoatThan
    {
        auto S = MakeKiemVuBase(TEXT("KV_DoanMach"), KiemVuCode::DoanMach, ESpecTag::SpecB,
            TEXT("Đoạn Mạch Kích"), TEXT("[Truy Kích] Đâm lao 2,0 m gây Chảy Máu 15×4 mỗi 1s; cho phép Feint trong startup."),
            TEXT("KV_DoanMach"), 0.76, 25., 8.5, true);
        S.ReplacesSkillId = {FName(TEXT("KV_ThoatThan")), KiemVuCode::ThoatThan};
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.08;
        S.Motion.EndOffsetSeconds = 0.22;
        S.Motion.DistanceCm = MetersToCentimeters(2.0);
        S.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        S.Motion.bStopOnPawnContact = true;
        auto W = MakeMeleeWindow(0, 0.26, 0.35, 70, MakeBox(2.3, 1.0, 1.8), true, true, false);
        FEffectSpec Bleed;
        Bleed.Kind = EEffectKind::DoT;
        Bleed.Magnitude = 15.;
        Bleed.IntervalSeconds = 1.0;
        Bleed.Ticks = 4;
        Bleed.SourceKey = KiemVuCode::DoanMach;
        W.OnHitTargetEffects.Add(Bleed);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.DoTTickDamage = 12.;
        S.PvPOverride.SummaryNote = TEXT("PvP: DoT 12×4 (48).");
        Out.Add(MoveTemp(S));
    }

    return Out;
}

void RegisterKiemVuCatalog(FSkillRegistry& Registry)
{
    for (const auto& Def : BuildKiemVuCatalog()) Registry.Register(Def);
}

TArray<FSkillId> DefaultKiemVuSlots(ESpecTag Spec)
{
    TArray<FSkillId> Slots;
    Slots.Reserve(8);
    Slots.Add({FName(TEXT("KV_HuTram")), KiemVuCode::HuTram});
    Slots.Add({FName(TEXT("KV_PhaThe")), KiemVuCode::PhaThe});
    if (Spec == ESpecTag::SpecA)
    {
        Slots.Add({FName(TEXT("KV_DichBo")), KiemVuCode::DichBo});
        Slots.Add({FName(TEXT("KV_NghichTram")), KiemVuCode::NghichTram});
    }
    else if (Spec == ESpecTag::SpecB)
    {
        Slots.Add({FName(TEXT("KV_TruyPhong")), KiemVuCode::TruyPhong});
        Slots.Add({FName(TEXT("KV_XungPhong")), KiemVuCode::XungPhong});
    }
    else
    {
        Slots.Add({FName(TEXT("KV_TruyPhong")), KiemVuCode::TruyPhong});
        Slots.Add({FName(TEXT("KV_PhanKiem")), KiemVuCode::PhanKiem});
    }
    Slots.Add({FName(TEXT("KV_LienTram")), KiemVuCode::LienTram});
    Slots.Add({FName(TEXT("KV_HoanhTao")), KiemVuCode::HoanhTao});
    if (Spec == ESpecTag::SpecB)
        Slots.Add({FName(TEXT("KV_DoanMach")), KiemVuCode::DoanMach});
    else
        Slots.Add({FName(TEXT("KV_ThoatThan")), KiemVuCode::ThoatThan});
    Slots.Add({FName(TEXT("KV_PhaGiap")), KiemVuCode::PhaGiap});
    return Slots;
}
}
