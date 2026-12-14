#include "RescueDronePawn.h"
#include "RescueHUDWidget.h"
#include "DijkstraVisualizer.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ARescueDronePawn::ARescueDronePawn()
{
    PrimaryActorTick.bCanEverTick=true;
    AutoPossessPlayer=EAutoReceiveInput::Player0;
    bUseControllerRotationYaw=true;
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HelicopterBody"));
    RootComponent=Body;
    Body->SetSimulatePhysics(false);
    Body->SetCollisionProfileName(TEXT("Pawn"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Body->SetStaticMesh(Sphere.Object); Body->SetRelativeScale3D(FVector(.82f,.42f,.34f));
    Body->SetNotifyRigidBodyCollision(true);
    Body->OnComponentHit.AddDynamic(this,&ARescueDronePawn::OnDroneHit);

    auto Part=[this](const TCHAR* Name,UStaticMesh* Mesh,const FVector& Pos,const FVector& Scale,const FRotator& Rot=FRotator::ZeroRotator){UStaticMeshComponent* P=CreateDefaultSubobject<UStaticMeshComponent>(Name);P->SetupAttachment(Body);P->SetStaticMesh(Mesh);P->SetRelativeLocation(Pos);P->SetRelativeScale3D(Scale);P->SetRelativeRotation(Rot);P->SetCollisionEnabled(ECollisionEnabled::NoCollision);HelicopterParts.Add(P);return P;};
    Part(TEXT("Cockpit"),Sphere.Object,{52,0,10},{.64f,.47f,.36f});
    Part(TEXT("TailBoom"),Cube.Object,{-125,0,16},{1.85f,.11f,.11f},FRotator(0,0,-5));
    Part(TEXT("TailFin"),Cube.Object,{-225,0,52},{.45f,.07f,.60f},FRotator(0,0,-18));
    Part(TEXT("RotorMast"),Cylinder.Object,{0,0,60},{.075f,.075f,.38f});
    Part(TEXT("LeftSkid"),Cube.Object,{0,-48,-48},{1.05f,.045f,.045f});Part(TEXT("RightSkid"),Cube.Object,{0,48,-48},{1.05f,.045f,.045f});
    Part(TEXT("SkidBraceL1"),Cube.Object,{38,-34,-32},{.045f,.28f,.045f},FRotator(18,0,0));Part(TEXT("SkidBraceR1"),Cube.Object,{38,34,-32},{.045f,.28f,.045f},FRotator(-18,0,0));
    for(int32 i=0;i<2;i++){UStaticMeshComponent* Rotor=Part(*FString::Printf(TEXT("MainRotor%d"),i),Cube.Object,{0,0,86},{2.45f,.045f,.018f},FRotator(0,i*90.f,0));Rotors.Add(Rotor);}
    for(int32 i=0;i<2;i++){UStaticMeshComponent* Rotor=Part(*FString::Printf(TEXT("TailRotor%d"),i),Cube.Object,{-237,-14,50},{.43f,.028f,.028f},FRotator(i*90.f,0,0));TailRotors.Add(Rotor);}
    NavigationLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("NavigationLight"));
    NavigationLight->SetupAttachment(Body); NavigationLight->SetRelativeLocation(FVector(55,0,-10));
    NavigationLight->SetLightColor(FLinearColor(0.f,.8f,1.f)); NavigationLight->SetIntensity(1800.f); NavigationLight->SetAttenuationRadius(350.f);

    SpringArm=CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    SpringArm->SetupAttachment(Body);
    SpringArm->TargetArmLength=780.f;
    SpringArm->SetRelativeRotation(FRotator(-18.f,0,0));
    SpringArm->bEnableCameraLag=true;
    SpringArm->CameraLagSpeed=5.f;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    Camera->SetupAttachment(SpringArm,USpringArmComponent::SocketName);
    Movement=CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("FlightMovement"));
    Movement->MaxSpeed=900.f; Movement->Acceleration=1500.f; Movement->Deceleration=1700.f;
}

