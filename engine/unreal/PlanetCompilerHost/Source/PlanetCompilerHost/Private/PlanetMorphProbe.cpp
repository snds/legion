#include "PlanetScaleTools.h"
#include "PlanetCollisionComponent.h"
#include "PlanetPreparedCollision.h"
#include "Async/Async.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace {
struct FRefitProbe {
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UPlanetCollisionComponent> Component;
    TSharedPtr<FJsonObject> Result;
    TFuture<TArray<Chaos::FTriangleMeshImplicitObjectPtr>> Future;
    TArray<Chaos::FTriangleMeshImplicitObjectPtr> Shapes;
    double Started=0;
    int32 Step=0,InitialCreations=0;
};
TUniquePtr<FRefitProbe> Probe;
FString Encode(const TSharedPtr<FJsonObject>& O){FString S;auto W=TJsonWriterFactory<>::Create(&S);FJsonSerializer::Serialize(O.ToSharedRef(),W);return S;}
TArray<TSharedPtr<FJsonValue>> Vector(FVector P){return {MakeShared<FJsonValueNumber>(P.X),MakeShared<FJsonValueNumber>(P.Y),MakeShared<FJsonValueNumber>(P.Z)};}
void Cleanup(){if(Probe&&Probe->Actor.IsValid()){auto* A=Probe->Actor.Get();auto* C=Probe->Component.Get();A->GetWorld()->EditorDestroyActor(A,false);Probe->Result->SetBoolField(TEXT("cleanup_confirmed"),!C||(!C->IsRegistered()&&!C->IsPhysicsStateCreated()));Probe->Actor.Reset();Probe->Component.Reset();}}
FString Finish(const TCHAR* State,const TCHAR* Reason){Probe->Result->SetStringField(TEXT("state"),State);Probe->Result->SetStringField(TEXT("reason"),Reason);Cleanup();return Encode(Probe->Result);}
TArray<FVector> Positions(double Alpha){return {{-1000,-1000,0},{1000,-1000,0},{1000,1000,0},{-1000,1000,0},{0,0,Alpha*1000}};}
}
bool UPlanetScaleTools::HasMorphProbe(){return Probe&&Probe->Actor.IsValid();}
FString UPlanetScaleTools::StartScaleMorphProbe(bool CancelImmediately){
    if(HasMorphPlayback()||HasScaleGlobe()||HasMorphCostProbe())return TEXT("{\"error\":\"Stop the existing globe or diagnostic first\"}");
    if(Probe&&Probe->Future.IsValid()){if(!Probe->Future.IsReady())return TEXT("{\"error\":\"Previous shape preparation still owns its slot\"}");Probe->Future.Get();}
    if(Probe&&Probe->Actor.IsValid())return TEXT("{\"error\":\"A refit probe is already running\"}");
    if(!GEditor||GEditor->PlayWorld||UPlanetCollisionComponent::RunningCooks()!=0)return TEXT("{\"error\":\"Idle editor physics required\"}");
    auto* World=GEditor->GetEditorWorldContext().World();if(!World)return TEXT("{\"error\":\"No editor world\"}");
    Probe=MakeUnique<FRefitProbe>();Probe->Result=MakeShared<FJsonObject>();Probe->Started=FPlatformTime::Seconds();
    Probe->Result->SetStringField(TEXT("state"),TEXT("cooking"));Probe->Result->SetStringField(TEXT("id"),FGuid::NewGuid().ToString());
    Probe->Result->SetStringField(TEXT("scope"),TEXT("Five-vertex native collision refit diagnostic; not planetary smoothing"));
    Probe->Result->SetArrayField(TEXT("samples"),{});
    const bool Dirty=World->GetOutermost()->IsDirty();FActorSpawnParameters Params;Params.ObjectFlags=RF_Transient|RF_TextExportTransient;Params.bTemporaryEditorActor=true;Params.bCreateActorPackage=false;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=World->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
    if(!Actor)return Finish(TEXT("failed"),TEXT("Actor creation failed"));Probe->Actor=Actor;
    auto* C=NewObject<UPlanetCollisionComponent>(Actor,NAME_None,RF_Transient);Actor->AddInstanceComponent(C);Actor->SetRootComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->bUseComplexAsSimpleCollision=true;C->RegisterComponent();C->SetWorldLocation(FVector(0,0,637100000));
    C->CreateMeshSection(0,Positions(0),{0,1,4,1,2,4,2,3,4,3,0,4},{},{},{},{},false);Probe->Component=C;
    if(!Dirty)World->GetOutermost()->SetDirtyFlag(false);
    if(!C->BeginCollisionCook())return Finish(TEXT("failed"),TEXT("Initial asynchronous cook did not start"));
    Probe->Future=Async(EAsyncExecution::ThreadPool,[]{TArray<Chaos::FTriangleMeshImplicitObjectPtr> Shapes;for(double Alpha:{0.,.25,.5,.75,1.})Shapes.Add(PlanetPreparedCollision::Build(Positions(Alpha),{0,1,4,1,2,4,2,3,4,3,0,4}));return Shapes;});
    Probe->Result->SetNumberField(TEXT("jobs_after_start"),UPlanetCollisionComponent::RunningCooks());
    if(CancelImmediately)return Finish(TEXT("cancelled"),TEXT("Cancelled in the same call as asynchronous cook start"));
    return Encode(Probe->Result);
}
FString UPlanetScaleTools::GetScaleMorphProbeResult(){
    if(!Probe)return TEXT("{\"state\":\"absent\"}");
    if(!Probe->Actor.IsValid())return Encode(Probe->Result);
    auto* C=Probe->Component.Get();if(!C||!GEditor||GEditor->PlayWorld)return Finish(TEXT("failed"),TEXT("Editor probe lifecycle changed"));
    if(FPlatformTime::Seconds()-Probe->Started>60)return Finish(TEXT("failed"),TEXT("Probe deadline exceeded"));
    if(C->CollisionFailed)return Finish(TEXT("failed"),TEXT("Initial cook failed"));
    if(!C->CollisionReady)return Encode(Probe->Result);
    if(Probe->Future.IsValid()){if(!Probe->Future.IsReady())return Encode(Probe->Result);Probe->Shapes=Probe->Future.Get();}
    if(Probe->InitialCreations==0){
        C->SetCollisionResponseToAllChannels(ECR_Block);C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();
        if(!C->IsPhysicsStateCreated()||!C->BodyInstance.IsValidBodyInstance())return Finish(TEXT("failed"),TEXT("Initial physics state unavailable"));
        Probe->InitialCreations=C->PhysicsCreations;Probe->Result->SetNumberField(TEXT("initial_physics_creations"),Probe->InitialCreations);Probe->Result->SetNumberField(TEXT("cooked_triangles"),C->CookedTriangles);
    }
    const double Alpha=Probe->Step*.25,Started=FPlatformTime::Seconds();
    if(!Probe->Shapes.IsValidIndex(Probe->Step)||!PlanetPreparedCollision::Apply(C,Probe->Shapes[Probe->Step],Positions(Alpha)))return Finish(TEXT("failed"),TEXT("Prepared shape publication failed"));
    auto Record=MakeShared<FJsonObject>();Record->SetNumberField(TEXT("alpha"),Alpha);Record->SetNumberField(TEXT("update_cpu_ms"),(FPlatformTime::Seconds()-Started)*1000);Record->SetNumberField(TEXT("physics_creations"),C->PhysicsCreations);
    Record->SetArrayField(TEXT("origin_cm"),Vector(C->GetComponentLocation()));
    const FBox PhysicsBounds=C->BodyInstance.GetBodyBounds();Record->SetArrayField(TEXT("physics_bounds_min_cm"),Vector(PhysicsBounds.Min));Record->SetArrayField(TEXT("physics_bounds_max_cm"),Vector(PhysicsBounds.Max));
    TArray<TSharedPtr<FJsonValue>> Vertices,Indices,Traces;auto* Section=C->GetProcMeshSection(0);
    for(const auto& V:Section->ProcVertexBuffer)Vertices.Add(MakeShared<FJsonValueArray>(Vector(V.Position)));
    for(auto I:Section->ProcIndexBuffer)Indices.Add(MakeShared<FJsonValueNumber>(I));
    Record->SetArrayField(TEXT("local_cm"),Vertices);Record->SetArrayField(TEXT("indices"),Indices);
    bool Valid=C->CookedTriangles==4&&C->PhysicsCreations==Probe->InitialCreations;
    for(const auto& XY:TArray<FVector2D>{{250,250},{-250,250},{-250,-250},{250,-250},{1250,0}}){
        const bool Expected=FMath::Abs(XY.X)<1000;const double Height=Alpha*1000*(1-FMath::Max(FMath::Abs(XY.X),FMath::Abs(XY.Y))/1000);
        const FVector Origin=C->GetComponentLocation(),Start=Origin+FVector(XY.X,XY.Y,Height+100),End=Origin+FVector(XY.X,XY.Y,Height-100);
        FHitResult Direct,Scene;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetMorphProbe),true);Params.bReturnFaceIndex=true;
        const bool DirectHit=C->LineTraceComponent(Direct,Start,End,Params),SceneHit=C->GetWorld()->LineTraceSingleByChannel(Scene,Start,End,ECC_Visibility,Params);
        auto R=MakeShared<FJsonObject>();R->SetArrayField(TEXT("start_cm"),Vector(Start));R->SetArrayField(TEXT("end_cm"),Vector(End));R->SetBoolField(TEXT("expected_hit"),Expected);R->SetBoolField(TEXT("component_hit"),DirectHit);R->SetBoolField(TEXT("world_hit"),SceneHit);R->SetBoolField(TEXT("world_owned"),SceneHit&&Scene.GetComponent()==C);
        if(Expected){const FVector ExpectedPosition=Origin+FVector(XY.X,XY.Y,Height);R->SetArrayField(TEXT("expected_cm"),Vector(ExpectedPosition));Valid&=DirectHit&&SceneHit&&Scene.GetComponent()==C;
            if(DirectHit){R->SetArrayField(TEXT("component_cm"),Vector(Direct.ImpactPoint));Valid&=FVector::Dist(Direct.ImpactPoint,ExpectedPosition)<=.1;}
            if(SceneHit){R->SetArrayField(TEXT("world_cm"),Vector(Scene.ImpactPoint));Valid&=FVector::Dist(Scene.ImpactPoint,ExpectedPosition)<=.1;}}
        else Valid&=!DirectHit&&!SceneHit;
        Traces.Add(MakeShared<FJsonValueObject>(R));
    }
    Record->SetArrayField(TEXT("traces"),Traces);Record->SetBoolField(TEXT("passed"),Valid);
    auto Samples=Probe->Result->GetArrayField(TEXT("samples"));Samples.Add(MakeShared<FJsonValueObject>(Record));Probe->Result->SetArrayField(TEXT("samples"),Samples);
    if(!Valid)return Finish(TEXT("failed"),TEXT("Refitted component/world trace or physics-state invariant failed"));
    if(++Probe->Step==5)return Finish(TEXT("completed"),TEXT("Five analytical refit states verified; no whole-globe or presentation claim"));
    Probe->Result->SetStringField(TEXT("state"),TEXT("sampling"));return Encode(Probe->Result);
}
FString UPlanetScaleTools::CancelScaleMorphProbe(){
    if(!Probe)return TEXT("{\"state\":\"absent\"}");
    if(Probe->Actor.IsValid())return Finish(TEXT("cancelled"),TEXT("Transient probe removed; pending cook retains slot until completion"));
    return Encode(Probe->Result);
}

void UPlanetScaleTools::DrainMorphProbe(){if(!Probe)return;CancelScaleMorphProbe();if(Probe->Future.IsValid())Probe->Future.Wait();Probe.Reset();}
