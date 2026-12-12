#include "PlanetScaleTools.h"
#include "PlanetCollisionComponent.h"
#include "PlanetPreparedCollision.h"
#include "planet/scale_morph.hpp"
#include "planet/scale_morph_requests.hpp"
#include "planet/scale_morph_step_field.hpp"
#include "Async/Async.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LevelEditorViewport.h"
#include "TickableEditorObject.h"
#include "SceneViewExtension.h"
#include "SceneViewExtensionContext.h"
#include "SceneView.h"
#include "Misc/ScopeLock.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include <condition_variable>
#include <chrono>
#include <deque>
#include <mutex>
#include <memory>
#include <optional>
#include <stdexcept>
#include <stop_token>

namespace {
namespace S=planet::scale;
constexpr int32 LastFrame=60,QueueCapacity=2;
const FVector Centre(0,0,-S::radius_m*100);
FVector Native(S::Vec V){return FVector(V.x,V.y,V.z)*100+Centre;}
struct FPlaybackPatch {FVector Origin;TArray<FVector> Positions;TArray<FColor> Colors;TArray<int32> Indices;Chaos::FTriangleMeshImplicitObjectPtr Shape;};
struct FPlaybackTarget { S::Mesh Mesh;std::vector<S::MorphColorPatch> Colors; };
struct FPlaybackFrame {S::MorphStepField StepField;std::shared_ptr<const FPlaybackTarget> Target;bool Compact=false;std::shared_ptr<const S::MorphCorrespondence> Common;std::shared_ptr<const S::MorphUpload> Upload;FGuid ID;int32 Index=0;double GeometryMs=0,ColorMs=0,PhysicsMs=0,StepMs=0;S::MorphStep Step;S::Vec StepCamera;TArray<FPlaybackPatch> Patches;};
struct FPlaybackQueue {
    std::mutex Mutex;std::condition_variable_any Changed;std::stop_source Stop;
    std::deque<std::shared_ptr<FPlaybackFrame>> Ready;
    FString Error;int32 MaximumReady=0;bool Finished=false;
};
void AdvancePlayback();
class FPlaybackTicker final:public FTickableEditorObject {
public:
    bool IsTickable()const override{return true;}
    void Tick(float)override{AdvancePlayback();}
    TStatId GetStatId()const override{RETURN_QUICK_DECLARE_CYCLE_STAT(FPlaybackTicker,STATGROUP_Tickables);}
};
// Association is captured on the game thread, then completed by the render callback.
// Neither timestamp is a GPU fence or display presentation measurement.
struct FPlaybackRenderFrame {uint32 Number=0;int32 Index=-1,Width=0,Height=0;double Submitted=0,Completed=0;};
struct FPlaybackRenderLog {
    FCriticalSection Mutex;bool Recording=false,Finished=false,Truncated=false;int32 CurrentIndex=-1;
    TArray<FPlaybackRenderFrame> Frames;TMap<uint32,int32> Lookup;
};
class FPlaybackObserver final:public FSceneViewExtensionBase {
    TWeakObjectPtr<AActor> Owner;TWeakObjectPtr<UWorld> World;FViewport* Viewport;
    TSharedPtr<FPlaybackRenderLog,ESPMode::ThreadSafe> Log;
public:
    FPlaybackObserver(const FAutoRegister& R,AActor* A,FViewport* V,TSharedPtr<FPlaybackRenderLog,ESPMode::ThreadSafe> L):FSceneViewExtensionBase(R),Owner(A),World(A->GetWorld()),Viewport(V),Log(L){}
    void BeginRenderViewFamily(FSceneViewFamily& Family)override{
        if(Family.EngineShowFlags.HitProxies||Family.Views.Num()!=1)return;FScopeLock Lock(&Log->Mutex);
        if(!Log->Recording||Log->CurrentIndex<0||Log->Lookup.Contains(Family.FrameNumber))return;
        if(Log->Frames.Num()>=2048){Log->Truncated=true;Log->Recording=false;return;}
        const auto Rect=Family.Views[0]->UnscaledViewRect;FPlaybackRenderFrame Frame;Frame.Number=Family.FrameNumber;Frame.Index=Log->CurrentIndex;Frame.Width=Rect.Width();Frame.Height=Rect.Height();Frame.Submitted=FPlatformTime::Seconds();
        Log->Lookup.Add(Frame.Number,Log->Frames.Num());Log->Frames.Add(Frame);
    }
    void PostRenderViewFamily_RenderThread(FRDGBuilder&,FSceneViewFamily& Family)override{
        if(Family.EngineShowFlags.HitProxies||Family.Views.Num()!=1)return;FScopeLock Lock(&Log->Mutex);
        if(!Log->Recording)return;const auto* Index=Log->Lookup.Find(Family.FrameNumber);if(!Index)return;
        auto& Frame=Log->Frames[*Index];if(Frame.Completed!=0)return;Frame.Completed=FPlatformTime::Seconds();
        if(Frame.Index==LastFrame){Log->Finished=true;Log->Recording=false;}
    }
protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context)const override{return Owner.IsValid()&&World.IsValid()&&Context.Viewport==Viewport&&Context.GetWorld()==World.Get();}
};
struct FCompactResult {std::shared_ptr<FPlaybackFrame> Frame;S::MorphRetirement Continuity;S::Vec Camera;FString Error;double PreparationMs=0;};
struct FInterruptResult {S::MorphStatus CorrespondenceStatus=S::MorphStatus::invalid_input;std::shared_ptr<const FPlaybackTarget> Target;std::shared_ptr<const S::MorphCorrespondence> Common;S::MorphUploadPlan Plan;S::MorphColorPlan ColorPlan;S::MorphContinuity Continuity;S::Vec Camera;bool Ready=false;FString Error;uint64 SnapshotVertices=0,Triangles=0,Regions=0;double PreparationMs=0;};
struct FRequestOptions {uint64 ID=0;bool Reject=false,Continue=true,RejectHandover=false,Stage=true,RejectCook=false;};
struct FPlayback {
    bool RecoverCapacity=false,RejectRecoveryCook=false;uint64 RecoveryAttemptedVersion=0,RecoveryAttempts=0,RecoveryRequestID=0;
    bool Compacting=false;std::shared_ptr<FCompactResult> CompactResult;TSharedPtr<FJsonObject> CompactPublication;TSharedPtr<FPlaybackRenderLog,ESPMode::ThreadSafe> CompactRenderLog;
    FRequestOptions PendingOptions;uint64 DisplayedRequestID=0,SourceRequestID=0,LastRejectedRequestID=0,LastRejectedSourceVersion=0;FString LastRejectionReason;
    S::MorphRequests Requests;std::optional<S::MorphAdmission> Admission;std::shared_ptr<FInterruptResult> InterruptResult;
    S::Vec InterruptCamera;FVector InterruptNativeCamera;int32 FrozenPublication=0;uint64 SessionPublication=0,FrozenVersion=0;uint64 RetainedVertices=0;int32 RetainedWorldWitnesses=0;
    TSharedPtr<FPlaybackRenderLog,ESPMode::ThreadSafe> RenderLog;TSharedPtr<FPlaybackObserver,ESPMode::ThreadSafe> Observer;
    FGuid ID,SourceID,ReversalID;FString State=TEXT("preparing"),Reason;
    std::shared_ptr<FPlaybackQueue> Queue;TFuture<void> Future;TUniquePtr<FPlaybackTicker> Ticker;
    std::shared_ptr<FPlaybackFrame> Displayed;
    TWeakObjectPtr<AActor> Actor;TArray<TWeakObjectPtr<UPlanetCollisionComponent>> Components;
    TArray<int32> Creations;TArray<TWeakObjectPtr<AActor>> Hidden;
    FLevelEditorViewportClient* View=nullptr;FVector SavedLocation;FRotator SavedRotation;
    double Started=0,FirstPublication=0,LastPublication=0,WarmupStarted=0;int32 Next=0,Holds=0;
    bool ContinueReversal=false,RejectHandover=false,InterruptionChecked=false,CandidatePublished=false,StageReplacement=false,RejectStageCook=false;
    std::shared_ptr<FPlaybackFrame> StagedFrame;TArray<TWeakObjectPtr<UPlanetCollisionComponent>> StagedComponents;TArray<int32> StagedCreations;
    int32 StageNext=0,PeakResidentComponents=0;double StageStarted=0,StagingMs=0,RetirementMs=0;
    TArray<TSharedPtr<FJsonValue>> InterruptedSamples;
    bool Restored=false,CleanupConfirmed=false,DelayMidpoint=false,RejectInterruptedCandidate=false;
    TArray<TSharedPtr<FJsonValue>> Samples;
};
TUniquePtr<FPlayback> Playback;
bool Usable(FLevelEditorViewportClient* V,UWorld* W){return GEditor&&!GEditor->PlayWorld&&!GEditor->IsPlaySessionRequestQueued()&&V&&GEditor->GetLevelViewportClients().Contains(V)&&V->IsPerspective()&&V->GetWorld()==W&&!V->GetActorLock().HasValidLockedActor()&&!V->GetCinematicActorLock().HasValidLockedActor()&&!V->bUsingOrbitCamera;}
TArray<TSharedPtr<FJsonValue>> JsonVector(FVector V){return {MakeShared<FJsonValueNumber>(V.X),MakeShared<FJsonValueNumber>(V.Y),MakeShared<FJsonValueNumber>(V.Z)};}
FString Encode(const TSharedPtr<FJsonObject>& O){FString Text;auto Writer=TJsonWriterFactory<>::Create(&Text);FJsonSerializer::Serialize(O.ToSharedRef(),Writer);return Text;}
void CleanupPlayback(){
    auto& P=*Playback;P.Requests.close();if(P.RenderLog){FScopeLock Lock(&P.RenderLog->Mutex);P.RenderLog->Recording=false;}P.Observer.Reset();P.Queue->Stop.request_stop();P.Queue->Changed.notify_all();
    if(P.Actor.IsValid()){auto* A=P.Actor.Get();A->GetWorld()->EditorDestroyActor(A,false);P.Actor.Reset();}
    P.CleanupConfirmed=true;for(auto C:P.Components)if(C.IsValid())P.CleanupConfirmed&=!C->IsRegistered()&&!C->IsPhysicsStateCreated();P.Components.Reset();for(auto C:P.StagedComponents)if(C.IsValid())P.CleanupConfirmed&=!C->IsRegistered()&&!C->IsPhysicsStateCreated();P.StagedComponents.Reset();P.StagedFrame.reset();P.Displayed.reset();
    for(auto A:P.Hidden)if(A.IsValid())A->SetIsTemporarilyHiddenInEditor(false);P.Hidden.Reset();
    if(!P.Restored&&GEditor&&GEditor->GetAllViewportClients().Contains(P.View)){
        P.View->RemoveRealtimeOverride(FText::FromString(TEXT("Planet transition playback")),false);
        P.View->SetViewLocation(P.SavedLocation);P.View->SetViewRotation(P.SavedRotation);P.View->Invalidate();P.Restored=true;}
    if(P.CompactRenderLog){FScopeLock Lock(&P.CompactRenderLog->Mutex);P.CompactRenderLog->Recording=false;}
    std::lock_guard Lock(P.Queue->Mutex);P.Queue->Ready.clear();
}
void FailPlayback(const FString& Reason){Playback->State=TEXT("failed");Playback->Reason=Reason;CleanupPlayback();}
void StreamPlayback(std::shared_ptr<FPlaybackQueue> Queue,FGuid ID,std::shared_ptr<const S::MorphCorrespondence> Common,const S::MorphUploadPlan& Plan,const S::MorphColorPlan& ColorPlan,S::Vec Camera,bool DelayMidpoint,std::shared_ptr<const FPlaybackTarget> Target){
    const auto Stop=Queue->Stop.get_token();try{
        std::shared_ptr<const S::MorphUpload> PreviousUpload;
        for(int32 Index=0;Index<=LastFrame;++Index){
            // Reserve producer capacity before allocating another complete state.
            {std::unique_lock Lock(Queue->Mutex);if(!Queue->Changed.wait(Lock,Stop,[&]{return Queue->Ready.size()<QueueCapacity;}))break;}
            if(DelayMidpoint&&Index==30){std::unique_lock Lock(Queue->Mutex);Queue->Changed.wait_for(Lock,Stop,std::chrono::milliseconds(250),[]{return false;});}
            if(Stop.stop_requested())break;
            auto Frame=std::make_shared<FPlaybackFrame>();Frame->Target=Target;Frame->ID=ID;Frame->Index=Index;
            double Started=FPlatformTime::Seconds();auto Upload=S::sample_correspondence(Plan,double(Index)/LastFrame,{},Stop);Frame->GeometryMs=(FPlatformTime::Seconds()-Started)*1000;
            if(Upload.status!=S::MorphStatus::ready)throw std::runtime_error(Upload.message);
            Started=FPlatformTime::Seconds();Frame->StepCamera=Camera;auto Field=S::prepare_step_field(PreviousUpload?*PreviousUpload:Upload,Upload,Stop);if(Field.status!=S::MorphStatus::ready)throw std::runtime_error(Field.message);Frame->StepField=std::move(Field.field);Frame->Step=S::query_step_field(Frame->StepField,Frame->StepCamera).bound;Frame->StepMs=(FPlatformTime::Seconds()-Started)*1000;
            if(Frame->Step.status!=S::MorphStatus::ready)throw std::runtime_error(Frame->Step.message);
            Started=FPlatformTime::Seconds();const auto Colors=S::sample_colors(ColorPlan,Upload,Stop);Frame->ColorMs=(FPlatformTime::Seconds()-Started)*1000;
            if(Colors.status!=S::MorphStatus::ready)throw std::runtime_error(Colors.message);
            Started=FPlatformTime::Seconds();Frame->Patches.Reserve(Upload.patches.size());
            for(size_t I=0;I<Upload.patches.size();++I){
                if(Stop.stop_requested())break;const auto& Source=Upload.patches[I];FPlaybackPatch Patch;Patch.Origin=Native(Source.origin_m);
                Patch.Positions.Reserve(Source.local_cm.size());for(auto V:Source.local_cm)Patch.Positions.Emplace(V[0],V[1],V[2]);
                Patch.Colors.Reserve(Colors.patches[I].size());for(auto C:Colors.patches[I])Patch.Colors.Emplace(C[0],C[1],C[2],C[3]);
                Patch.Indices.Reserve(Source.indices.size());for(size_t J=0;J<Source.indices.size();J+=3){Patch.Indices.Add(Source.indices[J]);Patch.Indices.Add(Source.indices[J+2]);Patch.Indices.Add(Source.indices[J+1]);}
                Patch.Shape=PlanetPreparedCollision::Build(Patch.Positions,Patch.Indices);if(!Patch.Shape)throw std::runtime_error("Prepared playback physics rejected");Frame->Patches.Add(MoveTemp(Patch));
            }
            Frame->PhysicsMs=(FPlatformTime::Seconds()-Started)*1000;Frame->Common=Common;Frame->Upload=std::make_shared<const S::MorphUpload>(std::move(Upload));PreviousUpload=Frame->Upload;
            if(Stop.stop_requested())break;
            {std::lock_guard Lock(Queue->Mutex);if(Stop.stop_requested())break;Queue->Ready.push_back(std::move(Frame));Queue->MaximumReady=FMath::Max(Queue->MaximumReady,int32(Queue->Ready.size()));}
        }
    }catch(const std::exception& Error){std::lock_guard Lock(Queue->Mutex);if(!Stop.stop_requested())Queue->Error=UTF8_TO_TCHAR(Error.what());}
    {std::lock_guard Lock(Queue->Mutex);Queue->Finished=true;}Queue->Changed.notify_all();
}
void PreparePlayback(std::shared_ptr<FPlaybackQueue> Queue,FGuid ID,bool DelayMidpoint){
    const auto Stop=Queue->Stop.get_token();
    try{
        auto Camera=[](double Lat,double Lon){auto D=S::unit(S::position(Lat,Lon,0));return D*(S::radius_m+S::sample(D).height_m+500);};
        const auto Before=S::build(Camera(89.85,0)),After=S::build(Camera(89.80,20));
        const auto Common=std::make_shared<const S::MorphCorrespondence>(S::correspond(Before,After,{},Stop));const auto Plan=S::prepare_upload(*Common,{},Stop);
        if(Plan.status!=S::MorphStatus::ready)throw std::runtime_error(Plan.message);
        auto DisplayColors=[](const S::Mesh& Mesh){std::vector<S::MorphColorPatch> Out;for(const auto& P:Mesh.patches){S::MorphColorPatch C;C.indices=P.indices;for(const auto& V:P.vertices){
            const FVector N(V.normal.x,V.normal.y,V.normal.z);const float Light=.45f+.55f*FMath::Max(0.,FVector::DotProduct(N,FVector(.3,-.5,.8).GetSafeNormal()));
            const auto Byte=FLinearColor(V.color[0]*Light,V.color[1]*Light,V.color[2]*Light,1).ToFColor(false);C.colors.push_back({Byte.R,Byte.G,Byte.B,Byte.A});}Out.push_back(std::move(C));}return Out;};
        S::MorphColorPlan ColorPlan;{const auto Initial=S::sample_correspondence(Plan,0,{},Stop);
            ColorPlan=S::prepare_colors(DisplayColors(Before),DisplayColors(After),*Common,Initial,Stop);}
        if(ColorPlan.status!=S::MorphStatus::ready)throw std::runtime_error(ColorPlan.message);
        auto Target=std::make_shared<FPlaybackTarget>();Target->Mesh=After;Target->Colors=DisplayColors(After);
        StreamPlayback(Queue,ID,Common,Plan,ColorPlan,Before.camera_m,DelayMidpoint,Target);
    }catch(const std::exception& Error){std::lock_guard Lock(Queue->Mutex);if(!Stop.stop_requested())Queue->Error=UTF8_TO_TCHAR(Error.what());}
    {std::lock_guard Lock(Queue->Mutex);Queue->Finished=true;}Queue->Changed.notify_all();
}
void PrepareInterrupted(std::shared_ptr<FPlaybackQueue> Queue,std::shared_ptr<FPlaybackFrame> Source,S::MorphAdmission Admission,std::shared_ptr<FInterruptResult> Result,bool RejectCandidate,S::Vec Camera){
    const auto Stop=Queue->Stop.get_token();const double Started=FPlatformTime::Seconds();
    try{
        const auto Snapshot=S::capture_snapshot(*Source->Common,*Source->Upload,Stop);
        if(Snapshot.status!=S::MorphStatus::ready)throw std::runtime_error(Snapshot.message);
        if(RejectCandidate)throw std::runtime_error("Injected candidate preparation rejection");
        const auto Target=S::build(Admission.request.camera_m);
        auto Common=S::correspond(Snapshot,Target,{},Stop);Result->CorrespondenceStatus=Common.status;
        if(Common.status!=S::MorphStatus::ready)throw std::runtime_error(Common.message);
        auto Plan=S::prepare_upload(Common,{},Stop);
        const auto Initial=S::sample_correspondence(Plan,0,{},Stop);
        if(Initial.status!=S::MorphStatus::ready)throw std::runtime_error(Initial.message);
        std::vector<S::MorphColorPatch> Before,After;
        for(int32 I=0;I<Source->Patches.Num();++I){S::MorphColorPatch P;P.indices=Source->Upload->patches[I].indices;for(const auto C:Source->Patches[I].Colors)P.colors.push_back({C.R,C.G,C.B,C.A});Before.push_back(std::move(P));}
        for(const auto& P:Target.patches){S::MorphColorPatch C;C.indices=P.indices;for(const auto& V:P.vertices){const FVector N(V.normal.x,V.normal.y,V.normal.z);const float Light=.45f+.55f*FMath::Max(0.,FVector::DotProduct(N,FVector(.3,-.5,.8).GetSafeNormal()));const auto Byte=FLinearColor(V.color[0]*Light,V.color[1]*Light,V.color[2]*Light,1).ToFColor(false);C.colors.push_back({Byte.R,Byte.G,Byte.B,Byte.A});}After.push_back(std::move(C));}
        auto Colors=S::prepare_colors(Before,After,Common,Initial,Stop);
        Result->Camera=Camera;const auto InitialColors=S::sample_colors(Colors,Initial,Stop);
        Result->Continuity=S::assess_start(Common,Initial,InitialColors,Snapshot,Before,Camera,{},Stop);
        if(Result->Continuity.status!=S::MorphStatus::ready)throw std::runtime_error(Result->Continuity.message);
        for(double Alpha:{0.,.5,1.}){const auto Upload=S::sample_correspondence(Plan,Alpha,{},Stop);if(Upload.status!=S::MorphStatus::ready)throw std::runtime_error(Upload.message);const auto Sample=S::sample_colors(Colors,Upload,Stop);if(Sample.status!=S::MorphStatus::ready)throw std::runtime_error(Sample.message);}
        Result->SnapshotVertices=Snapshot.vertices;Result->Triangles=Common.triangles.size();Result->Regions=Initial.patches.size();Result->Ready=!Stop.stop_requested();
        if(Result->Ready){auto Endpoint=std::make_shared<FPlaybackTarget>();Endpoint->Mesh=Target;Endpoint->Colors=std::move(After);Result->Target=Endpoint;Result->Common=std::make_shared<const S::MorphCorrespondence>(std::move(Common));Result->Plan=std::move(Plan);Result->ColorPlan=std::move(Colors);}
    }catch(const std::exception& Error){Result->Error=UTF8_TO_TCHAR(Error.what());}
    Result->PreparationMs=(FPlatformTime::Seconds()-Started)*1000;
    {std::lock_guard Lock(Queue->Mutex);Queue->Finished=true;}Queue->Changed.notify_all();
}
void PrepareCompact(std::shared_ptr<FPlaybackQueue> Queue,std::shared_ptr<FPlaybackFrame> Source,std::shared_ptr<FCompactResult> Result,S::Vec Camera){
    const auto Stop=Queue->Stop.get_token();const double Started=FPlatformTime::Seconds();Result->Camera=Camera;
    try{
        if(!Source->Target||Source->Index!=LastFrame||Source->Compact)throw std::runtime_error("Compact requires an original completed endpoint");
        S::MorphColorUpload DisplayedColors;DisplayedColors.status=S::MorphStatus::ready;
        for(const auto& Patch:Source->Patches){std::vector<std::array<uint8,4>> Colors;for(const auto C:Patch.Colors)Colors.push_back({C.R,C.G,C.B,C.A});DisplayedColors.patches.push_back(std::move(Colors));}
        Result->Continuity=S::assess_retirement(*Source->Common,*Source->Upload,DisplayedColors,Source->Target->Mesh,Source->Target->Colors,Camera,{},Stop);
        if(Result->Continuity.status!=S::MorphStatus::ready)throw std::runtime_error(Result->Continuity.message);
        double PhaseStarted=FPlatformTime::Seconds();auto Compact=S::compact_endpoint(Source->Target->Mesh,{},Stop);
        const double GeometryMs=(FPlatformTime::Seconds()-PhaseStarted)*1000;
        if(Compact.status!=S::MorphStatus::ready)throw std::runtime_error(Compact.message);
        PhaseStarted=FPlatformTime::Seconds();const auto Colors=S::sample_colors(Source->Target->Colors,Source->Target->Colors,Compact.common,Compact.upload,Stop);
        const double ColorMs=(FPlatformTime::Seconds()-PhaseStarted)*1000;
        if(Colors.status!=S::MorphStatus::ready)throw std::runtime_error(Colors.message);
        auto Frame=std::make_shared<FPlaybackFrame>();Frame->ID=Source->ID;Frame->Index=LastFrame;Frame->Compact=true;Frame->Target=Source->Target;Frame->StepCamera=Camera;Frame->GeometryMs=GeometryMs;Frame->ColorMs=ColorMs;PhaseStarted=FPlatformTime::Seconds();
        for(size_t I=0;I<Compact.upload.patches.size();++I){
            if(Stop.stop_requested())throw std::runtime_error("Compact preparation cancelled");const auto& U=Compact.upload.patches[I];FPlaybackPatch Patch;Patch.Origin=Native(U.origin_m);
            for(auto V:U.local_cm)Patch.Positions.Emplace(V[0],V[1],V[2]);for(auto C:Colors.patches[I])Patch.Colors.Emplace(C[0],C[1],C[2],C[3]);
            for(size_t J=0;J<U.indices.size();J+=3){Patch.Indices.Add(U.indices[J]);Patch.Indices.Add(U.indices[J+2]);Patch.Indices.Add(U.indices[J+1]);}
            Patch.Shape=PlanetPreparedCollision::Build(Patch.Positions,Patch.Indices);if(!Patch.Shape)throw std::runtime_error("Compact physics rejected");Frame->Patches.Add(MoveTemp(Patch));
        }
        Frame->PhysicsMs=(FPlatformTime::Seconds()-PhaseStarted)*1000;Frame->Common=std::make_shared<const S::MorphCorrespondence>(std::move(Compact.common));Frame->Upload=std::make_shared<const S::MorphUpload>(std::move(Compact.upload));
        if(!Stop.stop_requested())Result->Frame=std::move(Frame);
    }catch(const std::exception& Error){Result->Error=UTF8_TO_TCHAR(Error.what());}
    Result->PreparationMs=(FPlatformTime::Seconds()-Started)*1000;{std::lock_guard Lock(Queue->Mutex);Queue->Finished=true;}Queue->Changed.notify_all();
}
bool VerifyRetained(){
    auto& P=*Playback;P.RetainedVertices=0;P.RetainedWorldWitnesses=0;
    if(!P.Displayed||!P.Displayed->Upload||P.Displayed->ID!=P.ID||P.Samples.Num()!=P.FrozenPublication||P.SessionPublication!=P.FrozenVersion)return false;
    for(int32 I=0;I<P.Components.Num();++I){auto* C=P.Components[I].Get();if(!C)return false;const auto* Section=C->GetProcMeshSection(0);const auto& V=P.Displayed->Patches[I];const auto& U=P.Displayed->Upload->patches[I];
        if(!Section||Section->ProcVertexBuffer.Num()!=V.Positions.Num()||U.local_cm.size()!=size_t(V.Positions.Num())||C->GetComponentLocation()!=V.Origin||!C->IsVisible()||C->PhysicsCreations!=P.Creations[I])return false;
        for(int32 J=0;J<V.Positions.Num();++J){const auto& Actual=Section->ProcVertexBuffer[J];const auto Core=U.local_cm[J];if(FVector(Actual.Position)!=V.Positions[J]||Actual.Color!=V.Colors[J]||V.Positions[J]!=FVector(Core[0],Core[1],Core[2]))return false;++P.RetainedVertices;}}
    for(int32 I:{0,P.Components.Num()/3,P.Components.Num()*2/3,P.Components.Num()-1}){auto* C=P.Components[I].Get();const auto& V=P.Displayed->Patches[I];const FVector A=V.Positions[V.Indices[0]],B=V.Positions[V.Indices[1]],D=V.Positions[V.Indices[2]],Point=V.Origin+(A+B+D)/3,Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetMorphInterrupted),true);if(!C->GetWorld()->LineTraceSingleByChannel(Hit,Point+Normal*100,Point-Normal*100,ECC_Visibility,Params)||Hit.GetComponent()!=C||FVector::Dist(Hit.ImpactPoint,Point)>.1)return false;++P.RetainedWorldWitnesses;}
    return true;
}
std::shared_ptr<FPlaybackFrame> PopFrame(){auto& Q=*Playback->Queue;std::lock_guard Lock(Q.Mutex);if(Q.Ready.empty())return {};auto Frame=std::move(Q.Ready.front());Q.Ready.pop_front();Q.Changed.notify_all();return Frame;}
bool ValidateBatch(const FPlaybackFrame& Frame,bool IgnoreID=false){
    auto& P=*Playback;if((!IgnoreID&&Frame.ID!=P.ID)||Frame.Patches.Num()!=P.Components.Num())return false;
    for(int32 I=0;I<P.Components.Num();++I){auto* C=P.Components[I].Get();const auto& V=Frame.Patches[I];if(!C||!C->CollisionReady||!C->BodyInstance.IsValidBodyInstance()||C->PhysicsCreations!=P.Creations[I]||C->GetComponentLocation()!=V.Origin||!V.Shape)return false;
        const auto* Section=C->GetProcMeshSection(0);if(!Section||Section->ProcVertexBuffer.Num()!=V.Positions.Num()||Section->ProcIndexBuffer.Num()!=V.Indices.Num()||V.Colors.Num()!=V.Positions.Num())return false;
        for(int32 J=0;J<V.Indices.Num();++J)if(Section->ProcIndexBuffer[J]!=uint32(V.Indices[J]))return false;}
    return true;
}
bool PublishFrame(std::shared_ptr<FPlaybackFrame> Frame){
    auto& P=*Playback;const double Started=FPlatformTime::Seconds();
    if(!ValidateBatch(*Frame)||(Frame->Compact?(Frame->Index!=LastFrame||P.Samples.Num()!=LastFrame+1):Frame->Index!=P.Samples.Num()))return false;
    const auto CurrentNativeCamera=(P.View->GetViewLocation()-Centre)*.01;const S::Vec CurrentCamera{CurrentNativeCamera.X,CurrentNativeCamera.Y,CurrentNativeCamera.Z};S::MorphStepQuery CurrentStep;const double QueryStarted=FPlatformTime::Seconds();
    if(!Frame->Compact){CurrentStep=S::query_step_field(Frame->StepField,CurrentCamera);if(CurrentStep.bound.status!=S::MorphStatus::ready)return false;}const double CurrentQueryMs=(FPlatformTime::Seconds()-QueryStarted)*1000;
    for(int32 I=0;I<P.Components.Num();++I){auto* C=P.Components[I].Get();const auto& V=Frame->Patches[I];if(!PlanetPreparedCollision::Apply(C,V.Shape,V.Positions,V.Colors))return false;}
    const double Applied=FPlatformTime::Seconds();uint64 Checked=0;
    for(int32 I=0;I<P.Components.Num();++I){const auto* Section=P.Components[I]->GetProcMeshSection(0);const auto& V=Frame->Patches[I];
        for(int32 J=0;J<V.Positions.Num();++J){const auto& Actual=Section->ProcVertexBuffer[J];if(FVector(Actual.Position)!=V.Positions[J]||Actual.Color!=V.Colors[J])return false;++Checked;}}
    TArray<TSharedPtr<FJsonValue>> Traces;
    for(int32 I:{0,P.Components.Num()/3,P.Components.Num()*2/3,P.Components.Num()-1}){auto* C=P.Components[I].Get();const auto& V=Frame->Patches[I];const FVector A=V.Positions[V.Indices[0]],B=V.Positions[V.Indices[1]],D=V.Positions[V.Indices[2]],Point=V.Origin+(A+B+D)/3,Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetMorphPlayback),true);
        const bool Found=C->GetWorld()->LineTraceSingleByChannel(Hit,Point+Normal*100,Point-Normal*100,ECC_Visibility,Params);if(!Found||Hit.GetComponent()!=C||FVector::Dist(Hit.ImpactPoint,Point)>.1)return false;
        auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("region"),I);Row->SetArrayField(TEXT("expected_cm"),JsonVector(Point));Row->SetArrayField(TEXT("world_cm"),JsonVector(Hit.ImpactPoint));Row->SetBoolField(TEXT("world_owned"),true);Traces.Add(MakeShared<FJsonValueObject>(Row));}
    for(auto C:P.Components)C->SetVisibility(true);
    const double Now=FPlatformTime::Seconds();if(P.Samples.IsEmpty())P.FirstPublication=Now;
    auto Row=MakeShared<FJsonObject>();if(!Frame->Compact&&Frame->ID==P.ReversalID&&P.Admission)P.DisplayedRequestID=P.Admission->request.id;Row->SetNumberField(TEXT("request_id"),double(P.DisplayedRequestID));Row->SetNumberField(TEXT("session_publication"),double(++P.SessionPublication));Row->SetStringField(TEXT("transition"),P.ID.ToString());Row->SetNumberField(TEXT("index"),Frame->Index);Row->SetNumberField(TEXT("alpha"),double(Frame->Index)/LastFrame);Row->SetNumberField(TEXT("published_s"),Now);Row->SetNumberField(TEXT("elapsed_ms"),(Now-P.FirstPublication)*1000);Row->SetNumberField(TEXT("interval_ms"),P.Samples.IsEmpty()?0:(Now-P.LastPublication)*1000);Row->SetNumberField(TEXT("publication_cpu_ms"),(Applied-Started)*1000);Row->SetNumberField(TEXT("verification_cpu_ms"),(Now-Applied)*1000);Row->SetNumberField(TEXT("geometry_ms"),Frame->GeometryMs);Row->SetNumberField(TEXT("color_ms"),Frame->ColorMs);Row->SetNumberField(TEXT("physics_ms"),Frame->PhysicsMs);Row->SetNumberField(TEXT("step_measurement_ms"),Frame->StepMs);Row->SetNumberField(TEXT("maximum_step_m"),Frame->Step.maximum_displacement_m);Row->SetNumberField(TEXT("maximum_near_triangle_step_m"),Frame->Step.maximum_near_displacement_m);Row->SetNumberField(TEXT("step_triangles"),Frame->Step.checked_triangles);Row->SetNumberField(TEXT("near_step_triangles"),Frame->Step.near_triangles);Row->SetArrayField(TEXT("step_camera_m"),JsonVector(FVector(Frame->StepCamera.x,Frame->StepCamera.y,Frame->StepCamera.z)));Row->SetNumberField(TEXT("checked_vertices"),double(Checked));Row->SetArrayField(TEXT("traces"),Traces);if(!Frame->Compact){Row->SetArrayField(TEXT("current_camera_m"),JsonVector(CurrentNativeCamera));Row->SetNumberField(TEXT("current_global_step_m"),CurrentStep.bound.maximum_displacement_m);Row->SetNumberField(TEXT("current_near_step_m"),CurrentStep.bound.maximum_near_displacement_m);Row->SetNumberField(TEXT("current_step_triangles"),double(CurrentStep.bound.checked_triangles));Row->SetNumberField(TEXT("current_near_triangles"),double(CurrentStep.bound.near_triangles));Row->SetNumberField(TEXT("current_query_nodes"),CurrentStep.visited_nodes);Row->SetNumberField(TEXT("current_query_triangles"),CurrentStep.tested_triangles);Row->SetNumberField(TEXT("current_query_ms"),CurrentQueryMs);Row->SetNumberField(TEXT("step_field_storage_bytes"),double(Frame->StepField.storage_bytes()));}if(Frame->Compact){Row->SetNumberField(TEXT("since_previous_publication_ms"),(Now-P.LastPublication)*1000);for(const TCHAR* Key:{TEXT("elapsed_ms"),TEXT("interval_ms"),TEXT("step_measurement_ms"),TEXT("maximum_step_m"),TEXT("maximum_near_triangle_step_m"),TEXT("step_triangles"),TEXT("near_step_triangles"),TEXT("step_camera_m")})Row->RemoveField(Key);Row->SetStringField(TEXT("kind"),TEXT("compact-endpoint"));Row->SetNumberField(TEXT("source_version"),double(P.FrozenVersion));P.CompactPublication=Row;}else P.Samples.Add(MakeShared<FJsonValueObject>(Row));P.LastPublication=Now;P.Displayed=std::move(Frame);auto Log=P.Displayed->Compact?P.CompactRenderLog:P.RenderLog;{FScopeLock Lock(&Log->Mutex);Log->CurrentIndex=P.Displayed->Index;Log->Recording=!Log->Truncated&&!Log->Finished;}P.View->Invalidate();return true;
}
void RejectStaged(const FString& Reason){
    auto& P=*Playback;P.Queue->Stop.request_stop();P.Queue->Changed.notify_all();{std::lock_guard Lock(P.Queue->Mutex);P.Queue->Ready.clear();}
    for(auto C:P.StagedComponents)if(C.IsValid())C->DestroyComponent();P.StagedComponents.Reset();P.StagedCreations.Reset();P.StagedFrame.reset();
    P.State=P.Compacting?TEXT("compact-rejected"):TEXT("interrupted-rejected");P.Compacting=false;P.Reason=Reason;VerifyRetained();
}
bool StageCameraUnchanged(){auto& P=*Playback;return P.View->GetViewLocation()==P.InterruptNativeCamera;}
void AdvanceStaged(){
    auto& P=*Playback;
    if(FPlatformTime::Seconds()-P.Started>120||!StageCameraUnchanged()){RejectStaged(TEXT("Staged deadline or captured camera changed; source retained"));return;}
    if(P.State==TEXT("replacement-staging")){
        for(int32 N=0;N<4&&P.StageNext<P.StagedFrame->Patches.Num()&&UPlanetCollisionComponent::RunningCooks()<4;++N,++P.StageNext){
            const auto& V=P.StagedFrame->Patches[P.StageNext];auto* A=P.Actor.Get();auto* C=NewObject<UPlanetCollisionComponent>(A,NAME_None,RF_Transient);A->AddInstanceComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCollisionResponseToAllChannels(ECR_Ignore);C->bUseComplexAsSimpleCollision=true;C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetVisibility(false);C->RegisterComponent();C->SetWorldLocation(V.Origin);C->SetMaterial(0,GEngine->VertexColorViewModeMaterial_ColorOnly);C->CreateMeshSection(0,V.Positions,V.Indices,{},{},V.Colors,{},false);P.StagedComponents.Add(C);P.PeakResidentComponents=FMath::Max(P.PeakResidentComponents,P.Components.Num()+P.StagedComponents.Num());
            if(P.PeakResidentComponents>1536||!C->BeginCollisionCook(P.RejectStageCook&&P.StageNext==0)){RejectStaged(TEXT("Staged component budget or cook rejected; source retained"));return;}
        }
        bool Ready=P.StageNext==P.StagedFrame->Patches.Num();for(auto C:P.StagedComponents){if(!C.IsValid()||C->CollisionFailed){RejectStaged(TEXT("Staged initial cook failed; source retained"));return;}Ready&=C->CollisionReady;}
        if(!Ready)return;P.StageNext=0;P.State=TEXT("replacement-activating");
    }
    for(int32 N=0;N<4&&P.StageNext<P.StagedComponents.Num();++N,++P.StageNext){auto* C=P.StagedComponents[P.StageNext].Get();if(!C){RejectStaged(TEXT("Staged component removed; source retained"));return;}const auto& V=P.StagedFrame->Patches[P.StageNext];C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();if(!C->BodyInstance.IsValidBodyInstance()||!PlanetPreparedCollision::Apply(C,V.Shape,V.Positions,V.Colors)){RejectStaged(TEXT("Staged activation failed; source retained"));return;}P.StagedCreations.Add(C->PhysicsCreations);}
    if(P.StageNext<P.StagedComponents.Num())return;
    bool Valid=P.ID==P.SourceID&&P.StagedFrame->ID==P.ReversalID&&P.StagedFrame->Index==(P.Compacting?LastFrame:0)&&VerifyRetained()&&StageCameraUnchanged();
    for(int32 I=0;I<P.StagedComponents.Num();++I){auto* C=P.StagedComponents[I].Get();const auto& V=P.StagedFrame->Patches[I];const auto* Section=C?C->GetProcMeshSection(0):nullptr;Valid&=C&&C->CollisionReady&&C->BodyInstance.IsValidBodyInstance()&&!C->IsVisible()&&C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore&&C->PhysicsCreations==P.StagedCreations[I]&&C->GetComponentLocation()==V.Origin&&Section&&Section->ProcVertexBuffer.Num()==V.Positions.Num()&&Section->ProcIndexBuffer.Num()==V.Indices.Num();if(!Valid)break;
        for(int32 J=0;J<V.Positions.Num();++J)Valid&=FVector(Section->ProcVertexBuffer[J].Position)==V.Positions[J]&&Section->ProcVertexBuffer[J].Color==V.Colors[J];for(int32 J=0;J<V.Indices.Num();++J)Valid&=Section->ProcIndexBuffer[J]==uint32(V.Indices[J]);}
    if(P.Compacting?(!Valid||P.RejectHandover):(P.Requests.complete(*P.Admission,P.SessionPublication,Valid&&!P.RejectHandover)!=S::MorphCompletion::publishable)){RejectStaged(P.RejectHandover?TEXT("Injected handover rejection"):TEXT("Staged identity or buffers rejected; source retained"));return;}
    auto OldComponents=MoveTemp(P.Components);auto OldCreations=MoveTemp(P.Creations);auto OldFrame=P.Displayed;
    P.Components=MoveTemp(P.StagedComponents);P.Creations=MoveTemp(P.StagedCreations);if(!P.Compacting){P.InterruptedSamples=MoveTemp(P.Samples);P.Samples.Reset();}P.ID=P.ReversalID;
    P.Observer.Reset();if(P.Compacting){P.CompactRenderLog=MakeShared<FPlaybackRenderLog,ESPMode::ThreadSafe>();P.Observer=FSceneViewExtensions::NewExtension<FPlaybackObserver>(P.Actor.Get(),P.View->Viewport,P.CompactRenderLog);}else{P.CompactRenderLog.Reset();P.RenderLog=MakeShared<FPlaybackRenderLog,ESPMode::ThreadSafe>();P.Observer=FSceneViewExtensions::NewExtension<FPlaybackObserver>(P.Actor.Get(),P.View->Viewport,P.RenderLog);}
    for(auto C:OldComponents){C->SetCollisionResponseToAllChannels(ECR_Ignore);C->SetVisibility(false);}for(auto C:P.Components)C->SetCollisionResponseToAllChannels(ECR_Block);
    if(!PublishFrame(P.StagedFrame)){
        {FScopeLock Lock(&P.RenderLog->Mutex);P.RenderLog->Recording=false;}
        P.StagedComponents=MoveTemp(P.Components);P.Components=MoveTemp(OldComponents);P.Creations=MoveTemp(OldCreations);P.Displayed=OldFrame;if(!P.Compacting){P.Samples=MoveTemp(P.InterruptedSamples);P.InterruptedSamples.Reset();}P.ID=P.SourceID;P.DisplayedRequestID=P.SourceRequestID;
        for(auto C:P.Components){C->SetCollisionResponseToAllChannels(ECR_Block);C->SetVisibility(true);}RejectStaged(TEXT("Staged publication verification failed; source restored"));P.View->Invalidate();return;
    }
    P.StagingMs=(FPlatformTime::Seconds()-P.StageStarted)*1000;const double RetireStarted=FPlatformTime::Seconds();for(auto C:OldComponents)if(C.IsValid())C->DestroyComponent();P.RetirementMs=(FPlatformTime::Seconds()-RetireStarted)*1000;
    P.StagedFrame.reset();if(P.Compacting){P.Compacting=false;P.State=TEXT("completed");if(P.RecoverCapacity&&P.RecoveryAttemptedVersion==P.FrozenVersion&&P.Requests.pending()){P.PendingOptions={P.Requests.pending()->id,false,true,false,true,false};P.Requests.retry_pending();}}else{P.CandidatePublished=true;P.State=TEXT("reversal-playing");}
}
void BeginRequestedInterruption(){
    auto& P=*Playback;P.InterruptionChecked=false;P.CandidatePublished=false;P.InterruptResult.reset();P.InterruptedSamples.Reset();P.PeakResidentComponents=P.Components.Num();P.StagingMs=P.RetirementMs=0;P.SourceID=P.ID;P.SourceRequestID=P.DisplayedRequestID;P.Reason.Empty();
    P.InterruptNativeCamera=P.View->GetViewLocation();const auto Actual=(P.InterruptNativeCamera-Centre)*.01;P.InterruptCamera={Actual.X,Actual.Y,Actual.Z};P.FrozenPublication=P.Samples.Num();P.FrozenVersion=P.SessionPublication;P.State=TEXT("interrupting");P.Queue->Stop.request_stop();P.Queue->Changed.notify_all();
    {std::lock_guard Lock(P.Queue->Mutex);P.Queue->Ready.clear();}{FScopeLock Lock(&P.RenderLog->Mutex);P.RenderLog->Recording=false;}
}
void AdvancePlayback(){
    if(!Playback)return;auto& P=*Playback;
    if(P.State==TEXT("failed")||P.State==TEXT("cancelled")){if(P.Requests.active()&&(!P.Future.IsValid()||P.Future.IsReady()))P.Requests.complete(*P.Admission,P.SessionPublication,false);return;}
    if(!P.Actor.IsValid()||!Usable(P.View,P.Actor->GetWorld())){FailPlayback(TEXT("Playback editor context lost"));return;}
    if(P.State==TEXT("interrupted-rejected")&&P.Admission){P.LastRejectedRequestID=P.Admission->request.id;P.LastRejectedSourceVersion=P.FrozenVersion;P.LastRejectionReason=P.Reason;}
    // Failed work retains its source. Only a drained worker may release admission.
    if(P.State==TEXT("interrupted-rejected")&&P.Requests.active()&&(!P.Future.IsValid()||P.Future.IsReady()))P.Requests.complete(*P.Admission,P.SessionPublication,false);
    if(P.RecoverCapacity&&P.State==TEXT("interrupted-rejected")&&!P.Requests.active()&&P.Requests.pending()&&P.InterruptResult&&P.InterruptResult->CorrespondenceStatus==S::MorphStatus::capacity&&P.Displayed&&P.Displayed->Index==LastFrame&&!P.Displayed->Compact&&P.RecoveryAttemptedVersion!=P.SessionPublication&&(!P.Future.IsValid()||P.Future.IsReady())&&UPlanetCollisionComponent::RunningCooks()==0&&FPlatformTime::Seconds()-P.Started<=120){
        bool Rendered=false;{FScopeLock Lock(&P.RenderLog->Mutex);Rendered=P.RenderLog->Finished;}
        if(Rendered){P.RecoveryAttemptedVersion=P.SessionPublication;++P.RecoveryAttempts;P.RecoveryRequestID=P.Requests.pending()->id;UPlanetScaleTools::RetireScaleMorphEndpoint(P.RejectRecoveryCook,false);return;}
    }
    bool FinishedRender=false;if(P.State==TEXT("completed")){auto Log=P.Displayed&&P.Displayed->Compact?P.CompactRenderLog:P.RenderLog;FScopeLock Lock(&Log->Mutex);FinishedRender=Log->Finished;}
    const bool CanAdmit=P.State==TEXT("playing")||P.State==TEXT("interrupted-ready")||P.State==TEXT("interrupted-rejected")||P.State==TEXT("compact-rejected")||(P.State==TEXT("completed")&&FinishedRender);
    if(CanAdmit&&FPlatformTime::Seconds()-P.Started<=120&&P.Samples.Num()>=2&&P.Requests.pending()&&!P.Requests.active()&&!P.Requests.retry_required())BeginRequestedInterruption();
    if(P.State==TEXT("interrupted-ready")||P.State==TEXT("interrupted-rejected")||P.State==TEXT("compact-rejected"))return;
    if(P.State==TEXT("compact-preparing")){
        if(FPlatformTime::Seconds()-P.Started>120||!StageCameraUnchanged()){RejectStaged(TEXT("Compact deadline or camera changed; source retained"));return;}
        if(!P.Future.IsReady())return;P.Future.Get();
        if(!P.CompactResult->Frame||!VerifyRetained()){RejectStaged(P.CompactResult->Error.IsEmpty()?TEXT("Compact source changed"):P.CompactResult->Error);return;}
        P.StagedFrame=P.CompactResult->Frame;P.CompactResult->Frame.reset();P.StageStarted=FPlatformTime::Seconds();P.StageNext=0;P.State=TEXT("replacement-staging");return;
    }
    if(P.State==TEXT("replacement-staging")||P.State==TEXT("replacement-activating")){AdvanceStaged();return;}
    if((P.State==TEXT("interrupting")||P.State==TEXT("interrupted-preparing"))&&FPlatformTime::Seconds()-P.Started>120){P.Queue->Stop.request_stop();P.Queue->Changed.notify_all();P.Requests.interrupt();P.State=TEXT("interrupted-rejected");P.Reason=TEXT("Interruption deadline exceeded; source retained");return;}
    if(P.State==TEXT("interrupting")){
        if(P.Future.IsValid()){if(!P.Future.IsReady())return;P.Future.Get();}
        P.Admission=P.Requests.admit(P.FrozenVersion);
        if(!P.Admission||P.Admission->request.id!=P.PendingOptions.ID||!VerifyRetained()){P.State=TEXT("interrupted-rejected");P.Reason=TEXT("Pinned source validation failed");return;}
        const auto Options=P.PendingOptions;P.PendingOptions={};P.ContinueReversal=Options.Continue;P.StageReplacement=Options.Stage;P.RejectInterruptedCandidate=Options.Reject;P.RejectHandover=Options.RejectHandover;P.RejectStageCook=Options.RejectCook;
        P.Queue=std::make_shared<FPlaybackQueue>();P.InterruptResult=std::make_shared<FInterruptResult>();P.State=TEXT("interrupted-preparing");
        P.Future=Async(EAsyncExecution::ThreadPool,[Queue=P.Queue,Source=P.Displayed,Admission=*P.Admission,Result=P.InterruptResult,Reject=P.RejectInterruptedCandidate,Camera=P.InterruptCamera]{PrepareInterrupted(Queue,Source,Admission,Result,Reject,Camera);});return;
    }
    if(P.State==TEXT("interrupted-preparing")){
        if(!P.Future.IsReady())return;P.Future.Get();
        P.InterruptionChecked=true;const bool Retained=VerifyRetained();const bool Valid=P.InterruptResult->Ready&&Retained;
        if(Valid&&P.ContinueReversal){
            P.Queue=std::make_shared<FPlaybackQueue>();P.ReversalID=FGuid::NewGuid();P.State=TEXT("reversal-preparing");
            P.Future=Async(EAsyncExecution::ThreadPool,[Queue=P.Queue,ID=P.ReversalID,Result=P.InterruptResult]{StreamPlayback(Queue,ID,Result->Common,Result->Plan,Result->ColorPlan,Result->Camera,false,Result->Target);});return;
        }
        const auto Completion=P.Requests.complete(*P.Admission,P.SessionPublication,Valid);
        P.State=Completion==S::MorphCompletion::publishable?TEXT("interrupted-ready"):TEXT("interrupted-rejected");P.Reason=P.InterruptResult->Error;return;
    }
    if(P.State==TEXT("reversal-preparing")){
        FString Error;{std::lock_guard Lock(P.Queue->Mutex);Error=P.Queue->Error;}
        auto Frame=PopFrame();if(!Frame&&Error.IsEmpty()&&FPlatformTime::Seconds()-P.Started<=120)return;
        if(P.StageReplacement){
            if(!Frame||!Error.IsEmpty()||Frame->ID!=P.ReversalID||Frame->Index!=0||Frame->Patches.Num()>768||P.Components.Num()>768||!VerifyRetained()||!StageCameraUnchanged()){RejectStaged(TEXT("Staged starting frame rejected; source retained"));return;}
            P.StagedFrame=std::move(Frame);P.StageStarted=FPlatformTime::Seconds();P.StageNext=0;P.State=TEXT("replacement-staging");return;
        }
        bool Exact=FPlatformTime::Seconds()-P.Started<=120&&Frame&&Frame->ID==P.ReversalID&&Frame->Index==0&&P.ID==P.SourceID&&VerifyRetained()&&ValidateBatch(*Frame,true);
        if(Exact)for(int32 I=0;I<Frame->Patches.Num();++I)Exact&=Frame->Patches[I].Positions==P.Displayed->Patches[I].Positions&&Frame->Patches[I].Colors==P.Displayed->Patches[I].Colors;
        const auto Completion=P.Requests.complete(*P.Admission,P.SessionPublication,Exact&&!P.RejectHandover&&Error.IsEmpty());
        if(Completion!=S::MorphCompletion::publishable){
            P.Queue->Stop.request_stop();P.Queue->Changed.notify_all();{std::lock_guard Lock(P.Queue->Mutex);P.Queue->Ready.clear();}
            P.State=TEXT("interrupted-rejected");P.Reason=P.RejectHandover?TEXT("Injected handover rejection"):TEXT("Reversal identity, layout or starting-field gate rejected; source retained");VerifyRetained();return;
        }
        P.InterruptedSamples=MoveTemp(P.Samples);P.Samples.Reset();P.ID=P.ReversalID;
        P.Observer.Reset();P.RenderLog=MakeShared<FPlaybackRenderLog,ESPMode::ThreadSafe>();P.Observer=FSceneViewExtensions::NewExtension<FPlaybackObserver>(P.Actor.Get(),P.View->Viewport,P.RenderLog);
        if(!PublishFrame(std::move(Frame))){FailPlayback(TEXT("Reversal initial publication failed"));return;}
        P.CandidatePublished=true;P.State=TEXT("reversal-playing");return;
    }
    if(P.State==TEXT("completed"))return;
    if(FPlatformTime::Seconds()-P.Started>120){FailPlayback(TEXT("Playback deadline exceeded"));return;}
    FString Error;{std::lock_guard Lock(P.Queue->Mutex);Error=P.Queue->Error;}if(!Error.IsEmpty()){FailPlayback(Error);return;}
    if(P.State==TEXT("preparing")){P.Displayed=PopFrame();if(!P.Displayed)return;if(P.Displayed->ID!=P.ID||P.Displayed->Index!=0){FailPlayback(TEXT("Initial transition identity mismatch"));return;}P.State=TEXT("cooking");}
    if(P.State==TEXT("cooking")){
        for(int32 N=0;N<4&&P.Next<P.Displayed->Patches.Num()&&UPlanetCollisionComponent::RunningCooks()<4;++N,++P.Next){const auto& V=P.Displayed->Patches[P.Next];auto* A=P.Actor.Get();auto* C=NewObject<UPlanetCollisionComponent>(A,NAME_None,RF_Transient);A->AddInstanceComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->bUseComplexAsSimpleCollision=true;C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetVisibility(false);C->RegisterComponent();C->SetWorldLocation(V.Origin);C->SetMaterial(0,GEngine->VertexColorViewModeMaterial_ColorOnly);C->CreateMeshSection(0,V.Positions,V.Indices,{},{},V.Colors,{},false);P.Components.Add(C);if(!C->BeginCollisionCook()){FailPlayback(TEXT("Playback cook did not start"));return;}}
        bool Ready=P.Next==P.Displayed->Patches.Num();for(auto C:P.Components){if(!C.IsValid()||C->CollisionFailed){FailPlayback(TEXT("Playback initial cook failed"));return;}Ready&=C->CollisionReady;}if(!Ready)return;P.Next=0;P.State=TEXT("activating");
    }
    if(P.State==TEXT("activating")){
        for(int32 N=0;N<4&&P.Next<P.Components.Num();++N,++P.Next){auto* C=P.Components[P.Next].Get();C->SetCollisionResponseToAllChannels(ECR_Block);C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();if(!C->BodyInstance.IsValidBodyInstance()){FailPlayback(TEXT("Playback body activation failed"));return;}P.Creations.Add(C->PhysicsCreations);}
        if(P.Next<P.Components.Num())return;
        if(!ValidateBatch(*P.Displayed)){FailPlayback(TEXT("Initial playback validation failed"));return;}
        for(auto C:P.Components)C->SetVisibility(true);P.View->Invalidate();P.WarmupStarted=FPlatformTime::Seconds();P.State=TEXT("warming");return;
    }
    if(P.State==TEXT("warming")){
        if(FPlatformTime::Seconds()-P.WarmupStarted<2)return;
        if(!PublishFrame(P.Displayed)){FailPlayback(TEXT("Initial playback publication failed"));return;}P.State=TEXT("playing");return;
    }
    if(P.State==TEXT("playing")||P.State==TEXT("reversal-playing")){
        if(FPlatformTime::Seconds()<P.FirstPublication+P.Samples.Num()*2./LastFrame)return;
        auto Frame=PopFrame();if(!Frame){++P.Holds;return;}
        if(!PublishFrame(std::move(Frame))){FailPlayback(TEXT("Playback publication rejected"));return;}
        if(P.Samples.Num()==LastFrame+1)P.State=TEXT("completed");
    }
}
}

