#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U08/U08PvETypes.h"
#include "U08/U08PvEMonster.h"
#include "U08/U08WorldActors.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08PvEGameMode.h"
#include "U06/U06SparringArena.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02CollisionWorld.h"
#include "AIController.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"

namespace
{
constexpr auto U08BFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

void SpawnHeadlessFloor(UWorld* World)
{
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(3000., 0., -50.), FRotator::ZeroRotator, P))
    {
        UStaticMeshComponent* C = Floor->GetStaticMeshComponent();
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Floor->SetActorScale3D(FVector(250., 250., 1.));
        C->SetCollisionProfileName(TEXT("BlockAll"));
    }
}

AU01Character* SpawnHeadlessPlayer(UWorld* World, const FVector& Loc, int32 IdSeed)
{
    const FTransform X(FRotator::ZeroRotator, Loc);
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
    if (!Pawn) return nullptr;
    Pawn->NetworkPawnId = FGuid(8082, 1, 1, IdSeed);
    Pawn->FinishSpawning(X);
    if (AAIController* AI = World->SpawnActor<AAIController>())
        AI->Possess(Pawn);
    if (Pawn->Combat)
    {
        FString Reason;
        Pawn->Combat->HydrateLoadoutFromPersistence(
            AnimeMMORPG::U06::EProfession::KiemVu,
            AnimeMMORPG::U06::ESpecTag::Base,
            { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u },
            1,
            World->GetTimeSeconds(),
            Reason);
        Pawn->Combat->SetRuleSetAuthority(AnimeMMORPG::U06::ERuleSet::PvE);
    }
    return Pawn;
}

AU08PvEMonster* SpawnHeadlessMonster(UWorld* World, const FString& Archetype, const FString& SpawnId, const FVector& Loc, int32 IdSeed)
{
    const FTransform X(FRotator(0., 180., 0.), Loc);
    AU08PvEMonster* Mob = World->SpawnActorDeferred<AU08PvEMonster>(AU08PvEMonster::StaticClass(), X);
    if (!Mob) return nullptr;
    Mob->ArchetypeId = Archetype;
    Mob->MobSpawnId = SpawnId;
    Mob->NetworkPawnId = FGuid(8083, 1, 1, IdSeed);
    Mob->FinishSpawning(X);
    if (!Mob->GetController())
    {
        if (AAIController* AI = World->SpawnActor<AAIController>())
            AI->Possess(Mob);
    }
    return Mob;
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08FourMonsterArchetypesAndSkillsTest,
    "AnimeMMORPG.U08.B.FourMonsterArchetypesAndSkills",
    U08BFlags)

