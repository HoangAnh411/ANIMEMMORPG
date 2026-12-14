#include "U08PvEMonster.h"
#include "U08PvEWorldSubsystem.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02Presentation.h"
#include "U03/U03MonsterStateComponent.h"
#include "U03/U03TelegraphComponent.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;

namespace
{
FVector MonsterFeetOf(const AActor* A)
{
    if (!A) return FVector::ZeroVector;
    const auto* C = Cast<AU01Character>(A);
    const double HalfH = (C && C->GetCapsuleComponent()) ? C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.;
    return A->GetActorLocation() - FVector(0., 0., HalfH);
}

void StopMonsterHorizontal(AU01Character* C)
{
    if (!C) return;
    if (auto* AI = Cast<AAIController>(C->GetController()))
    {
        const double Z = C->GetU01Movement()->Velocity.Z;
        AI->StopMovement();
        C->GetU01Movement()->Velocity.Z = Z;
    }
}

FSkillDefinition MakeBaseMonsterSkill(uint32 Code, const TCHAR* Name, double Duration, double Cooldown, bool bInterruptible)
{
    FSkillDefinition S;
    S.Id = { FName(Name), Code };
    S.Version = 1;
    S.DisplayName = Name;
    S.Profession = EProfession::Monster;
    S.Spec = ESpecTag::Base;
    S.bIsNormalAttack = false;
    S.LegacyActionId = static_cast<uint8>(EAction::Monster);
    S.Duration = Duration;
    S.EnergyCost = 0.;
    S.Cooldown = Cooldown;
    S.AmmoCost = 0;
    S.Policy.bCanCancelByDodgeInStartup = false;
    S.Policy.bCanCancelByGuardInStartup = false;
    S.Policy.bCanFeint = false;
    S.Policy.bInterruptibleStartup = bInterruptible;
    S.Policy.bAllowAirborne = false;
    S.Policy.bCountsAsHostile = true;
    return S;
}
} // namespace

