#include "U06SkillScreenWidget.h"
#include "U06TooltipFormatter.h"
#include "U06KiemVuCatalog.h"
#include "U06CoXaCatalog.h"
#include "U06SparringArena.h"
#include "U01/U01Character.h"
#include "U01/U01PlayerController.h"
#include "U02/U02CombatComponent.h"
#include "U08/U08PlayerProgressComponent.h"
#include "U08/U08PvETypes.h"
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
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

using namespace AnimeMMORPG::U06;

TSharedRef<SWidget> UU06SkillScreenWidget::RebuildWidget()
{
    SetIsFocusable(true);
    if (WidgetTree->RootWidget)
    {
        RefreshUI();
        return Super::RebuildWidget();
    }

    auto MakeLabel = [this](const TCHAR* Text, int32 Size = 13, FLinearColor Color = FLinearColor::White)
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

    auto MakeButton = [this, &MakeLabel](const TCHAR* Text, UTextBlock** OutLabel = nullptr, int32 Size = 12)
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
    Frame->SetWidthOverride(1120.f);
    Frame->SetHeightOverride(660.f);
    RootBorder->SetContent(Frame);

    UVerticalBox* MainCol = WidgetTree->ConstructWidget<UVerticalBox>();
    Frame->SetContent(MainCol);

    // Header Row
    UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    MainCol->AddChildToVerticalBox(HeaderRow)->SetPadding(FMargin(0, 0, 0, 6));
    HeaderStatus = MakeLabel(TEXT("U06 — NGHỀ, BIẾN THỨC & BỘ KỸ NĂNG [K để đóng]"), 16, FLinearColor(0.85f, 0.95f, 1.f));
    HeaderRow->AddChildToHorizontalBox(HeaderStatus)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UButton* CloseBtn = MakeButton(TEXT("Đóng [K]"), nullptr, 12);
    CloseBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::CloseClicked);
    HeaderRow->AddChildToHorizontalBox(CloseBtn)->SetPadding(FMargin(8, 0, 0, 0));

    SafeZoneStatus = MakeLabel(TEXT(""), 12, FLinearColor(0.75f, 1.f, 0.75f));
    MainCol->AddChildToVerticalBox(SafeZoneStatus)->SetPadding(FMargin(0, 0, 0, 6));

    // Profession & Spec selectors
    UHorizontalBox* ProfRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    MainCol->AddChildToVerticalBox(ProfRow)->SetPadding(FMargin(0, 0, 0, 4));
    ProfKiemVuBtn = MakeButton(TEXT("Nghề 1: Kiếm Vũ (Đỡ & Parry)"), nullptr, 12);
    ProfKiemVuBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::ProfKiemVuClicked);
    ProfRow->AddChildToHorizontalBox(ProfKiemVuBtn)->SetPadding(FMargin(0, 0, 8, 0));
    ProfCoXaBtn = MakeButton(TEXT("Nghề 2: Cơ Xạ (Đạn 3D & Bẫy · 0 Đỡ / 0 Parry)"), nullptr, 12);
    ProfCoXaBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::ProfCoXaClicked);
    ProfRow->AddChildToHorizontalBox(ProfCoXaBtn)->SetPadding(FMargin(0, 0, 16, 0));

    SpecBaseBtn = MakeButton(TEXT("Gốc (Base)"), nullptr, 12);
    SpecBaseBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SpecBaseClicked);
    ProfRow->AddChildToHorizontalBox(SpecBaseBtn)->SetPadding(FMargin(0, 0, 6, 0));
    SpecABtn = MakeButton(TEXT("Biến Thức A"), nullptr, 12);
    SpecABtnLabel = Cast<UTextBlock>(SpecABtn->GetContent());
    SpecABtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SpecAClicked);
    ProfRow->AddChildToHorizontalBox(SpecABtn)->SetPadding(FMargin(0, 0, 6, 0));
    SpecBBtn = MakeButton(TEXT("Biến Thức B"), nullptr, 12);
    SpecBBtnLabel = Cast<UTextBlock>(SpecBBtn->GetContent());
    SpecBBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SpecBClicked);
    ProfRow->AddChildToHorizontalBox(SpecBBtn);

    SpecTradeoffLabel = MakeLabel(TEXT(""), 12, FLinearColor(1.f, 0.92f, 0.65f));
    MainCol->AddChildToVerticalBox(SpecTradeoffLabel)->SetPadding(FMargin(0, 2, 0, 8));

    // Three-column body: Left = 10-skill pool, Middle = 8 active slots + apply, Right = Authority Tooltip
    UHorizontalBox* BodyRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    auto* BodySlot = MainCol->AddChildToVerticalBox(BodyRow);
    BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    // Column 1: Pool (10 skills + Basic Attack inspect)
    UVerticalBox* PoolCol = WidgetTree->ConstructWidget<UVerticalBox>();
    UScrollBox* PoolScroll = WidgetTree->ConstructWidget<UScrollBox>();
    PoolScroll->AddChild(PoolCol);
    USizeBox* PoolBox = WidgetTree->ConstructWidget<USizeBox>();
    PoolBox->SetWidthOverride(330.f);
    PoolBox->SetContent(PoolScroll);
    BodyRow->AddChildToHorizontalBox(PoolBox)->SetPadding(FMargin(0, 0, 10, 0));

    PoolCol->AddChildToVerticalBox(MakeLabel(TEXT("10 Kỹ năng khả dụng (bấm để xem & gán vào ô đang chọn):"), 12, FLinearColor(0.8f, 0.9f, 1.f)))->SetPadding(FMargin(0, 0, 0, 4));
    UButton* BasicBtn = MakeButton(TEXT("[LMB] Xem thông số đánh thường"), nullptr, 11);
    BasicAttackBtnLabel = Cast<UTextBlock>(BasicBtn->GetContent());
    BasicBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::InspectBasicClicked);
    PoolCol->AddChildToVerticalBox(BasicBtn)->SetPadding(FMargin(0, 0, 0, 4));

    PoolButtons.Reset();
    PoolLabels.Reset();
    for (int32 I = 0; I < 10; ++I)
    {
        UTextBlock* L = nullptr;
        UButton* B = MakeButton(TEXT("Skill"), &L, 11);
        PoolButtons.Add(B);
        PoolLabels.Add(L);
        PoolCol->AddChildToVerticalBox(B)->SetPadding(FMargin(0, 2, 0, 2));
        switch (I)
        {
        case 0: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool0Clicked); break;
        case 1: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool1Clicked); break;
        case 2: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool2Clicked); break;
        case 3: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool3Clicked); break;
        case 4: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool4Clicked); break;
        case 5: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool5Clicked); break;
        case 6: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool6Clicked); break;
        case 7: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool7Clicked); break;
        case 8: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool8Clicked); break;
        case 9: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Pool9Clicked); break;
        }
    }

    // Column 2: 8 Active Slots + Apply + Sparring Controls
    UVerticalBox* SlotCol = WidgetTree->ConstructWidget<UVerticalBox>();
    UScrollBox* SlotScroll = WidgetTree->ConstructWidget<UScrollBox>();
    SlotScroll->AddChild(SlotCol);
    USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>();
    SlotBox->SetWidthOverride(300.f);
    SlotBox->SetContent(SlotScroll);
    BodyRow->AddChildToHorizontalBox(SlotBox)->SetPadding(FMargin(0, 0, 10, 0));

    SlotCol->AddChildToVerticalBox(MakeLabel(TEXT("8 Ô kỹ năng đang chọn (không trùng):"), 12, FLinearColor(0.8f, 0.9f, 1.f)))->SetPadding(FMargin(0, 0, 0, 4));
    SlotButtons.Reset();
    SlotLabels.Reset();
    for (int32 I = 0; I < 8; ++I)
    {
        UTextBlock* L = nullptr;
        UButton* B = MakeButton(TEXT("Slot"), &L, 11);
        SlotButtons.Add(B);
        SlotLabels.Add(L);
        SlotCol->AddChildToVerticalBox(B)->SetPadding(FMargin(0, 2, 0, 2));
        switch (I)
        {
        case 0: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot0Clicked); break;
        case 1: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot1Clicked); break;
        case 2: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot2Clicked); break;
        case 3: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot3Clicked); break;
        case 4: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot4Clicked); break;
        case 5: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot5Clicked); break;
        case 6: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot6Clicked); break;
        case 7: B->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::Slot7Clicked); break;
        }
    }

    UButton* DefaultsBtn = MakeButton(TEXT("Mặc định theo Biến Thức"), nullptr, 11);
    DefaultsBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::DefaultsClicked);
    SlotCol->AddChildToVerticalBox(DefaultsBtn)->SetPadding(FMargin(0, 8, 0, 4));

    UButton* ApplyBtn = MakeButton(TEXT(">> ÁP DỤNG (GỬI SERVER) <<"), nullptr, 12);
    ApplyBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::ApplyBuildClicked);
    SlotCol->AddChildToVerticalBox(ApplyBtn)->SetPadding(FMargin(0, 2, 0, 8));

    // Sparring controls (only visible when AU06SparringArena exists)
    UVerticalBox* SparBox = WidgetTree->ConstructWidget<UVerticalBox>();
    SparringPanel = SparBox;
    SlotCol->AddChildToVerticalBox(SparBox)->SetPadding(FMargin(0, 6, 0, 0));
    SparringStatusLabel = MakeLabel(TEXT("Luyện đấu 1v1:"), 11, FLinearColor(0.75f, 0.95f, 1.f));
    SparBox->AddChildToVerticalBox(SparringStatusLabel)->SetPadding(FMargin(0, 0, 0, 4));
    UButton* ToggleRuleBtn = MakeButton(TEXT("Đổi Ruleset PvE <-> PvP"), nullptr, 11);
    ToggleRuleBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SparringToggleRuleSetClicked);
    SparBox->AddChildToVerticalBox(ToggleRuleBtn)->SetPadding(FMargin(0, 2, 0, 2));
    UButton* StartRoundBtn = MakeButton(TEXT("Bắt đầu hiệp 1v1"), nullptr, 11);
    StartRoundBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SparringStartRoundClicked);
    SparBox->AddChildToVerticalBox(StartRoundBtn)->SetPadding(FMargin(0, 2, 0, 2));
    UButton* StagingBtn = MakeButton(TEXT("Về Khu An Toàn (Staging)"), nullptr, 11);
    StagingBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::SparringStagingClicked);
    SparBox->AddChildToVerticalBox(StagingBtn)->SetPadding(FMargin(0, 2, 0, 2));

    // U08.03 Skill Rank Upgrade (1->3) & Safe Zone Free Respec strip (auto-hidden when not hydrated)
    UVerticalBox* U08Box = WidgetTree->ConstructWidget<UVerticalBox>();
    U08UpgradePanel = U08Box;
    SlotCol->AddChildToVerticalBox(U08Box)->SetPadding(FMargin(0, 8, 0, 0));
    U08SkillRankLabel = MakeLabel(TEXT("Nâng bậc PvE (1-3):"), 11, FLinearColor(0.70f, 1.f, 0.80f));
    U08Box->AddChildToVerticalBox(U08SkillRankLabel)->SetPadding(FMargin(0, 0, 0, 4));
    U08UpgradeBtn = MakeButton(TEXT("Nâng bậc kỹ năng đang xem (+1 · tốn 1 SP)"), nullptr, 11);
    U08UpgradeBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::U08UpgradeSkillClicked);
    U08Box->AddChildToVerticalBox(U08UpgradeBtn)->SetPadding(FMargin(0, 2, 0, 2));
    U08RespecBtn = MakeButton(TEXT("Phân lại điểm miễn phí (Khu An Toàn)"), nullptr, 11);
    U08RespecBtn->OnClicked.AddDynamic(this, &UU06SkillScreenWidget::U08RespecSkillsClicked);
    U08Box->AddChildToVerticalBox(U08RespecBtn)->SetPadding(FMargin(0, 2, 0, 2));

    // Column 3: Authority Tooltip panel
    UBorder* TipBorder = WidgetTree->ConstructWidget<UBorder>();
    TipBorder->SetBrushColor(FLinearColor(0.05f, 0.07f, 0.11f, 0.95f));
    TipBorder->SetPadding(FMargin(12.f));
    auto* TipSlot = BodyRow->AddChildToHorizontalBox(TipBorder);
    TipSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UScrollBox* TipScroll = WidgetTree->ConstructWidget<UScrollBox>();
    TipBorder->SetContent(TipScroll);
    TooltipBody = MakeLabel(TEXT("Chọn kỹ năng để xem Tooltip authority..."), 12, FLinearColor(0.95f, 0.97f, 1.f));
    TipScroll->AddChild(TooltipBody);

    // Footer server notice
    ServerNoticeLabel = MakeLabel(TEXT(""), 12, FLinearColor(1.f, 0.85f, 0.55f));
    MainCol->AddChildToVerticalBox(ServerNoticeLabel)->SetPadding(FMargin(0, 8, 0, 0));

    SyncFromPawnLoadout();
    return Super::RebuildWidget();
}

