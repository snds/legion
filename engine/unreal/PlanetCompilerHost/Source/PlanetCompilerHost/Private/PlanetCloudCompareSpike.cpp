// PlanetCompiler.CloudCompare lab=<file.cloud> | own=<material path> [options]
// Development spike for one decision: should Legion's planet clouds use shapes baked from Cloud Lab,
// or the clouds Unreal ships with? Both run in the same Volumetric Cloud component, under the same sky,
// sun, ground, camera and quality settings, so only the cloud material differs. Nothing is saved as an
// asset. Run again to replace; "clear" removes everything.
//   lab=<file.cloud>   baked by labs/cloud-compare/bake.mjs (its .json and cells.dat sit next to it)
//   own=<path>         an Unreal cloud material, e.g. /Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst
//   s:<Name>=<value>   scalar parameter on the Unreal material; v:<Name>=r,g,b,a vector. Write spaces as ~
//   none               sky, sun and ground only (the baseline for timing)
//   wait               finish shaders the drawn scene has asked for since; run it a few frames after a change
//   layer=<bottom>,<height> km   base=<km> cloud base for lab=   cell=<km>  presence=<0..1>  density=<x>
//   t=<seconds> or live   oct=<0..2> extra scattering passes   nogate   ground (light from the ground)
//   sun=<elevation deg>  sunyaw=<deg from +X>  lux=<sun intensity>
//   at=<x>,<y> km   alt=<km>   pitch=<deg>   yaw=<deg>   fov=<horizontal deg>   (camera)
//   samples=<x> view sample scale   shadowsamples=<x>   res=<w>x<h>   ev=<EV100>
#include "Components/DirectionalLightComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "LevelEditorViewport.h"
#include "Logging/LogMacros.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionVolumetricAdvancedMaterialOutput.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ShaderCompiler.h"
#include "Slate/SceneViewport.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlanetClouds, Log, All);

namespace
{
constexpr double RadiusKm = 6371.0;
constexpr double KmToCm = 1e5;
IConsoleObject* CloudCommand = nullptr;
TWeakObjectPtr<AActor> Owned;
TWeakObjectPtr<ADirectionalLight> OwnedSun;
TArray<TWeakObjectPtr<AActor>> Hidden;
TArray<TStrongObjectPtr<UObject>> Kept;  // Textures and materials, alive as long as the spike.

void Clear()
{
    if (Owned.IsValid() && Owned->GetWorld()) Owned->GetWorld()->EditorDestroyActor(Owned.Get(), false);
    if (OwnedSun.IsValid() && OwnedSun->GetWorld()) OwnedSun->GetWorld()->EditorDestroyActor(OwnedSun.Get(), false);
    Owned.Reset(); OwnedSun.Reset();
    for (const TWeakObjectPtr<AActor>& H : Hidden) if (H.IsValid()) H->SetIsTemporarilyHiddenInEditor(false);
    Hidden.Reset(); Kept.Reset();
}

// Rgba in, box-filtered mips down to about 5 cells, so far views blend instead of sparkle.
UVolumeTexture* MakeTexture(const TCHAR* Name, TArray<uint8> Rgba, FIntVector D, bool bWrap, int32 Mips)
{
    UVolumeTexture* T = UVolumeTexture::CreateTransient(D.X, D.Y, D.Z, PF_B8G8R8A8, MakeUniqueObjectName(GetTransientPackage(), UVolumeTexture::StaticClass(), Name));
    if (!T) return nullptr;
    T->SRGB = false; T->NeverStream = true; T->Filter = Mips > 1 ? TF_Trilinear : TF_Bilinear; T->AddressMode = bWrap ? TA_Wrap : TA_Clamp;
    for (int32 M = 0; M < Mips; M++)
    {
        if (M > 0)
        {
            const FIntVector H(FMath::Max(1, D.X / 2), FMath::Max(1, D.Y / 2), FMath::Max(1, D.Z / 2));
            TArray<uint8> Small; Small.SetNumUninitialized(int64(H.X) * H.Y * H.Z * 4);
            for (int32 K = 0; K < H.Z; K++) for (int32 J = 0; J < H.Y; J++) for (int32 I = 0; I < H.X; I++) for (int32 C = 0; C < 4; C++)
            {
                int32 Sum = 0;
                for (int32 Q = 0; Q < 8; Q++)
                {
                    const int32 X = FMath::Min(I * 2 + (Q & 1), D.X - 1), Y = FMath::Min(J * 2 + ((Q >> 1) & 1), D.Y - 1), Z = FMath::Min(K * 2 + (Q >> 2), D.Z - 1);
                    Sum += Rgba[(int64(Z * D.Y + Y) * D.X + X) * 4 + C];
                }
                Small[(int64(K * H.Y + J) * H.X + I) * 4 + C] = uint8((Sum + 4) / 8);
            }
            Rgba = MoveTemp(Small); D = H;
            FTexture2DMipMap* Mip = new FTexture2DMipMap(D.X, D.Y, D.Z);
            T->GetPlatformData()->Mips.Add(Mip);
            Mip->BulkData.Lock(LOCK_READ_WRITE);
            Mip->BulkData.Realloc(Rgba.Num());
            Mip->BulkData.Unlock();
        }
        FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[M];
        uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
        for (int64 I = 0; I < Rgba.Num(); I += 4)  // The pixel format stores blue first.
        { Data[I] = Rgba[I + 2]; Data[I + 1] = Rgba[I + 1]; Data[I + 2] = Rgba[I]; Data[I + 3] = Rgba[I + 3]; }
        Mip.BulkData.Unlock();
    }
    T->UpdateResource();
    Kept.Emplace(T);
    return T;
}

struct FOptions
{
    const TArray<FString>& Args;
    bool Has(const TCHAR* Flag) const { return Args.Contains(Flag); }
    FString Text(const TCHAR* Key, const TCHAR* Default = TEXT("")) const
    {
        const FString Prefix = FString(Key) + TEXT("=");
        for (const FString& A : Args) if (A.StartsWith(Prefix)) return A.Mid(Prefix.Len());
        return Default;
    }
    double Num(const TCHAR* Key, double Default) const { const FString S = Text(Key); return S.IsEmpty() ? Default : FCString::Atod(*S); }
    FVector2D Pair(const TCHAR* Key, FVector2D Default) const
    {
        FString A, B;
        return Text(Key).Split(TEXT(","), &A, &B) ? FVector2D(FCString::Atod(*A), FCString::Atod(*B)) : Default;
    }
};

UMaterial* NewMaterial(const TCHAR* Name)
{
    UMaterial* M = NewObject<UMaterial>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), Name), RF_Transient);
    Kept.Emplace(M);
    return M;
}

