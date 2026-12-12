#include "U06TooltipFormatter.h"
#include "U06KiemVuCatalog.h"
#include "U06CoXaCatalog.h"

namespace AnimeMMORPG::U06
{
namespace
{
FString HardCCLabel(U03::EHardCC Kind)
{
    switch (Kind)
    {
    case U03::EHardCC::Stun: return TEXT("Choáng (Stun)");
    case U03::EHardCC::Knockdown: return TEXT("Đánh ngã");
    case U03::EHardCC::Launch: return TEXT("Hất tung");
    case U03::EHardCC::Grab: return TEXT("Khống chế bắt giữ");
    case U03::EHardCC::GuardBreak: return TEXT("Phá thế đỡ");
    default: return TEXT("Khống chế cứng");
    }
}

FString StatModLabel(EStatModKind Kind, double Mag)
{
    const int32 Pct = FMath::RoundToInt(FMath::Abs(Mag) * 100.0);
    const TCHAR* Sign = Mag >= 0. ? TEXT("+") : TEXT("-");
    switch (Kind)
    {
    case EStatModKind::AttackFactor: return FString::Printf(TEXT("%s%d%% Sát thương"), Sign, Pct);
    case EStatModKind::Defense: return FString::Printf(TEXT("%s%.0f Phòng thủ"), Mag >= 0. ? TEXT("+") : TEXT("-"), FMath::Abs(Mag));
    case EStatModKind::CritChance: return FString::Printf(TEXT("%s%d%% Tỷ lệ chí mạng"), Sign, Pct);
    case EStatModKind::MoveSpeedMultiplier: return FString::Printf(TEXT("%s%d%% Tốc chạy"), Sign, Pct);
    default: return TEXT("Điều chỉnh chỉ số");
    }
}

FString DescribeEffect(const FEffectSpec& E)
{
    switch (E.Kind)
    {
    case EEffectKind::DoT:
        return FString::Printf(TEXT("DoT %.0f x %d nhịp (mỗi %.1fs, dừng khi chết)"), E.Magnitude, E.Ticks, E.IntervalSeconds);
    case EEffectKind::Heal:
        return FString::Printf(TEXT("Hồi %.0f HP"), E.Magnitude);
    case EEffectKind::Shield:
        return FString::Printf(TEXT("Khiên %.0f trong %.1fs"), E.Magnitude, E.DurationSeconds);
    case EEffectKind::HardCC:
        return FString::Printf(TEXT("%s %.2fs (X giải được)"), *HardCCLabel(E.HardCC), E.DurationSeconds);
    case EEffectKind::Slow:
        return FString::Printf(TEXT("Làm chậm %d%% trong %.2fs"), FMath::RoundToInt(E.Magnitude * 100.0), E.DurationSeconds);
    case EEffectKind::StatMod:
        return FString::Printf(TEXT("%s trong %.2fs"), *StatModLabel(E.StatMod, E.Magnitude), E.DurationSeconds);
    case EEffectKind::StateTag:
        return E.Tag == ESkillTag::ParryCounterReady
            ? FString::Printf(TEXT("Trạng thái Phản công Parry (%.2fs)"), E.DurationSeconds)
            : FString::Printf(TEXT("Trạng thái kỹ năng (%.2fs)"), E.DurationSeconds);
    case EEffectKind::AmmoAction:
        return E.AmmoAction == EAmmoActionKind::RefillFull
            ? TEXT("Nạp đầy băng đạn (8/8)")
            : FString::Printf(TEXT("Tự nạp +%d đạn"), FMath::RoundToInt(E.Magnitude));
    case EEffectKind::EnergyRestore:
        return FString::Printf(TEXT("Hồi +%.0f Energy"), E.Magnitude);
    default:
        return FString();
    }
}

FString DescribeDelivery(const FDeliverySpec& D, double& OutRangeMeters)
{
    switch (D.Kind)
    {
    case EDeliveryKind::MeleeBox:
        OutRangeMeters = (D.CenterFromFeetCm.X + D.HalfExtentsCm.X) / 100.0;
        return FString::Printf(TEXT("Cận chiến hộp %.1fm x %.1fm (tầm %.1fm)"), (D.HalfExtentsCm.X * 2.0) / 100.0, (D.HalfExtentsCm.Y * 2.0) / 100.0, OutRangeMeters);
    case EDeliveryKind::MeleeCone:
        OutRangeMeters = D.RadiusCm / 100.0;
        return FString::Printf(TEXT("Quạt %.0f° tầm %.1fm"), D.HalfAngleDeg * 2.0, OutRangeMeters);
    case EDeliveryKind::AoESphere:
        OutRangeMeters = D.RadiusCm / 100.0;
        return FString::Printf(TEXT("AoE quanh thân R=%.1fm"), OutRangeMeters);
    case EDeliveryKind::Projectile:
        OutRangeMeters = D.MaxRangeCm / 100.0;
        if (D.bExplodeOnImpact)
            return FString::Printf(TEXT("Lựu đạn parabol %.0fm/s, tầm %.1fm, nổ R=%.1fm"), D.SpeedCmPerSec / 100.0, OutRangeMeters, D.ExplodeRadiusCm / 100.0);
        if (D.bBenefitsFromAimSteady && D.AimSteadyMaxRangeCm > D.MaxRangeCm)
            return FString::Printf(TEXT("Đạn 3D %.0fm/s, tầm %.1fm (%.1fm khi Ngắm ổn định)"), D.SpeedCmPerSec / 100.0, OutRangeMeters, D.AimSteadyMaxRangeCm / 100.0);
        return FString::Printf(TEXT("Đạn %.0fm/s, tầm %.1fm%s"), D.SpeedCmPerSec / 100.0, OutRangeMeters, D.MaxPierce > 1 ? *FString::Printf(TEXT(", xuyên %d"), D.MaxPierce) : TEXT(""));
    case EDeliveryKind::Trap:
        OutRangeMeters = D.DeployMaxRangeCm / 100.0;
        return FString::Printf(TEXT("Bẫy tầm đặt %.1fm, gài %.2fs, R=%.1fm, tối đa %d (%.0fs)"), OutRangeMeters, D.ArmDelaySeconds, D.EffectRadiusCm / 100.0, D.MaxActivePerCaster, D.DurationSeconds);
    case EDeliveryKind::Zone:
        OutRangeMeters = D.DeployMaxRangeCm / 100.0;
        return FString::Printf(TEXT("Vùng tầm đặt %.1fm, gài %.2fs, R=%.1fm, mỗi %.1fs trong %.0fs"), OutRangeMeters, D.ArmDelaySeconds, D.RadiusCm / 100.0, D.TickIntervalSeconds, D.DurationSeconds);
    case EDeliveryKind::SelfUtility:
    default:
        OutRangeMeters = 0.;
        return TEXT("Tự thân / Hỗ trợ");
    }
}

void AppendRuleUnique(TArray<FString>& Rules, const FString& Line)
{
    if (!Line.IsEmpty() && !Rules.Contains(Line)) Rules.Add(Line);
}

void CollectDamageAndPvPDiffs(const FSkillDefinition& PvE, const FSkillDefinition& PvP, FSkillTooltipData& Out)
{
    Out.HitCount = PvE.Windows.Num();
    Out.TotalRawDamagePvE = 0;
    Out.TotalRawDamagePvP = 0;
    Out.WindowRawDamagesPvE.Reset();
    Out.WindowRawDamagesPvP.Reset();

    for (int32 I = 0; I < PvE.Windows.Num(); ++I)
    {
        const int32 DmgE = PvE.Windows[I].RawDamage;
        const int32 DmgP = PvP.Windows.IsValidIndex(I) ? PvP.Windows[I].RawDamage : DmgE;
        Out.WindowRawDamagesPvE.Add(DmgE);
        Out.WindowRawDamagesPvP.Add(DmgP);
        // Zone ticks multiply raw damage over duration ticks for clarity, while direct/projectile windows sum per hit.
        if (PvE.Windows[I].Delivery.Kind == EDeliveryKind::Zone && PvE.Windows[I].Delivery.TickIntervalSeconds > 0.)
        {
            const int32 Ticks = FMath::Max(1, FMath::FloorToInt(PvE.Windows[I].Delivery.DurationSeconds / PvE.Windows[I].Delivery.TickIntervalSeconds + 1.e-6));
            Out.TotalRawDamagePvE += DmgE * Ticks;
            Out.TotalRawDamagePvP += DmgP * Ticks;
        }
        else
        {
            Out.TotalRawDamagePvE += DmgE;
            Out.TotalRawDamagePvP += DmgP;
        }
    }

    Out.CooldownPvE = PvE.Cooldown;
    Out.CooldownPvP = PvP.Cooldown;
    Out.bHasPvPAdjustment = PvE.PvPOverride.bHasOverride;

    if (!Out.bHasPvPAdjustment)
    {
        Out.PvPHeader = TEXT("Điều chỉnh PvP: PvE = PvP (không thay đổi)");
        return;
    }

    Out.PvPHeader = TEXT("Điều chỉnh PvP (tường minh từ dữ liệu):");
    if (Out.TotalRawDamagePvE != Out.TotalRawDamagePvP)
    {
        if (Out.HitCount > 1 && Out.WindowRawDamagesPvE.Num() > 0 && Out.WindowRawDamagesPvE[0] != Out.WindowRawDamagesPvP[0])
            Out.PvPAdjustments.Add(FString::Printf(TEXT("Sát thương thô: %d -> %d (mỗi hit: %d -> %d)"), Out.TotalRawDamagePvE, Out.TotalRawDamagePvP, Out.WindowRawDamagesPvE[0], Out.WindowRawDamagesPvP[0]));
        else
            Out.PvPAdjustments.Add(FString::Printf(TEXT("Sát thương thô: %d -> %d"), Out.TotalRawDamagePvE, Out.TotalRawDamagePvP));
    }
    if (!FMath::IsNearlyEqual(Out.CooldownPvE, Out.CooldownPvP, 1.e-4))
        Out.PvPAdjustments.Add(FString::Printf(TEXT("Hồi chiêu: %.2fs -> %.2fs"), Out.CooldownPvE, Out.CooldownPvP));

    if (PvE.PvPOverride.CCDurationSeconds.IsSet())
    {
        double OldCC = 0.;
        for (const auto& W : PvE.Windows)
            for (const auto& E : W.OnHitTargetEffects)
                if (E.Kind == EEffectKind::HardCC) OldCC = E.DurationSeconds;
        Out.PvPAdjustments.Add(FString::Printf(TEXT("Thời gian Khống chế cứng: %.2fs -> %.2fs"), OldCC, PvE.PvPOverride.CCDurationSeconds.GetValue()));
    }
    if (PvE.PvPOverride.SlowFraction.IsSet() || PvE.PvPOverride.SlowDurationSeconds.IsSet())
    {
        double OldFrac = 0., OldDur = 0.;
        for (const auto& W : PvE.Windows)
            for (const auto& E : W.OnHitTargetEffects)
                if (E.Kind == EEffectKind::Slow) { OldFrac = E.Magnitude; OldDur = E.DurationSeconds; }
        const double NewFrac = PvE.PvPOverride.SlowFraction.Get(OldFrac);
        const double NewDur = PvE.PvPOverride.SlowDurationSeconds.Get(OldDur);
        Out.PvPAdjustments.Add(FString::Printf(TEXT("Làm chậm: %d%%/%.2fs -> %d%%/%.2fs"),
            FMath::RoundToInt(OldFrac * 100.), OldDur, FMath::RoundToInt(NewFrac * 100.), NewDur));
    }
    if (PvE.PvPOverride.DoTTickDamage.IsSet())
    {
        double OldDot = 0.;
        int32 Ticks = 0;
        for (const auto& W : PvE.Windows)
            for (const auto& E : W.OnHitTargetEffects)
                if (E.Kind == EEffectKind::DoT) { OldDot = E.Magnitude; Ticks = E.Ticks; }
        Out.PvPAdjustments.Add(FString::Printf(TEXT("DoT mỗi nhịp (x%d): %.0f -> %.0f"), Ticks, OldDot, PvE.PvPOverride.DoTTickDamage.GetValue()));
    }
    if (PvE.PvPOverride.ShieldCapacity.IsSet() || PvE.PvPOverride.ShieldDurationSeconds.IsSet())
    {
        double OldCap = 0., OldDur = 0.;
        auto FindShield = [&](const TArray<FEffectSpec>& List)
        {
            for (const auto& E : List) if (E.Kind == EEffectKind::Shield) { OldCap = E.Magnitude; OldDur = E.DurationSeconds; }
        };
        FindShield(PvE.OnCastSelfEffects);
        for (const auto& W : PvE.Windows) FindShield(W.OnHitSelfEffects);
        const double NewCap = PvE.PvPOverride.ShieldCapacity.IsSet() ? double(PvE.PvPOverride.ShieldCapacity.GetValue()) : OldCap;
        const double NewDur = PvE.PvPOverride.ShieldDurationSeconds.Get(OldDur);
        Out.PvPAdjustments.Add(FString::Printf(TEXT("Khiên: %.0f/%.2fs -> %.0f/%.2fs"), OldCap, OldDur, NewCap, NewDur));
    }
    if (!PvE.PvPOverride.SummaryNote.IsEmpty())
        Out.PvPAdjustments.Add(FString::Printf(TEXT("Ghi chú: %s"), *PvE.PvPOverride.SummaryNote));
}
}

const FSkillRegistry& FSkillTooltipFormatter::SharedCatalog()
{
    static const FSkillRegistry Instance = []()
    {
        FSkillRegistry Reg;
        RegisterKiemVuCatalog(Reg);
        RegisterCoXaCatalog(Reg);
        return Reg;
    }();
    return Instance;
}

FString FSkillTooltipFormatter::ProfessionDisplayName(EProfession Profession)
{
    switch (Profession)
    {
    case EProfession::KiemVu: return TEXT("Kiếm Vũ (Cận chiến · Đỡ & Parry)");
    case EProfession::CoXa: return TEXT("Cơ Xạ (Đạn 3D & Bẫy · Không Đỡ / Không Parry)");
    default: return TEXT("Quái vật");
    }
}

FString FSkillTooltipFormatter::SpecDisplayName(EProfession Profession, ESpecTag Spec)
{
    if (Spec == ESpecTag::Base) return TEXT("Gốc (Cân bằng)");
    if (Profession == EProfession::KiemVu)
        return Spec == ESpecTag::SpecA ? TEXT("Biến Thức A: Phản Công (Tĩnh Kiếm)") : TEXT("Biến Thức B: Truy Kích (Liệt Phong)");
    if (Profession == EProfession::CoXa)
        return Spec == ESpecTag::SpecA ? TEXT("Biến Thức A: Cơ Động (Du Kích)") : TEXT("Biến Thức B: Bẫy (Cơ Giới Sư)");
    return TEXT("Gốc");
}

FString FSkillTooltipFormatter::SpecTradeoffSummary(EProfession Profession, ESpecTag Spec, const FSkillRegistry& Registry)
{
    if (Spec == ESpecTag::Base)
        return TEXT("Bộ gốc 10 kỹ năng (chọn 8 ô), giữ đầy đủ công cụ cân bằng của nghề.");

    TArray<FString> Pairs;
    const TArray<FSkillId> Pool = Registry.AllowedPool(Profession, Spec);
    for (const FSkillId& Id : Pool)
    {
        if (const FSkillDefinition* Def = Registry.FindByCode(Id.Code))
        {
            if (Def->Spec == Spec && Def->ReplacesSkillId.IsValid())
            {
                const FSkillDefinition* OldDef = Registry.FindByCode(Def->ReplacesSkillId.Code);
                const FString OldName = OldDef ? OldDef->DisplayName : Def->ReplacesSkillId.Name.ToString();
                Pairs.Add(FString::Printf(TEXT("%s thay %s"), *Def->DisplayName, *OldName));
            }
        }
    }
    const FString TradeoffNote = [&]() -> FString
    {
        if (Profession == EProfession::KiemVu && Spec == ESpecTag::SpecA)
            return TEXT("Đánh đổi: Mất lướt áp sát chủ động (Truy Phong) để tăng mạnh cửa sổ Parry (1.40s) & phản công.");
        if (Profession == EProfession::KiemVu && Spec == ESpecTag::SpecB)
            return TEXT("Đánh đổi: Mất Phản Kiếm & Thoát Thân an toàn để đổi lấy áp sát sâu + Chảy máu DoT.");
        if (Profession == EProfession::CoXa && Spec == ESpecTag::SpecA)
            return TEXT("Đánh đổi: Mất Bẫy Choáng & Vùng Cấm để tăng cơ động (Nhảy Bật hủy nạp đạn) & vừa chạy vừa bắn.");
        if (Profession == EProfession::CoXa && Spec == ESpecTag::SpecB)
            return TEXT("Đánh đổi: Mất Trượt Lùi & Liên Xạ cơ động để đặt cụm Bẫy Kép & Vùng Mìn khóa đường.");
        return FString();
    }();
    return FString::Printf(TEXT("Thay 2 kỹ năng: %s. %s"), *FString::Join(Pairs, TEXT(" | ")), *TradeoffNote);
}

FSkillTooltipData FSkillTooltipFormatter::Build(const FSkillDefinition& BaseDef, ERuleSet ActiveRuleSet, const FSkillRegistry* Registry)
{
    const FSkillRegistry& Reg = Registry ? *Registry : SharedCatalog();
    const FSkillDefinition PvE = BaseDef.ResolveForRuleSet(ERuleSet::PvE);
    const FSkillDefinition PvP = BaseDef.ResolveForRuleSet(ERuleSet::PvP);
    const FSkillDefinition& Active = (ActiveRuleSet == ERuleSet::PvP) ? PvP : PvE;

    FSkillTooltipData Out;
    Out.SkillCode = BaseDef.Id.Code;
    Out.StableName = BaseDef.Id.Name;
    Out.DisplayName = BaseDef.DisplayName.IsEmpty() ? BaseDef.Id.Name.ToString() : BaseDef.DisplayName;
    Out.ShortSummary = BaseDef.ShortSummary;
    Out.ProfessionLabel = ProfessionDisplayName(BaseDef.Profession);
    Out.SpecLabel = SpecDisplayName(BaseDef.Profession, BaseDef.Spec);
    Out.ActiveRuleSet = ActiveRuleSet;

    if (BaseDef.ReplacesSkillId.IsValid())
    {
        const FSkillDefinition* OldDef = Reg.FindByCode(BaseDef.ReplacesSkillId.Code);
        Out.ReplacesLabel = OldDef ? OldDef->DisplayName : BaseDef.ReplacesSkillId.Name.ToString();
    }

    Out.TotalDurationSeconds = Active.Duration;
    Out.StartupSeconds = Active.FirstActiveStart();
    const double LastEnd = Active.LastActiveEnd();
    Out.ActiveSpanSeconds = FMath::Max(0., LastEnd - Out.StartupSeconds);
    Out.RecoverySeconds = FMath::Max(0., Active.Duration - LastEnd);

    Out.EnergyCost = Active.EnergyCost;
    Out.AmmoCost = Active.AmmoCost;
    Out.MaxCharges = Active.MaxCharges;

    CollectDamageAndPvPDiffs(PvE, PvP, Out);

    if (!Active.Windows.IsEmpty())
    {
        Out.DeliveryKind = Active.Windows[0].Delivery.Kind;
        Out.DeliverySummary = DescribeDelivery(Active.Windows[0].Delivery, Out.RangeMeters);
        Out.bUnblockable = false;
        Out.bParryable = false;
        Out.bInterrupt = false;
        Out.bBenefitsFromAimSteady = false;
        for (const auto& W : Active.Windows)
        {
            if (W.Delivery.Kind != EDeliveryKind::SelfUtility && !W.bBlockable) Out.bUnblockable = true;
            if (W.bParryable) Out.bParryable = true;
            if (W.bInterrupt) Out.bInterrupt = true;
            if (W.Delivery.bBenefitsFromAimSteady) Out.bBenefitsFromAimSteady = true;
        }
    }
    else
    {
        Out.DeliveryKind = EDeliveryKind::SelfUtility;
        Out.DeliverySummary = TEXT("Tự thân / Hỗ trợ");
        Out.RangeMeters = 0.;
    }

    Out.bCanFeint = Active.Policy.bCanFeint;
    Out.bHasTagEnhancement = BaseDef.TagEnhancement.bEnabled;

    AppendRuleUnique(Out.SpecialRules, Out.bCanFeint ? TEXT("Feint: Có (hủy trong Startup, khóa 0.20s)") : TEXT("Feint: Không"));
    if (Out.bInterrupt) AppendRuleUnique(Out.SpecialRules, TEXT("Interrupt: Gây ngắt Startup/Nạp đạn khi trúng trực tiếp"));
    if (Out.bUnblockable) AppendRuleUnique(Out.SpecialRules, TEXT("Xuyên đỡ (Không thể chặn bằng Guard)"));
    if (!Out.bParryable && Out.DeliveryKind != EDeliveryKind::SelfUtility) AppendRuleUnique(Out.SpecialRules, TEXT("Không thể Parry"));
    else if (Out.bParryable) AppendRuleUnique(Out.SpecialRules, TEXT("Có thể Parry bởi Kiếm Vũ"));
    if (Out.bBenefitsFromAimSteady) AppendRuleUnique(Out.SpecialRules, TEXT("Ngắm ổn định (RMB >= 0.25s): +10% sát thương"));
    if (Active.Policy.bCanCancelReload) AppendRuleUnique(Out.SpecialRules, TEXT("Có thể dùng để hủy Nạp đạn"));
    if (Active.Policy.CastMoveSpeedMultiplier > 0.)
        AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Di chuyển khi thi triển: %d%% tốc độ"), FMath::RoundToInt(Active.Policy.CastMoveSpeedMultiplier * 100.)));
    if (Active.Motion.bEnabled)
        AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Dịch chuyển authority %.1fm (0 i-frame)"), Active.Motion.DistanceCm / 100.));
    if (!Active.Windows.IsEmpty() && Active.Windows[0].Delivery.RehitLockSeconds > 0.)
        AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Chống nổ chồng bẫy: %.2fs"), Active.Windows[0].Delivery.RehitLockSeconds));

    for (const auto& E : Active.OnCastSelfEffects)
        AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Khi tung chiêu: %s"), *DescribeEffect(E)));
    for (const auto& W : Active.Windows)
    {
        for (const auto& E : W.OnHitTargetEffects)
            AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Trúng địch: %s"), *DescribeEffect(E)));
        for (const auto& E : W.OnHitSelfEffects)
            AppendRuleUnique(Out.SpecialRules, FString::Printf(TEXT("Bản thân: %s"), *DescribeEffect(E)));
    }

    if (BaseDef.TagEnhancement.bEnabled)
    {
        const FSkillDefinition EnhPvE = BaseDef.ResolveForCast(ERuleSet::PvE, true);
        const FSkillDefinition EnhPvP = BaseDef.ResolveForCast(ERuleSet::PvP, true);
        int32 EnhDmgE = 0, EnhDmgP = 0;
        for (const auto& W : EnhPvE.Windows) EnhDmgE += W.RawDamage;
        for (const auto& W : EnhPvP.Windows) EnhDmgP += W.RawDamage;
        const bool bEnhUnblockable = !EnhPvE.Windows.IsEmpty() && !EnhPvE.Windows[0].bBlockable;
        Out.TagEnhancementSummary = FString::Printf(
            TEXT("Cường hóa khi có ParryCounterReady: Startup %.2fs, Sát thương thô %d (PvP: %d)%s"),
            EnhPvE.FirstActiveStart(), EnhDmgE, EnhDmgP, bEnhUnblockable ? TEXT(", Xuyên đỡ & Không parry") : TEXT(""));
        AppendRuleUnique(Out.SpecialRules, Out.TagEnhancementSummary);
    }

    return Out;
}

FString FSkillTooltipFormatter::FormatPlainText(const FSkillTooltipData& D)
{
    TArray<FString> Lines;
    Lines.Add(FString::Printf(TEXT("=== %s [%s · #%u] ==="), *D.DisplayName, *D.StableName.ToString(), D.SkillCode));
    Lines.Add(FString::Printf(TEXT("Nghề: %s | %s"), *D.ProfessionLabel, *D.SpecLabel));
    if (!D.ReplacesLabel.IsEmpty())
        Lines.Add(FString::Printf(TEXT("Biến Thức thay thế: %s"), *D.ReplacesLabel));
    if (!D.ShortSummary.IsEmpty())
        Lines.Add(FString::Printf(TEXT("Vai trò: %s"), *D.ShortSummary));

    const int32 ActiveDmg = (D.ActiveRuleSet == ERuleSet::PvP) ? D.TotalRawDamagePvP : D.TotalRawDamagePvE;
    const double ActiveCD = (D.ActiveRuleSet == ERuleSet::PvP) ? D.CooldownPvP : D.CooldownPvE;
    const TCHAR* ModeStr = (D.ActiveRuleSet == ERuleSet::PvP) ? TEXT("PvP") : TEXT("PvE");

    if (D.TotalRawDamagePvE > 0 || D.TotalRawDamagePvP > 0)
    {
        if (D.HitCount > 1 && D.WindowRawDamagesPvE.Num() > 0)
        {
            const int32 PerHit = (D.ActiveRuleSet == ERuleSet::PvP) ? D.WindowRawDamagesPvP[0] : D.WindowRawDamagesPvE[0];
            Lines.Add(FString::Printf(TEXT("Sát thương thô (%s): %d (%d x %d hit)"), ModeStr, ActiveDmg, PerHit, D.HitCount));
        }
        else
            Lines.Add(FString::Printf(TEXT("Sát thương thô (%s): %d"), ModeStr, ActiveDmg));
    }
    else
        Lines.Add(TEXT("Sát thương thô: 0 (Hỗ trợ / Tiện ích)"));

    Lines.Add(FString::Printf(TEXT("Thời gian: Startup %.2fs | Active %.2fs | Recovery %.2fs (Tổng %.2fs)"),
        D.StartupSeconds, D.ActiveSpanSeconds, D.RecoverySeconds, D.TotalDurationSeconds));
    Lines.Add(FString::Printf(TEXT("Chi phí: %.0f Energy | %d Đạn | Hồi chiêu (%s): %.2fs%s"),
        D.EnergyCost, D.AmmoCost, ModeStr, ActiveCD,
        D.MaxCharges > 1 ? *FString::Printf(TEXT(" (%d lượt)"), D.MaxCharges) : TEXT("")));
    Lines.Add(FString::Printf(TEXT("Phạm vi & Dạng đòn: %s"), *D.DeliverySummary));

    Lines.Add(TEXT("--- Quy tắc & Hiệu ứng ---"));
    for (const FString& Rule : D.SpecialRules)
        Lines.Add(FString::Printf(TEXT(" • %s"), *Rule));

    Lines.Add(FString::Printf(TEXT("--- %s ---"), *D.PvPHeader));
    for (const FString& Diff : D.PvPAdjustments)
        Lines.Add(FString::Printf(TEXT(" * %s"), *Diff));

    return FString::Join(Lines, TEXT("\n"));
}
}
