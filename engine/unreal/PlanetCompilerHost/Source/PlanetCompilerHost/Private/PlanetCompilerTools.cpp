#include "PlanetCompilerTools.h"
#include "PlanetGlobalData.h"
#include "PlanetDiagnosticGlobe.h"
#include "PlanetRegionData.h"
#include "PlanetDiagnosticRegion.h"
#include "PlanetTerrainData.h"
#include "Editor.h"
#include "Engine/World.h"
#include "LevelEditorViewport.h"
#include "UObject/Package.h"

#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#include <atomic>
#if PLATFORM_MAC
#include <signal.h>
#endif

namespace
{
constexpr int32 MaxOutputBytes = 8 * 1024 * 1024;
constexpr int32 MaxGlobalOutputBytes = 16 * 1024 * 1024;
constexpr double TimeoutSeconds = 30.0;

struct FCompilerJob
{
    FCriticalSection Mutex;
    bool bGlobal = false;
    bool bRegion = false;
    FRegionCompileRequest RegionRequest;
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> RegionData;
    FGlobalCompileRequest GlobalRequest;
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> RenderData;
    std::atomic<bool> CancelRequested{false};
    FString Id;
    FString Scenario;
    FString Seed;
    int32 Steps = 20;
    int32 Cells = 16;
    double DtMyr = 0.5;
    FString State = TEXT("running");
    FString Error;
    FString Output;
    double Started = FPlatformTime::Seconds();
    double Finished = 0.0;
};

// MCP dispatch is serialized on the game thread. Only job fields cross threads.
TSharedPtr<FCompilerJob, ESPMode::ThreadSafe> CurrentJob;
TFuture<void> Worker;
bool ShuttingDown = false;
TWeakObjectPtr<APlanetDiagnosticGlobe> OwnedGlobe;
TWeakObjectPtr<APlanetDiagnosticRegion> OwnedRegion;
FDelegateHandle WorldCleanupHandle;

void ClearOwnedGlobe()
{
    if (APlanetDiagnosticGlobe* Actor = OwnedGlobe.Get())
    {
        Actor->StopPlayback();
        if (UWorld* World = Actor->GetWorld()) World->EditorDestroyActor(Actor, false);
    }
    OwnedGlobe.Reset();
}

void ClearOwnedRegion()
{
    if (APlanetDiagnosticRegion* Actor = OwnedRegion.Get())
    {
        Actor->StopPlayback();
        if (UWorld* World = Actor->GetWorld()) World->EditorDestroyActor(Actor, false);
    }
    OwnedRegion.Reset();
}

void ClearOwnedDisplays() { ClearOwnedGlobe(); ClearOwnedRegion(); }

void OnWorldCleanup(UWorld* World, bool, bool)
{
    if (APlanetDiagnosticRegion* Actor = OwnedRegion.Get(); Actor && Actor->GetWorld() == World)
    { Actor->StopPlayback(); OwnedRegion.Reset(); }
    if (APlanetDiagnosticGlobe* Actor = OwnedGlobe.Get(); Actor && Actor->GetWorld() == World)
    {
        Actor->StopPlayback();
        OwnedGlobe.Reset();
    }
}

bool ParseGlobeMode(const FString& Text, EPlanetGlobeMode& Mode)
{
    if (Text == TEXT("plate")) Mode = EPlanetGlobeMode::Plate;
    else if (Text == TEXT("age")) Mode = EPlanetGlobeMode::Age;
    else if (Text == TEXT("thickness")) Mode = EPlanetGlobeMode::Thickness;
    else return false;
    return true;
}

bool IsEditorAvailable()
{
    return GEditor && !GEditor->PlayWorld && GEditor->GetEditorWorldContext().World()
        && GEditor->GetEditorWorldContext().World()->WorldType == EWorldType::Editor;
}


FString Json(const TSharedRef<FJsonObject>& Object)
{
    FString Text;
    FJsonSerializer::Serialize(Object, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
    return Text;
}

FString ToolError(const FString& Message)
{
    auto Object = MakeShared<FJsonObject>();
    Object->SetBoolField(TEXT("ok"), false);
    Object->SetStringField(TEXT("error"), Message);
    return Json(Object);
}

TSharedRef<FJsonObject> StatusLocked(const FCompilerJob& Job)
{
    auto Object = MakeShared<FJsonObject>();
    Object->SetBoolField(TEXT("ok"), true);
    Object->SetStringField(TEXT("job_id"), Job.Id);
    Object->SetStringField(TEXT("state"), Job.State);
    Object->SetStringField(TEXT("scenario"), Job.Scenario);
    Object->SetStringField(TEXT("kind"), Job.bRegion ? TEXT("region") : (Job.bGlobal ? TEXT("global") : TEXT("strip")));
    Object->SetBoolField(TEXT("cancellation_requested"), Job.CancelRequested.load());
    Object->SetNumberField(TEXT("elapsed_ms"), 1000.0 * ((Job.Finished > 0.0 ? Job.Finished : FPlatformTime::Seconds()) - Job.Started));
    Object->SetNumberField(TEXT("result_chars"), Job.Output.Len());
    if (!Job.Error.IsEmpty()) Object->SetStringField(TEXT("error"), Job.Error);
    Object->SetStringField(TEXT("scope"), Job.bRegion ? TEXT("Recorded conditioned catchment; separate transient inspection patch, collision disabled.") : Job.bGlobal ? TEXT("Prescribed spherical finite-volume history; diagnostic globe available for the completed job.") : TEXT("Controlled kinematic strip laboratory; no generated planet or scene changes."));
    return Object;
}

void Finish(const TSharedPtr<FCompilerJob, ESPMode::ThreadSafe>& Job,
    const FString& State, const FString& Message, FString Output = FString(),
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> RenderData = nullptr,
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> RegionData = nullptr)
{
    FScopeLock Lock(&Job->Mutex);
    // A cancellation accepted before publication wins over a successful process exit.
    Job->State = Job->CancelRequested.load() ? TEXT("cancelled") : State;
    Job->Error = Message;
    if (Job->State == TEXT("completed"))
    { Job->Output = MoveTemp(Output); Job->RenderData = MoveTemp(RenderData); Job->RegionData = MoveTemp(RegionData); }
    Job->Finished = FPlatformTime::Seconds();
}

bool IsExpectedHistory(const TSharedPtr<FJsonObject>& Document, const FCompilerJob& Job)
{
    if (!Document.IsValid()) return false;
    for (const TCHAR* Field : {TEXT("schema_version"), TEXT("model_version"), TEXT("recipe_id")})
        if (!Document->HasTypedField<EJson::String>(Field)) return false;
    FString Schema, Model, Id;
    if (!Document->TryGetStringField(TEXT("schema_version"), Schema) || Schema != TEXT("planet.history.v1")
        || !Document->TryGetStringField(TEXT("model_version"), Model) || Model != TEXT("material-strips.v1")
        || !Document->TryGetStringField(TEXT("recipe_id"), Id) || Id.Len() != 24 || !Id.StartsWith(TEXT("fnv1a64-"))) return false;
    for (const TCHAR Ch : Id.Mid(8))
        if (!((Ch >= '0' && Ch <= '9') || (Ch >= 'a' && Ch <= 'f'))) return false;
    const TSharedPtr<FJsonObject>* Recipe = nullptr;
    if (!Document->TryGetObjectField(TEXT("recipe"), Recipe) || !Recipe || !Recipe->IsValid()) return false;
    for (const TCHAR* Field : {TEXT("scenario"), TEXT("seed")})
        if (!(*Recipe)->HasTypedField<EJson::String>(Field)) return false;
    for (const TCHAR* Field : {TEXT("steps"), TEXT("cells"), TEXT("dt_myr")})
        if (!(*Recipe)->HasTypedField<EJson::Number>(Field)) return false;
    FString Scenario, Seed;
    double Steps, Cells, Dt;
    if (!(*Recipe)->TryGetStringField(TEXT("scenario"), Scenario) || Scenario != Job.Scenario
        || !(*Recipe)->TryGetStringField(TEXT("seed"), Seed) || Seed != Job.Seed
        || !(*Recipe)->TryGetNumberField(TEXT("steps"), Steps) || Steps != Job.Steps
        || !(*Recipe)->TryGetNumberField(TEXT("cells"), Cells) || Cells != Job.Cells
        || !(*Recipe)->TryGetNumberField(TEXT("dt_myr"), Dt) || Dt != Job.DtMyr) return false;
    const TArray<TSharedPtr<FJsonValue>>* Snapshots = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Parcels = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Events = nullptr;
    if (!Document->TryGetArrayField(TEXT("snapshots"), Snapshots) || Snapshots->Num() != Job.Steps + 1
        || !Document->TryGetArrayField(TEXT("parcels"), Parcels)
        || !Document->TryGetArrayField(TEXT("events"), Events)) return false;
    for (int32 Index = 0; Index < Snapshots->Num(); ++Index)
    {
        const TSharedPtr<FJsonObject>* Snapshot = nullptr;
        if (!(*Snapshots)[Index]->TryGetObject(Snapshot) || !Snapshot || !Snapshot->IsValid()) return false;
        if (!(*Snapshot)->HasTypedField<EJson::Number>(TEXT("time_myr"))
            || !(*Snapshot)->HasTypedField<EJson::Number>(TEXT("elapsed_seconds"))) return false;
        double Time, Seconds;
        const TSharedPtr<FJsonObject>* Ledger = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* States = nullptr;
        if (!(*Snapshot)->TryGetNumberField(TEXT("time_myr"), Time) || !FMath::IsFinite(Time)
            || FMath::Abs(Time - Index * Job.DtMyr) > 1e-9
            || !(*Snapshot)->TryGetNumberField(TEXT("elapsed_seconds"), Seconds) || !FMath::IsFinite(Seconds)
            || !(*Snapshot)->TryGetObjectField(TEXT("ledger"), Ledger) || !Ledger || !Ledger->IsValid()
            || !(*Snapshot)->TryGetArrayField(TEXT("parcels"), States)) return false;
        for (const TCHAR* Field : {TEXT("present_area_m2"), TEXT("present_volume_m3"),
            TEXT("area_residual_m2"), TEXT("volume_residual_m3")})
        {
            double Value;
            if (!(*Ledger)->HasTypedField<EJson::Number>(Field)
                || !(*Ledger)->TryGetNumberField(Field, Value) || !FMath::IsFinite(Value)) return false;
        }
    }
    return true;
}

void CompileWorker(TSharedPtr<FCompilerJob, ESPMode::ThreadSafe> Job,
    const FString Executable, const FString Params, const FString Directory,
    double DeadlineSeconds = TimeoutSeconds)
{
    if (Job->CancelRequested.load()) { Finish(Job, TEXT("cancelled"), TEXT("Cancelled before launch.")); return; }
    void* ReadOut = nullptr;
    void* WriteOut = nullptr;
    void* ReadErr = nullptr;
    void* WriteErr = nullptr;
    if (!FPlatformProcess::CreatePipe(ReadOut, WriteOut) || !FPlatformProcess::CreatePipe(ReadErr, WriteErr))
    {
        FPlatformProcess::ClosePipe(ReadOut, WriteOut);
        FPlatformProcess::ClosePipe(ReadErr, WriteErr);
        Finish(Job, TEXT("failed"), TEXT("Could not create compiler output pipes."));
        return;
    }
    uint32 ProcessId = 0;
    auto Process = FPlatformProcess::CreateProc(*Executable, *Params, false, true, true,
        &ProcessId, 0, *Directory, WriteOut, nullptr, WriteErr);
    if (!Process.IsValid())
    {
        FPlatformProcess::ClosePipe(ReadOut, WriteOut);
        FPlatformProcess::ClosePipe(ReadErr, WriteErr);
        Finish(Job, TEXT("failed"), TEXT("Could not launch Release planet-core. Build the portable compiler first."));
        return;
    }
    // Parent must not retain child write ends. ReadPipeToArray performs one bounded
    // read on this Mac host; ReadPipe can drain forever from a flooding child.
    FPlatformProcess::ClosePipe(nullptr, WriteOut); WriteOut = nullptr;
    FPlatformProcess::ClosePipe(nullptr, WriteErr); WriteErr = nullptr;
    TArray<uint8> OutputBytes;
    TArray<uint8> DiagnosticBytes;
    FString AbortReason;
    FString AbortState = TEXT("failed");
    const auto ReadChunk = [&](void* Pipe, TArray<uint8>& Destination, int32 Limit)
    {
        TArray<uint8> Chunk;
        const bool Read = FPlatformProcess::ReadPipeToArray(Pipe, Chunk);
        if (Chunk.Num() > Limit - Destination.Num()) AbortReason = TEXT("Compiler exceeded the bounded output size.");
        else Destination.Append(Chunk);
        return Read;
    };
    while (true)
    {
        const bool HadOutput = ReadChunk(ReadOut, OutputBytes, (Job->bGlobal || Job->bRegion) ? MaxGlobalOutputBytes : MaxOutputBytes);
        const bool HadDiagnostic = ReadChunk(ReadErr, DiagnosticBytes, 65536);
        if (Job->CancelRequested.load()) { AbortReason = TEXT("Cancellation acknowledged."); AbortState = TEXT("cancelled"); }
        else if (FPlatformTime::Seconds() - Job->Started > DeadlineSeconds) { AbortReason = TEXT("Compiler exceeded its time deadline."); AbortState = TEXT("timed_out"); }
        if (!AbortReason.IsEmpty())
        {
            // UE's Mac TerminateProc sends SIGTERM only. Never wait indefinitely
            // for a stopped or TERM-ignoring compiler during cancel or shutdown.
            FPlatformProcess::TerminateProc(Process, false);
            const double GraceDeadline = FPlatformTime::Seconds() + 0.5;
            while (FPlatformProcess::IsProcRunning(Process) && FPlatformTime::Seconds() < GraceDeadline)
                FPlatformProcess::Sleep(0.01f);
#if PLATFORM_MAC
            if (FPlatformProcess::IsProcRunning(Process)) kill(static_cast<pid_t>(ProcessId), SIGKILL);
#endif
            const double KillDeadline = FPlatformTime::Seconds() + 0.5;
            while (FPlatformProcess::IsProcRunning(Process) && FPlatformTime::Seconds() < KillDeadline)
                FPlatformProcess::Sleep(0.01f);
            break;
        }
        const bool Running = FPlatformProcess::IsProcRunning(Process);
        if (!Running && !HadOutput && !HadDiagnostic) break;
        if (!HadOutput && !HadDiagnostic) FPlatformProcess::Sleep(0.005f);
    }
    int32 ExitCode = -1;
    const bool HasExitCode = !FPlatformProcess::IsProcRunning(Process)
        && FPlatformProcess::GetProcReturnCode(Process, &ExitCode);
    // On Mac CloseProc delegates any still-live child to the engine's reaper.
    FPlatformProcess::CloseProc(Process);
    FPlatformProcess::ClosePipe(ReadOut, WriteOut);
    FPlatformProcess::ClosePipe(ReadErr, WriteErr);
    if (!AbortReason.IsEmpty()) { Finish(Job, AbortState, AbortReason); return; }
    FString Output = OutputBytes.IsEmpty() ? FString() : FString(FUTF8ToTCHAR(
        reinterpret_cast<const ANSICHAR*>(OutputBytes.GetData()), OutputBytes.Num()));
    const FString Diagnostic = DiagnosticBytes.IsEmpty() ? FString() : FString(FUTF8ToTCHAR(
        reinterpret_cast<const ANSICHAR*>(DiagnosticBytes.GetData()), DiagnosticBytes.Num()));
    if (!HasExitCode || ExitCode != 0)
    { Finish(Job, TEXT("failed"), FString::Printf(TEXT("Compiler exit %d: %s"), ExitCode, *Diagnostic.Left(2048))); return; }
    TSharedPtr<FJsonObject> Document;
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> Prepared;
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> PreparedRegion;
    FString ValidationError;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Output), Document)
        || (Job->bRegion ? !PrepareRegionRenderData(Document, Job->RegionRequest, PreparedRegion, ValidationError) : Job->bGlobal ? !PrepareGlobalRenderData(Document, Job->GlobalRequest, Prepared, ValidationError) : !IsExpectedHistory(Document, *Job)))
    { Finish(Job, TEXT("failed"), TEXT("Compiler returned malformed, unsupported, or mismatched history JSON. ") + ValidationError); return; }
    if (FPlatformTime::Seconds() - Job->Started > DeadlineSeconds)
    { Finish(Job, TEXT("timed_out"), TEXT("Compiler result validation exceeded its time deadline.")); return; }
    // Release the parser's default-mode JSON reference counts on this thread
    // before publishing immutable caches to game-thread readers.
    Document.Reset();
    Finish(Job, TEXT("completed"), FString(), MoveTemp(Output), MoveTemp(Prepared), MoveTemp(PreparedRegion));
}
}

