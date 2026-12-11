#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02VitalComponent.h"
#include "U03/U03ActionModel.h"
#include "U03/U03TelegraphComponent.h"
#include "U06/U06SkillTypes.h"
#include "U06/U06KiemVuCatalog.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

struct FU06BAccess
{
    static AnimeMMORPG::U03::FTimelineModel* Model(UU02CombatComponent* C) { return C ? C->Model.Get() : nullptr; }
};

namespace
{
using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;

constexpr auto U06BFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

struct FU06BWorld : FTestWorldWrapper
{
    UWorld* World = nullptr;
    UU02CollisionWorld* Collision = nullptr;
    double At = 0.;

    FU06BWorld()
    {
        CreateTestWorld(EWorldType::Game);
        World = GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        AddSolidBox(FVector(0, 0, -50), FVector(20000, 20000, 50));
        BeginPlayInTestWorld();
        for (int32 I = 0; I < 10; ++I) TickTestWorld(1.f / 60.f);
        At = World->GetTimeSeconds();
        Collision = World->GetSubsystem<UU02CollisionWorld>();
        Collision->FixtureCritRoll = 0.5; // deterministic non-crit
        Collision->bCharacterFixtureTargets = true;
    }

    AActor* AddSolidBox(FVector Center, FVector HalfExtent)
    {
        auto* A = World->SpawnActor<AActor>();
        auto* Shape = NewObject<UBoxComponent>(A);
        A->SetRootComponent(Shape);
        Shape->SetBoxExtent(HalfExtent);
        Shape->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Shape->SetCollisionResponseToAllChannels(ECR_Block);
        Shape->RegisterComponent();
        A->SetActorLocation(Center);
        return A;
    }

    AU01Character* SpawnKiemVu(FVector Pos, uint32 GuidWordA, double Yaw = 0.)
    {
        FTransform X(FRotator(0., Yaw, 0.), Pos);
        auto* C = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
        C->NetworkPawnId = FGuid(GuidWordA, 602, 1, 1);
        C->FinishSpawning(X);
        auto* AI = World->SpawnActor<AAIController>();
        AI->Possess(C);
        C->Combat->SetControlPlaying(true);
        C->GetU01Movement()->SetMovementMode(MOVE_Walking);
        C->GetMesh()->SetAnimInstanceClass(nullptr);
        return C;
    }

    void Drain(double OffsetSeconds) { Collision->DrainAt(At + OffsetSeconds); }

    void StepDrain(double FromOffset, double ToOffset, int32 Hz)
    {
        const double Dt = 1. / double(Hz);
        double Cur = FromOffset;
        while (Cur + Dt < ToOffset - 1.e-9)
        {
            Cur += Dt;
            Drain(Cur);
        }
        Drain(ToOffset);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06BKiemVuTenSkills, "AnimeMMORPG.U06.B.KiemVuTenSkillsAndSlots", U06BFlags)
bool FU06BKiemVuTenSkills::RunTest(const FString&)
{
    // 1. Catalog & default 8-of-10 slot invariants
    const auto Catalog = BuildKiemVuCatalog();
    TestEqual(TEXT("KiemVu catalog has 14 definitions (10 base + 2 SpecA + 2 SpecB)"), Catalog.Num(), 14);
    for (const auto& Def : Catalog)
        TestTrue(*FString::Printf(TEXT("Skill %s is valid"), *Def.Id.Name.ToString()), Def.IsValid());

    FSkillRegistry Reg;
    RegisterKiemVuCatalog(Reg);
    const auto BasePool = Reg.AllowedPool(EProfession::KiemVu, ESpecTag::Base);
    TestEqual(TEXT("Base KiemVu pool has exactly 10 skills"), BasePool.Num(), 10);
    const auto DefSlots = DefaultKiemVuSlots(ESpecTag::Base);
    FString Why;
    TestTrue(TEXT("Default 8 KiemVu slots pass validation"), FLoadoutState::ValidateSlots(DefSlots, BasePool, Why));

    // Verify reserve skills KV_KiemKhi and KV_ChanKiem exist in pool but not in default 8
    auto PoolHas = [&](uint32 Code) { return BasePool.ContainsByPredicate([&](const FSkillId& Id) { return Id.Code == Code; }); };
    auto SlotsHas = [&](uint32 Code) { return DefSlots.ContainsByPredicate([&](const FSkillId& Id) { return Id.Code == Code; }); };
    TestTrue(TEXT("KV_KiemKhi in Base pool"), PoolHas(KiemVuCode::KiemKhi));
    TestTrue(TEXT("KV_ChanKiem in Base pool"), PoolHas(KiemVuCode::ChanKiem));
    TestFalse(TEXT("KV_KiemKhi is reserve"), SlotsHas(KiemVuCode::KiemKhi));
    TestFalse(TEXT("KV_ChanKiem is reserve"), SlotsHas(KiemVuCode::ChanKiem));

    // Verify telegraph builders (non-color-only double frame for unblockable & 180-deg cone)
    const auto SingleBox = UU03TelegraphComponent::BoxSegments(FVector::ZeroVector, 0., FVector(130, 0, 90), FVector(130, 45, 90), 2.f, false);
    const auto DoubleBox = UU03TelegraphComponent::BoxSegments(FVector::ZeroVector, 0., FVector(130, 0, 90), FVector(130, 45, 90), 2.f, true);
    const auto ConeSegs = UU03TelegraphComponent::ConeSegments(FVector::ZeroVector, 0., 240., 90., 180., 2.f, false);
    TestTrue(TEXT("Double-frame unblockable telegraph adds extra structural geometry"), DoubleBox.Num() > SingleBox.Num());
    TestTrue(TEXT("Cone telegraph generates non-empty 3D segments"), ConeSegs.Num() >= 24);

    // 2. Spawned player auto-initializes KiemVu 8 default slots + Q HuTram & E PhaThe U03 parity
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 101, 0.);
        auto* Enemy = W.SpawnKiemVu(FVector(150, 0, 98.15), 102, 180.);
        TestEqual(TEXT("Auto-loaded 8 slots on BeginPlay"), KV->Combat->GetU06Loadout().SlotCodes.Num(), 8);
        TestEqual(TEXT("Slot 0 is KV_HuTram"), KV->Combat->GetU06Loadout().SlotCodes[0], KiemVuCode::HuTram);
        TestEqual(TEXT("Slot 1 is KV_PhaThe"), KV->Combat->GetU06Loadout().SlotCodes[1], KiemVuCode::PhaThe);

