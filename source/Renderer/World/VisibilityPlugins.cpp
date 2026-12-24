#include "VisibilityPlugins.h"

#include "../../Core/Maths/Maths.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Game.h"
#include "../../World/Objects/ObjectMaterial.h"
#include "../Pipes/CustomPipelinesCommon.h"
#include "../RenderZone.h"
#include "../RwStuff/Lights.h"
#include "Renderer.h"

#include <tracy/Tracy.hpp>

#include <new>

// the file's own square macro
#define SQR(x) ((x) * (x))

#define rwID_VISIBILITYATOMIC 0x0253F200
#define rwID_VISIBILITYCLUMP 0x0253F201
#define rwID_VISIBILITYFRAME 0x0253F202

typedef rw::bool32 (*ClumpVisibilityCallback)(rw::Clump*);

struct AtomicVisibilityPlugin
{
    int16 m_modelId;
    uint16 m_flags;
};

struct FrameVisibilityPlugin
{
    intptr_t m_hierarchyId; // a CClumpModelInfo *
};

struct ClumpVisibilityPlugin
{
    ClumpVisibilityCallback m_visibilityCB;
    int32 m_alpha;
};

#define ATOMICPLG(atom, var) (PLUGINOFFSET(AtomicVisibilityPlugin, atom, ms_atomicPluginOffset)->var)
#define FRAMEPLG(frame, var) (PLUGINOFFSET(FrameVisibilityPlugin, frame, ms_framePluginOffset)->var)
#define CLUMPPLG(clump, var) (PLUGINOFFSET(ClumpVisibilityPlugin, clump, ms_clumpPluginOffset)->var)

int32 CVisibilityPlugins::ms_atomicPluginOffset = -1;
int32 CVisibilityPlugins::ms_framePluginOffset = -1;
int32 CVisibilityPlugins::ms_clumpPluginOffset = -1;
rw::V3d* CVisibilityPlugins::ms_pCameraPosn;
rw::Camera* CVisibilityPlugins::ms_pCamera;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaBoatAtomicList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaEntityList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaUnderwaterEntityList;
CLinkList<CVisibilityPlugins::AlphaObjectInfo> CVisibilityPlugins::m_alphaReallyDrawLastList;
float CVisibilityPlugins::ms_vehicleLod0RenderMultiPassDist;
float CVisibilityPlugins::ms_vehicleLod0Dist;
float CVisibilityPlugins::ms_vehicleLod1Dist;
float CVisibilityPlugins::ms_bigVehicleLod0Dist;
float CVisibilityPlugins::ms_pedLodDist;
float CVisibilityPlugins::ms_pedFadeDist;
float CVisibilityPlugins::ms_cullCompsDist;
float CVisibilityPlugins::ms_cullBigCompsDist;
CLinkList<CPed*> CVisibilityPlugins::ms_weaponPedsForPC;

float gVehicleDistanceFromCamera;
static float gAngleWithHorizontal;

inline void CVisibilityPlugins::RenderVehicleCB_ControlRenderMultiPassLOD(rw::Atomic* pAtomic, float vehicleDistanceFromCamera)
{
    if (vehicleDistanceFromCamera < ms_vehicleLod0RenderMultiPassDist)
        ClearAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);
    else
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);
}

void* CVisibilityPlugins::AtomicConstructor(void* atom, int32 offset, int32 size)
{
    ATOMICPLG(atom, m_modelId) = -1;
    ATOMICPLG(atom, m_flags) = 0;
    return atom;
}

void* CVisibilityPlugins::AtomicCopyConstructor(void* pDestAtom, void* pSrcAtom, int32 offset, int32 size)
{
    ATOMICPLG(pDestAtom, m_modelId) = ATOMICPLG(pSrcAtom, m_modelId);
    ATOMICPLG(pDestAtom, m_flags) = ATOMICPLG(pSrcAtom, m_flags);
    return pDestAtom;
}

void* CVisibilityPlugins::AtomicDestructor(void* atom, int32 offset, int32 size)
{
    return atom;
}

void* CVisibilityPlugins::FrameConstructor(void* pFrame, int32 offset, int32 size)
{
    FRAMEPLG(pFrame, m_hierarchyId) = 0;
    return pFrame;
}

void* CVisibilityPlugins::FrameCopyConstructor(void* pDestFrame, void* pSrcFrame, int32 offset, int32 size)
{
    FRAMEPLG(pDestFrame, m_hierarchyId) = FRAMEPLG(pSrcFrame, m_hierarchyId);
    return pDestFrame;
}

void* CVisibilityPlugins::FrameDestructor(void* pFrame, int32 offset, int32 size)
{
    return pFrame;
}

void* CVisibilityPlugins::ClumpConstructor(void* pClump, int32 offset, int32 size)
{
    CLUMPPLG(pClump, m_visibilityCB) = DefaultVisibilityCB;
    CLUMPPLG(pClump, m_alpha) = 255;
    return pClump;
}