void ARescueDronePawn::BeginPlay()
{
    Super::BeginPlay();
    SetActorLocation(FVector(-1200,-600,150));
    DeliveryPoints={FVector(1120,240,135),FVector(600,720,135),FVector(1040,-520,135)};
    TargetNodes={8,11,4};
    HazardZones={FVector(-160,-310,180),FVector(570,350,180)};
    SurvivorHealth={100.f,100.f,100.f}; RequiredCargo={0,1,2}; SurvivorRescued={false,false,false};
    SelectCurrentTarget();
    if(UMaterialInterface* HelicopterMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/Materials/M_Helicopter.M_Helicopter"))){Body->SetMaterial(0,HelicopterMaterial);for(UStaticMeshComponent* PartMesh:HelicopterParts)PartMesh->SetMaterial(0,HelicopterMaterial);}
    if(UMaterialInterface* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))){
        UMaterialInstanceDynamic* Mat=UMaterialInstanceDynamic::Create(Base,this);
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.008f,.012f,.016f));
        for(UStaticMeshComponent* Rotor:Rotors) Rotor->SetMaterial(0,Mat);
        for(UStaticMeshComponent* Rotor:TailRotors) Rotor->SetMaterial(0,Mat);
        if(HelicopterParts.Num())HelicopterParts[0]->SetMaterial(0,Mat);
    }
    if(GEngine) GEngine->AddOnScreenDebugMessage(30,10.f,FColor::Cyan,TEXT("RESCUE HELICOPTER | WASD fly | Q/E altitude | Mouse steer | SHIFT boost | R route | F deliver"));
    if(APlayerController* PC=Cast<APlayerController>(GetController())){
        HUDWidget=CreateWidget<URescueHUDWidget>(PC,URescueHUDWidget::StaticClass());
        if(HUDWidget) HUDWidget->AddToViewport(10);
        PC->bShowMouseCursor=true; PC->SetInputMode(FInputModeGameAndUI());
    }
}

void ARescueDronePawn::OnDroneHit(UPrimitiveComponent*,AActor* OtherActor,UPrimitiveComponent*,FVector NormalImpulse,const FHitResult&)
{
    if(HitCooldown>0.f||OtherActor==this||bMissionEnded) return;
    const float Impact=FMath::Max(GetVelocity().Size(),NormalImpulse.Size()*.01f);
    if(Impact>180.f){
        const float Damage=FMath::Clamp((Impact-150.f)*.045f,4.f,24.f);
        Integrity-=Damage; Battery-=Damage*.25f; HitCooldown=.8f;
        if(GEngine) GEngine->AddOnScreenDebugMessage(55,2.f,FColor::Red,FString::Printf(TEXT("COLLISION! Hull damage -%d"),FMath::CeilToInt(Damage)));
    }
}

void ARescueDronePawn::SetupPlayerInputComponent(UInputComponent* IC)
{
    // Здесь управление из настроек Unreal связывается с функциями C++.
    // Например: W/S — движение, R — расчёт маршрута, F — доставка.
    Super::SetupPlayerInputComponent(IC);
    IC->BindAxis(TEXT("MoveForward"),this,&ARescueDronePawn::MoveForward);
    IC->BindAxis(TEXT("MoveRight"),this,&ARescueDronePawn::MoveRight);
    IC->BindAxis(TEXT("MoveUp"),this,&ARescueDronePawn::MoveUp);
    IC->BindAxis(TEXT("Turn"),this,&ARescueDronePawn::Turn);
    IC->BindAction(TEXT("PlanRoute"),IE_Pressed,this,&ARescueDronePawn::PlanRoute);
    IC->BindAction(TEXT("Deliver"),IE_Pressed,this,&ARescueDronePawn::TryDeliver);
    IC->BindAction(TEXT("Boost"),IE_Pressed,this,&ARescueDronePawn::BoostPressed);
    IC->BindAction(TEXT("Boost"),IE_Released,this,&ARescueDronePawn::BoostReleased);
    IC->BindAction(TEXT("RestartMission"),IE_Pressed,this,&ARescueDronePawn::RestartMission);
    IC->BindAction(TEXT("StartMission"),IE_Pressed,this,&ARescueDronePawn::StartMission);
    FInputActionBinding& PauseBinding=IC->BindAction(TEXT("PauseMission"),IE_Pressed,this,&ARescueDronePawn::TogglePause); PauseBinding.bExecuteWhenPaused=true;
    IC->BindAction(TEXT("DifficultyEasy"),IE_Pressed,this,&ARescueDronePawn::SetEasyDifficulty);
    IC->BindAction(TEXT("DifficultyNormal"),IE_Pressed,this,&ARescueDronePawn::SetNormalDifficulty);
    IC->BindAction(TEXT("DifficultyHard"),IE_Pressed,this,&ARescueDronePawn::SetHardDifficulty);
    IC->BindAction(TEXT("NextCargo"),IE_Pressed,this,&ARescueDronePawn::NextCargo);
}