bool UPlanetScaleTools::HasMorphPlayback(){return Playback&&(Playback->Actor.IsValid()||(Playback->Future.IsValid()&&!Playback->Future.IsReady()));}
FString UPlanetScaleTools::StartScaleMorphPlayback(bool DelayMidpoint,bool RecoverCapacity,bool RejectRecoveryCook){
    if(HasScaleGlobe()||HasMorphProbe()||HasMorphCostProbe()||HasMorphPlayback())return TEXT("{\"error\":\"Another globe or diagnostic owns the scene\"}");
    auto* World=GEditor?GEditor->GetEditorWorldContext().World():nullptr;auto* View=GCurrentLevelEditingViewportClient;
    if(!World||!Usable(View,World)||UPlanetCollisionComponent::RunningCooks()!=0||!GEngine->VertexColorViewModeMaterial_ColorOnly)return TEXT("{\"error\":\"Idle perspective editor required\"}");
    if(Playback&&Playback->Future.IsValid())Playback->Future.Get();Playback.Reset();Playback=MakeUnique<FPlayback>();auto& P=*Playback;P.ID=FGuid::NewGuid();P.DelayMidpoint=DelayMidpoint;P.RecoverCapacity=RecoverCapacity;P.RejectRecoveryCook=RejectRecoveryCook;P.Queue=std::make_shared<FPlaybackQueue>();P.Started=FPlatformTime::Seconds();P.View=View;P.SavedLocation=View->GetViewLocation();P.SavedRotation=View->GetViewRotation();
    const bool Dirty=World->GetOutermost()->IsDirty();FActorSpawnParameters Params;Params.ObjectFlags=RF_Transient|RF_TextExportTransient;Params.bTemporaryEditorActor=true;Params.bCreateActorPackage=false;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;P.Actor=World->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);if(!Dirty)World->GetOutermost()->SetDirtyFlag(false);
    if(!P.Actor.IsValid()){FailPlayback(TEXT("Playback actor creation failed"));return GetScaleMorphPlaybackResult();}
    for(TActorIterator<AActor> It(World);It;++It)if(*It!=P.Actor.Get()&&!It->IsTemporarilyHiddenInEditor()){P.Hidden.Add(*It);It->SetIsTemporarilyHiddenInEditor(true);}
    const auto D=S::unit(S::position(89.85,0,0));const auto Camera=D*(S::radius_m+S::sample(D).height_m+500);const FVector Up(D.x,D.y,D.z),Tangent=FVector::CrossProduct(Up,FVector(0,1,0)).GetSafeNormal();View->SetViewLocation(Native(Camera));View->SetViewRotation(FRotationMatrix::MakeFromXZ((Tangent-Up*.45).GetSafeNormal(),Up).Rotator());View->AddRealtimeOverride(true,FText::FromString(TEXT("Planet transition playback")));View->Invalidate();
    P.RenderLog=MakeShared<FPlaybackRenderLog,ESPMode::ThreadSafe>();P.Observer=FSceneViewExtensions::NewExtension<FPlaybackObserver>(P.Actor.Get(),View->Viewport,P.RenderLog);
    P.Future=Async(EAsyncExecution::ThreadPool,[Queue=P.Queue,ID=P.ID,DelayMidpoint]{PreparePlayback(Queue,ID,DelayMidpoint);});P.Ticker=MakeUnique<FPlaybackTicker>();return GetScaleMorphPlaybackResult();
}
FString UPlanetScaleTools::GetScaleMorphPlaybackResult(){
    if(!Playback)return TEXT("{\"state\":\"absent\"}");auto& P=*Playback;auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("session_publication"),double(P.SessionPublication));O->SetNumberField(TEXT("source_version"),double(P.FrozenVersion));O->SetNumberField(TEXT("last_rejected_request_id"),double(P.LastRejectedRequestID));O->SetNumberField(TEXT("last_rejected_source_version"),double(P.LastRejectedSourceVersion));O->SetStringField(TEXT("last_rejection_reason"),P.LastRejectionReason);O->SetNumberField(TEXT("displayed_request_id"),double(P.DisplayedRequestID));O->SetNumberField(TEXT("source_request_id"),double(P.SourceRequestID));O->SetNumberField(TEXT("pending_request_id"),P.Requests.pending()?double(P.Requests.pending()->id):0);O->SetNumberField(TEXT("active_request_id"),P.Requests.active()?double(P.Requests.active()->request.id):0);O->SetBoolField(TEXT("request_retry_required"),P.Requests.retry_required());if(P.Requests.pending()){const auto C=P.Requests.pending()->camera_m;O->SetArrayField(TEXT("pending_camera_m"),JsonVector(FVector(C.x,C.y,C.z)));}if(P.Admission){const auto C=P.Admission->request.camera_m;O->SetArrayField(TEXT("admitted_camera_m"),JsonVector(FVector(C.x,C.y,C.z)));O->SetNumberField(TEXT("request_id"),double(P.Admission->request.id));O->SetNumberField(TEXT("request_attempt"),double(P.Admission->attempt));O->SetNumberField(TEXT("admitted_source_version"),double(P.Admission->source_publication));}O->SetStringField(TEXT("state"),P.State);O->SetStringField(TEXT("id"),P.ID.ToString());O->SetStringField(TEXT("reason"),P.Reason);O->SetBoolField(TEXT("staged_replacement"),P.StageReplacement);O->SetNumberField(TEXT("staged_components"),P.StagedComponents.Num());O->SetNumberField(TEXT("peak_resident_components"),P.PeakResidentComponents);O->SetNumberField(TEXT("staging_ms"),P.StagingMs);O->SetNumberField(TEXT("retirement_ms"),P.RetirementMs);O->SetBoolField(TEXT("reversal_requested"),P.ContinueReversal);O->SetStringField(TEXT("source_id"),P.SourceID.ToString());O->SetNumberField(TEXT("source_publications"),P.InterruptedSamples.Num());O->SetNumberField(TEXT("frozen_publication"),P.FrozenPublication);O->SetNumberField(TEXT("retained_vertices"),double(P.RetainedVertices));O->SetNumberField(TEXT("retained_world_witnesses"),P.RetainedWorldWitnesses);
    if(P.InterruptResult&&(P.InterruptionChecked||!P.Future.IsValid()||P.Future.IsReady())){if(P.InterruptResult->Common){const auto C=P.InterruptResult->Common->target_camera_m;O->SetArrayField(TEXT("prepared_target_camera_m"),JsonVector(FVector(C.x,C.y,C.z)));}O->SetNumberField(TEXT("snapshot_vertices"),double(P.InterruptResult->SnapshotVertices));O->SetNumberField(TEXT("candidate_regions"),double(P.InterruptResult->Regions));O->SetNumberField(TEXT("candidate_triangles"),double(P.InterruptResult->Triangles));O->SetNumberField(TEXT("interruption_preparation_ms"),P.InterruptResult->PreparationMs);O->SetBoolField(TEXT("candidate_published"),P.CandidatePublished);O->SetNumberField(TEXT("initial_global_displacement_m"),P.InterruptResult->Continuity.maximum_displacement_m);O->SetNumberField(TEXT("initial_near_displacement_m"),P.InterruptResult->Continuity.maximum_near_displacement_m);O->SetNumberField(TEXT("initial_color_error"),P.InterruptResult->Continuity.maximum_channel_error);O->SetNumberField(TEXT("initial_checked_triangles"),P.InterruptResult->Continuity.checked_triangles);O->SetNumberField(TEXT("initial_near_triangles"),P.InterruptResult->Continuity.near_triangles);O->SetArrayField(TEXT("initial_camera_m"),JsonVector(FVector(P.InterruptResult->Camera.x,P.InterruptResult->Camera.y,P.InterruptResult->Camera.z)));}
    O->SetBoolField(TEXT("automatic_capacity_recovery"),P.RecoverCapacity);O->SetNumberField(TEXT("recovery_attempts"),double(P.RecoveryAttempts));O->SetNumberField(TEXT("recovery_source_version"),double(P.RecoveryAttemptedVersion));O->SetNumberField(TEXT("recovery_request_id"),double(P.RecoveryRequestID));
    if(P.CompactPublication)O->SetObjectField(TEXT("compact_publication"),P.CompactPublication);
    if(P.CompactResult&&(!P.Future.IsValid()||P.Future.IsReady())&&!P.Compacting){O->SetNumberField(TEXT("compact_preparation_ms"),P.CompactResult->PreparationMs);O->SetNumberField(TEXT("compact_global_m"),P.CompactResult->Continuity.maximum_displacement_m);O->SetNumberField(TEXT("compact_near_m"),P.CompactResult->Continuity.maximum_near_displacement_m);O->SetNumberField(TEXT("compact_color_error"),P.CompactResult->Continuity.maximum_channel_error);O->SetNumberField(TEXT("compact_triangles"),P.CompactResult->Continuity.checked_triangles);O->SetNumberField(TEXT("compact_near_triangles"),P.CompactResult->Continuity.near_triangles);O->SetArrayField(TEXT("compact_camera_m"),JsonVector(FVector(P.CompactResult->Camera.x,P.CompactResult->Camera.y,P.CompactResult->Camera.z)));}
    if(P.CompactRenderLog){FScopeLock Lock(&P.CompactRenderLog->Mutex);O->SetBoolField(TEXT("compact_render_complete"),P.CompactRenderLog->Finished);}
    O->SetStringField(TEXT("scope"),TEXT("61-state native diagnostic; current-camera measurements do not enable live terrain following or establish GPU FPS/visual acceptance"));O->SetNumberField(TEXT("published_states"),P.Samples.Num());O->SetNumberField(TEXT("components"),P.Components.Num());O->SetNumberField(TEXT("waiting_ticks"),P.Holds);O->SetNumberField(TEXT("initial_hold_seconds"),2);O->SetBoolField(TEXT("injected_midpoint_delay"),P.DelayMidpoint);O->SetNumberField(TEXT("running_cooks"),UPlanetCollisionComponent::RunningCooks());O->SetBoolField(TEXT("cleanup_confirmed"),P.CleanupConfirmed);O->SetBoolField(TEXT("camera_restored"),P.Restored);
    {std::lock_guard Lock(P.Queue->Mutex);O->SetNumberField(TEXT("ready_states"),P.Queue->Ready.size());O->SetNumberField(TEXT("maximum_ready_states"),P.Queue->MaximumReady);O->SetBoolField(TEXT("worker_finished"),P.Queue->Finished);}
    if(P.RenderLog){FScopeLock Lock(&P.RenderLog->Mutex);O->SetBoolField(TEXT("render_complete"),P.RenderLog->Finished);O->SetBoolField(TEXT("render_truncated"),P.RenderLog->Truncated);O->SetNumberField(TEXT("render_submissions"),P.RenderLog->Frames.Num());int32 Completed=0;for(const auto& Frame:P.RenderLog->Frames)Completed+=Frame.Completed>0;O->SetNumberField(TEXT("render_callbacks"),Completed);}return Encode(O);
}
FString UPlanetScaleTools::GetScaleMorphPlaybackPage(int32 Offset,int32 Limit){
    if(!Playback||Offset<0||Offset>Playback->Samples.Num()||Limit<1||Limit>16)return TEXT("{\"error\":\"Invalid playback page\"}");auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),Playback->ID.ToString());O->SetNumberField(TEXT("offset"),Offset);O->SetNumberField(TEXT("total"),Playback->Samples.Num());TArray<TSharedPtr<FJsonValue>> Rows;for(int32 I=Offset;I<FMath::Min(Offset+Limit,Playback->Samples.Num());++I)Rows.Add(Playback->Samples[I]);O->SetArrayField(TEXT("samples"),Rows);return Encode(O);
}
FString UPlanetScaleTools::CancelScaleMorphPlayback(){if(!Playback)return TEXT("{\"state\":\"absent\"}");Playback->State=TEXT("cancelled");CleanupPlayback();return GetScaleMorphPlaybackResult();}
void UPlanetScaleTools::DrainMorphPlayback(){if(!Playback)return;CancelScaleMorphPlayback();if(Playback->Future.IsValid())Playback->Future.Wait();Playback.Reset();}

