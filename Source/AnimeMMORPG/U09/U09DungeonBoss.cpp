#include "U09DungeonBoss.h"
#include "U09DungeonActors.h"
#include "U09DungeonWorldSubsystem.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02Presentation.h"
#include "U03/U03MonsterStateComponent.h"
#include "U03/U03TelegraphComponent.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;
using namespace AnimeMMORPG::U09;

namespace
{
FSkillDefinition MakeBossSkill(uint32 Code, const TCHAR* Name, double Duration, double Cooldown, bool bInterruptible)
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

FVector BossFeetOf(const AActor* A)
{
    if (!A) return FVector::ZeroVector;
    const auto* C = Cast<AU01Character>(A);
    const double HalfH = (C && C->GetCapsuleComponent()) ? C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.;
    return A->GetActorLocation() - FVector(0., 0., HalfH);
}
} // namespace

namespace AnimeMMORPG::U09
{
TArray<FSkillDefinition> FU09BossSkillCatalog::BuildBossSkills()
{
    TArray<FSkillDefinition> Out;

    // Slot 0: 8001 BOSS_HeavyCleave (MeleeCone R=3.2m, 120 deg -> HalfAngle 60 deg, 130 dmg, Block/Parry allowed)
    {
        FSkillDefinition S = MakeBossSkill(BossSkillCode::HeavyCleave, TEXT("BOSS_HeavyCleave"), 1.60, 0.0, true);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 0.65;
        W.ActiveEnd = 0.85;
        W.RawDamage = 130;
        W.bBlockable = true;
        W.bParryable = true;
        W.Delivery.Kind = EDeliveryKind::MeleeCone;
        W.Delivery.RadiusCm = 320.;
        W.Delivery.HalfAngleDeg = 60.;
        W.Delivery.HeightCm = 180.;
        S.Windows.Add(W);
        Out.Add(MoveTemp(S));
    }

    // Slot 1: 8002 BOSS_ArcaneBolt (Projectile 24 m/s, 100 dmg, Blockable, non-parryable)
    {
        FSkillDefinition S = MakeBossSkill(BossSkillCode::ArcaneBolt, TEXT("BOSS_ArcaneBolt"), 1.65, 3.5, true);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 0.65;
        W.ActiveEnd = 0.78;
        W.RawDamage = 100;
        W.bBlockable = true;
        W.bParryable = false;
        W.Delivery.Kind = EDeliveryKind::Projectile;
        W.Delivery.SpeedCmPerSec = 2400.;
        W.Delivery.MaxRangeCm = 3200.;
        W.Delivery.ProjectileRadiusCm = 24.;
        W.Delivery.bHorizontalProjectile = true;
        S.Windows.Add(W);
        Out.Add(MoveTemp(S));
    }

    // Slot 2: 8003 BOSS_DualRingShockwave (2.2s windup -> barrier-resolved ring AoE with [4.5m..8.0m] safe ring)
    {
        FSkillDefinition S = MakeBossSkill(BossSkillCode::DualRingShockwave, TEXT("BOSS_DualRingShockwave"), 2.60, 16.0, false);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 2.20;
        W.ActiveEnd = 2.35;
        W.RawDamage = 240;
        W.bBlockable = false;
        W.bParryable = false;
        W.Delivery.Kind = EDeliveryKind::SelfUtility;
        S.Windows.Add(W);
        Out.Add(MoveTemp(S));
    }

    // Slot 3: 8004 BOSS_CoreOverload (3.5s Stagger window -> interruptible via Stagger=0 -> 5.0s Exposed +25% dmg)
    {
        FSkillDefinition S = MakeBossSkill(BossSkillCode::CoreOverload, TEXT("BOSS_CoreOverload"), 4.20, 24.0, true);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 3.50;
        W.ActiveEnd = 3.65;
        W.RawDamage = 220;
        W.bBlockable = true;
        W.bParryable = false;
        W.Delivery.Kind = EDeliveryKind::SelfUtility;
        S.Windows.Add(W);
        Out.Add(MoveTemp(S));
    }

    // Slot 4: 8005 BOSS_TargetLockBurst (0.8s cast -> locks 1 alive player + spawns Resonance Cores, 10s timer)
    {
        FSkillDefinition S = MakeBossSkill(BossSkillCode::TargetLockBurst, TEXT("BOSS_TargetLockBurst"), 1.60, 28.0, false);
        FSkillWindow W;
        W.HitIndex = 0;
        W.ActiveStart = 0.80;
        W.ActiveEnd = 1.00;
        W.RawDamage = 180;
        W.bBlockable = true;
        W.bParryable = false;
        W.Delivery.Kind = EDeliveryKind::SelfUtility;
        S.Windows.Add(W);
        Out.Add(MoveTemp(S));
    }

    return Out;
}

uint8 FU09BossSkillCatalog::ImmuneHardCCMask()
{
    return static_cast<uint8>(
        (1u << uint8(EHardCC::Grab))
        | (1u << uint8(EHardCC::Launch))
        | (1u << uint8(EHardCC::Stun))
        | (1u << uint8(EHardCC::Knockdown)));
}

FString FU09BossSkillCatalog::TelegraphLabelForSkill(uint32 SkillCode)
{
    switch (SkillCode)
    {
    case BossSkillCode::HeavyCleave:       return TEXT("[QUAT CAN CHIEN]");
    case BossSkillCode::ArcaneBolt:        return TEXT("[BAN NANG LUONG]");
    case BossSkillCode::DualRingShockwave: return TEXT("[XUYEN DO - VAO VONG AN TOAN]");
    case BossSkillCode::CoreOverload:      return TEXT("[PHA THE / NGAT CHIEU!]");
    case BossSkillCode::TargetLockBurst:   return TEXT("[BI KHOA MUC TIEU - PHA LOI!]");
    default:                               return FString();
    }
}
} // namespace AnimeMMORPG::U09

