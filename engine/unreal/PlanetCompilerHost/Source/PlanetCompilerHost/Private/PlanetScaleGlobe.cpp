#include "PlanetScaleGlobe.h"
#include "planet/scale_globe.hpp"
#include "Async/Async.h"
#include "ProceduralMeshComponent.h"
#include "PlanetCollisionComponent.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "LevelEditorViewport.h"
#include "TickableEditorObject.h"
#include "Materials/Material.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "EngineUtils.h"
#include "SceneViewExtension.h"
#include "SceneViewExtensionContext.h"
#include "SceneView.h"
#include "Misc/ScopeLock.h"
#include "RenderingThread.h"
#include <algorithm>
#include <map>

namespace {
const FVector PlanetCentre(0,0,-planet::scale::radius_m*100);
FVector Native(planet::scale::Vec p){return FVector(p.x,p.y,p.z)*100+PlanetCentre;}
planet::scale::Vec Source(FVector p){p=(p-PlanetCentre)/100;return {p.X,p.Y,p.Z};}
FString Json(TSharedRef<FJsonObject> O){FString S;auto W=TJsonWriterFactory<>::Create(&S);FJsonSerializer::Serialize(O,W);return S;}
class FScaleTicker final:public FTickableEditorObject {
    TWeakObjectPtr<APlanetScaleGlobe> Owner;
public:
    explicit FScaleTicker(APlanetScaleGlobe* A):Owner(A){}
    bool IsTickable()const override{return Owner.IsValid();}
    void Tick(float)override{if(Owner.IsValid())Owner->Advance();}
    TStatId GetStatId()const override{RETURN_QUICK_DECLARE_CYCLE_STAT(FScaleTicker,STATGROUP_Tickables);}
};
bool Usable(FLevelEditorViewportClient* V,UWorld* World){
    return GEditor&&!GEditor->PlayWorld&&!GEditor->IsPlaySessionRequestQueued()&&V&&
        GEditor->GetLevelViewportClients().Contains(V)&&V->IsPerspective()&&V->GetWorld()==World&&
        !V->GetActorLock().HasValidLockedActor()&&!V->GetCinematicActorLock().HasValidLockedActor()&&!V->bUsingOrbitCamera;
}
struct FScaleQueryResult { planet::scale::SurfaceHit Hit;planet::scale::Vec Origin,Direction;double WorkerMs=0;FString Error; };
struct FScaleResult {std::shared_ptr<planet::scale::Mesh> Mesh;FString Error;std::vector<int> Reuse;double Started=0,Finished=0;};
}
#include "PlanetScaleFlightTypes.inc"
class FScaleState {
public:
    TSharedPtr<FScaleFlight,ESPMode::ThreadSafe> Flight;
    TSharedPtr<FScaleFlightObserver,ESPMode::ThreadSafe> Observer;
    TUniquePtr<FScaleTicker> Ticker;
    TFuture<FScaleResult> Future;
    TFuture<FScaleQueryResult> QueryFuture;TOptional<FScaleQueryResult> QueryResult;
    FString QueryID;int32 QueryPublication=0;double QueryTilt=0;bool FailNextCook=false;
    TFuture<FScaleProbeResult> ProbeFuture;FScaleProbeView ProbeView;
    std::shared_ptr<planet::scale::Mesh> Upload;
    std::shared_ptr<planet::scale::Mesh> Committed;
    FVector LastRequested=FVector(DBL_MAX);
    int32 NextPatch=0;
    double PublishStarted=0,LastPublishMs=0;
    double Requested=0,CommittedRequest=0,WorkerStarted=0,WorkerFinished=0,UploadCPUms=0;
    int32 Created=0,Reused=0;
    std::vector<int> Reuse;
    TSharedPtr<FJsonObject> LastPublication;
    TArray<TWeakObjectPtr<AActor>> Hidden;
    FLevelEditorViewportClient* View=nullptr;
    FVector SavedLocation;FRotator SavedRotation;
};
APlanetScaleGlobe::APlanetScaleGlobe(){
    PrimaryActorTick.bCanEverTick=false;bIsEditorOnlyActor=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ScaleRoot")));
}
APlanetScaleGlobe::~APlanetScaleGlobe()=default;
bool APlanetScaleGlobe::Initialize(FString& Error){
    if(!Usable(GCurrentLevelEditingViewportClient,GetWorld())||!GEngine->VertexColorViewModeMaterial_ColorOnly){Error=TEXT("A perspective editor viewport and vertex material are required.");return false;}
    Work=MakeShared<FScaleState>();Work->View=GCurrentLevelEditingViewportClient;
    Work->SavedLocation=Work->View->GetViewLocation();Work->SavedRotation=Work->View->GetViewRotation();
    for(TActorIterator<AActor> It(GetWorld());It;++It)if(*It!=this&&!It->IsTemporarilyHiddenInEditor()){Work->Hidden.Add(*It);It->SetIsTemporarilyHiddenInEditor(true);}
    Work->View->AddRealtimeOverride(true,FText::FromString(TEXT("Planet scale fixture")));
    Work->Ticker=MakeUnique<FScaleTicker>(this);
    SetActorLabel(TEXT("PlanetCompiler — true-scale landmark globe"),false);
    Orbit();return true;
}
void APlanetScaleGlobe::Destroyed(){
    TInlineComponentArray<UPlanetCollisionComponent*> Cooked;GetComponents(Cooked);
    for(auto* C:Cooked){C->CancelCollisionCook();C->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
    if(Work){
        if(Work->Flight){FScopeLock Lock(&Work->Flight->Mutex);Work->Flight->Recording=false;}
        Work->Observer.Reset();
        Work->Ticker.Reset();
        for(auto A:Work->Hidden)if(A.IsValid())A->SetIsTemporarilyHiddenInEditor(false);
        if(GEditor&&GEditor->GetAllViewportClients().Contains(Work->View)){
            Work->View->RemoveRealtimeOverride(FText::FromString(TEXT("Planet scale fixture")),false);
            Work->View->SetViewLocation(Work->SavedLocation);Work->View->SetViewRotation(Work->SavedRotation);
        }
        if(Work->Future.IsValid())Work->Future.Wait();
        if(Work->ProbeFuture.IsValid())Work->ProbeFuture.Wait();
        if(Work->QueryFuture.IsValid())Work->QueryFuture.Wait();
        Work.Reset();
    }
    Super::Destroyed();
}
bool APlanetScaleGlobe::Travel(double Lat,double Lon,double Alt,FString& Error){
    if(!Work||!Usable(Work->View,GetWorld())){Error=TEXT("Editor viewport unavailable or PIE active.");return false;}
    try{
        auto base=planet::scale::position(Lat,Lon,0);
        auto d=planet::scale::unit(base);const double ground=planet::scale::sample(d).height_m;
        auto p=planet::scale::position(Lat,Lon,Alt+ground);
        auto* V=Work->View;V->ToggleOrbitCamera(false);V->SetViewLocation(Native(p));
        // At low altitude look obliquely across the same reference site.
        FVector Up(d.x,d.y,d.z);FVector Tangent=FVector::CrossProduct(Up,FMath::Abs(Up.Y)<0.9?FVector(0,1,0):FVector(1,0,0)).GetSafeNormal();
        const double Blend=FMath::Clamp(FMath::Loge(FMath::Max(Alt,5000.0)/5000.0)/FMath::Loge(20.0),0.0,1.0);
        const FVector Forward=(Tangent*(1-Blend)-Up*(0.45+0.55*Blend)).GetSafeNormal();
        V->SetViewRotation(FRotationMatrix::MakeFromXZ(Forward,Up).Rotator());
        V->Invalidate();FollowCamera=true;Work->LastRequested=FVector(DBL_MAX);return true;
    }catch(const std::exception& E){Error=UTF8_TO_TCHAR(E.what());return false;}
}
void APlanetScaleGlobe::Orbit(){FString E;Travel(55,15,20000000,E);}
void APlanetScaleGlobe::ApproachCrater(){FString E;Travel(89.85,0,40000,E);}
void APlanetScaleGlobe::LowPass(){FString E;Travel(89.85,0,500,E);}
void APlanetScaleGlobe::CrossFaceEdge(){FString E;Travel(0,45,5000,E);}
void APlanetScaleGlobe::OppositeSide(){FString E;Travel(-55,-165,100000,E);}
void APlanetScaleGlobe::Advance(){
    if(!Work||!GEditor)return;
    CollectTransitionProbe();
    if(!Usable(Work->View,GetWorld())){if(Work->Flight){FScopeLock Lock(&Work->Flight->Mutex);Work->Flight->Recording=false;Work->Flight->State=TEXT("aborted: viewport context lost");}FollowCamera=false;State=TEXT("paused: viewport unavailable or PIE");return;}
    AdvanceFlight();
    const auto Camera=Source(Work->View->GetViewLocation());
    AltitudeMetres=planet::scale::length(Camera)-planet::scale::radius_m;
    if(Work->Future.IsValid()&&Work->Future.IsReady()){
        auto Result=Work->Future.Get();Work->Future=TFuture<FScaleResult>();
        if(!Result.Error.IsEmpty()){State=Result.Error;FollowCamera=false;return;}
        Work->Upload=std::move(Result.Mesh);Work->Reuse=std::move(Result.Reuse);
        Work->WorkerStarted=Result.Started;Work->WorkerFinished=Result.Finished;
        Work->Created=0;Work->Reused=0;Work->UploadCPUms=0;Work->NextPatch=0;Work->PublishStarted=FPlatformTime::Seconds();State=TEXT("uploading replacement");
    }
    if(Work->Upload){
        const auto& M=*Work->Upload;
        const double UploadTickStarted=FPlatformTime::Seconds();
        for(int Count=0;Count<4&&Work->NextPatch<int32(M.patches.size());){
            const int32 Index=Work->NextPatch;
            const auto& P=M.patches[Index];
            const int32 Reuse=Index<int32(Work->Reuse.size())?Work->Reuse[Index]:-1;
            if(Reuse>=0&&Active.IsValidIndex(Reuse)&&IsValid(Active[Reuse])){Pending.Add(Active[Reuse]);++Work->Reused;++Work->NextPatch;continue;}
            if(UPlanetCollisionComponent::RunningCooks()>=4)break;
            ++Work->NextPatch;++Count;++Work->Created;
            auto* C=NewObject<UPlanetCollisionComponent>(this,NAME_None,RF_Transient);
            AddInstanceComponent(C);C->SetupAttachment(GetRootComponent());C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);
            C->SetVisibility(false);C->RegisterComponent();C->SetWorldLocation(Native(P.origin_m));
            C->SetMaterial(0,GEngine->VertexColorViewModeMaterial_ColorOnly);
            TArray<FVector> Vertices,Normals;TArray<FLinearColor> Colors;TArray<int32> Indices;
            for(const auto& V:P.vertices){Vertices.Add(FVector(V.local_m.x,V.local_m.y,V.local_m.z)*100);Normals.Add(FVector(V.normal.x,V.normal.y,V.normal.z));
                const float Light=0.45f+0.55f*FMath::Max(0.0,FVector::DotProduct(Normals.Last(),FVector(0.3,-0.5,0.8).GetSafeNormal()));
                Colors.Add(FLinearColor(V.color[0]*Light,V.color[1]*Light,V.color[2]*Light,1));}
            // UE procedural triangles use the opposite front-face convention.
            for(size_t I=0;I<P.indices.size();I+=3){Indices.Add(P.indices[I]);Indices.Add(P.indices[I+2]);Indices.Add(P.indices[I+1]);}
            C->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,TArray<FVector2D>(),Colors,TArray<FProcMeshTangent>(),false,false);
            C->BeginCollisionCook(Work->FailNextCook);Work->FailNextCook=false;
            Pending.Add(C);
        }
        Work->UploadCPUms+=(FPlatformTime::Seconds()-UploadTickStarted)*1000;
        bool CollisionReady=Work->NextPatch==int32(M.patches.size()),CollisionFailed=false;
        double CookWallSum=0,CookStartCPU=0;
        for(auto Component:Pending){auto* C=Cast<UPlanetCollisionComponent>(Component);
            CollisionReady&=C&&C->CollisionReady;CollisionFailed|=!C||C->CollisionFailed;
            if(C&&!Active.Contains(C)){CookWallSum+=C->CookWallMs;CookStartCPU+=C->StartCPUms;}}
        if(CollisionFailed||FPlatformTime::Seconds()-Work->PublishStarted>120){
            for(auto C:Pending)if(!Active.Contains(C))C->DestroyComponent();
            Pending.Reset();Work->Upload.reset();FollowCamera=false;
            State=TEXT("replacement failed: collision cook failed or timed out; previous surface retained");
            if(Work->Flight){FScopeLock Lock(&Work->Flight->Mutex);Work->Flight->Recording=false;Work->Flight->State=TEXT("aborted: collision replacement failed");}return;
        }
        if(CollisionReady){
            const double PublishCPUStarted=FPlatformTime::Seconds();int32 Retired=0;
            bool BodiesValid=true;
            for(auto C:Pending){if(C->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly){C->SetCollisionResponseToAllChannels(ECR_Block);C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();}
                BodiesValid&=C->IsPhysicsStateCreated()&&C->BodyInstance.IsValidBodyInstance();}
            if(!BodiesValid){
                for(auto C:Pending)if(!Active.Contains(C)){C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->DestroyComponent();}
                Pending.Reset();Work->Upload.reset();FollowCamera=false;
                State=TEXT("replacement failed: native physics body unavailable; previous surface retained");
                if(Work->Flight){FScopeLock Lock(&Work->Flight->Mutex);Work->Flight->Recording=false;Work->Flight->State=TEXT("aborted: physics body activation failed");}return;
            }
            for(auto C:Active)if(!Pending.Contains(C)){C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->DestroyComponent();++Retired;}
            Active=MoveTemp(Pending);Pending.Reset();
            for(auto C:Active)C->SetVisibility(true);
            CommittedTiles=Active.Num();LastBuildMilliseconds=M.build_ms;PublishedRevisions++;
            Work->LastPublishMs=(FPlatformTime::Seconds()-Work->PublishStarted)*1000;
            QueueTransitionProbe();
            Work->Committed=std::move(Work->Upload);Work->CommittedRequest=Work->Requested;
            auto P=MakeShared<FJsonObject>();const double Published=FPlatformTime::Seconds();
            P->SetNumberField(TEXT("collision_cook_wall_sum_ms"),CookWallSum);
            P->SetNumberField(TEXT("collision_start_cpu_ms"),CookStartCPU);
            P->SetNumberField(TEXT("collision_peak_jobs"),UPlanetCollisionComponent::PeakCooks());
            P->SetNumberField(TEXT("publication"),PublishedRevisions);
            P->SetNumberField(TEXT("request_s"),Work->Requested);
            P->SetNumberField(TEXT("worker_start_s"),Work->WorkerStarted);
            P->SetNumberField(TEXT("worker_end_s"),Work->WorkerFinished);
            P->SetNumberField(TEXT("upload_start_s"),Work->PublishStarted);
            P->SetNumberField(TEXT("published_s"),Published);
            P->SetNumberField(TEXT("worker_ms"),(Work->WorkerFinished-Work->WorkerStarted)*1000);
            P->SetNumberField(TEXT("upload_wall_ms"),(Published-Work->PublishStarted)*1000);
            P->SetNumberField(TEXT("upload_cpu_ms"),Work->UploadCPUms);
            P->SetNumberField(TEXT("publication_cpu_ms"),(Published-PublishCPUStarted)*1000);
            P->SetNumberField(TEXT("request_to_publication_ms"),(Published-Work->Requested)*1000);
            P->SetNumberField(TEXT("created"),Work->Created);P->SetNumberField(TEXT("reused"),Work->Reused);
            P->SetNumberField(TEXT("retired"),Retired);P->SetNumberField(TEXT("tiles"),Active.Num());
            Work->LastPublication=P;
            if(Work->Flight&&Work->Flight->State==TEXT("running")&&Work->Flight->Publications.Num()<10000)
                Work->Flight->Publications.Add(MakeShared<FJsonValueObject>(P));
            State=TEXT("committed; matching query-only collision");
            GEditor->RedrawLevelEditingViewports(false);
        }
    }
    if(FollowCamera&&!Work->Future.IsValid()&&!Work->Upload){
        const FVector Current=Work->View->GetViewLocation();
        const double Threshold=FMath::Max(100.0,FMath::Abs(AltitudeMetres)*0.12)*100;
        if(FVector::Distance(Current,Work->LastRequested)>Threshold){
            Work->LastRequested=Current;State=TEXT("preparing replacement");
            Work->Requested=FPlatformTime::Seconds();const auto Previous=Work->Committed;
            Work->Future=Async(EAsyncExecution::ThreadPool,[Camera,Previous](){
                FScaleResult R;R.Started=FPlatformTime::Seconds();try{R.Mesh=std::make_shared<planet::scale::Mesh>(planet::scale::build(Camera));
                    if(Previous)R.Reuse=planet::scale::reusable_patches(*Previous,*R.Mesh);}
                catch(const std::exception& E){R.Error=UTF8_TO_TCHAR(E.what());}R.Finished=FPlatformTime::Seconds();return R;
            });
        }
    }
}
FString APlanetScaleGlobe::Status()const{
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("core_archive_sha256"),UTF8_TO_TCHAR(PLANET_CORE_ARCHIVE_SHA256));O->SetStringField(TEXT("state"),State);O->SetNumberField(TEXT("radius_m"),ReferenceRadiusMetres);
    O->SetNumberField(TEXT("altitude_above_reference_m"),AltitudeMetres);O->SetNumberField(TEXT("publications"),PublishedRevisions);
    O->SetNumberField(TEXT("tiles"),CommittedTiles);O->SetNumberField(TEXT("build_ms"),LastBuildMilliseconds);
    O->SetBoolField(TEXT("following"),FollowCamera);O->SetBoolField(TEXT("collision_available"),Work&&Work->Committed&&Active.Num()>0);
    O->SetNumberField(TEXT("collision_running_jobs"),UPlanetCollisionComponent::RunningCooks());
    O->SetNumberField(TEXT("collision_peak_jobs"),UPlanetCollisionComponent::PeakCooks());
    O->SetStringField(TEXT("scope"),TEXT("True-size synthetic globe; adaptive distance heuristic, no certified pixel target, disk streaming, contact dynamics or frame-rate acceptance."));
    if(Work){O->SetBoolField(TEXT("transition_probe_pending"),Work->ProbeFuture.IsValid());if(Work->LastPublication)O->SetObjectField(TEXT("last_publication"),Work->LastPublication);if(Work->Committed)O->SetNumberField(TEXT("committed_camera_age_ms"),(FPlatformTime::Seconds()-Work->CommittedRequest)*1000);if(Work->Flight)O->SetStringField(TEXT("flight_state"),Work->Flight->State);O->SetBoolField(TEXT("pending"),Work->Future.IsValid()||bool(Work->Upload));O->SetNumberField(TEXT("publication_elapsed_ms"),Work->LastPublishMs);
        if(Work->Committed){O->SetNumberField(TEXT("vertices"),double(Work->Committed->vertices));O->SetNumberField(TEXT("triangles"),double(Work->Committed->triangles));O->SetBoolField(TEXT("tile_budget_saturated"),Work->Committed->saturated);O->SetNumberField(TEXT("maximum_upload_error_m"),Work->Committed->max_upload_error_m);}}
    return Json(O);
}

