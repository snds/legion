#include "BakedGasLook.h"

#include "Dom/JsonValue.h"
#include "Engine/VolumeTexture.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
constexpr int32 Block = 4;  // Cells per side of one skip block. GasMarch.ush and the web viewer agree.
// Shared objects are made once, saved in the plugin's content, and found by name after that.
// Raise the number whenever MakeMaterial changes, so old projects build the new one.
const TCHAR* MaterialPath = TEXT("/LegionVolumes/M_BakedGas_1");
const TCHAR* NoisePath = TEXT("/LegionVolumes/T_BakedGasNoise_1");

// Repeating 48-cube noise, same recipe and seed as the web viewer.
TArray64<uint8> BuildNoiseRgba(int32 N)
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
    TArray64<uint8> Out; Out.SetNumUninitialized(Acc.Num());
    for (int32 I = 0; I < Acc.Num(); I++) Out[I] = uint8(FMath::Clamp(FMath::RoundToInt((Acc[I] * 0.62f + 0.5f) * 255.0f), 0, 255));
    return Out;
}

template <class T, class MakeFn>
T* FindOrMakeShared(const TCHAR* Path, FString& Error, MakeFn Make)
{
    const FString Name = FPackageName::GetShortName(Path);
    if (FPackageName::DoesPackageExist(Path))
        if (T* Found = LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), Path, *Name))) return Found;
    UPackage* Package = CreatePackage(Path);
    if (T* Found = FindObject<T>(Package, *Name)) return Found;
    T* Made = Make(Package, Name);
    if (!Made) { Error = FString::Printf(TEXT("could not make %s"), Path); return nullptr; }
    Made->SetFlags(RF_Public | RF_Standalone);
    Package->MarkPackageDirty();
    // Save now: an imported volume would lose its material if the editor closed before a save.
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, Made, *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args))
    { Error = FString::Printf(TEXT("could not save %s"), Path); return nullptr; }
    return Made;
}

