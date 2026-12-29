// PlanetCompiler.GasVolumeSpike <file.gvol> [options]
// Development spike: loads one baked gas object from labs/volume-lab straight into Unreal volume
// textures and draws it with a ray march in an unlit translucent material (GasMarch.ush), with
// solid test shapes standing in for ships. It answers one question: do Volume Lab bakes work in
// Unreal on this Mac, and what does that gain? It is not the final importer: nothing is saved as
// an asset, and the file format is still open. Run again to replace.
// Options: noship, nogas (solid shapes only, for timing), palette=<name>, steps=<n>,
// yaw=<radians>, pitch=<radians>, dist=<volume units>, size=<cm per volume unit>,
// res=<width>x<height> (exact viewport size in pixels, for captures and timing),
// ev=<EV100> (fixed exposure, no eye adaptation, no editor overlays),
// hv (draw with Unreal's own Heterogeneous Volume renderer and real lights at the bake's stars
// instead of our ray march and baked light), stars=<candela>, lamp=<candela> (a ship's lamp in the gas).
#include "Components/HeterogeneousVolumeComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "LevelEditorViewport.h"
#include "Logging/LogMacros.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ShaderCompiler.h"
#include "Slate/SceneViewport.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlanetGasSpike, Log, All);

namespace
{
constexpr int32 Block = 4;  // Cells per side of one skip block; same as the web viewer.
IConsoleObject* GasCommand = nullptr;
TWeakObjectPtr<AActor> Owned;
TArray<TStrongObjectPtr<UObject>> Kept;  // Textures and materials, alive as long as the spike.

struct FGvol
{
    TSharedPtr<FJsonObject> Header;
    FIntVector Grid, LightGrid;
    TArray<uint8> Main;   // RGBA
    TArray<uint8> Light;  // RGB
};

FVector3f Vec3(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
{
    const TArray<TSharedPtr<FJsonValue>>& V = O->GetArrayField(Key);
    return FVector3f(V[0]->AsNumber(), V[1]->AsNumber(), V[2]->AsNumber());
}

// Undoes toPlanes() in labs/volume-lab/src/format.mjs: planes of row-to-row differences.
void FromPlanes(const uint8* In, int64 Bytes, int32 Channels, int32 Nx, TArray<uint8>& Out)
{
    const int64 N = Bytes / Channels;
    Out.SetNumUninitialized(Bytes);
    for (int32 C = 0; C < Channels; C++)
    {
        uint8 Prev = 0;
        for (int64 I = 0; I < N; I++)
        {
            if (I % Nx == 0) Prev = 0;
            Prev = uint8(Prev + *In++);
            Out[I * Channels + C] = Prev;
        }
    }
}

bool LoadGvol(const FString& Path, FGvol& Out, FString& Error)
{
    TArray<uint8> File;
    if (!FFileHelper::LoadFileToArray(File, *Path)) { Error = TEXT("cannot read ") + Path; return false; }
    if (File.Num() < 8 || FMemory::Memcmp(File.GetData(), "GVOL", 4) != 0) { Error = TEXT("not a .gvol file"); return false; }
    const uint32 HeaderBytes = File[4] | (File[5] << 8) | (File[6] << 16) | (uint32(File[7]) << 24);
    if (HeaderBytes > uint32(File.Num() - 8)) { Error = TEXT("truncated .gvol header"); return false; }
    const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(File.GetData() + 8), HeaderBytes);
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(FString(Text.Length(), Text.Get()));
    if (!FJsonSerializer::Deserialize(Reader, Out.Header) || !Out.Header.IsValid()) { Error = TEXT("bad .gvol header"); return false; }
    if (Out.Header->GetIntegerField(TEXT("version")) != 1) { Error = TEXT("unsupported .gvol version"); return false; }
    auto Dims = [&](const TCHAR* Key) { const FVector3f V = Vec3(Out.Header, Key); return FIntVector(V.X, V.Y, V.Z); };
    Out.Grid = Dims(TEXT("grid"));
    Out.LightGrid = Dims(TEXT("lightGrid"));
    const int64 MainBytes = int64(Out.Grid.X) * Out.Grid.Y * Out.Grid.Z * 4;
    const int64 LightBytes = int64(Out.LightGrid.X) * Out.LightGrid.Y * Out.LightGrid.Z * 3;
    if (MainBytes <= 0 || LightBytes <= 0 || MainBytes + LightBytes > MAX_int32) { Error = TEXT("bad .gvol grid size"); return false; }
    TArray<uint8> Raw;
    Raw.SetNumUninitialized(MainBytes + LightBytes);
    if (!FCompression::UncompressMemory(NAME_Zlib, Raw.GetData(), Raw.Num(), File.GetData() + 8 + HeaderBytes, File.Num() - 8 - HeaderBytes))
    { Error = TEXT("cannot inflate .gvol payload"); return false; }
    FromPlanes(Raw.GetData(), MainBytes, 4, Out.Grid.X, Out.Main);
    FromPlanes(Raw.GetData() + MainBytes, LightBytes, 3, Out.LightGrid.X, Out.Light);
    return true;
}

// Per 4x4x4 block: R = distance in blocks to the nearest gas (0 = holds gas), G = 255 where the
// gas is smooth thin haze that can take long steps. Ports of buildSkip and buildHaze.
TArray<uint8> BuildSkipRgba(const FGvol& V, int32 ThinDust, FIntVector& D)
{
    const FIntVector G = V.Grid;
    D = FIntVector((G.X + 3) / Block, (G.Y + 3) / Block, (G.Z + 3) / Block);
    const int32 Count = D.X * D.Y * D.Z;
    auto At = [&](int32 I, int32 J, int32 K) { return (K * D.Y + J) * D.X + I; };
    TArray<uint8> Dist, Lo, Hi, Out;
    Dist.Init(32, Count); Lo.Init(255, Count * 4); Hi.Init(0, Count * 4); Out.Init(0, Count * 4);
    int64 O = 0;
    for (int32 K = 0; K < G.Z; K++) for (int32 J = 0; J < G.Y; J++) for (int32 I = 0; I < G.X; I++, O += 4)
    {
        const int32 B = At(I / Block, J / Block, K / Block) * 4;
        bool bAny = false;
        for (int32 C = 0; C < 4; C++)
        {
            const uint8 X = V.Main[O + C];
            bAny |= X != 0; Lo[B + C] = FMath::Min(Lo[B + C], X); Hi[B + C] = FMath::Max(Hi[B + C], X);
        }
        if (!bAny) continue;
        for (int32 Di : {-2, 2}) for (int32 Dj : {-2, 2}) for (int32 Dk : {-2, 2})
        {
            const int32 X = (I + Di) >> 2, Y = (J + Dj) >> 2, Z = (K + Dk) >> 2;
            if (X >= 0 && Y >= 0 && Z >= 0 && X < D.X && Y < D.Y && Z < D.Z) Dist[At(X, Y, Z)] = 0;
        }
    }
    for (int32 Dir : {1, -1})
        for (int32 Q = 0; Q < Count; Q++)
        {
            const int32 P = Dir > 0 ? Q : Count - 1 - Q, I = P % D.X, J = (P / D.X) % D.Y, K = P / (D.X * D.Y);
            if (!Dist[P]) continue;
            for (int32 C = -1; C <= 1; C++) for (int32 B = -1; B <= 1; B++) for (int32 A = -1; A <= 1; A++)
            {
                if ((C * 9 + B * 3 + A) * Dir >= 0) continue;
                const int32 X = I + A, Y = J + B, Z = K + C;
                if (X >= 0 && Y >= 0 && Z >= 0 && X < D.X && Y < D.Y && Z < D.Z)
                    Dist[P] = FMath::Min<int32>(Dist[P], Dist[At(X, Y, Z)] + 1);
            }
        }
    for (int32 K = 0; K < D.Z; K++) for (int32 J = 0; J < D.Y; J++) for (int32 I = 0; I < D.X; I++)
    {
        bool bHaze = true;
        for (int32 C = 0; C < 4 && bHaze; C++)
        {
            int32 A = 255, Z = 0;
            for (int32 W = FMath::Max(0, K - 1); W <= FMath::Min(D.Z - 1, K + 1); W++)
                for (int32 U = FMath::Max(0, J - 1); U <= FMath::Min(D.Y - 1, J + 1); U++)
                    for (int32 T = FMath::Max(0, I - 1); T <= FMath::Min(D.X - 1, I + 1); T++)
                    { const int32 B = At(T, U, W) * 4 + C; A = FMath::Min<int32>(A, Lo[B]); Z = FMath::Max<int32>(Z, Hi[B]); }
            if (Z - FMath::Max(A, 40) > 48 || (C == 3 && Z > ThinDust)) bHaze = false;
        }
        const int32 P = At(I, J, K);
        Out[P * 4] = Dist[P]; Out[P * 4 + 1] = bHaze ? 255 : 0; Out[P * 4 + 3] = 255;
    }
    return Out;
}

// Repeating 48-cube noise, same recipe and seed as the web viewer.
TArray<uint8> BuildNoiseRgba(int32 N)
{
    uint32 S = 1847;
    auto Rand = [&] { S += 0x6d2b79f5u; uint32 T = (S ^ (S >> 15)) * (1u | S); T = (T + (T ^ (T >> 7)) * (61u | T)) ^ T; return double(T ^ (T >> 14)) / 4294967296.0; };
    TArray<float> Acc; Acc.Init(0.0f, N * N * N * 4);
    const int32 CellCounts[] = {6, 12, 24}; const float Amps[] = {1.0f, 0.55f, 0.3f};
    for (int32 Oct = 0; Oct < 3; Oct++)
    {
        const int32 Cells = CellCounts[Oct];
        TArray<float> Lat; Lat.SetNumUninitialized(Cells * Cells * Cells * 4);
        for (float& L : Lat) L = float(Rand() * 2.0 - 1.0);
        auto At = [&](int32 I, int32 J, int32 K, int32 C) { return Lat[(((K % Cells) * Cells + J % Cells) * Cells + I % Cells) * 4 + C]; };
        auto Ease = [](float F) { return F * F * (3.0f - 2.0f * F); };
        for (int32 K = 0; K < N; K++) for (int32 J = 0; J < N; J++) for (int32 I = 0; I < N; I++)
        {
            const float X = float(I) / N * Cells, Y = float(J) / N * Cells, Z = float(K) / N * Cells;
            const int32 A = X, B = Y, C = Z;
            const float U = Ease(X - A), V = Ease(Y - B), W = Ease(Z - C);
            for (int32 Q = 0; Q < 4; Q++)
            {
                auto F = [&](int32 Kk) { return FMath::Lerp(FMath::Lerp(At(A, B, Kk, Q), At(A + 1, B, Kk, Q), U), FMath::Lerp(At(A, B + 1, Kk, Q), At(A + 1, B + 1, Kk, Q), U), V); };
                Acc[((K * N + J) * N + I) * 4 + Q] += Amps[Oct] * FMath::Lerp(F(C), F(C + 1), W);
            }
        }
    }
    TArray<uint8> Out; Out.SetNumUninitialized(Acc.Num());
    for (int32 I = 0; I < Acc.Num(); I++) Out[I] = uint8(FMath::Clamp(FMath::RoundToInt((Acc[I] * 0.62f + 0.5f) * 255.0f), 0, 255));
    return Out;
}

UVolumeTexture* MakeTexture(const TCHAR* Name, const TArray<uint8>& Rgba, FIntVector D, bool bLinear, bool bWrap)
{
    UVolumeTexture* T = UVolumeTexture::CreateTransient(D.X, D.Y, D.Z, PF_B8G8R8A8, MakeUniqueObjectName(GetTransientPackage(), UVolumeTexture::StaticClass(), Name));
    if (!T) return nullptr;
    T->SRGB = false;
    T->NeverStream = true;
    T->Filter = bLinear ? TF_Bilinear : TF_Nearest;
    T->AddressMode = bWrap ? TA_Wrap : TA_Clamp;
    FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
    uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    for (int64 I = 0; I < Rgba.Num(); I += 4)  // The pixel format stores blue first.
    { Data[I] = Rgba[I + 2]; Data[I + 1] = Rgba[I + 1]; Data[I + 2] = Rgba[I]; Data[I + 3] = Rgba[I + 3]; }
    Mip.BulkData.Unlock();
    T->UpdateResource();
    Kept.Emplace(T);
    return T;
}

FString Hlsl(FVector3f V) { return FString::Printf(TEXT("float3(%.8g,%.8g,%.8g)"), V.X, V.Y, V.Z); }

// Unreal is left-handed, Z up; the bake is right-handed, Y up. Bake (x, y, z) = Unreal (Y, Z, -X).
FVector ToUnreal(FVector3f P) { return FVector(-P.Z, P.X, P.Y); }

UMaterial* MakeGasMaterial(UVolumeTexture* Main, UVolumeTexture* Light, UVolumeTexture* Skip, UVolumeTexture* Noise, const FString& Settings)
{
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), TEXT("PlanetSpikeGas")), RF_Transient);
    Mat->BlendMode = BLEND_AlphaComposite;  // Premultiplied: adds the gas's light, hides by its dust.
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;           // Only back faces draw (see the code below), so the camera can be inside.
    Mat->bDisableDepthTest = true;  // The march stops at solid surfaces itself.
    auto Add = [&](auto* E) { Mat->GetExpressionCollection().AddExpression(E); return E; };
    auto* March = Add(NewObject<UMaterialExpressionCustom>(Mat));
    March->OutputType = CMOT_Float4;
    March->Description = TEXT("GasMarch");
    March->IncludeFilePaths.Add(TEXT("/PlanetCore/GasMarch.ush"));
    March->Inputs.Reset();
    auto In = [&](const TCHAR* Name, UMaterialExpression* E) { FCustomInput& I = March->Inputs.AddDefaulted_GetRef(); I.InputName = Name; I.Input.Connect(0, E); };
    auto Tex = [&](const TCHAR* Name, UVolumeTexture* T) {
        auto* E = Add(NewObject<UMaterialExpressionTextureObject>(Mat));
        E->Texture = T; E->SamplerType = SAMPLERTYPE_LinearColor; In(Name, E); };
    Tex(TEXT("MainT"), Main); Tex(TEXT("LightT"), Light); Tex(TEXT("SkipT"), Skip); Tex(TEXT("NoiseT"), Noise);
    auto Local = [&](const TCHAR* Name, UMaterialExpression* World) {
        auto* X = Add(NewObject<UMaterialExpressionTransformPosition>(Mat));
        X->TransformSourceType = TRANSFORMPOSSOURCE_World; X->TransformType = TRANSFORMPOSSOURCE_Local;
        X->Input.Connect(0, World); In(Name, X); };
    Local(TEXT("PixelLocal"), Add(NewObject<UMaterialExpressionWorldPosition>(Mat)));
    Local(TEXT("EyeLocal"), Add(NewObject<UMaterialExpressionCameraPositionWS>(Mat)));
    In(TEXT("SolidDepth"), Add(NewObject<UMaterialExpressionSceneDepth>(Mat)));
    In(TEXT("FaceDepth"), Add(NewObject<UMaterialExpressionPixelDepth>(Mat)));
    March->Code = FString::Printf(TEXT(
        "if (Parameters.TwoSidedSign > 0) return 0;\n"
        "FGasSettings G;\n%s"
        // The engine cube is 100 units wide. Its local axes are Unreal's; swap to the bake's.
        "float3 P = float3(PixelLocal.y, PixelLocal.z, -PixelLocal.x) / 50.0 * G.Half;\n"
        "float3 E = float3(EyeLocal.y, EyeLocal.z, -EyeLocal.x) / 50.0 * G.Half;\n"
        "float Len = length(P - E);\n"
        "G.Pixel = 2.0 * View.ClipToView[1][1] * View.ViewSizeAndInvSize.w;\n"
        "float Noise01 = frac(InterleavedGradientNoise(Parameters.SvPosition.xy, 0) + (View.StateFrameIndex %% 64) * 0.61803399);\n"
        // Both depths are along the view axis, so their ratio scales the length of this ray.
        "return GasMarch(MainT, MainTSampler, LightT, LightTSampler, SkipT, SkipTSampler, NoiseT, NoiseTSampler,\n"
        "    G, E, (P - E) / Len, Len * SolidDepth / FaceDepth, Noise01);\n"), *Settings);
    auto Mask = [&](bool bAlpha) {
        auto* M = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
        M->R = M->G = M->B = !bAlpha; M->A = bAlpha; M->Input.Connect(0, March); return M; };
    Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Mask(false));
    Mat->GetEditorOnlyData()->Opacity.Connect(0, Mask(true));
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    Kept.Emplace(Mat);
    return Mat;
}

