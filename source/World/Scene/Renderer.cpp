#include "Renderer.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Templates/PtrList.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/TimeModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedAttachments.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Tasks/TaskJumpFall.h"
#include "../../Renderer/Pipes/CarFXRenderer.h"
#include "../../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Lights.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../2dEffect.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Entity/Physical.h"
#include "../Game.h"
#include "../Glass.h"
#include "../Objects/Object.h"
#include "../Sector.h"
#include "../Streaming/Streaming.h"
#include "../Water/WaterLevel.h"
#include "../Weather/Clock.h"
#include "../Weather/TimeCycle.h"
#include "../World.h"
#include "../ZoneCull.h"
#include "Effects/SpecialFX.h"
#include "Frame.h"
#include "FrameView.h"
#include "GpuScene.h"
#include "PointLights.h"
#include "PostEffects.h"
#include "RtShadows.h"
#include "Shadows.h"
#include "VisibilityPlugins.h"
#include "WorldScan.h"

#include <algorithm>
#if defined(COMPILER_MSVC)
#include <xmmintrin.h>
#endif
#include <tracy/Tracy.hpp>

struct EntityInfo
{
    CEntity* pEntity;
    float dist;
};

#define MAX_LOD_RENDER_LIST 4000
#define LOD_FADE_LENGTH 20.0f
#define LOD_SECTOR_TO_WORLD(n) (((n) - 15) * 200.0f)

CVector CRenderer::ms_vecCameraPosition;
static CEntity** gpEntityList;
bool CRenderer::ms_bInTheSky;
bool CRenderer::m_loadingPriority;
float CRenderer::ms_fCameraHeading;
float CRenderer::ms_fFarClipPlane;
int32 CRenderer::ms_nNoOfVisibleEntities;
int32 CRenderer::ms_nNoOfVisibleLods;
int32 CRenderer::ms_nNoOfInVisibleEntities;
CRenderer::CullStats CRenderer::ms_cullStats;
CEntity* CRenderer::ms_aVisibleEntityPtrs[MAX_VISIBLE_ENTITY_PTRS];
CEntity* CRenderer::ms_aVisibleLodPtrs[MAX_VISIBLE_LOD_PTRS];
CEntity* CRenderer::ms_aInVisibleEntityPtrs[MAX_INVISIBLE_ENTITY_PTRS];
CEntity* CRenderer::m_pFirstPersonVehicle;
EntityInfo* CRenderer::ms_pLodRenderList;
// set when the camera hardly moved since the last ScanWorld, read by nothing here
static int32 gStreamingFlags;
static CEntity** gpEntityListEnd;
static CPtrList* s_apPtrLists[5];
static EntityInfo s_aLodRenderList[MAX_LOD_RENDER_LIST];
bool CRenderer::ms_bRenderOutsideTunnels;
bool CRenderer::ms_bRenderTunnels;
float CRenderer::ms_lodDistScale = 1.2f;
float CRenderer::ms_lowLodDistScale = 1.0f;
static const float gfLowLodScaleMinHeight = 80.0f;
static const float gfLowLodScaleMaxHeight = 250.0f;
static const float gfLowLodScaleMax = 2.2f;
static const float TEST_BASE_LIGHTING_VAL = 0.05f;
static CEntity* s_aDeferredPedPtrs[MAX_VISIBLE_ENTITY_PTRS];
static CEntity* s_aAlphaDeferredPtrs[MAX_VISIBLE_ENTITY_PTRS];
static CEntity* s_aLodAlphaDeferredPtrs[MAX_VISIBLE_LOD_PTRS];
static int32 s_nNoOfDeferredPeds;
static int32 s_nNoOfAlphaDeferred;
static int32 s_nNoOfLodAlphaDeferred;
static SDrawRange s_sortedOpaqueDraws;
static SDrawRange s_roadDraws;
static SDrawRange s_barRoadsDraws;
static SDrawRange s_lodDraws;
static SDrawRange s_lodAlphaDraws;
static SDrawRange s_alphaDraws;
static SDrawRange s_aDeferredPedDraws[NUM_SCENE_SETS];
static SDrawRange s_underwaterDraws;
static SDrawRange s_firstPersonDraws;
static float s_aVisibleEntityDists[MAX_VISIBLE_ENTITY_PTRS];
static float s_aVisibleLodDists[MAX_VISIBLE_LOD_PTRS];

struct tSortedEntity
{
    float dist;
    CEntity* pEntity;
};

// optimisation: front to back, what's nearer fills the depth first and hides what's behind it from the pixel shaders
static void SortFrontToBack(CEntity** apEntities, const float* aDists, int32 nEntities)
{
    ZoneScopedN("SortFrontToBack");
    static tSortedEntity s_aSorted[MAX_VISIBLE_ENTITY_PTRS];
    for (int32 i = 0; i < nEntities; i++)
    {
        s_aSorted[i].dist = aDists[i];
        s_aSorted[i].pEntity = apEntities[i];
    }
    std::sort(s_aSorted, s_aSorted + nEntities, [](const tSortedEntity& a, const tSortedEntity& b) { return a.dist < b.dist; });
    for (int32 i = 0; i < nEntities; i++)
        apEntities[i] = s_aSorted[i].pEntity;
}

void CRenderer::ConstructRenderList()
{
    ZoneScopedN("CRenderer::ConstructRenderList");
    int32 TunnelAttrFlags = CCullZones::FindTunnelAttributesForCoors(TheCamera.GetPosition());

    ms_bRenderTunnels = (TunnelAttrFlags & (ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION)) != 0;
    ms_bRenderOutsideTunnels = (TunnelAttrFlags & ATTRZONE_TUNNELTRANSITION) || !(TunnelAttrFlags & ATTRZONE_TUNNEL);

    ms_lowLodDistScale = 1.0f;
    ms_bInTheSky = false;

    CPed* pPlayer = FindPlayerPed();
    if (pPlayer && pPlayer->GetAreaCode() == AREA_MAIN_MAP)
    {
        float groundHeight = TheCamera.CalculateGroundHeight(0);
        float buildingHeight = TheCamera.CalculateGroundHeight(2);
        if (pPlayer->GetPosition().z - groundHeight > 50.0f && pPlayer->GetPosition().z - buildingHeight > 10.0f && FindPlayerVehicle())
            ms_bInTheSky = true;

        float height = TheCamera.GetPosition().z;

        if (height > gfLowLodScaleMinHeight)
        {
            float ratio = (height - gfLowLodScaleMinHeight) / (gfLowLodScaleMaxHeight - gfLowLodScaleMinHeight);
            if (ratio > 1.0f)
                ratio = 1.0f;

            ms_lowLodDistScale = ratio * (gfLowLodScaleMax - 1.0f) + 1.0f;
        }
    }

    ms_lowLodDistScale = CTimeCycle::GetLODMultiplier() * ms_lowLodDistScale;

    CMirrors::BeforeConstructRenderList();

    ms_nNoOfVisibleEntities = 0;
    ms_nNoOfVisibleLods = 0;
    ms_nNoOfInVisibleEntities = 0;
    ms_cullStats = CullStats();

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fCameraHeading = TheCamera.GetHeading();
    ms_fFarClipPlane = ((rw::Camera*)TheCamera)->farPlane;

    ResetLodRenderLists();

    CGpuScene::BeginScan();

    ScanWorld();

    ProcessLodRenderLists();

    CGpuScene::EndScan();
    ms_cullStats.numGpu = CGpuScene::GetNumCandidates();

    SortFrontToBack(ms_aVisibleEntityPtrs, s_aVisibleEntityDists, ms_nNoOfVisibleEntities);
    SortFrontToBack(ms_aVisibleLodPtrs, s_aVisibleLodDists, ms_nNoOfVisibleLods);

    ms_cullStats.numLods = ms_nNoOfVisibleLods;
    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity* pEntity = ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeBuilding())
            ms_cullStats.numBuildings++;
        else if (pEntity->GetIsTypeObject())
            ms_cullStats.numObjects++;
        else if (pEntity->GetIsTypePed())
            ms_cullStats.numPeds++;
        else if (pEntity->GetIsTypeVehicle())
            ms_cullStats.numVehicles++;
    }

    CStreaming::StartRenderEntities();
}