void* CVisibilityPlugins::ClumpCopyConstructor(void* pDestClump, void* pSrcClump, int32 offset, int32 size)
{
    CLUMPPLG(pDestClump, m_visibilityCB) = CLUMPPLG(pSrcClump, m_visibilityCB);
    return pDestClump;
}

void* CVisibilityPlugins::ClumpDestructor(void* pClump, int32 offset, int32 size)
{
    return pClump;
}

rw::bool32 CVisibilityPlugins::PluginAttach()
{
    ms_atomicPluginOffset = rw::Atomic::registerPlugin(sizeof(AtomicVisibilityPlugin), rwID_VISIBILITYATOMIC, AtomicConstructor, AtomicDestructor, AtomicCopyConstructor);

    ms_framePluginOffset = rw::Frame::registerPlugin(sizeof(FrameVisibilityPlugin), rwID_VISIBILITYFRAME, FrameConstructor, FrameDestructor, FrameCopyConstructor);

    ms_clumpPluginOffset = rw::Clump::registerPlugin(sizeof(ClumpVisibilityPlugin), rwID_VISIBILITYCLUMP, ClumpConstructor, ClumpDestructor, ClumpCopyConstructor);

    return (ms_atomicPluginOffset != -1 && ms_clumpPluginOffset != -1);
}

void CVisibilityPlugins::Initialise()
{
    m_alphaList.Init(20);
    m_alphaList.GetFirst()->item.dist = 0.0f;
    m_alphaList.GetLast()->item.dist = 100000000.0f;

    m_alphaBoatAtomicList.Init(20);
    m_alphaBoatAtomicList.GetFirst()->item.dist = 0.0f;
    m_alphaBoatAtomicList.GetLast()->item.dist = 100000000.0f;

    m_alphaEntityList.Init(200);
    m_alphaEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaEntityList.GetLast()->item.dist = 100000000.0f;

    m_alphaUnderwaterEntityList.Init(100);
    m_alphaUnderwaterEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaUnderwaterEntityList.GetLast()->item.dist = 100000000.0f;

    m_alphaReallyDrawLastList.Init(50);
    m_alphaReallyDrawLastList.GetFirst()->item.dist = 0.0f;
    m_alphaReallyDrawLastList.GetLast()->item.dist = 100000000.0f;

    ms_weaponPedsForPC.Init(100);
}

void CVisibilityPlugins::Shutdown()
{
    m_alphaList.Shutdown();
    m_alphaBoatAtomicList.Shutdown();
    m_alphaEntityList.Shutdown();
    m_alphaUnderwaterEntityList.Shutdown();
    m_alphaReallyDrawLastList.Shutdown();
    ms_weaponPedsForPC.Shutdown();
}

void CVisibilityPlugins::RenderWeaponPedsForPC()
{
    CRenderZone zone("CVisibilityPlugins::RenderWeaponPedsForPC");
    CLink<CPed*>* pLink = ms_weaponPedsForPC.GetLast()->GetPrevious();
    CPed* pPed;

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

    rw::SetRenderState(rw::ALPHATESTREF, 20);

    while (pLink != ms_weaponPedsForPC.GetFirst())
    {
        pPed = pLink->item;

        if (!pPed || !pPed->m_pWeaponClump)
        {
            pLink = pLink->GetPrevious();
            continue;
        }

        pPed->SetupLighting();

        pPed->SetGunFlashAlpha(false);
        if (pPed->PlaceWeapon(false))
            pPed->m_pWeaponClump->render();

        if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL))
        {
            pPed->SetGunFlashAlpha(true);
            if (pPed->PlaceWeapon(true))
                pPed->m_pWeaponClump->render();
        }

        pPed->ResetGunFlashAlpha();
        pLink = pLink->GetPrevious();
    }
}

void CVisibilityPlugins::SetModelInfoIndex(rw::Atomic* pAtomic, int32 index)
{
    ATOMICPLG(pAtomic, m_modelId) = index;
}

int32 CVisibilityPlugins::GetModelInfoIndex(rw::Atomic* pAtomic)
{
    return ATOMICPLG(pAtomic, m_modelId);
}

CBaseModelInfo* CVisibilityPlugins::GetModelInfo(rw::Atomic* pAtomic)
{
    int16 index = ATOMICPLG(pAtomic, m_modelId);
    if (index == -1)
        return NULL;

    return CModelInfo::GetModelInfo(index);
}

void CVisibilityPlugins::SetAtomicId(rw::Atomic* pAtomic, int32 id)
{
    ATOMICPLG(pAtomic, m_flags) = id;
}

void CVisibilityPlugins::SetAtomicFlag(rw::Atomic* pAtomic, uint16 flag)
{
    ATOMICPLG(pAtomic, m_flags) |= flag;
}

static rw::Atomic* setClumpForAllAtomicsFlagCB(rw::Atomic* pAtomic, void* data)
{
    CVisibilityPlugins::SetAtomicFlag(pAtomic, (uint32)(uintptr_t)data);
    return pAtomic;
}

