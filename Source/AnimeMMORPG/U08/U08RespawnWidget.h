#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "U08RespawnWidget.generated.h"

class UButton;
class UTextBlock;

// Pure C++ UMG Death & Respawn prompt overlay (U08.06) — zero admin commands required.
UCLASS()
class ANIMEMMORPG_API UU08RespawnWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

    void RefreshUI();
    FString GetBodyText() const;

private:
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> RespawnBtn;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RespawnBtnLabel;

    UFUNCTION() void RespawnClicked();
};