void UU06SkillScreenWidget::SyncFromPawnLoadout()
{
    LocalHint.Empty();
    if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (const auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Combat)
        {
            const auto& L = P->Combat->GetU06Loadout();
            DraftProfession = static_cast<EProfession>(L.Profession);
            DraftSpec = static_cast<ESpecTag>(L.Spec);
            DraftSlots = L.SlotCodes;
        }
    }
    RefreshDraftPool(DraftSlots.Num() != FLoadoutState::SlotCount);
    RefreshUI();
}

ERuleSet UU06SkillScreenWidget::CurrentRuleSet() const
{
    if (const auto* Arena = AU06SparringArena::GetActive(GetWorld()))
        return static_cast<ERuleSet>(Arena->GetSnapshot().RuleSet);
    if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
        if (const auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Combat)
            return static_cast<ERuleSet>(P->Combat->GetU06Loadout().RuleSet);
    return ERuleSet::PvE;
}

FString UU06SkillScreenWidget::SlotKeyDisplay(int32 SlotIndex) const
{
    if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (SlotIndex == 0) return PC->GetPreferences().Keys[AnimeMMORPG::U01::SkillQ].GetDisplayName().ToString();
        if (SlotIndex == 1) return PC->GetPreferences().Keys[AnimeMMORPG::U01::SkillE].GetDisplayName().ToString();
        const int32 ExtIdx = SlotIndex - 2;
        if (PC->GetExtendedPreferences().Keys.IsValidIndex(ExtIdx))
            return PC->GetExtendedPreferences().Keys[ExtIdx].GetDisplayName().ToString();
    }
    static const TCHAR* Fallback[8] = { TEXT("Q"), TEXT("E"), TEXT("R"), TEXT("F"), TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4") };
    return (SlotIndex >= 0 && SlotIndex < 8) ? Fallback[SlotIndex] : TEXT("?");
}