void CRenderer::PreRender()
{
    ZoneScopedN("CRenderer::PreRender");
    CGpuScene::PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
        ms_aVisibleLodPtrs[i]->PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
        ms_aVisibleEntityPtrs[i]->PreRender();

    for (int32 i = 0; i < ms_nNoOfInVisibleEntities; i++)
        ms_aInVisibleEntityPtrs[i]->PreRender();

    CLink<CVisibilityPlugins::AlphaObjectInfo>* pLink;

    for (pLink = CVisibilityPlugins::GetAlphaList().GetFirst()->GetNext(); pLink != CVisibilityPlugins::GetAlphaList().GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity*)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity*)pLink->item.pObj)->PreRender();
        }
    }

    for (pLink = CVisibilityPlugins::GetAlphaUnderwaterList().GetFirst()->GetNext(); pLink != CVisibilityPlugins::GetAlphaUnderwaterList().GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity*)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity*)pLink->item.pObj)->PreRender();
        }
    }

    CShadows::RenderExtraPlayerShadows();
}

// the alpha test of what's solid, an interior keeps the scene's start's
static int32 GetSolidAlphaRef()
{
    return g_view.area == AREA_MAIN_MAP ? 140 : 2;
}

// and of what's sorted, as RenderEntity has it
static int32 GetSortedAlphaRef()
{
    return g_view.area == AREA_MAIN_MAP ? 100 : 0;
}

static void SetEntityDrawStates()
{
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

static void SetEntityStates()
{
    SetEntityDrawStates();
    DeActivateDirectional();
    SetAmbientColours();
}

static bool IsRoad(CEntity* pEntity)
{
    return pEntity->GetIsTypeBuilding() && ((CAtomicModelInfo*)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetWetRoadReflection();
}

void CRenderer::CollectRoads()
{
    ZoneScopedN("CRenderer::CollectRoads");
    s_roadDraws.first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    rw::SetRenderState(rw::ALPHATESTREF, 2);
    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        if (IsRoad(ms_aVisibleEntityPtrs[i]))
            RenderOneRoad(ms_aVisibleEntityPtrs[i]);
    }
    s_roadDraws.last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::RenderRoads()
{
    CRenderZone zone("CRenderer::RenderRoads");
    SetEntityStates();
    rw::vk::later([] { CGpuScene::Draw(GPU_SCENE_ROADS); });
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_roadDraws);
}

void CRenderer::CollectFadingInEntities(int32 half)
{
    ZoneScopedN("CRenderer::CollectFadingInEntities");
    SetEntityStates();
    CVisibilityPlugins::CollectFadingEntities(half);
}

// the batched vehicles' meshes are drawn with the thread's states, the rest with their own
void CRenderer::RenderFadingInVehiclesSolid(int32 half)
{
    CRenderZone zone("CRenderer::RenderFadingInVehiclesSolid");
    SetEntityDrawStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSortedAlphaRef());
    CVisibilityPlugins::RenderFadingVehiclesSolid(half);
}

void CRenderer::RenderFadingInEntities(int32 half)
{
    CRenderZone zone("CRenderer::RenderFadingInEntities");
    SetEntityDrawStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSortedAlphaRef());
    CVisibilityPlugins::RenderFadingEntities(half);
}

void CRenderer::CollectFadingInUnderwaterEntities()
{
    ZoneScopedN("CRenderer::CollectFadingInUnderwaterEntities");
    s_underwaterDraws.first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    CVisibilityPlugins::CollectFadingUnderwaterEntities();
    s_underwaterDraws.last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::RenderFadingInUnderwaterEntities()
{
    CRenderZone zone("CRenderer::RenderFadingInUnderwaterEntities");
    DeActivateDirectional();
    SetAmbientColours();
    if (s_underwaterDraws.first == s_underwaterDraws.last)
        return;
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_underwaterDraws);
    rw::SetRenderState(rw::ALPHATESTREF, GetSortedAlphaRef());
}

static inline void Prefetch(const void* p)
{
#if defined(COMPILER_MSVC)
    _mm_prefetch((const char*)p, _MM_HINT_T0);
#else
    __builtin_prefetch(p);
#endif
}

static inline void Prefetch(const void* p, int32 lines)
{
    for (int32 i = 0; i < lines; i++)
        Prefetch((const uint8*)p + i * 64);
}

static rw::Atomic* GetPrefetchAtomic(CEntity* pEntity)
{
    rw::Object* pObject = (rw::Object*)pEntity->GetRwObject();
    return pObject && pObject->type == rw::Atomic::ID ? (rw::Atomic*)pObject : NULL;
}

// optimisation: an entity's render data is a chain of loads spread over memory, each waiting for the one before, and
// drawing one is mostly that waiting. the chain is fetched ahead a link an entity: the one 8 ahead its first link,
// the one 7 ahead its second and so on, each link's pointer read from what the step before fetched
void CRenderer::PrefetchRenderData(CEntity* const* apEntities, int32 i, int32 n)
{
    if (i + 8 < n && apEntities[i + 8])
        Prefetch(apEntities[i + 8], 3);
    if (i + 7 < n && apEntities[i + 7])
    {
        if (void* pObject = apEntities[i + 7]->GetRwObject())
            Prefetch(pObject, 3);
    }
    if (i + 6 < n && apEntities[i + 6])
    {
        CEntity* pEntity = apEntities[i + 6];
        Prefetch(CModelInfo::GetModelInfo(pEntity->GetModelIndex()), 2);
        if (rw::Atomic* pAtomic = GetPrefetchAtomic(pEntity))
        {
            Prefetch(pAtomic->geometry, 3);
            Prefetch(pAtomic->getFrame(), 4);
        }
    }
    if (i + 5 < n && apEntities[i + 5])
    {
        rw::Atomic* pAtomic = GetPrefetchAtomic(apEntities[i + 5]);
        if (pAtomic && pAtomic->geometry)
        {
            Prefetch(pAtomic->geometry->instData, 2);
            Prefetch(pAtomic->geometry->meshHeader);
        }
    }
    rwpipe::InstanceDataHeader* apHeaders[3] = {};
    for (int32 k = 0; k < 3; k++)
    {
        if (i + 4 - k >= n || !apEntities[i + 4 - k])
            continue;
        rw::Atomic* pAtomic = GetPrefetchAtomic(apEntities[i + 4 - k]);
        rw::Geometry* pGeometry = pAtomic ? pAtomic->geometry : NULL;
        if (pGeometry && !(pGeometry->flags & rw::Geometry::NATIVE))
            apHeaders[k] = (rwpipe::InstanceDataHeader*)pGeometry->instData;
    }
    const uint32 MAX_MESHES = 8;
    if (apHeaders[0] && apHeaders[0]->inst)
        Prefetch(apHeaders[0]->inst, 2);
    if (apHeaders[1] && apHeaders[1]->inst)
        for (uint32 m = 0; m < apHeaders[1]->numMeshes && m < MAX_MESHES; m++)
            Prefetch(apHeaders[1]->inst[m].material);
    if (apHeaders[2] && apHeaders[2]->inst)
        for (uint32 m = 0; m < apHeaders[2]->numMeshes && m < MAX_MESHES; m++)
        {
            rw::Material* pMaterial = apHeaders[2]->inst[m].material;
            if (pMaterial && pMaterial->texture)
                Prefetch(pMaterial->texture);
        }
    if (i + 1 < n && apEntities[i + 1])
    {
        rw::Atomic* pAtomic = GetPrefetchAtomic(apEntities[i + 1]);
        rw::Geometry* pGeometry = pAtomic ? pAtomic->geometry : NULL;
        rwpipe::InstanceDataHeader* pHeader = pGeometry && !(pGeometry->flags & rw::Geometry::NATIVE) ? (rwpipe::InstanceDataHeader*)pGeometry->instData : NULL;
        if (pHeader && pHeader->inst)
            for (uint32 m = 0; m < pHeader->numMeshes && m < MAX_MESHES; m++)
            {
                rw::Material* pMaterial = pHeader->inst[m].material;
                if (pMaterial && pMaterial->texture && pMaterial->texture->raster)
                    Prefetch(pMaterial->texture->raster, 3);
            }
    }
}

