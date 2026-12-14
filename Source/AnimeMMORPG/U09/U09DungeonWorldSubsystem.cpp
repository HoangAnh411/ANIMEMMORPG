#include "U09DungeonWorldSubsystem.h"
#include "U09DungeonBoss.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U06/U06SparringArena.h"
#include "U07/U07BackendSubsystem.h"
#include "U08/U08PvETypes.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08WorldActors.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogU09Dungeon, Log, All);

using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;
using namespace AnimeMMORPG::U09;

namespace
{
constexpr int32 U09BagMaxSlots = 80;

int32 FindFreeBagSlot(const TArray<FU07ItemInstance>& Items)
{
    TSet<int32> Used;
    for (const auto& It : Items)
    {
        if (It.Container == TEXT("bag") && It.bHasSlotIndex)
            Used.Add(It.SlotIndex);
    }
    for (int32 S = 0; S < U09BagMaxSlots; ++S)
    {
        if (!Used.Contains(S)) return S;
    }
    return INDEX_NONE;
}

UU07BackendSubsystem* GetActiveU07BackendForDungeon(const UWorld* World)
{
    if (!World || !World->GetGameInstance()) return nullptr;
    UU07BackendSubsystem* Sub = World->GetGameInstance()->GetSubsystem<UU07BackendSubsystem>();
    return (Sub && Sub->IsServerPersistenceEnabled()) ? Sub : nullptr;
}
} // namespace

