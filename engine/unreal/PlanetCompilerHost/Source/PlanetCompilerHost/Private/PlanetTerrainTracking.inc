// Included after the private terrain pipeline helpers. All controller mutations
// and actual view observations occur on the game thread.
#include "EditorViewportClient.h"
#include "LevelEditorViewport.h"
#include "SEditorViewport.h"
#include "Slate/SceneViewport.h"
#include "SceneView.h"
#include "StereoRendering.h"
#include "SceneViewExtension.h"
#include "SceneViewExtensionContext.h"
#include "TickableEditorObject.h"
#include "RenderingThread.h"
#include <cfenv>

namespace TerrainTools
{
constexpr double ViewFreshSeconds=.5, AdmissionSeconds=.2;
TArray<TSharedPtr<FJsonValue>> StringArray(const TArray<FString>& Keys){TArray<TSharedPtr<FJsonValue>> A;for(const auto& K:Keys)A.Add(MakeShared<FJsonValueString>(K));return A;}
TArray<TSharedPtr<FJsonValue>> VectorArray(const FVector& V){return {MakeShared<FJsonValueNumber>(V.X),MakeShared<FJsonValueNumber>(V.Y),MakeShared<FJsonValueNumber>(V.Z)};}
TArray<FString> ActiveKeys(const APlanetDiagnosticTerrain* A){TArray<FString> K;if(A&&A->ActiveData())for(const auto& L:A->ActiveData()->Leaves)K.Add(L.Key);return K;}
bool SameView(const FPlanetTerrainView& A,const FPlanetTerrainView& B)
{return A.Position==B.Position&&A.Right==B.Right&&A.Up==B.Up&&A.Forward==B.Forward&&A.Width==B.Width&&A.Height==B.Height&&A.FocalX==B.FocalX&&A.FocalY==B.FocalY&&A.PrincipalX==B.PrincipalX&&A.PrincipalY==B.PrincipalY&&A.NearM==B.NearM;}
struct FCameraPathPose {FVector Location;FRotator Rotation;};
struct FCameraPath
{
    FString Id,Request,State=TEXT("running"),Reason;
    TArray<FCameraPathPose> Poses;
    TArray<TSharedPtr<FJsonValue>> Steps;
    double Started=FPlatformTime::Seconds(),Finished=0,NextDue=0,IntervalSeconds=.03;
    int32 NextPose=0,SubmittedPoses=0,DrawingPose=INDEX_NONE;
};
bool ParseCameraPath(const FString& JsonText,double IntervalMs,TArray<FCameraPathPose>& Out,FString& Error)
{
    Out.Reset();Error=TEXT("Camera path requires 1-64 finite six-number poses, at most 32768 characters, and a 20-100 ms interval.");
    if(!FMath::IsFinite(IntervalMs)||IntervalMs<20||IntervalMs>100||JsonText.Len()>32768)return false;
    TArray<TSharedPtr<FJsonValue>> Rows;if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText),Rows)||Rows.Num()<1||Rows.Num()>64)return false;
    TArray<FCameraPathPose> Parsed;
    for(const auto& Row:Rows)
    {
        const TArray<TSharedPtr<FJsonValue>>* Fields=nullptr;if(!Row||!Row->TryGetArray(Fields)||!Fields||Fields->Num()!=6)return false;
        double N[6];for(int32 I=0;I<6;++I)if(!(*Fields)[I]||(*Fields)[I]->Type!=EJson::Number||!(*Fields)[I]->TryGetNumber(N[I])||!FMath::IsFinite(N[I]))return false;
        if(FMath::Abs(N[0]/100.)>1e8||FMath::Abs(N[1]/100.)>1e8||FMath::Abs((N[2]-10000000.)/100.)>1e8){Error=TEXT("Camera path position exceeds the supported source-view envelope.");return false;}
        for(int32 I=3;I<6;++I)if(FMath::Abs(N[I])>360){Error=TEXT("Camera path angles must be within -360 to 360 degrees.");return false;}
        Parsed.Add({FVector(N[0],N[1],N[2]),FRotator(N[3],N[4],N[5])});
    }
    Out=MoveTemp(Parsed);Error.Reset();return true;
}
struct FTracking
{
    FString Id,SourceId,DisplayId,State=TEXT("catalog"),Reason,Root,Executable,AcceptedJobId,AcceptedPlanId,AcceptedTransfer;
    FTerrainRequest Source;
    FPlanetTerrainViewPolicy Policy;
    TWeakObjectPtr<APlanetDiagnosticTerrain> Actor;
    TWeakObjectPtr<UWorld> World;
    TWeakPtr<SEditorViewport> Widget;
    TWeakPtr<FEditorViewportClient> Client;
    TWeakPtr<FSceneViewport> Viewport;
    TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe> Catalog;
    bool Running=true,HaveView=false,NeedPlan=false,Accepted=false,LastBudgetMet=true;
    FPlanetTerrainView View;
    FPlanetTerrainViewPlan Desired;
    TSharedPtr<FJsonObject> Raw,Evaluation;
    uint64 Sequence=0,DesiredSequence=0,PlannedSequence=0,AcceptedSequence=0;
    uint64 Starts=0,Publications=0,Reuses=0,Coalesced=0,Dropped=0;
    int32 ActorPublications=0,InitialPublications=0;
    double Started=FPlatformTime::Seconds(),Observed=0,LastAdmission=0,LastPublication=0,OverBudgetSince=0,LastBudgetObservation=0,ObservedUnmetSeconds=0,PrepareMs=0,CookMs=0,ApplyMs=0,CatalogMs=0;
    TArray<TSharedPtr<FJsonValue>> Rows;
    FString Snapshot,SnapshotId,SnapshotHash;
    TSharedPtr<FCameraPath> CameraPath;
};
TSharedPtr<FTracking,ESPMode::ThreadSafe> Tracking;
class FTrackingObserver;
TSharedPtr<FTrackingObserver,ESPMode::ThreadSafe> Observer;
FDelegateHandle TrackingPIEHandle;