void ARescueDronePawn::MoveForward(float V){if(bGameStarted&&!bPaused&&Battery>0&&!bMissionEnded) AddMovementInput(GetActorForwardVector(),V);}
void ARescueDronePawn::MoveRight(float V){if(bGameStarted&&!bPaused&&Battery>0&&!bMissionEnded) AddMovementInput(GetActorRightVector(),V);}
void ARescueDronePawn::MoveUp(float V){if(bGameStarted&&!bPaused&&Battery>0&&!bMissionEnded) AddMovementInput(FVector::UpVector,V);}
void ARescueDronePawn::Turn(float V){AddControllerYawInput(V*.65f);}
void ARescueDronePawn::BoostPressed(){bBoosting=true;Movement->MaxSpeed=1400.f;}
void ARescueDronePawn::BoostReleased(){bBoosting=false;Movement->MaxSpeed=900.f;}

void ARescueDronePawn::ApplyDifficulty(float Time,float Drain,const FString& Name){if(!bGameStarted){MissionTime=Time;BatteryDrainMultiplier=Drain;DifficultyName=Name;}}
void ARescueDronePawn::SetEasyDifficulty(){ApplyDifficulty(330.f,.7f,TEXT("EASY"));}
void ARescueDronePawn::SetNormalDifficulty(){ApplyDifficulty(240.f,1.f,TEXT("NORMAL"));}
void ARescueDronePawn::SetHardDifficulty(){ApplyDifficulty(170.f,1.45f,TEXT("HARD"));}
void ARescueDronePawn::StartMission(){if(!bGameStarted){bGameStarted=true;if(APlayerController* PC=Cast<APlayerController>(GetController())){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}}}
void ARescueDronePawn::StartMissionFromUI(){StartMission();}
void ARescueDronePawn::RestartMissionFromUI(){RestartMission();if(APlayerController* PC=Cast<APlayerController>(GetController())){PC->bShowMouseCursor=true;PC->SetInputMode(FInputModeGameAndUI());}}
void ARescueDronePawn::TogglePause(){if(bGameStarted&&!bMissionEnded){bPaused=!bPaused;UGameplayStatics::SetGamePaused(this,bPaused);}}

FString ARescueDronePawn::GetCargoName() const{static const TCHAR* N[]={TEXT("MEDICINE"),TEXT("OXYGEN"),TEXT("WATER")};return N[FMath::Clamp(LoadedCargoType,0,2)];}
FString ARescueDronePawn::GetRequiredCargoName() const{static const TCHAR* N[]={TEXT("MEDICINE"),TEXT("OXYGEN"),TEXT("WATER")};return N[RequiredCargo.IsValidIndex(SelectedTarget)?FMath::Clamp(RequiredCargo[SelectedTarget],0,2):0];}
FString ARescueDronePawn::GetNetworkStatus() const{TArray<AActor*> F;UGameplayStatics::GetAllActorsOfClass(this,ADijkstraVisualizer::StaticClass(),F);if(F.Num()){const ADijkstraVisualizer* V=Cast<ADijkstraVisualizer>(F[0]);return FString::Printf(TEXT("NETWORK %d/12"),V->GetDiscoveredCount());}return TEXT("NETWORK OFFLINE");}
FString ARescueDronePawn::GetFinalRank() const{if(!bMissionEnded)return TEXT("");if(RescuedCount>=3&&Score>=3500)return TEXT("S");if(RescuedCount>=3)return TEXT("A");if(RescuedCount==2)return TEXT("B");if(RescuedCount==1)return TEXT("C");return TEXT("F");}
float ARescueDronePawn::GetSurvivorHealth() const{return SurvivorHealth.IsValidIndex(SelectedTarget)?SurvivorHealth[SelectedTarget]:0.f;}
void ARescueDronePawn::NextTarget(){for(int32 S=0;S<SurvivorRescued.Num();S++){SelectedTarget=(SelectedTarget+1)%SurvivorRescued.Num();if(!SurvivorRescued[SelectedTarget]&&SurvivorHealth[SelectedTarget]>0){UpdateSelectedTarget();break;}}}
void ARescueDronePawn::NextCargo(){if(FVector::Dist(GetActorLocation(),BasePoint)<190.f){LoadedCargoType=(LoadedCargoType+1)%3;if(GEngine)GEngine->AddOnScreenDebugMessage(75,2.f,FColor::Cyan,FString::Printf(TEXT("CARGO LOADED: %s"),*GetCargoName()));}else if(GEngine)GEngine->AddOnScreenDebugMessage(75,3.f,FColor::Yellow,TEXT("Return to base to change cargo."));}
void ARescueDronePawn::UpdateSelectedTarget(){DeliveryPoint=DeliveryPoints[SelectedTarget];TArray<AActor*> F;UGameplayStatics::GetAllActorsOfClass(this,ADijkstraVisualizer::StaticClass(),F);if(F.Num())Cast<ADijkstraVisualizer>(F[0])->SetGoalNode(TargetNodes[SelectedTarget]);}

