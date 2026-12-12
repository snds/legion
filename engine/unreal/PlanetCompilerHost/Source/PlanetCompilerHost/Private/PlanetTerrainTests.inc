#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "LevelEditorViewport.h"
#include "Engine/Selection.h"

namespace
{
TArray<TSharedPtr<FJsonValue>> TerrainNumbers(std::initializer_list<double> Values){TArray<TSharedPtr<FJsonValue>> A;for(double V:Values)A.Add(MakeShared<FJsonValueNumber>(V));return A;}
TSharedPtr<FJsonObject> TerrainFixture(FTerrainRequest& R)
{
    auto Region=MakeShared<FRegionRenderData,ESPMode::ThreadSafe>();Region->RecipeId=TEXT("fnv1a64-0123456789abcdef");Region->Request.Resolution=16;Region->Request.WidthM=32000;
    FRegionSnapshot Snapshot;Snapshot.GroundZ.Init(0,289);Region->Snapshots.Add(Snapshot);R.Region=Region;R.RegionJobId=TEXT("native-fixture");R.Selection=TEXT("coarse");
    auto D=MakeShared<FJsonObject>();D->SetStringField(TEXT("schema_version"),TEXT("planet-terrain-v1"));D->SetStringField(TEXT("topology_version"),TEXT("regional-quadtree-stitch-v1"));D->SetStringField(TEXT("core_version"),TEXT("native-contract-fixture"));D->SetStringField(TEXT("scope"),TEXT("bounded regional source approximation; no added physical detail"));
    const FString SourceId=TerrainHash(TerrainSourceText(R));D->SetStringField(TEXT("source_id"),SourceId);D->SetStringField(TEXT("revision_id"),TerrainHash(SourceId+TEXT("\nregional-quadtree-stitch-v1\ncoarse\n10\n0\n0\n0\n")));
    auto Source=MakeShared<FJsonObject>();Source->SetStringField(TEXT("region_recipe_id"),Region->RecipeId);Source->SetNumberField(TEXT("snapshot_index"),0);Source->SetNumberField(TEXT("time_years"),0);Source->SetNumberField(TEXT("resolution"),16);Source->SetNumberField(TEXT("width_m"),32000);
    TArray<TSharedPtr<FJsonValue>> Heights;for(int32 I=0;I<289;++I)Heights.Add(MakeShared<FJsonValueNumber>(0));Source->SetArrayField(TEXT("ground_z_m"),Heights);D->SetObjectField(TEXT("source"),Source);
    auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("selection"),TEXT("coarse"));Request->SetNumberField(TEXT("max_error_m"),10);Request->SetNumberField(TEXT("pin_east_m"),0);Request->SetNumberField(TEXT("pin_north_m"),0);Request->SetNumberField(TEXT("pin_radius_m"),0);D->SetObjectField(TEXT("request"),Request);
    D->SetNumberField(TEXT("error_margin_m"),1e-8);D->SetNumberField(TEXT("max_error_m"),0);D->SetNumberField(TEXT("max_level"),2);
    TArray<TSharedPtr<FJsonValue>> Hierarchy;
    for(int32 L=0;L<=2;++L)for(int32 Y=0;Y<(1<<L);++Y)for(int32 X=0;X<(1<<L);++X)
    {
        auto H=MakeShared<FJsonObject>();const int32 Span=16>>L,Step=Span/4;H->SetStringField(TEXT("key"),FString::Printf(TEXT("L%d-X%d-Y%d"),L,X,Y));H->SetNumberField(TEXT("level"),L);H->SetNumberField(TEXT("x"),X);H->SetNumberField(TEXT("y"),Y);H->SetNumberField(TEXT("span"),Span);H->SetNumberField(TEXT("step"),Step);H->SetStringField(TEXT("parent_key"),L?FString::Printf(TEXT("L%d-X%d-Y%d"),L-1,X/2,Y/2):TEXT(""));
        TArray<TSharedPtr<FJsonValue>> Ids,Residuals,Errors;for(int32 J=0;J<5;++J)for(int32 I=0;I<5;++I){Ids.Add(MakeShared<FJsonValueNumber>((Y*Span+J*Step)*17+X*Span+I*Step));Residuals.Add(MakeShared<FJsonValueNumber>(0));}for(int32 I=0;I<16;++I)Errors.Add(MakeShared<FJsonValueNumber>(0));
        H->SetArrayField(TEXT("node_ids"),Ids);H->SetArrayField(TEXT("parent_residual_m"),Residuals);H->SetArrayField(TEXT("mask_error_m"),Errors);H->SetNumberField(TEXT("max_error_m"),0);Hierarchy.Add(MakeShared<FJsonValueObject>(H));
    }
    D->SetArrayField(TEXT("hierarchy"),Hierarchy);TArray<TSharedPtr<FJsonValue>> Vertices,Triangles,Tiles;
    for(int32 Y=0;Y<5;++Y)for(int32 X=0;X<5;++X){auto V=MakeShared<FJsonObject>();V->SetNumberField(TEXT("node_id"),Y*4*17+X*4);V->SetArrayField(TEXT("grid"),TerrainNumbers({double(X*4),double(Y*4)}));V->SetArrayField(TEXT("position_m"),TerrainNumbers({double(X*8000-16000),double(Y*8000-16000),0}));Vertices.Add(MakeShared<FJsonValueObject>(V));}
    for(int32 Y=0;Y<4;++Y)for(int32 X=0;X<4;++X){const int32 A=Y*5+X,B=A+1,C=A+5,E=C+1;Triangles.Add(MakeShared<FJsonValueArray>(TerrainNumbers({double(A),double(B),double(E)})));Triangles.Add(MakeShared<FJsonValueArray>(TerrainNumbers({double(A),double(E),double(C)})));Tiles.Add(MakeShared<FJsonValueNumber>(0));Tiles.Add(MakeShared<FJsonValueNumber>(0));}
    D->SetArrayField(TEXT("vertices"),Vertices);D->SetArrayField(TEXT("triangles"),Triangles);D->SetArrayField(TEXT("triangle_tiles"),Tiles);
    auto Leaf=MakeShared<FJsonObject>(*Hierarchy[0]->AsObject());Leaf->SetNumberField(TEXT("edge_mask"),0);Leaf->SetNumberField(TEXT("first_triangle"),0);Leaf->SetNumberField(TEXT("triangle_count"),32);Leaf->SetNumberField(TEXT("error_m"),0);D->SetArrayField(TEXT("leaves"),{MakeShared<FJsonValueObject>(Leaf)});return D;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainContractTest,"PlanetCompiler.Terrain.Contract",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainContractTest::RunTest(const FString&)
{
    FTerrainRequest R;auto D=TerrainFixture(R);FString Error;TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data;
    TestTrue(TEXT("Independent plane fixture is accepted"),PrepareTerrain(D,R,Data,Error));if(!Data){AddError(Error);return false;}
    TestEqual(TEXT("Single complete coarse tile"),Data->Leaves.Num(),1);TestEqual(TEXT("Actual coarse topology"),Data->Triangles.Num(),96);
    const auto Reject=[&](const TCHAR* Label,TFunction<void(TSharedPtr<FJsonObject>)> Mutation){FTerrainRequest Q;auto O=TerrainFixture(Q);Mutation(O);TestFalse(Label,PrepareTerrain(O,Q,Data,Error));TestFalse(TEXT("No partial prepared data escapes"),Data.IsValid());};
    Reject(TEXT("Wrong captured snapshot rejected"),[](auto O){O->GetObjectField(TEXT("source"))->SetNumberField(TEXT("snapshot_index"),1);});
    Reject(TEXT("Wrong source height rejected"),[](auto O){auto A=O->GetObjectField(TEXT("source"))->GetArrayField(TEXT("ground_z_m"));A[0]=MakeShared<FJsonValueNumber>(1);O->GetObjectField(TEXT("source"))->SetArrayField(TEXT("ground_z_m"),A);});
    Reject(TEXT("Wrong revision identity rejected"),[](auto O){O->SetStringField(TEXT("revision_id"),TEXT("fnv1a64-0000000000000000"));});
    Reject(TEXT("Changed seam vertex rejected"),[](auto O){O->GetArrayField(TEXT("vertices"))[1]->AsObject()->SetArrayField(TEXT("position_m"),TerrainNumbers({-8000,-16000,1}));});
    Reject(TEXT("Missing face rejected"),[](auto O){auto A=O->GetArrayField(TEXT("triangles"));A.RemoveAt(0);O->SetArrayField(TEXT("triangles"),A);});
    Reject(TEXT("Wrong winding rejected"),[](auto O){auto A=O->GetArrayField(TEXT("triangles"));A[0]=MakeShared<FJsonValueArray>(TerrainNumbers({0,6,1}));O->SetArrayField(TEXT("triangles"),A);});
    Reject(TEXT("Forged stitch mask rejected"),[](auto O){O->GetArrayField(TEXT("leaves"))[0]->AsObject()->SetNumberField(TEXT("edge_mask"),1);});
    Reject(TEXT("Mistyped source height rejected"),[](auto O){auto A=O->GetObjectField(TEXT("source"))->GetArrayField(TEXT("ground_z_m"));A[0]=MakeShared<FJsonValueString>(TEXT("0"));O->GetObjectField(TEXT("source"))->SetArrayField(TEXT("ground_z_m"),A);});
    Reject(TEXT("Forged error bound rejected"),[](auto O){O->SetNumberField(TEXT("max_error_m"),1);});
    Reject(TEXT("Unused hierarchy stitch bound is independently checked"),[](auto O){auto H=O->GetArrayField(TEXT("hierarchy"))[0]->AsObject();auto E=H->GetArrayField(TEXT("mask_error_m"));E[1]=MakeShared<FJsonValueNumber>(1);H->SetArrayField(TEXT("mask_error_m"),E);H->SetNumberField(TEXT("max_error_m"),1);});
    // A valid captured source with an omitted one-metre spike, correct source
    // identity/residuals, but a zero selected bound must fail the overlay check.
    FTerrainRequest SpikeRequest;auto Spike=TerrainFixture(SpikeRequest);auto SpikeRegion=ConstCastSharedPtr<FRegionRenderData>(SpikeRequest.Region);SpikeRegion->Snapshots[0].GroundZ[18]=1;
    auto SpikeHeights=Spike->GetObjectField(TEXT("source"))->GetArrayField(TEXT("ground_z_m"));SpikeHeights[18]=MakeShared<FJsonValueNumber>(1);Spike->GetObjectField(TEXT("source"))->SetArrayField(TEXT("ground_z_m"),SpikeHeights);Spike->SetNumberField(TEXT("error_margin_m"),1e-8+1e-12);
    const FString SpikeId=TerrainHash(TerrainSourceText(SpikeRequest));Spike->SetStringField(TEXT("source_id"),SpikeId);Spike->SetStringField(TEXT("revision_id"),TerrainHash(SpikeId+TEXT("\nregional-quadtree-stitch-v1\ncoarse\n10\n0\n0\n0\n")));
    for(const auto& H:Spike->GetArrayField(TEXT("hierarchy"))){auto O=H->AsObject();auto Residuals=O->GetArrayField(TEXT("parent_residual_m"));const auto& Ids=O->GetArrayField(TEXT("node_ids"));for(int32 I=0;I<Ids.Num();++I)if(Ids[I]->AsNumber()==18)Residuals[I]=MakeShared<FJsonValueNumber>(1);O->SetArrayField(TEXT("parent_residual_m"),Residuals);}
    TestFalse(TEXT("Understated selected error rejects an omitted source spike"),PrepareTerrain(Spike,SpikeRequest,Data,Error));
    const TArray<double> Z{-1,0,0,-1,1,-1,0,-1,0};const auto P=[&](int32 I){return FVector(I%3,I/3,Z[I]);};double Max=0;
    const TArray<TArray<FVector>> Fan{{P(4),P(0),P(2)},{P(4),P(2),P(8)},{P(4),P(8),P(6)},{P(4),P(6),P(0)}};
    for(const auto& T:Fan)for(int32 Y=0;Y<2;++Y)for(int32 X=0;X<2;++X){const int32 A=Y*3+X;Max=FMath::Max(Max,TerrainOverlayError(T,{P(A),P(A+1),P(A+4)}));Max=FMath::Max(Max,TerrainOverlayError(T,{P(A),P(A+4),P(A+3)}));}
    TestTrue(TEXT("Overlay catches crossing-diagonal 1.5 m trap"),FMath::Abs(Max-1.5)<1e-10);
    std::atomic<bool> Cancel{true};D=TerrainFixture(R);TestFalse(TEXT("Validation cancellation prevents publication"),PrepareTerrain(D,R,Data,Error,&Cancel));return true;
}

namespace
{
class FTerrainLifecycleCommand final : public IAutomationLatentCommand
{
public:
    explicit FTerrainLifecycleCommand(FAutomationTestBase* InTest):Test(InTest){}
    virtual bool Update() override
    {
        using namespace TerrainTools;FString Error;
        if(Stage==0)
        {
            if(!Editor()||Owned.IsValid()||Cooking()||(Worker.IsValid()&&!Worker.IsReady())){Test->AddError(TEXT("Terrain test requires an idle editor; user terrain preserved."));return true;}
            FTerrainRequest R;auto D=TerrainFixture(R);TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Prepared;
            if(!PrepareTerrain(D,R,Prepared,Error)){Test->AddError(Error);return true;}
            auto Curved=MakeShared<FTerrainData,ESPMode::ThreadSafe>(*Prepared);Curved->Vertices[6].Z=10000;Curved->MaximumM=100;Curved->RevisionId=TEXT("fnv1a64-1111111111111111");
            Saved=Current;Current=MakeShared<FJob,ESPMode::ThreadSafe>();Current->Id=TEXT("native-terrain-lifecycle");Current->Request=R;Current->State=TEXT("completed");Current->Prepared=Curved;
            auto* World=GEditor->GetEditorWorldContext().World();Dirty=World->GetOutermost()->IsDirty();Selected=GEditor->GetSelectedActorCount();Viewport=GCurrentLevelEditingViewportClient;if(Viewport){Camera=Viewport->GetViewLocation();Rotation=Viewport->GetViewRotation();}
            UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("elevation"));if(!Owned.IsValid()){Test->AddError(TEXT("Native terrain show failed."));Current=Saved;return true;}DisplayId=Owned->DisplayId;
            Test->TestTrue(TEXT("Declared initial inspection placement is supported"),Owned->SupportedTransform());
            Test->TestFalse(TEXT("Initial pending cook has no visible revision"),Owned->HasActive());Test->TestTrue(TEXT("One actual async cook is active"),Cooking());
            Test->TestTrue(TEXT("Busy show is rejected"),UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("detail")).Contains(TEXT("\"ok\":false")));
            Began=FPlatformTime::Seconds();Stage=1;return false;
        }
        if(FPlatformTime::Seconds()-Began>15){Test->AddError(TEXT("Terrain async collision test timed out."));Cleanup();return true;}
        if(Stage==1)
        {
            if(Cooking())return false;Reap();auto* Actor=Owned.Get();if(!Actor||!Actor->HasActive()){Test->AddError(TEXT("Cook did not publish valid terrain: ")+(Actor?Actor->LastPublicationError:TEXT("actor unavailable")));Cleanup();return true;}
            auto Q=Actor->Query(-14000,-13000,Error),T=Actor->Trace(-14000,-13000,Error);
            Test->TestTrue(TEXT("Actual query and trace exist"),Q.IsValid()&&T.IsValid());
            if(Q&&T){Test->TestTrue(TEXT("Noncoplanar uploaded query follows triangle, not bilinear"),FMath::Abs(Q->GetArrayField(TEXT("source_local_m"))[2]->AsNumber()-25)<1e-8);Test->TestTrue(TEXT("Engine triangle collision really hits"),T->GetBoolField(TEXT("hit")));if(T->GetBoolField(TEXT("hit")))Test->TestTrue(TEXT("Collision agrees within 2 cm"),FMath::Abs(T->GetArrayField(TEXT("source_local_m"))[2]->AsNumber()-25)<.02);Test->TestEqual(TEXT("Cooked collision identity matches actual revision"),T->GetStringField(TEXT("collision_revision_id")),Actor->RevisionId);}
            const auto Before=Actor->Status();UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("detail"));Test->TestFalse(TEXT("Mode change never cooks"),Cooking());Test->TestEqual(TEXT("Mode change preserves publication identity"),Actor->Status()->GetNumberField(TEXT("publication_count")),Before->GetNumberField(TEXT("publication_count")));
            if(Q&&T){Test->TestTrue(TEXT("Query discloses actual inspection transform"),Q->HasTypedField<EJson::Object>(TEXT("inspection_transform")));Test->TestTrue(TEXT("Trace discloses actual inspection transform"),T->HasTypedField<EJson::Object>(TEXT("inspection_transform")));}
            auto* Collision=Actor->FindComponentByClass<UPlanetTerrainCollision>();const FString CookId=Collision->ActiveCook->RevisionId;Collision->ActiveCook->RevisionId=TEXT("planted-stale-collision");Test->TestFalse(TEXT("Stale collision identity fails before tracing"),Actor->Trace(0,0,Error).IsValid());Test->TestTrue(TEXT("Stale collision diagnosis is explicit"),Error.Contains(TEXT("Collision identity")));Collision->ActiveCook->RevisionId=CookId;
            Actor->SetActorScale3D(FVector(2));Test->TestFalse(TEXT("Unsupported transformed query rejected"),Actor->Query(0,0,Error).IsValid());Actor->SetActorScale3D(FVector::OneVector);
            const FTransform SavedCollisionRelative=Collision->GetRelativeTransform();
            const bool AbsoluteLocation=Collision->IsUsingAbsoluteLocation(),AbsoluteRotation=Collision->IsUsingAbsoluteRotation(),AbsoluteScale=Collision->IsUsingAbsoluteScale();
            const auto RestoreCollision=[&](){Collision->SetAbsolute(AbsoluteLocation,AbsoluteRotation,AbsoluteScale);Collision->SetRelativeTransform(SavedCollisionRelative,false,nullptr,ETeleportType::TeleportPhysics);};
            Test->TestTrue(TEXT("Transform fixtures operate on registered collision"),Collision->IsRegistered()&&Collision->IsPhysicsStateCreated());
            Collision->SetRelativeScale3D(FVector(1.00005));
            Test->TestTrue(TEXT("Subtle child scale really reaches the registered component"),FMath::Abs(Collision->GetComponentTransform().GetScale3D().X-1.00005)<1e-12);
            Test->TestFalse(TEXT("Subtle child scale is rejected despite default engine tolerance"),Actor->SupportedTransform());
            Test->TestFalse(TEXT("Query rejects subtly scaled collision"),Actor->Query(-14000,-13000,Error).IsValid());
            Test->TestFalse(TEXT("Trace rejects subtly scaled collision"),Actor->Trace(-14000,-13000,Error).IsValid());RestoreCollision();
            Collision->SetAbsolute(true,false,false);Collision->SetRelativeTransform(FTransform::Identity,false,nullptr,ETeleportType::TeleportPhysics);
            Test->TestTrue(TEXT("Absolute-location fixture retains exact relative identity"),Collision->GetRelativeTransform().Equals(FTransform::Identity,1e-12));
            Test->TestTrue(TEXT("Absolute-location fixture moves actual collision away from ground"),FMath::Abs(Collision->GetComponentLocation().Z-Actor->GetActorLocation().Z)>9999999);
            Test->TestFalse(TEXT("Absolute child location is rejected"),Actor->SupportedTransform());
            Test->TestFalse(TEXT("Query rejects absolute-location bypass"),Actor->Query(-14000,-13000,Error).IsValid());
            Test->TestFalse(TEXT("Trace rejects absolute-location bypass"),Actor->Trace(-14000,-13000,Error).IsValid());RestoreCollision();
            Collision->SetAbsolute(false,true,false);Test->TestFalse(TEXT("Absolute child rotation is rejected"),Actor->SupportedTransform());RestoreCollision();
            Collision->SetAbsolute(false,false,true);Test->TestFalse(TEXT("Absolute child scale is rejected"),Actor->SupportedTransform());RestoreCollision();
            Test->TestTrue(TEXT("Saved collision transform and registration are restored"),Actor->SupportedTransform()&&Collision->IsRegistered()&&Collision->IsPhysicsStateCreated());
            auto RestoredTrace=Actor->Trace(-14000,-13000,Error);Test->TestTrue(TEXT("Restored registered collision really hits again"),RestoredTrace.IsValid()&&RestoredTrace->GetBoolField(TEXT("hit")));
            if(RestoredTrace&&RestoredTrace->GetBoolField(TEXT("hit")))Test->TestTrue(TEXT("Restored real hit remains within two centimetres"),FMath::Abs(RestoredTrace->GetArrayField(TEXT("source_local_m"))[2]->AsNumber()-25)<.02);
            auto NewData=MakeShared<FTerrainData,ESPMode::ThreadSafe>(*Current->Prepared);NewData->RevisionId=TEXT("fnv1a64-2222222222222222");Current->Prepared=NewData;UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("error"));
            Test->TestEqual(TEXT("Old surface retained while replacement cooks"),Actor->RevisionId,FString(TEXT("fnv1a64-1111111111111111")));UPlanetTerrainTools::CancelTerrainBuild(Current->Id);Stage=2;return false;
        }
        if(Stage==2)
        {
            if(Cooking())return false;Reap();Test->TestEqual(TEXT("Cancelled cook cannot publish"),Owned->RevisionId,FString(TEXT("fnv1a64-1111111111111111")));
            UPlanetTerrainTools::ShowTerrain(Current->Id,TEXT("error"));UPlanetTerrainTools::ClearTerrain(DisplayId);Test->TestFalse(TEXT("Clear removes only owned actor"),Owned.IsValid());Stage=3;return false;
        }
        if(Cooking())return false;Reap();Test->TestFalse(TEXT("Late completion cannot resurrect cleared display"),Owned.IsValid());
        Test->TestEqual(TEXT("Level dirty state preserved"),GEditor->GetEditorWorldContext().World()->GetOutermost()->IsDirty(),Dirty);Test->TestEqual(TEXT("Selection preserved"),GEditor->GetSelectedActorCount(),Selected);
        if(Viewport){Test->TestTrue(TEXT("Camera preserved"),Viewport->GetViewLocation().Equals(Camera,1e-8));Test->TestTrue(TEXT("Camera rotation preserved"),Viewport->GetViewRotation().Equals(Rotation,1e-8));}
        Current=Saved;return true;
    }
