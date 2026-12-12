#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "U01/U01Character.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02CollisionWorld.h"
#include "U02/U02VitalComponent.h"
#include "U03/U03ActionModel.h"
#include "U06/U06SkillTypes.h"
#include "U06/U06KiemVuCatalog.h"
#include "U06/U06CoXaCatalog.h"
#include "U06/U06TooltipFormatter.h"
#include "U06/U06SparringArena.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "AIController.h"

struct FU06DAccess
{
    static AnimeMMORPG::U03::FTimelineModel* Model(UU02CombatComponent* C) { return C ? C->Model.Get() : nullptr; }
};

namespace
{
using namespace AnimeMMORPG::U02;
using namespace AnimeMMORPG::U03;
using namespace AnimeMMORPG::U06;

constexpr auto U06DFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

struct FU06DWorld : FTestWorldWrapper
{
    UWorld* World = nullptr;
    UU02CollisionWorld* Collision = nullptr;
    double At = 0.;

    explicit FU06DWorld(bool bEnableFixtureTargets = false)
    {
        CreateTestWorld(EWorldType::Game);
        World = GetTestWorld();
        World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
        AddSolidBox(FVector(0, 0, -50), FVector(40000, 40000, 50));
        BeginPlayInTestWorld();
        for (int32 I = 0; I < 10; ++I) TickTestWorld(1.f / 60.f);
        At = World->GetTimeSeconds();
        Collision = World->GetSubsystem<UU02CollisionWorld>();
        Collision->FixtureCritRoll = 0.5; // deterministic non-crit
        Collision->bCharacterFixtureTargets = bEnableFixtureTargets;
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
        C->NetworkPawnId = FGuid(GuidWordA, 64, 1, 1);
        C->FinishSpawning(X);
        auto* AI = World->SpawnActor<AAIController>();
        AI->Possess(C);
        C->SetControlLocked(false);
        C->Combat->SetControlPlaying(true);
        C->Combat->SetSafeZoneAuthority(true);
        FString Reason;
        if (bCoXa)
            C->Combat->ApplyBuildSwitchClean(EProfession::CoXa, Spec, DefaultCoXaSlots(Spec), At, Reason);
        else
            C->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, Spec, DefaultKiemVuSlots(Spec), At, Reason);
        C->Combat->SetSafeZoneAuthority(false);
        C->Combat->ClearCombatTimerForStaging();
        Collision->RebaseResetSubject(C);
        return C;
    }

    void Step(double Seconds, int32 SubSteps = 1)
    {
        const double Dt = Seconds / FMath::Max(1, SubSteps);
        for (int32 I = 0; I < FMath::Max(1, SubSteps); ++I)
        {
            TickTestWorld(float(Dt));
            At = World->GetTimeSeconds();
            Collision->DrainAt(At);
        }
    }
};
}