void ARescueDronePawn::ResetMissionState()
{
    // При перезапуске сохраняем выбранный уровень сложности и возвращаем
    // соответствующее ему исходное время миссии.
    if(DifficultyName==TEXT("EASY")) MissionTime=330.f;
    else if(DifficultyName==TEXT("HARD")) MissionTime=170.f;
    else MissionTime=240.f;
    Battery=100.f; Integrity=100.f; Score=0; RescuedCount=0; StormSafeRadius=2300.f;
    DeliveryStreak=0; bMissionEnded=false; bBoosting=false; Movement->MaxSpeed=900.f; MissionEndReason=TEXT("OPERATION COMPLETE");
    bGameStarted=false; bPaused=false; UGameplayStatics::SetGamePaused(this,false);
    SurvivorHealth={100.f,100.f,100.f}; SurvivorRescued={false,false,false}; SelectedTarget=0; LoadedCargoType=0;
    SetActorLocation(BasePoint+FVector(0,0,20)); SetActorRotation(FRotator::ZeroRotator);
    SelectCurrentTarget();
}

void ARescueDronePawn::RestartMission()
{
    ResetMissionState();
    if(GEngine) GEngine->AddOnScreenDebugMessage(61,4.f,FColor::White,TEXT("MISSION RESTARTED"));
}

void ARescueDronePawn::PlanRoute()
{
    // По нажатию R дрон находит объект городской сети и просит его
    // заново вычислить маршрут алгоритмом Дейкстры.
    TArray<AActor*> Found; UGameplayStatics::GetAllActorsOfClass(this,ADijkstraVisualizer::StaticClass(),Found);
    if(Found.Num()) Cast<ADijkstraVisualizer>(Found[0])->RecalculateRoute();
}

void ARescueDronePawn::SelectCurrentTarget()
{
    // Выбираем пострадавшего, сохраняем его координаты и передаём
    // соответствующую конечную вершину системе построения маршрута.
    if(SelectedTarget>=DeliveryPoints.Num()) return;
    DeliveryPoint=DeliveryPoints[SelectedTarget];
    TArray<AActor*> Found; UGameplayStatics::GetAllActorsOfClass(this,ADijkstraVisualizer::StaticClass(),Found);
    if(Found.Num())Cast<ADijkstraVisualizer>(Found[0])->SetGoalNode(TargetNodes[SelectedTarget]);
    if(GEngine) GEngine->AddOnScreenDebugMessage(42,5.f,FColor::Cyan,
        FString::Printf(TEXT("RESCUE TARGET %d: required cargo %s"),SelectedTarget+1,*GetRequiredCargoName()));
}

void ARescueDronePawn::TryDeliver()
{
    // Доставка выполняется по нажатию F. Сначала проверяется правильный тип
    // груза, затем расстояние до цели и безопасная скорость посадки.
    const float Distance=FVector::Dist(GetActorLocation(),DeliveryPoint);
    if(RequiredCargo.IsValidIndex(SelectedTarget)&&LoadedCargoType!=RequiredCargo[SelectedTarget]){
        if(GEngine)GEngine->AddOnScreenDebugMessage(76,4.f,FColor::Red,TEXT("WRONG CARGO TYPE — return to base")); return;
    }
    if(Distance<180.f && GetVelocity().Size()<170.f){
        // Успешная доставка: отмечаем спасённого, начисляем очки и время.
        SurvivorRescued[SelectedTarget]=true; RescuedCount++; DeliveryStreak++;
        Score+=500+DeliveryStreak*150+FMath::Max(0,FMath::CeilToInt(MissionTime))*5+FMath::Max(0,FMath::CeilToInt(Battery))*2;
        MissionTime+=25.f;
        if(RescuedCount>=DeliveryPoints.Num()){
            // Условие победы — спасены все пострадавшие.
            bMissionEnded=true;MissionEndReason=TEXT("ALL SURVIVORS RESCUED");if(APlayerController* PC=Cast<APlayerController>(GetController())){PC->bShowMouseCursor=true;PC->SetInputMode(FInputModeGameAndUI());}
            if(GEngine) GEngine->AddOnScreenDebugMessage(40,30.f,FColor::Green,
                FString::Printf(TEXT("ALL SURVIVORS RESCUED! FINAL SCORE: %d"),Score));
        } else {
            if(GEngine) GEngine->AddOnScreenDebugMessage(40,5.f,FColor::Green,TEXT("DELIVERY COMPLETE! +time bonus"));
            NextTarget();
        }
    } else if(Distance<180.f && GEngine) {
        GEngine->AddOnScreenDebugMessage(41,3.f,FColor::Yellow,TEXT("Slow down for a safe landing."));
    } else if(GEngine) GEngine->AddOnScreenDebugMessage(41,3.f,FColor::Yellow,TEXT("Move closer to the green delivery beacon."));
}