// a building's or an object's atomic, whose blended meshes can wait
static bool CanDeferAlpha(CEntity* pEntity)
{
    return (pEntity->GetIsTypeBuilding() || pEntity->GetIsTypeObject()) && pEntity->GetRwObject() && pEntity->GetRwObject()->type == rw::Atomic::ID;
}

// its solid meshes now, its blended ones kept in the list for later
static void RenderOneNonRoadOpaque(CEntity* pEntity, CEntity** apDeferred, int32& nDeferred)
{
    if (!CanDeferAlpha(pEntity))
    {
        CRenderer::RenderOneNonRoad(pEntity);
        return;
    }
    CustomPipeSetMeshes(PIPE_MESHES_OPAQUE);
    CRenderer::RenderOneNonRoad(pEntity);
    if (CustomPipeSkippedAlpha())
        apDeferred[nDeferred++] = pEntity;
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
}

static bool s_bSorted[MAX_VISIBLE_ENTITY_PTRS];
// those in the lists already, the mirror's pass put them there. a second time they were drawn twice
static bool s_bInSortedList[MAX_VISIBLE_ENTITY_PTRS];
static bool s_bSortedListsMade;

bool CRenderer::PutInSortedList(CEntity* pEntity)
{
    if (pEntity->GetIsTypeVehicle() || (pEntity->GetIsTypePed() && CVisibilityPlugins::GetClumpAlpha((rw::Clump*)pEntity->GetRwObject()) != 255))
    {
        bool bUnderwater = false;
        if (pEntity->GetIsTypeVehicle())
        {
            if (((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            {
                // not from the wheel camera, from first person looking to the side, or while the boat is faded
                if (!(g_view.camMode == CCam::MODE_WHEELCAM ||
                      (g_view.camMode == CCam::MODE_1STPERSON && g_view.camLookDirection != LOOKING_FORWARD && g_view.camLookDirection != LOOKING_BEHIND) ||
                      CVisibilityPlugins::GetClumpAlpha((rw::Clump*)pEntity->GetRwObject()) != 255))
                    bUnderwater = true;
            }
            else if (((CPhysical*)pEntity)->m_nPhysicalFlags.bForceFullWaterCheck)
                bUnderwater = true;
        }

        const float dist = (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude();
        if (bUnderwater ? CVisibilityPlugins::InsertEntityIntoUnderwaterList(pEntity, dist) : CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
            return true;
    }
    return false;
}

void CRenderer::SortMovingEntities(bool bDeferPeds)
{
    ZoneScopedN("CRenderer::SortMovingEntities");
    s_nNoOfDeferredPeds = 0;
    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity* pEntity = ms_aVisibleEntityPtrs[i];
        if (!s_bSortedListsMade)
            s_bInSortedList[i] = PutInSortedList(pEntity);
        s_bSorted[i] = s_bInSortedList[i];
        if (!s_bSorted[i] && bDeferPeds && pEntity->GetIsTypePed())
        {
            s_aDeferredPedPtrs[s_nNoOfDeferredPeds++] = pEntity;
            s_bSorted[i] = true;
        }

        // the flames, before the effects are drawn, once a frame
        if (pEntity->GetIsTypePed() && !CMirrors::bRenderingReflection && pEntity->m_nFlags.bIsVisible && !((CPed*)pEntity)->m_nPedFlags.bDontRender)
        {
            if (CTaskSimpleJetPack* pJetPack = ((CPed*)pEntity)->GetPedIntelligence()->GetTaskJetPack())
                pJetPack->UpdateJetPackEffect((CPed*)pEntity);
        }
    }
    s_bSortedListsMade = true;
}

void CRenderer::CollectSortedOpaqueMeshes()
{
    s_sortedOpaqueDraws.first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSolidAlphaRef());
    CVisibilityPlugins::CollectSortedEntitiesOpaqueMeshes();
    s_sortedOpaqueDraws.last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::CollectEverythingBarRoads()
{
    ZoneScopedN("CRenderer::CollectEverythingBarRoads");
    s_nNoOfAlphaDeferred = 0;
    s_nNoOfLodAlphaDeferred = 0;

    s_barRoadsDraws.first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSolidAlphaRef());
    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        PrefetchRenderData(ms_aVisibleEntityPtrs, i, ms_nNoOfVisibleEntities);
        CEntity* pEntity = ms_aVisibleEntityPtrs[i];
        if (IsRoad(pEntity) || s_bSorted[i])
            continue;

        // optimisation: a building's or an object's blended meshes after all that's solid, the shader and blend don't
        // change back and forth with each. they're blended over what's behind them that way too. an atomic's, its
        // roadsigns are drawn with it and a clump's atomics aren't all the custom pipes'
        RenderOneNonRoadOpaque(pEntity, s_aAlphaDeferredPtrs, s_nNoOfAlphaDeferred);
    }
    s_barRoadsDraws.last = CVisibilityPlugins::GetSceneListLength();

    s_lodDraws.first = s_barRoadsDraws.last;
    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
    {
        PrefetchRenderData(ms_aVisibleLodPtrs, i, ms_nNoOfVisibleLods);
        RenderOneNonRoadOpaque(ms_aVisibleLodPtrs[i], s_aLodAlphaDeferredPtrs, s_nNoOfLodAlphaDeferred);
    }
    s_lodDraws.last = CVisibilityPlugins::GetSceneListLength();
}

// the lods are drawn with the camera's depth moved
static void DrawWithLodZShift(const SDrawRange& range, bool bOpaque)
{
    float oldZShift = Scene.camera->zShift;
    Scene.camera->endUpdate();
    Scene.camera->zShift += CRenderer::LOD_Z_SHIFT;
    Scene.camera->beginUpdate();

    if (bOpaque)
    {
        rw::vk::later([] { CustomPipeBatchBegin(); });
        rw::vk::later([] { CGpuScene::Draw(GPU_SCENE_LODS); });
    }
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, range);
    if (bOpaque)
        rw::vk::later([] { CustomPipeBatchEnd(); });

    Scene.camera->endUpdate();
    Scene.camera->zShift = oldZShift;
    Scene.camera->beginUpdate();
}

static void SetSolidPassStates()
{
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);

    if (g_view.area == AREA_MAIN_MAP)
        rw::SetRenderState(rw::ALPHATESTREF, 140);
}

void CRenderer::RenderEverythingBarRoads()
{
    CRenderZone zone("CRenderer::RenderEverythingBarRoads");
    SetSolidPassStates();

    rw::vk::later([] { CustomPipeBatchBegin(); });
    rw::vk::later([] { CGpuScene::Draw(GPU_SCENE_MAIN); });
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_barRoadsDraws);
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_sortedOpaqueDraws);
    rw::vk::later([] { CustomPipeBatchEnd(); });

    DrawWithLodZShift(s_lodDraws, true);
}

void CRenderer::CollectDeferredAlpha()
{
    ZoneScopedN("CRenderer::CollectDeferredAlpha");
    s_lodAlphaDraws.first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSolidAlphaRef());

    // back to front, the lists are front to back, and the lods behind the rest
    CustomPipeSetMeshes(PIPE_MESHES_ALPHA);
    for (int32 i = s_nNoOfLodAlphaDeferred - 1; i >= 0; i--)
        RenderOneNonRoad(s_aLodAlphaDeferredPtrs[i]);
    s_lodAlphaDraws.last = CVisibilityPlugins::GetSceneListLength();

    s_alphaDraws.first = s_lodAlphaDraws.last;
    for (int32 i = s_nNoOfAlphaDeferred - 1; i >= 0; i--)
        RenderOneNonRoad(s_aAlphaDeferredPtrs[i]);
    CustomPipeSetMeshes(PIPE_MESHES_ALL);
    s_alphaDraws.last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::RenderDeferredAlpha()
{
    CRenderZone zone("CRenderer::RenderDeferredAlpha");
    SetSolidPassStates();
    if (s_lodAlphaDraws.first != s_lodAlphaDraws.last)
        DrawWithLodZShift(s_lodAlphaDraws, false);
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_alphaDraws);
}

