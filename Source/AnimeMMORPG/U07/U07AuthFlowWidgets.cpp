#include "U07AuthFlowWidgets.h"
#include "U07BackendSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
const TCHAR* TintDisplayName(int32 TintId)
{
    static const TCHAR* Names[8] = {
        TEXT("Xanh Lam (0)"), TEXT("Đỏ Thẫm (1)"), TEXT("Ngọc Bích (2)"), TEXT("Vàng Hổ Phách (3)"),
        TEXT("Tím Thạch Anh (4)"), TEXT("Xanh Lục Lam (5)"), TEXT("Bạc Trắng (6)"), TEXT("Đen Tuyền (7)")
    };
    return Names[FMath::Clamp(TintId, 0, 7)];
}
}

UU07BackendSubsystem* UU07AuthFlowWidget::GetBackend() const
{
    if (const UWorld* W = GetWorld())
        if (const UGameInstance* GI = W->GetGameInstance())
            return GI->GetSubsystem<UU07BackendSubsystem>();
    return nullptr;
}

TSharedRef<SWidget> UU07AuthFlowWidget::RebuildWidget()
{
    SetIsFocusable(true);
    if (WidgetTree && WidgetTree->RootWidget)
        return Super::RebuildWidget();

    auto MakeLabel = [this](const TCHAR* Text, int32 Size = 15, FLinearColor Color = FLinearColor::White)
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

    auto MakeInput = [this](const TCHAR* Hint, bool bPassword = false)
    {
        UEditableTextBox* Box = WidgetTree->ConstructWidget<UEditableTextBox>();
        Box->SetHintText(FText::FromString(Hint));
        Box->SetIsPassword(bPassword);
        return Box;
    };

    auto MakeButton = [this, MakeLabel](const TCHAR* Text, int32 Size = 14)
    {
        UButton* Btn = WidgetTree->ConstructWidget<UButton>();
        Btn->SetContent(MakeLabel(Text, Size));
        return Btn;
    };

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.95f));
    Backdrop->SetPadding(FMargin(24.f));
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    Backdrop->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Backdrop;

    USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(880.f);
    Frame->SetMaxDesiredHeight(660.f);
    Backdrop->SetContent(Frame);

    UVerticalBox* Outer = WidgetTree->ConstructWidget<UVerticalBox>();
    Frame->SetContent(Outer);

    Outer->AddChildToVerticalBox(MakeLabel(
        TEXT("ANIMEMMORPG — CỔNG ĐĂNG NHẬP & NHÂN VẬT (U07 THỬ KÍN)"),
        20, FLinearColor(0.75f, 0.92f, 1.f)))->SetPadding(FMargin(4.f, 4.f, 4.f, 10.f));

    Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>();
    auto* PagesSlot = Outer->AddChildToVerticalBox(Pages);
    PagesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    // ---------------- Page 0: Login / Invite Register ----------------
    UScrollBox* AuthScroll = WidgetTree->ConstructWidget<UScrollBox>();
    UVerticalBox* AuthBox = WidgetTree->ConstructWidget<UVerticalBox>();
    AuthScroll->AddChild(AuthBox);
    Pages->AddChild(AuthScroll);

    AuthBox->AddChildToVerticalBox(MakeLabel(TEXT("Địa chỉ Backend U07 (ví dụ http://127.0.0.1:8787):"), 14))->SetPadding(FMargin(4.f));
    BackendUrlInput = MakeInput(TEXT("http://127.0.0.1:8787"));
    AuthBox->AddChildToVerticalBox(BackendUrlInput)->SetPadding(FMargin(4.f));

    AuthBox->AddChildToVerticalBox(MakeLabel(TEXT("Tên đăng nhập (3-24 ký tự):"), 14))->SetPadding(FMargin(4.f, 8.f, 4.f, 2.f));
    UsernameInput = MakeInput(TEXT("vd: tester_01"));
    AuthBox->AddChildToVerticalBox(UsernameInput)->SetPadding(FMargin(4.f));

    AuthBox->AddChildToVerticalBox(MakeLabel(TEXT("Mật khẩu (>= 8 ký tự, chỉ giữ token phiên trong RAM):"), 14))->SetPadding(FMargin(4.f, 8.f, 4.f, 2.f));
    PasswordInput = MakeInput(TEXT("********"), true);
    AuthBox->AddChildToVerticalBox(PasswordInput)->SetPadding(FMargin(4.f));

    AuthBox->AddChildToVerticalBox(MakeLabel(TEXT("Mã mời thử kín (chỉ cần khi Đăng ký tài khoản mới):"), 14))->SetPadding(FMargin(4.f, 8.f, 4.f, 2.f));
    InviteCodeInput = MakeInput(TEXT("INV-XXXX-XXXX-XXXX-XXXX"));
    AuthBox->AddChildToVerticalBox(InviteCodeInput)->SetPadding(FMargin(4.f));

    UHorizontalBox* AuthBtns = WidgetTree->ConstructWidget<UHorizontalBox>();
    AuthBox->AddChildToVerticalBox(AuthBtns)->SetPadding(FMargin(4.f, 14.f, 4.f, 6.f));

    UButton* LoginBtn = MakeButton(TEXT("ĐĂNG NHẬP"), 15);
    LoginBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::LoginClicked);
    AuthBtns->AddChildToHorizontalBox(LoginBtn)->SetPadding(FMargin(4.f));

    UButton* RegBtn = MakeButton(TEXT("ĐĂNG KÝ BẰNG MÃ MỜI"), 15);
    RegBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::RegisterClicked);
    AuthBtns->AddChildToHorizontalBox(RegBtn)->SetPadding(FMargin(4.f));

    UButton* CloseBtn = MakeButton(TEXT("Đóng (Về L_Boot Offline)"), 14);
    CloseBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CloseOfflineClicked);
    AuthBtns->AddChildToHorizontalBox(CloseBtn)->SetPadding(FMargin(16.f, 4.f, 4.f, 4.f));

    // ---------------- Page 1: Character Select & Create ----------------
    UScrollBox* CharScroll = WidgetTree->ConstructWidget<UScrollBox>();
    UVerticalBox* CharBox = WidgetTree->ConstructWidget<UVerticalBox>();
    CharScroll->AddChild(CharBox);
    Pages->AddChild(CharScroll);

    UHorizontalBox* TopBar = WidgetTree->ConstructWidget<UHorizontalBox>();
    CharBox->AddChildToVerticalBox(TopBar)->SetPadding(FMargin(4.f, 4.f, 4.f, 8.f));
    AccountHeaderLabel = MakeLabel(TEXT("Tài khoản: —"), 16, FLinearColor(0.82f, 0.96f, 0.85f));
    TopBar->AddChildToHorizontalBox(AccountHeaderLabel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    UButton* RefreshBtn = MakeButton(TEXT("Tải lại"), 13);
    RefreshBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::RefreshCharsClicked);
    TopBar->AddChildToHorizontalBox(RefreshBtn)->SetPadding(FMargin(4.f));

    UButton* LogoutBtn = MakeButton(TEXT("Đăng xuất"), 13);
    LogoutBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::LogoutClicked);
    TopBar->AddChildToHorizontalBox(LogoutBtn)->SetPadding(FMargin(4.f));

    CharBox->AddChildToVerticalBox(MakeLabel(TEXT("DANH SÁCH NHÂN VẬT (Tối đa 4 nhân vật · Khóa cứng 1 phiên/nhân vật):"), 15, FLinearColor(0.95f, 0.90f, 0.65f)))
        ->SetPadding(FMargin(4.f, 6.f, 4.f, 4.f));

    SlotSummaryLabels.Reset();
    SlotEnterButtons.Reset();
    SlotDeleteButtons.Reset();
    for (int32 I = 0; I < MaxCharSlots; ++I)
    {
        UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        CharBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(4.f, 3.f));

        UTextBlock* Summary = MakeLabel(TEXT("(Ô trống)"), 14);
        SlotSummaryLabels.Add(Summary);
        Row->AddChildToHorizontalBox(Summary)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

        UButton* EnterBtn = MakeButton(TEXT("VÀO GAME"), 13);
        UButton* DelBtn = MakeButton(TEXT("Xóa"), 13);
        SlotEnterButtons.Add(EnterBtn);
        SlotDeleteButtons.Add(DelBtn);
        Row->AddChildToHorizontalBox(EnterBtn)->SetPadding(FMargin(4.f, 0.f));
        Row->AddChildToHorizontalBox(DelBtn)->SetPadding(FMargin(4.f, 0.f));

        switch (I)
        {
        case 0:
            EnterBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::EnterSlot0Clicked);
            DelBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::DeleteSlot0Clicked);
            break;
        case 1:
            EnterBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::EnterSlot1Clicked);
            DelBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::DeleteSlot1Clicked);
            break;
        case 2:
            EnterBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::EnterSlot2Clicked);
            DelBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::DeleteSlot2Clicked);
            break;
        default:
            EnterBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::EnterSlot3Clicked);
            DelBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::DeleteSlot3Clicked);
            break;
        }
    }

    // Create Character Panel
    CharBox->AddChildToVerticalBox(MakeLabel(TEXT("TẠO NHÂN VẬT MỚI (Ngoại hình tạm thuần thẩm mỹ — 0 ảnh hưởng chỉ số/va chạm):"), 15, FLinearColor(0.75f, 0.90f, 1.f)))
        ->SetPadding(FMargin(4.f, 14.f, 4.f, 4.f));

    NewCharNameInput = MakeInput(TEXT("Tên nhân vật duy nhất (3-20 ký tự, không trùng hoa/thường)"));
    CharBox->AddChildToVerticalBox(NewCharNameInput)->SetPadding(FMargin(4.f));

    UHorizontalBox* ProfRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    CharBox->AddChildToVerticalBox(ProfRow)->SetPadding(FMargin(4.f, 4.f));
    UButton* KvBtn = MakeButton(TEXT("Nghề 1: Kiếm Vũ (Đỡ/Parry)"), 13);
    KvBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::SelectKiemVuClicked);
    ProfRow->AddChildToHorizontalBox(KvBtn)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

    UButton* CxBtn = MakeButton(TEXT("Nghề 2: Cơ Xạ (Băng 8 viên · 0 Đỡ/Parry)"), 13);
    CxBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::SelectCoXaClicked);
    ProfRow->AddChildToHorizontalBox(CxBtn)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));

    DraftProfessionLabel = MakeLabel(TEXT("Đang chọn: Kiếm Vũ"), 14, FLinearColor(0.65f, 1.f, 0.75f));
    ProfRow->AddChildToHorizontalBox(DraftProfessionLabel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    UHorizontalBox* AppRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    CharBox->AddChildToVerticalBox(AppRow)->SetPadding(FMargin(4.f, 4.f));
    UButton* BodyBtn = MakeButton(TEXT("Đổi Dáng (0-2)"), 13);
    BodyBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CycleBodyPresetClicked);
    AppRow->AddChildToHorizontalBox(BodyBtn)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

    UButton* PrimBtn = MakeButton(TEXT("Đổi Màu chính (0-7)"), 13);
    PrimBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CyclePrimaryTintClicked);
    AppRow->AddChildToHorizontalBox(PrimBtn)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

    UButton* AccBtn = MakeButton(TEXT("Đổi Màu nhấn (0-7)"), 13);
    AccBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CycleAccentTintClicked);
    AppRow->AddChildToHorizontalBox(AccBtn)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

    UButton* HairBtn = MakeButton(TEXT("Đổi Tóc (0-3)"), 13);
    HairBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CycleHairPresetClicked);
    AppRow->AddChildToHorizontalBox(HairBtn)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

    DraftAppearanceLabel = MakeLabel(TEXT(""), 13, FLinearColor(0.85f, 0.88f, 0.94f));
    CharBox->AddChildToVerticalBox(DraftAppearanceLabel)->SetPadding(FMargin(4.f, 2.f));

    UButton* CreateBtn = MakeButton(TEXT(">> TẠO NHÂN VẬT <<"), 15);
    CreateBtn->OnClicked.AddDynamic(this, &UU07AuthFlowWidget::CreateCharacterClicked);
    CharBox->AddChildToVerticalBox(CreateBtn)->SetPadding(FMargin(4.f, 8.f));

    // Shared Status Banner
    StatusLabel = MakeLabel(TEXT("Sẵn sàng kết nối Backend U07."), 14, FLinearColor(0.80f, 0.90f, 1.f));
    Outer->AddChildToVerticalBox(StatusLabel)->SetPadding(FMargin(4.f, 10.f, 4.f, 2.f));

    RefreshAppearanceDraftLabels();
    return Super::RebuildWidget();
}

