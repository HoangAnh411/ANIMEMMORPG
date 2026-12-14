#pragma once
#include "CoreMinimal.h"
#include "U02/U02ActionModel.h"
#include "U03DefenseModel.h"
#include "U06/U06SkillTypes.h"
#include "U06/U06SkillDataAsset.h"
#include "U06/U06EffectsModel.h"

// Authority model: no UObject, input, clock or world ownership.
namespace AnimeMMORPG::U03
{
enum class EAction : uint8 { Attack1, Attack2, Attack3, Q, E, Monster };
enum class ECommand : uint8 { Escape, Dodge, Guard, Feint, Q, E, Attack, Jump, Target, GuardRelease, Monster, SkillSlot, Reload, AimPress, AimRelease };
enum class EAdmission : uint8 { Accepted, Queued, Replaced, Stale, Invalid, Locked, Busy, Resource, Cooldown, Unsupported };
enum class ECutoff : uint8 { Dodge, Guard, Interrupt, Death, LostGround, HardCC, Feint, Return };
struct FActionDefinition
{
    EAction Id; uint32 Version; double ActiveStart, ActiveEnd, Duration; int32 RawDamage;
    double Cost, Cooldown;
    FVector HalfExtentsCm = FVector(100,60,90), CenterFromFeetCm = FVector(100,0,90);
    bool bBlockable = true, bParryable = true, bInterrupt = false;
};
const FActionDefinition& Definition(EAction Id);
class FActionInstance
{
public:
    FActionInstance(EAction Id, U02::FActionId Identity, double Start, double Yaw);
    FActionInstance(const U06::FSkillDefinition& InSkill, U02::FActionId Identity, double Start, double Yaw, double InAimPitch = 0., uint8 InSkillSlot = 0xFF);
    const FActionDefinition& GetDefinition() const { return Rules; }
    const U06::FSkillDefinition& GetSkillDefinition() const { return SkillRules; }
    bool IsCustomSkill() const { return bCustomSkill; }
    U02::FActionId Identity; double Start, Yaw, AimPitch = 0., Cutoff = TNumericLimits<double>::Max();
    uint8 SkillSlot = 0xFF;
    uint32 TriggeredSelfMask = 0;
    bool bAimSteadyCaptured = false;
    double End() const { return Start + SkillRules.Duration; }
    bool Startup(double T) const { return T >= Start && T < Start + SkillRules.FirstActiveStart() && T < Cutoff; }
    bool Cancel(ECutoff Reason, double T, bool bReplacementValid = true);
private:
    const FActionDefinition Rules; // captured value; never references a mutable registry
    const U06::FSkillDefinition SkillRules;
    const bool bCustomSkill = false;
};
struct FCombatIntent
{
    uint64 Sequence = 0; U02::FLifeId Life; ECommand Command = ECommand::Attack;
    double Receive = 0, AimYaw = 0; FVector2D Direction = FVector2D::ZeroVector;
    double AimPitch = 0.; uint8 SkillSlot = 0xFF;
};
struct FAdmissionResult { uint64 Sequence; EAdmission Result; uint64 ActionSequence; };
struct FActiveInterval { U02::FActionId Identity; EAction DefinitionId; int32 RawDamage; double Begin, End; double Yaw; bool bEndExclusive = true; bool bBlockable=true, bParryable=true, bInterrupt=false; uint32 DefinitionVersion=1; uint16 HitIndex=0; uint32 SkillCode=0; };
struct FAdmissionContext { bool bPlaying=true, bGrounded=true, bHardCC=false, bGuard=false, bDodging=false, bFeint=false, bDead=false, bDodgeEnabled=false, bDefenseEnabled=false, bMonster=false; };
struct FDodgeState
{
    uint64 Sequence=0;
    int32 Charges=2;
    double Start=0, MotionEnd=0, LockEnd=0, NextStart=0, RestoreAt=0;
    FVector Direction=FVector::ZeroVector;
    bool Moving(double T) const { return Sequence && T>=Start && T<MotionEnd; }
    bool Locked(double T) const { return Sequence && T>=Start && T<LockEnd; }
    void Recharge(double T);
};
struct FFeintState
{
    double LockEnd=0, LastSuccess=-1;
    uint64 Sequence=0, ActionSequence=0;
    bool Locked(double T) const { return Sequence && T<LockEnd; }
    bool Ready(double T) const { return !Sequence || T>=LastSuccess+1.; }
};
class FResourceModel
{
public:
    double Energy() const { return Value; }
    bool Advance(double T);
    EAdmission CanSpend(const FActionDefinition& D, double T) const;
    double ReadyAt(EAction Id) const { return Ready[static_cast<uint8>(Id)]; }
    bool Spend(const FActionDefinition& D, double T);
    bool SpendEnergy(double Cost, double T);
    bool RestoreEnergy(double Amount, double T);
    void ResetAt(double T) { Value = 100.; Last = T; RegenStart = T; for (double& R : Ready) R = 0.; }
private:
    double Value=100, Last=0, RegenStart=0; double Ready[6] = {};
};
class FTimelineModel;
// NextEvent discovers the earliest unresolved world event before the proposed structural boundary.
// ResolveInterval is strictly before that event; ResolveEvent runs at the committed clock BEFORE
// endpoint sampling, expiry, successor creation, or command admission. Consume events on delivery.
// NextEvent must return the next stable-ordered event; Advance drains ALL events at Now, even at T.
class ITimelineResolver
{
public:
    virtual ~ITimelineResolver() = default;
    virtual TOptional<double> NextEvent(const FTimelineModel& Model, double Through) = 0;
    virtual void ResolveInterval(const FActiveInterval& Interval) = 0;
    virtual void ResolveEvent(FTimelineModel& Model, double At) = 0;
    virtual void ObserveCompletion(const FActionInstance&,bool) {} // output-only presentation audit
};
class FTimelineModel
{
public:
    explicit FTimelineModel(U02::FLifeId InLife, double StartClock = 0) : Life(InLife), Now(StartClock) {}
    bool Advance(double T, ITimelineResolver& Resolver);
    TArray<FAdmissionResult> SubmitBatch(TArray<FCombatIntent> Batch, const FAdmissionContext& Context, ITimelineResolver& Resolver);
    // Only at the current resolver event; never advances or rewinds the clock.
    bool CancelCurrent(ECutoff Reason, bool bReplacementValid = true);
    bool SetGroundedCurrent(bool bGrounded); // Resolver-only authority event, not command permission.
    double Time() const { return Now; }
    U02::FLifeId GetLife() const { return Life; }
    uint64 CommandWatermark() const { return Watermark; }
    const TOptional<FCombatIntent>& GetPending() const { return Pending; }
    bool UpdateAim(double T, double Yaw);
    bool TrackMonsterAtBarrier(double Yaw); // final continuous startup sample at active entry, before endpoint contacts
    bool ResetLife(U02::FLifeId NewLife, double T);
    bool SpendResourceFixture(EAction Skill) { return !bBarrierOpen && !bAdvancing && (Skill==EAction::Q||Skill==EAction::E) && Resource.Spend(Definition(Skill),Now); }
    // Cooperative world barrier: arrive ALL subjects, resolve the sorted world group,
    // then finish ALL subjects. No subject may transition/admit while another is behind.
    double NextBoundaryThrough(double T) const;
    bool ArriveAtBarrier(double T, ITimelineResolver& Collector);
    bool CancelAtBarrier(ECutoff Reason);
    bool GroundedAtBarrier(bool Grounded);
    bool FinishBarrier(ITimelineResolver& Collector);
    // Explicitly event-free helpers for definition/admission tests, NOT world adapter APIs.
    bool AdvanceUnopposed(double T, TArray<FActiveInterval>& Out);
    TArray<FAdmissionResult> SubmitBatchUnopposed(TArray<FCombatIntent> Batch, const FAdmissionContext& Context, TArray<FActiveInterval>& Out);
    bool CancelUnopposed(ECutoff Reason, double T, bool bReplacementValid, TArray<FActiveInterval>& Out);
    void ClearPending() { Pending.Reset(); PendingDodge.Reset(); }
    const FDodgeState& Dodge() const { return DodgeState; }
    const TOptional<FCombatIntent>& GetPendingDodge() const { return PendingDodge; }
    const FActionInstance* Current() const { return Action.Get(); }
    const FFeintState& Feint() const { return FeintState; }
    bool IsFeintRequest(ECommand Command, uint8 Slot = 0xFF) const
    {
        if (Command == ECommand::Q && Action && !Action->IsCustomSkill() && Action->GetDefinition().Id == EAction::Q && Action->Startup(Now)) return true;
        if (Command == ECommand::SkillSlot && Action && Action->IsCustomSkill() && Action->SkillSlot == Slot && Action->GetSkillDefinition().Policy.bCanFeint && Action->Startup(Now)) return true;
        return false;
    }
    const FResourceModel& Resources() const { return Resource; }
    bool RestoreEnergyAt(double Amount, double T) { return Resource.RestoreEnergy(Amount, T); }
    const FDefenseState& Defense() const { return DefenseState; }
    EDefense DefendAtBarrier(FVector ToSource,FVector AttackDirection,bool Blockable,bool Parryable);
    bool HardAtBarrier(EHardCC Kind,double Duration);
    bool SlowAtBarrier(double Fraction,double Duration);
    void DropGuardCurrent() { DefenseState.DropGuard();bAiming=false;ClearPending(); }

