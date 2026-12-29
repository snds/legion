// LegionVolumes.Preview <asset path> [options]
// Puts one imported volume in the open level without saving anything, and points the camera at it
// the way the web viewer does, for captures and timing. Run again to replace; no arguments clears it.
// Options: ship (a stand-in hull and three lamps), nogas (the same without the gas), palette=<name>,
// yaw=<radians>, pitch=<radians>, dist=<volume units>, size=<cm per volume unit>,
// res=<width>x<height> (exact viewport size), ev=<EV100> (fixed exposure, no overlays).
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LegionVolumeActor.h"
#include "LegionVolumeAsset.h"
#include "LevelEditorViewport.h"
#include "Logging/LogMacros.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"
#include "Slate/SceneViewport.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogLegionVolumePreview, Log, All);

namespace
{
IConsoleObject* PreviewCommand = nullptr;
TArray<TWeakObjectPtr<AActor>> Shown;

void Clear()
{
    for (const TWeakObjectPtr<AActor>& A : Shown) if (A.IsValid() && A->GetWorld()) A->GetWorld()->EditorDestroyActor(A.Get(), false);
    Shown.Reset();
}

// Self-lit flat colour, so the test shapes need no lights in the level.
UMaterial* MakeSolid(FLinearColor Color)
{
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
    Mat->SetShadingModel(MSM_Unlit);
    auto* C = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    C->Constant = Color;
    Mat->GetExpressionCollection().AddExpression(C);
    Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, C);
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    return Mat;
}

// A long hull crossing the volume from front left to back right, so gas must cover one part and not
// another, and small lamps in front of the gas, inside it, and behind it.
AActor* SpawnShip(UWorld* World, const FActorSpawnParameters& Params, const FVector& Half, double Size)
{
    AActor* A = World->SpawnActor<AActor>(Params);
    USceneComponent* Root = NewObject<USceneComponent>(A);
    A->SetRootComponent(Root);
    Root->RegisterComponent();
    auto Part = [&](const TCHAR* Mesh, UMaterialInterface* Mat, FVector At, FVector Scale, FRotator Turn) {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
        C->SetMaterial(0, Mat);
        C->SetCastShadow(false);
        C->SetupAttachment(Root);
        C->SetRelativeTransform(FTransform(Turn, At, Scale));
        C->RegisterComponent();
        A->AddInstanceComponent(C); };
    Part(TEXT("/Engine/BasicShapes/Cube.Cube"), MakeSolid(FLinearColor(0.35f, 0.38f, 0.42f)), FVector::ZeroVector, FVector(1.1, 0.05, 0.05) * Size / 100.0, FRotator(0.0, 50.0, 0.0));
    UMaterial* Lamp = MakeSolid(FLinearColor(6.0f, 5.0f, 3.5f));
    for (double Z : {Half.Z * 1.2, 0.0, -Half.Z * 1.2})
        Part(TEXT("/Engine/BasicShapes/Sphere.Sphere"), Lamp, ULegionVolumeAsset::ToUnreal(FVector(0.25, 0.1, Z)) * Size, FVector(0.03 * Size / 100.0), FRotator::ZeroRotator);
    return A;
}

