#include "U09DungeonWidgets.h"
#include "U09DungeonActors.h"
#include "U09DungeonBoss.h"
#include "U09DungeonWorldSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02VitalComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
void DrawDungeonBoxOutline(AHUD* Hud, float X, float Y, float W, float H, FLinearColor Color, float Thickness = 1.5f)
{
    Hud->DrawLine(X, Y, X + W, Y, Color, Thickness);
    Hud->DrawLine(X + W, Y, X + W, Y + H, Color, Thickness);
    Hud->DrawLine(X + W, Y + H, X, Y + H, Color, Thickness);
    Hud->DrawLine(X, Y + H, X, Y, Color, Thickness);
}

const AU09DungeonStateActor* FindClientDungeonState(const UWorld* World)
{
    if (!World) return nullptr;
    for (TActorIterator<AU09DungeonStateActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (*It) return *It;
    }
    return nullptr;
}

const AU09DungeonBoss* FindClientDungeonBoss(const UWorld* World)
{
    if (!World) return nullptr;
    for (TActorIterator<AU09DungeonBoss> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (*It) return *It;
    }
    return nullptr;
}
} // namespace

TSharedRef<SWidget> UU09DungeonResultWidget::RebuildWidget()
{
    SetIsFocusable(true);
    if (WidgetTree->RootWidget)
    {
        RefreshUI();
        return Super::RebuildWidget();
    }

    auto MakeLabel = [this](const TCHAR* Text, int32 Size, FLinearColor Color)
    {
        UTextBlock* L = WidgetTree->ConstructWidget<UTextBlock>();
        L->SetText(FText::FromString(Text));
        auto Font = L->GetFont();
        Font.Size = Size;
        L->SetFont(Font);
        L->SetColorAndOpacity(FSlateColor(Color));
        L->SetAutoWrapText(true);
        return L;
    };

    UBorder* Root = WidgetTree->ConstructWidget<UBorder>();
    Root->SetBrushColor(FLinearColor(0.03f, 0.05f, 0.09f, 0.92f));
    Root->SetPadding(FMargin(24.f));
    Root->SetHorizontalAlignment(HAlign_Center);
    Root->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Root;

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(560.f);
    Root->SetContent(Box);

    UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
    Box->SetContent(Col);

    TitleLabel = MakeLabel(TEXT("[HOAN THANH HAM NGUC] KET QUA CHIEN DAU"), 18, FLinearColor(0.48f, 0.95f, 0.65f));
    Col->AddChildToVerticalBox(TitleLabel)->SetPadding(FMargin(0, 0, 0, 10));

    BodyLabel = MakeLabel(TEXT("Dang tai thong tin phan thuong..."), 13, FLinearColor::White);
    Col->AddChildToVerticalBox(BodyLabel)->SetPadding(FMargin(0, 0, 0, 16));

    ReturnBtn = WidgetTree->ConstructWidget<UButton>();
    ReturnBtnLabel = MakeLabel(TEXT(">> VE KHU AN TOAN <<"), 13, FLinearColor::White);
    ReturnBtn->SetContent(ReturnBtnLabel);
    ReturnBtn->OnClicked.AddDynamic(this, &UU09DungeonResultWidget::ReturnToHubClicked);
    Col->AddChildToVerticalBox(ReturnBtn)->SetPadding(FMargin(0, 4, 0, 4));

    RefreshUI();
    return Super::RebuildWidget();
}

void UU09DungeonResultWidget::SetCustomSummary(const FU09DungeonResultSummary& InSummary)
{
    bHasCustomSummary = true;
    CustomSummary = InSummary;
    RefreshUI();
}

FString UU09DungeonResultWidget::GetSummaryText() const
{
    return BodyLabel ? BodyLabel->GetText().ToString() : FString();
}