bool CapturePlanetRegion(const FString& JobId,int32 Snapshot,TSharedPtr<const FRegionRenderData,ESPMode::ThreadSafe>& Out,FString& Error)
{
    check(IsInGameThread());Out.Reset();const auto Job=CurrentJob;
    if(ShuttingDown||!IsEditorAvailable()||!Job||Job->Id!=JobId){Error=TEXT("Capture requires the current completed regional job in an editor world.");return false;}
    FScopeLock Lock(&Job->Mutex);
    if(!Job->bRegion||Job->State!=TEXT("completed")||!Job->RegionData||!Job->RegionData->Snapshots.IsValidIndex(Snapshot))
    {Error=TEXT("A completed regional cache and valid snapshot are required.");return false;}
    Out=Job->RegionData;return true;
}

FString UPlanetCompilerTools::StartCompile(const FString& Scenario, const FString& Seed, int32 Steps, double DtMyr, int32 Cells)
{
    check(IsInGameThread());
    if (ShuttingDown) return ToolError(TEXT("Compiler host is shutting down."));
    if (Worker.IsValid() && !Worker.IsReady()) return ToolError(TEXT("A compiler job is still active. Read its status or cancel it first."));
    const TArray<FString> Scenarios{TEXT("spreading"), TEXT("subduction"), TEXT("collision"), TEXT("transform"), TEXT("rift")};
    if (!Scenarios.Contains(Scenario)) return ToolError(TEXT("Unknown scenario; use spreading, subduction, collision, transform or rift."));
    if (Seed.Len() < 1 || Seed.Len() > 64) return ToolError(TEXT("Seed requires 1-64 ASCII letters, digits, underscores or hyphens."));
    for (const TCHAR Ch : Seed)
        if (!((Ch >= 'a' && Ch <= 'z') || (Ch >= 'A' && Ch <= 'Z') || (Ch >= '0' && Ch <= '9') || Ch == '_' || Ch == '-'))
            return ToolError(TEXT("Seed requires 1-64 ASCII letters, digits, underscores or hyphens."));
    if (Steps < 1 || Steps > 128 || Cells < 2 || Cells > 64 || !FMath::IsFinite(DtMyr)
        || DtMyr < 0.001 || DtMyr > 5.0 || Steps * DtMyr > 100.0)
        return ToolError(TEXT("Require steps 1-128, cells 2-64, dt_myr 0.001-5, and total duration at most 100 Myr."));
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../..")));
    const FString Executable = FPaths::Combine(Root, TEXT("build/core-release/planet-core"));
    if (!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Executable))
        return ToolError(TEXT("Release planet-core is missing. Build the portable Release preset first."));
    auto Job = MakeShared<FCompilerJob, ESPMode::ThreadSafe>();
    Job->Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    Job->Scenario = Scenario;
    Job->Seed = Seed;
    Job->Steps = Steps;
    Job->Cells = Cells;
    Job->DtMyr = DtMyr;
    ClearOwnedDisplays();
    CurrentJob = Job;
    const FString Params = FString::Printf(TEXT("compile --scenario %s --seed %s --steps %d --dt-myr %.17g --cells %d"),
        *Scenario, *Seed, Steps, DtMyr, Cells);
    // All process creation, output reads and JSON parsing occur on the worker.
    Worker = Async(EAsyncExecution::ThreadPool, [Job, Executable, Params, Root]() { CompileWorker(Job, Executable, Params, Root); });
    FScopeLock Lock(&Job->Mutex);
    return Json(StatusLocked(*Job));
}