bool UU09DungeonWorldSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UU09DungeonWorldSubsystem::Deinitialize()
{
    for (auto& P : MobDamageHandles)
    {
        if (AActor* A = P.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDamageApplied.Remove(P.Value);
    }
    for (auto& P : MobDefeatHandles)
    {
        if (AActor* A = P.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDefeated.Remove(P.Value);
    }
    for (auto& P : PlayerDamageHandles)
    {
        if (AActor* A = P.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDamageApplied.Remove(P.Value);
    }
    for (auto& P : PlayerDefeatHandles)
    {
        if (AActor* A = P.Key.Get())
            if (auto* V = A->FindComponentByClass<UU02VitalComponent>())
                V->OnAuthorityDefeated.Remove(P.Value);
    }
    MobDamageHandles.Empty();
    MobDefeatHandles.Empty();
    PlayerDamageHandles.Empty();
    PlayerDefeatHandles.Empty();
    Gates.Empty();
    ActiveRoomMobs.Empty();
    ResonanceCores.Empty();
    RegisteredPlayers.Empty();
    Super::Deinitialize();
}

bool UU09DungeonWorldSubsystem::IsDungeonActive() const
{
    if (bDungeonConfigured) return true;
    const UWorld* W = GetWorld();
    return W && W->GetMapName().Contains(TEXT("L_U09_DungeonSlice"));
}

void UU09DungeonWorldSubsystem::ConfigureDungeonAuthority(const FString& InInstanceId, EU09DungeonMode InMode)
{
    bDungeonConfigured = true;
    if (!InInstanceId.IsEmpty()) InstanceId = InInstanceId;
    DungeonMode = InMode;
    CurrentAnchorId = TEXT("U09_DUNGEON_START");
    CurrentAnchorDisplayName = TEXT("Sanh Chuan Bi Ham Nguc");

#if !UE_BUILD_SHIPPING
    double ParsedScale = 1.0;
    if (FParse::Value(FCommandLine::Get(), TEXT("U09FastE2EScale="), ParsedScale))
    {
        FastE2EScale = FMath::Clamp(ParsedScale, 0.05, 1.0);
    }
#endif

    DiscoverWorldActors();
    if (AU09DungeonBoss* Boss = ActiveBoss.Get())
    {
        Boss->ConfigureForDungeonModeAuthority(DungeonMode, FastE2EScale);
    }
    SyncReplicatedState(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void UU09DungeonWorldSubsystem::DiscoverWorldActors()
{
    UWorld* W = GetWorld();
    if (!W) return;
    for (TActorIterator<AU09DungeonGateActor> It(W); It; ++It)
    {
        if (*It && (*It)->HasAuthority()) Gates.AddUnique(*It);
    }
    for (TActorIterator<AU09DungeonBoss> It(W); It; ++It)
    {
        if (*It && (*It)->HasAuthority()) RegisterBoss(*It);
    }
    for (TActorIterator<AU09DungeonCoreActor> It(W); It; ++It)
    {
        if (*It && (*It)->HasAuthority()) ResonanceCores.AddUnique(*It);
    }
    for (TActorIterator<AU09DungeonStateActor> It(W); It; ++It)
    {
        if (*It && (*It)->HasAuthority()) ReplicatedState = *It;
    }
}

AU09DungeonStateActor* UU09DungeonWorldSubsystem::FindStateActor() const
{
    if (ReplicatedState.IsValid()) return ReplicatedState.Get();
    if (UWorld* W = GetWorld())
    {
        for (TActorIterator<AU09DungeonStateActor> It(W); It; ++It)
        {
            if (*It) return *It;
        }
    }
    return nullptr;
}

AU09DungeonStateActor* UU09DungeonWorldSubsystem::GetOrCreateStateActor()
{
    if (AU09DungeonStateActor* Existing = FindStateActor())
    {
        ReplicatedState = Existing;
        return Existing;
    }
    UWorld* W = GetWorld();
    if (!W || W->GetNetMode() == NM_Client) return nullptr;
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ReplicatedState = W->SpawnActor<AU09DungeonStateActor>(AU09DungeonStateActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
    return ReplicatedState.Get();
}

void UU09DungeonWorldSubsystem::RegisterGate(AU09DungeonGateActor* Gate)
{
    if (Gate && Gate->HasAuthority()) Gates.AddUnique(Gate);
}

void UU09DungeonWorldSubsystem::UnregisterGate(AU09DungeonGateActor* Gate)
{
    Gates.RemoveAll([Gate](const TWeakObjectPtr<AU09DungeonGateActor>& G) { return !G.IsValid() || G.Get() == Gate; });
}

void UU09DungeonWorldSubsystem::RegisterBoss(AU09DungeonBoss* Boss)
{
    if (!Boss || !Boss->HasAuthority()) return;
    Boss->bManagedByU09Dungeon = true;
    Boss->bDisableLeashInDungeon = true;
    ActiveBoss = Boss;
    if (Boss->Vital)
    {
        if (!MobDamageHandles.Contains(Boss))
        {
            MobDamageHandles.Add(Boss,
                Boss->Vital->OnAuthorityDamageApplied.AddUObject(this, &UU09DungeonWorldSubsystem::HandleMonsterDamage));
        }
        if (!MobDefeatHandles.Contains(Boss))
        {
            MobDefeatHandles.Add(Boss,
                Boss->Vital->OnAuthorityDefeated.AddUObject(this, &UU09DungeonWorldSubsystem::HandleMonsterDefeated));
        }
    }
}

void UU09DungeonWorldSubsystem::UnregisterBoss(AU09DungeonBoss* Boss)
{
    if (!Boss) return;
    if (ActiveBoss.Get() == Boss) ActiveBoss.Reset();
    if (FDelegateHandle* H = MobDamageHandles.Find(Boss))
    {
        if (Boss->Vital) Boss->Vital->OnAuthorityDamageApplied.Remove(*H);
        MobDamageHandles.Remove(Boss);
    }
    if (FDelegateHandle* H = MobDefeatHandles.Find(Boss))
    {
        if (Boss->Vital) Boss->Vital->OnAuthorityDefeated.Remove(*H);
        MobDefeatHandles.Remove(Boss);
    }
}

void UU09DungeonWorldSubsystem::RegisterResonanceCore(AU09DungeonCoreActor* Core)
{
    if (Core && Core->HasAuthority()) ResonanceCores.AddUnique(Core);
}

void UU09DungeonWorldSubsystem::UnregisterResonanceCore(AU09DungeonCoreActor* Core)
{
    ResonanceCores.RemoveAll([Core](const TWeakObjectPtr<AU09DungeonCoreActor>& C) { return !C.IsValid() || C.Get() == Core; });
}

void UU09DungeonWorldSubsystem::RegisterPlayerPawn(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || Pawn->IsA<AU03Monster>()) return;
    if (!bDungeonConfigured && IsDungeonActive())
    {
        ConfigureDungeonAuthority(InstanceId, DungeonMode);
    }
    RegisteredPlayers.AddUnique(Pawn);

    const FString CharId = ResolveCharId(Pawn);
    if (!CharId.IsEmpty())
    {
        DisconnectedByCharId.Add(CharId, false);
        const bool* WasDowned = DownedByCharId.Find(CharId);
        if (WasDowned && *WasDowned && Pawn->Vital && !Pawn->Vital->GetSnapshot().bDead && Stage != EU09DungeonStage::Staging)
        {
            // Restore downed state on mid-wipe reconnect until wipe/revive resolves.
            if (Pawn->Combat) Pawn->Combat->HandleDefeat(GetWorld()->GetTimeSeconds());
        }
    }

    if (Pawn->Vital)
    {
        if (!PlayerDamageHandles.Contains(Pawn))
        {
            PlayerDamageHandles.Add(Pawn,
                Pawn->Vital->OnAuthorityDamageApplied.AddUObject(this, &UU09DungeonWorldSubsystem::HandlePlayerDamage));
        }
        if (!PlayerDefeatHandles.Contains(Pawn))
        {
            PlayerDefeatHandles.Add(Pawn,
                Pawn->Vital->OnAuthorityDefeated.AddUObject(this, &UU09DungeonWorldSubsystem::HandlePlayerDefeated));
        }
    }
    EnsureLocalSnapshotHydrated(Pawn);
    SyncReplicatedState(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void UU09DungeonWorldSubsystem::HandlePlayerLogout(AController* Exiting)
{
    if (!Exiting) return;
    if (AU01Character* Pawn = Cast<AU01Character>(Exiting->GetPawn()))
    {
        const FString CharId = ResolveCharId(Pawn);
        if (!CharId.IsEmpty())
        {
            DisconnectedByCharId.Add(CharId, true);
            DownedByCharId.Add(CharId, Pawn->Vital && Pawn->Vital->GetSnapshot().bDead);
        }
        if (ActiveRevive.bActive && (ActiveRevive.Rescuer.Get() == Pawn || ActiveRevive.Target.Get() == Pawn))
        {
            CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
        }
    }
    SyncReplicatedState(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

bool UU09DungeonWorldSubsystem::ForSubject(const AActor* Subject)
{
    if (!Subject || !Subject->GetWorld()) return false;
    const auto* Dungeon = Subject->GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>();
    if (!Dungeon || !Dungeon->IsDungeonActive()) return false;
    return Subject->IsA<AU09DungeonBoss>()
        || Subject->IsA<AU08PvEMonster>()
        || Subject->IsA<AU09DungeonCoreActor>()
        || (Subject->IsA<AU01Character>() && !Subject->IsA<AU03Monster>());
}

bool UU09DungeonWorldSubsystem::CanDamage(const AActor* Source, const AActor* Target)
{
    if (!Source || !Target || Source == Target || !Source->GetWorld()) return false;
    const auto* Dungeon = Source->GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>();
    if (!Dungeon || !Dungeon->IsDungeonActive()) return false;

    const bool SrcEnemy = Source->IsA<AU08PvEMonster>() || Source->IsA<AU09DungeonBoss>() || Source->IsA<AU09DungeonCoreActor>();
    const bool TgtEnemy = Target->IsA<AU08PvEMonster>() || Target->IsA<AU09DungeonBoss>() || Target->IsA<AU09DungeonCoreActor>();

    // Strict PvE-only Dungeon rule: zero friendly fire (Player vs Player forbidden), enemies cannot hurt enemies/cores.
    if (SrcEnemy == TgtEnemy) return false;

    // Cores take damage from players, never deal damage.
    if (Source->IsA<AU09DungeonCoreActor>()) return false;

    const AActor* Enemy = SrcEnemy ? Source : Target;
    const AU01Character* Player = Cast<AU01Character>(SrcEnemy ? Target : Source);
    if (!Enemy || !Player || Player->IsA<AU03Monster>()) return false;

    if (const auto* Mob = Cast<AU08PvEMonster>(Enemy))
    {
        if (Mob->IsReturning() || Mob->IsDefeatedState()) return false;
    }
    if (const auto* Core = Cast<AU09DungeonCoreActor>(Enemy))
    {
        if (Core->bDetonated || !Core->Vital || Core->Vital->GetSnapshot().bDead) return false;
    }
    if (Player->Combat && Player->Combat->GetU06Loadout().bInSafeZone) return false;

    return true;
}

AU09DungeonGateActor* UU09DungeonWorldSubsystem::FindGate(const FString& GateId) const
{
    for (const auto& W : Gates)
    {
        if (AU09DungeonGateActor* G = W.Get())
        {
            if (G->GateId == GateId) return G;
        }
    }
    return nullptr;
}

void UU09DungeonWorldSubsystem::SetGateOpen(const FString& GateId, bool bOpen)
{
    if (AU09DungeonGateActor* G = FindGate(GateId))
    {
        G->SetGateOpenAuthority(bOpen);
    }
}

void UU09DungeonWorldSubsystem::SetStagingSafeZonesActive(bool bActive)
{
    if (!GetWorld()) return;
    for (TActorIterator<AU06SafeZoneVolume> It(GetWorld()); It; ++It)
    {
        if (*It && (*It)->GetActorLocation().X < -2000.0)
        {
            (*It)->SetZoneActive(bActive);
        }
    }
}

AU08PvEMonster* UU09DungeonWorldSubsystem::SpawnRoomMob(const FString& ArchetypeId, const FString& SpawnId, const FVector& Loc, float Yaw)
{
    UWorld* W = GetWorld();
    if (!W) return nullptr;
    const FU09DungeonModeProfile Profile = FU09Catalog::GetDungeonModeProfile(DungeonMode);

    const FTransform X(FRotator(0.f, Yaw, 0.f), Loc);
    AU08PvEMonster* Mob = W->SpawnActorDeferred<AU08PvEMonster>(AU08PvEMonster::StaticClass(), X, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Mob) return nullptr;

    Mob->ArchetypeId = ArchetypeId;
    Mob->MobSpawnId = SpawnId;
    Mob->bManagedByU09Dungeon = true;
    Mob->bDisableLeashInDungeon = true;
    Mob->DungeonHpScale = Profile.HpScale;
    Mob->DungeonDamageScale = Profile.DamageScale;
    Mob->NetworkPawnId = FGuid::NewGuid();
    Mob->FinishSpawning(X);
#if WITH_EDITOR
    Mob->SetActorLabel(SpawnId);
#endif

    ActiveRoomMobs.Add(Mob);
    if (Mob->Vital)
    {
        MobDamageHandles.Add(Mob, Mob->Vital->OnAuthorityDamageApplied.AddUObject(this, &UU09DungeonWorldSubsystem::HandleMonsterDamage));
        MobDefeatHandles.Add(Mob, Mob->Vital->OnAuthorityDefeated.AddUObject(this, &UU09DungeonWorldSubsystem::HandleMonsterDefeated));
    }
    return Mob;
}

AU09DungeonBoss* UU09DungeonWorldSubsystem::SpawnOrResetBoss(double Now)
{
    UWorld* W = GetWorld();
    if (!W) return nullptr;
    if (AU09DungeonBoss* Boss = ActiveBoss.Get())
    {
        Boss->ConfigureForDungeonModeAuthority(DungeonMode, FastE2EScale);
        Boss->ResetCleanAtHome(Now);
        return Boss;
    }

    const FTransform BossX(FRotator(0.f, 180.f, 0.f), FVector(4200.0, 0.0, 98.15));
    AU09DungeonBoss* Boss = W->SpawnActorDeferred<AU09DungeonBoss>(AU09DungeonBoss::StaticClass(), BossX, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Boss) return nullptr;
    Boss->ArchetypeId = TEXT("U09_BOSS_CORE_WARDEN");
    Boss->MobSpawnId = TEXT("U09_BOSS_CORE_WARDEN");
    Boss->bManagedByU09Dungeon = true;
    Boss->bDisableLeashInDungeon = true;
    Boss->NetworkPawnId = FGuid::NewGuid();
    Boss->FinishSpawning(BossX);
    Boss->ConfigureForDungeonModeAuthority(DungeonMode, FastE2EScale);
    RegisterBoss(Boss);
    return Boss;
}

void UU09DungeonWorldSubsystem::ClearActiveRoomMobs()
{
    for (const auto& W : ActiveRoomMobs)
    {
        if (AU08PvEMonster* Mob = W.Get())
        {
            if (FDelegateHandle* H = MobDamageHandles.Find(Mob))
            {
                if (Mob->Vital) Mob->Vital->OnAuthorityDamageApplied.Remove(*H);
                MobDamageHandles.Remove(Mob);
            }
            if (FDelegateHandle* H = MobDefeatHandles.Find(Mob))
            {
                if (Mob->Vital) Mob->Vital->OnAuthorityDefeated.Remove(*H);
                MobDefeatHandles.Remove(Mob);
            }
            Mob->Destroy();
        }
    }
    ActiveRoomMobs.Empty();
}

void UU09DungeonWorldSubsystem::SpawnRoom1Wave1()
{
    ClearActiveRoomMobs();
    if (DungeonMode == EU09DungeonMode::StorySolo)
    {
        SpawnRoomMob(TEXT("U08_MELEE"),  TEXT("U09_R1_W1_MELEE_01"),  FVector(-1800.0, -280.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_RANGED"), TEXT("U09_R1_W1_RANGED_01"), FVector(-1100.0, +280.0, 98.15), 180.f);
    }
    else
    {
        SpawnRoomMob(TEXT("U08_MELEE"),  TEXT("U09_R1_W1_MELEE_01"),  FVector(-1900.0, -350.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_MELEE"),  TEXT("U09_R1_W1_MELEE_02"),  FVector(-1900.0, +350.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_RANGED"), TEXT("U09_R1_W1_RANGED_01"), FVector(-1000.0,    0.0, 98.15), 180.f);
    }
}

void UU09DungeonWorldSubsystem::SpawnRoom1Wave2()
{
    ClearActiveRoomMobs();
    if (DungeonMode == EU09DungeonMode::StorySolo)
    {
        SpawnRoomMob(TEXT("U08_MOBILE"), TEXT("U09_R1_W2_MOBILE_01"), FVector(-1200.0, 0.0, 98.15), 180.f);
    }
    else
    {
        SpawnRoomMob(TEXT("U08_MELEE"),  TEXT("U09_R1_W2_MELEE_01"),  FVector(-1500.0, -350.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_RANGED"), TEXT("U09_R1_W2_RANGED_01"), FVector(-950.0,  +350.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_MOBILE"), TEXT("U09_R1_W2_MOBILE_01"), FVector(-1200.0,    0.0, 98.15), 180.f);
    }
}

void UU09DungeonWorldSubsystem::SpawnRoom2Elite()
{
    ClearActiveRoomMobs();
    SpawnRoomMob(TEXT("U08_ELITE"), TEXT("U09_R2_ELITE_01"), FVector(800.0, 0.0, 98.15), 180.f);
    if (DungeonMode == EU09DungeonMode::Group4)
    {
        SpawnRoomMob(TEXT("U08_RANGED"), TEXT("U09_R2_RANGED_01"), FVector(1100.0, -550.0, 98.15), 180.f);
        SpawnRoomMob(TEXT("U08_RANGED"), TEXT("U09_R2_RANGED_02"), FVector(1100.0, +550.0, 98.15), 180.f);
    }
}

bool UU09DungeonWorldSubsystem::StartDungeonRunAuthority(double At)
{
    if (Stage != EU09DungeonStage::Staging) return false;
    DiscoverWorldActors();
    RunStartSeconds = At;
    Stage = EU09DungeonStage::Room1_Wave1;
    SetStagingSafeZonesActive(false);
    SetGateOpen(TEXT("GATE_1"), true);
    SetGateOpen(TEXT("GATE_2"), false);
    SetGateOpen(TEXT("GATE_3"), false);
    SpawnRoom1Wave1();
    SyncReplicatedState(At);
    return true;
}

bool UU09DungeonWorldSubsystem::EnterBossRoomAuthority(double At)
{
    if (Stage != EU09DungeonStage::Room3_Boss || bBossEncounterActive) return false;
    bBossEncounterActive = true;
    SetGateOpen(TEXT("GATE_3"), false);
    if (ActiveRevive.bActive)
    {
        CancelActiveRevive(TEXT("ERR_REVIVE_BOSS_LOCKED"), At);
    }
    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForDungeon(GetWorld()))
    {
        U07->ReportInstanceState(InstanceId, TEXT("Active"), nullptr, true, nullptr);
    }
    SyncReplicatedState(At);
    return true;
}

void UU09DungeonWorldSubsystem::UnlockCheckpointAuthority(const FString& AnchorId, const FString& DisplayName)
{
    CurrentAnchorId = AnchorId;
    CurrentAnchorDisplayName = DisplayName;
    for (const auto& W : RegisteredPlayers)
    {
        if (AU01Character* P = W.Get(); P && P->Progress)
        {
            P->Progress->SetRespawnStateAuthority(P->Progress->GetRespawnState().bAwaitingRespawn,
                P->Progress->GetRespawnState().RespawnReadyAtServerSeconds, DisplayName);
        }
    }
    SyncReplicatedState(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void UU09DungeonWorldSubsystem::ForceStageForTestAuthority(EU09DungeonStage NewStage, double At)
{
    DiscoverWorldActors();
    ClearActiveRoomMobs();
    bBossEncounterActive = false;
    Stage = NewStage;
    if (NewStage == EU09DungeonStage::Staging)
    {
        SetStagingSafeZonesActive(true);
        SetGateOpen(TEXT("GATE_1"), false);
        SetGateOpen(TEXT("GATE_2"), false);
        SetGateOpen(TEXT("GATE_3"), false);
    }
    else if (NewStage == EU09DungeonStage::Room1_Wave1)
    {
        RunStartSeconds = At;
        SetStagingSafeZonesActive(false);
        SetGateOpen(TEXT("GATE_1"), true);
        SpawnRoom1Wave1();
    }
    else if (NewStage == EU09DungeonStage::Room1_Wave2)
    {
        SetStagingSafeZonesActive(false);
        SetGateOpen(TEXT("GATE_1"), true);
        SpawnRoom1Wave2();
    }
    else if (NewStage == EU09DungeonStage::Room2_Elite)
    {
        SetStagingSafeZonesActive(false);
        SetGateOpen(TEXT("GATE_1"), true);
        SetGateOpen(TEXT("GATE_2"), true);
        SpawnRoom2Elite();
    }
    else if (NewStage == EU09DungeonStage::Room3_Boss)
    {
        SetStagingSafeZonesActive(false);
        SetGateOpen(TEXT("GATE_1"), true);
        SetGateOpen(TEXT("GATE_2"), true);
        SetGateOpen(TEXT("GATE_3"), true);
        UnlockCheckpointAuthority(TEXT("U09_DUNGEON_MID"), TEXT("Tien Sanh Truoc Phong Boss"));
        SpawnOrResetBoss(At);
    }
    SyncReplicatedState(At);
}

void UU09DungeonWorldSubsystem::SetBossEncounterActiveAuthority(bool bActive, double At)
{
    bBossEncounterActive = bActive;
    if (bActive && ActiveRevive.bActive)
    {
        CancelActiveRevive(TEXT("ERR_REVIVE_BOSS_LOCKED"), At);
    }
    SyncReplicatedState(At);
}

void UU09DungeonWorldSubsystem::AdvanceRoomStateIfCleared(double At)
{
    if (Stage == EU09DungeonStage::Staging || Stage == EU09DungeonStage::Cleared) return;
    if (Stage == EU09DungeonStage::Room3_Boss) return; // Handled on Boss defeat

    bool bAnyAlive = false;
    for (const auto& W : ActiveRoomMobs)
    {
        if (const AU08PvEMonster* Mob = W.Get())
        {
            if (!Mob->IsDefeatedState() && Mob->Vital && !Mob->Vital->GetSnapshot().bDead)
            {
                bAnyAlive = true;
                break;
            }
        }
    }
    if (bAnyAlive) return;

    if (Stage == EU09DungeonStage::Room1_Wave1)
    {
        Stage = EU09DungeonStage::Room1_Wave2;
        SpawnRoom1Wave2();
    }
    else if (Stage == EU09DungeonStage::Room1_Wave2)
    {
        ClearActiveRoomMobs();
        Stage = EU09DungeonStage::Room2_Elite;
        SetGateOpen(TEXT("GATE_2"), true);
        SpawnRoom2Elite();
    }
    else if (Stage == EU09DungeonStage::Room2_Elite)
    {
        ClearActiveRoomMobs();
        Stage = EU09DungeonStage::Room3_Boss;
        UnlockCheckpointAuthority(TEXT("U09_DUNGEON_MID"), TEXT("Tien Sanh Truoc Phong Boss"));
        SetGateOpen(TEXT("GATE_3"), true);
        SpawnOrResetBoss(At);
        if (AU09DungeonStateActor* S = GetOrCreateStateActor())
        {
            S->StatusBannerText = TEXT("[CHECKPOINT] Da mo khoa Tien Sanh Truoc Phong Boss!");
        }
    }
    SyncReplicatedState(At);
}

void UU09DungeonWorldSubsystem::BeforeContacts(double At, const TFunction<FVector(AActor*, double)>& Feet)
{
    if (!IsDungeonActive()) return;

    for (int32 I = ActiveRoomMobs.Num() - 1; I >= 0; --I)
    {
        if (AU08PvEMonster* M = ActiveRoomMobs[I].Get())
            M->StepBeforeContacts(At, Feet);
        else
            ActiveRoomMobs.RemoveAtSwap(I);
    }

    if (AU09DungeonBoss* Boss = ActiveBoss.Get())
    {
        Boss->StepBeforeContacts(At, Feet);
    }
}

void UU09DungeonWorldSubsystem::AfterBarrier(double At)
{
    if (!IsDungeonActive()) return;

    for (int32 I = ActiveRoomMobs.Num() - 1; I >= 0; --I)
    {
        if (AU08PvEMonster* M = ActiveRoomMobs[I].Get())
            M->StepAfterBarrier(At);
        else
            ActiveRoomMobs.RemoveAtSwap(I);
    }

    if (AU09DungeonBoss* Boss = ActiveBoss.Get())
    {
        Boss->StepAfterBarrier(At);
        if (Boss->Vital && Boss->Vital->GetSnapshot().bDead && Stage != EU09DungeonStage::Cleared)
        {
            HandleBossDefeated(At);
        }
    }

    // Check spatial room triggers
    if (Stage == EU09DungeonStage::Staging)
    {
        for (const auto& W : RegisteredPlayers)
        {
            if (const AU01Character* P = W.Get(); P && P->Vital && !P->Vital->GetSnapshot().bDead && P->GetActorLocation().X >= -2700.0)
            {
                StartDungeonRunAuthority(At);
                break;
            }
        }
    }
    else if (Stage == EU09DungeonStage::Room3_Boss && !bBossEncounterActive)
    {
        for (const auto& W : RegisteredPlayers)
        {
            if (const AU01Character* P = W.Get(); P && P->Vital && !P->Vital->GetSnapshot().bDead && P->GetActorLocation().X >= 2200.0)
            {
                EnterBossRoomAuthority(At);
                break;
            }
        }
    }

    // Monitor active Revive teammate channel (5.0s, cancelled by movement / action / damage / boss lock)
    if (ActiveRevive.bActive)
    {
        AU01Character* Rescuer = ActiveRevive.Rescuer.Get();
        AU01Character* Target = ActiveRevive.Target.Get();
        if (bBossEncounterActive)
        {
            CancelActiveRevive(TEXT("ERR_REVIVE_BOSS_LOCKED"), At);
        }
        else if (!Rescuer || !Target || !Rescuer->Vital || Rescuer->Vital->GetSnapshot().bDead
            || !Target->Vital || !Target->Vital->GetSnapshot().bDead)
        {
            CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), At);
        }
        else
        {
            const auto Snap = Rescuer->Combat ? Rescuer->Combat->GetCombatSnapshot() : FU02RepCombatSnapshot{};
            const bool bMoved = FVector::Dist2D(Rescuer->GetActorLocation(), ActiveRevive.RescuerStartPos) > 20.0;
            const bool bActed = (Snap.ActionSequence != ActiveRevive.RescuerStartActionSeq)
                || (Snap.DodgeSequence != ActiveRevive.RescuerStartDodgeSeq)
                || Snap.bGuard;
            const bool bTooFar = FVector::Dist2D(Rescuer->GetActorLocation(), Target->GetActorLocation()) > (FU09Catalog::ReviveRangeCm + 25.0);
            const bool bLockCleared = !(Rescuer->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Interacting));
            if (bMoved || bActed || bTooFar || bLockCleared)
            {
                CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), At);
            }
            else if (At >= ActiveRevive.EndAt)
            {
                CompleteActiveRevive(At);
            }
        }
    }

    // Check Wipe reset countdown
    if (WipeResetAtSeconds > 0.0 && At >= WipeResetAtSeconds)
    {
        WipeResetAtSeconds = -1.0;
        ExecuteWipeResetAuthority(At);
    }
    else if (SoloRespawnAtSeconds > 0.0 && At >= SoloRespawnAtSeconds)
    {
        SoloRespawnAtSeconds = -1.0;
        ExecuteWipeResetAuthority(At);
    }

    AdvanceRoomStateIfCleared(At);
    SyncReplicatedState(At);
}

bool UU09DungeonWorldSubsystem::IsReviveActiveFor(const AU01Character* Rescuer) const
{
    return ActiveRevive.bActive && Rescuer && ActiveRevive.Rescuer.Get() == Rescuer;
}

bool UU09DungeonWorldSubsystem::TryBeginReviveTeammate(AU01Character* Rescuer, AU01Character* DownedTarget, double Now, FString& OutErrorCode)
{
    OutErrorCode.Empty();
    if (!Rescuer || !Rescuer->HasAuthority() || !Rescuer->Vital || Rescuer->Vital->GetSnapshot().bDead)
    {
        OutErrorCode = TEXT("ERR_INVALID_REQUEST");
        return false;
    }
    if (!DownedTarget || !DownedTarget->Vital || !DownedTarget->Vital->GetSnapshot().bDead || DownedTarget == Rescuer)
    {
        OutErrorCode = TEXT("ERR_INVALID_REQUEST");
        return false;
    }
    if (bBossEncounterActive)
    {
        OutErrorCode = TEXT("ERR_REVIVE_BOSS_LOCKED");
        if (Rescuer->Progress) Rescuer->Progress->PushErrorBannerAuthority(OutErrorCode, FString(), EErrorSeverity::Error);
        return false;
    }
    if (FVector::Dist2D(Rescuer->GetActorLocation(), DownedTarget->GetActorLocation()) > FU09Catalog::ReviveRangeCm)
    {
        OutErrorCode = TEXT("ERR_REVIVE_INTERRUPTED");
        return false;
    }

    if (Rescuer->Combat && Rescuer->Combat->GetCombatSnapshot().bLocked)
    {
        OutErrorCode = TEXT("ERR_REVIVE_INTERRUPTED");
        return false;
    }

    // Acquire Interacting lock BEFORE arming ActiveRevive because SetMotorLock synchronously triggers DiscardPendingInputs() -> DrainAt().
    Rescuer->GetU01Movement()->SetMotorLock(EU01MotorLock::Interacting, true);
    if (!(Rescuer->GetU01Movement()->GetLockMask() & uint8(EU01MotorLock::Interacting)))
    {
        OutErrorCode = TEXT("ERR_REVIVE_INTERRUPTED");
        return false;
    }

    ActiveRevive.bActive = true;
    ActiveRevive.Rescuer = Rescuer;
    ActiveRevive.Target = DownedTarget;
    ActiveRevive.StartAt = Now;
    ActiveRevive.EndAt = Now + FU09Catalog::ReviveChannelSeconds;
    ActiveRevive.RescuerStartPos = Rescuer->GetActorLocation();
    const auto Snap = Rescuer->Combat ? Rescuer->Combat->GetCombatSnapshot() : FU02RepCombatSnapshot{};
    ActiveRevive.RescuerStartActionSeq = Snap.ActionSequence;
    ActiveRevive.RescuerStartDodgeSeq = Snap.DodgeSequence;
    ActiveRevive.bRescuerStartGuard = Snap.bGuard;

    if (Rescuer->Progress)
    {
        Rescuer->Progress->PushErrorBannerAuthority(
            TEXT("INFO_REVIVE_CHANNEL"),
            TEXT("Dang cuu dong doi (5,0 giay) — giu nguyen vi tri!"),
            EErrorSeverity::Info);
    }
    SyncReplicatedState(Now);
    return true;
}

void UU09DungeonWorldSubsystem::CancelActiveRevive(const FString& ErrorCode, double Now)
{
    if (!ActiveRevive.bActive) return;
    if (AU01Character* Rescuer = ActiveRevive.Rescuer.Get())
    {
        Rescuer->GetU01Movement()->SetMotorLock(EU01MotorLock::Interacting, false);
        if (Rescuer->Progress)
        {
            Rescuer->Progress->PushErrorBannerAuthority(ErrorCode, FString(), EErrorSeverity::Error);
        }
    }
    ActiveRevive = FActiveReviveState{};
    SyncReplicatedState(Now);
}

void UU09DungeonWorldSubsystem::CompleteActiveRevive(double Now)
{
    if (!ActiveRevive.bActive) return;
    AU01Character* Rescuer = ActiveRevive.Rescuer.Get();
    AU01Character* Target = ActiveRevive.Target.Get();
    if (Rescuer)
    {
        Rescuer->GetU01Movement()->SetMotorLock(EU01MotorLock::Interacting, false);
    }
    ActiveRevive = FActiveReviveState{};

    if (Target && Target->Combat && Target->Vital)
    {
        Target->Combat->ResetEncounterCombat(Now);
        const uint64 NewGen = Target->Combat->GetCombatSnapshot().LifeGeneration;
        Target->Vital->ReviveAtFractionAuthority(NewGen, FU09Catalog::ReviveHealthFraction, Now);
        Target->GetU01Movement()->ResetEncounterMotor();
        if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        {
            W->RebaseResetSubject(Target);
        }
        if (Target->Progress)
        {
            Target->Progress->SetRespawnStateAuthority(false, 0.0, CurrentAnchorDisplayName);
            Target->Progress->PushErrorBannerAuthority(
                TEXT("INFO_REVIVED_TEAMMATE"),
                TEXT("Ban da duoc dong doi cuu song (30% HP)!"),
                EErrorSeverity::Info);
        }
        const FString TargetCharId = ResolveCharId(Target);
        if (!TargetCharId.IsEmpty()) DownedByCharId.Add(TargetCharId, false);
        ++RevivesCount;
    }
    SyncReplicatedState(Now);
}

bool UU09DungeonWorldSubsystem::HandlePlayerInteract(AU01Character* Pawn)
{
    if (!IsDungeonActive() || !Pawn || !Pawn->HasAuthority()) return false;
    if (!Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return false;
    RegisterPlayerPawn(Pawn);

    const FVector Pos = Pawn->GetActorLocation();
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

    // 1. Find nearest downed teammate within 250 cm
    AU01Character* BestDowned = nullptr;
    double BestDist = FU09Catalog::ReviveRangeCm + 1.0;
    for (const auto& W : RegisteredPlayers)
    {
        AU01Character* Other = W.Get();
        if (!Other || Other == Pawn || !Other->Vital || !Other->Vital->GetSnapshot().bDead) continue;
        const double D = FVector::Dist2D(Pos, Other->GetActorLocation());
        if (D <= FU09Catalog::ReviveRangeCm && D < BestDist)
        {
            BestDist = D;
            BestDowned = Other;
        }
    }
    if (BestDowned)
    {
        FString ErrCode;
        TryBeginReviveTeammate(Pawn, BestDowned, Now, ErrCode);
        return true;
    }

    // 2. Manual Dungeon start trigger in Staging
    if (Stage == EU09DungeonStage::Staging)
    {
        return StartDungeonRunAuthority(Now);
    }
    return false;
}

bool UU09DungeonWorldSubsystem::HandlePlayerRespawnRequest(AU01Character* Pawn)
{
    if (!IsDungeonActive() || !Pawn || !Pawn->HasAuthority() || !Pawn->Progress) return false;
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (DungeonMode == EU09DungeonMode::StorySolo)
    {
        if (Now < Pawn->Progress->GetRespawnState().RespawnReadyAtServerSeconds)
        {
            Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_RESPAWN_COOLDOWN"), FString(), EErrorSeverity::Warning);
            return false;
        }
        SoloRespawnAtSeconds = -1.0;
        ExecuteWipeResetAuthority(Now);
        return true;
    }
    // Group4 does not allow free solo checkpoint respawn while teammates still fight (Description.md §19).
    Pawn->Progress->PushErrorBannerAuthority(
        TEXT("ERR_REVIVE_BOSS_LOCKED"),
        bBossEncounterActive ? FString() : TEXT("Doi dong doi cuu [G] hoac cho reset neu toan doi guc nga."),
        EErrorSeverity::Warning);
    return false;
}

void UU09DungeonWorldSubsystem::HandleMonsterDamage(AActor* SourceActor, AActor* TargetActor, const FDamageResult& Result, double Now)
{
    if (!TargetActor || Result.Damage <= 0) return;
    if (auto* Mob = Cast<AU08PvEMonster>(TargetActor))
    {
        Mob->RecordDamageContributor(SourceActor, Result.Damage, Now);
    }
    if (TargetActor == ActiveBoss.Get() && Stage == EU09DungeonStage::Room3_Boss && !bBossEncounterActive)
    {
        EnterBossRoomAuthority(Now);
    }
}

void UU09DungeonWorldSubsystem::HandleMonsterDefeated(AActor* DefeatedActor, AActor* /*KillerActor*/, double Now)
{
    if (!DefeatedActor) return;
    if (DefeatedActor == ActiveBoss.Get())
    {
        HandleBossDefeated(Now);
        return;
    }
    if (auto* Mob = Cast<AU08PvEMonster>(DefeatedActor))
    {
        Mob->HandleDefeatedAt(Now);
        Mob->ClearDamageContributors();
    }
    AdvanceRoomStateIfCleared(Now);
}

void UU09DungeonWorldSubsystem::HandlePlayerDamage(AActor* /*SourceActor*/, AActor* TargetActor, const FDamageResult& Result, double Now)
{
    if (Result.Damage <= 0 || !TargetActor) return;
    if (ActiveRevive.bActive && ActiveRevive.Rescuer.Get() == TargetActor)
    {
        CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), Now);
    }
}

void UU09DungeonWorldSubsystem::HandlePlayerDefeated(AActor* DefeatedActor, AActor* /*KillerActor*/, double Now)
{
    AU01Character* Player = Cast<AU01Character>(DefeatedActor);
    if (!Player || !Player->HasAuthority() || Player->IsA<AU03Monster>()) return;

    const FString CharId = ResolveCharId(Player);
    if (!CharId.IsEmpty()) DownedByCharId.Add(CharId, true);

    if (ActiveRevive.bActive && (ActiveRevive.Rescuer.Get() == Player || ActiveRevive.Target.Get() == Player))
    {
        CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), Now);
    }
    CheckWipeConditions(Now);
    SyncReplicatedState(Now);
}

void UU09DungeonWorldSubsystem::CheckWipeConditions(double Now)
{
    if (Stage == EU09DungeonStage::Staging || Stage == EU09DungeonStage::Cleared) return;

    int32 ConnectedAlive = 0;
    int32 ConnectedTotal = 0;
    for (const auto& W : RegisteredPlayers)
    {
        AU01Character* P = W.Get();
        if (!P || P->IsActorBeingDestroyed()) continue;
        const FString CharId = ResolveCharId(P);
        if (DisconnectedByCharId.FindRef(CharId)) continue;
        ++ConnectedTotal;
        if (P->Vital && !P->Vital->GetSnapshot().bDead) ++ConnectedAlive;
    }
    if (ConnectedTotal <= 0 || ConnectedAlive > 0) return;

    if (DungeonMode == EU09DungeonMode::StorySolo)
    {
        if (SoloRespawnAtSeconds < 0.0)
        {
            SoloRespawnAtSeconds = Now + FU08PvECatalog::RespawnCooldownSeconds;
            for (const auto& W : RegisteredPlayers)
            {
                if (AU01Character* P = W.Get(); P && P->Progress)
                {
                    P->Progress->SetRespawnStateAuthority(true, SoloRespawnAtSeconds, CurrentAnchorDisplayName);
                }
            }
        }
    }
    else if (WipeResetAtSeconds < 0.0)
    {
        WipeResetAtSeconds = Now + 3.0;
        if (AU09DungeonStateActor* S = GetOrCreateStateActor())
        {
            S->StatusBannerText = TEXT("[TOAN DOI GUC NGA - QUAY VE CHECKPOINT]");
        }
    }
}

void UU09DungeonWorldSubsystem::ExecuteWipeResetAuthority(double Now)
{
    if (!IsDungeonActive()) return;
    ++WipeCount;
    WipeResetAtSeconds = -1.0;
    SoloRespawnAtSeconds = -1.0;
    CancelActiveRevive(TEXT("ERR_REVIVE_INTERRUPTED"), Now);

    FTransform RespawnX(FRotator::ZeroRotator, FVector(-3600.0, 0.0, 98.15));
    FString CpName = CurrentAnchorDisplayName;
    FindCheckpointTransform(CurrentAnchorId, RespawnX, CpName);

    if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
    {
        W->DrainAt(Now);
    }

    int32 PlayerIdx = 0;
    for (const auto& Weak : RegisteredPlayers)
    {
        AU01Character* P = Weak.Get();
        if (!P || P->IsActorBeingDestroyed() || !P->Combat || !P->Vital) continue;

        if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        {
            W->RevokeAllForBuildSwitch(P->NetworkPawnId, Now);
        }
        P->Combat->ResetEncounterCombat(Now);
        P->Combat->ClearCombatTimerForStaging();
        P->GetU01Movement()->ResetEncounterMotor();
        P->GetU01Movement()->SetMotorLock(EU01MotorLock::Defeated, false);

        const double YOffset = (double(PlayerIdx) - 1.5) * 110.0;
        const FVector SpawnLoc = RespawnX.GetLocation() + FVector(0.0, YOffset, 0.0);
        P->SetActorTransform(FTransform(RespawnX.Rotator(), SpawnLoc), false, nullptr, ETeleportType::TeleportPhysics);
        if (auto* PC = Cast<APlayerController>(P->GetController()))
        {
            PC->SetControlRotation(RespawnX.Rotator());
        }
        if (auto* W = GetWorld()->GetSubsystem<UU02CollisionWorld>())
        {
            W->RebaseResetSubject(P);
        }

        if (P->Progress && P->Progress->GetSummary().bHydrated)
        {
            P->Progress->RefreshEffectiveVitalStats(false);
            P->Progress->SetRespawnStateAuthority(false, 0.0, CpName);
        }
        P->Vital->ReviveAtFractionAuthority(P->Combat->GetCombatSnapshot().LifeGeneration, 1.0, Now);

        const FString CharId = ResolveCharId(P);
        if (!CharId.IsEmpty()) DownedByCharId.Add(CharId, false);
        ++PlayerIdx;
    }

    bBossEncounterActive = false;
    if (Stage == EU09DungeonStage::Room3_Boss)
    {
        SetGateOpen(TEXT("GATE_3"), true);
        if (AU09DungeonBoss* Boss = ActiveBoss.Get())
        {
            Boss->ResetCleanAtHome(Now);
        }
    }
    else
    {
        for (const auto& W : ActiveRoomMobs)
        {
            if (AU08PvEMonster* Mob = W.Get())
            {
                Mob->ResetCleanAtHome(Now);
            }
        }
    }

    if (AU09DungeonStateActor* S = GetOrCreateStateActor())
    {
        S->StatusBannerText = TEXT("[CHECKPOINT] Da quay ve Checkpoint — phong & Boss da duoc dat lai sach.");
    }
    SyncReplicatedState(Now);
}

void UU09DungeonWorldSubsystem::HandleBossDefeated(double Now)
{
    if (Stage == EU09DungeonStage::Cleared) return;
    Stage = EU09DungeonStage::Cleared;
    bBossEncounterActive = false;
    ClearDurationSeconds = FMath::Max(0.0, Now - RunStartSeconds);
    SetGateOpen(TEXT("GATE_3"), true);

    if (AU09DungeonBoss* Boss = ActiveBoss.Get())
    {
        Boss->HandleDefeatedAt(Now);
    }

    GrantDungeonClearRewardsAuthority(Now);
    SyncReplicatedState(Now);
}

void UU09DungeonWorldSubsystem::GrantDungeonClearRewardsAuthority(double Now)
{
    AU09DungeonStateActor* State = GetOrCreateStateActor();
    int32 MemberIdx = 0;
    for (const auto& W : RegisteredPlayers)
    {
        AU01Character* Pawn = W.Get();
        if (!Pawn || Pawn->IsActorBeingDestroyed()) continue;

        bool bReplay = false;
        FU09DungeonResultSummary Summary;
        if (TryGrantClearRewardForPawnAuthority(Pawn, MemberIdx, bReplay, Summary))
        {
            if (State)
            {
                if (!State->SharedResult.bCleared) State->SharedResult = Summary;
                FU09DungeonClientRewardRep Rep;
                Rep.CharacterId = ResolveCharId(Pawn);
                Rep.Summary = Summary;
                const int32 Existing = State->MemberRewards.IndexOfByPredicate([&](const FU09DungeonClientRewardRep& R) { return R.CharacterId == Rep.CharacterId; });
                if (Existing != INDEX_NONE) State->MemberRewards[Existing] = Rep;
                else State->MemberRewards.Add(Rep);
            }
        }
        ++MemberIdx;
    }

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForDungeon(GetWorld()))
    {
        auto J = MakeShared<FJsonObject>();
        J->SetStringField(TEXT("mode"), DungeonMode == EU09DungeonMode::StorySolo ? TEXT("story_solo") : TEXT("group4"));
        J->SetNumberField(TEXT("clearSeconds"), ClearDurationSeconds);
        J->SetNumberField(TEXT("wipes"), WipeCount);
        J->SetNumberField(TEXT("revives"), RevivesCount);
        U07->ReportInstanceState(InstanceId, TEXT("Completed"), J, false, nullptr);
    }

    auto LogJ = MakeShared<FJsonObject>();
    LogJ->SetStringField(TEXT("instanceId"), InstanceId);
    LogJ->SetStringField(TEXT("mode"), DungeonMode == EU09DungeonMode::StorySolo ? TEXT("story_solo") : TEXT("group4"));
    LogJ->SetNumberField(TEXT("clearSeconds"), ClearDurationSeconds);
    LogJ->SetNumberField(TEXT("wipes"), WipeCount);
    LogJ->SetNumberField(TEXT("revives"), RevivesCount);
    EmitDungeonEvent(TEXT("DungeonCleared"), LogJ);
}

bool UU09DungeonWorldSubsystem::TryGrantClearRewardForPawnAuthority(
    AU01Character* Pawn,
    int32 MemberIndex,
    bool& bOutIdempotentReplay,
    FU09DungeonResultSummary& OutSummary)
{
    bOutIdempotentReplay = false;
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress) return false;
    EnsureLocalSnapshotHydrated(Pawn);

    const FString CharId = ResolveCharId(Pawn);
    const FString IdempotencyKey = FU09Catalog::BuildDungeonClearIdempotencyKey(InstanceId, CharId);
    const FU09DungeonModeProfile Profile = FU09Catalog::GetDungeonModeProfile(DungeonMode);

    if (const FU09DungeonResultSummary* Existing = LocalCommittedClearKeys.Find(IdempotencyKey))
    {
        bOutIdempotentReplay = true;
        OutSummary = *Existing;
        return true;
    }

    const EProfession Prof = Pawn->Combat
        ? static_cast<EProfession>(Pawn->Combat->GetU06Loadout().Profession)
        : EProfession::KiemVu;

    TArray<FU07TransactionOp> Ops;
    Ops.Add(FU07TransactionOp::MakeGrantXp(Profile.ClearXp));
    Ops.Add(FU07TransactionOp::MakeGrantCurrency(TEXT("gold"), Profile.ClearGold));
    Ops.Add(FU07TransactionOp::MakeGrantItem(TEXT("MAT_DUNGEON_CORE_01"), Profile.CoreMaterialQty, true));

    TArray<FString> RewardItemIds;
    RewardItemIds.Add(FString::Printf(TEXT("MAT_DUNGEON_CORE_01 x%d"), Profile.CoreMaterialQty));
    FString RareEquipId;
    if (Profile.bGrantsRareEquipment)
    {
        RareEquipId = FU09Catalog::GetRareDungeonEquipmentForProfession(Prof, MemberIndex);
        Ops.Add(FU07TransactionOp::MakeGrantItem(RareEquipId, 1, true));
        RewardItemIds.Add(RareEquipId);
    }

    OutSummary.InstanceId = InstanceId;
    OutSummary.Mode = DungeonMode;
    OutSummary.bCleared = true;
    OutSummary.ClearDurationSeconds = ClearDurationSeconds;
    OutSummary.WipeCount = WipeCount;
    OutSummary.RevivesCount = RevivesCount;
    OutSummary.RewardXp = Profile.ClearXp;
    OutSummary.RewardGold = Profile.ClearGold;
    OutSummary.RewardItemIds = RewardItemIds;
    OutSummary.bAnyOverflow = false;

    if (UU07BackendSubsystem* U07 = GetActiveU07BackendForDungeon(GetWorld()))
    {
        auto* PC = Cast<APlayerController>(Pawn->GetController());
        const auto* Sess = PC ? U07->FindServerSession(PC) : nullptr;
        if (PC && Sess && Sess->bHydrated)
        {
            FU07TransactionRequest Req;
            Req.IdempotencyKey = IdempotencyKey;
            Req.CharacterId = Sess->Snapshot.CharacterId;
            Req.LeaseId = Sess->Lease.LeaseId;
            Req.LeaseEpoch = Sess->Lease.LeaseEpoch;
            Req.TxType = TEXT("reward_grant");
            Req.Reason = (DungeonMode == EU09DungeonMode::StorySolo)
                ? TEXT("u09_dungeon_story_solo_clear")
                : TEXT("u09_dungeon_group4_clear");
            Req.Operations = Ops;

            LocalCommittedClearKeys.Add(IdempotencyKey, OutSummary);

            TWeakObjectPtr<UU09DungeonWorldSubsystem> WeakSelf(this);
            TWeakObjectPtr<UU07BackendSubsystem> WeakU07(U07);
            TWeakObjectPtr<APlayerController> WeakPC(PC);
            TWeakObjectPtr<AU01Character> WeakPawn(Pawn);
            U07->CommitServerTransaction(Req,
                [WeakSelf, WeakU07, WeakPC, WeakPawn, CharId](bool bOk, const FU07TransactionReceipt& Rec, const FU07ApiError& Err)
                {
                    if (bOk && WeakU07.IsValid() && WeakPC.IsValid())
                    {
                        const int32 OvfBefore = (WeakPawn.IsValid() && WeakPawn->Progress)
                            ? WeakPawn->Progress->CountItemsInContainer(TEXT("reward_overflow")) : 0;
                        WeakU07->ApplyReceiptToServerSession(WeakPC.Get(), Rec, true);
                        const int32 OvfAfter = (WeakPawn.IsValid() && WeakPawn->Progress)
                            ? WeakPawn->Progress->CountItemsInContainer(TEXT("reward_overflow")) : 0;
                        if (OvfAfter > OvfBefore)
                        {
                            if (WeakPawn.IsValid() && WeakPawn->Progress)
                                WeakPawn->Progress->PushErrorBannerAuthority(TEXT("INFO_REWARD_OVERFLOW"), FString(), EErrorSeverity::Warning);
                            if (WeakSelf.IsValid())
                            {
                                if (AU09DungeonStateActor* State = WeakSelf->FindStateActor())
                                {
                                    for (auto& R : State->MemberRewards)
                                    {
                                        if (R.CharacterId == CharId) R.Summary.bAnyOverflow = true;
                                    }
                                }
                            }
                        }
                    }
                    else if (!bOk && WeakPawn.IsValid() && WeakPawn->Progress)
                    {
                        const TArray<FString> Secrets = WeakU07.IsValid() ? WeakU07->CollectRedactionSecrets() : TArray<FString>();
                        WeakPawn->Progress->PushErrorBannerAuthority(Err.Code, Err.Message, EErrorSeverity::Error, Secrets);
                    }
                });
            return true;
        }
    }

    bool bOverflow = false;
    if (!ApplyLocalRewardOps(Pawn, Ops, bOverflow))
    {
        return false;
    }
    OutSummary.bAnyOverflow = bOverflow;
    LocalCommittedClearKeys.Add(IdempotencyKey, OutSummary);
    if (bOverflow)
    {
        Pawn->Progress->PushErrorBannerAuthority(TEXT("INFO_REWARD_OVERFLOW"), FString(), EErrorSeverity::Warning);
    }
    return true;
}

bool UU09DungeonWorldSubsystem::FindCheckpointTransform(const FString& AnchorId, FTransform& OutTransform, FString& OutDisplayName) const
{
    if (GetWorld())
    {
        for (TActorIterator<AU08CheckpointActor> It(GetWorld()); It; ++It)
        {
            if (const AU08CheckpointActor* Cp = *It; Cp && Cp->AnchorId == AnchorId)
            {
                OutTransform = Cp->GetRespawnTransform();
                OutDisplayName = Cp->DisplayName;
                return true;
            }
        }
    }
    if (const auto* Def = FU09Catalog::Get().FindAnchor(AnchorId))
    {
        OutTransform = FTransform(FRotator(0.f, Def->FallbackYaw, 0.f), Def->FallbackPosCm);
        OutDisplayName = Def->DisplayName;
        return true;
    }
    OutTransform = FTransform(FRotator::ZeroRotator, FVector(-3600.0, 0.0, 98.15));
    OutDisplayName = TEXT("Sanh Chuan Bi Ham Nguc");
    return false;
}

void UU09DungeonWorldSubsystem::SyncReplicatedState(double Now)
{
    AU09DungeonStateActor* State = GetOrCreateStateActor();
    if (!State) return;

    State->InstanceId = InstanceId;
    State->Mode = DungeonMode;
    State->Stage = Stage;
    State->bBossEncounterActive = bBossEncounterActive;
    State->CurrentAnchorId = CurrentAnchorId;
    State->CurrentAnchorDisplayName = CurrentAnchorDisplayName;
    State->WipeCount = WipeCount;
    State->RevivesCount = RevivesCount;
    State->StartServerSeconds = RunStartSeconds;
    State->WipeResetAtSeconds = WipeResetAtSeconds > 0.0 ? WipeResetAtSeconds : 0.0;
    State->SoloRespawnAtSeconds = SoloRespawnAtSeconds > 0.0 ? SoloRespawnAtSeconds : 0.0;

    if (ActiveRevive.bActive && ActiveRevive.Rescuer.IsValid() && ActiveRevive.Target.IsValid())
    {
        State->ReviveRescuerCharacterId = ResolveCharId(ActiveRevive.Rescuer.Get());
        State->ReviveTargetName = ActiveRevive.Target->U07Identity.bHasPersistenceIdentity && !ActiveRevive.Target->U07Identity.CharacterName.IsEmpty()
            ? ActiveRevive.Target->U07Identity.CharacterName
            : ActiveRevive.Target->GetName();
        State->ReviveEndServerSeconds = ActiveRevive.EndAt;
        State->ReviveDurationSeconds = FU09Catalog::ReviveChannelSeconds;
    }
    else
    {
        State->ReviveRescuerCharacterId.Empty();
        State->ReviveTargetName.Empty();
        State->ReviveEndServerSeconds = 0.0;
    }

    State->Members.Reset();
    for (const auto& W : RegisteredPlayers)
    {
        const AU01Character* P = W.Get();
        if (!P || P->IsActorBeingDestroyed()) continue;
        FU09DungeonMemberRep M;
        M.CharacterId = ResolveCharId(P);
        M.Name = (P->U07Identity.bHasPersistenceIdentity && !P->U07Identity.CharacterName.IsEmpty())
            ? P->U07Identity.CharacterName
            : (P->GetPlayerState() ? P->GetPlayerState()->GetPlayerName() : P->GetName());
        M.Profession = P->Combat ? P->Combat->GetU06Loadout().Profession : 0;
        if (P->Vital)
        {
            const auto V = P->Vital->GetSnapshot();
            M.HP = V.HP;
            M.MaxHP = V.MaxHP;
            M.bDead = V.bDead;
        }
        M.bDisconnected = DisconnectedByCharId.FindRef(M.CharacterId);
        State->Members.Add(MoveTemp(M));
    }
    State->ForceNetUpdate();
}

FString UU09DungeonWorldSubsystem::ResolveCharId(const AU01Character* Pawn) const
{
    if (!Pawn) return FString();
    if (Pawn->U07Identity.bHasPersistenceIdentity && !Pawn->U07Identity.CharacterId.IsEmpty())
        return Pawn->U07Identity.CharacterId;
    return Pawn->NetworkPawnId.IsValid() ? Pawn->NetworkPawnId.ToString() : Pawn->GetName();
}

void UU09DungeonWorldSubsystem::EnsureLocalSnapshotHydrated(AU01Character* Pawn)
{
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress || Pawn->Progress->GetSummary().bHydrated) return;
    if (GetActiveU07BackendForDungeon(GetWorld())) return;

    FU07CharacterSnapshot Snap;
    Snap.CharacterId = ResolveCharId(Pawn);
    Snap.Name = Pawn->GetName();
    Snap.Profession = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Profession : 0;
    Snap.SpecTag = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Spec : 0;
    Snap.Level = 1;
    Snap.XP = 0;
    Snap.SkillPointsUnspent = 0;
    Snap.RespawnMap = TEXT("/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice");
    Snap.RespawnAnchorId = CurrentAnchorId;
    Pawn->Progress->HydrateFromSnapshot(Snap, true, false);
}

bool UU09DungeonWorldSubsystem::ApplyLocalRewardOps(AU01Character* Pawn, const TArray<FU07TransactionOp>& Ops, bool& bOutOverflow)
{
    bOutOverflow = false;
    if (!Pawn || !Pawn->HasAuthority() || !Pawn->Progress) return false;
    EnsureLocalSnapshotHydrated(Pawn);

    FU07CharacterSnapshot Snap = Pawn->Progress->BuildSnapshotFromCurrent();
    for (const FU07TransactionOp& Op : Ops)
    {
        if (Op.Op == TEXT("grant_xp") && Op.Amount > 0)
        {
            Snap.XP += static_cast<int32>(Op.Amount);
            while (Snap.Level < FU08PvECatalog::ClosedTestLevelCap)
            {
                const int32 Need = FU08PvECatalog::XpToNextLevel(Snap.Level);
                if (Need <= 0 || Snap.XP < Need) break;
                Snap.XP -= Need;
                ++Snap.Level;
                ++Snap.SkillPointsUnspent;
            }
            if (Snap.Level >= FU08PvECatalog::ClosedTestLevelCap) Snap.XP = 0;
        }
        else if (Op.Op == TEXT("grant_currency") && Op.Amount > 0)
        {
            const int64 NewBal = Snap.GetGold() + Op.Amount;
            bool bFound = false;
            for (auto& W : Snap.Wallets)
            {
                if (W.CurrencyCode == Op.CurrencyCode) { W.Balance = NewBal; bFound = true; break; }
            }
            if (!bFound) Snap.Wallets.Add({ Op.CurrencyCode, NewBal });
        }
        else if (Op.Op == TEXT("grant_item") && Op.Quantity > 0)
        {
            const FU08ItemDefinition* Def = FU08PvECatalog::Get().FindItem(Op.ItemDefId);
            if (!Def) return false;

            int32 Remaining = Op.Quantity;
            if (Def->MaxStack > 1)
            {
                for (auto& It : Snap.Items)
                {
                    if (It.Container == TEXT("bag") && It.ItemDefId == Op.ItemDefId && It.Quantity < Def->MaxStack)
                    {
                        const int32 Add = FMath::Min(Remaining, Def->MaxStack - It.Quantity);
                        It.Quantity += Add;
                        Remaining -= Add;
                        if (Remaining == 0) break;
                    }
                }
            }
            while (Remaining > 0)
            {
                const int32 StackQty = FMath::Min(Remaining, Def->MaxStack);
                const int32 FreeSlot = FindFreeBagSlot(Snap.Items);
                FU07ItemInstance NewIt;
                NewIt.ItemInstanceId = FString::Printf(TEXT("local-u09-item-%llu"), ++LocalItemSerial);
                NewIt.ItemDefId = Op.ItemDefId;
                NewIt.Quantity = StackQty;
                if (FreeSlot != INDEX_NONE)
                {
                    NewIt.Container = TEXT("bag");
                    NewIt.SlotIndex = FreeSlot;
                    NewIt.bHasSlotIndex = true;
                }
                else
                {
                    NewIt.Container = TEXT("reward_overflow");
                    NewIt.bHasSlotIndex = false;
                    bOutOverflow = true;
                }
                Snap.Items.Add(MoveTemp(NewIt));
                Remaining -= StackQty;
            }
        }
    }

    ++Snap.StateVersion;
    Pawn->Progress->HydrateFromSnapshot(Snap, true, true);
    return true;
}

void UU09DungeonWorldSubsystem::EmitDungeonEvent(const TCHAR* EventName, const TSharedRef<FJsonObject>& Payload) const
{
    Payload->SetStringField(TEXT("event"), EventName);
    Payload->SetNumberField(TEXT("worldSeconds"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    FString Out;
    FJsonSerializer::Serialize(Payload, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
    UE_LOG(LogU09Dungeon, Display, TEXT("U09_DUNGEON_EVENT %s"), *Out);
}
