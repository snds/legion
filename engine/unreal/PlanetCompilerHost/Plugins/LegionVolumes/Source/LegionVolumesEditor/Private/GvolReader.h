#pragma once

#include "LegionVolumeImport.h"

// .gvol version 2. The format is defined in labs/volume-lab/src/format.mjs.
class FGvolReader final : public ILegionVolumeReader
{
public:
    virtual FString Extension() const override { return TEXT("gvol"); }
    virtual FString Description() const override { return TEXT("Baked volume"); }
    virtual bool Read(TConstArrayView64<uint8> File, FLegionVolumeSource& Out, FString& Error) const override;
};
