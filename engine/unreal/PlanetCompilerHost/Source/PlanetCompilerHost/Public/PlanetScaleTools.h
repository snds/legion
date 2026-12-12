#pragma once
#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"
#include "PlanetScaleTools.generated.h"
UCLASS(BlueprintType,Hidden)
class UPlanetScaleTools : public UToolsetDefinition {
    GENERATED_BODY()
public:
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleGlobe();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleGlobeStatus();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString TravelScaleGlobe(double Latitude=90,double Longitude=0,double AltitudeM=20000000);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StopScaleGlobe();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleFlight(FString Route=TEXT("descent"),double DurationSeconds=20,bool MeasureTransitions=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleFlightResult();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString AuditScaleGlobe();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleSurfaceQuery(double Latitude=90,double Longitude=0,double TiltDegrees=0);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleSurfaceQueryResult();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString InjectScaleCollisionFailure();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StopScaleGlobeWithPendingCollisionCook();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleMorphProbe(bool CancelImmediately=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphProbeResult();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString CancelScaleMorphProbe();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleMorphCostProbe(bool Retarget=false,bool Retire=false,bool FailRetirementCook=false,bool CancelRetirementCook=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphCostProbeResult();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString CancelScaleMorphCostProbe();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphCostTracePage(int32 Frame=0,int32 Offset=0,int32 Limit=32);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartScaleMorphPlayback(bool DelayMidpoint=false,bool RecoverCapacity=false,bool RejectRecoveryCook=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphPlaybackResult();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphPlaybackPage(int32 Offset=0,int32 Limit=16);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString CancelScaleMorphPlayback();
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphPlaybackRenderPage(int32 Offset=0,int32 Limit=64);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString InterruptScaleMorphPlayback(bool RejectCandidate=false,bool ContinueReversal=false,bool RejectHandover=false,bool StageReplacement=false,bool RejectStageCook=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString RetireScaleMorphEndpoint(bool RejectCook=false,bool RejectHandover=false);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString QueueScaleMorphDestination(double Latitude=89.75,double Longitude=40,double AboveSurfaceM=500);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetScaleMorphInterruptedPage(int32 Offset=0,int32 Limit=16);
    static bool HasMorphPlayback();
    static void DrainMorphPlayback();
    static bool HasScaleGlobe();
    static bool HasMorphProbe();
    static bool HasMorphCostProbe();
    static void DrainMorphProbe();
    static void DrainMorphCostProbe();
    static void Shutdown();
};
