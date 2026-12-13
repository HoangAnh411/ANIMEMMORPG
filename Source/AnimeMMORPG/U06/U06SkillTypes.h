#pragma once

#include "CoreMinimal.h"
#include "U03/U03DefenseModel.h"

// Pure C++ data-driven skill/effect/resource definitions for U06.01.
// Zero UObject, world, input, or animation-notify dependency.
namespace AnimeMMORPG::U06
{
enum class EProfession : uint8 { KiemVu = 0, CoXa = 1, Monster = 2 };
enum class ERuleSet : uint8 { PvE = 0, PvP = 1 };
enum class ESpecTag : uint8 { Base = 0, SpecA = 1, SpecB = 2 };
enum class EDeliveryKind : uint8 { MeleeBox = 0, MeleeCone = 1, AoESphere = 2, Projectile = 3, Trap = 4, Zone = 5, SelfUtility = 6 };
enum class EMotionDirectionMode : uint8 { AimForward = 0, AimBackward = 1, MoveInputOrBackward = 2 };
enum class EEffectKind : uint8 { None = 0, Damage = 1, DoT = 2, Heal = 3, Shield = 4, HardCC = 5, Slow = 6, StatMod = 7, StateTag = 8, AmmoAction = 9, EnergyRestore = 10 };
enum class EStatModKind : uint8 { AttackFactor = 0, Defense = 1, CritChance = 2, MoveSpeedMultiplier = 3 };
enum class EAmmoActionKind : uint8 { RefillFull = 0, RefillDelta = 1 };
enum class ESkillTag : uint8 { None = 0, ParryCounterReady = 1, AimSteady = 2, MarkedTarget = 3 };

struct FClassCapabilities
{
    bool bHasGuard = true;
    bool bHasParry = true;
    bool bHasAimMode = false;
    bool bUsesAmmo = false;
    int32 MaxAmmo = 0;
    double ReloadDurationSeconds = 0.;
    double ReloadMoveSpeedCmPerSec = 300.;
    double AimMoveSpeedCmPerSec = 250.;
    double ParryCounterWindowSeconds = 1.20;

    static FClassCapabilities ForProfession(EProfession Profession, ESpecTag Spec = ESpecTag::Base)
    {
        FClassCapabilities Out;
        if (Profession == EProfession::KiemVu)
        {
            Out.bHasGuard = true;
            Out.bHasParry = true;
            Out.bHasAimMode = false;
            Out.bUsesAmmo = false;
            Out.MaxAmmo = 0;
            Out.ReloadDurationSeconds = 0.;
            Out.ParryCounterWindowSeconds = (Spec == ESpecTag::SpecA) ? 1.40 : 1.20;
        }
        else if (Profession == EProfession::CoXa)
        {
            // Hard architectural guarantee (U06.08): CoXa NEVER has Guard or Parry.
            Out.bHasGuard = false;
            Out.bHasParry = false;
            Out.bHasAimMode = true;
            Out.bUsesAmmo = true;
            Out.MaxAmmo = 8;
            Out.ReloadDurationSeconds = 1.50;
            Out.ReloadMoveSpeedCmPerSec = 300.;
            Out.AimMoveSpeedCmPerSec = 250.;
            Out.ParryCounterWindowSeconds = 0.;
        }
        else
        {
            Out.bHasGuard = false;
            Out.bHasParry = false;
            Out.bHasAimMode = false;
            Out.bUsesAmmo = false;
            Out.MaxAmmo = 0;
            Out.ReloadDurationSeconds = 0.;
            Out.ParryCounterWindowSeconds = 0.;
        }
        return Out;
    }
};

struct FSkillId
{
    FName Name = NAME_None;
    uint32 Code = 0;