bool FU08FourMonsterArchetypesAndSkillsTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U08;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnHeadlessFloor(World);
    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    AU08PvEMonster* Melee  = SpawnHeadlessMonster(World, TEXT("U08_MELEE"),  TEXT("T_MELEE"),  FVector(1000., 0., 98.15), 1);
    AU08PvEMonster* Ranged = SpawnHeadlessMonster(World, TEXT("U08_RANGED"), TEXT("T_RANGED"), FVector(2000., 500., 98.15), 2);
    AU08PvEMonster* Mobile = SpawnHeadlessMonster(World, TEXT("U08_MOBILE"), TEXT("T_MOBILE"), FVector(3000., -500., 98.15), 3);
    AU08PvEMonster* Elite  = SpawnHeadlessMonster(World, TEXT("U08_ELITE"),  TEXT("T_ELITE"),  FVector(4500., 0., 98.15), 4);
    AU01Character* PlayerA = SpawnHeadlessPlayer(World, FVector(-2000., 0., 98.15), 10);
    AU01Character* PlayerB = SpawnHeadlessPlayer(World, FVector(-2200., 0., 98.15), 11);

    TestNotNull(TEXT("Melee spawned"), Melee);
    TestNotNull(TEXT("Ranged spawned"), Ranged);
    TestNotNull(TEXT("Mobile spawned"), Mobile);
    TestNotNull(TEXT("Elite spawned"), Elite);
    if (!Melee || !Ranged || !Mobile || !Elite || !PlayerA || !PlayerB) return false;

    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    // Exact archetype MaxHP & movement speeds
    TestEqual(TEXT("Melee MaxHP == 600"), Melee->Vital->GetSnapshot().MaxHP, 600);
    TestEqual(TEXT("Ranged MaxHP == 450"), Ranged->Vital->GetSnapshot().MaxHP, 450);
    TestEqual(TEXT("Mobile MaxHP == 520"), Mobile->Vital->GetSnapshot().MaxHP, 520);
    TestEqual(TEXT("Elite MaxHP == 2200"), Elite->Vital->GetSnapshot().MaxHP, 2200);
    TestEqual(TEXT("Melee speed == 300"), double(Melee->GetU01Movement()->GetMaxSpeed()), 300.0, 1.0);
    TestEqual(TEXT("Ranged speed == 280"), double(Ranged->GetU01Movement()->GetMaxSpeed()), 280.0, 1.0);
    TestEqual(TEXT("Mobile speed == 450"), double(Mobile->GetU01Movement()->GetMaxSpeed()), 450.0, 1.0);
    TestEqual(TEXT("Elite speed == 350"), double(Elite->GetU01Movement()->GetMaxSpeed()), 350.0, 1.0);

    // Strict PvE-only combat gating: Player vs Monster OK; Player vs Player & Monster vs Monster strictly FALSE.
    TestTrue(TEXT("Player can damage Monster"), UU08PvEWorldSubsystem::CanDamage(PlayerA, Melee));
    TestTrue(TEXT("Monster can damage Player"), UU08PvEWorldSubsystem::CanDamage(Melee, PlayerA));
    TestFalse(TEXT("PlayerA cannot damage PlayerB on PvE slice"), UU08PvEWorldSubsystem::CanDamage(PlayerA, PlayerB));
    TestFalse(TEXT("Monster cannot damage Monster"), UU08PvEWorldSubsystem::CanDamage(Melee, Ranged));

    // Elite Grab/Launch immunity mask
    const uint8 EliteMask = FU08MonsterSkillCatalog::ImmuneHardCCMaskForArchetype(TEXT("U08_ELITE"));
    TestTrue(TEXT("Elite immune to Grab"), (EliteMask & (1u << uint8(AnimeMMORPG::U03::EHardCC::Grab))) != 0);
    TestTrue(TEXT("Elite immune to Launch"), (EliteMask & (1u << uint8(AnimeMMORPG::U03::EHardCC::Launch))) != 0);
    TestFalse(TEXT("Elite NOT immune to Stun"), (EliteMask & (1u << uint8(AnimeMMORPG::U03::EHardCC::Stun))) != 0);

    // Trigger Ranged skill 7002 and verify real projectile entity spawns in UU02CollisionWorld
    auto* ColWorld = World->GetSubsystem<UU02CollisionWorld>();
    TestNotNull(TEXT("CollisionWorld exists"), ColWorld);
    const double Now0 = World->GetTimeSeconds();
    Ranged->Combat->SubmitMonsterSkillIntent(0, 1, Now0, 180., 0.);
    TestEqual(TEXT("Ranged active skill == 7002"), Ranged->Combat->GetU06ResourceState().ActiveSkillCode, MonsterSkillCode::RangedShot);
    bool bSawProjectile = false;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Wrapper.TickTestWorld(1.f / 60.f);
        if (!ColWorld->GetEntityWorld().GetEntities().IsEmpty())
        {
            bSawProjectile = true;
            break;
        }
    }
    TestTrue(TEXT("Ranged shot spawned real FCombatEntityWorld projectile"), bSawProjectile);

    // Trigger Elite unblockable Shockwave (slot 1 = 7006)
    Elite->Combat->SubmitMonsterSkillIntent(1, 1, World->GetTimeSeconds(), 180., 0.);
    TestEqual(TEXT("Elite active skill == 7006"), Elite->Combat->GetU06ResourceState().ActiveSkillCode, MonsterSkillCode::EliteShockwave);
    TestTrue(TEXT("Elite shockwave marked unblockable"), Elite->Combat->GetU06ResourceState().bActiveUnblockable);

    // Trigger Mobile DashStrike (slot 0 = 7003) and verify authority motion schedule
    Mobile->Combat->SubmitMonsterSkillIntent(0, 1, World->GetTimeSeconds(), 180., 0.);
    TestEqual(TEXT("Mobile active skill == 7003"), Mobile->Combat->GetU06ResourceState().ActiveSkillCode, MonsterSkillCode::MobileDashStrike);
    TestTrue(TEXT("Mobile dash scheduled authority motion"), Mobile->Combat->GetU06ResourceState().SkillMotionEnd > World->GetTimeSeconds());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08AILeashResetAndSafeZoneProtectionTest,
    "AnimeMMORPG.U08.B.AILeashResetAndSafeZoneProtection",
    U08BFlags)

