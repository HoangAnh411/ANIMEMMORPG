#include "U06CombatHUD.h"
#include "U06TooltipFormatter.h"
#include "U06SparringArena.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U02/U02VitalComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace AnimeMMORPG::U06
{
namespace
{
void DrawBoxOutline(AHUD* Hud, float X, float Y, float W, float H, FLinearColor Color, float Thickness = 1.5f)
{
    Hud->DrawLine(X, Y, X + W, Y, Color, Thickness);
    Hud->DrawLine(X + W, Y, X + W, Y + H, Color, Thickness);
    Hud->DrawLine(X + W, Y + H, X, Y + H, Color, Thickness);
    Hud->DrawLine(X, Y + H, X, Y, Color, Thickness);
}

FString SlotKeyLabel(const AU01PlayerController* PC, int32 Index)
{
    if (Index == 0) return PC->GetPreferences().Keys[U01::SkillQ].GetDisplayName().ToString();
    if (Index == 1) return PC->GetPreferences().Keys[U01::SkillE].GetDisplayName().ToString();
    const int32 ExtIdx = Index - 2;
    if (PC->GetExtendedPreferences().Keys.IsValidIndex(ExtIdx))
        return PC->GetExtendedPreferences().Keys[ExtIdx].GetDisplayName().ToString();
    return FString::FromInt(Index + 1);
}
}

void DrawU06CombatHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC)
{
    if (!Hud || !Canvas || !PC || !PC->GetWorld() || PC->GetNetMode() == NM_DedicatedServer) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("U03R1VisibilityProbe"))) return;
    const AU01Character* Pawn = Cast<AU01Character>(PC->GetPawn());
    if (!Pawn || !Pawn->Combat || !Pawn->Vital) return;

    const auto& C = Pawn->Combat->GetCombatSnapshot();
    const auto& V = Pawn->Vital->GetSnapshot();
    const auto& L = Pawn->Combat->GetU06Loadout();
    const auto& R = Pawn->Combat->GetU06ResourceState();
    const auto* GS = PC->GetWorld()->GetGameState();
    const double Now = GS ? GS->GetServerWorldTimeSeconds() : PC->GetWorld()->GetTimeSeconds();

    const EProfession Prof = static_cast<EProfession>(L.Profession);
    const ESpecTag Spec = static_cast<ESpecTag>(L.Spec);
    const ERuleSet Rule = static_cast<ERuleSet>(L.RuleSet);
    const FSkillRegistry& Reg = FSkillTooltipFormatter::SharedCatalog();

    const float W = Canvas->ClipX;
    const float H = Canvas->ClipY;
    const FLinearColor PanelBg(0.03f, 0.04f, 0.07f, 0.78f);
    const FLinearColor BorderCol(0.45f, 0.60f, 0.78f, 0.90f);

    // 1. Top-Right Profession / Safe Zone / Ruleset / Sparring Badge
    const float TopW = 430.f;
    const float TopX = FMath::Max(20.f, W - TopW - 20.f);
    const float TopY = 18.f;
    const AU06SparringArena* Arena = AU06SparringArena::GetActive(PC->GetWorld());
    const bool bHasU07 = Pawn->U07Identity.bHasPersistenceIdentity;
    const float TopH = (Arena ? 126.f : 86.f) + (bHasU07 ? 24.f : 0.f);
    Hud->DrawRect(PanelBg, TopX, TopY, TopW, TopH);
    DrawBoxOutline(Hud, TopX, TopY, TopW, TopH, BorderCol, 1.5f);

    float TextY = TopY + 8.f;
    if (bHasU07)
    {
        Hud->DrawText(FString::Printf(TEXT("%s | Lv.%d (XP %d) | Gold %lld | DB Rev #%d"),
            *Pawn->U07Identity.CharacterName, Pawn->U07Identity.Level, Pawn->U07Identity.XP,
            Pawn->U07Identity.GoldBalance, Pawn->U07Identity.BuildRevision),
            FLinearColor(0.65f, 1.f, 0.78f), TopX + 10.f, TextY, nullptr, 0.95f);
        TextY += 22.f;
    }

    const FString KKey = PC->GetExtendedPreferences().Keys.IsValidIndex(SkillScreen)
        ? PC->GetExtendedPreferences().Keys[SkillScreen].GetDisplayName().ToString() : TEXT("K");
    Hud->DrawText(FString::Printf(TEXT("%s | %s | [%s]"),
        Prof == EProfession::CoXa ? TEXT("CO XA") : TEXT("KIEM VU"),
        Spec == ESpecTag::Base ? TEXT("Goc") : (Spec == ESpecTag::SpecA ? TEXT("Bien Thuc A") : TEXT("Bien Thuc B")),
        Rule == ERuleSet::PvP ? TEXT("PvP") : TEXT("PvE")),
        FLinearColor(0.90f, 0.97f, 1.f), TopX + 10.f, TextY, nullptr, 1.05f);

    const double CombatWait = FMath::Max(0., L.OutOfCombatReadyAt - Now);
    FString ZoneLine;
    FLinearColor ZoneCol = FLinearColor(0.70f, 0.98f, 0.75f);
    if (L.bInActiveMatch) { ZoneLine = TEXT("[KHOA] Dang trong hiep Luyen dau 1v1"); ZoneCol = FLinearColor(1.f, 0.65f, 0.50f); }
    else if (!L.bInSafeZone) { ZoneLine = FString::Printf(TEXT("Ngoai Khu An Toan | [%s] Xem Ky nang & Tooltip"), *KKey); ZoneCol = FLinearColor(0.95f, 0.85f, 0.55f); }
    else if (CombatWait > 0.) { ZoneLine = FString::Printf(TEXT("Khu An Toan | Cho het giao tranh %.1fs | [%s]"), CombatWait, *KKey); ZoneCol = FLinearColor(1.f, 0.80f, 0.45f); }
    else { ZoneLine = FString::Printf(TEXT("[KHU AN TOAN] San sang doi nghe | Nhan [%s]"), *KKey); }
    Hud->DrawText(ZoneLine, ZoneCol, TopX + 10.f, TextY + 22.f, nullptr, 0.95f);

    if (!L.LastNotice.IsEmpty() && L.LastNotice != TEXT("OK"))
        Hud->DrawText(FString::Printf(TEXT("Server: %s"), *L.LastNotice.Left(54)), FLinearColor(1.f, 0.78f, 0.45f), TopX + 10.f, TextY + 44.f, nullptr, 0.90f);
    else
        Hud->DrawText(FString::Printf(TEXT("Loadout rev #%llu | %s"), L.LoadoutRevision, L.bHasParry ? TEXT("Co Do & Parry") : TEXT("0 Do / 0 Parry (Ngam RMB + Nap C)")),
            FLinearColor(0.75f, 0.82f, 0.90f), TopX + 10.f, TextY + 44.f, nullptr, 0.88f);

    if (Arena)
    {
        const auto& S = Arena->GetSnapshot();
        const int32 HPA = (S.FighterA && S.FighterA->Vital) ? S.FighterA->Vital->GetSnapshot().HP : -1;
        const int32 HPB = (S.FighterB && S.FighterB->Vital) ? S.FighterB->Vital->GetSnapshot().HP : -1;
        const TCHAR* StStr = S.State == 0 ? TEXT("STAGING") : S.State == 1 ? TEXT("1v1 ACTIVE") : TEXT("FINISHED");
        Hud->DrawText(FString::Printf(TEXT("SPARRING #%u [%s] | A:%d HP vs B:%d HP"), S.RoundNumber, StStr, HPA, HPB),
            FLinearColor(1.f, 0.92f, 0.55f), TopX + 10.f, TextY + 68.f, nullptr, 0.95f);
        if (!S.WinnerLabel.IsEmpty())
            Hud->DrawText(FString::Printf(TEXT("THANG: %s"), *S.WinnerLabel), FLinearColor(0.55f, 1.f, 0.65f), TopX + 10.f, TextY + 90.f, nullptr, 0.95f);
        else
            Hud->DrawText(S.StatusNotice.Left(56), FLinearColor(0.85f, 0.90f, 0.96f), TopX + 10.f, TextY + 90.f, nullptr, 0.85f);
    }

    // 2. Center Reticle for Co Xa (tightens on RMB Aim, double-frame on AimSteady — non-color-only cue)
    if (Prof == EProfession::CoXa && !PC->IsSkillScreenOpen())
    {
        const float CX = W * 0.5f;
        const float CY = H * 0.5f;
        const float Gap = R.bAimSteady ? 5.f : (R.bAiming ? 9.f : 15.f);
        const float Len = R.bAiming ? 10.f : 8.f;
        const FLinearColor RetCol = R.bAimSteady ? FLinearColor(0.55f, 1.f, 0.65f) : FLinearColor::White;
        Hud->DrawLine(CX - Gap - Len, CY, CX - Gap, CY, RetCol, 2.f);
        Hud->DrawLine(CX + Gap, CY, CX + Gap + Len, CY, RetCol, 2.f);
        Hud->DrawLine(CX, CY - Gap - Len, CX, CY - Gap, RetCol, 2.f);
        Hud->DrawLine(CX, CY + Gap, CX, CY + Gap + Len, RetCol, 2.f);
        if (R.bAimSteady)
            DrawBoxOutline(Hud, CX - 14.f, CY - 14.f, 28.f, 28.f, RetCol, 1.5f);
        if (R.bReloading)
        {
            const float Span = float(FMath::Max(0.01, R.ReloadEnd - R.ReloadStart));
            const float Pct = FMath::Clamp(float((Now - R.ReloadStart) / Span), 0.f, 1.f);
            Hud->DrawRect(PanelBg, CX - 65.f, CY + 28.f, 130.f, 18.f);
            Hud->DrawRect(FLinearColor(0.95f, 0.82f, 0.30f, 0.95f), CX - 63.f, CY + 30.f, 126.f * Pct, 14.f);
            DrawBoxOutline(Hud, CX - 65.f, CY + 28.f, 130.f, 18.f, FLinearColor::White, 1.2f);
            Hud->DrawText(FString::Printf(TEXT("NAP DAN %.1fs"), FMath::Max(0., R.ReloadEnd - Now)), FLinearColor::White, CX - 42.f, CY + 48.f, nullptr, 0.9f);
        }
    }

    // 3. Bottom-Center Resource & 8-Slot Skill Bar
    const float SlotW = 92.f;
    const float SlotGap = 6.f;
    const float BarW = 8.f * SlotW + 7.f * SlotGap + 24.f;
    const float BarH = 148.f;
    const float BarX = FMath::Max(16.f, (W - BarW) * 0.5f);
    const float BarY = FMath::Max(180.f, H - BarH - 18.f);

    Hud->DrawRect(PanelBg, BarX, BarY, BarW, BarH);
    DrawBoxOutline(Hud, BarX, BarY, BarW, BarH, BorderCol, 1.5f);

    // Row A: HP + Shield | Energy | Dodge | Escape X
    const FString DodgeKey = PC->GetPreferences().Keys[U01::Dodge].GetDisplayName().ToString();
    const FString XKey = PC->GetPreferences().Keys[U01::EscapeCC].GetDisplayName().ToString();
    const double XRem = FMath::Max(0., C.XReadyAt - Now);
    const FString ShieldText = V.Shield > 0 ? FString::Printf(TEXT(" (+KHIEN %d)"), V.Shield) : TEXT("");
    Hud->DrawText(FString::Printf(TEXT("HP %d/%d%s | EN %.0f/100 | [%s] NE %d/2 (%.1fs) | [%s] GIAI CC: %s"),
        V.HP, V.MaxHP, *ShieldText, C.Energy, *DodgeKey, C.DodgeCharges,
        C.DodgeCharges < 2 ? FMath::Max(0., C.DodgeRestoreAt - Now) : 0.,
        *XKey, XRem > 0. ? *FString::Printf(TEXT("%.1fs"), XRem) : TEXT("SAN SANG")),
        V.bDead ? FLinearColor(1.f, 0.4f, 0.4f) : FLinearColor::White, BarX + 12.f, BarY + 8.f, nullptr, 0.98f);

    // Row B: Profession-Specific Resource + Active Statuses
    FString ProfLine;
    if (L.bUsesAmmo)
    {
        const FString ReloadKey = PC->GetExtendedPreferences().Keys.IsValidIndex(Reload)
            ? PC->GetExtendedPreferences().Keys[Reload].GetDisplayName().ToString() : TEXT("C");
        ProfLine = FString::Printf(TEXT("BANG DAN: %d/%d | [%s] Nap dan%s%s"),
            R.CurrentAmmo, R.MaxAmmo, *ReloadKey,
            R.bReloading ? *FString::Printf(TEXT(" [DANG NAP %.1fs]"), FMath::Max(0., R.ReloadEnd - Now)) : TEXT(""),
            R.bAimSteady ? TEXT(" | [NGAM ON DINH +10%]") : (R.bAiming ? TEXT(" | [DANG NGAM]") : TEXT("")));
    }
    else
    {
        ProfLine = FString::Printf(TEXT("THE DO (POSTURE): %.0f/100 | %s%s"),
            C.Posture, C.bGuard ? TEXT("[DANG DO]") : TEXT("[RMB] Do / Parry"),
            R.bParryCounterReady ? *FString::Printf(TEXT(" | [!! PHAN CONG PARRY %.1fs !!]"), FMath::Max(0., R.ParryCounterEnd - Now)) : TEXT(""));
    }
    TArray<FString> StatusTags;
    static const TCHAR* CCNames[] = { TEXT(""), TEXT("CHOANG"), TEXT("NGA"), TEXT("HAT TUNG"), TEXT("BAT GIU"), TEXT("VO THE DO") };
    if (C.HardCC > 0 && Now < C.HardEnd)
        StatusTags.Add(FString::Printf(TEXT("[%s %.1fs]"), CCNames[FMath::Min<int32>(C.HardCC, 5)], C.HardEnd - Now));
    if (C.SlowFraction > 0.01)
        StatusTags.Add(FString::Printf(TEXT("[CHAM -%d%%]"), FMath::RoundToInt(C.SlowFraction * 100.)));
    if (R.ActiveDoTCount > 0)
        StatusTags.Add(FString::Printf(TEXT("[DoT x%d]"), R.ActiveDoTCount));
    if (R.ActiveBuffCount > 0)
        StatusTags.Add(FString::Printf(TEXT("[BUFF x%d]"), R.ActiveBuffCount));
    if (!StatusTags.IsEmpty()) ProfLine += TEXT("  ") + FString::Join(StatusTags, TEXT(" "));

    Hud->DrawText(ProfLine, R.bParryCounterReady ? FLinearColor(1.f, 0.95f, 0.45f) : FLinearColor(0.82f, 0.94f, 1.f),
        BarX + 12.f, BarY + 30.f, nullptr, 0.95f);

    // Row C: 8 Skill Slots
    const float SlotsTop = BarY + 56.f;
    const float SlotH = 80.f;
    for (int32 I = 0; I < FLoadoutState::SlotCount; ++I)
    {
        const float SX = BarX + 12.f + I * (SlotW + SlotGap);
        const uint32 Code = L.SlotCodes.IsValidIndex(I) ? L.SlotCodes[I] : 0;
        const FSkillDefinition* Def = Reg.FindByCode(Code);
        const double ReadyAt = R.SlotReadyAt.IsValidIndex(I) ? R.SlotReadyAt[I] : 0.;
        const double CDRem = FMath::Max(0., ReadyAt - Now);
        const bool bNoEnergy = Def && C.Energy + 1.e-4 < Def->EnergyCost;
        const bool bNoAmmo = Def && L.bUsesAmmo && R.CurrentAmmo < Def->AmmoCost;
        const bool bParryGlow = Def && Def->TagEnhancement.bEnabled && Def->TagEnhancement.ConsumeTag == ESkillTag::ParryCounterReady && R.bParryCounterReady;
        const bool bActive = R.ActiveSkillCode == Code && Code != 0;

        FLinearColor Bg = FLinearColor(0.08f, 0.11f, 0.16f, 0.92f);
        FLinearColor Outline = FLinearColor(0.45f, 0.58f, 0.72f, 0.95f);
        if (bParryGlow) { Bg = FLinearColor(0.24f, 0.20f, 0.05f, 0.95f); Outline = FLinearColor(1.f, 0.92f, 0.35f, 1.f); }
        else if (bActive) { Bg = FLinearColor(0.12f, 0.24f, 0.32f, 0.95f); Outline = FLinearColor(0.55f, 0.95f, 1.f, 1.f); }
        else if (CDRem > 0. || bNoEnergy || bNoAmmo) { Bg = FLinearColor(0.05f, 0.05f, 0.07f, 0.85f); Outline = FLinearColor(0.35f, 0.35f, 0.40f, 0.80f); }

        Hud->DrawRect(Bg, SX, SlotsTop, SlotW, SlotH);
        DrawBoxOutline(Hud, SX, SlotsTop, SlotW, SlotH, Outline, bParryGlow ? 2.5f : 1.5f);
        if (bParryGlow) DrawBoxOutline(Hud, SX + 3.f, SlotsTop + 3.f, SlotW - 6.f, SlotH - 6.f, Outline, 1.2f);

        Hud->DrawText(FString::Printf(TEXT("[%s]"), *SlotKeyLabel(PC, I)), FLinearColor(0.95f, 0.95f, 0.65f), SX + 6.f, SlotsTop + 5.f, nullptr, 0.92f);
        const FString ShortName = Def ? Def->DisplayName.Left(11) : TEXT("---");
        Hud->DrawText(ShortName, FLinearColor::White, SX + 6.f, SlotsTop + 26.f, nullptr, 0.85f);

        FString StateTxt = TEXT("SAN SANG");
        FLinearColor StateCol = FLinearColor(0.65f, 1.f, 0.70f);
        if (bParryGlow) { StateTxt = TEXT("!PHAN CONG!"); StateCol = FLinearColor(1.f, 0.92f, 0.30f); }
        else if (CDRem > 0.) { StateTxt = FString::Printf(TEXT("CD %.1fs"), CDRem); StateCol = FLinearColor(0.85f, 0.75f, 0.55f); }
        else if (bNoAmmo) { StateTxt = FString::Printf(TEXT("CAN %d DAN"), Def->AmmoCost); StateCol = FLinearColor(1.f, 0.55f, 0.45f); }
        else if (bNoEnergy) { StateTxt = FString::Printf(TEXT("CAN %.0f EN"), Def->EnergyCost); StateCol = FLinearColor(1.f, 0.65f, 0.45f); }
        Hud->DrawText(StateTxt, StateCol, SX + 6.f, SlotsTop + 50.f, nullptr, 0.82f);
    }
}
}