    bool IsValid() const { return Code != 0 && !Name.IsNone(); }
    bool operator==(const FSkillId& Other) const { return Code == Other.Code && Name == Other.Name; }
    bool operator!=(const FSkillId& Other) const { return !(*this == Other); }
};

struct FDeliverySpec
{
    EDeliveryKind Kind = EDeliveryKind::MeleeBox;
    // MeleeBox parameters (cm, feet-origin). Defaults match U02/U03 reference sword.
    FVector HalfExtentsCm = FVector(100., 60., 90.);
    FVector CenterFromFeetCm = FVector(100., 0., 90.);
    // MeleeCone / AoESphere / Trap / Zone parameters (cm / deg).
    double RadiusCm = 200.;
    double HalfAngleDeg = 90.;
    double HeightCm = 180.;
    // Projectile parameters (cm / s).
    double SpeedCmPerSec = 3600.;
    double ProjectileRadiusCm = 10.;
    double MaxRangeCm = 2800.;
    double GravityCmPerSec2 = 0.;
    int32 MaxPierce = 1;
    bool bHorizontalProjectile = false;
    bool bBenefitsFromAimSteady = false;
    double AimSteadyMaxRangeCm = 0.;
    bool bExplodeOnImpact = false;
    double ExplodeRadiusCm = 0.;
    // Trap & Zone parameters.
    double DeployMaxRangeCm = 800.;
    FVector DeployLocalOffsetCm = FVector::ZeroVector;
    double ArmDelaySeconds = 0.60;
    double DurationSeconds = 15.0;
    double TickIntervalSeconds = 1.0;
    double EffectRadiusCm = 160.;
    int32 MaxActivePerCaster = 2;
    double RehitLockSeconds = 0.;
    uint8 TrapGroupId = 0;
};

struct FMotionSpec
{
    bool bEnabled = false;
    double StartOffsetSeconds = 0.;
    double EndOffsetSeconds = 0.;
    double DistanceCm = 0.;
    EMotionDirectionMode DirectionMode = EMotionDirectionMode::AimForward;
    bool bStopOnPawnContact = true;

    double SpeedCmPerSec() const
    {
        const double Span = EndOffsetSeconds - StartOffsetSeconds;
        return (bEnabled && Span > 0. && DistanceCm > 0.) ? (DistanceCm / Span) : 0.;
    }
};

struct FEffectSpec
{
    EEffectKind Kind = EEffectKind::None;
    bool bTargetSelf = false;
    double Magnitude = 0.;
    double DurationSeconds = 0.;
    double IntervalSeconds = 1.;
    int32 Ticks = 0;
    U03::EHardCC HardCC = U03::EHardCC::None;
    EStatModKind StatMod = EStatModKind::AttackFactor;
    ESkillTag Tag = ESkillTag::None;
    EAmmoActionKind AmmoAction = EAmmoActionKind::RefillFull;
    uint64 SourceKey = 0;
};

struct FSkillWindow
{
    uint16 HitIndex = 0;
    double ActiveStart = 0.16;
    double ActiveEnd = 0.22;
    int32 RawDamage = 60;
    FDeliverySpec Delivery;
    bool bBlockable = true;
    bool bParryable = true;
    bool bInterrupt = false;
    TArray<FEffectSpec> OnHitTargetEffects;
    TArray<FEffectSpec> OnHitSelfEffects;
};

struct FSkillPolicy
{
    bool bCanFeint = false;
    bool bInterruptibleStartup = true;
    bool bCanCancelNormalRecovery = true;
    bool bCanCancelByDodgeInStartup = true;
    bool bCanCancelByGuardInStartup = true;
    bool bCanCancelReload = false;
    bool bSupportsBuffer = false;
    bool bAllowAirborne = false;
    double CastMoveSpeedMultiplier = 0.; // 0 = root-locked during action
    ESkillTag RequiredTag = ESkillTag::None;
    bool bConsumeRequiredTag = false;
    bool bCountsAsHostile = true;
};

struct FPvPOverride
{
    bool bHasOverride = false;
    TArray<int32> WindowRawDamages;
    TOptional<double> CooldownSeconds;
    TOptional<double> CCDurationSeconds;
    TOptional<double> SlowFraction;
    TOptional<double> SlowDurationSeconds;
    TOptional<double> DoTTickDamage;
    TOptional<int32> ShieldCapacity;
    TOptional<double> ShieldDurationSeconds;
    FString SummaryNote;
};

struct FTagEnhancement
{
    bool bEnabled = false;
    ESkillTag ConsumeTag = ESkillTag::None;
    double Duration = 0.;
    TArray<FSkillWindow> Windows;
    FPvPOverride PvPOverride;
};

struct FSkillDefinition
{
    FSkillId Id;
    uint32 Version = 1;
    EProfession Profession = EProfession::KiemVu;
    ESpecTag Spec = ESpecTag::Base;
    FSkillId ReplacesSkillId;
    bool bIsNormalAttack = false;
    uint8 LegacyActionId = 0xFF;
    double Duration = 0.40;
    double StartupOverrideSeconds = -1.;
    double EnergyCost = 0.;
    int32 AmmoCost = 0;
    double Cooldown = 0.;
    int32 MaxCharges = 1;
    double ChargeRegenSeconds = 0.;
    FSkillPolicy Policy;
    FMotionSpec Motion;
    TArray<FSkillWindow> Windows;
    TArray<FEffectSpec> OnCastSelfEffects;
    FPvPOverride PvPOverride;
    FTagEnhancement TagEnhancement;
    FString DisplayName;
    FString ShortSummary;
    FString MontageKey;

