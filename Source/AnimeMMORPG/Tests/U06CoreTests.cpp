#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02VitalComponent.h"
#include "U02/U02LabDummy.h"
#include "U03/U03ActionModel.h"
#include "U06/U06SkillTypes.h"
#include "U06/U06SkillDataAsset.h"
#include "U06/U06EffectsModel.h"
#include "U06/U06CombatGeometry.h"
#include "U06/U06CombatEntity.h"
#include "U06/U06ExtendedBindings.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

struct FU06A1Access
{
    static AnimeMMORPG::U03::FTimelineModel* Model(UU02CombatComponent* C) { return C ? C->Model.Get() : nullptr; }
    static void SetHP(UU02VitalComponent* V, int32 HP) { if (V) { /* via damage or reset */ } }
};

namespace
{
using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;

constexpr auto U06A1Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

struct FU06TestWorld : FTestWorldWrapper
{
    UWorld* World = nullptr;
    UU02CollisionWorld* Collision = nullptr;
    double At = 0.;

    FU06TestWorld()
    {
        CreateTestWorld(EWorldType::Game);
        World = GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        AddSolidBox(FVector(0, 0, -50), FVector(20000, 20000, 50));
        BeginPlayInTestWorld();
        for (int32 I = 0; I < 10; ++I) TickTestWorld(1.f / 60.f);
        At = World->GetTimeSeconds();
        Collision = World->GetSubsystem<UU02CollisionWorld>();
        Collision->FixtureCritRoll = 0.5;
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

    AU01Character* SpawnPawn(FVector Pos, uint32 GuidWordA, double Yaw = 0.)
    {
        FTransform X(FRotator(0., Yaw, 0.), Pos);
        auto* C = World->SpawnActorDeferred<AU01Character>(AU01Character::StaticClass(), X);
        C->NetworkPawnId = FGuid(GuidWordA, 601, 1, 1);
        C->FinishSpawning(X);
        auto* AI = World->SpawnActor<AAIController>();
        AI->Possess(C);
        C->Combat->SetControlPlaying(true);
        C->GetU01Movement()->SetMovementMode(MOVE_Walking);
        C->GetMesh()->SetAnimInstanceClass(nullptr);
        return C;
    }

    void Drain(double OffsetSeconds = 0.)
    {
        Collision->DrainAt(At + OffsetSeconds);
    }
};

FSkillDefinition MakeTestSkill(const TCHAR* Name, uint32 Code, EProfession Prof = EProfession::KiemVu)
{
    FSkillDefinition D;
    D.Id = {FName(Name), Code};
    D.Version = 1;
    D.Profession = Prof;
    D.Spec = ESpecTag::Base;
    D.Duration = 0.80;
    D.EnergyCost = 10.;
    D.Cooldown = 2.0;
    D.DisplayName = Name;
    D.MontageKey = Name;
    FSkillWindow W;
    W.HitIndex = 0;
    W.ActiveStart = 0.20;
    W.ActiveEnd = 0.30;
    W.RawDamage = 50;
    W.bBlockable = true;
    W.bParryable = (Prof == EProfession::KiemVu);
    D.Windows.Add(W);
    return D;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1DataDriven, "AnimeMMORPG.U06.A1.DataDrivenDefinitionAndCapture", U06A1Flags)
bool FU06A1DataDriven::RunTest(const FString&)
{
    // 1. UDataAsset meter -> cm conversion + PvP explicit override resolution
    auto* Asset = NewObject<UU06SkillDataAsset>();
    Asset->SkillName = TEXT("U06_TestBox");
    Asset->SkillCode = 2001;
    Asset->DurationSeconds = 0.90;
    Asset->EnergyCost = 20.;
    Asset->CooldownSeconds = 5.0;
    Asset->bCanFeint = true;
    FU06SkillWindowAsset Win;
    Win.HitIndex = 0;
    Win.ActiveStartSeconds = 0.25;
    Win.ActiveEndSeconds = 0.35;
    Win.RawDamage = 120;
    Win.DeliveryKind = uint8(EDeliveryKind::MeleeBox);
    Win.BoxFullSizeMeters = FVector(3.0, 1.6, 2.0);
    Win.BoxCenterFromFeetMeters = FVector(1.5, 0.0, 1.0);
    Win.bBlockable = true;
    Win.bParryable = true;
    Asset->Windows.Add(Win);
    Asset->bHasPvPOverride = true;
    Asset->PvPWindowRawDamages = {95};
    Asset->PvPCooldownSeconds = 6.5;
    Asset->PvPSummaryNote = TEXT("PvP raw 95, CD 6.5s");

    const FSkillDefinition PvE = Asset->ToDefinition();
    TestTrue(TEXT("Valid skill asset conversion"), PvE.IsValid());
    TestEqual(TEXT("Box full 3x1.6x2m -> half 150x80x100cm"), PvE.Windows[0].Delivery.HalfExtentsCm, FVector(150., 80., 100.));
    TestEqual(TEXT("Center 1.5x0x1m -> 150x0x100cm"), PvE.Windows[0].Delivery.CenterFromFeetCm, FVector(150., 0., 100.));
    TestEqual(TEXT("PvE raw preserved"), PvE.ResolveForRuleSet(ERuleSet::PvE).Windows[0].RawDamage, 120);
    const FSkillDefinition PvP = PvE.ResolveForRuleSet(ERuleSet::PvP);
    TestEqual(TEXT("PvP explicit raw override"), PvP.Windows[0].RawDamage, 95);
    TestEqual(TEXT("PvP explicit CD override"), PvP.Cooldown, 6.5);

    // 2. Legacy U03 parity & immutable capture
    for (uint8 I = 0; I < 6; ++I)
    {
        const auto& L = FSkillRegistry::FromLegacyAction(I);
        const auto& Old = Definition(static_cast<EAction>(I));
        TestTrue(TEXT("Legacy skill valid"), L.IsValid());
        TestEqual(TEXT("Legacy raw matches U03"), L.Windows[0].RawDamage, Old.RawDamage);
        TestEqual(TEXT("Legacy duration matches U03"), L.Duration, Old.Duration);
        TestEqual(TEXT("Legacy active start matches U03"), L.FirstActiveStart(), Old.ActiveStart);
        TestEqual(TEXT("Legacy active end matches U03"), L.LastActiveEnd(), Old.ActiveEnd);
        TestEqual(TEXT("Legacy Feint only on Q"), L.Policy.bCanFeint, I == uint8(EAction::Q));
        TestEqual(TEXT("Legacy Interrupt only on E"), L.Windows[0].bInterrupt, I == uint8(EAction::E));
    }

    FSkillRegistry Reg;
    FSkillDefinition Mut = PvE;
    Reg.Register(Mut);
    FActionInstance Inst(*Reg.FindByCode(2001), {{FGuid(1, 2, 3, 4), 1}, 1}, 0., 0.);
    Mut.Windows[0].RawDamage = 999;
    Reg.Register(Mut);
    TestEqual(TEXT("ActionInstance captures immutable copy"), Inst.GetSkillDefinition().Windows[0].RawDamage, 120);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1MultiHit, "AnimeMMORPG.U06.A1.MultiHitWindowsAndDedup", U06A1Flags)
bool FU06A1MultiHit::RunTest(const FString&)
{
    FU06TestWorld W;
    auto* Attacker = W.SpawnPawn(FVector(0, 0, 98.15), 10, 0.);
    auto* Target = W.SpawnPawn(FVector(150, 0, 98.15), 20, 180.);

    FSkillDefinition Multi;
    Multi.Id = {TEXT("KV_LienTram_Test"), 2101};
    Multi.Version = 1;
    Multi.Profession = EProfession::KiemVu;
    Multi.Duration = 0.95;
    Multi.EnergyCost = 30.;
    Multi.Cooldown = 8.0;
    const double Starts[3] = {0.22, 0.36, 0.52};
    const double Ends[3] = {0.28, 0.42, 0.60};
    const int32 Raws[3] = {40, 45, 65};
    for (uint16 H = 0; H < 3; ++H)
    {
        FSkillWindow Win;
        Win.HitIndex = H;
        Win.ActiveStart = Starts[H];
        Win.ActiveEnd = Ends[H];
        Win.RawDamage = Raws[H];
        Win.bBlockable = true;
        Win.bParryable = true;
        Multi.Windows.Add(Win);
    }

    TestTrue(TEXT("Register multi-hit skill"), Attacker->Combat->RegisterSkillDefinition(Multi));
    FU06A1Access::Model(Attacker->Combat)->Loadout().Slots[0] = Multi.Id;
    Attacker->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
    W.Drain(0.);
    TestEqual(TEXT("Multi-hit accepted"), Attacker->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));

