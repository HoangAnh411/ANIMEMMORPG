#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U09/U09Types.h"
#include "U09/U09DungeonActors.h"
#include "U09/U09DungeonWidgets.h"
#include "U09/U09PvPActors.h"
#include "U09/U09PvPGameMode.h"
#include "U09/U09PvPWidgets.h"
#include "U09/U09PvPMatchSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08PvEWorldSubsystem.h"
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
#include "NavigationData.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace
{
constexpr auto U09CFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

void SpawnPvPHeadlessFloor(UWorld* World)
{
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0., 0., -50.), FRotator::ZeroRotator, P))
    {
        UStaticMeshComponent* C = Floor->GetStaticMeshComponent();
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Floor->SetActorScale3D(FVector(250., 250., 1.));
        C->SetCollisionProfileName(TEXT("BlockAll"));
    }
}

AU01Character* SpawnPvPHeadlessFighter(
    UWorld* World,
    const FVector& Loc,
    float Yaw,
    int32 IdSeed,
    AnimeMMORPG::U06::EProfession Prof,
    const FString& CharId)
{
    using namespace AnimeMMORPG::U06;
    const FTransform X(FRotator(0.f, Yaw, 0.f), Loc);
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
    if (!Pawn) return nullptr;
    Pawn->NetworkPawnId = FGuid(9093, 1, 1, IdSeed);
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

FU07CharacterSnapshot BuildStrongLv10PvESnapshot(const FString& CharId, AnimeMMORPG::U06::EProfession Prof)
{
    FU07CharacterSnapshot S;
    S.CharacterId = CharId;
    S.Name = CharId;
    S.Profession = static_cast<uint8>(Prof);
    S.SpecTag = static_cast<uint8>(AnimeMMORPG::U06::ESpecTag::SpecA);
    S.BuildRevision = 7;
    S.Level = 10;
    S.XP = 0;
    S.SkillPointsUnspent = 2;
    S.StateVersion = 5;
    const TArray<AnimeMMORPG::U06::FSkillId> DefSlots = (Prof == AnimeMMORPG::U06::EProfession::KiemVu)
        ? AnimeMMORPG::U06::DefaultKiemVuSlots(AnimeMMORPG::U06::ESpecTag::SpecA)
        : AnimeMMORPG::U06::DefaultCoXaSlots(AnimeMMORPG::U06::ESpecTag::SpecA);
    for (const auto& Id : DefSlots) S.SlotCodes.Add(Id.Code);

    const uint32 MainCode = (Prof == AnimeMMORPG::U06::EProfession::KiemVu) ? 4001u : 5001u;
    S.SkillRanks.Add({ static_cast<int32>(MainCode), 3 });

    FU07ItemInstance Armor;
    Armor.ItemInstanceId = FString::Printf(TEXT("armor-%s"), *CharId);
    Armor.ItemDefId = TEXT("EQ_U09_DUNGEON_BODY_01");
    Armor.Container = TEXT("equipped");
    Armor.SlotIndex = 2;
    Armor.bHasSlotIndex = true;
    Armor.Quantity = 1;
    S.Items.Add(Armor);

    FU07ItemInstance BagItem;
    BagItem.ItemInstanceId = FString::Printf(TEXT("charm-%s"), *CharId);
    BagItem.ItemDefId = TEXT("EQ_U09_DUNGEON_CHARM_01");
    BagItem.Container = TEXT("bag");
    BagItem.SlotIndex = 0;
    BagItem.bHasSlotIndex = true;
    BagItem.Quantity = 1;
    S.Items.Add(BagItem);

    return S;
}

void TickPvPSeconds(FTestWorldWrapper& Wrapper, double Seconds)
{
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Seconds * 60.0));
    for (int32 I = 0; I < Steps; ++I)
    {
        Wrapper.TickTestWorld(1.f / 60.f);
    }
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPArenaMapAndSymmetricGatesTest,
    "AnimeMMORPG.U09.C.PvPArenaMapAndSymmetricGates",
    U09CFlags)

