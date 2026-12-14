#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RescueHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;
class UButton;
class UBorder;

UCLASS()
class DIJKSTRAPATHFINDING_API URescueHUDWidget : public UUserWidget
{
    GENERATED_BODY()
protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry,float InDeltaTime) override;
private:
    UFUNCTION() void OnPlayClicked();
    UFUNCTION() void OnRestartClicked();
    UPROPERTY() UTextBlock* MissionText;
    UPROPERTY() UTextBlock* StatsText;
    UPROPERTY() UTextBlock* ObjectiveText;
    UPROPERTY() UTextBlock* ControlsText;
    UPROPERTY() UTextBlock* TitleText;
    UPROPERTY() UProgressBar* BatteryBar;
    UPROPERTY() UProgressBar* HullBar;
    UPROPERTY() UProgressBar* MissionProgressBar;
    UPROPERTY() UButton* PlayButton;
    UPROPERTY() UButton* RestartButton;
    UPROPERTY() UBorder* MenuBackdrop;
};
