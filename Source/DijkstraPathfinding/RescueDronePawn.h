#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RescueDronePawn.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UFloatingPawnMovement;
class UStaticMeshComponent;
class UPointLightComponent;
class URescueHUDWidget;

UCLASS()
class DIJKSTRAPATHFINDING_API ARescueDronePawn : public APawn
{
    GENERATED_BODY()
public:
    ARescueDronePawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    float GetBattery() const { return Battery; }
    float GetIntegrity() const { return Integrity; }
    float GetMissionTime() const { return MissionTime; }
    int32 GetScore() const { return Score; }
    int32 GetDeliveryNumber() const { return FMath::Min(RescuedCount+1,3); }
    float GetTargetDistance() const { return FVector::Dist(GetActorLocation(),DeliveryPoint)/100.f; }
    bool IsMissionEnded() const { return bMissionEnded; }
    bool HasMissionStarted() const { return bGameStarted; }
    bool IsMissionPaused() const { return bPaused; }
    FString GetDifficultyName() const { return DifficultyName; }
    FString GetCargoName() const;
    FString GetRequiredCargoName() const;
    float GetSurvivorHealth() const;
    int32 GetSelectedTarget() const { return SelectedTarget; }
    FString GetNetworkStatus() const;
    FString GetFinalRank() const;
    float GetStormRadius() const { return StormSafeRadius/100.f; }
    float GetProgressPercent() const { return RescuedCount/3.f*100.f; }
    float GetDamageTaken() const { return FMath::Clamp(100.f-Integrity,0.f,100.f); }
    FString GetEndReason() const { return MissionEndReason; }
    void StartMissionFromUI();
    void RestartMissionFromUI();

private:
    UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Body;
    UPROPERTY(VisibleAnywhere) USpringArmComponent* SpringArm;
    UPROPERTY(VisibleAnywhere) UCameraComponent* Camera;
    UPROPERTY(VisibleAnywhere) UFloatingPawnMovement* Movement;
    UPROPERTY(VisibleAnywhere) TArray<UStaticMeshComponent*> Rotors;
    UPROPERTY(VisibleAnywhere) TArray<UStaticMeshComponent*> TailRotors;
    UPROPERTY(VisibleAnywhere) TArray<UStaticMeshComponent*> HelicopterParts;
    UPROPERTY(VisibleAnywhere) UPointLightComponent* NavigationLight;
    UPROPERTY() URescueHUDWidget* HUDWidget;
    float Battery = 100.f;
    float Integrity = 100.f;
    float HitCooldown = 0.f;
    float StormSafeRadius = 2300.f;
    float MissionTime = 240.f;
    bool bBoosting = false;
    bool bMissionEnded = false;
    TArray<FVector> DeliveryPoints;
    TArray<int32> TargetNodes;
    int32 RescuedCount = 0;
    int32 Score = 0;
    int32 DeliveryStreak = 0;
    bool bGameStarted = false;
    bool bPaused = false;
    float BatteryDrainMultiplier = 1.f;
    FString DifficultyName = TEXT("NORMAL");
    FString MissionEndReason = TEXT("OPERATION COMPLETE");
    FVector BasePoint = FVector(-1200.f,-600.f,135.f);
    TArray<FVector> HazardZones;
    TArray<float> SurvivorHealth;
    TArray<int32> RequiredCargo;
    TArray<bool> SurvivorRescued;
    int32 SelectedTarget = 0;
    int32 LoadedCargoType = 0;
    FVector DeliveryPoint = FVector(560.f,120.f,135.f);

    void MoveForward(float Value);
    void MoveRight(float Value);
    void MoveUp(float Value);
    void Turn(float Value);
    void PlanRoute();
    void TryDeliver();
    void BoostPressed();
    void BoostReleased();
    void SelectCurrentTarget();
    void RestartMission();
    void ResetMissionState();
    void StartMission();
    void TogglePause();
    void SetEasyDifficulty();
    void SetNormalDifficulty();
    void SetHardDifficulty();
    void ApplyDifficulty(float Time,float Drain,const FString& Name);
    void NextTarget();
    void NextCargo();
    void UpdateSelectedTarget();
    UFUNCTION() void OnDroneHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit);
};
