#include "WeaponModelInfo.h"

#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"

void CWeaponModelInfo::Init()
{
    CClumpModelInfo::Init();
    m_weaponInfo = WEAPONTYPE_UNARMED;
}

// the env mapped ones with no pipeline of their own (the jetpack) are drawn as cars are, so they get their reflections
static rw::Atomic* SetEnvMapAtomicPipeCB(rw::Atomic* pAtomic, void* data)
{
    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic) || CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
        return pAtomic;

    rw::Geometry* pGeom = pAtomic->geometry;
    for (rw::int32 i = 0; i < pGeom->matList.numMaterials; i++)
    {
        if (rw::MatFX::getEffects(pGeom->matList.materials[i]) == rw::MatFX::ENVMAP)
        {
            CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
            break;
        }
    }

    return pAtomic;
}

void CWeaponModelInfo::SetClump(rw::Clump* pClump)
{
    CClumpModelInfo::SetClump(pClump);
    FORLIST(lnk, pClump->atomics) if (!SetEnvMapAtomicPipeCB(rw::Atomic::fromClump(lnk), NULL)) break;
    FORLIST(lnk, pClump->atomics) if (!SetAtomicRendererCB(rw::Atomic::fromClump(lnk), (void*)CVisibilityPlugins::RenderWeaponCB)) break;

    rw::Frame* pFlashFrame = GetFrameFromName(pClump, "gunflash");
    if (pFlashFrame)
    {
        rw::Atomic* pFlashAtomic = (rw::Atomic*)GetFirstObject(pFlashFrame);
        if (pFlashAtomic)
        {
            CVehicle::SetComponentAtomicAlpha(pFlashAtomic, 0);
            pFlashAtomic->setFlags(0);

            rw::Geometry* pGeom = pFlashAtomic->geometry;
            rw::Material* pMat = pGeom->matList.materials[0];
            pMat->surfaceProps.ambient = WEAPON_FLASH_AMBIENT;
        }
    }
}
