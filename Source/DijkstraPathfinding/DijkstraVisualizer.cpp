#include "DijkstraVisualizer.h"
#include "RescueDronePawn.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

ADijkstraVisualizer::ADijkstraVisualizer()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(FVector(-1350.f, -1150.f, 1100.f));
    Camera->SetRelativeRotation(FRotator(-32.f, 42.f, 0.f));
    Camera->FieldOfView = 58.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    CubeMesh = Cube.Object;
    SphereMesh = Sphere.Object;
    CylinderMesh = Cylinder.Object;
}

void ADijkstraVisualizer::BeginPlay()
{
    Super::BeginPlay();
    BuildGraph();
    // В итоговой версии вся городская сеть доступна сразу, без отдельного сканирования.
    for(int32 i=0;i<Graph.Num();i++) DiscoveredNodes.Add(i);
    BuildScene();
    // The player camera is owned by the controllable rescue drone pawn.
    if (GEngine) GEngine->AddOnScreenDebugMessage(10, 8.f, FColor::Cyan,
        TEXT("RESCUE HELICOPTER: choose cargo, calculate a route, then fly to the target"));
}

void ADijkstraVisualizer::BuildGraph()
{
    // Город представлен графом. Координаты ниже — это 12 вершин графа,
    // расположенных в игровом мире. Вершины будут соединены дорогами-рёбрами.
    const FVector P[] = {
        {-1200,-600,60}, {-700,-700,60}, {-200,-720,60}, {360,-600,60}, {1040,-520,60},
        {-1000,80,60}, {-380,40,60}, {300,120,60}, {1120,240,60},
        {-820,720,60}, {-120,700,60}, {600,720,60}
    };
    Graph.SetNum(12);
    for (int32 i=0;i<12;i++) Graph[i].Position=P[i];

    // Link(A, B) создаёт двустороннюю дорогу: из A можно попасть в B,
    // а из B — обратно в A. Neighbors хранит список соседей каждой вершины.
    auto Link=[this](int32 A,int32 B){ Graph[A].Neighbors.Add(B); Graph[B].Neighbors.Add(A); };
    Link(0,1); Link(0,5); Link(1,2); Link(1,5); Link(2,3); Link(2,6); Link(3,4); Link(3,7);
    Link(4,8); Link(5,6); Link(5,9); Link(6,7); Link(6,10); Link(7,8); Link(7,10); Link(7,11);
    Link(8,11); Link(9,10); Link(10,11);
}

void ADijkstraVisualizer::RunDijkstra(int32 Start, int32 Goal)
{
    // ГЛАВНАЯ ФУНКЦИЯ ПРОЕКТА — АЛГОРИТМ ДЕЙКСТРЫ.
    // Start — начальная вершина около дрона, Goal — вершина пострадавшего.
    ShortestPath.Reset();
    const int32 N=Graph.Num();

    // Dist[i] — лучшая найденная стоимость пути от Start до вершины i.
    // Сначала все расстояния равны бесконечности, кроме стартовой вершины.
    TArray<float> Dist; Dist.Init(TNumericLimits<float>::Max(),N);

    // Prev[i] — предыдущая вершина оптимального маршрута.
    // После завершения алгоритма этот массив позволит восстановить весь путь.
    TArray<int32> Prev; Prev.Init(INDEX_NONE,N);

    // Visited отмечает вершины, для которых минимальное расстояние уже найдено.
    TArray<bool> Visited; Visited.Init(false,N);
    Dist[Start]=0.f;
    for(int32 Step=0;Step<N;Step++) {
        // Ищем ещё не посещённую вершину с минимальным расстоянием.
        int32 U=INDEX_NONE; float Best=TNumericLimits<float>::Max();
        for(int32 i=0;i<N;i++) if(!Visited[i] && Dist[i]<Best){Best=Dist[i];U=i;}
        if(U==INDEX_NONE || U==Goal) break;
        Visited[U]=true;
        for(int32 V:Graph[U].Neighbors){
            // Базовый вес ребра — реальное расстояние между двумя точками города.
            float Weight=FVector::Distance(Graph[U].Position,Graph[V].Position);
            const FVector Mid=(Graph[U].Position+Graph[V].Position)*.5f;
            const bool bDanger=FVector::Dist2D(Mid,FVector(-160,-310,0))<420.f||FVector::Dist2D(Mid,FVector(570,350,0))<420.f;

            // Опасный участок получает больший вес, поэтому Дейкстра предпочитает
            // безопасную дорогу, если она доступна.
            if(bDanger) Weight*=4.f;

            // Релаксация ребра: если новый путь дешевле, запоминаем его стоимость
            // и вершину U как предыдущую для вершины V.
            const float Alt=Dist[U]+Weight;
            if(Alt<Dist[V]){Dist[V]=Alt;Prev[V]=U;}
        }
    }

    // Восстанавливаем готовый маршрут от цели к старту через массив Prev.
    for(int32 At=Goal;At!=INDEX_NONE;At=Prev[At]) ShortestPath.Insert(At,0);
    bRouteReady = ShortestPath.Num() > 1 && ShortestPath[0] == Start;
}

