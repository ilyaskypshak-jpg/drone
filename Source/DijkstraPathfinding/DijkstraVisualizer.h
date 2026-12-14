#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DijkstraVisualizer.generated.h"

class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UTextRenderComponent;

USTRUCT()
struct FGraphNode
{
    GENERATED_BODY()
    FVector Position = FVector::ZeroVector;
    TArray<int32> Neighbors;
};

UCLASS()
class DIJKSTRAPATHFINDING_API ADijkstraVisualizer : public AActor
{
    GENERATED_BODY()
public:
    ADijkstraVisualizer();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void RecalculateRoute();
    void SetGoalNode(int32 NewGoal);
    int32 GetDiscoveredCount() const { return DiscoveredNodes.Num(); }

private:
    UPROPERTY() UCameraComponent* Camera;
    UPROPERTY() TArray<UStaticMeshComponent*> SceneMeshes;
    UPROPERTY() TArray<UStaticMeshComponent*> NodeMeshes;
    UPROPERTY() UStaticMesh* CubeMesh;
    UPROPERTY() UStaticMesh* SphereMesh;
    UPROPERTY() UStaticMesh* CylinderMesh;
    UPROPERTY() UStaticMeshComponent* DroneMesh;
    TArray<FGraphNode> Graph;
    TArray<int32> ShortestPath;
    TSet<int32> DiscoveredNodes;
    bool bRouteReady = false;
    int32 GoalNode = 8;

    void BuildGraph();
    void RunDijkstra(int32 Start, int32 Goal);
    void BuildScene();
    void AddMesh(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color, const FString& Label);
    UMaterialInterface* MakeMaterial(const FLinearColor& Color);
};