void UU07AuthFlowWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (UU07BackendSubsystem* Sub = GetBackend())
    {
        SessionChangedHandle = Sub->OnSessionStateChanged.AddUObject(this, &UU07AuthFlowWidget::RefreshFromSubsystem);
        if (BackendUrlInput)
            BackendUrlInput->SetText(FText::FromString(Sub->GetBackendBaseUrl().IsEmpty() ? TEXT("http://127.0.0.1:8787") : Sub->GetBackendBaseUrl()));
    }
    RefreshFromSubsystem();
}

void UU07AuthFlowWidget::NativeDestruct()
{
    if (UU07BackendSubsystem* Sub = GetBackend(); Sub && SessionChangedHandle.IsValid())
        Sub->OnSessionStateChanged.Remove(SessionChangedHandle);
    SessionChangedHandle.Reset();
    Super::NativeDestruct();
}

FReply UU07AuthFlowWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape)
    {
        CloseOfflineClicked();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void UU07AuthFlowWidget::SetStatus(const FString& Text, bool bIsError)
{
    if (!StatusLabel) return;
    StatusLabel->SetText(FText::FromString(Text));
    StatusLabel->SetColorAndOpacity(FSlateColor(bIsError
        ? FLinearColor(1.f, 0.45f, 0.35f)
        : FLinearColor(0.55f, 1.f, 0.65f)));
}

void UU07AuthFlowWidget::RefreshFromSubsystem()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || !Pages) return;

    if (Sub->HasActiveAccountSession())
    {
        Pages->SetActiveWidgetIndex(1);
        if (AccountHeaderLabel)
        {
            const auto& S = Sub->GetActiveAccountSession();
            AccountHeaderLabel->SetText(FText::FromString(FString::Printf(
                TEXT("Tài khoản: %s | Nhân vật: %d/%d"),
                *S.Username, Sub->GetCachedCharacters().Num(), MaxCharSlots)));
        }
        RefreshCharacterListUI();
    }
    else
    {
        Pages->SetActiveWidgetIndex(0);
    }

    if (!Sub->GetLastClientNotice().IsEmpty())
        SetStatus(Sub->GetLastClientNotice(), Sub->GetLastClientNotice().StartsWith(TEXT("[ERR_")));
}

