#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U08/U08PvETypes.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U07/U07PersistenceTypes.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

namespace
{
constexpr auto U08A1Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08CatalogAndProgressionMathTest,
    "AnimeMMORPG.U08.A1.CatalogAndProgressionMath",
    U08A1Flags)

bool FU08CatalogAndProgressionMathTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U08;
    using namespace AnimeMMORPG::U06;

    const FU08PvECatalog& Cat = FU08PvECatalog::Get();
    TestEqual(TEXT("16 items in U08 catalog"), Cat.GetAllItems().Num(), 16);
    TestEqual(TEXT("6 quests in U08 catalog"), Cat.GetAllQuests().Num(), 6);
    TestEqual(TEXT("4 monster archetypes"), Cat.GetAllMonsters().Num(), 4);
    TestEqual(TEXT("4 respawn anchors"), Cat.GetAllAnchors().Num(), 4);

    // Quest chain prerequisite integrity
    TestEqual(TEXT("Q_U08_01 prereq empty"), Cat.FindQuest(TEXT("Q_U08_01"))->PrereqQuestId, FString());
    TestEqual(TEXT("Q_U08_02 prereq Q_U08_01"), Cat.FindQuest(TEXT("Q_U08_02"))->PrereqQuestId, FString(TEXT("Q_U08_01")));
    TestEqual(TEXT("Q_U08_06 prereq Q_U08_05"), Cat.FindQuest(TEXT("Q_U08_06"))->PrereqQuestId, FString(TEXT("Q_U08_05")));

    // XP curve & Skill Point cap 1-10
    TestEqual(TEXT("Lv1 XP to next == 100"), FU08PvECatalog::XpToNextLevel(1), 100);
    TestEqual(TEXT("Lv9 XP to next == 3200"), FU08PvECatalog::XpToNextLevel(9), 3200);
    TestEqual(TEXT("Lv10 cap XP to next == 0"), FU08PvECatalog::XpToNextLevel(10), 0);
    TestEqual(TEXT("Lv1 total SP == 0"), FU08PvECatalog::TotalSkillPointsForLevel(1), 0);
    TestEqual(TEXT("Lv10 total SP == 9"), FU08PvECatalog::TotalSkillPointsForLevel(10), 9);

    // Level 1 + training sword = exact baseline 1000 HP, 1.0 Attack, 0 Def, 5% Crit
    TArray<FU07ItemInstance> Lv1Items;
    {
        FU07ItemInstance Train;
        Train.ItemInstanceId = TEXT("wpn-train");
        Train.ItemDefId = TEXT("WPN_KV_TRAIN_01");
        Train.Container = TEXT("equipped");
        Train.SlotIndex = 0;
        Train.bHasSlotIndex = true;
        Lv1Items.Add(Train);
    }
    const FU08EffectiveStats BaseStats = FU08PvECatalog::ComputeEffectiveStats(1, EProfession::KiemVu, Lv1Items, ERuleSet::PvE);
    TestEqual(TEXT("Lv1 MaxHP == 1000"), BaseStats.MaxHP, 1000);
    TestEqual(TEXT("Lv1 AttackFactor == 1.0"), BaseStats.AttackFactor, 1.0, 1e-6);
    TestEqual(TEXT("Lv1 Defense == 0.0"), BaseStats.Defense, 0.0, 1e-6);
    TestEqual(TEXT("Lv1 Crit == 0.05"), BaseStats.BaseCritChance, 0.05, 1e-6);

    // Level 10 KiemVu + gear (WPN_KV_IRON_02 + EQ_BODY_01 + EQ_CHARM_01 + EQ_ELITE_RING_01)
    TArray<FU07ItemInstance> GearedItems;
    auto AddEq = [&GearedItems](const TCHAR* Id, const TCHAR* Def, int32 Slot)
    {
        FU07ItemInstance It;
        It.ItemInstanceId = Id;
        It.ItemDefId = Def;
        It.Container = TEXT("equipped");
        It.SlotIndex = Slot;
        It.bHasSlotIndex = true;
        GearedItems.Add(It);
    };
    AddEq(TEXT("i1"), TEXT("WPN_KV_IRON_02"), 0);
    AddEq(TEXT("i2"), TEXT("EQ_BODY_01"), 2);
    AddEq(TEXT("i3"), TEXT("EQ_CHARM_01"), 6);
    AddEq(TEXT("i4"), TEXT("EQ_ELITE_RING_01"), 7);
    // Bag item should NOT contribute stats
    {
        FU07ItemInstance BagArmor;
        BagArmor.ItemInstanceId = TEXT("i5");
        BagArmor.ItemDefId = TEXT("EQ_HEAD_01");
        BagArmor.Container = TEXT("bag");
        BagArmor.SlotIndex = 0;
        BagArmor.bHasSlotIndex = true;
        GearedItems.Add(BagArmor);
    }

    const FU08EffectiveStats KvStats = FU08PvECatalog::ComputeEffectiveStats(10, EProfession::KiemVu, GearedItems, ERuleSet::PvE);
    TestEqual(TEXT("Lv10 KV MaxHP == 1760"), KvStats.MaxHP, 1760);
    TestEqual(TEXT("Lv10 KV AttackFactor == 1.54"), KvStats.AttackFactor, 1.54, 1e-6);
    TestEqual(TEXT("Lv10 KV Defense == 28.0"), KvStats.Defense, 28.0, 1e-6);
    TestEqual(TEXT("Lv10 KV Crit == 0.15"), KvStats.BaseCritChance, 0.15, 1e-6);
    TestEqual(TEXT("KV EquippedValidCount == 4"), KvStats.EquippedValidCount, 4);
    TestEqual(TEXT("KV EquippedIncompatibleCount == 0"), KvStats.EquippedIncompatibleCount, 0);

    // Same equipped items on CoXa -> WPN_KV_IRON_02 disabled (Description.md §3)
    const FU08EffectiveStats CxStats = FU08PvECatalog::ComputeEffectiveStats(10, EProfession::CoXa, GearedItems, ERuleSet::PvE);
    TestEqual(TEXT("Lv10 CX ignores KV sword MaxHP == 1720"), CxStats.MaxHP, 1720);
    TestEqual(TEXT("Lv10 CX ignores KV sword AttackFactor == 1.44"), CxStats.AttackFactor, 1.44, 1e-6);
    TestEqual(TEXT("CX EquippedIncompatibleCount == 1"), CxStats.EquippedIncompatibleCount, 1);

    // Quest objective share eligibility (<= 30 m vs > 30 m, squad vs solo)
    FU08QuestShareCandidate Cand;
    Cand.CharacterId = TEXT("char-b");
    Cand.bHasActiveQuest = true;
    Cand.bSameInstance = true;
    Cand.bAlive = true;
    Cand.bInSafeHub = false;
    Cand.bSameSquad = true;
    Cand.DistanceCm = 2999.0;
    TestTrue(TEXT("Squad member at 29.99m eligible"), FU08PvECatalog::EvaluateQuestShareEligibility(Cand).bEligible);

    Cand.DistanceCm = 3001.0;
    const auto OutOfRange = FU08PvECatalog::EvaluateQuestShareEligibility(Cand);
    TestFalse(TEXT("Squad member at 30.01m rejected"), OutOfRange.bEligible);
    TestEqual(TEXT("Out of range reject code"), OutOfRange.RejectCode, FString(TEXT("INFO_QUEST_SHARE_OUT_OF_RANGE")));

    Cand.DistanceCm = 1200.0;
    Cand.bSameSquad = false;
    Cand.bDealtValidDamage = false;
    TestFalse(TEXT("Non-squad bystander with 0 damage rejected"), FU08PvECatalog::EvaluateQuestShareEligibility(Cand).bEligible);

    Cand.bDealtValidDamage = true;
    TestTrue(TEXT("Non-squad direct contributor within 30m eligible"), FU08PvECatalog::EvaluateQuestShareEligibility(Cand).bEligible);

    Cand.bSameSquad = true;
    Cand.bInSafeHub = true;
    TestFalse(TEXT("AFK inside Safe Hub rejected"), FU08PvECatalog::EvaluateQuestShareEligibility(Cand).bEligible);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08PvEStatsZeroLeakIntoPvPTest,
    "AnimeMMORPG.U08.A1.PvEStatsZeroLeakIntoPvP",
    U08A1Flags)