AU09DungeonBoss::AU09DungeonBoss(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    ArchetypeId = TEXT("U09_BOSS_CORE_WARDEN");
    MobSpawnId = TEXT("U09_BOSS_CORE_WARDEN");
    bManagedByU09Dungeon = true;
    bDisableLeashInDungeon = true;
}

void AU09DungeonBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AU09DungeonBoss, StaggerCurrent);
    DOREPLIFETIME(AU09DungeonBoss, StaggerMax);
    DOREPLIFETIME(AU09DungeonBoss, bStaggerWindowActive);
    DOREPLIFETIME(AU09DungeonBoss, bExposedActive);
    DOREPLIFETIME(AU09DungeonBoss, ActiveMechanicCue);
    DOREPLIFETIME(AU09DungeonBoss, LockedTargetName);
    DOREPLIFETIME(AU09DungeonBoss, ActiveCoreCount);
}

void AU09DungeonBoss::BeginPlay()
{
    bManagedByU09Dungeon = true;
    bDisableLeashInDungeon = true;
    Super::BeginPlay();
    if (HasAuthority() && GetWorld())
    {
        if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
        {
            Dungeon->RegisterBoss(this);
        }
    }
}

void AU09DungeonBoss::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority())
    {
        DespawnActiveCoresAuthority();
        if (GetWorld())
        {
            if (auto* Dungeon = GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>())
            {
                Dungeon->UnregisterBoss(this);
            }
        }
    }
    Super::EndPlay(Reason);
}

const FU08MonsterArchetypeDef* AU09DungeonBoss::GetArchetypeDef() const
{
    if (const auto* Def = FU09Catalog::Get().FindMonster(ArchetypeId))
        return Def;
    return Super::GetArchetypeDef();
}

void AU09DungeonBoss::ConfigureForDungeonModeAuthority(EU09DungeonMode Mode, double SpeedScale)
{
    if (!HasAuthority()) return;
    DungeonMode = Mode;
    const FU09DungeonModeProfile Profile = FU09Catalog::GetDungeonModeProfile(Mode);
    DungeonHpScale = Profile.HpScale;
    DungeonDamageScale = Profile.DamageScale;
    StaggerScale = Profile.StaggerScale;
    ResonanceCoreCount = Profile.ResonanceCoreCount;
    ResonanceCoreMaxHP = Profile.ResonanceCoreMaxHP;

    StaggerMax = FMath::Max(1, FMath::RoundToInt(1000.0 * StaggerScale));
    StaggerCurrent = 0;

    bArchetypeConfigured = false;
    ApplyArchetypeServerConfig();
    if (auto* Move = GetU01Movement())
    {
        const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
        const double BaseSpd = Def ? Def->MoveSpeedCmPerSec : 360.0;
        Move->SetMonsterBaseSpeedAuthority(BaseSpd / FMath::Clamp(SpeedScale, 0.25, 1.0));
    }
    ForceNetUpdate();
}