UMaterial* MakeMaterial(UPackage* Package, const FString& Name, UVolumeTexture* Noise)
{
    UMaterial* Mat = NewObject<UMaterial>(Package, *Name, RF_Public | RF_Standalone);
    Mat->BlendMode = BLEND_AlphaComposite;  // Premultiplied: adds the gas's light, hides by its dust.
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;           // Only back faces draw (see the code below), so the camera can be inside.
    Mat->bDisableDepthTest = true;  // The march stops at solid surfaces itself.
    auto Add = [&](auto* E) { Mat->GetExpressionCollection().AddExpression(E); return E; };
    auto* March = Add(NewObject<UMaterialExpressionCustom>(Mat));
    March->OutputType = CMOT_Float4;
    March->Description = TEXT("GasMarch");
    March->IncludeFilePaths.Add(TEXT("/LegionVolumes/GasMarch.ush"));
    March->Inputs.Reset();
    auto In = [&](const TCHAR* InputName, UMaterialExpression* E) { FCustomInput& I = March->Inputs.AddDefaulted_GetRef(); I.InputName = InputName; I.Input.Connect(0, E); };
    for (const TCHAR* T : {TEXT("MainT"), TEXT("LightT"), TEXT("SkipT"), TEXT("HazeT"), TEXT("NoiseT")})
    {
        auto* E = Add(NewObject<UMaterialExpressionTextureObjectParameter>(Mat));
        E->ParameterName = T; E->Texture = Noise; E->SamplerType = SAMPLERTYPE_LinearColor;
        In(T, E);
    }
    FString Fill;
    auto Param = [&](const TCHAR* Field, UMaterialExpression* E, const TCHAR* Swizzle) { In(Field, E); Fill += FString::Printf(TEXT("G.%s = %s%s;\n"), Field, Field, Swizzle); };
    for (const TCHAR* V : {TEXT("Half"), TEXT("EmitMax"), TEXT("PaletteFirst"), TEXT("PaletteSecond"), TEXT("PaletteThird")})
    {
        auto* E = Add(NewObject<UMaterialExpressionVectorParameter>(Mat));
        E->ParameterName = V; E->DefaultValue = FLinearColor::White;
        Param(V, E, TEXT(".rgb"));
    }
    for (const TCHAR* S : {TEXT("DustMax"), TEXT("LightMax"), TEXT("Voxel"), TEXT("Exposure"), TEXT("Density"), TEXT("Scatter"), TEXT("Detail"), TEXT("DetailScale"), TEXT("MaxSteps")})
    {
        auto* E = Add(NewObject<UMaterialExpressionScalarParameter>(Mat));
        E->ParameterName = S; E->DefaultValue = 1.0f;
        Param(S, E, TEXT(""));
    }
    auto Local = [&](const TCHAR* InputName, UMaterialExpression* World) {
        auto* X = Add(NewObject<UMaterialExpressionTransformPosition>(Mat));
        X->TransformSourceType = TRANSFORMPOSSOURCE_World; X->TransformType = TRANSFORMPOSSOURCE_Local;
        X->Input.Connect(0, World); In(InputName, X); };
    Local(TEXT("PixelLocal"), Add(NewObject<UMaterialExpressionWorldPosition>(Mat)));
    Local(TEXT("EyeLocal"), Add(NewObject<UMaterialExpressionCameraPositionWS>(Mat)));
    In(TEXT("SolidDepth"), Add(NewObject<UMaterialExpressionSceneDepth>(Mat)));
    In(TEXT("FaceDepth"), Add(NewObject<UMaterialExpressionPixelDepth>(Mat)));
    March->Code = TEXT("if (Parameters.TwoSidedSign > 0) return 0;\nFGasSettings G;\n") + Fill + TEXT(
        // The engine cube is 100 units wide. Its local axes are Unreal's; swap to the bake's.
        "float3 P = float3(PixelLocal.y, PixelLocal.z, -PixelLocal.x) / 50.0 * G.Half;\n"
        "float3 E = float3(EyeLocal.y, EyeLocal.z, -EyeLocal.x) / 50.0 * G.Half;\n"
        "float Len = length(P - E);\n"
        "G.Pixel = 2.0 * View.ClipToView[1][1] * View.ViewSizeAndInvSize.w;\n"
        "float Noise01 = frac(InterleavedGradientNoise(Parameters.SvPosition.xy, 0) + (View.StateFrameIndex % 64) * 0.61803399);\n"
        // Both depths are along the view axis, so their ratio scales the length of this ray.
        "return GasMarch(MainT, MainTSampler, LightT, LightTSampler, SkipT, SkipTSampler, HazeT, HazeTSampler, NoiseT, NoiseTSampler,\n"
        "    G, E, (P - E) / Len, Len * SolidDepth / FaceDepth, Noise01);\n");
    auto Mask = [&](bool bAlpha) {
        auto* M = Add(NewObject<UMaterialExpressionComponentMask>(Mat));
        M->R = M->G = M->B = !bAlpha; M->A = bAlpha; M->Input.Connect(0, March); return M; };
    Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Mask(false));
    Mat->GetEditorOnlyData()->Opacity.Connect(0, Mask(true));
    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    return Mat;
}

bool AllLog(const FLegionVolumeSourceGrid& G) { return !G.Channels.ContainsByPredicate([](const FLegionVolumeChannel& C) { return C.Code != TEXT("log"); }); }
}