FString UPlanetCompilerTools::StartGlobalCompile(const FString& Recipe, const FString& Seed, int32 Subdivisions, int32 Steps, double DtMyr)
{
    check(IsInGameThread());
    if (ShuttingDown) return ToolError(TEXT("Compiler host is shutting down."));
    if (Worker.IsValid() && !Worker.IsReady()) return ToolError(TEXT("A compiler job is still active. Read its status or cancel it first."));
    if (!IsEditorAvailable()) return ToolError(TEXT("Global compilation requires an editor world outside PIE."));
    if (Recipe != TEXT("mixed") && Recipe != TEXT("static") && Recipe != TEXT("rigid"))
        return ToolError(TEXT("Use global recipe mixed, static or rigid."));
    if (Seed.Len() < 1 || Seed.Len() > 64) return ToolError(TEXT("Seed requires 1-64 ASCII letters, digits, underscores or hyphens."));
    for (const TCHAR Ch : Seed)
        if (!((Ch >= 'a' && Ch <= 'z') || (Ch >= 'A' && Ch <= 'Z') || (Ch >= '0' && Ch <= '9') || Ch == '_' || Ch == '-'))
            return ToolError(TEXT("Seed requires 1-64 ASCII letters, digits, underscores or hyphens."));
    if (Subdivisions < 0 || Subdivisions > 2 || Steps < 1 || Steps > 32 || !FMath::IsFinite(DtMyr) || DtMyr < 0.001 || DtMyr > 1.0)
        return ToolError(TEXT("Require subdivisions 0-2, steps 1-32, dt_myr 0.001-1."));
    if (20 * (1 << (2 * Subdivisions)) * (Steps + 1) > 7000)
        return ToolError(TEXT("Global cell count times snapshot count must not exceed 7000."));
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../..")));
    const FString Executable = FPaths::Combine(Root, TEXT("build/core-release/planet-core"));
    if (!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Executable))
        return ToolError(TEXT("Release planet-core is missing. Build the portable Release preset first."));
    auto Job = MakeShared<FCompilerJob, ESPMode::ThreadSafe>();
    Job->Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    Job->bGlobal = true;
    Job->Scenario = Recipe;
    Job->GlobalRequest = {Recipe, Seed, Subdivisions, Steps, DtMyr};
    ClearOwnedDisplays();
    CurrentJob = Job;
    const FString Params = FString::Printf(TEXT("compile-global --recipe %s --seed %s --subdivisions %d --steps %d --dt-myr %.17g"),
        *Recipe, *Seed, Subdivisions, Steps, DtMyr);
    Worker = Async(EAsyncExecution::ThreadPool, [Job, Executable, Params, Root]() { CompileWorker(Job, Executable, Params, Root); });
    FScopeLock Lock(&Job->Mutex);
    return Json(StatusLocked(*Job));
}

