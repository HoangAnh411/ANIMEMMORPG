#include "U08InventoryWidget.h"
#include "U08PlayerProgressComponent.h"
#include "U08PvETypes.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

using namespace AnimeMMORPG::U06;
using namespace AnimeMMORPG::U08;

namespace
{
const TCHAR* EquipSlotDisplayName(int32 Slot)
{
    switch (Slot)
    {
    case 0: return TEXT("Vu Khi");
    case 1: return TEXT("Mu");
    case 2: return TEXT("Giap Than");
    case 3: return TEXT("Gang Tay");
    case 4: return TEXT("Quan");
    case 5: return TEXT("Giay");
    case 6: return TEXT("Phu Kien 1");
    case 7: return TEXT("Phu Kien 2");
    default: return TEXT("Khac");
    }
}

FString FormatItemStatsBrief(const FU08ItemDefinition& Def)
{
    TArray<FString> Parts;
    if (Def.BonusMaxHP != 0) Parts.Add(FString::Printf(TEXT("+%d HP"), Def.BonusMaxHP));
    if (Def.BonusAttackFactor > 0.0001) Parts.Add(FString::Printf(TEXT("+%.2f Cong"), Def.BonusAttackFactor));
    if (Def.BonusDefense > 0.0001) Parts.Add(FString::Printf(TEXT("+%.0f Thu"), Def.BonusDefense));
    if (Def.BonusCritChance > 0.0001) Parts.Add(FString::Printf(TEXT("+%.0f%% Crit"), Def.BonusCritChance * 100.));
    return Parts.IsEmpty() ? TEXT("Vat lieu / Co ban") : FString::Join(Parts, TEXT(", "));
}
} // namespace