    // Step across all 3 windows in fine increments — dedup must allow exactly 1 hit per HitIndex (3 total = 150 dmg).
    for (int32 Step = 1; Step <= 60; ++Step) W.Drain(Step * 0.02);
    TestEqual(TEXT("3 independent hits = 150 dmg"), Target->Vital->GetSnapshot().HP, 1000 - 150);
    int32 MultiHits = 0;
    for (const auto& R : W.Collision->DamageResults)
        if (R.Hit.Id.Action.Source.Pawn == Attacker->NetworkPawnId && R.Hit.SkillCode == 2101) ++MultiHits;
    TestEqual(TEXT("Exactly 3 confirmed hits"), MultiHits, 3);

    // Cutoff between hit 1 and hit 2 (via HardCC at 0.30) must suppress hits 2 and 3.
    FU06TestWorld W2;
    auto* A2 = W2.SpawnPawn(FVector(0, 0, 98.15), 11, 0.);
    auto* T2 = W2.SpawnPawn(FVector(150, 0, 98.15), 21, 180.);
    A2->Combat->RegisterSkillDefinition(Multi);
    FU06A1Access::Model(A2->Combat)->Loadout().Slots[0] = Multi.Id;
    A2->Combat->SubmitSkillSlotIntent(0, 1, W2.At, 0.);
    W2.Drain(0.);
    W2.Drain(0.30);
    TestEqual(TEXT("Only hit 1 applied before cutoff"), T2->Vital->GetSnapshot().HP, 1000 - 40);
    TestTrue(TEXT("HardCC cancels remaining multi-hit windows"), W2.Collision->ApplyLifecycle(A2->Combat, W2.At + 0.30, ECutoff::HardCC, false));
    W2.Drain(1.0);
    TestEqual(TEXT("Hits 2 and 3 suppressed after cutoff"), T2->Vital->GetSnapshot().HP, 1000 - 40);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1Effects, "AnimeMMORPG.U06.A1.EffectsDoTHealShieldStatMod", U06A1Flags)
bool FU06A1Effects::RunTest(const FString&)
{
    FU06TestWorld W;
    auto* Attacker = W.SpawnPawn(FVector(0, 0, 98.15), 30, 0.);
    auto* Target = W.SpawnPawn(FVector(140, 0, 98.15), 40, 180.);

    // Skill applying 20 direct dmg + DoT (15 x 4 ticks every 0.5s) + self Heal 50 + self Shield 100
    FSkillDefinition DotSkill = MakeTestSkill(TEXT("DoTSkill"), 2201);
    DotSkill.Windows[0].RawDamage = 20;
    FEffectSpec Dot;
    Dot.Kind = EEffectKind::DoT;
    Dot.Magnitude = 15.;
    Dot.IntervalSeconds = 0.50;
    Dot.Ticks = 4;
    Dot.SourceKey = 9001;
    DotSkill.Windows[0].OnHitTargetEffects.Add(Dot);
    FEffectSpec Shield;
    Shield.Kind = EEffectKind::Shield;
    Shield.Magnitude = 100.;
    Shield.DurationSeconds = 5.0;
    Shield.SourceKey = 9002;
    DotSkill.OnCastSelfEffects.Add(Shield);
    FEffectSpec SpeedMod;
    SpeedMod.Kind = EEffectKind::StatMod;
    SpeedMod.StatMod = EStatModKind::MoveSpeedMultiplier;
    SpeedMod.Magnitude = 0.25; // +25% speed
    SpeedMod.DurationSeconds = 2.0;
    SpeedMod.SourceKey = 9003;
    DotSkill.OnCastSelfEffects.Add(SpeedMod);

    Attacker->Combat->RegisterSkillDefinition(DotSkill);
    FU06A1Access::Model(Attacker->Combat)->Loadout().Slots[0] = DotSkill.Id;
    Attacker->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
    W.Drain(0.);
    TestEqual(TEXT("Cast self Shield granted"), Attacker->Vital->GetSnapshot().Shield, 100);
    TestTrue(TEXT("Cast self StatMod speed +25%"), FMath::IsNearlyEqual(FU06A1Access::Model(Attacker->Combat)->Effects().GetMoveSpeedMultiplier(W.At), 1.25, 1.e-6));

    // Advance to hit (0.20) + 2 DoT ticks (0.70, 1.20) — Target holds Guard after hit, DoT must NOT be blocked!
    W.Drain(0.25);
    TestEqual(TEXT("Direct hit applied"), Target->Vital->GetSnapshot().HP, 980);
    Target->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.25, 180.);
    W.Drain(1.25); // 2 ticks at 0.70 and 1.20 = 30 unblocked DoT dmg -> HP 950
    TestEqual(TEXT("2 DoT ticks bypass block"), Target->Vital->GetSnapshot().HP, 950);