UMaterialInterface* MakeLabMaterial(const FString& File, const FOptions& O, FVector2D& Layer, FString& Error)
{
    TArray<uint8> Field, Cells; FString Text; TSharedPtr<FJsonObject> J;
    if (!FFileHelper::LoadFileToArray(Field, *File) || !FFileHelper::LoadFileToString(Text, *FPaths::ChangeExtension(File, TEXT("json"))) ||
        !FFileHelper::LoadFileToArray(Cells, *FPaths::Combine(FPaths::GetPath(File), TEXT("cells.dat"))))
    { Error = TEXT("cannot read the .cloud, .json or cells.dat file"); return nullptr; }
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) { Error = TEXT("bad .json"); return nullptr; }
    auto Vec = [&](const TCHAR* Key) { const TArray<TSharedPtr<FJsonValue>>& V = J->GetArrayField(Key); return FVector(V[0]->AsNumber(), V[1]->AsNumber(), V[2]->AsNumber()); };
    const FVector Size = Vec(TEXT("size")), Span = Vec(TEXT("spanKm")), Offset = Vec(TEXT("offset"));
    const FIntVector D(Size.X, Size.Y, Size.Z);
    const int64 Count = int64(D.X) * D.Y * D.Z;
    if (Field.Num() != Count * 2 || Cells.Num() != 96 * 96 * 96 * 4) { Error = TEXT("unexpected data size"); return nullptr; }
    TArray<uint8> Rgba; Rgba.Init(255, Count * 4);
    for (int64 I = 0; I < Count; I++) { Rgba[I * 4] = Field[I * 2]; Rgba[I * 4 + 1] = Field[I * 2 + 1]; Rgba[I * 4 + 2] = 0; }
    UVolumeTexture* FieldT = MakeTexture(TEXT("CloudField"), MoveTemp(Rgba), D, false, 5);
    UVolumeTexture* CellsT = MakeTexture(TEXT("CloudCells"), MoveTemp(Cells), FIntVector(96), true, 1);
    if (!FieldT || !CellsT) { Error = TEXT("could not create volume textures"); return nullptr; }

    const int32 Kind = J->GetIntegerField(TEXT("kind"));
    // Real heights: low deck about 1.5 km, storm base 1.2 km, ice cloud from 7 km.
    const double Base = O.Num(TEXT("base"), Kind == 2 ? 6.0 : Kind == 1 ? 1.2 : 1.5), Center = J->GetNumberField(TEXT("centerKm"));
    Layer = Kind == 2 ? FVector2D(Base - 0.5, 7.0) : Kind == 1 ? FVector2D(Base - 0.4, 11.4) : FVector2D(Base - 0.4, 3.6);

    UMaterial* Mat = NewMaterial(TEXT("PlanetLabCloud"));
    Mat->MaterialDomain = MD_Volume; Mat->BlendMode = BLEND_Additive;
    auto Add = [&](auto* E) { Mat->GetExpressionCollection().AddExpression(E); return E; };
    auto Tex = [&](UVolumeTexture* T) { auto* E = Add(NewObject<UMaterialExpressionTextureObject>(Mat)); E->Texture = T; E->SamplerType = SAMPLERTYPE_LinearColor; return E; };
    auto* FieldE = Tex(FieldT); auto* CellsE = Tex(CellsT);
    auto* Where = Add(NewObject<UMaterialExpressionWorldPosition>(Mat));
    auto* Eye = Add(NewObject<UMaterialExpressionCameraPositionWS>(Mat));
    const FString Seconds = O.Has(TEXT("live")) ? TEXT("View.GameTime") : FString::Printf(TEXT("%.6f"), O.Num(TEXT("t"), 0.0));
    const FString Settings = FString::Printf(TEXT(
        "FCloudShape C;\nC.Kind=%d; C.Span=float3(%.6f,%.6f,%.6f); C.Center=%.6f; C.Offset=float3(%.8f,%.8f,%.8f); C.Erosion=%.6f;\n"
        "C.BaseKm=%.6f; C.RadiusKm=%.6f; C.ExtinctionPerM=%.8f; C.CellKm=%.6f; C.Presence=%.6f;\n"
        "C.Shear=0.36; C.Lift=0.55; C.Swirl=0.32; C.Seconds=%s; C.PixelAngle=2.0*View.ClipToView[1][1]*View.ViewSizeAndInvSize.w;\n"),
        Kind, Span.X, Span.Y, Span.Z, Center, Offset.X, Offset.Y, Offset.Z, J->GetNumberField(TEXT("erosion")),
        Base, RadiusKm, J->GetNumberField(TEXT("extinctionPerKm")) / 1000.0 * O.Num(TEXT("density"), 1.0),
        O.Num(TEXT("cell"), Kind == 1 ? 60.0 : 32.0), O.Num(TEXT("presence"), Kind == 5 ? 0.6 : Kind == 1 ? 0.35 : 0.75), *Seconds);
    auto Code = [&](const TCHAR* Function) {
        auto* E = Add(NewObject<UMaterialExpressionCustom>(Mat));
        E->OutputType = CMOT_Float1; E->Description = Function; E->IncludeFilePaths.Add(TEXT("/PlanetCore/CloudShape.ush")); E->Inputs.Reset();
        auto In = [&](const TCHAR* Name, UMaterialExpression* From) { FCustomInput& I = E->Inputs.AddDefaulted_GetRef(); I.InputName = Name; I.Input.Connect(0, From); };
        In(TEXT("FieldT"), FieldE); In(TEXT("CellsT"), CellsE); In(TEXT("W"), Where); In(TEXT("Eye"), Eye);
        E->Code = Settings + FString::Printf(TEXT("return %s(FieldT, FieldTSampler, CellsT, CellsTSampler, C, W, Eye);"), Function);
        return E; };
    Mat->GetEditorOnlyData()->SubsurfaceColor.Connect(0, Code(TEXT("CloudShapeExtinction")));  // Extinction, per metre.
    auto* Albedo = Add(NewObject<UMaterialExpressionConstant3Vector>(Mat));
    Albedo->Constant = FLinearColor(0.98f, 0.98f, 0.98f);
    Mat->GetEditorOnlyData()->BaseColor.Connect(0, Albedo);
    auto* Out = Add(NewObject<UMaterialExpressionVolumetricAdvancedMaterialOutput>(Mat));
    // Cloud Lab's main forward and backward lobes.
    Out->ConstPhaseG = 0.64f; Out->ConstPhaseG2 = -0.28f; Out->ConstPhaseBlend = 0.28f;
    Out->MultiScatteringApproximationOctaveCount = uint32(FMath::Clamp(O.Num(TEXT("oct"), 1.0), 0.0, 2.0));
    Out->ConstMultiScatteringContribution = 0.5f; Out->ConstMultiScatteringOcclusion = 0.25f; Out->ConstMultiScatteringEccentricity = 0.2f;
    Out->bGroundContribution = O.Has(TEXT("ground"));
    if (!O.Has(TEXT("nogate"))) Out->ConservativeDensity.Connect(0, Code(TEXT("CloudShapeGate")));
    Mat->SetMaterialUsage(MATUSAGE_VolumetricCloud);
    Mat->PreEditChange(nullptr); Mat->PostEditChange();
    return Mat;
}

