#pragma once

#include "LegionVolumeImport.h"

// Renderer "baked-gas": nebulae, remnants, disks. Draws with GasMarch.ush. One shared material does
// every object, so a second import compiles no shaders.
class FBakedGasLook final : public ILegionVolumeLook
{
public:
    virtual FName Renderer() const override { return TEXT("baked-gas"); }
    virtual bool Build(const FLegionVolumeSource& Source, ULegionVolumeAsset& Asset, FString& Error) const override;
};

namespace BakedGas
{
// Per 4x4x4 block. Skip = blocks to the nearest gas (0 = holds gas). Haze = 255 where gas is smooth
// and thin enough for long steps. Main holds four interleaved channels, dust last.
void BuildMaps(TConstArrayView64<uint8> Main, FIntVector Grid, int32 ThinDust, FIntVector& Dims, TArray64<uint8>& Skip, TArray64<uint8>& Haze);
}