TSharedRef<SWidget> UU08InventoryWidget::RebuildWidget()
{
    SetIsFocusable(true);
    if (WidgetTree->RootWidget)
    {
        RefreshUI();
        return Super::RebuildWidget();
    }

    auto MakeLabel = [this](const TCHAR* Text, int32 Size = 12, FLinearColor Color = FLinearColor::White)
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

    auto MakeButton = [this, &MakeLabel](const TCHAR* Text, UTextBlock** OutLabel = nullptr, int32 Size = 11)
    {
        UButton* B = WidgetTree->ConstructWidget<UButton>();
        UTextBlock* L = MakeLabel(Text, Size, FLinearColor::White);
        B->SetContent(L);
        if (OutLabel) *OutLabel = L;
        return B;
    };

    UBorder* RootBorder = WidgetTree->ConstructWidget<UBorder>();
    RootBorder->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.95f));
    RootBorder->SetPadding(FMargin(18.f));
    RootBorder->SetHorizontalAlignment(HAlign_Center);
    RootBorder->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = RootBorder;

    USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(980.f);
    Frame->SetHeightOverride(640.f);
    RootBorder->SetContent(Frame);

    UVerticalBox* MainCol = WidgetTree->ConstructWidget<UVerticalBox>();
    Frame->SetContent(MainCol);

    // Header Row
    UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    MainCol->AddChildToVerticalBox(HeaderRow)->SetPadding(FMargin(0, 0, 0, 6));
    HeaderLabel = MakeLabel(TEXT("U08 — HANH TRANG, TRANG BI & KHO [I de dong]"), 15, FLinearColor(0.88f, 0.96f, 1.f));
    HeaderRow->AddChildToHorizontalBox(HeaderLabel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UButton* CloseBtn = MakeButton(TEXT("Dong [I]"), nullptr, 12);
    CloseBtn->OnClicked.AddDynamic(this, &UU08InventoryWidget::CloseClicked);
    HeaderRow->AddChildToHorizontalBox(CloseBtn)->SetPadding(FMargin(8, 0, 0, 0));

    // Stats Row
    StatsLabel = MakeLabel(TEXT(""), 12, FLinearColor(0.75f, 0.98f, 0.80f));
    MainCol->AddChildToVerticalBox(StatsLabel)->SetPadding(FMargin(0, 0, 0, 8));

    // Tabs Row
    UHorizontalBox* TabRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    MainCol->AddChildToVerticalBox(TabRow)->SetPadding(FMargin(0, 0, 0, 6));
    UButton* BagBtn = MakeButton(TEXT("[TUI DO 0/80]"), nullptr, 12);
    TabBagBtnLabel = Cast<UTextBlock>(BagBtn->GetContent());
    BagBtn->OnClicked.AddDynamic(this, &UU08InventoryWidget::TabBagClicked);
    TabRow->AddChildToHorizontalBox(BagBtn)->SetPadding(FMargin(0, 0, 8, 0));

    UButton* EqBtn = MakeButton(TEXT("[TRANG BI 0/8]"), nullptr, 12);
    TabEquipBtnLabel = Cast<UTextBlock>(EqBtn->GetContent());
    EqBtn->OnClicked.AddDynamic(this, &UU08InventoryWidget::TabEquipClicked);
    TabRow->AddChildToHorizontalBox(EqBtn)->SetPadding(FMargin(0, 0, 8, 0));

    UButton* BankBtn = MakeButton(TEXT("[RUONG KHO 0/160]"), nullptr, 12);
    TabBankBtnLabel = Cast<UTextBlock>(BankBtn->GetContent());
    BankBtn->OnClicked.AddDynamic(this, &UU08InventoryWidget::TabBankClicked);
    TabRow->AddChildToHorizontalBox(BankBtn)->SetPadding(FMargin(0, 0, 8, 0));

    UButton* OvfBtn = MakeButton(TEXT("[KHO THUONG TRAN: 0]"), nullptr, 12);
    TabOverflowBtnLabel = Cast<UTextBlock>(OvfBtn->GetContent());
    OvfBtn->OnClicked.AddDynamic(this, &UU08InventoryWidget::TabOverflowClicked);
    TabRow->AddChildToHorizontalBox(OvfBtn);

    TabHintLabel = MakeLabel(TEXT(""), 11, FLinearColor(0.85f, 0.88f, 0.94f));
    MainCol->AddChildToVerticalBox(TabHintLabel)->SetPadding(FMargin(0, 0, 0, 6));

    // Scrollable item list
    UBorder* ListBorder = WidgetTree->ConstructWidget<UBorder>();
    ListBorder->SetBrushColor(FLinearColor(0.05f, 0.07f, 0.11f, 0.95f));
    ListBorder->SetPadding(FMargin(10.f));
    MainCol->AddChildToVerticalBox(ListBorder)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    ListBorder->SetContent(Scroll);
    UVerticalBox* ListCol = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(ListCol);

    RowContainers.Reset();
    RowLabels.Reset();
    RowPrimaryBtns.Reset();
    RowPrimaryLabels.Reset();
    RowSecondaryBtns.Reset();
    RowSecondaryLabels.Reset();

    static const FName PrimaryNames[MaxDisplayedRows] = {
        "RowPrimary0","RowPrimary1","RowPrimary2","RowPrimary3","RowPrimary4",
        "RowPrimary5","RowPrimary6","RowPrimary7","RowPrimary8","RowPrimary9",
        "RowPrimary10","RowPrimary11","RowPrimary12","RowPrimary13","RowPrimary14",
        "RowPrimary15","RowPrimary16","RowPrimary17","RowPrimary18","RowPrimary19"
    };
    static const FName SecondaryNames[MaxDisplayedRows] = {
        "RowSecondary0","RowSecondary1","RowSecondary2","RowSecondary3","RowSecondary4",
        "RowSecondary5","RowSecondary6","RowSecondary7","RowSecondary8","RowSecondary9",
        "RowSecondary10","RowSecondary11","RowSecondary12","RowSecondary13","RowSecondary14",
        "RowSecondary15","RowSecondary16","RowSecondary17","RowSecondary18","RowSecondary19"
    };

    for (int32 I = 0; I < MaxDisplayedRows; ++I)
    {
        UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        ListCol->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 3, 0, 3));

        UTextBlock* Desc = MakeLabel(TEXT(""), 11, FLinearColor::White);
        Row->AddChildToHorizontalBox(Desc)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

        UTextBlock* PLabel = nullptr;
        UButton* PBtn = MakeButton(TEXT("Chon"), &PLabel, 11);
        {
            FScriptDelegate Del;
            Del.BindUFunction(this, PrimaryNames[I]);
            PBtn->OnClicked.Add(Del);
        }
        Row->AddChildToHorizontalBox(PBtn)->SetPadding(FMargin(6, 0, 0, 0));

        UTextBlock* SLabel = nullptr;
        UButton* SBtn = MakeButton(TEXT("Kho"), &SLabel, 11);
        {
            FScriptDelegate Del;
            Del.BindUFunction(this, SecondaryNames[I]);
            SBtn->OnClicked.Add(Del);
        }
        Row->AddChildToHorizontalBox(SBtn)->SetPadding(FMargin(6, 0, 0, 0));

        RowContainers.Add(Row);
        RowLabels.Add(Desc);
        RowPrimaryBtns.Add(PBtn);
        RowPrimaryLabels.Add(PLabel);
        RowSecondaryBtns.Add(SBtn);
        RowSecondaryLabels.Add(SLabel);
    }

    // Error / Status Banner footer (U08.07)
    ErrorBannerLabel = MakeLabel(TEXT(""), 12, FLinearColor(1.f, 0.78f, 0.45f));
    MainCol->AddChildToVerticalBox(ErrorBannerLabel)->SetPadding(FMargin(0, 8, 0, 0));

    RefreshUI();
    return Super::RebuildWidget();
}