void AU09DungeonBoss::ApplyArchetypeServerConfig()
{
    if (!HasAuthority() || bArchetypeConfigured) return;
    const FU08MonsterArchetypeDef* Def = GetArchetypeDef();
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
        Combat->ConfigureMonsterSkillsAuthority(
            FU09BossSkillCatalog::BuildBossSkills(),
            FU09BossSkillCatalog::ImmuneHardCCMask());
    }
    if (State)
    {
        State->SetServerState(EMonsterState::Idle);
    }
    PvEAIState = uint8(EMonsterState::Idle);
    StaggerMax = FMath::Max(1, FMath::RoundToInt(1000.0 * StaggerScale));
    StaggerCurrent = 0;
    bStaggerWindowActive = false;
    bExposedActive = false;
    bArchetypeConfigured = true;
}

void AU09DungeonBoss::DespawnActiveCoresAuthority()
{
    for (const auto& WeakCore : ActiveCores)
    {
        if (AU09DungeonCoreActor* Core = WeakCore.Get())
        {
            Core->Destroy();
        }
    }
    ActiveCores.Empty();
    ActiveCoreCount = 0;
    CoreDeadlineSeconds = -1.0;
    LockedTarget.Reset();
    LockedTargetName.Empty();
}

void AU09DungeonBoss::ResetCleanAtHome(double Now)
{
    if (!HasAuthority()) return;
    DespawnActiveCoresAuthority();
    bTriggeredOverload75 = false;
    bTriggeredOverload40 = false;
    bTriggeredCores55 = false;
    EncounterStartedAt = -1.0;
    ExposedUntilSeconds = -1.0;
    ScriptedStunUntilSeconds = -1.0;
    LastResolvedMechanicActionSeq = 0;
    ActiveStaggerActionSeq = 0;
    bPendingDualRingTestResolution = false;
    bStaggerWindowActive = false;
    bExposedActive = false;
    StaggerMax = FMath::Max(1, FMath::RoundToInt(1000.0 * StaggerScale));
    StaggerCurrent = 0;
    ActiveMechanicCue.Empty();
    LockedTargetName.Empty();

    bArchetypeConfigured = false;
    Super::ResetCleanAtHome(Now);
    ApplyArchetypeServerConfig();
    ForceNetUpdate();
}

void AU09DungeonBoss::HandleDefeatedAt(double Now)
{
    DespawnActiveCoresAuthority();
    bStaggerWindowActive = false;
    bExposedActive = false;
    ActiveMechanicCue.Empty();
    Super::HandleDefeatedAt(Now);
    ForceNetUpdate();
}

bool AU09DungeonBoss::IsValidHostileTarget(const AU01Character* Candidate) const
{
    if (!Super::IsValidHostileTarget(Candidate)) return false;
    // Keep Boss locked to players inside or near the Boss arena (X >= 2050 cm) or active boss fight.
    return Candidate->GetActorLocation().X >= 2050.0 || DamageContributors.Contains(Candidate);
}

AU01Character* AU09DungeonBoss::FindBestAggroTarget(double At, const TFunction<FVector(AActor*, double)>& Feet) const
{
    if (const auto* Dungeon = GetWorld() ? GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>() : nullptr)
    {
        if (Dungeon->IsDungeonActive() && !Dungeon->IsBossEncounterActive())
            return nullptr; // Do not aggro through the Boss gate before room 3 starts.
    }
    return Super::FindBestAggroTarget(At, Feet);
}

int32 AU09DungeonBoss::ChooseReadySkillSlot(double DistCm, double Now) const
{
    if (bSuppressAISkillsInBarrier || !Combat || !Vital || IsScriptedStunnedAt(Now)) return INDEX_NONE;
    const auto V = Vital->GetSnapshot();
    const double HpPct = V.MaxHP > 0 ? double(V.HP) / double(V.MaxHP) : 1.0;

    // Prioritize Overload when HP crosses 75%/40% or on 24s periodic cooldown.
    if (Combat->IsMonsterSkillReady(3, Now))
    {
        if ((HpPct <= 0.75 && !bTriggeredOverload75)
            || (HpPct <= 0.40 && !bTriggeredOverload40)
            || (EncounterStartedAt >= 0.0 && (Now - EncounterStartedAt) >= 20.0))
        {
            return 3; // 8004 CoreOverload
        }
    }

    // Resonance Cores mechanic when HP <= 55% or on 28s cooldown (and no active cores already up).
    if (Combat->IsMonsterSkillReady(4, Now) && ActiveCores.IsEmpty())
    {
        if ((HpPct <= 0.55 && !bTriggeredCores55)
            || (EncounterStartedAt >= 0.0 && (Now - EncounterStartedAt) >= 28.0))
        {
            return 4; // 8005 TargetLockBurst
        }
    }

    // Dual-ring shockwave on 16s periodic rotation inside Boss arena.
    if (Combat->IsMonsterSkillReady(2, Now) && DistCm <= DualRingOuterDangerMaxCm)
    {
        return 2; // 8003 DualRingShockwave
    }

    // Normal attacks (Block/Parry friendly for KiemVu & kite/blockable for CoXa).
    if (DistCm <= 320.0 && Combat->IsMonsterSkillReady(0, Now))
    {
        return 0; // 8001 HeavyCleave
    }
    if (DistCm <= 2800.0 && Combat->IsMonsterSkillReady(1, Now))
    {
        return 1; // 8002 ArcaneBolt
    }
    return INDEX_NONE;
}

