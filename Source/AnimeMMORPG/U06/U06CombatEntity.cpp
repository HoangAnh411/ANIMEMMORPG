#include "U06CombatEntity.h"
#include "U06CombatGeometry.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AU06CombatEntityActor::AU06CombatEntityActor()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(30.f);
    Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EntityMarker"));
    SetRootComponent(Marker);
    Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Marker->SetGenerateOverlapEvents(false);
    Marker->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere"));
    if (SphereAsset.Succeeded()) Marker->SetStaticMesh(SphereAsset.Object);
}

void AU06CombatEntityActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU06CombatEntityActor, Visual);
}

void AU06CombatEntityActor::ConfigurePresentation(const FU06EntityVisualState& InState)
{
    Visual = InState;
    ApplyVisualScale();
    ForceNetUpdate();
}

void AU06CombatEntityActor::OnRep_Visual()
{
    ApplyVisualScale();
}

void AU06CombatEntityActor::ApplyVisualScale()
{
    if (!Marker) return;
    const float R = FMath::Max(5.f, float(Visual.RadiusCm));
    const float S = R / 50.f;
    if (Visual.Kind == 0) Marker->SetRelativeScale3D(FVector(S));
    else Marker->SetRelativeScale3D(FVector(S, S, 0.08f));
}

namespace AnimeMMORPG::U06
{
FVector FCombatEntity::PositionAt(double At) const
{
    if (Kind != ECombatEntityKind::Projectile) return Origin;
    const double Dt = FMath::Max(0., At - StartTime);
    FVector P = Origin + Velocity * Dt;
    if (Delivery.GravityCmPerSec2 != 0.) P.Z -= 0.5 * Delivery.GravityCmPerSec2 * Dt * Dt;
    return P;
}

uint32 FCombatEntityWorld::SpawnProjectile(
    UWorld* World, AActor* SourceActor, const U02::FActionId& Action, const FSkillId& SkillId,
    uint32 DefinitionVersion, uint16 HitIndex, int32 RawDamage, bool bBlockable, bool bParryable, bool bInterrupt,
    const FDeliverySpec& Delivery, const TArray<FEffectSpec>& TargetEffects, const TArray<FEffectSpec>& SelfEffects,
    FVector Origin, FVector AimDirection, double StartTime, bool bInAimSteady)
{
    if (!SourceActor || !Action.Source.Pawn.IsValid() || Delivery.SpeedCmPerSec <= 0. || Delivery.MaxRangeCm <= 0.) return 0;
    const FVector Dir = AimDirection.IsNearlyZero() ? FVector::ForwardVector : AimDirection.GetSafeNormal();
    FCombatEntity E;
    E.EntityId = ++NextEntityId;
    E.Kind = ECombatEntityKind::Projectile;
    E.Action = Action;
    E.SkillId = SkillId;
    E.DefinitionVersion = DefinitionVersion;
    E.HitIndex = HitIndex;
    E.RawDamage = RawDamage;
    E.bBlockable = bBlockable;
    E.bParryable = bParryable;
    E.bInterrupt = bInterrupt;
    E.Delivery = Delivery;
    E.bAimSteadyBonus = bInAimSteady && Delivery.bBenefitsFromAimSteady;
    if (E.bAimSteadyBonus && Delivery.AimSteadyMaxRangeCm > Delivery.MaxRangeCm)
        E.Delivery.MaxRangeCm = Delivery.AimSteadyMaxRangeCm;
    E.OnHitTargetEffects = TargetEffects;
    E.OnHitSelfEffects = SelfEffects;
    E.Origin = Origin;
    E.Direction = Dir;
    E.Velocity = Dir * E.Delivery.SpeedCmPerSec;
    E.StartTime = StartTime;
    E.ArmedAt = StartTime;
    const double RangeSpeed = (E.Delivery.GravityCmPerSec2 > 0.) ? FMath::Max(100., E.Velocity.Size2D()) : E.Delivery.SpeedCmPerSec;
    E.ExpireAt = StartTime + (E.Delivery.MaxRangeCm / RangeSpeed);
    E.RemainingPierce = FMath::Max(1, E.Delivery.MaxPierce);
    E.SourceActor = SourceActor;

    if (World && World->GetNetMode() != NM_Client)
    {
        FActorSpawnParameters Params;
        Params.Owner = SourceActor;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (auto* Actor = World->SpawnActor<AU06CombatEntityActor>(Origin, Dir.Rotation(), Params))
        {
            Actor->ConfigurePresentation({E.EntityId, uint8(E.Kind), Action.Source.Pawn, Action.Source.Generation, Delivery.ProjectileRadiusCm, true});
            E.VisualActor = Actor;
        }
    }
    Entities.Add(MoveTemp(E));
    return E.EntityId;
}

void FCombatEntityWorld::EnforceTrapCap(const FGuid& SourcePawn, uint8 TrapGroupId, int32 MaxActive, double At)
{
    if (MaxActive <= 0) return;
    TArray<int32> Matching;
    for (int32 I = 0; I < Entities.Num(); ++I)
    {
        if (Entities[I].Kind == ECombatEntityKind::Trap && Entities[I].Action.Source.Pawn == SourcePawn && Entities[I].Delivery.TrapGroupId == TrapGroupId)
            Matching.Add(I);
    }
    while (Matching.Num() >= MaxActive)
    {
        const int32 OldestIdx = Matching[0];
        DestroyEntityAt(OldestIdx, At);
        Matching.RemoveAt(0);
        for (int32& Idx : Matching) if (Idx > OldestIdx) --Idx;
    }
}

uint32 FCombatEntityWorld::SpawnTrapOrZone(
    UWorld* World, AActor* SourceActor, ECombatEntityKind Kind, const U02::FActionId& Action, const FSkillId& SkillId,
    uint32 DefinitionVersion, uint16 HitIndex, int32 RawDamage, bool bBlockable, bool bParryable, bool bInterrupt,
    const FDeliverySpec& Delivery, const TArray<FEffectSpec>& TargetEffects, const TArray<FEffectSpec>& SelfEffects,
    FVector Location, double StartTime)
{
    if (!SourceActor || !Action.Source.Pawn.IsValid() || Delivery.DurationSeconds <= 0.) return 0;
    if (Kind == ECombatEntityKind::Trap)
        EnforceTrapCap(Action.Source.Pawn, Delivery.TrapGroupId, FMath::Max(1, Delivery.MaxActivePerCaster), StartTime);

    FCombatEntity E;
    E.EntityId = ++NextEntityId;
    E.Kind = Kind;
    E.Action = Action;
    E.SkillId = SkillId;
    E.DefinitionVersion = DefinitionVersion;
    E.HitIndex = HitIndex;
    E.RawDamage = RawDamage;
    E.bBlockable = bBlockable;
    E.bParryable = bParryable;
    E.bInterrupt = bInterrupt;
    E.Delivery = Delivery;
    E.OnHitTargetEffects = TargetEffects;
    E.OnHitSelfEffects = SelfEffects;
    E.Origin = Location;
    E.StartTime = StartTime;
    E.ArmedAt = StartTime + FMath::Max(0., Delivery.ArmDelaySeconds);
    E.ExpireAt = E.ArmedAt + Delivery.DurationSeconds;
    E.NextTickAt = E.ArmedAt;
    E.SourceActor = SourceActor;

    if (World && World->GetNetMode() != NM_Client)
    {
        FActorSpawnParameters Params;
        Params.Owner = SourceActor;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (auto* Actor = World->SpawnActor<AU06CombatEntityActor>(Location, FRotator::ZeroRotator, Params))
        {
            const double VisRadius = Kind == ECombatEntityKind::Trap ? Delivery.EffectRadiusCm : Delivery.RadiusCm;
            Actor->ConfigurePresentation({E.EntityId, uint8(Kind), Action.Source.Pawn, Action.Source.Generation, VisRadius, Delivery.ArmDelaySeconds <= 0.});
            E.VisualActor = Actor;
        }
    }
    Entities.Add(MoveTemp(E));
    return E.EntityId;
}

double FCombatEntityWorld::NextBoundary(
    double SimulationTime, double Through,
    TFunctionRef<TOptional<double>(FVector, FVector)> FirstWallFraction)
{
    double Out = Through;
    for (auto& E : Entities)
    {
        E.WallAt = TNumericLimits<double>::Max();
        if (E.ExpireAt > SimulationTime) Out = FMath::Min(Out, E.ExpireAt);
        if (E.ArmedAt > SimulationTime) Out = FMath::Min(Out, E.ArmedAt);
        if (E.Kind == ECombatEntityKind::Zone && E.NextTickAt > SimulationTime && E.NextTickAt < E.ExpireAt)
            Out = FMath::Min(Out, E.NextTickAt);
        if (E.Kind == ECombatEntityKind::Projectile)
        {
            const double End = FMath::Min(E.ExpireAt, Out);
            if (End <= SimulationTime) continue;
            const FVector A = E.PositionAt(SimulationTime);
            const FVector B = E.PositionAt(End);
            if (const auto Frac = FirstWallFraction(A, B); Frac.IsSet())
            {
                E.WallAt = FMath::Lerp(SimulationTime, End, Frac.GetValue());
                Out = FMath::Min(Out, E.WallAt);
            }
        }
    }
    return Out;
}

void FCombatEntityWorld::CollectContacts(
    double SimulationTime, double Through,
    const TArray<FHurtboxSample>& Hurtboxes,
    TFunctionRef<bool(const AActor*, const AActor*)> CanDamage,
    TFunctionRef<bool(U02::FLifeId)> IsSourceAlive,
    TFunctionRef<bool(FVector, FVector, double)> Unobstructed,
    TArray<U02::FHitCandidate>& OutCandidates) const
{
    for (const auto& E : Entities)
    {
        if (!IsSourceAlive(E.Action.Source)) continue;
        const AActor* SrcActor = E.SourceActor.Get();
        if (!SrcActor) continue;

        if (E.Kind == ECombatEntityKind::Projectile)
        {
            if (E.bTriggered) continue;
            const double End = FMath::Min(Through, FMath::Min(E.ExpireAt, E.WallAt));
            if (End < SimulationTime || E.RemainingPierce <= 0) continue;
            if (E.Delivery.bExplodeOnImpact && E.Delivery.ExplodeRadiusCm > 0.)
            {
                // Parabolic / AoE grenade: detonates on earliest direct hit, wall/floor contact, or max range.
                double DetonateAt = TNumericLimits<double>::Max();
                if (SimulationTime < E.ExpireAt && SimulationTime < E.WallAt)
                {
                    const FVector A = E.PositionAt(SimulationTime);
                    const FVector B = E.PositionAt(End);
                    for (const auto& H : Hurtboxes)
                    {
                        if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || !CanDamage(SrcActor, H.Owner)) continue;
                        const auto Alpha = SweptSphereSphereContact(A, B, E.Delivery.ProjectileRadiusCm, H.Center0, H.Center1, H.Radius);
                        if (!Alpha.IsSet()) continue;
                        const double At = FMath::Lerp(SimulationTime, End, Alpha.GetValue());
                        if (At < E.ExpireAt && At < E.WallAt) DetonateAt = FMath::Min(DetonateAt, At);
                    }
                }
                if (End == E.WallAt || End == E.ExpireAt) DetonateAt = FMath::Min(DetonateAt, End);
                if (DetonateAt == TNumericLimits<double>::Max() || DetonateAt > Through) continue;

                const FVector BlastCenter = E.PositionAt(DetonateAt);
                const double Span = Through - SimulationTime;
                const double AlphaBlast = Span > 0. ? FMath::Clamp((DetonateAt - SimulationTime) / Span, 0., 1.) : 1.;
                TMap<FGuid, U02::FHitCandidate> PerTargetBest;
                for (const auto& H : Hurtboxes)
                {
                    if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || E.HitTargets.Contains(H.Life.Pawn) || !CanDamage(SrcActor, H.Owner)) continue;
                    const FVector HPos = FMath::Lerp(H.Center0, H.Center1, AlphaBlast);
                    if (FVector::Distance(BlastCenter, HPos) > E.Delivery.ExplodeRadiusCm + H.Radius + 1.e-7) continue;
                    if (!Unobstructed(BlastCenter + FVector(0., 0., 15.), HPos, H.Radius)) continue;
                    U02::FHitCandidate C;
                    C.Id = {E.Action, H.Life, E.HitIndex, E.EntityId};
                    C.TimestampSeconds = DetonateAt;
                    C.HurtboxId = H.HurtboxId;
                    C.DefinitionId = 0xFF;
                    C.DefinitionVersion = E.DefinitionVersion;
                    C.RawDamage = E.RawDamage;
                    C.SkillCode = E.SkillId.Code;
                    C.EntityId = E.EntityId;
                    const FVector FromBlast = (HPos - BlastCenter).GetSafeNormal2D();
                    C.AttackDirection = FromBlast.IsNearlyZero() ? E.Direction : FromBlast;
                    C.ToSource = -C.AttackDirection;
                    C.bBlockable = E.bBlockable;
                    C.bParryable = E.bParryable;
                    C.bInterrupt = E.bInterrupt;
                    if (auto* Prev = PerTargetBest.Find(H.Life.Pawn))
                    {
                        if (U02::CandidateLess(C, *Prev)) *Prev = C;
                    }
                    else PerTargetBest.Add(H.Life.Pawn, C);
                }
                for (const auto& Pair : PerTargetBest) OutCandidates.Add(Pair.Value);
                continue;
            }
            if (SimulationTime >= E.ExpireAt || SimulationTime >= E.WallAt) continue;
            const FVector A = E.PositionAt(SimulationTime);
            const FVector B = E.PositionAt(End);
            TMap<FGuid, U02::FHitCandidate> PerTargetBest;
            for (const auto& H : Hurtboxes)
            {
                if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || E.HitTargets.Contains(H.Life.Pawn)) continue;
                if (!CanDamage(SrcActor, H.Owner)) continue;
                const auto Alpha = SweptSphereSphereContact(A, B, E.Delivery.ProjectileRadiusCm, H.Center0, H.Center1, H.Radius);
                if (!Alpha.IsSet()) continue;
                const double At = FMath::Lerp(SimulationTime, End, Alpha.GetValue());
                if (At >= E.ExpireAt || At >= E.WallAt) continue;
                const FVector PosAt = FMath::Lerp(A, B, Alpha.GetValue());
                const FVector TargetAt = FMath::Lerp(H.Center0, H.Center1, Alpha.GetValue());
                if (!Unobstructed(PosAt, TargetAt, H.Radius)) continue;
                U02::FHitCandidate C;
                C.Id = {E.Action, H.Life, E.HitIndex, E.EntityId};
                C.TimestampSeconds = At;
                C.HurtboxId = H.HurtboxId;
                C.DefinitionId = 0xFF;
                C.DefinitionVersion = E.DefinitionVersion;
                C.RawDamage = E.RawDamage;
                C.SkillCode = E.SkillId.Code;
                C.EntityId = E.EntityId;
                C.AttackDirection = E.Direction;
                C.ToSource = -E.Direction;
                C.bBlockable = E.bBlockable;
                C.bParryable = E.bParryable;
                C.bInterrupt = E.bInterrupt;
                if (auto* Prev = PerTargetBest.Find(H.Life.Pawn))
                {
                    if (U02::CandidateLess(C, *Prev)) *Prev = C;
                }
                else PerTargetBest.Add(H.Life.Pawn, C);
            }
            for (const auto& Pair : PerTargetBest) OutCandidates.Add(Pair.Value);
        }
        else if (E.Kind == ECombatEntityKind::Trap)
        {
            if (E.bTriggered || Through < E.ArmedAt || SimulationTime >= E.ExpireAt) continue;
            const double Begin = FMath::Max(SimulationTime, E.ArmedAt);
            const double End = FMath::Min(Through, E.ExpireAt);
            if (Begin > End) continue;
            double EarliestTrigger = TNumericLimits<double>::Max();
            const double Span = Through - SimulationTime;
            for (const auto& H : Hurtboxes)
            {
                if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || !CanDamage(SrcActor, H.Owner)) continue;
                if (E.Delivery.RehitLockSeconds > 0. && IsTrapGroupLocked(E.Action.Source.Pawn, E.Delivery.TrapGroupId, H.Life.Pawn, Begin)) continue;
                const double Lo = Span > 0. ? (Begin - SimulationTime) / Span : 0.;
                const double Hi = Span > 0. ? (End - SimulationTime) / Span : 1.;
                const auto Contact = SphereCylinderContact(E.Origin, E.Origin, E.Delivery.RadiusCm, E.Delivery.HeightCm * 0.5, H.Center0, H.Center1, H.Radius, Lo, Hi);
                if (!Contact.bHit) continue;
                const double At = Span > 0. ? FMath::Lerp(SimulationTime, Through, Contact.Begin) : Begin;
                if (At < E.ExpireAt) EarliestTrigger = FMath::Min(EarliestTrigger, At);
            }
            if (EarliestTrigger == TNumericLimits<double>::Max()) continue;
            // Trap triggers at EarliestTrigger: collect all valid targets within EffectRadiusCm.
            const double AlphaTrig = Span > 0. ? FMath::Clamp((EarliestTrigger - SimulationTime) / Span, 0., 1.) : 1.;
            const double BlastR = FMath::Max(E.Delivery.RadiusCm, E.Delivery.EffectRadiusCm);
            for (const auto& H : Hurtboxes)
            {
                if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || !CanDamage(SrcActor, H.Owner)) continue;
                if (E.Delivery.RehitLockSeconds > 0. && IsTrapGroupLocked(E.Action.Source.Pawn, E.Delivery.TrapGroupId, H.Life.Pawn, EarliestTrigger)) continue;
                const FVector HPos = FMath::Lerp(H.Center0, H.Center1, AlphaTrig);
                const double Dist2D = FVector::Dist2D(E.Origin, HPos);
                const double DZ = FMath::Abs(HPos.Z - E.Origin.Z);
                if (Dist2D > BlastR + H.Radius + 1.e-7 || DZ > E.Delivery.HeightCm * 0.5 + H.Radius + 1.e-7) continue;
                if (!Unobstructed(E.Origin + FVector(0., 0., 25.), HPos, H.Radius)) continue;
                U02::FHitCandidate C;
                C.Id = {E.Action, H.Life, E.HitIndex, E.EntityId};
                C.TimestampSeconds = EarliestTrigger;
                C.HurtboxId = H.HurtboxId;
                C.DefinitionId = 0xFF;
                C.DefinitionVersion = E.DefinitionVersion;
                C.RawDamage = E.RawDamage;
                C.SkillCode = E.SkillId.Code;
                C.EntityId = E.EntityId;
                const FVector FromTrap = (HPos - E.Origin).GetSafeNormal2D();
                C.AttackDirection = FromTrap.IsNearlyZero() ? FVector::ForwardVector : FromTrap;
                C.ToSource = -C.AttackDirection;
                C.bBlockable = E.bBlockable;
                C.bParryable = E.bParryable;
                C.bInterrupt = E.bInterrupt;
                OutCandidates.Add(C);
            }
        }
        else if (E.Kind == ECombatEntityKind::Zone)
        {
            if (Through < E.NextTickAt || E.NextTickAt >= E.ExpireAt) continue;
            const double TickAt = E.NextTickAt;
            if (TickAt < SimulationTime || TickAt > Through) continue;
            const double Span = Through - SimulationTime;
            const double AlphaTick = Span > 0. ? FMath::Clamp((TickAt - SimulationTime) / Span, 0., 1.) : 1.;
            for (const auto& H : Hurtboxes)
            {
                if (!H.Owner || H.Life.Pawn == E.Action.Source.Pawn || !CanDamage(SrcActor, H.Owner)) continue;
                const FVector HPos = FMath::Lerp(H.Center0, H.Center1, AlphaTick);
                const double Dist2D = FVector::Dist2D(E.Origin, HPos);
                const double DZ = FMath::Abs(HPos.Z - E.Origin.Z);
                if (Dist2D > E.Delivery.RadiusCm + H.Radius + 1.e-7 || DZ > E.Delivery.HeightCm * 0.5 + H.Radius + 1.e-7) continue;
                if (!Unobstructed(E.Origin + FVector(0., 0., 25.), HPos, H.Radius)) continue;
                U02::FHitCandidate C;
                C.Id = {E.Action, H.Life, E.TicksEmitted, E.EntityId};
                C.TimestampSeconds = TickAt;
                C.HurtboxId = H.HurtboxId;
                C.DefinitionId = 0xFF;
                C.DefinitionVersion = E.DefinitionVersion;
                C.RawDamage = E.RawDamage;
                C.SkillCode = E.SkillId.Code;
                C.EntityId = E.EntityId;
                const FVector FromZone = (HPos - E.Origin).GetSafeNormal2D();
                C.AttackDirection = FromZone.IsNearlyZero() ? FVector::ForwardVector : FromZone;
                C.ToSource = -C.AttackDirection;
                C.bBlockable = E.bBlockable;
                C.bParryable = E.bParryable;
                C.bInterrupt = E.bInterrupt;
                OutCandidates.Add(C);
            }
        }
    }
}