void UU08InventoryWidget::SelectTab(int32 TabIndex)
{
    ActiveTab = FMath::Clamp(TabIndex, 0, 3);
    RefreshUI();
}

FString UU08InventoryWidget::GetHeaderSummaryText() const
{
    return HeaderLabel ? HeaderLabel->GetText().ToString() : FString();
}

FString UU08InventoryWidget::GetDisplayedErrorText() const
{
    return ErrorBannerLabel ? ErrorBannerLabel->GetText().ToString() : FString();
}

void UU08InventoryWidget::RefreshUI()
{
    if (!HeaderLabel) return;

    const AU01PlayerController* PC = Cast<AU01PlayerController>(GetOwningPlayer());
    const AU01Character* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    const UU08PlayerProgressComponent* Prog = Pawn ? Pawn->Progress.Get() : nullptr;

    if (!Prog)
    {
        HeaderLabel->SetText(FText::FromString(TEXT("U08 — HANH TRANG & KHO [Chua ket noi nhan vat]")));
        for (auto& R : RowContainers) if (R) R->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    const auto& Sum = Prog->GetSummary();
    LastObservedStateVersion = Sum.StateVersion;
    LastObservedErrorSeq = Prog->GetLastErrorBanner().Sequence;
    LastObservedItemCount = Prog->GetItems().Num();
    LastObservedMaxHP = Sum.EffectiveMaxHP;
    LastObservedProf = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Profession : 0;
    LastObservedRule = Pawn->Combat ? Pawn->Combat->GetU06Loadout().RuleSet : 0;
    const int32 BagCnt = Prog->CountItemsInContainer(TEXT("bag"));
    const int32 EqCnt = Prog->CountItemsInContainer(TEXT("equipped"));
    const int32 BankCnt = Prog->CountItemsInContainer(TEXT("bank"));
    const int32 OvfCnt = Prog->CountItemsInContainer(TEXT("reward_overflow"));

    const FString CharName = Pawn->U07Identity.bHasPersistenceIdentity ? Pawn->U07Identity.CharacterName : Pawn->GetName();
    HeaderLabel->SetText(FText::FromString(FString::Printf(
        TEXT("HANH TRANG & KHO [I] | %s | Lv.%d (XP %d/%d) | SP: %d | Vang: %lld"),
        *CharName, Sum.Level, Sum.XP, Sum.XpToNextLevel, Sum.SkillPointsUnspent, Sum.GoldBalance)));

    const EProfession Prof = Pawn->Combat ? static_cast<EProfession>(Pawn->Combat->GetU06Loadout().Profession) : EProfession::KiemVu;
    const ERuleSet Rule = Pawn->Combat ? static_cast<ERuleSet>(Pawn->Combat->GetU06Loadout().RuleSet) : ERuleSet::PvE;
    StatsLabel->SetText(FText::FromString(FString::Printf(
        TEXT("[%s | %s] HP: %d | Cong: x%.2f | Thu: %.0f | Chi mang: %.0f%% | Diem hoi sinh: %s%s"),
        Prof == EProfession::CoXa ? TEXT("CO XA") : TEXT("KIEM VU"),
        Rule == ERuleSet::PvP ? TEXT("PvP CHUAN HOA") : TEXT("PvE"),
        Sum.EffectiveMaxHP, Sum.EffectiveAttackFactor, Sum.EffectiveDefense, Sum.EffectiveCritChance * 100.,
        *Sum.RespawnDisplayName,
        Sum.IncompatibleEquippedCount > 0 ? TEXT(" | [CANH BAO: CO DO SAI NGHE DANG VO HIEU]") : TEXT(""))));

    if (TabBagBtnLabel) TabBagBtnLabel->SetText(FText::FromString(FString::Printf(TEXT("%sTUI DO (%d/80)"), ActiveTab == 0 ? TEXT(">> ") : TEXT(""), BagCnt)));
    if (TabEquipBtnLabel) TabEquipBtnLabel->SetText(FText::FromString(FString::Printf(TEXT("%sTRANG BI (%d/8)"), ActiveTab == 1 ? TEXT(">> ") : TEXT(""), EqCnt)));
    if (TabBankBtnLabel) TabBankBtnLabel->SetText(FText::FromString(FString::Printf(TEXT("%sRUONG KHO (%d/160)"), ActiveTab == 2 ? TEXT(">> ") : TEXT(""), BankCnt)));
    if (TabOverflowBtnLabel) TabOverflowBtnLabel->SetText(FText::FromString(FString::Printf(TEXT("%sKHO THUONG TRAN (%d)"), ActiveTab == 3 ? TEXT(">> ") : TEXT(""), OvfCnt)));

    const FString TargetContainer = ActiveTab == 0 ? TEXT("bag")
        : ActiveTab == 1 ? TEXT("equipped")
        : ActiveTab == 2 ? TEXT("bank")
        : TEXT("reward_overflow");

    if (TabHintLabel)
    {
        TabHintLabel->SetText(FText::FromString(
            ActiveTab == 0 ? TEXT("Tui do 80 o: Bam [Mac do] de mac trang bi hop nghe hoac [Cat Kho] de chuyen sang Ruong Kho 160 o.")
            : ActiveTab == 1 ? TEXT("Trang bi dang mac: Chi so chi co hieu luc trong PvE (0% vao PvP, 0% toc chay). Do sai nghe tu vo hieu.")
            : ActiveTab == 2 ? TEXT("Ruong Kho Thanh Pho (160 o): Bam [Rut ve tui] de lay do ra tui 80 o.")
            : TEXT("Kho Nhan Thuong Tran: Phan thuong khi tui day duoc luu o day (khong het han). Can trong it nhat 1 o tui de rut.")));
    }

    VisibleItems.Reset();
    for (const auto& It : Prog->GetItems())
    {
        if (It.Container == TargetContainer) VisibleItems.Add(It);
    }
    VisibleItems.Sort([](const FU07ItemInstance& A, const FU07ItemInstance& B)
    {
        if (A.bHasSlotIndex != B.bHasSlotIndex) return A.bHasSlotIndex;
        if (A.SlotIndex != B.SlotIndex) return A.SlotIndex < B.SlotIndex;
        return A.ItemInstanceId < B.ItemInstanceId;
    });

    for (int32 I = 0; I < MaxDisplayedRows; ++I)
    {
        const bool bShow = VisibleItems.IsValidIndex(I);
        if (RowContainers.IsValidIndex(I) && RowContainers[I])
            RowContainers[I]->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!bShow) continue;

        const FU07ItemInstance& It = VisibleItems[I];
        const FU08ItemDefinition* Def = FU08PvECatalog::Get().FindItem(It.ItemDefId);
        const FString Name = Def ? Def->DisplayName : It.ItemDefId;
        const FString Stats = Def ? FormatItemStatsBrief(*Def) : TEXT("");
        const bool bCompatible = !Def || Def->AllowsProfession(Prof);
        const bool bEquippable = Def && Def->EquipSlot >= 0;

        FString SlotPrefix;
        if (ActiveTab == 1 && It.bHasSlotIndex)
            SlotPrefix = FString::Printf(TEXT("[%s] "), EquipSlotDisplayName(It.SlotIndex));
        else if (It.bHasSlotIndex)
            SlotPrefix = FString::Printf(TEXT("[O %d] "), It.SlotIndex + 1);
        else
            SlotPrefix = TEXT("[TRAN] ");

        RowLabels[I]->SetText(FText::FromString(FString::Printf(TEXT("%s%s x%d  |  %s%s"),
            *SlotPrefix, *Name, It.Quantity, *Stats,
            (bEquippable && !bCompatible) ? TEXT("  [SAI NGHE]") : TEXT(""))));

        if (ActiveTab == 0)
        {
            RowPrimaryBtns[I]->SetVisibility(bEquippable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
            RowPrimaryLabels[I]->SetText(FText::FromString(TEXT("Mac do")));
            RowSecondaryBtns[I]->SetVisibility(ESlateVisibility::Visible);
            RowSecondaryLabels[I]->SetText(FText::FromString(TEXT("Cat Kho")));
        }
        else if (ActiveTab == 1)
        {
            RowPrimaryBtns[I]->SetVisibility(ESlateVisibility::Visible);
            RowPrimaryLabels[I]->SetText(FText::FromString(TEXT("Thao ve tui")));
            RowSecondaryBtns[I]->SetVisibility(ESlateVisibility::Collapsed);
        }
        else if (ActiveTab == 2)
        {
            RowPrimaryBtns[I]->SetVisibility(ESlateVisibility::Visible);
            RowPrimaryLabels[I]->SetText(FText::FromString(TEXT("Rut ve tui")));
            RowSecondaryBtns[I]->SetVisibility(ESlateVisibility::Collapsed);
        }
        else
        {
            RowPrimaryBtns[I]->SetVisibility(ESlateVisibility::Visible);
            RowPrimaryLabels[I]->SetText(FText::FromString(TEXT("Nhan ve tui")));
            RowSecondaryBtns[I]->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    if (ErrorBannerLabel)
    {
        const auto& Banner = Prog->GetLastErrorBanner();
        if (Banner.Sequence > 0 && !Banner.Message.IsEmpty())
        {
            ErrorBannerLabel->SetText(FText::FromString(Banner.Message));
            const EErrorSeverity Sev = static_cast<EErrorSeverity>(Banner.Severity);
            ErrorBannerLabel->SetColorAndOpacity(FSlateColor(
                Sev == EErrorSeverity::Info ? FLinearColor(0.55f, 1.f, 0.72f)
                : Sev == EErrorSeverity::Warning ? FLinearColor(1.f, 0.88f, 0.42f)
                : FLinearColor(1.f, 0.45f, 0.38f)));
        }
        else
        {
            ErrorBannerLabel->SetText(FText::FromString(TEXT("[SAN SANG] Moi thao tac kho/trang bi deu duoc xac nhan boi may chu.")));
            ErrorBannerLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.70f, 0.82f, 0.92f)));
        }
    }
}