namespace AnimeMMORPG::U08
{
TArray<FSkillDefinition> FU08MonsterSkillCatalog::BuildSkillsForArchetype(const FString& ArchetypeId)
{
    TArray<FSkillDefinition> Out;
    if (ArchetypeId == TEXT("U08_MELEE"))
    {
        FSkillDefinition Slash = MakeBaseMonsterSkill(MonsterSkillCode::MeleeSlash, TEXT("MOB_MeleeSlash"), 1.50, 0.0, true);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 0.60;
        W.ActiveEnd = 0.75;
        W.RawDamage = 100;
        W.bBlockable = true;
        W.bParryable = true;
        W.bInterrupt = false;
        W.Delivery.Kind = EDeliveryKind::MeleeBox;
        W.Delivery.CenterFromFeetCm = FVector(100., 0., 90.);
        W.Delivery.HalfExtentsCm = FVector(100., 60., 90.);
        Slash.Windows.Add(W);
        Out.Add(MoveTemp(Slash));
    }
    else if (ArchetypeId == TEXT("U08_RANGED"))
    {
        FSkillDefinition Shot = MakeBaseMonsterSkill(MonsterSkillCode::RangedShot, TEXT("MOB_RangedShot"), 1.80, 0.0, true);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 0.70;
        W.ActiveEnd = 0.80;
        W.RawDamage = 80;
        W.bBlockable = true;
        W.bParryable = false;
        W.bInterrupt = false;
        W.Delivery.Kind = EDeliveryKind::Projectile;
        W.Delivery.SpeedCmPerSec = 2200.;
        W.Delivery.MaxRangeCm = 1600.;
        W.Delivery.ProjectileRadiusCm = 20.;
        W.Delivery.bHorizontalProjectile = true;
        Shot.Windows.Add(W);
        Out.Add(MoveTemp(Shot));
    }
    else if (ArchetypeId == TEXT("U08_MOBILE"))
    {
        // Slot 0: Dash Strike (CD 4.0s, dash 5m in [0.45, 0.70), active [0.55, 0.75))
        FSkillDefinition Dash = MakeBaseMonsterSkill(MonsterSkillCode::MobileDashStrike, TEXT("MOB_MobileDashStrike"), 1.50, 4.0, true);
        Dash.Motion.bEnabled = true;
        Dash.Motion.StartOffsetSeconds = 0.45;
        Dash.Motion.EndOffsetSeconds = 0.70;
        Dash.Motion.DistanceCm = 500.;
        Dash.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        Dash.Motion.bStopOnPawnContact = true;
        FSkillWindow DW;
        DW.HitIndex = 0;
        DW.ActiveStart = 0.55;
        DW.ActiveEnd = 0.75;
        DW.RawDamage = 90;
        DW.bBlockable = true;
        DW.bParryable = true;
        DW.Delivery.Kind = EDeliveryKind::MeleeBox;
        DW.Delivery.CenterFromFeetCm = FVector(100., 0., 90.);
        DW.Delivery.HalfExtentsCm = FVector(100., 65., 90.);
        Dash.Windows.Add(DW);
        Out.Add(MoveTemp(Dash));

        // Slot 1: Quick Slash
        FSkillDefinition Quick = MakeBaseMonsterSkill(MonsterSkillCode::MobileQuickSlash, TEXT("MOB_MobileQuickSlash"), 1.15, 0.0, true);
        FSkillWindow QW;
        QW.HitIndex = 0;
        QW.ActiveStart = 0.40;
        QW.ActiveEnd = 0.52;
        QW.RawDamage = 70;
        QW.bBlockable = true;
        QW.bParryable = true;
        QW.Delivery.Kind = EDeliveryKind::MeleeBox;
        QW.Delivery.CenterFromFeetCm = FVector(95., 0., 90.);
        QW.Delivery.HalfExtentsCm = FVector(95., 60., 90.);
        Quick.Windows.Add(QW);
        Out.Add(MoveTemp(Quick));
    }
    else if (ArchetypeId == TEXT("U08_ELITE"))
    {
        // Slot 0: Cone Cleave (R=280, 120 deg -> HalfAngle 60 deg)
        FSkillDefinition Cone = MakeBaseMonsterSkill(MonsterSkillCode::EliteConeCleave, TEXT("MOB_EliteConeCleave"), 1.65, 0.0, true);
        FSkillWindow CW;
        CW.HitIndex = 0;
        CW.ActiveStart = 0.65;
        CW.ActiveEnd = 0.80;
        CW.RawDamage = 120;
        CW.bBlockable = true;
        CW.bParryable = true;
        CW.Delivery.Kind = EDeliveryKind::MeleeCone;
        CW.Delivery.RadiusCm = 280.;
        CW.Delivery.HalfAngleDeg = 60.;
        CW.Delivery.HeightCm = 180.;
        Cone.Windows.Add(CW);
        Out.Add(MoveTemp(Cone));

        // Slot 1: Unblockable Shockwave (AoE R=350, CD 8.0s, Block=false, Parry=false)
        FSkillDefinition Shock = MakeBaseMonsterSkill(MonsterSkillCode::EliteShockwave, TEXT("MOB_EliteShockwave"), 2.30, 8.0, false);
        FSkillWindow SW;
        SW.HitIndex = 0;
        SW.ActiveStart = 1.10;
        SW.ActiveEnd = 1.30;
        SW.RawDamage = 160;
        SW.bBlockable = false;
        SW.bParryable = false;
        SW.Delivery.Kind = EDeliveryKind::AoESphere;
        SW.Delivery.RadiusCm = 350.;
        SW.Delivery.HeightCm = 200.;
        Shock.Windows.Add(SW);
        Out.Add(MoveTemp(Shock));

        // Slot 2: Interruptible Charge (dash 6m + 130 dmg + Slow 40% / 2.5s, CD 7.0s)
        FSkillDefinition Charge = MakeBaseMonsterSkill(MonsterSkillCode::EliteCharge, TEXT("MOB_EliteCharge"), 1.85, 7.0, true);
        Charge.Motion.bEnabled = true;
        Charge.Motion.StartOffsetSeconds = 0.65;
        Charge.Motion.EndOffsetSeconds = 0.95;
        Charge.Motion.DistanceCm = 600.;
        Charge.Motion.DirectionMode = EMotionDirectionMode::AimForward;
        Charge.Motion.bStopOnPawnContact = true;
        FSkillWindow RW;
        RW.HitIndex = 0;
        RW.ActiveStart = 0.85;
        RW.ActiveEnd = 1.05;
        RW.RawDamage = 130;
        RW.bBlockable = true;
        RW.bParryable = true;
        RW.Delivery.Kind = EDeliveryKind::MeleeBox;
        RW.Delivery.CenterFromFeetCm = FVector(110., 0., 90.);
        RW.Delivery.HalfExtentsCm = FVector(110., 70., 90.);
        FEffectSpec SlowEff;
        SlowEff.Kind = EEffectKind::Slow;
        SlowEff.Magnitude = 0.40;
        SlowEff.DurationSeconds = 2.5;
        RW.OnHitTargetEffects.Add(SlowEff);
        Charge.Windows.Add(RW);
        Out.Add(MoveTemp(Charge));
    }
    return Out;
}

uint8 FU08MonsterSkillCatalog::ImmuneHardCCMaskForArchetype(const FString& ArchetypeId)
{
    if (ArchetypeId == TEXT("U08_ELITE"))
    {
        return static_cast<uint8>((1u << uint8(EHardCC::Grab)) | (1u << uint8(EHardCC::Launch)));
    }
    return 0u;
}

FString FU08MonsterSkillCatalog::TelegraphLabelForSkill(uint32 SkillCode)
{
    switch (SkillCode)
    {
    case MonsterSkillCode::MeleeSlash:       return TEXT("[CHEM]");
    case MonsterSkillCode::RangedShot:       return TEXT("[BAN DAN]");
    case MonsterSkillCode::MobileDashStrike: return TEXT("[LAO TOI]");
    case MonsterSkillCode::MobileQuickSlash: return TEXT("[CHEM NHANH]");
    case MonsterSkillCode::EliteConeCleave:  return TEXT("[QUET QUAT]");
    case MonsterSkillCode::EliteShockwave:   return TEXT("[XUYEN DO - NE!]");
    case MonsterSkillCode::EliteCharge:      return TEXT("[DOT KICH - NGAT]");
    default:                                 return FString();
    }
}
} // namespace AnimeMMORPG::U08

