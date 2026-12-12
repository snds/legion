#if WITH_DEV_AUTOMATION_TESTS
#include "RegionFixtures.inc"

namespace
{
TSharedPtr<FJsonObject> RegionFixture(int32 Kind=0)
{
    TSharedPtr<FJsonObject> D;
    const char* Text=Kind==2?RegionCoastFixtureText:(Kind==1?RegionLakeFixtureText:RegionPlaneFixtureText);
    FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Text)),D);
    return D;
}
FRegionCompileRequest RegionFixtureRequest(int32 Kind=0)
{
    auto D=RegionFixture(Kind); const auto Source=D->GetObjectField(TEXT("global_source")); const auto Recipe=D->GetObjectField(TEXT("recipe"));
    FRegionCompileRequest R;
    R.ParentJobId=TEXT("native-parent"); R.ParentRecipeId=Source->GetStringField(TEXT("recipe_id")); R.ParentRecipe=MakeShared<FJsonObject,ESPMode::ThreadSafe>(*Source->GetObjectField(TEXT("recipe")));
    R.Global={TEXT("static"),TEXT("1847"),0,1,1.0}; R.ParentSnapshot=1; R.ParentTimeMyr=1; R.ParentRadiusM=6371000;
    R.SourceCell=Source->GetNumberField(TEXT("cell_id")); R.Source.Plate=Source->GetNumberField(TEXT("plate_id"));
    R.Source.DominantPacketId=Source->GetNumberField(TEXT("dominant_packet_id")); R.Source.ContinentalFraction=Source->GetNumberField(TEXT("continental_fraction"));
    R.Source.ThicknessM=Source->GetNumberField(TEXT("thickness_m")); R.Source.AgeMyr=Source->GetNumberField(TEXT("mean_age_myr"));
    const auto Up=D->GetObjectField(TEXT("frame"))->GetArrayField(TEXT("up_unit"));
    R.SourceDirection=FVector(Up[0]->AsNumber(),Up[1]->AsNumber(),Up[2]->AsNumber());
    R.CaseName=Recipe->GetStringField(TEXT("case_name")); R.Resolution=16; R.Steps=1; R.WidthM=32000; R.DtYears=250;
    return R;
}
void RegionSetArray(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,int32 Index,TSharedPtr<FJsonValue> V)
{
    auto A=O->GetArrayField(Key); A[Index]=V; O->SetArrayField(Key,A);
}
bool RegionIdle() { return IsEditorAvailable()&&!ShuttingDown&&!OwnedGlobe.IsValid()&&!OwnedRegion.IsValid()&&(!Worker.IsValid()||Worker.IsReady()); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetRegionContractTest,"PlanetCompiler.Region.Contract",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetRegionContractTest::RunTest(const FString&)
{
    TSharedPtr<const FRegionRenderData,ESPMode::ThreadSafe> Data; FString Error;
    for(int32 Kind:{0,1,2})
    {
        TestTrue(TEXT("Actual CLI fixture accepted"),PrepareRegionRenderData(RegionFixture(Kind),RegionFixtureRequest(Kind),Data,Error));
        if(!Data) { AddError(Error); return false; }
        TestEqual(TEXT("16 quads yields 289 nodes"),Data->XY.Num(),289);
        TestEqual(TEXT("Recorded diagonal topology"),Data->Triangles.Num(),1536);
        TestEqual(TEXT("Two cached snapshots"),Data->Snapshots.Num(),2);
        TestEqual(TEXT("All color modes cached"),Data->Snapshots[1].GroundColors[2].Num(),289);
        if(Kind==2) TestTrue(TEXT("Actual mountain-coast fixture has clipped coastal water triangles"),Data->Snapshots[0].CoastalTriangles>0);
        for(const auto& S:Data->Snapshots)
        {
            for(int32 I=0;I<S.Water.Triangles.Num();I+=3)
            {
                const FVector A=S.Water.Vertices[S.Water.Triangles[I]],B=S.Water.Vertices[S.Water.Triangles[I+1]],C=S.Water.Vertices[S.Water.Triangles[I+2]];
                TestTrue(TEXT("Water has native upward front winding"),FVector::CrossProduct(B-A,C-A).Z<0);
                for(const FVector& P:{A,B,C}) TestTrue(TEXT("Water stays inside regional footprint"),FMath::Abs(P.X)<=1600000.001&&FMath::Abs(P.Y)<=1600000.001);
            }
            TestTrue(TEXT("Bounded half ribbons"),S.Flow.Vertices.Num()<=S.Receiver.Num()*8);
            for(int32 I=0;I<S.Flow.Triangles.Num();I+=3)
            {
                const int32 A=S.Flow.Triangles[I],B=S.Flow.Triangles[I+1],C=S.Flow.Triangles[I+2];
                TestTrue(TEXT("Flow uses native clockwise front"),FVector::DotProduct(FVector::CrossProduct(S.Flow.Vertices[B]-S.Flow.Vertices[A],S.Flow.Vertices[C]-S.Flow.Vertices[A]),S.Flow.Normals[A])<0);
            }
        }
    }
    const auto Reject=[&](const TCHAR* Label,TFunction<void(TSharedPtr<FJsonObject>)> Mutate,bool Lake=false)
    {
        auto D=RegionFixture(Lake); Mutate(D);
        TestFalse(Label,PrepareRegionRenderData(D,RegionFixtureRequest(Lake),Data,Error));
        TestFalse(TEXT("Rejected contract never publishes data"),Data.IsValid());
    };
    Reject(TEXT("Mistyped coefficient rejected"),[](auto D) { D->GetObjectField(TEXT("recipe"))->SetStringField(TEXT("rain_m_per_year"),TEXT("0.8")); });
    Reject(TEXT("Negative rainfall rejected"),[](auto D) { D->GetObjectField(TEXT("recipe"))->SetNumberField(TEXT("rain_m_per_year"),-1); });
    Reject(TEXT("Negative paired cumulative budgets rejected"),[](auto D) { auto L=D->GetArrayField(TEXT("snapshots"))[0]->AsObject()->GetObjectField(TEXT("water_ledger")); L->SetNumberField(TEXT("precipitation_m3"),-1); L->SetNumberField(TEXT("ocean_export_m3"),-1); });
    Reject(TEXT("Numeric parent seed rejected"),[](auto D) { D->GetObjectField(TEXT("global_source"))->GetObjectField(TEXT("recipe"))->SetNumberField(TEXT("seed"),1847); });
    Reject(TEXT("Wrong parent epoch rejected"),[](auto D) { D->GetObjectField(TEXT("global_source"))->SetNumberField(TEXT("epoch_index"),0); });
    Reject(TEXT("Unsupported schema rejected"),[](auto D) { D->SetStringField(TEXT("schema_version"),TEXT("planet.catchment.v2")); });
    Reject(TEXT("Wrong triangle diagonal rejected"),[](auto D) { auto G=D->GetObjectField(TEXT("grid")); auto T=G->GetArrayField(TEXT("triangles"))[0]->AsArray(); T[2]=MakeShared<FJsonValueNumber>(17); RegionSetArray(G,TEXT("triangles"),0,MakeShared<FJsonValueArray>(T)); });
    Reject(TEXT("Wrong dual area rejected"),[](auto D) { RegionSetArray(D->GetObjectField(TEXT("grid")),TEXT("node_area_m2"),0,MakeShared<FJsonValueNumber>(1)); });
    Reject(TEXT("Ground differs from material inventory"),[](auto D) { auto S=D->GetArrayField(TEXT("snapshots"))[0]->AsObject(); RegionSetArray(S,TEXT("ground_z_m"),0,MakeShared<FJsonValueNumber>(1)); });
    Reject(TEXT("Duplicate routing rank rejected"),[](auto D) { auto S=D->GetArrayField(TEXT("snapshots"))[0]->AsObject(); RegionSetArray(S,TEXT("routing_rank"),0,S->GetArrayField(TEXT("routing_rank"))[1]); });
    Reject(TEXT("Receiver cycle rejected"),[](auto D) { auto S=D->GetArrayField(TEXT("snapshots"))[0]->AsObject(); RegionSetArray(S,TEXT("receiver_id"),0,MakeShared<FJsonValueNumber>(0)); });
    Reject(TEXT("Invented inland water rejected"),[](auto D) { auto S=D->GetArrayField(TEXT("snapshots"))[0]->AsObject(); RegionSetArray(S,TEXT("water_depth_m"),144,MakeShared<FJsonValueNumber>(1)); });
    Reject(TEXT("Forged present bedrock rejected"),[](auto D) { D->GetArrayField(TEXT("snapshots"))[0]->AsObject()->GetObjectField(TEXT("solid_ledger"))->SetNumberField(TEXT("present_bedrock_m3"),0); });
    Reject(TEXT("Forged water residual rejected"),[](auto D) { D->GetArrayField(TEXT("snapshots"))[1]->AsObject()->GetObjectField(TEXT("water_ledger"))->SetNumberField(TEXT("residual_m3"),10000); });
    Reject(TEXT("Forged spill capacity rejected"),[](auto D) { D->GetArrayField(TEXT("snapshots"))[0]->AsObject()->GetObjectField(TEXT("lake"))->SetNumberField(TEXT("capacity_to_spill_m3"),1); },true);
    Reject(TEXT("Mistyped ledger scalar rejected"),[](auto D) { D->GetArrayField(TEXT("snapshots"))[0]->AsObject()->GetObjectField(TEXT("water_ledger"))->SetStringField(TEXT("present_storage_m3"),TEXT("0")); });
    Reject(TEXT("Retry work consumes the bounded budget"),[](auto D) { D->GetArrayField(TEXT("snapshots"))[1]->AsObject()->GetObjectField(TEXT("diagnostics"))->SetNumberField(TEXT("stability_limited_steps"),4096); });
    auto Multi=RegionFixture(); auto Diagnostics=Multi->GetArrayField(TEXT("snapshots"))[1]->AsObject()->GetObjectField(TEXT("diagnostics"));
    Diagnostics->SetNumberField(TEXT("internal_steps"),2); Diagnostics->SetNumberField(TEXT("routing_changed_nodes"),400);
    TestTrue(TEXT("Accumulated routing changes may exceed one node count"),PrepareRegionRenderData(Multi,RegionFixtureRequest(),Data,Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetRegionDisplayTest,"PlanetCompiler.Region.DisplayAndQuery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlanetRegionDisplayTest::RunTest(const FString&)
{
    if(!RegionIdle()) { AddError(TEXT("Region regression requires an idle editor without owned displays; user state preserved.")); return false; }
    TSharedPtr<const FRegionRenderData,ESPMode::ThreadSafe> Data; FString Error;
    if(!PrepareRegionRenderData(RegionFixture(),RegionFixtureRequest(),Data,Error)) { AddError(Error); return false; }
    // Geometry-only query fixture: one noncoplanar quad proves that the query
    // follows recorded triangles instead of inventing bilinear interpolation.
    auto QueryData=MakeShared<FRegionRenderData,ESPMode::ThreadSafe>(*Data);
    QueryData->Snapshots[0].GroundVertices[18].Z+=10000.0;
    const auto SavedJob=CurrentJob; UWorld* World=GEditor->GetEditorWorldContext().World();
    const bool Dirty=World->GetOutermost()->IsDirty(); const int32 Selected=GEditor->GetSelectedActorCount();
    TArray<AActor*> SelectedActors; GEditor->GetSelectedActors()->GetSelectedObjects(SelectedActors);
    FLevelEditorViewportClient* Viewport=GCurrentLevelEditingViewportClient;
    if(!GEditor->GetLevelViewportClients().Contains(Viewport)) Viewport=nullptr;
    const FVector Camera=Viewport?Viewport->GetViewLocation():FVector::ZeroVector;
    const FRotator CameraRotation=Viewport?Viewport->GetViewRotation():FRotator::ZeroRotator;
    const FVector CameraLookAt=Viewport?Viewport->GetLookAtLocation():FVector::ZeroVector;
    const float CameraOrthoZoom=Viewport?Viewport->GetOrthoZoom():0.0f;
    const bool CameraOrbit=Viewport&&Viewport->bUsingOrbitCamera;
    const auto RestoreCamera=[&]()
    {
        if(Viewport && GEditor->GetLevelViewportClients().Contains(Viewport))
        {
            Viewport->ToggleOrbitCamera(CameraOrbit);
            Viewport->SetLookAtLocation(CameraLookAt);
            Viewport->SetOrthoZoom(CameraOrthoZoom);
            Viewport->SetViewLocation(Camera);
            Viewport->SetViewRotation(CameraRotation);
            GEditor->RedrawLevelEditingViewports(false);
        }
    };
    const FText Owner=FText::FromString(TEXT("PlanetCompiler recorded regional history"));
    FActorSpawnParameters Spawn; Spawn.ObjectFlags=RF_Transient; Spawn.bTemporaryEditorActor=true; Spawn.bCreateActorPackage=false;
    AActor* Unrelated=World->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    ON_SCOPE_EXIT { ClearOwnedRegion(); CurrentJob=SavedJob; if(IsValid(Unrelated)) World->EditorDestroyActor(Unrelated,false); RestoreCamera(); };
    auto Job=MakeShared<FCompilerJob,ESPMode::ThreadSafe>(); Job->Id=TEXT("native-region-display"); Job->bRegion=true; Job->State=TEXT("completed"); Job->RegionData=QueryData; CurrentJob=Job;
    auto Status=DecodeGlobalTool(UPlanetCompilerTools::ShowRegion(Job->Id,0,TEXT("elevation")));
    APlanetDiagnosticRegion* Actor=OwnedRegion.Get();
    if(!Actor||!Status->GetBoolField(TEXT("ok"))) { AddError(TEXT("Could not show regional fixture.")); return false; }
    const FString Id=Actor->DisplayId,Hash=Status->GetStringField(TEXT("vertex_hash")),Colors=Status->GetStringField(TEXT("color_hash"));
    TestTrue(TEXT("Owned transient editor actor"),Actor->HasAllFlags(RF_Transient|RF_TextExportTransient)&&Actor->IsEditorOnly());
    auto Ground=Cast<UProceduralMeshComponent>(Actor->GetRootComponent());
    TestNotNull(TEXT("Native procedural ground"),Ground);
    if(!Ground) return false;
    TestTrue(TEXT("Ground component is registered with the editor world"),Ground->IsRegistered());
    TestTrue(TEXT("Ground component has a created render state"),Ground->IsRenderStateCreated());
    TestTrue(TEXT("Ground bounds are finite and cover the full patch"),
        !Ground->Bounds.Origin.ContainsNaN() && !Ground->Bounds.BoxExtent.ContainsNaN()
        && Ground->Bounds.BoxExtent.X>=QueryData->Request.WidthM*50.0
        && Ground->Bounds.BoxExtent.Y>=QueryData->Request.WidthM*50.0
        && Ground->Bounds.BoxExtent.Z>0.0);
    TestEqual(TEXT("Source triangle buffer order preserved"),Ground->GetProcMeshSection(0)->ProcIndexBuffer[2],18u);
    TArray<UProceduralMeshComponent*> Components; Actor->GetComponents(Components);
    for(auto Mesh:Components)
    {
        TestEqual(TEXT("Collision disabled on every surface"),Mesh->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
        TestFalse(TEXT("No editor debug compositing"),Mesh->bUseEditorCompositing!=0);
        TestTrue(TEXT("Preloaded unlit material"),Mesh->GetMaterial(0)==GEngine->VertexColorViewModeMaterial_ColorOnly);
    }
    auto Query=DecodeGlobalTool(UPlanetCompilerTools::QueryRegionSurface(Id,-15000,-15000));
    TestTrue(TEXT("Shared diagonal query accepted"),Query->GetBoolField(TEXT("ok")));
    TestEqual(TEXT("Shared diagonal selects first triangle"),Query->GetNumberField(TEXT("triangle_id")),0.0);
    const double ExpectedZ=(QueryData->Snapshots[0].GroundVertices[0].Z+QueryData->Snapshots[0].GroundVertices[18].Z)/200.0;
    TestTrue(TEXT("Noncoplanar diagonal uses recorded triangle elevation"),FMath::IsNearlyEqual(Query->GetArrayField(TEXT("source_local_m"))[2]->AsNumber(),ExpectedZ,1e-8));
    Actor->SetActorTransform(FTransform(FRotator(11,27,5),FVector(12345,45678,98765),FVector(1.25)));
    Query=DecodeGlobalTool(UPlanetCompilerTools::QueryRegionSurface(Id,-15000,-15000));
    const FVector ExpectedWorld=Actor->GetActorTransform().TransformPosition(FVector(-1500000,1500000,ExpectedZ*100));
    const auto P=Query->GetObjectField(TEXT("world_position_cm"));
    TestTrue(TEXT("Query applies actual inspection transform"),FVector(P->GetNumberField(TEXT("x")),P->GetNumberField(TEXT("y")),P->GetNumberField(TEXT("z"))).Equals(ExpectedWorld,1e-6));
    TestFalse(TEXT("Outside query rejected"),DecodeGlobalTool(UPlanetCompilerTools::QueryRegionSurface(Id,16000.001,0))->GetBoolField(TEXT("ok")));
    TestFalse(TEXT("Stale query rejected"),DecodeGlobalTool(UPlanetCompilerTools::QueryRegionSurface(TEXT("stale"),0,0))->GetBoolField(TEXT("ok")));
    Actor->bPlayback=true;
    const int32 Revision=Actor->Revision;
    TestFalse(TEXT("Invalid scrub rejected"),DecodeGlobalTool(UPlanetCompilerTools::ScrubRegion(Id,99,TEXT("elevation")))->GetBoolField(TEXT("ok")));
    TestEqual(TEXT("Invalid scrub preserves revision"),Actor->Revision,Revision); TestTrue(TEXT("Invalid scrub preserves playback"),Actor->bPlayback);
    Status=DecodeGlobalTool(UPlanetCompilerTools::ScrubRegion(Id,1,TEXT("drainage")));
    TestTrue(TEXT("Actual ground geometry changed"),Status->GetStringField(TEXT("vertex_hash"))!=Hash);
    TestTrue(TEXT("Actual mesh color mode changed"),Status->GetStringField(TEXT("color_hash"))!=Colors);
    TestEqual(TEXT("Create/update use the same linear conversion"),Ground->GetProcMeshSection(0)->ProcVertexBuffer[0].Color,QueryData->Snapshots[1].GroundColors[1][0].ToFColor(false));
    Actor->ResetHistory(); TestFalse(TEXT("Reset stops playback"),Actor->bPlayback); TestEqual(TEXT("Reset returns first snapshot"),Actor->SnapshotIndex,0);
    Actor->SnapshotIndex=99; FPropertyChangedEvent Changed(FindFProperty<FProperty>(APlanetDiagnosticRegion::StaticClass(),GET_MEMBER_NAME_CHECKED(APlanetDiagnosticRegion,SnapshotIndex))); Actor->PostEditChangeProperty(Changed);
    TestEqual(TEXT("Details clamps recorded snapshot"),Actor->SnapshotIndex,1);
    TestEqual(TEXT("Display preserves selected actor count"),GEditor->GetSelectedActorCount(),Selected);
    if(Viewport) { TestTrue(TEXT("Display preserves camera position"),Viewport->GetViewLocation()==Camera); TestTrue(TEXT("Display preserves camera rotation"),Viewport->GetViewRotation()==CameraRotation); }
    TestEqual(TEXT("Display preserves map dirty state"),World->GetOutermost()->IsDirty(),Dirty);
    TestTrue(TEXT("Explicit focus regression has a live perspective viewport"),Viewport&&Viewport->Viewport&&!Viewport->IsOrtho());
    if(Viewport&&Viewport->Viewport&&!Viewport->IsOrtho())
    {
        // Move the camera away deliberately, then require focus to complete in
        // this call: no latent command, viewport tick or animation is allowed.
        const FVector BeforeFocus=Ground->Bounds.Origin+FVector(5000000,-7000000,8000000);
        Viewport->SetViewLocation(BeforeFocus);
        Viewport->SetViewRotation(FRotator(-35,25,0));
        Actor->FocusRegion();
        TestFalse(TEXT("Explicit focus moves the camera immediately"),Viewport->GetViewLocation().Equals(BeforeFocus,1e-6));
        TestTrue(TEXT("Explicit focus restores an oblique inspection direction"),Viewport->GetViewRotation().Equals(FRotator(-35,-45,0),1e-9));
        TestTrue(TEXT("Explicit focus targets actual transformed ground bounds"),Viewport->GetLookAtLocation().Equals(Ground->Bounds.Origin,1e-6));
        const FVector ToGround=(Ground->Bounds.Origin-Viewport->GetViewLocation()).GetSafeNormal();
        TestTrue(TEXT("Focused camera faces the ground bounds"),FVector::DotProduct(ToGround,Viewport->GetViewRotation().Vector())>1.0-1e-9);
        TestTrue(TEXT("Focused camera remains outside ground bounds"),!Ground->Bounds.GetBox().IsInside(Viewport->GetViewLocation()));
        TArray<AActor*> FocusSelection; GEditor->GetSelectedActors()->GetSelectedObjects(FocusSelection);
        TestTrue(TEXT("Explicit focus preserves selected actor identities"),FocusSelection==SelectedActors);
        TestEqual(TEXT("Explicit focus preserves map dirty state"),World->GetOutermost()->IsDirty(),Dirty);
        RestoreCamera();
        TestTrue(TEXT("Focus regression restores camera position"),Viewport->GetViewLocation()==Camera);
        TestTrue(TEXT("Focus regression restores camera rotation"),Viewport->GetViewRotation()==CameraRotation);
    }
    Actor->bPlayback=true; FPropertyChangedEvent Playing(FindFProperty<FProperty>(APlanetDiagnosticRegion::StaticClass(),GET_MEMBER_NAME_CHECKED(APlanetDiagnosticRegion,bPlayback))); Actor->PostEditChangeProperty(Playing);
    TestFalse(TEXT("Clear hides owned region"),DecodeGlobalTool(UPlanetCompilerTools::ClearRegion(Id))->GetBoolField(TEXT("visible")));
    TestTrue(TEXT("Unrelated actor preserved"),IsValid(Unrelated));
    if(Viewport) TestFalse(TEXT("Clear releases owned realtime override"),Viewport->HasRealtimeOverride(Owner));
    UPlanetCompilerTools::ShowRegion(Job->Id,0,TEXT("elevation")); Actor=OwnedRegion.Get();
    Actor->bPlayback=true; Actor->PostEditChangeProperty(Playing);
    OnWorldCleanup(World,false,false); TestFalse(TEXT("World cleanup releases region ownership"),OwnedRegion.IsValid()); TestFalse(TEXT("World cleanup stops playback"),Actor->bPlayback);
    World->EditorDestroyActor(Actor,false);
    TestEqual(TEXT("Cleanup preserves map dirty state"),World->GetOutermost()->IsDirty(),Dirty);
    return true;
}

namespace
{
class FRegionScheduledPlaybackCommand final : public IAutomationLatentCommand
{
public:
    explicit FRegionScheduledPlaybackCommand(FAutomationTestBase* InTest) : Test(InTest) {}
    virtual bool Update() override
    {
        if (Stage == 0)
        {
            if (!RegionIdle())
            { Test->AddError(TEXT("Scheduled playback requires an idle host with no diagnostic display; user state preserved.")); return true; }
            TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> Data;
            FString Error;
            if (!PrepareRegionRenderData(RegionFixture(),RegionFixtureRequest(),Data,Error))
            { Test->AddError(Error); return true; }
            PreviousJob=CurrentJob;
            Job=MakeShared<FCompilerJob,ESPMode::ThreadSafe>();
            Job->Id=TEXT("native-region-scheduled-playback"); Job->bRegion=true; Job->State=TEXT("completed"); Job->RegionData=Data;
            CurrentJob=Job;
            const FString ShowResponse=UPlanetCompilerTools::ShowRegion(Job->Id,0,TEXT("elevation"));
            const auto Shown=DecodeGlobalTool(ShowResponse);
            Actor=OwnedRegion;
            if (!Shown || !Shown->HasTypedField<EJson::Boolean>(TEXT("ok")) || !Shown->GetBoolField(TEXT("ok")) || !Actor.IsValid())
            { Test->AddError(TEXT("Could not create scheduled regional playback fixture. ShowRegion response: ")+ShowResponse); Restore(); return true; }
            Test->TestEqual(TEXT("Scheduled fixture owns the requested regional job"),Actor->JobId,Job->Id);
            Test->TestTrue(TEXT("Regional editor ticker is registered"),Actor->Status()->GetBoolField(TEXT("editor_ticker_registered")));
            Test->TestFalse(TEXT("Actor ticking is disabled to prevent duplicate playback"),Actor->PrimaryActorTick.bCanEverTick!=0);
            Test->TestFalse(TEXT("No actor tick registration is needed"),Actor->PrimaryActorTick.IsTickFunctionRegistered());
            Actor->PlaybackFramesPerSecond=2.0f;
            Actor->bPlayback=true;
            FPropertyChangedEvent Changed(FindFProperty<FProperty>(APlanetDiagnosticRegion::StaticClass(),GET_MEMBER_NAME_CHECKED(APlanetDiagnosticRegion,bPlayback)));
            Actor->PostEditChangeProperty(Changed);
            InitialRevision=Actor->Revision;
            Started=FPlatformTime::Seconds();
            Stage=1;
            return false;
        }
        if (!Actor.IsValid()) { Test->AddError(TEXT("Scheduled regional fixture disappeared. Region status: ")+UPlanetCompilerTools::GetRegionStatus()); Restore(); return true; }
        const double Now=FPlatformTime::Seconds();
        if (Stage == 1)
        {
            // Never call Tick manually: only the real editor scheduler can
            // change this revision after the Details-style playback toggle.
            if (Actor->Revision <= InitialRevision && Now-Started<4.0) return false;
            Test->TestTrue(TEXT("Real editor scheduling advances regional playback while actor ticks are disabled"),Actor->Revision>InitialRevision);
            if(Actor->Revision<=InitialRevision)
                Test->AddError(TEXT("Regional playback did not advance within four seconds. Status: ")+Json(Actor->Status()));
            Actor->StopPlayback();
            StoppedRevision=Actor->Revision;
            Stopped=Now;
            Stage=2;
            return false;
        }
        if (Now-Stopped<0.5) return false;
        Test->TestEqual(TEXT("Stopped playback stays fixed across real editor ticks"),Actor->Revision,StoppedRevision);
        Restore();
        Test->TestFalse(TEXT("Cleared display releases scheduler owner"),Actor.IsValid());
        return true;
    }
private:
    void Restore()
    {
        if (OwnedRegion==Actor) ClearOwnedRegion();
        if (CurrentJob==Job) CurrentJob=PreviousJob;
    }
    FAutomationTestBase* Test;
    int32 Stage=0,InitialRevision=0,StoppedRevision=0;
    double Started=0,Stopped=0;
    TWeakObjectPtr<APlanetDiagnosticRegion> Actor;
    TSharedPtr<FCompilerJob,ESPMode::ThreadSafe> Job,PreviousJob;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetRegionScheduledPlaybackTest,
    "PlanetCompiler.Region.ScheduledPlayback",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlanetRegionScheduledPlaybackTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRegionScheduledPlaybackCommand(this));
    return true;
}
#endif