UMaterialInterface* LoadOwnMaterial(const FString& Path, const FOptions& O, FString& Error)
{
    UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path);
    if (!Parent) { Error = TEXT("no material at ") + Path; return nullptr; }
    UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, GetTransientPackage());
    Kept.Emplace(Mid);
    for (const FString& A : O.Args)
    {
        FString Name, Value;
        if (!(A.StartsWith(TEXT("s:")) || A.StartsWith(TEXT("v:"))) || !A.Mid(2).Split(TEXT("="), &Name, &Value)) continue;
        Name.ReplaceInline(TEXT("~"), TEXT(" "));
        if (A[0] == TEXT('s'))
        {
            float Was = 0; if (!Parent->GetScalarParameterValue(FName(*Name), Was)) UE_LOG(LogPlanetClouds, Warning, TEXT("no scalar parameter %s"), *Name);
            Mid->SetScalarParameterValue(FName(*Name), FCString::Atof(*Value));
        }
        else
        {
            FLinearColor Was; if (!Parent->GetVectorParameterValue(FName(*Name), Was)) UE_LOG(LogPlanetClouds, Warning, TEXT("no vector parameter %s"), *Name);
            TArray<FString> V; Value.ParseIntoArray(V, TEXT(",")); V.SetNum(4);
            Mid->SetVectorParameterValue(FName(*Name), FLinearColor(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]), FCString::Atof(*V[3])));
        }
    }
    return Mid;
}

