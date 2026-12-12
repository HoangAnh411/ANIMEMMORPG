#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U07/U07PersistenceTypes.h"
#include "U07/U07BackendSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01Settings.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02HurtboxComponent.h"
#include "U06/U06SkillTypes.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

namespace
{
constexpr auto U07BFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU07TypesJsonAndTicketHmacTest,
    "AnimeMMORPG.U07.B.TypesJsonAndTicketHmac",
    U07BFlags)

bool FU07TypesJsonAndTicketHmacTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U07;

    // 1. Standard SHA-256 vectors (NIST FIPS 180-4)
    TestEqual(TEXT("SHA256 empty"), Sha256Hex(TEXT("")),
        TEXT("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    TestEqual(TEXT("SHA256 abc"), Sha256Hex(TEXT("abc")),
        TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));

    // 2. Standard HMAC-SHA256 vector (RFC 4231 Test Case 2)
    {
        const char* Key = "Jefe";
        const char* Data = "what do ya want for nothing?";
        uint8 Mac[32];
        HmacSha256(reinterpret_cast<const uint8*>(Key), 4, reinterpret_cast<const uint8*>(Data), 28, Mac);
        TestEqual(TEXT("RFC 4231 HMAC-SHA256"), BytesToHex(Mac, 32).ToLower(),
            TEXT("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    }

    // 3. Exact Python Backend/U07/security.py <-> C++ JoinTicket parity
    const FString Secret = TEXT("u07-test-hmac-secret-vector-123456");
    const FString PythonSignedTicket = TEXT("eyJhY2MiOiJhY2MtMDAxIiwiY2lkIjoiY2lkLTAwMSIsImV4cCI6MTc5NzA3MDAzMCwiaWF0IjoxNzk3MDcwMDAwLCJqdGkiOiJqdGktY3Jvc3MtbGFuZy0wMDEiLCJzaWQiOiJzaWQtMDAxIiwic3J2Ijoic3J2X2xvY2FsXzAxIiwidiI6MX0.fHAjxzHB4bpthnYhunrhmGLtJOSTGbteiU4YbPzatoM");

    FU07JoinTicketPayload ExpectedPayload;
    ExpectedPayload.Version = 1;
    ExpectedPayload.Jti = TEXT("jti-cross-lang-001");
    ExpectedPayload.AccountId = TEXT("acc-001");
    ExpectedPayload.SessionId = TEXT("sid-001");
    ExpectedPayload.CharacterId = TEXT("cid-001");
    ExpectedPayload.ServerId = TEXT("srv_local_01");
    ExpectedPayload.IssuedAtEpoch = 1797070000;
    ExpectedPayload.ExpiresAtEpoch = 1797070030;

    TestEqual(TEXT("C++ SignJoinTicket matches Python security.py byte-for-byte"),
        SignJoinTicket(ExpectedPayload, Secret), PythonSignedTicket);

    FU07JoinTicketPayload Verified;
    FU07ApiError Err;
    TestTrue(TEXT("VerifyJoinTicket accepts valid Python ticket"),
        VerifyJoinTicket(PythonSignedTicket, Secret, TEXT("srv_local_01"), 1797070010.0, 2.0, Verified, Err));
    TestEqual(TEXT("Verified jti"), Verified.Jti, ExpectedPayload.Jti);
    TestEqual(TEXT("Verified acc"), Verified.AccountId, ExpectedPayload.AccountId);
    TestEqual(TEXT("Verified sid"), Verified.SessionId, ExpectedPayload.SessionId);
    TestEqual(TEXT("Verified cid"), Verified.CharacterId, ExpectedPayload.CharacterId);
    TestEqual(TEXT("Verified srv"), Verified.ServerId, ExpectedPayload.ServerId);
    TestEqual(TEXT("Verified exp"), Verified.ExpiresAtEpoch, ExpectedPayload.ExpiresAtEpoch);

    // Within 2s clock skew -> accepted
    TestTrue(TEXT("Accepted within +1.5s clock skew"),
        VerifyJoinTicket(PythonSignedTicket, Secret, TEXT("srv_local_01"), 1797070031.5, 2.0, Verified, Err));

    // Expired beyond 2s clock skew -> ERR_TICKET_EXPIRED
    TestFalse(TEXT("Rejected when expired beyond skew"),
        VerifyJoinTicket(PythonSignedTicket, Secret, TEXT("srv_local_01"), 1797070033.0, 2.0, Verified, Err));
    TestEqual(TEXT("Expired code"), Err.Code, TEXT("ERR_TICKET_EXPIRED"));

    // Wrong server ID -> ERR_TICKET_INVALID
    TestFalse(TEXT("Rejected for wrong target server"),
        VerifyJoinTicket(PythonSignedTicket, Secret, TEXT("srv_other_02"), 1797070010.0, 2.0, Verified, Err));
    TestEqual(TEXT("Wrong server code"), Err.Code, TEXT("ERR_TICKET_INVALID"));

    // Tampered 1 character in signature -> ERR_TICKET_INVALID
    FString TamperedSig = PythonSignedTicket;
    TamperedSig[TamperedSig.Len() - 1] = (TamperedSig[TamperedSig.Len() - 1] == TEXT('M')) ? TEXT('N') : TEXT('M');
    TestFalse(TEXT("Rejected on 1-char signature tamper"),
        VerifyJoinTicket(TamperedSig, Secret, TEXT("srv_local_01"), 1797070010.0, 2.0, Verified, Err));
    TestEqual(TEXT("Tampered sig code"), Err.Code, TEXT("ERR_TICKET_INVALID"));

    // Tampered 1 character in payload -> ERR_TICKET_INVALID
    FString TamperedPayload = PythonSignedTicket;
    TamperedPayload[4] = (TamperedPayload[4] == TEXT('c')) ? TEXT('d') : TEXT('c');
    TestFalse(TEXT("Rejected on 1-char payload tamper"),
        VerifyJoinTicket(TamperedPayload, Secret, TEXT("srv_local_01"), 1797070010.0, 2.0, Verified, Err));
    TestEqual(TEXT("Tampered payload code"), Err.Code, TEXT("ERR_TICKET_INVALID"));

    // Wrong secret -> ERR_TICKET_INVALID
    TestFalse(TEXT("Rejected with wrong HMAC secret"),
        VerifyJoinTicket(PythonSignedTicket, TEXT("wrong-secret-000000000000"), TEXT("srv_local_01"), 1797070010.0, 2.0, Verified, Err));
    TestEqual(TEXT("Wrong secret code"), Err.Code, TEXT("ERR_TICKET_INVALID"));

    // 4. CharacterSnapshot JSON round-trip
    FU07CharacterSnapshot Orig;
    Orig.CharacterId = TEXT("char-uuid-01");
    Orig.AccountId = TEXT("acc-uuid-01");
    Orig.Name = TEXT("CoXaHero");
    Orig.Appearance = { 2, 5, 3, 1 };
    Orig.Profession = 1;
    Orig.SpecTag = 2;
    Orig.SlotCodes = { 5001, 5202, 5201, 5004, 5005, 5006, 5007, 5008 };
    Orig.BuildRevision = 4;
    Orig.Level = 3;
    Orig.XP = 140;
    Orig.SkillPointsUnspent = 2;
    Orig.RespawnMap = TEXT("/Game/AnimeMMORPG/Maps/L_NetworkLab");
    Orig.RespawnAnchorId = TEXT("SAFE_HUB_DEFAULT");
    Orig.bHasLastSafePos = true;
    Orig.LastSafePosCm = FVector(14000., -1200., 98.15);
    Orig.LastSafeYaw = 90.f;
    Orig.StateVersion = 11;
    Orig.bActiveSession = true;
    Orig.Wallets.Add({ TEXT("gold"), 425 });
    FU07ItemInstance OverflowItem;
    OverflowItem.ItemInstanceId = TEXT("item-inst-99");
    OverflowItem.ItemDefId = TEXT("MAT_SCRAP_IRON_01");
    OverflowItem.Container = TEXT("reward_overflow");
    OverflowItem.bHasSlotIndex = false;
    OverflowItem.Quantity = 12;
    Orig.Items.Add(OverflowItem);
    FU07QuestRecord QRec;
    QRec.QuestDefId = TEXT("Q_U07_SMOKE_01");
    QRec.Status = TEXT("completed");
    QRec.ProgressJson = TEXT("{\"kills\":3}");
    Orig.Quests.Add(QRec);

    const FString SnapJson = SerializeJsonObject(CharacterSnapshotToJsonObject(Orig));
    FU07CharacterSnapshot Decoded;
    TestTrue(TEXT("CharacterSnapshotFromJsonObject succeeds"), CharacterSnapshotFromJsonObject(ParseJsonObject(SnapJson), Decoded));
    TestEqual(TEXT("Roundtrip char_id"), Decoded.CharacterId, Orig.CharacterId);
    TestEqual(TEXT("Roundtrip name"), Decoded.Name, Orig.Name);
    TestTrue(TEXT("Roundtrip appearance"), Decoded.Appearance == Orig.Appearance);
    TestEqual(TEXT("Roundtrip profession"), Decoded.Profession, Orig.Profession);
    TestEqual(TEXT("Roundtrip spec_tag"), Decoded.SpecTag, Orig.SpecTag);
    TestEqual(TEXT("Roundtrip slot count"), Decoded.SlotCodes.Num(), 8);
    TestEqual(TEXT("Roundtrip slot[1]"), Decoded.SlotCodes[1], 5202u);
    TestEqual(TEXT("Roundtrip gold"), Decoded.GetGold(), 425ll);
    TestEqual(TEXT("Roundtrip items count"), Decoded.Items.Num(), 1);
    TestFalse(TEXT("Roundtrip overflow slot_index is null"), Decoded.Items[0].bHasSlotIndex);
    TestEqual(TEXT("Roundtrip quests count"), Decoded.Quests.Num(), 1);
    TestEqual(TEXT("Roundtrip quest status"), Decoded.Quests[0].Status, TEXT("completed"));

    // 5. TransactionRequest JSON round-trip & Envelope error parsing
    FU07TransactionRequest TxReq;
    TxReq.IdempotencyKey = TEXT("reward:encounter:enc01:char:char01");
    TxReq.CharacterId = TEXT("char-uuid-01");
    TxReq.LeaseId = TEXT("lease-uuid-01");
    TxReq.LeaseEpoch = 2;
    TxReq.TxType = TEXT("reward_grant");
    TxReq.Reason = TEXT("test_reward");
    TxReq.Operations.Add(FU07TransactionOp::MakeGrantCurrency(TEXT("gold"), 250));
    TxReq.Operations.Add(FU07TransactionOp::MakeGrantItem(TEXT("MAT_SCRAP_IRON_01"), 5, true, false));
    TxReq.Operations.Add(FU07TransactionOp::MakeGrantXp(120));
    TxReq.Operations.Add(FU07TransactionOp::MakeUpdateBuild(1, 2, Orig.SlotCodes, 4));

    const FString TxJson = SerializeJsonObject(TransactionRequestToJsonObject(TxReq));
    FU07TransactionRequest TxDecoded;
    TestTrue(TEXT("TransactionRequest roundtrip"), TransactionRequestFromJsonObject(ParseJsonObject(TxJson), TxDecoded));
    TestEqual(TEXT("Tx idempotency_key"), TxDecoded.IdempotencyKey, TxReq.IdempotencyKey);
    TestEqual(TEXT("Tx ops count"), TxDecoded.Operations.Num(), 4);
    TestEqual(TEXT("Tx op[0] amount"), TxDecoded.Operations[0].Amount, 250ll);
    TestEqual(TEXT("Tx op[1] item"), TxDecoded.Operations[1].ItemDefId, TEXT("MAT_SCRAP_IRON_01"));
    TestEqual(TEXT("Tx op[3] spec"), TxDecoded.Operations[3].SpecTag, uint8(2));

    TSharedPtr<FJsonObject> EnvData;
    FU07ApiError EnvErr;
    const FString ErrBody = TEXT("{\"ok\":false,\"request_id\":\"req_abc123\",\"error\":{\"code\":\"ERR_CHARACTER_ALREADY_ACTIVE\",\"message\":\"Nhân vật đang online.\",\"retryable\":true}}");
    TestFalse(TEXT("409 envelope parses as error"), ParseApiEnvelope(409, ErrBody, EnvData, EnvErr));
    TestEqual(TEXT("Error code"), EnvErr.Code, TEXT("ERR_CHARACTER_ALREADY_ACTIVE"));
    TestTrue(TEXT("Error retryable"), EnvErr.bRetryable);
    TestEqual(TEXT("Request ID"), EnvErr.RequestId, TEXT("req_abc123"));

    // 6. Secret redaction helper
    const FString Sensitive = TEXT("header=SuperSecretServerKey999 token=BearTokenXYZ123");
    const FString Redacted = RedactSecretsForLog(Sensitive, { TEXT("SuperSecretServerKey999"), TEXT("BearTokenXYZ123") });
    TestFalse(TEXT("Server key redacted"), Redacted.Contains(TEXT("SuperSecretServerKey999")));
    TestFalse(TEXT("Bearer token redacted"), Redacted.Contains(TEXT("BearTokenXYZ123")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU07BuildHydrationAndCosmeticZeroImpactTest,
    "AnimeMMORPG.U07.B.BuildHydrationAndCosmeticZeroImpact",
    U07BFlags)

bool FU07BuildHydrationAndCosmeticZeroImpactTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U06;

    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Test world created"), World);
    if (!World) return false;

    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    Wrapper.BeginPlayInTestWorld();
    for (int32 I = 0; I < 4; ++I) Wrapper.TickTestWorld(1.f / 60.f);

    const FTransform SpawnX(FRotator::ZeroRotator, FVector(0., 0., 120.));
    AU01Character* Pawn = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), SpawnX);
    TestNotNull(TEXT("Spawned AU01Character"), Pawn);
    if (!Pawn) return false;
    Pawn->NetworkPawnId = FGuid(707, 2, 1, 1);
    Pawn->FinishSpawning(SpawnX);
    AAIController* AI = World->SpawnActor<AAIController>();
    AI->Possess(Pawn);

    // Deliberately put pawn OUTSIDE SafeZone and IN active match to prove login hydration does not require SafeZone.
    Pawn->Combat->SetSafeZoneAuthority(false);
    Pawn->Combat->SetInActiveMatchAuthority(true);
    const double Now = World->GetTimeSeconds();

    // 1. Hydrate Co Xa (SpecB: Trap) from persistence
    const TArray<uint32> CoXaSpecBSlots = { 5001, 5202, 5201, 5004, 5005, 5006, 5007, 5008 };
    FString Reason;
    TestTrue(TEXT("Hydrate CoXa SpecB succeeds outside SafeZone"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::CoXa, ESpecTag::SpecB, CoXaSpecBSlots, 7, Now, Reason));
    {
        const auto& L = Pawn->Combat->GetU06Loadout();
        const auto& R = Pawn->Combat->GetU06ResourceState();
        TestEqual(TEXT("Profession is CoXa"), L.Profession, uint8(EProfession::CoXa));
        TestEqual(TEXT("Spec is SpecB"), L.Spec, uint8(ESpecTag::SpecB));
        TestEqual(TEXT("LoadoutRevision hydrated to 7"), L.LoadoutRevision, uint64(7));
        TestFalse(TEXT("CoXa has 0 Guard"), L.bHasGuard);
        TestFalse(TEXT("CoXa has 0 Parry"), L.bHasParry);
        TestTrue(TEXT("CoXa uses Ammo"), L.bUsesAmmo);
        TestEqual(TEXT("CoXa MaxAmmo == 8"), R.MaxAmmo, 8);
        TestEqual(TEXT("CoXa CurrentAmmo == 8"), R.CurrentAmmo, 8);
        TestEqual(TEXT("Slot 1 hydrated to CX_VungMin (5202)"), L.SlotCodes[1], 5202u);
    }

    // 2. Hydrate Kiem Vu (SpecA: Counter) from persistence
    const TArray<uint32> KiemVuSpecASlots = { 4001, 4002, 4102, 4101, 4005, 4006, 4007, 4008 };
    TestTrue(TEXT("Hydrate KiemVu SpecA succeeds"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::SpecA, KiemVuSpecASlots, 9, Now, Reason));
    {
        const auto& L = Pawn->Combat->GetU06Loadout();
        TestEqual(TEXT("Profession is KiemVu"), L.Profession, uint8(EProfession::KiemVu));
        TestEqual(TEXT("Spec is SpecA"), L.Spec, uint8(ESpecTag::SpecA));
        TestEqual(TEXT("LoadoutRevision hydrated to 9"), L.LoadoutRevision, uint64(9));
        TestTrue(TEXT("KiemVu has Guard"), L.bHasGuard);
        TestTrue(TEXT("KiemVu has Parry"), L.bHasParry);
        TestFalse(TEXT("KiemVu has 0 Ammo"), L.bUsesAmmo);
    }

    // 3. Reject corrupted/invalid persisted loadouts without mutating current state
    const TArray<uint32> DuplicateSlots = { 4001, 4001, 4102, 4101, 4005, 4006, 4007, 4008 };
    TestFalse(TEXT("Reject duplicate slot codes"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::SpecA, DuplicateSlots, 10, Now, Reason));

    const TArray<uint32> CrossClassSlots = { 5001, 4002, 4102, 4101, 4005, 4006, 4007, 4008 };
    TestFalse(TEXT("Reject CoXa skill inside KiemVu build"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::SpecA, CrossClassSlots, 10, Now, Reason));

    const TArray<uint32> WrongSpecSlots = { 4001, 4002, 4003, 4201, 4005, 4006, 4202, 4008 }; // SpecB skills for SpecA
    TestFalse(TEXT("Reject SpecB skill inside SpecA build"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::SpecA, WrongSpecSlots, 10, Now, Reason));

    const TArray<uint32> ShortSlots = { 4001, 4002, 4003, 4004, 4005, 4006, 4007 };
    TestFalse(TEXT("Reject < 8 slots"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::KiemVu, ESpecTag::Base, ShortSlots, 10, Now, Reason));

    TestFalse(TEXT("Reject Monster profession"),
        Pawn->Combat->HydrateLoadoutFromPersistence(EProfession::Monster, ESpecTag::Base, KiemVuSpecASlots, 10, Now, Reason));

    // Confirm failed hydrations left KiemVu SpecA rev 9 intact
    TestEqual(TEXT("Loadout untouched after rejections"), Pawn->Combat->GetU06Loadout().LoadoutRevision, uint64(9));

    // 4. Cosmetic appearance has ZERO combat / capsule / hurtbox impact across presets
    const auto BaseVital = Pawn->Vital->GetSnapshot();
    const double BaseAttackFactor = Pawn->Vital->GetAttackFactor();
    const double BaseDefenseBonus = Pawn->Combat->GetU06ResourceState().DefenseBonus;
    const float BaseCapR = Pawn->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
    const float BaseCapH = Pawn->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const float BaseWalk = Pawn->GetCharacterMovement()->MaxWalkSpeed;

    TArray<UU02HurtboxComponent*> Hurtboxes;
    Pawn->GetComponents(Hurtboxes);
    TestEqual(TEXT("Pawn has 2 hurtboxes"), Hurtboxes.Num(), 2);
    TArray<float> BaseHurtRadii;
    TArray<FVector> BaseHurtLocs;
    for (const auto* H : Hurtboxes)
    {
        BaseHurtRadii.Add(H->GetUnscaledSphereRadius());
        BaseHurtLocs.Add(H->GetRelativeLocation());
    }

    for (int32 Body = 0; Body <= 2; ++Body)
    {
        for (int32 Hair = 0; Hair <= 3; ++Hair)
        {
            FU07RepCharacterIdentity Id;
            Id.bHasPersistenceIdentity = true;
            Id.CharacterId = TEXT("char-cosmetic-check");
            Id.CharacterName = TEXT("CosmeticCheck");
            Id.Level = 5;
            Id.Appearance = { Body, (Body * 2 + Hair) % 8, (Body + Hair * 2) % 8, Hair };
            Pawn->SetU07CharacterIdentity(Id);

            const auto CurVital = Pawn->Vital->GetSnapshot();
            TestEqual(TEXT("MaxHP unchanged by cosmetic"), CurVital.MaxHP, BaseVital.MaxHP);
            TestEqual(TEXT("HP unchanged by cosmetic"), CurVital.HP, BaseVital.HP);
            TestEqual(TEXT("AttackFactor unchanged by cosmetic"), Pawn->Vital->GetAttackFactor(), BaseAttackFactor);
            TestEqual(TEXT("DefenseBonus unchanged by cosmetic"), Pawn->Combat->GetU06ResourceState().DefenseBonus, BaseDefenseBonus);
            TestEqual(TEXT("CapsuleRadius unchanged"), Pawn->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), BaseCapR);
            TestEqual(TEXT("CapsuleHalfHeight unchanged"), Pawn->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), BaseCapH);
            TestEqual(TEXT("MaxWalkSpeed unchanged"), Pawn->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
            for (int32 HI = 0; HI < Hurtboxes.Num(); ++HI)
            {
                TestEqual(TEXT("Hurtbox radius unchanged"), Hurtboxes[HI]->GetUnscaledSphereRadius(), BaseHurtRadii[HI]);
                TestEqual(TEXT("Hurtbox location unchanged"), Hurtboxes[HI]->GetRelativeLocation(), BaseHurtLocs[HI]);
            }
            if (Pawn->U07CosmeticHairAccent)
                TestEqual(TEXT("Hair accent NoCollision"), Pawn->U07CosmeticHairAccent->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
            if (Pawn->U07CosmeticBodyAccent)
                TestEqual(TEXT("Body accent NoCollision"), Pawn->U07CosmeticBodyAccent->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU07OptInZeroRegressionGuardTest,
    "AnimeMMORPG.U07.B.OptInZeroRegressionGuard",
    U07BFlags)

bool FU07OptInZeroRegressionGuardTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Wrapper;
    Wrapper.CreateTestWorld(EWorldType::Game);
    UWorld* World = Wrapper.GetTestWorld();
    TestNotNull(TEXT("Test world created"), World);
    if (!World) return false;

    UGameInstance* GI = World->GetGameInstance();
    TestNotNull(TEXT("GameInstance present"), GI);
    UU07BackendSubsystem* Sub = GI ? GI->GetSubsystem<UU07BackendSubsystem>() : nullptr;
    TestNotNull(TEXT("UU07BackendSubsystem registered"), Sub);
    if (!Sub) return false;

    // Without -U07BackendUrl=, U07 persistence stays strictly dormant (0 network calls).
    TestFalse(TEXT("Backend not configured by default"), Sub->IsBackendConfigured());
    TestFalse(TEXT("Server persistence disabled by default"), Sub->IsServerPersistenceEnabled());
    TestFalse(TEXT("Auto Boot UI disabled by default"), Sub->ShouldAutoShowAuthFlowOnBoot());
    TestFalse(TEXT("No active account session by default"), Sub->HasActiveAccountSession());

    // Local control settings remain independent from online persistence.
    const AnimeMMORPG::U01::FPreferences Defaults;
    TestEqual(TEXT("Local default sensitivity intact"), Defaults.Sensitivity, 1.0f);
    TestTrue(TEXT("Local default right shoulder intact"), Defaults.bRightShoulder);

    // Offline pawn starts with bHasPersistenceIdentity == false and cosmetic accents hidden.
    Wrapper.BeginPlayInTestWorld();
    AU01Character* Pawn = World->SpawnActor<AU01Character>(AU01Character::StaticClass(), FTransform(FVector(0., 0., 120.)));
    TestNotNull(TEXT("Spawned offline AU01Character"), Pawn);
    if (Pawn)
    {
        TestFalse(TEXT("Offline pawn has no U07 persistence identity"), Pawn->U07Identity.bHasPersistenceIdentity);
        if (Pawn->U07CosmeticHairAccent)
            TestFalse(TEXT("Offline hair accent hidden"), Pawn->U07CosmeticHairAccent->IsVisible());
        if (Pawn->U07CosmeticBodyAccent)
            TestFalse(TEXT("Offline body accent hidden"), Pawn->U07CosmeticBodyAccent->IsVisible());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FU07RewardAndQuestTransactionCodecTest,
    "AnimeMMORPG.U07.C.RewardAndQuestTransactionCodec",
    U07BFlags)

bool FU07RewardAndQuestTransactionCodecTest::RunTest(const FString& Parameters)
{
    using namespace AnimeMMORPG::U07;

    // 1. Multi-op composite transaction (reward + quest + respawn) round-trip
    FU07TransactionRequest Req;
    Req.IdempotencyKey = TEXT("reward:encounter:enc-u07c-01:char:char-01");
    Req.CharacterId = TEXT("char-01");
    Req.LeaseId = TEXT("lease-01");
    Req.LeaseEpoch = 3;
    Req.TxType = TEXT("composite");
    Req.Reason = TEXT("u07c_resilience_probe");
    Req.Operations.Add(FU07TransactionOp::MakeGrantCurrency(TEXT("gold"), 250));
    Req.Operations.Add(FU07TransactionOp::MakeGrantItem(TEXT("MAT_SCRAP_IRON_01"), 5, true, false));
    Req.Operations.Add(FU07TransactionOp::MakeGrantXp(120));
    Req.Operations.Add(FU07TransactionOp::MakeUpdateQuest(TEXT("Q_U07_SMOKE_01"), TEXT("completed"), TEXT("{\"stage\":2}")));
    Req.Operations.Add(FU07TransactionOp::MakeUpdateRespawn(TEXT("/Game/AnimeMMORPG/Maps/L_NetworkLab"), TEXT("SAFE_HUB_DEFAULT"), FVector(14000., -1200., 98.15), 0.f));

    const FString JsonText = SerializeJsonObject(TransactionRequestToJsonObject(Req));
    FU07TransactionRequest Decoded;
    TestTrue(TEXT("Composite tx roundtrip"), TransactionRequestFromJsonObject(ParseJsonObject(JsonText), Decoded));
    TestEqual(TEXT("Composite ops count"), Decoded.Operations.Num(), 5);
    TestEqual(TEXT("Quest op def id"), Decoded.Operations[3].QuestDefId, TEXT("Q_U07_SMOKE_01"));
    TestEqual(TEXT("Quest op status"), Decoded.Operations[3].QuestStatus, TEXT("completed"));
    TestEqual(TEXT("Respawn op anchor"), Decoded.Operations[4].RespawnAnchorId, TEXT("SAFE_HUB_DEFAULT"));

    // 2. Receipt decoding for original commit and idempotent replay
    const FString ReplayBody = TEXT("{\"ok\":true,\"request_id\":\"req_rep1\",\"data\":{\"tx_id\":\"tx-99\",\"idempotency_key\":\"reward:encounter:enc-u07c-01:char:char-01\",\"idempotent_replay\":true,\"character_id\":\"char-01\",\"state_version\":5,\"build_revision\":2,\"level\":2,\"xp\":20,\"skill_points_unspent\":1,\"wallets\":{\"gold\":250}}}");
    TSharedPtr<FJsonObject> Data;
    FU07ApiError Err;
    TestTrue(TEXT("Replay envelope ok"), ParseApiEnvelope(200, ReplayBody, Data, Err));
    FU07TransactionReceipt Receipt;
    TestTrue(TEXT("Receipt parsed"), TransactionReceiptFromJsonObject(Data, Receipt));
    TestTrue(TEXT("Receipt marks idempotent_replay=true"), Receipt.bIdempotentReplay);
    TestEqual(TEXT("Receipt gold == 250"), Receipt.GetGold(), 250ll);
    TestEqual(TEXT("Receipt level == 2"), Receipt.Level, 2);
    TestEqual(TEXT("Receipt skill_points == 1"), Receipt.SkillPointsUnspent, 1);

    // 3. Conflict & Fencing error envelopes (409 ERR_IDEMPOTENCY_CONFLICT / ERR_LEASE_FENCED)
    const FString ConflictBody = TEXT("{\"ok\":false,\"request_id\":\"req_conf1\",\"error\":{\"code\":\"ERR_IDEMPOTENCY_CONFLICT\",\"message\":\"Payload không khớp.\",\"retryable\":false}}");
    TestFalse(TEXT("Conflict envelope fails"), ParseApiEnvelope(409, ConflictBody, Data, Err));
    TestEqual(TEXT("Conflict code"), Err.Code, TEXT("ERR_IDEMPOTENCY_CONFLICT"));
    TestFalse(TEXT("Conflict not retryable"), Err.bRetryable);

    const FString FencedBody = TEXT("{\"ok\":false,\"request_id\":\"req_fen1\",\"error\":{\"code\":\"ERR_LEASE_FENCED\",\"message\":\"Lease epoch cũ.\",\"retryable\":false}}");
    TestFalse(TEXT("Fenced envelope fails"), ParseApiEnvelope(409, FencedBody, Data, Err));
    TestEqual(TEXT("Fenced code"), Err.Code, TEXT("ERR_LEASE_FENCED"));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