void UU06SkillScreenWidget::RefreshDraftPool(bool bResetSlotsToDefault)
{
    const FSkillRegistry& Reg = FSkillTooltipFormatter::SharedCatalog();
    PoolSkills = Reg.AllowedPool(DraftProfession, DraftSpec);

    auto DefaultIds = [&]()
    {
        return (DraftProfession == EProfession::CoXa) ? DefaultCoXaSlots(DraftSpec) : DefaultKiemVuSlots(DraftSpec);
    };

    if (bResetSlotsToDefault || DraftSlots.Num() != FLoadoutState::SlotCount)
    {
        DraftSlots.Reset();
        for (const FSkillId& Id : DefaultIds()) DraftSlots.Add(Id.Code);
    }
    else
    {
        // Repair any draft slot not belonging to current (DraftProfession, DraftSpec) pool.
        TSet<uint32> Allowed;
        for (const FSkillId& Id : PoolSkills) Allowed.Add(Id.Code);
        TSet<uint32> Used;
        for (int32 I = 0; I < DraftSlots.Num(); ++I)
        {
            if (!Allowed.Contains(DraftSlots[I]) || Used.Contains(DraftSlots[I])) DraftSlots[I] = 0;
            else Used.Add(DraftSlots[I]);
        }
        for (int32 I = 0; I < DraftSlots.Num(); ++I)
        {
            if (DraftSlots[I] != 0) continue;
            for (const FSkillId& Id : PoolSkills)
            {
                if (!Used.Contains(Id.Code)) { DraftSlots[I] = Id.Code; Used.Add(Id.Code); break; }
            }
        }
    }

    if (InspectedSkillCode == 0 || (!Reg.FindByCode(InspectedSkillCode)))
        InspectedSkillCode = DraftSlots.IsValidIndex(SelectedSlotIndex) ? DraftSlots[SelectedSlotIndex] : (PoolSkills.Num() ? PoolSkills[0].Code : 0);
}