bool FU08PvEStatsZeroLeakIntoPvPTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;
    using namespace AnimeMMORPG::U08;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created headless Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    for (int32 I = 0; I < 4; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    const FTransform SpawnX(FRotator::ZeroRotator, FVector(0., 0., 120.));
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), SpawnX);
    TestNotNull(TEXT("Spawned AU01Character"), Pawn);
    if (!Pawn) return false;
    Pawn->NetworkPawnId = FGuid(808, 1, 1, 1);
    Pawn->FinishSpawning(SpawnX);
    AAIController* AI = World->SpawnActor<AAIController>();
    AI->Possess(Pawn);

    TestNotNull(TEXT("Pawn has UU08PlayerProgressComponent"), Pawn->Progress.Get());
    if (!Pawn->Progress || !Pawn->Combat || !Pawn->Vital) return false;

    const float BaseWalkSpeed = Pawn->GetCharacterMovement()->MaxWalkSpeed;

    FU07CharacterSnapshot Snap;
    Snap.CharacterId = TEXT("char-u08-lv10");
    Snap.Name = TEXT("PvETester");
    Snap.Profession = uint8(EProfession::KiemVu);
    Snap.SpecTag = uint8(ESpecTag::Base);
    Snap.SlotCodes = { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u };
    Snap.Level = 10;
    Snap.XP = 0;
    Snap.SkillPointsUnspent = 6;
    Snap.RespawnAnchorId = TEXT("U08_FIELD_OUTPOST");
    Snap.SkillRanks.Add({ 4001, 3 }); // +24% in PvE
    Snap.SkillRanks.Add({ 4006, 2 }); // +12% in PvE
    auto AddEq = [&Snap](const TCHAR* Id, const TCHAR* Def, int32 Slot)
    {
        FU07ItemInstance It;
        It.ItemInstanceId = Id;
        It.ItemDefId = Def;
        It.Container = TEXT("equipped");
        It.SlotIndex = Slot;
        It.bHasSlotIndex = true;
        Snap.Items.Add(It);
    };
    AddEq(TEXT("eq-w"), TEXT("WPN_KV_IRON_02"), 0);
    AddEq(TEXT("eq-b"), TEXT("EQ_BODY_01"), 2);
    AddEq(TEXT("eq-r"), TEXT("EQ_ELITE_RING_01"), 6);

    FString Reason;
    TestTrue(TEXT("Hydrate combat loadout"), Pawn->Combat->HydrateLoadoutFromPersistence(
        EProfession::KiemVu, ESpecTag::Base, Snap.SlotCodes, 1, World->GetTimeSeconds(), Reason));
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    Pawn->Progress->HydrateFromSnapshot(Snap, true, false);

    // 1. In PvE: Level 10 + gear + Rank 3 active, 0% move speed change.
    // Base Lv10 (1450 HP, 1.36 Atk, 18 Def, 0.05 Crit) + WPN (+40, +0.10) + BODY (+100, +10 Def) + RING (+120, +0.08, +0.05 Crit)
    // => 1710 HP, 1.54 Atk, 28 Def, 0.10 Crit.
    TestEqual(TEXT("PvE MaxHP == 1710"), Pawn->Vital->GetSnapshot().MaxHP, 1710);
    TestEqual(TEXT("PvE AttackFactor == 1.54"), Pawn->Vital->GetAttackFactor(), 1.54, 1e-6);
    TestEqual(TEXT("PvE Defense == 28.0"), Pawn->Vital->GetDefense(), 28.0, 1e-6);
    TestEqual(TEXT("PvE BaseCrit == 0.10"), Pawn->Vital->GetBaseCritChance(), 0.10, 1e-6);
    TestEqual(TEXT("PvE effective rank for 4001 == 3"), Pawn->Combat->GetEffectiveSkillRank(4001u), 3);
    TestEqual(TEXT("Gear grants 0% MaxWalkSpeed bonus"), Pawn->GetCharacterMovement()->MaxWalkSpeed, BaseWalkSpeed);

    // Check ResolveForCast scaling for KV_HuTram (base 100) in PvE vs PvP
    FSkillRegistry Reg;
    RegisterKiemVuCatalog(Reg);
    const FSkillDefinition* HuTram = Reg.FindByCode(KiemVuCode::HuTram);
    TestNotNull(TEXT("Found KV_HuTram"), HuTram);
    if (HuTram)
    {
        const FSkillDefinition PvERank1 = HuTram->ResolveForCast(ERuleSet::PvE, false, 1);
        const FSkillDefinition PvERank2 = HuTram->ResolveForCast(ERuleSet::PvE, false, 2);
        const FSkillDefinition PvERank3 = HuTram->ResolveForCast(ERuleSet::PvE, false, 3);
        const FSkillDefinition PvPRank3 = HuTram->ResolveForCast(ERuleSet::PvP, false, 3);
        const FSkillDefinition PvPRank1 = HuTram->ResolveForCast(ERuleSet::PvP, false, 1);
        TestEqual(TEXT("HuTram PvE Rank 1 == 100"), PvERank1.Windows[0].RawDamage, 100);
        TestEqual(TEXT("HuTram PvE Rank 2 == 112"), PvERank2.Windows[0].RawDamage, 112);
        TestEqual(TEXT("HuTram PvE Rank 3 == 124"), PvERank3.Windows[0].RawDamage, 124);
        TestEqual(TEXT("HuTram PvP ignores Rank 3 (matches Rank 1 exactly)"), PvPRank3.Windows[0].RawDamage, PvPRank1.Windows[0].RawDamage);
    }

    // 2. Switch to ERuleSet::PvP -> automatic 0% leak normalization!
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvP);
    TestEqual(TEXT("PvP normalized MaxHP == 1000"), Pawn->Vital->GetSnapshot().MaxHP, 1000);
    TestEqual(TEXT("PvP normalized AttackFactor == 1.0"), Pawn->Vital->GetAttackFactor(), 1.0, 1e-6);
    TestEqual(TEXT("PvP normalized Defense == 0.0"), Pawn->Vital->GetDefense(), 0.0, 1e-6);
    TestEqual(TEXT("PvP normalized BaseCrit == 0.05"), Pawn->Vital->GetBaseCritChance(), 0.05, 1e-6);
    TestEqual(TEXT("PvP effective rank forced to 1"), Pawn->Combat->GetEffectiveSkillRank(4001u), 1);

    // 3. Switch back to ERuleSet::PvE -> PvE stats restored cleanly!
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);
    TestEqual(TEXT("PvE restored MaxHP == 1710"), Pawn->Vital->GetSnapshot().MaxHP, 1710);
    TestEqual(TEXT("PvE restored AttackFactor == 1.54"), Pawn->Vital->GetAttackFactor(), 1.54, 1e-6);
    TestEqual(TEXT("PvE restored effective rank == 3"), Pawn->Combat->GetEffectiveSkillRank(4001u), 3);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08PersistenceCodecV2AndErrorFormatTest,
    "AnimeMMORPG.U08.A1.PersistenceCodecV2AndErrorFormat",
    U08A1Flags)