void UU07AuthFlowWidget::RefreshCharacterListUI()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub) return;
    const TArray<FU07CharacterSnapshot>& Chars = Sub->GetCachedCharacters();
    for (int32 I = 0; I < MaxCharSlots; ++I)
    {
        const bool bValid = Chars.IsValidIndex(I);
        if (SlotSummaryLabels.IsValidIndex(I) && SlotSummaryLabels[I])
        {
            if (bValid)
            {
                const auto& C = Chars[I];
                const TCHAR* ProfName = (C.Profession == 1) ? TEXT("Cơ Xạ") : TEXT("Kiếm Vũ");
                const TCHAR* SpecName = (C.SpecTag == 1) ? TEXT("Biến Thức A") : (C.SpecTag == 2 ? TEXT("Biến Thức B") : TEXT("Gốc"));
                SlotSummaryLabels[I]->SetText(FText::FromString(FString::Printf(
                    TEXT("[%d] %s — %s (%s) | Lv.%d | Gold %lld | Rev #%d | Màu %s%s"),
                    I + 1, *C.Name, ProfName, SpecName, C.Level, C.GetGold(), C.BuildRevision,
                    TintDisplayName(C.Appearance.PrimaryTintId),
                    C.bActiveSession ? TEXT(" [ĐANG ONLINE]") : TEXT(""))));
            }
            else
            {
                SlotSummaryLabels[I]->SetText(FText::FromString(FString::Printf(TEXT("[%d] (Ô nhân vật trống)"), I + 1)));
            }
        }
        if (SlotEnterButtons.IsValidIndex(I) && SlotEnterButtons[I])
        {
            SlotEnterButtons[I]->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
            SlotEnterButtons[I]->SetIsEnabled(bValid && !bBusy);
        }
        if (SlotDeleteButtons.IsValidIndex(I) && SlotDeleteButtons[I])
        {
            SlotDeleteButtons[I]->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
            SlotDeleteButtons[I]->SetIsEnabled(bValid && !bBusy && !Chars[I].bActiveSession);
        }
    }
}

