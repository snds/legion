// PlanetCompiler.LitTerrainSpike <master.lwm> [level] [tiles] [lat lon]
// Development spike: builds a patch of World Engine terrain tiles from a baked master as
// ray-traceable dynamic meshes, under a Sky Atmosphere, a sun with the Sun's real 0.53 degree
// disc (soft shadow edges), a real-time sky light and (when its engine material is found) a
// volumetric cloud layer, then points the editor camera at it. It answers one question: does
// our terrain take part in Unreal's hardware ray-traced lighting (Lumen HWRT, ray-traced sun
// shadows) on this Mac? It is not the streaming renderer: tiles are built once on the CPU.
// Without lat/lon it picks the highest coastal range in the master. Run again to replace.
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DirectionalLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "LevelEditorViewport.h"
#include "Logging/LogMacros.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDotProduct.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

THIRD_PARTY_INCLUDES_START
#include "planet/world_master.hpp"
THIRD_PARTY_INCLUDES_END

#include <cmath>
#include <memory>
#include <string>

DEFINE_LOG_CATEGORY_STATIC(LogPlanetLitSpike, Log, All);

namespace
{
using planet::tectonics::Vec3;
IConsoleObject* SpikeCommand = nullptr;
TWeakObjectPtr<AActor> Owned;
TWeakObjectPtr<AActor> OwnedSun;  // The sun is its own light actor (a light component added to the spike actor drew no shadows).
TArray<TWeakObjectPtr<AActor>> Hidden;  // The level's own sky, sun, clouds, fog and ground, hidden while the spike runs.
TStrongObjectPtr<UMaterial> LitVertexColor;
TStrongObjectPtr<UMaterial> RockSurface;
// "levelsun" option: the open level's own directional light lights the spike instead of a
// spawned one. Its rotation is kept here and put back when the spike is rebuilt or unloaded.
TWeakObjectPtr<ADirectionalLight> BorrowedSun;
FRotator BorrowedSunRotation;

void RestoreBorrowedSun()
{
    if (BorrowedSun.IsValid()) BorrowedSun->SetActorRotation(BorrowedSunRotation);
    BorrowedSun.Reset();
}

void RestoreHidden()
{
    for (const TWeakObjectPtr<AActor>& H : Hidden)
        if (H.IsValid()) H->SetIsTemporarilyHiddenInEditor(false);
    Hidden.Reset();
}

// A lit, rough material whose base colour is the vertex colour (the engine's debug vertex
// colour material is unlit, which shows no relief, shading or shadows).
UMaterial* GetLitVertexColor()
{
    if (LitVertexColor.IsValid()) return LitVertexColor.Get();
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), TEXT("PlanetSpikeLitVertexColor"), RF_Transient);
    UMaterialExpressionVertexColor* Vc = NewObject<UMaterialExpressionVertexColor>(Mat);
    UMaterialExpressionConstant* Rough = NewObject<UMaterialExpressionConstant>(Mat);
    Rough->R = 0.85f;
    Mat->GetExpressionCollection().AddExpression(Vc);
    Mat->GetExpressionCollection().AddExpression(Rough);
    Mat->GetEditorOnlyData()->BaseColor.Connect(0, Vc);
    Mat->GetEditorOnlyData()->Roughness.Connect(0, Rough);
    Mat->bUsedWithStaticLighting = false;
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    LitVertexColor.Reset(Mat);
    return Mat;
}

// Option "rockmat": a procedural surface (no image textures). Vertex colour carries weights,
// not colour: R rock (steep ground), G snow, B wet ground. The material varies each surface
// by world position: rock gets broad tone patches (~60 m), near-horizontal strata bands and
// metre-scale speckle; grass gets drier and greener patches; snow a slight grain. This is the
// first step past the flat "clay" look of one colour per vertex; the same three weights are the
// slots a scanned material could later fill.
UMaterial* GetRockSurface()
{
    if (RockSurface.IsValid()) return RockSurface.Get();
    UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), TEXT("PlanetSpikeRockSurface"), RF_Transient);
    auto Add = [&](auto* E) { Mat->GetExpressionCollection().AddExpression(E); return E; };
    auto Const3 = [&](float R, float G, float B) {
        auto* C = Add(NewObject<UMaterialExpressionConstant3Vector>(Mat));
        C->Constant = FLinearColor(R, G, B);
        return C;
    };
    auto Mul = [&](UMaterialExpression* A, UMaterialExpression* B, float ConstB = 1.0f) {
        auto* M = Add(NewObject<UMaterialExpressionMultiply>(Mat));
        M->A.Connect(0, A);
        if (B) M->B.Connect(0, B); else M->ConstB = ConstB;
        return M;
    };
    auto Lerp = [&](UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha, int32 AlphaOut = 0) {
        auto* L = Add(NewObject<UMaterialExpressionLinearInterpolate>(Mat));
        L->A.Connect(0, A); L->B.Connect(0, B); L->Alpha.Connect(AlphaOut, Alpha);
        return L;
    };
    // Gradient noise in 0..1 at a world position scaled per axis (metres in, features of 1/Scale m).
    auto* Wp = Add(NewObject<UMaterialExpressionWorldPosition>(Mat));
    auto* Metres = Mul(Wp, nullptr, 0.01f);
    auto NoiseF = [&](UMaterialExpression* Pos, float Scale, int32 Levels, ENoiseFunction Fn, bool bTurb) {
        auto* N = Add(NewObject<UMaterialExpressionNoise>(Mat));
        N->Position.Connect(0, Pos);
        N->Scale = Scale;
        N->Levels = Levels;
        N->Quality = 1;
        N->NoiseFunction = Fn;
        N->OutputMin = 0.0f;
        N->OutputMax = 1.0f;
        N->bTurbulence = bTurb;
        return N;
    };
    auto Noise = [&](UMaterialExpression* Pos, float Scale, int32 Levels) { return NoiseF(Pos, Scale, Levels, NOISEFUNCTION_GradientALU, false); };
    auto Sum = [&](UMaterialExpression* A, UMaterialExpression* B) {
        auto* E = Add(NewObject<UMaterialExpressionAdd>(Mat));
        E->A.Connect(0, A); E->B.Connect(0, B);
        return E;
    };
    auto Sub = [&](UMaterialExpression* A, UMaterialExpression* B) {
        auto* E = Add(NewObject<UMaterialExpressionSubtract>(Mat));
        E->A.Connect(0, A); E->B.Connect(0, B);
        return E;
    };
    // First Mac run: 3 m speckle and 40x-squashed strata aliased into horizontal streaks over
    // every slope ("brushed metal") at valley distance. Coarser speckle, strata squashed 6x.
    auto* Broad = Noise(Metres, 1.0f / 80.0f, 4);
    auto* Fine = Noise(Metres, 1.0f / 12.0f, 2);
    // Strata: stretch the noise domain 40x horizontally so it varies mostly with height.
    auto* Squash = Const3(1.0f / 6.0f, 1.0f / 6.0f, 1.0f);
    auto* Strata = Noise(Mul(Metres, Squash), 1.0f / 25.0f, 2);
    // Rock tone = 0.6 broad + 0.25 strata + 0.15 fine, saturated.
    auto* T1 = Add(NewObject<UMaterialExpressionAdd>(Mat));
    T1->A.Connect(0, Mul(Broad, nullptr, 0.6f)); T1->B.Connect(0, Mul(Strata, nullptr, 0.25f));
    auto* T2 = Add(NewObject<UMaterialExpressionAdd>(Mat));
    T2->A.Connect(0, T1); T2->B.Connect(0, Mul(Fine, nullptr, 0.15f));
    auto* Tone = Add(NewObject<UMaterialExpressionSaturate>(Mat));
    Tone->Input.Connect(0, T2);
    // Fractured rock (custom HLSL), previewed offline before each Mac run. Three octaves (9 m,
    // 3 m, 1 m) of domain-warped Voronoi cells flattened 1.8x vertically, each cell one planar
    // facet with its own tilt and tone, plus a 0.3-1.2 m roughness gradient. Tried and dropped:
    // noise gradients over Voronoi distance (uniform rounded cells, "hammered metal"); facets
    // with dark joint lines (crazy paving); three joint-set ledges (a woven grid). No functions
    // (macros only): glslang rejects methods of a struct local to the node's function.
    // Output: xyz = slope vector to bend the normal by, w = albedo factor.
    auto* Frac = Add(NewObject<UMaterialExpressionCustom>(Mat));
    Frac->OutputType = CMOT_Float4;
    Frac->Description = TEXT("FracturedRock");
    Frac->Inputs.Empty();
    {
        FCustomInput In;
        In.InputName = TEXT("P");
        In.Input.Connect(0, Metres);
        Frac->Inputs.Add(In);
    }
    Frac->Code = TEXT(R"HLSL(
#define ROCK_HASH(ID, SALT, OUT) { uint3 v_ = uint3((ID) + (SALT)) * 1664525u + 1013904223u; \
    v_.x += v_.y * v_.z; v_.y += v_.z * v_.x; v_.z += v_.x * v_.y; v_ ^= v_ >> 16u; \
    v_.x += v_.y * v_.z; v_.y += v_.z * v_.x; v_.z += v_.x * v_.y; OUT = float3(v_) * (1.0 / 4294967295.0); }