bool FU09PvPArenaMapAndSymmetricGatesTest::RunTest(const FString& Parameters)
{
    UPackage* Pkg = LoadPackage(nullptr, TEXT("/Game/AnimeMMORPG/Maps/L_U09_PvPArena"), LOAD_None);
    TestNotNull(TEXT("Loaded L_U09_PvPArena package"), Pkg);
    UWorld* MapWorld = UWorld::FindWorldInPackage(Pkg);
    TestNotNull(TEXT("Found UWorld in L_U09_PvPArena"), MapWorld);
    if (!MapWorld) return false;

    int32 Gates = 0;
    bool bHasGateA = false, bHasGateB = false;
    int32 Starts = 0, States = 0, NavBounds = 0, NavData = 0, Pillars = 0;
    for (TActorIterator<AU09DungeonGateActor> It(MapWorld); It; ++It)
    {
        ++Gates;
        if ((*It)->GateId == TEXT("PVP_GATE_A")) bHasGateA = true;
        if ((*It)->GateId == TEXT("PVP_GATE_B")) bHasGateB = true;
    }
    for (TActorIterator<APlayerStart> It(MapWorld); It; ++It) ++Starts;
    for (TActorIterator<AU09PvPStateActor> It(MapWorld); It; ++It) ++States;
    for (TActorIterator<ANavMeshBoundsVolume> It(MapWorld); It; ++It) ++NavBounds;
    for (TActorIterator<ANavigationData> It(MapWorld); It; ++It) ++NavData;
    for (TActorIterator<AStaticMeshActor> It(MapWorld); It; ++It)
    {
        if ((*It)->Tags.Contains(TEXT("U09PvPArenaAuthored")) && (*It)->GetName().Contains(TEXT("Pillar")))
            ++Pillars;
    }

    TestEqual(TEXT("2 symmetric Prep Bay gates"), Gates, 2);
    TestTrue(TEXT("Has PVP_GATE_A"), bHasGateA);
    TestTrue(TEXT("Has PVP_GATE_B"), bHasGateB);
    TestTrue(TEXT("Has >= 2 symmetric PlayerStarts"), Starts >= 2);
    TestEqual(TEXT("Has AU09PvPStateActor"), States, 1);
    TestTrue(TEXT("Has NavMeshBoundsVolume"), NavBounds >= 1);
    TestTrue(TEXT("Has baked RecastNavMesh data"), NavData >= 1);
    TestEqual(TEXT("GameModeOverride is AU09PvPGameMode"),
        MapWorld->GetWorldSettings()->DefaultGameMode.Get(), AU09PvPGameMode::StaticClass());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPPrepBuildTempAndZeroPvELeakTest,
    "AnimeMMORPG.U09.C.PvPPrepBuildTempAndZeroPvELeak",
    U09CFlags)

