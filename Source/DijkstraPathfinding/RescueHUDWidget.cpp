#include "RescueHUDWidget.h"
#include "RescueDronePawn.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"

static UTextBlock* MakeHudText(UWidgetTree* Tree,const TCHAR* Name,int32 Size,const FLinearColor& Color)
{
    UTextBlock* T=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);
    FSlateFontInfo Font=T->GetFont(); Font.Size=Size; Font.TypefaceFontName=TEXT("Bold"); T->SetFont(Font);
    T->SetColorAndOpacity(FSlateColor(Color)); T->SetShadowOffset(FVector2D(2,2)); T->SetShadowColorAndOpacity(FLinearColor(0,0,0,.9f));
    return T;
}

void URescueHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    UCanvasPanel* Root=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("HUDRoot"));
    WidgetTree->RootWidget=Root;

    UVerticalBox* Panel=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("StatusPanel"));
    UCanvasPanelSlot* PanelSlot=Root->AddChildToCanvas(Panel); PanelSlot->SetPosition(FVector2D(35,35)); PanelSlot->SetSize(FVector2D(620,220));
    MissionText=MakeHudText(WidgetTree,TEXT("MissionText"),28,FLinearColor(.1f,.85f,1.f)); Panel->AddChildToVerticalBox(MissionText);
    StatsText=MakeHudText(WidgetTree,TEXT("StatsText"),20,FLinearColor::White); Panel->AddChildToVerticalBox(StatsText);
    BatteryBar=WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("BatteryBar")); BatteryBar->SetFillColorAndOpacity(FLinearColor(.05f,.8f,1.f)); Panel->AddChildToVerticalBox(BatteryBar);
    HullBar=WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("HullBar")); HullBar->SetFillColorAndOpacity(FLinearColor(.15f,1.f,.3f)); Panel->AddChildToVerticalBox(HullBar);

    ObjectiveText=MakeHudText(WidgetTree,TEXT("ObjectiveText"),25,FLinearColor(.35f,1.f,.45f));
    UCanvasPanelSlot* ObjectiveSlot=Root->AddChildToCanvas(ObjectiveText); ObjectiveSlot->SetAnchors(FAnchors(.5f,0)); ObjectiveSlot->SetAlignment(FVector2D(.5f,0)); ObjectiveSlot->SetPosition(FVector2D(0,38)); ObjectiveSlot->SetSize(FVector2D(850,55));
    ObjectiveText->SetJustification(ETextJustify::Center);

    ControlsText=MakeHudText(WidgetTree,TEXT("ControlsText"),18,FLinearColor(.65f,.8f,1.f));
    UCanvasPanelSlot* ControlsSlot=Root->AddChildToCanvas(ControlsText); ControlsSlot->SetAnchors(FAnchors(.5f,1)); ControlsSlot->SetAlignment(FVector2D(.5f,1)); ControlsSlot->SetPosition(FVector2D(0,-28)); ControlsSlot->SetSize(FVector2D(1000,45));
    ControlsText->SetJustification(ETextJustify::Center);
    ControlsText->SetText(FText::FromString(TEXT("WASD FLY   Q/E ALTITUDE   X CARGO   R CALCULATE ROUTE   F DELIVER   T RESTART")));
    MenuBackdrop=WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("MenuBackdrop"));MenuBackdrop->SetBrushColor(FLinearColor(.005f,.012f,.025f,.92f));UCanvasPanelSlot* BackdropSlot=Root->AddChildToCanvas(MenuBackdrop);BackdropSlot->SetAnchors(FAnchors(.5f,.5f));BackdropSlot->SetAlignment(FVector2D(.5f,.5f));BackdropSlot->SetPosition(FVector2D(0,30));BackdropSlot->SetSize(FVector2D(920,590));
    TitleText=MakeHudText(WidgetTree,TEXT("TitleText"),42,FLinearColor(.05f,.85f,1.f));
    UCanvasPanelSlot* TitleSlot=Root->AddChildToCanvas(TitleText); TitleSlot->SetAnchors(FAnchors(.5f,.5f)); TitleSlot->SetAlignment(FVector2D(.5f,.5f)); TitleSlot->SetPosition(FVector2D(0,0)); TitleSlot->SetSize(FVector2D(1200,300));
    TitleText->SetJustification(ETextJustify::Center);
    MissionProgressBar=WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("MissionProgress"));MissionProgressBar->SetFillColorAndOpacity(FLinearColor(.05f,.9f,.55f));UCanvasPanelSlot* ProgressSlot=Root->AddChildToCanvas(MissionProgressBar);ProgressSlot->SetAnchors(FAnchors(.5f,0));ProgressSlot->SetAlignment(FVector2D(.5f,0));ProgressSlot->SetPosition(FVector2D(0,100));ProgressSlot->SetSize(FVector2D(520,22));
    PlayButton=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("PlayButton"));UTextBlock* PlayLabel=MakeHudText(WidgetTree,TEXT("PlayLabel"),30,FLinearColor::White);PlayLabel->SetText(FText::FromString(TEXT("PLAY MISSION")));PlayLabel->SetJustification(ETextJustify::Center);PlayButton->AddChild(PlayLabel);PlayButton->OnClicked.AddDynamic(this,&URescueHUDWidget::OnPlayClicked);UCanvasPanelSlot* PlaySlot=Root->AddChildToCanvas(PlayButton);PlaySlot->SetAnchors(FAnchors(.5f,.5f));PlaySlot->SetAlignment(FVector2D(.5f,.5f));PlaySlot->SetPosition(FVector2D(0,150));PlaySlot->SetSize(FVector2D(340,70));
    RestartButton=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("RestartButton"));UTextBlock* RestartLabel=MakeHudText(WidgetTree,TEXT("RestartLabel"),28,FLinearColor::White);RestartLabel->SetText(FText::FromString(TEXT("TRY AGAIN")));RestartLabel->SetJustification(ETextJustify::Center);RestartButton->AddChild(RestartLabel);RestartButton->OnClicked.AddDynamic(this,&URescueHUDWidget::OnRestartClicked);UCanvasPanelSlot* RestartSlot=Root->AddChildToCanvas(RestartButton);RestartSlot->SetAnchors(FAnchors(.5f,.5f));RestartSlot->SetAlignment(FVector2D(.5f,.5f));RestartSlot->SetPosition(FVector2D(0,190));RestartSlot->SetSize(FVector2D(340,70));
}