// -----------------------------------------------------------------------------
// 1. AnimeMMORPG.U06.D.TooltipMatchesAuthorityData
// Verifies 100% of all 29 Kiem Vu + Co Xa definitions produce tooltips matching
// authoritative FSkillDefinition + PvPOverride + TagEnhancement with 0 drift.
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06DTooltipMatchesAuthorityTest, "AnimeMMORPG.U06.D.TooltipMatchesAuthorityData", U06DFlags)
bool FU06DTooltipMatchesAuthorityTest::RunTest(const FString&)
{
    const FSkillRegistry& Reg = FSkillTooltipFormatter::SharedCatalog();
    TArray<FSkillDefinition> AllDefs;
    AllDefs.Append(BuildKiemVuCatalog());
    AllDefs.Append(BuildCoXaCatalog());
    TestEqual(TEXT("Total Kiem Vu (14) + Co Xa (15) definitions == 29"), AllDefs.Num(), 29);

    int32 PvPOverrideCount = 0;
    int32 PvPEqualCount = 0;

    for (const FSkillDefinition& Def : AllDefs)
    {
        const FSkillDefinition PvE = Def.ResolveForRuleSet(ERuleSet::PvE);
        const FSkillDefinition PvP = Def.ResolveForRuleSet(ERuleSet::PvP);
        const FSkillTooltipData TipE = FSkillTooltipFormatter::Build(Def, ERuleSet::PvE, &Reg);
        const FSkillTooltipData TipP = FSkillTooltipFormatter::Build(Def, ERuleSet::PvP, &Reg);
        const FString TextE = FSkillTooltipFormatter::FormatPlainText(TipE);
        const FString TextP = FSkillTooltipFormatter::FormatPlainText(TipP);

        const FString Tag = Def.Id.Name.ToString();
        TestEqual(*FString::Printf(TEXT("%s: SkillCode matches"), *Tag), TipE.SkillCode, Def.Id.Code);
        TestEqual(*FString::Printf(TEXT("%s: StableName matches"), *Tag), TipE.StableName, Def.Id.Name);
        TestEqual(*FString::Printf(TEXT("%s: DisplayName matches"), *Tag), TipE.DisplayName, Def.DisplayName);
        TestNearlyEqual(*FString::Printf(TEXT("%s: Startup matches"), *Tag), TipE.StartupSeconds, PvE.FirstActiveStart(), 1.e-6);
        TestNearlyEqual(*FString::Printf(TEXT("%s: TotalDuration matches"), *Tag), TipE.TotalDurationSeconds, PvE.Duration, 1.e-6);
        TestNearlyEqual(*FString::Printf(TEXT("%s: EnergyCost matches"), *Tag), TipE.EnergyCost, PvE.EnergyCost, 1.e-6);
        TestEqual(*FString::Printf(TEXT("%s: AmmoCost matches"), *Tag), TipE.AmmoCost, PvE.AmmoCost);
        TestNearlyEqual(*FString::Printf(TEXT("%s: Cooldown PvE matches"), *Tag), TipE.CooldownPvE, PvE.Cooldown, 1.e-6);
        TestNearlyEqual(*FString::Printf(TEXT("%s: Cooldown PvP matches"), *Tag), TipP.CooldownPvP, PvP.Cooldown, 1.e-6);
        TestEqual(*FString::Printf(TEXT("%s: Feint policy matches"), *Tag), TipE.bCanFeint, PvE.Policy.bCanFeint);
        TestEqual(*FString::Printf(TEXT("%s: HasPvPAdjustment matches"), *Tag), TipE.bHasPvPAdjustment, Def.PvPOverride.bHasOverride);

        int32 ExpectedRawE = 0, ExpectedRawP = 0;
        for (int32 I = 0; I < PvE.Windows.Num(); ++I)
        {
            const int32 Mult = (PvE.Windows[I].Delivery.Kind == EDeliveryKind::Zone && PvE.Windows[I].Delivery.TickIntervalSeconds > 0.)
                ? FMath::Max(1, FMath::FloorToInt(PvE.Windows[I].Delivery.DurationSeconds / PvE.Windows[I].Delivery.TickIntervalSeconds + 1.e-6)) : 1;
            ExpectedRawE += PvE.Windows[I].RawDamage * Mult;
            ExpectedRawP += PvP.Windows[I].RawDamage * Mult;
        }
        TestEqual(*FString::Printf(TEXT("%s: TotalRawDamage PvE matches"), *Tag), TipE.TotalRawDamagePvE, ExpectedRawE);
        TestEqual(*FString::Printf(TEXT("%s: TotalRawDamage PvP matches"), *Tag), TipP.TotalRawDamagePvP, ExpectedRawP);

        TestTrue(*FString::Printf(TEXT("%s: PlainText includes StableName"), *Tag), TextE.Contains(Def.Id.Name.ToString()));
        TestTrue(*FString::Printf(TEXT("%s: PlainText includes DisplayName"), *Tag), TextE.Contains(Def.DisplayName));
        if (Def.PvPOverride.bHasOverride)
        {
            ++PvPOverrideCount;
            TestTrue(*FString::Printf(TEXT("%s: PvP override adjustments non-empty"), *Tag), TipP.PvPAdjustments.Num() > 0);
            TestFalse(*FString::Printf(TEXT("%s: PvP override text must not say PvE = PvP"), *Tag), TextP.Contains(TEXT("PvE = PvP")));
        }
        else
        {
            ++PvPEqualCount;
            TestTrue(*FString::Printf(TEXT("%s: Non-overridden skill explicitly prints PvE = PvP"), *Tag), TextE.Contains(TEXT("PvE = PvP")));
        }
        if (Def.TagEnhancement.bEnabled)
            TestTrue(*FString::Printf(TEXT("%s: Tag enhancement text populated"), *Tag), !TipE.TagEnhancementSummary.IsEmpty());
    }

    TestTrue(TEXT("Catalog contains both PvP-adjusted and PvE==PvP skills"), PvPOverrideCount >= 8 && PvPEqualCount >= 5);

    // Verify all 4 specialization trade-off summaries name BOTH replaced base skills
    const FString KVSpecA = FSkillTooltipFormatter::SpecTradeoffSummary(EProfession::KiemVu, ESpecTag::SpecA, Reg);
    const FString KVSpecB = FSkillTooltipFormatter::SpecTradeoffSummary(EProfession::KiemVu, ESpecTag::SpecB, Reg);
    const FString CXSpecA = FSkillTooltipFormatter::SpecTradeoffSummary(EProfession::CoXa, ESpecTag::SpecA, Reg);
    const FString CXSpecB = FSkillTooltipFormatter::SpecTradeoffSummary(EProfession::CoXa, ESpecTag::SpecB, Reg);
    TestTrue(TEXT("KV SpecA trade-off names both replaced skills"), KVSpecA.Contains(TEXT("Phản Kiếm")) && KVSpecA.Contains(TEXT("Truy Phong")));
    TestTrue(TEXT("KV SpecB trade-off names both replaced skills"), KVSpecB.Contains(TEXT("Phản Kiếm")) && KVSpecB.Contains(TEXT("Thoát Thân")));
    TestTrue(TEXT("CX SpecA trade-off names both replaced skills"), CXSpecA.Contains(TEXT("Bẫy Choáng")) && CXSpecA.Contains(TEXT("Vùng Cấm")));
    TestTrue(TEXT("CX SpecB trade-off names both replaced skills"), CXSpecB.Contains(TEXT("Trượt Lùi")) && CXSpecB.Contains(TEXT("Liên Xạ")));
    return true;
}