bool FU09PvPPrepBuildTempAndZeroPvELeakTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    SpawnPvPHeadlessFloor(World);
    TickPvPSeconds(Wrapper, 0.05);

    auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
    auto* PvE = World->GetSubsystem<UU08PvEWorldSubsystem>();
    PvP->ConfigureMatchAuthority(TEXT("inst-pvp-iso-1"));

    AU01Character* FighterA = SpawnPvPHeadlessFighter(World, FVector(-1600., 0., 98.15), 0.f, 1, EProfession::KiemVu, TEXT("c-iso-a"));
    AU01Character* FighterB = SpawnPvPHeadlessFighter(World, FVector(+1600., 0., 98.15), 180.f, 2, EProfession::CoXa, TEXT("c-iso-b"));

    // Hydrate FighterA as strong Level 10 + Gear + SkillRank 3 + Buff Shield BEFORE entering Arena
    const FU07CharacterSnapshot StrongA = BuildStrongLv10PvESnapshot(TEXT("c-iso-a"), EProfession::KiemVu);
    const FU07CharacterSnapshot StrongB = BuildStrongLv10PvESnapshot(TEXT("c-iso-b"), EProfession::CoXa);
    FighterA->Progress->HydrateFromSnapshot(StrongA, true, false);
    FighterB->Progress->HydrateFromSnapshot(StrongB, true, false);
    FighterA->Vital->AddSkillShield(777, 400, World->GetTimeSeconds() + 30.0, World->GetTimeSeconds());
    TestTrue(TEXT("Pre-arena MaxHP > 1000"), FighterA->Vital->GetSnapshot().MaxHP > 1000);
    TestTrue(TEXT("Pre-arena Shield > 0"), FighterA->Vital->GetSnapshot().Shield > 0);

    // Register into Arena -> enters PrepCountdown with 100% standardized stats & 0 buff leak
    TestTrue(TEXT("Register FighterA"), PvP->RegisterFighterPawn(FighterA, &StrongA));
    TestTrue(TEXT("Register FighterB"), PvP->RegisterFighterPawn(FighterB, &StrongB));
    TestEqual(TEXT("State == PrepCountdown"), PvP->GetMatchState(), EU09PvPMatchState::PrepCountdown);

    TestEqual(TEXT("Normalized MaxHP == 1000"), FighterA->Vital->GetSnapshot().MaxHP, 1000);
    TestEqual(TEXT("Normalized Shield == 0"), FighterA->Vital->GetSnapshot().Shield, 0);
    TestEqual(TEXT("Normalized AttackFactor == 1.0"), FighterA->Vital->GetAttackFactor(), 1.0);
    TestEqual(TEXT("Normalized Defense == 0.0"), FighterA->Vital->GetDefense(), 0.0);
    TestEqual(TEXT("Effective SkillRank clamped to 1 in PvP"), FighterA->Combat->GetEffectiveSkillRank(4001u), 1);

    // Layer 3 blocks equip / skill upgrade with ERR_FORBIDDEN_IN_PVP
    const FString CharmId = FighterA->Progress->GetItems()[1].ItemInstanceId;
    PvE->HandleEquipItem(FighterA, CharmId, 6);
    TestEqual(TEXT("Equip blocked -> ERR_FORBIDDEN_IN_PVP"),
        FighterA->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_FORBIDDEN_IN_PVP")));
    PvE->HandleUpgradeSkill(FighterA, 4001);
    TestEqual(TEXT("Upgrade blocked -> ERR_FORBIDDEN_IN_PVP"),
        FighterA->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_FORBIDDEN_IN_PVP")));

    // Temp Prep build switch: allowed during Prep, does NOT change persisted BuildRevision
    TArray<uint32> TempSlots;
    for (const auto& Id : DefaultKiemVuSlots(ESpecTag::SpecB)) TempSlots.Add(Id.Code);
    FString Err;
    TestTrue(TEXT("Temp Prep build switch succeeds"), PvP->TryApplyPrepBuildSwitch(FighterA, ESpecTag::SpecB, TempSlots, Err));
    TestEqual(TEXT("Temp Spec applied in Prep"), FighterA->Combat->GetU06Loadout().Spec, static_cast<uint8>(ESpecTag::SpecB));

    // Advance to Active -> blocks temp Prep build switches
    TestTrue(TEXT("Advance to Active"), PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds()));
    TestFalse(TEXT("Prep switch forbidden once Active"), PvP->TryApplyPrepBuildSwitch(FighterA, ESpecTag::Base, TempSlots, Err));
    TestEqual(TEXT("Error == ERR_FORBIDDEN_IN_PVP"), Err, FString(TEXT("ERR_FORBIDDEN_IN_PVP")));

    // Finish & Return -> restores exact original Lv10 MaxHP, gear, SkillRank 3, and original SpecA!
    PvP->RequestForfeitAuthority(FighterB, World->GetTimeSeconds());
    TestTrue(TEXT("Restore valid PvE state"), PvP->HandleReturnToHubRequest(FighterA, World->GetTimeSeconds()));
    TestEqual(TEXT("Restored RuleSet == PvE"), FighterA->Combat->GetU06Loadout().RuleSet, static_cast<uint8>(ERuleSet::PvE));
    TestEqual(TEXT("Restored Spec == SpecA"), FighterA->Combat->GetU06Loadout().Spec, static_cast<uint8>(ESpecTag::SpecA));
    TestEqual(TEXT("Restored Effective SkillRank == 3"), FighterA->Combat->GetEffectiveSkillRank(4001u), 3);
    TestTrue(TEXT("Restored MaxHP > 1000"), FighterA->Vital->GetSnapshot().MaxHP > 1000);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPOutcomeKOAndTimeoutDrawWinTest,
    "AnimeMMORPG.U09.C.PvPOutcomeKOAndTimeoutDrawWin",
    U09CFlags)