bool FCombatEntityWorld::IsTrapGroupLocked(const FGuid& SourcePawn, uint8 TrapGroupId, const FGuid& TargetPawn, double At) const
{
    for (const auto& L : TrapRehitLocks)
        if (L.SourcePawn == SourcePawn && L.TrapGroupId == TrapGroupId && L.TargetPawn == TargetPawn && At < L.LockUntil)
            return true;
    return false;
}

void FCombatEntityWorld::RecordTrapGroupLock(const FGuid& SourcePawn, uint8 TrapGroupId, const FGuid& TargetPawn, double LockUntil)
{
    for (auto& L : TrapRehitLocks)
    {
        if (L.SourcePawn == SourcePawn && L.TrapGroupId == TrapGroupId && L.TargetPawn == TargetPawn)
        {
            L.LockUntil = FMath::Max(L.LockUntil, LockUntil);
            return;
        }
    }
    TrapRehitLocks.Add({SourcePawn, TrapGroupId, TargetPawn, LockUntil});
}

bool FCombatEntityWorld::IsTrapHitAllowed(uint32 EntityId, const FGuid& TargetPawn, double At) const
{
    const auto* E = Find(EntityId);
    if (!E || E->Kind != ECombatEntityKind::Trap || E->Delivery.RehitLockSeconds <= 0.) return true;
    return !IsTrapGroupLocked(E->Action.Source.Pawn, E->Delivery.TrapGroupId, TargetPawn, At);
}