void CVisibilityPlugins::SetClumpForAllAtomicsFlag(rw::Clump* pClump, int32 id)
{
    FORLIST(lnk, pClump->atomics) if (!setClumpForAllAtomicsFlagCB(rw::Atomic::fromClump(lnk), (void*)(intptr_t)id)) break;
}

void CVisibilityPlugins::ClearAtomicFlag(rw::Atomic* pAtomic, uint16 flag)
{
    ATOMICPLG(pAtomic, m_flags) &= ~flag;
}

int32 CVisibilityPlugins::GetAtomicId(rw::Atomic* pAtomic)
{
    return ATOMICPLG(pAtomic, m_flags);
}

void CVisibilityPlugins::SetupVehicleVariables(rw::Clump* pClump)
{
    if (pClump->object.type != rw::Clump::ID)
        return;

    rw::Frame* pCarFrame = pClump->getFrame();
    rw::V3d result;

    gVehicleDistanceFromCamera = GetDistanceSquaredFromCamera(pCarFrame);

    result = rw::sub(*ms_pCameraPosn, *(&pCarFrame->matrix.pos));

    gAngleWithHorizontal = CMaths::ATan2(result.z, CMaths::Sqrt(result.x * result.x + result.y * result.y));
}

void CVisibilityPlugins::RenderWheelAtomicCB(rw::Atomic* pAtomic)
{
    rw::Atomic::defaultRenderCB(pAtomic);
    return;
}

// lowers the materials' alpha around the render
void CVisibilityPlugins::RenderAtomicWithAlpha(rw::Atomic* pAtomic, int32 alpha)
{
    uint8 materialAlphas[152];
    rw::Geometry* pGeometry = pAtomic->geometry;
    uint32 oldFlags = pGeometry->flags;
    int32 i;

    pGeometry->flags = oldFlags | rw::Geometry::MODULATE;

    for (i = 0; i < pGeometry->matList.numMaterials; i++)
    {
        rw::RGBA* pColor = (rw::RGBA*)(&pGeometry->matList.materials[i]->color);
        materialAlphas[i] = pColor->alpha;
        if (pColor->alpha > alpha)
            pColor->alpha = alpha;
    }

    rw::Atomic::defaultRenderCB(pAtomic);

    while (i--)
        ((rw::RGBA*)(&pGeometry->matList.materials[i]->color))->alpha = materialAlphas[i];

    pGeometry->flags = oldFlags;
}

int32 CVisibilityPlugins::CalculateFadingAtomicAlpha(CBaseModelInfo* pModelInfo, CEntity* pEntity, float dist)
{
    float fadeDist = 20.0f;
    float lodDist = CMaths::Min(pModelInfo->GetLodDistance(), CRenderer::ms_fFarClipPlane + pModelInfo->GetColModel().GetBoundRadius());
    float ratio;

    if (!pEntity->GetLod())
    {
        float lodDistUnscaled = CMaths::Min(pModelInfo->GetLodDistanceUnscaled(), lodDist);
        if (lodDistUnscaled > 150.0f)
            fadeDist = lodDistUnscaled / 15.0f + 10.0f;

        if (pEntity->m_nFlags.bIsBIGBuilding)
            lodDist *= CRenderer::GetLowLodDistanceScale();
    }

    ratio = (lodDist + 20.0f - dist) / fadeDist;
    if (ratio > 1.0f)
        ratio = 1.0f;

    return ratio * pModelInfo->GetAlpha();
}

void CVisibilityPlugins::SetupRenderFadingAtomic(CBaseModelInfo* pModelInfo, int32 alpha)
{
    if (pModelInfo->GetDrawAdditive())
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
}

void CVisibilityPlugins::ResetRenderFadingAtomic(CBaseModelInfo* pModelInfo)
{
    if (pModelInfo->GetDrawAdditive())
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
}

void CVisibilityPlugins::RenderFadingAtomic(CBaseModelInfo* pModelInfo, rw::Atomic* pAtomic, int32 alpha)
{
    SetupRenderFadingAtomic(pModelInfo, alpha);
    RenderAtomicWithAlpha(pAtomic, alpha);
    ResetRenderFadingAtomic(pModelInfo);
}

rw::Atomic* CVisibilityPlugins::RenderAtomicWithAlphaCB(rw::Atomic* pAtomic, void* pAlpha)
{
    if (!(pAtomic->getFlags() & rw::Atomic::RENDER))
        return pAtomic;

    RenderAtomicWithAlpha(pAtomic, *(int32*)pAlpha);
    return pAtomic;
}

void CVisibilityPlugins::RenderFadingClump(CBaseModelInfo* pModelInfo, rw::Clump* pClump, int32 alpha)
{
    SetupRenderFadingAtomic(pModelInfo, alpha);
    FORLIST(lnk, pClump->atomics) if (!RenderAtomicWithAlphaCB(rw::Atomic::fromClump(lnk), &alpha)) break;
    ResetRenderFadingAtomic(pModelInfo);
}