void CancelCameraPath(FTracking& T,const FString& Reason)
{if(T.CameraPath&&T.CameraPath->State==TEXT("running")){T.CameraPath->State=TEXT("cancelled");T.CameraPath->Reason=Reason;T.CameraPath->Finished=FPlatformTime::Seconds();}}
bool TrackingOwnsPipeline(){return Tracking&&Tracking->Running;}
FString PendingOperation(const FTracking& T)
{
    if(Current&&Current->bCatalogOnly&&Worker.IsValid()&&!Worker.IsReady())return TEXT("catalog");
    if(Worker.IsValid()&&!Worker.IsReady())return TEXT("preparation");
    if(Cooking())return TEXT("cook");
    return TEXT("none");
}
void StopTracking(const FString& Reason)
{
    check(IsInGameThread());if(!Tracking||!Tracking->Running)return;
    auto& T=*Tracking;CancelCameraPath(T,Reason);T.Running=false;T.State=TEXT("stopped");T.Reason=Reason;T.NeedPlan=false;
    if(auto* A=T.Actor.Get()){A->CancelPending();A->FollowingState=TEXT("stopped: ")+Reason;}
    if(Current)Current->Cancel.store(true);if(PendingCook.IsValid())PendingCook->Cancel();
}
void TrackingPreBeginPIE(bool){StopTracking(TEXT("PIE_requested"));}
void RememberCompleted(const FJob& J)
{
    // One serialized result, no prepared/cooked revision history.
    if(J.Output.Len()>8*1024*1024||J.ViewTransfer.IsEmpty()||!J.Prepared)return;
    LastCompletedView={J.Id,J.PlanId,J.ViewTransfer,J.Output,J.Prepared->SourceId,J.Prepared->RevisionId,(J.Finished-J.Started)*1000};
}
TSharedRef<FJsonObject> CompletedViewStatus()
{
    auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("job_id"),LastCompletedView.JobId);O->SetStringField(TEXT("state"),TEXT("completed"));O->SetStringField(TEXT("plan_id"),LastCompletedView.PlanId);O->SetStringField(TEXT("view_transfer"),LastCompletedView.Transfer);O->SetStringField(TEXT("source_id"),LastCompletedView.SourceId);O->SetStringField(TEXT("revision_id"),LastCompletedView.RevisionId);O->SetNumberField(TEXT("result_chars"),LastCompletedView.Output.Len());O->SetNumberField(TEXT("elapsed_ms"),LastCompletedView.ElapsedMs);return O;
}
TSharedRef<FJsonObject> TrackingStatus(const FTracking& T)
{
    const double Now=FPlatformTime::Seconds();const auto* A=T.Actor.Get();auto O=MakeShared<FJsonObject>();
    O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("tracking_id"),T.Id);O->SetStringField(TEXT("state"),T.State);O->SetStringField(TEXT("stop_reason"),T.Reason);O->SetStringField(TEXT("display_id"),T.DisplayId);O->SetStringField(TEXT("source_id"),T.SourceId);
    O->SetNumberField(TEXT("observed_sequence"),T.Sequence);O->SetNumberField(TEXT("accepted_sequence"),T.AcceptedSequence);O->SetNumberField(TEXT("desired_sequence"),T.DesiredSequence);O->SetNumberField(TEXT("desired_plan_sequence"),T.PlannedSequence);
    O->SetStringField(TEXT("accepted_plan_id"),T.AcceptedPlanId);O->SetStringField(TEXT("desired_plan_id"),T.Desired.Id);O->SetArrayField(TEXT("desired_leaf_keys"),StringArray(T.Desired.Keys));O->SetStringField(TEXT("accepted_view_transfer"),T.AcceptedTransfer);O->SetStringField(TEXT("last_job_id"),T.AcceptedJobId);
    O->SetStringField(TEXT("last_completed_job_id"),LastCompletedView.JobId);O->SetStringField(TEXT("last_completed_plan_id"),LastCompletedView.PlanId);
    O->SetStringField(TEXT("revision_id"),A?A->RevisionId:TEXT(""));O->SetStringField(TEXT("collision_revision_id"),A?A->Status()->GetStringField(TEXT("collision_revision_id")):TEXT(""));O->SetArrayField(TEXT("committed_leaf_keys"),StringArray(ActiveKeys(A)));O->SetStringField(TEXT("collision_source_id"),A?A->Status()->GetStringField(TEXT("collision_source_id")):TEXT(""));O->SetBoolField(TEXT("collision_enabled"),A&&A->Status()->GetBoolField(TEXT("collision_enabled")));O->SetBoolField(TEXT("supported_transform"),A&&A->SupportedTransform());
    const bool Fresh=T.Running&&T.HaveView&&Now-T.Observed<=ViewFreshSeconds;
    O->SetBoolField(TEXT("observation_fresh"),Fresh);O->SetNumberField(TEXT("freshness_limit_ms"),ViewFreshSeconds*1000);O->SetNumberField(TEXT("observation_age_ms"),T.HaveView?(Now-T.Observed)*1000:-1);O->SetNumberField(TEXT("last_publication_age_ms"),T.LastPublication>0?(Now-T.LastPublication)*1000:-1);O->SetNumberField(TEXT("last_publication_seconds"),T.LastPublication);O->SetNumberField(TEXT("over_budget_ms"),T.ObservedUnmetSeconds*1000);O->SetStringField(TEXT("over_budget_timing"),TEXT("consecutive evaluated submissions with at most 500 ms between observations; frozen when stopped or stale"));
    bool Ready=false;if(T.Evaluation){O->SetObjectField(TEXT("evaluation"),T.Evaluation);Ready=Fresh&&T.Evaluation->GetBoolField(TEXT("within_budget"))&&T.Evaluation->GetBoolField(TEXT("pin_satisfied"))&&A&&A->SupportedTransform()&&A->Status()->GetBoolField(TEXT("collision_enabled"))&&A->Status()->GetStringField(TEXT("collision_source_id"))==T.SourceId&&A->RevisionId==O->GetStringField(TEXT("collision_revision_id"));}else O->SetField(TEXT("evaluation"),MakeShared<FJsonValueNull>());O->SetBoolField(TEXT("ready"),Ready);
    if(T.HaveView){O->SetObjectField(TEXT("view"),TerrainViewJson(T.View));O->SetObjectField(TEXT("raw_view"),T.Raw);}O->SetObjectField(TEXT("policy"),TerrainPolicyJson(T.Policy));O->SetStringField(TEXT("pending_operation"),PendingOperation(T));
    auto Q=MakeShared<FJsonObject>();Q->SetNumberField(TEXT("preparation"),(Worker.IsValid()&&!Worker.IsReady())?1:0);Q->SetNumberField(TEXT("cook"),Cooking()?1:0);Q->SetNumberField(TEXT("desired"),T.Running&&T.NeedPlan?1:0);O->SetObjectField(TEXT("queue"),Q);
    auto Counts=MakeShared<FJsonObject>();Counts->SetNumberField(TEXT("starts"),T.Starts);Counts->SetNumberField(TEXT("publications"),T.Publications);Counts->SetNumberField(TEXT("reuses"),T.Reuses);Counts->SetNumberField(TEXT("coalesced"),T.Coalesced);O->SetObjectField(TEXT("counts"),Counts);
    O->SetNumberField(TEXT("prepare_ms"),T.PrepareMs);O->SetNumberField(TEXT("cook_ms"),T.CookMs);O->SetNumberField(TEXT("apply_ms"),T.ApplyMs);O->SetNumberField(TEXT("catalog_ms"),T.CatalogMs);O->SetNumberField(TEXT("rows"),T.Rows.Num());O->SetNumberField(TEXT("dropped_rows"),T.Dropped);return O;
}
bool EvaluateCurrent(FTracking& T,bool Submission=false)
{
    if(!T.Catalog||!T.HaveView)return true;FString Error;
    if(!EvaluateTerrainView(*T.Catalog,T.View,T.Policy,ActiveKeys(T.Actor.Get()),T.Evaluation,Error)){StopTracking(TEXT("view_evaluation: ")+Error);return false;}
    const bool Met=T.Evaluation->GetBoolField(TEXT("within_budget"));
    if(Submission)
    {
        if(!Met&&!T.LastBudgetMet&&T.LastBudgetObservation>0&&T.Observed-T.LastBudgetObservation<=ViewFreshSeconds)T.ObservedUnmetSeconds+=T.Observed-T.LastBudgetObservation;
        else T.ObservedUnmetSeconds=0;
        T.LastBudgetMet=Met;T.LastBudgetObservation=T.Observed;
    }
    return true;
}
bool CaptureView(const FSceneView& V,FPlanetTerrainView& Out,TSharedPtr<FJsonObject>& Raw,FString& Error)
{
    Raw.Reset();
    const auto Reject=[&Error](const TCHAR* Reason){Error=Reason;return false;};
    if(!V.IsPerspectiveProjection())return Reject(TEXT("unsupported_orthographic_projection"));
    if(IStereoRendering::IsStereoEyeView(V))return Reject(TEXT("unsupported_stereo_eye_view"));
    if(V.bIsSceneCapture)return Reject(TEXT("unsupported_scene_capture"));
    if(std::fegetround()!=FE_TONEAREST)return Reject(TEXT("unsupported_rounding_mode"));
    const FVector2D Jitter=V.ViewMatrices.GetTemporalAAJitter();
    if(Jitter.X!=0.||Jitter.Y!=0.)return Reject(TEXT("temporal_aa_jitter_at_submission"));
    // UE 5.8 fills ViewToClipNoAA later in InitViews. At this actual
    // BeginRenderViewFamily boundary, ViewToClip is populated and has no AA
    // jitter. Read it directly; never initialize or alter the renderer's view.
    const auto& M=V.ViewMatrices.GetViewToClip();
    for(int32 I=0;I<4;++I)for(int32 J=0;J<4;++J)if(!FMath::IsFinite(M.M[I][J]))return Reject(TEXT("nonfinite_projection_matrix"));
    for(const auto& P:TArray<FIntPoint>{{0,1},{0,2},{0,3},{1,0},{1,2},{1,3},{3,0},{3,1},{3,3}})if(FMath::Abs(M.M[P.X][P.Y])>1e-12){Error=FString::Printf(TEXT("unsupported_projection_entry_%d_%d"),P.X,P.Y);return false;}
    if(FMath::Abs(M.M[2][3]-1)>1e-12||M.M[0][0]<=0||M.M[1][1]<=0)return Reject(TEXT("unsupported_perspective_projection_format"));
    const auto& Rect=V.UnscaledViewRect;Out.Width=Rect.Width();Out.Height=Rect.Height();Out.FocalX=Out.Width*.5*M.M[0][0];Out.FocalY=Out.Height*.5*M.M[1][1];Out.PrincipalX=Out.Width*.5*(1+M.M[2][0]);Out.PrincipalY=Out.Height*.5*(1-M.M[2][1]);Out.NearM=V.NearClippingDistance/100.;
    const FVector Origin=V.ViewMatrices.GetViewOrigin(),Right=V.GetViewRight(),Up=V.GetViewUp(),Forward=V.GetViewDirection();
    Out.Position=FVector(Origin.X/100.,-Origin.Y/100.,(Origin.Z-10000000.)/100.);Out.Right=FVector(Right.X,-Right.Y,Right.Z);Out.Up=FVector(Up.X,-Up.Y,Up.Z);Out.Forward=FVector(Forward.X,-Forward.Y,Forward.Z);
    if(Out.Width<64||Out.Width>8192||Out.Height<64||Out.Height>8192)return Reject(TEXT("viewport_rectangle_out_of_range"));
    if(!FMath::IsFinite(Out.NearM)||Out.NearM<1e-4||Out.NearM>1e4)return Reject(TEXT("near_plane_out_of_range"));
    for(const FVector& B:TArray<FVector>{Out.Position,Out.Right,Out.Up,Out.Forward})for(int32 I=0;I<3;++I)if(!FMath::IsFinite(B[I]))return Reject(TEXT("nonfinite_view_origin_or_basis"));
    for(int32 I=0;I<3;++I)if(FMath::Abs(Out.Position[I])>1e8)return Reject(TEXT("view_origin_out_of_range"));
    for(const FVector& B:TArray<FVector>{Out.Right,Out.Up,Out.Forward})if(FMath::Abs(B.Size()-1)>1e-6)return Reject(TEXT("view_basis_not_unit"));
    if(FMath::Abs(FVector::DotProduct(Out.Right,Out.Up))>1e-6||FMath::Abs(FVector::DotProduct(Out.Right,Out.Forward))>1e-6||FMath::Abs(FVector::DotProduct(Out.Up,Out.Forward))>1e-6||!FVector::CrossProduct(Out.Right,Out.Up).Equals(-Out.Forward,1e-6))return Reject(TEXT("unsupported_view_basis"));
    if(Out.FocalX<1||Out.FocalX>1e7||Out.FocalY<1||Out.FocalY>1e7||FMath::Abs(Out.PrincipalX)>16384||FMath::Abs(Out.PrincipalY)>16384)return Reject(TEXT("projection_intrinsics_out_of_range"));
    Raw=MakeShared<FJsonObject>();Raw->SetArrayField(TEXT("origin_world_cm"),VectorArray(Origin));Raw->SetArrayField(TEXT("right_world"),VectorArray(Right));Raw->SetArrayField(TEXT("up_world"),VectorArray(Up));Raw->SetArrayField(TEXT("forward_world"),VectorArray(Forward));Raw->SetNumberField(TEXT("near_cm"),V.NearClippingDistance);
    Raw->SetStringField(TEXT("projection_source"),TEXT("ViewMatrices.GetViewToClip@BeginRenderViewFamily_pre_temporal_aa"));Raw->SetArrayField(TEXT("temporal_aa_jitter"),{MakeShared<FJsonValueNumber>(Jitter.X),MakeShared<FJsonValueNumber>(Jitter.Y)});
    TArray<TSharedPtr<FJsonValue>> Matrix;for(int32 I=0;I<4;++I){TArray<TSharedPtr<FJsonValue>> Row;for(int32 J=0;J<4;++J)Row.Add(MakeShared<FJsonValueNumber>(M.M[I][J]));Matrix.Add(MakeShared<FJsonValueArray>(Row));}Raw->SetArrayField(TEXT("projection_no_aa"),Matrix);auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("x"),Rect.Min.X);R->SetNumberField(TEXT("y"),Rect.Min.Y);R->SetNumberField(TEXT("width"),Rect.Width());R->SetNumberField(TEXT("height"),Rect.Height());Raw->SetObjectField(TEXT("rect"),R);Error.Reset();return true;
}
void Observe(FTracking& T,const FSceneViewFamily& Family,const FSceneView& V)
{
    check(IsInGameThread());if(!T.Running)return;auto* A=T.Actor.Get();if(!A||!A->HasActive()||!A->SupportedTransform()||A->ActiveData()->SourceId!=T.SourceId){StopTracking(TEXT("actor_or_transform_lost"));return;}
    FPlanetTerrainView NewView;TSharedPtr<FJsonObject> Raw;FString Error;if(!CaptureView(V,NewView,Raw,Error)){StopTracking(Error);return;}
    const bool Changed=!T.HaveView||!SameView(T.View,NewView);++T.Sequence;T.Observed=FPlatformTime::Seconds();
    if(Changed){if(T.Accepted&&T.NeedPlan)++T.Coalesced;T.DesiredSequence=T.Sequence;T.NeedPlan=true;}
    T.HaveView=true;T.View=NewView;T.Raw=Raw;if(!EvaluateCurrent(T,true))return;
    auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("sequence"),T.Sequence);Row->SetNumberField(TEXT("observed_seconds"),T.Observed);Row->SetNumberField(TEXT("frame_number"),Family.FrameNumber);Row->SetNumberField(TEXT("frame_counter"),Family.FrameCounter);Row->SetObjectField(TEXT("view"),TerrainViewJson(T.View));Row->SetObjectField(TEXT("raw_view"),Raw);Row->SetObjectField(TEXT("policy"),TerrainPolicyJson(T.Policy));
    if(T.CameraPath&&T.CameraPath->DrawingPose!=INDEX_NONE){Row->SetStringField(TEXT("path_id"),T.CameraPath->Id);Row->SetNumberField(TEXT("path_pose_index"),T.CameraPath->DrawingPose);}
    const auto S=A->Status();Row->SetObjectField(TEXT("inspection_transform"),S->GetObjectField(TEXT("inspection_transform")));Row->SetStringField(TEXT("source_id"),A->ActiveData()->SourceId);Row->SetStringField(TEXT("revision_id"),A->RevisionId);Row->SetStringField(TEXT("collision_revision_id"),S->GetStringField(TEXT("collision_revision_id")));Row->SetStringField(TEXT("collision_source_id"),S->GetStringField(TEXT("collision_source_id")));Row->SetBoolField(TEXT("collision_enabled"),S->GetBoolField(TEXT("collision_enabled")));Row->SetBoolField(TEXT("supported_transform"),S->GetBoolField(TEXT("supported_transform")));Row->SetArrayField(TEXT("committed_leaf_keys"),StringArray(ActiveKeys(A)));
    if(T.Evaluation)Row->SetObjectField(TEXT("evaluation"),T.Evaluation);else Row->SetField(TEXT("evaluation"),MakeShared<FJsonValueNull>());
    Row->SetNumberField(TEXT("accepted_sequence"),T.AcceptedSequence);Row->SetNumberField(TEXT("desired_sequence"),T.DesiredSequence);Row->SetStringField(TEXT("pending_operation"),PendingOperation(T));Row->SetNumberField(TEXT("publication_count"),A->Publications()-T.InitialPublications);Row->SetNumberField(TEXT("last_publication_seconds"),A->Publications()>T.InitialPublications?A->PublicationSeconds():0);Row->SetNumberField(TEXT("over_budget_ms"),T.ObservedUnmetSeconds*1000);
    if(T.Rows.Num()==256){T.Rows.RemoveAt(0);++T.Dropped;}T.Rows.Add(MakeShared<FJsonValueObject>(Row));
}
class FTrackingObserver final : public FSceneViewExtensionBase
{
public:
    FTrackingObserver(const FAutoRegister& R,TSharedPtr<FTracking,ESPMode::ThreadSafe> In):FSceneViewExtensionBase(R),Owner(In){}
    virtual void BeginRenderViewFamily(FSceneViewFamily& Family) override
    {
        auto T=Owner.Pin();if(!T||!T->Running||Family.EngineShowFlags.HitProxies)return;
        if(Family.Views.Num()!=1){StopTracking(TEXT("unsupported_multiple_views"));return;}
        if(!T->World.IsValid()||Family.Scene!=T->World->Scene)return;Observe(*T,Family,*Family.Views[0]);
    }
protected:
    virtual bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& C) const override
    {auto T=Owner.Pin();if(!T||!T->Running||!T->World.IsValid())return false;const auto V=T->Viewport.Pin();return V.IsValid()&&T->Widget.IsValid()&&C.Viewport==V.Get()&&C.GetWorld()==T->World.Get();}