bool AU09DungeonBoss::TriggerMechanicForTestAuthority(uint32 SkillCode, double At)
{
    if (!HasAuthority() || !Combat || !Combat->Model || !Vital || Vital->GetSnapshot().bDead) return false;
    int32 Slot = INDEX_NONE;
    if (SkillCode == BossSkillCode::HeavyCleave) Slot = 0;
    else if (SkillCode == BossSkillCode::ArcaneBolt) Slot = 1;
    else if (SkillCode == BossSkillCode::DualRingShockwave) Slot = 2;
    else if (SkillCode == BossSkillCode::CoreOverload) Slot = 3;
    else if (SkillCode == BossSkillCode::TargetLockBurst) Slot = 4;
    if (Slot == INDEX_NONE) return false;

    ScriptedStunUntilSeconds = -1.0;
    {
        TGuardValue<bool> SuppressAI(bSuppressAISkillsInBarrier, true);
        if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        {
            W->DrainAt(At);
        }
        if (Combat->Model->Current())
        {
            if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
            {
                W->ApplyLifecycle(Combat, At, ECutoff::Return, false);
            }
        }
    }

    AU01Character* Target = Cast<AU01Character>(CurrentTarget.Get());
    if (!IsValidHostileTarget(Target))
    {
        for (TActorIterator<AU01Character> It(GetWorld()); It; ++It)
        {
            if (*It && !It->IsA<AU03Monster>() && (*It)->Vital && !(*It)->Vital->GetSnapshot().bDead)
            {
                Target = *It;
                break;
            }
        }
        CurrentTarget = Target;
    }

    const double Yaw = Target ? (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw : GetActorRotation().Yaw;
    PvEAIState = uint8(EMonsterState::Action);
    if (State) State->SetServerState(EMonsterState::Action);
    Combat->Model->SkillCooldowns().Reset();
    Combat->SubmitMonsterSkillIntent(static_cast<uint8>(Slot), ++MonsterCommandSeq, At, Yaw, 0.);
    if (const auto* A = Combat->Model->Current(); A && A->GetSkillDefinition().Id.Code == SkillCode)
    {
        if (SkillCode == BossSkillCode::CoreOverload)
        {
            BeginCoreOverloadWindow(A->Identity.Sequence, At);
        }
        else if (SkillCode == BossSkillCode::DualRingShockwave)
        {
            ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(BossSkillCode::DualRingShockwave);
        }
        else if (SkillCode == BossSkillCode::TargetLockBurst)
        {
            ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(BossSkillCode::TargetLockBurst);
        }
        ForceNetUpdate();
        return true;
    }
    return false;
}

void AU09DungeonBoss::StepBeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet)
{
    if (!HasAuthority() || !Vital || !Combat || !Combat->Model) return;

    if (Vital->GetSnapshot().bDead)
    {
        if (!IsDefeatedState()) HandleDefeatedAt(At);
        return;
    }

    // Update Exposed expiration
    bExposedActive = IsExposedAt(At);
    if (!bExposedActive && !bStaggerWindowActive && ActiveCores.IsEmpty() && ActiveMechanicCue == TEXT("[SUY YEU +25% SAT THUONG]"))
    {
        ActiveMechanicCue.Empty();
    }

    // If scripted stun from breaking Cores is active, cancel ongoing actions and hold.
    if (IsScriptedStunnedAt(At))
    {
        if (Combat->Model->Current())
        {
            if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
            {
                W->ApplyLifecycle(Combat, At, ECutoff::HardCC, false);
            }
        }
        if (auto* AI = Cast<AAIController>(GetController())) AI->StopMovement();
        return;
    }
    if (ScriptedStunUntilSeconds > 0.0 && At >= ScriptedStunUntilSeconds)
    {
        ScriptedStunUntilSeconds = -1.0;
        if (!bExposedActive && !bStaggerWindowActive && ActiveCores.IsEmpty())
            ActiveMechanicCue.Empty();
    }

    // Detect newly started Boss skill action to arm Stagger / cues immediately
    if (const auto* A = Combat->Model->Current(); A && At < A->Cutoff)
    {
        const uint32 Code = A->GetSkillDefinition().Id.Code;
        if (Code == BossSkillCode::CoreOverload && ActiveStaggerActionSeq != A->Identity.Sequence && At < A->Start + 3.50)
        {
            BeginCoreOverloadWindow(A->Identity.Sequence, At);
        }
        else if ((Code == BossSkillCode::DualRingShockwave || Code == BossSkillCode::TargetLockBurst)
            && LastResolvedMechanicActionSeq != A->Identity.Sequence)
        {
            ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(Code);
        }

        // Resolve Boss mechanic endpoints deterministically at barrier time At!
        if (Code == BossSkillCode::DualRingShockwave
            && LastResolvedMechanicActionSeq != A->Identity.Sequence
            && At >= A->Start + 2.20)
        {
            LastResolvedMechanicActionSeq = A->Identity.Sequence;
            ResolveDualRingShockwave(At);
        }
        else if (Code == BossSkillCode::CoreOverload
            && LastResolvedMechanicActionSeq != A->Identity.Sequence
            && At >= A->Start + 3.50)
        {
            LastResolvedMechanicActionSeq = A->Identity.Sequence;
            FinishCoreOverloadWindow(At);
        }
        else if (Code == BossSkillCode::TargetLockBurst
            && LastResolvedMechanicActionSeq != A->Identity.Sequence
            && At >= A->Start + 0.80)
        {
            LastResolvedMechanicActionSeq = A->Identity.Sequence;
            SpawnResonanceCores(At);
        }
    }

    // Track encounter start clock once Boss enters Chase/Action
    if (EncounterStartedAt < 0.0 && CurrentTarget.IsValid())
    {
        EncounterStartedAt = At;
    }

    Super::StepBeforeContacts(At, Feet);
}