void CVisibilityPlugins::RenderVehicleReallyLowDetailCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_vehicleLod0Dist)
    {
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);

        uint32 alpha = GetClumpAlpha(pAtomic->clump);

        if (alpha == 255)
            rw::Atomic::defaultRenderCB(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return;
}

float CVisibilityPlugins::GetDotProductWithCameraVector(rw::Matrix* pMatrix, rw::Matrix* pCarMatrix, uint32 atomicId)
{
    rw::V3d result;
    float dotProduct;
    float dotProduct2;

    result = rw::sub(*(&pMatrix->pos), *ms_pCameraPosn);

    if (atomicId & (VEHICLE_ATOMIC_FRONT | VEHICLE_ATOMIC_REAR))
        dotProduct = rw::dot(result, *(&pCarMatrix->up));
    else if (atomicId & (VEHICLE_ATOMIC_LEFT | VEHICLE_ATOMIC_RIGHT))
        dotProduct = rw::dot(result, *(&pCarMatrix->right));
    else
        dotProduct = 0.0f;

    if (atomicId & (VEHICLE_ATOMIC_REAR | VEHICLE_ATOMIC_LEFT))
        dotProduct = -dotProduct;

    const float tailgatMul = 2.5f;
    const float doorsMul = 0.25f;

    if (atomicId & VEHICLE_ATOMIC_TOP)
    {
        if (atomicId & (VEHICLE_ATOMIC_REARDOOR | VEHICLE_ATOMIC_FRONTDOOR))
            dotProduct += doorsMul * rw::dot(result, *(&pCarMatrix->at));
        else
            dotProduct += tailgatMul * rw::dot(result, *(&pCarMatrix->at));
    }

    if (atomicId & (VEHICLE_ATOMIC_REARDOOR | VEHICLE_ATOMIC_FRONTDOOR))
    {
        if (atomicId & VEHICLE_ATOMIC_REARDOOR)
            dotProduct2 = -rw::dot(result, *(&pCarMatrix->up));
        else if (atomicId & VEHICLE_ATOMIC_FRONTDOOR)
            dotProduct2 = rw::dot(result, *(&pCarMatrix->up));

        if (dotProduct < 0.0f && dotProduct2 < 0.0f)
            dotProduct += dotProduct2;

        if (dotProduct > 0.0f && dotProduct2 > 0.0f)
            dotProduct += dotProduct2;
    }

    return dotProduct;
}

void CVisibilityPlugins::RenderVehicleHiDetailCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Frame* pCarFrame = pAtomic->clump->getFrame();
        int32 atomicId = GetAtomicId(pAtomic);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f)
        {
            rw::Matrix* pMatrix = pAtomic->getFrame()->getLTM();
            float dotProduct = GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), atomicId);

            if (dotProduct > 0.0f && ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f))
                return;
        }

        rw::Atomic::defaultRenderCB(pAtomic);
    }

    return;
}

void CVisibilityPlugins::RenderVehicleHiDetailAlphaCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();
        rw::Frame* pFrame = pAtomic->getFrame();

        rw::Matrix* pMatrix = pFrame->getLTM();
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera - 0.0001f))
                rw::Atomic::defaultRenderCB(pAtomic);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
                rw::Atomic::defaultRenderCB(pAtomic);
        }
    }

    return;
}

void CVisibilityPlugins::RenderHeliRotorAlphaCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();
        rw::V3d result;
        float dotProduct;
        rw::Frame* pFrame = pAtomic->getFrame();
        rw::Matrix* pMatrix = pFrame->getLTM();
        rw::Matrix* pCarMatrix = pCarFrame->getLTM();

        result = rw::sub(*(&pMatrix->pos), *ms_pCameraPosn);
        dotProduct = rw::dot(result, *(&pCarMatrix->at));

        if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct * 20.0f, RenderBlurredAtomic))
            RenderBlurredAtomic(pAtomic, 0.0f);
    }

    return;
}

void CVisibilityPlugins::RenderHeliTailRotorAlphaCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();
        rw::V3d result;
        float dotProduct;
        rw::Frame* pFrame = pAtomic->getFrame();
        rw::Matrix* pMatrix = pFrame->getLTM();
        rw::Matrix* pCarMatrix = pCarFrame->getLTM();

        result = rw::sub(*(&pMatrix->pos), *ms_pCameraPosn);
        dotProduct = -rw::dot(result, *(&pCarMatrix->right)) - rw::dot(result, *(&pCarMatrix->up));

        if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct, RenderBlurredAtomic))
            RenderBlurredAtomic(pAtomic, 0.0f);
    }

    return;
}

void CVisibilityPlugins::RenderTrainHiDetailCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Frame* pCarFrame = pAtomic->clump->getFrame();
        int32 atomicId = GetAtomicId(pAtomic);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f)
        {
            rw::Matrix* pMatrix = pAtomic->getFrame()->getLTM();
            float dotProduct = GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), atomicId);

            if (dotProduct > 0.0f && ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f))
                return;
        }

        rw::Atomic::defaultRenderCB(pAtomic);
    }

    return;
}

