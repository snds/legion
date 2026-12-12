#include "PlanetScaleTools.h"
#include "PlanetScaleGlobe.h"
#include "PlanetCollisionComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "UObject/Package.h"
namespace {TWeakObjectPtr<APlanetScaleGlobe> Owned;}
bool UPlanetScaleTools::HasScaleGlobe(){return Owned.IsValid();}
FString UPlanetScaleTools::StartScaleGlobe(){
    if(HasMorphProbe()||HasMorphCostProbe()||HasMorphPlayback())return TEXT("{\"error\":\"A morph diagnostic owns the test scene\"}");
    if(Owned.IsValid())return Owned->Status();
    if(!GEditor||GEditor->PlayWorld)return TEXT("{\"error\":\"Editor world required\"}");
    auto* W=GEditor->GetEditorWorldContext().World();if(!W)return TEXT("{\"error\":\"No world\"}");
    const bool Dirty=W->GetOutermost()->IsDirty();FActorSpawnParameters P;P.ObjectFlags=RF_Transient|RF_TextExportTransient;P.bTemporaryEditorActor=true;P.bCreateActorPackage=false;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* A=W->SpawnActor<APlanetScaleGlobe>(FVector::ZeroVector,FRotator::ZeroRotator,P);
    FString Error;if(!A||!A->Initialize(Error)){if(A)W->EditorDestroyActor(A,false);return TEXT("{\"error\":\"Could not initialize perspective scale globe\"}");}
    Owned=A;if(!Dirty)W->GetOutermost()->SetDirtyFlag(false);
    GEditor->SelectNone(false,true);GEditor->SelectActor(A,true,true);return A->Status();
}
FString UPlanetScaleTools::GetScaleGlobeStatus(){return Owned.IsValid()?Owned->Status():FString::Printf(TEXT("{\"state\":\"absent\",\"collision_running_jobs\":%d,\"collision_discarded_jobs\":%d}"),UPlanetCollisionComponent::RunningCooks(),UPlanetCollisionComponent::DiscardedCooks());}
FString UPlanetScaleTools::TravelScaleGlobe(double Latitude,double Longitude,double AltitudeM){
    FString Error;if(!Owned.IsValid()||AltitudeM<10||AltitudeM>30000000||!Owned->Travel(Latitude,Longitude,AltitudeM,Error))return TEXT("{\"error\":\"Invalid pose or unavailable viewport\"}");return Owned->Status();
}
FString UPlanetScaleTools::StopScaleGlobe(){if(Owned.IsValid()){auto* A=Owned.Get();A->GetWorld()->EditorDestroyActor(A,false);Owned.Reset();}return TEXT("{\"state\":\"stopped\"}");}
void UPlanetScaleTools::Shutdown(){DrainMorphPlayback();DrainMorphCostProbe();DrainMorphProbe();StopScaleGlobe();UPlanetCollisionComponent::DrainCooks();}

FString UPlanetScaleTools::StartScaleFlight(FString Route,double DurationSeconds,bool MeasureTransitions){return Owned.IsValid()?Owned->StartFlight(Route,DurationSeconds,MeasureTransitions):TEXT("{\"error\":\"Start globe first\"}");}
FString UPlanetScaleTools::GetScaleFlightResult(){return Owned.IsValid()?Owned->FlightResult():TEXT("{\"error\":\"No globe\"}");}

FString UPlanetScaleTools::AuditScaleGlobe(){return Owned.IsValid()?Owned->AuditGeometry():TEXT("{\"error\":\"No globe\"}");}

FString UPlanetScaleTools::StartScaleSurfaceQuery(double Latitude,double Longitude,double TiltDegrees){return Owned.IsValid()?Owned->StartSurfaceQuery(Latitude,Longitude,TiltDegrees):TEXT("{\"error\":\"Start globe first\"}");}
FString UPlanetScaleTools::GetScaleSurfaceQueryResult(){return Owned.IsValid()?Owned->SurfaceQueryResult():TEXT("{\"error\":\"No globe\"}");}

FString UPlanetScaleTools::InjectScaleCollisionFailure(){return Owned.IsValid()?Owned->InjectCollisionFailure():TEXT("{\"error\":\"No globe\"}");}

FString UPlanetScaleTools::StopScaleGlobeWithPendingCollisionCook(){
    if(!Owned.IsValid()||!Owned->BeginPendingCookStopProbe())return TEXT("{\"error\":\"Idle globe with no running cooks required\"}");
    const int32 Before=UPlanetCollisionComponent::RunningCooks(),Discarded=UPlanetCollisionComponent::DiscardedCooks();
    StopScaleGlobe();return FString::Printf(TEXT("{\"state\":\"stopped\",\"jobs_before_stop\":%d,\"jobs_after_stop\":%d,\"discarded_before\":%d}"),Before,UPlanetCollisionComponent::RunningCooks(),Discarded);
}
