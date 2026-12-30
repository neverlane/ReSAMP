#include "VisibilityPlugins.h"

#include "../../Core/Maths/Maths.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Renderer/Pipes/CustomBuildingDNPipeline.h"
#include "../../Renderer/Pipes/CustomBuildingPipeline.h"
#include "../../Renderer/Pipes/CustomCarEnvMapPipeline.h"
#include "../../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Lights.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Game.h"
#include "../Objects/ObjectMaterial.h"
#include "Frame.h"
#include "FrameView.h"
#include "PostEffects.h"
#include "Renderer.h"

#include <tracy/Tracy.hpp>

#include <algorithm>
#include <float.h>
#include <new>
#include <vector>

#define SQR(x) ((x) * (x))

#define rwID_VISIBILITYATOMIC 0x0253F200
#define rwID_VISIBILITYCLUMP 0x0253F201
#define rwID_VISIBILITYFRAME 0x0253F202

typedef rw::bool32 (*ClumpVisibilityCallback)(rw::Clump*);

struct AtomicVisibilityPlugin
{
    int16 m_modelId;
    uint16 m_flags;
    int16 m_alpha;            // of all its materials, -1 for their own
};

struct FrameVisibilityPlugin
{
    intptr_t m_hierarchyId;            // a CClumpModelInfo *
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

struct SBoatGlass
{
    float dist;
    int32 list;
    SDrawRange range;
};

// what a thread has put in its list, and what it needs meanwhile
struct SSceneList
{
    rw::vk::DrawList* pDraws;
    rw::vk::DrawList* pWeapons;
    SDrawRange weapons;
    // of the vehicle being drawn
    CLinkList<CVisibilityPlugins::AlphaObjectInfo> alphaAtomics;
    CLinkList<CVisibilityPlugins::AlphaObjectInfo> boatAtomics;
    std::vector<SBoatGlass> boatGlass;
    // drawn already, their weapons aren't
    std::vector<CPed*> armedPeds;
};
static SSceneList s_aSceneLists[NUM_SCENE_SETS][NUM_SCENE_LISTS];
static thread_local int32 s_nSceneSet;
// the one the thread has begun
static thread_local SSceneList* s_pSceneList;
// the main thread's, whether RenderWeaponPedsForPC draws the scene's
static bool s_bWeaponsLeft;

// what's drawn without one (a model preview) is the main thread's
static SSceneList& GetSceneList()
{
    return s_pSceneList ? *s_pSceneList : s_aSceneLists[s_nSceneSet][SCENE_LIST_MAIN];
}

// the near half's first of the sorted entities, NULL when all are the far one's
static CLink<CVisibilityPlugins::AlphaObjectInfo>* s_pNearFadingEntities;

static thread_local float gVehicleDistanceFromCamera;
static thread_local float gAngleWithHorizontal;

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
    ATOMICPLG(atom, m_alpha) = -1;
    return atom;
}

void* CVisibilityPlugins::AtomicCopyConstructor(void* pDestAtom, void* pSrcAtom, int32 offset, int32 size)
{
    ATOMICPLG(pDestAtom, m_modelId) = ATOMICPLG(pSrcAtom, m_modelId);
    ATOMICPLG(pDestAtom, m_flags) = ATOMICPLG(pSrcAtom, m_flags);
    ATOMICPLG(pDestAtom, m_alpha) = ATOMICPLG(pSrcAtom, m_alpha);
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
    rw::vk::atomicAlphaCB = [](rw::Atomic* pAtomic) -> int32 { return ATOMICPLG(pAtomic, m_alpha); };
    ms_atomicPluginOffset = rw::Atomic::registerPlugin(sizeof(AtomicVisibilityPlugin), rwID_VISIBILITYATOMIC, AtomicConstructor, AtomicDestructor, AtomicCopyConstructor);

    ms_framePluginOffset = rw::Frame::registerPlugin(sizeof(FrameVisibilityPlugin), rwID_VISIBILITYFRAME, FrameConstructor, FrameDestructor, FrameCopyConstructor);

    ms_clumpPluginOffset = rw::Clump::registerPlugin(sizeof(ClumpVisibilityPlugin), rwID_VISIBILITYCLUMP, ClumpConstructor, ClumpDestructor, ClumpCopyConstructor);

    return (ms_atomicPluginOffset != -1 && ms_clumpPluginOffset != -1);
}

