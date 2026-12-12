#include "PlanetTerrainTools.h"
#include "PlanetTerrainData.h"
#include "PlanetTerrainView.h"
#include "PlanetDiagnosticTerrain.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "Engine/World.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/Package.h"
#include "PhysicsEngine/BodySetup.h"
#include "Async/TaskGraphInterfaces.h"
#if PLATFORM_MAC
#include <signal.h>
#endif

namespace TerrainTools
{
struct FJob
{
    FCriticalSection Mutex;
    FTerrainRequest Request;
    FString Id,State=TEXT("running"),Error,Output,ViewTransfer,PlanId;
    TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe> Catalog;
    bool bCatalogOnly=false;
    std::atomic<bool> Cancel{false};
    TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Prepared;
    double Started=FPlatformTime::Seconds(),Finished=0;
};
TSharedPtr<FJob,ESPMode::ThreadSafe> Current;
TFuture<void> Worker;
TWeakObjectPtr<APlanetDiagnosticTerrain> Owned;
// The outer is the transient package, never an actor/world. This strong reference
// survives Clear and world cleanup until the engine's game-thread completion.
TStrongObjectPtr<UPlanetTerrainCook> PendingCook;
FString CookJobId;
FDelegateHandle CleanupHandle;
bool ShuttingDown=false;
bool TrackingOwnsPipeline();
void StopTracking(const FString& Reason);
void TickTracking();
void ShutdownTracking();
struct FCompletedViewResult
{
    FString JobId,PlanId,Transfer,Output,SourceId,RevisionId;
    double ElapsedMs=0;
};
FCompletedViewResult LastCompletedView;
FString Json(const TSharedRef<FJsonObject>& O){FString T;FJsonSerializer::Serialize(O,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&T));return T;}
FString Fail(const FString& Error){auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),false);O->SetStringField(TEXT("error"),Error);return Json(O);}
bool Editor(){return !ShuttingDown&&GEditor&&!GEditor->PlayWorld&&GEditor->GetEditorWorldContext().World()&&GEditor->GetEditorWorldContext().World()->WorldType==EWorldType::Editor;}
bool Cooking(){return PendingCook.IsValid()&&!PendingCook->IsComplete();}
void Reap(){if(PendingCook.IsValid()&&PendingCook->IsComplete()){PendingCook.Reset();CookJobId.Reset();}}
bool Mode(const FString& S,EPlanetTerrainMode& M){if(S==TEXT("elevation"))M=EPlanetTerrainMode::Elevation;else if(S==TEXT("detail"))M=EPlanetTerrainMode::Detail;else if(S==TEXT("error"))M=EPlanetTerrainMode::Error;else return false;return true;}
TSharedRef<FJsonObject> Status(const FJob& J)
{
    auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("job_id"),J.Id);O->SetStringField(TEXT("state"),J.State);O->SetStringField(TEXT("error"),J.Error);O->SetBoolField(TEXT("cancellation_requested"),J.Cancel.load());O->SetNumberField(TEXT("elapsed_ms"),1000*((J.Finished?J.Finished:FPlatformTime::Seconds())-J.Started));
    O->SetNumberField(TEXT("result_chars"),J.Output.Len());O->SetStringField(TEXT("region_job_id"),J.Request.RegionJobId);O->SetNumberField(TEXT("snapshot_index"),J.Request.Snapshot);O->SetBoolField(TEXT("cook_active"),Cooking());
    O->SetStringField(TEXT("view_transfer"),J.ViewTransfer);O->SetStringField(TEXT("plan_id"),J.PlanId);O->SetBoolField(TEXT("catalog_only"),J.bCatalogOnly);
    if(J.Prepared){O->SetStringField(TEXT("revision_id"),J.Prepared->RevisionId);O->SetStringField(TEXT("source_id"),J.Prepared->SourceId);}return O;
}
void Finish(const TSharedPtr<FJob,ESPMode::ThreadSafe>& J,const FString& State,const FString& Error,FString Output={},TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data=nullptr)
{FScopeLock Lock(&J->Mutex);J->State=J->Cancel.load()?TEXT("cancelled"):State;J->Error=Error;J->Finished=FPlatformTime::Seconds();if(J->State==TEXT("completed")){J->Output=MoveTemp(Output);J->Prepared=MoveTemp(Data);}}

