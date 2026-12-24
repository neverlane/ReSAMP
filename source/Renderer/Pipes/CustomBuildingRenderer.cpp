#include "CustomBuildingRenderer.h"

#include "../RwStuff/PipelinePlugin.h"
#include "CustomBuildingPipeline.h"

#include <tracy/Tracy.hpp>

CCustomBuildingRenderer::CCustomBuildingRenderer() {}

CCustomBuildingRenderer::~CCustomBuildingRenderer() {}

rw::bool32 CCustomBuildingRenderer::Initialise()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return FALSE;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCustomBuildingRenderer::Shutdown()
{
    CCustomBuildingPipeline::DestroyPipe();
    CCustomBuildingDNPipeline::DestroyPipe();
}

rw::bool32 CCustomBuildingRenderer::PluginAttach()
{
    if (!CCustomBuildingDNPipeline::ExtraVertColourPluginAttach())
        return FALSE;

    return TRUE;
}

rw::Atomic* CCustomBuildingRenderer::AtomicSetup(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeom = pAtomic->geometry;

    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->colors)
        return CCustomBuildingDNPipeline::CustomPipeAtomicSetup(pAtomic);

    return CCustomBuildingPipeline::CustomPipeAtomicSetup(pAtomic);
}

rw::bool32 CCustomBuildingRenderer::IsCBPCPipelineAttached(rw::Atomic* pAtomic)
{
    const uint32 pipelineID = GetPipelineID(pAtomic);
    rw::Geometry* pGeom = pAtomic->geometry;

    if (pipelineID == CUSTOM_BUILDING_PIPE_ID || pipelineID == CUSTOM_BUILDING_DN_PIPE_ID)
        return TRUE;

    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->colors)
        return TRUE;

    return FALSE;
}

void CCustomBuildingRenderer::UpdateDayNightBalanceParam(float minutes)
{
    float fBDN = 0.0f;

    // 1 is night and 0 day: night until 6:00, fading to day by 7:00, day until 20:00, fading to night by 21:00
    if (minutes < 360.0f)
        fBDN = 1.0f;
    else if (minutes < 420.0f)
        fBDN = (420.0f - minutes) / 60.0f;
    else if (minutes < 1200.0f)
        fBDN = 0.0f;
    else if (minutes < 1260.0f)
        fBDN = 1.0f - (1260.0f - minutes) / 60.0f;
    else
        fBDN = 1.0f;

    SetDayNightBalanceParam(fBDN);
}

void CCustomBuildingRenderer::Update(float minutes)
{
    ZoneScopedN("CCustomBuildingRenderer::Update");
    UpdateDayNightBalanceParam(minutes);
    UpdateDNWorkingIndex(0);
}