    // Description §19: Caster death IMMEDIATELY stops remaining 2 DoT ticks!
    W.Collision->MarkDead(Attacker->Vital->GetLife());
    W.Drain(3.0);
    TestEqual(TEXT("Caster death stops remaining DoT ticks"), Target->Vital->GetSnapshot().HP, 950);

    // Heal caps at MaxHP
    TestEqual(TEXT("Heal restores 50 HP up to MaxHP"), Target->Vital->ApplyHeal(200, W.At + 3.0), 50);
    TestEqual(TEXT("HP capped at 1000"), Target->Vital->GetSnapshot().HP, 1000);

    // Parry grants ParryCounterReady for KiemVu
    FU06TestWorld W2;
    auto* A = W2.SpawnPawn(FVector(0, 0, 98.15), 31, 0.);
    auto* D = W2.SpawnPawn(FVector(140, 0, 98.15), 41, 180.);
    A->Combat->SubmitAttackIntent(1, W2.At, 0.); // Active starts at +0.16
    W2.Drain(0.);
    W2.Drain(0.10);
    D->Combat->SubmitCombatIntent(ECommand::Guard, 1, W2.At + 0.10, 180.); // Parry window [0.10, 0.22)
    W2.Drain(0.10);
    W2.Drain(0.20);
    TestEqual(TEXT("Parried hit does 0 dmg"), D->Vital->GetSnapshot().HP, 1000);
    TestTrue(TEXT("Parry grants ParryCounterReady tag"), FU06A1Access::Model(D->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W2.At + 0.20));
    TestTrue(TEXT("ParryCounterReady still valid before 1.20s expiry"), FU06A1Access::Model(D->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W2.At + 0.16 + 1.19));
    TestFalse(TEXT("ParryCounterReady expires at exact 1.20s deadline"), FU06A1Access::Model(D->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W2.At + 0.16 + 1.20));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1AmmoReload, "AnimeMMORPG.U06.A1.AmmoAndReloadLifecycle", U06A1Flags)