#define ROCK_NOISE3(PIN, SALT, OUT) { float3 p_ = (PIN); float3 i_ = floor(p_), f_ = p_ - i_, u_ = f_ * f_ * (3.0 - 2.0 * f_); OUT = 0; \
    for (int k_ = 0; k_ < 8; ++k_) { int3 c_ = int3(k_ & 1, (k_ >> 1) & 1, k_ >> 2); float3 w_ = lerp(1.0 - u_, u_, float3(c_)); \
    float3 h_; ROCK_HASH(int3(i_) + c_, (SALT), h_) OUT += w_.x * w_.y * w_.z * (h_ * 2.0 - 1.0); } }
float3 G = 0;
float tone = 0.0;
const float S[3] = { 9.0, 3.0, 1.0 };
const float A[3] = { 1.0, 0.5, 0.25 };
for (int o = 0; o < 3; ++o)
{
    // Warped, vertically squashed Voronoi: each cell one planar facet with its own tilt.
    float3 warp;
    ROCK_NOISE3(P / (S[o] * 1.5), 90 + o, warp)
    float3 q = P / S[o] + 0.4 * warp;
    q.z *= 1.8;
    float3 iq = floor(q), fq = q - iq;
    float f1 = 1e9;
    int3 best = int3(0, 0, 0);
    for (int k = 0; k < 27; ++k)
    {
        int3 c = int3(k % 3, (k / 3) % 3, k / 9) - 1;
        int3 id = int3(iq) + c;
        float3 h;
        ROCK_HASH(id, 1048576 + o * 7919, h)
        float3 d = float3(c) + h - fq;
        float dd = dot(d, d);
        if (dd < f1) { f1 = dd; best = id; }
    }
    float3 r;
    ROCK_HASH(best, 2097152 + o * 104729, r)
    r = r * 2.0 - 1.0;
    G += A[o] * 0.9 * r;
    tone += A[o] * 0.25 * r.x;
}
// Surface roughness: gradient of a small fBm by forward differences (5 cm).
float4 fb = 0;
for (int e = 0; e < 4; ++e)
{
    float3 pe = P + 0.05 * float3(e == 1, e == 2, e == 3);
    float3 n1, n2, n3;
    ROCK_NOISE3(pe / 1.2, 200, n1)
    ROCK_NOISE3(pe / 0.6, 201, n2)
    ROCK_NOISE3(pe / 0.3, 202, n3)
    fb[e] = n1.x + 0.5 * n2.x + 0.25 * n3.x;
}
G += 0.12 * (fb.yzw - fb.x) / 0.05;
return float4(G, saturate(0.75 + tone + 0.15 * fb.x));
)HLSL");
    auto* Grad = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
    Grad->Input.Connect(0, Frac);
    Grad->R = Grad->G = Grad->B = true; Grad->A = false;
    auto* Hp = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
    Hp->Input.Connect(0, Frac);
    Hp->A = true; Hp->R = Hp->G = Hp->B = false;
    auto* Rock = Mul(Lerp(Const3(0.045f, 0.042f, 0.038f), Const3(0.19f, 0.175f, 0.155f), Tone),
                     Lerp(Const3(0.4f, 0.4f, 0.4f), Const3(1.3f, 1.3f, 1.3f), Hp));
    auto* Grass = Lerp(Const3(0.035f, 0.07f, 0.025f), Const3(0.11f, 0.11f, 0.05f), Broad);
    auto* Snow = Lerp(Const3(0.70f, 0.72f, 0.76f), Const3(0.88f, 0.90f, 0.93f), Fine);
    auto* Wet = Const3(0.06f, 0.06f, 0.05f);
    auto* Vc = Add(NewObject<UMaterialExpressionVertexColor>(Mat));
    // VertexColor outputs: 0 RGB, 1 R, 2 G, 3 B, 4 A.
    UMaterialExpression* Base = Lerp(Grass, Rock, Vc, 1);
    Base = Lerp(Base, Snow, Vc, 2);
    Base = Lerp(Base, Wet, Vc, 3);
    auto* Rough = Lerp(Const3(0.9f, 0.9f, 0.9f), Const3(0.6f, 0.6f, 0.6f), Vc, 2);
    auto* RoughR = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
    RoughR->Input.Connect(0, Rough);
    RoughR->R = true; RoughR->G = RoughR->B = RoughR->A = false;
    // Perturbed world-space normal: N - k * (gradient minus its part along N), on rock only
    // (vertex colour R), fading out by 600 m so the fine terms never alias into streaks.
    auto* Nv = Add(NewObject<UMaterialExpressionVertexNormalWS>(Mat));
    auto* Along = Add(NewObject<UMaterialExpressionDotProduct>(Mat));
    Along->A.Connect(0, Grad); Along->B.Connect(0, Nv);
    UMaterialExpression* Tangential = Sub(Grad, Mul(Nv, Along));
    auto* Depth = Add(NewObject<UMaterialExpressionPixelDepth>(Mat));
    auto* Near = Add(NewObject<UMaterialExpressionSaturate>(Mat));
    Near->Input.Connect(0, Sum(Mul(Depth, nullptr, -1.0f / 60000.0f), Const3(1, 1, 1)));  // Depth in cm.
    auto* NearR = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
    NearR->Input.Connect(0, Near);
    NearR->R = true; NearR->G = NearR->B = NearR->A = false;
    auto* RockW = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
    RockW->Input.Connect(0, Vc);
    RockW->R = true; RockW->G = RockW->B = RockW->A = false;
    auto* Nn = Add(NewObject<UMaterialExpressionNormalize>(Mat));
    Nn->VectorInput.Connect(0, Sub(Nv, Mul(Tangential, Mul(NearR, RockW))));
    Mat->bTangentSpaceNormal = false;
    Mat->GetEditorOnlyData()->Normal.Connect(0, Nn);
    Mat->GetEditorOnlyData()->BaseColor.Connect(0, Base);
    Mat->GetEditorOnlyData()->Roughness.Connect(0, RoughR);
    Mat->bUsedWithStaticLighting = false;
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    RockSurface.Reset(Mat);
    return Mat;
}

