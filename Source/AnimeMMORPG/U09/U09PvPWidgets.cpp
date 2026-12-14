#include "U09PvPWidgets.h"
#include "U09PvPActors.h"
#include "U09PvPMatchSubsystem.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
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
void DrawPvPBoxOutline(AHUD* Hud, float X, float Y, float W, float H, FLinearColor Color, float Thickness = 1.5f)
{
    Hud->DrawLine(X, Y, X + W, Y, Color, Thickness);
    Hud->DrawLine(X + W, Y, X + W, Y + H, Color, Thickness);
    Hud->DrawLine(X + W, Y + H, X, Y + H, Color, Thickness);
    Hud->DrawLine(X, Y + H, X, Y, Color, Thickness);
}

const AU09PvPStateActor* FindClientPvPState(const UWorld* World)
{
    if (!World) return nullptr;
    for (TActorIterator<AU09PvPStateActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (*It) return *It;
    }
    return nullptr;
}
} // namespace

TSharedRef<SWidget> UU09PvPResultWidget::RebuildWidget()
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
    Root->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.08f, 0.92f));
    Root->SetPadding(FMargin(24.f));
    Root->SetHorizontalAlignment(HAlign_Center);
    Root->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Root;

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(560.f);
    Root->SetContent(Box);

    UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
    Box->SetContent(Col);

    TitleLabel = MakeLabel(TEXT("[DAU TRUONG PVP 1v1] KET QUA TRAN DAU"), 18, FLinearColor(0.98f, 0.80f, 0.35f));
    Col->AddChildToVerticalBox(TitleLabel)->SetPadding(FMargin(0, 0, 0, 10));

    BodyLabel = MakeLabel(TEXT("Dang tai thong ke tran dau 1v1..."), 13, FLinearColor::White);
    Col->AddChildToVerticalBox(BodyLabel)->SetPadding(FMargin(0, 0, 0, 16));

    ReturnBtn = WidgetTree->ConstructWidget<UButton>();
    ReturnBtnLabel = MakeLabel(TEXT(">> VE KHU AN TOAN <<"), 13, FLinearColor::White);
    ReturnBtn->SetContent(ReturnBtnLabel);
    ReturnBtn->OnClicked.AddDynamic(this, &UU09PvPResultWidget::ReturnToHubClicked);
    Col->AddChildToVerticalBox(ReturnBtn)->SetPadding(FMargin(0, 4, 0, 4));

    RefreshUI();
    return Super::RebuildWidget();
}

void UU09PvPResultWidget::SetCustomSummary(const FU09PvPResultSummary& InSummary)
{
    bHasCustomSummary = true;
    CustomSummary = InSummary;
    RefreshUI();
}

FString UU09PvPResultWidget::GetSummaryText() const
{
    return BodyLabel ? BodyLabel->GetText().ToString() : FString();
}

void UU09PvPResultWidget::RefreshUI()
{
    if (!BodyLabel) return;
    FU09PvPResultSummary S;
    bool bFound = bHasCustomSummary;
    if (!bFound)
    {
        if (const AU09PvPStateActor* State = FindClientPvPState(GetWorld()))
        {
            FString CharId;
            if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
            {
                if (const auto* Pawn = Cast<AU01Character>(PC->GetPawn()))
                {
                    CharId = Pawn->U07Identity.bHasPersistenceIdentity ? Pawn->U07Identity.CharacterId : FString();
                }
            }
            if (const FU09PvPResultSummary* Entry = State->FindResultForCharacter(CharId))
            {
                S = *Entry;
                bFound = true;
            }
        }
    }
    else
    {
        S = CustomSummary;
    }
    if (!bFound) return;

    const bool bWin = S.Outcome == EU09PvPMatchOutcome::Win_KO || S.Outcome == EU09PvPMatchOutcome::Win_TimeoutHP
        || S.Outcome == EU09PvPMatchOutcome::Win_Forfeit || S.Outcome == EU09PvPMatchOutcome::Win_DisconnectTimeout;
    const bool bDraw = S.Outcome == EU09PvPMatchOutcome::Draw_Timeout || S.Outcome == EU09PvPMatchOutcome::Draw_SimultaneousKO;
    const TCHAR* OutcomeHeading = bWin ? TEXT("CHIEN THANG") : bDraw ? TEXT("HOA TRAN") : TEXT("THAT BAI / HUY");

    BodyLabel->SetText(FText::FromString(FString::Printf(
        TEXT("Ket qua: %s (%s)\nNguoi thang: %s | Thoi gian: %.1f giay\nSat thuong gay ra: %d | Nhan vao: %d\nChan don (Block): %d | Phan don (Parry): %d | Ngat chieu: %d\nPhan thuong (1x Idempotent): +%lld XP\nTrang thai PvE (Cap/Do/Ky nang) da san sang khoi phuc nguyen ven."),
        OutcomeHeading,
        *S.ReasonLabel,
        *S.WinnerName,
        S.MatchDurationSeconds,
        S.DamageDealt,
        S.DamageTaken,
        S.BlocksCount,
        S.ParriesCount,
        S.InterruptsCount,
        S.RewardXp)));
}