void UU09DungeonResultWidget::RefreshUI()
{
    if (!BodyLabel) return;
    FU09DungeonResultSummary S;
    bool bFound = bHasCustomSummary;
    if (!bFound)
    {
        if (const AU09DungeonStateActor* State = FindClientDungeonState(GetWorld()))
        {
            FString CharId;
            if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
            {
                if (const auto* Pawn = Cast<AU01Character>(PC->GetPawn()))
                {
                    CharId = Pawn->U07Identity.bHasPersistenceIdentity ? Pawn->U07Identity.CharacterId : FString();
                }
            }
            if (const FU09DungeonResultSummary* Reward = State->FindRewardForCharacter(CharId))
            {
                S = *Reward;
                bFound = true;
            }
        }
    }
    else
    {
        S = CustomSummary;
    }

    if (!bFound) return;

    const TCHAR* ModeStr = (S.Mode == EU09DungeonMode::StorySolo) ? TEXT("Ban Cot Truyen 1 Nguoi") : TEXT("Dungeon To Doi 4 Nguoi");
    const FString ItemsJoined = S.RewardItemIds.IsEmpty() ? TEXT("Khong co") : FString::Join(S.RewardItemIds, TEXT(", "));
    const TCHAR* OverflowLine = S.bAnyOverflow
        ? TEXT("\n[KHO THUONG] Tui da day — vat pham da duoc chuyen an toan vao Kho Nhan Thuong.")
        : TEXT("");

    BodyLabel->SetText(FText::FromString(FString::Printf(
        TEXT("Che do: %s\nTrang thai: %s | Thoi gian: %.1f giay\nWipe: %d | Cuu dong doi: %d\nPhan thuong (1x Idempotent): +%lld XP, +%lld Vang\nVat pham: %s%s"),
        ModeStr,
        S.bCleared ? TEXT("DA HOAN THANH") : TEXT("CHUA HOAN THANH"),
        S.ClearDurationSeconds,
        S.WipeCount,
        S.RevivesCount,
        S.RewardXp,
        S.RewardGold,
        *ItemsJoined,
        OverflowLine)));
}

void UU09DungeonResultWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshUI();
}

void UU09DungeonResultWidget::ReturnToHubClicked()
{
    bReturnRequested = true;
    RemoveFromParent();
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        PC->DismissU09DungeonResultOverlay();
    }
}