FString UPlanetScaleTools::GetScaleMorphPlaybackRenderPage(int32 Offset,int32 Limit){
    if(!Playback||!Playback->RenderLog||Offset<0||Limit<1||Limit>64)return TEXT("{\"error\":\"Invalid render page\"}");
    auto& P=*Playback;FScopeLock Lock(&P.RenderLog->Mutex);if(Offset>P.RenderLog->Frames.Num())return TEXT("{\"error\":\"Render page unavailable\"}");
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),P.ID.ToString());O->SetNumberField(TEXT("offset"),Offset);O->SetNumberField(TEXT("total"),P.RenderLog->Frames.Num());TArray<TSharedPtr<FJsonValue>> Rows;
    for(int32 I=Offset;I<FMath::Min(Offset+Limit,P.RenderLog->Frames.Num());++I){const auto& Frame=P.RenderLog->Frames[I];auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("frame"),Frame.Number);Row->SetNumberField(TEXT("publication_index"),Frame.Index);Row->SetNumberField(TEXT("width"),Frame.Width);Row->SetNumberField(TEXT("height"),Frame.Height);Row->SetNumberField(TEXT("submitted_s"),Frame.Submitted);Row->SetNumberField(TEXT("render_callback_s"),Frame.Completed);Rows.Add(MakeShared<FJsonValueObject>(Row));}
    O->SetArrayField(TEXT("frames"),Rows);return Encode(O);
}

