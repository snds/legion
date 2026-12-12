#pragma once

#include "Modules/ModuleManager.h"

class FPlanetCompilerHostModule final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
};
