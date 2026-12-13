#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U08/U08PvETypes.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08InventoryWidget.h"
#include "U08/U08RespawnWidget.h"
#include "U08/U08PvEWorldSubsystem.h"
#include "U06/U06SkillScreenWidget.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"

namespace
{
constexpr auto U08CFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08InventorySkillAndRespawnWidgetsTest,
    "AnimeMMORPG.U08.C.InventorySkillAndRespawnWidgets",
    U08CFlags)

bool FU08InventorySkillAndRespawnWidgetsTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;
    using namespace AnimeMMORPG::U08;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Created Game world"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    for (int32 I = 0; I < 3; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    AU01PlayerController* PC = World->SpawnActor<AU01PlayerController>();
    const FTransform SpawnX(FRotator::ZeroRotator, FVector(0., 0., 98.15));
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), SpawnX);
    TestNotNull(TEXT("Spawned PC"), PC);
    TestNotNull(TEXT("Spawned Pawn"), Pawn);
    if (!PC || !Pawn) return false;
    Pawn->NetworkPawnId = FGuid(8088, 1, 1, 1);
    Pawn->FinishSpawning(SpawnX);
    auto* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
    PC->SetPlayer(LocalPlayer);
    PC->Possess(Pawn);

    FString Reason;
    TestTrue(TEXT("Hydrate combat loadout"), Pawn->Combat->HydrateLoadoutFromPersistence(
        EProfession::KiemVu, ESpecTag::Base,
        { 4001u, 4002u, 4003u, 4004u, 4005u, 4006u, 4007u, 4008u },
        1, World->GetTimeSeconds(), Reason));
    Pawn->Combat->SetRuleSetAuthority(ERuleSet::PvE);

    FU07CharacterSnapshot Snap;
    Snap.CharacterId = TEXT("char-ui-test");
    Snap.Name = TEXT("UIHero");
    Snap.Profession = uint8(EProfession::KiemVu);
    Snap.Level = 5;
    Snap.XP = 120;
    Snap.SkillPointsUnspent = 2;
    Snap.RespawnAnchorId = TEXT("U08_FIELD_OUTPOST");
    Snap.Wallets.Add({ TEXT("gold"), 345 });
    Snap.SkillRanks.Add({ 4001, 2 });
    auto AddIt = [&Snap](const TCHAR* Id, const TCHAR* Def, const TCHAR* Cont, int32 Slot)
    {
        FU07ItemInstance It;
        It.ItemInstanceId = Id;
        It.ItemDefId = Def;
        It.Container = Cont;
        It.SlotIndex = Slot;
        It.bHasSlotIndex = (Slot >= 0);
        It.Quantity = 1;
        Snap.Items.Add(It);
    };
    AddIt(TEXT("eq-0"), TEXT("WPN_KV_IRON_02"), TEXT("equipped"), 0);
    AddIt(TEXT("bag-0"), TEXT("EQ_BODY_01"), TEXT("bag"), 0);
    AddIt(TEXT("bag-1"), TEXT("MAT_SCRAP_IRON_01"), TEXT("bag"), 1);
    AddIt(TEXT("bank-0"), TEXT("EQ_HEAD_01"), TEXT("bank"), 0);
    AddIt(TEXT("ovf-0"), TEXT("EQ_ELITE_RING_01"), TEXT("reward_overflow"), -1);

    Pawn->SetU07CharacterIdentity(Snap.ToRepIdentity());
    Pawn->Progress->HydrateFromSnapshot(Snap, true, false);
    Pawn->Progress->PushErrorBannerAuthority(TEXT("ERR_INVENTORY_FULL"), FString(), EErrorSeverity::Error);

    // 1. Inventory Widget [I] across all 4 tabs
    UU08InventoryWidget* Inv = CreateWidget<UU08InventoryWidget>(PC, UU08InventoryWidget::StaticClass());
    TestNotNull(TEXT("Created UU08InventoryWidget"), Inv);
    if (!Inv) return false;
    Inv->TakeWidget();
    Inv->RefreshUI();

    const FString Header = Inv->GetHeaderSummaryText();
    TestTrue(TEXT("Header contains Lv.5"), Header.Contains(TEXT("Lv.5")));
    TestTrue(TEXT("Header contains Gold 345"), Header.Contains(TEXT("345")));
    TestTrue(TEXT("Inventory displays [KHO DAY] banner"), Inv->GetDisplayedErrorText().StartsWith(TEXT("[KHO DAY]")));

    Inv->SelectTab(0); TestEqual(TEXT("Bag tab shows 2 items"), Inv->GetVisibleRowCount(), 2);
    Inv->SelectTab(1); TestEqual(TEXT("Equipped tab shows 1 item"), Inv->GetVisibleRowCount(), 1);
    Inv->SelectTab(2); TestEqual(TEXT("Bank tab shows 1 item"), Inv->GetVisibleRowCount(), 1);
    Inv->SelectTab(3); TestEqual(TEXT("Overflow tab shows 1 item"), Inv->GetVisibleRowCount(), 1);

    // 2. Skill Screen Widget [K] U08 rank upgrade & respec controls
    UU06SkillScreenWidget* SkillUI = CreateWidget<UU06SkillScreenWidget>(PC, UU06SkillScreenWidget::StaticClass());
    TestNotNull(TEXT("Created UU06SkillScreenWidget"), SkillUI);
    if (!SkillUI) return false;
    SkillUI->TakeWidget();
    SkillUI->SyncFromPawnLoadout();
    TestTrue(TEXT("SkillScreen shows SP: 2"), SkillUI->GetU08SkillRankStatusText().Contains(TEXT("2")));
    SkillUI->TriggerUpgradeInspectedSkill(); // 4001 Rank 2 -> Rank 3
    TestEqual(TEXT("Skill 4001 upgraded to Rank 3 via UI"), Pawn->Progress->GetSkillRankForCode(4001), 3);
    TestEqual(TEXT("SP decremented to 1"), Pawn->Progress->GetSummary().SkillPointsUnspent, 1);

    Pawn->Combat->SetSafeZoneAuthority(true);
    Pawn->Combat->ClearCombatTimerForStaging();
    SkillUI->TriggerRespecSkills();
    TestEqual(TEXT("Skill 4001 reset to Rank 1 via UI Respec"), Pawn->Progress->GetSkillRankForCode(4001), 1);
    TestEqual(TEXT("SP refunded back to 3"), Pawn->Progress->GetSummary().SkillPointsUnspent, 3);

    // 3. Respawn Widget reflects Checkpoint name & premature respawn pushes ERR_RESPAWN_COOLDOWN + dead-state guard
    Pawn->Progress->SetRespawnStateAuthority(true, World->GetTimeSeconds() + 5.0, TEXT("Tien Don Canh Gac"));
    UU08RespawnWidget* RespawnUI = CreateWidget<UU08RespawnWidget>(PC, UU08RespawnWidget::StaticClass());
    TestNotNull(TEXT("Created UU08RespawnWidget"), RespawnUI);
    if (!RespawnUI) return false;
    RespawnUI->TakeWidget();
    RespawnUI->RefreshUI();
    TestTrue(TEXT("Respawn widget shows Checkpoint name"), RespawnUI->GetBodyText().Contains(TEXT("Tien Don Canh Gac")));

    if (auto* PvE = World->GetSubsystem<UU08PvEWorldSubsystem>())
    {
        TestFalse(TEXT("Premature respawn blocked during 5s cooldown"), PvE->HandlePlayerRespawn(Pawn));
        TestEqual(TEXT("Premature respawn pushes ERR_RESPAWN_COOLDOWN"), Pawn->Progress->GetLastErrorBanner().ErrorCode, FString(TEXT("ERR_RESPAWN_COOLDOWN")));
        TestFalse(TEXT("Invalid TargetContainer rejected cleanly"), PvE->HandleMoveItem(Pawn, TEXT("bag-0"), TEXT("reward_overflow"), 0));

        // Kill pawn and verify dead-state mutations are rejected cleanly by authority
        AnimeMMORPG::U02::FHitCandidate Lethal;
        Lethal.Id.Target = Pawn->Vital->GetLife();
        Lethal.RawDamage = 99999;
        Lethal.TimestampSeconds = World->GetTimeSeconds();
        Pawn->Vital->ApplyResolvedModified(Lethal, 1.0, 0.99, 1.0, 0.05, 0.0, nullptr);
        TestTrue(TEXT("Pawn is dead"), Pawn->Vital->GetSnapshot().bDead);
        TestFalse(TEXT("Dead pawn cannot upgrade skill"), PvE->HandleUpgradeSkill(Pawn, 4001));
        TestFalse(TEXT("Dead pawn cannot move item"), PvE->HandleMoveItem(Pawn, TEXT("bag-0"), TEXT("bank"), 0));
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU08ErrorBannerAndDisconnectRedactionTest,
    "AnimeMMORPG.U08.C.ErrorBannerAndDisconnectRedaction",
    U08CFlags)