// Weights for GetRockSurface, by the same rules as SurfaceColor: R rock, G snow, B wet.
FLinearColor SurfaceWeights(double HeightM, double WaterM, double Wet, double SlopeCos)
{
    auto Ramp = [](double X, double A, double B) { const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0); return T * T * (3.0 - 2.0 * T); };
    const double Flat = Ramp(SlopeCos, 0.72, 0.92);
    const double RockW = 1.0 - Flat * (1.0 - Ramp(HeightM, 2200.0, 3000.0));
    const double SnowW = Ramp(HeightM, 2500.0, 3100.0) * Ramp(SlopeCos, 0.35, 0.65);  // Snow clings to steeper ground than the colour path allowed (no snow showed).
    const double WetW = Wet * (1.0 - Ramp(HeightM, WaterM + 2.0, WaterM + 12.0));
    return FLinearColor(float(RockW), float(SnowW), float(WetW), 1.0f);
}

FVector3d ToD(const Vec3& V) { return FVector3d(V[0], V[1], V[2]); }

// Rock, grass, sand, snow and water by height, slope and wetness: a stand-in until the
// surface appearance layer exists. Linear colours.
FLinearColor SurfaceColor(double HeightM, double WaterM, double Wet, double SlopeCos)
{
    // Smooth weights, never hard cut-offs: a per-vertex threshold draws its edge along the
    // mesh grid (stair-stepped snow lines in the first mountain run).
    auto Ramp = [](double X, double A, double B) { const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0); return T * T * (3.0 - 2.0 * T); };
    const FLinearColor Rock(0.18f, 0.16f, 0.14f), Grass(0.06f, 0.10f, 0.035f), Sand(0.45f, 0.40f, 0.30f), Snow(0.85f, 0.87f, 0.90f), Water(0.02f, 0.06f, 0.09f);
    const double Flat = Ramp(SlopeCos, 0.72, 0.92);                         // 0 on cliffs, 1 on gentle ground.
    FLinearColor C = FMath::Lerp(Rock, Grass, float(Flat * (1.0 - Ramp(HeightM, 2200.0, 3000.0))));
    C = FMath::Lerp(C, Snow, float(Ramp(HeightM, 2900.0, 3500.0) * Ramp(SlopeCos, 0.55, 0.8)));
    C = FMath::Lerp(C, Sand, float(Wet * (1.0 - Ramp(HeightM, WaterM + 2.0, WaterM + 12.0))));
    return FMath::Lerp(C, Water, float(Wet * (1.0 - Ramp(HeightM, WaterM - 1.0, WaterM + 0.5))));
}