bool FU09PvPOutcomeKOAndTimeoutDrawWinTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    // Part 1: Direct KO
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-ko-1"));
        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-1600., 0., 98.15), 0.f, 11, EProfession::KiemVu, TEXT("c-ko-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+1600., 0., 98.15), 180.f, 12, EProfession::CoXa, TEXT("c-ko-b"));
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds());

        AnimeMMORPG::U02::FHitCandidate KillB;
        KillB.Id.Action.Source = FA->Vital->GetLife();
        KillB.Id.Target = FB->Vital->GetLife();
        KillB.RawDamage = 1500;
        KillB.TimestampSeconds = World->GetTimeSeconds();
        FB->Vital->ApplyResolvedModified(KillB, 1.0, 0.99, 1.0, 0.05, 0.0, FA);
        PvP->AfterBarrier(World->GetTimeSeconds());

        auto* S = PvP->FindStateActor();
        TestNotNull(TEXT("KO state actor exists"), S);
        TestEqual(TEXT("KO MatchState == Finished"), S->MatchState, EU09PvPMatchState::Finished);
        const FU09PvPResultSummary* ResA = S->FindResultForCharacter(TEXT("c-ko-a"));
        const FU09PvPResultSummary* ResB = S->FindResultForCharacter(TEXT("c-ko-b"));
        TestNotNull(TEXT("ResA present"), ResA);
        TestNotNull(TEXT("ResB present"), ResB);
        TestEqual(TEXT("A Win_KO"), ResA->Outcome, EU09PvPMatchOutcome::Win_KO);
        TestEqual(TEXT("A 80 XP"), ResA->RewardXp, 80LL);
        TestEqual(TEXT("B Loss_KO"), ResB->Outcome, EU09PvPMatchOutcome::Loss_KO);
        TestEqual(TEXT("B 30 XP"), ResB->RewardXp, 30LL);
    }

    // Part 2: 300s Timeout HP Win vs Equal HP Draw
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->SetTimingOverridesForTestAuthority(30.0, 0.2, 0.4, 45.0, 10.0);
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-timewin-1"));
        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-200., 0., 98.15), 0.f, 13, EProfession::KiemVu, TEXT("c-tw-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+200., 0., 98.15), 180.f, 14, EProfession::CoXa, TEXT("c-tw-b"));
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        TickPvPSeconds(Wrapper, 0.3); // Now Active!

        AnimeMMORPG::U02::FHitCandidate HitB;
        HitB.Id.Target = FB->Vital->GetLife();
        HitB.RawDamage = 300;
        HitB.TimestampSeconds = World->GetTimeSeconds();
        FB->Vital->ApplyResolvedModified(HitB, 1.0, 0.99, 1.0, 0.05, 0.0, FA);
        TickPvPSeconds(Wrapper, 0.5); // 0.4s match timeout reached!

        auto* S = PvP->FindStateActor();
        TestEqual(TEXT("TimeoutHP Win_TimeoutHP"), S->FindResultForCharacter(TEXT("c-tw-a"))->Outcome, EU09PvPMatchOutcome::Win_TimeoutHP);
        TestEqual(TEXT("TimeoutHP Loss_TimeoutHP"), S->FindResultForCharacter(TEXT("c-tw-b"))->Outcome, EU09PvPMatchOutcome::Loss_TimeoutHP);
        TestEqual(TEXT("TimeoutHP A 80 XP"), S->FindResultForCharacter(TEXT("c-tw-a"))->RewardXp, 80LL);
        TestEqual(TEXT("TimeoutHP B 30 XP"), S->FindResultForCharacter(TEXT("c-tw-b"))->RewardXp, 30LL);
    }

    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->SetTimingOverridesForTestAuthority(30.0, 0.2, 0.4, 45.0, 10.0);
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-draw-1"));
        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-200., 0., 98.15), 0.f, 15, EProfession::KiemVu, TEXT("c-dr-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+200., 0., 98.15), 180.f, 16, EProfession::CoXa, TEXT("c-dr-b"));
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        TickPvPSeconds(Wrapper, 0.8);

        auto* S = PvP->FindStateActor();
        TestEqual(TEXT("Equal HP timeout -> Draw_Timeout A"), S->FindResultForCharacter(TEXT("c-dr-a"))->Outcome, EU09PvPMatchOutcome::Draw_Timeout);
        TestEqual(TEXT("Equal HP timeout -> Draw_Timeout B"), S->FindResultForCharacter(TEXT("c-dr-b"))->Outcome, EU09PvPMatchOutcome::Draw_Timeout);
        TestEqual(TEXT("Draw_Timeout 50 XP A"), S->FindResultForCharacter(TEXT("c-dr-a"))->RewardXp, 50LL);
        TestEqual(TEXT("Draw_Timeout 50 XP B"), S->FindResultForCharacter(TEXT("c-dr-b"))->RewardXp, 50LL);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPSimultaneousKOAndForfeitTest,
    "AnimeMMORPG.U09.C.PvPSimultaneousKOAndForfeit",
    U09CFlags)