void CVisibilityPlugins::Initialise()
{
    for (auto& aLists : s_aSceneLists)
        for (SSceneList& scene : aLists)
        {
            scene.pDraws = rw::vk::createDrawList();
            scene.pWeapons = rw::vk::createDrawList();
            scene.weapons = {0, 0};
            for (CLinkList<AlphaObjectInfo>* pList : {&scene.alphaAtomics, &scene.boatAtomics})
            {
                // the original's 20 parts were too few: a part past them was drawn at once, before what's behind it
                pList->Init(pList == &scene.alphaAtomics ? 100 : 20);
                pList->GetFirst()->item.dist = 0.0f;
                pList->GetLast()->item.dist = 100000000.0f;
            }
        }

    m_alphaEntityList.Init(1000);
    m_alphaEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaEntityList.GetLast()->item.dist = 100000000.0f;

    m_alphaUnderwaterEntityList.Init(100);
    m_alphaUnderwaterEntityList.GetFirst()->item.dist = 0.0f;
    m_alphaUnderwaterEntityList.GetLast()->item.dist = 100000000.0f;

    m_alphaReallyDrawLastList.Init(50);
    m_alphaReallyDrawLastList.GetFirst()->item.dist = 0.0f;
    m_alphaReallyDrawLastList.GetLast()->item.dist = 100000000.0f;
}

void CVisibilityPlugins::Shutdown()
{
    for (auto& aLists : s_aSceneLists)
        for (SSceneList& scene : aLists)
        {
            rw::vk::destroyDrawList(scene.pDraws);
            rw::vk::destroyDrawList(scene.pWeapons);
            scene.pDraws = scene.pWeapons = NULL;
            scene.alphaAtomics.Shutdown();
            scene.boatAtomics.Shutdown();
        }
    m_alphaEntityList.Shutdown();
    m_alphaUnderwaterEntityList.Shutdown();
    m_alphaReallyDrawLastList.Shutdown();
}

void CVisibilityPlugins::SetSceneSet(int32 set)
{
    s_nSceneSet = set;
}

int32 CVisibilityPlugins::GetSceneSet()
{
    return s_nSceneSet;
}

void CVisibilityPlugins::OpenSceneList(int32 list, rw::World* pWorld)
{
    SSceneList& scene = s_aSceneLists[s_nSceneSet][list];
    // the parts' are opened before the camera's update
    rw::vk::openList(scene.pDraws, pWorld, Scene.camera);
    scene.boatAtomics.Clear();
    scene.boatGlass.clear();
    scene.armedPeds.clear();

    rw::vk::openList(scene.pWeapons, pWorld, Scene.camera);
    scene.weapons = {0, 0};
    if (list == SCENE_LIST_MAIN)
        s_bWeaponsLeft = true;

    rw::vk::beginList(scene.pWeapons);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    rw::SetRenderState(rw::ALPHATESTREF, 20);
    rw::vk::endList(scene.pWeapons);
}

void CVisibilityPlugins::BeginSceneList(int32 list)
{
    ASSERT(!s_pSceneList);
    s_pSceneList = &s_aSceneLists[s_nSceneSet][list];
    rw::vk::beginList(s_pSceneList->pDraws);
}

void CVisibilityPlugins::EndSceneList()
{
    rw::vk::endList(s_pSceneList->pDraws);
    s_pSceneList = NULL;
}

int32 CVisibilityPlugins::GetSceneListLength()
{
    return rw::vk::listLength(s_pSceneList->pDraws);
}

void CVisibilityPlugins::DrawSceneList(int32 list, const SDrawRange& range)
{
    rw::vk::drawList(s_aSceneLists[s_nSceneSet][list].pDraws, range.first, range.last);
}

void CVisibilityPlugins::AddWeaponPedForPC(CPed* pPed)
{
    GetSceneList().armedPeds.push_back(pPed);
}

static void DrawWeapons(CPed* pPed)
{
    if (!pPed->m_pWeaponClump)
        return;

    const bool bResetColours = pPed->SetupLighting();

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

    pPed->RemoveLighting(bResetColours);
}