bool FU08PersistenceCodecV2AndErrorFormatTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U07;
    using namespace AnimeMMORPG::U08;

    // 1. CharacterSnapshot v2 round-trip with skill_ranks
    FU07CharacterSnapshot Orig;
    Orig.CharacterId = TEXT("cid-u08-001");
    Orig.AccountId = TEXT("acc-u08-001");
    Orig.Name = TEXT("CodecHero");
    Orig.Profession = 0;
    Orig.SpecTag = 1;
    Orig.SlotCodes = { 4001u, 4002u, 4102u, 4101u, 4005u, 4006u, 4007u, 4008u };
    Orig.Level = 7;
    Orig.XP = 320;
    Orig.SkillPointsUnspent = 3;
    Orig.SkillRanks = { { 4001, 3 }, { 4101, 2 } };
    Orig.RespawnMap = TEXT("/Game/AnimeMMORPG/Maps/L_U08_PvESlice");
    Orig.RespawnAnchorId = TEXT("U08_FIELD_OUTPOST");
    Orig.bHasLastSafePos = true;
    Orig.LastSafePosCm = FVector(4500.0, 0.0, 98.15);

    const FString SnapJson = SerializeJsonObject(CharacterSnapshotToJsonObject(Orig));
    FU07CharacterSnapshot Decoded;
    TestTrue(TEXT("Decode snapshot JSON"), CharacterSnapshotFromJsonObject(ParseJsonObject(SnapJson), Decoded));
    TestEqual(TEXT("SkillRanks count == 2"), Decoded.SkillRanks.Num(), 2);
    TestEqual(TEXT("SkillRank 4001 == 3"), Decoded.GetSkillRanksMap().FindRef(4001u), 3);
    TestEqual(TEXT("SkillRank 4101 == 2"), Decoded.GetSkillRanksMap().FindRef(4101u), 2);
    TestEqual(TEXT("RespawnAnchorId round-trip"), Decoded.RespawnAnchorId, FString(TEXT("U08_FIELD_OUTPOST")));

    // 2. TransactionRequest v2 ops round-trip
    FU07TransactionRequest Req;
    Req.IdempotencyKey = TEXT("u08:codec:test:001");
    Req.CharacterId = Orig.CharacterId;
    Req.LeaseId = TEXT("lease-1");
    Req.LeaseEpoch = 2;
    Req.TxType = TEXT("composite");
    Req.Reason = TEXT("u08_codec_roundtrip");
    Req.Operations.Add(FU07TransactionOp::MakeMoveItem(TEXT("iid-1"), TEXT("bank"), 12));
    Req.Operations.Add(FU07TransactionOp::MakeEquipItem(TEXT("iid-2"), 0));
    Req.Operations.Add(FU07TransactionOp::MakeClaimOverflowItem(TEXT("iid-3")));
    Req.Operations.Add(FU07TransactionOp::MakeUpgradeSkill(4001, 1));
    Req.Operations.Add(FU07TransactionOp::MakeRespecSkills());

    const FString ReqJson = SerializeJsonObject(TransactionRequestToJsonObject(Req));
    FU07TransactionRequest DecReq;
    TestTrue(TEXT("Decode transaction request JSON"), TransactionRequestFromJsonObject(ParseJsonObject(ReqJson), DecReq));
    TestEqual(TEXT("5 ops round-tripped"), DecReq.Operations.Num(), 5);
    TestEqual(TEXT("Op0 move_item target_container"), DecReq.Operations[0].TargetContainer, FString(TEXT("bank")));
    TestEqual(TEXT("Op0 move_item target_slot_index"), DecReq.Operations[0].TargetSlotIndex, 12);
    TestEqual(TEXT("Op1 equip_item iid"), DecReq.Operations[1].ItemInstanceId, FString(TEXT("iid-2")));
    TestEqual(TEXT("Op2 claim_overflow_item"), DecReq.Operations[2].Op, FString(TEXT("claim_overflow_item")));
    TestEqual(TEXT("Op3 upgrade_skill code"), DecReq.Operations[3].SkillCode, 4001);
    TestEqual(TEXT("Op4 respec_skills"), DecReq.Operations[4].Op, FString(TEXT("respec_skills")));

    // 3. Full v2 TransactionReceipt parse (including skill_ranks, respawn, items, quests)
    const FString ReceiptJson = TEXT(
        "{\"tx_id\":\"tx-001\",\"idempotency_key\":\"u08:codec:test:001\",\"idempotent_replay\":false,"
        "\"character_id\":\"cid-u08-001\",\"state_version\":9,\"build_revision\":3,\"level\":4,\"xp\":120,"
        "\"skill_points_unspent\":2,\"skill_ranks\":{\"4001\":2},\"respawn_map\":\"/Game/AnimeMMORPG/Maps/L_U08_PvESlice\","
        "\"respawn_anchor_id\":\"U08_FIELD_OUTPOST\",\"last_safe_pos_cm\":{\"x\":4500,\"y\":0,\"z\":98.15,\"yaw\":0},"
        "\"wallets\":{\"gold\":230},"
        "\"items\":[{\"item_instance_id\":\"iid-wpn\",\"item_def_id\":\"WPN_KV_IRON_02\",\"container\":\"equipped\",\"slot_index\":0,\"quantity\":1,\"enhance_level\":0,\"bound_to_character\":true,\"instance_meta\":{}}],"
        "\"quests\":[{\"quest_def_id\":\"Q_U08_01\",\"status\":\"rewarded\",\"progress\":{\"sprint_gate\":1}}]}"
    );
    FU07TransactionReceipt Rec;
    TestTrue(TEXT("Parse v2 TransactionReceipt"), TransactionReceiptFromJsonObject(ParseJsonObject(ReceiptJson), Rec));
    TestTrue(TEXT("Receipt has skill_ranks"), Rec.bHasSkillRanks);
    TestEqual(TEXT("Receipt skill_ranks[0]"), Rec.SkillRanks.Num() == 1 ? Rec.SkillRanks[0].Rank : -1, 2);
    TestTrue(TEXT("Receipt has respawn"), Rec.bHasRespawn);
    TestEqual(TEXT("Receipt respawn anchor"), Rec.RespawnAnchorId, FString(TEXT("U08_FIELD_OUTPOST")));
    TestTrue(TEXT("Receipt has items"), Rec.bHasItems);
    TestEqual(TEXT("Receipt items count == 1"), Rec.Items.Num(), 1);
    TestTrue(TEXT("Receipt has quests"), Rec.bHasQuests);
    TestEqual(TEXT("Receipt quests count == 1"), Rec.Quests.Num(), 1);

    // 4. Error message formatting (U08.07) — non-color-only prefixes + 0 secret leakage
    TestTrue(TEXT("Inventory full prefix"), FormatUserErrorMessage(TEXT("ERR_INVENTORY_FULL")).StartsWith(TEXT("[KHO DAY]")));
    TestTrue(TEXT("Overflow info prefix"), FormatUserErrorMessage(TEXT("INFO_REWARD_OVERFLOW")).StartsWith(TEXT("[KHO THUONG]")));
    TestTrue(TEXT("Skill points prefix"), FormatUserErrorMessage(TEXT("ERR_INSUFFICIENT_SKILL_POINTS")).StartsWith(TEXT("[THIEU DIEU KIEN]")));
    TestTrue(TEXT("Network disconnect prefix"), FormatUserErrorMessage(TEXT("ERR_NETWORK")).StartsWith(TEXT("[MAT KET NOI]")));
    TestTrue(TEXT("Quest share range prefix"), FormatUserErrorMessage(TEXT("INFO_QUEST_SHARE_OUT_OF_RANGE")).StartsWith(TEXT("[NGOAI TAM 30m]")));

    const TArray<FString> Secrets = { TEXT("SUPER_SECRET_SERVER_KEY_999") };
    const FString Redacted = FormatUserErrorMessage(
        TEXT("ERR_UNKNOWN_PROBE"),
        TEXT("Detail leaked SUPER_SECRET_SERVER_KEY_999 and Bearer raw_tok_abc123"),
        Secrets);
    TestFalse(TEXT("Server secret redacted from UI message"), Redacted.Contains(TEXT("SUPER_SECRET_SERVER_KEY_999")));
    TestFalse(TEXT("Bearer token redacted from UI message"), Redacted.Contains(TEXT("raw_tok_abc123")));

    return true;
}

#endif