void FCombatEntityWorld::OnHitConfirmed(uint32 EntityId, const FGuid& TargetPawn, double At)
{
    const int32 Idx = Entities.IndexOfByPredicate([&](const FCombatEntity& E) { return E.EntityId == EntityId; });
    if (Idx == INDEX_NONE) return;
    auto& E = Entities[Idx];
    if (E.Kind == ECombatEntityKind::Projectile)
    {
        E.HitTargets.AddUnique(TargetPawn);
        if (E.Delivery.bExplodeOnImpact)
        {
            E.bTriggered = true;
            return;
        }
        --E.RemainingPierce;
        if (E.RemainingPierce <= 0) DestroyEntityAt(Idx, At);
    }
    else if (E.Kind == ECombatEntityKind::Trap)
    {
        E.bTriggered = true;
        if (E.Delivery.RehitLockSeconds > 0.)
            RecordTrapGroupLock(E.Action.Source.Pawn, E.Delivery.TrapGroupId, TargetPawn, At + E.Delivery.RehitLockSeconds);
    }
}

void FCombatEntityWorld::Advance(double At, TFunctionRef<bool(U02::FLifeId)> IsSourceAlive)
{
    TrapRehitLocks.RemoveAll([At](const FTrapRehitLock& L) { return At >= L.LockUntil; });
    for (int32 I = Entities.Num() - 1; I >= 0; --I)
    {
        auto& E = Entities[I];
        if (!IsSourceAlive(E.Action.Source) || !E.SourceActor.IsValid())
        {
            DestroyEntityAt(I, At);
            continue;
        }
        if ((E.Kind == ECombatEntityKind::Trap || (E.Kind == ECombatEntityKind::Projectile && E.Delivery.bExplodeOnImpact)) && E.bTriggered)
        {
            DestroyEntityAt(I, At);
            continue;
        }
        if (E.Kind == ECombatEntityKind::Zone && At >= E.NextTickAt && E.NextTickAt < E.ExpireAt)
        {
            ++E.TicksEmitted;
            E.NextTickAt += FMath::Max(0.05, E.Delivery.TickIntervalSeconds);
        }
        if (At >= E.WallAt || At >= E.ExpireAt)
        {
            DestroyEntityAt(I, At);
            continue;
        }
        if (auto* Actor = E.VisualActor.Get())
        {
            if (E.Kind == ECombatEntityKind::Projectile) Actor->SetActorLocation(E.PositionAt(At));
            if (At >= E.ArmedAt && !Actor->Visual.bArmed)
            {
                auto V = Actor->Visual;
                V.bArmed = true;
                Actor->ConfigurePresentation(V);
            }
        }
    }
}

