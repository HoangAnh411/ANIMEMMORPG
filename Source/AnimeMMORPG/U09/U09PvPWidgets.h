#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "U09/U09Types.h"
#include "U09PvPWidgets.generated.h"

class AHUD;
class AU01PlayerController;
class UButton;
class UCanvas;
class UTextBlock;

// Pure C++ UMG 1v1 PvP Result Overlay shown at Finished phase.
UCLASS()
class ANIMEMMORPG_API UU09PvPResultWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

    void SetCustomSummary(const FU09PvPResultSummary& InSummary);
    void RefreshUI();
    FString GetSummaryText() const;
    bool WasReturnToHubClicked() const { return bReturnRequested; }

private:
    bool bHasCustomSummary = false;
    bool bReturnRequested = false;
    FU09PvPResultSummary CustomSummary;

    UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> ReturnBtn;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ReturnBtnLabel;

    UFUNCTION() void ReturnToHubClicked();
};

namespace AnimeMMORPG::U09
{
ANIMEMMORPG_API void DrawU09PvPHUD(AHUD* Hud, UCanvas* Canvas, const AU01PlayerController* PC);
}