void CVisibilityPlugins::RenderTrainHiDetailAlphaCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();
        rw::Frame* pFrame = pAtomic->getFrame();

        rw::Matrix* pMatrix = pFrame->getLTM();
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera))
                rw::Atomic::defaultRenderCB(pAtomic);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct))
                rw::Atomic::defaultRenderCB(pAtomic);
        }
    }

    return;
}

void CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_bigVehicleLod0Dist)
        rw::Atomic::defaultRenderCB(pAtomic);

    return;
}

void CVisibilityPlugins::RenderVehicleHiDetailCB_BigVehicle(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();

        if (gVehicleDistanceFromCamera > ms_cullBigCompsDist && !(GetAtomicId(pAtomic) & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f)
        {
            rw::Matrix* pMatrix = pAtomic->getFrame()->getLTM();

            if (GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), GetAtomicId(pAtomic)) > 0.0f)
                return;
        }

        rw::Atomic::defaultRenderCB(pAtomic);
    }

    return;
}

void CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_BigVehicle(rw::Atomic* pAtomic)
{
    RenderBigVehicleAlpha(pAtomic, RenderAtomic);
}

void CVisibilityPlugins::RenderPlanePropAlphaCB(rw::Atomic* pAtomic)
{
    RenderBigVehicleAlpha(pAtomic, RenderBlurredAtomic);
}

void CVisibilityPlugins::RenderBigVehicleAlpha(rw::Atomic* pAtomic, RenderFunction renderFn)
{
    if (gVehicleDistanceFromCamera < ms_bigVehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Clump* pClump = pAtomic->clump;
        rw::Frame* pCarFrame = pClump->getFrame();
        rw::Frame* pFrame = pAtomic->getFrame();

        rw::Matrix* pMatrix = pFrame->getLTM();
        int32 atomicId = GetAtomicId(pAtomic);
        float dotProduct = GetDotProductWithCameraVector(pMatrix, pCarFrame->getLTM(), atomicId);

        if (gVehicleDistanceFromCamera > ms_cullBigCompsDist && !(atomicId & VEHICLE_ATOMIC_DONTCULL) && gAngleWithHorizontal < 0.2f && dotProduct > 0.0f)
        {
            if ((atomicId & VEHICLE_ATOMIC_FLAT) || dotProduct * dotProduct > gVehicleDistanceFromCamera * 0.1f)
                return;
        }

        if (atomicId & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera - 0.0001f, renderFn))
                renderFn(pAtomic, 0.0f);
        }
        else
        {
            if (!InsertAtomicIntoSortedList(pAtomic, gVehicleDistanceFromCamera + dotProduct, renderFn))
                renderFn(pAtomic, 0.0f);
        }
    }
}

void CVisibilityPlugins::RenderVehicleLoDetailCB_Boat(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera >= ms_vehicleLod0Dist)
    {
        SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD);

        rw::Clump* pClump = pAtomic->clump;
        uint32 alpha = GetClumpAlpha(pClump);

        if (alpha == 255)
            rw::Atomic::defaultRenderCB(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return;
}

void CVisibilityPlugins::RenderVehicleHiDetailCB_Boat(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        rw::Atomic::defaultRenderCB(pAtomic);
    }

    return;
}

void CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_Boat(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        RenderVehicleCB_ControlRenderMultiPassLOD(pAtomic, gVehicleDistanceFromCamera);

        if (GetAtomicId(pAtomic) & VEHICLE_ATOMIC_ALPHA)
        {
            if (!InsertAtomicIntoBoatSortedList(pAtomic, gVehicleDistanceFromCamera))
                rw::Atomic::defaultRenderCB(pAtomic);
        }
        else
        {
            rw::Atomic::defaultRenderCB(pAtomic);
        }
    }

    return;
}

void CVisibilityPlugins::RenderPedCB(rw::Atomic* pAtomic)
{
    rw::Clump* pClump = pAtomic->clump;
    float len = GetDistanceSquaredFromCamera(pClump->getFrame());

    if (len < ms_pedLodDist)
    {
        uint32 alpha = GetClumpAlpha(pClump);

        if (alpha == 255)
            rw::Atomic::defaultRenderCB(pAtomic);
        else
            RenderAtomicWithAlpha(pAtomic, alpha);
    }

    return;
}

void CVisibilityPlugins::RenderFadingClumpCB(rw::Atomic* pAtomic)
{
    rw::Clump* pClump = pAtomic->clump;
    uint32 alpha = GetClumpAlpha(pClump);

    if (alpha == 255)
        rw::Atomic::defaultRenderCB(pAtomic);
    else
        RenderAtomicWithAlpha(pAtomic, alpha);

    return;
}

void CVisibilityPlugins::RenderWeaponCB(rw::Atomic* pAtomic)
{
    rw::Clump* pClump = pAtomic->clump;
    CClumpModelInfo* pModelInfo = GetClumpModelInfo(pClump);
    float len = GetDistanceSquaredFromCamera(pClump->getFrame());
    float lodDist = pModelInfo->GetLodDistance();

    if (len < lodDist * lodDist)
        rw::Atomic::defaultRenderCB(pAtomic);

    return;
}