FString UPlanetCompilerTools::ShowGlobe(const FString& JobId, int32 SnapshotIndex, const FString& Mode)
{
    check(IsInGameThread());
    if (ShuttingDown || !IsEditorAvailable()) return ToolError(TEXT("Globe display requires an editor world outside PIE."));
    EPlanetGlobeMode ParsedMode;
    if (!ParseGlobeMode(Mode, ParsedMode)) return ToolError(TEXT("Use display mode plate, age or thickness."));
    const auto Job = CurrentJob;
    if (!Job.IsValid() || Job->Id != JobId) return ToolError(TEXT("Unknown or expired job ID."));
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> Data;
    {
        FScopeLock Lock(&Job->Mutex);
        if (!Job->bGlobal || Job->State != TEXT("completed") || !Job->RenderData.IsValid())
            return ToolError(TEXT("A completed global history is required."));
        Data = Job->RenderData;
    }
    if (!Data->Snapshots.IsValidIndex(SnapshotIndex)) return ToolError(TEXT("Snapshot index is outside the recorded history."));
    FString Error;
    if (APlanetDiagnosticGlobe* Existing = OwnedGlobe.Get())
    {
        Existing->StopPlayback();
        if (!Existing->ApplySnapshot(SnapshotIndex, ParsedMode, Error)) return ToolError(Error);
        return Json(Existing->Status());
    }
    UWorld* World = GEditor->GetEditorWorldContext().World();
    const bool DirtyBefore = World->GetOutermost()->IsDirty();
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient | RF_TextExportTransient;
    Params.bTemporaryEditorActor = true;
    Params.bCreateActorPackage = false;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    FVector Location(0.0, 0.0, 3000.0);
    if (GCurrentLevelEditingViewportClient && GEditor->GetLevelViewportClients().Contains(GCurrentLevelEditingViewportClient))
        Location = GCurrentLevelEditingViewportClient->GetViewLocation() + GCurrentLevelEditingViewportClient->GetViewRotation().Vector() * 4000.0;
    APlanetDiagnosticGlobe* Actor = World->SpawnActor<APlanetDiagnosticGlobe>(Location, FRotator::ZeroRotator, Params);
    if (!Actor) return ToolError(TEXT("Could not create the transient diagnostic globe."));
    OwnedGlobe = Actor;
    if (!Actor->Initialize(Data, JobId, FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower), SnapshotIndex, ParsedMode, DirtyBefore, Error))
    { ClearOwnedGlobe(); return ToolError(Error); }
    return Json(Actor->Status());
}