AU08PvEMonster::AU08PvEMonster(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
}

void AU08PvEMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU08PvEMonster, ArchetypeId);
    DOREPLIFETIME(AU08PvEMonster, MobSpawnId);
    DOREPLIFETIME(AU08PvEMonster, PvEAIState);
    DOREPLIFETIME(AU08PvEMonster, DeathGeneration);
}

void AU08PvEMonster::BeginPlay()
{
    Super::BeginPlay();
    HomeLocation = GetActorLocation();
    HomeYaw = GetActorRotation().Yaw;
    if (MobSpawnId.IsEmpty())
        MobSpawnId = GetName();

    if (HasAuthority())
    {
        ApplyArchetypeServerConfig();
        if (!bManagedByU09Dungeon)
        {
            if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
            {
                PvE->RegisterMonster(this);
            }
        }
    }
    UpdateVisualsAndTelegraph();
}

void AU08PvEMonster::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && GetWorld() && !bManagedByU09Dungeon)
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
        {
            PvE->UnregisterMonster(this);
        }
    }
    Super::EndPlay(Reason);
}

void AU08PvEMonster::InitializeArchetypeAuthority(const FString& InArchetypeId, const FString& InMobSpawnId)
{
    if (!HasAuthority()) return;
    ArchetypeId = InArchetypeId;
    if (!InMobSpawnId.IsEmpty()) MobSpawnId = InMobSpawnId;
    HomeLocation = GetActorLocation();
    HomeYaw = GetActorRotation().Yaw;
    bArchetypeConfigured = false;
    ApplyArchetypeServerConfig();
    if (!bManagedByU09Dungeon)
    {
        if (auto* PvE = GetWorld()->GetSubsystem<UU08PvEWorldSubsystem>())
        {
            PvE->RegisterMonster(this);
        }
    }
    ForceNetUpdate();
}

const FU08MonsterArchetypeDef* AU08PvEMonster::GetArchetypeDef() const
{
    return FU08PvECatalog::Get().FindMonster(ArchetypeId);
}

