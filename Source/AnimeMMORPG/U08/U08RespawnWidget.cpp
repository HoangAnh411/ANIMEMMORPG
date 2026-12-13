#include "U08RespawnWidget.h"
#include "U08PlayerProgressComponent.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

TSharedRef<SWidget> UU08RespawnWidget::RebuildWidget()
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
    Root->SetBrushColor(FLinearColor(0.06f, 0.01f, 0.01f, 0.88f));
    Root->SetPadding(FMargin(24.f));
    Root->SetHorizontalAlignment(HAlign_Center);
    Root->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Root;

    USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(520.f);
    Root->SetContent(Box);

    UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
    Box->SetContent(Col);

    TitleLabel = MakeLabel(TEXT("[DA GUC NGA] NHAN VAT DA THUA TRAN"), 18, FLinearColor(1.f, 0.42f, 0.36f));
    Col->AddChildToVerticalBox(TitleLabel)->SetPadding(FMargin(0, 0, 0, 10));

    BodyLabel = MakeLabel(TEXT("Nhan nut ben duoi de hoi sinh ve Checkpoint gan nhat."), 13, FLinearColor::White);
    Col->AddChildToVerticalBox(BodyLabel)->SetPadding(FMargin(0, 0, 0, 16));

    RespawnBtn = WidgetTree->ConstructWidget<UButton>();
    RespawnBtnLabel = MakeLabel(TEXT(">> HOI SINH VE CHECKPOINT [Enter / Space] <<"), 13, FLinearColor::White);
    RespawnBtn->SetContent(RespawnBtnLabel);
    RespawnBtn->OnClicked.AddDynamic(this, &UU08RespawnWidget::RespawnClicked);
    Col->AddChildToVerticalBox(RespawnBtn)->SetPadding(FMargin(0, 4, 0, 4));

    RefreshUI();
    return Super::RebuildWidget();
}

FString UU08RespawnWidget::GetBodyText() const
{
    return BodyLabel ? BodyLabel->GetText().ToString() : FString();
}

void UU08RespawnWidget::RefreshUI()
{
    if (!BodyLabel) return;
    const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer());
    const auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    const auto* Prog = Pawn ? Pawn->Progress.Get() : nullptr;
    if (!Prog) return;

    const auto& R = Prog->GetRespawnState();
    const auto* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    const double Now = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.);
    const double WaitSec = FMath::Max(0., R.RespawnReadyAtServerSeconds - Now);
    const FString AnchorName = R.AnchorDisplayName.IsEmpty() ? Prog->GetSummary().RespawnDisplayName : R.AnchorDisplayName;

    BodyLabel->SetText(FText::FromString(FString::Printf(
        TEXT("Diem hoi sinh da luu: %s\n%s"),
        *AnchorName,
        WaitSec > 0.05
            ? *FString::Printf(TEXT("Vui long cho %.1fs truoc khi hoi sinh..."), WaitSec)
            : TEXT("San sang hoi sinh day du HP tai Checkpoint (khong mat do da luu)."))));

    if (RespawnBtn) RespawnBtn->SetIsEnabled(WaitSec <= 0.05);
}

void UU08RespawnWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshUI();
}

FReply UU08RespawnWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Enter || Event.GetKey() == EKeys::SpaceBar)
    {
        RespawnClicked();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void UU08RespawnWidget::RespawnClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (auto* Pawn = Cast<AU01Character>(PC->GetPawn()); Pawn && Pawn->Progress)
        {
            Pawn->Progress->RequestRespawn();
        }
    }
}
