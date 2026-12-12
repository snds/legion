// Include after the private IsExpectedHistory definition in PlanetCompilerTools.cpp.
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetCompilerContractTypesTest,
    "PlanetCompiler.Adapter.ContractTypes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPlanetCompilerContractTypesTest::RunTest(const FString& Parameters)
{
    // This intentionally minimal fixture exercises the typed result envelope.
    // It is not a scientifically valid history or a substitute for real CLI output.
    const auto FreshDocument = []()
    {
        const FString Text = TEXT(R"JSON({
          "schema_version":"planet.history.v1",
          "model_version":"material-strips.v1",
          "recipe_id":"fnv1a64-0000000000000000",
          "recipe":{"scenario":"spreading","seed":"1847","steps":1,"cells":2,"dt_myr":0.5},
          "parcels":[],"events":[],
          "snapshots":[
            {"time_myr":0,"elapsed_seconds":0,"parcels":[],
             "ledger":{"present_area_m2":0,"present_volume_m3":0,"area_residual_m2":0,"volume_residual_m3":0}},
            {"time_myr":0.5,"elapsed_seconds":15778800000000,"parcels":[],
             "ledger":{"present_area_m2":0,"present_volume_m3":0,"area_residual_m2":0,"volume_residual_m3":0}}
          ]
        })JSON");
        TSharedPtr<FJsonObject> Document;
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Document);
        return Document;
    };
    FCompilerJob Job;
    Job.Scenario = TEXT("spreading");
    Job.Seed = TEXT("1847");
    Job.Steps = 1;
    Job.Cells = 2;
    Job.DtMyr = 0.5;

    auto Document = FreshDocument();
    if (!TestTrue(TEXT("Minimal envelope fixture parses"), Document.IsValid())) return false;
    TestTrue(TEXT("Supported typed envelope is accepted"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->GetObjectField(TEXT("recipe"))->SetNumberField(TEXT("seed"), 1847);
    TestFalse(TEXT("Numeric seed is rejected even though Unreal can stringify it"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->GetObjectField(TEXT("recipe"))->SetStringField(TEXT("steps"), TEXT("1"));
    TestFalse(TEXT("Numeric string steps are rejected even though Unreal can parse them"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->GetArrayField(TEXT("snapshots"))[0]->AsObject()->GetObjectField(TEXT("ledger"))
        ->SetStringField(TEXT("present_area_m2"), TEXT("0"));
    TestFalse(TEXT("Numeric string ledger value is rejected"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->GetArrayField(TEXT("snapshots"))[1]->AsObject()->SetStringField(TEXT("time_myr"), TEXT("0.5"));
    TestFalse(TEXT("Numeric string snapshot time is rejected"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->SetStringField(TEXT("schema_version"), TEXT("planet.history.v2"));
    TestFalse(TEXT("Unsupported schema version is rejected"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->SetStringField(TEXT("model_version"), TEXT("material-strips.v2"));
    TestFalse(TEXT("Unsupported model version is rejected"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->GetObjectField(TEXT("recipe"))->SetStringField(TEXT("seed"), TEXT("different-seed"));
    TestFalse(TEXT("Well-typed recipe from another request is rejected"), IsExpectedHistory(Document, Job));

    Document = FreshDocument();
    Document->SetStringField(TEXT("recipe_id"), TEXT("0000000000000000"));
    TestFalse(TEXT("Recipe ID missing its algorithm prefix is rejected"), IsExpectedHistory(Document, Job));
    return true;
}

#endif
