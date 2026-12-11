#include "U06EffectsModel.h"

namespace AnimeMMORPG::U06
{
void FAmmoState::Configure(const FClassCapabilities& Caps)
{
    bEnabled = Caps.bUsesAmmo;
    Max = FMath::Max(0, Caps.MaxAmmo);
    Current = bEnabled ? Max : 0;
    ReloadDuration = FMath::Max(0., Caps.ReloadDurationSeconds);
    bReloading = false;
    ReloadStart = ReloadEnd = 0.;
}

bool FAmmoState::Spend(int32 Cost)
{
    if (!bEnabled || Cost <= 0) return true;
    if (bReloading || Current < Cost) return false;
    Current -= Cost;
    return true;
}

bool FAmmoState::StartReload(double Now)
{
    if (!CanStartReload() || !FMath::IsFinite(Now)) return false;
    bReloading = true;
    ReloadStart = Now;
    ReloadEnd = Now + ReloadDuration;
    ++ReloadSequence;
    return true;
}

bool FAmmoState::CancelReload()
{
    if (!bReloading) return false;
    bReloading = false;
    ReloadStart = ReloadEnd = 0.;
    return true;
}

bool FAmmoState::Refill(int32 Amount, bool bFull)
{
    if (!bEnabled) return false;
    if (bFull) { Current = Max; bReloading = false; ReloadStart = ReloadEnd = 0.; return true; }
    if (Amount <= 0) return false;
    Current = FMath::Min(Max, Current + Amount);
    if (Current == Max) { bReloading = false; ReloadStart = ReloadEnd = 0.; }
    return true;
}

double FAmmoState::Boundary(double Now, double Through) const
{
    if (bEnabled && bReloading && ReloadEnd > Now) return FMath::Min(Through, ReloadEnd);
    return Through;
}

bool FAmmoState::Advance(double T)
{
    if (!bEnabled || !bReloading || !FMath::IsFinite(T)) return false;
    if (T >= ReloadEnd)
    {
        Current = Max;
        bReloading = false;
        return true;
    }
    return false;
}

void FAmmoState::ResetFull()
{
    Current = bEnabled ? Max : 0;
    bReloading = false;
    ReloadStart = ReloadEnd = 0.;
    ReloadSequence = 0;
}

bool FCooldownBook::IsReady(const FSkillDefinition& Def, double T) const
{
    if (!FMath::IsFinite(T) || !Def.Id.IsValid()) return false;
    const FEntry* E = Entries.FindByPredicate([&](const FEntry& Item) { return Item.SkillCode == Def.Id.Code; });
    if (!E) return true;
    if (Def.MaxCharges > 1) return E->Charges > 0 && T >= E->ReadyAt;
    return T >= E->ReadyAt;
}

bool FCooldownBook::Spend(const FSkillDefinition& Def, double T)
{
    if (!IsReady(Def, T)) return false;
    FEntry* E = Entries.FindByPredicate([&](const FEntry& Item) { return Item.SkillCode == Def.Id.Code; });
    if (!E)
    {
        FEntry NewEntry;
        NewEntry.SkillCode = Def.Id.Code;
        NewEntry.MaxCharges = FMath::Max(1, Def.MaxCharges);
        NewEntry.Charges = NewEntry.MaxCharges;
        NewEntry.ChargeRegen = Def.ChargeRegenSeconds > 0. ? Def.ChargeRegenSeconds : Def.Cooldown;
        E = &Entries.Add_GetRef(NewEntry);
    }
    if (E->MaxCharges > 1)
    {
        if (E->Charges == E->MaxCharges && E->ChargeRegen > 0.) E->RestoreAt = T + E->ChargeRegen;
        --E->Charges;
        E->ReadyAt = T + Def.Cooldown;
    }
    else
    {
        E->ReadyAt = T + Def.Cooldown;
    }
    return true;
}

double FCooldownBook::ReadyAt(uint32 SkillCode) const
{
    const FEntry* E = Entries.FindByPredicate([&](const FEntry& Item) { return Item.SkillCode == SkillCode; });
    return E ? E->ReadyAt : 0.;
}

int32 FCooldownBook::Charges(uint32 SkillCode, int32 DefaultMax) const
{
    const FEntry* E = Entries.FindByPredicate([&](const FEntry& Item) { return Item.SkillCode == SkillCode; });
    return E ? E->Charges : DefaultMax;
}

double FCooldownBook::Boundary(double Now, double Through) const
{
    double Out = Through;
    for (const auto& E : Entries)
    {
        if (E.MaxCharges > 1 && E.Charges < E.MaxCharges && E.RestoreAt > Now)
            Out = FMath::Min(Out, E.RestoreAt);
    }
    return Out;
}

void FCooldownBook::Advance(double T)
{
    if (!FMath::IsFinite(T)) return;
    for (auto& E : Entries)
    {
        if (E.MaxCharges > 1 && E.ChargeRegen > 0.)
        {
            while (E.Charges < E.MaxCharges && T >= E.RestoreAt)
            {
                ++E.Charges;
                E.RestoreAt = (E.Charges < E.MaxCharges) ? (E.RestoreAt + E.ChargeRegen) : 0.;
            }
        }
    }
}

double FEffectContainer::Boundary(double Now, double Through) const
{
    double Out = Through;
    auto Split = [&](double At) { if (At > Now) Out = FMath::Min(Out, At); };
    for (const auto& D : DoTs) if (D.RemainingTicks > 0) Split(D.NextTickAt);
    for (const auto& M : StatMods) Split(M.End);
    for (const auto& G : Tags) Split(G.End);
    return Out;
}

void FEffectContainer::Advance(double T, TArray<FDueDoTTick>& OutTicks, TFunctionRef<bool(U02::FLifeId)> IsSourceAlive)
{
    if (!FMath::IsFinite(T)) return;
    for (int32 I = DoTs.Num() - 1; I >= 0; --I)
    {
        auto& D = DoTs[I];
        if (!IsSourceAlive(D.SourceLife))
        {
            DoTs.RemoveAt(I);
            continue;
        }
        while (D.RemainingTicks > 0 && T >= D.NextTickAt)
        {
            if (!IsSourceAlive(D.SourceLife)) { D.RemainingTicks = 0; break; }
            OutTicks.Add({D.SourceLife, D.SkillCode, D.TickRawDamage, D.AttackFactor, D.NextTickAt, D.NextTickIndex++, static_cast<uint32>(D.InstanceId)});
            --D.RemainingTicks;
            D.NextTickAt += D.Interval;
        }
        if (D.RemainingTicks <= 0) DoTs.RemoveAt(I);
    }
    StatMods.RemoveAll([&](const FActiveStatMod& M) { return T >= M.End; });
    Tags.RemoveAll([&](const FActiveTag& G) { return T >= G.End; });
}

bool FEffectContainer::ApplyDoT(U02::FLifeId SourceLife, uint32 SkillCode, uint64 SourceKey, double TickRaw, double AttackFactor, double Interval, int32 Ticks, double Now)
{
    if (!SourceLife.Pawn.IsValid() || !FMath::IsFinite(TickRaw) || TickRaw <= 0. || !FMath::IsFinite(AttackFactor) || AttackFactor < 0.
        || !FMath::IsFinite(Interval) || Interval <= 0. || Ticks <= 0 || !FMath::IsFinite(Now)) return false;
    // Same source + skill refreshes duration/ticks (no infinite stacking).
    DoTs.RemoveAll([&](const FActiveDoT& D) { return D.SourceLife.Pawn == SourceLife.Pawn && D.SkillCode == SkillCode && D.SourceKey == SourceKey; });
    FActiveDoT NewDoT;
    NewDoT.InstanceId = ++NextInstance;
    NewDoT.SourceLife = SourceLife;
    NewDoT.SkillCode = SkillCode;
    NewDoT.SourceKey = SourceKey;
    NewDoT.TickRawDamage = TickRaw;
    NewDoT.AttackFactor = AttackFactor;
    NewDoT.Interval = Interval;
    NewDoT.NextTickAt = Now + Interval;
    NewDoT.RemainingTicks = Ticks;
    NewDoT.NextTickIndex = 0;
    DoTs.Add(NewDoT);
    return true;
}

bool FEffectContainer::ApplyStatMod(U02::FLifeId SourceLife, uint64 SourceKey, EStatModKind Kind, double Value, double Duration, double Now)
{
    if (!FMath::IsFinite(Value) || !FMath::IsFinite(Duration) || Duration <= 0. || !FMath::IsFinite(Now)) return false;
    StatMods.RemoveAll([&](const FActiveStatMod& M) { return M.SourceLife.Pawn == SourceLife.Pawn && M.SourceKey == SourceKey && M.Kind == Kind; });
    StatMods.Add({++NextInstance, SourceLife, SourceKey, Kind, Value, Now + Duration});
    return true;
}

bool FEffectContainer::GrantTag(ESkillTag Tag, double Duration, double Now)
{
    if (Tag == ESkillTag::None || !FMath::IsFinite(Duration) || Duration <= 0. || !FMath::IsFinite(Now)) return false;
    for (auto& G : Tags)
    {
        if (G.Tag == Tag)
        {
            G.Start = Now;
            G.End = FMath::Max(G.End, Now + Duration);
            ++G.Sequence;
            return true;
        }
    }
    Tags.Add({Tag, Now, Now + Duration, ++NextInstance});
    return true;
}

bool FEffectContainer::HasTag(ESkillTag Tag, double Now) const
{
    if (Tag == ESkillTag::None || !FMath::IsFinite(Now)) return false;
    return Tags.ContainsByPredicate([&](const FActiveTag& G) { return G.Tag == Tag && Now >= G.Start && Now < G.End; });
}

bool FEffectContainer::ConsumeTag(ESkillTag Tag, double Now)
{
    for (int32 I = 0; I < Tags.Num(); ++I)
    {
        if (Tags[I].Tag == Tag && Now >= Tags[I].Start && Now < Tags[I].End)
        {
            Tags.RemoveAt(I);
            return true;
        }
    }
    return false;
}

double FEffectContainer::GetAttackMultiplier(double Now) const
{
    double Mult = 1.;
    for (const auto& M : StatMods)
        if (M.Kind == EStatModKind::AttackFactor && Now < M.End) Mult += M.Value;
    return FMath::Max(0., Mult);
}

double FEffectContainer::GetDefenseBonus(double Now) const
{
    double Bonus = 0.;
    for (const auto& M : StatMods)
        if (M.Kind == EStatModKind::Defense && Now < M.End) Bonus += M.Value;
    return Bonus;
}

double FEffectContainer::GetCritBonus(double Now) const
{
    double Bonus = 0.;
    for (const auto& M : StatMods)
        if (M.Kind == EStatModKind::CritChance && Now < M.End) Bonus += M.Value;
    return Bonus;
}

double FEffectContainer::GetMoveSpeedMultiplier(double Now) const
{
    double Mult = 1.;
    for (const auto& M : StatMods)
        if (M.Kind == EStatModKind::MoveSpeedMultiplier && Now < M.End) Mult += M.Value;
    return FMath::Clamp(Mult, 0.2, 1.4);
}

void FEffectContainer::RemoveAllBySourceLife(U02::FLifeId SourceLife)
{
    DoTs.RemoveAll([&](const FActiveDoT& D) { return D.SourceLife == SourceLife; });
    StatMods.RemoveAll([&](const FActiveStatMod& M) { return M.SourceLife == SourceLife; });
}

void FEffectContainer::RemoveAllBySourcePawn(const FGuid& Pawn)
{
    DoTs.RemoveAll([&](const FActiveDoT& D) { return D.SourceLife.Pawn == Pawn; });
    StatMods.RemoveAll([&](const FActiveStatMod& M) { return M.SourceLife.Pawn == Pawn; });
}

void FEffectContainer::ClearAll()
{
    DoTs.Empty();
    StatMods.Empty();
    Tags.Empty();
}

bool FLoadoutState::CanSwitchBuild(double Now, FString& OutReason) const
{
    if (!bInSafeZone)
    {
        OutReason = TEXT("Chỉ được đổi nghề/bộ kỹ năng trong Khu An Toàn (Safe Zone).");
        return false;
    }
    if (bInActiveMatch)
    {
        OutReason = TEXT("Không thể đổi nghề/bộ kỹ năng trong trận đấu đang diễn ra.");
        return false;
    }
    if (!IsOutOfCombat(Now))
    {
        OutReason = TEXT("Cần ngoài chiến đấu ít nhất 10 giây trước khi đổi nghề/bộ kỹ năng.");
        return false;
    }
    OutReason.Empty();
    return true;
}

bool FLoadoutState::ValidateSlots(const TArray<FSkillId>& CandidateSlots, const TArray<FSkillId>& AllowedPool, FString& OutReason)
{
    if (CandidateSlots.Num() != SlotCount)
    {
        OutReason = TEXT("Bộ kỹ năng phải có đúng 8 ô.");
        return false;
    }
    TSet<uint32> Seen;
    for (int32 I = 0; I < SlotCount; ++I)
    {
        const auto& Id = CandidateSlots[I];
        if (!Id.IsValid())
        {
            OutReason = TEXT("Ô kỹ năng không hợp lệ.");
            return false;
        }
        if (Seen.Contains(Id.Code))
        {
            OutReason = TEXT("Không được lắp trùng một kỹ năng vào hai ô.");
            return false;
        }
        Seen.Add(Id.Code);
        if (!AllowedPool.IsEmpty() && !AllowedPool.Contains(Id))
        {
            OutReason = TEXT("Kỹ năng không thuộc nghề hoặc Biến Thức đang chọn.");
            return false;
        }
    }
    OutReason.Empty();
    return true;
}

bool FLoadoutState::ApplySwitch(EProfession NewProfession, ESpecTag NewSpec, const TArray<FSkillId>& NewSlots, const TArray<FSkillId>& AllowedPool, double Now, FString& OutReason)
{
    if (!CanSwitchBuild(Now, OutReason)) return false;
    if (!NewSlots.IsEmpty() && !ValidateSlots(NewSlots, AllowedPool, OutReason)) return false;
    Profession = NewProfession;
    Spec = NewSpec;
    Capabilities = FClassCapabilities::ForProfession(NewProfession, NewSpec);
    for (int32 I = 0; I < SlotCount; ++I)
        Slots[I] = NewSlots.IsValidIndex(I) ? NewSlots[I] : FSkillId{};
    ++LoadoutRevision;
    OutReason.Empty();
    return true;
}
}
