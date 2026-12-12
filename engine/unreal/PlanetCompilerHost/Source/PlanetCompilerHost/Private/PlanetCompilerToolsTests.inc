// Include at the END of PlanetCompilerTools.cpp so these tests exercise its
// actual private worker and result validator. No test hook is MCP-callable.
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_MAC

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

namespace
{
struct FCompilerFixtureCase
{
    const TCHAR* Name;
    const TCHAR* State;
    const TCHAR* ErrorContains;
    double Deadline;
    bool CancelAfterReady;
    bool UsePublicApi = false;
    bool Region = false;
};

const FCompilerFixtureCase CompilerFixtureCases[] = {
    {TEXT("cancel_term_ignore"), TEXT("cancelled"), TEXT("Cancellation acknowledged"), 4.0, true},
    {TEXT("timeout_term_ignore"), TEXT("timed_out"), TEXT("deadline"), 1.0, false},
    {TEXT("stdout_overflow"), TEXT("failed"), TEXT("bounded output size"), 4.0, false},
    {TEXT("stderr_overflow"), TEXT("failed"), TEXT("bounded output size"), 4.0, false},
    {TEXT("malformed_json"), TEXT("failed"), TEXT("history JSON"), 4.0, false},
    {TEXT("invalid_schema"), TEXT("failed"), TEXT("history JSON"), 4.0, false},
    {TEXT("nonzero_exit"), TEXT("failed"), TEXT("Compiler exit 7: adapter fixture deliberate failure"), 4.0, false},
    {TEXT("region_cancel_term_ignore"), TEXT("cancelled"), TEXT("Cancellation acknowledged"), 4.0, true, false, true},
    {TEXT("region_invalid_schema"), TEXT("failed"), TEXT("Unsupported regional envelope"), 4.0, false, false, true},
    {TEXT("public_api_busy_cancel"), TEXT("cancelled"), TEXT("Cancellation acknowledged"), 4.0, true, true},
};

class FCompilerWorkerFixtureCommand final : public IAutomationLatentCommand
{
public:
    FCompilerWorkerFixtureCommand(FAutomationTestBase* InTest, FCompilerFixtureCase InCase)
        : Test(InTest), Case(InCase) {}