        // Slot 0 (KV_HuTram): Feint in startup works, spends Energy 20 & CD 4s without refund
        KV->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
        W.Drain(0.);
        TestEqual(TEXT("KV_HuTram accepted"), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));
        TestEqual(TEXT("KV_HuTram spends 20 energy"), KV->Combat->GetCombatSnapshot().Energy, 80.);
        W.Drain(0.15); // inside 0.30s startup
        KV->Combat->SubmitSkillSlotIntent(0, 2, W.At + 0.15, 0.); // Feint
        W.Drain(0.15);
        TestEqual(TEXT("KV_HuTram Feint accepted"), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));
        TestEqual(TEXT("Feint sequence incremented"), KV->Combat->GetCombatSnapshot().FeintSequence, 1ull);
        W.Drain(0.50);
        TestEqual(TEXT("Feinted KV_HuTram deals 0 dmg"), Enemy->Vital->GetSnapshot().HP, 1000);

        // Slot 1 (KV_PhaThe): Direct hit interrupts enemy startup (while Enemy starts KV_PhaGiap 0.46s startup)
        Enemy->Combat->SubmitSkillSlotIntent(7, 1, W.At + 1.5, 180.); // KV_PhaGiap startup 0.46s
        KV->Combat->SubmitSkillSlotIntent(1, 3, W.At + 1.5, 0.);      // KV_PhaThe active at +0.25s
        W.Drain(1.5);
        W.Drain(1.85);
        TestEqual(TEXT("KV_PhaThe deals 80 raw"), Enemy->Vital->GetSnapshot().HP, 920);
        TestEqual(TEXT("KV_PhaThe interrupts enemy startup"), Enemy->Combat->GetCombatSnapshot().InterruptSequence, 1ull);
        W.Drain(2.30);
        TestEqual(TEXT("Interrupted KV_PhaGiap deals 0 dmg to KV"), KV->Vital->GetSnapshot().HP, 1000);
    }

    // 3. KV_TruyPhong (5m dash + 90 dmg, wall blocks dash) & KV_ThoatThan (55 dmg + 4m retreat, 0 i-frame)
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 111, 0.);
        auto* Target = W.SpawnKiemVu(FVector(600, 0, 98.15), 112, 180.);
        KV->Combat->SubmitSkillSlotIntent(2, 1, W.At, 0.); // R = KV_TruyPhong
        W.Drain(0.);
        W.StepDrain(0., 0.70, 60);
        TestTrue(TEXT("KV_TruyPhong dashes ~5m forward"), KV->GetActorLocation().X > 460. && KV->GetActorLocation().X < 540.);
        TestEqual(TEXT("KV_TruyPhong lands 90 dmg after closing gap"), Target->Vital->GetSnapshot().HP, 1000 - 90);

        // KV_ThoatThan (slot 6): slash 55 + retreat 4m backward
        const double XBefore = KV->GetActorLocation().X;
        KV->Combat->SubmitSkillSlotIntent(6, 2, W.At + 1.0, 0.);
        W.Drain(1.0);
        W.StepDrain(1.0, 1.65, 60);
        TestEqual(TEXT("KV_ThoatThan lands 55 dmg"), Target->Vital->GetSnapshot().HP, 1000 - 90 - 55);
        TestTrue(TEXT("KV_ThoatThan retreats ~4m backward"), (XBefore - KV->GetActorLocation().X) > 370. && (XBefore - KV->GetActorLocation().X) < 430.);
    }

    // 4. KV_LienTram (3 hits: 40+45+65 = 150 direct; vs Guard = 75 posture drain + chip)
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 121, 0.);
        auto* DirectTarget = W.SpawnKiemVu(FVector(150, 0, 98.15), 122, 180.);
        KV->Combat->SubmitSkillSlotIntent(4, 1, W.At, 0.); // 1 = KV_LienTram
        W.Drain(0.);
        W.StepDrain(0., 1.0, 60);
        TestEqual(TEXT("KV_LienTram direct 3 hits = 150 dmg"), DirectTarget->Vital->GetSnapshot().HP, 1000 - 150);

        FU06BWorld W2;
        auto* KV2 = W2.SpawnKiemVu(FVector(0, 0, 98.15), 123, 0.);
        auto* Blocker = W2.SpawnKiemVu(FVector(150, 0, 98.15), 124, 180.);
        Blocker->Combat->SubmitCombatIntent(ECommand::Guard, 1, W2.At, 180.);
        W2.Drain(0.);
        W2.Drain(0.20); // past 0.12s parry window -> pure block
        KV2->Combat->SubmitSkillSlotIntent(4, 1, W2.At + 0.20, 0.);
        W2.Drain(0.20);
        W2.StepDrain(0.20, 1.20, 60);
        TestEqual(TEXT("KV_LienTram drains 75 posture against guard"), Blocker->Combat->GetCombatSnapshot().Posture, 25.);
        TestEqual(TEXT("KV_LienTram 30% chip (12+14+20=46)"), Blocker->Vital->GetSnapshot().HP, 1000 - 46);
    }

    // 5. KV_HoanhTao (180-deg cone R=2.4m hits side flank, rejects rear, Feint enabled)
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 131, 0.);
        auto* FlankLeft = W.SpawnKiemVu(FVector(35, -200, 98.15), 132, 90.);   // ~80 deg left, dist 203cm < 240+35
        auto* FlankRight = W.SpawnKiemVu(FVector(35, 200, 98.15), 133, -90.);  // ~80 deg right
        auto* Rear = W.SpawnKiemVu(FVector(-160, 0, 98.15), 134, 0.);          // directly behind (180 deg)
        KV->Combat->SubmitSkillSlotIntent(5, 1, W.At, 0.); // 2 = KV_HoanhTao
        W.Drain(0.);
        W.StepDrain(0., 0.95, 60);
        TestEqual(TEXT("KV_HoanhTao hits left flank for 110"), FlankLeft->Vital->GetSnapshot().HP, 1000 - 110);
        TestEqual(TEXT("KV_HoanhTao hits right flank for 110"), FlankRight->Vital->GetSnapshot().HP, 1000 - 110);
        TestEqual(TEXT("KV_HoanhTao rejects rear target"), Rear->Vital->GetSnapshot().HP, 1000);

        // Feint check
        KV->Combat->SubmitSkillSlotIntent(5, 2, W.At + 9.0, 0.);
        W.Drain(9.0);
        W.Drain(9.20);
        KV->Combat->SubmitSkillSlotIntent(5, 3, W.At + 9.20, 0.);
        W.Drain(9.20);
        TestEqual(TEXT("KV_HoanhTao Feint accepted in startup"), KV->Combat->GetCombatSnapshot().FeintSequence, 1ull);
    }

    // 6. KV_PhaGiap (Guard-pierce & unparryable, PvE 115 / PvP 100, Feint enabled)
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 141, 0.);
        auto* Defender = W.SpawnKiemVu(FVector(210, 0, 98.15), 142, 180.); // 2.1m away (hits 2.6m PhaGiap!)
        KV->Combat->SubmitSkillSlotIntent(7, 1, W.At, 0.); // 4 = KV_PhaGiap, active at +0.46s
        W.Drain(0.);
        W.Drain(0.42);
        Defender->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.42, 180.); // Parry open [0.42, 0.54)!
        W.Drain(0.42);
        W.StepDrain(0.42, 1.05, 60);
        TestEqual(TEXT("KV_PhaGiap pierces active parry/guard for full 115 PvE"), Defender->Vital->GetSnapshot().HP, 1000 - 115);
        TestEqual(TEXT("Guard-pierce does not grant ParryCounterReady"), Defender->Combat->GetU06ResourceState().bParryCounterReady, false);

        // PvP override -> 100 raw
        KV->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        KV->Combat->SubmitSkillSlotIntent(7, 2, W.At + 11.0, 0.);
        W.Drain(11.0);
        W.StepDrain(11.0, 12.10, 60);
        TestEqual(TEXT("KV_PhaGiap PvP override deals 100"), Defender->Vital->GetSnapshot().HP, 1000 - 115 - 100);
    }

    // 7. Reserve #9 KV_KiemKhi (10m horizontal projectile, blockable, non-parryable, wall-blocked)
    //    & Reserve #10 KV_ChanKiem (Stun 0.90s PvE / 0.70s PvP, blocked by Guard)
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 151, 0.);
        auto* Target = W.SpawnKiemVu(FVector(600, 0, 98.15), 152, 180.);
        KV->Combat->SetSafeZoneAuthority(true);
        auto Slots = DefaultKiemVuSlots(ESpecTag::Base);
        Slots[7] = {FName(TEXT("KV_KiemKhi")), KiemVuCode::KiemKhi};
        Slots[6] = {FName(TEXT("KV_ChanKiem")), KiemVuCode::ChanKiem};
        FString SwapWhy;
        TestTrue(TEXT("Swap in reserve KV_KiemKhi + KV_ChanKiem"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::Base, Slots, W.At, SwapWhy));

        // Fire KV_KiemKhi at 6m -> Target opens parry window right before impact -> must BLOCK (23 dmg), NOT PARRY!
        KV->Combat->SubmitSkillSlotIntent(7, 1, W.At, 0., -20.); // even with -20 pitch, horizontal sword wave flies flat!
        W.Drain(0.);
        // Spawns at 0.32s, travels ~565cm at 1600 cm/s -> impact around 0.32 + 0.30 = 0.62s
        W.Drain(0.58);
        Target->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.58, 180.);
        W.Drain(0.58);
        W.StepDrain(0.58, 1.10, 60);
        TestEqual(TEXT("KV_KiemKhi is blockable and non-parryable (30% of 75 = 23 dmg)"), Target->Vital->GetSnapshot().HP, 1000 - 23);
        TestFalse(TEXT("KV_KiemKhi does not trigger ParryCounterReady"), Target->Combat->GetU06ResourceState().bParryCounterReady);

        // Wall blocks KV_KiemKhi cleanly
        FU06BWorld WWall;
        auto* KVWall = WWall.SpawnKiemVu(FVector(0, 0, 98.15), 153, 0.);
        auto* Hidden = WWall.SpawnKiemVu(FVector(600, 0, 98.15), 154, 180.);
        WWall.AddSolidBox(FVector(300, 0, 120), FVector(20, 200, 200));
        KVWall->Combat->SetSafeZoneAuthority(true);
        TestTrue(TEXT("Equip KV_KiemKhi for wall test"), KVWall->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::Base, Slots, WWall.At, SwapWhy));
        KVWall->Combat->SubmitSkillSlotIntent(7, 1, WWall.At, 0.);
        WWall.Drain(0.);
        WWall.StepDrain(0., 1.50, 60);
        TestEqual(TEXT("Wall blocks KV_KiemKhi completely"), Hidden->Vital->GetSnapshot().HP, 1000);

        // KV_ChanKiem direct hit applies Stun 0.90s PvE, PvP 0.70s; Guard blocks Stun
        FU06BWorld WStun;
        auto* A = WStun.SpawnKiemVu(FVector(0, 0, 98.15), 155, 0.);
        auto* T = WStun.SpawnKiemVu(FVector(140, 0, 98.15), 156, 180.);
        A->Combat->SetSafeZoneAuthority(true);
        TestTrue(TEXT("Equip KV_ChanKiem"), A->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::Base, Slots, WStun.At, SwapWhy));
        A->Combat->SubmitSkillSlotIntent(6, 1, WStun.At, 0.);
        WStun.Drain(0.);
        WStun.Drain(0.35);
        TestEqual(TEXT("KV_ChanKiem deals 50 direct dmg"), T->Vital->GetSnapshot().HP, 950);
        TestEqual(TEXT("KV_ChanKiem applies Stun"), T->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::Stun));
        TestTrue(TEXT("PvE Stun duration is 0.90s"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().HardEnd - (WStun.At + 0.30), 0.90, 0.02));
        // X Escape breaks stun immediately
        T->Combat->SubmitCombatIntent(ECommand::Escape, 1, WStun.At + 0.40, 180.);
        WStun.Drain(0.40);
        TestEqual(TEXT("Escape X clears KV_ChanKiem Stun"), T->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::None));

        // Guard blocks KV_ChanKiem Stun; PvP direct hit uses 0.70s Stun
        A->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        T->Combat->SubmitCombatIntent(ECommand::Guard, 2, WStun.At + 13.0, 180.);
        WStun.Drain(13.0);
        WStun.Drain(13.20); // pure block
        A->Combat->SubmitSkillSlotIntent(6, 2, WStun.At + 13.20, 0.);
        WStun.Drain(13.20);
        WStun.Drain(13.60);
        TestEqual(TEXT("Guard blocks KV_ChanKiem Stun"), T->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::None));
        T->Combat->SubmitCombatIntent(ECommand::GuardRelease, 3, WStun.At + 26.0, 180.);
        WStun.Drain(26.0);
        A->Combat->SubmitSkillSlotIntent(6, 3, WStun.At + 26.1, 0.);
        WStun.Drain(26.1);
        WStun.Drain(26.45);
        TestEqual(TEXT("KV_ChanKiem PvP direct hit Stuns"), T->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::Stun));
        TestTrue(TEXT("PvP Stun duration is 0.70s"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().HardEnd - (WStun.At + 26.4), 0.70, 0.02));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06BParryAndNoLoop, "AnimeMMORPG.U06.B.ParryCounterAndNoInfiniteLoop", U06BFlags)