FString UPlanetCompilerTools::ScrubGlobe(const FString& DisplayId, int32 SnapshotIndex, const FString& Mode)
{
    check(IsInGameThread());
    if (ShuttingDown || !IsEditorAvailable()) return ToolError(TEXT("Globe display requires an editor world outside PIE."));
    APlanetDiagnosticGlobe* Actor = OwnedGlobe.Get();
    if (!Actor || Actor->DisplayId != DisplayId) return ToolError(TEXT("Unknown or expired display ID."));
    EPlanetGlobeMode ParsedMode;
    if (!ParseGlobeMode(Mode, ParsedMode)) return ToolError(TEXT("Use display mode plate, age or thickness."));
    FString Error;
    Actor->StopPlayback();
    if (!Actor->ApplySnapshot(SnapshotIndex, ParsedMode, Error)) return ToolError(Error);
    return Json(Actor->Status());
}

FString UPlanetCompilerTools::GetGlobeStatus()
{
    check(IsInGameThread());
    if (GEditor && GEditor->PlayWorld) return ToolError(TEXT("Globe display requires an editor world outside PIE."));
    if (const APlanetDiagnosticGlobe* Actor = OwnedGlobe.Get()) return Json(Actor->Status());
    auto Object = MakeShared<FJsonObject>();
    Object->SetBoolField(TEXT("ok"), true);
    Object->SetBoolField(TEXT("visible"), false);
    return Json(Object);
}

