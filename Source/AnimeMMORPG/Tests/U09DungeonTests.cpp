#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U09/U09Types.h"
#include "U09/U09DungeonActors.h"
#include "U09/U09DungeonBoss.h"
#include "U09/U09DungeonGameMode.h"
#include "U09/U09DungeonWidgets.h"
#include "U09/U09DungeonWorldSubsystem.h"
#include "U08/U08PvEMonster.h"
#include "U08/U08WorldActors.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U06/U06SparringArena.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "AIController.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"
#include "NavigationData.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "UObject/UObjectGlobals.h"

namespace
{
constexpr auto U09BFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

void SpawnDungeonHeadlessFloor(UWorld* World)
{
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(1500., 0., -50.), FRotator::ZeroRotator, P))
    {
        UStaticMeshComponent* C = Floor->GetStaticMeshComponent();
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Floor->SetActorScale3D(FVector(250., 250., 1.));
        C->SetCollisionProfileName(TEXT("BlockAll"));
    }
}

AU01Character* SpawnDungeonHeadlessPlayer(
    UWorld* World,
    const FVector& Loc,
    int32 IdSeed,
    AnimeMMORPG::U06::EProfession Prof,
    const FString& CharId)
{
    using namespace AnimeMMORPG::U06;
    const FTransform X(FRotator::ZeroRotator, Loc);
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
    if (!Pawn) return nullptr;
    Pawn->NetworkPawnId = FGuid(9090, 1, 1, IdSeed);
    Pawn->FinishSpawning(X);
    if (AAIController* AI = World->SpawnActor<AAIController>())
        AI->Possess(Pawn);

    if (Pawn->Combat)
    {
        FString Reason;
        TArray<uint32> Slots = { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u };
        if (Prof == EProfession::CoXa)
            Slots = { 5001u, 5002u, 5003u, 5004u, 5005u, 5006u, 5007u, 5008u };
        Pawn->Combat->HydrateLoadoutFromPersistence(Prof, ESpecTag::Base, Slots, 1, World->GetTimeSeconds(), Reason);
        Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    }
    FU07RepCharacterIdentity Identity;
    Identity.bHasPersistenceIdentity = true;
    Identity.CharacterId = CharId;
    Identity.CharacterName = CharId;
    Pawn->SetU07CharacterIdentity(Identity);
    return Pawn;
}

void TickSeconds(FTestWorldWrapper& Wrapper, double Seconds)
{
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Seconds * 60.0));
    for (int32 I = 0; I < Steps; ++I)
    {
        Wrapper.TickTestWorld(1.f / 60.f);
    }
}

void DealLethalDamage(AU01Character* Target, double At)
{
    if (!Target || !Target->Vital) return;
    AnimeMMORPG::U02::FHitCandidate Hit;
    Hit.Id.Target = Target->Vital->GetLife();
    Hit.RawDamage = Target->Vital->GetSnapshot().MaxHP * 5;
    Hit.TimestampSeconds = At;
    Target->Vital->ApplyResolvedModified(Hit, 1.0, 0.99, 1.0, 0.0, 0.0, nullptr);
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09DungeonMapAuthoringAndGatesTest,
    "AnimeMMORPG.U09.B.DungeonMapAuthoringAndGates",
    U09BFlags)

