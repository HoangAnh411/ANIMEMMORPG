#pragma once

#include "CoreMinimal.h"
#include "U02/U02ActionModel.h"
#include "U06SkillTypes.h"

// Pure C++ authoritative resource/ammo/cooldown/effect/loadout models for U06.01.
namespace AnimeMMORPG::U06
{
struct FAmmoState
{
    bool bEnabled = false;
    int32 Current = 0;
    int32 Max = 8;
    bool bReloading = false;
    double ReloadStart = 0.;
    double ReloadEnd = 0.;
    double ReloadDuration = 1.50;
    uint64 ReloadSequence = 0;

    void Configure(const FClassCapabilities& Caps);
    bool CanSpend(int32 Cost) const { return !bEnabled || (Cost <= 0) || (!bReloading && Current >= Cost); }
    bool Spend(int32 Cost);
    bool CanStartReload() const { return bEnabled && !bReloading && Current < Max && ReloadDuration > 0.; }
    bool StartReload(double Now);
    bool CancelReload();
    bool Refill(int32 Amount, bool bFull);
    double Boundary(double Now, double Through) const;
    bool Advance(double T); // returns true if reload completed at or before T
    void ResetFull();
};

class ANIMEMMORPG_API FCooldownBook
{
public:
    struct FEntry
    {
        uint32 SkillCode = 0;
        int32 Charges = 1;
        int32 MaxCharges = 1;
        double ReadyAt = 0.;
        double RestoreAt = 0.;
        double ChargeRegen = 0.;
    };

    bool IsReady(const FSkillDefinition& Def, double T) const;
    bool Spend(const FSkillDefinition& Def, double T);
    double ReadyAt(uint32 SkillCode) const;
    int32 Charges(uint32 SkillCode, int32 DefaultMax = 1) const;
    double Boundary(double Now, double Through) const;
    void Advance(double T);
    void Reset() { Entries.Empty(); }
    const TArray<FEntry>& GetEntries() const { return Entries; }
private:
    TArray<FEntry> Entries;
};

struct FActiveDoT
{
    uint64 InstanceId = 0;
    U02::FLifeId SourceLife;
    uint32 SkillCode = 0;
    uint64 SourceKey = 0;
    double TickRawDamage = 0.;
    double AttackFactor = 1.;
    double Interval = 1.;
    double NextTickAt = 0.;
    int32 RemainingTicks = 0;
    uint16 NextTickIndex = 0;
};

struct FActiveStatMod
{
    uint64 InstanceId = 0;
    U02::FLifeId SourceLife;
    uint64 SourceKey = 0;
    EStatModKind Kind = EStatModKind::AttackFactor;
    double Value = 0.;
    double End = 0.;
};

struct FActiveTag
{
    ESkillTag Tag = ESkillTag::None;
    double Start = 0.;
    double End = 0.;
    uint64 Sequence = 0;
};

struct FDueDoTTick
{
    U02::FLifeId SourceLife;
    uint32 SkillCode = 0;
    double RawDamage = 0.;
    double AttackFactor = 1.;
    double Timestamp = 0.;
    uint16 TickIndex = 0;
    uint32 EntityId = 0;
};

class ANIMEMMORPG_API FEffectContainer
{
public:
    double Boundary(double Now, double Through) const;
    void Advance(double T, TArray<FDueDoTTick>& OutTicks, TFunctionRef<bool(U02::FLifeId)> IsSourceAlive);
    bool ApplyDoT(U02::FLifeId SourceLife, uint32 SkillCode, uint64 SourceKey, double TickRaw, double AttackFactor, double Interval, int32 Ticks, double Now);
    bool ApplyStatMod(U02::FLifeId SourceLife, uint64 SourceKey, EStatModKind Kind, double Value, double Duration, double Now);
    bool GrantTag(ESkillTag Tag, double Duration, double Now);
    bool HasTag(ESkillTag Tag, double Now) const;
    bool ConsumeTag(ESkillTag Tag, double Now);
    double GetAttackMultiplier(double Now) const;
    double GetDefenseBonus(double Now) const;
    double GetCritBonus(double Now) const;
    double GetMoveSpeedMultiplier(double Now) const;
    void RemoveAllBySourceLife(U02::FLifeId SourceLife);
    void RemoveAllBySourcePawn(const FGuid& Pawn);
    void ClearAll();
    const TArray<FActiveDoT>& GetDoTs() const { return DoTs; }
    const TArray<FActiveStatMod>& GetStatMods() const { return StatMods; }
    const TArray<FActiveTag>& GetTags() const { return Tags; }
private:
    uint64 NextInstance = 0;
    TArray<FActiveDoT> DoTs;
    TArray<FActiveStatMod> StatMods;
    TArray<FActiveTag> Tags;
};

struct FLoadoutState
{
    static constexpr int32 SlotCount = 8;
    EProfession Profession = EProfession::KiemVu;
    ESpecTag Spec = ESpecTag::Base;
    ERuleSet RuleSet = ERuleSet::PvE;
    FSkillId Slots[SlotCount];
    FClassCapabilities Capabilities = FClassCapabilities::ForProfession(EProfession::KiemVu);
    uint64 LoadoutRevision = 1;
    double LastHostileSeconds = -1000.;
    bool bInSafeZone = false;
    bool bInActiveMatch = false;

    bool IsOutOfCombat(double Now) const { return FMath::IsFinite(Now) && !bInActiveMatch && (Now >= LastHostileSeconds + 10.0); }
    void MarkHostile(double Now) { if (FMath::IsFinite(Now)) LastHostileSeconds = FMath::Max(LastHostileSeconds, Now); }
    bool CanSwitchBuild(double Now, FString& OutReason) const;
    static bool ValidateSlots(const TArray<FSkillId>& CandidateSlots, const TArray<FSkillId>& AllowedPool, FString& OutReason);
    bool ApplySwitch(EProfession NewProfession, ESpecTag NewSpec, const TArray<FSkillId>& NewSlots, const TArray<FSkillId>& AllowedPool, double Now, FString& OutReason);
    FSkillId GetSlot(uint8 SlotIndex) const { return SlotIndex < SlotCount ? Slots[SlotIndex] : FSkillId{}; }
};
}