void ARescueDronePawn::Tick(float Dt)
{
    // Tick вызывается каждый кадр. Здесь обновляются таймеры, вращение винтов,
    // опасные зоны, батарея, прочность, время миссии и состояние пострадавших.
    Super::Tick(Dt);
    HitCooldown=FMath::Max(0.f,HitCooldown-Dt);
    for(int32 i=0;i<Rotors.Num();i++) Rotors[i]->AddLocalRotation(FRotator(0,Dt*(i%2?1900.f:-1900.f),0));
    for(int32 i=0;i<TailRotors.Num();i++) TailRotors[i]->AddLocalRotation(FRotator(Dt*(i%2?2100.f:-2100.f),0,0));
    DrawDebugSphere(GetWorld(),DeliveryPoint,110.f,20,FColor::Green,false,0.f,0,8.f);
    DrawDebugCylinder(GetWorld(),DeliveryPoint-FVector(0,0,90),DeliveryPoint+FVector(0,0,260),110.f,20,FColor(0,255,100),false,0.f,0,3.f);
    DrawDebugCylinder(GetWorld(),BasePoint-FVector(0,0,90),BasePoint+FVector(0,0,220),100.f,20,FColor::Cyan,false,0.f,0,3.f);
    DrawDebugDirectionalArrow(GetWorld(),GetActorLocation()+FVector(0,0,180),DeliveryPoint+FVector(0,0,180),90.f,FColor::Green,false,0.f,0,5.f);
    bool bInHazard=false;
    for(const FVector& Hazard:HazardZones){
        DrawDebugCircle(GetWorld(),Hazard-FVector(0,0,130),380.f,48,FColor(255,45,10),false,0.f,0,8.f,FVector(1,0,0),FVector(0,1,0),false);
        if(FVector::Dist(GetActorLocation(),Hazard)<380.f){bInHazard=true;Integrity-=Dt*7.f;Battery-=Dt*3.f;}
    }
    if(bInHazard&&GEngine)GEngine->AddOnScreenDebugMessage(62,0.f,FColor::Red,TEXT("DANGER ZONE: heat damage!"));
    if(bGameStarted&&!bPaused&&!bMissionEnded){
        MissionTime-=Dt;
        StormSafeRadius=FMath::Max(1150.f,StormSafeRadius-Dt*3.2f);
        if(FVector::Dist2D(GetActorLocation(),FVector::ZeroVector)>StormSafeRadius){Integrity-=Dt*5.f;Battery-=Dt*1.5f;if(GEngine)GEngine->AddOnScreenDebugMessage(80,0.f,FColor::Purple,TEXT("TOXIC STORM — return inside the safe zone!"));}
        int32 LivingSurvivors=0;
        for(int32 i=0;i<SurvivorHealth.Num();i++)if(!SurvivorRescued[i]){SurvivorHealth[i]=FMath::Max(0.f,SurvivorHealth[i]-Dt*(i==SelectedTarget?.45f:.28f));if(SurvivorHealth[i]>0.f)LivingSurvivors++;}
        if(GetVelocity().SizeSquared()>100.f) Battery-=Dt*(bBoosting?2.5f:.75f)*BatteryDrainMultiplier;
        if(MissionTime<=0||Battery<=0||Integrity<=0||LivingSurvivors==0){bMissionEnded=true;if(Integrity<=0)MissionEndReason=TEXT("YOU CRASHED — HELICOPTER TOOK TOO MUCH DAMAGE");else if(Battery<=0)MissionEndReason=TEXT("HELICOPTER LOST — FUEL DEPLETED");else if(LivingSurvivors==0)MissionEndReason=TEXT("MISSION FAILED — SURVIVORS WERE LOST");else MissionEndReason=TEXT("MISSION FAILED — TIME EXPIRED");if(APlayerController* PC=Cast<APlayerController>(GetController())){PC->bShowMouseCursor=true;PC->SetInputMode(FInputModeGameAndUI());}if(GEngine)GEngine->AddOnScreenDebugMessage(40,30.f,FColor::Red,MissionEndReason);}
    }
}