int32 FCombatEntityWorld::RevokeBySourceLife(U02::FLifeId Life, double At)
{
    TrapRehitLocks.RemoveAll([&](const FTrapRehitLock& L) { return L.SourcePawn == Life.Pawn; });
    int32 Removed = 0;
    for (int32 I = Entities.Num() - 1; I >= 0; --I)
    {
        if (Entities[I].Action.Source == Life) { DestroyEntityAt(I, At); ++Removed; }
    }
    return Removed;
}

int32 FCombatEntityWorld::RevokeBySourcePawn(const FGuid& Pawn, double At)
{
    TrapRehitLocks.RemoveAll([&](const FTrapRehitLock& L) { return L.SourcePawn == Pawn; });
    int32 Removed = 0;
    for (int32 I = Entities.Num() - 1; I >= 0; --I)
    {
        if (Entities[I].Action.Source.Pawn == Pawn) { DestroyEntityAt(I, At); ++Removed; }
    }
    return Removed;
}

void FCombatEntityWorld::ClearAll()
{
    TrapRehitLocks.Empty();
    for (int32 I = Entities.Num() - 1; I >= 0; --I) DestroyEntityAt(I, 0.);
}

const FCombatEntity* FCombatEntityWorld::Find(uint32 EntityId) const
{
    return Entities.FindByPredicate([&](const FCombatEntity& E) { return E.EntityId == EntityId; });
}

void FCombatEntityWorld::DestroyEntityAt(int32 Index, double At)
{
    auto E = Entities[Index];
    Entities.RemoveAt(Index);
    if (auto* Actor = E.VisualActor.Get())
    {
        if (E.Kind == ECombatEntityKind::Projectile && At > 0.) Actor->SetActorLocation(E.PositionAt(At));
        Actor->Destroy();
    }
}
}