bool FU09PvPSimultaneousKOAndForfeitTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    // Part 1: Real UU02CollisionWorld Simultaneous KO at exact same timestamp barrier (U09-Q3)
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-simko-1"));
        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-100., 0., 98.15), 0.f, 21, EProfession::KiemVu, TEXT("c-sk-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+100., 0., 98.15), 180.f, 22, EProfession::KiemVu, TEXT("c-sk-b"));
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds());

        // Bring both into melee face-off with low HP (50 HP each) so equal-timestamp swings kill each other simultaneously
        FA->SetActorLocation(FVector(-60., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
        FB->SetActorLocation(FVector(+60., 0., 98.15), false, nullptr, ETeleportType::TeleportPhysics);
        FA->SetActorRotation(FRotator(0.f, 0.f, 0.f));
        FB->SetActorRotation(FRotator(0.f, 180.f, 0.f));
        if (auto* CW = World->GetSubsystem<UU02CollisionWorld>()) CW->RebaseResetSubject(FA);
        if (auto* CW = World->GetSubsystem<UU02CollisionWorld>()) CW->RebaseResetSubject(FB);

        AnimeMMORPG::U02::FHitCandidate ChipA, ChipB;
        ChipA.Id.Target = FA->Vital->GetLife(); ChipA.RawDamage = 960; ChipA.TimestampSeconds = World->GetTimeSeconds();
        ChipB.Id.Target = FB->Vital->GetLife(); ChipB.RawDamage = 960; ChipB.TimestampSeconds = World->GetTimeSeconds();
        FA->Vital->ApplyResolvedModified(ChipA, 1.0, 0.99, 1.0, 0.05, 0.0, nullptr);
        FB->Vital->ApplyResolvedModified(ChipB, 1.0, 0.99, 1.0, 0.05, 0.0, nullptr);
        TestEqual(TEXT("Both chipped to 40 HP"), FA->Vital->GetSnapshot().HP, 40);

        const double Now = World->GetTimeSeconds();
        FA->Combat->SubmitSkillSlotIntent(0, 1001, Now, 0.0);
        FB->Combat->SubmitSkillSlotIntent(0, 1001, Now, 180.0);
        TickPvPSeconds(Wrapper, 0.6);

        TestTrue(TEXT("FighterA dead on simultaneous hit"), FA->Vital->GetSnapshot().bDead);
        TestTrue(TEXT("FighterB dead on simultaneous hit"), FB->Vital->GetSnapshot().bDead);
        auto* S = PvP->FindStateActor();
        TestEqual(TEXT("MatchState == Finished"), S->MatchState, EU09PvPMatchState::Finished);
        TestEqual(TEXT("SimultaneousKO outcome A"), S->FindResultForCharacter(TEXT("c-sk-a"))->Outcome, EU09PvPMatchOutcome::Draw_SimultaneousKO);
        TestEqual(TEXT("SimultaneousKO outcome B"), S->FindResultForCharacter(TEXT("c-sk-b"))->Outcome, EU09PvPMatchOutcome::Draw_SimultaneousKO);
        TestEqual(TEXT("SimultaneousKO A 50 XP"), S->FindResultForCharacter(TEXT("c-sk-a"))->RewardXp, 50LL);
        TestEqual(TEXT("SimultaneousKO B 50 XP"), S->FindResultForCharacter(TEXT("c-sk-b"))->RewardXp, 50LL);
    }

    // Part 2: Forfeit -> Win_Forfeit (80 XP) vs Loss_Forfeit (0 XP)
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-forfeit-1"));
        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-1600., 0., 98.15), 0.f, 23, EProfession::KiemVu, TEXT("c-ff-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+1600., 0., 98.15), 180.f, 24, EProfession::CoXa, TEXT("c-ff-b"));
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds());

        TestTrue(TEXT("Forfeit accepted"), PvP->RequestForfeitAuthority(FA, World->GetTimeSeconds()));
        auto* S = PvP->FindStateActor();
        TestEqual(TEXT("A Loss_Forfeit"), S->FindResultForCharacter(TEXT("c-ff-a"))->Outcome, EU09PvPMatchOutcome::Loss_Forfeit);
        TestEqual(TEXT("A 0 XP"), S->FindResultForCharacter(TEXT("c-ff-a"))->RewardXp, 0LL);
        TestEqual(TEXT("B Win_Forfeit"), S->FindResultForCharacter(TEXT("c-ff-b"))->Outcome, EU09PvPMatchOutcome::Win_Forfeit);
        TestEqual(TEXT("B 80 XP"), S->FindResultForCharacter(TEXT("c-ff-b"))->RewardXp, 80LL);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPDisconnectVulnerableAndReconnectTest,
    "AnimeMMORPG.U09.C.PvPDisconnectVulnerableAndReconnect",
    U09CFlags)