bool FU06BParryAndNoLoop::RunTest(const FString&)
{
    // Verify across 30 / 60 / 120 Hz that ParryCounterReady, KV_PhanKiem enhancement, dodge counterplay,
    // and no-infinite-cancel-loop invariants hold identically regardless of tick rate.
    for (int32 Hz : {30, 60, 120})
    {
        // A. Base KV_PhanKiem WITHOUT ParryCounterReady: weak 65 dmg, parryable, no Slow
        {
            FU06BWorld W;
            auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 200 + Hz, 0.);
            auto* Enemy = W.SpawnKiemVu(FVector(150, 0, 98.15), 300 + Hz, 180.);
            KV->Combat->SubmitSkillSlotIntent(3, 1, W.At, 0.); // F = KV_PhanKiem
            W.Drain(0.);
            W.StepDrain(0., 0.80, Hz);
            TestEqual(*FString::Printf(TEXT("[%dHz] Unenhanced KV_PhanKiem deals 65"), Hz), Enemy->Vital->GetSnapshot().HP, 1000 - 65);
            TestEqual(*FString::Printf(TEXT("[%dHz] Unenhanced KV_PhanKiem applies 0 slow"), Hz), Enemy->Combat->GetCombatSnapshot().SlowFraction, 0.);
        }

        // B. Parry -> ParryCounterReady -> Enhanced KV_PhanKiem (PvE 135 + 30% slow; PvP 115 + 25% slow; unparryable!)
        for (ERuleSet Rule : {ERuleSet::PvE, ERuleSet::PvP})
        {
            FU06BWorld W;
            auto* Attacker = W.SpawnKiemVu(FVector(0, 0, 98.15), 400 + Hz + int32(Rule) * 10, 0.);
            auto* Defender = W.SpawnKiemVu(FVector(150, 0, 98.15), 500 + Hz + int32(Rule) * 10, 180.);
            Defender->Combat->SetRuleSetAuthority(Rule);

            // Attacker swings Attack1 (active at +0.16); Defender opens parry at +0.10
            Attacker->Combat->SubmitAttackIntent(1, W.At, 0.);
            W.Drain(0.);
            W.StepDrain(0., 0.10, Hz);
            Defender->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.10, 180.);
            W.Drain(0.10);
            W.StepDrain(0.10, 0.20, Hz);

            // Parry MUST NOT auto-counter or stun/interrupt attacker!
            TestEqual(*FString::Printf(TEXT("[%dHz] Parry does 0 dmg to defender"), Hz), Defender->Vital->GetSnapshot().HP, 1000);
            TestEqual(*FString::Printf(TEXT("[%dHz] Parry does NOT auto-damage attacker"), Hz), Attacker->Vital->GetSnapshot().HP, 1000);
            TestEqual(*FString::Printf(TEXT("[%dHz] Parry does NOT auto-stun attacker"), Hz), Attacker->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::None));
            TestTrue(*FString::Printf(TEXT("[%dHz] Parry grants ParryCounterReady"), Hz), Defender->Combat->GetU06ResourceState().bParryCounterReady);

            // Release Guard and press F (KV_PhanKiem) actively at +0.45
            Defender->Combat->SubmitCombatIntent(ECommand::GuardRelease, 2, W.At + 0.45, 180.);
            Defender->Combat->SubmitSkillSlotIntent(3, 3, W.At + 0.45, 180.);
            W.Drain(0.45);
            TestEqual(*FString::Printf(TEXT("[%dHz] Enhanced KV_PhanKiem accepted"), Hz), Defender->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));
            TestFalse(*FString::Printf(TEXT("[%dHz] ParryCounterReady consumed immediately"), Hz), Defender->Combat->GetU06ResourceState().bParryCounterReady);
            TestEqual(*FString::Printf(TEXT("[%dHz] Enhanced KV_PhanKiem still spends 20 energy"), Hz), Defender->Combat->GetCombatSnapshot().Energy, 80.);

            W.StepDrain(0.45, 0.72, Hz); // hits at 0.45 + 0.18 = 0.63s
            const int32 ExpectedDmg = Rule == ERuleSet::PvE ? 135 : 115;
            const double ExpectedSlow = Rule == ERuleSet::PvE ? 0.30 : 0.25;
            TestEqual(*FString::Printf(TEXT("[%dHz] Enhanced KV_PhanKiem dmg (%d)"), Hz, ExpectedDmg), Attacker->Vital->GetSnapshot().HP, 1000 - ExpectedDmg);
            TestTrue(*FString::Printf(TEXT("[%dHz] Enhanced KV_PhanKiem Slow"), Hz), FMath::IsNearlyEqual(Attacker->Combat->GetCombatSnapshot().SlowFraction, ExpectedSlow, 1.e-6));
        }

        // C. Dodge counterplay: enemy dodges out during 0.18s startup -> Enhanced KV_PhanKiem MISSES cleanly!
        {
            FU06BWorld W;
            auto* Attacker = W.SpawnKiemVu(FVector(0, 0, 98.15), 600 + Hz, 0.);
            auto* Defender = W.SpawnKiemVu(FVector(150, 0, 98.15), 700 + Hz, 180.);
            Attacker->Combat->SubmitAttackIntent(1, W.At, 0.);
            W.Drain(0.);
            W.StepDrain(0., 0.10, Hz);
            Defender->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.10, 180.);
            W.Drain(0.10);
            W.StepDrain(0.10, 0.45, Hz);
            TestTrue(TEXT("Defender has ParryCounterReady before dodge test"), Defender->Combat->GetU06ResourceState().bParryCounterReady);
            Defender->Combat->SubmitCombatIntent(ECommand::GuardRelease, 2, W.At + 0.45, 180.);
            Defender->Combat->SubmitSkillSlotIntent(3, 3, W.At + 0.45, 180.); // active at 0.63s
            W.Drain(0.45);
            // Attacker dodges backward (3m) at 0.48s before active hits at 0.63s!
            W.StepDrain(0.45, 0.48, Hz);
            Attacker->Combat->SubmitCombatIntent(ECommand::Dodge, 2, W.At + 0.48, 0., FVector2D(-1, 0));
            W.Drain(0.48);
            W.StepDrain(0.48, 1.20, Hz);
            TestEqual(*FString::Printf(TEXT("[%dHz] Dodging enemy avoids enhanced KV_PhanKiem"), Hz), Attacker->Vital->GetSnapshot().HP, 1000);
            TestFalse(*FString::Printf(TEXT("[%dHz] Missed counter still consumed tag"), Hz), Defender->Combat->GetU06ResourceState().bParryCounterReady);
        }

        // D. No Infinite Cancel Loop invariant (at 30 / 60 / 120 Hz)
        {
            FU06BWorld W;
            auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 800 + Hz, 0.);
            // 1. Cast KV_HuTram (slot 0, Feint-capable) -> another skill (slot 1) MUST be rejected as Busy during startup, active, and recovery
            KV->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
            W.Drain(0.);
            W.StepDrain(0., 0.10, Hz);
            KV->Combat->SubmitSkillSlotIntent(1, 2, W.At + 0.10, 0.);
            W.Drain(0.10);
            TestEqual(*FString::Printf(TEXT("[%dHz] Skill cannot cancel another skill in startup"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Busy));

            // 2. Active & Recovery cannot be cancelled by Dodge, Guard, or Feint
            W.StepDrain(0.10, 0.34, Hz); // active [0.30, 0.40)
            KV->Combat->SubmitCombatIntent(ECommand::Dodge, 3, W.At + 0.34, 0., FVector2D(1, 0));
            W.Drain(0.34);
            TestEqual(*FString::Printf(TEXT("[%dHz] Active cannot be cancelled by Dodge"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Busy));
            KV->Combat->SubmitSkillSlotIntent(0, 4, W.At + 0.35, 0.); // Feint attempt in active
            W.Drain(0.35);
            TestEqual(*FString::Printf(TEXT("[%dHz] Active cannot be Feinted"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Busy));

            W.StepDrain(0.35, 0.50, Hz); // recovery [0.40, 0.80)
            KV->Combat->SubmitCombatIntent(ECommand::Dodge, 5, W.At + 0.50, 0., FVector2D(1, 0));
            W.Drain(0.50);
            TestEqual(*FString::Printf(TEXT("[%dHz] Recovery cannot be cancelled by Dodge"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Busy));

            // 3. Feint spacing 1.0s + lock 0.20s prevents infinite Feint loop across KV_HoanhTao -> KV_PhaGiap
            W.StepDrain(0.50, 1.00, Hz);
            KV->Combat->SubmitSkillSlotIntent(5, 6, W.At + 1.00, 0.); // KV_HoanhTao (Feint ok)
            W.Drain(1.00);
            W.StepDrain(1.00, 1.15, Hz);
            KV->Combat->SubmitSkillSlotIntent(5, 7, W.At + 1.15, 0.); // Feint #1 at 1.15 -> lock until 1.35, next feint ready 2.15
            W.Drain(1.15);
            TestEqual(*FString::Printf(TEXT("[%dHz] Feint #1 accepted"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));

            // During 0.20s Feint lock (1.25s), cannot start KV_PhaGiap
            W.StepDrain(1.15, 1.25, Hz);
            KV->Combat->SubmitSkillSlotIntent(7, 8, W.At + 1.25, 0.);
            W.Drain(1.25);
            TestEqual(*FString::Printf(TEXT("[%dHz] Feint 0.20s lock blocks new skill"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Locked));

            // After 0.20s lock (1.40s), start KV_PhaGiap, then attempt immediate Feint #2 at 1.55s (< 2.15s spacing) -> MUST return Cooldown!
            W.StepDrain(1.25, 1.40, Hz);
            KV->Combat->SubmitSkillSlotIntent(7, 9, W.At + 1.40, 0.);
            W.Drain(1.40);
            TestEqual(*FString::Printf(TEXT("[%dHz] KV_PhaGiap starts after Feint lock"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));
            W.StepDrain(1.40, 1.55, Hz);
            KV->Combat->SubmitSkillSlotIntent(7, 10, W.At + 1.55, 0.);
            W.Drain(1.55);
            TestEqual(*FString::Printf(TEXT("[%dHz] Second Feint within 1.0s rejected as Cooldown"), Hz), KV->Combat->GetAdmission().Admission, uint8(EAdmission::Cooldown));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06BSpecializations, "AnimeMMORPG.U06.B.SpecializationsTradeoffs", U06BFlags)
bool FU06BSpecializations::RunTest(const FString&)
{
    FString Why;

    // 1. SpecA (Phản Công / Tĩnh Kiếm): replaces KV_PhanKiem -> KV_NghichTram & KV_TruyPhong -> KV_DichBo, Parry window 1.40s
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 901, 0.);
        auto* Enemy = W.SpawnKiemVu(FVector(150, 0, 98.15), 902, 180.);
        KV->Combat->SetSafeZoneAuthority(true);

        // Must reject equipping replaced base skill KV_TruyPhong in SpecA
        auto BadSpecA = DefaultKiemVuSlots(ESpecTag::SpecA);
        BadSpecA[2] = {FName(TEXT("KV_TruyPhong")), KiemVuCode::TruyPhong};
        TestFalse(TEXT("SpecA rejects replaced KV_TruyPhong"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecA, BadSpecA, W.At, Why));

        const auto SpecASlots = DefaultKiemVuSlots(ESpecTag::SpecA);
        TestTrue(TEXT("Switch to SpecA succeeds"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecA, SpecASlots, W.At, Why));
        TestEqual(TEXT("SpecA replicated"), KV->Combat->GetU06Loadout().Spec, uint8(ESpecTag::SpecA));

        // Verify ParryCounterReady lasts 1.40s in SpecA (still true at +1.35s, false at +1.40s)
        Enemy->Combat->SubmitAttackIntent(1, W.At, 180.); // active at +0.16s
        W.Drain(0.);
        W.Drain(0.10);
        KV->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.10, 0.);
        W.Drain(0.10);
        W.Drain(0.20);
        TestTrue(TEXT("SpecA Parry grants ParryCounterReady"), KV->Combat->GetU06ResourceState().bParryCounterReady);
        TestTrue(TEXT("SpecA ParryCounterReady lasts past 1.20s (valid at +1.35s)"), FU06BAccess::Model(KV->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W.At + 0.16 + 1.35));
        TestFalse(TEXT("SpecA ParryCounterReady expires at exact 1.40s"), FU06BAccess::Model(KV->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W.At + 0.16 + 1.40));

        // Release guard and execute enhanced KV_NghichTram (slot 3): 2 hits (75 + 85 = 160 PvE) + hit 1 restores +15 Energy!
        KV->Combat->SubmitCombatIntent(ECommand::GuardRelease, 2, W.At + 0.50, 0.);
        KV->Combat->SubmitSkillSlotIntent(3, 3, W.At + 0.50, 0.);
        W.Drain(0.50);
        TestEqual(TEXT("KV_NghichTram spends 20 energy -> 80"), KV->Combat->GetCombatSnapshot().Energy, 80.);
        W.StepDrain(0.50, 0.72, 60); // hit 1 lands at 0.50 + 0.18 = 0.68s -> +15 Energy -> 95!
        TestEqual(TEXT("KV_NghichTram hit 1 deals 75"), Enemy->Vital->GetSnapshot().HP, 1000 - 75);
        TestTrue(TEXT("KV_NghichTram hit 1 restores +15 Energy (80 -> 95)"), FMath::IsNearlyEqual(KV->Combat->GetCombatSnapshot().Energy, 95., 1.e-3));
        W.StepDrain(0.72, 1.30, 60); // hit 2 lands at 0.50 + 0.32 = 0.82s -> +85 dmg (160 total)
        TestEqual(TEXT("KV_NghichTram 2 hits total 160 PvE"), Enemy->Vital->GetSnapshot().HP, 1000 - 160);

        // KV_NghichTram WITHOUT ParryCounterReady: slow 0.34s single hit = 60 dmg
        W.StepDrain(1.30, 8.0, 60);
        KV->Combat->SubmitSkillSlotIntent(3, 4, W.At + 8.0, 0.);
        W.Drain(8.0);
        W.StepDrain(8.0, 8.90, 60);
        TestEqual(TEXT("Unenhanced KV_NghichTram deals 60"), Enemy->Vital->GetSnapshot().HP, 1000 - 160 - 60);

        // KV_NghichTram WITH ParryCounterReady in PvP: 65 + 75 = 140 dmg
        KV->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        W.StepDrain(8.90, 15.0, 60);
        FU06BAccess::Model(KV->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 1.40, W.At + 15.0);
        KV->Combat->SubmitSkillSlotIntent(3, 5, W.At + 15.0, 0.);
        W.Drain(15.0);
        W.StepDrain(15.0, 15.85, 60);
        TestEqual(TEXT("Enhanced KV_NghichTram PvP deals 65+75=140"), Enemy->Vital->GetSnapshot().HP, 1000 - 160 - 60 - 140);

        // KV_DichBo (slot 2): 3.0m dash + 70 raw + Shield 120 / 2.0s PvE
        FU06BWorld WDB;
        auto* KVDB = WDB.SpawnKiemVu(FVector(0, 0, 98.15), 903, 0.);
        auto* TDB = WDB.SpawnKiemVu(FVector(420, 0, 98.15), 904, 180.);
        KVDB->Combat->SetSafeZoneAuthority(true);
        TestTrue(TEXT("Switch WDB to SpecA"), KVDB->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecA, SpecASlots, WDB.At, Why));
        KVDB->Combat->SubmitSkillSlotIntent(2, 1, WDB.At, 0.); // R = KV_DichBo
        WDB.Drain(0.);
        TestEqual(TEXT("KV_DichBo grants 120 Shield PvE"), KVDB->Vital->GetSnapshot().Shield, 120);
        WDB.StepDrain(0., 0.65, 60);
        TestTrue(TEXT("KV_DichBo dashes ~3m forward"), KVDB->GetActorLocation().X > 270. && KVDB->GetActorLocation().X < 330.);
        TestEqual(TEXT("KV_DichBo deals 70 dmg"), TDB->Vital->GetSnapshot().HP, 1000 - 70);
        // PvP Shield check (90 / 1.8s)
        KVDB->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        WDB.StepDrain(0.65, 8.0, 60);
        TestEqual(TEXT("PvE Shield expired after 2.0s"), KVDB->Vital->GetSnapshot().Shield, 0);
        KVDB->Combat->SubmitSkillSlotIntent(2, 2, WDB.At + 8.0, 0.);
        WDB.Drain(8.0);
        TestEqual(TEXT("KV_DichBo PvP Shield is 90"), KVDB->Vital->GetSnapshot().Shield, 90);
    }

    // 2. SpecB (Truy Kích / Liệt Phong): replaces KV_PhanKiem -> KV_XungPhong & KV_ThoatThan -> KV_DoanMach
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 911, 0.);
        auto* Target = W.SpawnKiemVu(FVector(520, 0, 98.15), 912, 180.);
        KV->Combat->SetSafeZoneAuthority(true);

        // Must reject equipping replaced KV_ThoatThan or KV_PhanKiem in SpecB
        auto BadSpecB = DefaultKiemVuSlots(ESpecTag::SpecB);
        BadSpecB[6] = {FName(TEXT("KV_ThoatThan")), KiemVuCode::ThoatThan};
        TestFalse(TEXT("SpecB rejects replaced KV_ThoatThan"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecB, BadSpecB, W.At, Why));

        const auto SpecBSlots = DefaultKiemVuSlots(ESpecTag::SpecB);
        TestTrue(TEXT("Switch to SpecB succeeds"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecB, SpecBSlots, W.At, Why));

        // KV_XungPhong (slot 3): 4m dash + 85 dmg + Slow 35% / 1.5s PvE
        KV->Combat->SubmitSkillSlotIntent(3, 1, W.At, 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.75, 60);
        TestTrue(TEXT("KV_XungPhong dashes ~4m"), KV->GetActorLocation().X > 360. && KV->GetActorLocation().X < 430.);
        TestEqual(TEXT("KV_XungPhong deals 85"), Target->Vital->GetSnapshot().HP, 1000 - 85);
        TestTrue(TEXT("KV_XungPhong applies 35% Slow PvE"), FMath::IsNearlyEqual(Target->Combat->GetCombatSnapshot().SlowFraction, 0.35, 1.e-6));

        // KV_DoanMach (slot 6): 2m lunge + 70 raw + Bleed DoT 15x4 every 1.0s (stops on caster death!)
        KV->Combat->SubmitSkillSlotIntent(6, 2, W.At + 1.0, 0.);
        W.Drain(1.0);
        W.StepDrain(1.0, 3.40, 60); // hit at ~1.26s (70 dmg), DoT tick 1 at ~2.26 (+15), tick 2 at ~3.26 (+15)
        TestEqual(TEXT("KV_DoanMach direct 70 + 2 bleed ticks (30) = 100"), Target->Vital->GetSnapshot().HP, 1000 - 85 - 70 - 30);

        // Caster death stops ticks 3 and 4 immediately!
        W.Collision->MarkDead(KV->Vital->GetLife());
        W.StepDrain(3.40, 6.50, 60);
        TestEqual(TEXT("Caster death halts remaining KV_DoanMach bleed ticks"), Target->Vital->GetSnapshot().HP, 1000 - 85 - 70 - 30);

        // SpecB PvP overrides (KV_XungPhong Slow 25%, KV_DoanMach DoT 12x4 + Feint)
        FU06BWorld WP;
        auto* KVP = WP.SpawnKiemVu(FVector(0, 0, 98.15), 915, 0.);
        auto* TP = WP.SpawnKiemVu(FVector(150, 0, 98.15), 916, 180.);
        KVP->Combat->SetSafeZoneAuthority(true);
        KVP->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        TestTrue(TEXT("Switch WP to SpecB"), KVP->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecB, SpecBSlots, WP.At, Why));
        KVP->Combat->SubmitSkillSlotIntent(3, 1, WP.At, 0.); // KV_XungPhong PvP Slow 25%
        WP.Drain(0.);
        WP.StepDrain(0., 0.50, 60);
        TestTrue(TEXT("KV_XungPhong PvP Slow is 25%"), FMath::IsNearlyEqual(TP->Combat->GetCombatSnapshot().SlowFraction, 0.25, 1.e-6));

        // KV_DoanMach Feint in startup
        KVP->Combat->SubmitSkillSlotIntent(6, 2, WP.At + 1.0, 0.);
        WP.Drain(1.0);
        WP.Drain(1.12);
        KVP->Combat->SubmitSkillSlotIntent(6, 3, WP.At + 1.12, 0.);
        WP.Drain(1.12);
        TestEqual(TEXT("KV_DoanMach Feint accepted in startup"), KVP->Combat->GetCombatSnapshot().FeintSequence, 1ull);

        // KV_DoanMach PvP DoT (70 direct + 12x1 tick = 82)
        WP.StepDrain(1.12, 10.0, 60);
        KVP->Combat->SubmitSkillSlotIntent(6, 4, WP.At + 10.0, 0.);
        WP.Drain(10.0);
        WP.StepDrain(10.0, 11.40, 60); // hit at 10.26, tick 1 at 11.26
        TestEqual(TEXT("KV_DoanMach PvP deals 70 direct + 12 DoT tick 1"), TP->Vital->GetSnapshot().HP, 1000 - 85 - 70 - 12);
    }

    // 3. Clean spec switch Base -> SpecA -> SpecB -> Base leaks ZERO Shield / ParryCounterReady / DoT / Entity
    {
        FU06BWorld W;
        auto* KV = W.SpawnKiemVu(FVector(0, 0, 98.15), 921, 0.);
        auto* Target = W.SpawnKiemVu(FVector(150, 0, 98.15), 922, 180.);
        KV->Combat->SetSafeZoneAuthority(true);

        // Switch Base -> SpecA, activate Shield (KV_DichBo) + grant ParryCounterReady
        TestTrue(TEXT("Base -> SpecA"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecA, DefaultKiemVuSlots(ESpecTag::SpecA), W.At, Why));
        KV->Combat->SubmitSkillSlotIntent(2, 1, W.At, 0.); // KV_DichBo grants 120 Shield
        W.Drain(0.);
        FU06BAccess::Model(KV->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 5.0, W.At);
        W.Drain(0.01);
        TestEqual(TEXT("SpecA Shield active before switch"), KV->Vital->GetSnapshot().Shield, 120);
        TestTrue(TEXT("ParryCounterReady active before switch"), KV->Combat->GetU06ResourceState().bParryCounterReady);

        // Advance >= 10s out of combat -> switch SpecA -> SpecB: Shield & Tag wiped cleanly!
        W.Drain(10.5);
        KV->Vital->AddSkillShield(4102, 120, W.At + 30., W.At + 10.5);
        FU06BAccess::Model(KV->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 5.0, W.At + 10.5);
        TestTrue(TEXT("SpecA -> SpecB"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::SpecB, DefaultKiemVuSlots(ESpecTag::SpecB), W.At + 10.5, Why));
        TestEqual(TEXT("SpecA -> SpecB wipes Shield"), KV->Vital->GetSnapshot().Shield, 0);
        TestFalse(TEXT("SpecA -> SpecB wipes ParryCounterReady"), KV->Combat->GetU06ResourceState().bParryCounterReady);

        // Apply Bleed DoT on Target, wait 10.5s out of combat, attach fresh DoT + switch SpecB -> Base -> 0 DoT leak!
        FU06BAccess::Model(Target->Combat)->Effects().ApplyDoT(KV->Vital->GetLife(), KiemVuCode::DoanMach, KiemVuCode::DoanMach, 15., 1., 1., 4, W.At + 21.0);
        TestEqual(TEXT("Target has active Bleed DoT before switch"), FU06BAccess::Model(Target->Combat)->Effects().GetDoTs().Num(), 1);
        TestTrue(TEXT("SpecB -> Base"), KV->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::Base, DefaultKiemVuSlots(ESpecTag::Base), W.At + 21.0, Why));
        TestEqual(TEXT("SpecB -> Base wipes outgoing Bleed DoT on Target"), FU06BAccess::Model(Target->Combat)->Effects().GetDoTs().Num(), 0);
        TestEqual(TEXT("Back to Base spec"), KV->Combat->GetU06Loadout().Spec, uint8(ESpecTag::Base));
    }
    return true;
}
#endif
