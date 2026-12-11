#include "U06SkillDataAsset.h"
#include "Foundation/UnitsAndTime.h"

using namespace AnimeMMORPG::U06;

FEffectSpec FU06EffectSpecAsset::ToRuntime() const
{
    FEffectSpec Out;
    Out.Kind = static_cast<EEffectKind>(Kind);
    Out.bTargetSelf = bTargetSelf;
    Out.Magnitude = Magnitude;
    Out.DurationSeconds = DurationSeconds;
    Out.IntervalSeconds = IntervalSeconds;
    Out.Ticks = Ticks;
    Out.HardCC = static_cast<AnimeMMORPG::U03::EHardCC>(HardCC);
    Out.StatMod = static_cast<EStatModKind>(StatMod);
    Out.Tag = static_cast<ESkillTag>(Tag);
    Out.AmmoAction = static_cast<EAmmoActionKind>(AmmoAction);
    Out.SourceKey = SourceKey > 0 ? static_cast<uint64>(SourceKey) : 0ull;
    return Out;
}

FSkillWindow FU06SkillWindowAsset::ToRuntime() const
{
    using AnimeMMORPG::Foundation::MetersToCentimeters;
    FSkillWindow Out;
    Out.HitIndex = static_cast<uint16>(FMath::Max(0, HitIndex));
    Out.ActiveStart = ActiveStartSeconds;
    Out.ActiveEnd = ActiveEndSeconds;
    Out.RawDamage = RawDamage;
    Out.Delivery.Kind = static_cast<EDeliveryKind>(DeliveryKind);
    Out.Delivery.HalfExtentsCm = FVector(MetersToCentimeters(BoxFullSizeMeters.X) * 0.5, MetersToCentimeters(BoxFullSizeMeters.Y) * 0.5, MetersToCentimeters(BoxFullSizeMeters.Z) * 0.5);
    Out.Delivery.CenterFromFeetCm = FVector(MetersToCentimeters(BoxCenterFromFeetMeters.X), MetersToCentimeters(BoxCenterFromFeetMeters.Y), MetersToCentimeters(BoxCenterFromFeetMeters.Z));
    Out.Delivery.RadiusCm = MetersToCentimeters(RadiusMeters);
    Out.Delivery.HalfAngleDeg = HalfAngleDeg;
    Out.Delivery.HeightCm = MetersToCentimeters(HeightMeters);
    Out.Delivery.SpeedCmPerSec = MetersToCentimeters(ProjectileSpeedMetersPerSec);
    Out.Delivery.ProjectileRadiusCm = MetersToCentimeters(ProjectileRadiusMeters);
    Out.Delivery.MaxRangeCm = MetersToCentimeters(MaxRangeMeters);
    Out.Delivery.MaxPierce = FMath::Max(1, MaxPierce);
    Out.Delivery.DeployMaxRangeCm = MetersToCentimeters(DeployMaxRangeMeters);
    Out.Delivery.ArmDelaySeconds = ArmDelaySeconds;
    Out.Delivery.DurationSeconds = EntityDurationSeconds;
    Out.Delivery.TickIntervalSeconds = TickIntervalSeconds;
    Out.Delivery.EffectRadiusCm = MetersToCentimeters(EffectRadiusMeters);
    Out.Delivery.MaxActivePerCaster = FMath::Max(1, MaxActivePerCaster);
    Out.bBlockable = bBlockable;
    Out.bParryable = bParryable;
    Out.bInterrupt = bInterrupt;
    for (const auto& E : OnHitTargetEffects) Out.OnHitTargetEffects.Add(E.ToRuntime());
    for (const auto& E : OnHitSelfEffects) Out.OnHitSelfEffects.Add(E.ToRuntime());
    return Out;
}