void AU08PvEMonster::ApplyArchetypeServerConfig()
{
    if (!HasAuthority() || bArchetypeConfigured) return;
    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
    if (!Def) Def = FU08PvECatalog::Get().FindMonster(TEXT("U08_MELEE"));
    if (!Def) return;

    if (Vital)
    {
        const int32 ScaledHP = FMath::Max(1, FMath::RoundToInt(double(Def->MaxHP) * FMath::Max(0.05, DungeonHpScale)));
        Vital->ConfigureAuthorityStats(ScaledHP, FMath::Max(0.05, DungeonDamageScale), 0.0, 0.05, false);
    }
    if (auto* Move = GetU01Movement())
    {
        Move->SetMonsterBaseSpeedAuthority(Def->MoveSpeedCmPerSec);
    }
    if (Combat)
    {
        const auto Skills = FU08MonsterSkillCatalog::BuildSkillsForArchetype(Def->ArchetypeId);
        const uint8 ImmuneMask = FU08MonsterSkillCatalog::ImmuneHardCCMaskForArchetype(Def->ArchetypeId);
        Combat->ConfigureMonsterSkillsAuthority(Skills, ImmuneMask);
    }
    if (State)
    {
        State->SetServerState(EMonsterState::Idle);
    }
    PvEAIState = uint8(EMonsterState::Idle);
    bArchetypeConfigured = true;
}

void AU08PvEMonster::RecordDamageContributor(AActor* SourceActor, int32 Damage, double Now)
{
    if (!HasAuthority() || !SourceActor || Damage <= 0) return;
    if (IsReturning() || IsDefeatedState()) return;
    if (auto* Player = Cast<AU01Character>(SourceActor))
    {
        if (Player->IsA<AU03Monster>()) return;
        int32& Total = DamageContributors.FindOrAdd(Player);
        Total += Damage;
        if (!CurrentTarget.IsValid() && IsValidHostileTarget(Player))
        {
            CurrentTarget = Player;
            LostLosSince = -1.;
            PvEAIState = uint8(EMonsterState::Chase);
            if (State) State->SetServerState(EMonsterState::Chase);
            ForceNetUpdate();
        }
    }
}

void AU08PvEMonster::EnterReturnState(double Now)
{
    if (!HasAuthority() || IsReturning() || IsDefeatedState()) return;
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->ApplyLifecycle(Combat, Now, ECutoff::Return, false);
    }
    CurrentTarget.Reset();
    ClearDamageContributors();
    LostLosSince = -1.;
    ReturnStartedAt = Now;
    PvEAIState = uint8(EMonsterState::Return);
    if (State) State->SetServerState(EMonsterState::Return);
    ForceNetUpdate();
}