void ADijkstraVisualizer::RecalculateRoute()
{
    // Находим вершину графа, ближайшую к текущему положению дрона,
    // и запускаем Дейкстру от неё до выбранной цели.
    int32 Start=0; float Best=TNumericLimits<float>::Max();
    const APawn* PlayerPawn=UGameplayStatics::GetPlayerPawn(this,0);
    const FVector DronePos=PlayerPawn?PlayerPawn->GetActorLocation():(DroneMesh?DroneMesh->GetRelativeLocation():Graph[0].Position);
    for(int32 i=0;i<Graph.Num();i++){
        const float D=FVector::DistSquared2D(DronePos,Graph[i].Position);
        if(D<Best){Best=D;Start=i;}
    }
    RunDijkstra(Start,GoalNode);
    if(GEngine) GEngine->AddOnScreenDebugMessage(11,3.f,bRouteReady?FColor::Green:FColor::Red,
        bRouteReady?TEXT("Route calculated. Follow the green path."):TEXT("No safe route available!"));
}

void ADijkstraVisualizer::SetGoalNode(int32 NewGoal)
{
    GoalNode=FMath::Clamp(NewGoal,0,Graph.Num()-1);
    ShortestPath.Reset(); bRouteReady=false;
}

UMaterialInterface* ADijkstraVisualizer::MakeMaterial(const FLinearColor& Color)
{
    UMaterialInterface* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    UMaterialInstanceDynamic* Mat=UMaterialInstanceDynamic::Create(Base,this);
    Mat->SetVectorParameterValue(TEXT("Color"),Color);
    return Mat;
}

void ADijkstraVisualizer::AddMesh(UStaticMesh* Mesh,const FVector& Location,const FVector& Scale,const FLinearColor& Color,const FString& Label)
{
    UStaticMeshComponent* C=NewObject<UStaticMeshComponent>(this,*Label);
    C->RegisterComponent(); C->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);
    C->SetStaticMesh(Mesh); C->SetRelativeLocation(Location); C->SetRelativeScale3D(Scale);
    C->SetMaterial(0,MakeMaterial(Color)); SceneMeshes.Add(C);
}