namespace AnimeMMORPG::U09
{
void DrawU09DungeonHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC)
{
    if (!Hud || !Canvas || !PC || !PC->GetWorld() || PC->GetNetMode() == NM_DedicatedServer) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("U03R1VisibilityProbe"))) return;

    const AU09DungeonStateActor* State = FindClientDungeonState(PC->GetWorld());
    const auto* Sub = PC->GetWorld()->GetSubsystem<UU09DungeonWorldSubsystem>();
    if (!State && (!Sub || !Sub->IsDungeonActive())) return;

    const float W = Canvas->ClipX;
    const float H = Canvas->ClipY;
    const FLinearColor PanelBg(0.03f, 0.04f, 0.08f, 0.84f);
    const auto* Clock = PC->GetWorld()->GetGameState();
    const double Now = Clock ? Clock->GetServerWorldTimeSeconds() : PC->GetWorld()->GetTimeSeconds();

    // 1. Top-Right Party Frame (1-4 members)
    if (State && !State->Members.IsEmpty())
    {
        const float PW = 330.f;
        const float PH = 26.f + State->Members.Num() * 22.f;
        const float PX = FMath::Max(18.f, W - PW - 18.f);
        const float PY = 18.f;
        Hud->DrawRect(PanelBg, PX, PY, PW, PH);
        DrawDungeonBoxOutline(Hud, PX, PY, PW, PH, FLinearColor(0.45f, 0.82f, 0.95f, 0.92f), 1.5f);

        const TCHAR* ModeLabel = (State->Mode == EU09DungeonMode::StorySolo) ? TEXT("COT TRUYEN 1P") : TEXT("DUNGEON 4P");
        Hud->DrawText(FString::Printf(TEXT("%s | Wipe: %d | Cuu: %d"), ModeLabel, State->WipeCount, State->RevivesCount),
            FLinearColor(0.88f, 0.96f, 1.f), PX + 10.f, PY + 6.f, nullptr, 0.90f);

        for (int32 I = 0; I < State->Members.Num(); ++I)
        {
            const auto& M = State->Members[I];
            const TCHAR* Tag = M.bDisconnected ? TEXT("[MAT KET NOI]") : M.bDead ? TEXT("[GUC NGA]") : TEXT("[SONG]");
            const FLinearColor Col = M.bDisconnected ? FLinearColor(0.75f, 0.75f, 0.75f)
                : M.bDead ? FLinearColor(1.f, 0.42f, 0.36f)
                : FLinearColor(0.60f, 0.95f, 0.65f);
            Hud->DrawText(FString::Printf(TEXT("%s %s %d/%d"), Tag, *M.Name.Left(14), M.HP, M.MaxHP),
                Col, PX + 10.f, PY + 26.f + I * 22.f, nullptr, 0.86f);
        }
    }

    // 2. Top-Center Boss HP + Stagger Bar + Mechanic Cue
    if (const AU09DungeonBoss* Boss = FindClientDungeonBoss(PC->GetWorld()))
    {
        const auto V = Boss->Vital ? Boss->Vital->GetSnapshot() : FU02RepVital{};
        if (!V.bDead && State && (State->Stage == EU09DungeonStage::Room3_Boss || State->bBossEncounterActive))
        {
            const float BW = FMath::Min(540.f, W - 40.f);
            const float BX = (W - BW) * 0.5f;
            const float BY = 18.f;
            Hud->DrawRect(PanelBg, BX, BY, BW, 64.f);
            DrawDungeonBoxOutline(Hud, BX, BY, BW, 64.f,
                Boss->bStaggerWindowActive ? FLinearColor(1.f, 0.85f, 0.25f, 1.f) : FLinearColor(0.95f, 0.38f, 0.32f, 1.f), 2.0f);

            const float HpFrac = V.MaxHP > 0 ? FMath::Clamp(float(V.HP) / float(V.MaxHP), 0.f, 1.f) : 0.f;
            Hud->DrawRect(FLinearColor(0.82f, 0.18f, 0.16f, 0.92f), BX + 10.f, BY + 26.f, (BW - 20.f) * HpFrac, 12.f);
            Hud->DrawText(FString::Printf(TEXT("[BOSS] Thu Ve Loi Co Gioi: %d / %d HP"), V.HP, V.MaxHP),
                FLinearColor::White, BX + 10.f, BY + 6.f, nullptr, 0.92f);

            if (Boss->bStaggerWindowActive && Boss->StaggerMax > 0)
            {
                const float StgFrac = FMath::Clamp(float(Boss->StaggerCurrent) / float(Boss->StaggerMax), 0.f, 1.f);
                Hud->DrawRect(FLinearColor(1.f, 0.82f, 0.20f, 0.95f), BX + 10.f, BY + 44.f, (BW - 20.f) * StgFrac, 10.f);
            }
            if (!Boss->ActiveMechanicCue.IsEmpty())
            {
                Hud->DrawText(Boss->ActiveMechanicCue, FLinearColor(1.f, 0.92f, 0.45f), BX + 10.f, BY + 42.f, nullptr, 0.90f);
            }
        }
    }

    // 3. Revive channel progress bar
    if (State && State->ReviveEndServerSeconds > Now)
    {
        const double Rem = FMath::Max(0.0, State->ReviveEndServerSeconds - Now);
        const double Elapsed = FMath::Clamp(State->ReviveDurationSeconds - Rem, 0.0, State->ReviveDurationSeconds);
        const float RW = 400.f;
        const float RX = (W - RW) * 0.5f;
        const float RY = H * 0.62f;
        Hud->DrawRect(PanelBg, RX, RY, RW, 40.f);
        DrawDungeonBoxOutline(Hud, RX, RY, RW, 40.f, FLinearColor(0.45f, 0.95f, 0.65f, 1.f), 2.0f);
        Hud->DrawText(FString::Printf(TEXT("[DANG CUU DONG DOI: %.1f / %.1fs]"), Elapsed, State->ReviveDurationSeconds),
            FLinearColor(0.70f, 1.f, 0.78f), RX + 14.f, RY + 10.f, nullptr, 0.96f);
    }

    // 4. Dungeon Status / Checkpoint / Wipe Banner
    if (State && !State->StatusBannerText.IsEmpty())
    {
        const float SW = FMath::Min(620.f, W - 40.f);
        const float SX = (W - SW) * 0.5f;
        const float SY = 156.f;
        Hud->DrawRect(PanelBg, SX, SY, SW, 32.f);
        DrawDungeonBoxOutline(Hud, SX, SY, SW, 32.f, FLinearColor(0.55f, 0.85f, 1.f, 1.f), 1.5f);
        Hud->DrawText(State->StatusBannerText, FLinearColor::White, SX + 12.f, SY + 7.f, nullptr, 0.92f);
    }
}
} // namespace AnimeMMORPG::U09