static void PrepareAtomic(rw::Atomic* pAtomic)
{
    if (pAtomic && pAtomic->geometry && !(pAtomic->geometry->flags & rw::Geometry::NATIVE) && !rw::vk::isInstanced(pAtomic->geometry))
        // not Atomic::instance, it makes the geometry native and the gpu scene doesn't take those
        pAtomic->getPipeline()->instance(pAtomic);
}

static void PrepareRwObject(rw::Object* pObject)
{
    if (!pObject)
        return;
    // the worker can't, the dirty list is the main thread's
    ((rw::Frame*)pObject->parent)->syncHierarchy();
    if (pObject->type == rw::Atomic::ID)
        PrepareAtomic((rw::Atomic*)pObject);
    else
        FORLIST(lnk, ((rw::Clump*)pObject)->atomics) PrepareAtomic(rw::Atomic::fromClump(lnk));
}

static void PreparePed(CPed* pPed)
{
    PrepareRwObject(pPed->GetRwObject());
    PrepareRwObject((rw::Object*)pPed->m_pWeaponClump);
    PrepareRwObject((rw::Object*)pPed->m_pGogglesClump);
    if (CTaskSimpleJetPack* pJetPack = pPed->GetPedIntelligence()->GetTaskJetPack())
        PrepareRwObject((rw::Object*)pJetPack->GetJetPackClump());
}

static bool s_bSortedBoats;

bool CRenderer::HasSortedBoats()
{
    return s_bSortedBoats;
}

void CRenderer::PrepareParts()
{
    ZoneScopedN("CRenderer::PrepareParts");
    s_bSortedBoats = false;

    for (int32 i = 0; i < s_nNoOfDeferredPeds; i++)
        PreparePed((CPed*)s_aDeferredPedPtrs[i]);

    CLinkList<CVisibilityPlugins::AlphaObjectInfo>& list = CVisibilityPlugins::GetAlphaList();
    for (CLink<CVisibilityPlugins::AlphaObjectInfo>* pLink = list.GetFirst()->GetNext(); pLink != list.GetLast(); pLink = pLink->GetNext())
    {
        CEntity* pEntity = (CEntity*)pLink->item.pObj;
        PrepareRwObject(pEntity->GetRwObject());
        if (pEntity->GetIsTypePed())
            PreparePed((CPed*)pEntity);
        else if (pEntity->GetIsTypeVehicle())
        {
            CVehicle* pVehicle = (CVehicle*)pEntity;
            s_bSortedBoats |= pVehicle->GetVehicleType() == VEHICLE_TYPE_BOAT;
            pVehicle->UpdateRemapTexture();
            if (pVehicle->pDriver)
                PreparePed(pVehicle->pDriver);
            for (int32 i = 0; i < MAX_PASSENGERS; i++)
                if (pVehicle->pPassengers[i])
                    PreparePed(pVehicle->pPassengers[i]);
        }
        else if (pEntity->m_nFlags.bHasRoadsignText)
        {
            CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            for (int32 i = 0; i < pModelInfo->GetNum2dEffects(); i++)
                if (pModelInfo->Get2dEffect(i)->m_type == ET_ROADSIGN)
                    PrepareRwObject((rw::Object*)pModelInfo->Get2dEffect(i)->attr.rs.m_rsAtomic);
        }
    }
}

void CRenderer::PrepareRastersOfParts()
{
    // what keeps the water out of the boats
    if (s_bSortedBoats && gpWaterRaster)
        rw::vk::preparePartRaster(gpWaterRaster);
    CustomPipePreparePart();
}

void CRenderer::SplitParts()
{
    CVisibilityPlugins::SplitFadingEntities(s_nNoOfDeferredPeds);
}

void CRenderer::CollectDeferredPeds()
{
    ZoneScopedN("CRenderer::CollectDeferredPeds");
    s_aDeferredPedDraws[CVisibilityPlugins::GetSceneSet()].first = CVisibilityPlugins::GetSceneListLength();
    SetEntityStates();
    rw::SetRenderState(rw::ALPHATESTREF, GetSolidAlphaRef());
    // the shadows and lights on the ground are drawn a bit above it, over the shoes: they leave out what's marked
    rw::SetRenderState(rw::STENCILFUNCTION, rw::STENCILALWAYS);
    rw::SetRenderState(rw::STENCILFUNCTIONREF, STENCIL_PED_MARK);
    rw::SetRenderState(rw::STENCILFUNCTIONMASK, 0xffffffff);
    rw::SetRenderState(rw::STENCILFUNCTIONWRITEMASK, 0xffffffff);
    rw::SetRenderState(rw::STENCILFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILZFAIL, rw::STENCILKEEP);
    rw::SetRenderState(rw::STENCILPASS, rw::STENCILREPLACE);
    rw::SetRenderState(rw::STENCILENABLE, TRUE);
    for (int32 i = 0; i < s_nNoOfDeferredPeds; i++)
        RenderOneNonRoad(s_aDeferredPedPtrs[i]);
    rw::SetRenderState(rw::STENCILENABLE, FALSE);
    s_aDeferredPedDraws[CVisibilityPlugins::GetSceneSet()].last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::RenderDeferredPeds()
{
    CRenderZone zone("RenderDeferredPeds");
    SetSolidPassStates();
    CVisibilityPlugins::DrawSceneList(0, s_aDeferredPedDraws[CVisibilityPlugins::GetSceneSet()]);
    rw::SetRenderState(rw::STENCILENABLE, FALSE);
}

void CRenderer::CollectFirstPersonVehicle()
{
    s_firstPersonDraws.first = CVisibilityPlugins::GetSceneListLength();
    if (m_pFirstPersonVehicle)
    {
        SetEntityStates();
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        rw::SetRenderState(rw::GSALPHATEST, FALSE);
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        // without the windows for the one he shoots through
        CPlayerPed* pPlayer = CWorld::Players[0].pPed;
        rw::SetRenderState(rw::ALPHATESTREF, pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_MICRO_UZI ? 80 : 0);

        RenderOneNonRoad(m_pFirstPersonVehicle);

        rw::SetRenderState(rw::GSALPHATEST, TRUE);
    }
    s_firstPersonDraws.last = CVisibilityPlugins::GetSceneListLength();
}

void CRenderer::RenderFirstPersonVehicle()
{
    CRenderZone zone("CRenderer::RenderFirstPersonVehicle");
    if (s_firstPersonDraws.first == s_firstPersonDraws.last)
        return;
    CVisibilityPlugins::DrawSceneList(SCENE_LIST_MAIN, s_firstPersonDraws);

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
}

void CRenderer::RenderOneRoad(CEntity* pEntity)
{
    pEntity->Render();
}

void CRenderer::RenderOneNonRoad(CEntity* pEntity)
{
    ZoneScopedN("CRenderer::RenderOneNonRoad");
    bool ResetColours;

    if (pEntity->GetIsTypePed() && ((CPed*)pEntity)->GetPedState() == PED_DRIVING)
        return;

    {
        ZoneScopedN("rnr lighting");
        ResetColours = pEntity->SetupLighting();
    }

    if (pEntity->GetIsTypeVehicle())
    {
        ZoneScopedN("rnr vehicle setup");
        CVisibilityPlugins::SetupVehicleVariables((rw::Clump*)pEntity->GetRwObject());
        CVisibilityPlugins::InitAlphaAtomicList();
        CVehicle* pVehicle = (CVehicle*)pEntity;
        pVehicle->RenderDriverAndPassengers();
        pVehicle->SetupRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    }

    if (CPostEffects::IsVisionFXActive())
    {
        if (CPostEffects::m_bNightVision)
            CPostEffects::NightVisionSetLights();
        if (CPostEffects::m_bInfraredVision)
            CPostEffects::InfraredVisionSetLightsForDefaultObjects();
    }

    {
        ZoneScopedN("rnr render");
        pEntity->Render();
    }

    if (pEntity->GetIsTypeVehicle())
    {
        ZoneScopedN("rnr vehicle alpha");
        pEntity->m_nFlags.bImBeingRendered = true;
        // one drawn before the water keeps it from being drawn over its glass
        CVisibilityPlugins::RenderAlphaAtomics(((CPhysical*)pEntity)->m_nPhysicalFlags.bForceFullWaterCheck);
        pEntity->m_nFlags.bImBeingRendered = false;
        ((CVehicle*)pEntity)->ResetAfterRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    }

    pEntity->RemoveLighting(ResetColours);

    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        CVisibilityPlugins::DrawWeaponsOfPeds();
}

bool CEntity::SetupLighting()
{
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        float LightMult = CPointLights::GenerateLightsAffectingObject(&GetPosition(), NULL, this);
        SetLightColoursForPedsCarsAndObjects(LightMult * 0.5f);
        return true;
    }
    return false;
}