void RunSpike(const TArray<FString>& Args)
{
    using namespace planet::world;
    if (Args.Num() < 1)
    {
        UE_LOG(LogPlanetLitSpike, Error, TEXT("Usage: PlanetCompiler.LitTerrainSpike <master.lwm> [level=11] [tiles=12] [lat lon] [sun elevation degrees=5] [probe levelsun plainspawn noatmosun nosky noskylight nocloud]"));
        return;
    }
    if (!GEditor || GEditor->PlayWorld) { UE_LOG(LogPlanetLitSpike, Error, TEXT("Editor world required")); return; }
    UWorld* World = GEditor->GetEditorWorldContext().World();
    if (!World) return;
    const int32 Level = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 11;
    const int32 Tiles = Args.Num() > 2 ? FMath::Clamp(FCString::Atoi(*Args[2]), 1, 32) : 12;

    const double Start = FPlatformTime::Seconds();
    std::unique_ptr<Master> M;
    try { M = std::make_unique<Master>(read_master(TCHAR_TO_UTF8(*Args[0]))); }
    catch (const std::exception& E) { UE_LOG(LogPlanetLitSpike, Error, TEXT("Cannot read master: %s"), UTF8_TO_TCHAR(E.what())); return; }
    Detail D(*M);
    // Option region=<height.f64> [regionspacing=<m>, default 53]: a square eroded region from
    // planet-erode (rivers, glaciers, rock units, gullies), centred on the patch and added to
    // the master's surface. Its edges are blended to 0 (below), and the tiles under it are
    // subdivided to its spacing.
    TArray<double> Region;
    int32 RegionSize = 0;
    double RegionSpacing = 53.0;
    for (const FString& A : Args)
    {
        if (A.StartsWith(TEXT("region=")))
        {
            TArray<uint8> Bytes;
            if (FFileHelper::LoadFileToArray(Bytes, *A.Mid(7)) && Bytes.Num() % 8 == 0)
            {
                const int32 Count = Bytes.Num() / 8;
                RegionSize = FMath::RoundToInt(FMath::Sqrt(double(Count)));
                if (RegionSize * RegionSize == Count) { Region.SetNumUninitialized(Count); FMemory::Memcpy(Region.GetData(), Bytes.GetData(), Bytes.Num()); }
                else RegionSize = 0;
            }
            if (RegionSize == 0) UE_LOG(LogPlanetLitSpike, Error, TEXT("Cannot read region %s"), *A.Mid(7));
        }
        if (A.StartsWith(TEXT("regionspacing="))) RegionSpacing = FCString::Atod(*A.Mid(14));
    }
    // planet-erode's refined regions keep their belt's heights on the edges (often 1-3 km), so
    // added as-is the region stood as a raised block with cliff sides. Subtract the Coons patch
    // of the four (smoothed) edges, a smooth surface through them, so the region adds only its
    // own relief (peaks come out lower by the edges' height, by design), then taper the last 8% of the width so its slopes
    // ease into the master's surface instead of meeting it in a crease. "regionraw" skips both.
    if (RegionSize > 2 && !Args.Contains(TEXT("regionraw")))
    {
        const int32 Nr = RegionSize, Last = Nr - 1;
        auto V = [&](int32 X, int32 Y) { return Region[Y * Nr + X]; };
        // The four edge profiles, smoothed over about 1 km first: Coons extrudes each edge's
        // profile across the whole square, so any fine relief on an edge would be stamped through
        // the interior as stripes. Smoothed, the subtracted surface carries only broad shape.
        const int32 Rad = FMath::Max(1, FMath::RoundToInt(500.0 / RegionSpacing));
        auto Smooth = [&](auto Get) {
            TArray<double> E, T;
            E.SetNumUninitialized(Nr); T.SetNumUninitialized(Nr);
            for (int32 K = 0; K < Nr; ++K) E[K] = Get(K);
            for (int32 Pass = 0; Pass < 3; ++Pass)
            {
                for (int32 K = 0; K < Nr; ++K)
                {
                    double Sum = 0;
                    for (int32 D = -Rad; D <= Rad; ++D) Sum += E[FMath::Clamp(K + D, 0, Last)];
                    T[K] = Sum / (2 * Rad + 1);
                }
                Swap(E, T);
            }
            return E;
        };
        const TArray<double> Top = Smooth([&](int32 K) { return V(K, 0); }), Bottom = Smooth([&](int32 K) { return V(K, Last); });
        const TArray<double> Left = Smooth([&](int32 K) { return V(0, K); }), Right = Smooth([&](int32 K) { return V(Last, K); });
        const double C00 = 0.5 * (Top[0] + Left[0]), C10 = 0.5 * (Top[Last] + Right[0]);
        const double C01 = 0.5 * (Bottom[0] + Left[Last]), C11 = 0.5 * (Bottom[Last] + Right[Last]);
        TArray<double> Out;
        Out.SetNumUninitialized(Nr * Nr);
        const double Band = 0.08 * Last;
        for (int32 Y = 0; Y < Nr; ++Y)
            for (int32 X = 0; X < Nr; ++X)
            {
                const double U = double(X) / Last, W = double(Y) / Last;
                const double Coons = (1 - W) * Top[X] + W * Bottom[X] + (1 - U) * Left[Y] + U * Right[Y]
                    - ((1 - U) * (1 - W) * C00 + U * (1 - W) * C10 + (1 - U) * W * C01 + U * W * C11);
                const double Edge = FMath::Min(FMath::Min(X, Y), FMath::Min(Last - X, Last - Y));
                const double T = FMath::Clamp(Edge / Band, 0.0, 1.0);
                Out[Y * Nr + X] = (V(X, Y) - Coons) * T * T * (3.0 - 2.0 * T);
            }
        Region = MoveTemp(Out);
    }
    // Bilinear sample at local metres (x east, y north) from the patch centre.
    auto RegionAt = [&](double XM, double YM) -> double {
        if (RegionSize < 2) return 0.0;
        const double Fx = XM / RegionSpacing + 0.5 * (RegionSize - 1), Fy = -YM / RegionSpacing + 0.5 * (RegionSize - 1);  // Row 0 is north.
        if (Fx < 0 || Fy < 0 || Fx > RegionSize - 1 || Fy > RegionSize - 1) return 0.0;
        const int32 Ix = FMath::Min(int32(Fx), RegionSize - 2), Iy = FMath::Min(int32(Fy), RegionSize - 2);
        const double Tx = Fx - Ix, Ty = Fy - Iy;
        auto V = [&](int32 X, int32 Y) { return Region[Y * RegionSize + X]; };
        return (1 - Ty) * ((1 - Tx) * V(Ix, Iy) + Tx * V(Ix + 1, Iy)) + Ty * ((1 - Tx) * V(Ix, Iy + 1) + Tx * V(Ix + 1, Iy + 1));
    };
    // Option nest=<planet-erode out dir>: draw the whole nested bake instead of one square. The
    // dir's nest.txt lists each level, coarsest first: "<file> <cells> <spacing m> <x0 m> <y0 m>",
    // (x0, y0) the centre of cell (0, 0) in metres east and south of the belt's centre. Each finer
    // level replaces the coarser one inside its square, blended over its outer 8% (its edges
    // were fixed to the coarser level's heights, so they already agree). The levels' heights are
    // the ground (the master's surface and water are not drawn), centred on the patch, so the
    // eroded square sits inside its eroded range instead of standing alone in flat land.
    struct FNestLevel { TArray<double> H; int32 N = 0; double Sp = 0, X0 = 0, Y0 = 0; };
    TArray<FNestLevel> Nest;
    for (const FString& A : Args)
    {
        if (!A.StartsWith(TEXT("nest="))) continue;
        const FString Dir = A.Mid(5);
        FString Text;
        if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("nest.txt")))) { UE_LOG(LogPlanetLitSpike, Error, TEXT("Cannot read %s/nest.txt"), *Dir); continue; }
        TArray<FString> Lines;
        Text.ParseIntoArrayLines(Lines);
        for (const FString& Line : Lines)
        {
            TArray<FString> F;
            Line.ParseIntoArrayWS(F);
            if (F.Num() < 5) continue;
            FNestLevel Lv;
            Lv.N = FCString::Atoi(*F[1]); Lv.Sp = FCString::Atod(*F[2]); Lv.X0 = FCString::Atod(*F[3]); Lv.Y0 = FCString::Atod(*F[4]);
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *(Dir / F[0])) || Bytes.Num() != Lv.N * Lv.N * 8) { UE_LOG(LogPlanetLitSpike, Error, TEXT("Cannot read level %s"), *F[0]); continue; }
            Lv.H.SetNumUninitialized(Lv.N * Lv.N);
            FMemory::Memcpy(Lv.H.GetData(), Bytes.GetData(), Bytes.Num());
            Nest.Add(MoveTemp(Lv));
        }
    }
    // Height at local metres (x east, y north) and the finest spacing there (0: no level).
    auto NestAt = [&](double XM, double YM, double& Spacing) -> double {
        double H = 0.0;
        Spacing = 0.0;
        for (const FNestLevel& Lv : Nest)
        {
            const double Fx = (XM - Lv.X0) / Lv.Sp, Fy = (-YM - Lv.Y0) / Lv.Sp;  // Rows run south.
            const int32 Last = Lv.N - 1;
            if (Fx < 0 || Fy < 0 || Fx > Last || Fy > Last) continue;
            const int32 Ix = FMath::Min(int32(Fx), Last - 1), Iy = FMath::Min(int32(Fy), Last - 1);
            const double Tx = Fx - Ix, Ty = Fy - Iy;
            auto V = [&](int32 X, int32 Y) { return Lv.H[Y * Lv.N + X]; };
            const double L = (1 - Ty) * ((1 - Tx) * V(Ix, Iy) + Tx * V(Ix + 1, Iy)) + Ty * ((1 - Tx) * V(Ix, Iy + 1) + Tx * V(Ix + 1, Iy + 1));
            const double T = Spacing == 0.0 ? 1.0 : FMath::Clamp(FMath::Min(FMath::Min(Fx, Fy), FMath::Min(Last - Fx, Last - Fy)) / (0.08 * Last), 0.0, 1.0);
            H = FMath::Lerp(H, L, T * T * (3.0 - 2.0 * T));
            Spacing = Lv.Sp;
        }
        return H;
    };
    const double R = M->radius_m;

    // Target direction: given, or the highest land vertex with ocean within 12 vertices.
    Vec3 Target{1, 0, 0};
    if (Args.Num() > 4 && FCString::Atod(*Args[3]) > -900.0)  // lat -999 = pick automatically.
    {
        const double Lat = FMath::DegreesToRadians(FCString::Atod(*Args[3])), Lon = FMath::DegreesToRadians(FCString::Atod(*Args[4]));
        Target = {std::cos(Lat) * std::cos(Lon), std::cos(Lat) * std::sin(Lon), std::sin(Lat)};
    }
    else
    {
        // The strongest orogeny on land: where the mountain landforms are tallest.
        double Best = -1e9;
        const int32 Side = int32(M->res) + 1;
        for (int32 F = 0; F < 6; ++F)
            for (int32 J = 4; J < Side - 4; J += 2)
                for (int32 I = 4; I < Side - 4; I += 2)
                {
                    const size_t K = M->index(F, I, J);
                    if (M->bedrock_m[K] <= 0.0f || M->land_frac[K] < 0.8f || M->orogeny_m[K] <= Best) continue;
                    Best = M->orogeny_m[K];
                    const std::int64_t Q = lattice_q;
                    Target = key_direction(face_key(F, -Q + 2 * Q * I / M->res, -Q + 2 * Q * J / M->res));
                }
    }
    const FacePoint P = locate_face(Target);
    const std::int64_t N = std::int64_t{1} << Level;
    const std::int64_t Cx = FMath::Clamp<std::int64_t>(std::int64_t((P.s + 1.0) * 0.5 * N), 0, N - 1);
    const std::int64_t Cy = FMath::Clamp<std::int64_t>(std::int64_t((P.t + 1.0) * 0.5 * N), 0, N - 1);

    // Local frame at the patch centre: Z up, X east, Y north; positions in cm relative to the
    // centre's sea-level point, so heights read as altitude and curvature is kept.
    const FVector3d Up = ToD(Target).GetSafeNormal();
    FVector3d East = FVector3d::CrossProduct(FVector3d(0, 0, 1), Up);
    if (East.SizeSquared() < 1e-12) East = FVector3d(1, 0, 0);
    East.Normalize();
    const FVector3d North = FVector3d::CrossProduct(Up, East);
    const FVector3d Origin = Up * R;
    auto Local = [&](const FVector3d& WorldM) {
        const FVector3d V = WorldM - Origin;
        return FVector3d(V.Dot(East), V.Dot(North), V.Dot(Up)) * 100.0;
    };

    if (Owned.IsValid()) { World->EditorDestroyActor(Owned.Get(), false); Owned.Reset(); }
    if (OwnedSun.IsValid()) { World->EditorDestroyActor(OwnedSun.Get(), false); OwnedSun.Reset(); }
    RestoreHidden();
    RestoreBorrowedSun();
    // Options after the sun elevation, in any order, to find what stops sun shadows:
    //   probe       3 km pillar halfway along the view
    //   levelsun    light with the level's own directional light (not hidden, only rotated)
    //   plainspawn  spawn the spike and sun as ordinary actors (not temporary editor actors)
    //   noatmosun   the sun is not the atmosphere's sun light
    //   nosky / noskylight / nocloud   leave out the Sky Atmosphere, sky light or clouds