    double FirstActiveStart() const
    {
        if (StartupOverrideSeconds >= 0.) return StartupOverrideSeconds;
        if (Windows.IsEmpty()) return Duration;
        double MinStart = Windows[0].ActiveStart;
        for (const auto& W : Windows) MinStart = FMath::Min(MinStart, W.ActiveStart);
        return MinStart;
    }

    double LastActiveEnd() const
    {
        if (Windows.IsEmpty()) return Duration;
        double MaxEnd = Windows[0].ActiveEnd;
        for (const auto& W : Windows) MaxEnd = FMath::Max(MaxEnd, W.ActiveEnd);
        return MaxEnd;
    }

    bool IsValid() const
    {
        if (!Id.IsValid() || Version == 0 || !FMath::IsFinite(Duration) || Duration <= 0.) return false;
        if (StartupOverrideSeconds >= 0. && (!FMath::IsFinite(StartupOverrideSeconds) || StartupOverrideSeconds > Duration)) return false;
        if (!FMath::IsFinite(EnergyCost) || EnergyCost < 0. || AmmoCost < 0 || !FMath::IsFinite(Cooldown) || Cooldown < 0.) return false;
        if (MaxCharges < 1 || !FMath::IsFinite(ChargeRegenSeconds) || ChargeRegenSeconds < 0.) return false;
        if (!FMath::IsFinite(Policy.CastMoveSpeedMultiplier) || Policy.CastMoveSpeedMultiplier < 0. || Policy.CastMoveSpeedMultiplier > 1.) return false;
        if (Motion.bEnabled)
        {
            if (!FMath::IsFinite(Motion.StartOffsetSeconds) || !FMath::IsFinite(Motion.EndOffsetSeconds) || !FMath::IsFinite(Motion.DistanceCm)) return false;
            if (Motion.StartOffsetSeconds < 0. || Motion.EndOffsetSeconds <= Motion.StartOffsetSeconds || Motion.EndOffsetSeconds > Duration || Motion.DistanceCm <= 0.) return false;
        }
        auto ValidateWindows = [](const TArray<FSkillWindow>& List, double Dur) -> bool
        {
            TSet<uint16> SeenHits;
            for (const auto& W : List)
            {
                if (SeenHits.Contains(W.HitIndex)) return false;
                SeenHits.Add(W.HitIndex);
                if (!FMath::IsFinite(W.ActiveStart) || !FMath::IsFinite(W.ActiveEnd)) return false;
                if (W.ActiveStart < 0. || W.ActiveEnd <= W.ActiveStart || W.ActiveEnd > Dur) return false;
                if (W.RawDamage < 0) return false;
                if (W.Delivery.Kind == EDeliveryKind::Projectile && (W.Delivery.SpeedCmPerSec <= 0. || W.Delivery.MaxRangeCm <= 0. || W.Delivery.MaxPierce < 1)) return false;
            }
            return true;
        };
        if (!ValidateWindows(Windows, Duration)) return false;
        if (TagEnhancement.bEnabled)
        {
            if (TagEnhancement.ConsumeTag == ESkillTag::None) return false;
            const double EnhDur = TagEnhancement.Duration > 0. ? TagEnhancement.Duration : Duration;
            if (!FMath::IsFinite(EnhDur) || EnhDur <= 0.) return false;
            if (!TagEnhancement.Windows.IsEmpty() && !ValidateWindows(TagEnhancement.Windows, EnhDur)) return false;
        }
        return true;
    }