void CEntity::RemoveLighting(bool reset)
{
    if (reset)
    {
        SetAmbientColours();
        DeActivateDirectional();
        CPointLights::RemoveLightsAffectingObject();
    }
}

bool CObject::SetupLighting()
{
    if (m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return true;
    }
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        return CRenderer::SetupVehiclePedLights(this);
    }
    return false;
}

void CObject::RemoveLighting(bool reset)
{
    if (reset)
    {
        CRenderer::RemoveVehiclePedLights(this, reset);
        SetAmbientColours();
        DeActivateDirectional();
    }
}

inline bool CRenderer::SetupVehiclePedLights(CPhysical* pEntity)
{
    float LightMult;

    CCarFXRenderer::SetFxEnvMapLightMult(1.0f);
    if (pEntity->m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return false;
    }
    else
    {
        CVector Temp = pEntity->GetPosition();
        pEntity->m_lightingFromPointLights = 0.0f;
        LightMult = CPointLights::GenerateLightsAffectingObject(&Temp, &pEntity->m_lightingFromPointLights, pEntity);
        LightMult = CMaths::MultNorm(LightMult, TEST_BASE_LIGHTING_VAL + CMaths::MultNorm(pEntity->GetLightingFromCol(true), 1.0f - TEST_BASE_LIGHTING_VAL));
    }

    CCarFXRenderer::SetFxEnvMapLightMult(LightMult);
    SetLightColoursForPedsCarsAndObjects(LightMult);
    return true;
}

void CRenderer::RemoveVehiclePedLights(CPhysical* pEntity, bool ResetColours)
{
    if (!pEntity->m_nPhysicalFlags.bRenderScorched)
        CPointLights::RemoveLightsAffectingObject();
}

bool CPed::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CPed::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

bool CVehicle::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CVehicle::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

void CRenderer::ScanWorld()
{
    ZoneScopedN("CRenderer::ScanWorld");
    const rw::V2d* pVw = (&TheCamera.m_pRwCamera->viewWindow);
    float farPlane = ((rw::Camera*)TheCamera)->farPlane;
    rw::V3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    rw::V2d frustumTri[5];
    rw::Frame* pFrame = ((rw::Camera*)TheCamera)->getFrame();
    rw::Matrix* pMatrix = (&pFrame->matrix);

    m_pFirstPersonVehicle = NULL;

    CVisibilityPlugins::InitAlphaEntityList();
    s_bSortedListsMade = false;

    CWorld::AdvanceCurrentScanCode();

    frustumPoints[5] = CVector(frustumPoints[1]) * 300.0f / farPlane;
    frustumPoints[6] = CVector(frustumPoints[2]) * 300.0f / farPlane;
    frustumPoints[7] = frustumPoints[5];
    frustumPoints[8] = frustumPoints[6];
    frustumPoints[7].x *= 0.2f;
    frustumPoints[8].x *= 0.2f;
    frustumPoints[7].y *= 0.2f;
    frustumPoints[8].y *= 0.2f;
    frustumPoints[9] = CVector(frustumPoints[3]) * 300.0f / farPlane;
    frustumPoints[10] = CVector(frustumPoints[4]) * 300.0f / farPlane;
    frustumPoints[11] = frustumPoints[9];
    frustumPoints[12] = frustumPoints[10];
    frustumPoints[11].x *= 0.2f;
    frustumPoints[12].x *= 0.2f;
    frustumPoints[11].y *= 0.2f;
    frustumPoints[12].y *= 0.2f;

    rw::V3d::transformPoints(frustumPoints, frustumPoints, 13, pMatrix);

    m_loadingPriority = false;

    {
        frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[5].x);
        frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[5].y);
        frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[6].x);
        frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[6].y);
        frustumTri[3].x = WORLD_TO_SECTOR(frustumPoints[9].x);
        frustumTri[3].y = WORLD_TO_SECTOR(frustumPoints[9].y);
        frustumTri[4].x = WORLD_TO_SECTOR(frustumPoints[10].x);
        frustumTri[4].y = WORLD_TO_SECTOR(frustumPoints[10].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanSectorList);
    }

    {
        frustumTri[0].x = WORLD_TO_LOD_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_LOD_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_LOD_SECTOR(frustumPoints[1].x);
        frustumTri[1].y = WORLD_TO_LOD_SECTOR(frustumPoints[1].y);
        frustumTri[2].x = WORLD_TO_LOD_SECTOR(frustumPoints[2].x);
        frustumTri[2].y = WORLD_TO_LOD_SECTOR(frustumPoints[2].y);
        frustumTri[3].x = WORLD_TO_LOD_SECTOR(frustumPoints[3].x);
        frustumTri[3].y = WORLD_TO_LOD_SECTOR(frustumPoints[3].y);
        frustumTri[4].x = WORLD_TO_LOD_SECTOR(frustumPoints[4].x);
        frustumTri[4].y = WORLD_TO_LOD_SECTOR(frustumPoints[4].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanBigBuildingList);
    }
}