void ADijkstraVisualizer::BuildScene()
{
    UDirectionalLightComponent* Moon=NewObject<UDirectionalLightComponent>(this,TEXT("CityMoon"));Moon->RegisterComponent();Moon->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);Moon->SetRelativeRotation(FRotator(-48.f,-35.f,0));Moon->SetLightColor(FLinearColor(.32f,.48f,1.f));Moon->SetIntensity(4.2f);Moon->SetCastShadows(true);
    USkyLightComponent* Sky=NewObject<USkyLightComponent>(this,TEXT("CitySky"));Sky->RegisterComponent();Sky->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);Sky->SetIntensity(1.15f);Sky->SetLightColor(FLinearColor(.12f,.2f,.38f));
    UExponentialHeightFogComponent* Fog=NewObject<UExponentialHeightFogComponent>(this,TEXT("CityFog"));Fog->RegisterComponent();Fog->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);Fog->SetFogDensity(.012f);Fog->SetFogHeightFalloff(.18f);Fog->SetFogInscatteringColor(FLinearColor(.025f,.07f,.14f));
    AddMesh(CubeMesh,{0,0,-35},{38,28,.7f},FLinearColor(.025f,.035f,.055f),TEXT("Floor"));
    if(UMaterialInterface* Ground=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/Materials/M_Ground.M_Ground")))SceneMeshes.Last()->SetMaterial(0,Ground);
    UMaterialInterface* HazardMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/Materials/M_Hazard.M_Hazard"));
    UMaterialInterface* BuildingMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/Materials/M_Building.M_Building"));
    for(int32 A=0;A<Graph.Num();A++)for(int32 B:Graph[A].Neighbors)if(A<B){
        const FVector Start=Graph[A].Position,End=Graph[B].Position,Mid=(Start+End)*.5f;const FVector Delta=End-Start;const float Length=Delta.Size2D();const float Yaw=FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X));
        AddMesh(CubeMesh,Mid+FVector(0,0,-2),{Length/100.f,2.5f,.12f},FLinearColor(.018f,.025f,.04f),FString::Printf(TEXT("Road_%d_%d"),A,B));SceneMeshes.Last()->SetRelativeRotation(FRotator(0,Yaw,0));
        AddMesh(CubeMesh,Mid+FVector(0,0,8),{Length/100.f,.035f,.018f},FLinearColor(.02f,.75f,1.f),FString::Printf(TEXT("LaneGlow_%d_%d"),A,B));SceneMeshes.Last()->SetRelativeRotation(FRotator(0,Yaw,0));
        const FVector Side=FVector(-Delta.Y,Delta.X,0).GetSafeNormal();
        for(float Sign:{-1.f,1.f}){AddMesh(CubeMesh,Mid+Side*Sign*310.f+FVector(0,0,8),{Length/100.f,.32f,.16f},FLinearColor(.12f,.14f,.18f),FString::Printf(TEXT("Sidewalk_%d_%d_%d"),A,B,Sign>0));SceneMeshes.Last()->SetRelativeRotation(FRotator(0,Yaw,0));}
    }
    const FVector DisasterSites[]={{-160,-310,0},{570,350,0}};
    for(int32 Site=0;Site<2;Site++){
        const FVector P=DisasterSites[Site];
        AddMesh(CubeMesh,P+FVector(0,0,150),{2.4f,1.8f,3.f},FLinearColor(.08f,.09f,.11f),FString::Printf(TEXT("CollapsedStructure_%d"),Site));
        if(BuildingMaterial)SceneMeshes.Last()->SetMaterial(0,BuildingMaterial);
        SceneMeshes.Last()->SetRelativeRotation(FRotator(Site?12.f:-16.f,Site?18.f:-22.f,Site?7.f:-9.f));
        for(int32 R=0;R<8;R++){
            const float A=R*PI/4.f; const FVector Rubble=P+FVector(FMath::Cos(A)*250.f,FMath::Sin(A)*190.f,35.f+R*5.f);
            AddMesh(R%2?CubeMesh:CylinderMesh,Rubble,FVector(.45f+R*.05f,.35f,.28f),FLinearColor(.12f,.13f,.15f),FString::Printf(TEXT("Rubble_%d_%d"),Site,R));
            SceneMeshes.Last()->SetRelativeRotation(FRotator(R*9.f,R*31.f,R*13.f));
        }
        for(int32 B=0;B<4;B++){
            const float Side=B<2?-1.f:1.f;
            AddMesh(CubeMesh,P+FVector(Side*330.f,(B%2?1.f:-1.f)*150.f,30.f),{.9f,.12f,.3f},FLinearColor(.8f,.18f,.02f),FString::Printf(TEXT("Barrier_%d_%d"),Site,B));
            if(HazardMaterial)SceneMeshes.Last()->SetMaterial(0,HazardMaterial);
        }
    }
    AddMesh(CubeMesh,{-1200,-600,12},{2.4f,2.4f,.12f},FLinearColor(.05f,.35f,.55f),TEXT("RescueBasePad"));
    if(UMaterialInterface* Hazard=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/Materials/M_Hazard.M_Hazard")))SceneMeshes.Last()->SetMaterial(0,Hazard);
    const FVector EmergencyLights[]={{-160,-310,420},{570,350,420},{1120,240,260},{-1200,-600,260}};
    for(int32 i=0;i<UE_ARRAY_COUNT(EmergencyLights);i++){
        UPointLightComponent* Light=NewObject<UPointLightComponent>(this,*FString::Printf(TEXT("EmergencyLight_%d"),i));
        Light->RegisterComponent(); Light->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);
        Light->SetRelativeLocation(EmergencyLights[i]); Light->SetLightColor(i==2?FLinearColor::Green:FLinearColor::Red);
        Light->SetIntensity(3500.f); Light->SetAttenuationRadius(500.f);
    }
    const FVector Buildings[]={
        {-1750,-1050,520},{-1250,-1080,760},{-720,-1080,440},{-100,-1120,900},{520,-1080,620},{1120,-1060,840},{1700,-1000,540},
        {-1780,-520,880},{-1720,80,600},{-1740,680,980},{-1580,1180,650},
        {-1050,1180,820},{-520,1160,520},{40,1200,940},{650,1160,680},{1220,1180,860},{1740,1050,580},
        {1780,520,920},{1740,-80,640},{1800,-620,1080},
        {-1180,-120,420},{-680,-260,650},{-650,350,500},{-1220,430,720},
        {980,-160,700},{1250,650,540},{850,820,780},{350,-250,460}
    };
    for(int32 i=0;i<UE_ARRAY_COUNT(Buildings);i++){
        const float Width=1.8f+(i%4)*.45f; const float Depth=1.6f+((i+2)%3)*.5f;
        AddMesh(CubeMesh,Buildings[i],{Width,Depth,Buildings[i].Z/50.f},FLinearColor(.04f,.09f,.16f),FString::Printf(TEXT("Building_%d"),i));
        if(BuildingMaterial)SceneMeshes.Last()->SetMaterial(0,BuildingMaterial);
        AddMesh(CubeMesh,FVector(Buildings[i].X,Buildings[i].Y,55.f),{Width*1.18f,Depth*1.18f,1.1f},FLinearColor(.025f,.035f,.055f),FString::Printf(TEXT("Podium_%d"),i));
        if(i%4==0){AddMesh(CubeMesh,Buildings[i]+FVector(0,0,Buildings[i].Z+70.f),{Width*.55f,Depth*.55f,.35f},FLinearColor(.03f,.5f,.8f),FString::Printf(TEXT("RoofLight_%d"),i));}
        if(i%3==0){AddMesh(CylinderMesh,Buildings[i]+FVector(0,0,Buildings[i].Z+145.f),{.18f,.18f,2.6f},FLinearColor(.08f,.1f,.14f),FString::Printf(TEXT("Antenna_%d"),i));AddMesh(SphereMesh,Buildings[i]+FVector(0,0,Buildings[i].Z+280.f),{.12f,.12f,.12f},FLinearColor(1.f,.05f,.03f),FString::Printf(TEXT("AntennaLight_%d"),i));}
        if(i%7==0){AddMesh(CylinderMesh,Buildings[i]+FVector(Width*55.f,0,Buildings[i].Z*.82f),{Width*.55f,Width*.55f,Buildings[i].Z/260.f},FLinearColor(.035f,.08f,.13f),FString::Printf(TEXT("RoundTower_%d"),i));if(BuildingMaterial)SceneMeshes.Last()->SetMaterial(0,BuildingMaterial);}
    }
    const FVector LampPositions[]={{-1450,-820,0},{-950,-760,0},{-450,-780,0},{100,-760,0},{700,-690,0},{1300,-540,0},{-1250,-220,0},{-820,180,0},{-450,300,0},{50,300,0},{520,600,0},{1050,500,0}};
    for(int32 i=0;i<UE_ARRAY_COUNT(LampPositions);i++){
        AddMesh(CylinderMesh,LampPositions[i]+FVector(0,0,145),{.10f,.10f,2.9f},FLinearColor(.05f,.06f,.08f),FString::Printf(TEXT("LampPost_%d"),i));
        UPointLightComponent* StreetLight=NewObject<UPointLightComponent>(this,*FString::Printf(TEXT("StreetLight_%d"),i));StreetLight->RegisterComponent();StreetLight->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);StreetLight->SetRelativeLocation(LampPositions[i]+FVector(0,0,295));StreetLight->SetLightColor(FLinearColor(.25f,.65f,1.f));StreetLight->SetIntensity(1800.f);StreetLight->SetAttenuationRadius(420.f);
    }
    const FVector GreenSpots[]={{-1450,850,0},{-980,970,0},{1450,820,0},{1500,250,0},{-1500,-780,0},{1450,-820,0},{-980,-980,0},{980,-900,0}};
    for(int32 i=0;i<UE_ARRAY_COUNT(GreenSpots);i++){
        AddMesh(CylinderMesh,GreenSpots[i]+FVector(0,0,55),{.32f,.32f,1.1f},FLinearColor(.12f,.07f,.035f),FString::Printf(TEXT("TreeTrunk_%d"),i));
        AddMesh(SphereMesh,GreenSpots[i]+FVector(0,0,185),{.9f,.9f,1.25f},FLinearColor(.025f,.22f,.16f),FString::Printf(TEXT("TreeCrown_%d"),i));
        UPointLightComponent* TreeGlow=NewObject<UPointLightComponent>(this,*FString::Printf(TEXT("TreeGlow_%d"),i));TreeGlow->RegisterComponent();TreeGlow->AttachToComponent(RootComponent,FAttachmentTransformRules::KeepRelativeTransform);TreeGlow->SetRelativeLocation(GreenSpots[i]+FVector(0,0,80));TreeGlow->SetLightColor(FLinearColor(.02f,.45f,.3f));TreeGlow->SetIntensity(650.f);TreeGlow->SetAttenuationRadius(240.f);
    }
    for(int32 i=0;i<Graph.Num();i++){
        const bool Endpoint=(i==0||i==8);
        AddMesh(SphereMesh,Graph[i].Position,Endpoint?FVector(.7f):FVector(.32f),i==0?FLinearColor::Yellow:(i==8?FLinearColor::Green:FLinearColor(.1f,.35f,1.f)),FString::Printf(TEXT("Node_%d"),i));
        NodeMeshes.Add(SceneMeshes.Last()); NodeMeshes.Last()->SetVisibility(DiscoveredNodes.Contains(i));
    }
}

void ADijkstraVisualizer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    for(int32 A=0;A<Graph.Num();A++) for(int32 B:Graph[A].Neighbors) if(A<B&&DiscoveredNodes.Contains(A)&&DiscoveredNodes.Contains(B))
        DrawDebugLine(GetWorld(),Graph[A].Position,Graph[B].Position,FColor(35,90,220),false,0.f,0,5.f);
    for(int32 i=0;i+1<ShortestPath.Num();i++)
        DrawDebugLine(GetWorld(),Graph[ShortestPath[i]].Position+FVector(0,0,18),Graph[ShortestPath[i+1]].Position+FVector(0,0,18),FColor::Green,false,0.f,0,18.f);
    DrawDebugString(GetWorld(),Graph[0].Position+FVector(0,0,90),TEXT("A (START)"),nullptr,FColor::Yellow,0.f,true,1.7f);
    DrawDebugString(GetWorld(),Graph[8].Position+FVector(0,0,90),TEXT("B (GOAL)"),nullptr,FColor::Green,0.f,true,1.7f);
}