void AU08PvEMonster::ResetCleanAtHome(double Now)
{
    if (!HasAuthority()) return;
    StopMonsterHorizontal(this);
    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
    const int32 BaseHP = Def ? Def->MaxHP : 600;
    const int32 FullHP = FMath::Max(1, FMath::RoundToInt(double(BaseHP) * FMath::Max(0.05, DungeonHpScale)));

    if (Combat)
    {
        Combat->ResetEncounterCombat(Now);
        if (Def)
        {
            const auto Skills = FU08MonsterSkillCatalog::BuildSkillsForArchetype(Def->ArchetypeId);
            const uint8 ImmuneMask = FU08MonsterSkillCatalog::ImmuneHardCCMaskForArchetype(Def->ArchetypeId);
            Combat->ConfigureMonsterSkillsAuthority(Skills, ImmuneMask);
        }
    }
    if (Vital)
    {
        Vital->ConfigureAuthorityStats(FullHP, FMath::Max(0.05, DungeonDamageScale), 0.0, 0.05, false);
    }
    GetU01Movement()->ResetEncounterMotor();
    SetActorLocationAndRotation(HomeLocation, FRotator(0., HomeYaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->RebaseResetSubject(this);
    }
    CurrentTarget.Reset();
    ClearDamageContributors();
    LostLosSince = -1.;
    ReturnStartedAt = -1.;
    RespawnAtSeconds = -1.;
    bResetOnBarrier = false;
    PvEAIState = uint8(EMonsterState::Idle);
    if (State) State->SetServerState(EMonsterState::Idle);
    ForceNetUpdate();
}

void AU08PvEMonster::HandleDefeatedAt(double Now)
{
    if (!HasAuthority() || IsDefeatedState()) return;
    StopMonsterHorizontal(this);
    CurrentTarget.Reset();
    LostLosSince = -1.;
    ReturnStartedAt = -1.;
    ++DeathGeneration;
    PvEAIState = uint8(EMonsterState::Defeated);
    if (State) State->SetServerState(EMonsterState::Defeated);
    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
    RespawnAtSeconds = bManagedByU09Dungeon ? -1. : (Now + (Def ? Def->RespawnSeconds : 20.));
    ForceNetUpdate();
}

void AU08PvEMonster::ForceRespawnNow(double Now)
{
    if (!HasAuthority()) return;
    ResetCleanAtHome(Now);
}

bool AU08PvEMonster::IsValidHostileTarget(const AU01Character* Candidate) const
{
    if (!Candidate || Candidate->IsActorBeingDestroyed() || Candidate->IsA<AU03Monster>()) return false;
    if (!Candidate->Vital || Candidate->Vital->GetSnapshot().bDead) return false;
    if (Candidate->Combat && Candidate->Combat->GetU06Loadout().bInSafeZone) return false;
    return true;
}

AU01Character* AU08PvEMonster::FindBestAggroTarget(double At, const TFunction<FVector(AActor*, double)>& Feet) const
{
    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
    const double AggroCm = Def ? Def->AggroRadiusCm : 1000.;
    const FVector MF = Feet(const_cast<AU08PvEMonster*>(this), At);
    const auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();

    AU01Character* Best = nullptr;
    double BestDist = AggroCm + 1.;
    for (TActorIterator<AU01Character> It(GetWorld()); It; ++It)
    {
        AU01Character* P = *It;
        if (!IsValidHostileTarget(P)) continue;
        const FVector PF = Feet(P, At);
        const double Dist = FVector::Dist2D(MF, PF);
        if (Dist > AggroCm || Dist >= BestDist) continue;
        if (W && !W->EnvironmentLineClear(MF + FVector(0., 0., 90.), PF + FVector(0., 0., 90.))) continue;
        Best = P;
        BestDist = Dist;
    }
    return Best;
}

int32 AU08PvEMonster::ChooseReadySkillSlot(double DistCm, double Now) const
{
    if (!Combat) return INDEX_NONE;
    if (ArchetypeId == TEXT("U08_MELEE"))
    {
        if (DistCm <= 220. && Combat->IsMonsterSkillReady(0, Now)) return 0;
        return INDEX_NONE;
    }
    if (ArchetypeId == TEXT("U08_RANGED"))
    {
        if (DistCm <= 1450. && Combat->IsMonsterSkillReady(0, Now)) return 0;
        return INDEX_NONE;
    }
    if (ArchetypeId == TEXT("U08_MOBILE"))
    {
        if (DistCm >= 300. && DistCm <= 700. && Combat->IsMonsterSkillReady(0, Now)) return 0; // DashStrike
        if (DistCm <= 220. && Combat->IsMonsterSkillReady(1, Now)) return 1; // QuickSlash
        return INDEX_NONE;
    }
    if (ArchetypeId == TEXT("U08_ELITE"))
    {
        if (DistCm <= 340. && Combat->IsMonsterSkillReady(1, Now)) return 1; // Unblockable Shockwave
        if (DistCm >= 320. && DistCm <= 680. && Combat->IsMonsterSkillReady(2, Now)) return 2; // Charge
        if (DistCm <= 270. && Combat->IsMonsterSkillReady(0, Now)) return 0; // Cone Cleave
        return INDEX_NONE;
    }
    return INDEX_NONE;
}

void AU08PvEMonster::StepBeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet)
{
    if (!HasAuthority() || !Vital || !Combat || !Combat->Model) return;

    if (Vital->GetSnapshot().bDead)
    {
        if (!IsDefeatedState()) HandleDefeatedAt(At);
        return;
    }

    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
    const double LeashCm = Def ? Def->LeashRadiusCm : 1500.;
    const FVector MF = Feet(this, At);
    const double HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.;
    const FVector HomeFeet = HomeLocation - FVector(0., 0., HalfH);
    const double SpawnDist = FVector::Dist2D(MF, HomeFeet);

    const auto CurState = GetPvEState();
    if (CurState == EMonsterState::Return)
    {
        if (SpawnDist <= 50. || (ReturnStartedAt >= 0. && At - ReturnStartedAt >= 10.0))
        {
            bResetOnBarrier = true;
        }
        return;
    }

    if (CurState == EMonsterState::Idle)
    {
        if (AU01Character* Found = FindBestAggroTarget(At, Feet))
        {
            CurrentTarget = Found;
            LostLosSince = -1.;
            PvEAIState = uint8(EMonsterState::Chase);
            if (State) State->SetServerState(EMonsterState::Chase);
            ForceNetUpdate();
        }
        return;
    }

    // Chase or Action
    AU01Character* Target = Cast<AU01Character>(CurrentTarget.Get());
    if (!IsValidHostileTarget(Target) || (!bDisableLeashInDungeon && SpawnDist > LeashCm))
    {
        EnterReturnState(At);
        return;
    }

    const FVector PF = Feet(Target, At);
    const auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    const bool bHasLOS = !W || W->EnvironmentLineClear(MF + FVector(0., 0., 90.), PF + FVector(0., 0., 90.));
    if (!bHasLOS)
    {
        if (LostLosSince < 0.) LostLosSince = At;
        if (!bDisableLeashInDungeon && At - LostLosSince > 3.0)
        {
            EnterReturnState(At);
            return;
        }
    }
    else
    {
        LostLosSince = -1.;
    }

    const bool bInAction = Combat->Model->Current() && At < Combat->Model->Current()->End() && At < Combat->Model->Current()->Cutoff;
    if (bInAction)
    {
        PvEAIState = uint8(EMonsterState::Action);
        if (State) State->SetServerState(EMonsterState::Action);
        const double Yaw = (PF - MF).Rotation().Yaw;
        if (Combat->Model->TrackMonsterAtBarrier(Yaw))
        {
            const auto* A = Combat->Model->Current();
            if (At == A->Start + A->GetDefinition().ActiveStart)
                Combat->StartupTurn.Begin(GetActorRotation().Yaw, Yaw, At, At);
            else
                Combat->StartupTurn.Retarget(At, Yaw);
            Combat->Publish(At, true);
        }
    }
    else
    {
        const double Dist = FVector::Dist2D(MF, PF);
        const bool bCanStrike = bHasLOS && ChooseReadySkillSlot(Dist, At) != INDEX_NONE;
        const EMonsterState Next = bCanStrike ? EMonsterState::Action : EMonsterState::Chase;
        if (Next != CurState)
        {
            PvEAIState = uint8(Next);
            if (State) State->SetServerState(Next);
            ForceNetUpdate();
        }
    }
}

