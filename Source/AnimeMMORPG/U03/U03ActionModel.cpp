#include "U03ActionModel.h"
namespace AnimeMMORPG::U03
{
void FDodgeState::Recharge(double T)
{
    while(Charges<2 && T>=RestoreAt){++Charges;RestoreAt=Charges<2?RestoreAt+2.:0.;}
}
EAdmission FTimelineModel::AdmitDodge(const FCombatIntent& I)
{
    if(DodgeState.Charges==0)return EAdmission::Resource;
    if(Action && !Action->Startup(Now))return EAdmission::Busy;
    if(Now<DodgeState.NextStart)
    {
        const bool Replaced=PendingDodge.IsSet();PendingDodge=I;
        return Replaced?EAdmission::Replaced:EAdmission::Queued;
    }
    // All replacement conditions are validated before mutating an existing attack.
    if(Action){Action->Cancel(ECutoff::Dodge,Now,true);Action.Reset();}
    AmmoState.CancelReload();bAiming=false;SkillMotionState.End=FMath::Min(SkillMotionState.End,Now);
    Pending.Reset();PendingDodge.Reset();GraceEnd=0;NextCombo=EAction::Attack1;
    const FVector2D Local=I.Direction.GetSafeNormal();
    const FRotator Aim(0,I.AimYaw,0);
    DodgeState.Direction=Local.IsNearlyZero()?-Aim.Vector():Aim.RotateVector(FVector(Local.X,Local.Y,0));
    ++DodgeState.Sequence;DodgeState.Start=Now;DodgeState.MotionEnd=Now+.25;DodgeState.LockEnd=Now+.35;DodgeState.NextStart=Now+.60;
    if(DodgeState.Charges==2)DodgeState.RestoreAt=Now+2.;
    --DodgeState.Charges;return EAdmission::Accepted;
}
const FActionDefinition& Definition(EAction Id)
{
    static const FActionDefinition Table[] = {
        {EAction::Attack1,1,.16,.22,.40,60,0,0},
        {EAction::Attack2,1,.18,.25,.45,70,0,0},
        {EAction::Attack3,1,.26,.36,.60,90,0,0},
        {EAction::Q,1,.30,.40,.80,100,20,4},
        {EAction::E,1,.25,.35,.75,80,25,6,FVector(100,60,90),FVector(100,0,90),true,true,true},
        {EAction::Monster,1,.60,.75,1.50,100,0,0}};
    check(static_cast<uint8>(Id)<UE_ARRAY_COUNT(Table));
    return Table[static_cast<uint8>(Id)];
}
namespace
{
FActionDefinition LegacyAdapterFromSkill(const U06::FSkillDefinition& S)
{
    FActionDefinition Out;
    Out.Id = S.LegacyActionId < 6 ? static_cast<EAction>(S.LegacyActionId) : EAction::Q;
    Out.Version = S.Version;
    Out.ActiveStart = S.FirstActiveStart();
    Out.ActiveEnd = S.LastActiveEnd();
    Out.Duration = S.Duration;
    Out.RawDamage = S.Windows.IsEmpty() ? 0 : S.Windows[0].RawDamage;
    Out.Cost = S.EnergyCost;
    Out.Cooldown = S.Cooldown;
    if (!S.Windows.IsEmpty())
    {
        Out.HalfExtentsCm = S.Windows[0].Delivery.HalfExtentsCm;
        Out.CenterFromFeetCm = S.Windows[0].Delivery.CenterFromFeetCm;
        Out.bBlockable = S.Windows[0].bBlockable;
        Out.bParryable = S.Windows[0].bParryable;
        Out.bInterrupt = S.Windows[0].bInterrupt;
    }
    return Out;
}
}
FActionInstance::FActionInstance(EAction Id,U02::FActionId InIdentity,double InStart,double InYaw)
    : Identity(InIdentity),Start(InStart),Yaw(InYaw),Rules(Definition(Id)),SkillRules(U06::FSkillRegistry::FromLegacyAction(static_cast<uint8>(Id))),bCustomSkill(false) {}
FActionInstance::FActionInstance(const U06::FSkillDefinition& InSkill,U02::FActionId InIdentity,double InStart,double InYaw,double InAimPitch,uint8 InSkillSlot)
    : Identity(InIdentity),Start(InStart),Yaw(InYaw),AimPitch(InAimPitch),SkillSlot(InSkillSlot),Rules(LegacyAdapterFromSkill(InSkill)),SkillRules(InSkill),bCustomSkill(true) {}
bool FActionInstance::Cancel(ECutoff Reason,double T,bool Valid)
{
    if(!FMath::IsFinite(T)||T<Start||T>=End()||T>=Cutoff) return false;
    if(Reason==ECutoff::Feint && !SkillRules.Policy.bCanFeint)return false;
    if(Reason==ECutoff::Dodge && !SkillRules.Policy.bCanCancelByDodgeInStartup)return false;
    if(Reason==ECutoff::Guard && !SkillRules.Policy.bCanCancelByGuardInStartup)return false;
    if(Reason==ECutoff::Interrupt && !SkillRules.Policy.bInterruptibleStartup)return false;
    if(Reason==ECutoff::Dodge||Reason==ECutoff::Guard||Reason==ECutoff::Interrupt||Reason==ECutoff::Feint)
        if(!Valid||!Startup(T)) return false;
    Cutoff=T; return true;
}
bool FResourceModel::Advance(double T)
{
    if(!FMath::IsFinite(T)||T<Last) return false;
    Value=FMath::Min(100.,Value+10.*FMath::Max(0.,T-FMath::Max(Last,RegenStart)));
    Last=T; return true;
}
EAdmission FResourceModel::CanSpend(const FActionDefinition& D,double T) const
{
    if(T<Ready[static_cast<uint8>(D.Id)]) return EAdmission::Cooldown;
    return Value<D.Cost?EAdmission::Resource:EAdmission::Accepted;
}
bool FResourceModel::Spend(const FActionDefinition& D,double T)
{
    if(!Advance(T)||CanSpend(D,T)!=EAdmission::Accepted) return false;
    if(D.Cost>0){Value-=D.Cost;RegenStart=T+1.;}
    Ready[static_cast<uint8>(D.Id)]=T+D.Cooldown; return true;
}
bool FResourceModel::SpendEnergy(double Cost,double T)
{
    if(!Advance(T)||!FMath::IsFinite(Cost)||Cost<0.||Value<Cost) return false;
    if(Cost>0.){Value-=Cost;RegenStart=T+1.;}
    return true;
}
bool FResourceModel::RestoreEnergy(double Amount,double T)
{
    if(!Advance(T)||!FMath::IsFinite(Amount)||Amount<=0.) return false;
    Value=FMath::Min(100.,Value+Amount);
    return true;
}
void FTimelineModel::Start(EAction Id,double T,double Yaw)
{
    Action=MakeUnique<FActionInstance>(Id,U02::FActionId{Life,++Next},T,FRotator::NormalizeAxis(Yaw));
    if(Id<=EAction::Attack3) NextCombo=Id==EAction::Attack3?EAction::Attack1:static_cast<EAction>(static_cast<uint8>(Id)+1);
    else NextCombo=EAction::Attack1;
}
void FTimelineModel::StartSkill(const U06::FSkillDefinition& Resolved,double T,double Yaw,double Pitch,uint8 Slot,FVector2D MoveDir)
{
    const double ClampedPitch=FMath::Clamp(FMath::IsFinite(Pitch)?Pitch:0.,-85.,85.);
    Action=MakeUnique<FActionInstance>(Resolved,U02::FActionId{Life,++Next},T,FRotator::NormalizeAxis(Yaw),ClampedPitch,Slot);
    Action->bAimSteadyCaptured=EffectContainer.HasTag(U06::ESkillTag::AimSteady,T);
    if(!Resolved.bIsNormalAttack) NextCombo=EAction::Attack1;
    if(Resolved.Motion.bEnabled && Resolved.Motion.SpeedCmPerSec()>0.)
    {
        const FRotator Aim(0.,Action->Yaw,0.);
        FVector Dir=Aim.Vector();
        if(Resolved.Motion.DirectionMode==U06::EMotionDirectionMode::AimBackward) Dir=-Aim.Vector();
        else if(Resolved.Motion.DirectionMode==U06::EMotionDirectionMode::MoveInputOrBackward)
        {
            const FVector2D Local=MoveDir.GetSafeNormal();
            Dir=Local.IsNearlyZero()?-Aim.Vector():Aim.RotateVector(FVector(Local.X,Local.Y,0.));
        }
        ++SkillMotionState.Sequence;
        SkillMotionState.Start=T+Resolved.Motion.StartOffsetSeconds;
        SkillMotionState.End=T+Resolved.Motion.EndOffsetSeconds;
        SkillMotionState.SpeedCmPerSec=Resolved.Motion.SpeedCmPerSec();
        SkillMotionState.Direction=Dir.GetSafeNormal2D();
        SkillMotionState.bStopOnPawnContact=Resolved.Motion.bStopOnPawnContact;
    }
    for(const auto& E:Resolved.OnCastSelfEffects)
    {
        if(E.Kind==U06::EEffectKind::StatMod)
            EffectContainer.ApplyStatMod(Life,E.SourceKey?E.SourceKey:Resolved.Id.Code,E.StatMod,E.Magnitude,E.DurationSeconds,T);
        else if(E.Kind==U06::EEffectKind::StateTag)
            EffectContainer.GrantTag(E.Tag,E.DurationSeconds,T);
        else if(E.Kind==U06::EEffectKind::AmmoAction)
            AmmoState.Refill(int32(E.Magnitude),E.AmmoAction==U06::EAmmoActionKind::RefillFull);
        else if(E.Kind==U06::EEffectKind::EnergyRestore)
            Resource.RestoreEnergy(E.Magnitude,T);
        else
            PendingCastSelfEffects.Add(E);
    }
    if(Resolved.Policy.bCountsAsHostile) LoadoutState.MarkHostile(T);
}
bool FTimelineModel::Advance(double T, ITimelineResolver& Resolver)
{
    if (!FMath::IsFinite(T) || T < Now || bAdvancing || bBarrierOpen) return false;
    TGuardValue<bool> Advancing(bAdvancing, true);
    bool First = true;
    while (First || Now < T)
    {
        First = false;
        double Boundary = NextBoundaryThrough(T);
        const TOptional<double> Event = Resolver.NextEvent(*this, Boundary);
        if (Event.IsSet() && (!FMath::IsFinite(Event.GetValue()) || Event.GetValue() < Now || Event.GetValue() > Boundary)) return false;
        const double Stop = Event.IsSet() ? Event.GetValue() : Boundary;
        DeliverBefore(Stop, Resolver);
        // Drain the complete timestamp group, including events discovered by a callback.
        // Even at T, nothing may sample, expire, create a successor or admit between events.
        TOptional<double> CurrentEvent = Event;
        while (CurrentEvent.IsSet())
        {
            {
                TGuardValue<bool> Resolving(bResolvingEvent, true);
                Resolver.ResolveEvent(*this, Now);
            }
            CurrentEvent = Resolver.NextEvent(*this, Now);
            if (CurrentEvent.IsSet() && (!FMath::IsFinite(CurrentEvent.GetValue()) || CurrentEvent.GetValue() != Now)) return false;
        }
        CompleteCurrent(Resolver);
    }
    return true;
}

void FTimelineModel::CompleteCurrent(ITimelineResolver& Resolver)
{
    if(PendingDodge.IsSet() && Now>=PendingDodge->Receive+.15)PendingDodge.Reset();
    if(PendingDodge.IsSet() && Now>=DodgeState.NextStart && bGrounded && !bDead && !DefenseState.Locked(Now) && !DefenseState.bGuard)
    {const auto I=PendingDodge.GetValue();PendingDodge.Reset();AdmitDodge(I);}
    // Only now can an endpoint contact exist: cancellation at this timestamp excludes it.
    if (Action)
    {
        const auto& D = Action->GetDefinition();
        const auto& S = Action->GetSkillDefinition();
        for (const auto& W : S.Windows)
        {
            if (W.Delivery.Kind == U06::EDeliveryKind::SelfUtility)
            {
                const uint32 Bit = W.HitIndex < 32 ? (1u << W.HitIndex) : 0u;
                if (Now >= Action->Start + W.ActiveStart && Now < Action->Cutoff && (Bit == 0u || !(Action->TriggeredSelfMask & Bit)))
                {
                    Action->TriggeredSelfMask |= Bit;
                    for (const auto& E : W.OnHitSelfEffects)
                    {
                        if (E.Kind == U06::EEffectKind::AmmoAction)
                            AmmoState.Refill(int32(E.Magnitude), E.AmmoAction == U06::EAmmoActionKind::RefillFull);
                        else if (E.Kind == U06::EEffectKind::StatMod)
                            EffectContainer.ApplyStatMod(Life, E.SourceKey ? E.SourceKey : S.Id.Code, E.StatMod, E.Magnitude, E.DurationSeconds, Now);
                        else if (E.Kind == U06::EEffectKind::StateTag)
                            EffectContainer.GrantTag(E.Tag, E.DurationSeconds, Now);
                        else if (E.Kind == U06::EEffectKind::EnergyRestore)
                            Resource.RestoreEnergy(E.Magnitude, Now);
                        else
                            PendingCastSelfEffects.Add(E);
                    }
                }
                continue;
            }
            if (Now >= Action->Start + W.ActiveStart && Now < Action->Start + W.ActiveEnd && Now < Action->Cutoff)
                Resolver.ResolveInterval({Action->Identity,D.Id,W.RawDamage,Now,Now,Action->Yaw,false,W.bBlockable,W.bParryable,W.bInterrupt,S.Version,W.HitIndex,S.Id.Code});
        }
        const bool Cancelled = Now >= Action->Cutoff;
        if (Cancelled || Now >= Action->End())
        {
            const bool Natural = !Cancelled;
              Resolver.ObserveCompletion(*Action,Natural);
            const double End = Natural ? Action->End() : Action->Cutoff;
            GraceEnd = Natural && bGrounded && !bDead && !Action->IsCustomSkill() && D.Id <= EAction::Attack3 ? End + .15 : 0;
            Action.Reset();
            if (Natural && bGrounded && !bDead && Pending.IsSet() && Pending->Receive + .15 > End)
            {
                const auto Buffered = Pending.GetValue();
                Pending.Reset();
                if (LoadoutState.Capabilities.bUsesAmmo)
                {
                    if (AmmoState.Current > 0)
                    {
                        if (const auto* BasicDef = SkillRegistry.FindBasicAttack(LoadoutState.Profession))
                        {
                            const auto Resolved = BasicDef->ResolveForCast(LoadoutState.RuleSet, false);
                            if (AmmoState.Spend(Resolved.AmmoCost))
                                StartSkill(Resolved, End, Buffered.AimYaw, Buffered.AimPitch, 0xFF, Buffered.Direction);
                        }
                    }
                    else if (AmmoState.CanStartReload())
                    {
                        bAiming = false;
                        EffectContainer.ConsumeTag(U06::ESkillTag::AimSteady, End);
                        AmmoState.StartReload(End);
                    }
                }
                else
                {
                    Start(NextCombo, End, Buffered.AimYaw);
                }
            }
            else Pending.Reset();
        }
    }
    if (Pending.IsSet() && Now >= Pending->Receive + .15) Pending.Reset();
    if (!Action && Now >= GraceEnd) NextCombo = EAction::Attack1;
}
void FTimelineModel::DeliverBefore(double Stop, ITimelineResolver& Resolver)
{
    if (Action && Stop > Now)
    {
        const auto& D = Action->GetDefinition();
        const auto& S = Action->GetSkillDefinition();
        for (const auto& W : S.Windows)
        {
            const double Begin = FMath::Max(Now, Action->Start + W.ActiveStart);
            const double End = FMath::Min(Stop, FMath::Min(Action->Start + W.ActiveEnd, Action->Cutoff));
            if (Begin < End)
                Resolver.ResolveInterval({Action->Identity,D.Id,W.RawDamage,Begin,End,Action->Yaw,true,W.bBlockable,W.bParryable,W.bInterrupt,S.Version,W.HitIndex,S.Id.Code});
        }
    }
    Resource.Advance(Stop);
    DefenseState.Advance(Stop);
    DodgeState.Recharge(Stop);
    AmmoState.Advance(Stop);
    CooldownBook.Advance(Stop);
    if (bAiming && Stop >= AimStartSeconds + 0.25 && !EffectContainer.HasTag(U06::ESkillTag::AimSteady, Stop))
        EffectContainer.GrantTag(U06::ESkillTag::AimSteady, 3600., Stop);
    Now = Stop;
}
double FTimelineModel::NextBoundaryThrough(double T) const
{
    double Boundary = DefenseState.Boundary(Now,T);
    Boundary = FMath::Min(Boundary, AmmoState.Boundary(Now, T));
    Boundary = FMath::Min(Boundary, CooldownBook.Boundary(Now, T));
    Boundary = FMath::Min(Boundary, EffectContainer.Boundary(Now, T));
    auto Split = [&](double At) { if (At > Now) Boundary = FMath::Min(Boundary, At); };
    if (Action)
    {
        const auto& S = Action->GetSkillDefinition();
        for (const auto& W : S.Windows) { Split(Action->Start + W.ActiveStart); Split(Action->Start + W.ActiveEnd); }
        Split(Action->End());
    }
    if (Pending.IsSet()) Split(Pending->Receive+.15);
    if (!Action) Split(GraceEnd);
    Split(FeintState.LockEnd);
    Split(DodgeState.MotionEnd);Split(DodgeState.LockEnd);Split(DodgeState.NextStart);
    if (SkillMotionState.Sequence) { Split(SkillMotionState.Start); Split(SkillMotionState.End); }
    if (bAiming) Split(AimStartSeconds + 0.25);
    if(DodgeState.Charges<2)Split(DodgeState.RestoreAt);
    if(PendingDodge.IsSet())Split(PendingDodge->Receive+.15);
    return Boundary;
}
bool FTimelineModel::ArriveAtBarrier(double T, ITimelineResolver& Collector)
{
    if (bAdvancing || bBarrierOpen || !FMath::IsFinite(T) || T<Now || NextBoundaryThrough(T)!=T) return false;
    DeliverBefore(T,Collector); bBarrierOpen=true; return true;
}
bool FTimelineModel::CancelAtBarrier(ECutoff Reason)
{ if(!bBarrierOpen)return false; TGuardValue<bool> Resolving(bResolvingEvent,true); return CancelCurrent(Reason); }
bool FTimelineModel::GroundedAtBarrier(bool Grounded)
{ if(!bBarrierOpen)return false; TGuardValue<bool> Resolving(bResolvingEvent,true); return SetGroundedCurrent(Grounded); }
bool FTimelineModel::FinishBarrier(ITimelineResolver& Collector)
{ if(!bBarrierOpen)return false; CompleteCurrent(Collector); bBarrierOpen=false; return true; }
bool FTimelineModel::UpdateAim(double T,double Yaw)
{ if(bBarrierOpen||bAdvancing||!FMath::IsFinite(Yaw)||T!=Now)return false;
  if(DefenseState.bGuard){DefenseState.Yaw=FRotator::NormalizeAxis(Yaw);return true;}
  if(!Action||!Action->Startup(T))return false; Action->Yaw=FRotator::NormalizeAxis(Yaw); return true; }
bool FTimelineModel::TrackMonsterAtBarrier(double Yaw)
{
    if(!bBarrierOpen||!FMath::IsFinite(Yaw)||!Action||Action->GetDefinition().Id!=EAction::Monster||Now>=Action->Cutoff||Now>Action->Start+Action->GetDefinition().ActiveStart)return false;
    Action->Yaw=FRotator::NormalizeAxis(Yaw);return true;
}
bool FTimelineModel::ResetLife(U02::FLifeId NewLife,double T)
{
    if(bBarrierOpen||bAdvancing||T<Now||NewLife.Pawn!=Life.Pawn||NewLife.Generation<=Life.Generation)return false;
    Life=NewLife;Now=T;Action.Reset();Pending.Reset();NextCombo=EAction::Attack1;GraceEnd=0;
    bDead=false;bGrounded=true;FeintState=FFeintState();Resource=FResourceModel();DefenseState=FDefenseState();DefenseState.Last=T;DefenseState.FreeSince=T;DodgeState=FDodgeState();PendingDodge.Reset();
    AmmoState.ResetFull();CooldownBook.Reset();EffectContainer.ClearAll();SkillMotionState=FSkillMotionState();bAiming=false;AimStartSeconds=0.;PendingCastSelfEffects.Empty();Next=0;return true;
}
bool FTimelineModel::SwitchBuildClean(U06::EProfession NewProf,U06::ESpecTag NewSpec,const TArray<U06::FSkillId>& NewSlots,double T,FString& OutReason)
{
    if(bBarrierOpen||bAdvancing||bDead||!FMath::IsFinite(T)||T<Now)
    {
        OutReason=TEXT("Không thể đổi nghề/bộ kỹ năng lúc này.");
        return false;
    }
    if(DefenseState.Locked(T))
    {
        OutReason=TEXT("Không thể đổi nghề/bộ kỹ năng khi đang bị khống chế cứng.");
        return false;
    }
    const auto Pool=SkillRegistry.AllowedPool(NewProf,NewSpec);
    if(!LoadoutState.ApplySwitch(NewProf,NewSpec,NewSlots,Pool,T,OutReason)) return false;
    Action.Reset();Pending.Reset();PendingDodge.Reset();NextCombo=EAction::Attack1;GraceEnd=0;
    FeintState=FFeintState();
    DefenseState=FDefenseState();DefenseState.Last=T;DefenseState.FreeSince=T;
    DodgeState=FDodgeState();
    SkillMotionState=FSkillMotionState();
    bAiming=false;AimStartSeconds=0.;
    Resource.ResetAt(T);
    CooldownBook.Reset();
    EffectContainer.ClearAll();
    PendingCastSelfEffects.Empty();
    AmmoState.Configure(LoadoutState.Capabilities);
    return true;
}
bool FTimelineModel::HydrateLoadoutFromPersistence(U06::EProfession NewProf, U06::ESpecTag NewSpec, const TArray<U06::FSkillId>& NewSlots, uint64 PersistedRevision, double T, FString& OutReason)
{
    if (bBarrierOpen || bAdvancing || !FMath::IsFinite(T))
    {
        OutReason = TEXT("Không thể nạp bộ kỹ năng khi timeline đang xử lý.");
        return false;
    }
    if (NewProf != U06::EProfession::KiemVu && NewProf != U06::EProfession::CoXa)
    {
        OutReason = TEXT("Nghề nhân vật không hợp lệ cho người chơi.");
        return false;
    }
    if (NewSpec != U06::ESpecTag::Base && NewSpec != U06::ESpecTag::SpecA && NewSpec != U06::ESpecTag::SpecB)
    {
        OutReason = TEXT("Biến Thức không hợp lệ.");
        return false;
    }
    const auto Pool = SkillRegistry.AllowedPool(NewProf, NewSpec);
    if (!U06::FLoadoutState::ValidateSlots(NewSlots, Pool, OutReason))
        return false;

    LoadoutState.Profession = NewProf;
    LoadoutState.Spec = NewSpec;
    LoadoutState.Capabilities = U06::FClassCapabilities::ForProfession(NewProf, NewSpec);
    for (int32 I = 0; I < U06::FLoadoutState::SlotCount; ++I)
        LoadoutState.Slots[I] = NewSlots[I];
    LoadoutState.LoadoutRevision = FMath::Max<uint64>(1, PersistedRevision);

    Action.Reset(); Pending.Reset(); PendingDodge.Reset(); NextCombo = EAction::Attack1; GraceEnd = 0;
    FeintState = FFeintState();
    DefenseState = FDefenseState(); DefenseState.Last = T; DefenseState.FreeSince = T;
    DodgeState = FDodgeState();
    SkillMotionState = FSkillMotionState();
    bAiming = false; AimStartSeconds = 0.;
    Resource.ResetAt(T);
    CooldownBook.Reset();
    EffectContainer.ClearAll();
    PendingCastSelfEffects.Empty();
    AmmoState.Configure(LoadoutState.Capabilities);
    OutReason.Empty();
    return true;
}
bool FTimelineModel::CancelCurrent(ECutoff Reason, bool Valid)
{
    if (!bResolvingEvent) return false;
    const bool Lifecycle = Reason == ECutoff::Death || Reason == ECutoff::LostGround || Reason == ECutoff::HardCC || Reason == ECutoff::Return;
    if (Lifecycle)
    {
        if (Reason == ECutoff::Death){bDead = true;DefenseState.EndHard(Now);DefenseState.Slows.Empty();EffectContainer.ClearAll();}
        else if(Reason==ECutoff::LostGround)bGrounded = false;
        DefenseState.DropGuard();
        AmmoState.CancelReload();
        bAiming = false;
        EffectContainer.ConsumeTag(U06::ESkillTag::AimSteady, Now);
        SkillMotionState.End = FMath::Min(SkillMotionState.End, Now);
        // Lifecycle state and combo invalidation do not depend on an old action's window.
        Pending.Reset(); NextCombo = EAction::Attack1; GraceEnd = 0;
        PendingDodge.Reset();DodgeState.MotionEnd=FMath::Min(DodgeState.MotionEnd,Now);
        if(Reason==ECutoff::Death||Reason==ECutoff::HardCC)DodgeState.LockEnd=FMath::Min(DodgeState.LockEnd,Now);
    }
    else if (Reason == ECutoff::Interrupt && AmmoState.bReloading)
    {
        AmmoState.CancelReload();
        return true;
    }
    if (!Action || !Action->Cancel(Reason, Now, Valid)) return Lifecycle;
    SkillMotionState.End = FMath::Min(SkillMotionState.End, Now);
    Pending.Reset();
    NextCombo = EAction::Attack1;
    return true;
}
bool FTimelineModel::SetGroundedCurrent(bool Grounded)
{
    if (!bResolvingEvent) return false;
    if (!Grounded) return CancelCurrent(ECutoff::LostGround);
    bGrounded = true; // Explicit authority landing event; never inferred from admission context.
    return true;
}
namespace
{
class FUnopposedCollector final : public ITimelineResolver
{
public:
    explicit FUnopposedCollector(TArray<FActiveInterval>& InOut) : Out(InOut) {}
    TArray<FActiveInterval>& Out;
    TOptional<double> CancelAt;
    ECutoff Reason = ECutoff::Death;
    bool Valid = true, Accepted = false;
    TOptional<double> NextEvent(const FTimelineModel&, double Through) override
    { return CancelAt.IsSet() && CancelAt.GetValue() <= Through ? CancelAt : TOptional<double>(); }
    void ResolveInterval(const FActiveInterval& I) override { Out.Add(I); }
    void ResolveEvent(FTimelineModel& M, double) override
    { CancelAt.Reset(); Accepted = M.CancelCurrent(Reason, Valid); }
};
}
bool FTimelineModel::AdvanceUnopposed(double T, TArray<FActiveInterval>& Out)
{ FUnopposedCollector Collector(Out); return Advance(T, Collector); }
TArray<FAdmissionResult> FTimelineModel::SubmitBatchUnopposed(TArray<FCombatIntent> Batch, const FAdmissionContext& C, TArray<FActiveInterval>& Out)
{ FUnopposedCollector Collector(Out); return SubmitBatch(MoveTemp(Batch), C, Collector); }
bool FTimelineModel::CancelUnopposed(ECutoff Reason, double T, bool Valid, TArray<FActiveInterval>& Out)
{
    if (!FMath::IsFinite(T) || T < Now) return false;
    FUnopposedCollector Collector(Out);
    Collector.CancelAt = T; Collector.Reason = Reason; Collector.Valid = Valid;
    return Advance(T, Collector) && Collector.Accepted;
}
bool FTimelineModel::RegisterMonsterLoadout(const TArray<U06::FSkillDefinition>& Defs)
{
    if (bBarrierOpen || bAdvancing) return false;
    LoadoutState.Profession = U06::EProfession::Monster;
    LoadoutState.Spec = U06::ESpecTag::Base;
    LoadoutState.Capabilities = U06::FClassCapabilities::ForProfession(U06::EProfession::Monster, U06::ESpecTag::Base);
    for (int32 I = 0; I < U06::FLoadoutState::SlotCount; ++I)
        LoadoutState.Slots[I] = U06::FSkillId{};
    const int32 Count = FMath::Min<int32>(Defs.Num(), U06::FLoadoutState::SlotCount);
    for (int32 I = 0; I < Count; ++I)
    {
        if (!Defs[I].IsValid()) continue;
        SkillRegistry.Register(Defs[I]);
        LoadoutState.Slots[I] = Defs[I].Id;
    }
    return true;
}
EAdmission FTimelineModel::Admit(const FCombatIntent& I,const FAdmissionContext& C)
{
    if(C.bMonster)
    {
        if(I.Command!=ECommand::Monster)return EAdmission::Unsupported;
        if(bDead||!bGrounded||!C.bPlaying||!C.bGrounded||C.bDead||C.bHardCC||DefenseState.Locked(Now))return EAdmission::Locked;
        if(Action)return EAdmission::Busy;
        if(I.SkillSlot!=0xFF)
        {
            const auto SlotId=LoadoutState.GetSlot(I.SkillSlot);
            const auto* RawDef=SlotId.IsValid()?SkillRegistry.FindByCode(SlotId.Code):nullptr;
            if(!RawDef||!RawDef->IsValid())return EAdmission::Unsupported;
            if(!CooldownBook.IsReady(*RawDef,Now))return EAdmission::Cooldown;
            CooldownBook.Spend(*RawDef,Now);
            ClearPending();GraceEnd=0;
            StartSkill(*RawDef,Now,I.AimYaw,I.AimPitch,I.SkillSlot,I.Direction);
            return EAdmission::Accepted;
        }
        ClearPending();GraceEnd=0;Start(EAction::Monster,Now,I.AimYaw);return EAdmission::Accepted;
    }
    if(I.Command==ECommand::Monster)return EAdmission::Unsupported;
    if(I.Command==ECommand::AimRelease)
    {
        if(!LoadoutState.Capabilities.bHasAimMode)return EAdmission::Unsupported;
        bAiming=false;EffectContainer.ConsumeTag(U06::ESkillTag::AimSteady,Now);return EAdmission::Accepted;
    }
    if(I.Command==ECommand::AimPress)
    {
        if(!LoadoutState.Capabilities.bHasAimMode)return EAdmission::Unsupported;
        if(bDead||!bGrounded||!C.bPlaying||!C.bGrounded||C.bHardCC||C.bDead||DefenseState.Locked(Now)||DodgeState.Locked(Now)||FeintState.Locked(Now)||AmmoState.bReloading)return EAdmission::Locked;
        if(!bAiming){bAiming=true;AimStartSeconds=Now;}
        return EAdmission::Accepted;
    }
    if(C.bDefenseEnabled && I.Command==ECommand::GuardRelease)
    {
        if(!LoadoutState.Capabilities.bHasGuard)return EAdmission::Unsupported;
        DefenseState.ReleaseGuard();return EAdmission::Accepted;
    }
    if(C.bDefenseEnabled && I.Command==ECommand::Escape)
    {
        if(bDead||!C.bPlaying||C.bDead)return EAdmission::Locked;
        if(!DefenseState.Locked(Now))return EAdmission::Locked;
        if(Now<DefenseState.XReadyAt)return EAdmission::Cooldown;
        DefenseState.Escape(Now);ClearPending();return EAdmission::Accepted;
    }
    if(C.bDefenseEnabled && I.Command==ECommand::Guard)
    {
        // U06.08 hard rule: professions without bHasGuard (e.g. CoXa) NEVER guard or parry.
        if(!LoadoutState.Capabilities.bHasGuard)return EAdmission::Unsupported;
        const bool Valid=!bDead&&bGrounded&&C.bPlaying&&C.bGrounded&&!C.bHardCC&&!C.bDead&&!C.bFeint&&!C.bDodging
            &&!FeintState.Locked(Now)&&!DodgeState.Locked(Now)&&!DefenseState.Locked(Now)&&(!Action||(Action->GetSkillDefinition().Policy.bCanCancelByGuardInStartup&&Action->Startup(Now)));
        if(!DefenseState.PressGuard(Now,I.AimYaw,Valid))return EAdmission::Locked;
        if(Action){Action->Cancel(ECutoff::Guard,Now);Action.Reset();}
        ClearPending();GraceEnd=0;NextCombo=EAction::Attack1;return EAdmission::Accepted;
    }
    if(FeintState.Locked(Now)||DefenseState.bGuard||DefenseState.Locked(Now))return EAdmission::Locked;
    if(bDead||!C.bPlaying||C.bHardCC||C.bGuard||C.bDodging||C.bFeint||C.bDead) return EAdmission::Locked;
    if(I.Command==ECommand::Dodge && C.bDodgeEnabled)
    {
        if(!bGrounded||!C.bGrounded)return EAdmission::Locked;
        return AdmitDodge(I);
    }
    if(DodgeState.Locked(Now))return EAdmission::Locked;
    if(IsFeintRequest(I.Command,I.SkillSlot))
    {
        if(!FeintState.Ready(Now))return EAdmission::Cooldown;
        FeintState.ActionSequence=Action->Identity.Sequence;
        if(!Action->Cancel(ECutoff::Feint,Now))return EAdmission::Busy;
        Action.Reset();SkillMotionState.End=FMath::Min(SkillMotionState.End,Now);ClearPending();GraceEnd=0;NextCombo=EAction::Attack1;
        FeintState.LastSuccess=Now;FeintState.LockEnd=Now+.20;++FeintState.Sequence;
        return EAdmission::Accepted;
    }
    if(I.Command==ECommand::Reload)
    {
        if(!LoadoutState.Capabilities.bUsesAmmo)return EAdmission::Unsupported;
        if(!bGrounded||!C.bGrounded)return EAdmission::Locked;
        if(Action||AmmoState.bReloading)return EAdmission::Busy;
        if(!AmmoState.CanStartReload())return EAdmission::Resource;
        bAiming=false;EffectContainer.ConsumeTag(U06::ESkillTag::AimSteady,Now);
        AmmoState.StartReload(Now);return EAdmission::Accepted;
    }
    if(I.Command==ECommand::SkillSlot)
    {
        const auto SlotId=LoadoutState.GetSlot(I.SkillSlot);
        const auto* RawDef=SlotId.IsValid()?SkillRegistry.FindByCode(SlotId.Code):nullptr;
        if(!RawDef||!RawDef->IsValid())return EAdmission::Unsupported;
        const bool bTagEnhance=RawDef->TagEnhancement.bEnabled&&EffectContainer.HasTag(RawDef->TagEnhancement.ConsumeTag,Now);
        const auto Resolved=RawDef->ResolveForCast(LoadoutState.RuleSet,bTagEnhance,GetEffectiveSkillRank(RawDef->Id.Code));
        if(!Resolved.Policy.bAllowAirborne&&(!bGrounded||!C.bGrounded))return EAdmission::Locked;
        if(AmmoState.bReloading&&!Resolved.Policy.bCanCancelReload)return EAdmission::Busy;
        if(Action)
        {
            const bool CanCancelNormal=Action->GetSkillDefinition().bIsNormalAttack&&Resolved.Policy.bCanCancelNormalRecovery&&Now>=Action->Start+Action->GetSkillDefinition().LastActiveEnd();
            if(!CanCancelNormal)return EAdmission::Busy;
        }
        if(Resolved.Policy.RequiredTag!=U06::ESkillTag::None&&!EffectContainer.HasTag(Resolved.Policy.RequiredTag,Now))
            return EAdmission::Locked;
        if(!CooldownBook.IsReady(Resolved,Now))return EAdmission::Cooldown;
        if(Resource.Energy()<Resolved.EnergyCost||!AmmoState.CanSpend(Resolved.AmmoCost))return EAdmission::Resource;
        if(AmmoState.bReloading&&Resolved.Policy.bCanCancelReload)AmmoState.CancelReload();
        Resource.SpendEnergy(Resolved.EnergyCost,Now);
        AmmoState.Spend(Resolved.AmmoCost);
        CooldownBook.Spend(Resolved,Now);
        if(bTagEnhance)
            EffectContainer.ConsumeTag(RawDef->TagEnhancement.ConsumeTag,Now);
        if(Resolved.Policy.bConsumeRequiredTag&&Resolved.Policy.RequiredTag!=U06::ESkillTag::None)
            EffectContainer.ConsumeTag(Resolved.Policy.RequiredTag,Now);
        ClearPending();GraceEnd=0;
        StartSkill(Resolved,Now,I.AimYaw,I.AimPitch,I.SkillSlot,I.Direction);
        return EAdmission::Accepted;
    }
    if(!bGrounded||!C.bGrounded)return EAdmission::Locked;
    if(AmmoState.bReloading)return EAdmission::Busy;
    if(I.Command!=ECommand::Attack&&I.Command!=ECommand::Q&&I.Command!=ECommand::E) return EAdmission::Unsupported;
    if(I.Command==ECommand::Attack)
    {
        if(LoadoutState.Capabilities.bUsesAmmo)
        {
            if(AmmoState.Current==0)
            {
                if(Action)return EAdmission::Busy;
                bAiming=false;EffectContainer.ConsumeTag(U06::ESkillTag::AimSteady,Now);
                return AmmoState.StartReload(Now)?EAdmission::Accepted:EAdmission::Resource;
            }
            if(Action)
            {
                if(!Action->GetSkillDefinition().bIsNormalAttack) return EAdmission::Busy;
                const bool Replaced=Pending.IsSet(); Pending=I;
                return Replaced?EAdmission::Replaced:EAdmission::Queued;
            }
            if(const auto* BasicDef=SkillRegistry.FindBasicAttack(LoadoutState.Profession))
            {
                const auto Resolved=BasicDef->ResolveForCast(LoadoutState.RuleSet,false);
                if(!AmmoState.CanSpend(Resolved.AmmoCost))return EAdmission::Resource;
                AmmoState.Spend(Resolved.AmmoCost);
                ClearPending();GraceEnd=0;
                StartSkill(Resolved,Now,I.AimYaw,I.AimPitch,0xFF,I.Direction);
                return EAdmission::Accepted;
            }
            AmmoState.Spend(1);
            Start(NextCombo,Now,I.AimYaw);return EAdmission::Accepted;
        }
        if(Action)
        {
            if(Action->IsCustomSkill()||Action->GetDefinition().Id>EAction::Attack3) return EAdmission::Busy;
            const bool Replaced=Pending.IsSet(); Pending=I;
            return Replaced?EAdmission::Replaced:EAdmission::Queued;
        }
        Start(NextCombo,Now,I.AimYaw);return EAdmission::Accepted;
    }
    if(Action&&(Action->IsCustomSkill()||Action->GetDefinition().Id>EAction::Attack3||Now<Action->Start+Action->GetDefinition().ActiveEnd)) return EAdmission::Busy;
    const EAction Id=I.Command==ECommand::Q?EAction::Q:EAction::E;
    const EAdmission Can=Resource.CanSpend(Definition(Id),Now);
    if(Can!=EAdmission::Accepted) return Can;
    Resource.Spend(Definition(Id),Now); ClearPending();GraceEnd=0;
    const uint32 LegacyCode = (Id == EAction::Q) ? 4001u : 4002u;
    const int32 LegacyRank = GetEffectiveSkillRank(LegacyCode);
    if (LegacyRank > 1 && LoadoutState.RuleSet == U06::ERuleSet::PvE)
    {
        if (const auto* RawDef = SkillRegistry.FindByCode(LegacyCode))
        {
            const auto Resolved = RawDef->ResolveForCast(LoadoutState.RuleSet, false, LegacyRank);
            StartSkill(Resolved, Now, I.AimYaw, I.AimPitch, Id == EAction::Q ? 0 : 1, I.Direction);
            return EAdmission::Accepted;
        }
    }
    Start(Id,Now,I.AimYaw); return EAdmission::Accepted;
}
TArray<FAdmissionResult> FTimelineModel::SubmitBatch(TArray<FCombatIntent> Batch,const FAdmissionContext& C,ITimelineResolver& Resolver)
{
    TArray<FAdmissionResult> Results;
    // Remove non-finite keys before sorting: NaN is not a strict weak ordering.
    Batch.RemoveAll([&](const FCombatIntent& I){
        if(FMath::IsFinite(I.Receive)) return false;
        Results.Add({I.Sequence,EAdmission::Invalid,0});return true;
    });
    // A replay sequence with conflicting payload at the same receive timestamp is malformed.
    // Reject every conflicting copy instead of letting collection order choose gameplay.
    TArray<uint64> Conflicts;
    for(int32 A=0;A<Batch.Num();++A) for(int32 B=A+1;B<Batch.Num();++B)
        if(Batch[A].Sequence==Batch[B].Sequence && Batch[A].Receive==Batch[B].Receive
            && (Batch[A].Command!=Batch[B].Command || Batch[A].AimYaw!=Batch[B].AimYaw
                || !(Batch[A].Life==Batch[B].Life) || Batch[A].Direction!=Batch[B].Direction))
            Conflicts.AddUnique(Batch[A].Sequence);
    Batch.RemoveAll([&](const FCombatIntent& I){
        if(!Conflicts.Contains(I.Sequence)) return false;
        Results.Add({I.Sequence,EAdmission::Invalid,0});return true;
    });
    Batch.Sort([](const auto& A,const auto& B){if(A.Receive!=B.Receive)return A.Receive<B.Receive;return A.Sequence<B.Sequence;});
    int32 Index=0;
    while(Index<Batch.Num())
    {
        const double T=Batch[Index].Receive; TArray<FCombatIntent> Group;
        int32 End=Index+1;while(End<Batch.Num()&&Batch[End].Receive==T)++End;
        const bool ValidTime=FMath::IsFinite(T)&&T>=Now;
        if(ValidTime && !Advance(T,Resolver)) return Results;
        // Sequence validation precedes priority sorting so a higher-priority later sequence cannot erase an earlier command.
        for(;Index<End;++Index)
        {
            const auto& I=Batch[Index];
            if(!ValidTime||!FMath::IsFinite(I.AimYaw)||!FMath::IsFinite(I.Direction.X)||!FMath::IsFinite(I.Direction.Y)||!(I.Life==Life)||I.Sequence==0||I.Sequence<=Watermark)
                Results.Add({I.Sequence,ValidTime&&I.Life==Life&&I.Sequence<=Watermark?EAdmission::Stale:EAdmission::Invalid,0});
            else {Watermark=I.Sequence;Group.Add(I);}
        }
        Group.Sort([this](const auto& A,const auto& B){
            const auto Priority=[this](const FCombatIntent& X)->int32{
                if(X.Command==ECommand::GuardRelease||X.Command==ECommand::AimRelease)return -1;
                if(IsFeintRequest(X.Command,X.SkillSlot))return 3;
                switch(X.Command){
                case ECommand::Escape:return 0;
                case ECommand::Dodge:return 1;
                case ECommand::Guard:case ECommand::AimPress:return 2;
                case ECommand::Feint:return 3;
                case ECommand::Q:return 4;
                case ECommand::E:return 5;
                case ECommand::SkillSlot:return 6;
                case ECommand::Reload:return 7;
                case ECommand::Attack:return 8;
                case ECommand::Jump:return 9;
                default:return 10;}
            };
            const int32 AP=Priority(A), BP=Priority(B);
            return AP!=BP?AP<BP:A.Sequence<B.Sequence;});
        for(const auto& I:Group) Results.Add({I.Sequence,Admit(I,C),Action?Action->Identity.Sequence:0});
    }
    return Results;
}
EDefense FTimelineModel::DefendAtBarrier(FVector ToSource,FVector Direction,bool Blockable,bool Parryable)
{
    check(bBarrierOpen);
    if(!LoadoutState.Capabilities.bHasGuard)return EDefense::Hit;
    const bool AllowParry=Parryable && LoadoutState.Capabilities.bHasParry;
    const auto R=DefenseState.Defend(Now,ToSource,Direction,Blockable,AllowParry);
    if(R==EDefense::Parry && LoadoutState.Capabilities.bHasParry && LoadoutState.Capabilities.ParryCounterWindowSeconds>0.)
        EffectContainer.GrantTag(U06::ESkillTag::ParryCounterReady,LoadoutState.Capabilities.ParryCounterWindowSeconds,Now);
    if(DefenseState.Locked(Now))CancelAtBarrier(ECutoff::HardCC);
    return R;
}
bool FTimelineModel::HardAtBarrier(EHardCC Kind,double Duration)
{
    if(ImmuneHardCCMask & (1u << uint8(Kind)))return false;
    if(!bBarrierOpen||bDead||!DefenseState.ApplyHard(Kind,Duration,Now))return false;
    CancelAtBarrier(ECutoff::HardCC);return true;
}
bool FTimelineModel::SlowAtBarrier(double Fraction,double Duration)
{
    if(!bBarrierOpen||bDead||!FMath::IsFinite(Fraction)||Fraction<=0||Fraction>1||!FMath::IsFinite(Duration)||Duration<=0)return false;
    DefenseState.Slows.Add({Fraction,Now+Duration});return true;
}
}
