#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetScaleGlobe.generated.h"
class UProceduralMeshComponent;
class FScaleState;
class FSceneViewFamily;
UCLASS(Transient, NotPlaceable)
class APlanetScaleGlobe final : public AActor {
    GENERATED_BODY()
public:
    APlanetScaleGlobe();
    virtual ~APlanetScaleGlobe() override;
    virtual void Destroyed() override;
    void Advance();
    bool Initialize(FString& Error);
    bool Travel(double Latitude,double Longitude,double Altitude,FString& Error);
    FString Status() const;
    FString AuditGeometry() const;
    FString InjectCollisionFailure();
    bool BeginPendingCookStopProbe();
    FString StartSurfaceQuery(double Latitude,double Longitude,double TiltDegrees=0);
    FString SurfaceQueryResult();
    FString StartFlight(const FString& Route,double Duration,bool MeasureTransitions=false);
    void QueueTransitionProbe();
    void CollectTransitionProbe();
    FString FlightResult() const;
    void ObserveScaleView(FSceneViewFamily& Family);
    void AdvanceFlight();
    UFUNCTION(CallInEditor,Category="Planet scale|Travel") void Orbit();
    UFUNCTION(CallInEditor,Category="Planet scale|Travel") void ApproachCrater();
    UFUNCTION(CallInEditor,Category="Planet scale|Travel") void LowPass();
    UFUNCTION(CallInEditor,Category="Planet scale|Travel") void CrossFaceEdge();
    UFUNCTION(CallInEditor,Category="Planet scale|Travel") void OppositeSide();
    UPROPERTY(EditAnywhere,Category="Planet scale|Controls") bool FollowCamera=true;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") double ReferenceRadiusMetres=6371000;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") double AltitudeMetres=0;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") int32 PublishedRevisions=0;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") int32 CommittedTiles=0;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") double LastBuildMilliseconds=0;
    UPROPERTY(VisibleAnywhere,Category="Planet scale|Measurements") FString State=TEXT("starting");
private:
    UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Active;
    UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Pending;
    TSharedPtr<FScaleState> Work;
};