    bool Update() override
    {
        // Update runs once per editor tick. All child creation, pipes, waits and
        // parsing use exactly the production worker on its background thread.
        check(IsInGameThread());
        if (!Launched)
        {
            if (Case.UsePublicApi && (ShuttingDown || (Worker.IsValid() && !Worker.IsReady())))
            {
                Test->AddError(TEXT("Public API fixture requires an idle compiler host; active user job preserved."));
                return true;
            }
            Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../..")));
            const FString Fixture = FPaths::Combine(Root, TEXT("tests/adapter_child_fixture.py"));
            if (!IFileManager::Get().FileExists(*Fixture) || !IFileManager::Get().FileExists(TEXT("/usr/bin/python3")))
            {
                Test->AddError(TEXT("Adapter process fixture or /usr/bin/python3 is missing."));
                return true;
            }
            Job = MakeShared<FCompilerJob, ESPMode::ThreadSafe>();
            Job->Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
            Job->Scenario = TEXT("spreading");
            Job->bRegion = Case.Region;
            if (Case.Region) Job->RegionRequest.ParentRecipe = MakeShared<FJsonObject, ESPMode::ThreadSafe>();
            Job->Seed = TEXT("1847");
            Job->Steps = 20;
            Job->Cells = 16;
            Job->DtMyr = 0.5;
            const FString MarkerDirectory = FPaths::ConvertRelativePathToFull(
                FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation/PlanetCompilerProcessTests")));
            if (!IFileManager::Get().MakeDirectory(*MarkerDirectory, true))
            {
                Test->AddError(TEXT("Could not create the adapter fixture ready-marker directory."));
                return true;
            }
            Marker = FPaths::Combine(MarkerDirectory, Job->Id + TEXT(".ready"));
            const FString FixtureMode = Case.UsePublicApi ? TEXT("cancel_term_ignore") : (Case.Region ? FString(Case.Name).Mid(7) : FString(Case.Name));
            const FString Params = FString::Printf(TEXT("\"%s\" %s \"%s\""), *Fixture, *FixtureMode, *Marker);
            const auto CapturedJob = Job;
            const FString CapturedRoot = Root;
            const double Deadline = Case.Deadline;
            auto Task = [CapturedJob, CapturedRoot, Params, Deadline]()
            {
                CompileWorker(CapturedJob, TEXT("/usr/bin/python3"), Params, CapturedRoot, Deadline);
            };
            if (Case.UsePublicApi)
            {
                PreviousJob = CurrentJob;
                PreviousWorker = MoveTemp(Worker);
                CurrentJob = Job;
                Worker = Async(EAsyncExecution::ThreadPool, MoveTemp(Task));
            }
            else Future = Async(EAsyncExecution::ThreadPool, MoveTemp(Task));
            Launched = true;
            return false;
        }

        const double Now = FPlatformTime::Seconds();
        const double Elapsed = Now - Job->Started;
        if (ChildPid == 0)
        {
            FString Text;
            if (FFileHelper::LoadFileToString(Text, *Marker))
            {
                ChildPid = static_cast<uint32>(FCString::Atoi64(*Text));
                ReadyObserved = ChildPid > 0;
            }
        }
        if (Case.CancelAfterReady && ReadyObserved && CancellationTime == 0.0)
        {
            // The marker proves cancellation targets an already running child
            // with SIGTERM ignored, not merely a queued/prelaunch job.
            CancellationTime = Now;
            if (Case.UsePublicApi)
            {
                CheckApiReply(TEXT("Concurrent start rejected"), UPlanetCompilerTools::StartCompile(), false,
                    TEXT("error"), TEXT("still active"));
                CheckApiReply(TEXT("Running status available"), UPlanetCompilerTools::GetCompileStatus(Job->Id), true,
                    TEXT("state"), TEXT("running"));
                CheckApiReply(TEXT("Running result unavailable"), UPlanetCompilerTools::GetCompileResult(Job->Id), false,
                    TEXT("error"), TEXT("completed job"));
                CheckApiReply(TEXT("Cancellation API accepted"), UPlanetCompilerTools::CancelCompile(Job->Id), true,
                    TEXT("state"), TEXT("running"));
                Test->TestTrue(TEXT("Public cancellation sets worker request"), Job->CancelRequested.load());
            }
            else Job->CancelRequested.store(true);
        }
        if (!(Case.UsePublicApi ? Worker.IsReady() : Future.IsReady()))
        {
            if (Elapsed > 8.0 && !EmergencyCleanup)
            {
                Test->AddError(TEXT("Worker exceeded fixture watchdog; requesting emergency cleanup."));
                Job->CancelRequested.store(true);
                // A GUID marker identifies this test's own child. The fixture's
                // independent six-second alarm normally makes this unnecessary.
                if (ChildPid > 0 && FPlatformProcess::IsApplicationRunning(ChildPid))
                    kill(static_cast<pid_t>(ChildPid), SIGKILL);
                EmergencyCleanup = true;
            }
            if (Elapsed > 10.0)
            {
                Test->AddError(TEXT("Worker did not finish after emergency cleanup."));
                RemoveMarker();
                RestorePublicState();
                return true;
            }
            return false;
        }

        // Mac process reaping is asynchronous. Give it bounded ticks, rather
        // than blocking the game thread, before asserting that no child remains.
        if (FutureReadyTime == 0.0) FutureReadyTime = Now;
        const bool ChildRunning = ChildPid > 0 && FPlatformProcess::IsApplicationRunning(ChildPid);
        if (ChildRunning && Now - FutureReadyTime < 0.5) return false;

        FString State, Failure;
        int32 ResultChars = 0;
        double Runtime = 0.0;
        {
            FScopeLock Lock(&Job->Mutex);
            State = Job->State;
            Failure = Job->Error;
            ResultChars = Job->Output.Len();
            Runtime = Job->Finished - Job->Started;
        }
        Test->TestTrue(TEXT("Child installed signal handling and published readiness"), ReadyObserved);
        Test->TestEqual(TEXT("Expected terminal state"), State, FString(Case.State));
        Test->TestTrue(TEXT("Expected failure reason"), Failure.Contains(Case.ErrorContains));
        Test->TestEqual(TEXT("Failed/cancelled job publishes no history"), ResultChars, 0);
        Test->TestTrue(TEXT("Job completion timestamp is valid"), Runtime > 0.0);
        Test->TestTrue(TEXT("Worker finishes within three seconds"), Runtime <= 3.0);
        Test->TestFalse(TEXT("Fixture process remains alive"), ChildRunning);
        if (Case.UsePublicApi)
        {
            CheckApiReply(TEXT("Cancelled status available"), UPlanetCompilerTools::GetCompileStatus(Job->Id), true,
                TEXT("state"), TEXT("cancelled"));
            CheckApiReply(TEXT("Cancelled result unavailable"), UPlanetCompilerTools::GetCompileResult(Job->Id), false,
                TEXT("error"), TEXT("completed job"));
            CheckApiReply(TEXT("Repeated cancellation preserves terminal state"), UPlanetCompilerTools::CancelCompile(Job->Id), true,
                TEXT("state"), TEXT("cancelled"));
        }
        if (Case.CancelAfterReady)
        {
            Test->TestTrue(TEXT("Cancellation was requested after readiness"), CancellationTime > 0.0);
            Test->TestTrue(TEXT("SIGTERM-ignoring child cancelled within two seconds"),
                CancellationTime > 0.0 && Job->Finished - CancellationTime <= 2.0);
        }
        if (FString(Case.State) == TEXT("timed_out"))
            Test->TestTrue(TEXT("Deadline did not fire early"), Runtime >= Case.Deadline);
        Test->AddInfo(FString::Printf(TEXT("Fixture %s: state=%s, worker=%.3fs, error=%s"),
            Case.Name, *State, Runtime, *Failure));
        RemoveMarker();
        RestorePublicState();
        if (Case.UsePublicApi)
            CheckApiReply(TEXT("Expired fixture ID rejected after restoring previous job"),
                UPlanetCompilerTools::GetCompileStatus(Job->Id), false, TEXT("error"), TEXT("expired job ID"));
        return true;
    }

private:
    void CheckApiReply(const TCHAR* Label, const FString& Response, bool ExpectedOk,
        const TCHAR* Field, const TCHAR* ExpectedText)
    {
        TSharedPtr<FJsonObject> Object;
        bool Ok = !ExpectedOk;
        FString Value;
        const bool Valid = FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response), Object)
            && Object.IsValid() && Object->TryGetBoolField(TEXT("ok"), Ok)
            && Object->TryGetStringField(Field, Value);
        Test->TestTrue(Label, Valid && Ok == ExpectedOk && Value.Contains(ExpectedText));
    }
    void RestorePublicState()
    {
        if (Case.UsePublicApi && Launched)
        {
            CurrentJob = PreviousJob;
            Worker = MoveTemp(PreviousWorker);
        }
    }
    void RemoveMarker()
    {
        if (!Marker.IsEmpty()) IFileManager::Get().Delete(*Marker, false, true, true);
    }
    FAutomationTestBase* Test;
    FCompilerFixtureCase Case;
    TSharedPtr<FCompilerJob, ESPMode::ThreadSafe> Job;
    TFuture<void> Future;
    TSharedPtr<FCompilerJob, ESPMode::ThreadSafe> PreviousJob;
    TFuture<void> PreviousWorker;
    FString Root;
    FString Marker;
    uint32 ChildPid = 0;
    double CancellationTime = 0.0;
    double FutureReadyTime = 0.0;
    bool ReadyObserved = false;
    bool EmergencyCleanup = false;
    bool Launched = false;
};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FPlanetCompilerWorkerProcessTest,
    "PlanetCompiler.Adapter.Process",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FPlanetCompilerWorkerProcessTest::GetTests(TArray<FString>& OutBeautifiedNames,
    TArray<FString>& OutTestCommands) const
{
    for (const auto& Case : CompilerFixtureCases)
    {
        OutBeautifiedNames.Add(Case.Name);
        OutTestCommands.Add(Case.Name);
    }
}

bool FPlanetCompilerWorkerProcessTest::RunTest(const FString& Parameters)
{
    for (const auto& Case : CompilerFixtureCases)
    {
        if (Parameters == Case.Name)
        {
            AddCommand(new FCompilerWorkerFixtureCommand(this, Case));
            return true;
        }
    }
    AddError(FString::Printf(TEXT("Unknown adapter fixture case: %s"), *Parameters));
    return false;
}

#endif