void CVisibilityPlugins::DrawWeaponsOfPeds()
{
    SSceneList& scene = GetSceneList();
    if (scene.armedPeds.empty())
        return;

    if (s_pSceneList)
    {
        rw::vk::endList(scene.pDraws);
        rw::vk::beginList(scene.pWeapons);
    }
    for (CPed* pPed : scene.armedPeds)
        DrawWeapons(pPed);
    scene.armedPeds.clear();
    if (s_pSceneList)
    {
        rw::vk::endList(scene.pWeapons);
        rw::vk::beginList(scene.pDraws);
        scene.weapons.last = rw::vk::listLength(scene.pWeapons);
    }
}

void CVisibilityPlugins::RenderSceneListWeapons(int32 list)
{
    const SSceneList& scene = s_aSceneLists[s_nSceneSet][list];
    rw::vk::drawList(scene.pWeapons, scene.weapons.first, scene.weapons.last);
}

void CVisibilityPlugins::RenderWeaponPedsForPC()
{
    CRenderZone zone("CVisibilityPlugins::RenderWeaponPedsForPC");
    if (!s_bWeaponsLeft)
        return;
    for (int32 i = 0; i < NUM_SCENE_LISTS; i++)
        RenderSceneListWeapons(i);
}

void CVisibilityPlugins::ResetWeaponPedsForPC()
{
    s_bWeaponsLeft = false;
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

void CVisibilityPlugins::SetAtomicAlpha(rw::Atomic* pAtomic, int32 alpha)
{
    ATOMICPLG(pAtomic, m_alpha) = alpha;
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
    rw::vk::drawSwaps.maxAlpha = alpha;
    rw::Atomic::defaultRenderCB(pAtomic);
    rw::vk::drawSwaps.maxAlpha = -1;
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
        else
            dotProduct2 = rw::dot(result, *(&pCarMatrix->up));

        if (dotProduct < 0.0f && dotProduct2 < 0.0f)
            dotProduct += dotProduct2;

        if (dotProduct > 0.0f && dotProduct2 > 0.0f)
            dotProduct += dotProduct2;
    }

    return dotProduct;
}

// the main rotor's place in the list, squared as the parts', when it's behind the rest of the helicopter
static const float ROTOR_BEHIND_DIST = 10000000.0f;

// where a see-through part comes in its vehicle's list. The original took the vehicle's distance and moved it along its
// length for some parts and its width for others, so a side window and a tail light changed places with the view
static float GetPartDistance(rw::Atomic* pAtomic)
{
    return CVisibilityPlugins::GetDistanceSquaredFromCamera(&pAtomic->getWorldBoundingSphere()->center);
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

        if (!InsertAtomicIntoSortedList(pAtomic, GetPartDistance(pAtomic)))
            rw::Atomic::defaultRenderCB(pAtomic);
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

        // over all of it or behind all of it, by the side of the disc the camera is on: its centre's distance doesn't tell
        if (!InsertAtomicIntoSortedList(pAtomic, dotProduct < 0.0f ? 0.0f : ROTOR_BEHIND_DIST, RenderBlurredAtomic))
            RenderBlurredAtomic(pAtomic, 0.0f);
    }

    return;
}

void CVisibilityPlugins::RenderHeliTailRotorAlphaCB(rw::Atomic* pAtomic)
{
    if (gVehicleDistanceFromCamera < ms_vehicleLod0Dist)
    {
        if (!InsertAtomicIntoSortedList(pAtomic, GetPartDistance(pAtomic), RenderBlurredAtomic))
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

        if (!InsertAtomicIntoSortedList(pAtomic, GetPartDistance(pAtomic)))
            rw::Atomic::defaultRenderCB(pAtomic);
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

        if (!InsertAtomicIntoSortedList(pAtomic, GetPartDistance(pAtomic), renderFn))
            renderFn(pAtomic, 0.0f);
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

    // a car's far side shows through its windows: the original left its doors and windows out from 20 m on, 50 m for a big
    // vehicle
    ms_cullCompsDist = FLT_MAX;
    ms_cullBigCompsDist = FLT_MAX;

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
    GetSceneList().alphaAtomics.Clear();
}

void CVisibilityPlugins::InitAlphaEntityList()
{
    ZoneScopedN("CVisibilityPlugins::InitAlphaEntityList");
    s_pNearFadingEntities = NULL;
    m_alphaEntityList.Clear();
    m_alphaUnderwaterEntityList.Clear();
    m_alphaReallyDrawLastList.Clear();
}

bool CVisibilityPlugins::InsertAtomicIntoSortedList(rw::Atomic* pAtomic, float dist, RenderFunction renderFn)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = renderFn;
    info.dist = dist;

    return GetSceneList().alphaAtomics.InsertSorted(info) != NULL;
}