bool FU09PvPDisconnectVulnerableAndReconnectTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    // Part 1: Disconnect in Active -> Pawn stays alive & vulnerable, takes damage, Reconnect possesses exact same Pawn (0 second pawn)
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->SetTimingOverridesForTestAuthority(30.0, 20.0, 300.0, 45.0, 10.0);
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-disc-1"));

        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-100., 0., 98.15), 0.f, 31, EProfession::KiemVu, TEXT("c-dc-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+100., 0., 98.15), 180.f, 32, EProfession::CoXa, TEXT("c-dc-b"));
        AU01PlayerController* PCB = World->SpawnActor<AU01PlayerController>();
        PCB->Possess(FB);

        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds());

        TestTrue(TEXT("ShouldPreservePawnOnDisconnect == true during Active"),
            UU09PvPMatchSubsystem::ShouldPreservePawnOnDisconnect(FB));

        // Simulate disconnect cleanup
        PvP->HandlePlayerLogout(PCB);
        PCB->PawnLeavingGame(); // Must unpossess WITHOUT destroying FB!
        TestFalse(TEXT("Disconnected Pawn NOT destroyed"), FB->IsActorBeingDestroyed());
        TestTrue(TEXT("Slot B marked disconnected"), PvP->GetFighterSlot(1)->bDisconnected);
        TestNull(TEXT("Controller unpossessed FB"), PCB->GetPawn());

        // Vulnerable while disconnected: FighterA attacks disconnected FB -> real HP reduction
        AnimeMMORPG::U02::FHitCandidate HitB;
        HitB.Id.Action.Source = FA->Vital->GetLife();
        HitB.Id.Target = FB->Vital->GetLife();
        HitB.RawDamage = 250;
        HitB.TimestampSeconds = World->GetTimeSeconds();
        FB->Vital->ApplyResolvedModified(HitB, 1.0, 0.99, 1.0, 0.05, 0.0, FA);
        TestEqual(TEXT("Disconnected pawn took real damage (750 HP)"), FB->Vital->GetSnapshot().HP, 750);

        // Reconnect inside 45s grace -> reclaims exact preserved FB Pawn!
        AU01PlayerController* PCB2 = World->SpawnActor<AU01PlayerController>();
        TestTrue(TEXT("TryReclaimDisconnectedPawn succeeds"), PvP->TryReclaimDisconnectedPawn(PCB2, TEXT("c-dc-b")));
        TestEqual(TEXT("Reconnected controller possesses exact same Pawn"), Cast<AU01Character>(PCB2->GetPawn()), FB);
        TestEqual(TEXT("No second pawn spawned (count == 2)"), PvP->GetActivePvPPawnCount(), 2);
        TestEqual(TEXT("HP preserved without healing (750 HP)"), FB->Vital->GetSnapshot().HP, 750);
        TestFalse(TEXT("Disconnected flag cleared"), PvP->GetFighterSlot(1)->bDisconnected);
    }

    // Part 2: Disconnect Grace Expiry -> Win_DisconnectTimeout (80 XP vs 0 XP)
    {
        FTestWorldWrapper Wrapper;
        Wrapper.CreateTestWorld(EWorldType::Game);
        UWorld* World = Wrapper.GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        Wrapper.BeginPlayInTestWorld();
        SpawnPvPHeadlessFloor(World);
        TickPvPSeconds(Wrapper, 0.05);

        auto* PvP = World->GetSubsystem<UU09PvPMatchSubsystem>();
        PvP->SetTimingOverridesForTestAuthority(30.0, 20.0, 300.0, 0.5, 10.0);
        PvP->ConfigureMatchAuthority(TEXT("inst-pvp-disc-timeout"));

        AU01Character* FA = SpawnPvPHeadlessFighter(World, FVector(-100., 0., 98.15), 0.f, 33, EProfession::KiemVu, TEXT("c-dct-a"));
        AU01Character* FB = SpawnPvPHeadlessFighter(World, FVector(+100., 0., 98.15), 180.f, 34, EProfession::CoXa, TEXT("c-dct-b"));
        AU01PlayerController* PCB = World->SpawnActor<AU01PlayerController>();
        PCB->Possess(FB);
        PvP->RegisterFighterPawn(FA);
        PvP->RegisterFighterPawn(FB);
        PvP->AdvancePhaseForTestAuthority(World->GetTimeSeconds());

        PvP->HandlePlayerLogout(PCB);
        PCB->PawnLeavingGame();
        TickPvPSeconds(Wrapper, 0.7); // Exceeds 0.5s grace

        auto* S = PvP->FindStateActor();
        TestEqual(TEXT("A wins via Win_DisconnectTimeout"), S->FindResultForCharacter(TEXT("c-dct-a"))->Outcome, EU09PvPMatchOutcome::Win_DisconnectTimeout);
        TestEqual(TEXT("A 80 XP"), S->FindResultForCharacter(TEXT("c-dct-a"))->RewardXp, 80LL);
        TestEqual(TEXT("B Loss_DisconnectTimeout"), S->FindResultForCharacter(TEXT("c-dct-b"))->Outcome, EU09PvPMatchOutcome::Loss_DisconnectTimeout);
        TestEqual(TEXT("B 0 XP"), S->FindResultForCharacter(TEXT("c-dct-b"))->RewardXp, 0LL);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09ResultWidgetsPvPAndDungeonTest,
    "AnimeMMORPG.U09.C.ResultWidgetsPvPAndDungeon",
    U09CFlags)