void UU07AuthFlowWidget::RefreshAppearanceDraftLabels()
{
    if (DraftProfessionLabel)
    {
        DraftProfessionLabel->SetText(FText::FromString(
            DraftProfession == AnimeMMORPG::U06::EProfession::CoXa
                ? TEXT("Đang chọn: Cơ Xạ (Băng 8 viên, 0 Đỡ/Parry)")
                : TEXT("Đang chọn: Kiếm Vũ (Có Đỡ/Parry)")));
    }
    if (DraftAppearanceLabel)
    {
        DraftAppearanceLabel->SetText(FText::FromString(FString::Printf(
            TEXT("Ngoại hình tạm: Dáng #%d | Màu chính: %s | Màu nhấn: %s | Tóc #%d"),
            DraftAppearance.BodyPreset,
            TintDisplayName(DraftAppearance.PrimaryTintId),
            TintDisplayName(DraftAppearance.AccentTintId),
            DraftAppearance.HairPreset)));
    }
}

void UU07AuthFlowWidget::LoginClicked()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    if (BackendUrlInput) Sub->SetBackendBaseUrl(BackendUrlInput->GetText().ToString());
    const FString User = UsernameInput ? UsernameInput->GetText().ToString().TrimStartAndEnd() : FString();
    const FString Pass = PasswordInput ? PasswordInput->GetText().ToString() : FString();
    bBusy = true;
    SetStatus(TEXT("Đang đăng nhập lên Backend U07..."));
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->Login(User, Pass, [WeakThis](bool bOk, const FU07AccountSession&, const FU07ApiError& Err)
    {
        if (!WeakThis.IsValid()) return;
        WeakThis->bBusy = false;
        if (bOk)
        {
            if (WeakThis->PasswordInput) WeakThis->PasswordInput->SetText(FText::GetEmpty());
            WeakThis->RefreshCharsClicked();
        }
        else WeakThis->SetStatus(Err.ToDisplayString(), true);
    });
}