void RunWorker(TSharedPtr<FJob,ESPMode::ThreadSafe> J,FString Root,FString Executable,double DeadlineSeconds=30,const FString FixtureArguments={})
{
    const FString Directory=FPaths::Combine(Root,TEXT("unreal/PlanetCompilerHost/Saved/PlanetTerrainSources"));
    const FString Input=FPaths::Combine(Directory,J->Id+TEXT(".txt"));
    struct FDeleteInput{FString Path;~FDeleteInput(){FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*Path);}} DeleteInput{Input};
    const FString ViewInput=FPaths::Combine(Directory,J->Id+TEXT(".view.txt"));FDeleteInput DeleteView{ViewInput};
    auto& Files=FPlatformFileManager::Get().GetPlatformFile();const FString Source=TerrainSourceText(J->Request);
    if(J->Cancel.load()){Finish(J,TEXT("cancelled"),TEXT("Cancelled before launch."));return;}
    if(Source.Len()>512*1024||!Files.CreateDirectoryTree(*Directory)||!FFileHelper::SaveStringToFile(Source,*Input,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {Finish(J,TEXT("failed"),TEXT("Could not write the bounded source transfer."));return;}
    if(!J->ViewTransfer.IsEmpty()&&(J->ViewTransfer.Len()>65536||!FFileHelper::SaveStringToFile(J->ViewTransfer,*ViewInput,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)))
    {Finish(J,TEXT("failed"),TEXT("Could not write the bounded view transfer."));return;}
    const auto& R=J->Request;FString Args=FixtureArguments;
    if(Args.IsEmpty())Args=J->ViewTransfer.IsEmpty()?FString::Printf(TEXT("compile-terrain --source \"%s\" --selection %s --max-error-m %.17g --pin-east-m %.17g --pin-north-m %.17g --pin-radius-m %.17g"),*Input,*R.Selection,R.MaxErrorM,R.PinEastM,R.PinNorthM,R.PinRadiusM):FString::Printf(TEXT("compile-terrain-view --source \"%s\" --view \"%s\""),*Input,*ViewInput);
    void *ReadOut=nullptr,*WriteOut=nullptr,*ReadErr=nullptr,*WriteErr=nullptr;
    if(!FPlatformProcess::CreatePipe(ReadOut,WriteOut)||!FPlatformProcess::CreatePipe(ReadErr,WriteErr))
    {FPlatformProcess::ClosePipe(ReadOut,WriteOut);FPlatformProcess::ClosePipe(ReadErr,WriteErr);Finish(J,TEXT("failed"),TEXT("Could not create terrain worker pipes."));return;}
    uint32 Pid=0;auto Process=FPlatformProcess::CreateProc(*Executable,*Args,false,true,true,&Pid,0,*Root,WriteOut,nullptr,WriteErr);
    if(!Process.IsValid()){FPlatformProcess::ClosePipe(ReadOut,WriteOut);FPlatformProcess::ClosePipe(ReadErr,WriteErr);Finish(J,TEXT("failed"),TEXT("Could not launch the fixed Release compiler."));return;}
    FPlatformProcess::ClosePipe(nullptr,WriteOut);WriteOut=nullptr;FPlatformProcess::ClosePipe(nullptr,WriteErr);WriteErr=nullptr;
    TArray<uint8> Bytes,Diagnostics;FString Abort,State=TEXT("failed");
    const auto Read=[&](void* Pipe,TArray<uint8>& Dest,int32 Limit){TArray<uint8> Chunk;bool Had=FPlatformProcess::ReadPipeToArray(Pipe,Chunk);if(Chunk.Num()>Limit-Dest.Num())Abort=TEXT("Terrain worker exceeded its output bound.");else Dest.Append(Chunk);return Had;};
    while(true)
    {
        const bool A=Read(ReadOut,Bytes,8*1024*1024),B=Read(ReadErr,Diagnostics,65536);
        if(J->Cancel.load()){Abort=TEXT("Cancellation acknowledged.");State=TEXT("cancelled");}
        else if(FPlatformTime::Seconds()-J->Started>DeadlineSeconds){Abort=TEXT("Terrain preparation exceeded its 30-second deadline.");State=TEXT("timed_out");}
        if(!Abort.IsEmpty())
        {
            FPlatformProcess::TerminateProc(Process,false);const double Grace=FPlatformTime::Seconds()+.5;while(FPlatformProcess::IsProcRunning(Process)&&FPlatformTime::Seconds()<Grace)FPlatformProcess::Sleep(.01f);
#if PLATFORM_MAC
            if(FPlatformProcess::IsProcRunning(Process))kill(static_cast<pid_t>(Pid),SIGKILL);
#endif
            const double End=FPlatformTime::Seconds()+.5;while(FPlatformProcess::IsProcRunning(Process)&&FPlatformTime::Seconds()<End)FPlatformProcess::Sleep(.01f);break;
        }
        if(!FPlatformProcess::IsProcRunning(Process)&&!A&&!B)break;if(!A&&!B)FPlatformProcess::Sleep(.005f);
    }
    int32 ExitCode=-1;const bool Exited=!FPlatformProcess::IsProcRunning(Process)&&FPlatformProcess::GetProcReturnCode(Process,&ExitCode);
    FPlatformProcess::CloseProc(Process);FPlatformProcess::ClosePipe(ReadOut,WriteOut);FPlatformProcess::ClosePipe(ReadErr,WriteErr);
    if(!Abort.IsEmpty()){Finish(J,State,Abort);return;}
    FString Output=Bytes.IsEmpty()?FString():FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()),Bytes.Num()));
    FString Diagnostic=Diagnostics.IsEmpty()?FString():FString(FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Diagnostics.GetData()),Diagnostics.Num()));
    if(!Exited||ExitCode!=0){Finish(J,TEXT("failed"),FString::Printf(TEXT("Compiler exit %d: %s"),ExitCode,*Diagnostic.Left(2048)));return;}
    TSharedPtr<FJsonObject> Document;TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Prepared;FString Error;
    const bool Valid=Output.EndsWith(TEXT("\n"))&&(J->ViewTransfer.IsEmpty()?
        (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Output),Document)&&PrepareTerrain(Document,R,Prepared,Error,&J->Cancel,J->Started+DeadlineSeconds)):
        (J->Catalog&&ValidateTerrainViewOutput(Output,J->ViewTransfer,R,*J->Catalog,Prepared,Error,&J->Cancel,J->Started+DeadlineSeconds)));
    if(!Valid)
    {Finish(J,FPlatformTime::Seconds()>J->Started+DeadlineSeconds?TEXT("timed_out"):TEXT("failed"),TEXT("Terrain output validation failed. ")+Error);return;}
    Document.Reset();Finish(J,TEXT("completed"),{},MoveTemp(Output),MoveTemp(Prepared));
}
void CleanupWorld(UWorld* World,bool,bool)
{
    if(auto* A=Owned.Get();A&&A->GetWorld()==World){StopTracking(TEXT("world_cleanup"));A->CancelPending();if(PendingCook.IsValid())PendingCook->Cancel();Owned.Reset();}
}
APlanetDiagnosticTerrain* Display(const FString& Id){auto* A=Owned.Get();return A&&A->DisplayId==Id?A:nullptr;}
FString Page(const FString& Text,int32 Offset,int32 MaxChars,TSharedRef<FJsonObject> O)
{
    if(Offset<0||MaxChars<1||MaxChars>32768||Offset>Text.Len())return Fail(TEXT("Require a valid nonnegative offset and page size 1-32768."));
    const int32 Count=FMath::Min(MaxChars,Text.Len()-Offset);O->SetBoolField(TEXT("ok"),true);O->SetNumberField(TEXT("offset"),Offset);O->SetNumberField(TEXT("next_offset"),Offset+Count);O->SetNumberField(TEXT("result_chars"),Text.Len());O->SetBoolField(TEXT("done"),Offset+Count==Text.Len());O->SetStringField(TEXT("data"),Text.Mid(Offset,Count));return Json(O);
}
}