void AU08PvEMonster::StepAfterBarrier(double At)
{
    if (!HasAuthority() || !Vital || !Combat || !Combat->Model) return;

    if (IsDefeatedState())
    {
        if (RespawnAtSeconds > 0. && At >= RespawnAtSeconds)
        {
            ResetCleanAtHome(At);
        }
        return;
    }

    if (bResetOnBarrier)
    {
        ResetCleanAtHome(At);
        return;
    }

    auto* AI = Cast<AAIController>(GetController());
    const auto CurState = GetPvEState();

    if (CurState == EMonsterState::Return)
    {
        if (AI)
        {
            if (AI->MoveToLocation(HomeLocation, 10.f, false, true, false, false, nullptr, false) == EPathFollowingRequestResult::Failed)
            {
                AI->MoveToLocation(HomeLocation, 10.f, false, false, false, false, nullptr, false);
            }
        }
        return;
    }

    if (CurState == EMonsterState::Idle)
    {
        StopMonsterHorizontal(this);
        return;
    }

    AU01Character* Target = Cast<AU01Character>(CurrentTarget.Get());
    if (!IsValidHostileTarget(Target))
    {
        EnterReturnState(At);
        return;
    }

    const FVector MyLoc = GetActorLocation();
    const FVector TgtLoc = Target->GetActorLocation();
    const double Dist = FVector::Dist2D(MyLoc, TgtLoc);

    if (CurState == EMonsterState::Chase)
    {
        if (AI)
        {
            if (ArchetypeId == TEXT("U08_RANGED") && Dist < 650.)
            {
                const FVector Away = (MyLoc - TgtLoc).GetSafeNormal2D();
                const FVector BackGoal = MyLoc + Away * 300.;
                const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
                const double LeashCm = Def ? Def->LeashRadiusCm : 1800.;
                if (FVector::Dist2D(BackGoal, HomeLocation) < LeashCm - 150.)
                {
                    if (AI->MoveToLocation(BackGoal, 20.f, false, true, false, false, nullptr, false) == EPathFollowingRequestResult::Failed)
                        AI->MoveToLocation(BackGoal, 20.f, false, false, false, false, nullptr, false);
                    return;
                }
            }
            if (ArchetypeId == TEXT("U08_RANGED") && Dist >= 650. && Dist <= 1200.)
            {
                StopMonsterHorizontal(this);
                return;
            }
            if (AI->MoveToLocation(TgtLoc, 100.f, false, true, false, false, nullptr, false) == EPathFollowingRequestResult::Failed)
                AI->MoveToLocation(TgtLoc, 100.f, false, false, false, false, nullptr, false);
        }
        return;
    }

    // EMonsterState::Action
    StopMonsterHorizontal(this);
    if (!Combat->Model->Current())
    {
        const int32 Slot = ChooseReadySkillSlot(Dist, At);
        if (Slot != INDEX_NONE)
        {
            const double Yaw = (TgtLoc - MyLoc).Rotation().Yaw;
            Combat->SubmitMonsterSkillIntent(static_cast<uint8>(Slot), ++MonsterCommandSeq, At, Yaw, 0.);
        }
    }
}