bool FU09DungeonMapAuthoringAndGatesTest::RunTest(const FString& Parameters)
{
    // 1. Verify authored blockout map asset L_U09_DungeonSlice exists and contains all required actors.
    const FString MapPkgPath = TEXT("/Game/AnimeMMORPG/Maps/L_U09_DungeonSlice");
    TestTrue(TEXT("L_U09_DungeonSlice package exists"), FPackageName::DoesPackageExist(MapPkgPath));

    UPackage* MapPkg = LoadPackage(nullptr, *MapPkgPath, LOAD_None);
    TestNotNull(TEXT("Loaded L_U09_DungeonSlice package"), MapPkg);
    UWorld* MapWorld = MapPkg ? UWorld::FindWorldInPackage(MapPkg) : nullptr;
    TestNotNull(TEXT("Found UWorld in L_U09_DungeonSlice"), MapWorld);
    if (!MapWorld) return false;

    TestEqual(TEXT("DefaultGameMode == AU09DungeonGameMode"),
        MapWorld->GetWorldSettings()->DefaultGameMode.Get(),
        AU09DungeonGameMode::StaticClass());

    TArray<FString> GateIds;
    TArray<FString> AnchorIds;
    int32 SafeZoneCount = 0;
    int32 PlayerStartCount = 0;
    int32 NavBoundsCount = 0;
    int32 NavDataCount = 0;

    if (MapWorld->PersistentLevel)
    {
        for (AActor* A : MapWorld->PersistentLevel->Actors)
        {
            if (!A) continue;
            if (const auto* G = Cast<AU09DungeonGateActor>(A)) GateIds.Add(G->GateId);
            else if (const auto* Cp = Cast<AU08CheckpointActor>(A)) AnchorIds.Add(Cp->AnchorId);
            else if (A->IsA<AU06SafeZoneVolume>()) ++SafeZoneCount;
            else if (A->IsA<APlayerStart>()) ++PlayerStartCount;
            else if (A->IsA<ANavMeshBoundsVolume>()) ++NavBoundsCount;
            else if (A->IsA<ANavigationData>()) ++NavDataCount;
        }
    }

    TestEqual(TEXT("Exactly 3 Dungeon Gates authored"), GateIds.Num(), 3);
    TestTrue(TEXT("Has GATE_1"), GateIds.Contains(TEXT("GATE_1")));
    TestTrue(TEXT("Has GATE_2"), GateIds.Contains(TEXT("GATE_2")));
    TestTrue(TEXT("Has GATE_3"), GateIds.Contains(TEXT("GATE_3")));
    TestTrue(TEXT("Has U09_DUNGEON_START checkpoint"), AnchorIds.Contains(TEXT("U09_DUNGEON_START")));
    TestTrue(TEXT("Has U09_DUNGEON_MID checkpoint"), AnchorIds.Contains(TEXT("U09_DUNGEON_MID")));
    TestTrue(TEXT("Has SafeZone volume"), SafeZoneCount >= 1);
    TestTrue(TEXT("Has PlayerStart"), PlayerStartCount >= 1);
    TestTrue(TEXT("Has NavMeshBoundsVolume"), NavBoundsCount >= 1);
    TestTrue(TEXT("Has baked RecastNavMesh data"), NavDataCount >= 1);

    // 2. Verify Gate progression sequence in headless Game World
    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnDungeonHeadlessFloor(World);

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* G1 = World->SpawnActor<AU09DungeonGateActor>(FVector(-2800., 0., 0.), FRotator::ZeroRotator, SP);
    G1->ConfigureGate(TEXT("GATE_1"), FVector(40., 400., 220.), TEXT("Cong 1"), false);
    auto* G2 = World->SpawnActor<AU09DungeonGateActor>(FVector(-400., 0., 0.), FRotator::ZeroRotator, SP);
    G2->ConfigureGate(TEXT("GATE_2"), FVector(40., 400., 220.), TEXT("Cong 2"), false);
    auto* G3 = World->SpawnActor<AU09DungeonGateActor>(FVector(2000., 0., 0.), FRotator::ZeroRotator, SP);
    G3->ConfigureGate(TEXT("GATE_3"), FVector(40., 400., 220.), TEXT("Cong Boss"), false);

    auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
    TestNotNull(TEXT("UU09DungeonWorldSubsystem present"), Dungeon);
    Dungeon->ConfigureDungeonAuthority(TEXT("inst-gates-01"), EU09DungeonMode::Group4);
    AU01Character* P = SpawnDungeonHeadlessPlayer(World, FVector(-3500., 0., 98.15), 1, AnimeMMORPG::U06::EProfession::KiemVu, TEXT("c-gate-1"));
    Dungeon->RegisterPlayerPawn(P);

    TestFalse(TEXT("GATE_1 initially closed"), G1->bIsOpen);
    TestTrue(TEXT("StartDungeonRunAuthority opens GATE_1"), Dungeon->StartDungeonRunAuthority(World->GetTimeSeconds()));
    TestTrue(TEXT("GATE_1 now open"), G1->bIsOpen);
    TestFalse(TEXT("GATE_2 still closed during Room 1"), G2->bIsOpen);
    TestEqual(TEXT("Stage == Room1_Wave1"), Dungeon->GetStage(), EU09DungeonStage::Room1_Wave1);

    // Clear wave 1 -> wave 2 -> room 2 -> room 3 unlock (copy TArray before killing mutates ActiveRoomMobs)
    auto ClearWave = [&]()
    {
        const TArray<TWeakObjectPtr<AU08PvEMonster>> Mobs = Dungeon->GetActiveRoomMobs();
        for (const auto& W : Mobs)
        {
            if (auto* M = W.Get(); M && M->Vital)
            {
                AnimeMMORPG::U02::FHitCandidate Kill;
                Kill.Id.Target = M->Vital->GetLife();
                Kill.RawDamage = 50000;
                Kill.TimestampSeconds = World->GetTimeSeconds();
                M->Vital->ApplyResolvedModified(Kill, 1.0, 0.99, 1.0, 0.0, 0.0, P);
            }
        }
    };

    ClearWave();
    TickSeconds(Wrapper, 0.1);
    TestEqual(TEXT("Stage advanced to Room1_Wave2"), Dungeon->GetStage(), EU09DungeonStage::Room1_Wave2);

    ClearWave();
    TickSeconds(Wrapper, 0.1);
    TestEqual(TEXT("Stage advanced to Room2_Elite"), Dungeon->GetStage(), EU09DungeonStage::Room2_Elite);
    TestTrue(TEXT("GATE_2 opened"), G2->bIsOpen);

    ClearWave();
    TickSeconds(Wrapper, 0.1);
    TestEqual(TEXT("Stage advanced to Room3_Boss"), Dungeon->GetStage(), EU09DungeonStage::Room3_Boss);
    TestTrue(TEXT("GATE_3 opened before Boss pull"), G3->bIsOpen);
    TestEqual(TEXT("U09_DUNGEON_MID checkpoint unlocked"), Dungeon->GetCurrentAnchorId(), FString(TEXT("U09_DUNGEON_MID")));

    // Entering Boss arena closes GATE_3 & sets boss encounter lock
    P->SetActorLocation(FVector(2300., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    TickSeconds(Wrapper, 0.1);
    TestTrue(TEXT("Boss encounter locked active"), Dungeon->IsBossEncounterActive());
    TestFalse(TEXT("GATE_3 sealed shut during Boss encounter"), G3->bIsOpen);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09BossThreeMechanicsAndBothClassesTest,
    "AnimeMMORPG.U09.B.BossThreeMechanicsAndBothClasses",
    U09BFlags)

bool FU09BossThreeMechanicsAndBothClassesTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;
    using namespace AnimeMMORPG::U09;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnDungeonHeadlessFloor(World);
    TickSeconds(Wrapper, 0.05);

    auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
    auto* ColWorld = World->GetSubsystem<UU02CollisionWorld>();
    ColWorld->FixtureCritRoll = 0.99; // Deterministic non-crit rolls

    Dungeon->ConfigureDungeonAuthority(TEXT("inst-boss-mech-01"), EU09DungeonMode::Group4);
    Dungeon->ForceStageForTestAuthority(EU09DungeonStage::Room3_Boss, World->GetTimeSeconds());
    Dungeon->SetBossEncounterActiveAuthority(true, World->GetTimeSeconds());

    AU09DungeonBoss* Boss = Dungeon->GetActiveBoss();
    TestNotNull(TEXT("Spawned AU09DungeonBoss"), Boss);
    if (!Boss) return false;
    TestEqual(TEXT("Group4 Boss MaxHP == 18000"), Boss->Vital->GetSnapshot().MaxHP, 18000);
    TestEqual(TEXT("Boss StaggerMax == 1000"), Boss->StaggerMax, 1000);

    // Spawn Safe-Ring KV (600 cm from Boss at 4200,0 -> 3600,0), Inner-Danger CX (250 cm -> 3950,0), Guarded Outer KV (950 cm -> 3250,0)
    AU01Character* SafeKV   = SpawnDungeonHeadlessPlayer(World, FVector(3600., 0., 98.15), 11, EProfession::KiemVu, TEXT("kv-safe"));
    AU01Character* InnerCX  = SpawnDungeonHeadlessPlayer(World, FVector(3950., 0., 98.15), 12, EProfession::CoXa,   TEXT("cx-inner"));
    AU01Character* OuterKV  = SpawnDungeonHeadlessPlayer(World, FVector(3250., 0., 98.15), 13, EProfession::KiemVu, TEXT("kv-outer-guard"));
    Dungeon->RegisterPlayerPawn(SafeKV);
    Dungeon->RegisterPlayerPawn(InnerCX);
    Dungeon->RegisterPlayerPawn(OuterKV);
    TickSeconds(Wrapper, 0.05);

    // OuterKV holds Guard facing Boss (aim yaw = 0)
    OuterKV->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::Guard, 1, World->GetTimeSeconds(), 0.);

    // 1. Mechanic 8003 DualRingShockwave: Safe ring [450..800] takes 0, Inner <450 takes 240, Outer Guarded >800 takes 240 (unblockable!)
    TestTrue(TEXT("Trigger 8003 DualRingShockwave"), Boss->TriggerMechanicForTestAuthority(BossSkillCode::DualRingShockwave, World->GetTimeSeconds()));
    TickSeconds(Wrapper, 2.45);
    TestEqual(TEXT("DualRingShockwave resolved once"), Boss->DualRingResolvedCount, 1);
    TestEqual(TEXT("Safe Ring KiemVu took 0 damage"), SafeKV->Vital->GetSnapshot().HP, 1000);
    TestEqual(TEXT("Inner Danger CoXa took 240 damage"), InnerCX->Vital->GetSnapshot().HP, 1000 - 240);
    TestEqual(TEXT("Outer Guarded KiemVu bypassed Guard and took 240"), OuterKV->Vital->GetSnapshot().HP, 1000 - 240);

    OuterKV->Combat->SubmitCombatIntent(AnimeMMORPG::U03::ECommand::GuardRelease, 2, World->GetTimeSeconds(), 0.);
    TickSeconds(Wrapper, 0.05);

    // 2. Mechanic 8004 CoreOverload: KV PhaThe (350 stagger) + CX BanThuong + combined skills break 1000 stagger -> Exposed +25%
    SafeKV->SetActorLocation(FVector(4040., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    OuterKV->SetActorLocation(FVector(4040., 80., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    InnerCX->SetActorLocation(FVector(3800., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    TickSeconds(Wrapper, 0.05);

    TestTrue(TEXT("Trigger 8004 CoreOverload"), Boss->TriggerMechanicForTestAuthority(BossSkillCode::CoreOverload, World->GetTimeSeconds()));
    TestTrue(TEXT("Boss stagger window active"), Boss->IsStaggerWindowActive());
    TestEqual(TEXT("Boss stagger reset to 1000"), Boss->StaggerCurrent, 1000);

    // Both KiemVu & CoXa contribute to break the 1000 Stagger bar cleanly within 3.5s
    uint64 KvSeq = 10;
    uint64 OuterKvSeq = 10;
    uint64 CxSeq = 10;
    SafeKV->Combat->SubmitSkillSlotIntent(1, ++KvSeq, World->GetTimeSeconds(), 0., 0.); // 4002 PhaThe (-350)
    TickSeconds(Wrapper, 0.45);
    TestTrue(TEXT("KV PhaThe reduced Boss stagger by >= 350"), Boss->StaggerCurrent <= 650);

    const int32 StaggerBeforeCX = Boss->StaggerCurrent;
    InnerCX->Combat->SubmitAttackWithPitchIntent(++CxSeq, World->GetTimeSeconds(), 0., 0.); // 5000 BanThuong (-55)
    TickSeconds(Wrapper, 0.45);
    TestTrue(TEXT("CoXa shot reduced Boss stagger"), Boss->StaggerCurrent < StaggerBeforeCX);

    OuterKV->Combat->SubmitSkillSlotIntent(1, ++OuterKvSeq, World->GetTimeSeconds(), 0., 0.); // 4002 PhaThe (-350)
    SafeKV->Combat->SubmitSkillSlotIntent(0, ++KvSeq, World->GetTimeSeconds(), 0., 0.);      // 4001 HuTram (-100)
    InnerCX->Combat->SubmitSkillSlotIntent(0, ++CxSeq, World->GetTimeSeconds(), 0., 0.);     // 5001 XuyenGiap (-125)
    TickSeconds(Wrapper, 0.90);
    InnerCX->Combat->SubmitSkillSlotIntent(1, ++CxSeq, World->GetTimeSeconds(), 0., 0.);     // 5002 LienXa (-135)
    TickSeconds(Wrapper, 0.90);

    TestFalse(TEXT("Stagger broken before 3.5s burst"), Boss->IsStaggerWindowActive());
    TestEqual(TEXT("Overload burst prevented (0 bursts)"), Boss->OverloadBurstsCount, 0);
    TestEqual(TEXT("OverloadsBrokenCount == 1"), Boss->OverloadsBrokenCount, 1);
    TestTrue(TEXT("Boss is Exposed (+25% damage taken)"), Boss->IsExposedAt(World->GetTimeSeconds()));

    // Verify +25% Exposed damage multiplier in UU02CollisionWorld::ResolveHit!
    const int32 HpBeforeExposedHit = Boss->Vital->GetSnapshot().HP;
    SafeKV->Combat->SubmitAttackIntent(++KvSeq, World->GetTimeSeconds(), 0.);
    TickSeconds(Wrapper, 0.45);
    const int32 ExposedHitDmg = HpBeforeExposedHit - Boss->Vital->GetSnapshot().HP;
    // Normal Attack1 base raw = 60 -> Exposed (+25%) = 75!
    TestEqual(TEXT("Exposed Boss took +25% bonus damage (60 -> 75)"), ExposedHitDmg, 75);

    // 3. Mechanic 8005/8006 TargetLockBurst: spawns 2 cores (800 HP each); destroying both stuns Boss 2.0s & cancels burst
    TestTrue(TEXT("Trigger 8005 TargetLockBurst"), Boss->TriggerMechanicForTestAuthority(BossSkillCode::TargetLockBurst, World->GetTimeSeconds()));
    TickSeconds(Wrapper, 1.0);
    TestEqual(TEXT("2 Resonance Cores spawned in Group4"), Boss->ActiveCoreCount, 2);

    // Destroy both Cores cleanly via KV/CX damage
    for (const auto& WeakCore : Dungeon->GetResonanceCores())
    {
        if (AU09DungeonCoreActor* Core = WeakCore.Get(); Core && Core->Vital)
        {
            TestEqual(TEXT("Core MaxHP == 800 in Group4"), Core->Vital->GetSnapshot().MaxHP, 800);
            AnimeMMORPG::U02::FHitCandidate KillCore;
            KillCore.Id.Target = Core->Vital->GetLife();
            KillCore.RawDamage = 1000;
            KillCore.TimestampSeconds = World->GetTimeSeconds();
            Core->Vital->ApplyResolvedModified(KillCore, 1.0, 0.99, 1.0, 0.0, 0.0, SafeKV);
        }
    }
    TickSeconds(Wrapper, 0.15);
    TestEqual(TEXT("CorePhasesBrokenCount == 1"), Boss->CorePhasesBrokenCount, 1);
    TestEqual(TEXT("ActiveCoreCount cleared to 0"), Boss->ActiveCoreCount, 0);
    TestTrue(TEXT("Boss scripted Stun active for 2.0s"), Boss->IsScriptedStunnedAt(World->GetTimeSeconds()));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09Revive5sInterruptAndBossLockTest,
    "AnimeMMORPG.U09.B.Revive5sInterruptAndBossLock",
    U09BFlags)

bool FU09Revive5sInterruptAndBossLockTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnDungeonHeadlessFloor(World);
    TickSeconds(Wrapper, 0.05);

    auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
    Dungeon->ConfigureDungeonAuthority(TEXT("inst-revive-01"), EU09DungeonMode::Group4);
    Dungeon->ForceStageForTestAuthority(EU09DungeonStage::Staging, World->GetTimeSeconds());

    AU01Character* Rescuer = SpawnDungeonHeadlessPlayer(World, FVector(-3200., 0., 98.15), 21, EProfession::KiemVu, TEXT("c-rescuer"));
    AU01Character* Downed  = SpawnDungeonHeadlessPlayer(World, FVector(-3050., 0., 98.15), 22, EProfession::CoXa,   TEXT("c-downed"));
    Dungeon->RegisterPlayerPawn(Rescuer);
    Dungeon->RegisterPlayerPawn(Downed);
    TickSeconds(Wrapper, 0.05);

    // 1. Down teammate
    DealLethalDamage(Downed, World->GetTimeSeconds());
    TestTrue(TEXT("Teammate downed"), Downed->Vital->GetSnapshot().bDead);

    // 2. Start revive [G] -> interrupt via positive damage -> ERR_REVIVE_INTERRUPTED
    Rescuer->Progress->RequestInteract();
    TestTrue(TEXT("Revive channel started"), Dungeon->IsReviveActiveFor(Rescuer));
    TickSeconds(Wrapper, 1.5);

    AnimeMMORPG::U02::FHitCandidate HitRescuer;
    HitRescuer.Id.Target = Rescuer->Vital->GetLife();
    HitRescuer.RawDamage = 20;
    HitRescuer.TimestampSeconds = World->GetTimeSeconds();
    Rescuer->Vital->ApplyResolvedModified(HitRescuer, 1.0, 0.99, 1.0, 0.0, 0.0, nullptr);
    TickSeconds(Wrapper, 0.05);

    TestFalse(TEXT("Revive cancelled by positive damage"), Dungeon->IsReviveActiveFor(Rescuer));
    TestEqual(TEXT("Damage interrupt emitted ERR_REVIVE_INTERRUPTED"),
        Rescuer->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_REVIVE_INTERRUPTED")));
    TestTrue(TEXT("Downed teammate remains dead"), Downed->Vital->GetSnapshot().bDead);

    // 3. Start revive again -> interrupt via movement > 20cm -> ERR_REVIVE_INTERRUPTED
    Rescuer->Progress->RequestInteract();
    TestTrue(TEXT("Revive channel restarted"), Dungeon->IsReviveActiveFor(Rescuer));
    TickSeconds(Wrapper, 0.5);
    Rescuer->SetActorLocation(FVector(-3300., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    TickSeconds(Wrapper, 0.05);

    TestFalse(TEXT("Revive cancelled by movement"), Dungeon->IsReviveActiveFor(Rescuer));
    TestEqual(TEXT("Move interrupt emitted ERR_REVIVE_INTERRUPTED"),
        Rescuer->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_REVIVE_INTERRUPTED")));

    // 4. Move back within 250cm, hold steady for 5.0s -> revives in-place at exact 30% MaxHP
    Rescuer->SetActorLocation(FVector(-3200., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    Rescuer->Progress->RequestInteract();
    TestTrue(TEXT("Revive channel active before 5s"), Dungeon->IsReviveActiveFor(Rescuer));
    TickSeconds(Wrapper, 4.0);
    TestTrue(TEXT("Still dead before 5.0s elapsed"), Downed->Vital->GetSnapshot().bDead);
    TickSeconds(Wrapper, 1.2);

    TestFalse(TEXT("Revive completed -> teammate alive"), Downed->Vital->GetSnapshot().bDead);
    TestEqual(TEXT("Revived teammate has exact 30% MaxHP (300/1000)"), Downed->Vital->GetSnapshot().HP, 300);
    TestEqual(TEXT("RevivesCount == 1"), Dungeon->GetRevivesCount(), 1);
    TestTrue(TEXT("Revived in-place near original downed pos"),
        FVector::Dist2D(Downed->GetActorLocation(), FVector(-3050., 0., 98.15)) <= 30.0);

    // 5. Boss lock forbids revive with ERR_REVIVE_BOSS_LOCKED
    DealLethalDamage(Downed, World->GetTimeSeconds());
    Dungeon->SetBossEncounterActiveAuthority(true, World->GetTimeSeconds());
    Rescuer->Progress->RequestInteract();
    TestFalse(TEXT("Revive refused during Boss encounter"), Dungeon->IsReviveActiveFor(Rescuer));
    TestEqual(TEXT("Boss lock banner ERR_REVIVE_BOSS_LOCKED"),
        Rescuer->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_REVIVE_BOSS_LOCKED")));
    TestTrue(TEXT("Teammate remains dead while boss-locked"), Downed->Vital->GetSnapshot().bDead);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09WipeResetCleanAndIdempotentClearTest,
    "AnimeMMORPG.U09.B.WipeResetCleanAndIdempotentClear",
    U09BFlags)

bool FU09WipeResetCleanAndIdempotentClearTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnDungeonHeadlessFloor(World);
    TickSeconds(Wrapper, 0.05);

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Gate3 = World->SpawnActor<AU09DungeonGateActor>(FVector(2000., 0., 0.), FRotator::ZeroRotator, SP);
    Gate3->ConfigureGate(TEXT("GATE_3"), FVector(40., 400., 220.), TEXT("Cong Boss"), false);
    auto* MidCp = World->SpawnActor<AU08CheckpointActor>(FVector(1700., 0., 0.), FRotator::ZeroRotator, SP);
    MidCp->ConfigureCheckpoint(TEXT("U09_DUNGEON_MID"), TEXT("Tien Sanh Truoc Phong Boss"), false);

    auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
    Dungeon->ConfigureDungeonAuthority(TEXT("inst-wipe-idemp-01"), EU09DungeonMode::Group4);
    Dungeon->ForceStageForTestAuthority(EU09DungeonStage::Room3_Boss, World->GetTimeSeconds());
    Dungeon->EnterBossRoomAuthority(World->GetTimeSeconds());

    AU01Character* PA = SpawnDungeonHeadlessPlayer(World, FVector(3800., -100., 98.15), 31, EProfession::KiemVu, TEXT("c-wipe-a"));
    AU01Character* PB = SpawnDungeonHeadlessPlayer(World, FVector(3800., +100., 98.15), 32, EProfession::CoXa,   TEXT("c-wipe-b"));
    Dungeon->RegisterPlayerPawn(PA);
    Dungeon->RegisterPlayerPawn(PB);

    // Fill PlayerA bag to 80/80 slots!
    FU07CharacterSnapshot SnapA = PA->Progress->BuildSnapshotFromCurrent();
    SnapA.Items.Empty();
    for (int32 Slot = 0; Slot < 80; ++Slot)
    {
        FU07ItemInstance It;
        It.ItemInstanceId = FString::Printf(TEXT("fill-%d"), Slot);
        It.ItemDefId = TEXT("EQ_HEAD_01");
        It.Container = TEXT("bag");
        It.SlotIndex = Slot;
        It.bHasSlotIndex = true;
        It.Quantity = 1;
        SnapA.Items.Add(It);
    }
    PA->Progress->HydrateFromSnapshot(SnapA, true, false);
    TestEqual(TEXT("PlayerA bag full 80/80"), PA->Progress->CountItemsInContainer(TEXT("bag")), 80);

    // Damage Boss down below 18000 before wipe
    AU09DungeonBoss* Boss = Dungeon->GetActiveBoss();
    TestNotNull(TEXT("Boss active"), Boss);
    if (!Boss) return false;
    {
        AnimeMMORPG::U02::FHitCandidate HitBoss;
        HitBoss.Id.Target = Boss->Vital->GetLife();
        HitBoss.RawDamage = 3500;
        HitBoss.TimestampSeconds = World->GetTimeSeconds();
        Boss->Vital->ApplyResolvedModified(HitBoss, 1.0, 0.99, 1.0, 0.0, 0.0, PA);
    }
    TestTrue(TEXT("Boss damaged before wipe"), Boss->Vital->GetSnapshot().HP < 18000);
    TestFalse(TEXT("GATE_3 sealed during boss fight"), Gate3->bIsOpen);

    // 1. Both players die -> wipe triggers clean reset after 3.0s
    DealLethalDamage(PA, World->GetTimeSeconds());
    DealLethalDamage(PB, World->GetTimeSeconds());
    TickSeconds(Wrapper, 3.25);

    TestEqual(TEXT("WipeCount == 1"), Dungeon->GetWipeCount(), 1);
    TestFalse(TEXT("Boss encounter lock cleared after wipe"), Dungeon->IsBossEncounterActive());
    TestTrue(TEXT("GATE_3 reopened after wipe"), Gate3->bIsOpen);
    TestEqual(TEXT("Boss reset to 100% HP (18000)"), Boss->Vital->GetSnapshot().HP, 18000);
    TestFalse(TEXT("PA revived 100% HP"), PA->Vital->GetSnapshot().bDead);
    TestEqual(TEXT("PA full HP restored"), PA->Vital->GetSnapshot().HP, PA->Vital->GetSnapshot().MaxHP);
    TestFalse(TEXT("PB revived 100% HP"), PB->Vital->GetSnapshot().bDead);
    TestTrue(TEXT("Players respawned at Mid Checkpoint (1700, 0)"),
        FVector::Dist2D(PA->GetActorLocation(), FVector(1700., 0., 98.15)) <= 300.0);

    // 2. Re-enter and defeat Boss -> personal rewards granted exactly once; PA's full 80/80 bag overflows safely!
    Dungeon->EnterBossRoomAuthority(World->GetTimeSeconds());
    DealLethalDamage(Boss, World->GetTimeSeconds());
    TickSeconds(Wrapper, 0.15);

    TestEqual(TEXT("Stage == Cleared"), Dungeon->GetStage(), EU09DungeonStage::Cleared);
    TestFalse(TEXT("Boss fight ended"), Dungeon->IsBossEncounterActive());

    // Group4 reward = 600 XP (Lv1=100->Lv2 + Lv2=200->Lv3 + Lv3 300/400) + 250 Gold + 2 items
    TestEqual(TEXT("PA Gold == 250"), PA->Progress->GetSummary().GoldBalance, int64(250));
    TestEqual(TEXT("PB Gold == 250"), PB->Progress->GetSummary().GoldBalance, int64(250));
    TestEqual(TEXT("PA Level == 3 after 600 XP"), PA->Progress->GetSummary().Level, 3);
    TestEqual(TEXT("PA bag remained 80/80"), PA->Progress->CountItemsInContainer(TEXT("bag")), 80);
    TestEqual(TEXT("PA received 2 reward items safely into reward_overflow"),
        PA->Progress->CountItemsInContainer(TEXT("reward_overflow")), 2);
    TestEqual(TEXT("PB received 2 reward items in bag"),
        PB->Progress->CountItemsInContainer(TEXT("bag")), 2);

    // 3. Replay check with exact same dungeon clear idempotency key -> 0 duplicate grants!
    bool bReplay = false;
    FU09DungeonResultSummary ReplaySum;
    TestTrue(TEXT("Duplicate reward call returns cleanly"),
        Dungeon->TryGrantClearRewardForPawnAuthority(PA, 0, bReplay, ReplaySum));
    TestTrue(TEXT("Detected idempotent replay == true"), bReplay);
    TestEqual(TEXT("PA Gold unchanged after replay (250)"), PA->Progress->GetSummary().GoldBalance, int64(250));
    TestEqual(TEXT("PA reward_overflow unchanged after replay (2)"),
        PA->Progress->CountItemsInContainer(TEXT("reward_overflow")), 2);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09StorySoloScalingAndLowerRewardTest,
    "AnimeMMORPG.U09.B.StorySoloScalingAndLowerReward",
    U09BFlags)

bool FU09StorySoloScalingAndLowerRewardTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;
    using namespace AnimeMMORPG::U09;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnDungeonHeadlessFloor(World);
    TickSeconds(Wrapper, 0.05);

    auto* Dungeon = World->GetSubsystem<UU09DungeonWorldSubsystem>();
    Dungeon->ConfigureDungeonAuthority(TEXT("inst-story-solo-01"), EU09DungeonMode::StorySolo);

    // Spawn PC with ULocalPlayer so we can also test UU09DungeonResultWidget UI creation
    AU01PlayerController* PC = World->SpawnActor<AU01PlayerController>();
    const FTransform PX(FRotator::ZeroRotator, FVector(-3500., 0., 98.15));
    AU01Character* Solo = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), PX);
    Solo->NetworkPawnId = FGuid(9095, 1, 1, 1);
    Solo->FinishSpawning(PX);
    PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));
    PC->Possess(Solo);
    {
        FString Reason;
        Solo->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::Base,
            { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u }, 1, World->GetTimeSeconds(), Reason);
        Solo->Combat->SetRuleSetAuthority(ERuleSet::PvE);
        FU07RepCharacterIdentity Id;
        Id.bHasPersistenceIdentity = true;
        Id.CharacterId = TEXT("c-story-solo");
        Id.CharacterName = TEXT("SoloHero");
        Solo->SetU07CharacterIdentity(Id);
    }
    Dungeon->RegisterPlayerPawn(Solo);

    // 1. Check Room 1 Wave 1 mob scaling in StorySolo (Melee 600 * 0.35 = 210 HP, Attack = 0.65)
    Dungeon->StartDungeonRunAuthority(World->GetTimeSeconds());
    TestEqual(TEXT("StorySolo Room1 Wave1 has 2 mobs"), Dungeon->GetActiveRoomMobs().Num(), 2);
    const AU08PvEMonster* FirstMob = Dungeon->GetActiveRoomMobs()[0].Get();
    TestNotNull(TEXT("First Room 1 mob exists"), FirstMob);
    if (FirstMob && FirstMob->Vital)
    {
        TestEqual(TEXT("StorySolo Melee HP == 210 (0.35x)"), FirstMob->Vital->GetSnapshot().MaxHP, 210);
        TestEqual(TEXT("StorySolo DamageScale == 0.65"), FirstMob->Vital->GetAttackFactor(), 0.65, 1e-6);
    }

    // 2. Check Boss scaling in StorySolo: HP = 6300, Attack = 0.65, Stagger = 400, Resonance Cores = 1 (300 HP)
    Solo->SetActorLocation(FVector(3800., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    TickSeconds(Wrapper, 0.05);
    Dungeon->ForceStageForTestAuthority(EU09DungeonStage::Room3_Boss, World->GetTimeSeconds());
    Dungeon->EnterBossRoomAuthority(World->GetTimeSeconds());
    AU09DungeonBoss* Boss = Dungeon->GetActiveBoss();
    TestNotNull(TEXT("StorySolo Boss exists"), Boss);
    if (!Boss) return false;
    TestEqual(TEXT("StorySolo Boss MaxHP == 6300"), Boss->Vital->GetSnapshot().MaxHP, 6300);
    TestEqual(TEXT("StorySolo Boss DamageScale == 0.65"), Boss->Vital->GetAttackFactor(), 0.65, 1e-6);
    TestEqual(TEXT("StorySolo Boss StaggerMax == 400"), Boss->StaggerMax, 400);

    TestTrue(TEXT("Trigger 8005 TargetLockBurst in StorySolo"), Boss->TriggerMechanicForTestAuthority(BossSkillCode::TargetLockBurst, World->GetTimeSeconds()));
    TickSeconds(Wrapper, 1.0);
    TestEqual(TEXT("StorySolo spawns exactly 1 Resonance Core"), Boss->ActiveCoreCount, 1);
    if (Dungeon->GetResonanceCores().Num() == 1 && Dungeon->GetResonanceCores()[0].IsValid())
    {
        TestEqual(TEXT("StorySolo Core MaxHP == 300"), Dungeon->GetResonanceCores()[0]->Vital->GetSnapshot().MaxHP, 300);
    }

    // 3. Defeating Solo player triggers 5s Checkpoint reset (StorySolo mode)
    DealLethalDamage(Solo, World->GetTimeSeconds());
    TestTrue(TEXT("Solo player dead"), Solo->Vital->GetSnapshot().bDead);
    TestTrue(TEXT("Solo awaiting 5s respawn"), Solo->Progress->GetRespawnState().bAwaitingRespawn);
    TickSeconds(Wrapper, 5.25);
    TestFalse(TEXT("Solo player auto-respawned at Checkpoint after 5s"), Solo->Vital->GetSnapshot().bDead);
    TestEqual(TEXT("Boss reset clean to 6300 HP"), Boss->Vital->GetSnapshot().HP, 6300);

    // 4. Clear StorySolo Boss -> lower reward (300 XP, 120 Gold, 1 Core material, 0 rare Group4 equipment)
    Solo->SetActorLocation(FVector(3800., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    Dungeon->EnterBossRoomAuthority(World->GetTimeSeconds());
    DealLethalDamage(Boss, World->GetTimeSeconds());
    TickSeconds(Wrapper, 0.15);

    TestEqual(TEXT("StorySolo Gold == 120 (< 250 Group4)"), Solo->Progress->GetSummary().GoldBalance, int64(120));
    TestEqual(TEXT("StorySolo Level == 2 with 200/250 XP (300 XP total)"), Solo->Progress->GetSummary().Level, 2);
    TestEqual(TEXT("StorySolo XP == 200"), Solo->Progress->GetSummary().XP, 200);
    TestEqual(TEXT("StorySolo granted exactly 1 item stack in bag"), Solo->Progress->CountItemsInContainer(TEXT("bag")), 1);
    bool bHasRareEquip = false;
    for (const auto& It : Solo->Progress->GetItems())
    {
        if (It.ItemDefId.StartsWith(TEXT("WPN_")) || It.ItemDefId.StartsWith(TEXT("EQ_U09_")))
            bHasRareEquip = true;
    }
    TestFalse(TEXT("StorySolo does NOT grant Group4 rare equipment"), bHasRareEquip);

    // 5. Verify pure C++ UU09DungeonResultWidget renders clear summary cleanly
    UU09DungeonResultWidget* ResultWidget = CreateWidget<UU09DungeonResultWidget>(PC, UU09DungeonResultWidget::StaticClass());
    TestNotNull(TEXT("Created UU09DungeonResultWidget"), ResultWidget);
    if (ResultWidget)
    {
        ResultWidget->TakeWidget();
        ResultWidget->RefreshUI();
        const FString Text = ResultWidget->GetSummaryText();
        TestTrue(TEXT("Result widget shows StorySolo mode"), Text.Contains(TEXT("Ban Cot Truyen 1 Nguoi")));
        TestTrue(TEXT("Result widget shows +300 XP"), Text.Contains(TEXT("+300 XP")));
        TestTrue(TEXT("Result widget shows +120 Vang"), Text.Contains(TEXT("+120 Vang")));
        TestTrue(TEXT("Result widget shows MAT_DUNGEON_CORE_01"), Text.Contains(TEXT("MAT_DUNGEON_CORE_01")));
    }

    return true;
}

#endif