bool CVisibilityPlugins::InsertAtomicIntoBoatSortedList(rw::Atomic* pAtomic, float dist)
{
    AlphaObjectInfo info;
    info.pObj = pAtomic;
    info.RenderFn = RenderAtomic;
    info.dist = dist;

    return GetSceneList().boatAtomics.InsertSorted(info) != NULL;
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

// whether CustomPipeRender draws it, and so only the meshes CustomPipeSetMeshes chose
static bool IsCustomPiped(const rw::Atomic* pAtomic)
{
    const uint32 pipeId = pAtomic->pipeline ? pAtomic->pipeline->pluginID : 0;
    return pipeId == CUSTOM_CAR_ENVMAP_PIPE_ID || pipeId == CUSTOM_BUILDING_PIPE_ID || pipeId == CUSTOM_BUILDING_DN_PIPE_ID;
}

void CVisibilityPlugins::RenderAlphaAtomics(bool bGlassWritesDepth)
{
    CLinkList<AlphaObjectInfo>& atomics = GetSceneList().alphaAtomics;
    if (atomics.GetFirst()->GetNext() == atomics.GetLast())
        return;

    // all the parts' solid meshes, then their glass. A door is its panel and its window in one part and the body has the
    // windscreen, so no order of the parts is right from every side: a panel was drawn over a window in front of it, or left
    // out behind it
    CustomPipeSetMeshes(PIPE_MESHES_OPAQUE);
    RenderOrderedList(atomics);
    const bool bGlass = CustomPipeSkippedAlpha();
    CustomPipeSetMeshes(PIPE_MESHES_ALPHA);
    if (bGlass)
    {
        // no window hides another behind it, in whatever order they come
        const uint32 zWrite = rw::GetRenderState(rw::ZWRITEENABLE);
        if (!bGlassWritesDepth)
            rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
        for (CLink<AlphaObjectInfo>* pLink = atomics.GetLast()->GetPrevious(); pLink != atomics.GetFirst(); pLink = pLink->GetPrevious())
        {
            // another pipeline's part was drawn whole above
            if (IsCustomPiped((rw::Atomic*)pLink->item.pObj))
                pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
        }
        rw::SetRenderState(rw::ZWRITEENABLE, zWrite);
    }
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
}

void CVisibilityPlugins::CollectBoatAlphaAtomics()
{
    SSceneList& scene = GetSceneList();
    CLinkList<AlphaObjectInfo>& atomics = scene.boatAtomics;
    if (atomics.GetFirst()->GetNext() == atomics.GetLast())
        return;

    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::ALPHATESTREF, g_view.area == AREA_MAIN_MAP ? 100 : 0);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    for (CLink<AlphaObjectInfo>* pLink = atomics.GetLast()->GetPrevious(); pLink != atomics.GetFirst(); pLink = pLink->GetPrevious())
    {
        const int32 first = GetSceneListLength();
        pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
        scene.boatGlass.push_back({pLink->item.dist, (int32)(&scene - s_aSceneLists[s_nSceneSet]), {first, GetSceneListLength()}});
    }
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    atomics.Clear();
}

void CVisibilityPlugins::RenderBoatAlphaAtomics()
{
    static std::vector<SBoatGlass> s_glass;
    s_glass.clear();
    for (const SSceneList& scene : s_aSceneLists[s_nSceneSet])
        s_glass.insert(s_glass.end(), scene.boatGlass.begin(), scene.boatGlass.end());
    std::stable_sort(s_glass.begin(), s_glass.end(), [](const SBoatGlass& a, const SBoatGlass& b) { return a.dist > b.dist; });
    for (const SBoatGlass& glass : s_glass)
        DrawSceneList(glass.list, glass.range);
}