#include "PlanetScaleFlight.inc"
#include "PlanetScaleTransition.inc"

FString APlanetScaleGlobe::AuditGeometry()const{
    auto O=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Rows;
    std::map<std::array<int,3>,FVector> Shared;
    int32 SharedComparisons=0;double MaximumSeamCm=0;
    bool Matches=Work&&Work->Committed&&Active.Num()==int32(Work->Committed->patches.size());
    if(Matches)for(int32 I=0;I<Active.Num();++I){
        const auto& P=Work->Committed->patches[I];auto* C=Active[I].Get();auto* Section=IsValid(C)?C->GetProcMeshSection(0):nullptr;
        bool Good=Section&&C->IsVisible()&&C->GetComponentQuat().Equals(FQuat::Identity,0)&&C->GetComponentScale().Equals(FVector::OneVector,0)&&C->GetComponentLocation().Equals(Native(P.origin_m),0.001)&&
            Section->ProcVertexBuffer.Num()==int32(P.vertices.size())&&Section->ProcIndexBuffer.Num()==int32(P.indices.size());
        if(Good){
            for(int32 V=0;V<Section->ProcVertexBuffer.Num();++V){const auto& X=P.vertices[V];
                Good&=FVector(Section->ProcVertexBuffer[V].Position).Equals(FVector(X.local_m.x,X.local_m.y,X.local_m.z)*100,0.01);
                const FVector Uploaded=FVector(FVector3f(Section->ProcVertexBuffer[V].Position));
                const FVector WorldCm=C->GetComponentTransform().TransformPosition(Uploaded);
                auto [Prior,Inserted]=Shared.emplace(X.cube_key,WorldCm);
                if(!Inserted){++SharedComparisons;MaximumSeamCm=FMath::Max(MaximumSeamCm,FVector::Distance(Prior->second,WorldCm));}
                Good&=FVector(Section->ProcVertexBuffer[V].Normal).Equals(FVector(X.normal.x,X.normal.y,X.normal.z),0.000001);
            }
            for(int32 T=0;T<Section->ProcIndexBuffer.Num();T+=3){
                Good&=Section->ProcIndexBuffer[T]==P.indices[T]&&Section->ProcIndexBuffer[T+1]==P.indices[T+2]&&Section->ProcIndexBuffer[T+2]==P.indices[T+1];
            }
        }
        Matches&=Good;auto R=MakeShared<FJsonObject>();R->SetStringField(TEXT("tile"),FString::Printf(TEXT("%d/%d/%d/%d"),P.tile.face,P.tile.level,P.tile.x,P.tile.y));
        if(auto* Cooked=Cast<UPlanetCollisionComponent>(C)){R->SetNumberField(TEXT("physics_state_creations"),Cooked->PhysicsCreations);R->SetNumberField(TEXT("cooked_triangles"),Cooked->CookedTriangles);R->SetNumberField(TEXT("render_triangles"),P.indices.size()/3);}
        R->SetNumberField(TEXT("component_id"),C?C->GetUniqueID():0);R->SetBoolField(TEXT("matches"),Good);Rows.Add(MakeShared<FJsonValueObject>(R));
    }
    int32 Registered=0;TInlineComponentArray<UProceduralMeshComponent*> Components;GetComponents(Components);
    for(auto* C:Components)if(C->IsRegistered())++Registered;
    O->SetBoolField(TEXT("matches"),Matches);O->SetNumberField(TEXT("registered_components"),Registered);
    O->SetNumberField(TEXT("shared_vertex_comparisons"),SharedComparisons);
    O->SetNumberField(TEXT("maximum_shared_upload_gap_cm"),MaximumSeamCm);
    O->SetBoolField(TEXT("shared_upload_positions_exact"),Matches&&SharedComparisons>0&&MaximumSeamCm==0);
    bool CollisionReady=Active.Num()>0,PendingDisabled=true;
    for(auto C:Active){auto* Cooked=Cast<UPlanetCollisionComponent>(C);CollisionReady&=Cooked&&Cooked->CollisionReady&&C->IsPhysicsStateCreated()&&C->BodyInstance.IsValidBodyInstance()&&C->GetCollisionEnabled()==ECollisionEnabled::QueryOnly;}
    for(auto C:Pending)if(!Active.Contains(C))PendingDisabled&=C->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
    O->SetBoolField(TEXT("collision_components_ready"),CollisionReady);
    O->SetBoolField(TEXT("pending_collision_disabled"),PendingDisabled);
    O->SetNumberField(TEXT("collision_running_jobs"),UPlanetCollisionComponent::RunningCooks());
    O->SetNumberField(TEXT("collision_peak_jobs"),UPlanetCollisionComponent::PeakCooks());
    O->SetNumberField(TEXT("publication"),PublishedRevisions);O->SetArrayField(TEXT("patches"),Rows);return Json(O);
}

#include "PlanetScaleSurfaceQuery.inc"

FString APlanetScaleGlobe::InjectCollisionFailure(){
    if(!Work||!Work->Committed||Work->Upload||Work->Future.IsValid())return TEXT("{\"error\":\"An idle committed surface is required\"}");
    Work->FailNextCook=true;return TEXT("{\"state\":\"Next new tile cook will deliberately fail; previous surface must remain active\"}");
}

bool APlanetScaleGlobe::BeginPendingCookStopProbe(){
    if(!Work||!Work->Committed||Work->Upload||Work->Future.IsValid()||Active.IsEmpty()||UPlanetCollisionComponent::RunningCooks()!=0)return false;
    auto* SourceSection=Active[0]->GetProcMeshSection(0);if(!SourceSection)return false;
    auto* C=NewObject<UPlanetCollisionComponent>(this,NAME_None,RF_Transient);AddInstanceComponent(C);C->SetupAttachment(GetRootComponent());
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCanEverAffectNavigation(false);C->SetVisibility(false);C->RegisterComponent();
    FProcMeshSection Section=*SourceSection;Section.bEnableCollision=false;C->SetProcMeshSection(0,Section);
    Pending.Add(C);return C->BeginCollisionCook();
}