FString UPlanetCompilerTools::ClearGlobe(const FString& DisplayId)
{
    check(IsInGameThread());
    if (!IsEditorAvailable()) return ToolError(TEXT("Globe display requires an editor world outside PIE."));
    const APlanetDiagnosticGlobe* Actor = OwnedGlobe.Get();
    if (!Actor || Actor->DisplayId != DisplayId) return ToolError(TEXT("Unknown or expired display ID."));
    ClearOwnedGlobe();
    return GetGlobeStatus();
}

FString UPlanetCompilerTools::StartRegionCompile(const FString& ParentJobId, int32 ParentSnapshotIndex,
    int32 AnchorCellId, const FString& CaseName, int32 Resolution, double WidthM, int32 Steps, double DtYears)
{
    check(IsInGameThread());
    if (ShuttingDown || !IsEditorAvailable()) return ToolError(TEXT("Regional compilation requires an editor world outside PIE."));
    if (Worker.IsValid() && !Worker.IsReady()) return ToolError(TEXT("A compiler job is still active. Read its status or cancel it first."));
    if (CaseName != TEXT("mountain-coast") && CaseName != TEXT("plane") && CaseName != TEXT("lake-spill") && CaseName != TEXT("closed-basin"))
        return ToolError(TEXT("Use case mountain-coast, plane, lake-spill or closed-basin."));
    if ((Resolution != 16 && Resolution != 32 && Resolution != 64) || Steps < 1 || Steps > 32
        || !FMath::IsFinite(WidthM) || WidthM < 8000 || WidthM > 64000
        || !FMath::IsFinite(DtYears) || DtYears < 0.001 || DtYears > 250
        || (Resolution+1)*(Resolution+1)*(Steps+1)>40000)
        return ToolError(TEXT("Require 16/32/64 quads, width 8000-64000 m, steps 1-32, dt 0.001-250 years and at most 40000 node snapshots."));
    const auto Parent = CurrentJob;
    if (!Parent || Parent->Id != ParentJobId) return ToolError(TEXT("Unknown or expired parent job ID."));
    FRegionCompileRequest Request;
    {
        FScopeLock Lock(&Parent->Mutex);
        if (!Parent->bGlobal || Parent->State != TEXT("completed") || !Parent->RenderData)
            return ToolError(TEXT("A completed global parent history is required."));
        const auto& Data = *Parent->RenderData;
        if (!Data.Snapshots.IsValidIndex(ParentSnapshotIndex) || AnchorCellId < -1)
            return ToolError(TEXT("Parent snapshot or anchor cell is outside the recorded history."));
        const FGlobeSnapshot& Snapshot=Data.Snapshots[ParentSnapshotIndex];
        int32 Cell=AnchorCellId;
        if(Cell==-1)
        {
            Cell=0;
            for(int32 I=1;I<Snapshot.Cells.Num();++I)
                if(Snapshot.Cells[I].ContinentalFraction>Snapshot.Cells[Cell].ContinentalFraction) Cell=I;
        }
        if(!Snapshot.Cells.IsValidIndex(Cell) || !Data.CellCentroidsSource.IsValidIndex(Cell) || !Data.Recipe)
            return ToolError(TEXT("Parent anchor metadata is unavailable or outside the recorded history."));
        // Capture immutable metadata before the latest-result slot expires. No
        // large document parse or parent simulation occurs on the game thread.
        Request.Global=Parent->GlobalRequest;
        Request.ParentJobId=ParentJobId; Request.ParentRecipeId=Data.RecipeId; Request.ParentRecipe=Data.Recipe;
        Request.ParentSnapshot=ParentSnapshotIndex; Request.SourceCell=Cell;
        Request.ParentTimeMyr=Snapshot.TimeMyr; Request.ParentRadiusM=Data.RadiusM;
        Request.Source=Snapshot.Cells[Cell]; Request.SourceDirection=Data.CellCentroidsSource[Cell];
    }
    Request.CaseName=CaseName; Request.Resolution=Resolution; Request.WidthM=WidthM; Request.Steps=Steps; Request.DtYears=DtYears;
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),TEXT("../..")));
    const FString Executable=FPaths::Combine(Root,TEXT("build/core-release/planet-core"));
    if(!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Executable))
        return ToolError(TEXT("Release planet-core is missing. Build the portable Release preset first."));
    auto Job=MakeShared<FCompilerJob,ESPMode::ThreadSafe>();
    Job->Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    Job->bRegion=true; Job->Scenario=CaseName; Job->RegionRequest=Request;
    const FString Params=FString::Printf(TEXT("compile-catchment --case %s --global-recipe %s --seed %s --parent-subdivisions %d --parent-steps %d --parent-dt-myr %.17g --epoch %d --source-cell %d --resolution %d --width-m %.17g --steps %d --dt-years %.17g"),
        *CaseName,*Request.Global.Name,*Request.Global.Seed,Request.Global.Subdivisions,Request.Global.Steps,Request.Global.DtMyr,
        ParentSnapshotIndex,Request.SourceCell,Resolution,WidthM,Steps,DtYears);
    ClearOwnedDisplays(); CurrentJob=Job;
    Worker=Async(EAsyncExecution::ThreadPool,[Job,Executable,Params,Root]() { CompileWorker(Job,Executable,Params,Root); });
    FScopeLock Lock(&Job->Mutex); return Json(StatusLocked(*Job));
}