void CVisibilityPlugins::RenderClumpBoatAlphaAtomics(rw::Clump* pClump)
{
    CLinkList<AlphaObjectInfo>& atomics = GetSceneList().boatAtomics;
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    CLink<AlphaObjectInfo>* pLink = atomics.GetLast()->GetPrevious();
    while (pLink != atomics.GetFirst())
    {
        CLink<AlphaObjectInfo>* pPrevious = pLink->GetPrevious();
        if (((rw::Atomic*)pLink->item.pObj)->clump == pClump)
        {
            pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
            atomics.Remove(pLink);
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
        if (!g_view.area && !pModelInfo->GetDontWriteZBuffer())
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
    CLink<AlphaObjectInfo>* pFrom = list.GetLast()->GetPrevious();

    // optimisation: the entities' render data fetched ahead, as the opaque list's
    CEntity* apEntities[MAX_PREFETCH_ENTITIES];
    int32 n = 0;
    for (pLink = pFrom; pLink != list.GetFirst() && n < MAX_PREFETCH_ENTITIES; pLink = pLink->GetPrevious())
        apEntities[n++] = GetRenderedEntity(pLink->item);

    int32 i = 0;
    for (pLink = pFrom; pLink != list.GetFirst(); pLink = pLink->GetPrevious(), i++)
    {
        CRenderer::PrefetchRenderData(apEntities, i, n);
        pLink->item.RenderFn(pLink->item.pObj, pLink->item.dist);
    }
}

// a sorted entity whose opaque meshes CollectSortedEntitiesOpaqueMeshes took
static void RenderEntityAlphaMeshes(void* pObj, float dist)
{
    CustomPipeSetMeshes(PIPE_MESHES_ALPHA);
    CVisibilityPlugins::RenderEntity(pObj, dist);
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
}

// one that had no others
static void RenderEntityNothing(void* pObj, float dist) {}

void CVisibilityPlugins::CollectSortedEntitiesOpaqueMeshes()
{
    ZoneScopedN("CVisibilityPlugins::CollectSortedEntitiesOpaqueMeshes");
    // optimisation: a tree's trunk with the rest of the world, not between the blended meshes back to front with a
    // shader and blend change each. an atomic's, as RenderEverythingBarRoads' blended meshes after the rest. a mirror's
    // render of the lists before has set the render functions already
    CLink<AlphaObjectInfo>* pLink;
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

// draws of a half of the sorted entities one after another, batched vehicles' or not
struct SFadingRun
{
    SDrawRange range;
    bool bBatched;
    // the batched ones' blended meshes
    int32 firstBlended, lastBlended;
};
static std::vector<SFadingRun> s_aFadingRuns[NUM_SCENE_SETS][NUM_SCENE_PART_JOBS];
// the half's vehicles' solid meshes are drawn, by the batch
static bool s_bFadingBatched[NUM_SCENE_SETS][NUM_SCENE_PART_JOBS];

// optimisation: whether a vehicle's opaque meshes are drawn at once with the half's others before the list, only the
// blended ones back to front with the rest of it
static bool IsVehicleBatched(const CVisibilityPlugins::AlphaObjectInfo& info)
{
    CEntity* pEntity = (CEntity*)info.pObj;
    if (info.RenderFn != CVisibilityPlugins::RenderEntity || !pEntity->GetIsTypeVehicle() || pEntity->m_nFlags.bDistanceFade || CustomPipeIsTessellated(info.dist))
        return false;
    // the lights' beams and what keeps the water out of a boat are drawn along with them
    CVehicle* pVehicle = (CVehicle*)pEntity;
    return pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT && !pVehicle->m_bLightOnFR && !pVehicle->m_bLightOnFL;
}

// about how long an entity of the list takes to draw
static int32 GetFadingEntityCost(const CVisibilityPlugins::AlphaObjectInfo& info)
{
    if (info.RenderFn == RenderEntityNothing)
        return 0;
    if (!((CEntity*)info.pObj)->GetIsTypeVehicle())
        return 1;
    // the near ones have more of their parts drawn
    return info.dist < 40.0f ? 12 : 4;
}

void CVisibilityPlugins::SplitFadingEntities(int32 nWithFar)
{
    CLink<AlphaObjectInfo>* pEnd = m_alphaEntityList.GetFirst();
    int32 total = nWithFar;
    for (CLink<AlphaObjectInfo>* pLink = pEnd->GetNext(); pLink != m_alphaEntityList.GetLast(); pLink = pLink->GetNext())
        total += GetFadingEntityCost(pLink->item);
    int32 cost = nWithFar;
    CLink<AlphaObjectInfo>* pLink = m_alphaEntityList.GetLast()->GetPrevious();
    for (; pLink != pEnd && cost * 2 < total; pLink = pLink->GetPrevious())
        cost += GetFadingEntityCost(pLink->item);
    s_pNearFadingEntities = pLink;
}

void CVisibilityPlugins::CollectFadingEntities(int32 half)
{
    std::vector<SFadingRun>& runs = s_aFadingRuns[s_nSceneSet][half];
    runs.clear();

    CLink<AlphaObjectInfo>* pNear = s_pNearFadingEntities ? s_pNearFadingEntities : m_alphaEntityList.GetFirst();
    CLink<AlphaObjectInfo>* pFrom = half == 0 ? m_alphaEntityList.GetLast()->GetPrevious() : pNear;
    CLink<AlphaObjectInfo>* pEnd = half == 0 ? pNear : m_alphaEntityList.GetFirst();
    CLink<AlphaObjectInfo>* pLink;

    CEntity* apEntities[MAX_PREFETCH_ENTITIES];
    int32 n = 0;
    for (pLink = pFrom; pLink != pEnd && n < MAX_PREFETCH_ENTITIES; pLink = pLink->GetPrevious())
        apEntities[n++] = GetRenderedEntity(pLink->item);

    const bool bBatchVehicles = !CPostEffects::IsVisionFXActive();
    int32 i = 0;
    for (pLink = pFrom; pLink != pEnd; pLink = pLink->GetPrevious(), i++)
    {
        CRenderer::PrefetchRenderData(apEntities, i, n);
        const AlphaObjectInfo& info = pLink->item;
        const bool bBatched = bBatchVehicles && IsVehicleBatched(info);
        const int32 first = GetSceneListLength();
        info.RenderFn(info.pObj, info.dist);
        const int32 last = GetSceneListLength();
        if (first == last)
            continue;
        if (!runs.empty() && runs.back().bBatched == bBatched)
            runs.back().range.last = last;
        else
            runs.push_back({{first, last}, bBatched, 0, 0});
    }
}

void CVisibilityPlugins::RenderFadingVehiclesSolid(int32 half)
{
    std::vector<SFadingRun>& runs = s_aFadingRuns[s_nSceneSet][half];
    s_bFadingBatched[s_nSceneSet][half] = std::any_of(runs.begin(), runs.end(), [](const SFadingRun& run) { return run.bBatched; }) && CustomPipeCarBatchBegin();
    if (!s_bFadingBatched[s_nSceneSet][half])
        return;
    for (SFadingRun& run : runs)
    {
        if (!run.bBatched)
            continue;
        run.firstBlended = CustomPipeGetNumCarBlended();
        DrawSceneList(half, run.range);
        run.lastBlended = CustomPipeGetNumCarBlended();
    }
    CustomPipeCarBatchEnd();
}

void CVisibilityPlugins::RenderFadingEntities(int32 half)
{
    const std::vector<SFadingRun>& runs = s_aFadingRuns[s_nSceneSet][half];
    if (runs.empty())
        return;
    if (!s_bFadingBatched[s_nSceneSet][half])
    {
        DrawSceneList(half, {runs.front().range.first, runs.back().range.last});
        return;
    }
    for (const SFadingRun& run : runs)
    {
        if (run.bBatched)
            CustomPipeRenderCarBlended(run.firstBlended, run.lastBlended);
        else
            DrawSceneList(half, run.range);
    }
}

void CVisibilityPlugins::CollectFadingUnderwaterEntities()
{
    RenderOrderedList(m_alphaUnderwaterEntityList);
}

static SDrawRange s_reallyDrawLast;

static void SetReallyDrawLastStates()
{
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
}

void CVisibilityPlugins::CollectReallyDrawLastObjects()
{
    s_reallyDrawLast.first = GetSceneListLength();
    SetReallyDrawLastStates();
    // the scene's dual pass is off by then
    rw::SetRenderState(rw::GSALPHATEST, FALSE);
    RenderOrderedList(m_alphaReallyDrawLastList);
    rw::SetRenderState(rw::GSALPHATEST, TRUE);
    s_reallyDrawLast.last = GetSceneListLength();
}

void CVisibilityPlugins::RenderReallyDrawLastObjects()
{
    CRenderZone zone("CVisibilityPlugins::RenderReallyDrawLastObjects");
    SetReallyDrawLastStates();
    DrawSceneList(SCENE_LIST_MAIN, s_reallyDrawLast);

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