private:TWeakPtr<FTracking,ESPMode::ThreadSafe> Owner;
};
void TickTracking()
{
    check(IsInGameThread());Reap();if(!Tracking||!Tracking->Running)return;auto& T=*Tracking;auto* A=T.Actor.Get();const auto W=T.Widget.Pin();const auto C=T.Client.Pin();const auto V=T.Viewport.Pin();
    if(!Editor()||!A||!T.World.IsValid()||A->GetWorld()!=T.World.Get()||GEditor->GetEditorWorldContext().World()!=T.World.Get()||!A->SupportedTransform()||!W||!C||!V||W->GetViewportClient()!=C||W->GetSceneViewport()!=V||!GEditor->GetLevelViewportClients().Contains(static_cast<FLevelEditorViewportClient*>(C.Get()))||!C->IsPerspective()||C->GetWorld()!=T.World.Get())
    {StopTracking(TEXT("editor_viewport_world_or_transform_lost"));return;}
    if(A->ActiveData()->SourceId!=T.SourceId){StopTracking(TEXT("source_identity_changed"));return;}
    if(T.State==TEXT("catalog"))
    {
        if(Worker.IsValid()&&!Worker.IsReady())return;
        FScopeLock Lock(&Current->Mutex);if(Current->State!=TEXT("completed")||!Current->Catalog){StopTracking(TEXT("catalog_failed: ")+Current->Error);return;}
        T.Catalog=Current->Catalog;T.CatalogMs=(Current->Finished-Current->Started)*1000;T.State=TEXT("following");T.NeedPlan=T.HaveView;
    }
    if(T.Accepted)
    {
        if(T.State==TEXT("preparing"))
        {
            if(Worker.IsValid()&&!Worker.IsReady())return;
            TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data;
            {FScopeLock Lock(&Current->Mutex);if(Current->Id!=T.AcceptedJobId||Current->State!=TEXT("completed")||!Current->Prepared){StopTracking(TEXT("preparation_failed: ")+Current->Error);return;}RememberCompleted(*Current);Data=Current->Prepared;T.PrepareMs=(Current->Finished-Current->Started)*1000;}
            const uint64 Generation=A->BeginRequest(T.AcceptedJobId,A->Mode);PendingCook.Reset(NewObject<UPlanetTerrainCook>(GetTransientPackage(),NAME_None,RF_Transient));CookJobId=T.AcceptedJobId;T.State=TEXT("cooking");A->FollowingState=T.State;PendingCook->Start(Data,A,Generation);return;
        }
        if(T.State==TEXT("cooking"))
        {
            if(Cooking())return;
            if(A->IsPending()||!Current->Prepared||A->RevisionId!=Current->Prepared->RevisionId||!A->LastPublicationError.IsEmpty()){StopTracking(TEXT("publication_failed: ")+A->LastPublicationError);return;}
            T.Accepted=false;T.State=TEXT("following");++T.Publications;T.ActorPublications=A->Publications();T.LastPublication=A->PublicationSeconds();const auto S=A->Status();T.CookMs=S->GetNumberField(TEXT("cook_ms"));T.ApplyMs=A->ApplyMilliseconds();T.NeedPlan=true;
        }
    }
    if(!EvaluateCurrent(T))return;A->FollowingState=T.State;
    const double Now=FPlatformTime::Seconds();if(!T.Catalog||!T.HaveView||!T.NeedPlan||Now-T.Observed>ViewFreshSeconds||Now-T.LastAdmission<AdmissionSeconds)return;
    FString Error;FPlanetTerrainViewPlan Plan;if(!PlanTerrainView(*T.Catalog,T.View,T.Policy,ActiveKeys(A),Plan,Error)){StopTracking(TEXT("planning_failed: ")+Error);return;}
    T.Desired=MoveTemp(Plan);T.PlannedSequence=T.DesiredSequence;T.NeedPlan=false;T.LastAdmission=Now;
    if(T.Desired.Keys==ActiveKeys(A)){++T.Reuses;return;}
    if(Cooking()||(Worker.IsValid()&&!Worker.IsReady())){T.NeedPlan=true;return;}
    auto J=MakeShared<FJob,ESPMode::ThreadSafe>();J->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);J->Request=T.Source;J->Request.Selection=TEXT("partition");J->Request.MaxErrorM=J->Request.PinEastM=J->Request.PinNorthM=J->Request.PinRadiusM=0;J->Request.LeafKeys=T.Desired.Keys;J->ViewTransfer=T.Desired.Transfer;J->PlanId=T.Desired.Id;J->Catalog=T.Catalog;
    T.Accepted=true;T.AcceptedSequence=T.DesiredSequence;T.AcceptedPlanId=J->PlanId;T.AcceptedTransfer=J->ViewTransfer;T.AcceptedJobId=J->Id;++T.Starts;T.State=TEXT("preparing");A->FollowingState=T.State;Current=J;
    Worker=Async(EAsyncExecution::ThreadPool,[J,Root=T.Root,Executable=T.Executable](){RunWorker(J,Root,Executable);});
}
class FTrackingTicker final : public FTickableEditorObject
{
public:
    virtual bool IsTickable() const override{return Tracking&&(Tracking->Running||Cooking());}
    virtual void Tick(float) override{TickTracking();}
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(FTrackingTicker,STATGROUP_Tickables);}
};
TUniquePtr<FTrackingTicker> TrackingTicker;
FString CameraPathContextError(const FTracking& T)
{
    if(!T.Running||!Editor())return TEXT("camera_path_tracking_or_editor_stopped");
    if(GEditor->IsPlaySessionRequestQueued())return TEXT("camera_path_PIE_request_queued");
    const auto* A=T.Actor.Get();const auto W=T.Widget.Pin();const auto C=T.Client.Pin();const auto V=T.Viewport.Pin();
    if(!A||!T.World.IsValid()||A->GetWorld()!=T.World.Get()||GEditor->GetEditorWorldContext().World()!=T.World.Get()||!A->HasActive()||!A->SupportedTransform()||A->ActiveData()->SourceId!=T.SourceId||!W||!C||!V||W->GetViewportClient()!=C||W->GetSceneViewport()!=V||!GEditor->GetLevelViewportClients().Contains(static_cast<FLevelEditorViewportClient*>(C.Get()))||!C->IsPerspective()||C->GetWorld()!=T.World.Get())return TEXT("camera_path_viewport_world_actor_or_transform_lost");
    const auto* LevelClient=static_cast<FLevelEditorViewportClient*>(C.Get());
    if(LevelClient->GetActorLock().HasValidLockedActor()||LevelClient->GetCinematicActorLock().HasValidLockedActor())return TEXT("camera_path_rejects_actor_locked_viewport");
    if(LevelClient->bUsingOrbitCamera)return TEXT("camera_path_rejects_orbit_camera");
    return {};
}
TSharedRef<FJsonObject> CameraPathStatus(const FTracking& T)
{
    const auto& P=*T.CameraPath;auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("tracking_id"),T.Id);O->SetStringField(TEXT("path_id"),P.Id);O->SetStringField(TEXT("state"),P.State);O->SetStringField(TEXT("reason"),P.Reason);O->SetStringField(TEXT("poses_json"),P.Request);O->SetNumberField(TEXT("interval_ms"),P.IntervalSeconds*1000);O->SetNumberField(TEXT("pose_count"),P.Poses.Num());O->SetNumberField(TEXT("applied_poses"),P.NextPose);O->SetNumberField(TEXT("submitted_poses"),P.SubmittedPoses);O->SetNumberField(TEXT("started_seconds"),P.Started);O->SetNumberField(TEXT("finished_seconds"),P.Finished);O->SetNumberField(TEXT("elapsed_ms"),((P.Finished>0?P.Finished:FPlatformTime::Seconds())-P.Started)*1000);O->SetNumberField(TEXT("deadline_ms"),30000);O->SetArrayField(TEXT("steps"),P.Steps);O->SetStringField(TEXT("completion_semantics"),TEXT("Camera submissions only; terrain preparation or collision may still be pending. Camera is not restored."));return O;
}
void TickCameraPath()
{
    check(IsInGameThread());const auto T=Tracking;if(!T||!T->CameraPath||T->CameraPath->State!=TEXT("running"))return;
    const auto P=T->CameraPath;const FString Invalid=CameraPathContextError(*T);if(!Invalid.IsEmpty()){CancelCameraPath(*T,Invalid);if(T->Running)StopTracking(Invalid);return;}
    const double Now=FPlatformTime::Seconds();if(Now-P->Started>=30){CancelCameraPath(*T,TEXT("camera_path_deadline"));return;}if(Now<P->NextDue)return;
    const auto C=T->Client.Pin();const auto V=T->Viewport.Pin();const auto Pose=P->Poses[P->NextPose];const uint64 Before=T->Sequence;
    auto Step=MakeShared<FJsonObject>();Step->SetNumberField(TEXT("pose_index"),P->NextPose);Step->SetNumberField(TEXT("applied_seconds"),Now);Step->SetNumberField(TEXT("sequence_before"),Before);Step->SetStringField(TEXT("revision_before"),T->Actor->RevisionId);Step->SetArrayField(TEXT("location_world_cm"),VectorArray(Pose.Location));Step->SetArrayField(TEXT("rotation_pitch_yaw_roll_deg"),{MakeShared<FJsonValueNumber>(Pose.Rotation.Pitch),MakeShared<FJsonValueNumber>(Pose.Rotation.Yaw),MakeShared<FJsonValueNumber>(Pose.Rotation.Roll)});
    C->SetViewLocation(Pose.Location);C->SetViewRotation(Pose.Rotation);P->DrawingPose=P->NextPose;
    V->Draw(); // One actual bound-viewport submission, never a loop or tracker pump.
    P->DrawingPose=INDEX_NONE;++P->NextPose;P->NextDue=FPlatformTime::Seconds()+P->IntervalSeconds;
    Step->SetNumberField(TEXT("sequence_after"),T->Sequence);Step->SetNumberField(TEXT("finished_seconds"),FPlatformTime::Seconds());Step->SetStringField(TEXT("revision_after"),T->Actor.IsValid()?T->Actor->RevisionId:TEXT(""));Step->SetBoolField(TEXT("observed"),T->Sequence>Before);P->Steps.Add(MakeShared<FJsonValueObject>(Step));
    if(T->Sequence>Before)++P->SubmittedPoses;
    if(P->State!=TEXT("running"))return;
    if(T->Sequence==Before){P->State=TEXT("failed");P->Reason=TEXT("camera_path_draw_had_no_observed_submission");P->Finished=FPlatformTime::Seconds();return;}
    if(P->NextPose==P->Poses.Num()){P->State=TEXT("completed");P->Finished=FPlatformTime::Seconds();}
}
class FCameraPathTicker final : public FTickableEditorObject
{
public:
    virtual bool IsTickable() const override{return Tracking&&Tracking->CameraPath&&Tracking->CameraPath->State==TEXT("running");}
    virtual void Tick(float) override{TickCameraPath();}
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(FCameraPathTicker,STATGROUP_Tickables);}
};
TUniquePtr<FCameraPathTicker> CameraPathTicker;
void ShutdownTracking()
{
    StopTracking(TEXT("host_shutdown"));FEditorDelegates::PreBeginPIE.Remove(TrackingPIEHandle);TrackingPIEHandle.Reset();Observer.Reset();CameraPathTicker.Reset();TrackingTicker.Reset();FlushRenderingCommands();Tracking.Reset();
}
}