namespace
{
bool ParseRegionMode(const FString& Name,EPlanetRegionMode& Mode)
{
    if(Name==TEXT("elevation")) Mode=EPlanetRegionMode::Elevation;
    else if(Name==TEXT("drainage")) Mode=EPlanetRegionMode::Drainage;
    else if(Name==TEXT("sediment")) Mode=EPlanetRegionMode::Sediment;
    else return false;
    return true;
}
}

FString UPlanetCompilerTools::ShowRegion(const FString& JobId,int32 SnapshotIndex,const FString& Mode)
{
    check(IsInGameThread());
    if(ShuttingDown||!IsEditorAvailable()) return ToolError(TEXT("Regional display requires an editor world outside PIE."));
    EPlanetRegionMode Parsed;
    if(!ParseRegionMode(Mode,Parsed)) return ToolError(TEXT("Use display mode elevation, drainage or sediment."));
    const auto Job=CurrentJob;
    if(!Job||Job->Id!=JobId) return ToolError(TEXT("Unknown or expired job ID."));
    TSharedPtr<const FRegionRenderData,ESPMode::ThreadSafe> Data;
    {
        FScopeLock Lock(&Job->Mutex);
        if(!Job->bRegion||Job->State!=TEXT("completed")||!Job->RegionData) return ToolError(TEXT("A completed regional history is required."));
        Data=Job->RegionData;
    }
    if(!Data->Snapshots.IsValidIndex(SnapshotIndex)) return ToolError(TEXT("Snapshot index is outside the recorded history."));
    FString Error;
    if(APlanetDiagnosticRegion* Actor=OwnedRegion.Get())
    {
        Actor->StopPlayback();
        if(!Actor->ApplySnapshot(SnapshotIndex,Parsed,Error)) return ToolError(Error);
        return Json(Actor->Status());
    }
    UWorld* World=GEditor->GetEditorWorldContext().World(); const bool DirtyBefore=World->GetOutermost()->IsDirty();
    FActorSpawnParameters Params; Params.ObjectFlags=RF_Transient|RF_TextExportTransient;
    Params.bTemporaryEditorActor=true; Params.bCreateActorPackage=false; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // A separate inspection datum keeps the metric patch clear of the starter
    // scene and its atmosphere. Following camera pitch placed it underground.
    // This translation is disclosed in status; source elevations stay unchanged.
    const FVector Location(0,0,10000000.0);
    APlanetDiagnosticRegion* Actor=World->SpawnActor<APlanetDiagnosticRegion>(Location,FRotator::ZeroRotator,Params);
    if(!Actor) return ToolError(TEXT("Could not create the transient regional inspection patch."));
    OwnedRegion=Actor;
    if(!Actor->Initialize(Data,JobId,FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower),SnapshotIndex,Parsed,DirtyBefore,Error))
    { ClearOwnedRegion(); return ToolError(Error); }
    return Json(Actor->Status());
}

