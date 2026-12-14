#include "DijkstraGameMode.h"
#include "DijkstraVisualizer.h"
#include "RescueDronePawn.h"

ADijkstraGameMode::ADijkstraGameMode()
{
    // Назначаем созданный нами C++ класс дрона главным управляемым персонажем.
    DefaultPawnClass = ARescueDronePawn::StaticClass();
    HUDClass = nullptr;
}

void ADijkstraGameMode::BeginPlay()
{
    Super::BeginPlay();

    // При старте уровня создаём объект, который строит город, граф дорог,
    // опасные зоны и визуально показывает рассчитанный маршрут.
    GetWorld()->SpawnActor<ADijkstraVisualizer>(FVector::ZeroVector, FRotator::ZeroRotator);
}
