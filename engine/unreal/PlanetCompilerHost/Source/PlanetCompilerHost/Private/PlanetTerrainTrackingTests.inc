#if WITH_DEV_AUTOMATION_TESTS
#include "Math/PerspectiveMatrix.h"
#include "PlayInEditorDataTypes.h"
#include "planet/terrain_view.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainViewContractTest,"PlanetCompiler.Terrain.ViewContract",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainViewContractTest::RunTest(const FString&)
{
    using namespace TerrainTools;FTerrainRequest R;auto D=TerrainFixture(R);R.Selection=TEXT("partition");R.MaxErrorM=0;R.LeafKeys={TEXT("L0-X0-Y0")};
    auto Request=D->GetObjectField(TEXT("request"));Request->SetStringField(TEXT("selection"),R.Selection);Request->SetNumberField(TEXT("max_error_m"),0);Request->SetArrayField(TEXT("leaf_keys"),StringArray(R.LeafKeys));D->SetStringField(TEXT("revision_id"),TerrainHash(D->GetStringField(TEXT("source_id"))+TEXT("\nregional-quadtree-stitch-v1\nregional-partition-v1\nL0-X0-Y0\n")));
    FString Error;TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Prepared;
    TestTrue(TEXT("Canonical explicit partition passes independent native geometry validation"),PrepareTerrain(D,R,Prepared,Error));
    R.LeafKeys.Add(TEXT("L0-X0-Y0"));Request->SetArrayField(TEXT("leaf_keys"),StringArray(R.LeafKeys));D->SetStringField(TEXT("revision_id"),TerrainHash(D->GetStringField(TEXT("source_id"))+TEXT("\nregional-quadtree-stitch-v1\nregional-partition-v1\nL0-X0-Y0\nL0-X0-Y0\n")));TestFalse(TEXT("Duplicate explicit partition is rejected even with matching hash"),PrepareTerrain(D,R,Prepared,Error));
    FSceneViewInitOptions Init;Init.SetViewRectangle(FIntRect(37,19,1061,787));Init.ViewOrigin=FVector(2300,-4100,10123456);Init.ViewRotationMatrix=FMatrix::Identity;Init.ProjectionMatrix=FReversedZPerspectiveMatrix(.6,.6,1.,1.4,10.,10.);Init.ProjectionMatrix.M[2][0]=.15;Init.ProjectionMatrix.M[2][1]=-.2;
    FSceneView View(Init);FPlanetTerrainView Captured;TSharedPtr<FJsonObject> Raw;
    const FMatrix ActualProjection=View.ViewMatrices.GetViewToClip(),UninitializedNoAA=View.ViewMatrices.GetViewToClipNoAA();
    TestTrue(TEXT("Fixture reproduces the pre-InitViews identity no-AA slot"),UninitializedNoAA.Equals(FMatrix::Identity,0));
    if(!TestTrue(TEXT("Actual initialized pre-jitter matrix and constrained rectangle are accepted"),CaptureView(View,Captured,Raw,Error))||!Raw){AddError(TEXT("View capture prerequisite failed: ")+Error);return false;}
    TestTrue(TEXT("Observation preserves both renderer projection fields exactly"),View.ViewMatrices.GetViewToClip().Equals(ActualProjection,0)&&View.ViewMatrices.GetViewToClipNoAA().Equals(UninitializedNoAA,0));
    TestEqual(TEXT("Pixel width excludes constrained rectangle offset"),Captured.Width,1024);TestEqual(TEXT("Pixel height uses actual constrained output"),Captured.Height,768);
    TestTrue(TEXT("Focal derives from actual projection, not a camera FOV convention"),FMath::Abs(Captured.FocalY-384*Init.ProjectionMatrix.M[1][1])<1e-10);
    TestTrue(TEXT("Off-axis principal point preserved"),FMath::Abs(Captured.PrincipalX-512*1.15)<1e-10&&FMath::Abs(Captured.PrincipalY-384*1.2)<1e-10);
    TestTrue(TEXT("Actual origin uses the inverse metre/centimetre reflection and translation"),Captured.Position.Equals(FVector(23,41,1234.56),1e-9));
    TestTrue(TEXT("Reflected view basis has the declared handedness"),FVector::CrossProduct(Captured.Right,Captured.Up).Equals(-Captured.Forward,1e-12));
    TestEqual(TEXT("Raw rectangle offset is retained"),Raw->GetObjectField(TEXT("rect"))->GetNumberField(TEXT("x")),37.);
    TestEqual(TEXT("Raw projection reports the populated submission-time field"),Raw->GetStringField(TEXT("projection_source")),FString(TEXT("ViewMatrices.GetViewToClip@BeginRenderViewFamily_pre_temporal_aa")));
    const auto Jitter=Raw->GetArrayField(TEXT("temporal_aa_jitter"));TestTrue(TEXT("Actual zero temporal jitter is retained"),Jitter.Num()==2&&Jitter[0]->AsNumber()==0&&Jitter[1]->AsNumber()==0);
    Init.StereoViewIndex=0;FSceneView MonoIndexZero(Init);TestTrue(TEXT("Full mono pass uses the engine semantic predicate, not a numeric eye index"),CaptureView(MonoIndexZero,Captured,Raw,Error));
    Init.StereoViewIndex=INDEX_NONE;Init.StereoPass=EStereoscopicPass::eSSP_PRIMARY;FSceneView Stereo(Init);TestFalse(TEXT("Actual stereo eye pass rejects even with a mono index sentinel"),CaptureView(Stereo,Captured,Raw,Error));TestEqual(TEXT("Stereo rejection is specific"),Error,FString(TEXT("unsupported_stereo_eye_view")));TestFalse(TEXT("Rejected capture does not retain previous raw data"),Raw.IsValid());Init.StereoPass=EStereoscopicPass::eSSP_FULL;
    FSceneView Jittered(Init);Jittered.ViewMatrices.HackAddTemporalAAProjectionJitter(FVector2D(1e-8,0));TestFalse(TEXT("Already jittered projection is rejected without stripping or altering it"),CaptureView(Jittered,Captured,Raw,Error));TestEqual(TEXT("Temporal jitter rejection is specific"),Error,FString(TEXT("temporal_aa_jitter_at_submission")));TestTrue(TEXT("Rejected jitter remains unchanged"),Jittered.ViewMatrices.GetTemporalAAJitter()==FVector2D(1e-8,0));
    const int Rounding=std::fegetround();std::fesetround(FE_DOWNWARD);const bool Changed=CaptureView(View,Captured,Raw,Error);std::fesetround(Rounding);TestFalse(TEXT("Changed rounding mode rejects before certification"),Changed);TestEqual(TEXT("Rounding rejection is specific"),Error,FString(TEXT("unsupported_rounding_mode")));
    Init.ProjectionMatrix.M[0][1]=.001;FSceneView Skewed(Init);TestFalse(TEXT("Unsupported skew projection rejects rather than silently discarding it"),CaptureView(Skewed,Captured,Raw,Error));TestEqual(TEXT("Projection rejection identifies the unsupported entry"),Error,FString(TEXT("unsupported_projection_entry_0_1")));
    FTerrainRequest SourceRequest;TerrainFixture(SourceRequest);TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe> Catalog;
    if(!TestTrue(TEXT("Immutable native fixture catalog is available"),CreateTerrainViewCatalog(SourceRequest,Catalog,Error))||!Catalog){AddError(TEXT("Catalog prerequisite failed: ")+Error);return false;}
    FPlanetTerrainView FixtureView;FixtureView.Position=FVector(0,0,50000);FPlanetTerrainViewPolicy Policy;FPlanetTerrainViewPlan Decision;
    if(!TestTrue(TEXT("Fixture view produces a canonical transfer"),PlanTerrainView(*Catalog,FixtureView,Policy,{},Decision,Error))){AddError(TEXT("View transfer prerequisite failed: ")+Error);return false;}
    const auto PortableCatalog=planet::prepare_terrain_view_catalog(planet::parse_terrain_source(TCHAR_TO_UTF8(*TerrainSourceText(SourceRequest))));
    const auto PortableRequest=planet::parse_terrain_view_request(PortableCatalog,TCHAR_TO_UTF8(*Decision.Transfer));
    const FString Bare= UTF8_TO_TCHAR(planet::terrain_view_plan_json(planet::build_terrain_view(PortableCatalog,PortableRequest)).c_str());
    SourceRequest.Selection=TEXT("partition");SourceRequest.MaxErrorM=0;SourceRequest.LeafKeys=Decision.Keys;
    TestTrue(TEXT("Complete native validator accepts the CLI's one exact trailing newline"),ValidateTerrainViewOutput(Bare+TEXT("\n"),Decision.Transfer,SourceRequest,*Catalog,Prepared,Error,nullptr,0));
    TestFalse(TEXT("Complete native validator rejects a missing CLI newline"),ValidateTerrainViewOutput(Bare,Decision.Transfer,SourceRequest,*Catalog,Prepared,Error,nullptr,0));
    TestFalse(TEXT("Complete native validator rejects an extra CLI newline"),ValidateTerrainViewOutput(Bare+TEXT("\n\n"),Decision.Transfer,SourceRequest,*Catalog,Prepared,Error,nullptr,0));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainTrackingLogTest,"PlanetCompiler.Terrain.TrackingLog",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainTrackingLogTest::RunTest(const FString&)
{
    using namespace TerrainTools;if(TrackingOwnsPipeline()){AddError(TEXT("Log fixture requires idle following; user session preserved."));return false;}
    const auto Saved=Tracking;auto T=MakeShared<FTracking,ESPMode::ThreadSafe>();T->Id=TEXT("native-frozen-log-fixture");T->Running=false;T->State=TEXT("stopped");T->SourceId=TEXT("fixture-source");Tracking=T;
    auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("sentinel"),TEXT("before"));T->Rows.Add(MakeShared<FJsonValueObject>(Row));
    TSharedPtr<FJsonObject> First;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(UPlanetTerrainTools::GetTerrainTrackingLog(T->Id,0,64)),First);
    if(!First){AddError(TEXT("Frozen log first page was not JSON."));Tracking=Saved;return false;}
    const FString Frozen=T->Snapshot,SnapshotId=First->GetStringField(TEXT("snapshot_id"));Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("sentinel"),TEXT("after"));T->Rows.Reset();T->Rows.Add(MakeShared<FJsonValueObject>(Row));++T->Dropped;
    FString Reassembled=First->GetStringField(TEXT("data"));int32 Offset=int32(First->GetNumberField(TEXT("next_offset")));
    while(Offset<Frozen.Len())
    {
        TSharedPtr<FJsonObject> PageObject;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(UPlanetTerrainTools::GetTerrainTrackingLog(T->Id,Offset,64)),PageObject);if(!PageObject){AddError(TEXT("Frozen log continuation was not JSON."));break;}
        TestEqual(TEXT("Every page retains the same snapshot identity"),PageObject->GetStringField(TEXT("snapshot_id")),SnapshotId);Reassembled+=PageObject->GetStringField(TEXT("data"));Offset=int32(PageObject->GetNumberField(TEXT("next_offset")));
    }
    TestEqual(TEXT("Live row eviction cannot alter a paged snapshot"),Reassembled,Frozen);TestEqual(TEXT("Snapshot hash covers the exact immutable text"),First->GetStringField(TEXT("snapshot_hash")),TerrainHash(Reassembled));
    UPlanetTerrainTools::GetTerrainTrackingLog(T->Id,0,64);TestTrue(TEXT("Offset zero explicitly replaces the sole snapshot"),T->SnapshotId!=SnapshotId&&T->Snapshot.Contains(TEXT("after"))&&!T->Snapshot.Contains(TEXT("before")));
    T->HaveView=true;T->Observed=FPlatformTime::Seconds()-1;T->Raw=MakeShared<FJsonObject>();T->Evaluation=MakeShared<FJsonObject>();T->Evaluation->SetBoolField(TEXT("within_budget"),true);T->Evaluation->SetBoolField(TEXT("pin_satisfied"),true);
    const auto StatusObject=TrackingStatus(*T);TestFalse(TEXT("A stale view cannot be declared freshly ready"),StatusObject->GetBoolField(TEXT("ready")));TestFalse(TEXT("Freshness is explicit"),StatusObject->GetBoolField(TEXT("observation_fresh")));Tracking=Saved;return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainCameraPathContractTest,"PlanetCompiler.Terrain.CameraPathContract",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainCameraPathContractTest::RunTest(const FString&)
{
    using namespace TerrainTools;TArray<FCameraPathPose> Poses;FString Error;
    const FString Valid=TEXT("[[2300,-4100,10123456,-90,23,0],[2400,-4100,10123456,-89,24,1]]");
    if(!TestTrue(TEXT("Bounded six-number world camera poses parse"),ParseCameraPath(Valid,20,Poses,Error)))return false;
    TestEqual(TEXT("Both poses are retained"),Poses.Num(),2);TestTrue(TEXT("World centimetres and pitch/yaw/roll stay exact"),Poses[0].Location==FVector(2300,-4100,10123456)&&Poses[0].Rotation==FRotator(-90,23,0));
    for(const FString& Bad:TArray<FString>{TEXT("[]"),TEXT("{}"),TEXT("[[1,2,3,4,5]]"),TEXT("[[1,2,3,4,5,6,7]]"),TEXT("[[true,2,3,4,5,6]]"),TEXT("[[\"1\",2,3,4,5,6]]"),TEXT("[[null,2,3,4,5,6]]"),TEXT("[[1e309,2,3,4,5,6]]"),TEXT("[[10000000100,0,10000000,0,0,0]]"),TEXT("[[0,0,10010000100,0,0,0]]"),TEXT("[[0,0,10000000,360.01,0,0]]")})
    {TestFalse(TEXT("Malformed, mistyped and out-of-envelope poses reject"),ParseCameraPath(Bad,30,Poses,Error));TestEqual(TEXT("A rejected request exposes no partial pose list"),Poses.Num(),0);}
    for(double Interval:{19.999,100.001,-1.})TestFalse(TEXT("Out-of-range path cadence rejects"),ParseCameraPath(Valid,Interval,Poses,Error));
    TestTrue(TEXT("Maximum permitted cadence interval accepts"),ParseCameraPath(Valid,100,Poses,Error));
    FString Many=TEXT("[");for(int32 I=0;I<64;++I){if(I)Many+=TEXT(",");Many+=TEXT("[0,0,10000000,-90,0,0]");}Many+=TEXT("]");
    TestTrue(TEXT("Exactly 64 camera poses accept"),ParseCameraPath(Many,30,Poses,Error));Many=Many.LeftChop(1)+TEXT(",[0,0,10000000,-90,0,0]]");TestFalse(TEXT("A 65th pose rejects the entire path"),ParseCameraPath(Many,30,Poses,Error));
    TestFalse(TEXT("Oversized text rejects even if its JSON would be small"),ParseCameraPath(FString::ChrN(32769,TCHAR(' '))+Valid,30,Poses,Error));return true;
}

