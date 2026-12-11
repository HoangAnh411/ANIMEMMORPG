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
#include "U06/U06CoXaCatalog.h"
#include "U06/U06KiemVuCatalog.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

struct FU06CAccess
{
    static AnimeMMORPG::U03::FTimelineModel* Model(UU02CombatComponent* C) { return C ? C->Model.Get() : nullptr; }
};

namespace
{
using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;

constexpr auto U06CFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

struct FU06CWorld : FTestWorldWrapper
{
    UWorld* World = nullptr;
    UU02CollisionWorld* Collision = nullptr;
    double At = 0.;

    FU06CWorld()
    {
        CreateTestWorld(EWorldType::Game);
        World = GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        AddSolidBox(FVector(0, 0, -50), FVector(30000, 30000, 50));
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

    AU01Character* SpawnPawn(FVector Pos, uint32 GuidWordA, double Yaw = 0., bool bCoXa = false, ESpecTag Spec = ESpecTag::Base)
    {
        FTransform X(FRotator(0., Yaw, 0.), Pos);
        auto* C = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
        C->NetworkPawnId = FGuid(GuidWordA, 603, 1, 1);
        C->FinishSpawning(X);
        auto* AI = World->SpawnActor<AAIController>();
        AI->Possess(C);
        C->Combat->SetControlPlaying(true);
        C->GetU01Movement()->SetMovementMode(MOVE_Walking);
        C->GetMesh()->SetAnimInstanceClass(nullptr);
        if (bCoXa)
        {
            C->Combat->SetSafeZoneAuthority(true);
            FString Why;
            check(C->Combat->ApplyBuildSwitchClean(EProfession::CoXa, Spec, DefaultCoXaSlots(Spec), At, Why));
        }
        return C;
    }

    void Drain(double OffsetSeconds) { Collision->DrainAt(At + OffsetSeconds); }

    void StepDrain(double FromOffset, double ToOffset, int32 Hz = 60)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06CNoGuardAim, "AnimeMMORPG.U06.C.CoXaNoGuardNoParryAuthority", U06CFlags)
bool FU06CNoGuardAim::RunTest(const FString&)
{
    // 1. Catalog invariants (15 defs: 1 basic + 10 base + 2 SpecA + 2 SpecB; 0 parryable)
    const auto Catalog = BuildCoXaCatalog();
    TestEqual(TEXT("CoXa catalog has 15 definitions"), Catalog.Num(), 15);
    for (const auto& Def : Catalog)
    {
        TestTrue(*FString::Printf(TEXT("Skill %s valid"), *Def.Id.Name.ToString()), Def.IsValid());
        for (const auto& W : Def.Windows)
            TestFalse(*FString::Printf(TEXT("CoXa window %s:%u never parryable"), *Def.Id.Name.ToString(), W.HitIndex), W.bParryable);
    }

    FSkillRegistry Reg;
    RegisterCoXaCatalog(Reg);
    const auto BasePool = Reg.AllowedPool(EProfession::CoXa, ESpecTag::Base);
    TestEqual(TEXT("CoXa Base pool has exactly 10 non-normal skills"), BasePool.Num(), 10);
    FString Why;
    TestTrue(TEXT("Default 8 CoXa slots valid"), FLoadoutState::ValidateSlots(DefaultCoXaSlots(ESpecTag::Base), BasePool, Why));

    // 2. Hard rule U06.08: CoXa has NO Guard, NO Parry (even via direct Guard intent), switches weapon blockout to Rifle
    FU06CWorld W;
    auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 101, 0., true);
    auto* KV = W.SpawnPawn(FVector(150, 0, 98.15), 102, 180., false);