FSkillDefinition UU06SkillDataAsset::ToDefinition() const
{
    FSkillDefinition Out;
    Out.Id = {SkillName, SkillCode > 0 ? static_cast<uint32>(SkillCode) : 0u};
    Out.Version = Version > 0 ? static_cast<uint32>(Version) : 1u;
    Out.Profession = static_cast<EProfession>(Profession);
    Out.Spec = static_cast<ESpecTag>(SpecTag);
    Out.ReplacesSkillId = {ReplacesSkillName, ReplacesSkillCode > 0 ? static_cast<uint32>(ReplacesSkillCode) : 0u};
    Out.Duration = DurationSeconds;
    Out.EnergyCost = EnergyCost;
    Out.AmmoCost = AmmoCost;
    Out.Cooldown = CooldownSeconds;
    Out.MaxCharges = FMath::Max(1, MaxCharges);
    Out.ChargeRegenSeconds = ChargeRegenSeconds;
    Out.Policy.bCanFeint = bCanFeint;
    Out.Policy.bInterruptibleStartup = bInterruptibleStartup;
    Out.Policy.bCanCancelNormalRecovery = bCanCancelNormalRecovery;
    Out.Policy.bCanCancelByDodgeInStartup = bCanCancelByDodgeInStartup;
    Out.Policy.bCanCancelByGuardInStartup = bCanCancelByGuardInStartup;
    Out.Policy.CastMoveSpeedMultiplier = CastMoveSpeedMultiplier;
    for (const auto& W : Windows) Out.Windows.Add(W.ToRuntime());
    for (const auto& E : OnCastSelfEffects) Out.OnCastSelfEffects.Add(E.ToRuntime());
    Out.PvPOverride.bHasOverride = bHasPvPOverride;
    Out.PvPOverride.WindowRawDamages = PvPWindowRawDamages;
    if (PvPCooldownSeconds >= 0.) Out.PvPOverride.CooldownSeconds = PvPCooldownSeconds;
    if (PvPCCDurationSeconds >= 0.) Out.PvPOverride.CCDurationSeconds = PvPCCDurationSeconds;
    if (PvPSlowFraction >= 0.) Out.PvPOverride.SlowFraction = PvPSlowFraction;
    if (PvPSlowDurationSeconds >= 0.) Out.PvPOverride.SlowDurationSeconds = PvPSlowDurationSeconds;
    if (PvPDoTTickDamage >= 0.) Out.PvPOverride.DoTTickDamage = PvPDoTTickDamage;
    if (PvPShieldCapacity >= 0) Out.PvPOverride.ShieldCapacity = PvPShieldCapacity;
    if (PvPShieldDurationSeconds >= 0.) Out.PvPOverride.ShieldDurationSeconds = PvPShieldDurationSeconds;
    Out.PvPOverride.SummaryNote = PvPSummaryNote;
    Out.DisplayName = DisplayName;
    Out.ShortSummary = ShortSummary;
    Out.MontageKey = MontageKey;
    return Out;
}

