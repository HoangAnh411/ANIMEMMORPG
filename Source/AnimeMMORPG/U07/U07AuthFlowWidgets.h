#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "U07PersistenceTypes.h"
#include "U07AuthFlowWidgets.generated.h"

class UButton;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class UWidgetSwitcher;
class UU07BackendSubsystem;

// Pure-C++ UMG authentication, invite registration, and character create/select flow (U07.01-U07.04).
// Opt-in only: activated when -U07BackendUrl= is passed or opened explicitly from L_Boot.
UCLASS()
class ANIMEMMORPG_API UU07AuthFlowWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

    void RefreshFromSubsystem();

private:
    static constexpr int32 MaxCharSlots = 4;

    UU07BackendSubsystem* GetBackend() const;
    void SetStatus(const FString& Text, bool bIsError = false);
    void RefreshCharacterListUI();
    void RefreshAppearanceDraftLabels();
    void HandleEnterSlot(int32 Index);
    void HandleDeleteSlot(int32 Index);

    FDelegateHandle SessionChangedHandle;

    UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Pages;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusLabel;

    // Page 0: Auth (Login / Invite Register)
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> BackendUrlInput;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> UsernameInput;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> PasswordInput;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> InviteCodeInput;

    // Page 1: Character List & Create
    UPROPERTY(Transient) TObjectPtr<UTextBlock> AccountHeaderLabel;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> SlotSummaryLabels;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> SlotEnterButtons;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> SlotDeleteButtons;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NewCharNameInput;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> DraftProfessionLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> DraftAppearanceLabel;

    AnimeMMORPG::U06::EProfession DraftProfession = AnimeMMORPG::U06::EProfession::KiemVu;
    FU07AppearanceSpec DraftAppearance;
    bool bBusy = false;

    UFUNCTION() void LoginClicked();
    UFUNCTION() void RegisterClicked();
    UFUNCTION() void CloseOfflineClicked();
    UFUNCTION() void RefreshCharsClicked();
    UFUNCTION() void LogoutClicked();
    UFUNCTION() void SelectKiemVuClicked();
    UFUNCTION() void SelectCoXaClicked();
    UFUNCTION() void CycleBodyPresetClicked();
    UFUNCTION() void CyclePrimaryTintClicked();
    UFUNCTION() void CycleAccentTintClicked();
    UFUNCTION() void CycleHairPresetClicked();
    UFUNCTION() void CreateCharacterClicked();

    UFUNCTION() void EnterSlot0Clicked();
    UFUNCTION() void EnterSlot1Clicked();
    UFUNCTION() void EnterSlot2Clicked();
    UFUNCTION() void EnterSlot3Clicked();
    UFUNCTION() void DeleteSlot0Clicked();
    UFUNCTION() void DeleteSlot1Clicked();
    UFUNCTION() void DeleteSlot2Clicked();
    UFUNCTION() void DeleteSlot3Clicked();
};