private:
    void Cleanup(){using namespace TerrainTools;if(Owned.IsValid())UPlanetTerrainTools::ClearTerrain(Owned->DisplayId);Current=Saved;}
    FAutomationTestBase* Test;int32 Stage=0,Selected=0;double Began=0;bool Dirty=false;FString DisplayId;
    TSharedPtr<TerrainTools::FJob,ESPMode::ThreadSafe> Saved;FLevelEditorViewportClient* Viewport=nullptr;FVector Camera;FRotator Rotation;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetTerrainLifecycleTest,"PlanetCompiler.Terrain.AsyncCollisionLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetTerrainLifecycleTest::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(FTerrainLifecycleCommand(this));return true;}

#if PLATFORM_MAC
namespace
{
class FTerrainWorkerCommand final : public IAutomationLatentCommand
{
public:
    FTerrainWorkerCommand(FAutomationTestBase* InTest,FString InMode):Test(InTest),Mode(MoveTemp(InMode)){}
    virtual bool Update() override
    {
        using namespace TerrainTools;
        if(!Started)
        {
            if(!Editor()||(Worker.IsValid()&&!Worker.IsReady())||Cooking()){Test->AddError(TEXT("Worker fixture requires an idle terrain host."));return true;}
            FTerrainRequest R;TerrainFixture(R);Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),TEXT("../..")));
            // The child runs from Root, not from the editor's process directory.
            // A relative ProjectSavedDir points somewhere else in the child.
            Marker=FPaths::Combine(Root,TEXT("unreal/PlanetCompilerHost/Saved"),TEXT("TerrainWorker-")+FGuid::NewGuid().ToString()+TEXT(".ready"));
            Test->TestFalse(TEXT("Child readiness marker is an absolute path"),FPaths::IsRelative(Marker));
            const FString Fixture=FPaths::Combine(Root,TEXT("tests/adapter_child_fixture.py"));if(!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Fixture)){Test->AddError(TEXT("Existing adversarial process fixture is unavailable."));return true;}
            Saved=Current;PreviousWorker=MoveTemp(Worker);Current=MakeShared<FJob,ESPMode::ThreadSafe>();Current->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);Current->Request=R;Job=Current;
            const FString Arguments=FString::Printf(TEXT("\"%s\" %s \"%s\""),*Fixture,*Mode,*Marker);const auto Captured=Job;const FString Working=Root;
            Worker=Async(EAsyncExecution::ThreadPool,[Captured,Working,Arguments](){RunWorker(Captured,Working,TEXT("/usr/bin/python3"),2,Arguments);});Started=true;return false;
        }
        if(!Ready){FString PidText;if(FFileHelper::LoadFileToString(PidText,*Marker)){Pid=uint32(FCString::Atoi64(*PidText));Ready=Pid>0;}}
        if(Ready&&!Cancelled&&Mode==TEXT("cancel_term_ignore"))
        {
            Test->TestTrue(TEXT("Running terrain start rejects busy before source capture"),UPlanetTerrainTools::StartTerrainBuild(TEXT("expired-region")).Contains(TEXT("already active")));
            Test->TestTrue(TEXT("Running result unavailable"),UPlanetTerrainTools::GetTerrainBuildResult(Job->Id).Contains(TEXT("\"ok\":false")));
            UPlanetTerrainTools::CancelTerrainBuild(Job->Id);Cancelled=true;Test->TestTrue(TEXT("Public cancellation targets the actual worker"),Job->Cancel.load());
        }
        if(!Worker.IsReady())
        {
            if(FPlatformTime::Seconds()-Job->Started>6){Test->AddError(TEXT("Terrain worker watchdog exceeded."));Job->Cancel.store(true);if(Pid)kill(static_cast<pid_t>(Pid),SIGKILL);}
            return false;
        }
        if(Pid&&FPlatformProcess::IsApplicationRunning(Pid)&&FPlatformTime::Seconds()-Job->Finished<.5)return false;
        Test->AddInfo(FString::Printf(TEXT("Terrain fixture %s: state=%s, worker=%.3fs, error=%s"),*Mode,*Job->State,Job->Finished-Job->Started,*Job->Error));
        Test->TestTrue(TEXT("Fixture established child readiness"),Ready);Test->TestEqual(TEXT("Failed worker exposes no partial output"),Job->Output.Len(),0);Test->TestFalse(TEXT("Failed worker exposes no prepared geometry"),Job->Prepared.IsValid());
        Test->TestFalse(TEXT("Owned fixture process was reaped"),Pid&&FPlatformProcess::IsApplicationRunning(Pid));Test->TestTrue(TEXT("Bounded worker completed within four seconds"),Job->Finished-Job->Started<4);
        if(Mode==TEXT("cancel_term_ignore"))Test->TestEqual(TEXT("Cancellation terminal state"),Job->State,FString(TEXT("cancelled")));else if(Mode==TEXT("timeout_term_ignore"))Test->TestEqual(TEXT("Deadline terminal state"),Job->State,FString(TEXT("timed_out")));else Test->TestEqual(TEXT("Malformed or oversized result fails"),Job->State,FString(TEXT("failed")));
        if(Mode.Contains(TEXT("overflow")))Test->TestTrue(TEXT("Overflow is detected by the byte bound"),Job->Error.Contains(TEXT("output bound")));if(Mode==TEXT("invalid_schema"))Test->TestTrue(TEXT("Schema rejected by actual validation"),Job->Error.Contains(TEXT("validation failed")));
        const FString Transfer=FPaths::Combine(Root,TEXT("unreal/PlanetCompilerHost/Saved/PlanetTerrainSources"),Job->Id+TEXT(".txt"));Test->TestFalse(TEXT("Owned source transfer removed on every worker exit"),FPlatformFileManager::Get().GetPlatformFile().FileExists(*Transfer));
        Test->TestTrue(TEXT("Stale result identity rejected"),UPlanetTerrainTools::GetTerrainBuildResult(TEXT("stale")).Contains(TEXT("\"ok\":false")));Test->TestTrue(TEXT("Failed result remains unavailable"),UPlanetTerrainTools::GetTerrainBuildResult(Job->Id).Contains(TEXT("\"ok\":false")));
        FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*Marker);Current=Saved;Worker=MoveTemp(PreviousWorker);return true;
    }
private:
    FAutomationTestBase* Test;FString Mode,Root,Marker;bool Started=false,Ready=false,Cancelled=false;uint32 Pid=0;
    TSharedPtr<TerrainTools::FJob,ESPMode::ThreadSafe> Job,Saved;TFuture<void> PreviousWorker;
};
}
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FPlanetTerrainWorkerTest,"PlanetCompiler.Terrain.Worker",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
void FPlanetTerrainWorkerTest::GetTests(TArray<FString>& Names,TArray<FString>& Commands) const
{for(const TCHAR* Name:{TEXT("cancel_term_ignore"),TEXT("timeout_term_ignore"),TEXT("stdout_overflow"),TEXT("stderr_overflow"),TEXT("invalid_schema")}){Names.Add(Name);Commands.Add(Name);}}
bool FPlanetTerrainWorkerTest::RunTest(const FString& Parameters)
{AddCommand(new FTerrainWorkerCommand(this,Parameters));return true;}
#endif
#endif