void CVisibilityPlugins::SetAtomicRenderCallback(rw::Atomic* pAtomic, rw::Atomic::RenderCB renderCB)
{
    if (renderCB == NULL)
        renderCB = rw::Atomic::defaultRenderCB;

    pAtomic->setRenderCB(renderCB);
}

void CVisibilityPlugins::SetRenderWareCamera(rw::Camera* pCamera)
{
    ms_pCamera = pCamera;
    ms_pCameraPosn = (&pCamera->getFrame()->matrix.pos);

    ms_cullCompsDist = SQR(TheCamera.LODDistMultiplier * 20.0f);
    ms_cullBigCompsDist = SQR(TheCamera.LODDistMultiplier * 50.0f);

    ms_vehicleLod0RenderMultiPassDist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 45.0f);
    ms_vehicleLod0Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 70.0f);
    ms_vehicleLod1Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 150.0f);
    ms_bigVehicleLod0Dist = 2.0f * SQR(TheCamera.GenerationDistMultiplier * 150.0f);

    ms_pedLodDist = 2.0f * SQR(TheCamera.LODDistMultiplier * 60.0f);
    ms_pedFadeDist = 2.0f * SQR(TheCamera.LODDistMultiplier * 70.0f);
}

void CVisibilityPlugins::SetFrameHierarchyId(rw::Frame* pFrame, intptr_t value)
{
    FRAMEPLG(pFrame, m_hierarchyId) = value;
}

intptr_t CVisibilityPlugins::GetFrameHierarchyId(rw::Frame* pFrame)
{
    return FRAMEPLG(pFrame, m_hierarchyId);
}

rw::bool32 CVisibilityPlugins::DefaultVisibilityCB(rw::Clump* pClump)
{
    return TRUE;
}

rw::bool32 CVisibilityPlugins::FrustumSphereCB(rw::Clump* pClump)
{
    rw::Sphere sphere;
    rw::Frame* pFrame = pClump->getFrame();
    CClumpModelInfo* pModel = (CClumpModelInfo*)GetFrameHierarchyId(pFrame);

    sphere.radius = pModel->GetColModel().GetBoundRadius();
    sphere.center.x = (pModel->GetColModel().GetBoundOffset()).x;
    sphere.center.y = pModel->GetColModel().GetBoundSphere().m_vecCentre.y;
    sphere.center.z = pModel->GetColModel().GetBoundSphere().m_vecCentre.z;

    rw::V3d::transformPoints(&sphere.center, &sphere.center, 1, pFrame->getLTM());

    return (ms_pCamera->frustumTestSphere(&sphere) != rw::Camera::SPHEREOUTSIDE);
}

rw::bool32 CVisibilityPlugins::VehicleVisibilityCB(rw::Clump* pClump)
{
    if (GetDistanceSquaredFromCamera(pClump->getFrame()) > ms_vehicleLod1Dist)
        return FALSE;

    return FrustumSphereCB(pClump);
}

rw::bool32 CVisibilityPlugins::VehicleVisibilityCB_BigVehicle(rw::Clump* pClump)
{
    return FrustumSphereCB(pClump);
}

void CVisibilityPlugins::SetClumpModelInfo(rw::Clump* pClump, CClumpModelInfo* pModelInfo)
{
    SetFrameHierarchyId(pClump->getFrame(), (intptr_t)pModelInfo);

    if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        int32 type = ((CVehicleModelInfo*)pModelInfo)->GetVehicleClass();

        if (type == VEHICLE_TYPE_TRAIN || type == VEHICLE_TYPE_FAKE_PLANE)
            CLUMPPLG(pClump, m_visibilityCB) = VehicleVisibilityCB_BigVehicle;
        else
            CLUMPPLG(pClump, m_visibilityCB) = VehicleVisibilityCB;
    }
}

CClumpModelInfo* CVisibilityPlugins::GetClumpModelInfo(rw::Clump* pClump)
{
    return (CClumpModelInfo*)GetFrameHierarchyId(pClump->getFrame());
}

void CVisibilityPlugins::SetClumpAlpha(rw::Clump* pClump, int32 alpha)
{
    CLUMPPLG(pClump, m_alpha) = alpha;
}

int32 CVisibilityPlugins::GetClumpAlpha(rw::Clump* pClump)
{
    return CLUMPPLG(pClump, m_alpha);
}

void CVisibilityPlugins::InitAlphaAtomicList()
{
    m_alphaList.Clear();
}

void CVisibilityPlugins::InitAlphaEntityList()
{
    ZoneScopedN("CVisibilityPlugins::InitAlphaEntityList");
    m_alphaEntityList.Clear();
    m_alphaBoatAtomicList.Clear();
    m_alphaUnderwaterEntityList.Clear();
    m_alphaReallyDrawLastList.Clear();
}