void UU07AuthFlowWidget::RegisterClicked()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    if (BackendUrlInput) Sub->SetBackendBaseUrl(BackendUrlInput->GetText().ToString());
    const FString Inv = InviteCodeInput ? InviteCodeInput->GetText().ToString().TrimStartAndEnd() : FString();
    const FString User = UsernameInput ? UsernameInput->GetText().ToString().TrimStartAndEnd() : FString();
    const FString Pass = PasswordInput ? PasswordInput->GetText().ToString() : FString();
    bBusy = true;
    SetStatus(TEXT("Đang xác thực mã mời & tạo tài khoản..."));
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->RegisterWithInvite(Inv, User, Pass, [WeakThis](bool bOk, const FU07AccountSession&, const FU07ApiError& Err)
    {
        if (!WeakThis.IsValid()) return;
        WeakThis->bBusy = false;
        if (bOk)
        {
            if (WeakThis->PasswordInput) WeakThis->PasswordInput->SetText(FText::GetEmpty());
            if (WeakThis->InviteCodeInput) WeakThis->InviteCodeInput->SetText(FText::GetEmpty());
            WeakThis->RefreshCharsClicked();
        }
        else WeakThis->SetStatus(Err.ToDisplayString(), true);
    });
}

void UU07AuthFlowWidget::CloseOfflineClicked()
{
    if (UWorld* W = GetWorld())
    {
        if (auto* Bridge = W->GetSubsystem<UU07WorldBridgeSubsystem>())
            Bridge->CloseAuthOverlay();
        else
            RemoveFromParent();
    }
}

void UU07AuthFlowWidget::RefreshCharsClicked()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    bBusy = true;
    SetStatus(TEXT("Đang tải danh sách nhân vật..."));
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->FetchCharacters([WeakThis](bool bOk, const TArray<FU07CharacterSnapshot>& List, const FU07ApiError& Err)
    {
        if (!WeakThis.IsValid()) return;
        WeakThis->bBusy = false;
        WeakThis->RefreshFromSubsystem();
        if (bOk) WeakThis->SetStatus(FString::Printf(TEXT("Đã tải %d nhân vật từ máy chủ."), List.Num()));
        else WeakThis->SetStatus(Err.ToDisplayString(), true);
    });
}

void UU07AuthFlowWidget::LogoutClicked()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    bBusy = true;
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->Logout([WeakThis](bool, const FU07ApiError&)
    {
        if (!WeakThis.IsValid()) return;
        WeakThis->bBusy = false;
        WeakThis->RefreshFromSubsystem();
    });
}