namespace
{
class FTerrainFollowingCommand final : public IAutomationLatentCommand
{
public:
    explicit FTerrainFollowingCommand(FAutomationTestBase* InTest):Test(InTest){}
    virtual bool Update() override
    {
        using namespace TerrainTools;FString Error;
        if(Stage==0)
        {
            if(!Editor()||GEditor->IsPlaySessionInProgress()||Owned.IsValid()||TrackingOwnsPipeline()||Cooking()||(Worker.IsValid()&&!Worker.IsReady())){Test->AddError(TEXT("Following fixture requires an idle editor; user state preserved."));return true;}
            Client=GCurrentLevelEditingViewportClient;if(!Client||!Client->GetEditorViewportWidget()){Test->AddError(TEXT("Following fixture requires a real perspective viewport."));return true;}
            if(Client->GetActorLock().HasValidLockedActor()||Client->GetCinematicActorLock().HasValidLockedActor()||Client->bUsingOrbitCamera){Test->AddError(TEXT("Following fixture requires an unlocked non-orbit viewport; existing camera state preserved."));return true;}
            SavedJob=Current;SavedTracking=Tracking;SavedResult=LastCompletedView;Camera=Client->GetViewLocation();Rotation=Client->GetViewRotation();Dirty=GEditor->GetEditorWorldContext().World()->GetOutermost()->IsDirty();Selected=GEditor->GetSelectedActorCount();Realtime=Client->IsRealtime();
            FTerrainRequest R;auto D=TerrainFixture(R);TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data;if(!PrepareTerrain(D,R,Data,Error)){Test->AddError(Error);return true;}
            Current=MakeShared<FJob,ESPMode::ThreadSafe>();Current->Id=TEXT("native-following-initial");Current->Request=R;Current->State=TEXT("completed");Current->Prepared=Data;
            UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("elevation"));if(!Owned.IsValid()){Test->AddError(TEXT("Could not publish fixture terrain."));Cleanup();return true;}DisplayId=Owned->DisplayId;Began=FPlatformTime::Seconds();Stage=1;return false;
        }
        if(FPlatformTime::Seconds()-Began>30){Test->AddError(TEXT("Following lifecycle fixture exceeded its deadline."));Cleanup();return true;}
        if(Stage==1)
        {
            if(Cooking())return false;Reap();if(!Owned->HasActive()){Test->AddError(Owned->LastPublicationError);Cleanup();return true;}
            InitialRevision=Owned->RevisionId;Client->SetViewLocation(FVector(2000000,0,11000000));Client->SetViewRotation(FRotator(-90,0,0));
            UPlanetTerrainTools::StartTerrainTracking(DisplayId,1.5,.7,1000);if(!TrackingOwnsPipeline()){Test->AddError(TEXT("Following did not start from its retained fixture source."));Cleanup();return true;}TrackId=Tracking->Id;
            Test->TestTrue(TEXT("Manual replacement rejects the controller lease"),UPlanetTerrainTools::ShowTerrain(Current->Id).Contains(TEXT("tracking owns")));
            Test->TestTrue(TEXT("Manual preparation rejects the controller lease"),UPlanetTerrainTools::StartTerrainBuild(TEXT("expired")).Contains(TEXT("tracking owns")));
            Stage=2;return false;
        }
        if(Stage==2)
        {
            Draw();TickTracking();if(!Tracking||!Tracking->Running){Test->AddError(Tracking?Tracking->Reason:TEXT("Tracking lost"));Cleanup();return true;}if(!Tracking->Catalog||Tracking->Reuses==0)return false;
            Test->TestEqual(TEXT("Stationary equivalent legacy partition does not cook for a new ID"),Tracking->Starts,uint64(0));Test->TestEqual(TEXT("Legacy committed identity is preserved"),Owned->RevisionId,InitialRevision);Test->TestTrue(TEXT("Actual render submissions were observed"),Tracking->Sequence>0);
            const FVector Before=Client->GetViewLocation();const uint64 SequenceBefore=Tracking->Sequence;
            const FRotator RotationBefore=Client->GetViewRotation();
            for(bool Cinematic:{false,true})
            {
                // Restore the complete public lock record without changing the
                // previous-lock history or marking a camera cut through setters.
                auto& Lock=Cinematic?Client->GetCinematicActorLock():Client->GetActorLock();const auto SavedLock=Lock;Lock=FLevelViewportActorLock(Owned.Get());
                const bool Planted=Lock.HasValidLockedActor(),HiddenFromOldGuard=Cinematic&&!Client->IsAnyActorLocked();
                const FString Rejected=UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,0]]"),20);Lock=SavedLock;
                Test->TestTrue(Cinematic?TEXT("Cinematic lock reproduces the old IsAnyActorLocked false negative"):TEXT("Ordinary actor lock fixture is real"),Planted&&(!Cinematic||HiddenFromOldGuard));
                Test->TestTrue(Cinematic?TEXT("Cinematic lock refuses path start without camera movement or submission"):TEXT("Ordinary actor lock refuses path start without camera movement or submission"),Rejected.Contains(TEXT("camera_path_rejects_actor_locked_viewport"))&&!Tracking->CameraPath&&Client->GetViewLocation()==Before&&Client->GetViewRotation()==RotationBefore&&Tracking->Sequence==SequenceBefore);
            }
            const bool SavedOrbit=Client->bUsingOrbitCamera;Client->bUsingOrbitCamera=true;const FString OrbitRejected=UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,37]]"),20);Client->bUsingOrbitCamera=SavedOrbit;
            Test->TestTrue(TEXT("Orbit camera refuses path start without dropping roll or moving/submitting a pose"),OrbitRejected.Contains(TEXT("camera_path_rejects_orbit_camera"))&&!Tracking->CameraPath&&Client->GetViewLocation()==Before&&Client->GetViewRotation()==RotationBefore&&Tracking->Sequence==SequenceBefore);
            UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[2000000,0,11000000,-90,0,0],[2001000,0,11000000,-90,0,0],[2002000,0,11000000,-90,0,0]]"),20);
            if(!Tracking->CameraPath){Test->AddError(TEXT("Camera path fixture did not start."));Cleanup();return true;}PathId=Tracking->CameraPath->Id;
            Test->TestTrue(TEXT("Path start returns without moving or drawing the camera"),Client->GetViewLocation()==Before&&Tracking->Sequence==SequenceBefore&&Tracking->CameraPath->Steps.IsEmpty());
            Test->TestTrue(TEXT("A second active path rejects instead of replacing it"),UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,0]]"),20).Contains(TEXT("already active"))&&Tracking->CameraPath->Id==PathId);
            Stage=20;return false;
        }
        if(Stage==20)
        {
            // Only ordinary editor scheduling advances the driver and tracker.
            // This fixture neither draws nor calls either ticker while waiting.
            const auto Path=Tracking->CameraPath;if(Path->State==TEXT("running"))return false;
            if(!Test->TestEqual(TEXT("Ordinary editor ticks complete the bounded camera path"),Path->State,FString(TEXT("completed")))){Test->AddError(Path->Reason);Cleanup();return true;}
            Test->TestEqual(TEXT("Every requested pose produced an actual observed submission"),Path->SubmittedPoses,3);Test->TestEqual(TEXT("Path step records remain bounded and complete"),Path->Steps.Num(),3);
            double Previous=0;for(int32 I=0;I<Path->Steps.Num();++I)
            {
                const auto Step=Path->Steps[I]->AsObject();const double Applied=Step->GetNumberField(TEXT("applied_seconds"));Test->TestTrue(TEXT("Path never catches up by emitting multiple overdue poses together"),I==0||Applied-Previous>=.02-1e-6);Previous=Applied;
                const double Before=Step->GetNumberField(TEXT("sequence_before")),After=Step->GetNumberField(TEXT("sequence_after"));bool Found=false;
                for(const auto& Value:Tracking->Rows){const auto Row=Value->AsObject();FString RowPath;if(Row->TryGetStringField(TEXT("path_id"),RowPath)&&RowPath==PathId&&Row->GetNumberField(TEXT("path_pose_index"))==I&&Row->GetNumberField(TEXT("sequence"))>Before&&Row->GetNumberField(TEXT("sequence"))<=After)Found=true;}
                Test->TestTrue(TEXT("Each driver step brackets a tagged actual render-submission row"),After>Before&&Found);
            }
            Test->TestTrue(TEXT("Completed path leaves the final camera for its caller"),Client->GetViewLocation()==FVector(2002000,0,11000000));
            Test->TestTrue(TEXT("Path status preserves the bounded raw request and completion semantics"),UPlanetTerrainTools::GetTerrainCameraPathStatus(TrackId,PathId).Contains(TEXT("poses_json")));
            Test->TestTrue(TEXT("Unknown path ID cannot stop the owner"),UPlanetTerrainTools::StopTerrainCameraPath(TrackId,TEXT("expired")).Contains(TEXT("Unknown"))&&Tracking->Running);
            UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,0]]"),20);const auto Stopped=Tracking->CameraPath;UPlanetTerrainTools::StopTerrainCameraPath(TrackId,Stopped->Id);Test->TestTrue(TEXT("Explicit path stop cancels before movement while tracking continues"),Stopped->State==TEXT("cancelled")&&Stopped->Steps.IsEmpty()&&Tracking->Running&&Client->GetViewLocation()==FVector(2002000,0,11000000));
            UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,0]]"),20);Tracking->CameraPath->Started-=31;Stage=21;return false;
        }
        if(Stage==21)
        {
            if(Tracking->CameraPath->State==TEXT("running"))return false;
            Test->TestTrue(TEXT("Ordinary path tick enforces wall deadline before moving"),Tracking->CameraPath->Reason==TEXT("camera_path_deadline")&&Tracking->CameraPath->Steps.IsEmpty()&&Client->GetViewLocation()==FVector(2002000,0,11000000));
            // A descriptor change is accepted on the tracker, then cancelled
            // before another game-thread turn can publish the replacement.
            Client->SetViewLocation(FVector(0,0,11000000));Stage=3;return false;
        }
        if(Stage==3)
        {
            Draw();TickTracking();if(Tracking->State!=TEXT("preparing"))return false;const auto Accepted=Current;UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[1000000,0,11000000,-90,0,0]]"),20);CancelledPath=Tracking->CameraPath;if(!CancelledPath||CancelledPath->State!=TEXT("running")){Test->AddError(TEXT("Cancellation fixture requires a newly active camera path."));Cleanup();return true;}UPlanetTerrainTools::StopTerrainTracking(TrackId);
            Test->TestTrue(TEXT("Tracking stop cancels its path before a later camera mutation"),CancelledPath&&CancelledPath->State==TEXT("cancelled")&&CancelledPath->Steps.IsEmpty());
            Test->TestTrue(TEXT("Stop cancels the actually accepted preparation"),Accepted->Cancel.load());Test->TestEqual(TEXT("Stop during preparation preserves the complete surface"),Owned->RevisionId,InitialRevision);Stage=4;return false;
        }
        if(Stage==4)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;Test->TestEqual(TEXT("Cancelled preparation did not publish later"),Owned->RevisionId,InitialRevision);
            Test->TestTrue(TEXT("A stopped session's path cannot resume on later editor ticks"),CancelledPath&&CancelledPath->Steps.IsEmpty());
            UPlanetTerrainTools::StartTerrainTracking(DisplayId,1.5,.7,1000);TrackId=Tracking->Id;Stage=5;return false;
        }
        if(Stage==5)
        {
            Draw();TickTracking();if(!Tracking->Running){Test->AddError(Tracking->Reason);Cleanup();return true;}if(Tracking->State!=TEXT("cooking"))return false;
            Test->TestTrue(TEXT("Real compile-terrain-view worker completed full native validation"),Current->State==TEXT("completed")&&Current->Prepared.IsValid()&&Current->Output.EndsWith(TEXT("\n"))&&!Current->Output.EndsWith(TEXT("\n\n"))&&!Current->ViewTransfer.IsEmpty());Test->TestTrue(TEXT("Real asynchronous cook owns the single slot"),Cooking());const FString Before=Owned->RevisionId;const auto Query=Owned->Query(0,0,Error),Trace=Owned->Trace(0,0,Error);Test->TestTrue(TEXT("Old committed surface still queries and really collides while cooking"),Query&&Trace&&Trace->GetBoolField(TEXT("hit")));Test->TestEqual(TEXT("Pending render retains old revision"),Before,InitialRevision);
            Owned->ChangeMode(EPlanetTerrainMode::Error,Error);AcceptedId=Tracking->AcceptedJobId;AcceptedSequence=Tracking->AcceptedSequence;
            // Both different views are submitted in this same game-thread turn
            // while the actual cook owns the slot. No ticker pumping or wait is
            // used between them. Merely moving after publication is not evidence.
            const uint64 FirstSequence=Tracking->Sequence;TArray<double> PendingEast;
            for(double EastCm:{1500000.,-1500000.})
            {
                Client->SetViewLocation(FVector(EastCm,0,11000000));Draw();
                if(Tracking->Rows.IsEmpty())continue;const auto Row=Tracking->Rows.Last()->AsObject();const FString Operation=Row->GetStringField(TEXT("pending_operation"));
                const auto SourcePosition=Row->GetObjectField(TEXT("view"))->GetArrayField(TEXT("position_m"));const auto RawOrigin=Row->GetObjectField(TEXT("raw_view"))->GetArrayField(TEXT("origin_world_cm"));
                const bool Calibrated=FMath::Abs(SourcePosition[0]->AsNumber()-EastCm/100.)<1e-9&&FMath::Abs(RawOrigin[0]->AsNumber()-EastCm)<1e-7;
                if(Row->GetNumberField(TEXT("sequence"))>double(FirstSequence)&&(Operation==TEXT("preparation")||Operation==TEXT("cook"))&&Row->GetNumberField(TEXT("desired_sequence"))>Row->GetNumberField(TEXT("accepted_sequence"))&&Row->GetStringField(TEXT("revision_id"))==Before&&Calibrated)PendingEast.AddUnique(SourcePosition[0]->AsNumber());
            }
            PendingCutsProven=PendingEast.Num()==2;Test->TestTrue(TEXT("Two distinct calibrated actual submissions retain the old revision while newer views wait behind accepted work"),PendingCutsProven);
            Stage=6;return false;
        }
        if(Stage==6)
        {
            Client->SetViewLocation(FVector((Cut++%2?1500000:-1500000),0,11000000));Draw();TickTracking();
            if(Owned->RevisionId==InitialRevision)return false;
            Test->TestTrue(TEXT("Accepted work publishes after two proven pending camera cuts"),PendingCutsProven&&Tracking->Publications>=1);Test->TestTrue(TEXT("Newer observed camera is distinct from accepted camera"),Tracking->DesiredSequence>AcceptedSequence);Test->TestEqual(TEXT("Latest explicit mode survives publication"),Owned->Mode,EPlanetTerrainMode::Error);
            Test->TestTrue(TEXT("Last completed output is retrievable with its own accepted transfer"),UPlanetTerrainTools::GetTerrainBuildStatus(AcceptedId).Contains(TEXT("view_transfer")));Test->TestTrue(TEXT("Completed tracking job retains canonical CLI bytes"),UPlanetTerrainTools::GetTerrainBuildResult(AcceptedId,0,256).Contains(TEXT("planet-terrain-view-v1")));
            PublishedRevision=Owned->RevisionId;Stage=7;return false;
        }
        if(Stage==7)
        {
            Client->SetViewLocation(FVector(2000000,0,11000000));Draw();TickTracking();if(Tracking->State!=TEXT("cooking"))return false;
            PublishedRevision=Owned->RevisionId;UPlanetTerrainTools::StopTerrainTracking(TrackId);Test->TestTrue(TEXT("Stop marks the actual unpreemptible cook cancelled"),PendingCook.IsValid()&&PendingCook->IsCancelled());Stage=8;return false;
        }
        if(Stage==8)
        {
            if(Cooking())return false;Reap();Test->TestEqual(TEXT("Cancelled late cook cannot publish"),Owned->RevisionId,PublishedRevision);
            UPlanetTerrainTools::StartTerrainTracking(DisplayId);TrackId=Tracking->Id;Owned->SetActorScale3D(FVector(1.00005));TickTracking();Test->TestFalse(TEXT("Actual invalid transform stops tracking"),TrackingOwnsPipeline());Owned->SetActorScale3D(FVector::OneVector);Stage=9;return false;
        }
        if(Stage==9)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;UPlanetTerrainTools::StartTerrainTracking(DisplayId);TrackId=Tracking->Id;Tracking->Widget.Reset();TickTracking();Test->TestFalse(TEXT("Lost bound viewport stops without rebinding another viewport"),TrackingOwnsPipeline());Stage=10;return false;
        }
        if(Stage==10)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;UPlanetTerrainTools::StartTerrainTracking(DisplayId);auto* Actor=Owned.Get();CleanupWorld(Actor->GetWorld(),false,false);Test->TestFalse(TEXT("Owned world-cleanup handler invalidates the active session"),TrackingOwnsPipeline());Test->TestFalse(TEXT("Owned world-cleanup handler releases the display handle"),Owned.IsValid());Owned=Actor;Stage=11;return false;
        }
        if(Stage==11)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;UPlanetTerrainTools::StartTerrainTracking(DisplayId);UPlanetTerrainTools::StartTerrainCameraPath(Tracking->Id,TEXT("[[0,0,11000000,-90,0,0]]"),20);const auto Path=Tracking->CameraPath;TrackingPreBeginPIE(false);Test->TestFalse(TEXT("Registered PIE callback stops following before PIE starts"),TrackingOwnsPipeline());Test->TestTrue(TEXT("PIE callback also cancels the owned camera path"),Path&&Path->State==TEXT("cancelled")&&Path->Steps.IsEmpty());Test->TestEqual(TEXT("PIE callback preserves the last complete terrain"),Owned->RevisionId,PublishedRevision);Stage=22;return false;
        }
        if(Stage==22)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;UPlanetTerrainTools::StartTerrainTracking(DisplayId);const FVector Before=Client->GetViewLocation();const FRotator RotationBefore=Client->GetViewRotation();const uint64 SequenceBefore=Tracking->Sequence;
            // Queue and cancel real engine requests in this same game-thread
            // turn, before any editor loop can begin PIE or create a play world.
            GEditor->RequestPlaySession(FRequestPlaySessionParams());const bool StartQueued=GEditor->IsPlaySessionRequestQueued();const FString QueuedRejected=UPlanetTerrainTools::StartTerrainCameraPath(Tracking->Id,TEXT("[[0,0,11000000,-90,0,0]]"),20);GEditor->CancelRequestPlaySession();
            Test->TestTrue(TEXT("A real queued PIE request refuses path start before PreBeginPIE"),StartQueued&&QueuedRejected.Contains(TEXT("camera_path_PIE_request_queued"))&&!Tracking->CameraPath&&Client->GetViewLocation()==Before&&Client->GetViewRotation()==RotationBefore&&Tracking->Sequence==SequenceBefore);
            UPlanetTerrainTools::StartTerrainCameraPath(Tracking->Id,TEXT("[[0,0,11000000,-90,0,0]]"),20);const auto Path=Tracking->CameraPath;
            if(!Path||Path->State!=TEXT("running")){Test->AddError(TEXT("Queued-PIE fixture requires a newly active camera path."));Cleanup();return true;}
            GEditor->RequestPlaySession(FRequestPlaySessionParams());const bool TickQueued=GEditor->IsPlaySessionRequestQueued();TickCameraPath();GEditor->CancelRequestPlaySession();
            Test->TestTrue(TEXT("Queued PIE cancels an active path before its next pose or tagged submission"),TickQueued&&Path->State==TEXT("cancelled")&&Path->Reason==TEXT("camera_path_PIE_request_queued")&&Path->Steps.IsEmpty()&&!TrackingOwnsPipeline()&&Client->GetViewLocation()==Before&&Client->GetViewRotation()==RotationBefore&&Tracking->Sequence==SequenceBefore);
            Test->TestFalse(TEXT("Queued-PIE fixture cancels its request without starting PIE"),GEditor->IsPlaySessionInProgress());Stage=12;return false;
        }
        if(Stage==12)
        {
            if(Worker.IsValid()&&!Worker.IsReady())return false;
            // Select a different partition from the current plane fixture so
            // Clear exercises a real accepted operation, not an idle session.
            const double Pin=Owned->ActiveData()->Leaves.Num()==1?32000.:0.;UPlanetTerrainTools::StartTerrainTracking(DisplayId,1.5,.7,Pin);TrackId=Tracking->Id;Stage=13;return false;
        }
        if(Stage==13)
        {
            Draw();TickTracking();if(!Tracking->Running){Test->AddError(Tracking->Reason);Cleanup();return true;}
            const bool Preparing=Tracking->Accepted&&Worker.IsValid()&&!Worker.IsReady(),HasCook=Tracking->Accepted&&Cooking();if(!Preparing&&!HasCook)return false;
            const auto Job=Current;UPlanetTerrainTools::StartTerrainCameraPath(TrackId,TEXT("[[0,0,11000000,-90,0,0]]"),20);const auto Path=Tracking->CameraPath;UPlanetTerrainTools::ClearTerrain(DisplayId);Test->TestFalse(TEXT("Clear during accepted work stops following"),TrackingOwnsPipeline());Test->TestTrue(TEXT("Clear cancels the session's owned path before movement"),Path&&Path->State==TEXT("cancelled")&&Path->Steps.IsEmpty());Test->TestFalse(TEXT("Clear during accepted work removes the owned display"),Owned.IsValid());Test->TestTrue(TEXT("Clear cancels the accepted worker record"),Job->Cancel.load());if(HasCook)Test->TestTrue(TEXT("Clear marks the actual active cook cancelled"),PendingCook.IsValid()&&PendingCook->IsCancelled());Stage=14;return false;
        }
        if((Worker.IsValid()&&!Worker.IsReady())||Cooking())return false;Reap();Test->TestFalse(TEXT("Late completion cannot resurrect a cleared tracking display"),Owned.IsValid());
        Test->TestEqual(TEXT("Following never changes realtime policy"),Client->IsRealtime(),Realtime);Cleanup();
        Test->TestEqual(TEXT("Following preserves level dirtiness"),GEditor->GetEditorWorldContext().World()->GetOutermost()->IsDirty(),Dirty);Test->TestEqual(TEXT("Following preserves actor selection"),GEditor->GetSelectedActorCount(),Selected);Test->TestTrue(TEXT("Fixture restores the exact camera position"),Client->GetViewLocation().Equals(Camera,1e-8));return true;
    }