FString UPlanetTerrainTools::StartTerrainTracking(const FString& DisplayId,double MaxErrorPx,double MergeRatio,double PinRadiusM)
{
    using namespace TerrainTools;check(IsInGameThread());Reap();if(TrackingOwnsPipeline())return Fail(TEXT("A terrain tracking session is already active."));if(!Editor())return Fail(TEXT("Following requires an editor world outside PIE."));
    if(Cooking()||(Worker.IsValid()&&!Worker.IsReady()))return Fail(TEXT("A preparation or cook still occupies the single terrain slot."));
    auto* A=Display(DisplayId);if(!A||!A->HasActive()||!A->SupportedTransform()||!A->Status()->GetBoolField(TEXT("collision_enabled")))return Fail(TEXT("Following requires an existing complete terrain with its supported transform."));
    if(!FMath::IsFinite(MaxErrorPx)||MaxErrorPx<.01||MaxErrorPx>64||!FMath::IsFinite(MergeRatio)||MergeRatio<.1||MergeRatio>.95||!FMath::IsFinite(PinRadiusM)||PinRadiusM<0||PinRadiusM>A->ActiveData()->Request.Region->Request.WidthM)return Fail(TEXT("Invalid bounded following policy."));
    auto* Client=GCurrentLevelEditingViewportClient;if(!Client||!GEditor->GetLevelViewportClients().Contains(Client)||!Client->IsPerspective()||Client->GetWorld()!=A->GetWorld())return Fail(TEXT("Select one perspective level viewport before following."));
    const auto Widget=Client->GetEditorViewportWidget();if(!Widget||Widget->GetViewportClient().Get()!=Client||!Widget->GetSceneViewport())return Fail(TEXT("The selected perspective viewport has no stable widget lifetime."));
    auto T=MakeShared<FTracking,ESPMode::ThreadSafe>();T->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);T->Source=A->ActiveData()->Request;T->SourceId=A->ActiveData()->SourceId;T->DisplayId=DisplayId;T->Actor=A;T->World=A->GetWorld();T->Widget=Widget;T->Client=Widget->GetViewportClient();T->Viewport=Widget->GetSceneViewport();T->Policy={MaxErrorPx,MergeRatio,PinRadiusM};T->ActorPublications=T->InitialPublications=A->Publications();
    T->Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),TEXT("../..")));T->Executable=FPaths::Combine(T->Root,TEXT("build/core-release/planet-core"));if(!FPlatformFileManager::Get().GetPlatformFile().FileExists(*T->Executable))return Fail(TEXT("Build the fixed Release compiler first."));
    LastCompletedView={};Tracking=T;A->TrackingId=T->Id;A->FollowingState=T->State;Observer=FSceneViewExtensions::NewExtension<FTrackingObserver>(T);if(!TrackingTicker)TrackingTicker=MakeUnique<FTrackingTicker>();
    if(!TrackingPIEHandle.IsValid())TrackingPIEHandle=FEditorDelegates::PreBeginPIE.AddStatic(&TrackingPreBeginPIE);
    auto J=MakeShared<FJob,ESPMode::ThreadSafe>();J->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);J->Request=T->Source;J->bCatalogOnly=true;Current=J;
    Worker=Async(EAsyncExecution::ThreadPool,[J](){FString Error;TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe> C;const bool Ok=!J->Cancel.load()&&CreateTerrainViewCatalog(J->Request,C,Error);{FScopeLock Lock(&J->Mutex);J->Catalog=C;}Finish(J,FPlatformTime::Seconds()-J->Started>30?TEXT("timed_out"):(Ok?TEXT("completed"):TEXT("failed")),Error);});
    return Json(TrackingStatus(*T));
}
FString UPlanetTerrainTools::GetTerrainTrackingStatus(const FString& TrackingId)
{using namespace TerrainTools;check(IsInGameThread());TickTracking();if(!Tracking||Tracking->Id!=TrackingId)return Fail(TEXT("Unknown or expired tracking ID."));return Json(TrackingStatus(*Tracking));}
FString UPlanetTerrainTools::StopTerrainTracking(const FString& TrackingId)
{using namespace TerrainTools;check(IsInGameThread());if(!Tracking||Tracking->Id!=TrackingId)return Fail(TEXT("Unknown or expired tracking ID."));StopTracking(TEXT("requested"));return Json(TrackingStatus(*Tracking));}
FString UPlanetTerrainTools::StartTerrainCameraPath(const FString& TrackingId,const FString& PosesJson,double IntervalMs)
{
    using namespace TerrainTools;check(IsInGameThread());if(!Tracking||Tracking->Id!=TrackingId||!Tracking->Running)return Fail(TEXT("Unknown, expired or stopped tracking ID."));
    if(Tracking->CameraPath&&Tracking->CameraPath->State==TEXT("running"))return Fail(TEXT("A camera path is already active for this session."));
    const FString Invalid=CameraPathContextError(*Tracking);if(!Invalid.IsEmpty())return Fail(Invalid);FString Error;TArray<FCameraPathPose> Poses;if(!ParseCameraPath(PosesJson,IntervalMs,Poses,Error))return Fail(Error);
    auto P=MakeShared<FCameraPath>();P->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);P->Request=PosesJson;P->Poses=MoveTemp(Poses);P->IntervalSeconds=IntervalMs/1000.;P->NextDue=P->Started;Tracking->CameraPath=P;if(!CameraPathTicker)CameraPathTicker=MakeUnique<FCameraPathTicker>();return Json(CameraPathStatus(*Tracking));
}
FString UPlanetTerrainTools::GetTerrainCameraPathStatus(const FString& TrackingId,const FString& PathId)
{using namespace TerrainTools;check(IsInGameThread());if(!Tracking||Tracking->Id!=TrackingId||!Tracking->CameraPath||Tracking->CameraPath->Id!=PathId)return Fail(TEXT("Unknown or expired tracking/path ID."));return Json(CameraPathStatus(*Tracking));}
FString UPlanetTerrainTools::StopTerrainCameraPath(const FString& TrackingId,const FString& PathId)
{using namespace TerrainTools;check(IsInGameThread());if(!Tracking||Tracking->Id!=TrackingId||!Tracking->CameraPath||Tracking->CameraPath->Id!=PathId)return Fail(TEXT("Unknown or expired tracking/path ID."));CancelCameraPath(*Tracking,TEXT("requested"));return Json(CameraPathStatus(*Tracking));}
FString UPlanetTerrainTools::GetTerrainTrackingLog(const FString& TrackingId,int32 Offset,int32 MaxChars)
{
    using namespace TerrainTools;check(IsInGameThread());if(!Tracking||Tracking->Id!=TrackingId)return Fail(TEXT("Unknown or expired tracking ID."));auto& T=*Tracking;
    if(Offset<0||MaxChars<1||MaxChars>32768)return Fail(TEXT("Require a nonnegative offset and 1-32768 characters."));
    if(Offset==0)
    {
        auto D=MakeShared<FJsonObject>();D->SetStringField(TEXT("tracking_id"),T.Id);D->SetStringField(TEXT("source_id"),T.SourceId);D->SetArrayField(TEXT("rows"),T.Rows);D->SetNumberField(TEXT("dropped_rows"),T.Dropped);D->SetObjectField(TEXT("policy"),TerrainPolicyJson(T.Policy));if(T.Catalog)D->SetObjectField(TEXT("source_catalog"),TerrainViewCatalogJson(*T.Catalog));
        FString Snapshot=Json(D);if(Snapshot.Len()>8*1024*1024)return Fail(TEXT("Tracking snapshot exceeds its eight MiB bound."));T.Snapshot=MoveTemp(Snapshot);T.SnapshotId=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);T.SnapshotHash=TerrainHash(T.Snapshot);
    }
    if(T.SnapshotId.IsEmpty())return Fail(TEXT("Start log retrieval at offset zero."));auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("snapshot_id"),T.SnapshotId);O->SetStringField(TEXT("snapshot_hash"),T.SnapshotHash);O->SetStringField(TEXT("snapshot_hash_algorithm"),TEXT("fnv1a64"));O->SetNumberField(TEXT("total_chars"),T.Snapshot.Len());return Page(T.Snapshot,Offset,MaxChars,O);
}