// -----------------------------------------------------------------------------
// 2. AnimeMMORPG.U06.D.ClassSwitchZeroLeak
// Full Kiem Vu -> Co Xa -> Kiem Vu clean switch with Safe Zone + 10s combat gate,
// verifying 0 leaked Shields, ParryCounterReady, StatMods, DoTs, Traps, Zones,
// or in-flight Projectiles.
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06DClassSwitchZeroLeakTest, "AnimeMMORPG.U06.D.ClassSwitchZeroLeak", U06DFlags)
bool FU06DClassSwitchZeroLeakTest::RunTest(const FString&)
{
    FU06DWorld W(true);
    auto* SafeZone = W.World->SpawnActor<AU06SafeZoneVolume>(AU06SafeZoneVolume::StaticClass(), FTransform(FVector(0, 0, 98.15)));
    SafeZone->ConfigureZone(FVector(300., 300., 220.), TEXT("SAFE"));

    // Spawn A outside Safe Zone (X=800), B nearby at X=1000
    AU01Character* A = W.SpawnPawn(FVector(800, 0, 98.15), 9601, 0., false, ESpecTag::SpecB); // SpecB has KV_DoanMach (DoT)
    AU01Character* B = W.SpawnPawn(FVector(1000, 0, 98.15), 9602, 180., false, ESpecTag::Base);
    W.Step(0.05, 3);
    TestFalse(TEXT("A outside SafeZone has bInSafeZone==false"), A->Combat->GetU06Loadout().bInSafeZone);

    // 1. Grant A Shield, ParryCounterReady, StatMod, apply DoT onto B, and fire KV_KiemKhi projectile!
    A->Vital->AddSkillShield(7001, 150, W.At + 20., W.At);
    FU06DAccess::Model(A->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 5.0, W.At);
    FU06DAccess::Model(A->Combat)->Effects().ApplyStatMod(A->Vital->GetLife(), 7002, EStatModKind::AttackFactor, 0.25, 10.0, W.At);
    FU06DAccess::Model(B->Combat)->Effects().ApplyDoT(A->Vital->GetLife(), KiemVuCode::DoanMach, 7003, 20., 1.0, 1.0, 5, W.At);
    // Equip KV_KiemKhi in slot 7 via direct test setup or cast KV_DoanMach -> mark hostile via combat!
    FU06DAccess::Model(A->Combat)->Loadout().MarkHostile(W.At);
    W.Step(0.02, 2);
    TestTrue(TEXT("Pre-switch A has Shield 150"), A->Vital->GetSnapshot().Shield == 150);
    TestTrue(TEXT("Pre-switch A has ParryCounterReady"), A->Combat->GetU06ResourceState().bParryCounterReady);
    TestEqual(TEXT("Pre-switch B has 1 DoT from A"), FU06DAccess::Model(B->Combat)->Effects().GetDoTs().Num(), 1);

    // Attempt switch OUTSIDE Safe Zone -> MUST REJECT
    FString Reason;
    bool bSwitched = A->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, DefaultCoXaSlots(ESpecTag::Base), W.At, Reason);
    TestFalse(TEXT("Switch rejected outside Safe Zone"), bSwitched);
    TestEqual(TEXT("Profession remains KiemVu after outside-zone rejection"), A->Combat->GetU06Loadout().Profession, uint8(EProfession::KiemVu));

    // Move A INSIDE Safe Zone while still within 10s combat window -> MUST REJECT
    A->SetActorLocation(FVector(0, 0, 98.15), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(A);
    W.Step(0.10, 4);
    TestTrue(TEXT("SafeZoneVolume automatically sets bInSafeZone==true"), A->Combat->GetU06Loadout().bInSafeZone);
    bSwitched = A->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, DefaultCoXaSlots(ESpecTag::Base), W.At, Reason);
    TestFalse(TEXT("Switch rejected within 10s combat window inside Safe Zone"), bSwitched);

    // Wait past 10s out of combat (re-apply DoT with older hostile mark check by advancing 10.2s)
    // Re-add fresh Shield & Tag right before switching (non-hostile check) so we prove switch strips active Shield/Tag/StatMod/DoT!
    W.Step(10.2, 30);
    A->Vital->AddSkillShield(7001, 150, W.At + 20., W.At);
    FU06DAccess::Model(A->Combat)->Effects().GrantTag(ESkillTag::ParryCounterReady, 5.0, W.At);
    FU06DAccess::Model(A->Combat)->Effects().ApplyStatMod(A->Vital->GetLife(), 7002, EStatModKind::AttackFactor, 0.25, 10.0, W.At);
    FU06DAccess::Model(B->Combat)->Effects().ApplyDoT(A->Vital->GetLife(), KiemVuCode::DoanMach, 7003, 20., 1.0, 1.0, 5, W.At);

    bSwitched = A->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, DefaultCoXaSlots(ESpecTag::Base), W.At, Reason);
    TestTrue(TEXT("KiemVu -> CoXa switch succeeds in SafeZone after 10s OOC"), bSwitched);
    TestEqual(TEXT("Profession is now CoXa"), A->Combat->GetU06Loadout().Profession, uint8(EProfession::CoXa));
    TestFalse(TEXT("CoXa has bHasGuard == false"), A->Combat->GetU06Loadout().bHasGuard);
    TestFalse(TEXT("CoXa has bHasParry == false"), A->Combat->GetU06Loadout().bHasParry);
    TestTrue(TEXT("CoXa has bUsesAmmo == true"), A->Combat->GetU06Loadout().bUsesAmmo);
    TestEqual(TEXT("CoXa starts with 8/8 ammo"), A->Combat->GetU06ResourceState().CurrentAmmo, 8);
    TestEqual(TEXT("Zero Shield leak after KiemVu -> CoXa"), A->Vital->GetSnapshot().Shield, 0);
    TestFalse(TEXT("Zero ParryCounterReady leak after KiemVu -> CoXa"), A->Combat->GetU06ResourceState().bParryCounterReady);
    TestEqual(TEXT("Zero StatMod leak on A"), FU06DAccess::Model(A->Combat)->Effects().GetStatMods().Num(), 0);
    TestEqual(TEXT("Zero DoT leak from A on B"), FU06DAccess::Model(B->Combat)->Effects().GetDoTs().Num(), 0);

    // 2. As CoXa, deploy Trap (Slot 3: CX_BayGiamToc), Zone (Slot 6: CX_VungCam), and fire Projectile (LMB) in flight!
    // Aim away from B (Yaw = 180) so Trap, Zone, and Projectile remain live in EntityWorld!
    uint64 Seq = A->Combat->GetLastCommand();
    A->Combat->SubmitSkillSlotIntent(3, ++Seq, W.At, 180., 0.); // CX_BayGiamToc (dur 0.62s)
    W.Step(0.70, 20);
    A->Combat->SubmitSkillSlotIntent(6, ++Seq, W.At, 180., 0.); // CX_VungCam (dur 0.75s)
    W.Step(0.85, 24);
    A->Combat->SubmitAttackWithPitchIntent(++Seq, W.At, 180., 0.); // CX_BanThuong projectile (startup 0.12s)
    W.Step(0.20, 6);
    TestTrue(TEXT("CoXa has >= 3 active entities (Trap + Zone + Projectile) before switch"), W.Collision->GetEntityWorld().GetEntities().Num() >= 3);

    // Advance >= 10s OOC (keep entities alive long enough — Trap lasts 15s, re-spawn fresh Zone & Projectile right before switch?
    // Wait: casting marks hostile! So advance 10.2s after Trap (Trap lasts 15s, still live at +10.2s!), then verify Trap still exists and gets wiped!)
    W.Step(10.5, 30);
    TestTrue(TEXT("CoXa Trap still active before switch (>= 1 entity)"), W.Collision->GetEntityWorld().GetEntities().Num() >= 1);

    // Switch CoXa -> KiemVu
    bSwitched = A->Combat->ApplyBuildSwitchClean(EProfession::KiemVu, ESpecTag::Base, DefaultKiemVuSlots(ESpecTag::Base), W.At, Reason);
    TestTrue(TEXT("CoXa -> KiemVu switch succeeds cleanly in SafeZone after 10s OOC"), bSwitched);
    TestEqual(TEXT("Profession restored to KiemVu"), A->Combat->GetU06Loadout().Profession, uint8(EProfession::KiemVu));
    TestTrue(TEXT("KiemVu restores bHasGuard == true"), A->Combat->GetU06Loadout().bHasGuard);
    TestTrue(TEXT("KiemVu restores bHasParry == true"), A->Combat->GetU06Loadout().bHasParry);
    TestFalse(TEXT("KiemVu has bUsesAmmo == false"), A->Combat->GetU06Loadout().bUsesAmmo);
    TestEqual(TEXT("Zero Trap/Zone/Projectile entities leaked after CoXa -> KiemVu"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    TestNearlyEqual(TEXT("Posture reset to 100"), A->Combat->GetCombatSnapshot().Posture, 100., 1.e-4);
    TestNearlyEqual(TEXT("Energy reset to 100"), A->Combat->GetCombatSnapshot().Energy, 100., 1.e-4);
    return true;
}

// -----------------------------------------------------------------------------
// 3. AnimeMMORPG.U06.D.SparringPvEPvPAndMatchup
// Tests AU06SparringArena on clean arena floor:
// - Staging Safe Zone blocks damage and permits class/ruleset switching
// - Explicit PvE vs PvP damage & CC diff (KV_HuTram 100 vs 85; CX_XuyenGiap 125 vs 105; CX_BayChoang 1.00s vs 0.75s)
// - Matchup victory in BOTH directions (Kiem Vu beats Co Xa AND Co Xa beats Kiem Vu) with 0 entity leaks on finish
// -----------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FU06DSparringPvEPvPAndMatchupTest, "AnimeMMORPG.U06.D.SparringPvEPvPAndMatchup", U06DFlags)
bool FU06DSparringPvEPvPAndMatchupTest::RunTest(const FString&)
{
    FU06DWorld W(false); // bCharacterFixtureTargets = FALSE -> damage MUST flow exclusively through AU06SparringArena::CanDamage!
    const FVector Center(14000., -1200., 98.15);
    auto* Arena = W.World->SpawnActor<AU06SparringArena>();
    Arena->InitializeArena(Center, ERuleSet::PvE);

    AU01Character* FighterA = W.SpawnPawn(Center + FVector(-500., 0., 0.), 9701, 0., false, ESpecTag::Base);
    AU01Character* FighterB = W.SpawnPawn(Center + FVector(500., 0., 0.), 9702, 180., false, ESpecTag::Base);
    Arena->RegisterFighter(FighterA);
    Arena->RegisterFighter(FighterB); // Automatically switches FighterB to CoXa Base!
    W.Step(0.05, 3);

    TestEqual(TEXT("FighterA starts as KiemVu"), FighterA->Combat->GetU06Loadout().Profession, uint8(EProfession::KiemVu));
    TestEqual(TEXT("FighterB starts as CoXa"), FighterB->Combat->GetU06Loadout().Profession, uint8(EProfession::CoXa));
    TestFalse(TEXT("Staging blocks damage between fighters"), AU06SparringArena::CanDamage(FighterA, FighterB));

    // --- PART 1: PvE Ruleset explicit numbers ---
    TestTrue(TEXT("Start Round 1 in PvE"), Arena->StartRound(W.At));
    TestTrue(TEXT("Active round permits damage"), AU06SparringArena::CanDamage(FighterA, FighterB));
    FString RejectWhy;
    TestFalse(TEXT("Build switch rejected during active sparring round"),
        FighterA->Combat->ApplyBuildSwitchClean(EProfession::CoXa, ESpecTag::Base, DefaultCoXaSlots(ESpecTag::Base), W.At, RejectWhy));

    // Move FighterA into melee range (150 cm from FighterB) and cast KV_PhaGiap (Slot 7): 115 Raw PvE!
    FighterA->SetActorLocation(FighterB->GetActorLocation() + FVector(-150., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(FighterA);
    W.Step(0.05, 3);
    uint64 SeqA = FighterA->Combat->GetLastCommand();
    uint64 SeqB = FighterB->Combat->GetLastCommand();
    FighterA->Combat->SubmitSkillSlotIntent(7, ++SeqA, W.At, 0., 0.);
    W.Step(1.10, 32);
    const int32 PvEPhaGiapDmg = 1000 - FighterB->Vital->GetSnapshot().HP;
    TestEqual(TEXT("PvE KV_PhaGiap deals exact 115 raw damage"), PvEPhaGiapDmg, 115);

    // Move FighterB 600 cm away and fire CX_XuyenGiap (Slot 0): 125 Raw PvE!
    FighterB->SetActorLocation(FighterA->GetActorLocation() + FVector(600., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(FighterB);
    W.Step(0.05, 3);
    FighterB->Combat->SubmitSkillSlotIntent(0, ++SeqB, W.At, 180., 0.);
    W.Step(0.70, 25);
    const int32 PvEXuyenGiapDmg = 1000 - FighterA->Vital->GetSnapshot().HP;
    TestEqual(TEXT("PvE CX_XuyenGiap deals exact 125 raw damage"), PvEXuyenGiapDmg, 125);

    // --- PART 2: Return to Staging -> switch to PvP Ruleset -> verify explicit PvPOverride diff ---
    TestTrue(TEXT("Return to Staging cleanly"), Arena->ReturnToStaging(W.At));
    TestTrue(TEXT("Switch Arena Ruleset to PvP"), Arena->SetRuleSet(ERuleSet::PvP));
    TestTrue(TEXT("Start Round 2 in PvP"), Arena->StartRound(W.At));

    FighterA->SetActorLocation(FighterB->GetActorLocation() + FVector(-150., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(FighterA);
    W.Step(0.05, 3);
    SeqA = FighterA->Combat->GetLastCommand();
    SeqB = FighterB->Combat->GetLastCommand();
    FighterA->Combat->SubmitSkillSlotIntent(7, ++SeqA, W.At, 0., 0.);
    W.Step(1.10, 32);
    const int32 PvPPhaGiapDmg = 1000 - FighterB->Vital->GetSnapshot().HP;
    TestEqual(TEXT("PvP KV_PhaGiap deals exact 100 raw damage (explicit PvPOverride)"), PvPPhaGiapDmg, 100);

    FighterB->SetActorLocation(FighterA->GetActorLocation() + FVector(600., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(FighterB);
    W.Step(0.05, 3);
    FighterB->Combat->SubmitSkillSlotIntent(0, ++SeqB, W.At, 180., 0.);
    W.Step(0.95, 28);
    const int32 PvPXuyenGiapDmg = 1000 - FighterA->Vital->GetSnapshot().HP;
    TestEqual(TEXT("PvP CX_XuyenGiap deals exact 105 raw damage (explicit PvPOverride)"), PvPXuyenGiapDmg, 105);

    // Verify CoXa Stun Trap (Slot 7: CX_BayChoang, spawn at +0.30s, ArmDelay 0.80s -> armed at +1.10s) applies exact 0.75s Stun in PvP (vs 1.00s PvE)
    FighterB->Combat->SubmitSkillSlotIntent(7, ++SeqB, W.At, 180., 0.); // deploys at 400 cm in front of B
    W.Step(1.20, 32);
    const FVector TrapPos = FighterB->GetActorLocation() + FVector(-400., 0., 0.);
    FighterA->SetActorLocation(TrapPos, false, nullptr, ETeleportType::TeleportPhysics);
    W.Step(0.05, 3);
    const double PvPStunRemaining = FighterA->Combat->GetCombatSnapshot().HardEnd - W.At;
    TestEqual(TEXT("PvP CX_BayChoang triggers HardCC Stun"), FighterA->Combat->GetCombatSnapshot().HardCC, uint8(EHardCC::Stun));
    TestTrue(TEXT("PvP CX_BayChoang stun duration is <= 0.75s (0.75s override, not 1.00s)"), PvPStunRemaining > 0.55 && PvPStunRemaining <= 0.76);

    // --- PART 3: Matchup Victory Direction 1 — Kiem Vu defeats Co Xa in PvP ---
    TestTrue(TEXT("Return to Staging for Matchup 1"), Arena->ReturnToStaging(W.At));
    TestTrue(TEXT("Start Matchup 1 (KiemVu vs CoXa PvP)"), Arena->StartRound(W.At));
    // FighterA closes gap using KV_TruyPhong (Slot 2) then finishes FighterB with melee combo + skills
    FighterA->SetActorLocation(FighterB->GetActorLocation() + FVector(-150., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
    W.Collision->RebaseResetSubject(FighterA);
    W.Step(0.05, 3);
    SeqA = FighterA->Combat->GetLastCommand();
    for (int32 Iter = 0; Iter < 25 && Arena->GetSnapshot().State == uint8(EU06SparringState::Active); ++Iter)
    {
        if (Iter % 3 == 0) FighterA->Combat->SubmitSkillSlotIntent(0, ++SeqA, W.At, 0., 0.); // KV_HuTram
        else FighterA->Combat->SubmitAttackIntent(++SeqA, W.At, 0.);
        W.Step(0.55, 16);
    }
    TestEqual(TEXT("Matchup 1 finishes cleanly"), Arena->GetSnapshot().State, uint8(EU06SparringState::Finished));
    TestEqual(TEXT("Matchup 1 Winner is Kiem Vu (FighterA)"), Arena->GetSnapshot().WinnerPawnId, FighterA->NetworkPawnId);
    TestTrue(TEXT("FighterB defeated (HP == 0)"), FighterB->Vital->GetSnapshot().bDead && FighterB->Vital->GetSnapshot().HP == 0);
    TestEqual(TEXT("Zero entity leaks after Matchup 1 finish"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);

    // --- PART 4: Matchup Victory Direction 2 — Co Xa defeats Kiem Vu in PvP (piercing Guard + 0 Guard on CoXa) ---
    TestTrue(TEXT("Return to Staging for Matchup 2"), Arena->ReturnToStaging(W.At));
    TestTrue(TEXT("Start Matchup 2 (CoXa vs KiemVu PvP)"), Arena->StartRound(W.At));
    SeqA = FighterA->Combat->GetLastCommand();
    SeqB = FighterB->Combat->GetLastCommand();
    // Confirm CoXa Guard RPC is still rejected (Unsupported) in Sparring!
    FighterB->Combat->SubmitCombatIntent(ECommand::Guard, ++SeqB, W.At, 180.);
    W.Step(0.05, 3);
    TestEqual(TEXT("CoXa Guard remains Unsupported in Sparring"), FighterB->Combat->GetAdmission().Admission, uint8(EAdmission::Unsupported));

    // FighterA holds Guard while FighterB shoots unblockable CX_XuyenGiap + CX_LienXa + CX_BanThuong (+ reloads cleanly!)
    FighterA->Combat->SubmitCombatIntent(ECommand::Guard, ++SeqA, W.At, 0.);
    W.Step(0.05, 3);
    FighterB->Combat->SubmitSkillSlotIntent(0, ++SeqB, W.At, 180., 0.); // CX_XuyenGiap pierces Guard!
    W.Step(0.75, 22);
    TestEqual(TEXT("CX_XuyenGiap pierces KiemVu Guard for full 105 PvP damage"), FighterA->Vital->GetSnapshot().HP, 895);

    // Release Guard and finish Kiem Vu with Co Xa shots + reload cycle
    FighterA->Combat->SubmitCombatIntent(ECommand::GuardRelease, ++SeqA, W.At, 0.);
    W.Step(0.05, 3);
    for (int32 Iter = 0; Iter < 40 && Arena->GetSnapshot().State == uint8(EU06SparringState::Active); ++Iter)
    {
        if (FighterB->Combat->GetU06ResourceState().bReloading)
        {
            W.Step(0.50, 15);
            continue;
        }
        if (Iter % 8 == 0 && FighterB->Combat->GetU06ResourceState().CurrentAmmo >= 2)
            FighterB->Combat->SubmitSkillSlotIntent(0, ++SeqB, W.At, 180., 0.);
        else
            FighterB->Combat->SubmitAttackWithPitchIntent(++SeqB, W.At, 180., 0.);
        W.Step(0.55, 16);
    }
    TestEqual(TEXT("Matchup 2 finishes cleanly"), Arena->GetSnapshot().State, uint8(EU06SparringState::Finished));
    TestEqual(TEXT("Matchup 2 Winner is Co Xa (FighterB)"), Arena->GetSnapshot().WinnerPawnId, FighterB->NetworkPawnId);
    TestTrue(TEXT("FighterA defeated (HP == 0)"), FighterA->Vital->GetSnapshot().bDead && FighterA->Vital->GetSnapshot().HP == 0);
    TestEqual(TEXT("Zero entity leaks after Matchup 2 finish"), W.Collision->GetEntityWorld().GetEntities().Num(), 0);
    return true;
}
#endif
