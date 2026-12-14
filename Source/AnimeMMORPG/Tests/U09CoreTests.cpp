#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U09/U09Types.h"
#include "U08/U08PvETypes.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U07/U07PersistenceTypes.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U06/U06KiemVuCatalog.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

namespace
{
constexpr auto U09A1Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09JoinTicketV3AndCodecParityTest,
    "AnimeMMORPG.U09.A1.JoinTicketV3AndCodecParity",
    U09A1Flags)

bool FU09JoinTicketV3AndCodecParityTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U07;

    const FString Secret = TEXT("hmac_ticket_secret_u09_test_only_123");
    const double Now = 1797100000.0;

    // 1. Legacy U07 Join Ticket (no inst/pty/mode) still signs & verifies identically.
    FU07JoinTicketPayload Legacy;
    Legacy.Version = 1;
    Legacy.Jti = TEXT("jti-legacy-01");
    Legacy.AccountId = TEXT("acc-01");
    Legacy.SessionId = TEXT("sid-01");
    Legacy.CharacterId = TEXT("cid-01");
    Legacy.ServerId = TEXT("srv_local_01");
    Legacy.IssuedAtEpoch = static_cast<int64>(Now);
    Legacy.ExpiresAtEpoch = static_cast<int64>(Now + 30.0);

    const FString LegacyTok = SignJoinTicket(Legacy, Secret);
    FU07JoinTicketPayload DecLegacy;
    FU07ApiError Err;
    TestTrue(TEXT("Verify legacy U07 ticket"), VerifyJoinTicket(LegacyTok, Secret, TEXT("srv_local_01"), Now + 5.0, 2.0, DecLegacy, Err));
    TestEqual(TEXT("Legacy InstanceId empty"), DecLegacy.InstanceId, FString());
    TestEqual(TEXT("Legacy PartyId empty"), DecLegacy.PartyId, FString());
    TestEqual(TEXT("Legacy InstanceMode empty"), DecLegacy.InstanceMode, FString());

    // 2. U09 Join Ticket with inst/pty/mode round-trip.
    FU07JoinTicketPayload U09T = Legacy;
    U09T.Jti = TEXT("jti-u09-02");
    U09T.ServerId = TEXT("srv_dungeon_01");
    U09T.InstanceId = TEXT("inst_0123456789abcdef");
    U09T.PartyId = TEXT("pty_fedcba9876543210");
    U09T.InstanceMode = TEXT("group4");

    const FString U09Tok = SignJoinTicket(U09T, Secret);
    FU07JoinTicketPayload DecU09;
    TestTrue(TEXT("Verify U09 ticket"), VerifyJoinTicket(U09Tok, Secret, TEXT("srv_dungeon_01"), Now + 5.0, 2.0, DecU09, Err));
    TestEqual(TEXT("Decoded InstanceId"), DecU09.InstanceId, U09T.InstanceId);
    TestEqual(TEXT("Decoded PartyId"), DecU09.PartyId, U09T.PartyId);
    TestEqual(TEXT("Decoded InstanceMode"), DecU09.InstanceMode, U09T.InstanceMode);

    // 3. Reject tampered / wrong server / expired ticket.
    FString Tampered = U09Tok;
    Tampered[0] = (Tampered[0] == TEXT('A')) ? TEXT('B') : TEXT('A');
    TestFalse(TEXT("Tampered U09 ticket rejected"), VerifyJoinTicket(Tampered, Secret, TEXT("srv_dungeon_01"), Now + 5.0, 2.0, DecU09, Err));
    TestEqual(TEXT("Tampered error code"), Err.Code, FString(TEXT("ERR_TICKET_INVALID")));

    TestFalse(TEXT("Wrong server rejected"), VerifyJoinTicket(U09Tok, Secret, TEXT("srv_other"), Now + 5.0, 2.0, DecU09, Err));
    TestFalse(TEXT("Expired rejected"), VerifyJoinTicket(U09Tok, Secret, TEXT("srv_dungeon_01"), Now + 40.0, 2.0, DecU09, Err));
    TestEqual(TEXT("Expired error code"), Err.Code, FString(TEXT("ERR_TICKET_EXPIRED")));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09DungeonScalingAndRewardCatalogTest,
    "AnimeMMORPG.U09.A1.DungeonScalingAndRewardCatalog",
    U09A1Flags)