FString UU06SkillScreenWidget::GetSelectedTooltipText() const
{
    const FSkillRegistry& Reg = FSkillTooltipFormatter::SharedCatalog();
    const FSkillDefinition* Def = Reg.FindByCode(InspectedSkillCode);
    if (!Def && DraftSlots.IsValidIndex(SelectedSlotIndex)) Def = Reg.FindByCode(DraftSlots[SelectedSlotIndex]);
    if (!Def) return TEXT("Chưa chọn kỹ năng.");
    const FSkillTooltipData Data = FSkillTooltipFormatter::Build(*Def, CurrentRuleSet(), &Reg);
    return FSkillTooltipFormatter::FormatPlainText(Data);
}

FString UU06SkillScreenWidget::GetU08SkillRankStatusText() const
{
    return U08SkillRankLabel ? U08SkillRankLabel->GetText().ToString() : FString();
}

void UU06SkillScreenWidget::RefreshUI()
{
    if (!HeaderStatus) return;
    const FSkillRegistry& Reg = FSkillTooltipFormatter::SharedCatalog();
    const ERuleSet Rule = CurrentRuleSet();
    const TCHAR* RuleStr = (Rule == ERuleSet::PvP) ? TEXT("PvP") : TEXT("PvE");

    HeaderStatus->SetText(FText::FromString(FString::Printf(
        TEXT("U06 — NGHỀ & BỘ KỸ NĂNG [K] | Ruleset: %s | Đang soạn: %s — %s"),
        RuleStr, *FSkillTooltipFormatter::ProfessionDisplayName(DraftProfession),
        *FSkillTooltipFormatter::SpecDisplayName(DraftProfession, DraftSpec))));

    if (SpecABtnLabel) SpecABtnLabel->SetText(FText::FromString(FSkillTooltipFormatter::SpecDisplayName(DraftProfession, ESpecTag::SpecA)));
    if (SpecBBtnLabel) SpecBBtnLabel->SetText(FText::FromString(FSkillTooltipFormatter::SpecDisplayName(DraftProfession, ESpecTag::SpecB)));
    if (BasicAttackBtnLabel)
    {
        BasicAttackBtnLabel->SetText(FText::FromString(DraftProfession == EProfession::CoXa
            ? TEXT("[LMB] Xem thông số: Bắn Thường (3D · 1 đạn · 8/băng)")
            : TEXT("[LMB] Kiếm Vũ: Chuỗi 3 đòn cận chiến + [RMB] Đỡ & Parry")));
    }
    if (SpecTradeoffLabel)
        SpecTradeoffLabel->SetText(FText::FromString(FSkillTooltipFormatter::SpecTradeoffSummary(DraftProfession, DraftSpec, Reg)));

    // Safe Zone & OutOfCombat status from authoritative replicated loadout
    if (const auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (const auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Combat)
        {
            const auto& L = P->Combat->GetU06Loadout();
            const auto* GS = GetWorld()->GetGameState();
            const double Now = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
            const double CombatWait = FMath::Max(0., L.OutOfCombatReadyAt - Now);
            FString ZoneLine;
            if (L.bInActiveMatch) ZoneLine = TEXT("TRẠNG THÁI: ĐANG TRONG HIỆP ĐẤU — Đổi nghề bị khóa cho đến khi kết thúc hiệp.");
            else if (!L.bInSafeZone) ZoneLine = TEXT("TRẠNG THÁI: NGOÀI KHU AN TOÀN — Hãy lùi về khung [KHU AN TOAN] phía sau (-12m) hoặc mở Escape -> Open regression stations.");
            else if (CombatWait > 0.) ZoneLine = FString::Printf(TEXT("TRẠNG THÁI: KHU AN TOÀN · Chờ hết giao tranh %.1fs nữa mới được đổi."), CombatWait);
            else ZoneLine = TEXT("TRẠNG THÁI: KHU AN TOÀN · Ngoài chiến đấu — SẴN SÀNG ÁP DỤNG ĐỔI NGHỀ / BIẾN THỨC / 8 Ô.");
            SafeZoneStatus->SetText(FText::FromString(ZoneLine));
            SafeZoneStatus->SetColorAndOpacity(FSlateColor((!L.bInActiveMatch && L.bInSafeZone && CombatWait <= 0.)
                ? FLinearColor(0.55f, 1.f, 0.65f) : FLinearColor(1.f, 0.72f, 0.40f)));

            if (ServerNoticeLabel)
            {
                const bool bWaitingRpc = LocalHint.StartsWith(TEXT("Đang gửi"));
                if (!LocalHint.IsEmpty() && !bWaitingRpc)
                {
                    ServerNoticeLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.90f, 0.55f)));
                    ServerNoticeLabel->SetText(FText::FromString(LocalHint));
                }
                else if (L.LastNotice == TEXT("OK"))
                {
                    LocalHint.Empty();
                    ServerNoticeLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 1.f, 0.55f)));
                    ServerNoticeLabel->SetText(FText::FromString(FString::Printf(
                        TEXT("ĐỔI THÀNH CÔNG: %s — %s (nhấn K để đóng và sử dụng ngay!)"),
                        *FSkillTooltipFormatter::ProfessionDisplayName(static_cast<EProfession>(L.Profession)),
                        *FSkillTooltipFormatter::SpecDisplayName(static_cast<EProfession>(L.Profession), static_cast<ESpecTag>(L.Spec)))));
                }
                else if (!L.LastNotice.IsEmpty())
                {
                    LocalHint.Empty();
                    ServerNoticeLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f)));
                    ServerNoticeLabel->SetText(FText::FromString(FString::Printf(TEXT("SERVER TỪ CHỐI: %s"), *L.LastNotice)));
                }
                else
                {
                    ServerNoticeLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.55f)));
                    ServerNoticeLabel->SetText(FText::FromString(LocalHint));
                }
            }
        }
    }

    // Pool buttons
    const AU01PlayerController* OwnerPC = Cast<AU01PlayerController>(GetOwningPlayer());
    const AU01Character* OwnerPawn = OwnerPC ? Cast<AU01Character>(OwnerPC->GetPawn()) : nullptr;
    const UU08PlayerProgressComponent* OwnerProg = (OwnerPawn && OwnerPawn->Progress && OwnerPawn->Progress->GetSummary().bHydrated)
        ? OwnerPawn->Progress.Get() : nullptr;

    for (int32 I = 0; I < PoolButtons.Num(); ++I)
    {
        const bool bValid = PoolSkills.IsValidIndex(I);
        PoolButtons[I]->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!bValid) continue;
        const uint32 Code = PoolSkills[I].Code;
        const FSkillDefinition* Def = Reg.FindByCode(Code);
        const int32 EquippedSlot = DraftSlots.IndexOfByKey(Code);
        const FString SlotBadge = EquippedSlot != INDEX_NONE
            ? FString::Printf(TEXT("[%s] "), *SlotKeyDisplay(EquippedSlot))
            : TEXT("[Dự bị] ");
        const FString RankBadge = OwnerProg
            ? FString::Printf(TEXT("[B%d] "), OwnerProg->GetSkillRankForCode(static_cast<int32>(Code)))
            : TEXT("");
        const FString SpecMark = (Def && Def->Spec != ESpecTag::Base) ? TEXT("* ") : TEXT("");
        PoolLabels[I]->SetText(FText::FromString(FString::Printf(TEXT("%s%s%s%s (En %.0f%s · CD %.1fs)"),
            *SlotBadge, *RankBadge, *SpecMark, Def ? *Def->DisplayName : *PoolSkills[I].Name.ToString(),
            Def ? Def->EnergyCost : 0.,
            (Def && Def->AmmoCost > 0) ? *FString::Printf(TEXT(" · %d đạn"), Def->AmmoCost) : TEXT(""),
            Def ? Def->ResolveForRuleSet(Rule).Cooldown : 0.)));
    }

    // Active 8 slots
    for (int32 I = 0; I < SlotButtons.Num(); ++I)
    {
        const uint32 Code = DraftSlots.IsValidIndex(I) ? DraftSlots[I] : 0;
        const FSkillDefinition* Def = Reg.FindByCode(Code);
        const TCHAR* SlotMarker = (I == SelectedSlotIndex) ? TEXT(">> ") : TEXT("   ");
        const FString RankSuffix = (OwnerProg && Code != 0)
            ? FString::Printf(TEXT(" [Bậc %d/3]"), OwnerProg->GetSkillRankForCode(static_cast<int32>(Code)))
            : TEXT("");
        SlotLabels[I]->SetText(FText::FromString(FString::Printf(TEXT("%sÔ %d [%s]: %s%s"),
            SlotMarker, I + 1, *SlotKeyDisplay(I), Def ? *Def->DisplayName : TEXT("(Trống)"), *RankSuffix)));
    }

    // U08.03 Skill Upgrade & Free Respec panel
    if (U08UpgradePanel)
    {
        if (OwnerProg)
        {
            U08UpgradePanel->SetVisibility(ESlateVisibility::Visible);
            const auto& Sum = OwnerProg->GetSummary();
            const uint32 TargetCode = InspectedSkillCode != 0 ? InspectedSkillCode : (DraftSlots.IsValidIndex(SelectedSlotIndex) ? DraftSlots[SelectedSlotIndex] : 0u);
            const int32 CurRank = TargetCode != 0 ? OwnerProg->GetSkillRankForCode(static_cast<int32>(TargetCode)) : 1;
            const int32 PvEBonusPct = (CurRank - 1) * 12;
            if (U08SkillRankLabel)
            {
                U08SkillRankLabel->SetText(FText::FromString(FString::Printf(
                    TEXT("U08 Cấp %d | Điểm kỹ năng (SP): %d\nKỹ năng đang xem: Bậc %d/3 (+%d%% PvE · 0%% vào PvP)"),
                    Sum.Level, Sum.SkillPointsUnspent, CurRank, PvEBonusPct)));
            }
            if (ServerNoticeLabel && OwnerProg->GetLastErrorBanner().Sequence > 0 && LocalHint.IsEmpty() && (!OwnerPawn->Combat || OwnerPawn->Combat->GetU06Loadout().LastNotice.IsEmpty()))
            {
                ServerNoticeLabel->SetText(FText::FromString(OwnerProg->GetLastErrorBanner().Message));
            }
        }
        else
        {
            U08UpgradePanel->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    // Sparring arena panel
    if (SparringPanel)
    {
        if (const auto* Arena = AU06SparringArena::GetActive(GetWorld()))
        {
            SparringPanel->SetVisibility(ESlateVisibility::Visible);
            const auto& S = Arena->GetSnapshot();
            const TCHAR* StateStr = S.State == 0 ? TEXT("Khu An Toàn") : S.State == 1 ? TEXT("Đang đấu") : TEXT("Kết thúc");
            SparringStatusLabel->SetText(FText::FromString(FString::Printf(
                TEXT("Luyện đấu 1v1 (Hiệp %u · %s · %s)"),
                S.RoundNumber, StateStr, S.RuleSet == 1 ? TEXT("PvP") : TEXT("PvE"))));
        }
        else
        {
            SparringPanel->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    if (TooltipBody) TooltipBody->SetText(FText::FromString(GetSelectedTooltipText()));
}

void UU06SkillScreenWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    RefreshUI();
}

FReply UU06SkillScreenWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        const FKey ToggleKey = PC->GetExtendedPreferences().Keys.IsValidIndex(AnimeMMORPG::U06::SkillScreen)
            ? PC->GetExtendedPreferences().Keys[AnimeMMORPG::U06::SkillScreen] : EKeys::K;
        if (Event.GetKey() == EKeys::Escape || Event.GetKey() == ToggleKey)
        {
            PC->CloseSkillScreen();
            return FReply::Handled();
        }
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void UU06SkillScreenWidget::SelectPoolIndex(int32 PoolIndex)
{
    if (!PoolSkills.IsValidIndex(PoolIndex)) return;
    const uint32 Code = PoolSkills[PoolIndex].Code;
    InspectedSkillCode = Code;
    if (DraftSlots.IsValidIndex(SelectedSlotIndex))
    {
        const int32 Existing = DraftSlots.IndexOfByKey(Code);
        if (Existing != INDEX_NONE && Existing != SelectedSlotIndex)
            Swap(DraftSlots[Existing], DraftSlots[SelectedSlotIndex]);
        else
            DraftSlots[SelectedSlotIndex] = Code;
        LocalHint = FString::Printf(TEXT("Đã xếp vào Ô %d [%s]. Bấm 'ÁP DỤNG' để gửi máy chủ."), SelectedSlotIndex + 1, *SlotKeyDisplay(SelectedSlotIndex));
    }
    RefreshUI();
}

void UU06SkillScreenWidget::SelectSlotIndex(int32 SlotIndex)
{
    if (SlotIndex < 0 || SlotIndex >= 8) return;
    SelectedSlotIndex = SlotIndex;
    if (DraftSlots.IsValidIndex(SlotIndex) && DraftSlots[SlotIndex] != 0)
        InspectedSkillCode = DraftSlots[SlotIndex];
    LocalHint = FString::Printf(TEXT("Đang chọn Ô %d [%s] — bấm kỹ năng bên trái để gán/hoán đổi."), SlotIndex + 1, *SlotKeyDisplay(SlotIndex));
    RefreshUI();
}

void UU06SkillScreenWidget::ProfKiemVuClicked()
{
    if (DraftProfession != EProfession::KiemVu) { DraftProfession = EProfession::KiemVu; DraftSpec = ESpecTag::Base; InspectedSkillCode = 0; RefreshDraftPool(true); }
    LocalHint = TEXT("Đã chọn nháp: Kiếm Vũ. Bấm 'ÁP DỤNG' để gửi máy chủ.");
    RefreshUI();
}
void UU06SkillScreenWidget::ProfCoXaClicked()
{
    if (DraftProfession != EProfession::CoXa) { DraftProfession = EProfession::CoXa; DraftSpec = ESpecTag::Base; InspectedSkillCode = 0; RefreshDraftPool(true); }
    LocalHint = TEXT("Đã chọn nháp: Cơ Xạ (0 Đỡ / 0 Parry). Bấm 'ÁP DỤNG' để gửi máy chủ.");
    RefreshUI();
}
void UU06SkillScreenWidget::SpecBaseClicked() { DraftSpec = ESpecTag::Base; InspectedSkillCode = 0; RefreshDraftPool(true); RefreshUI(); }
void UU06SkillScreenWidget::SpecAClicked() { DraftSpec = ESpecTag::SpecA; InspectedSkillCode = 0; RefreshDraftPool(true); RefreshUI(); }
void UU06SkillScreenWidget::SpecBClicked() { DraftSpec = ESpecTag::SpecB; InspectedSkillCode = 0; RefreshDraftPool(true); RefreshUI(); }
void UU06SkillScreenWidget::InspectBasicClicked()
{
    if (DraftProfession == EProfession::CoXa) InspectedSkillCode = CoXaCode::BanThuong;
    else InspectedSkillCode = KiemVuCode::HuTram;
    RefreshUI();
}
void UU06SkillScreenWidget::Pool0Clicked() { SelectPoolIndex(0); }
void UU06SkillScreenWidget::Pool1Clicked() { SelectPoolIndex(1); }
void UU06SkillScreenWidget::Pool2Clicked() { SelectPoolIndex(2); }
void UU06SkillScreenWidget::Pool3Clicked() { SelectPoolIndex(3); }
void UU06SkillScreenWidget::Pool4Clicked() { SelectPoolIndex(4); }
void UU06SkillScreenWidget::Pool5Clicked() { SelectPoolIndex(5); }
void UU06SkillScreenWidget::Pool6Clicked() { SelectPoolIndex(6); }
void UU06SkillScreenWidget::Pool7Clicked() { SelectPoolIndex(7); }
void UU06SkillScreenWidget::Pool8Clicked() { SelectPoolIndex(8); }
void UU06SkillScreenWidget::Pool9Clicked() { SelectPoolIndex(9); }
void UU06SkillScreenWidget::Slot0Clicked() { SelectSlotIndex(0); }
void UU06SkillScreenWidget::Slot1Clicked() { SelectSlotIndex(1); }
void UU06SkillScreenWidget::Slot2Clicked() { SelectSlotIndex(2); }
void UU06SkillScreenWidget::Slot3Clicked() { SelectSlotIndex(3); }
void UU06SkillScreenWidget::Slot4Clicked() { SelectSlotIndex(4); }
void UU06SkillScreenWidget::Slot5Clicked() { SelectSlotIndex(5); }
void UU06SkillScreenWidget::Slot6Clicked() { SelectSlotIndex(6); }
void UU06SkillScreenWidget::Slot7Clicked() { SelectSlotIndex(7); }
void UU06SkillScreenWidget::DefaultsClicked() { RefreshDraftPool(true); LocalHint = TEXT("Đã nạp 8 ô mặc định của Biến Thức."); RefreshUI(); }
void UU06SkillScreenWidget::ApplyBuildClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Combat)
        {
            LocalHint = TEXT("Đang gửi yêu cầu đổi bộ kỹ năng lên máy chủ...");
            P->Combat->RequestBuildSwitch(DraftProfession, DraftSpec, DraftSlots);
            if (P->HasAuthority()) LocalHint.Empty();
        }
    }
    RefreshUI();
}
void UU06SkillScreenWidget::CloseClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer())) PC->CloseSkillScreen();
}
void UU06SkillScreenWidget::SparringToggleRuleSetClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        const ERuleSet Next = (CurrentRuleSet() == ERuleSet::PvP) ? ERuleSet::PvE : ERuleSet::PvP;
        PC->ServerSparringAction(0, uint8(Next));
    }
}
void UU06SkillScreenWidget::SparringStartRoundClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        PC->ServerSparringAction(1, 0);
        PC->CloseSkillScreen();
    }
}
void UU06SkillScreenWidget::SparringStagingClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer())) PC->ServerSparringAction(2, 0);
}
void UU06SkillScreenWidget::TriggerUpgradeInspectedSkill() { U08UpgradeSkillClicked(); }
void UU06SkillScreenWidget::TriggerRespecSkills() { U08RespecSkillsClicked(); }
void UU06SkillScreenWidget::U08UpgradeSkillClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Progress)
        {
            const uint32 Code = InspectedSkillCode != 0 ? InspectedSkillCode : (DraftSlots.IsValidIndex(SelectedSlotIndex) ? DraftSlots[SelectedSlotIndex] : 0u);
            if (Code != 0)
            {
                LocalHint.Empty();
                P->Progress->RequestUpgradeSkill(static_cast<int32>(Code));
            }
        }
    }
    RefreshUI();
}
void UU06SkillScreenWidget::U08RespecSkillsClicked()
{
    if (auto* PC = Cast<AU01PlayerController>(GetOwningPlayer()))
    {
        if (auto* P = Cast<AU01Character>(PC->GetPawn()); P && P->Progress)
        {
            LocalHint.Empty();
            P->Progress->RequestRespecSkills();
        }
    }
    RefreshUI();
}