bool CVisibilityPlugins::InsertAtomicIntoSortedList(rw::Atomic* pAtomic, float dist, RenderFunction renderFn)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = renderFn;
    info.dist = dist;

    return m_alphaList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertAtomicIntoBoatSortedList(rw::Atomic* pAtomic, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = RenderAtomic;
    info.dist = dist;

    return m_alphaBoatAtomicList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoSortedList(CEntity* pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    if (pEntity->GetModelIndex() == MODEL_GRASSHOUSE)
    {
        if (InsertEntityIntoReallyDrawLastList(pEntity, dist))
            return true;
    }

    if (pEntity->m_nFlags.bUnderwater)
        return m_alphaUnderwaterEntityList.InsertSorted(info) != NULL;

    return m_alphaEntityList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoUnderwaterList(CEntity* pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    return m_alphaUnderwaterEntityList.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertEntityIntoReallyDrawLastList(CEntity* pEntity, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pEntity;
    info.RenderFn = RenderEntity;
    info.dist = dist;

    return m_alphaReallyDrawLastList.InsertSorted(info) != NULL;
}

void CVisibilityPlugins::RenderAlphaAtomics()
{
    RenderOrderedList(m_alphaList);
}

void CVisibilityPlugins::RenderBoatAlphaAtomics()
{
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    RenderOrderedList(m_alphaBoatAtomicList);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

void CVisibilityPlugins::RenderClumpBoatAlphaAtomics(rw::Clump* pClump)
{
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    CLink<AlphaObjectInfo>* pLink = m_alphaBoatAtomicList.GetLast()->GetPrevious();
    while (pLink != m_alphaBoatAtomicList.GetFirst())
    {
        CLink<AlphaObjectInfo>* pPrevious = pLink->GetPrevious();
        if (((rw::Atomic*)pLink->item.pObj)->clump == pClump)
        {
            pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
            m_alphaBoatAtomicList.Remove(pLink);
        }
        pLink = pPrevious;
    }
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

void CVisibilityPlugins::RenderAtomic(void* pObj, float dist)
{
    rw::Atomic::defaultRenderCB((rw::Atomic*)pObj);
}

// silentpatch: rotors and props fading between their static and blurred atomics, blended and without the alpha test
void CVisibilityPlugins::RenderBlurredAtomic(void* pObj, float dist)
{
    uint32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
    uint32 vertexAlpha = rw::GetRenderState(rw::VERTEXALPHA);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::Atomic::defaultRenderCB((rw::Atomic*)pObj);
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
    rw::SetRenderState(rw::VERTEXALPHA, vertexAlpha);
}

void CVisibilityPlugins::RenderEntity(void* pObj, float dist)
{
    CBaseModelInfo* pModelInfo;
    CEntity* pEntity = (CEntity*)pObj;

    if (!pEntity->GetRwObject())
        return;

    pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    if (pModelInfo->GetDontWriteZBuffer())
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);

    if (pEntity->m_nFlags.bDistanceFade)
    {
        rw::SetRenderState(rw::ALPHATESTREF, 0);

        bool bResetColours;
        int32 alpha = CalculateFadingAtomicAlpha(pModelInfo, pEntity, dist);

        pEntity->m_nFlags.bImBeingRendered = true;

        if (!pEntity->m_nFlags.bBackfaceCulled)
            rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

        bResetColours = pEntity->SetupLighting();

        // sa-mp: object materials, this path draws the rw object without CObject::Render
        bool bNetMaterials = pEntity->GetIsTypeObject() && ObjectMaterialRenderBegin((CObject*)pEntity);

        if (pEntity->GetRwObject()->type == rw::Atomic::ID)
            RenderFadingAtomic(pModelInfo, (rw::Atomic*)pEntity->GetRwObject(), alpha);
        else
            RenderFadingClump(pModelInfo, (rw::Clump*)pEntity->GetRwObject(), alpha);

        if (bNetMaterials)
            ObjectMaterialRenderEnd((CObject*)pEntity);

        pEntity->RemoveLighting(bResetColours);

        pEntity->m_nFlags.bImBeingRendered = false;

        if (!pEntity->m_nFlags.bBackfaceCulled)
            rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    }
    else
    {
        if (!CGame::currArea && !pModelInfo->GetDontWriteZBuffer())
            rw::SetRenderState(rw::ALPHATESTREF, 100);
        else
            rw::SetRenderState(rw::ALPHATESTREF, 0);

        CRenderer::RenderOneNonRoad(pEntity);
    }

    if (pModelInfo->GetDontWriteZBuffer())
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
}

static void RenderEntityAlphaMeshes(void* pObj, float dist);
static void RenderEntityNothing(void* pObj, float dist);

// the lists' entities fetched ahead, up to this many
static const int32 MAX_PREFETCH_ENTITIES = 256;

// the entity an info's render function draws, NULL for an atomic's
static CEntity* GetRenderedEntity(const CVisibilityPlugins::AlphaObjectInfo& info)
{
    if (info.RenderFn == CVisibilityPlugins::RenderEntity || info.RenderFn == RenderEntityAlphaMeshes)
        return (CEntity*)info.pObj;
    return NULL;
}

void CVisibilityPlugins::RenderOrderedList(CLinkList<AlphaObjectInfo>& list)
{
    CLink<AlphaObjectInfo>* pLink;

    // optimisation: the entities' render data fetched ahead, as the opaque list's
    CEntity* apEntities[MAX_PREFETCH_ENTITIES];
    int32 n = 0;
    for (pLink = list.GetLast()->GetPrevious(); pLink != list.GetFirst() && n < MAX_PREFETCH_ENTITIES; pLink = pLink->GetPrevious())
        apEntities[n++] = GetRenderedEntity(pLink->item);

    int32 i = 0;
    for (pLink = list.GetLast()->GetPrevious(); pLink != list.GetFirst(); pLink = pLink->GetPrevious(), i++)
    {
        CRenderer::PrefetchRenderData(apEntities, i, n);
        pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
    }
}

// a sorted entity whose opaque meshes RenderSortedEntitiesOpaqueMeshes drew
static void RenderEntityAlphaMeshes(void* pObj, float dist)
{
    CustomPipeSetMeshes(PIPE_MESHES_ALPHA);
    CVisibilityPlugins::RenderEntity(pObj, dist);
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
}

// one that had no others
static void RenderEntityNothing(void* pObj, float dist) {}

void CVisibilityPlugins::RenderSortedEntitiesOpaqueMeshes()
{
    ZoneScopedN("CVisibilityPlugins::RenderSortedEntitiesOpaqueMeshes");
    // optimisation: a tree's trunk with the rest of the world, not between the blended meshes back to front with a
    // shader and blend change each. an atomic's, as RenderEverythingBarRoads' blended meshes after the rest. a mirror's
    // render of the lists before has set the render functions already
    CLink<AlphaObjectInfo>* pLink;
    // optimisation: the entities' render data fetched ahead, as the opaque list's
    CEntity* apEntities[MAX_PREFETCH_ENTITIES];
    int32 n = 0;
    for (pLink = m_alphaEntityList.GetFirst()->GetNext(); pLink != m_alphaEntityList.GetLast() && n < MAX_PREFETCH_ENTITIES; pLink = pLink->GetNext())
        apEntities[n++] = pLink->item.RenderFn == RenderEntityNothing ? (CEntity*)pLink->item.pObj : GetRenderedEntity(pLink->item);

    int32 i = 0;
    for (pLink = m_alphaEntityList.GetFirst()->GetNext(); pLink != m_alphaEntityList.GetLast(); pLink = pLink->GetNext(), i++)
    {
        CRenderer::PrefetchRenderData(apEntities, i, n);
        AlphaObjectInfo& info = pLink->item;
        if (info.RenderFn != RenderEntity && info.RenderFn != RenderEntityAlphaMeshes && info.RenderFn != RenderEntityNothing)
            continue;
        CEntity* pEntity = (CEntity*)info.pObj;
        if (pEntity->m_nFlags.bDistanceFade || !(pEntity->GetIsTypeBuilding() || pEntity->GetIsTypeObject()) || !pEntity->GetRwObject() ||
            pEntity->GetRwObject()->type != rw::Atomic::ID || CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetDontWriteZBuffer())
            continue;

        CustomPipeSetMeshes(PIPE_MESHES_OPAQUE);
        CRenderer::RenderOneNonRoad(pEntity);
        info.RenderFn = CustomPipeSkippedAlpha() ? RenderEntityAlphaMeshes : RenderEntityNothing;
    }
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
}

void CVisibilityPlugins::RenderFadingEntities()
{
    RenderOrderedList(m_alphaEntityList);

    RenderBoatAlphaAtomics();
}

void CVisibilityPlugins::RenderFadingUnderwaterEntities()
{
    RenderOrderedList(m_alphaUnderwaterEntityList);
}

void CVisibilityPlugins::RenderReallyDrawLastObjects()
{
    CRenderZone zone("CVisibilityPlugins::RenderReallyDrawLastObjects");
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    SetAmbientColours();
    DeActivateDirectional();

    RenderOrderedList(m_alphaReallyDrawLastList);

    rw::SetRenderState(rw::FOGENABLE, FALSE);
}

float CVisibilityPlugins::GetDistanceSquaredFromCamera(rw::Frame* pFrame)
{
    rw::Matrix* pMatrix = pFrame->getLTM();
    rw::V3d* pAtomPosn = (&pMatrix->pos);
    float dx = pAtomPosn->x - ms_pCameraPosn->x;
    float dy = pAtomPosn->y - ms_pCameraPosn->y;
    float dz = pAtomPosn->z - ms_pCameraPosn->z;

    return dx * dx + dy * dy + dz * dz;
}

float CVisibilityPlugins::GetDistanceSquaredFromCamera(rw::V3d* pVec)
{
    float dx = pVec->x - ms_pCameraPosn->x;
    float dy = pVec->y - ms_pCameraPosn->y;
    float dz = pVec->z - ms_pCameraPosn->z;

    return dx * dx + dy * dy + dz * dz;
}