void AU09DungeonBoss::StepAfterBarrier(double At)
{
    if (!HasAuthority() || !Vital || !Combat || !Combat->Model) return;

    if (IsDefeatedState())
    {
        DespawnActiveCoresAuthority();
        return;
    }

    if (IsScriptedStunnedAt(At))
    {
        return;
    }

    // Monitor spawned Resonance Cores (8005/8006)
    if (!ActiveCores.IsEmpty())
    {
        int32 AliveCount = 0;
        for (int32 I = ActiveCores.Num() - 1; I >= 0; --I)
        {
            AU09DungeonCoreActor* Core = ActiveCores[I].Get();
            if (Core && !Core->bDetonated && Core->Vital && !Core->Vital->GetSnapshot().bDead)
            {
                ++AliveCount;
            }
        }
        ActiveCoreCount = AliveCount;

        if (AliveCount == 0)
        {
            // All cores destroyed before timeout -> cancel burst, -250 stagger, stun Boss 2.0s!
            DespawnActiveCoresAuthority();
            if (bStaggerWindowActive)
            {
                StaggerCurrent = FMath::Max(0, StaggerCurrent - 250);
                if (StaggerCurrent == 0)
                    BreakStaggerWindow(At, 2.0);
                else
                    ScriptedStunUntilSeconds = At + 2.0;
            }
            else
            {
                ScriptedStunUntilSeconds = At + 2.0;
                if (Combat->Model->Current())
                {
                    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
                        W->ApplyLifecycle(Combat, At, ECutoff::HardCC, false);
                }
            }
            ++CorePhasesBrokenCount;
            ActiveMechanicCue = TEXT("[PHA LOI THANH CONG - BOSS CHOANG]");
            ForceNetUpdate();
        }
        else if (CoreDeadlineSeconds > 0.0 && At >= CoreDeadlineSeconds)
        {
            ResolveCoreTimeoutBurst(At);
        }
    }

    const EMonsterState BeforeState = GetPvEState();
    Super::StepAfterBarrier(At);

    // If a new skill started in Super::StepAfterBarrier, initialize its state right away
    if (const auto* A = Combat->Model->Current())
    {
        const uint32 Code = A->GetSkillDefinition().Id.Code;
        if (Code == BossSkillCode::CoreOverload && ActiveStaggerActionSeq != A->Identity.Sequence)
        {
            BeginCoreOverloadWindow(A->Identity.Sequence, At);
        }
        else if (Code == BossSkillCode::DualRingShockwave || Code == BossSkillCode::TargetLockBurst)
        {
            ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(Code);
        }
    }
    if (BeforeState != GetPvEState())
    {
        ForceNetUpdate();
    }
}