void CRenderer::AddEntityToRenderList(CEntity* pEntity, float dist)
{
    CModelInfo::GetModelInfo(pEntity->GetModelIndex())->SetHasBeenPreRendered(false);

    if (pEntity->m_nFlags.bDistanceFade)
    {
        if (CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
        {
            ms_cullStats.numFading++;
            return;
        }
    }
    else if (pEntity->m_nFlags.bDrawLast && CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
    {
        pEntity->m_nFlags.bDistanceFade = false;
        ms_cullStats.numFading++;
        return;
    }

    if (CGpuScene::Add(pEntity))
        return;

    // the lists were unbounded, an object heavy server overran them
    if (pEntity->GetNumLodChildren() > 0 && !pEntity->m_nFlags.bUnderwater)
    {
        if (ms_nNoOfVisibleLods < MAX_VISIBLE_LOD_PTRS)
        {
            s_aVisibleLodDists[ms_nNoOfVisibleLods] = dist;
            ms_aVisibleLodPtrs[ms_nNoOfVisibleLods++] = pEntity;
        }
    }
    else if (ms_nNoOfVisibleEntities < MAX_VISIBLE_ENTITY_PTRS)
    {
        s_aVisibleEntityDists[ms_nNoOfVisibleEntities] = dist;
        ms_aVisibleEntityPtrs[ms_nNoOfVisibleEntities++] = pEntity;
    }
}

void CRenderer::AddGpuFallback(CEntity* pEntity, bool bLod)
{
    if (bLod)
    {
        if (ms_nNoOfVisibleLods < MAX_VISIBLE_LOD_PTRS)
        {
            s_aVisibleLodDists[ms_nNoOfVisibleLods] = 0.0f;
            ms_aVisibleLodPtrs[ms_nNoOfVisibleLods++] = pEntity;
        }
    }
    else if (ms_nNoOfVisibleEntities < MAX_VISIBLE_ENTITY_PTRS)
    {
        s_aVisibleEntityDists[ms_nNoOfVisibleEntities] = 0.0f;
        ms_aVisibleEntityPtrs[ms_nNoOfVisibleEntities++] = pEntity;
    }
}

// who the player plays with or looks at isn't left to an answer that's a few frames old
static bool IsAlwaysSeen(CEntity* pEntity)
{
    CPlayerPed* pPlayer = FindPlayerPed();
    if (pPlayer && (pEntity == pPlayer || pEntity == FindPlayerVehicle() || pEntity == pPlayer->GetWeaponLockOnTarget() || pEntity == pPlayer->m_pMouseLockOnRecruitPed))
        return true;
    return pEntity == TheCamera.pTargetEntity || pEntity == TheCamera.pAttachedEntity || pEntity == TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity;
}

// whether it's behind something in the depth of the frames before
static bool IsHidden(CEntity* pEntity)
{
    // what a ped carries on its bones is hidden with it
    CPed* pCarrier = pEntity->GetIsTypeObject() ? GetAttachedObjectPed((CObject*)pEntity) : NULL;
    if (pCarrier)
        pEntity = pCarrier;
    // a hidden ped or vehicle would lose its ray traced shadow
    if (((pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle()) && AreRtShadowsEnabled()) || IsAlwaysSeen(pEntity))
        return false;
    if (!pCarrier)
        CGpuScene::AddTest(pEntity);
    return CGpuScene::IsTestHidden(pEntity);
}

bool CRenderer::IsEntityCulled(CEntity* pEntity, bool bGpu)
{
    ms_cullStats.numTested++;
    if (!pEntity->GetIsOnScreen())
    {
        ms_cullStats.numFrustum++;
        return true;
    }
    // optimisation: the gpu only gets what's on screen, it culls the hidden ones
    if (bGpu && CGpuScene::IsCandidate(pEntity))
        return false;
    if (IsHidden(pEntity))
    {
        ms_cullStats.numBehindDepth++;
        return true;
    }
    return false;
}

CRenderer::VisibilityState CRenderer::SetupMapEntityVisibility(CEntity* pEntity, CBaseModelInfo* pModelInfo, float dist, bool doStream)
{
    rw::Object* pRwObject = pModelInfo->GetRwObject();
    CEntity* pLod = pEntity->GetLod();
    float fadeDist = LOD_FADE_LENGTH;
    // optimisation: the col model only when the lod distance is past the far plane, it can't be nearer otherwise
    float lodDist = pModelInfo->GetLodDistance();
    if (lodDist > ms_fFarClipPlane)
        lodDist = CMaths::Min(lodDist, ms_fFarClipPlane + pModelInfo->GetBoundRadius(CEntity::ms_nBoundsGeneration));

    if (!pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pLod == NULL)
    {
        float lodDistUnscaled = CMaths::Min(pModelInfo->GetLodDistanceUnscaled(), lodDist);
        if (lodDistUnscaled > 150.0f)
            fadeDist = (lodDistUnscaled / 15.0f) + 10.0f;
        if (pEntity->m_nFlags.bIsBIGBuilding)
            lodDist *= ms_lowLodDistScale;
    }

    if (pRwObject == NULL)
    {
        if (pLod && pLod->GetNumLodChildren() > 1 && dist + fadeDist - LOD_FADE_LENGTH < lodDist)
        {
            AddToLodRenderList(pEntity, dist);
            return ENTITY_STREAM_MODEL;
        }
    }
    else if (dist + fadeDist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
        {
            pEntity->CreateRwObject();
            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
        }
        if (!pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        if (!IsEntityCulled(pEntity))
        {
            if (pModelInfo->GetAlpha() != 255)
                pEntity->m_nFlags.bDistanceFade = true;
            else
                pEntity->m_nFlags.bDistanceFade = false;
            if (pLod)
            {
                if (pModelInfo->GetAlpha() == 255)
                    pLod->AddLodChildRendered();
                if (pLod->GetNumLodChildren() > 1)
                {
                    AddToLodRenderList(pEntity, dist);
                    return ENTITY_INVISIBLE;
                }
            }
            return ENTITY_VISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(255);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_OFFSCREEN;
        }
    }

    if (pEntity->m_nFlags.bDontStream)
        return ENTITY_INVISIBLE;

    if (pRwObject && dist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
        {
            pEntity->CreateRwObject();
            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
        }
        if (!pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        else if (!IsEntityCulled(pEntity, false))
        {
            pEntity->m_nFlags.bDistanceFade = true;
            if (pEntity->GetLod() && pEntity->GetLod()->GetNumLodChildren() > 1)
            {
                AddToLodRenderList(pEntity, dist);
                return ENTITY_INVISIBLE;
            }
            AddEntityToRenderList(pEntity, dist);
            return ENTITY_INVISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(255);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_INVISIBLE;
        }
    }

    if (dist - (LOD_FADE_LENGTH + (LOD_FADE_LENGTH + 10.0f)) < lodDist && doStream && pEntity->m_nFlags.bIsVisible)
    {
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    return ENTITY_INVISIBLE;
}

CRenderer::VisibilityState CRenderer::SetupEntityVisibility(CEntity* pEntity, float& dist)
{
    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CAtomicModelInfo* pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
    int32 otherModel;
    bool doStream = true;

    if (pEntity->GetIsTypeVehicle() && !pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pAtomicModelInfo == NULL)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_CLUMP && pModelInfo->GetModelType() != MI_TYPE_WEAPON)
        {
            if (FindPlayerVehicle() == pEntity)
            {
                if (gbFirstPersonRunThisFrame)
                {
                    int32 lastCam = TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking;
                    if (FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_BIKE || !((CBike*)FindPlayerVehicle())->m_nBikeFlags.bWheelieForCamera)
                    {
                        if (lastCam == LOOKING_FORWARD)
                            return ENTITY_OFFSCREEN;
                        if (pEntity->GetModelIndex() == MODEL_RHINO || pEntity->GetModelIndex() == MODEL_COACH || TheCamera.m_bInATunnelAndABigVehicle)
                            return ENTITY_OFFSCREEN;
                        if (lastCam == LOOKING_BEHIND && (((CVehicle*)pEntity)->pHandling->mFlags & MF_NO_1STPERSON_LOOKBEHIND))
                            return ENTITY_OFFSCREEN;
                        if (lastCam != LOOKING_BEHIND || ((CVehicle*)pEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BOAT || pEntity->GetModelIndex() == MODEL_REEFER ||
                            pEntity->GetModelIndex() == MODEL_TROPIC || pEntity->GetModelIndex() == MODEL_PREDATOR || pEntity->GetModelIndex() == MODEL_SKIMMER)
                        {
                            m_pFirstPersonVehicle = pEntity;
                            return ENTITY_OFFSCREEN;
                        }
                    }
                }
            }

            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
            if (!pEntity->m_nFlags.bIsVisible && !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
                return ENTITY_INVISIBLE;
            if (!pEntity->IsInCurrentArea() && pEntity->GetIsTypeVehicle())
                return ENTITY_INVISIBLE;
            if (IsEntityCulled(pEntity))
                return ENTITY_OFFSCREEN;
            if (pEntity->m_nFlags.bDrawLast)
            {
                pEntity->m_nFlags.bDistanceFade = false;
                AddEntityToRenderList(pEntity, (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
                return ENTITY_INVISIBLE;
            }
            return ENTITY_VISIBLE;
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo* pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(255);
        }
    }
    else if (pEntity->m_nFlags.bDontStream)
    {
        if (pEntity->GetRwObject() == NULL)
            return ENTITY_INVISIBLE;
        if (!pEntity->m_nFlags.bIsVisible && !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
            return ENTITY_INVISIBLE;
        if (IsEntityCulled(pEntity))
            return ENTITY_OFFSCREEN;
        if (pEntity->m_nFlags.bDrawLast)
        {
            CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
            pEntity->m_nFlags.bDistanceFade = false;
            return ENTITY_INVISIBLE;
        }
        return ENTITY_VISIBLE;
    }

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    CVector distV;
    CEntity* pLod = pEntity->GetLod();
    if (pLod)
        distV = pLod->GetPosition();
    else
        distV = pEntity->GetPosition();
    distV -= ms_vecCameraPosition;
    dist = distV.Magnitude();

    if (dist > 300.0f)
    {
        float lodDist = pModelInfo->GetLodDistance();
        if (300.0f < lodDist && lodDist + LOD_FADE_LENGTH > dist)
            dist += lodDist - 300.0f;
    }

    return SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
}

CRenderer::VisibilityState CRenderer::SetupBigBuildingVisibility(CEntity* pEntity, float& dist)
{
    CLodAtomicModelInfo* pModelInfo = (CLodAtomicModelInfo*)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    int32 otherModel;
    bool doStream = true;

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo* pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(255);
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        if (pEntity->GetRwObject() && pEntity->m_nFlags.bIsVisible && !IsEntityCulled(pEntity))
            return ENTITY_VISIBLE;
        return ENTITY_INVISIBLE;
    }

    CVector distV;
    CEntity* pLod = pEntity->GetLod();
    if (pLod)
        distV = pLod->GetPosition();
    else
        distV = pEntity->GetPosition();
    distV -= ms_vecCameraPosition;
    dist = distV.Magnitude();

    if (pEntity->HasLodChildBeenRendered())
    {
        if (pLod)
            pLod->AddLodChildRendered();
        if (pEntity->GetNumLodChildren() > 1)
            AddToLodRenderList(pEntity, dist);
        else
            pEntity->ResetLodRenderedCounter();
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    VisibilityState rt = SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
    if (rt == ENTITY_VISIBLE && pEntity->GetNumLodChildren() > 1)
    {
        if (pLod && pModelInfo->GetAlpha() == 255)
            pLod->AddLodChildRendered();
        AddToLodRenderList(pEntity, dist);
        return ENTITY_INVISIBLE;
    }
    return rt;
}

void CRenderer::ConstructPtrList(int32 BlockX, int32 BlockY)
{
    CSector* pSector;
    CRepeatSector* pRSector;

    pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);

    CPtrList** ppPtrList = s_apPtrLists;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_SECTORS_X && BlockY < NUM_SECTORS_Y)
    {
        pSector = &CWorld::GetSector(BlockX, BlockY);
        ppPtrList[0] = &pSector->GetOverlapBuildingPtrList();
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = &pSector->GetOverlapDummyPtrList();
    }
    else
    {
        ppPtrList[0] = NULL;
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = NULL;
    }
}

void CRenderer::ScanSectorList(int32 BlockX, int32 BlockY)
{
    ZoneScopedN("CRenderer::ScanSectorList");
    int32 i = 5;
    float DiffX, DiffY;
    VisibilityState visState;
    CPtrNode* pNode;
    float distance;
    bool bPrioritySector = false;

    float sectorCentreX = (BlockX - 60) * 50.0f + 25.0f;
    float sectorCentreY = (BlockY - 60) * 50.0f + 25.0f;
    float diffX = sectorCentreX - ms_vecCameraPosition.x;
    float diffY = sectorCentreY - ms_vecCameraPosition.y;
    float distSqr = diffX * diffX + diffY * diffY;

    if (distSqr < 10000.0f)
        bPrioritySector = true;
    else
    {
        float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
        if (CMaths::Abs(CMaths::LimitRadianAngle(angle)) < 0.36f)
            bPrioritySector = true;
    }

    ConstructPtrList(BlockX, BlockY);

    CPtrList** ppPtrListArray = s_apPtrLists;
    while (i--)
    {
        if (*ppPtrListArray != NULL)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();
            while (pNode)
            {
                CEntity* pEntity = (CEntity*)pNode->GetPtr();
                pNode = pNode->GetNextPtr();
                // optimisation: the next node's entity and the node after it are fetched while this one's looked at,
                // the next node itself was the step before
                if (pNode)
                {
                    Prefetch(pNode->GetPtr(), 2);
                    if (pNode->GetNextPtr())
                        Prefetch(pNode->GetNextPtr());
                }

                if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                    continue;
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                pEntity->m_nFlags.bOffscreen = false;

                ms_cullStats.numScanned++;
                visState = SetupEntityVisibility(pEntity, distance);
                switch (visState)
                {
                    case ENTITY_STREAM_MODEL:
                        if (!CStreaming::IsStreamingDisabled() && pEntity->GetIsOnScreen() && !ms_bInTheSky)
                        {
                            if (bPrioritySector && !CStreaming::HasModelLoaded(pEntity->GetModelIndex()))
                                m_loadingPriority = true;
                            if (bPrioritySector || !m_loadingPriority || CStreaming::GetNumberModelsRequested() < 1)
                                CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                        }
                        break;
                    case ENTITY_VISIBLE:
                        AddEntityToRenderList(pEntity, distance);
                        break;
                    case ENTITY_INVISIBLE:
                        if (!CGlass::IsObjectGlass(pEntity))
                            break;
                    case ENTITY_OFFSCREEN:
                        pEntity->m_nFlags.bOffscreen = true;
                        if (pEntity->m_nFlags.bHasPreRenderEffects)
                        {
                            float DistNotVisible;
                            DiffX = ms_vecCameraPosition.x - pEntity->GetPosition().x;
                            DistNotVisible = 30.0f;
                            if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->m_nVehicleFlags.bAlwaysSkidMarks)
                                DistNotVisible = 200.0f;
                            if (DiffX > -DistNotVisible && DiffX < DistNotVisible)
                            {
                                DiffY = ms_vecCameraPosition.y - pEntity->GetPosition().y;
                                if (DiffY > -DistNotVisible && DiffY < DistNotVisible)
                                {
                                    if (ms_nNoOfInVisibleEntities < MAX_INVISIBLE_ENTITY_PTRS - 1)
                                    {
                                        ms_aInVisibleEntityPtrs[ms_nNoOfInVisibleEntities] = pEntity;
                                        ms_nNoOfInVisibleEntities++;
                                    }
                                }
                            }
                        }
                        break;
                }
            }
        }
        ppPtrListArray++;
    }
}

void CRenderer::ScanBigBuildingList(int32 BlockX, int32 BlockY)
{
    ZoneScopedN("CRenderer::ScanBigBuildingList");
    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_LOD_SECTORS_X && BlockY < NUM_LOD_SECTORS_Y)
    {
        CPtrList* pList = &CWorld::GetLodPtrList(BlockX, BlockY);
        VisibilityState visState;
        CPtrNode* pNode = pList->GetHeadPtr();
        float distance;
        bool bPrioritySector = false;

        float sectorCentreX = LOD_SECTOR_TO_WORLD(BlockX) + 100.0f;
        float sectorCentreY = LOD_SECTOR_TO_WORLD(BlockY) + 100.0f;
        float diffX = sectorCentreX - ms_vecCameraPosition.x;
        float diffY = sectorCentreY - ms_vecCameraPosition.y;
        float distSqr = diffX * diffX + diffY * diffY;

        if (distSqr < 80000.0f)
            bPrioritySector = true;
        else
        {
            float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
            if (CMaths::Abs(CMaths::LimitRadianAngle(angle)) <= 0.7f)
                bPrioritySector = true;
        }

        for (; pNode; pNode = pNode->GetNextPtr())
        {
            CEntity* pEntity = (CEntity*)pNode->GetPtr();
            if (CPtrNode* pNext = pNode->GetNextPtr())
            {
                Prefetch(pNext->GetPtr(), 2);
                if (pNext->GetNextPtr())
                    Prefetch(pNext->GetNextPtr());
            }
            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                continue;
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            ms_cullStats.numScanned++;
            visState = SetupBigBuildingVisibility(pEntity, distance);

            switch (visState)
            {
                case ENTITY_STREAM_MODEL:
                    if (!CStreaming::IsStreamingDisabled() && bPrioritySector)
                    {
                        CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                    break;
                case ENTITY_VISIBLE:
                    AddEntityToRenderList(pEntity, distance + 0.01f);
                    pEntity->m_nFlags.bOffscreen = false;
                    break;
            }
        }
    }
}

void CRenderer::ScanSectorList_RequestModels(int32 BlockX, int32 BlockY)
{
    CSector* pSector;
    CRepeatSector* pRSector;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_SECTORS_X && BlockY < NUM_SECTORS_Y)
    {
        pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);
        pSector = &CWorld::GetSector(BlockX, BlockY);

        ScanPtrList_RequestModels(pSector->GetOverlapBuildingPtrList());
        ScanPtrList_RequestModels(pSector->GetOverlapDummyPtrList());
        ScanPtrList_RequestModels(pRSector->GetOverlapObjectPtrList());
    }
}

void CRenderer::ScanPtrList_RequestModels(CPtrList& ptrList)
{
    CPtrNode* pNode = ptrList.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pNode)
        {
            Prefetch(pNode->GetPtr(), 2);
            if (pNode->GetNextPtr())
                Prefetch(pNode->GetNextPtr());
        }
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (ShouldModelBeStreamed(pEntity, ms_vecCameraPosition, ms_fFarClipPlane))
                CStreaming::RequestModel(pEntity->GetModelIndex(), gStreamingFlags);
        }
    }
}