    // U06.01 data-driven authority accessors & mutators
    struct FSkillMotionState
    {
        uint64 Sequence = 0;
        double Start = 0., End = 0., SpeedCmPerSec = 0.;
        FVector Direction = FVector::ZeroVector;
        bool bStopOnPawnContact = true;
        bool Moving(double T) const { return Sequence != 0 && T >= Start && T < End; }
    };
    U06::FSkillRegistry& Registry() { return SkillRegistry; }
    const U06::FSkillRegistry& Registry() const { return SkillRegistry; }
    U06::FLoadoutState& Loadout() { return LoadoutState; }
    const U06::FLoadoutState& Loadout() const { return LoadoutState; }
    U06::FAmmoState& Ammo() { return AmmoState; }
    const U06::FAmmoState& Ammo() const { return AmmoState; }
    U06::FCooldownBook& SkillCooldowns() { return CooldownBook; }
    const U06::FCooldownBook& SkillCooldowns() const { return CooldownBook; }
    U06::FEffectContainer& Effects() { return EffectContainer; }
    const U06::FEffectContainer& Effects() const { return EffectContainer; }
    const FSkillMotionState& SkillMotion() const { return SkillMotionState; }
    bool IsAiming() const { return bAiming; }
    bool SwitchBuildClean(U06::EProfession NewProf, U06::ESpecTag NewSpec, const TArray<U06::FSkillId>& NewSlots, double T, FString& OutReason);
    bool HydrateLoadoutFromPersistence(U06::EProfession NewProf, U06::ESpecTag NewSpec, const TArray<U06::FSkillId>& NewSlots, uint64 PersistedRevision, double T, FString& OutReason);
    void SetSkillRanks(const TMap<uint32, int32>& InRanks) { SkillRanks = InRanks; }
    const TMap<uint32, int32>& GetSkillRanksMap() const { return SkillRanks; }
    int32 GetEffectiveSkillRank(uint32 SkillCode) const
    {
        if (LoadoutState.RuleSet == U06::ERuleSet::PvP) return 1;
        if (const int32* Found = SkillRanks.Find(SkillCode)) return FMath::Clamp(*Found, 1, 3);
        return 1;
    }
    void SetImmuneHardCCMask(uint8 InMask) { ImmuneHardCCMask = InMask; }
    uint8 GetImmuneHardCCMask() const { return ImmuneHardCCMask; }
    bool RegisterMonsterLoadout(const TArray<U06::FSkillDefinition>& Defs);
    TArray<U06::FEffectSpec> ConsumePendingCastSelfEffects() { auto Copy = MoveTemp(PendingCastSelfEffects); PendingCastSelfEffects.Empty(); return Copy; }
private:
    void Start(EAction Id, double T, double Yaw);
    void StartSkill(const U06::FSkillDefinition& Resolved, double T, double Yaw, double Pitch, uint8 Slot, FVector2D MoveDir);
    EAdmission Admit(const FCombatIntent& I, const FAdmissionContext& C);
    U02::FLifeId Life; uint64 Watermark=0, Next=0; double Now=0, GraceEnd=0;
    EAction NextCombo=EAction::Attack1;
    TUniquePtr<FActionInstance> Action; TOptional<FCombatIntent> Pending;
    FResourceModel Resource;
    FFeintState FeintState;
    FDefenseState DefenseState;
    FDodgeState DodgeState;
    TOptional<FCombatIntent> PendingDodge;
    U06::FSkillRegistry SkillRegistry;
    U06::FLoadoutState LoadoutState;
    U06::FAmmoState AmmoState;
    U06::FCooldownBook CooldownBook;
    U06::FEffectContainer EffectContainer;
    FSkillMotionState SkillMotionState;
    bool bAiming = false;
    double AimStartSeconds = 0.;
    TArray<U06::FEffectSpec> PendingCastSelfEffects;
    TMap<uint32, int32> SkillRanks;
    uint8 ImmuneHardCCMask = 0;
    EAdmission AdmitDodge(const FCombatIntent& I);
    bool bDead = false, bGrounded = true, bResolvingEvent = false, bAdvancing = false, bBarrierOpen = false;
    void DeliverBefore(double Stop, ITimelineResolver& Collector);
    void CompleteCurrent(ITimelineResolver& Collector);
};
}