// Ports of buildSkip and buildHaze in labs/volume-lab/src/runtime/gas-volume.ts.
void BakedGas::BuildMaps(TConstArrayView64<uint8> Main, FIntVector G, int32 ThinDust, FIntVector& D, TArray64<uint8>& Dist, TArray64<uint8>& Haze)
{
    D = FIntVector((G.X + 3) / Block, (G.Y + 3) / Block, (G.Z + 3) / Block);
    const int32 Count = D.X * D.Y * D.Z;
    auto At = [&](int32 I, int32 J, int32 K) { return (K * D.Y + J) * D.X + I; };
    TArray64<uint8> Lo, Hi;
    Dist.Init(32, Count); Lo.Init(255, Count * 4); Hi.Init(0, Count * 4); Haze.Init(0, Count);
    int64 O = 0;
    for (int32 K = 0; K < G.Z; K++) for (int32 J = 0; J < G.Y; J++) for (int32 I = 0; I < G.X; I++, O += 4)
    {
        const int32 B = At(I / Block, J / Block, K / Block) * 4;
        bool bAny = false;
        for (int32 C = 0; C < 4; C++)
        {
            const uint8 X = Main[O + C];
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
        Haze[At(I, J, K)] = bHaze ? 255 : 0;
    }
}

bool FBakedGasLook::Build(const FLegionVolumeSource& Source, ULegionVolumeAsset& Asset, FString& Error) const
{
    TArray<int32> GlowAt, DustAt, StarAt;
    const FLegionVolumeSourceGrid* Main = Source.FindRole(TEXT("emission"), GlowAt);
    const FLegionVolumeSourceGrid* Star = Source.FindRole(TEXT("starlight"), StarAt);
    // The shader reads all four from one texture in this order.
    if (!Main || Main != Source.FindRole(TEXT("extinction"), DustAt) || GlowAt != TArray<int32>({0, 1, 2}) || DustAt != TArray<int32>({3}) || !AllLog(*Main))
    { Error = TEXT("baked-gas needs three emission channels, then extinction, in one log-coded grid"); return false; }
    if (Star && (Star->Channels.Num() != 3 || !AllLog(*Star))) { Error = TEXT("baked-gas needs starlight as three log-coded channels"); return false; }

    const TSharedPtr<FJsonObject>* Look = nullptr;
    const TSharedPtr<FJsonObject>* Palettes = nullptr;
    FString DefaultPalette;
    if (!Source.Settings.IsValid() || !Source.Settings->TryGetObjectField(TEXT("look"), Look) || !Source.Settings->TryGetObjectField(TEXT("palettes"), Palettes) || !(*Look)->TryGetStringField(TEXT("palette"), DefaultPalette))
    { Error = TEXT("baked-gas needs a look and palettes in its settings"); return false; }
    for (const auto& Entry : (*Palettes)->Values)
    {
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!Entry.Value->TryGetArray(Rows) || Rows->Num() != 3) { Error = FString::Printf(TEXT("palette %s must have three colours"), *FString(Entry.Key)); return false; }
        FLinearColor C[3];
        for (int32 I = 0; I < 3; I++)
        {
            const TArray<TSharedPtr<FJsonValue>>* Rgb = nullptr;
            if (!(*Rows)[I]->TryGetArray(Rgb) || Rgb->Num() != 3) { Error = FString::Printf(TEXT("palette %s must have three colours"), *FString(Entry.Key)); return false; }
            C[I] = FLinearColor((*Rgb)[0]->AsNumber(), (*Rgb)[1]->AsNumber(), (*Rgb)[2]->AsNumber());
        }
        Asset.Palettes.Add(FName(FString(Entry.Key)), {C[0], C[1], C[2]});
    }
    const FLegionVolumePalette* Palette = Asset.Palettes.Find(FName(DefaultPalette));
    if (!Palette) { Error = FString::Printf(TEXT("there is no palette %s"), *DefaultPalette); return false; }

    UVolumeTexture* Noise = FindOrMakeShared<UVolumeTexture>(NoisePath, Error, [](UPackage* P, const FString& N) { return LegionVolumes::MakeTexture(P, N, BuildNoiseRgba(48), 4, FIntVector(48), TEXT("repeat")); });
    if (!Noise) return false;
    UMaterial* Shared = FindOrMakeShared<UMaterial>(MaterialPath, Error, [&](UPackage* P, const FString& N) { return MakeMaterial(P, N, Noise); });
    if (!Shared) return false;

    // Thin = a long step through it hides under 6 percent of the light behind. Same rule as the web viewer.
    const double Voxel = 2.0 / Main->Size.GetMax(), DustMax = Main->Channels[3].Max;
    const int32 ThinDust = DustMax > 0.0 ? FMath::RoundToInt(FMath::Loge(1.0 + FMath::Min(0.02 / Voxel, DustMax) / DustMax * 255.0) / FMath::Loge(256.0) * 255.0) : 0;
    FIntVector Dims; TArray64<uint8> Skip, Haze;
    BakedGas::BuildMaps(Main->Data, Main->Size, ThinDust, Dims, Skip, Haze);
    const uint8 Dark[3] = {0, 0, 0};
    UVolumeTexture* Light = Star ? Asset.Grids[int32(Star - Source.Grids.GetData())].Texture.Get() : LegionVolumes::MakeTexture(&Asset, TEXT("Gas_NoLight"), MakeArrayView(Dark, 3), 3, FIntVector(1), TEXT("clamp"));

    UMaterialInstanceConstant* Inst = FindObject<UMaterialInstanceConstant>(&Asset, TEXT("Gas_Material"));
    if (!Inst) Inst = NewObject<UMaterialInstanceConstant>(&Asset, TEXT("Gas_Material"), RF_Public | RF_Transactional);
    Inst->ClearParameterValuesEditorOnly();
    Inst->SetParentEditorOnly(Shared);
    auto Texture = [&](const TCHAR* Name, UVolumeTexture* T) { Inst->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(Name), T); };
    Texture(TEXT("MainT"), Asset.Grids[int32(Main - Source.Grids.GetData())].Texture);
    Texture(TEXT("LightT"), Light);
    Texture(TEXT("SkipT"), LegionVolumes::MakeTexture(&Asset, TEXT("Gas_Skip"), Skip, 1, Dims, TEXT("clamp"), false));
    Texture(TEXT("HazeT"), LegionVolumes::MakeTexture(&Asset, TEXT("Gas_Haze"), Haze, 1, Dims, TEXT("clamp")));
    Texture(TEXT("NoiseT"), Noise);
    auto Vector = [&](const TCHAR* Name, FLinearColor V) { Inst->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(Name), V); };
    Vector(TEXT("Half"), FLinearColor(Source.Half.X, Source.Half.Y, Source.Half.Z));
    Vector(TEXT("EmitMax"), FLinearColor(Main->Channels[0].Max, Main->Channels[1].Max, Main->Channels[2].Max));
    Vector(TEXT("PaletteFirst"), Palette->First);
    Vector(TEXT("PaletteSecond"), Palette->Second);
    Vector(TEXT("PaletteThird"), Palette->Third);
    auto Scalar = [&](const TCHAR* Name, double V) { Inst->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Name), float(V)); };
    auto FromLook = [&](const TCHAR* Key) { double V = 1.0; (*Look)->TryGetNumberField(Key, V); return V; };
    Scalar(TEXT("DustMax"), DustMax);
    Scalar(TEXT("LightMax"), Star ? Star->Channels[0].Max : 0.0f);
    Scalar(TEXT("Voxel"), Voxel);
    Scalar(TEXT("Exposure"), FromLook(TEXT("exposure")));
    Scalar(TEXT("Density"), FromLook(TEXT("density")));
    Scalar(TEXT("Scatter"), FromLook(TEXT("scatter")));
    Scalar(TEXT("Detail"), FromLook(TEXT("detail")));
    Scalar(TEXT("DetailScale"), FromLook(TEXT("detailScale")));
    Scalar(TEXT("MaxSteps"), 512.0);
    Inst->PostEditChange();
    Asset.Material = Inst;
    return true;
}