#include "PlanetTerrainTracking.inc"

FString UPlanetTerrainTools::StartTerrainBuild(const FString& RegionJobId,int32 SnapshotIndex,const FString& Selection,double MaxErrorM,double PinEastM,double PinNorthM,double PinRadiusM)
{
    using namespace TerrainTools;check(IsInGameThread());Reap();if(TrackingOwnsPipeline())return Fail(TEXT("Terrain tracking owns the pipeline; stop following before a manual build."));if(!Editor())return Fail(TEXT("Terrain preparation requires an editor world outside PIE."));
    if((Worker.IsValid()&&!Worker.IsReady())||Cooking())return Fail(TEXT("One terrain preparation or collision cook is already active."));
    if(!TArray<FString>{TEXT("coarse"),TEXT("mixed"),TEXT("finest"),TEXT("error")}.Contains(Selection)||!FMath::IsFinite(MaxErrorM)||MaxErrorM<0||MaxErrorM>40000||!FMath::IsFinite(PinEastM)||!FMath::IsFinite(PinNorthM)||!FMath::IsFinite(PinRadiusM)||PinRadiusM<0)
    return Fail(TEXT("Invalid bounded terrain selection request."));
    FTerrainRequest R;R.RegionJobId=RegionJobId;R.Snapshot=SnapshotIndex;R.Selection=Selection;R.MaxErrorM=MaxErrorM;R.PinEastM=PinEastM;R.PinNorthM=PinNorthM;R.PinRadiusM=PinRadiusM;FString Error;
    if(!CapturePlanetRegion(RegionJobId,SnapshotIndex,R.Region,Error))return Fail(Error);
    if(FMath::Abs(PinEastM)>R.Region->Request.WidthM*.5||FMath::Abs(PinNorthM)>R.Region->Request.WidthM*.5||PinRadiusM>R.Region->Request.WidthM)return Fail(TEXT("Pin disk exceeds the source request bounds."));
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),TEXT("../.."))),Executable=FPaths::Combine(Root,TEXT("build/core-release/planet-core"));
    if(!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Executable))return Fail(TEXT("Build the fixed Release compiler first."));
    auto J=MakeShared<FJob,ESPMode::ThreadSafe>();J->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);J->Request=R;Current=J;
    Worker=Async(EAsyncExecution::ThreadPool,[J,Root,Executable](){RunWorker(J,Root,Executable);});FScopeLock Lock(&J->Mutex);return Json(Status(*J));
}
FString UPlanetTerrainTools::GetTerrainBuildStatus(const FString& JobId)
{using namespace TerrainTools;check(IsInGameThread());Reap();const auto J=Current;if(!J||J->Id!=JobId){if(!LastCompletedView.JobId.IsEmpty()&&LastCompletedView.JobId==JobId)return Json(CompletedViewStatus());return Fail(TEXT("Unknown or expired terrain job ID."));}FScopeLock Lock(&J->Mutex);return Json(Status(*J));}
FString UPlanetTerrainTools::GetTerrainBuildResult(const FString& JobId,int32 Offset,int32 MaxChars)
{using namespace TerrainTools;check(IsInGameThread());const auto J=Current;if(!J||J->Id!=JobId){if(!LastCompletedView.JobId.IsEmpty()&&LastCompletedView.JobId==JobId)return Page(LastCompletedView.Output,Offset,MaxChars,CompletedViewStatus());return Fail(TEXT("Unknown or expired terrain job ID."));}FScopeLock Lock(&J->Mutex);if(J->State!=TEXT("completed"))return Fail(TEXT("Only a completed terrain job exposes output."));return Page(J->Output,Offset,MaxChars,Status(*J));}
FString UPlanetTerrainTools::CancelTerrainBuild(const FString& JobId)
{
    using namespace TerrainTools;check(IsInGameThread());const auto J=Current;if(!J||J->Id!=JobId)return Fail(TEXT("Unknown or expired terrain job ID."));
    if(TrackingOwnsPipeline())StopTracking(TEXT("build_cancelled"));
    if(Cooking()&&CookJobId==JobId){PendingCook->Cancel();if(auto* A=Owned.Get())A->CancelPending();}
    FScopeLock Lock(&J->Mutex);if(J->State==TEXT("running"))J->Cancel.store(true);return Json(Status(*J));
}
FString UPlanetTerrainTools::ShowTerrain(const FString& JobId,const FString& ModeString)
{
    using namespace TerrainTools;check(IsInGameThread());Reap();if(TrackingOwnsPipeline())return Fail(TEXT("Terrain tracking owns the pipeline; stop following before a manual replacement."));if(!Editor())return Fail(TEXT("Terrain display requires an editor world outside PIE."));EPlanetTerrainMode M;if(!Mode(ModeString,M))return Fail(TEXT("Use elevation, detail or error mode."));
    if(Cooking()||(Worker.IsValid()&&!Worker.IsReady()))return Fail(TEXT("A terrain preparation or cook is active; previous surface retained."));
    const auto J=Current;if(!J||J->Id!=JobId)return Fail(TEXT("Unknown or expired terrain job ID."));TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data;
    {FScopeLock Lock(&J->Mutex);if(J->State!=TEXT("completed")||!J->Prepared)return Fail(TEXT("A completed terrain build is required."));Data=J->Prepared;}
    FString Error;auto* A=Owned.Get();if(A&&A->RevisionId==Data->RevisionId){if(!A->ChangeMode(M,Error))return Fail(Error);return Json(A->Status());}
    if(A&&!A->SupportedTransform())return Fail(TEXT("Restore the declared terrain transform before replacement."));
    if(!A){auto* World=GEditor->GetEditorWorldContext().World();const bool Dirty=World->GetOutermost()->IsDirty();FActorSpawnParameters P;P.ObjectFlags=RF_Transient|RF_TextExportTransient;P.bTemporaryEditorActor=true;P.bCreateActorPackage=false;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        A=World->SpawnActor<APlanetDiagnosticTerrain>(FVector(0,0,10000000),FRotator::ZeroRotator,P);if(!A)return Fail(TEXT("Could not create the transient terrain actor."));Owned=A;if(!A->Initialize(FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower),Dirty,Error)){World->EditorDestroyActor(A,false);Owned.Reset();return Fail(Error);}}
    const uint64 Generation=A->BeginRequest(JobId,M);PendingCook.Reset(NewObject<UPlanetTerrainCook>(GetTransientPackage(),NAME_None,RF_Transient));CookJobId=JobId;PendingCook->Start(Data,A,Generation);return Json(A->Status());
}
FString UPlanetTerrainTools::GetTerrainStatus(const FString& DisplayId)
{using namespace TerrainTools;check(IsInGameThread());Reap();if(!Editor())return Fail(TEXT("Terrain inspection requires an editor world outside PIE."));const auto* A=Display(DisplayId);return A?Json(A->Status()):Fail(TEXT("Unknown or expired terrain display ID."));}
FString UPlanetTerrainTools::QueryTerrainSurface(const FString& DisplayId,double EastM,double NorthM)
{using namespace TerrainTools;check(IsInGameThread());if(!Editor())return Fail(TEXT("Terrain inspection requires an editor world outside PIE."));const auto* A=Display(DisplayId);if(!A)return Fail(TEXT("Unknown or expired terrain display ID."));FString Error;auto O=A->Query(EastM,NorthM,Error);return O?Json(O.ToSharedRef()):Fail(Error);}
FString UPlanetTerrainTools::TraceTerrainSurface(const FString& DisplayId,double EastM,double NorthM)
{using namespace TerrainTools;check(IsInGameThread());if(!Editor())return Fail(TEXT("Terrain inspection requires an editor world outside PIE."));const auto* A=Display(DisplayId);if(!A)return Fail(TEXT("Unknown or expired terrain display ID."));FString Error;auto O=A->Trace(EastM,NorthM,Error);return O?Json(O.ToSharedRef()):Fail(Error);}
FString UPlanetTerrainTools::ProbeTerrainSurfaces(const FString& DisplayId,const FString& PointsJson)
{
    using namespace TerrainTools;check(IsInGameThread());if(!Editor())return Fail(TEXT("Terrain inspection requires an editor world outside PIE."));const auto* Actor=Display(DisplayId);if(!Actor)return Fail(TEXT("Unknown or expired terrain display ID."));
    if(PointsJson.Len()>32768)return Fail(TEXT("Probe input exceeds 32768 characters."));TArray<TSharedPtr<FJsonValue>> Points;if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PointsJson),Points)||Points.Num()<1||Points.Num()>256)return Fail(TEXT("Provide 1-256 coordinate pairs."));
    TArray<FVector2D> Coordinates;for(const auto& P:Points){const TArray<TSharedPtr<FJsonValue>>* Pair=nullptr;double X,Y;if(!P->TryGetArray(Pair)||!Pair||Pair->Num()!=2||(*Pair)[0]->Type!=EJson::Number||(*Pair)[1]->Type!=EJson::Number||!(*Pair)[0]->TryGetNumber(X)||!(*Pair)[1]->TryGetNumber(Y)||!FMath::IsFinite(X)||!FMath::IsFinite(Y))return Fail(TEXT("Every probe must contain two finite numbers."));Coordinates.Add(FVector2D(X,Y));}
    const double Began=FPlatformTime::Seconds();TArray<TSharedPtr<FJsonValue>> Probes;FString Error;
    for(const auto& P:Coordinates){auto Q=Actor->Query(P.X,P.Y,Error);if(!Q)return Fail(Error);auto T=Actor->Trace(P.X,P.Y,Error);if(!T)return Fail(Error);auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("east_m"),P.X);O->SetNumberField(TEXT("north_m"),P.Y);O->SetObjectField(TEXT("query"),Q);O->SetObjectField(TEXT("trace"),T);Probes.Add(MakeShared<FJsonValueObject>(O));}
    auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("revision_id"),Actor->RevisionId);O->SetStringField(TEXT("collision_revision_id"),Actor->CollisionRevisionId);O->SetNumberField(TEXT("elapsed_ms"),(FPlatformTime::Seconds()-Began)*1000);O->SetArrayField(TEXT("probes"),Probes);return Json(O);
}
FString UPlanetTerrainTools::GetTerrainMesh(const FString& DisplayId,int32 Offset,int32 MaxChars)
{
    using namespace TerrainTools;check(IsInGameThread());if(!Editor())return Fail(TEXT("Terrain inspection requires an editor world outside PIE."));const auto* A=Display(DisplayId);if(!A)return Fail(TEXT("Unknown or expired terrain display ID."));FString Error;auto D=A->MeshDocument(Error);if(!D)return Fail(Error);auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("revision_id"),A->RevisionId);O->SetStringField(TEXT("collision_revision_id"),A->CollisionRevisionId);return Page(Json(D.ToSharedRef()),Offset,MaxChars,O);
}
FString UPlanetTerrainTools::ClearTerrain(const FString& DisplayId)
{
    using namespace TerrainTools;check(IsInGameThread());if(!Editor())return Fail(TEXT("Terrain cleanup requires an editor world outside PIE."));auto* A=Display(DisplayId);if(!A)return Fail(TEXT("Unknown or expired terrain display ID."));StopTracking(TEXT("cleared"));A->CancelPending();if(PendingCook.IsValid())PendingCook->Cancel();A->GetWorld()->EditorDestroyActor(A,false);Owned.Reset();auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetBoolField(TEXT("visible"),false);O->SetBoolField(TEXT("cook_active"),Cooking());return Json(O);
}
void UPlanetTerrainTools::InitializeHost(){using namespace TerrainTools;ShuttingDown=false;if(!CleanupHandle.IsValid())CleanupHandle=FWorldDelegates::OnWorldCleanup.AddStatic(&CleanupWorld);}
void UPlanetTerrainTools::ShutdownJobs()
{
    using namespace TerrainTools;check(IsInGameThread());ShutdownTracking();ShuttingDown=true;if(auto* A=Owned.Get()){A->CancelPending();if(A->GetWorld())A->GetWorld()->EditorDestroyActor(A,false);}Owned.Reset();
    FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);CleanupHandle.Reset();if(Current)Current->Cancel.store(true);if(Worker.IsValid())Worker.Wait();Current.Reset();
    if(PendingCook.IsValid())PendingCook->Cancel();
    // Native cooking has no hard preemption. Only shutdown drains its completion;
    // ordinary MCP calls never wait or pump the game-thread task graph.
    while(Cooking()){FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);if(Cooking())FPlatformProcess::Sleep(.001f);}
    Reap();LastCompletedView={};
}

#include "PlanetTerrainTests.inc"
#include "PlanetTerrainTrackingTests.inc"