void UU09PvPResultWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshUI();
}

void UU09PvPResultWidget::ReturnToHubClicked()
{
    bReturnRequested = true;
    RemoveFromParent();
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        PC->ServerRequestReturnToHub();
        PC->DismissU09PvPResultOverlay();
    }
}

namespace AnimeMMORPG::U09
{
void DrawU09PvPHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC)
{
    if (!Hud || !Canvas || !PC || !PC->GetWorld() || PC->GetNetMode() == NM_DedicatedServer) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("U03R1VisibilityProbe"))) return;

    const AU09PvPStateActor* State = FindClientPvPState(PC->GetWorld());
    const auto* Sub = PC->GetWorld()->GetSubsystem<UU09PvPMatchSubsystem>();
    if (!State && (!Sub || !Sub->IsPvPWorldActive())) return;
    if (!State) return;

    const float W = Canvas->ClipX;
    const FLinearColor PanelBg(0.04f, 0.04f, 0.08f, 0.85f);
    const auto* Clock = PC->GetWorld()->GetGameState();
    const double Now = Clock ? Clock->GetServerWorldTimeSeconds() : PC->GetWorld()->GetTimeSeconds();
    const double Remain = FMath::Max(0.0, State->PhaseEndServerSeconds - Now);

    const float BW = FMath::Min(620.f, W - 40.f);
    const float BX = (W - BW) * 0.5f;
    const float BY = 18.f;
    Hud->DrawRect(PanelBg, BX, BY, BW, 82.f);
    DrawPvPBoxOutline(Hud, BX, BY, BW, 82.f, FLinearColor(0.95f, 0.72f, 0.30f, 0.95f), 2.0f);

    const TCHAR* PhaseStr = State->MatchState == EU09PvPMatchState::WaitingForPlayers ? TEXT("CHO DAU THU")
        : State->MatchState == EU09PvPMatchState::PrepCountdown ? TEXT("CHUAN BI BUILD [K]")
        : State->MatchState == EU09PvPMatchState::Active ? TEXT("DANG GIAO DAU")
        : TEXT("KET THUC");

    Hud->DrawText(FString::Printf(TEXT("[PVP 1v1] %s | Con lai: %.1fs | Chuan hoa 1000 HP / 0%% PvE"), PhaseStr, Remain),
        FLinearColor(1.f, 0.92f, 0.65f), BX + 12.f, BY + 8.f, nullptr, 0.92f);

    Hud->DrawText(FString::Printf(TEXT("A: %s (%d/%d)%s"),
        *State->FighterA.Name.Left(14), State->FighterA.HP, State->FighterA.MaxHP,
        State->FighterA.bDisconnected ? TEXT(" [MAT KET NOI]") : TEXT("")),
        FLinearColor(0.55f, 0.90f, 1.f), BX + 12.f, BY + 32.f, nullptr, 0.88f);

    Hud->DrawText(FString::Printf(TEXT("B: %s (%d/%d)%s"),
        *State->FighterB.Name.Left(14), State->FighterB.HP, State->FighterB.MaxHP,
        State->FighterB.bDisconnected ? TEXT(" [MAT KET NOI]") : TEXT("")),
        FLinearColor(1.f, 0.62f, 0.52f), BX + BW * 0.52f, BY + 32.f, nullptr, 0.88f);

    if (!State->StatusBannerText.IsEmpty())
    {
        Hud->DrawText(State->StatusBannerText, FLinearColor::White, BX + 12.f, BY + 56.f, nullptr, 0.85f);
    }
}
} // namespace AnimeMMORPG::U09