void AU09DungeonBoss::BeginCoreOverloadWindow(uint64 ActionSeq, double At)
{
    ActiveStaggerActionSeq = ActionSeq;
    bStaggerWindowActive = true;
    StaggerMax = FMath::Max(1, FMath::RoundToInt(1000.0 * StaggerScale));
    StaggerCurrent = StaggerMax;
    ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(BossSkillCode::CoreOverload);

    const auto V = Vital->GetSnapshot();
    const double HpPct = V.MaxHP > 0 ? double(V.HP) / double(V.MaxHP) : 1.0;
    if (HpPct <= 0.75) bTriggeredOverload75 = true;
    if (HpPct <= 0.40) bTriggeredOverload40 = true;
    ForceNetUpdate();
}

void AU09DungeonBoss::BreakStaggerWindow(double At, double ExtraStunSeconds)
{
    bStaggerWindowActive = false;
    StaggerCurrent = 0;
    ExposedUntilSeconds = At + 5.0;
    bExposedActive = true;
    ScriptedStunUntilSeconds = At + ExtraStunSeconds;
    ++OverloadsBrokenCount;
    ActiveMechanicCue = TEXT("[SUY YEU +25% SAT THUONG]");

    if (Combat && Combat->Model && Combat->Model->Current())
    {
        if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        {
            W->ApplyLifecycle(Combat, At, ECutoff::Interrupt, false);
        }
    }
    ForceNetUpdate();
}

void AU09DungeonBoss::FinishCoreOverloadWindow(double At)
{
    if (!bStaggerWindowActive) return;
    bStaggerWindowActive = false;
    StaggerCurrent = 0;
    ++OverloadBurstsCount;
    ActiveMechanicCue.Empty();
    // Room-wide burst (220 raw, blockable)
    ApplyBossDirectAoE(At, GetActorLocation(), 0.0, 2600.0, 220, true, false);
    ForceNetUpdate();
}

void AU09DungeonBoss::OnConfirmedHitAuthority(
    AActor* /*SourceActor*/,
    const FHitCandidate& Hit,
    const FDamageResult& Result,
    double At)
{
    if (!HasAuthority() || !Vital || Vital->GetSnapshot().bDead) return;
    if (!bStaggerWindowActive || Result.Damage <= 0) return;

    const int32 StaggerDmg = Hit.bInterrupt ? 350 : Result.Damage;
    StaggerCurrent = FMath::Max(0, StaggerCurrent - StaggerDmg);
    if (StaggerCurrent == 0)
    {
        BreakStaggerWindow(At, 1.5);
    }
    else
    {
        ForceNetUpdate();
    }
}

void AU09DungeonBoss::ResolveDualRingShockwave(double At)
{
    ++DualRingResolvedCount;
    const FVector Origin = BossFeetOf(this);
    // Inner lethal zone: < 450 cm. Safe ring: [450, 800] cm. Outer lethal zone: (800, 1800] cm.
    ApplyBossDirectAoE(At, Origin, 0.0, DualRingInnerDangerCm - 0.001, 240, false, false);
    ApplyBossDirectAoE(At, Origin, DualRingOuterSafeMaxCm + 0.001, DualRingOuterDangerMaxCm, 240, false, false);
    if (!bStaggerWindowActive && !bExposedActive && ActiveCores.IsEmpty())
    {
        ActiveMechanicCue.Empty();
    }
    ForceNetUpdate();
}