void CRenderer::RequestObjectsInDirection(const CVector& posn, float heading, int32 flags)
{
    rw::Matrix matrix;
    rw::V3d xAxis = {1.0f, 0.0f, 0.0f};
    rw::V3d zAxis = {0.0f, 0.0f, 1.0f};

    matrix.setIdentity();
    matrix.rotate(&xAxis, 90.0f, rw::COMBINEREPLACE);
    matrix.rotate(&zAxis, RADTODEG(heading) + 180.0f, rw::COMBINEPOSTCONCAT);
    matrix.translate(&posn, rw::COMBINEPOSTCONCAT);

    RequestObjectsInFrustum(&matrix, STRFLAG_LOADSCENE);
}

void CRenderer::RequestObjectsInFrustum(rw::Matrix* pMatrix, int32 flags)
{
    const rw::V2d* pVw = &TheCamera.m_pRwCamera->viewWindow;
    float farPlane = ((rw::Camera*)TheCamera)->farPlane;
    rw::V3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    rw::V2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    if (pMatrix == NULL)
    {
        rw::Frame* pFrame = TheCamera.m_pRwCamera->getFrame();
        pMatrix = (&pFrame->matrix);
    }

    ms_vecCameraPosition = *(CVector*)&pMatrix->pos;
    ms_fFarClipPlane = 300.0f;
    gStreamingFlags = flags;

    if (pMatrix->at.z <= 0.0f)
    {
        *(CVector*)&frustumPoints[5] = CVector(frustumPoints[1]) * 300.0f / farPlane;
        *(CVector*)&frustumPoints[6] = CVector(frustumPoints[2]) * 300.0f / farPlane;
    }
    else
    {
        *(CVector*)&frustumPoints[5] = CVector(frustumPoints[4]) * 300.0f / farPlane;
        *(CVector*)&frustumPoints[6] = CVector(frustumPoints[3]) * 300.0f / farPlane;
    }

    rw::V3d::transformPoints(frustumPoints, frustumPoints, 13, pMatrix);

    frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
    frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
    frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[5].x);
    frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[5].y);
    frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[6].x);
    frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[6].y);

    CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_RequestModels);
}