// The same textures as a volume-domain material for Unreal's Heterogeneous Volume component. Unreal
// marches it and lights it, so there is no baked light, skip map or fine detail here.
UMaterial* MakeHvMaterial(UVolumeTexture* Main, const FString& Settings, double Size)
{
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), TEXT("PlanetSpikeHv")), RF_Transient);
    Mat->MaterialDomain = MD_Volume;
    Mat->BlendMode = BLEND_Additive;
    auto Add = [&](auto* E) { Mat->GetExpressionCollection().AddExpression(E); return E; };
    auto* Where = Add(NewObject<UMaterialExpressionWorldPosition>(Mat));
    auto* Tex = Add(NewObject<UMaterialExpressionTextureObject>(Mat));
    Tex->Texture = Main; Tex->SamplerType = SAMPLERTYPE_LinearColor;
    auto Code = [&](const TCHAR* Result) {
        auto* C = Add(NewObject<UMaterialExpressionCustom>(Mat));
        C->OutputType = CMOT_Float3; C->IncludeFilePaths.Add(TEXT("/PlanetCore/GasMarch.ush")); C->Inputs.Reset();
        FCustomInput& A = C->Inputs.AddDefaulted_GetRef(); A.InputName = TEXT("MainT"); A.Input.Connect(0, Tex);
        FCustomInput& B = C->Inputs.AddDefaulted_GetRef(); B.InputName = TEXT("W"); B.Input.Connect(0, Where);
        // The spike's actor sits at the world origin. Unreal wants light and dust per centimetre.
        C->Code = FString::Printf(TEXT("FGasSettings G;\n%sconst float Size = %.8g;\nfloat3 P = float3(W.y, W.z, -W.x) / Size;\n"
            "float4 M = MainT.SampleLevel(MainTSampler, P / G.Half * 0.5 + 0.5, 0);\n%s"), *Settings, Size, Result);
        return C; };
    Mat->GetEditorOnlyData()->SubsurfaceColor.Connect(0, Code(TEXT("return GasUnlog(M.aaa, G.DustMax.xxx).x * G.Density * GAS_DUST_RGB / Size;")));
    Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Code(TEXT("float3 E = GasUnlog(M.rgb, G.EmitMax); return (G.Palette0 * E.r + G.Palette1 * E.g + G.Palette2 * E.b) * G.Exposure / Size;")));
    auto* Albedo = Add(NewObject<UMaterialExpressionConstant3Vector>(Mat));
    Albedo->Constant = FLinearColor(0.8f, 0.8f, 0.8f);
    Mat->GetEditorOnlyData()->BaseColor.Connect(0, Albedo);
    bool bRecompile = false;
    Mat->SetMaterialUsage(bRecompile, MATUSAGE_HeterogeneousVolumes);
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    Kept.Emplace(Mat);
    return Mat;
}