void AU09DungeonBoss::SpawnResonanceCores(double At)
{
    if (!HasAuthority() || !GetWorld()) return;
    DespawnActiveCoresAuthority();

    bTriggeredCores55 = true;
    TArray<AU01Character*> Candidates;
    for (TActorIterator<AU01Character> It(GetWorld()); It; ++It)
    {
        if (IsValidHostileTarget(*It))
            Candidates.Add(*It);
    }
    if (!Candidates.IsEmpty())
    {
        LockedTarget = Candidates[0];
        LockedTargetName = LockedTarget->U07Identity.bHasPersistenceIdentity && !LockedTarget->U07Identity.CharacterName.IsEmpty()
            ? LockedTarget->U07Identity.CharacterName
            : LockedTarget->GetName();
    }

    CoreDeadlineSeconds = At + 10.0;
    const FVector CoreCoords[2] = {
        FVector(3300.0, -950.0, 98.15),
        FVector(3300.0, +950.0, 98.15)
    };
    const FVector SoloCoord(3300.0, 0.0, 98.15);

    const int32 NumToSpawn = FMath::Clamp(ResonanceCoreCount, 1, 2);
    for (int32 I = 0; I < NumToSpawn; ++I)
    {
        const FVector Loc = (NumToSpawn == 1) ? SoloCoord : CoreCoords[I];
        FActorSpawnParameters P;
        P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (AU09DungeonCoreActor* Core = GetWorld()->SpawnActor<AU09DungeonCoreActor>(AU09DungeonCoreActor::StaticClass(), Loc, FRotator::ZeroRotator, P))
        {
            Core->InitializeCoreAuthority(ResonanceCoreMaxHP, CoreDeadlineSeconds);
            ActiveCores.Add(Core);
        }
    }
    ActiveCoreCount = ActiveCores.Num();
    ActiveMechanicCue = FU09BossSkillCatalog::TelegraphLabelForSkill(BossSkillCode::TargetLockBurst);
    ForceNetUpdate();
}

void AU09DungeonBoss::ResolveCoreTimeoutBurst(double At)
{
    const FVector BurstOrigin = LockedTarget.IsValid() ? LockedTarget->GetActorLocation() : GetActorLocation();
    for (const auto& WeakCore : ActiveCores)
    {
        if (AU09DungeonCoreActor* Core = WeakCore.Get())
        {
            Core->bDetonated = true;
            Core->Destroy();
        }
    }
    ActiveCores.Empty();
    ActiveCoreCount = 0;
    CoreDeadlineSeconds = -1.0;
    LockedTarget.Reset();
    LockedTargetName.Empty();

    // Unbroken core detonation around locked target (R = 500 cm, 180 raw, blockable)
    ApplyBossDirectAoE(At, BurstOrigin, 0.0, 500.0, 180, true, false);
    if (!bStaggerWindowActive && !bExposedActive)
        ActiveMechanicCue.Empty();
    ForceNetUpdate();
}

void AU09DungeonBoss::ApplyBossDirectAoE(
    double At,
    const FVector& Origin,
    double MinRadiusCm,
    double MaxRadiusCm,
    int32 RawDamage,
    bool bBlockable,
    bool bParryable)
{
    if (!HasAuthority() || !GetWorld() || !Vital) return;
    auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>();
    const FLifeId SrcLife = Vital->GetLife();

    for (TActorIterator<AU01Character> It(GetWorld()); It; ++It)
    {
        AU01Character* Target = *It;
        if (!Target || Target->IsA<AU03Monster>() || !Target->Vital || !Target->Combat || !Target->Combat->Model) continue;
        if (!Target->Vital->IsAlive(Target->Combat->Model->GetLife())) continue;
        if (Target->Combat->GetU06Loadout().bInSafeZone) continue;

        const FVector TF = BossFeetOf(Target);
        const double Dist2D = FVector::Dist2D(Origin, TF);
        if (Dist2D < MinRadiusCm || Dist2D > MaxRadiusCm) continue;

        // Invulnerability window during active Dodge dash (Description.md §4.3)
        if (Target->Combat->Model->Dodge().Moving(At)) continue;

        FHitCandidate Cand;
        Cand.Id.Action = { SrcLife, ++MonsterCommandSeq };
        Cand.Id.Target = Target->Vital->GetLife();
        Cand.Id.HitIndex = 0;
        Cand.TimestampSeconds = At;
        Cand.HurtboxId = 1;
        Cand.RawDamage = RawDamage;
        Cand.bBlockable = bBlockable;
        Cand.bParryable = bParryable;
        Cand.ToSource = (Origin - TF).GetSafeNormal2D();
        Cand.AttackDirection = (TF - Origin).GetSafeNormal2D();

        EDefense Defense = EDefense::Hit;
        if (bBlockable)
        {
            Defense = Target->Combat->Model->DefendAtBarrier(Cand.ToSource, Cand.AttackDirection, bBlockable, bParryable);
        }
        if (Defense == EDefense::Parry) continue;

        const double Roll = (W && W->FixtureCritRoll >= 0.0) ? W->FixtureCritRoll : 0.99;
        const double DefBonus = Target->Combat->Model->Effects().GetDefenseBonus(At);
        const FDamageResult Res = Target->Vital->ApplyResolvedModified(
            Cand,
            Vital->GetAttackFactor(),
            Roll,
            Defense == EDefense::Block ? 0.30 : 1.0,
            0.05,
            DefBonus,
            this);
        if (Res.bApplied)
        {
            Target->Combat->Publish(At, true);
        }
    }
}