FString UPlanetScaleTools::InterruptScaleMorphPlayback(bool RejectCandidate,bool ContinueReversal,bool RejectHandover,bool StageReplacement,bool RejectStageCook){
    if(!Playback||(Playback->State!=TEXT("playing")&&Playback->State!=TEXT("reversal-playing")&&Playback->State!=TEXT("completed"))||Playback->Samples.Num()<2||Playback->Samples.Num()>61)return TEXT("{\"error\":\"An active intermediate playback publication is required\"}");
    if(FPlatformTime::Seconds()-Playback->Started>120)return TEXT("{\"error\":\"Playback diagnostic deadline expired; restart required\"}");
    auto& P=*Playback;const auto D=S::unit(StageReplacement?S::position(89.75,40,0):S::position(89.85,0,0));const auto Camera=D*(S::radius_m+S::sample(D).height_m+500);
    const auto Request=P.Requests.submit(Camera);if(!Request)return TEXT("{\"error\":\"Request admission rejected\"}");
    P.PendingOptions={Request->id,RejectCandidate,ContinueReversal,RejectHandover,StageReplacement,RejectStageCook};BeginRequestedInterruption();
    return GetScaleMorphPlaybackResult();
}

FString UPlanetScaleTools::QueueScaleMorphDestination(double Latitude,double Longitude,double AboveSurfaceM){
    if(!Playback||Playback->State==TEXT("failed")||Playback->State==TEXT("cancelled")||!Playback->Actor.IsValid()||!Usable(Playback->View,Playback->Actor->GetWorld()))return TEXT("{\"error\":\"An owned playback editor context is required\"}");
    if(FPlatformTime::Seconds()-Playback->Started>120)return TEXT("{\"error\":\"Playback diagnostic deadline expired; restart required\"}");
    if(!FMath::IsFinite(Latitude)||!FMath::IsFinite(Longitude)||!FMath::IsFinite(AboveSurfaceM)||Latitude<-90||Latitude>90||Longitude<-180||Longitude>180||AboveSurfaceM<10||AboveSurfaceM>20000000)return TEXT("{\"error\":\"Destination outside supported diagnostic range\"}");
    auto& P=*Playback;const auto D=S::unit(S::position(Latitude,Longitude,0));const auto Request=P.Requests.submit(D*(S::radius_m+S::sample(D).height_m+AboveSurfaceM));if(!Request)return TEXT("{\"error\":\"Request admission rejected\"}");
    P.PendingOptions={Request->id,false,true,false,true,false};return GetScaleMorphPlaybackResult();
}

