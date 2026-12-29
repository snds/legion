#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BakedGasLook.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "EditorReimportHandler.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "GvolReader.h"
#include "Interfaces/IPluginManager.h"
#include "LegionVolumeActor.h"
#include "LegionVolumeFactory.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace
{
FString TestFile(const TCHAR* Name) { return FPaths::Combine(IPluginManager::Get().FindPlugin(TEXT("LegionVolumes"))->GetBaseDir(), TEXT("Tests"), Name); }

// Same as hash() in labs/volume-lab/tests/fixtures.test.ts, which writes expected.json.
uint32 Hash(const TArray64<uint8>& D) { uint32 H = 2166136261u; for (uint8 B : D) H = (H ^ B) * 16777619u; return H; }

// Stands in for a file type somebody adds later: the first byte becomes a one-cell grid.
class FTinyReader final : public ILegionVolumeReader
{
public:
    virtual FString Extension() const override { return TEXT("tinyvolume"); }
    virtual FString Description() const override { return TEXT("Test"); }
    virtual bool Read(TConstArrayView64<uint8> File, FLegionVolumeSource& Out, FString& Error) const override
    {
        Out.Renderer = TEXT("tiny-look");
        FLegionVolumeSourceGrid& G = Out.Grids.AddDefaulted_GetRef();
        G.Name = TEXT("only"); G.Size = FIntVector(1);
        G.Channels.Add({TEXT("v"), TEXT("value"), TEXT("linear"), 0.0f, 1.0f});
        G.Data.Add(File[0]);
        return true;
    }
};
class FTinyLook final : public ILegionVolumeLook
{
public:
    mutable int32 Built = 0;
    virtual FName Renderer() const override { return TEXT("tiny-look"); }
    virtual bool Build(const FLegionVolumeSource&, ULegionVolumeAsset&, FString&) const override { Built++; return true; }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegionVolumesReadTest, "LegionVolumes.Read", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegionVolumesReadTest::RunTest(const FString&)
{
    FString Text; TSharedPtr<FJsonObject> Expected;
    if (!TestTrue(TEXT("expected.json loads"), FFileHelper::LoadFileToString(Text, *TestFile(TEXT("expected.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Expected))) return false;
    for (const TCHAR* Name : {TEXT("gas-small.gvol"), TEXT("unknown-kind.gvol")})
    {
        const TSharedPtr<FJsonObject> E = Expected->GetObjectField(Name);
        TArray64<uint8> File; FLegionVolumeSource S; FString Error;
        FFileHelper::LoadFileToArray(File, *TestFile(Name));
        if (!TestTrue(FString::Printf(TEXT("%s reads (%s)"), Name, *Error), FGvolReader().Read(File, S, Error))) continue;
        TestEqual(TEXT("renderer"), S.Renderer.ToString(), E->GetStringField(TEXT("renderer")));
        const TArray<TSharedPtr<FJsonValue>>& Grids = E->GetArrayField(TEXT("grids"));
        if (!TestEqual(TEXT("grid count"), S.Grids.Num(), Grids.Num())) continue;
        for (int32 I = 0; I < Grids.Num(); I++)
        {
            const TSharedPtr<FJsonObject> G = Grids[I]->AsObject();
            TestEqual(TEXT("grid name"), S.Grids[I].Name.ToString(), G->GetStringField(TEXT("name")));
            TestEqual(TEXT("wrap"), S.Grids[I].Wrap.ToString(), G->GetStringField(TEXT("wrap")));
            TestEqual(TEXT("bytes match the web reader"), Hash(S.Grids[I].Data), uint32(G->GetNumberField(TEXT("hash"))));
            const TArray<TSharedPtr<FJsonValue>>& Roles = G->GetArrayField(TEXT("roles"));
            for (int32 C = 0; C < Roles.Num() && C < S.Grids[I].Channels.Num(); C++) TestEqual(TEXT("role"), S.Grids[I].Channels[C].Role.ToString(), Roles[C]->AsString());
        }
        if (E->HasField(TEXT("skipHash")))
        {
            FIntVector Dims; TArray64<uint8> Skip, Haze;
            BakedGas::BuildMaps(S.Grids[0].Data, S.Grids[0].Size, E->GetIntegerField(TEXT("thinDust")), Dims, Skip, Haze);
            TestEqual(TEXT("skip map matches the web viewer"), Hash(Skip), uint32(E->GetNumberField(TEXT("skipHash"))));
            TestEqual(TEXT("haze map matches the web viewer"), Hash(Haze), uint32(E->GetNumberField(TEXT("hazeHash"))));
        }
        // Damage must be refused, never half read.
        for (const int64 Keep : {int64(3), int64(20), File.Num() - 5})
        {
            FLegionVolumeSource Bad; FString Why;
            TestFalse(TEXT("a cut-off file is refused"), FGvolReader().Read(TConstArrayView64<uint8>(File.GetData(), Keep), Bad, Why));
            TestFalse(TEXT("and says why"), Why.IsEmpty());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegionVolumesFillTest, "LegionVolumes.Fill", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegionVolumesFillTest::RunTest(const FString&)
{
    auto Fill = [&](const TCHAR* Name, ULegionVolumeAsset* Asset, FString& Error, FString& Warning) {
        TArray64<uint8> File; FLegionVolumeSource S;
        FFileHelper::LoadFileToArray(File, *TestFile(Name));
        return FGvolReader().Read(File, S, Error) && LegionVolumes::FillAsset(S, *Asset, Error, Warning); };
    FString Error, Warning;
    ULegionVolumeAsset* Gas = NewObject<ULegionVolumeAsset>(GetTransientPackage());
    TestTrue(FString::Printf(TEXT("gas fills (%s)"), *Error), Fill(TEXT("gas-small.gvol"), Gas, Error, Warning));
    TestNotNull(TEXT("gas has a material"), Gas->Material.Get());
    TestTrue(TEXT("gas has palettes"), Gas->Palettes.Num() > 1);
    TestNotNull(TEXT("finds starlight by role"), Gas->FindGridWithRole(TEXT("starlight")));
    // Filling again, as reimport does, keeps the same objects.
    UVolumeTexture* Texture = Gas->Grids[0].Texture; UMaterialInterface* Material = Gas->Material;
    TestTrue(TEXT("gas fills twice"), Fill(TEXT("gas-small.gvol"), Gas, Error, Warning));
    TestTrue(TEXT("textures and material are reused"), Gas->Grids[0].Texture == Texture && Gas->Material == Material);

    ULegionVolumeAsset* Other = NewObject<ULegionVolumeAsset>(GetTransientPackage());
    Error.Reset(); Warning.Reset();
    TestTrue(TEXT("an unknown renderer still imports"), Fill(TEXT("unknown-kind.gvol"), Other, Error, Warning));
    TestTrue(TEXT("with a warning"), Warning.Contains(TEXT("no-such-renderer")));
    TestNotNull(TEXT("and its texture"), Other->Grids[0].Texture.Get());
    TestNull(TEXT("but no material"), Other->Material.Get());
    TestEqual(TEXT("mirrored"), int32(Other->Grids[0].Texture->AddressMode), int32(TA_Mirror));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegionVolumesReimportTest, "LegionVolumes.Reimport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegionVolumesReimportTest::RunTest(const FString&)
{
    // The same call as right-click, Reimport. An actor already in a level must keep drawing.
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!TestNotNull(TEXT("a level is open"), World)) return false;
    ULegionVolumeFactory* Factory = NewObject<ULegionVolumeFactory>();
    bool bCancelled = false;
    ULegionVolumeAsset* Asset = Cast<ULegionVolumeAsset>(Factory->FactoryCreateFile(ULegionVolumeAsset::StaticClass(), GetTransientPackage(), NAME_None, RF_Public | RF_Standalone, TestFile(TEXT("gas-small.gvol")), nullptr, GWarn, bCancelled));
    if (!TestNotNull(TEXT("imports"), Asset)) return false;
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient;
    ALegionVolumeActor* Actor = World->SpawnActor<ALegionVolumeActor>(Params);
    Actor->Volume = Asset;
    Actor->Refresh();
    UMaterialInterface* Material = Asset->Material; UVolumeTexture* Texture = Asset->Grids[0].Texture;
    TestTrue(TEXT("the editor offers reimport"), FReimportManager::Instance()->CanReimport(Asset));
    TestTrue(TEXT("reimports"), FReimportManager::Instance()->Reimport(Asset, false, false));
    TestTrue(TEXT("textures and material are reused"), Asset->Grids[0].Texture == Texture && Asset->Material == Material);
    const UStaticMeshComponent* Box = Actor->FindComponentByClass<UStaticMeshComponent>();
    const UMaterialInstanceDynamic* Drawn = Box ? Cast<UMaterialInstanceDynamic>(Box->GetMaterial(0)) : nullptr;
    TestTrue(TEXT("the placed actor still uses them"), Drawn && Drawn->Parent == Material && Box->IsVisible());
    World->EditorDestroyActor(Actor, false);
    Asset->ClearFlags(RF_Public | RF_Standalone);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegionVolumesSlotsTest, "LegionVolumes.Slots", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLegionVolumesSlotsTest::RunTest(const FString&)
{
    // A new file type and a new look, added from outside, without touching the importer.
    const TSharedRef<FTinyLook> Look = MakeShared<FTinyLook>();
    LegionVolumes::RegisterReader(MakeShared<FTinyReader>());
    LegionVolumes::RegisterLook(Look);
    const TSharedPtr<ILegionVolumeReader> Reader = LegionVolumes::FindReader(TEXT("TinyVolume"));
    if (TestTrue(TEXT("found by extension"), Reader.IsValid()))
    {
        const uint8 Bytes[] = {200};
        FLegionVolumeSource S; FString Error, Warning;
        ULegionVolumeAsset* Asset = NewObject<ULegionVolumeAsset>(GetTransientPackage());
        TestTrue(TEXT("fills"), Reader->Read(TConstArrayView64<uint8>(Bytes, 1), S, Error) && LegionVolumes::FillAsset(S, *Asset, Error, Warning));
        TestEqual(TEXT("its look ran"), Look->Built, 1);
    }
    LegionVolumes::UnregisterReader(TEXT("tinyvolume"));
    LegionVolumes::UnregisterLook(TEXT("tiny-look"));
    TestFalse(TEXT("and it can be removed"), LegionVolumes::FindReader(TEXT("tinyvolume")).IsValid());
    TestTrue(TEXT("while .gvol stays"), LegionVolumes::FindReader(TEXT("gvol")).IsValid());
    return true;
}

#endif