void UU08InventoryWidget::HandlePrimaryAction(int32 RowIndex)
{
    if (!VisibleItems.IsValidIndex(RowIndex)) return;
    auto* PC = Cast<AU01PlayerController>(GetOwningPlayer());
    auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    if (!Pawn || !Pawn->Progress) return;

    const FU07ItemInstance& It = VisibleItems[RowIndex];
    if (ActiveTab == 0)
    {
        const FU08ItemDefinition* Def = FU08PvECatalog::Get().FindItem(It.ItemDefId);
        if (!Def || Def->EquipSlot < 0) return;
        int32 TargetSlot = Def->EquipSlot;
        if (TargetSlot == 6)
        {
            const bool bSlot6Used = Pawn->Progress->GetItems().ContainsByPredicate([](const FU07ItemInstance& X) {
                return X.Container == TEXT("equipped") && X.bHasSlotIndex && X.SlotIndex == 6;
            });
            const bool bSlot7Used = Pawn->Progress->GetItems().ContainsByPredicate([](const FU07ItemInstance& X) {
                return X.Container == TEXT("equipped") && X.bHasSlotIndex && X.SlotIndex == 7;
            });
            if (bSlot6Used && !bSlot7Used) TargetSlot = 7;
        }
        Pawn->Progress->RequestEquipItem(It.ItemInstanceId, TargetSlot);
    }
    else if (ActiveTab == 1 || ActiveTab == 2)
    {
        Pawn->Progress->RequestMoveItem(It.ItemInstanceId, TEXT("bag"), -1);
    }
    else if (ActiveTab == 3)
    {
        Pawn->Progress->RequestClaimOverflowItem(It.ItemInstanceId);
    }
    RefreshUI();
}