bool FU08AILeashResetAndSafeZoneProtectionTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U03;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnHeadlessFloor(World);
    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AU06SafeZoneVolume* SafeZone = World->SpawnActor<AU06SafeZoneVolume>(FVector(-1500., 0., 120.), FRotator::ZeroRotator, SP);
    TestNotNull(TEXT("Spawned SafeZone"), SafeZone);
    SafeZone->ConfigureZone(FVector(500., 500., 260.), TEXT("[SAFE]"));

    AU08PvEMonster* Mob = SpawnHeadlessMonster(World, TEXT("U08_MELEE"), TEXT("T_LEASH_01"), FVector(2000., 0., 98.15), 21);
    AU01Character* Player = SpawnHeadlessPlayer(World, FVector(1500., 0., 98.15), 22);
    TestNotNull(TEXT("Mob spawned"), Mob);
    TestNotNull(TEXT("Player spawned"), Player);
    if (!Mob || !Player) return false;

    // Player is 5m away (within 10m aggro) -> tick world so monster aggros.
    for (int32 I = 0; I < 6; ++I) Wrapper.TickTestWorld(1.f / 60.f);
    TestTrue(TEXT("Monster aggroed player (Chase or Action)"),
        Mob->GetPvEState() == EMonsterState::Chase || Mob->GetPvEState() == EMonsterState::Action);
    TestEqual(TEXT("Monster target is Player"), Mob->GetCurrentTarget(), static_cast<AActor*>(Player));

    // Apply partial damage so we can verify full HP & contributor reset on leash.
    AnimeMMORPG::U02::FHitCandidate FakeHit;
    FakeHit.Id.Target = Mob->Vital->GetLife();
    FakeHit.RawDamage = 150;
    FakeHit.TimestampSeconds = World->GetTimeSeconds();
    Mob->Vital->ApplyResolvedModified(FakeHit, 1.0, 0.99, 1.0, 0.05, 0.0, Player);
    TestEqual(TEXT("Monster HP reduced to 450"), Mob->Vital->GetSnapshot().HP, 450);
    TestEqual(TEXT("Monster recorded 1 contributor"), Mob->GetDamageContributors().Num(), 1);

    // Move Player into Safe Zone -> SafeZone ticks bInSafeZone=true -> Monster must enter Return!
    Player->SetActorLocation(FVector(-1500., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    for (int32 I = 0; I < 5; ++I) Wrapper.TickTestWorld(1.f / 60.f);
    TestTrue(TEXT("Player recognized inside SafeZone"), Player->Combat->GetU06Loadout().bInSafeZone);
    TestTrue(TEXT("Monster entered Return (or already reset to Idle at home)"),
        Mob->GetPvEState() == EMonsterState::Return || Mob->GetPvEState() == EMonsterState::Idle);
    TestEqual(TEXT("Contributors cleared on leash return"), Mob->GetDamageContributors().Num(), 0);

    // Force Return explicitly from outside home to verify invulnerability during Return + clean reset at Home.
    Mob->SetActorLocation(FVector(2800., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    Mob->EnterReturnState(World->GetTimeSeconds());
    TestTrue(TEXT("Monster is in Return state"), Mob->IsReturning());
    TestFalse(TEXT("Returning monster cannot take damage"), UU08PvEWorldSubsystem::CanDamage(Player, Mob));
    TestFalse(TEXT("Returning monster cannot deal damage"), UU08PvEWorldSubsystem::CanDamage(Mob, Player));

    // Bring monster within 30 cm of home -> tick -> clean reset to 100% HP and Idle!
    Mob->SetActorLocation(Mob->GetHomeLocation() + FVector(20., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    for (int32 I = 0; I < 4; ++I) Wrapper.TickTestWorld(1.f / 60.f);
    TestEqual(TEXT("Monster returned to Idle"), uint8(Mob->GetPvEState()), uint8(EMonsterState::Idle));
    TestEqual(TEXT("Monster healed back to full 600 HP"), Mob->Vital->GetSnapshot().HP, 600);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08DropBagFullOverflowAndBankSwapTest,
    "AnimeMMORPG.U08.B.DropBagFullOverflowAndBankSwap",
    U08BFlags)

bool FU08DropBagFullOverflowAndBankSwapTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U08;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnHeadlessFloor(World);
    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    auto* PvE = World->GetSubsystem<UU08PvEWorldSubsystem>();
    TestNotNull(TEXT("PvEWorldSubsystem exists"), PvE);

    AU01Character* Player = SpawnHeadlessPlayer(World, FVector(1900., 0., 98.15), 31);
    AU08PvEMonster* Melee = SpawnHeadlessMonster(World, TEXT("U08_MELEE"), TEXT("T_LOOT_MELEE"), FVector(2000., 0., 98.15), 32);
    AU08PvEMonster* Elite = SpawnHeadlessMonster(World, TEXT("U08_ELITE"), TEXT("T_LOOT_ELITE"), FVector(2100., 0., 98.15), 33);
    if (!PvE || !Player || !Melee || !Elite) return false;
    PvE->RegisterPlayerPawn(Player);

    // Fill Player bag to 80/80 full with non-stackable equipment + 1 equipped training sword + 1 unspent SP.
    FU07CharacterSnapshot FullSnap = Player->Progress->BuildSnapshotFromCurrent();
    FullSnap.Level = 2;
    FullSnap.XP = 0;
    FullSnap.SkillPointsUnspent = 1;
    FullSnap.Items.Empty();
    {
        FU07ItemInstance Wpn;
        Wpn.ItemInstanceId = TEXT("eq-train-0");
        Wpn.ItemDefId = TEXT("WPN_KV_TRAIN_01");
        Wpn.Container = TEXT("equipped");
        Wpn.SlotIndex = 0;
        Wpn.bHasSlotIndex = true;
        FullSnap.Items.Add(Wpn);
    }
    for (int32 S = 0; S < 80; ++S)
    {
        FU07ItemInstance Filler;
        Filler.ItemInstanceId = FString::Printf(TEXT("bag-fill-%d"), S);
        Filler.ItemDefId = (S == 79) ? TEXT("WPN_CX_IRON_02") : TEXT("EQ_HEAD_01");
        Filler.Container = TEXT("bag");
        Filler.SlotIndex = S;
        Filler.bHasSlotIndex = true;
        FullSnap.Items.Add(Filler);
    }
    Player->Progress->HydrateFromSnapshot(FullSnap, true, false);
    TestEqual(TEXT("Bag starts full 80/80"), Player->Progress->CountItemsInContainer(TEXT("bag")), 80);

    // 1. Wrong profession equip guard (KiemVu trying to equip WPN_CX_IRON_02)
    Player->Progress->RequestEquipItem(TEXT("bag-fill-79"), 0);
    TestEqual(TEXT("Wrong profession equip rejected"), Player->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_WRONG_PROFESSION")));

    // 2. Kill Melee -> grants +60 XP & spawns ground drop
    AnimeMMORPG::U02::FHitCandidate KillHit;
    KillHit.Id.Target = Melee->Vital->GetLife();
    KillHit.RawDamage = 900;
    KillHit.TimestampSeconds = World->GetTimeSeconds();
    Melee->Vital->ApplyResolvedModified(KillHit, 1.0, 0.99, 1.0, 0.05, 0.0, Player);
    TestEqual(TEXT("Melee kill granted +60 XP"), Player->Progress->GetSummary().XP, 60);
    TestEqual(TEXT("1 ground loot drop spawned"), PvE->GetLootDrops().Num(), 1);

    // 3. Try [G] Interact while bag 80/80 full -> rejected ERR_INVENTORY_FULL & drop PRESERVED (0 lost loot!)
    Player->Progress->RequestInteract();
    TestEqual(TEXT("Full bag ground loot rejected"), Player->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_INVENTORY_FULL")));
    TestTrue(TEXT("Full bag banner has non-color prefix"), Player->Progress->GetLastErrorBanner().Message.StartsWith(TEXT("[KHO DAY]")));
    TestEqual(TEXT("Ground drop preserved after full-bag reject"), PvE->GetLootDrops().Num(), 1);

    // 4. Move 1 item to Bank (160 slots) -> bag 79/80 -> pickup [G] SUCCEEDS!
    Player->Progress->RequestMoveItem(TEXT("bag-fill-0"), TEXT("bank"), 0);
    TestEqual(TEXT("Bag reduced to 79/80"), Player->Progress->CountItemsInContainer(TEXT("bag")), 79);
    TestEqual(TEXT("Bank now has 1 item"), Player->Progress->CountItemsInContainer(TEXT("bank")), 1);
    Player->Progress->RequestInteract();
    TestEqual(TEXT("Gold granted from drop == 12"), Player->Progress->GetSummary().GoldBalance, int64(12));
    TestEqual(TEXT("Bag now 80/80 after loot pickup"), Player->Progress->CountItemsInContainer(TEXT("bag")), 80);

    // 5. Kill Elite while bag is 80/80 full -> Elite Victory Reward routes safely into reward_overflow!
    AnimeMMORPG::U02::FHitCandidate EliteKill;
    EliteKill.Id.Target = Elite->Vital->GetLife();
    EliteKill.RawDamage = 3000;
    EliteKill.TimestampSeconds = World->GetTimeSeconds();
    Elite->Vital->ApplyResolvedModified(EliteKill, 1.0, 0.99, 1.0, 0.05, 0.0, Player);
    TestTrue(TEXT("Elite XP leveled player up to >= Lv3"), Player->Progress->GetSummary().Level >= 3);
    TestEqual(TEXT("Elite reward routed 2 items into reward_overflow"), Player->Progress->CountItemsInContainer(TEXT("reward_overflow")), 2);

    FString OverflowRingId;
    for (const auto& It : Player->Progress->GetItems())
    {
        if (It.Container == TEXT("reward_overflow") && It.ItemDefId == TEXT("EQ_ELITE_RING_01"))
        {
            OverflowRingId = It.ItemInstanceId;
            break;
        }
    }
    TestFalse(TEXT("Found EQ_ELITE_RING_01 in reward_overflow"), OverflowRingId.IsEmpty());

    // 6. Claim from reward_overflow while bag 80/80 full -> rejected ERR_INVENTORY_FULL, item stays in overflow!
    Player->Progress->RequestClaimOverflowItem(OverflowRingId);
    TestEqual(TEXT("Claim overflow while full rejected"), Player->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_INVENTORY_FULL")));
    TestEqual(TEXT("Overflow still retains 2 items"), Player->Progress->CountItemsInContainer(TEXT("reward_overflow")), 2);

    // 7. Move 1 bag item to bank -> claim ring succeeds -> equip ring in accessory slot 6 boosts PvE MaxHP & Crit!
    Player->Progress->RequestMoveItem(TEXT("bag-fill-1"), TEXT("bank"), 1);
    Player->Progress->RequestClaimOverflowItem(OverflowRingId);
    TestEqual(TEXT("Overflow now has 1 item left"), Player->Progress->CountItemsInContainer(TEXT("reward_overflow")), 1);
    const int32 MaxHPBeforeRing = Player->Vital->GetSnapshot().MaxHP;
    Player->Progress->RequestEquipItem(OverflowRingId, 6);
    TestEqual(TEXT("Equipping EQ_ELITE_RING_01 adds +120 MaxHP in PvE"), Player->Vital->GetSnapshot().MaxHP, MaxHPBeforeRing + 120);

    // 8. Skill upgrade & Safe Zone OOC free respec
    const int32 SpBefore = Player->Progress->GetSummary().SkillPointsUnspent;
    Player->Progress->RequestUpgradeSkill(4001);
    TestEqual(TEXT("Skill 4001 upgraded to Rank 2"), Player->Progress->GetSkillRankForCode(4001), 2);
    TestEqual(TEXT("Unspent SP decremented by 1"), Player->Progress->GetSummary().SkillPointsUnspent, SpBefore - 1);

    // Respec outside Safe Zone must fail with ERR_SAFE_ZONE_REQUIRED
    Player->Combat->SetSafeZoneAuthority(false);
    Player->Progress->RequestRespecSkills();
    TestEqual(TEXT("Respec outside Safe Zone rejected"), Player->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_SAFE_ZONE_REQUIRED")));
    TestEqual(TEXT("Skill 4001 still Rank 2"), Player->Progress->GetSkillRankForCode(4001), 2);

    // Respec inside Safe Zone OOC must refund SP cleanly
    Player->Combat->SetSafeZoneAuthority(true);
    Player->Combat->ClearCombatTimerForStaging();
    Player->Progress->RequestRespecSkills();
    TestEqual(TEXT("Respec reset Skill 4001 to Rank 1"), Player->Progress->GetSkillRankForCode(4001), 1);
    TestEqual(TEXT("Respec refunded SP completely"), Player->Progress->GetSummary().SkillPointsUnspent, SpBefore);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08CheckpointDeathRespawnAndMapAssetTest,
    "AnimeMMORPG.U08.B.CheckpointDeathRespawnAndMapAsset",
    U08BFlags)

bool FU08CheckpointDeathRespawnAndMapAssetTest::RunTest(const FString& Parameters)
{
    // 1. Verify authored blockout map asset exists on disk
    TestTrue(TEXT("L_U08_PvESlice map package exists"),
        FPackageName::DoesPackageExist(TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice")));

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnHeadlessFloor(World);
    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    FActorSpawnParameters SP;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AU08CheckpointActor* HubCp = World->SpawnActor<AU08CheckpointActor>(FVector(-1800., 0., 0.), FRotator::ZeroRotator, SP);
    HubCp->ConfigureCheckpoint(TEXT("U08_HUB_GATE"), TEXT("Cong Trung Tam An Toan"), true);

    AU08CheckpointActor* OutpostCp = World->SpawnActor<AU08CheckpointActor>(FVector(4500., 0., 0.), FRotator::ZeroRotator, SP);
    OutpostCp->ConfigureCheckpoint(TEXT("U08_FIELD_OUTPOST"), TEXT("Tien Don Canh Gac"), false);

    AU01Character* Player = SpawnHeadlessPlayer(World, FVector(4550., 0., 98.15), 41);
    auto* PvE = World->GetSubsystem<UU08PvEWorldSubsystem>();
    if (!Player || !PvE) return false;
    PvE->RegisterPlayerPawn(Player);

    // 2. Activate Outpost Checkpoint via [G] Interact
    Player->Progress->RequestInteract();
    TestEqual(TEXT("Active checkpoint updated to U08_FIELD_OUTPOST"),
        Player->Progress->GetSummary().RespawnAnchorId, FString(TEXT("U08_FIELD_OUTPOST")));

    // 3. Move Player far into wilderness and deal lethal damage
    Player->SetActorLocation(FVector(7900., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    AnimeMMORPG::U02::FHitCandidate Lethal;
    Lethal.Id.Target = Player->Vital->GetLife();
    Lethal.RawDamage = 5000;
    Lethal.TimestampSeconds = World->GetTimeSeconds();
    Player->Vital->ApplyResolvedModified(Lethal, 1.0, 0.99, 1.0, 0.05, 0.0, nullptr);

    TestTrue(TEXT("Player is dead"), Player->Vital->GetSnapshot().bDead);
    TestTrue(TEXT("Player awaiting respawn prompt"), Player->Progress->GetRespawnState().bAwaitingRespawn);

    // 4. Request Respawn (no admin command) -> revived at Outpost Checkpoint with full HP!
    Player->Progress->RequestRespawn();
    TestFalse(TEXT("Player revived"), Player->Vital->GetSnapshot().bDead);
    TestFalse(TEXT("Respawn prompt cleared"), Player->Progress->GetRespawnState().bAwaitingRespawn);
    TestEqual(TEXT("Player restored to full MaxHP"), Player->Vital->GetSnapshot().HP, Player->Vital->GetSnapshot().MaxHP);
    TestTrue(TEXT("Player respawned at Outpost Checkpoint (within 200 cm)"),
        FVector::Dist2D(Player->GetActorLocation(), OutpostCp->GetActorLocation()) <= 200.0);

    return true;
}

#endif