void AU09DungeonBoss::UpdateVisualsAndTelegraph()
{
    if (!GetWorld() || !Combat || !Vital) return;

    if (auto* Body = Cast<UStaticMeshComponent>(GetDefaultSubobjectByName(TEXT("MonsterBlockout"))))
    {
        Body->SetRelativeScale3D(FVector(1.65, 1.65, 2.95));
        Body->SetVisibility(!Vital->GetSnapshot().bDead);
    }

    const auto S = Combat->GetCombatSnapshot();
    const auto& Res = Combat->GetU06ResourceState();
    const auto V = Vital->GetSnapshot();
    const auto* Clock = GetWorld()->GetGameState();
    const double Now = Clock ? Clock->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const bool bPresent = !V.bDead && V.Generation == S.LifeGeneration && SamplePresentation(S, Now).bPlay;
    const bool bStartup = bPresent && Now < S.StartSeconds + S.ActiveStart;
    const bool bActive = bPresent && !bStartup && Now < S.StartSeconds + S.ActiveEnd;

    if (bPresent && !Telegraph)
    {
        Telegraph = NewObject<UU03TelegraphComponent>(this);
        Telegraph->RegisterComponentWithWorld(GetWorld());
    }
    if (Telegraph)
    {
        TArray<FU03TelegraphSegment> Segs;
        if (bPresent && Res.ActiveSkillCode == BossSkillCode::DualRingShockwave)
        {
            const FVector Feet = BossFeetOf(this) + FVector(0., 0., 18.);
            const float Width = bActive ? 4.0f : 2.0f;
            Segs.Append(UU03TelegraphComponent::CircleSegments(Feet, DualRingInnerDangerCm, 24., Width, false, true));
            Segs.Append(UU03TelegraphComponent::CircleSegments(Feet, DualRingOuterSafeMaxCm, 24., Width, true, false));
            Segs.Append(UU03TelegraphComponent::CircleSegments(Feet, DualRingOuterDangerMaxCm, 24., Width, false, false));
        }
        else if (bPresent && Res.ActiveSkillCode == BossSkillCode::HeavyCleave)
        {
            Segs = UU03TelegraphComponent::ConeSegments(BossFeetOf(this), S.AimYawDegrees, 320., 60., 180., bActive ? 3.5f : 1.5f, bActive);
        }
        else if (bPresent && Res.ActiveSkillCode == BossSkillCode::ArcaneBolt)
        {
            const FVector Feet = BossFeetOf(this);
            Segs = UU03TelegraphComponent::LineWarningSegments(Feet + FVector(0., 0., 90.), FRotator(0., S.AimYawDegrees, 0.).Vector(), 2000., bActive ? 3.5f : 1.5f);
        }
        Telegraph->SetSegments(MoveTemp(Segs));
    }

    if (!NameplateComponent)
    {
        NameplateComponent = NewObject<UTextRenderComponent>(this);
        NameplateComponent->SetupAttachment(RootComponent);
        NameplateComponent->SetRelativeLocation(FVector(0., 0., 335.));
        NameplateComponent->SetHorizontalAlignment(EHTA_Center);
        NameplateComponent->SetWorldSize(28.f);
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
            FString Extra;
            if (bStaggerWindowActive)
                Extra = FString::Printf(TEXT(" | THE: %d/%d"), StaggerCurrent, StaggerMax);
            else if (bExposedActive)
                Extra = TEXT(" | [SUY YEU +25%]");
            if (!ActiveMechanicCue.IsEmpty())
                Extra += TEXT(" ") + ActiveMechanicCue;
            NameplateComponent->SetText(FText::FromString(FString::Printf(TEXT("[BOSS] %d/%d%s"), V.HP, V.MaxHP, *Extra)));
            NameplateComponent->SetTextRenderColor(
                bStaggerWindowActive ? FColor(255, 225, 80)
                : bExposedActive ? FColor(120, 255, 160)
                : FColor(255, 130, 110));
        }
    }
}