private:
    void Draw(){if(Client&&Client->Viewport)Client->Viewport->Draw();}
    void Cleanup()
    {
        using namespace TerrainTools;if(Tracking)CancelCameraPath(*Tracking,TEXT("fixture_cleanup"));StopTracking(TEXT("fixture_cleanup"));if(Owned.IsValid())UPlanetTerrainTools::ClearTerrain(Owned->DisplayId);if(Client){Client->SetViewLocation(Camera);Client->SetViewRotation(Rotation);Client->Invalidate();}Tracking=SavedTracking;Current=SavedJob;LastCompletedView=SavedResult;
    }
    FAutomationTestBase* Test;int32 Stage=0,Selected=0,Cut=0;bool Dirty=false,Realtime=false,PendingCutsProven=false;double Began=0;FVector Camera;FRotator Rotation;FLevelEditorViewportClient* Client=nullptr;FString DisplayId,TrackId,InitialRevision,PublishedRevision,AcceptedId,PathId;uint64 AcceptedSequence=0;TSharedPtr<TerrainTools::FCameraPath> CancelledPath;
    TSharedPtr<TerrainTools::FJob,ESPMode::ThreadSafe> SavedJob;TSharedPtr<TerrainTools::FTracking,ESPMode::ThreadSafe> SavedTracking;TerrainTools::FCompletedViewResult SavedResult;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainFollowingTest,"PlanetCompiler.Terrain.FollowingLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainFollowingTest::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(FTerrainFollowingCommand(this));return true;}
#endif