//   sunyaw=<deg>  sun travel direction relative to the view (default 150)
//   shadowmap  the sun uses shadow maps instead of ray-traced shadows
//   eyedrop=<m>  lower the eye by this much
//   near       eye 80 m above the summit, looking down across the ridges
    TSet<FString> Opt;
    for (int32 I = 6; I < Args.Num(); ++I) Opt.Add(Args[I].ToLower());
    const bool bLevelSun = Opt.Contains(TEXT("levelsun"));
    const bool Dirty = World->GetOutermost()->IsDirty();
    // Hide the open level's own sky, lights, clouds, fog and ground so only the spike lights the
    // scene and no template landscape overlaps the patch.
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        AActor* Other = *It;
        const FString Name = Other->GetClass()->GetName();
        const FString Label = Other->GetActorNameOrLabel();
        bool Conflicts = Name.Contains(TEXT("Landscape")) || Name.Contains(TEXT("Sky")) || Name.Contains(TEXT("Water")) ||
                         Label.Contains(TEXT("Sky")) || Label.Contains(TEXT("Cloud")) || Label.Contains(TEXT("Fog"));
        TInlineComponentArray<UActorComponent*> Comps(Other);
        for (UActorComponent* C : Comps)
            Conflicts = Conflicts || C->IsA<USkyAtmosphereComponent>() || C->IsA<UVolumetricCloudComponent>() || C->IsA<ULightComponentBase>() ||
                        C->IsA<UExponentialHeightFogComponent>();
        if (bLevelSun && !BorrowedSun.IsValid())
            if (ADirectionalLight* DL = Cast<ADirectionalLight>(Other))
            {
                BorrowedSun = DL;
                BorrowedSunRotation = DL->GetActorRotation();
                continue;
            }
        if (Conflicts && !Other->IsTemporarilyHiddenInEditor())
        {
            Other->SetIsTemporarilyHiddenInEditor(true);
            Hidden.Add(Other);
        }
    }
    FActorSpawnParameters SP;
    SP.ObjectFlags = RF_Transient | RF_TextExportTransient;
    SP.bTemporaryEditorActor = true;
    SP.bCreateActorPackage = false;
    SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (Opt.Contains(TEXT("plainspawn"))) { SP.ObjectFlags = RF_Transient; SP.bTemporaryEditorActor = false; }  // Ordinary actors, still never saved.
    AActor* A = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
    if (!A) return;
    USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Root"));
    A->SetRootComponent(Root);
    A->AddInstanceComponent(Root);
    Root->RegisterComponent();
    auto Add = [&](UActorComponent* C) { A->AddInstanceComponent(C); if (auto* S = Cast<USceneComponent>(C)) S->SetupAttachment(Root); C->RegisterComponent(); };

    const bool bRockMat = Args.Contains(TEXT("rockmat"));
    UMaterialInterface* VertexColor = bRockMat ? static_cast<UMaterialInterface*>(GetRockSurface()) : GetLitVertexColor();
    FBox Bounds(ForceInit);
    int32 Components = 0;
    const int32 Side = int32(tile_quads) + 1;
    double PeakM = -1e9;
    FVector3d PeakLocal = FVector3d::ZeroVector;
    int64 Vertices = 0;
    // "flatbase": the master's surface is replaced by 0 m and its water dropped, so only the
    // region's own relief is drawn (to judge the region alone, and that it reaches the mesh).
    const bool bFlatBase = Args.Contains(TEXT("flatbase"));
    int32 RegionTiles = 0, RegionSub = 0;
    double RegionVertexM = 0.0;
    // The lowest ground well inside the finest square (15% margin): the "valley" view looks up
    // from there. Preset views from the peak hid the fine relief (one cone from afar, a smooth
    // summit dome up close); a low view along a valley shows it.
    auto InFinest = [&](double XM, double YM) {
        double X0, Y0, Span;
        if (Nest.Num() > 0) { const FNestLevel& Lv = Nest.Last(); X0 = Lv.X0; Y0 = -Lv.Y0 - (Lv.N - 1) * Lv.Sp; Span = (Lv.N - 1) * Lv.Sp; }
        else if (RegionSize > 1) { Span = (RegionSize - 1) * RegionSpacing; X0 = Y0 = -0.5 * Span; }
        else return false;
        const double M = 0.15 * Span;
        return XM > X0 + M && XM < X0 + Span - M && YM > Y0 + M && YM < Y0 + Span - M;
    };
    double LowM = 1e30;
    FVector3d LowLocal = FVector3d::ZeroVector;
    for (int32 Ty = 0; Ty < Tiles; ++Ty)
        for (int32 Tx = 0; Tx < Tiles; ++Tx)
        {
            const TileKey K{P.face, Level, FMath::Clamp<std::int64_t>(Cx - Tiles / 2 + Tx, 0, N - 1), FMath::Clamp<std::int64_t>(Cy - Tiles / 2 + Ty, 0, N - 1)};
            const TileLayers L = build_tile(D, K);
            UE::Geometry::FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            Mesh.Attributes()->EnablePrimaryColors();
            // Coarse tile grid: directions and layers at the master's vertices.
            TArray<FVector3d> CDir;
            CDir.SetNum(Side * Side);
            for (int32 J = 0; J < Side; ++J)
                for (int32 I = 0; I < Side; ++I) CDir[J * Side + I] = ToD(key_direction(tile_vertex_key(K, I, J))).GetSafeNormal();
            // Tiles under the region are subdivided to at least the region's spacing: at the
            // master's ~69 m vertices a 26.5 m region's gullies vanished entirely.
            int32 Sub = 1;
            if (Nest.Num() > 0)
            {
                // The finest level whose square overlaps the tile sets the spacing (sampling only
                // corners left tiles straddling the 26.5 m square at the 53 m level's density).
                FBox2d TileBox(ForceInit);
                for (int32 C = 0; C < 4; ++C)
                {
                    const FVector3d Flat = Local(CDir[(C / 2) * (Side - 1) * Side + (C % 2) * (Side - 1)] * R) / 100.0;
                    TileBox += FVector2d(Flat.X, Flat.Y);
                }
                double Finest = 1e30;
                for (const FNestLevel& Lv : Nest)
                {
                    const double Span = (Lv.N - 1) * Lv.Sp;
                    const FBox2d LevelBox(FVector2d(Lv.X0, -Lv.Y0 - Span), FVector2d(Lv.X0 + Span, -Lv.Y0));
                    if (TileBox.Intersect(LevelBox)) Finest = FMath::Min(Finest, Lv.Sp);
                }
                const double TileSpacing = (CDir[1] - CDir[0]).Size() * R;
                if (Finest < TileSpacing)
                {
                    Sub = FMath::Clamp(FMath::CeilToInt(TileSpacing / Finest), 1, 8);
                    ++RegionTiles;
                    RegionSub = FMath::Max(RegionSub, Sub);
                    RegionVertexM = RegionVertexM > 0 ? FMath::Min(RegionVertexM, TileSpacing / Sub) : TileSpacing / Sub;
                }
            }
            else if (RegionSize > 1)
            {
                const double Half = 0.5 * (RegionSize - 1) * RegionSpacing;
                FBox2d TileBox(ForceInit);
                for (int32 C = 0; C < 4; ++C)
                {
                    const FVector3d Flat = Local(CDir[(C / 2) * (Side - 1) * Side + (C % 2) * (Side - 1)] * R) / 100.0;
                    TileBox += FVector2d(Flat.X, Flat.Y);
                }
                if (TileBox.Intersect(FBox2d(FVector2d(-Half, -Half), FVector2d(Half, Half))))
                {
                    const double TileSpacing = (CDir[1] - CDir[0]).Size() * R;
                    Sub = FMath::Clamp(FMath::CeilToInt(TileSpacing / RegionSpacing), 1, 8);
                    ++RegionTiles;
                    RegionSub = Sub;
                    RegionVertexM = TileSpacing / Sub;
                }
            }
            const int32 S = (Side - 1) * Sub + 1;
            // Bilinear sample of a coarse per-vertex array at fine vertex (I, J).
            auto Lerp2 = [&](auto Get, int32 I, int32 J) {
                const int32 I0 = FMath::Min(I / Sub, Side - 2), J0 = FMath::Min(J / Sub, Side - 2);
                const double Tx = double(I - I0 * Sub) / Sub, Ty = double(J - J0 * Sub) / Sub;
                return (1 - Ty) * ((1 - Tx) * Get(J0 * Side + I0) + Tx * Get(J0 * Side + I0 + 1)) + Ty * ((1 - Tx) * Get((J0 + 1) * Side + I0) + Tx * Get((J0 + 1) * Side + I0 + 1));
            };
            TArray<FVector3d> Pos;
            TArray<double> Height, Water, Wet;
            Pos.SetNum(S * S); Height.SetNum(S * S); Water.SetNum(S * S); Wet.SetNum(S * S);
            for (int32 J = 0; J < S; ++J)
                for (int32 I = 0; I < S; ++I)
                {
                    const int32 Idx = J * S + I;
                    const FVector3d Dir = Lerp2([&](int32 C) { return CDir[C]; }, I, J).GetSafeNormal();
                    const double Surface = bFlatBase ? 0.0 : Lerp2([&](int32 C) { return double(L.surface_m[C]); }, I, J);
                    const double WetV = (bFlatBase || Nest.Num() > 0) ? 0.0 : Lerp2([&](int32 C) { return double(L.wet[C]); }, I, J);
                    const double Wl = Lerp2([&](int32 C) { return double(L.liquid_level_m[C]); }, I, J) - (1.0 - WetV) * 150.0;
                    // Water is drawn as its surface where it lies above the ground (a stand-in
                    // until the liquids layer renders as its own surface).
                    const FVector3d Flat = Local(Dir * R) / 100.0;  // Metres east/north of the patch centre.
                    double NestSp = 0.0;
                    const double Ground = Nest.Num() > 0 ? NestAt(Flat.X, Flat.Y, NestSp) : Surface + RegionAt(Flat.X, Flat.Y);
                    const double H = (WetV > 0.0 && Wl > Ground) ? Wl : Ground;
                    Height[Idx] = Ground; Water[Idx] = Wl; Wet[Idx] = WetV;
                    Pos[Idx] = Local(Dir * (R + H));
                    Mesh.AppendVertex(Pos[Idx]);
                    if (H > PeakM) { PeakM = H; PeakLocal = Pos[Idx]; }
                    if (H < LowM && InFinest(Flat.X, Flat.Y)) { LowM = H; LowLocal = Pos[Idx]; }
                }
            for (int32 J = 0; J < S - 1; ++J)
                for (int32 I = 0; I < S - 1; ++I)
                {
                    const int32 V0 = J * S + I, V1 = V0 + 1, V2 = V0 + S, V3 = V2 + 1;
                    Mesh.AppendTriangle(V0, V2, V1);
                    Mesh.AppendTriangle(V1, V2, V3);
                }
            // Per-vertex normals and colours from the grid (central differences).
            UE::Geometry::FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
            UE::Geometry::FDynamicMeshColorOverlay* Colors = Mesh.Attributes()->PrimaryColors();
            TArray<int32> NormalIds, ColorIds;
            NormalIds.SetNum(S * S); ColorIds.SetNum(S * S);
            for (int32 J = 0; J < S; ++J)
                for (int32 I = 0; I < S; ++I)
                {
                    const int32 Idx = J * S + I;
                    const FVector3d Dx = Pos[J * S + FMath::Min(I + 1, S - 1)] - Pos[J * S + FMath::Max(I - 1, 0)];
                    const FVector3d Dy = Pos[FMath::Min(J + 1, S - 1) * S + I] - Pos[FMath::Max(J - 1, 0) * S + I];
                    FVector3d Nrm = FVector3d::CrossProduct(Dx, Dy).GetSafeNormal();
                    if (Nrm.Z < 0) Nrm = -Nrm;
                    NormalIds[Idx] = Normals->AppendElement(FVector3f(Nrm));
                    ColorIds[Idx] = Colors->AppendElement(FVector4f(bRockMat ? SurfaceWeights(Height[Idx], Water[Idx], Wet[Idx], Nrm.Z) : SurfaceColor(Height[Idx], Water[Idx], Wet[Idx], Nrm.Z)));
                }
            for (int32 T : Mesh.TriangleIndicesItr())
            {
                const UE::Geometry::FIndex3i Tri = Mesh.GetTriangle(T);
                Normals->SetTriangle(T, UE::Geometry::FIndex3i(NormalIds[Tri.A], NormalIds[Tri.B], NormalIds[Tri.C]));
                Colors->SetTriangle(T, UE::Geometry::FIndex3i(ColorIds[Tri.A], ColorIds[Tri.B], ColorIds[Tri.C]));
            }
            Vertices += Mesh.VertexCount();
            UDynamicMeshComponent* C = NewObject<UDynamicMeshComponent>(A);
            C->SetMesh(MoveTemp(Mesh));
            if (VertexColor) C->SetMaterial(0, VertexColor);
            C->SetEnableRaytracing(true);
            C->SetShadowsEnabled(true);
            C->SetCastShadow(true);
            C->bCastDynamicShadow = true;
            Add(C);
            C->UpdateBounds();
            Bounds += C->Bounds.GetBox();
            ++Components;
        }

    // Sun: the real 0.53 degree disc, low in the south-east (5 degrees unless given), so
    // ridges throw long shadows.
    // The sun as a regular directional light actor (spawned like the spike actor). The first
    // version added a light component to the spike actor: it lit the scene but never entered
    // shadow rendering (no shadow frustums, no virtual shadow pages, a 3 km pillar cast none).
    ADirectionalLight* SunActor = nullptr;
    if (bLevelSun) SunActor = BorrowedSun.Get();
    if (!SunActor)
    {
        SunActor = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
        OwnedSun = SunActor;
    }
    UDirectionalLightComponent* Sun = SunActor ? Cast<UDirectionalLightComponent>(SunActor->GetLightComponent()) : nullptr;
    if (!Sun) { UE_LOG(LogPlanetLitSpike, Error, TEXT("Could not spawn the sun")); return; }
    if (!bLevelSun)  // The level's own sun keeps all its settings; only its direction changes.
    {
        SunActor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Sun->SetIntensity(10.0f);
        Sun->SetLightSourceAngle(0.53f);
        Sun->SetAtmosphereSunLight(!Opt.Contains(TEXT("noatmosun")));
        Sun->SetAtmosphereSunLightIndex(0);
        Sun->SetCastShadows(true);
        // Ray-traced sun shadows. The per-light setting beats r.RayTracing.Shadows, so the A/B
        // against shadow maps needs option "shadowmap" (the cvar alone changes nothing).
        Sun->CastRaytracedShadow = Opt.Contains(TEXT("shadowmap")) ? ECastRayTracedShadow::Disabled : ECastRayTracedShadow::Enabled;
        Sun->SetDynamicShadowDistanceMovableLight(4.0e6f);         // 40 km for cascaded maps (virtual shadow maps ignore it).
        Sun->SetDynamicShadowCascades(4);
        Sun->MarkRenderStateDirty();
    }
    const float SunElevation = Args.Num() > 5 ? FCString::Atof(*Args[5]) : 5.0f;  // Low sun: long shadows across the range.

    if (!Opt.Contains(TEXT("nosky")))
    {
        USkyAtmosphereComponent* Sky = NewObject<USkyAtmosphereComponent>(A);
        Sky->SetBottomRadius(float(R / 1000.0));
        Add(Sky);
    }
    if (!Opt.Contains(TEXT("noskylight")))
    {
        USkyLightComponent* SkyLight = NewObject<USkyLightComponent>(A);
        SkyLight->bRealTimeCapture = true;
        SkyLight->SetMobility(EComponentMobility::Movable);
        Add(SkyLight);
    }

    // Clouds: Unreal's sample cloud material when the engine ships one; logged if absent.
    const TCHAR* CloudPaths[] = {
        TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"),
        TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud.m_SimpleVolumetricCloud")};
    UMaterialInterface* CloudMat = nullptr;
    for (const TCHAR* Path : CloudPaths)
        if (!CloudMat) CloudMat = LoadObject<UMaterialInterface>(nullptr, Path);
    if (CloudMat && !Opt.Contains(TEXT("nocloud")))
    {
        UVolumetricCloudComponent* Cloud = NewObject<UVolumetricCloudComponent>(A);
        Cloud->SetMaterial(CloudMat);
        Cloud->SetLayerBottomAltitude(3.0f);
        Cloud->SetLayerHeight(6.0f);
        Add(Cloud);
    }

    // Camera: 6 km south-west of the peak, 150 m above its summit, looking across the range
    // towards it (the patch's highest point, so the eye clears all nearby ground).
    // Option eyedrop=<m> lowers the eye below that (cast shadows hide behind ridges seen
    // from above the summit); the eye can end up inside a hill, so check the view.
    double EyeDropM = 0.0;
    for (const FString& O : Opt)
        if (O.StartsWith(TEXT("eyedrop="))) EyeDropM = FCString::Atod(*O.Mid(8));
    // Option "near": 280 m from the summit, 80 m above it, looking 25 degrees down across the
    // ridges. From the far eye the smooth ranges shade themselves and cast shadows hide behind
    // ridges; from here they lie across the slopes (sun 15, sunyaw=90 on Voyager-2).
    const bool bNear = Opt.Contains(TEXT("near"));
    // Option "valley": 1 km back from the lowest point in the finest square (away from the
    // peak) and 900 m above it, looking towards the peak 12 degrees down.
    const bool bValley = Opt.Contains(TEXT("valley")) && LowM < 1e29;
    FVector3d Back = LowLocal - PeakLocal;
    Back.Z = 0.0;
    Back = Back.GetSafeNormal();
    const FVector3d Eye = bValley ? LowLocal + Back * 100000.0 + FVector3d(0, 0, 90000.0)
                        : bNear   ? PeakLocal + FVector3d(-20000.0, -20000.0, 8000.0)
                                  : PeakLocal + FVector3d(-420000.0, -420000.0, 15000.0 - EyeDropM * 100.0);
    // A directional light's yaw is the way its light travels, so shadows fall that way. Default
    // 150: the sun stands ahead of the camera, 30 degrees right of the view, and shadows run
    // back towards the eye inside the frame. The first runs used 120: shadows were drawn but
    // ran out of the frame to the right, so the spike's own view showed almost none.
    // Option sunyaw=<degrees> sets the offset from the view direction (0 = sun behind the eye).
    double SunYawOffset = 150.0;
    for (const FString& O : Opt)
        if (O.StartsWith(TEXT("sunyaw="))) SunYawOffset = FCString::Atod(*O.Mid(7));
    const double ViewYaw = (PeakLocal - Eye).Rotation().Yaw;
    SunActor->SetActorRotation(FRotator(-SunElevation, ViewYaw + SunYawOffset, 0.0));
    // Shadow probe (7th argument "probe"): a 300 m square, 3 km tall pillar halfway along the
    // view, standing on the terrain's peak height. If the terrain receives sun shadows, the
    // pillar's shadow must lie across it; if it does not, shadows never reach the terrain.
    const bool bProbe = Opt.Contains(TEXT("probe"));
    if (bProbe)
        if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
        {
            UStaticMeshComponent* Pillar = NewObject<UStaticMeshComponent>(A);
            Pillar->SetStaticMesh(Cube);
            Pillar->SetMobility(EComponentMobility::Movable);
            Pillar->SetCastShadow(true);
            Add(Pillar);
            const FVector3d Mid = (Eye + PeakLocal) * 0.5;
            Pillar->SetWorldLocation(FVector3d(Mid.X, Mid.Y, PeakLocal.Z - 150000.0));
            Pillar->SetWorldScale3D(FVector(300.0, 300.0, 3000.0));  // The basic cube is 1 m.
        }
    for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
        if (Client && Client->IsPerspective())
        {
            Client->SetViewLocation(Eye);
            Client->SetViewRotation(bValley ? FRotator(-12.0, ViewYaw, 0.0) : bNear ? FRotator(-25.0, ViewYaw, 0.0) : (PeakLocal - Eye).Rotation());
            Client->Invalidate();
        }

    Owned = A;
    if (!Dirty) World->GetOutermost()->SetDirtyFlag(false);
    auto Cvar = [](const TCHAR* Name) { IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetString() : FString(TEXT("missing")); };
    const FString Json = FString::Printf(
        TEXT("{\"components\":%d,\"bounds_min_km\":[%.2f,%.2f,%.2f],\"bounds_max_km\":[%.2f,%.2f,%.2f],\"peak_local_km\":[%.2f,%.2f,%.2f],\"eye_km\":[%.2f,%.2f,%.2f],\"hidden_level_actors\":%d,\"level\":%d,\"tiles\":%d,\"vertices\":%lld,\"peak_m\":%.0f,\"region_tiles\":%d,\"region_sub\":%d,\"region_vertex_m\":%.1f,\"build_ms\":%.0f,\"cloud_material\":%s,\"lit_material\":%s,")
        TEXT("\"rt_supported\":%s,\"r.RayTracing\":\"%s\",\"r.Lumen.HardwareRayTracing\":\"%s\",\"r.RayTracing.Shadows\":\"%s\",\"sun_elevation_deg\":%.1f,\"sun_yaw_deg\":%.1f,\"view_yaw_deg\":%.1f,\"probe\":%s,\"options\":\"%s\",\"sun_actor\":\"%s\",\"rhi\":\"%s\"}"),
        Components, Bounds.Min.X / 1e5, Bounds.Min.Y / 1e5, Bounds.Min.Z / 1e5, Bounds.Max.X / 1e5, Bounds.Max.Y / 1e5, Bounds.Max.Z / 1e5,
        PeakLocal.X / 1e5, PeakLocal.Y / 1e5, PeakLocal.Z / 1e5, Eye.X / 1e5, Eye.Y / 1e5, Eye.Z / 1e5, Hidden.Num(),
        Level, Tiles * Tiles, Vertices, PeakM, RegionTiles, RegionSub, RegionVertexM, (FPlatformTime::Seconds() - Start) * 1000.0, CloudMat ? TEXT("true") : TEXT("false"),
        VertexColor ? TEXT("true") : TEXT("false"), GRHISupportsRayTracing ? TEXT("true") : TEXT("false"),
        *Cvar(TEXT("r.RayTracing")), *Cvar(TEXT("r.Lumen.HardwareRayTracing")), *Cvar(TEXT("r.RayTracing.Shadows")), SunElevation, Sun->GetComponentRotation().Yaw, ViewYaw, bProbe ? TEXT("true") : TEXT("false"),
        *FString::Join(Opt.Array(), TEXT(" ")), *SunActor->GetActorNameOrLabel(), GDynamicRHI ? GDynamicRHI->GetName() : TEXT("unknown"));
    FFileHelper::SaveStringToFile(Json, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlanetLitTerrainSpike.json")));
    UE_LOG(LogPlanetLitSpike, Display, TEXT("LitTerrainSpike: %s"), *Json);
}
}

void RegisterPlanetLitTerrainSpike()
{
    SpikeCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("PlanetCompiler.LitTerrainSpike"),
        TEXT("Build a patch of World Engine terrain from a master as ray-traceable meshes under sky, sun and clouds: <master.lwm> [level] [tiles] [lat lon]."),
        FConsoleCommandWithArgsDelegate::CreateStatic(&RunSpike));
}

void UnregisterPlanetLitTerrainSpike()
{
    if (Owned.IsValid() && Owned->GetWorld()) Owned->GetWorld()->EditorDestroyActor(Owned.Get(), false);
    Owned.Reset();
    if (OwnedSun.IsValid() && OwnedSun->GetWorld()) OwnedSun->GetWorld()->EditorDestroyActor(OwnedSun.Get(), false);
    OwnedSun.Reset();
    RestoreHidden();
    RestoreBorrowedSun();
    LitVertexColor.Reset();
    RockSurface.Reset();
    if (SpikeCommand)
    {
        IConsoleManager::Get().UnregisterConsoleObject(SpikeCommand);
        SpikeCommand = nullptr;
    }
}