// Self-lit flat colour, so the test shapes need no lights in the level.
UMaterial* MakeSolid(FLinearColor Color)
{
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), TEXT("PlanetSpikeSolid")), RF_Transient);
    Mat->SetShadingModel(MSM_Unlit);
    auto* C = NewObject<UMaterialExpressionConstant3Vector>(Mat);
    C->Constant = Color;
    Mat->GetExpressionCollection().AddExpression(C);
    Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, C);
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    Kept.Emplace(Mat);
    return Mat;
}

void Clear()
{
    if (Owned.IsValid() && Owned->GetWorld()) Owned->GetWorld()->EditorDestroyActor(Owned.Get(), false);
    Owned.Reset();
    Kept.Reset();
}

void RunGasSpike(const TArray<FString>& Args)
{
    if (Args.IsEmpty() || !GEditor) { UE_LOG(LogPlanetGasSpike, Error, TEXT("usage: PlanetCompiler.GasVolumeSpike <file.gvol> [options]")); return; }
    const double Start = FPlatformTime::Seconds();
    FGvol V; FString Error;
    if (!LoadGvol(Args[0], V, Error)) { UE_LOG(LogPlanetGasSpike, Error, TEXT("GasVolumeSpike: %s"), *Error); return; }
    const double LoadedMs = (FPlatformTime::Seconds() - Start) * 1000.0;
    Clear();
    auto Has = [&](const TCHAR* Flag) { return Args.Contains(Flag); };
    auto Opt = [&](const TCHAR* Key, FString Default) { for (const FString& A : Args) if (A.StartsWith(FString(Key) + TEXT("="))) return A.Mid(FCString::Strlen(Key) + 1); return Default; };
    const TSharedPtr<FJsonObject> H = V.Header, Look = H->GetObjectField(TEXT("look")), View = Look->GetObjectField(TEXT("view"));
    auto Num = [&](const TCHAR* Key, double Default) { const FString S = Opt(Key, TEXT("")); return S.IsEmpty() ? Default : FCString::Atod(*S); };
    const double Size = Num(TEXT("size"), 1000.0);  // Unreal units per volume unit.

    const FVector3f Half = Vec3(H, TEXT("half"));
    const double Voxel = 2.0 / FMath::Max3(V.Grid.X, V.Grid.Y, V.Grid.Z), DustMax = H->GetNumberField(TEXT("dustMax"));
    const double Thin = FMath::Min(0.06 / (3.0 * Voxel), DustMax);
    const int32 ThinByte = DustMax > 0.0 ? FMath::RoundToInt(FMath::Loge(1.0 + Thin / DustMax * 255.0) / FMath::Loge(256.0) * 255.0) : 0;
    FIntVector SkipDims;
    const TArray<uint8> SkipData = BuildSkipRgba(V, ThinByte, SkipDims);
    TArray<uint8> LightRgba; LightRgba.SetNumUninitialized(V.Light.Num() / 3 * 4);
    for (int32 I = 0, O = 0; I < V.Light.Num(); I += 3, O += 4) { LightRgba[O] = V.Light[I]; LightRgba[O + 1] = V.Light[I + 1]; LightRgba[O + 2] = V.Light[I + 2]; LightRgba[O + 3] = 255; }
    UVolumeTexture* Main = MakeTexture(TEXT("GasMain"), V.Main, V.Grid, true, false);
    UVolumeTexture* Light = MakeTexture(TEXT("GasLight"), LightRgba, V.LightGrid, true, false);
    UVolumeTexture* Skip = MakeTexture(TEXT("GasSkip"), SkipData, SkipDims, false, false);
    UVolumeTexture* Noise = MakeTexture(TEXT("GasNoise"), BuildNoiseRgba(48), FIntVector(48), true, true);
    if (!Main || !Light || !Skip || !Noise) { UE_LOG(LogPlanetGasSpike, Error, TEXT("GasVolumeSpike: could not create volume textures")); return; }

    const FString Palette = Opt(TEXT("palette"), Look->GetStringField(TEXT("palette")));
    const TArray<TSharedPtr<FJsonValue>>* Colors = nullptr;
    if (!H->GetObjectField(TEXT("palettes"))->TryGetArrayField(Palette, Colors) || Colors->Num() != 3)
    { UE_LOG(LogPlanetGasSpike, Error, TEXT("GasVolumeSpike: no palette %s"), *Palette); return; }
    auto Color = [&](int32 I) { const auto& C = (*Colors)[I]->AsArray(); return FVector3f(C[0]->AsNumber(), C[1]->AsNumber(), C[2]->AsNumber()); };
    double Scatter = 1.0; Look->TryGetNumberField(TEXT("scatter"), Scatter);
    const FString Settings = FString::Printf(
        TEXT("G.Half=%s; G.EmitMax=%s; G.DustMax=%.8g; G.LightMax=%.8g; G.Voxel=%.8g; G.SkipCell=%.8g;\nG.Palette0=%s; G.Palette1=%s; G.Palette2=%s;\nG.Exposure=%.8g; G.Density=%.8g; G.Scatter=%.8g; G.Detail=%.8g; G.DetailScale=%.8g; G.MaxSteps=%d;\n"),
        *Hlsl(Half), *Hlsl(Vec3(H, TEXT("emitMax"))), DustMax, H->GetNumberField(TEXT("lightMax")), Voxel, Voxel * Block,
        *Hlsl(Color(0)), *Hlsl(Color(1)), *Hlsl(Color(2)),
        Look->GetNumberField(TEXT("exposure")), Look->GetNumberField(TEXT("density")), Scatter, Look->GetNumberField(TEXT("detail")), Look->GetNumberField(TEXT("detailScale")), int32(Num(TEXT("steps"), 512)));

    UWorld* World = GEditor->GetEditorWorldContext().World();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!World || !Cube || !Sphere) { UE_LOG(LogPlanetGasSpike, Error, TEXT("GasVolumeSpike: no world or basic shapes")); return; }
    const bool bWasDirty = World->GetOutermost()->IsDirty();
    FActorSpawnParameters Params; Params.ObjectFlags = RF_Transient;
    AActor* A = World->SpawnActor<AActor>(Params);
    A->SetActorLabel(TEXT("PlanetGasVolumeSpike"));
    USceneComponent* Root = NewObject<USceneComponent>(A); A->SetRootComponent(Root); Root->RegisterComponent();
    auto Part = [&](UStaticMesh* Mesh, UMaterialInterface* Mat, FVector At, FVector Scale, FRotator Turn = FRotator::ZeroRotator) {
        UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
        C->SetStaticMesh(Mesh); C->SetMaterial(0, Mat); C->SetCastShadow(false); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetupAttachment(Root); C->SetRelativeLocationAndRotation(At, Turn); C->SetRelativeScale3D(Scale); C->RegisterComponent(); A->AddInstanceComponent(C); };
    auto Lamp = [&](FVector3f At, FLinearColor Tint, double Candela, double Radius) {
        UPointLightComponent* L = NewObject<UPointLightComponent>(A);
        L->SetMobility(EComponentMobility::Movable); L->IntensityUnits = ELightUnits::Candelas; L->Intensity = Candela; L->SetLightColor(Tint);
        L->bCastVolumetricShadow = true;  // Off by default; without it the gas does not shade itself.
        L->AttenuationRadius = Radius * Size; L->SetupAttachment(Root); L->SetRelativeLocation(ToUnreal(At) * Size); L->RegisterComponent(); A->AddInstanceComponent(L); };
    if (Has(TEXT("hv")))
    {
        UHeterogeneousVolumeComponent* C = NewObject<UHeterogeneousVolumeComponent>(A);
        const FIntVector Cells(V.Grid.Z, V.Grid.X, V.Grid.Y);
        C->VolumeResolution = Cells; C->bPivotAtCentroid = true; C->SetCastShadow(true);
        C->SetMaterial(0, MakeHvMaterial(Main, Settings, Size));
        C->SetupAttachment(Root);
        C->SetRelativeScale3D(FVector(Half.Z / Cells.X, Half.X / Cells.Y, Half.Y / Cells.Z) * 2.0 * Size);
        C->RegisterComponent(); A->AddInstanceComponent(C);
        for (const TSharedPtr<FJsonValue>& Star : H->GetArrayField(TEXT("lights")))
        {
            const FVector3f Tint = Vec3(Star->AsObject(), TEXT("color"));
            Lamp(Vec3(Star->AsObject(), TEXT("pos")), FLinearColor(Tint.X, Tint.Y, Tint.Z), Num(TEXT("stars"), 4000.0), 6.0);
        }
        if (Num(TEXT("lamp"), 0.0) > 0.0) Lamp(FVector3f(-0.32f, -0.15f, 0.42f), FLinearColor(1.0f, 0.45f, 0.15f), Num(TEXT("lamp"), 0.0), 2.0);
    }
    else if (!Has(TEXT("nogas"))) Part(Cube, MakeGasMaterial(Main, Light, Skip, Noise, Settings), FVector::ZeroVector, FVector(Half.Z, Half.X, Half.Y) * Size / 50.0);
    if (!Has(TEXT("noship")))
    {
        // A long hull crossing the pillars from front left to back right, so gas must cover one
        // part and not another, and small lights at three depths: in front of the gas, inside it, and behind it.
        Part(Cube, MakeSolid(FLinearColor(0.35f, 0.38f, 0.42f)), ToUnreal(FVector3f(0.0f, 0.0f, 0.0f)) * Size, FVector(1.1, 0.05, 0.05) * Size / 100.0, FRotator(0.0, 50.0, 0.0));
        UMaterial* Bulb = MakeSolid(FLinearColor(6.0f, 5.0f, 3.5f));
        for (float Z : {Half.Z * 1.2f, 0.0f, -Half.Z * 1.2f}) Part(Sphere, Bulb, ToUnreal(FVector3f(0.25f, 0.1f, Z)) * Size, FVector(0.03 * Size / 100.0));
    }
    const double Yaw = Num(TEXT("yaw"), View->GetNumberField(TEXT("yaw"))), Pitch = Num(TEXT("pitch"), View->GetNumberField(TEXT("pitch"))), Dist = Num(TEXT("dist"), View->GetNumberField(TEXT("dist")));
    const TArray<TSharedPtr<FJsonValue>>* TargetArray = nullptr;
    const FVector3f Target = View->TryGetArrayField(TEXT("target"), TargetArray) ? Vec3(View, TEXT("target")) : FVector3f::ZeroVector;
    const FVector3f Eye = Target + FVector3f(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch)) * Dist;
    const FVector EyeW = ToUnreal(Eye) * Size, TargetW = ToUnreal(Target) * Size;
    // The bake's field of view is vertical; the editor's is horizontal, so convert per viewport.
    for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
        if (Client && Client->IsPerspective() && Client->Viewport)
        {
            FString Wide, High;
            if (Opt(TEXT("res"), TEXT("")).Split(TEXT("x"), &Wide, &High))
                static_cast<FSceneViewport*>(Client->Viewport)->SetFixedViewportSize(FCString::Atoi(*Wide), FCString::Atoi(*High));
            if (!Opt(TEXT("ev"), TEXT("")).IsEmpty())
            {
                Client->ExposureSettings.bFixed = true;
                Client->ExposureSettings.FixedEV100 = Num(TEXT("ev"), 0.0);
                Client->SetGameView(true);
                Client->SetRealtime(true);
            }
            const FIntPoint S = Client->Viewport->GetSizeXY();
            const double Aspect = S.Y > 0 ? double(S.X) / S.Y : 1.6;
            Client->ViewFOV = Client->FOVAngle = FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(View->GetNumberField(TEXT("fov"))) / 2.0) * Aspect));
            Client->SetViewLocation(EyeW);
            Client->SetViewRotation((TargetW - EyeW).Rotation());
            Client->Invalidate();
        }
    Owned = A;
    // Until its shaders are ready the gas draws nothing and the solids draw black.
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    if (!bWasDirty) World->GetOutermost()->SetDirtyFlag(false);
    const FString Json = FString::Printf(TEXT("{\"object\":\"%s\",\"grid\":[%d,%d,%d],\"light_grid\":[%d,%d,%d],\"skip_grid\":[%d,%d,%d],\"load_ms\":%.0f,\"total_ms\":%.0f,\"palette\":\"%s\",\"eye_cm\":[%.1f,%.1f,%.1f],\"rhi\":\"%s\"}"),
        *H->GetStringField(TEXT("id")), V.Grid.X, V.Grid.Y, V.Grid.Z, V.LightGrid.X, V.LightGrid.Y, V.LightGrid.Z, SkipDims.X, SkipDims.Y, SkipDims.Z,
        LoadedMs, (FPlatformTime::Seconds() - Start) * 1000.0, *Palette, EyeW.X, EyeW.Y, EyeW.Z, GDynamicRHI ? GDynamicRHI->GetName() : TEXT("unknown"));
    FFileHelper::SaveStringToFile(Json, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlanetGasVolumeSpike.json")));
    UE_LOG(LogPlanetGasSpike, Display, TEXT("GasVolumeSpike: %s"), *Json);
}
}

void RegisterPlanetGasVolumeSpike()
{
    GasCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("PlanetCompiler.GasVolumeSpike"),
        TEXT("Load a Volume Lab bake into Unreal and ray march it, with solid test shapes: <file.gvol> [options]."),
        FConsoleCommandWithArgsDelegate::CreateStatic(&RunGasSpike));
}

void UnregisterPlanetGasVolumeSpike()
{
    Clear();
    if (GasCommand) IConsoleManager::Get().UnregisterConsoleObject(GasCommand);
    GasCommand = nullptr;
}