void AU08PvEMonster::Tick(float Dt)
{
    // Call AU01Character::Tick directly so AU03Monster's legacy sword-only telegraph does not overwrite U08 telegraphs.
    AU01Character::Tick(Dt);
    if (GetNetMode() != NM_DedicatedServer)
    {
        UpdateVisualsAndTelegraph();
    }
}

void AU08PvEMonster::UpdateVisualsAndTelegraph()
{
    if (!GetWorld() || !Combat || !Vital) return;

    // Distinct silhouette scale per archetype (non-color-only differentiation).
    if (auto* Body = Cast<UStaticMeshComponent>(GetDefaultSubobjectByName(TEXT("MonsterBlockout"))))
    {
        FVector Scale(0.85, 0.85, 1.75);
        if (ArchetypeId == TEXT("U08_RANGED"))      Scale = FVector(0.65, 0.65, 1.95);
        else if (ArchetypeId == TEXT("U08_MOBILE")) Scale = FVector(0.70, 0.70, 1.45);
        else if (ArchetypeId == TEXT("U08_ELITE"))  Scale = FVector(1.35, 1.35, 2.50);
        Body->SetRelativeScale3D(Scale);
        Body->SetVisibility(!Vital->GetSnapshot().bDead);
    }

    const auto S = Combat->GetCombatSnapshot();
    const auto& Res = Combat->GetU06ResourceState();
    const auto V = Vital->GetSnapshot();
    const auto* Clock = GetWorld()->GetGameState();
    const double Now = Clock ? Clock->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const bool bPresent = !V.bDead && V.Generation == S.LifeGeneration && AnimeMMORPG::U02::SamplePresentation(S, Now).bPlay;
    const bool bStartup = bPresent && Now < S.StartSeconds + S.ActiveStart;
    const bool bActive = bPresent && !bStartup && Now < S.StartSeconds + S.ActiveEnd;

    if (auto* Body = Cast<UStaticMeshComponent>(GetDefaultSubobjectByName(TEXT("MonsterBlockout"))))
    {
        Body->SetRelativeRotation(FRotator(bStartup ? -28.f : bActive ? 50.f : bPresent ? 12.f : 0.f, 0.f, 0.f));
    }

    if (bPresent && !Telegraph)
    {
        Telegraph = NewObject<UU03TelegraphComponent>(this);
        Telegraph->RegisterComponentWithWorld(GetWorld());
    }
    if (Telegraph)
    {
        TArray<FU03TelegraphSegment> Segs;
        if (bPresent)
        {
            const FVector Feet = MonsterFeetOf(this);
            const float Width = bActive ? 3.5f : 1.5f;
            const uint32 Code = Res.ActiveSkillCode;
            const FVector Dir = FRotator(0., S.AimYawDegrees, 0.).Vector();
            if (Code == MonsterSkillCode::RangedShot)
            {
                Segs = UU03TelegraphComponent::LineWarningSegments(Feet + FVector(0., 0., 90.), Dir, 1600., Width);
            }
            else if (Code == MonsterSkillCode::EliteConeCleave)
            {
                Segs = UU03TelegraphComponent::ConeSegments(Feet, S.AimYawDegrees, 280., 60., 180., Width, bActive);
            }
            else if (Code == MonsterSkillCode::EliteShockwave)
            {
                Segs = UU03TelegraphComponent::CircleSegments(Feet + FVector(0., 0., 16.), 350., 24., Width * 1.2f, false, true);
            }
            else if (Code == MonsterSkillCode::MobileDashStrike || Code == MonsterSkillCode::EliteCharge)
            {
                const double DashLen = (Code == MonsterSkillCode::EliteCharge) ? 600. : 500.;
                Segs = UU03TelegraphComponent::LineWarningSegments(Feet + FVector(0., 0., 40.), Dir, DashLen, Width);
                Segs.Append(UU03TelegraphComponent::BoxSegments(Feet, S.AimYawDegrees, FVector(105., 0., 90.), FVector(105., 65., 90.), Width, bActive));
            }
            else
            {
                Segs = UU03TelegraphComponent::BoxSegments(Feet, S.AimYawDegrees, FVector(100., 0., 90.), FVector(100., 60., 90.), Width, bActive);
            }
        }
        Telegraph->SetSegments(MoveTemp(Segs));
    }

    // Floating non-color-only nameplate + telegraph cue.
    if (!NameplateComponent)
    {
        NameplateComponent = NewObject<UTextRenderComponent>(this);
        NameplateComponent->SetupAttachment(RootComponent);
        NameplateComponent->SetRelativeLocation(FVector(0., 0., ArchetypeId == TEXT("U08_ELITE") ? 280. : 205.));
        NameplateComponent->SetHorizontalAlignment(EHTA_Center);
        NameplateComponent->SetWorldSize(ArchetypeId == TEXT("U08_ELITE") ? 26.f : 20.f);
        NameplateComponent->RegisterComponent();
    }
    if (NameplateComponent)
    {
        if (V.bDead)
        {
            NameplateComponent->SetVisibility(false);
        }
        else
        {
            NameplateComponent->SetVisibility(true);
            const TCHAR* RoleTag = ArchetypeId == TEXT("U08_RANGED") ? TEXT("[TAM XA]")
                : ArchetypeId == TEXT("U08_MOBILE") ? TEXT("[CO DONG]")
                : ArchetypeId == TEXT("U08_ELITE") ? TEXT("[TINH ANH]")
                : TEXT("[CAN CHIEN]");
            const FString StateTag = IsReturning() ? TEXT(" [RUT VE]")
                : bPresent ? (TEXT(" ") + FU08MonsterSkillCatalog::TelegraphLabelForSkill(Res.ActiveSkillCode))
                : FString();
            NameplateComponent->SetText(FText::FromString(FString::Printf(TEXT("%s %d/%d%s"), RoleTag, V.HP, V.MaxHP, *StateTag)));
            NameplateComponent->SetTextRenderColor(
                Res.bActiveUnblockable && bPresent ? FColor(255, 80, 80)
                : IsReturning() ? FColor(180, 200, 255)
                : ArchetypeId == TEXT("U08_ELITE") ? FColor(255, 200, 90)
                : FColor(245, 245, 245));
        }
    }
}