bool FU09ResultWidgetsPvPAndDungeonTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();

    AU01PlayerController* PC = World->SpawnActor<AU01PlayerController>();
    TestNotNull(TEXT("Spawned PC"), PC);
    PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));

    UU09DungeonResultWidget* DungeonW = CreateWidget<UU09DungeonResultWidget>(PC, UU09DungeonResultWidget::StaticClass());
    TestNotNull(TEXT("Created UU09DungeonResultWidget"), DungeonW);
    FU09DungeonResultSummary DSum;
    DSum.InstanceId = TEXT("inst-ui-d");
    DSum.Mode = EU09DungeonMode::Group4;
    DSum.bCleared = true;
    DSum.ClearDurationSeconds = 42.5;
    DSum.WipeCount = 1;
    DSum.RevivesCount = 2;
    DSum.RewardXp = 600;
    DSum.RewardGold = 250;
    DSum.RewardItemIds = { TEXT("MAT_DUNGEON_CORE_01 x2"), TEXT("WPN_KV_U09_DUNGEON_03") };
    DSum.bAnyOverflow = true;
    DungeonW->TakeWidget();
    DungeonW->SetCustomSummary(DSum);
    const FString DText = DungeonW->GetSummaryText();
    TestTrue(TEXT("Dungeon summary renders XP"), DText.Contains(TEXT("+600 XP")));
    TestTrue(TEXT("Dungeon summary renders overflow line"), DText.Contains(TEXT("[KHO THUONG]")));

    UU09PvPResultWidget* PvPW = CreateWidget<UU09PvPResultWidget>(PC, UU09PvPResultWidget::StaticClass());
    TestNotNull(TEXT("Created UU09PvPResultWidget"), PvPW);
    FU09PvPResultSummary PSum;
    PSum.InstanceId = TEXT("inst-ui-pvp");
    PSum.Outcome = EU09PvPMatchOutcome::Draw_SimultaneousKO;
    PSum.WinnerName = TEXT("Hoa");
    PSum.ReasonLabel = TEXT("Hoa chet dong thoi (U09-Q3)");
    PSum.MatchDurationSeconds = 58.3;
    PSum.DamageDealt = 1000;
    PSum.DamageTaken = 1000;
    PSum.BlocksCount = 2;
    PSum.ParriesCount = 1;
    PSum.InterruptsCount = 1;
    PSum.RewardXp = 50;
    PvPW->TakeWidget();
    PvPW->SetCustomSummary(PSum);
    const FString PText = PvPW->GetSummaryText();
    TestTrue(TEXT("PvP summary renders Draw heading"), PText.Contains(TEXT("HOA TRAN")));
    TestTrue(TEXT("PvP summary renders +50 XP"), PText.Contains(TEXT("+50 XP")));
    TestTrue(TEXT("PvP summary renders block/parry/interrupt counts"), PText.Contains(TEXT("Chan don (Block): 2")));
    return true;
}

#endif