bool FU09DungeonScalingAndRewardCatalogTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U09;
    using namespace AnimeMMORPG::U08;
    using namespace AnimeMMORPG::U06;

    const FU09Catalog& Cat = FU09Catalog::Get();
    TestEqual(TEXT("5 U09 items"), Cat.GetU09Items().Num(), 5);
    TestEqual(TEXT("2 U09 Boss/Core archetypes"), Cat.GetU09Monsters().Num(), 2);
    TestEqual(TEXT("4 U09 anchors"), Cat.GetU09Anchors().Num(), 4);

    // Group4 vs StorySolo scaling
    const FU09DungeonModeProfile G4 = FU09Catalog::GetDungeonModeProfile(EU09DungeonMode::Group4);
    const FU09DungeonModeProfile Solo = FU09Catalog::GetDungeonModeProfile(EU09DungeonMode::StorySolo);
    TestEqual(TEXT("Group4 MaxPlayers == 4"), G4.MaxPlayers, 4);
    TestEqual(TEXT("Group4 HpScale == 1.0"), G4.HpScale, 1.0, 1e-6);
    TestEqual(TEXT("Solo MaxPlayers == 1"), Solo.MaxPlayers, 1);
    TestEqual(TEXT("Solo HpScale == 0.35"), Solo.HpScale, 0.35, 1e-6);
    TestEqual(TEXT("Solo DamageScale == 0.65"), Solo.DamageScale, 0.65, 1e-6);
    TestEqual(TEXT("Solo StaggerScale == 0.40"), Solo.StaggerScale, 0.40, 1e-6);
    TestTrue(TEXT("Solo reward strictly lower than Group4"), Solo.ClearXp < G4.ClearXp && Solo.ClearGold < G4.ClearGold && !Solo.bGrantsRareEquipment);

    // PvP XP table
    TestEqual(TEXT("PvP Win XP == 80"), FU09Catalog::GetPvPRewardXp(EU09PvPMatchOutcome::Win_KO), int64(80));
    TestEqual(TEXT("PvP Draw XP == 50"), FU09Catalog::GetPvPRewardXp(EU09PvPMatchOutcome::Draw_SimultaneousKO), int64(50));
    TestEqual(TEXT("PvP Loss XP == 30"), FU09Catalog::GetPvPRewardXp(EU09PvPMatchOutcome::Loss_KO), int64(30));
    TestEqual(TEXT("PvP Forfeit XP == 0"), FU09Catalog::GetPvPRewardXp(EU09PvPMatchOutcome::Loss_Forfeit), int64(0));

    // Deterministic IdempotencyKeys fit [8, 160] SQLite constraint
    const FString DKey = FU09Catalog::BuildDungeonClearIdempotencyKey(TEXT("inst_0123456789abcdef"), TEXT("char-uuid-01"));
    const FString PKey = FU09Catalog::BuildPvPResultIdempotencyKey(TEXT("inst_0123456789abcdef"), TEXT("char-uuid-01"));
    TestTrue(TEXT("Dungeon key valid len"), DKey.Len() >= 8 && DKey.Len() <= 160 && DKey.StartsWith(TEXT("dungeon:")));
    TestTrue(TEXT("PvP key valid len"), PKey.Len() >= 8 && PKey.Len() <= 160 && PKey.StartsWith(TEXT("pvp:")));

    // U09 gear stats work in PvE via FU08PvECatalog::FindItem fallback, and are stripped 100% in PvP
    TArray<FU07ItemInstance> Items;
    FU07ItemInstance Wpn;
    Wpn.ItemInstanceId = TEXT("wpn-u09");
    Wpn.ItemDefId = TEXT("WPN_KV_U09_DUNGEON_03");
    Wpn.Container = TEXT("equipped");
    Wpn.SlotIndex = 0;
    Wpn.bHasSlotIndex = true;
    Items.Add(Wpn);

    const FU08EffectiveStats PvE = FU08PvECatalog::ComputeEffectiveStats(10, EProfession::KiemVu, Items, ERuleSet::PvE);
    const FU08EffectiveStats PvP = FU08PvECatalog::ComputeEffectiveStats(10, EProfession::KiemVu, Items, ERuleSet::PvP);
    TestEqual(TEXT("U09 Dungeon sword PvE MaxHP == 1530"), PvE.MaxHP, 1530);
    TestEqual(TEXT("U09 Dungeon sword PvE AttackFactor == 1.54"), PvE.AttackFactor, 1.54, 1e-6);
    TestEqual(TEXT("U09 Dungeon sword stripped in PvP MaxHP == 1000"), PvP.MaxHP, 1000);
    TestEqual(TEXT("U09 Dungeon sword stripped in PvP AttackFactor == 1.0"), PvP.AttackFactor, 1.0, 1e-6);

    // U09 Vietnamese non-color-only prefixes & secret redaction
    TestTrue(TEXT("Party error prefix"), FormatUserErrorMessage(TEXT("ERR_PARTY_FULL")).StartsWith(TEXT("[TO DOI]")));
    TestTrue(TEXT("Revive boss lock prefix"), FormatUserErrorMessage(TEXT("ERR_REVIVE_BOSS_LOCKED")).StartsWith(TEXT("[KHONG THE CUU]")));
    TestTrue(TEXT("Forbidden in PvP prefix"), FormatUserErrorMessage(TEXT("ERR_FORBIDDEN_IN_PVP")).StartsWith(TEXT("[CAM TRONG PVP]")));
    TestTrue(TEXT("Instance prefix"), FormatUserErrorMessage(TEXT("ERR_INSTANCE_MISMATCH")).StartsWith(TEXT("[PHIEN INSTANCE]")));
    TestTrue(TEXT("Queue prefix"), FormatUserErrorMessage(TEXT("ERR_IN_PVP_QUEUE")).StartsWith(TEXT("[HANG CHO PVP]")));

    const TArray<FString> Secrets = { TEXT("U09_SECRET_KEY_ABC") };
    const FString Redacted = FormatUserErrorMessage(TEXT("ERR_UNKNOWN"), TEXT("Leak U09_SECRET_KEY_ABC"), Secrets);
    TestFalse(TEXT("Secret redacted"), Redacted.Contains(TEXT("U09_SECRET_KEY_ABC")));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PvPIsolationGuardBlocksGearAndRankUpgradesTest,
    "AnimeMMORPG.U09.A1.PvPIsolationGuardBlocksGearAndRankUpgrades",
    U09A1Flags)