bool FU06A1AmmoReload::RunTest(const FString&)
{
    FTimelineModel M({FGuid(50, 1, 1, 1), 1}, 0.);
    FSkillDefinition Shot = MakeTestSkill(TEXT("CX_Shot_Test"), 2301, EProfession::CoXa);
    Shot.Duration = 0.30;
    Shot.EnergyCost = 10.;
    Shot.AmmoCost = 3;
    Shot.Cooldown = 0.50;
    M.Registry().Register(Shot);
    M.Loadout().bInSafeZone = true;
    FString Why;
    TestTrue(TEXT("Switch to CoXa"), M.SwitchBuildClean(EProfession::CoXa, ESpecTag::Base, {}, 0., Why));
    M.Loadout().Slots[0] = Shot.Id;
    TestEqual(TEXT("CoXa starts with 8/8 ammo"), M.Ammo().Current, 8);

    TArray<FActiveInterval> Out;
    FAdmissionContext Ctx; Ctx.bDodgeEnabled = true; Ctx.bDefenseEnabled = true;
    auto Send = [&](uint64 Seq, double T, ECommand Cmd, uint8 Slot = 0xFF)
    {
        FCombatIntent I{Seq, M.GetLife(), Cmd, T, 0., FVector2D::ZeroVector, 0., Slot};
        return M.SubmitBatchUnopposed({I}, Ctx, Out)[0].Result;
    };

    // Shoot twice (8 -> 5 -> 2 ammo)
    TestEqual(TEXT("Shot 1 spends 3 ammo"), Send(1, 0.0, ECommand::SkillSlot, 0), EAdmission::Accepted);
    TestEqual(TEXT("Ammo = 5"), M.Ammo().Current, 5);
    TestEqual(TEXT("Shot 2 spends 3 ammo"), Send(2, 0.6, ECommand::SkillSlot, 0), EAdmission::Accepted);
    TestEqual(TEXT("Ammo = 2"), M.Ammo().Current, 2);
    const double EnergyBeforeFail = M.Resources().Energy();

    // 3rd shot requires 3 ammo (only 2 left) -> Resource rejection, no energy or CD spent
    TestEqual(TEXT("Insufficient ammo rejected"), Send(3, 1.2, ECommand::SkillSlot, 0), EAdmission::Resource);
    TestEqual(TEXT("No energy spent on ammo fail"), M.Resources().Energy(), EnergyBeforeFail + 0.0); // Advance already applied
    TestEqual(TEXT("Ammo still 2"), M.Ammo().Current, 2);

    // Start manual reload at T=1.3 -> completes at exact T=2.80 (half-open!)
    TestEqual(TEXT("Manual reload accepted"), Send(4, 1.3, ECommand::Reload), EAdmission::Accepted);
    TestTrue(TEXT("Reloading active"), M.Ammo().bReloading);
    M.AdvanceUnopposed(2.799999, Out);
    TestTrue(TEXT("Still reloading before 1.50s"), M.Ammo().bReloading);
    TestEqual(TEXT("Ammo still 2 before deadline"), M.Ammo().Current, 2);
    M.AdvanceUnopposed(2.80, Out);
    TestFalse(TEXT("Reload completes at exact 1.50s"), M.Ammo().bReloading);
    TestEqual(TEXT("Ammo full 8/8"), M.Ammo().Current, 8);

    // Reload cancelled by Dodge or Interrupt yields 0 ammo restored
    TestEqual(TEXT("Spend 3 ammo again"), Send(5, 3.0, ECommand::SkillSlot, 0), EAdmission::Accepted);
    TestEqual(TEXT("Start reload at 3.5"), Send(6, 3.5, ECommand::Reload), EAdmission::Accepted);
    TestEqual(TEXT("Dodge cancels reload"), Send(7, 4.0, ECommand::Dodge), EAdmission::Accepted);
    TestFalse(TEXT("Reload cancelled by dodge"), M.Ammo().bReloading);
    TestEqual(TEXT("Cancelled reload restored 0 ammo"), M.Ammo().Current, 5);

    // Interrupt cancels reload
    TestEqual(TEXT("Start reload at 5.0"), Send(8, 5.0, ECommand::Reload), EAdmission::Accepted);
    TestTrue(TEXT("Interrupt cuts reload"), M.CancelUnopposed(ECutoff::Interrupt, 5.5, true, Out));
    TestFalse(TEXT("Reload interrupted"), M.Ammo().bReloading);
    TestEqual(TEXT("Interrupted reload restored 0 ammo"), M.Ammo().Current, 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1GeometryAndMotion, "AnimeMMORPG.U06.A1.ParameterizedGeometryAndMotion", U06A1Flags)
bool FU06A1GeometryAndMotion::RunTest(const FString&)
{
    // 1. Custom MeleeBox (longer 4m box hits target at 320cm that default 2m box misses)
    const auto DefaultMiss = SphereAttackContact(FVector::ZeroVector, FVector::ZeroVector, 0., FVector(320, 0, 70), FVector(320, 0, 70), 35., 0., 1.);
    const auto CustomHit = SphereBoxContact(FVector::ZeroVector, FVector::ZeroVector, 0., FVector(200, 0, 90), FVector(200, 60, 90), FVector(320, 0, 70), FVector(320, 0, 70), 35., 0., 1.);
    TestFalse(TEXT("Default 2m box misses at 320cm"), DefaultMiss.bHit);
    TestTrue(TEXT("Custom 4m box hits at 320cm"), CustomHit.bHit);

    // 2. MeleeCone (half-angle 45 deg hits forward, rejects behind)
    const auto ConeFront = SphereConeContact(FVector::ZeroVector, FVector::ZeroVector, 0., 250., 45., 180., FVector(180, 30, 80), FVector(180, 30, 80), 35., 0., 1.);
    const auto ConeBack = SphereConeContact(FVector::ZeroVector, FVector::ZeroVector, 0., 250., 45., 180., FVector(-120, 0, 80), FVector(-120, 0, 80), 35., 0., 1.);
    TestTrue(TEXT("Cone hits front target"), ConeFront.bHit);
    TestFalse(TEXT("Cone rejects rear target"), ConeBack.bHit);

    // 3. PlanAuthorityMotion swept skill dash in world (moves ~400cm forward, stops at wall)
    FU06TestWorld W;
    auto* Dasher = W.SpawnPawn(FVector(0, 0, 98.15), 60, 0.);
    FSkillDefinition Dash = MakeTestSkill(TEXT("DashSkill"), 2401);
    Dash.Duration = 0.60;
    Dash.Motion.bEnabled = true;
    Dash.Motion.StartOffsetSeconds = 0.05;
    Dash.Motion.EndOffsetSeconds = 0.30;
    Dash.Motion.DistanceCm = 400.;
    Dash.Motion.DirectionMode = EMotionDirectionMode::AimForward;
    Dasher->Combat->RegisterSkillDefinition(Dash);
    FU06A1Access::Model(Dasher->Combat)->Loadout().Slots[0] = Dash.Id;
    Dasher->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
    W.Drain(0.);
    for (int32 I = 1; I <= 25; ++I) W.Drain(I * 0.02);
    TestTrue(TEXT("Authority dash moved ~400cm forward"), Dasher->GetActorLocation().X > 380. && Dasher->GetActorLocation().X < 420.);

    // Wall blocks dash cleanly
    FU06TestWorld W2;
    auto* Dasher2 = W2.SpawnPawn(FVector(0, 0, 98.15), 61, 0.);
    W2.AddSolidBox(FVector(200, 0, 100), FVector(20, 200, 200));
    Dasher2->Combat->RegisterSkillDefinition(Dash);
    FU06A1Access::Model(Dasher2->Combat)->Loadout().Slots[0] = Dash.Id;
    Dasher2->Combat->SubmitSkillSlotIntent(0, 1, W2.At, 0.);
    W2.Drain(0.);
    for (int32 I = 1; I <= 25; ++I) W2.Drain(I * 0.02);
    TestTrue(TEXT("Wall stops swept skill dash"), Dasher2->GetActorLocation().X < 160.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1Entities, "AnimeMMORPG.U06.A1.CombatEntityProjectileTrapZone", U06A1Flags)
bool FU06A1Entities::RunTest(const FString&)
{
    // 1. Projectile: hits unobstructed target, cannot be parried, blocked by wall, revoked on caster death
    {
        FU06TestWorld W;
        auto* Shooter = W.SpawnPawn(FVector(0, 0, 98.15), 70, 0.);
        auto* Target = W.SpawnPawn(FVector(500, 0, 98.15), 80, 180.);
        FSkillDefinition Proj = MakeTestSkill(TEXT("ProjTest"), 2501, EProfession::CoXa);
        Proj.Duration = 0.50;
        Proj.Windows[0].ActiveStart = 0.10;
        Proj.Windows[0].ActiveEnd = 0.15;
        Proj.Windows[0].RawDamage = 80;
        Proj.Windows[0].bBlockable = true;
        Proj.Windows[0].bParryable = false;
        Proj.Windows[0].Delivery.Kind = EDeliveryKind::Projectile;
        Proj.Windows[0].Delivery.SpeedCmPerSec = 1000.;
        Proj.Windows[0].Delivery.ProjectileRadiusCm = 12.;
        Proj.Windows[0].Delivery.MaxRangeCm = 2000.;
        Proj.Windows[0].Delivery.MaxPierce = 1;

        Shooter->Combat->RegisterSkillDefinition(Proj);
        FU06A1Access::Model(Shooter->Combat)->Loadout().Slots[0] = Proj.Id;
        Shooter->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.Drain(0.45);
        Target->Combat->SubmitCombatIntent(ECommand::Guard, 1, W.At + 0.45, 180.); // Guard/parry open right before impact
        W.Drain(0.45);
        W.Drain(0.65); // Projectile hits Guard -> Block (30% of 80 = 24 dmg, NOT Parry 0 dmg!)
        TestEqual(TEXT("Projectile blocked (not parried!): 24 dmg"), Target->Vital->GetSnapshot().HP, 1000 - 24);
        TestEqual(TEXT("Single-hit projectile consumed"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    }
    // 2. Projectile blocked by wall
    {
        FU06TestWorld W;
        auto* Shooter = W.SpawnPawn(FVector(0, 0, 98.15), 71, 0.);
        auto* Target = W.SpawnPawn(FVector(500, 0, 98.15), 81, 180.);
        W.AddSolidBox(FVector(250, 0, 120), FVector(20, 200, 200));
        FSkillDefinition Proj = MakeTestSkill(TEXT("ProjWall"), 2502, EProfession::CoXa);
        Proj.Windows[0].ActiveStart = 0.05; Proj.Windows[0].ActiveEnd = 0.10; Proj.Windows[0].RawDamage = 80;
        Proj.Windows[0].Delivery.Kind = EDeliveryKind::Projectile;
        Proj.Windows[0].Delivery.SpeedCmPerSec = 1000.; Proj.Windows[0].Delivery.MaxRangeCm = 2000.;
        Shooter->Combat->RegisterSkillDefinition(Proj);
        FU06A1Access::Model(Shooter->Combat)->Loadout().Slots[0] = Proj.Id;
        Shooter->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.Drain(1.5);
        TestEqual(TEXT("Wall blocks projectile (0 dmg)"), Target->Vital->GetSnapshot().HP, 1000);
        TestEqual(TEXT("Wall destroys projectile"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    }
    // 3. Caster death mid-flight revokes projectile (Description §19)
    {
        FU06TestWorld W;
        auto* Shooter = W.SpawnPawn(FVector(0, 0, 98.15), 72, 0.);
        auto* Target = W.SpawnPawn(FVector(1000, 0, 98.15), 82, 180.);
        FSkillDefinition Proj = MakeTestSkill(TEXT("ProjDeath"), 2503, EProfession::CoXa);
        Proj.Windows[0].ActiveStart = 0.05; Proj.Windows[0].ActiveEnd = 0.10; Proj.Windows[0].RawDamage = 80;
        Proj.Windows[0].Delivery.Kind = EDeliveryKind::Projectile;
        Proj.Windows[0].Delivery.SpeedCmPerSec = 1000.; Proj.Windows[0].Delivery.MaxRangeCm = 2000.;
        Shooter->Combat->RegisterSkillDefinition(Proj);
        FU06A1Access::Model(Shooter->Combat)->Loadout().Slots[0] = Proj.Id;
        Shooter->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.Drain(0.20); // spawned at 0.05, now in flight at ~150cm
        TestEqual(TEXT("Projectile active in flight"), W.Collision->GetEntityWorld().GetEntities().Num(), 1);
        W.Collision->MarkDead(Shooter->Vital->GetLife());
        TestEqual(TEXT("Caster death immediately revokes projectile"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
        W.Drain(2.0);
        TestEqual(TEXT("Revoked projectile deals 0 dmg"), Target->Vital->GetSnapshot().HP, 1000);
    }
    // 4. Trap ArmDelay + Trigger + MaxActive cap + Zone periodic ticks
    {
        FU06TestWorld W;
        auto* Caster = W.SpawnPawn(FVector(0, 0, 98.15), 73, 0.);
        auto* Target = W.SpawnPawn(FVector(400, 0, 98.15), 83, 180.);
        FSkillDefinition Trap = MakeTestSkill(TEXT("TrapTest"), 2504, EProfession::CoXa);
        Trap.Cooldown = 0.1; Trap.EnergyCost = 0.;
        Trap.Windows[0].ActiveStart = 0.10; Trap.Windows[0].ActiveEnd = 0.15; Trap.Windows[0].RawDamage = 75;
        Trap.Windows[0].bBlockable = false; Trap.Windows[0].bParryable = false;
        Trap.Windows[0].Delivery.Kind = EDeliveryKind::Trap;
        Trap.Windows[0].Delivery.DeployMaxRangeCm = 400.;
        Trap.Windows[0].Delivery.ArmDelaySeconds = 0.60;
        Trap.Windows[0].Delivery.DurationSeconds = 10.0;
        Trap.Windows[0].Delivery.RadiusCm = 150.;
        Trap.Windows[0].Delivery.EffectRadiusCm = 160.;
        Trap.Windows[0].Delivery.MaxActivePerCaster = 2;

        Caster->Combat->RegisterSkillDefinition(Trap);
        FU06A1Access::Model(Caster->Combat)->Loadout().Slots[0] = Trap.Id;
        Caster->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0., 0.);
        W.Drain(0.);
        W.Drain(0.50); // ArmedAt = 0.70, not yet armed at 0.50!
        TestEqual(TEXT("Unarmed trap does not damage target"), Target->Vital->GetSnapshot().HP, 1000);
        W.Drain(0.80); // Armed at 0.70 -> triggers immediately on Target at 400cm!
        TestEqual(TEXT("Armed trap triggers for 75 dmg"), Target->Vital->GetSnapshot().HP, 925);
        TestEqual(TEXT("Triggered trap consumed"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);

        // Zone periodic ticks (35 x 3 ticks) stopped early on caster death
        FSkillDefinition Zone = MakeTestSkill(TEXT("ZoneTest"), 2505, EProfession::CoXa);
        Zone.Windows[0].ActiveStart = 0.10; Zone.Windows[0].ActiveEnd = 0.15; Zone.Windows[0].RawDamage = 35;
        Zone.Windows[0].bBlockable = false; Zone.Windows[0].bParryable = false;
        Zone.Windows[0].Delivery.Kind = EDeliveryKind::Zone;
        Zone.Windows[0].Delivery.DeployMaxRangeCm = 400.;
        Zone.Windows[0].Delivery.ArmDelaySeconds = 0.20;
        Zone.Windows[0].Delivery.DurationSeconds = 4.0;
        Zone.Windows[0].Delivery.TickIntervalSeconds = 1.0;
        Zone.Windows[0].Delivery.RadiusCm = 200.;
        Caster->Combat->RegisterSkillDefinition(Zone);
        FU06A1Access::Model(Caster->Combat)->Loadout().Slots[1] = Zone.Id;
        Caster->Combat->SubmitSkillSlotIntent(1, 2, W.At + 1.0, 0., 0.);
        W.Drain(1.0); // admit at 1.0 -> spawn 1.1 -> armed 1.3 -> ticks at 1.3 and 2.3
        W.Drain(2.4);
        TestEqual(TEXT("Zone dealt 2 ticks (70 dmg)"), Target->Vital->GetSnapshot().HP, 925 - 70);
        W.Collision->MarkDead(Caster->Vital->GetLife());
        W.Drain(5.5);
        TestEqual(TEXT("Caster death halts future zone ticks"), Target->Vital->GetSnapshot().HP, 925 - 70);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1LoadoutAndCleanSwitch, "AnimeMMORPG.U06.A1.LoadoutCapabilitiesAndCleanSwitch", U06A1Flags)
bool FU06A1LoadoutAndCleanSwitch::RunTest(const FString&)
{
    FU06TestWorld W;
    auto* Player = W.SpawnPawn(FVector(0, 0, 98.15), 90, 0.);
    auto* Enemy = W.SpawnPawn(FVector(600, 0, 98.15), 91, 180.);

    // Setup 10-skill pool for CoXa and test slot validation
    TArray<FSkillId> Pool, Valid8, Dup8;
    for (uint32 I = 0; I < 10; ++I)
    {
        auto S = MakeTestSkill(*FString::Printf(TEXT("CX_S%u"), I), 3000 + I, EProfession::CoXa);
        Player->Combat->RegisterSkillDefinition(S);
        Pool.Add(S.Id);
        if (I < 8) Valid8.Add(S.Id);
    }
    Dup8 = Valid8; Dup8[7] = Dup8[0];

    FString Reason;
    // 1. Blocked outside SafeZone
    TestFalse(TEXT("Switch denied outside SafeZone"), Player->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, Valid8, W.At, Reason));
    Player->Combat->SetSafeZoneAuthority(true);

    // 2. Blocked within 10s of hostile action
    FU06A1Access::Model(Player->Combat)->Loadout().MarkHostile(W.At);
    TestFalse(TEXT("Switch denied within 10s combat window"), Player->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, Valid8, W.At + 9.9, Reason));

    // 3. Duplicate slot rejected even when SafeZone & OutOfCombat
    TestFalse(TEXT("Duplicate skill slots rejected"), Player->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, Dup8, W.At + 10.5, Reason));

    // 4. Plant Shield, Tag, Trap, and outgoing DoT on Enemy before switching — ALL must be wiped cleanly!
    Player->Vital->AddSkillShield(777, 150, W.At + 60., W.At + 10.5);
    FU06A1Access::Model(Player->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 5.0, W.At + 10.5);
    FU06A1Access::Model(Enemy->Combat)->Effects().ApplyDoT(Player->Vital->GetLife(), 2201, 2201, 20., 1., 1.0, 5, W.At + 10.5);
    // Also spawn a trap owned by Player
    FSkillDefinition Trap = MakeTestSkill(TEXT("LeakTrap"), 3100, EProfession::KiemVu);
    Trap.Policy.bCountsAsHostile = false;
    Trap.Windows[0].ActiveStart = 0.0; Trap.Windows[0].ActiveEnd = 0.05;
    Trap.Windows[0].Delivery.Kind = EDeliveryKind::Trap;
    Trap.Windows[0].Delivery.DurationSeconds = 20.;
    Player->Combat->RegisterSkillDefinition(Trap);
    FU06A1Access::Model(Player->Combat)->Loadout().Slots[0] = Trap.Id;
    Player->Combat->SubmitSkillSlotIntent(0, 1, W.At + 10.5, 0.);
    W.Drain(10.5);
    TestEqual(TEXT("Trap spawned before switch"), W.Collision->GetEntityWorld().GetEntities().Num(), 1);

    // Perform clean switch to CoXa
    TestTrue(TEXT("Clean switch to CoXa succeeds"), Player->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, Valid8, W.At + 10.5, Reason));
    TestEqual(TEXT("Shield cleared on switch"), Player->Vital->GetSnapshot().Shield, 0);
    TestFalse(TEXT("ParryCounterReady cleared on switch"), FU06A1Access::Model(Player->Combat)->Effects().HasTag(ESkillTag::ParryCounterReady, W.At + 10.5));
    TestEqual(TEXT("Outgoing DoT on enemy cleared on switch"), FU06A1Access::Model(Enemy->Combat)->Effects().GetDoTs().Num(), 0);
    TestEqual(TEXT("Active trap revoked on switch"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    TestFalse(TEXT("CoXa has NO Guard capability"), Player->Combat->GetU06Loadout().bHasGuard);
    TestFalse(TEXT("CoXa has NO Parry capability"), Player->Combat->GetU06Loadout().bHasParry);
    TestTrue(TEXT("CoXa has AimMode capability"), Player->Combat->GetU06Loadout().bHasAimMode);
    TestEqual(TEXT("CoXa ammo initialized 8/8"), Player->Combat->GetU06ResourceState().CurrentAmmo, 8);

    // 5. Hard rule U06.08: CoXa submitting Guard is REJECTED with Unsupported!
    Player->Combat->SubmitCombatIntent(ECommand::Guard, 2, W.At + 10.6, 0.);
    W.Drain(10.6);
    TestEqual(TEXT("CoXa Guard rejected as Unsupported"), Player->Combat->GetAdmission().Admission, uint8(EAdmission::Unsupported));
    TestFalse(TEXT("CoXa never enters Guard"), Player->Combat->GetCombatSnapshot().bGuard);

    // 6. CoXa RMB AimPress activates AimMode and grants AimSteady after 0.25s
    Player->Combat->SubmitAimIntent(true, 3, W.At + 10.7, 0.);
    W.Drain(10.7);
    TestEqual(TEXT("CoXa AimPress accepted"), Player->Combat->GetAdmission().Admission, uint8(EAdmission::Accepted));
    TestTrue(TEXT("CoXa Aiming active"), Player->Combat->GetU06ResourceState().bAiming);
    W.Drain(10.96);
    TestTrue(TEXT("CoXa AimSteady active after 0.25s"), Player->Combat->GetU06ResourceState().bAimSteady);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1PvEPvP, "AnimeMMORPG.U06.A1.ExplicitPvEPvPRuleSet", U06A1Flags)
bool FU06A1PvEPvP::RunTest(const FString&)
{
    FSkillDefinition Split = MakeTestSkill(TEXT("SplitSkill"), 2601);
    Split.Windows[0].RawDamage = 135;
    Split.PvPOverride.bHasOverride = true;
    Split.PvPOverride.WindowRawDamages = {115};
    Split.PvPOverride.SummaryNote = TEXT("PvP 115");

    // PvE run -> 135 dmg
    {
        FU06TestWorld W;
        auto* A = W.SpawnPawn(FVector(0, 0, 98.15), 101, 0.);
        auto* T = W.SpawnPawn(FVector(150, 0, 98.15), 102, 180.);
        A->Combat->SetRuleSetAuthority(ERuleSet::PvE);
        A->Combat->RegisterSkillDefinition(Split);
        FU06A1Access::Model(A->Combat)->Loadout().Slots[0] = Split.Id;
        A->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
        W.Drain(0.);
        W.Drain(0.5);
        TestEqual(TEXT("PvE uses explicit PvE damage 135"), T->Vital->GetSnapshot().HP, 1000 - 135);
    }
    // PvP run -> 115 dmg
    {
        FU06TestWorld W;
        auto* A = W.SpawnPawn(FVector(0, 0, 98.15), 103, 0.);
        auto* T = W.SpawnPawn(FVector(150, 0, 98.15), 104, 180.);
        A->Combat->SetRuleSetAuthority(ERuleSet::PvP);
        A->Combat->RegisterSkillDefinition(Split);
        FU06A1Access::Model(A->Combat)->Loadout().Slots[0] = Split.Id;
        A->Combat->SubmitSkillSlotIntent(0, 1, W.At, 0.);
        W.Drain(0.);
        W.Drain(0.5);
        TestEqual(TEXT("PvP uses explicit PvPOverride damage 115"), T->Vital->GetSnapshot().HP, 1000 - 115);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06A1SettingsV3, "AnimeMMORPG.U06.A1.SettingsV3Migration", U06A1Flags)
bool FU06A1SettingsV3::RunTest(const FString&)
{
    AnimeMMORPG::U01::FPreferences Base, OutBase;
    FExtendedPreferences Ext, OutExt;
    TestEqual(TEXT("Reload default C"), Ext.Keys[Reload], EKeys::C);
    TestEqual(TEXT("SkillScreen default K"), Ext.Keys[SkillScreen], EKeys::K);
    TestEqual(TEXT("SkillR default R"), Ext.Keys[SkillR], EKeys::R);

    // Cross-conflict against U01 base bindings rejected
    TestFalse(TEXT("Cannot bind Reload to W (U01 Forward)"), ExtendedBindingError(Base, Ext, Reload, EKeys::W).IsEmpty());
    TestFalse(TEXT("Cannot bind Reload to Escape"), ExtendedBindingError(Base, Ext, Reload, EKeys::Escape).IsEmpty());
    TestFalse(TEXT("Cannot bind Reload to wheel"), ExtendedBindingError(Base, Ext, Reload, EKeys::MouseScrollUp).IsEmpty());
    TestFalse(TEXT("Cannot bind Reload to chord"), ExtendedBindingError(Base, Ext, Reload, EKeys::T, true).IsEmpty());
    TestTrue(TEXT("Unused key T valid for Reload"), ExtendedBindingError(Base, Ext, Reload, EKeys::T).IsEmpty());

    // Clean v3 round-trip
    Ext.Keys[Reload] = EKeys::T;
    const FString V3 = EncodePreferencesV3(Base, Ext);
    TestTrue(TEXT("Clean v3 decodes with no recovery"), DecodePreferencesV3(V3, OutBase, OutExt).IsEmpty());
    TestEqual(TEXT("Custom Reload T preserved"), OutExt.Keys[Reload], EKeys::T);

    // Clean v2 migration -> defaults populated for U06 without mutating v2 string
    Base.Keys[AnimeMMORPG::U01::Jump] = EKeys::H;
    const FString V2 = AnimeMMORPG::U01::EncodePreferences(Base);
    const FString V2Before = V2;
    TestTrue(TEXT("Clean v2 migrates to v3 cleanly"), DecodePreferencesV3(V2, OutBase, OutExt).IsEmpty());
    TestEqual(TEXT("v2 Jump H preserved"), OutBase.Keys[AnimeMMORPG::U01::Jump], EKeys::H);
    TestEqual(TEXT("v2 gets default Reload C"), OutExt.Keys[Reload], EKeys::C);
    TestEqual(TEXT("Decoder does not mutate input"), V2, V2Before);

    // v2 conflict with new default Reload C recovers base conflicting key cleanly
    Base.Keys[AnimeMMORPG::U01::Jump] = EKeys::C;
    const FString V2Conflict = AnimeMMORPG::U01::EncodePreferences(Base);
    TestFalse(TEXT("v2 conflict with Reload C reported"), DecodePreferencesV3(V2Conflict, OutBase, OutExt).IsEmpty());
    TestEqual(TEXT("Conflicting v2 Jump restored to SpaceBar"), OutBase.Keys[AnimeMMORPG::U01::Jump], EKeys::SpaceBar);
    return true;
}
#endif
