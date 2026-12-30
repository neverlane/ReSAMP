#pragma once

#include "CustomBuildingDNPipeline.h"

class CCustomBuildingRenderer
{
public:
    CCustomBuildingRenderer();
    ~CCustomBuildingRenderer();
    static rw::bool32 IsCBPCPipelineAttached(rw::Atomic* pAtomic);
    static rw::Atomic* AtomicSetup(rw::Atomic* pAtomic);
    static rw::bool32 Initialise();
    static rw::bool32 PluginAttach();
    static void Shutdown();
    static void Update(float minutes);            // minutes since midnight
    static void SetDayNightBalanceParam(float b)
    {
        CCustomBuildingDNPipeline::SetDNBalanceParam(b);
    }
    static float GetDayNightBalanceParam()
    {
        return CCustomBuildingDNPipeline::GetDNBalanceParam();
    }

private:
    static void UpdateDayNightBalanceParam(float minutes);
};

inline float cbrGetDayNightBalanceParam()
{
    return CCustomBuildingRenderer::GetDayNightBalanceParam();
}