    FSkillDefinition ResolveForCast(ERuleSet RuleSet, bool bTagEnhancementActive, int32 SkillRank = 1) const
    {
        FSkillDefinition Out = *this;
        if (bTagEnhancementActive && TagEnhancement.bEnabled)
        {
            if (TagEnhancement.Duration > 0.) Out.Duration = TagEnhancement.Duration;
            if (!TagEnhancement.Windows.IsEmpty()) Out.Windows = TagEnhancement.Windows;
            Out.PvPOverride = TagEnhancement.PvPOverride;
        }
        Out = Out.ResolveForRuleSet(RuleSet);
        // U08.03 & U06.07 strict PvE/PvP separation: SkillRank scaling applies ONLY in ERuleSet::PvE.
        if (RuleSet == ERuleSet::PvE && SkillRank > 1 && !Out.bIsNormalAttack)
        {
            const int32 ClampedRank = FMath::Clamp(SkillRank, 1, 3);
            const double Mult = 1.0 + 0.12 * double(ClampedRank - 1);
            auto ScaleHalfUp = [Mult](double Val) -> double
            {
                return FMath::FloorToDouble(Val * Mult + 0.5);
            };
            for (auto& W : Out.Windows)
            {
                if (W.RawDamage > 0) W.RawDamage = int32(ScaleHalfUp(double(W.RawDamage)));
                for (auto& E : W.OnHitTargetEffects)
                    if (E.Kind == EEffectKind::DoT && E.Magnitude > 0.) E.Magnitude = ScaleHalfUp(E.Magnitude);
                for (auto& E : W.OnHitSelfEffects)
                    if ((E.Kind == EEffectKind::Heal || E.Kind == EEffectKind::Shield) && E.Magnitude > 0.) E.Magnitude = ScaleHalfUp(E.Magnitude);
            }
            for (auto& E : Out.OnCastSelfEffects)
                if ((E.Kind == EEffectKind::Heal || E.Kind == EEffectKind::Shield) && E.Magnitude > 0.) E.Magnitude = ScaleHalfUp(E.Magnitude);
        }
        return Out;
    }

    FSkillDefinition ResolveForRuleSet(ERuleSet RuleSet) const
    {
        FSkillDefinition Out = *this;
        if (RuleSet != ERuleSet::PvP || !PvPOverride.bHasOverride) return Out;
        if (PvPOverride.CooldownSeconds.IsSet()) Out.Cooldown = PvPOverride.CooldownSeconds.GetValue();
        for (int32 I = 0; I < Out.Windows.Num(); ++I)
        {
            if (PvPOverride.WindowRawDamages.IsValidIndex(I))
                Out.Windows[I].RawDamage = PvPOverride.WindowRawDamages[I];
            for (auto& E : Out.Windows[I].OnHitTargetEffects)
            {
                if (E.Kind == EEffectKind::HardCC && PvPOverride.CCDurationSeconds.IsSet())
                    E.DurationSeconds = PvPOverride.CCDurationSeconds.GetValue();
                if (E.Kind == EEffectKind::Slow)
                {
                    if (PvPOverride.SlowFraction.IsSet()) E.Magnitude = PvPOverride.SlowFraction.GetValue();
                    if (PvPOverride.SlowDurationSeconds.IsSet()) E.DurationSeconds = PvPOverride.SlowDurationSeconds.GetValue();
                }
                if (E.Kind == EEffectKind::DoT && PvPOverride.DoTTickDamage.IsSet())
                    E.Magnitude = PvPOverride.DoTTickDamage.GetValue();
            }
        }
        for (auto& E : Out.OnCastSelfEffects)
        {
            if (E.Kind == EEffectKind::Shield)
            {
                if (PvPOverride.ShieldCapacity.IsSet()) E.Magnitude = double(PvPOverride.ShieldCapacity.GetValue());
                if (PvPOverride.ShieldDurationSeconds.IsSet()) E.DurationSeconds = PvPOverride.ShieldDurationSeconds.GetValue();
            }
        }
        return Out;
    }
};
}