// A curved patch of dark sea, 3,000 km across the ground each way, with rings that widen outwards.
// It receives cloud shadows and gives the orbit view something under the clouds.
UDynamicMeshComponent* MakeGround(AActor* A)
{
    constexpr int32 Rings = 360, Sides = 256;
    UE::Geometry::FDynamicMesh3 Mesh;
    Mesh.EnableAttributes();
    UE::Geometry::FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
    auto Put = [&](double ArcKm, double Turn) {
        const double T = ArcKm / RadiusKm;
        const FVector3d N(FMath::Sin(T) * FMath::Cos(Turn), FMath::Sin(T) * FMath::Sin(Turn), FMath::Cos(T));
        // 2 * sin^2 keeps the small drop near the centre exact. Flat triangles sag below the sphere, where the
        // planet hides the sun, so each ring is lifted by that sag plus 5 m.
        const double Q = FMath::Pow(ArcKm / 3000.0, 1.0 / 3.0), Along = 9000.0 * Q * Q / Rings, Around = 2.0 * UE_DOUBLE_PI * ArcKm / Sides;
        const double Lift = 1.2 * (Along * Along + Around * Around) / (8.0 * RadiusKm) + 0.005;
        const FVector3d P(N.X * RadiusKm, N.Y * RadiusKm, -2.0 * FMath::Square(FMath::Sin(T * 0.5)) * RadiusKm);
        Mesh.AppendVertex((P + N * Lift) * KmToCm); Normals->AppendElement(FVector3f(N)); };
    Put(0.0, 0.0);
    for (int32 R = 1; R <= Rings; R++)
        for (int32 S = 0; S < Sides; S++) Put(3000.0 * FMath::Pow(double(R) / Rings, 3.0), 2.0 * UE_DOUBLE_PI * S / Sides);
    auto Tri = [&](int32 X, int32 Y, int32 Z) { const int32 T = Mesh.AppendTriangle(X, Y, Z); if (T >= 0) Normals->SetTriangle(T, UE::Geometry::FIndex3i(X, Y, Z)); };
    auto Id = [&](int32 R, int32 S) { return R == 0 ? 0 : 1 + (R - 1) * Sides + S % Sides; };
    for (int32 S = 0; S < Sides; S++) Tri(0, Id(1, S + 1), Id(1, S));
    for (int32 R = 1; R < Rings; R++) for (int32 S = 0; S < Sides; S++)
    { Tri(Id(R, S), Id(R, S + 1), Id(R + 1, S)); Tri(Id(R, S + 1), Id(R + 1, S + 1), Id(R + 1, S)); }
    UMaterial* Sea = NewMaterial(TEXT("PlanetCloudSea"));
    auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Sea); Color->Constant = FLinearColor(0.012f, 0.032f, 0.05f);
    auto* Rough = NewObject<UMaterialExpressionConstant>(Sea); Rough->R = 0.45f;
    Sea->GetExpressionCollection().AddExpression(Color); Sea->GetExpressionCollection().AddExpression(Rough);
    Sea->GetEditorOnlyData()->BaseColor.Connect(0, Color); Sea->GetEditorOnlyData()->Roughness.Connect(0, Rough);
    Sea->TwoSided = true;
    Sea->PreEditChange(nullptr); Sea->PostEditChange();
    UDynamicMeshComponent* C = NewObject<UDynamicMeshComponent>(A);
    C->SetMesh(MoveTemp(Mesh)); C->SetMaterial(0, Sea); C->SetCastShadow(false); C->SetEnableRaytracing(false);
    return C;
}