    TestFalse(TEXT("CoXa bHasGuard == false"), CX->Combat->GetU06Loadout().bHasGuard);
    TestFalse(TEXT("CoXa bHasParry == false"), CX->Combat->GetU06Loadout().bHasParry);
    TestTrue(TEXT("CoXa bHasAimMode == true"), CX->Combat->GetU06Loadout().bHasAimMode);
    TestTrue(TEXT("CoXa bUsesAmmo == true"), CX->Combat->GetU06Loadout().bUsesAmmo);
    TestEqual(TEXT("CoXa starts with 8/8 ammo"), CX->Combat->GetU06ResourceState().CurrentAmmo, 8);
    TestTrue(TEXT("Rifle blockout visible on CoXa"), CX->RifleBody->IsVisible());
    TestFalse(TEXT("Sword blockout hidden on CoXa"), CX->SwordBlade->IsVisible());

    // Direct Guard attempt is rejected Unsupported and enemy melee deals full 60 unblocked dmg
    KV->Combat->SubmitAttackIntent(1, W.At, 180.); // active at +0.16s
    W.Drain(0.);
    W.Drain(0.10);
    CX->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.10, 0.);
    W.Drain(0.10);
    TestEqual(TEXT("CoXa Guard rejected as Unsupported"), CX->Combat->GetAdmission().Admission, uint8(EAdmission::Unsupported));
    TestFalse(TEXT("CoXa never guards"), CX->Combat->GetCombatSnapshot().bGuard);
    TestFalse(TEXT("CoXa never opens parry"), CX->Combat->GetCombatSnapshot().bParryOpen);
    W.Drain(0.25);
    TestEqual(TEXT("Enemy melee hits CoXa for full unblocked 60 dmg"), CX->Vital->GetSnapshot().HP, 1000 - 60);

    // 3. RMB AimMode: 2.5 m/s move speed + AimSteady after exact 0.25s -> 32m range & +10% dmg on CX_BanThuong & CX_XuyenGiap
    FU06CWorld W2;
    auto* Shooter = W2.SpawnPawn(FVector(0, 0, 98.15), 103, 0., true);
    auto* FarTarget = W2.SpawnPawn(FVector(3000, 0, 98.15), 104, 180., false); // 30m away (> 28m base, <= 32m AimSteady!)

    // Without AimSteady: CX_BanThuong at 30m expires at 28m -> 0 dmg!
    Shooter->Combat->SubmitAttackWithPitchIntent(1, W2.At, 0., 0.);
    W2.Drain(0.);
    W2.StepDrain(0., 1.30, 60);
    TestEqual(TEXT("Unsteady basic shot expires before 30m (0 dmg)"), FarTarget->Vital->GetSnapshot().HP, 1000);
    TestEqual(TEXT("Basic shot spent 1 ammo (8->7)"), Shooter->Combat->GetU06ResourceState().CurrentAmmo, 7);

    // Hold RMB AimPress -> 2.5 m/s (250 cm/s), AimSteady false at 0.20s, true at 0.25s
    Shooter->Combat->SubmitAimIntent(true, 2, W2.At + 1.50, 0.);
    W2.Drain(1.50);
    TestTrue(TEXT("Aiming active"), Shooter->Combat->GetU06ResourceState().bAiming);
    TestTrue(TEXT("Aim walk speed is 2.5 m/s (250 cm/s)"), FMath::IsNearlyEqual(Shooter->GetU01Movement()->GetMaxSpeed(), 250.f, 0.5f));
    W2.Drain(1.70);
    TestFalse(TEXT("AimSteady not active before 0.25s"), Shooter->Combat->GetU06ResourceState().bAimSteady);
    W2.Drain(1.76);
    TestTrue(TEXT("AimSteady active after 0.25s"), Shooter->Combat->GetU06ResourceState().bAimSteady);

    // With AimSteady: CX_BanThuong reaches 30m AND deals +10% (round_half_up(55 * 1.10) = 61)!
    Shooter->Combat->SubmitAttackWithPitchIntent(3, W2.At + 1.80, 0., 0.);
    W2.Drain(1.80);
    W2.StepDrain(1.80, 3.00, 60);
    TestEqual(TEXT("AimSteady basic shot hits 30m target for +10% (61 dmg)"), FarTarget->Vital->GetSnapshot().HP, 1000 - 61);