bool FU09PvPIsolationGuardBlocksGearAndRankUpgradesTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    for (int32 I = 0; I < 4; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    const FTransform SpawnX(FRotator::ZeroRotator, FVector(0., 0., 120.));
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), SpawnX);
    TestNotNull(TEXT("Spawned Pawn"), Pawn);
    if (!Pawn) return false;
    Pawn->NetworkPawnId = FGuid(909, 1, 1, 1);
    Pawn->FinishSpawning(SpawnX);
    AAIController* AI = World->SpawnActor<AAIController>();
    AI->Possess(Pawn);

    UU08PvEWorldSubsystem* PvE = World->GetSubsystem<UU08PvEWorldSubsystem>();
    TestNotNull(TEXT("UU08PvEWorldSubsystem exists"), PvE);
    if (!PvE || !Pawn->Combat || !Pawn->Progress) return false;

    FU07CharacterSnapshot Snap;
    Snap.CharacterId = TEXT("cid-u09-guard");
    Snap.Name = TEXT("GuardTester");
    Snap.Profession = uint8(EProfession::KiemVu);
    Snap.SpecTag = uint8(ESpecTag::Base);
    Snap.SlotCodes = { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u };
    Snap.Level = 10;
    Snap.SkillPointsUnspent = 5;
    Snap.Items.Add({ TEXT("wpn-01"), TEXT("WPN_KV_TRAIN_01"), TEXT("equipped"), 0, true, 1, 0, true, TEXT("{}") });
    Snap.Items.Add({ TEXT("wpn-02"), TEXT("WPN_KV_U09_DUNGEON_03"), TEXT("bag"), 0, true, 1, 0, false, TEXT("{}") });
    Snap.Items.Add({ TEXT("ovf-01"), TEXT("MAT_DUNGEON_CORE_01"), TEXT("reward_overflow"), -1, false, 2, 0, false, TEXT("{}") });

    FString Reason;
    TestTrue(TEXT("Hydrate combat"), Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::Base, Snap.SlotCodes, 1, World->GetTimeSeconds(), Reason));
    Pawn->Combat->SetSafeZoneAuthority(true);
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvP);
    Pawn->Progress->HydrateFromSnapshot(Snap, false, false);

    // Every progression/gear mutation MUST be blocked in ERuleSet::PvP
    TestFalse(TEXT("UpgradeSkill blocked in PvP"), PvE->HandleUpgradeSkill(Pawn, 4001));
    TestEqual(TEXT("Banner ERR_FORBIDDEN_IN_PVP after UpgradeSkill"), Pawn->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_FORBIDDEN_IN_PVP")));
    TestFalse(TEXT("RespecSkills blocked in PvP"), PvE->HandleRespecSkills(Pawn));
    TestFalse(TEXT("EquipItem blocked in PvP"), PvE->HandleEquipItem(Pawn, TEXT("wpn-02"), 0));
    TestFalse(TEXT("MoveItem blocked in PvP"), PvE->HandleMoveItem(Pawn, TEXT("wpn-02"), TEXT("bank"), -1));
    TestFalse(TEXT("ClaimOverflow blocked in PvP"), PvE->HandleClaimOverflowItem(Pawn, TEXT("ovf-01")));

    // Also blocked in bInActiveMatch even if RuleSet were PvE
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    Pawn->Combat->SetInActiveMatchAuthority(true);
    TestFalse(TEXT("EquipItem blocked during ActiveMatch"), PvE->HandleEquipItem(Pawn, TEXT("wpn-02"), 0));
    TestEqual(TEXT("Banner ERR_FORBIDDEN_IN_PVP in ActiveMatch"), Pawn->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_FORBIDDEN_IN_PVP")));

    // Zero mutation occurred
    TestEqual(TEXT("SP unchanged == 5"), Pawn->Progress->GetSummary().SkillPointsUnspent, 5);
    TestEqual(TEXT("Skill 4001 rank unchanged == 1"), Pawn->Progress->GetSkillRankForCode(4001), 1);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU09PreMatchScrubAndValidPvEStateRestoreTest,
    "AnimeMMORPG.U09.A1.PreMatchScrubAndValidPvEStateRestore",
    U09A1Flags)

bool FU09PreMatchScrubAndValidPvEStateRestoreTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    for (int32 I = 0; I < 4; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    const FTransform SpawnX(FRotator::ZeroRotator, FVector(0., 0., 120.));
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), SpawnX);
    TestNotNull(TEXT("Spawned Pawn"), Pawn);
    if (!Pawn) return false;
    Pawn->NetworkPawnId = FGuid(909, 2, 2, 2);
    Pawn->FinishSpawning(SpawnX);
    AAIController* AI = World->SpawnActor<AAIController>();
    AI->Possess(Pawn);

    if (!Pawn->Combat || !Pawn->Vital || !Pawn->Progress) return false;

    FU07CharacterSnapshot OrigSnap;
    OrigSnap.CharacterId = TEXT("cid-u09-scrub");
    OrigSnap.Name = TEXT("ScrubHero");
    OrigSnap.Profession = uint8(EProfession::KiemVu);
    OrigSnap.SpecTag = uint8(ESpecTag::Base);
    OrigSnap.SlotCodes = { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u };
    OrigSnap.BuildRevision = 3;
    OrigSnap.Level = 10;
    OrigSnap.SkillPointsUnspent = 7;
    OrigSnap.SkillRanks.Add({ 4001, 3 });
    OrigSnap.Items.Add({ TEXT("i-wpn"), TEXT("WPN_KV_U09_DUNGEON_03"), TEXT("equipped"), 0, true, 1, 0, true, TEXT("{}") });
    OrigSnap.Items.Add({ TEXT("i-body"), TEXT("EQ_U09_DUNGEON_BODY_01"), TEXT("equipped"), 2, true, 1, 0, true, TEXT("{}") });

    FString Reason;
    const double T0 = World->GetTimeSeconds();
    TestTrue(TEXT("Hydrate PvE"), Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::Base, OrigSnap.SlotCodes, OrigSnap.BuildRevision, T0, Reason));
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    Pawn->Progress->HydrateFromSnapshot(OrigSnap, true, false);

    // Base Lv10 (1450 HP, 1.36 Atk, 18 Def, 0.05 Crit) + WPN (+80, +0.18, +0.04 Crit) + BODY (+180, +16 Def)
    // => 1710 HP, 1.54 Atk, 34 Def, 0.09 Crit.
    TestEqual(TEXT("PvE MaxHP == 1710"), Pawn->Vital->GetSnapshot().MaxHP, 1710);
    TestEqual(TEXT("PvE Rank 4001 == 3"), Pawn->Combat->GetEffectiveSkillRank(4001u), 3);

    // Inject PvE shield before entering Arena
    TestTrue(TEXT("Add pre-match shield"), Pawn->Vital->AddSkillShield(999ull, 300, T0 + 60.0, T0));
    TestEqual(TEXT("Shield active == 300"), Pawn->Vital->GetSnapshot().Shield, 300);

    // Bind spy to OnBuildSwitchCommitted to prove temporary Prep switch NEVER persists to SQLite!
    int32 BuildPersistBroadcasts = 0;
    Pawn->Combat->OnBuildSwitchCommitted.AddLambda([&](EProfession, ESpecTag, const TArray<uint32>&) { ++BuildPersistBroadcasts; });

    // Enter PvP Arena Prep + Scrub
    Pawn->Combat->SetSafeZoneAuthority(true);
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvP);
    TestTrue(TEXT("ScrubAllEffectsAndResetForPvP succeeds"), Pawn->Combat->ScrubAllEffectsAndResetForPvP(World->GetTimeSeconds()));
    TestEqual(TEXT("PvP normalized MaxHP == 1000"), Pawn->Vital->GetSnapshot().MaxHP, 1000);
    TestEqual(TEXT("PvP normalized Attack == 1.0"), Pawn->Vital->GetAttackFactor(), 1.0, 1e-6);
    TestEqual(TEXT("PvP normalized Def == 0.0"), Pawn->Vital->GetDefense(), 0.0, 1e-6);
    TestEqual(TEXT("PvP Shield scrubbed == 0"), Pawn->Vital->GetSnapshot().Shield, 0);
    TestEqual(TEXT("PvP effective rank == 1"), Pawn->Combat->GetEffectiveSkillRank(4001u), 1);

    // Temporary Prep build switch to SpecA
    const TArray<uint32> SpecASlots = { 4001u, 4002u, 4102u, 4101u, 4005u, 4006u, 4007u, 4008u };
    TestTrue(TEXT("ApplyTemporaryPvPPrepBuild SpecA"), Pawn->Combat->ApplyTemporaryPvPPrepBuild(EProfession::KiemVu, ESpecTag::SpecA, SpecASlots, World->GetTimeSeconds(), Reason));
    TestEqual(TEXT("Temp spec is SpecA"), Pawn->Combat->GetU06Loadout().Spec, uint8(ESpecTag::SpecA));
    TestEqual(TEXT("No persistent build broadcast fired"), BuildPersistBroadcasts, 0);

    // Cross-profession switch in PvP Prep rejected
    const TArray<uint32> CoXaSlots = { 5001u, 5002u, 5003u, 5004u, 5005u, 5006u, 5007u, 5008u };
    TestFalse(TEXT("Cross-profession switch blocked in PvP Prep"), Pawn->Combat->ApplyTemporaryPvPPrepBuild(EProfession::CoXa, ESpecTag::Base, CoXaSlots, World->GetTimeSeconds(), Reason));

    // Exit PvP Arena -> Scrub + Restore exact persisted PvE state
    TestTrue(TEXT("Post-match scrub"), Pawn->Combat->ScrubAllEffectsAndResetForPvP(World->GetTimeSeconds()));
    TestTrue(TEXT("Restore persisted PvE loadout"), Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::Base, OrigSnap.SlotCodes, OrigSnap.BuildRevision, World->GetTimeSeconds(), Reason));
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    Pawn->Progress->HydrateFromSnapshot(OrigSnap, true, false);

    TestEqual(TEXT("Restored Spec == Base"), Pawn->Combat->GetU06Loadout().Spec, uint8(ESpecTag::Base));
    TestEqual(TEXT("Restored MaxHP == 1710"), Pawn->Vital->GetSnapshot().MaxHP, 1710);
    TestEqual(TEXT("Restored Attack == 1.54"), Pawn->Vital->GetAttackFactor(), 1.54, 1e-6);
    TestEqual(TEXT("Restored Def == 34.0"), Pawn->Vital->GetDefense(), 34.0, 1e-6);
    TestEqual(TEXT("Restored Rank 4001 == 3"), Pawn->Combat->GetEffectiveSkillRank(4001u), 3);

    return true;
}

#endif