void URescueHUDWidget::OnPlayClicked(){if(ARescueDronePawn* H=Cast<ARescueDronePawn>(UGameplayStatics::GetPlayerPawn(this,0)))H->StartMissionFromUI();}
void URescueHUDWidget::OnRestartClicked(){if(ARescueDronePawn* H=Cast<ARescueDronePawn>(UGameplayStatics::GetPlayerPawn(this,0)))H->RestartMissionFromUI();}

void URescueHUDWidget::NativeTick(const FGeometry& Geo,float Dt)
{
    Super::NativeTick(Geo,Dt);
    ARescueDronePawn* Drone=Cast<ARescueDronePawn>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Drone) return;
    MissionText->SetText(FText::FromString(FString::Printf(TEXT("RESCUE HELICOPTER  |  MISSION %d/3  |  %s"),Drone->GetDeliveryNumber(),*Drone->GetDifficultyName())));
    StatsText->SetText(FText::FromString(FString::Printf(TEXT("HP %.0f   FUEL %.0f   TIME %02d   SCORE %d   LOAD %s\nPROGRESS %.0f%%   SURVIVOR %.0f%%   SAFE ZONE %.0fm   %s"),Drone->GetIntegrity(),Drone->GetBattery(),FMath::CeilToInt(Drone->GetMissionTime()),Drone->GetScore(),*Drone->GetCargoName(),Drone->GetProgressPercent(),Drone->GetSurvivorHealth(),Drone->GetStormRadius(),*Drone->GetNetworkStatus())));
    BatteryBar->SetPercent(FMath::Clamp(Drone->GetBattery()/100.f,0.f,1.f));
    HullBar->SetPercent(FMath::Clamp(Drone->GetIntegrity()/100.f,0.f,1.f));
    BatteryBar->SetToolTipText(FText::FromString(FString::Printf(TEXT("Battery %.0f%%"),Drone->GetBattery())));
    HullBar->SetToolTipText(FText::FromString(FString::Printf(TEXT("Hull %.0f%%"),Drone->GetIntegrity())));
    MissionProgressBar->SetPercent(Drone->GetProgressPercent()/100.f);
    ObjectiveText->SetText(FText::FromString(Drone->IsMissionEnded()?TEXT("MISSION ENDED — PRESS T TO RESTART"):FString::Printf(TEXT("TARGET %d NEEDS %s  •  DISTANCE %.0f m"),Drone->GetSelectedTarget()+1,*Drone->GetRequiredCargoName(),Drone->GetTargetDistance())));
    if(!Drone->HasMissionStarted()){
        TitleText->SetVisibility(ESlateVisibility::Visible);
        TitleText->SetText(FText::FromString(TEXT("RESCUE HELICOPTER\nLAST SIGNAL\n\nSELECT DIFFICULTY: [1] EASY   [2] NORMAL   [3] HARD")));
    } else if(Drone->IsMissionPaused()){
        TitleText->SetVisibility(ESlateVisibility::Visible); TitleText->SetText(FText::FromString(TEXT("MISSION PAUSED\nPRESS ESC TO CONTINUE")));
    } else if(Drone->IsMissionEnded()){
        TitleText->SetVisibility(ESlateVisibility::Visible); TitleText->SetText(FText::FromString(FString::Printf(TEXT("%s\n\nRANK %s   SCORE %d\nHP LEFT %.0f%%   DAMAGE TAKEN %.0f%%   GAME PROGRESS %.0f%%"),*Drone->GetEndReason(),*Drone->GetFinalRank(),Drone->GetScore(),Drone->GetIntegrity(),Drone->GetDamageTaken(),Drone->GetProgressPercent())));
    } else TitleText->SetVisibility(ESlateVisibility::Collapsed);
    PlayButton->SetVisibility(!Drone->HasMissionStarted()?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    RestartButton->SetVisibility(Drone->IsMissionEnded()?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    MenuBackdrop->SetVisibility((!Drone->HasMissionStarted()||Drone->IsMissionPaused()||Drone->IsMissionEnded())?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
}
