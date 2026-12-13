#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "U07/U07PersistenceTypes.h"
#include "U08InventoryWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

// Pure C++ UMG Inventory, Equipment, Bank (160 slots), and Reward Overflow panel toggled by [I].
// Zero hardcoded client mutations: every action invokes Server RPCs on UU08PlayerProgressComponent.
UCLASS()
class ANIMEMMORPG_API UU08InventoryWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

    // 0 = Bag (80), 1 = Equipped (8), 2 = Bank (160), 3 = Reward Overflow
    void SelectTab(int32 TabIndex);
    int32 GetActiveTab() const { return ActiveTab; }
    void RefreshUI();

    FString GetHeaderSummaryText() const;
    FString GetDisplayedErrorText() const;
    int32 GetVisibleRowCount() const { return VisibleItems.Num(); }

private:
    static constexpr int32 MaxDisplayedRows = 20;

    int32 ActiveTab = 0;
    int32 LastObservedStateVersion = -1;
    int32 LastObservedErrorSeq = -1;
    int32 LastObservedItemCount = -1;
    int32 LastObservedMaxHP = -1;
    uint8 LastObservedProf = 255;
    uint8 LastObservedRule = 255;
    TArray<FU07ItemInstance> VisibleItems;

    UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StatsLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TabHintLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ErrorBannerLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TabBagBtnLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TabEquipBtnLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TabBankBtnLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TabOverflowBtnLabel;

    UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> RowContainers;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowLabels;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> RowPrimaryBtns;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowPrimaryLabels;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> RowSecondaryBtns;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowSecondaryLabels;

    void HandlePrimaryAction(int32 RowIndex);
    void HandleSecondaryAction(int32 RowIndex);

    UFUNCTION() void CloseClicked();
    UFUNCTION() void TabBagClicked();
    UFUNCTION() void TabEquipClicked();
    UFUNCTION() void TabBankClicked();
    UFUNCTION() void TabOverflowClicked();

    UFUNCTION() void RowPrimary0()  { HandlePrimaryAction(0); }
    UFUNCTION() void RowPrimary1()  { HandlePrimaryAction(1); }
    UFUNCTION() void RowPrimary2()  { HandlePrimaryAction(2); }
    UFUNCTION() void RowPrimary3()  { HandlePrimaryAction(3); }
    UFUNCTION() void RowPrimary4()  { HandlePrimaryAction(4); }
    UFUNCTION() void RowPrimary5()  { HandlePrimaryAction(5); }
    UFUNCTION() void RowPrimary6()  { HandlePrimaryAction(6); }
    UFUNCTION() void RowPrimary7()  { HandlePrimaryAction(7); }
    UFUNCTION() void RowPrimary8()  { HandlePrimaryAction(8); }
    UFUNCTION() void RowPrimary9()  { HandlePrimaryAction(9); }
    UFUNCTION() void RowPrimary10() { HandlePrimaryAction(10); }
    UFUNCTION() void RowPrimary11() { HandlePrimaryAction(11); }
    UFUNCTION() void RowPrimary12() { HandlePrimaryAction(12); }
    UFUNCTION() void RowPrimary13() { HandlePrimaryAction(13); }
    UFUNCTION() void RowPrimary14() { HandlePrimaryAction(14); }
    UFUNCTION() void RowPrimary15() { HandlePrimaryAction(15); }
    UFUNCTION() void RowPrimary16() { HandlePrimaryAction(16); }
    UFUNCTION() void RowPrimary17() { HandlePrimaryAction(17); }
    UFUNCTION() void RowPrimary18() { HandlePrimaryAction(18); }
    UFUNCTION() void RowPrimary19() { HandlePrimaryAction(19); }

    UFUNCTION() void RowSecondary0()  { HandleSecondaryAction(0); }
    UFUNCTION() void RowSecondary1()  { HandleSecondaryAction(1); }
    UFUNCTION() void RowSecondary2()  { HandleSecondaryAction(2); }
    UFUNCTION() void RowSecondary3()  { HandleSecondaryAction(3); }
    UFUNCTION() void RowSecondary4()  { HandleSecondaryAction(4); }
    UFUNCTION() void RowSecondary5()  { HandleSecondaryAction(5); }
    UFUNCTION() void RowSecondary6()  { HandleSecondaryAction(6); }
    UFUNCTION() void RowSecondary7()  { HandleSecondaryAction(7); }
    UFUNCTION() void RowSecondary8()  { HandleSecondaryAction(8); }
    UFUNCTION() void RowSecondary9()  { HandleSecondaryAction(9); }
    UFUNCTION() void RowSecondary10() { HandleSecondaryAction(10); }
    UFUNCTION() void RowSecondary11() { HandleSecondaryAction(11); }
    UFUNCTION() void RowSecondary12() { HandleSecondaryAction(12); }
    UFUNCTION() void RowSecondary13() { HandleSecondaryAction(13); }
    UFUNCTION() void RowSecondary14() { HandleSecondaryAction(14); }
    UFUNCTION() void RowSecondary15() { HandleSecondaryAction(15); }
    UFUNCTION() void RowSecondary16() { HandleSecondaryAction(16); }
    UFUNCTION() void RowSecondary17() { HandleSecondaryAction(17); }
    UFUNCTION() void RowSecondary18() { HandleSecondaryAction(18); }
    UFUNCTION() void RowSecondary19() { HandleSecondaryAction(19); }
};
