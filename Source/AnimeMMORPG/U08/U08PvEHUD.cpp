#include "U08PvEHUD.h"
#include "U08PlayerProgressComponent.h"
#include "U08WorldActors.h"
#include "U08PvEWorldSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02VitalComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace AnimeMMORPG::U08
{
namespace
{
void DrawOutline(AHUD* Hud, float X, float Y, float W, float H, FLinearColor Color, float Thickness = 1.5f)
{
    Hud->DrawLine(X, Y, X + W, Y, Color, Thickness);
    Hud->DrawLine(X + W, Y, X + W, Y + H, Color, Thickness);
    Hud->DrawLine(X + W, Y + H, X, Y + H, Color, Thickness);
    Hud->DrawLine(X, Y + H, X, Y, Color, Thickness);
}

FString FindClientInteractPrompt(const UWorld* World, const AU01Character* Pawn)
{
    if (!World || !Pawn || !Pawn->Vital || Pawn->Vital->GetSnapshot().bDead) return FString();
    const FVector Pos = Pawn->GetActorLocation();
    const FString CharId = Pawn->U07Identity.bHasPersistenceIdentity ? Pawn->U07Identity.CharacterId : FString();

    for (TActorIterator<AU08LootDropActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        const AU08LootDropActor* D = *It;
        if (!D || D->bClaimed) continue;
        if (!CharId.IsEmpty() && !D->OwnerCharacterId.IsEmpty() && D->OwnerCharacterId != CharId) continue;
        if (FVector::Dist2D(Pos, D->GetActorLocation()) <= UU08PvEWorldSubsystem::InteractRangeCm)
            return D->BuildPromptText();
    }
    for (TActorIterator<AU08CheckpointActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (*It && FVector::Dist2D(Pos, It->GetActorLocation()) <= UU08PvEWorldSubsystem::InteractRangeCm)
            return FString::Printf(TEXT("[G] Kich hoat Checkpoint: %s"), *It->DisplayName);
    }
    for (TActorIterator<AU08StorageActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (*It && FVector::Dist2D(Pos, It->GetActorLocation()) <= UU08PvEWorldSubsystem::InteractRangeCm)
            return FString::Printf(TEXT("[G] Mo %s"), *It->DisplayName);
    }
    return FString();
}
} // namespace

void DrawU08PvEHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC)
{
    if (!Hud || !Canvas || !PC || !PC->GetWorld() || PC->GetNetMode() == NM_DedicatedServer) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("U03R1VisibilityProbe"))) return;

    const AU01Character* Pawn = Cast<AU01Character>(PC->GetPawn());
    if (!Pawn || !Pawn->Progress || !Pawn->Progress->GetSummary().bHydrated) return;

    const auto& Sum = Pawn->Progress->GetSummary();
    const float W = Canvas->ClipX;
    const float H = Canvas->ClipY;
    const FLinearColor PanelBg(0.03f, 0.04f, 0.07f, 0.82f);

    // 1. Top-Left Compact PvE Progress Panel (Lv / XP / SP / Bag / Overflow / Checkpoint)
    const int32 BagCnt = Pawn->Progress->CountItemsInContainer(TEXT("bag"));
    const int32 OvfCnt = Pawn->Progress->CountItemsInContainer(TEXT("reward_overflow"));
    const float BoxX = 18.f;
    const float BoxY = 18.f;
    const float BoxW = 420.f;
    const float BoxH = 82.f;
    Hud->DrawRect(PanelBg, BoxX, BoxY, BoxW, BoxH);
    DrawOutline(Hud, BoxX, BoxY, BoxW, BoxH, FLinearColor(0.45f, 0.72f, 0.90f, 0.92f), 1.5f);

    Hud->DrawText(FString::Printf(TEXT("PvE Lv.%d | XP %d/%d | SP: %d | Vang: %lld"),
        Sum.Level, Sum.XP, Sum.XpToNextLevel, Sum.SkillPointsUnspent, Sum.GoldBalance),
        FLinearColor(0.88f, 0.98f, 0.82f), BoxX + 10.f, BoxY + 8.f, nullptr, 0.98f);
    Hud->DrawText(FString::Printf(TEXT("[I] Tui: %d/80 | Kho thuong tran: %d | [K] Ky nang"),
        BagCnt, OvfCnt),
        OvfCnt > 0 ? FLinearColor(1.f, 0.90f, 0.42f) : FLinearColor(0.85f, 0.92f, 0.98f),
        BoxX + 10.f, BoxY + 32.f, nullptr, 0.92f);
    Hud->DrawText(FString::Printf(TEXT("Checkpoint: %s"), *Sum.RespawnDisplayName),
        FLinearColor(0.72f, 0.88f, 0.96f), BoxX + 10.f, BoxY + 54.f, nullptr, 0.88f);

    // 2. Top-Center Vietnamese Error / Status Banner (U08.07, non-color-only prefix + double border)
    const auto& Banner = Pawn->Progress->GetLastErrorBanner();
    const auto* GS = PC->GetWorld()->GetGameState();
    const double Now = GS ? GS->GetServerWorldTimeSeconds() : PC->GetWorld()->GetTimeSeconds();
    if (Banner.Sequence > 0 && !Banner.Message.IsEmpty() && (Now - Banner.ServerTimeSeconds) <= 8.0)
    {
        const EErrorSeverity Sev = static_cast<EErrorSeverity>(Banner.Severity);
        const FLinearColor Accent = (Sev == EErrorSeverity::Info) ? FLinearColor(0.45f, 0.95f, 0.65f, 1.f)
            : (Sev == EErrorSeverity::Warning) ? FLinearColor(1.f, 0.85f, 0.30f, 1.f)
            : FLinearColor(1.f, 0.38f, 0.32f, 1.f);
        const float BW = FMath::Min(680.f, W - 40.f);
        const float BX = (W - BW) * 0.5f;
        const float BY = 112.f;
        Hud->DrawRect(FLinearColor(0.05f, 0.03f, 0.04f, 0.90f), BX, BY, BW, 36.f);
        DrawOutline(Hud, BX, BY, BW, 36.f, Accent, 2.0f);
        Hud->DrawText(Banner.Message.Left(92), Accent, BX + 12.f, BY + 9.f, nullptr, 0.96f);
    }

    // 3. Lower-Center [G] Interact Prompt
    const FString Prompt = FindClientInteractPrompt(PC->GetWorld(), Pawn);
    if (!Prompt.IsEmpty())
    {
        const float PW = 420.f;
        const float PX = (W - PW) * 0.5f;
        const float PY = FMath::Max(160.f, H - 220.f);
        Hud->DrawRect(PanelBg, PX, PY, PW, 32.f);
        DrawOutline(Hud, PX, PY, PW, 32.f, FLinearColor(1.f, 0.92f, 0.45f, 1.f), 1.8f);
        Hud->DrawText(Prompt, FLinearColor(1.f, 0.96f, 0.65f), PX + 12.f, PY + 7.f, nullptr, 0.98f);
    }
}
} // namespace AnimeMMORPG::U08
