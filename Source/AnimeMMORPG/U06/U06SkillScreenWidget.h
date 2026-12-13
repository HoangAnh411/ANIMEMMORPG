#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "U06SkillTypes.h"
#include "U06SkillScreenWidget.generated.h"

class UButton;
class UTextBlock;
class UWidget;

// Pure C++ UMG Profession, Specialization, 8-of-10 Skill Loadout, and Authority Tooltip screen (toggled by [K]).
// Zero hardcoded skill stats: every tooltip number is formatted directly via FSkillTooltipFormatter from FSkillDefinition.
UCLASS()
class ANIMEMMORPG_API UU06SkillScreenWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

    void SyncFromPawnLoadout();
    FString GetSelectedTooltipText() const;
    FString GetU08SkillRankStatusText() const;
    void TriggerUpgradeInspectedSkill();
    void TriggerRespecSkills();

private:
    AnimeMMORPG::U06::EProfession DraftProfession = AnimeMMORPG::U06::EProfession::KiemVu;
    AnimeMMORPG::U06::ESpecTag DraftSpec = AnimeMMORPG::U06::ESpecTag::Base;
    TArray<uint32> DraftSlots;
    TArray<AnimeMMORPG::U06::FSkillId> PoolSkills;
    int32 SelectedSlotIndex = 0;
    uint32 InspectedSkillCode = 0;
    FString LocalHint;

    UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderStatus;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SafeZoneStatus;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SpecTradeoffLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TooltipBody;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ServerNoticeLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SparringStatusLabel;
    UPROPERTY(Transient) TObjectPtr<UWidget> SparringPanel;
    UPROPERTY(Transient) TObjectPtr<UWidget> U08UpgradePanel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> U08SkillRankLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> U08UpgradeBtn;
    UPROPERTY(Transient) TObjectPtr<UButton> U08RespecBtn;

    UPROPERTY(Transient) TObjectPtr<UButton> ProfKiemVuBtn;
    UPROPERTY(Transient) TObjectPtr<UButton> ProfCoXaBtn;
    UPROPERTY(Transient) TObjectPtr<UButton> SpecBaseBtn;
    UPROPERTY(Transient) TObjectPtr<UButton> SpecABtn;
    UPROPERTY(Transient) TObjectPtr<UButton> SpecBBtn;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SpecABtnLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SpecBBtnLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BasicAttackBtnLabel;

    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> PoolButtons;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> PoolLabels;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> SlotButtons;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> SlotLabels;

    void RefreshDraftPool(bool bResetSlotsToDefault);
    void RefreshUI();
    void SelectPoolIndex(int32 PoolIndex);
    void SelectSlotIndex(int32 SlotIndex);
    FString SlotKeyDisplay(int32 SlotIndex) const;
    AnimeMMORPG::U06::ERuleSet CurrentRuleSet() const;

    UFUNCTION() void ProfKiemVuClicked();
    UFUNCTION() void ProfCoXaClicked();
    UFUNCTION() void SpecBaseClicked();
    UFUNCTION() void SpecAClicked();
    UFUNCTION() void SpecBClicked();
    UFUNCTION() void InspectBasicClicked();
    UFUNCTION() void Pool0Clicked();
    UFUNCTION() void Pool1Clicked();
    UFUNCTION() void Pool2Clicked();
    UFUNCTION() void Pool3Clicked();
    UFUNCTION() void Pool4Clicked();
    UFUNCTION() void Pool5Clicked();
    UFUNCTION() void Pool6Clicked();
    UFUNCTION() void Pool7Clicked();
    UFUNCTION() void Pool8Clicked();
    UFUNCTION() void Pool9Clicked();
    UFUNCTION() void Slot0Clicked();
    UFUNCTION() void Slot1Clicked();
    UFUNCTION() void Slot2Clicked();
    UFUNCTION() void Slot3Clicked();
    UFUNCTION() void Slot4Clicked();
    UFUNCTION() void Slot5Clicked();
    UFUNCTION() void Slot6Clicked();
    UFUNCTION() void Slot7Clicked();
    UFUNCTION() void DefaultsClicked();
    UFUNCTION() void ApplyBuildClicked();
    UFUNCTION() void CloseClicked();
    UFUNCTION() void SparringToggleRuleSetClicked();
    UFUNCTION() void SparringStartRoundClicked();
    UFUNCTION() void SparringStagingClicked();
    UFUNCTION() void U08UpgradeSkillClicked();
    UFUNCTION() void U08RespecSkillsClicked();
};