bool FU08ErrorBannerAndDisconnectRedactionTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U08;

    const TArray<FString> Secrets = {
        TEXT("U07_SRV_KEY_SECRET_ABC"),
        TEXT("U07_ADMIN_KEY_XYZ"),
        TEXT("Bearer super_secret_token_999")
    };

    const TPair<const TCHAR*, const TCHAR*> Cases[] = {
        { TEXT("ERR_INVENTORY_FULL"),            TEXT("[KHO DAY]") },
        { TEXT("INFO_REWARD_OVERFLOW"),          TEXT("[KHO THUONG]") },
        { TEXT("ERR_INSUFFICIENT_SKILL_POINTS"), TEXT("[THIEU DIEU KIEN]") },
        { TEXT("ERR_SKILL_MAX_RANK"),            TEXT("[THIEU DIEU KIEN]") },
        { TEXT("ERR_WRONG_PROFESSION"),          TEXT("[THIEU DIEU KIEN]") },
        { TEXT("ERR_SAFE_ZONE_REQUIRED"),        TEXT("[THIEU DIEU KIEN]") },
        { TEXT("ERR_IN_COMBAT"),                 TEXT("[THIEU DIEU KIEN]") },
        { TEXT("ERR_NETWORK"),                   TEXT("[MAT KET NOI]") },
        { TEXT("ERR_LEASE_EXPIRED"),             TEXT("[MAT KET NOI]") },
        { TEXT("ERR_UNAUTHORIZED"),              TEXT("[MAT KET NOI]") },
    };

    for (const auto& Pair : Cases)
    {
        const FString Msg = FormatUserErrorMessage(
            Pair.Key,
            TEXT("Raw detail containing U07_SRV_KEY_SECRET_ABC and U07_ADMIN_KEY_XYZ and Bearer super_secret_token_999"),
            Secrets);
        TestTrue(FString::Printf(TEXT("%s has non-color prefix %s"), Pair.Key, Pair.Value), Msg.StartsWith(Pair.Value));
        TestFalse(FString::Printf(TEXT("%s redacts server key"), Pair.Key), Msg.Contains(TEXT("U07_SRV_KEY_SECRET_ABC")));
        TestFalse(FString::Printf(TEXT("%s redacts admin key"), Pair.Key), Msg.Contains(TEXT("U07_ADMIN_KEY_XYZ")));
        TestFalse(FString::Printf(TEXT("%s redacts bearer token"), Pair.Key), Msg.Contains(TEXT("super_secret_token_999")));
    }

    return true;
}

#endif
