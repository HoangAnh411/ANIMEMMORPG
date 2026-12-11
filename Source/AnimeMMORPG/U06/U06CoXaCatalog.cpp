#include "U06CoXaCatalog.h"
#include "Foundation/UnitsAndTime.h"

namespace AnimeMMORPG::U06
{
namespace
{
using AnimeMMORPG::Foundation::MetersToCentimeters;

FSkillDefinition MakeCoXaBase(
    const TCHAR* Name, uint32 Code, ESpecTag Spec,
    const TCHAR* DisplayName, const TCHAR* ShortSummary, const TCHAR* MontageKey,
    double Duration, double Energy, int32 Ammo, double Cooldown,
    bool bCanFeint = false, double CastMoveMult = 0.)
{
    FSkillDefinition S;
    S.Id = {FName(Name), Code};
    S.Version = 1;
    S.Profession = EProfession::CoXa;
    S.Spec = Spec;
    S.Duration = Duration;
    S.EnergyCost = Energy;
    S.AmmoCost = Ammo;
    S.Cooldown = Cooldown;
    S.Policy.bCanFeint = bCanFeint;
    S.Policy.bInterruptibleStartup = true;
    S.Policy.bCanCancelNormalRecovery = true;
    S.Policy.bCanCancelByDodgeInStartup = true;
    S.Policy.bCanCancelByGuardInStartup = false; // CoXa has NO guard/parry
    S.Policy.bSupportsBuffer = false;
    S.Policy.bAllowAirborne = false;
    S.Policy.CastMoveSpeedMultiplier = CastMoveMult;
    S.Policy.bCountsAsHostile = true;
    S.DisplayName = DisplayName;
    S.ShortSummary = ShortSummary;
    S.MontageKey = MontageKey;
    return S;
}

FDeliverySpec MakeProjectile(double SpeedM, double RangeM, double RadiusM, bool bAimSteady = false, double AimSteadyRangeM = 0.)
{
    FDeliverySpec D;
    D.Kind = EDeliveryKind::Projectile;
    D.SpeedCmPerSec = MetersToCentimeters(SpeedM);
    D.MaxRangeCm = MetersToCentimeters(RangeM);
    D.ProjectileRadiusCm = MetersToCentimeters(RadiusM);
    D.MaxPierce = 1;
    D.bHorizontalProjectile = false;
    D.bBenefitsFromAimSteady = bAimSteady;
    D.AimSteadyMaxRangeCm = AimSteadyRangeM > 0. ? MetersToCentimeters(AimSteadyRangeM) : 0.;
    return D;
}

FSkillWindow MakeWindow(uint16 HitIndex, double Start, double End, int32 Raw, const FDeliverySpec& Delivery, bool bBlock = true, bool bInterrupt = false)
{
    FSkillWindow W;
    W.HitIndex = HitIndex;
    W.ActiveStart = Start;
    W.ActiveEnd = End;
    W.RawDamage = Raw;
    W.Delivery = Delivery;
    W.bBlockable = bBlock;
    W.bParryable = false; // Hard U06 rule: ranged projectiles/traps/zones/grenades are NEVER parryable.
    W.bInterrupt = bInterrupt;
    return W;
}
}

TArray<FSkillDefinition> BuildCoXaCatalog()
{
    TArray<FSkillDefinition> Out;
    Out.Reserve(15);

    // 0. CX_BanThuong (Normal LMB shot — 1 ammo, 36 m/s, 28m / 32m AimSteady, +10% AimSteady, 65% walk speed)
    {
        auto S = MakeCoXaBase(TEXT("CX_BanThuong"), CoXaCode::BanThuong, ESpecTag::Base,
            TEXT("Bắn Thường"), TEXT("Bắn đạn cơ khí 3D theo tâm ngắm (1 đạn). Giữ ngắm tăng tầm 32 m và +10% sát thương."),
            TEXT("CX_BanThuong"), 0.42, 0., 1, 0., false, 0.65);
        S.bIsNormalAttack = true;
        S.Policy.bCanCancelNormalRecovery = false;
        S.Policy.bSupportsBuffer = true;
        S.Windows.Add(MakeWindow(0, 0.12, 0.16, 55, MakeProjectile(36., 28., 0.10, true, 32.), true, false));
        Out.Add(MoveTemp(S));
    }

    // 1. CX_XuyenGiap (Q) — Sniper guard-pierce shot, Feint enabled, AimSteady +10%
    {
        auto S = MakeCoXaBase(TEXT("CX_XuyenGiap"), CoXaCode::XuyenGiap, ESpecTag::Base,
            TEXT("Đạn Xuyên Giáp"), TEXT("Phát bắn tỉa xuyên đỡ, không thể parry, có tia cảnh báo; Feint được trong startup và hưởng +10% AimSteady."),
            TEXT("CX_XuyenGiap"), 0.88, 25., 2, 6.0, true, 0.);
        S.Windows.Add(MakeWindow(0, 0.42, 0.46, 125, MakeProjectile(48., 30., 0.12, true, 30.), false, false));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.WindowRawDamages = {105};
        S.PvPOverride.SummaryNote = TEXT("PvP: Raw 105.");
        Out.Add(MoveTemp(S));
    }

    // 2. CX_LienXa (E) — 3-round burst (45x3 PvE / 40x3 PvP), 50% cast move speed
    {
        auto S = MakeCoXaBase(TEXT("CX_LienXa"), CoXaCode::LienXa, ESpecTag::Base,
            TEXT("Loạt Bắn Liên Thanh"), TEXT("Xả 3 viên liên tiếp ép mạnh Posture đối thủ, di chuyển chậm 50% khi bắn."),
            TEXT("CX_LienXa"), 0.78, 20., 3, 6.5, false, 0.50);
        const auto Proj = MakeProjectile(38., 24., 0.10, false, 0.);
        S.Windows.Add(MakeWindow(0, 0.18, 0.22, 45, Proj, true, false));
        S.Windows.Add(MakeWindow(1, 0.30, 0.34, 45, Proj, true, false));
        S.Windows.Add(MakeWindow(2, 0.42, 0.46, 45, Proj, true, false));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.WindowRawDamages = {40, 40, 40};
        S.PvPOverride.SummaryNote = TEXT("PvP: 40×3 (120).");
        Out.Add(MoveTemp(S));
    }

    // 3. CX_TruotLui (R) — 4.5m tactical slide + slowing shot (Slow 25% / 1.2s)
    {
        auto S = MakeCoXaBase(TEXT("CX_TruotLui"), CoXaCode::TruotLui, ESpecTag::Base,
            TEXT("Trượt Lùi Chiến Thuật"), TEXT("Trượt lùi/theo hướng WASD 4,5 m (0 i-frame) kèm 1 phát đạn làm chậm 25% trong 1,2s."),
            TEXT("CX_TruotLui"), 0.52, 25., 1, 8.0, false, 0.);
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.10;
        S.Motion.EndOffsetSeconds = 0.36;
        S.Motion.DistanceCm = MetersToCentimeters(4.5);
        S.Motion.DirectionMode = EMotionDirectionMode::MoveInputOrBackward;
        S.Motion.bStopOnPawnContact = true;
        auto W = MakeWindow(0, 0.10, 0.14, 50, MakeProjectile(34., 16., 0.10, false, 0.), true, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.25;
        Slow.DurationSeconds = 1.2;
        Slow.SourceKey = CoXaCode::TruotLui;
        W.OnHitTargetEffects.Add(Slow);
        S.Windows.Add(MoveTemp(W));
        Out.Add(MoveTemp(S));
    }

    // 4. CX_BayGiamToc (F) — Wire trap (range 8m, Arm 0.60s, Dur 15s, R=1.6m, max 2, Slow 50%/2.5s PvE, 40%/2.0s PvP)
    {
        auto S = MakeCoXaBase(TEXT("CX_BayGiamToc"), CoXaCode::BayGiamToc, ESpecTag::Base,
            TEXT("Bẫy Dây Cơ Khí"), TEXT("Đặt bẫy dây (tối đa 2) kích hoạt sau 0,60s gây 75 sát thương và làm chậm 50% trong 2,5s."),
            TEXT("CX_BayGiamToc"), 0.55, 20., 0, 8.0, false, 0.);
        FDeliverySpec Trap;
        Trap.Kind = EDeliveryKind::Trap;
        Trap.DeployMaxRangeCm = MetersToCentimeters(8.0);
        Trap.ArmDelaySeconds = 0.60;
        Trap.DurationSeconds = 15.0;
        Trap.RadiusCm = MetersToCentimeters(1.6);
        Trap.EffectRadiusCm = MetersToCentimeters(1.6);
        Trap.HeightCm = MetersToCentimeters(1.8);
        Trap.MaxActivePerCaster = 2;
        Trap.TrapGroupId = 1;
        auto W = MakeWindow(0, 0.25, 0.29, 75, Trap, false, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.50;
        Slow.DurationSeconds = 2.5;
        Slow.SourceKey = CoXaCode::BayGiamToc;
        W.OnHitTargetEffects.Add(Slow);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.SlowFraction = 0.40;
        S.PvPOverride.SlowDurationSeconds = 2.0;
        S.PvPOverride.SummaryNote = TEXT("PvP: Slow 40% / 2,0s.");
        Out.Add(MoveTemp(S));
    }

    // 5. CX_DanNo (1) — Concussion parabolic grenade (18 m/s, range 14m, AoE R=2.5m, Interrupt!)
    {
        auto S = MakeCoXaBase(TEXT("CX_DanNo"), CoXaCode::DanNo, ESpecTag::Base,
            TEXT("Lựu Đạn Chấn Động"), TEXT("Ném lựu đạn parabol nổ AoE 2,5 m gây 85 sát thương và ngắt startup đối thủ nếu không bị đỡ."),
            TEXT("CX_DanNo"), 0.72, 25., 0, 9.0, false, 0.);
        FDeliverySpec Gren;
        Gren.Kind = EDeliveryKind::Projectile;
        Gren.SpeedCmPerSec = MetersToCentimeters(18.0);
        Gren.MaxRangeCm = MetersToCentimeters(14.0);
        Gren.ProjectileRadiusCm = MetersToCentimeters(0.15);
        Gren.GravityCmPerSec2 = 980.;
        Gren.MaxPierce = 1;
        Gren.bExplodeOnImpact = true;
        Gren.ExplodeRadiusCm = MetersToCentimeters(2.5);
        S.Windows.Add(MakeWindow(0, 0.28, 0.32, 85, Gren, true, true));
        Out.Add(MoveTemp(S));
    }

    // 6. CX_NapNhanh (2) — Emergency speed reload (0.55s startup interruptible -> refills 8/8 + +20% speed 1.5s)
    {
        auto S = MakeCoXaBase(TEXT("CX_NapNhanh"), CoXaCode::NapNhanh, ESpecTag::Base,
            TEXT("Thay Băng Khẩn Cấp"), TEXT("Nạp đầy 8/8 viên sau 0,55s và tăng +20% tốc độ chạy trong 1,5s (bị ngắt giữa chừng sẽ mất CD/Energy)."),
            TEXT("CX_NapNhanh"), 0.65, 30., 0, 14.0, false, 0.60);
        S.Policy.bCanCancelReload = true;
        S.Policy.bCountsAsHostile = false;
        FDeliverySpec Util;
        Util.Kind = EDeliveryKind::SelfUtility;
        auto W = MakeWindow(0, 0.55, 0.65, 0, Util, false, false);
        FEffectSpec Refill;
        Refill.Kind = EEffectKind::AmmoAction;
        Refill.bTargetSelf = true;
        Refill.AmmoAction = EAmmoActionKind::RefillFull;
        W.OnHitSelfEffects.Add(Refill);
        FEffectSpec Haste;
        Haste.Kind = EEffectKind::StatMod;
        Haste.bTargetSelf = true;
        Haste.StatMod = EStatModKind::MoveSpeedMultiplier;
        Haste.Magnitude = 0.20;
        Haste.DurationSeconds = 1.5;
        Haste.SourceKey = CoXaCode::NapNhanh;
        W.OnHitSelfEffects.Add(Haste);
        S.Windows.Add(MoveTemp(W));
        Out.Add(MoveTemp(S));
    }

    // 7. CX_VungCam (3) — Suppression zone (range 18m, R=3.0m, Arm 0.50s, Dur 4.0s, Tick 1.0s, 35x4 PvE / 28x4 PvP + Slow 20%)
    {
        auto S = MakeCoXaBase(TEXT("CX_VungCam"), CoXaCode::VungCam, ESpecTag::Base,
            TEXT("Vùng Hỏa Lực Phủ"), TEXT("Triển khai vùng hỏa lực bán kính 3,0 m sau 0,50s, gây 4 tick sát thương và làm chậm 20%."),
            TEXT("CX_VungCam"), 0.75, 30., 1, 12.0, false, 0.);
        FDeliverySpec Zone;
        Zone.Kind = EDeliveryKind::Zone;
        Zone.DeployMaxRangeCm = MetersToCentimeters(18.0);
        Zone.ArmDelaySeconds = 0.50;
        Zone.DurationSeconds = 4.0;
        Zone.TickIntervalSeconds = 1.0;
        Zone.RadiusCm = MetersToCentimeters(3.0);
        Zone.HeightCm = MetersToCentimeters(1.8);
        auto W = MakeWindow(0, 0.32, 0.36, 35, Zone, false, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.20;
        Slow.DurationSeconds = 1.05;
        Slow.SourceKey = CoXaCode::VungCam;
        W.OnHitTargetEffects.Add(Slow);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.WindowRawDamages = {28};
        S.PvPOverride.SummaryNote = TEXT("PvP: 28×4 (112).");
        Out.Add(MoveTemp(S));
    }

    // 8. CX_BayChoang (4) — Shock mine (range 5m, Arm 0.80s, Dur 12s, R=1.5m, max 1, Stun 1.0s PvE / 0.75s PvP)
    {
        auto S = MakeCoXaBase(TEXT("CX_BayChoang"), CoXaCode::BayChoang, ESpecTag::Base,
            TEXT("Mìn Xung Điện"), TEXT("Đặt mìn điện (tối đa 1) kích hoạt sau 0,80s gây 60 sát thương và Choáng 1,0s (X giải được)."),
            TEXT("CX_BayChoang"), 0.62, 30., 0, 14.0, false, 0.);
        FDeliverySpec Mine;
        Mine.Kind = EDeliveryKind::Trap;
        Mine.DeployMaxRangeCm = MetersToCentimeters(5.0);
        Mine.ArmDelaySeconds = 0.80;
        Mine.DurationSeconds = 12.0;
        Mine.RadiusCm = MetersToCentimeters(1.5);
        Mine.EffectRadiusCm = MetersToCentimeters(1.5);
        Mine.HeightCm = MetersToCentimeters(1.8);
        Mine.MaxActivePerCaster = 1;
        Mine.TrapGroupId = 2;
        auto W = MakeWindow(0, 0.30, 0.34, 60, Mine, false, false);
        FEffectSpec Stun;
        Stun.Kind = EEffectKind::HardCC;
        Stun.HardCC = U03::EHardCC::Stun;
        Stun.DurationSeconds = 1.0;
        Stun.SourceKey = CoXaCode::BayChoang;
        W.OnHitTargetEffects.Add(Stun);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.CCDurationSeconds = 0.75;
        S.PvPOverride.SummaryNote = TEXT("PvP: Stun 0,75s.");
        Out.Add(MoveTemp(S));
    }

    // 9. CX_BanChum (Reserve) — Short-range scatter cone (R=6.5m, 50 deg total -> HalfAngle=25, Slow 35%/1.5s)
    {
        auto S = MakeCoXaBase(TEXT("CX_BanChum"), CoXaCode::BanChum, ESpecTag::Base,
            TEXT("Đạn Tán Xạ"), TEXT("Bắn chùm hình quạt 50 độ tầm 6,5 m gây 95 sát thương và làm chậm 35% trong 1,5s."),
            TEXT("CX_BanChum"), 0.68, 20., 2, 7.0, false, 0.);
        FDeliverySpec Cone;
        Cone.Kind = EDeliveryKind::MeleeCone;
        Cone.RadiusCm = MetersToCentimeters(6.5);
        Cone.HalfAngleDeg = 25.;
        Cone.HeightCm = MetersToCentimeters(1.8);
        auto W = MakeWindow(0, 0.22, 0.30, 95, Cone, true, false);
        FEffectSpec Slow;
        Slow.Kind = EEffectKind::Slow;
        Slow.Magnitude = 0.35;
        Slow.DurationSeconds = 1.5;
        Slow.SourceKey = CoXaCode::BanChum;
        W.OnHitTargetEffects.Add(Slow);
        S.Windows.Add(MoveTemp(W));
        Out.Add(MoveTemp(S));
    }

    // 10. CX_DanChay (Reserve) — Thermal DoT shot (60 direct + 18x4 PvE / 14x4 PvP burn DoT)
    {
        auto S = MakeCoXaBase(TEXT("CX_DanChay"), CoXaCode::DanChay, ESpecTag::Base,
            TEXT("Đạn Nhiệt Tích"), TEXT("Bắn đạn nhiệt 38 m/s gây 60 sát thương trực tiếp và thiêu đốt 18×4 mỗi 1,0s (chết dừng ngay)."),
            TEXT("CX_DanChay"), 0.66, 25., 1, 9.0, false, 0.);
        auto W = MakeWindow(0, 0.24, 0.28, 60, MakeProjectile(38., 26., 0.11, false, 0.), true, false);
        FEffectSpec Burn;
        Burn.Kind = EEffectKind::DoT;
        Burn.Magnitude = 18.;
        Burn.IntervalSeconds = 1.0;
        Burn.Ticks = 4;
        Burn.SourceKey = CoXaCode::DanChay;
        W.OnHitTargetEffects.Add(Burn);
        S.Windows.Add(MoveTemp(W));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.DoTTickDamage = 14.;
        S.PvPOverride.SummaryNote = TEXT("PvP: DoT 14×4 (56).");
        Out.Add(MoveTemp(S));
    }

    // 11. SpecA (Cơ Động / Du Kích): CX_NhayBat — replaces CX_BayChoang
    {
        auto S = MakeCoXaBase(TEXT("CX_NhayBat"), CoXaCode::NhayBat, ESpecTag::SpecA,
            TEXT("Nhảy Bật Phản Lực"), TEXT("[Cơ Động] Bật lùi 5,5 m (0 i-frame) và tự nạp ngay 2 viên đạn khi hoàn tất."),
            TEXT("CX_NhayBat"), 0.50, 25., 0, 10.0, false, 0.);
        S.ReplacesSkillId = {FName(TEXT("CX_BayChoang")), CoXaCode::BayChoang};
        S.StartupOverrideSeconds = 0.08;
        S.Policy.bCanCancelReload = true;
        S.Policy.bCountsAsHostile = false;
        S.Motion.bEnabled = true;
        S.Motion.StartOffsetSeconds = 0.08;
        S.Motion.EndOffsetSeconds = 0.36;
        S.Motion.DistanceCm = MetersToCentimeters(5.5);
        S.Motion.DirectionMode = EMotionDirectionMode::AimBackward;
        S.Motion.bStopOnPawnContact = true;
        FDeliverySpec Util;
        Util.Kind = EDeliveryKind::SelfUtility;
        auto W = MakeWindow(0, 0.49, 0.50, 0, Util, false, false);
        FEffectSpec Refill2;
        Refill2.Kind = EEffectKind::AmmoAction;
        Refill2.bTargetSelf = true;
        Refill2.AmmoAction = EAmmoActionKind::RefillDelta;
        Refill2.Magnitude = 2.;
        W.OnHitSelfEffects.Add(Refill2);
        S.Windows.Add(MoveTemp(W));
        Out.Add(MoveTemp(S));
    }

    // 12. SpecA (Cơ Động / Du Kích): CX_TapKichChay — replaces CX_VungCam (4 shots @ 85% move speed)
    {
        auto S = MakeCoXaBase(TEXT("CX_TapKichChay"), CoXaCode::TapKichChay, ESpecTag::SpecA,
            TEXT("Bắn Di Chuyển"), TEXT("[Cơ Động] Vừa chạy 85% tốc độ vừa xả 4 viên đạn liên tiếp (35×4 PvE / 30×4 PvP)."),
            TEXT("CX_TapKichChay"), 0.84, 25., 4, 7.5, false, 0.85);
        S.ReplacesSkillId = {FName(TEXT("CX_VungCam")), CoXaCode::VungCam};
        const auto Proj = MakeProjectile(36., 22., 0.10, false, 0.);
        S.Windows.Add(MakeWindow(0, 0.16, 0.20, 35, Proj, true, false));
        S.Windows.Add(MakeWindow(1, 0.32, 0.36, 35, Proj, true, false));
        S.Windows.Add(MakeWindow(2, 0.48, 0.52, 35, Proj, true, false));
        S.Windows.Add(MakeWindow(3, 0.64, 0.68, 35, Proj, true, false));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.WindowRawDamages = {30, 30, 30, 30};
        S.PvPOverride.SummaryNote = TEXT("PvP: 30×4 (120).");
        Out.Add(MoveTemp(S));
    }

    // 13. SpecB (Bẫy / Cơ Giới Sư): CX_BayKep — replaces CX_TruotLui (2 parallel wire traps ±1.5m, Arm 0.45s, max 3, RehitLock 0.40s)
    {
        auto S = MakeCoXaBase(TEXT("CX_BayKep"), CoXaCode::BayKep, ESpecTag::SpecB,
            TEXT("Bẫy Liên Hoàn"), TEXT("[Bẫy] Đặt cùng lúc 2 bẫy dây song song cách ±1,5 m (tối đa 3, Arm 0,45s, chống nổ chồng 0,4s)."),
            TEXT("CX_BayKep"), 0.56, 25., 0, 9.0, false, 0.);
        S.ReplacesSkillId = {FName(TEXT("CX_TruotLui")), CoXaCode::TruotLui};
        auto MakeDualTrap = [&](uint16 HitIdx, double OffsetYM)
        {
            FDeliverySpec T;
            T.Kind = EDeliveryKind::Trap;
            T.DeployMaxRangeCm = MetersToCentimeters(8.0);
            T.DeployLocalOffsetCm = FVector(0., MetersToCentimeters(OffsetYM), 0.);
            T.ArmDelaySeconds = 0.45;
            T.DurationSeconds = 15.0;
            T.RadiusCm = MetersToCentimeters(1.6);
            T.EffectRadiusCm = MetersToCentimeters(1.6);
            T.HeightCm = MetersToCentimeters(1.8);
            T.MaxActivePerCaster = 3;
            T.TrapGroupId = 1;
            T.RehitLockSeconds = 0.40;
            auto W = MakeWindow(HitIdx, 0.24, 0.28, 70, T, false, false);
            FEffectSpec Slow;
            Slow.Kind = EEffectKind::Slow;
            Slow.Magnitude = 0.55;
            Slow.DurationSeconds = 2.8;
            Slow.SourceKey = CoXaCode::BayKep;
            W.OnHitTargetEffects.Add(Slow);
            return W;
        };
        S.Windows.Add(MakeDualTrap(0, -1.5));
        S.Windows.Add(MakeDualTrap(1, +1.5));
        S.PvPOverride.bHasOverride = true;
        S.PvPOverride.SlowFraction = 0.45;
        S.PvPOverride.SlowDurationSeconds = 2.2;
        S.PvPOverride.SummaryNote = TEXT("PvP: Slow 45% / 2,2s.");
        Out.Add(MoveTemp(S));
    }

    // 14. SpecB (Bẫy / Cơ Giới Sư): CX_VungMin — replaces CX_LienXa (3 triangle mines R=2.2m, Arm 0.70s, RehitLock 0.50s)
    {
        auto S = MakeCoXaBase(TEXT("CX_VungMin"), CoXaCode::VungMin, ESpecTag::SpecB,
            TEXT("Trận Địa Mìn Rải"), TEXT("[Bẫy] Rải 3 cụm mìn tam giác bán kính 2,2 m (Arm 0,70s, chống nổ chồng 0,5s)."),
            TEXT("CX_VungMin"), 0.74, 30., 0, 11.0, false, 0.);
        S.ReplacesSkillId = {FName(TEXT("CX_LienXa")), CoXaCode::LienXa};
        const FVector OffsetsM[3] = {
            FVector(2.2, 0.0, 0.0),
            FVector(-1.1, -1.905, 0.0),
            FVector(-1.1, +1.905, 0.0),
        };
        for (uint16 I = 0; I < 3; ++I)
        {
            FDeliverySpec M;
            M.Kind = EDeliveryKind::Trap;
            M.DeployMaxRangeCm = MetersToCentimeters(10.0);
            M.DeployLocalOffsetCm = FVector(MetersToCentimeters(OffsetsM[I].X), MetersToCentimeters(OffsetsM[I].Y), 0.);
            M.ArmDelaySeconds = 0.70;
            M.DurationSeconds = 12.0;
            M.RadiusCm = MetersToCentimeters(1.3);
            M.EffectRadiusCm = MetersToCentimeters(1.3);
            M.HeightCm = MetersToCentimeters(1.8);
            M.MaxActivePerCaster = 3;
            M.TrapGroupId = 3;
            M.RehitLockSeconds = 0.50;
            auto W = MakeWindow(I, 0.32, 0.36, 55, M, false, false);
            FEffectSpec Slow;
            Slow.Kind = EEffectKind::Slow;
            Slow.Magnitude = 0.30;
            Slow.DurationSeconds = 1.5;
            Slow.SourceKey = CoXaCode::VungMin;
            W.OnHitTargetEffects.Add(Slow);
            S.Windows.Add(MoveTemp(W));
        }
        Out.Add(MoveTemp(S));
    }

    return Out;
}

void RegisterCoXaCatalog(FSkillRegistry& Registry)
{
    for (const auto& Def : BuildCoXaCatalog()) Registry.Register(Def);
}

TArray<FSkillId> DefaultCoXaSlots(ESpecTag Spec)
{
    TArray<FSkillId> Slots;
    Slots.Reserve(8);
    Slots.Add({FName(TEXT("CX_XuyenGiap")), CoXaCode::XuyenGiap});
    if (Spec == ESpecTag::SpecB)
    {
        Slots.Add({FName(TEXT("CX_VungMin")), CoXaCode::VungMin});
        Slots.Add({FName(TEXT("CX_BayKep")), CoXaCode::BayKep});
    }
    else
    {
        Slots.Add({FName(TEXT("CX_LienXa")), CoXaCode::LienXa});
        Slots.Add({FName(TEXT("CX_TruotLui")), CoXaCode::TruotLui});
    }
    Slots.Add({FName(TEXT("CX_BayGiamToc")), CoXaCode::BayGiamToc});
    Slots.Add({FName(TEXT("CX_DanNo")), CoXaCode::DanNo});
    Slots.Add({FName(TEXT("CX_NapNhanh")), CoXaCode::NapNhanh});
    if (Spec == ESpecTag::SpecA)
    {
        Slots.Add({FName(TEXT("CX_TapKichChay")), CoXaCode::TapKichChay});
        Slots.Add({FName(TEXT("CX_NhayBat")), CoXaCode::NhayBat});
    }
    else
    {
        Slots.Add({FName(TEXT("CX_VungCam")), CoXaCode::VungCam});
        Slots.Add({FName(TEXT("CX_BayChoang")), CoXaCode::BayChoang});
    }
    return Slots;
}
}