    // With AimSteady: CX_XuyenGiap (slot 0, 125 raw) deals +10% (round_half_up(125 * 1.10) = 138 PvE)!
    Shooter->Combat->SubmitSkillSlotIntent(0, 4, W2.At + 3.10, 0., 0.);
    W2.Drain(3.10);
    W2.StepDrain(3.10, 4.40, 60);
    TestEqual(TEXT("AimSteady CX_XuyenGiap hits for +10% (138 dmg)"), FarTarget->Vital->GetSnapshot().HP, 1000 - 61 - 138);

    // AimRelease clears Aiming and AimSteady
    Shooter->Combat->SubmitAimIntent(false, 5, W2.At + 4.50, 0.);
    W2.Drain(4.50);
    TestFalse(TEXT("AimRelease clears bAiming"), Shooter->Combat->GetU06ResourceState().bAiming);
    TestFalse(TEXT("AimRelease clears bAimSteady"), Shooter->Combat->GetU06ResourceState().bAimSteady);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06CProjectilesAndInterrupt, "AnimeMMORPG.U06.C.ProjectilesAmmoAndInterrupt", U06CFlags)
bool FU06CProjectilesAndInterrupt::RunTest(const FString&)
{
    // 1. 3D aiming (Pitch + Yaw): elevated target hit when pitched up, missed when pitched flat
    {
        FU06CWorld W;
        W.AddSolidBox(FVector(1000, 0, 250), FVector(200, 200, 50)); // platform top Z = 300
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 201, 0., true);
        auto* High = W.SpawnPawn(FVector(1000, 0, 398.15), 202, 180., false); // feet at Z=300, body at Z=372

        // Flat Pitch 0 deg -> misses elevated target
        CX->Combat->SubmitAttackWithPitchIntent(1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.80, 60);
        TestEqual(TEXT("Flat 0-deg shot misses elevated target"), High->Vital->GetSnapshot().HP, 1000);

        // Compute true 3D pitch from muzzle (0,0,137.15) to High body (1000,0,372.15): atan2(235, 965) ~= +13.7 deg
        const double PitchUp = FMath::RadiansToDegrees(FMath::Atan2(235., 965.));
        CX->Combat->SubmitAttackWithPitchIntent(2, W.At + 1.0, 0., PitchUp);
        W.Drain(1.0);
        W.StepDrain(1.0, 1.80, 60);
        TestEqual(TEXT("3D pitched shot hits elevated target for 55"), High->Vital->GetSnapshot().HP, 1000 - 55);
    }

    // 2. Point-blank wall (20cm ahead) blocks CX_BanThuong and CX_XuyenGiap — zero shoot-through!
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 203, 0., true);
        auto* Behind = W.SpawnPawn(FVector(400, 0, 98.15), 204, 180., false);
        W.AddSolidBox(FVector(25, 0, 120), FVector(5, 200, 200)); // wall face at X=20cm (inside 35cm muzzle!)
        CX->Combat->SubmitAttackWithPitchIntent(1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.70, 60);
        TestEqual(TEXT("Point-blank wall blocks basic shot (0 dmg)"), Behind->Vital->GetSnapshot().HP, 1000);
        CX->Combat->SubmitSkillSlotIntent(0, 2, W.At + 1.0, 0., 0.); // CX_XuyenGiap
        W.Drain(1.0);
        W.StepDrain(1.0, 2.00, 60);
        TestEqual(TEXT("Point-blank wall blocks CX_XuyenGiap (0 dmg)"), Behind->Vital->GetSnapshot().HP, 1000);
    }

    // 3. CX_XuyenGiap (guard-pierce, non-parryable, Feint, PvE 125 / PvP 105) + CX_LienXa (3 shots = 135 PvE / 120 PvP, 75 posture)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 205, 0., true);
        auto* KV = W.SpawnPawn(FVector(600, 0, 98.15), 206, 180., false);
        const auto LineWarn = UU03TelegraphComponent::LineWarningSegments(FVector(0, 0, 135), FVector(1, 0, 0), 3000., 2.f);
        TestTrue(TEXT("Sniper warning telegraph generates segments"), LineWarn.Num() >= 3);

        // CX_XuyenGiap Feint during 0.42s startup (no ammo/energy refund)
        CX->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0., 0.);
        W.Drain(0.);
        TestEqual(TEXT("CX_XuyenGiap spends 2 ammo (8->6)"), CX->Combat->GetU06ResourceState().CurrentAmmo, 6);
        W.Drain(0.20);
        CX->Combat->SubmitSkillSlotIntent(0, 2, W.At + 0.20, 0., 0.); // Feint
        W.Drain(0.20);
        TestEqual(TEXT("CX_XuyenGiap Feint accepted"), CX->Combat->GetCombatSnapshot().FeintSequence, 1ull);
        TestEqual(TEXT("Feinted CX_XuyenGiap does NOT refund ammo"), CX->Combat->GetU06ResourceState().CurrentAmmo, 6);
        W.StepDrain(0.20, 1.0, 60);
        TestEqual(TEXT("Feinted CX_XuyenGiap deals 0 dmg"), KV->Vital->GetSnapshot().HP, 1000);

        // Real CX_XuyenGiap pierces active Kiếm Vũ parry/guard for full 125 PvE (no parry trigger!)
        CX->Combat->SubmitSkillSlotIntent(0, 3, W.At + 7.0, 0., 0.); // spawns at 7.42, hits 6m at ~7.54
        W.Drain(7.0);
        W.Drain(7.48);
        KV->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 7.48, 180.); // Parry open [7.48, 7.60)!
        W.Drain(7.48);
        W.StepDrain(7.48, 8.0, 60);
        TestEqual(TEXT("CX_XuyenGiap pierces active parry/guard for 125 PvE"), KV->Vital->GetSnapshot().HP, 1000 - 125);
        TestFalse(TEXT("CX_XuyenGiap does not trigger ParryCounterReady"), KV->Combat->GetU06ResourceState().bParryCounterReady);

        // CX_LienXa (slot 1, 3 shots) vs Guarding KV -> drains 75 posture!
        CX->Combat->SubmitSkillSlotIntent(1, 4, W.At + 8.5, 0., 0.); // 3 shots spend 3 ammo (4->1)
        W.Drain(8.5);
        TestEqual(TEXT("CX_LienXa spends 3 ammo (4->1)"), CX->Combat->GetU06ResourceState().CurrentAmmo, 1);
        W.StepDrain(8.5, 9.6, 60);
        TestEqual(TEXT("CX_LienXa 3 shots drain 75 posture on guarding KV"), KV->Combat->GetCombatSnapshot().Posture, 25.);
    }

    // 4. CX_DanNo (parabolic AoE grenade interrupts KV startup) + CX_TruotLui (4.5m slide + Slow)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 207, 0., true);
        auto* KV = W.SpawnPawn(FVector(800, 0, 98.15), 208, 180., false); // 8m away
        // Throw CX_DanNo (slot 4) at t=0 (spawns 0.28, arrives ~8m at ~0.75s); KV starts slow KV_PhaGiap (0.46s startup) at t=0.50!
        CX->Combat->SubmitSkillSlotIntent(4, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.50, 60);
        KV->Combat->SubmitSkillSlotIntent(7, 1, W.At + 0.50, 180.); // KV_PhaGiap startup [0.50, 0.96)
        W.Drain(0.50);
        W.StepDrain(0.50, 1.50, 60);
        TestEqual(TEXT("CX_DanNo parabolic AoE deals 85 dmg"), KV->Vital->GetSnapshot().HP, 1000 - 85);
        TestEqual(TEXT("CX_DanNo direct AoE interrupts KV startup"), KV->Combat->GetCombatSnapshot().InterruptSequence, 1ull);

        // CX_TruotLui (slot 2): 4.5m backward slide + slow shot
        CX->Combat->SubmitSkillSlotIntent(2, 2, W.At + 2.0, 0., 0., FVector2D::ZeroVector);
        W.Drain(2.0);
        W.StepDrain(2.0, 2.70, 60);
        TestTrue(TEXT("CX_TruotLui slides ~4.5m backward"), CX->GetActorLocation().X < -400. && CX->GetActorLocation().X > -490.);
        TestEqual(TEXT("CX_TruotLui shot hits for 50"), KV->Vital->GetSnapshot().HP, 1000 - 85 - 50);
        TestTrue(TEXT("CX_TruotLui applies 25% Slow"), FMath::IsNearlyEqual(KV->Combat->GetCombatSnapshot().SlowFraction, 0.25, 1.e-6));
    }

    // 5. Reload (1.50s) AND CX_NapNhanh (0.55s) are BOTH cleanly interrupted by KV_PhaThe (0 ammo refilled!)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 209, 0., true);
        auto* KV = W.SpawnPawn(FVector(140, 0, 98.15), 210, 180., false);

        // Drain ammo to 2 via CX_LienXa x2 (8 -> 5 -> 2)
        FU06CAccess::Model(CX->Combat)->Ammo().Spend(6);
        W.Drain(0.01);
        TestEqual(TEXT("Ammo at 2 before reload interrupt test"), CX->Combat->GetU06ResourceState().CurrentAmmo, 2);

        // Start manual 1.50s reload at t=0.10, KV hits with E (KV_PhaThe) at t=0.10+0.25=0.35 -> cuts reload!
        CX->Combat->SubmitReloadIntent(1, W.At + 0.10, 0.);
        KV->Combat->SubmitCombatIntent(ECommand::E, 1, W.At + 0.10, 180.);
        W.Drain(0.10);
        TestTrue(TEXT("CoXa reloading active"), CX->Combat->GetU06ResourceState().bReloading);
        W.StepDrain(0.10, 0.45, 60);
        TestFalse(TEXT("KV_PhaThe interrupts 1.50s reload"), CX->Combat->GetU06ResourceState().bReloading);
        TestEqual(TEXT("Interrupted 1.50s reload restored 0 ammo"), CX->Combat->GetU06ResourceState().CurrentAmmo, 2);

        // Start CX_NapNhanh (slot 5, 0.55s startup) at t=7.0; KV interrupts at 7.25 -> 0 ammo restored, CD & Energy still spent!
        CX->Combat->SubmitSkillSlotIntent(5, 2, W.At + 7.0, 0., 0.);
        KV->Combat->SubmitCombatIntent(ECommand::E, 2, W.At + 7.0, 180.);
        W.Drain(7.0);
        W.StepDrain(7.0, 7.75, 60);
        TestEqual(TEXT("Interrupted CX_NapNhanh restored 0 ammo"), CX->Combat->GetU06ResourceState().CurrentAmmo, 2);
        TestTrue(TEXT("Interrupted CX_NapNhanh still put on 14s CD"), CX->Combat->GetU06ResourceState().SlotReadyAt[5] >= W.At + 20.9);

        // Uninterrupted CX_NapNhanh at t=22.0 refills 8/8 at 22.55 and grants +20% MoveSpeed!
        CX->Combat->SubmitSkillSlotIntent(5, 3, W.At + 22.0, 0., 0.);
        W.Drain(22.0);
        W.StepDrain(22.0, 22.66, 60);
        TestEqual(TEXT("Uninterrupted CX_NapNhanh refills 8/8 ammo"), CX->Combat->GetU06ResourceState().CurrentAmmo, 8);
        TestTrue(TEXT("CX_NapNhanh grants +20% MoveSpeed"), FMath::IsNearlyEqual(CX->Combat->GetU06ResourceState().MoveSpeedMult, 1.20, 1.e-6));
    }

    // 6. Reserves #9 CX_BanChum (50-deg cone 6.5m, 95 + Slow 35%) & #10 CX_DanChay (60 + Burn DoT 18x4 PvE / 14x4 PvP, stops on death)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 211, 0., true);
        auto* T = W.SpawnPawn(FVector(500, 0, 98.15), 212, 180., false);
        auto Slots = DefaultCoXaSlots(ESpecTag::Base);
        Slots[6] = {FName(TEXT("CX_BanChum")), CoXaCode::BanChum};
        Slots[7] = {FName(TEXT("CX_DanChay")), CoXaCode::DanChay};
        FString Why;
        TestTrue(TEXT("Equip reserve CX_BanChum & CX_DanChay"), CX->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, Slots, W.At, Why));

        // CX_BanChum hits 5m target for 95 + Slow 35%
        CX->Combat->SubmitSkillSlotIntent(6, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.40, 60);
        TestEqual(TEXT("CX_BanChum cone deals 95"), T->Vital->GetSnapshot().HP, 1000 - 95);
        TestTrue(TEXT("CX_BanChum applies 35% Slow"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().SlowFraction, 0.35, 1.e-6));

        // CX_DanChay hits for 60 + 2 burn ticks (36) then caster death halts remaining 2 ticks!
        CX->Combat->SubmitSkillSlotIntent(7, 2, W.At + 1.0, 0., 0.);
        W.Drain(1.0);
        W.StepDrain(1.0, 3.60, 60); // spawns 1.24, hits ~1.36 (60 dmg), tick 1 ~2.36 (+18), tick 2 ~3.36 (+18)
        TestEqual(TEXT("CX_DanChay 60 direct + 2 burn ticks (36)"), T->Vital->GetSnapshot().HP, 1000 - 95 - 60 - 36);
        W.Collision->MarkDead(CX->Vital->GetLife());
        W.StepDrain(3.60, 6.50, 60);
        TestEqual(TEXT("Caster death halts remaining CX_DanChay burn ticks"), T->Vital->GetSnapshot().HP, 1000 - 95 - 60 - 36);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06CTrapsAndSpecs, "AnimeMMORPG.U06.C.TrapsZonesAndSpecializations", U06CFlags)