void RunCloudCompare(const TArray<FString>& Args)
{
    if (!GEditor) return;
    const FOptions O{Args};
    if (O.Has(TEXT("clear"))) { Clear(); return; }
    if (O.Has(TEXT("wait"))) { if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation(); return; }
    const FString Lab = O.Text(TEXT("lab")), Own = O.Text(TEXT("own"));
    if (Lab.IsEmpty() && Own.IsEmpty() && !O.Has(TEXT("none")))
    { UE_LOG(LogPlanetClouds, Error, TEXT("usage: PlanetCompiler.CloudCompare lab=<file.cloud> | own=<material> | none | clear [options]")); return; }
    Clear();
    UWorld* World = GEditor->GetEditorWorldContext().World();
    if (!World) return;
    const bool bWasDirty = World->GetOutermost()->IsDirty();

    FString Error;
    FVector2D Layer(1.5, 4.0);
    UMaterialInterface* CloudMat = !Lab.IsEmpty() ? MakeLabMaterial(Lab, O, Layer, Error) : !Own.IsEmpty() ? LoadOwnMaterial(Own, O, Error) : nullptr;
    if (!Error.IsEmpty()) { UE_LOG(LogPlanetClouds, Error, TEXT("CloudCompare: %s"), *Error); return; }
    Layer = O.Pair(TEXT("layer"), Layer);

    // Hide the open level's own sky, lights, fog and ground, so only this scene is lit.
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        const FString Class = It->GetClass()->GetName();
        bool bConflict = Class.Contains(TEXT("Landscape")) || Class.Contains(TEXT("Sky")) || Class.Contains(TEXT("StaticMeshActor"));
        TInlineComponentArray<UActorComponent*> Parts(*It);
        for (UActorComponent* C : Parts)
            bConflict |= C->IsA<USkyAtmosphereComponent>() || C->IsA<UVolumetricCloudComponent>() || C->IsA<ULightComponentBase>() || C->IsA<UExponentialHeightFogComponent>();
        if (bConflict && !It->IsTemporarilyHiddenInEditor()) { It->SetIsTemporarilyHiddenInEditor(true); Hidden.Add(*It); }
    }

    FActorSpawnParameters SP; SP.ObjectFlags = RF_Transient; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AActor* A = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
    ADirectionalLight* SunActor = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
    if (!A || !SunActor) return;
    Owned = A; OwnedSun = SunActor;
    A->SetActorLabel(TEXT("PlanetCloudCompare"));
    USceneComponent* Root = NewObject<USceneComponent>(A); A->SetRootComponent(Root); Root->RegisterComponent();
    auto Add = [&](USceneComponent* C) { C->SetupAttachment(Root); C->RegisterComponent(); A->AddInstanceComponent(C); };

    UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent());
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetIntensity(O.Num(TEXT("lux"), 10.0)); Sun->SetLightSourceAngle(0.53f);
    Sun->SetAtmosphereSunLight(true); Sun->SetAtmosphereSunLightIndex(0);
    // Light on the ground dims and reddens with the real path through the air, and clouds shade it.
    Sun->bPerPixelAtmosphereTransmittance = true;
    Sun->bCastCloudShadows = true; Sun->CloudShadowStrength = 1.0f; Sun->CloudShadowOnSurfaceStrength = 1.0f; Sun->CloudShadowExtent = 150.0f;
    Sun->CastRaytracedShadow = ECastRayTracedShadow::Disabled;
    Sun->MarkRenderStateDirty();
    // sunyaw is where the sun stands, seen from the origin; its light travels the other way.
    SunActor->SetActorRotation(FRotator(-O.Num(TEXT("sun"), 30.0), O.Num(TEXT("sunyaw"), 60.0) + 180.0, 0.0));

    USkyAtmosphereComponent* Sky = NewObject<USkyAtmosphereComponent>(A);
    Sky->SetBottomRadius(float(RadiusKm)); Add(Sky);
    USkyLightComponent* SkyLight = NewObject<USkyLightComponent>(A);
    SkyLight->SetMobility(EComponentMobility::Movable); SkyLight->bRealTimeCapture = true; Add(SkyLight);
    Add(MakeGround(A));
    if (CloudMat)
    {
        UVolumetricCloudComponent* Cloud = NewObject<UVolumetricCloudComponent>(A);
        Cloud->LayerBottomAltitude = float(Layer.X); Cloud->LayerHeight = float(Layer.Y);
        // The defaults stop at 350 km from the camera, short of a 400 km orbit.
        Cloud->TracingStartMaxDistance = 3000.0f; Cloud->TracingMaxDistance = float(O.Num(TEXT("trace"), 120.0));
        Cloud->bUsePerSampleAtmosphericLightTransmittance = true;
        Cloud->ViewSampleCountScale = float(O.Num(TEXT("samples"), 1.0)); Cloud->ShadowViewSampleCountScale = float(O.Num(TEXT("shadowsamples"), 1.0));
        Cloud->SetMaterial(CloudMat);
        Add(Cloud);
    }

    const FVector2D At = O.Pair(TEXT("at"), FVector2D::ZeroVector);
    // Straight up from the ground point under the camera, on the curved planet.
    const FVector Up = FVector(At.X, At.Y, FMath::Sqrt(RadiusKm * RadiusKm - At.SizeSquared())) / RadiusKm;
    const FVector Eye = (Up * (RadiusKm + O.Num(TEXT("alt"), 0.1)) - FVector(0, 0, RadiusKm)) * KmToCm;
    const FRotator Look(O.Num(TEXT("pitch"), 0.0), O.Num(TEXT("yaw"), 0.0), 0.0);
    for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
        if (Client && Client->IsPerspective() && Client->Viewport)
        {
            FString Wide, High;
            if (O.Text(TEXT("res")).Split(TEXT("x"), &Wide, &High))
                static_cast<FSceneViewport*>(Client->Viewport)->SetFixedViewportSize(FCString::Atoi(*Wide), FCString::Atoi(*High));
            Client->ExposureSettings.bFixed = true; Client->ExposureSettings.FixedEV100 = O.Num(TEXT("ev"), 1.5);
            Client->SetGameView(true); Client->SetRealtime(true);
            Client->ViewFOV = Client->FOVAngle = O.Num(TEXT("fov"), 70.0);
            Client->SetViewLocation(Eye); Client->SetViewRotation(Look); Client->Invalidate();
        }
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    if (!bWasDirty) World->GetOutermost()->SetDirtyFlag(false);
    UE_LOG(LogPlanetClouds, Display, TEXT("CloudCompare: ready, layer %.2f km + %.2f km, eye %.2f km, options: %s"), Layer.X, Layer.Y, O.Num(TEXT("alt"), 0.1), *FString::Join(Args, TEXT(" ")));
}
}

void RegisterPlanetCloudCompareSpike()
{
    CloudCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("PlanetCompiler.CloudCompare"),
        TEXT("Draw Cloud Lab's cloud shapes or Unreal's own clouds in one shared planet scene: lab=<file.cloud> | own=<material> | none | clear [options]."),
        FConsoleCommandWithArgsDelegate::CreateStatic(&RunCloudCompare));
}

void UnregisterPlanetCloudCompareSpike()
{
    Clear();
    if (CloudCommand) IConsoleManager::Get().UnregisterConsoleObject(CloudCommand);
    CloudCommand = nullptr;
}