void UU07AuthFlowWidget::SelectKiemVuClicked()
{
    DraftProfession = AnimeMMORPG::U06::EProfession::KiemVu;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::SelectCoXaClicked()
{
    DraftProfession = AnimeMMORPG::U06::EProfession::CoXa;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::CycleBodyPresetClicked()
{
    DraftAppearance.BodyPreset = (DraftAppearance.BodyPreset + 1) % 3;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::CyclePrimaryTintClicked()
{
    DraftAppearance.PrimaryTintId = (DraftAppearance.PrimaryTintId + 1) % 8;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::CycleAccentTintClicked()
{
    DraftAppearance.AccentTintId = (DraftAppearance.AccentTintId + 1) % 8;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::CycleHairPresetClicked()
{
    DraftAppearance.HairPreset = (DraftAppearance.HairPreset + 1) % 4;
    RefreshAppearanceDraftLabels();
}

void UU07AuthFlowWidget::CreateCharacterClicked()
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    const FString CharName = NewCharNameInput ? NewCharNameInput->GetText().ToString().TrimStartAndEnd() : FString();
    bBusy = true;
    SetStatus(TEXT("Đang tạo nhân vật trên Backend U07..."));
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->CreateCharacter(CharName, DraftProfession, DraftAppearance,
        [WeakThis](bool bOk, const FU07CharacterSnapshot& Created, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            WeakThis->bBusy = false;
            if (bOk)
            {
                if (WeakThis->NewCharNameInput) WeakThis->NewCharNameInput->SetText(FText::GetEmpty());
                WeakThis->RefreshFromSubsystem();
                WeakThis->SetStatus(FString::Printf(TEXT("Tạo thành công nhân vật %s!"), *Created.Name));
            }
            else WeakThis->SetStatus(Err.ToDisplayString(), true);
        });
}

void UU07AuthFlowWidget::HandleEnterSlot(int32 Index)
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    const auto& List = Sub->GetCachedCharacters();
    if (!List.IsValidIndex(Index)) return;

    const FString CharId = List[Index].CharacterId;
    const FString CharName = List[Index].Name;
    bBusy = true;
    SetStatus(FString::Printf(TEXT("Đang xin Join Ticket cho %s..."), *CharName));

    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->RequestJoinTicket(CharId, Sub->GetTargetServerId(),
        [WeakThis, CharName](bool bOk, const FU07JoinTicketResponse& Resp, const FU07ApiError& Err)
        {
            if (!WeakThis.IsValid()) return;
            WeakThis->bBusy = false;
            if (!bOk)
            {
                WeakThis->SetStatus(Err.ToDisplayString(), true);
                WeakThis->RefreshCharacterListUI();
                return;
            }
            WeakThis->SetStatus(FString::Printf(TEXT("Đang kết nối Dedicated Server (%s) với nhân vật %s..."), *Resp.ServerAddress, *CharName));
            if (UU07BackendSubsystem* S = WeakThis->GetBackend())
                S->TravelToServerWithTicket(WeakThis->GetOwningPlayer(), Resp.ServerAddress, Resp.Ticket);
        });
}

void UU07AuthFlowWidget::HandleDeleteSlot(int32 Index)
{
    UU07BackendSubsystem* Sub = GetBackend();
    if (!Sub || bBusy) return;
    const auto& List = Sub->GetCachedCharacters();
    if (!List.IsValidIndex(Index)) return;

    const FString CharId = List[Index].CharacterId;
    bBusy = true;
    SetStatus(TEXT("Đang xóa nhân vật..."));
    TWeakObjectPtr<UU07AuthFlowWidget> WeakThis(this);
    Sub->DeleteCharacter(CharId, [WeakThis](bool bOk, const FU07ApiError& Err)
    {
        if (!WeakThis.IsValid()) return;
        WeakThis->bBusy = false;
        WeakThis->RefreshFromSubsystem();
        if (!bOk) WeakThis->SetStatus(Err.ToDisplayString(), true);
    });
}

void UU07AuthFlowWidget::EnterSlot0Clicked() { HandleEnterSlot(0); }
void UU07AuthFlowWidget::EnterSlot1Clicked() { HandleEnterSlot(1); }
void UU07AuthFlowWidget::EnterSlot2Clicked() { HandleEnterSlot(2); }
void UU07AuthFlowWidget::EnterSlot3Clicked() { HandleEnterSlot(3); }
void UU07AuthFlowWidget::DeleteSlot0Clicked() { HandleDeleteSlot(0); }
void UU07AuthFlowWidget::DeleteSlot1Clicked() { HandleDeleteSlot(1); }
void UU07AuthFlowWidget::DeleteSlot2Clicked() { HandleDeleteSlot(2); }
void UU07AuthFlowWidget::DeleteSlot3Clicked() { HandleDeleteSlot(3); }