bool FU06CTrapsAndSpecs::RunTest(const FString&)
{
    FString Why;
    // Non-color-only CircleSegments check (arming dashed vs armed solid + X mark)
    const auto DashedTrap = UU03TelegraphComponent::CircleSegments(FVector::ZeroVector, 160., 180., 2.f, true, true);
    const auto SolidTrap = UU03TelegraphComponent::CircleSegments(FVector::ZeroVector, 160., 180., 2.f, false, true);
    TestTrue(TEXT("Armed solid trap has more segments than arming dashed trap"), SolidTrap.Num() > DashedTrap.Num());

    // 1. Base Traps & Zone: CX_BayGiamToc (Arm 0.60s, max 2), CX_BayChoang (Arm 0.80s, Stun 1.0s PvE / 0.75s PvP, max 1), CX_VungCam (4 ticks)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 301, 0., true);
        auto* T = W.SpawnPawn(FVector(400, 0, 98.15), 302, 180., false); // right at default 4m deploy point

        // CX_BayGiamToc (slot 3): spawns 0.25, ArmedAt = 0.85 -> 0 dmg at 0.70, triggers at 0.85 for 75 + Slow 50%
        CX->Combat->SubmitSkillSlotIntent(3, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.70, 60);
        TestEqual(TEXT("CX_BayGiamToc unarmed before 0.60s"), T->Vital->GetSnapshot().HP, 1000);
        W.StepDrain(0.70, 0.95, 60);
        TestEqual(TEXT("CX_BayGiamToc triggers for 75"), T->Vital->GetSnapshot().HP, 925);
        TestTrue(TEXT("CX_BayGiamToc Slow 50% PvE"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().SlowFraction, 0.50, 1.e-6));

        // CX_BayChoang (slot 7): spawns 2.30, ArmedAt = 3.10 -> triggers for 60 + Stun 1.0s PvE
        CX->Combat->SubmitSkillSlotIntent(7, 2, W.At + 2.0, 0., 0.);
        W.Drain(2.0);
        W.StepDrain(2.0, 3.20, 60);
        TestEqual(TEXT("CX_BayChoang triggers for 60"), T->Vital->GetSnapshot().HP, 925 - 60);
        TestEqual(TEXT("CX_BayChoang applies Stun"), T->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::Stun));
        TestTrue(TEXT("CX_BayChoang PvE Stun is 1.0s"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().HardEnd - (W.At + 3.10), 1.0, 0.03));

        // CX_VungCam (slot 6): spawns 5.32, ArmedAt = 5.82, ticks at 5.82, 6.82, 7.82, 8.82 -> 35x4 = 140 PvE!
        CX->Combat->SubmitSkillSlotIntent(6, 3, W.At + 5.0, 0., 0.);
        W.Drain(5.0);
        W.StepDrain(5.0, 10.0, 60);
        TestEqual(TEXT("CX_VungCam 4 ticks = 140 dmg PvE"), T->Vital->GetSnapshot().HP, 925 - 60 - 140);
        TestEqual(TEXT("Expired zone cleaned up"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    }

    // 2. SpecA (Cơ Động / Du Kích): replaces CX_BayChoang -> CX_NhayBat & CX_VungCam -> CX_TapKichChay
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 311, 0., true, ESpecTag::SpecA);
        auto* T = W.SpawnPawn(FVector(600, 0, 98.15), 312, 180., false);

        // Must reject replaced CX_BayChoang in SpecA
        auto BadA = DefaultCoXaSlots(ESpecTag::SpecA);
        BadA[7] = {FName(TEXT("CX_BayChoang")), CoXaCode::BayChoang};
        TestFalse(TEXT("SpecA rejects replaced CX_BayChoang"), CX->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::SpecA, BadA, W.At, Why));

        // CX_TapKichChay (slot 6): 4 shots (35x4=140 PvE), 4 ammo spent, 85% cast move speed!
        CX->Combat->SubmitSkillSlotIntent(6, 1, W.At, 0., 0.);
        W.Drain(0.);
        TestEqual(TEXT("CX_TapKichChay spends 4 ammo (8->4)"), CX->Combat->GetU06ResourceState().CurrentAmmo, 4);
        TestTrue(TEXT("CX_TapKichChay allows 85% cast movement (425 cm/s)"), FMath::IsNearlyEqual(CX->GetU01Movement()->GetMaxSpeed(), 425.f, 0.5f));
        W.StepDrain(0., 1.10, 60);
        TestEqual(TEXT("CX_TapKichChay 4 shots deal 140 PvE"), T->Vital->GetSnapshot().HP, 1000 - 140);

        // CX_NhayBat (slot 7): cancels active reload (no free full refill), leaps 5.5m back, refills +2 ammo at completion (4 -> 6)!
        CX->Combat->SubmitReloadIntent(2, W.At + 1.20, 0.);
        W.Drain(1.20);
        TestTrue(TEXT("Reloading before CX_NhayBat"), CX->Combat->GetU06ResourceState().bReloading);
        CX->Combat->SubmitSkillSlotIntent(7, 3, W.At + 1.40, 0., 0.);
        W.Drain(1.40);
        TestFalse(TEXT("CX_NhayBat cancels reload cleanly"), CX->Combat->GetU06ResourceState().bReloading);
        TestEqual(TEXT("No ammo refilled yet at start of CX_NhayBat"), CX->Combat->GetU06ResourceState().CurrentAmmo, 4);
        W.StepDrain(1.40, 1.95, 60);
        TestTrue(TEXT("CX_NhayBat leaps ~5.5m backward"), CX->GetActorLocation().X < -500. && CX->GetActorLocation().X > -590.);
        TestEqual(TEXT("CX_NhayBat refills +2 ammo at completion (4->6)"), CX->Combat->GetU06ResourceState().CurrentAmmo, 6);
    }

    // 3. SpecB (Bẫy / Cơ Giới Sư): replaces CX_TruotLui -> CX_BayKep (2 parallel traps, 0.40s anti-overlap!) & CX_LienXa -> CX_VungMin (3 mines, 0.50s anti-overlap!)
    {
        FU06CWorld W;
        auto* CX = W.SpawnPawn(FVector(0, 0, 98.15), 321, 0., true, ESpecTag::SpecB);
        auto* T = W.SpawnPawn(FVector(400, 0, 98.15), 322, 180., false); // dead center between +/-150cm traps (both within R=160+35=195cm!)

        // Must reject replaced CX_TruotLui in SpecB
        auto BadB = DefaultCoXaSlots(ESpecTag::SpecB);
        BadB[2] = {FName(TEXT("CX_TruotLui")), CoXaCode::TruotLui};
        TestFalse(TEXT("SpecB rejects replaced CX_TruotLui"), CX->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::SpecB, BadB, W.At, Why));

        // CX_BayKep (slot 2): deploys 2 traps at (400, -150) & (400, +150); anti-overlap 0.40s ensures T takes ONLY 1 blast (70 dmg, NOT 140)!
        CX->Combat->SubmitSkillSlotIntent(2, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.StepDrain(0., 0.30, 60);
        TestEqual(TEXT("CX_BayKep spawns 2 parallel traps"), W.Collision->GetEntityWorld().GetEntities().Num(), 2);
        W.StepDrain(0.30, 0.80, 60); // ArmedAt = 0.24 + 0.45 = 0.69s
        TestEqual(TEXT("CX_BayKep anti-overlap 0.40s limits double-trap hit to 1 blast (70 dmg)"), T->Vital->GetSnapshot().HP, 1000 - 70);
        TestTrue(TEXT("CX_BayKep applies 55% Slow PvE"), FMath::IsNearlyEqual(T->Combat->GetCombatSnapshot().SlowFraction, 0.55, 1.e-6));

        // CX_VungMin (slot 1): deploys 3 triangle mines; switch SpecB -> Base revokes ALL remaining entities cleanly (0 leaks)!
        FU06CWorld W2;
        auto* CX2 = W2.SpawnPawn(FVector(0, 0, 98.15), 323, 0., true, ESpecTag::SpecB);
        CX2->Combat->SubmitSkillSlotIntent(1, 1, W2.At, 0., 0.);
        W2.Drain(0.);
        W2.StepDrain(0., 0.40, 60);
        TestEqual(TEXT("CX_VungMin spawns 3 triangle mines"), W2.Collision->GetEntityWorld().GetEntities().Num(), 3);

        // Wait 10.5s out of combat -> switch SpecB -> Base -> ALL 3 mines wiped cleanly!
        W2.StepDrain(0.40, 10.5, 60);
        TestEqual(TEXT("3 mines still active before switch (12s duration)"), W2.Collision->GetEntityWorld().GetEntities().Num(), 3);
        TestTrue(TEXT("SpecB -> Base clean switch succeeds"), CX2->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, DefaultCoXaSlots(ESpecTag::Base), W2.At + 10.5, Why));
        TestEqual(TEXT("Clean switch revokes 100% of active mines"), W2.Collision->GetEntityWorld().GetEntities().Num(), 0);
    }
    return true;
}
#endif