void RunPreview(const TArray<FString>& Args)
{
    Clear();
    if (Args.IsEmpty() || !GEditor) return;
    ULegionVolumeAsset* Volume = LoadObject<ULegionVolumeAsset>(nullptr, *Args[0]);
    UWorld* World = GEditor->GetEditorWorldContext().World();
    if (!Volume || !World) { UE_LOG(LogLegionVolumePreview, Error, TEXT("no volume at %s"), *Args[0]); return; }
    auto Opt = [&](const TCHAR* Key) { const FString Start = FString(Key) + TEXT("="); for (const FString& A : Args) if (A.StartsWith(Start)) return A.Mid(Start.Len()); return FString(); };

    // The camera the object was authored with. Other renderers may not have one, so every part is optional.
    double Yaw = 0.0, Pitch = 0.0, Dist = 3.0, Fov = 35.0;
    FVector Target = FVector::ZeroVector;
    TSharedPtr<FJsonObject> Settings;
    const TSharedPtr<FJsonObject>* Look = nullptr;
    const TSharedPtr<FJsonObject>* View = nullptr;
    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Volume->SettingsJson), Settings) && Settings.IsValid() && Settings->TryGetObjectField(TEXT("look"), Look) && (*Look)->TryGetObjectField(TEXT("view"), View))
    {
        (*View)->TryGetNumberField(TEXT("yaw"), Yaw);
        (*View)->TryGetNumberField(TEXT("pitch"), Pitch);
        (*View)->TryGetNumberField(TEXT("dist"), Dist);
        (*View)->TryGetNumberField(TEXT("fov"), Fov);
        const TArray<TSharedPtr<FJsonValue>>* T = nullptr;
        if ((*View)->TryGetArrayField(TEXT("target"), T) && T->Num() == 3) Target = FVector((*T)[0]->AsNumber(), (*T)[1]->AsNumber(), (*T)[2]->AsNumber());
    }
    auto Num = [&](const TCHAR* Key, double Default) { const FString S = Opt(Key); return S.IsEmpty() ? Default : FCString::Atod(*S); };
    Yaw = Num(TEXT("yaw"), Yaw); Pitch = Num(TEXT("pitch"), Pitch); Dist = Num(TEXT("dist"), Dist);
    const double Size = Num(TEXT("size"), 1000.0);

    const bool bWasDirty = World->GetOutermost()->IsDirty();
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient;
    if (!Args.Contains(TEXT("nogas")))
    {
        ALegionVolumeActor* A = World->SpawnActor<ALegionVolumeActor>(Params);
        A->Volume = Volume;
        A->UnitSize = Size;
        A->Palette = FName(Opt(TEXT("palette")));
        A->Refresh();
        Shown.Add(A);
    }
    if (Args.Contains(TEXT("ship")) || Args.Contains(TEXT("nogas"))) Shown.Add(SpawnShip(World, Params, Volume->HalfSize, Size));

    const FVector Eye = Target + FVector(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch)) * Dist;
    const FVector EyeW = ULegionVolumeAsset::ToUnreal(Eye) * Size, TargetW = ULegionVolumeAsset::ToUnreal(Target) * Size;
    for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
    {
        if (!Client || !Client->IsPerspective() || !Client->Viewport) continue;
        FString Wide, High;
        if (Opt(TEXT("res")).Split(TEXT("x"), &Wide, &High)) static_cast<FSceneViewport*>(Client->Viewport)->SetFixedViewportSize(FCString::Atoi(*Wide), FCString::Atoi(*High));
        if (!Opt(TEXT("ev")).IsEmpty())
        {
            Client->ExposureSettings.bFixed = true;
            Client->ExposureSettings.FixedEV100 = Num(TEXT("ev"), 0.0);
            Client->SetGameView(true);
            Client->SetRealtime(true);
        }
        // The file's field of view is vertical and the editor's is horizontal.
        const FIntPoint S = Client->Viewport->GetSizeXY();
        const double Aspect = S.Y > 0 ? double(S.X) / S.Y : 1.6;
        Client->ViewFOV = Client->FOVAngle = FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Fov) / 2.0) * Aspect));
        Client->SetViewLocation(EyeW);
        Client->SetViewRotation((TargetW - EyeW).Rotation());
        Client->Invalidate();
    }
    // Until its shaders are ready the gas draws nothing and the solids draw black. Unreal only asks for
    // them when something is first drawn, so draw once and then wait.
    for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
        if (Client && Client->IsPerspective() && Client->Viewport) Client->Viewport->Draw(false);
    FlushRenderingCommands();
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    if (!bWasDirty) World->GetOutermost()->SetDirtyFlag(false);
    UE_LOG(LogLegionVolumePreview, Display, TEXT("Preview: %s, renderer %s, look %s"), *Volume->DisplayName, *Volume->Renderer.ToString(), Volume->Material ? TEXT("ready") : TEXT("none"));
}
}

void RegisterLegionVolumePreview()
{
    PreviewCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("LegionVolumes.Preview"),
        TEXT("Show an imported volume in the open level without saving: <asset path> [ship] [res=WxH] [ev=0]. No arguments clears it."),
        FConsoleCommandWithArgsDelegate::CreateStatic(&RunPreview));
}

void UnregisterLegionVolumePreview()
{
    if (!IsEngineExitRequested()) Clear();
    if (PreviewCommand) IConsoleManager::Get().UnregisterConsoleObject(PreviewCommand);
    PreviewCommand = nullptr;
}