void UU08InventoryWidget::HandleSecondaryAction(int32 RowIndex)
{
    if (ActiveTab != 0 || !VisibleItems.IsValidIndex(RowIndex)) return;
    auto* PC = Cast<AU01PlayerController>(GetOwningPlayer());
    auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    if (!Pawn || !Pawn->Progress) return;

    Pawn->Progress->RequestMoveItem(VisibleItems[RowIndex].ItemInstanceId, TEXT("bank"), -1);
    RefreshUI();
}

void UU08InventoryWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer());
    const auto* Pawn = PC ? Cast<AU01Character>(PC->GetPawn()) : nullptr;
    const auto* Prog = Pawn ? Pawn->Progress.Get() : nullptr;
    if (!Prog) return;

    const auto& Sum = Prog->GetSummary();
    const uint8 CurProf = Pawn->Combat ? Pawn->Combat->GetU06Loadout().Profession : 0;
    const uint8 CurRule = Pawn->Combat ? Pawn->Combat->GetU06Loadout().RuleSet : 0;
    if (Sum.StateVersion != LastObservedStateVersion
        || Prog->GetLastErrorBanner().Sequence != LastObservedErrorSeq
        || Prog->GetItems().Num() != LastObservedItemCount
        || Sum.EffectiveMaxHP != LastObservedMaxHP
        || CurProf != LastObservedProf
        || CurRule != LastObservedRule)
    {
        RefreshUI();
    }
}

FReply UU08InventoryWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::I)
        {
            PC->CloseInventoryScreen();
            return FReply::Handled();
        }
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void UU08InventoryWidget::CloseClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer())) PC->CloseInventoryScreen();
}
void UU08InventoryWidget::TabBagClicked()      { SelectTab(0); }
void UU08InventoryWidget::TabEquipClicked()    { SelectTab(1); }
void UU08InventoryWidget::TabBankClicked()     { SelectTab(2); }
void UU08InventoryWidget::TabOverflowClicked() { SelectTab(3); }
