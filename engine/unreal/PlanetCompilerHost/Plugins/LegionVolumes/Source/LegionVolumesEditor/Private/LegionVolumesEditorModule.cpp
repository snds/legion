#include "BakedGasLook.h"
#include "GvolReader.h"
#include "LegionVolumeImport.h"
#include "Modules/ModuleManager.h"

void RegisterLegionVolumePreview();
void UnregisterLegionVolumePreview();

class FLegionVolumesEditorModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        LegionVolumes::RegisterReader(MakeShared<FGvolReader>());
        LegionVolumes::RegisterLook(MakeShared<FBakedGasLook>());
        RegisterLegionVolumePreview();
    }
    virtual void ShutdownModule() override
    {
        UnregisterLegionVolumePreview();
        LegionVolumes::UnregisterLook(TEXT("baked-gas"));
        LegionVolumes::UnregisterReader(TEXT("gvol"));
    }
};

IMPLEMENT_MODULE(FLegionVolumesEditorModule, LegionVolumesEditor);
