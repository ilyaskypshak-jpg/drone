#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DijkstraGameMode.generated.h"

UCLASS()
class DIJKSTRAPATHFINDING_API ADijkstraGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADijkstraGameMode();
    virtual void BeginPlay() override;
};