FString UPlanetCompilerTools::ScrubRegion(const FString& DisplayId,int32 SnapshotIndex,const FString& Mode)
{
    check(IsInGameThread());
    if(ShuttingDown||!IsEditorAvailable()) return ToolError(TEXT("Regional display requires an editor world outside PIE."));
    APlanetDiagnosticRegion* Actor=OwnedRegion.Get();
    if(!Actor||Actor->DisplayId!=DisplayId) return ToolError(TEXT("Unknown or expired display ID."));
    EPlanetRegionMode Parsed;
    if(!ParseRegionMode(Mode,Parsed)) return ToolError(TEXT("Use display mode elevation, drainage or sediment."));
    if(SnapshotIndex<0||SnapshotIndex>=Actor->SnapshotCount) return ToolError(TEXT("Snapshot index is outside the recorded history."));
    Actor->StopPlayback(); FString Error;
    if(!Actor->ApplySnapshot(SnapshotIndex,Parsed,Error)) return ToolError(Error);
    return Json(Actor->Status());
}

FString UPlanetCompilerTools::GetRegionStatus()
{
    check(IsInGameThread());
    if(GEditor&&GEditor->PlayWorld) return ToolError(TEXT("Regional display requires an editor world outside PIE."));
    if(const APlanetDiagnosticRegion* Actor=OwnedRegion.Get()) return Json(Actor->Status());
    auto O=MakeShared<FJsonObject>(); O->SetBoolField(TEXT("ok"),true); O->SetBoolField(TEXT("visible"),false); return Json(O);
}

FString UPlanetCompilerTools::QueryRegionSurface(const FString& DisplayId,double EastM,double NorthM)
{
    check(IsInGameThread());
    if(ShuttingDown||!IsEditorAvailable()) return ToolError(TEXT("Regional query requires an editor world outside PIE."));
    const APlanetDiagnosticRegion* Actor=OwnedRegion.Get();
    if(!Actor||Actor->DisplayId!=DisplayId) return ToolError(TEXT("Unknown or expired display ID."));
    FString Error; auto Result=Actor->Query(EastM,NorthM,Error);
    return Result?Json(Result.ToSharedRef()):ToolError(Error);
}

FString UPlanetCompilerTools::ClearRegion(const FString& DisplayId)
{
    check(IsInGameThread());
    if(!IsEditorAvailable()) return ToolError(TEXT("Regional display requires an editor world outside PIE."));
    const APlanetDiagnosticRegion* Actor=OwnedRegion.Get();
    if(!Actor||Actor->DisplayId!=DisplayId) return ToolError(TEXT("Unknown or expired display ID."));
    ClearOwnedRegion(); return GetRegionStatus();
}

void UPlanetCompilerTools::InitializeHost()
{
    ShuttingDown = false;
    if (!WorldCleanupHandle.IsValid()) WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddStatic(&OnWorldCleanup);
}

FString UPlanetCompilerTools::GetCompileStatus(const FString& JobId)
{
    check(IsInGameThread());
    const auto Job = CurrentJob;
    if (!Job.IsValid() || Job->Id != JobId) return ToolError(TEXT("Unknown or expired job ID."));
    FScopeLock Lock(&Job->Mutex);
    return Json(StatusLocked(*Job));
}

FString UPlanetCompilerTools::GetCompileResult(const FString& JobId, int32 Offset, int32 MaxChars)
{
    check(IsInGameThread());
    if (Offset < 0 || MaxChars < 1 || MaxChars > 32768) return ToolError(TEXT("Require nonnegative offset and page size 1-32768."));
    const auto Job = CurrentJob;
    if (!Job.IsValid() || Job->Id != JobId) return ToolError(TEXT("Unknown or expired job ID."));
    FScopeLock Lock(&Job->Mutex);
    if (Job->State != TEXT("completed")) return ToolError(TEXT("Result is available only for a completed job. Read status for details."));
    if (Offset > Job->Output.Len()) return ToolError(TEXT("Offset is past the result length."));
    auto Object = StatusLocked(*Job);
    const int32 Count = FMath::Min(MaxChars, Job->Output.Len() - Offset);
    Object->SetNumberField(TEXT("offset"), Offset);
    Object->SetNumberField(TEXT("next_offset"), Offset + Count);
    Object->SetBoolField(TEXT("done"), Offset + Count == Job->Output.Len());
    Object->SetStringField(TEXT("data"), Job->Output.Mid(Offset, Count));
    return Json(Object);
}

FString UPlanetCompilerTools::CancelCompile(const FString& JobId)
{
    check(IsInGameThread());
    const auto Job = CurrentJob;
    if (!Job.IsValid() || Job->Id != JobId) return ToolError(TEXT("Unknown or expired job ID."));
    FScopeLock Lock(&Job->Mutex);
    if (Job->State == TEXT("running")) Job->CancelRequested.store(true);
    return Json(StatusLocked(*Job));
}

void UPlanetCompilerTools::ShutdownJobs()
{
    ShuttingDown = true;
    ClearOwnedDisplays();
    FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
    WorldCleanupHandle.Reset();
    if (CurrentJob.IsValid()) CurrentJob->CancelRequested.store(true);
    if (Worker.IsValid()) Worker.Wait();
    CurrentJob.Reset();
}

#include "PlanetCompilerToolsTests.inc"
#include "ContractTypesTests.inc"

#include "PlanetGlobalTests.inc"

#include "PlanetRegionTests.inc"