void CRenderer::ScanSectorList_ListModels(int32 BlockX, int32 BlockY)
{
    int32 i = 5;
    CPtrNode* pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList** ppPtrListArray = s_apPtrLists;

    while (i--)
    {
        if (*ppPtrListArray)
        {
            for (pNode = (*ppPtrListArray)->GetHeadPtr(); pNode;)
            {
                CEntity* pEntity = (CEntity*)pNode->GetPtr();
                pNode = pNode->GetNextPtr();
                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea() && gpEntityList < gpEntityListEnd)
                        *gpEntityList++ = pEntity;
                }
            }
        }
        ppPtrListArray++;
    }
}

void CRenderer::ScanSectorList_ListModelsVisible(int32 BlockX, int32 BlockY)
{
    int32 i = 5;
    CPtrNode* pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList** ppPtrListArray = s_apPtrLists;

    while (i--)
    {
        // the pointer only moved past a list that was there, off the map the first NULL list hid the rest
        if (*ppPtrListArray)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();

            while (pNode)
            {
                CEntity* pEntity = (CEntity*)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea() && pEntity->IsVisible() && gpEntityList < gpEntityListEnd)
                        *gpEntityList++ = pEntity;
                }
            }
        }
        ppPtrListArray++;
    }
}

int32 CRenderer::GetObjectsInFrustum(CEntity** pEntityList, int32 maxNum, float farPlane, rw::Matrix* pMatrix)
{
    const rw::V2d* pVw = &TheCamera.m_pRwCamera->viewWindow;
    rw::V3d frustumPoints[13] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    rw::V2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    rw::Matrix* pMatrix2;

    if (pMatrix == NULL)
    {
        rw::Frame* pFrame = TheCamera.m_pRwCamera->getFrame();
        pMatrix2 = (&pFrame->matrix);
    }
    else
        pMatrix2 = pMatrix;

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fFarClipPlane = 300.0f;

    if (pMatrix2->at.z > 0.0f)
    {
        frustumPoints[1] = frustumPoints[4];
        frustumPoints[2] = frustumPoints[3];
    }

    rw::V3d::transformPoints(frustumPoints, frustumPoints, 13, pMatrix2);

    frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
    frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
    frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[1].x);
    frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[1].y);
    frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[2].x);
    frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[2].y);

    gpEntityList = pEntityList;
    gpEntityListEnd = pEntityList + maxNum;

    if (pMatrix)
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModels);
    else
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModelsVisible);

    return (int32)(gpEntityList - pEntityList);
}

bool CRenderer::ShouldModelBeStreamed(CEntity* pEntity, const CVector& posn, float farPlane)
{
    if (!pEntity->IsInCurrentArea())
        return false;

    CAtomicModelInfo* pModelInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CTimeInfo* pTimeInfo = pModelInfo->GetTimeInfo();
    if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        return false;

    CVector distV = pEntity->GetPosition();
    float dist;

    distV -= posn;
    dist = distV.Magnitude();
    if (dist > farPlane + pEntity->GetBoundRadius())
        return false;
    if (pModelInfo->GetLodDistance() > dist)
        return true;
    return false;
}

EntityInfo* CRenderer::GetLodRenderListBase()
{
    return s_aLodRenderList;
}

void CRenderer::ResetLodRenderLists()
{
    ZoneScopedN("CRenderer::ResetLodRenderLists");
    ms_pLodRenderList = GetLodRenderListBase();
}

void CRenderer::AddToLodRenderList(CEntity* pEntity, float dist)
{
    // on x64 the scratch buffer it shared took about 1000 with no check
    if (ms_pLodRenderList == s_aLodRenderList + MAX_LOD_RENDER_LIST)
        return;
    ms_pLodRenderList->pEntity = pEntity;
    ms_pLodRenderList->dist = dist;
    ms_pLodRenderList++;
}

void CRenderer::ProcessLodRenderLists()
{
    ZoneScopedN("CRenderer::ProcessLodRenderLists");
    EntityInfo* pDoRenderList;
    CEntity* pEntity;
    CEntity* pLod;
    bool bAction;

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->m_nFlags.bIsVisible)
            {
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    do
    {
        bAction = false;
        pDoRenderList = GetLodRenderListBase();
        while (pDoRenderList != ms_pLodRenderList)
        {
            pEntity = pDoRenderList->pEntity;
            if (pEntity)
            {
                if (pEntity->GetNumLodChildren() > 0 && pEntity->GetNumLodChildrenRendered() == pEntity->GetNumLodChildren())
                {
                    pEntity->ResetLodRenderedCounter();
                    pDoRenderList->pEntity = NULL;
                    bAction = true;
                    pDoRenderList++;
                    continue;
                }

                pLod = pEntity->GetLod();
                if (pLod)
                {
                    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    if (pModelInfo->GetAlpha() < 255 && pLod->CanLodChildRender() && pLod->m_nFlags.bDisplayedSuperLowLOD)
                        pLod->ResetLodRenderedCounter();
                    if (pEntity->GetRwObject() == NULL)
                    {
                        if (pLod->m_nFlags.bDisplayedSuperLowLOD)
                            pLod->SetLodChildCannotRender();
                        pDoRenderList->pEntity = NULL;
                        pEntity->ResetLodRenderedCounter();
                        CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                }
            }
            pDoRenderList++;
        }
    }
    while (bAction);

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (pEntity->GetNumLodChildrenRendered() > 0)
            {
                pEntity->m_nFlags.bDisplayedSuperLowLOD = false;
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->CanLodChildRender() || pEntity->GetNumLodChildrenRendered() == 0)
            {
                CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                pEntity->m_nFlags.bDisplayedSuperLowLOD = true;
                if (pModelInfo->GetAlpha() != 255)
                    pEntity->m_nFlags.bDistanceFade = true;
                AddEntityToRenderList(pEntity, pDoRenderList->dist);
            }
            pEntity->ResetLodRenderedCounter();
        }
        pDoRenderList++;
    }
}