FString UPlanetScaleTools::GetScaleMorphInterruptedPage(int32 Offset,int32 Limit){
    if(!Playback||Offset<0||Offset>Playback->InterruptedSamples.Num()||Limit<1||Limit>16)return TEXT("{\"error\":\"Invalid interrupted page\"}");
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),Playback->SourceID.ToString());O->SetNumberField(TEXT("offset"),Offset);O->SetNumberField(TEXT("total"),Playback->InterruptedSamples.Num());TArray<TSharedPtr<FJsonValue>> Rows;for(int32 I=Offset;I<FMath::Min(Offset+Limit,Playback->InterruptedSamples.Num());++I)Rows.Add(Playback->InterruptedSamples[I]);O->SetArrayField(TEXT("samples"),Rows);return Encode(O);
}

FString UPlanetScaleTools::RetireScaleMorphEndpoint(bool RejectCook,bool RejectHandover){
    if(!Playback)return TEXT("{\"error\":\"A completed owned transition is required\"}");auto& P=*Playback;
    if((P.State!=TEXT("completed")&&P.State!=TEXT("interrupted-rejected")&&P.State!=TEXT("compact-rejected"))||!P.Displayed||P.Displayed->Index!=LastFrame||P.Displayed->Compact||P.Samples.Num()!=LastFrame+1||P.Requests.active()||!P.Actor.IsValid()||!Usable(P.View,P.Actor->GetWorld())||(P.Future.IsValid()&&!P.Future.IsReady())||UPlanetCollisionComponent::RunningCooks()!=0)return TEXT("{\"error\":\"A drained completed noncompact endpoint is required\"}");
    if(FPlatformTime::Seconds()-P.Started>120)return TEXT("{\"error\":\"Playback diagnostic deadline expired; restart required\"}");
    {FScopeLock Lock(&P.RenderLog->Mutex);if(!P.RenderLog->Finished)return TEXT("{\"error\":\"Completed endpoint renderer callback required\"}");}
    if(P.Future.IsValid())P.Future.Get();P.SourceID=P.ID;P.ReversalID=P.ID;P.SourceRequestID=P.DisplayedRequestID;P.FrozenVersion=P.SessionPublication;P.FrozenPublication=P.Samples.Num();P.InterruptNativeCamera=P.View->GetViewLocation();const auto C=(P.InterruptNativeCamera-Centre)*.01;P.InterruptCamera={C.X,C.Y,C.Z};
    if(!VerifyRetained())return TEXT("{\"error\":\"Completed source validation failed\"}");
    P.Compacting=true;P.CompactPublication.Reset();P.CompactRenderLog.Reset();P.CompactResult=std::make_shared<FCompactResult>();P.RejectStageCook=RejectCook;P.RejectHandover=RejectHandover;P.PeakResidentComponents=P.Components.Num();P.StagingMs=P.RetirementMs=0;P.Reason.Empty();P.Queue=std::make_shared<FPlaybackQueue>();P.State=TEXT("compact-preparing");
    P.Future=Async(EAsyncExecution::ThreadPool,[Queue=P.Queue,Source=P.Displayed,Result=P.CompactResult,Camera=P.InterruptCamera]{PrepareCompact(Queue,Source,Result,Camera);});return GetScaleMorphPlaybackResult();
}