namespace AnimeMMORPG::U06
{
namespace
{
FSkillDefinition MakeLegacy(uint8 ActionId, const TCHAR* Name, double Start, double End, double Dur, int32 Raw, double Energy, double CD, bool bNormal, bool bFeint, bool bInterrupt, EProfession Prof)
{
    FSkillDefinition D;
    D.Id = {FName(Name), FSkillRegistry::LegacyBaseCode + uint32(ActionId)};
    D.Version = 1;
    D.Profession = Prof;
    D.Spec = ESpecTag::Base;
    D.bIsNormalAttack = bNormal;
    D.LegacyActionId = ActionId;
    D.Duration = Dur;
    D.EnergyCost = Energy;
    D.Cooldown = CD;
    D.Policy.bCanFeint = bFeint;
    D.Policy.bInterruptibleStartup = true;
    D.Policy.bCanCancelNormalRecovery = !bNormal && Prof != EProfession::Monster;
    D.Policy.bCanCancelByDodgeInStartup = Prof != EProfession::Monster;
    D.Policy.bCanCancelByGuardInStartup = Prof != EProfession::Monster;
    D.Policy.bSupportsBuffer = bNormal;
    FSkillWindow W;
    W.HitIndex = 0;
    W.ActiveStart = Start;
    W.ActiveEnd = End;
    W.RawDamage = Raw;
    W.Delivery.Kind = EDeliveryKind::MeleeBox;
    W.Delivery.HalfExtentsCm = FVector(100., 60., 90.);
    W.Delivery.CenterFromFeetCm = FVector(100., 0., 90.);
    W.bBlockable = true;
    W.bParryable = true;
    W.bInterrupt = bInterrupt;
    D.Windows.Add(W);
    D.DisplayName = Name;
    D.MontageKey = Name;
    return D;
}
}

FSkillId FSkillRegistry::LegacySkillId(uint8 LegacyActionId)
{
    return FromLegacyAction(LegacyActionId).Id;
}

const FSkillDefinition& FSkillRegistry::FromLegacyAction(uint8 LegacyActionId)
{
    static const FSkillDefinition Table[6] = {
        MakeLegacy(0, TEXT("KV_Attack1"), .16, .22, .40, 60, 0., 0., true, false, false, EProfession::KiemVu),
        MakeLegacy(1, TEXT("KV_Attack2"), .18, .25, .45, 70, 0., 0., true, false, false, EProfession::KiemVu),
        MakeLegacy(2, TEXT("KV_Attack3"), .26, .36, .60, 90, 0., 0., true, false, false, EProfession::KiemVu),
        MakeLegacy(3, TEXT("KV_HuTram"), .30, .40, .80, 100, 20., 4., false, true, false, EProfession::KiemVu),
        MakeLegacy(4, TEXT("KV_PhaThe"), .25, .35, .75, 80, 25., 6., false, false, true, EProfession::KiemVu),
        MakeLegacy(5, TEXT("Monster_Attack"), .60, .75, 1.50, 100, 0., 0., false, false, false, EProfession::Monster)
    };
    check(LegacyActionId < UE_ARRAY_COUNT(Table));
    return Table[LegacyActionId];
}

void FSkillRegistry::Register(const FSkillDefinition& Def)
{
    if (!Def.IsValid()) return;
    for (auto& Existing : CustomSkills)
    {
        if (Existing.Id.Code == Def.Id.Code)
        {
            Existing = Def;
            return;
        }
    }
    CustomSkills.Add(Def);
}

const FSkillDefinition* FSkillRegistry::FindByCode(uint32 Code) const
{
    for (const auto& S : CustomSkills) if (S.Id.Code == Code) return &S;
    if (Code >= LegacyBaseCode && Code < LegacyBaseCode + 6u)
        return &FromLegacyAction(static_cast<uint8>(Code - LegacyBaseCode));
    return nullptr;
}

const FSkillDefinition* FSkillRegistry::FindByName(FName Name) const
{
    if (Name.IsNone()) return nullptr;
    for (const auto& S : CustomSkills) if (S.Id.Name == Name) return &S;
    for (uint8 I = 0; I < 6; ++I)
    {
        const auto& L = FromLegacyAction(I);
        if (L.Id.Name == Name) return &L;
    }
    return nullptr;
}

const FSkillDefinition* FSkillRegistry::FindBasicAttack(EProfession Profession) const
{
    for (const auto& S : CustomSkills)
        if (S.Profession == Profession && S.bIsNormalAttack) return &S;
    return nullptr;
}

TArray<FSkillId> FSkillRegistry::AllowedPool(EProfession Profession, ESpecTag Spec) const
{
    TSet<uint32> Replaced;
    TArray<FSkillId> Pool;
    for (const auto& S : CustomSkills)
    {
        if (S.Profession == Profession && !S.bIsNormalAttack && Spec != ESpecTag::Base && S.Spec == Spec && S.ReplacesSkillId.IsValid())
            Replaced.Add(S.ReplacesSkillId.Code);
    }
    for (const auto& S : CustomSkills)
    {
        if (S.Profession != Profession || S.bIsNormalAttack) continue;
        if (S.Spec == ESpecTag::Base && !Replaced.Contains(S.Id.Code)) Pool.Add(S.Id);
        else if (Spec != ESpecTag::Base && S.Spec == Spec) Pool.Add(S.Id);
    }
    return Pool;
}

void FSkillRegistry::ClearCustom()
{
    CustomSkills.Empty();
}
}
