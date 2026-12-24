#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CBaseModelInfo;
class CEntity;
class CPhysical;
class CPtrList;
struct EntityInfo;

// the render lists' sizes (ms_aVisibleEntityPtrs, ms_aVisibleLodPtrs and ms_aInVisibleEntityPtrs, the off-screen
// entities whose pre-render effects still run)
#define MAX_VISIBLE_ENTITY_PTRS 4000
#define MAX_VISIBLE_LOD_PTRS 2000
#define MAX_INVISIBLE_ENTITY_PTRS 150

class CRenderer
{
public:
    static CVector ms_vecCameraPosition;
    static float ms_fCameraHeading;
    static float ms_fFarClipPlane;
    static bool ms_bRenderOutsideTunnels;
    static bool ms_bRenderTunnels;

protected:
    static float ms_lodDistScale;

public:
    // the last render list's culling: the entities tested against the frustum and the occluders, and what each culled
    struct CullStats
    {
        int32 numScanned;
        int32 numTested;
        int32 numFrustum;
        int32 numOccluded;
        int32 numBehindDepth;
        // the render list by type, the lods apart, and what went to the sorted list to fade
        int32 numBuildings;
        int32 numLods;
        int32 numObjects;
        int32 numPeds;
        int32 numVehicles;
        int32 numFading;
        // left to the gpu to cull
        int32 numGpu;
    };
    static const CullStats& GetCullStats()
    {
        return ms_cullStats;
    }

    static void SetLodDistanceScale(float scale)
    {
        ms_lodDistScale = scale;
    }
    static float GetLodDistanceScale()
    {
        return ms_lodDistScale;
    }

protected:
    static int32 ms_nNoOfVisibleEntities;
    static int32 ms_nNoOfVisibleLods;
    static int32 ms_nNoOfInVisibleEntities;
    static CEntity* ms_aVisibleEntityPtrs[MAX_VISIBLE_ENTITY_PTRS];
    static CEntity* ms_aVisibleLodPtrs[MAX_VISIBLE_LOD_PTRS];
    static CEntity* ms_aInVisibleEntityPtrs[MAX_INVISIBLE_ENTITY_PTRS];
    static bool m_loadingPriority;
    static CullStats ms_cullStats;
    // off the screen or behind an occluder, counted. bGpu: CGpuScene's candidates aren't
    static bool IsEntityCulled(CEntity* pEntity, bool bGpu = true);
    static bool ms_bInTheSky;
    static CEntity* m_pFirstPersonVehicle;
    static float ms_lowLodDistScale;
    static EntityInfo* ms_pLodRenderList;

public:
    static bool IsLoadingPriority()
    {
        return m_loadingPriority;
    }
    static void SetIsLoadingPriority(bool pri)
    {
        m_loadingPriority = pri;
    }
    static float GetLowLodDistanceScale()
    {
        return ms_lowLodDistScale;
    }
    static void ConstructRenderList();
    static void PreRender();
    static void RenderRoads();
    // bDeferPeds leaves the opaque peds for RenderDeferredPeds, after the wet surfaces' pass, they don't get wet
    static void RenderEverythingBarRoads(bool bDeferPeds = false);
    // the buildings' and objects' blended meshes RenderEverythingBarRoads left, after the sky
    static void RenderDeferredAlpha();
    static void RenderDeferredPeds();
    static void RenderFadingInEntities();
    static void RenderFadingInUnderwaterEntities();
    static void RenderFirstPersonVehicle();
    static void RenderOneRoad(CEntity* pEntity);
    static void RenderOneNonRoad(CEntity* pEntity);
    // fetches the render data of the entities after the i'th ahead, NULL ones are skipped
    static void PrefetchRenderData(CEntity* const* apEntities, int32 i, int32 n);
    // a CGpuScene candidate the cpu draws after all
    static void AddGpuFallback(CEntity* pEntity, bool bLod);
    static bool SetupVehiclePedLights(CPhysical* pEntity);
    static void RemoveVehiclePedLights(CPhysical* pEntity, bool ResetColours);
    static void RequestObjectsInDirection(const CVector& posn, float heading, int32 flags);
    static void RequestObjectsInFrustum(rw::Matrix* pMatrix, int32 flags);
    static int32 GetObjectsInFrustum(CEntity** pEntityList, int32 maxNum, float farPlane, rw::Matrix* pMatrix);
    enum VisibilityState
    {
        ENTITY_INVISIBLE,
        ENTITY_VISIBLE,
        ENTITY_OFFSCREEN,
        ENTITY_STREAM_MODEL,
    };
    static CRenderer::VisibilityState SetupEntityVisibility(CEntity* pEntity, float& dist);
    static CRenderer::VisibilityState SetupBigBuildingVisibility(CEntity* pEntity, float& dist);
    static CRenderer::VisibilityState SetupMapEntityVisibility(CEntity* pEntity, CBaseModelInfo* pModelInfo, float dist, bool doStream);
    static bool ShouldModelBeStreamed(CEntity* pEntity, const CVector& posn, float farPlane);

protected:
    static void AddEntityToRenderList(CEntity* pEntity, float dist);
    static void ScanWorld();
    static void ConstructPtrList(int32 BlockX, int32 BlockY);
    static void ScanSectorList(int32 BlockX, int32 BlockY);
    static void ScanSectorList_RequestModels(int32 BlockX, int32 BlockY);
    static void ScanPtrList_RequestModels(CPtrList& ptrList);
    static void ScanSectorList_ListModels(int32 BlockX, int32 BlockY);
    static void ScanSectorList_ListModelsVisible(int32 BlockX, int32 BlockY);
    static void ScanBigBuildingList(int32 BlockX, int32 BlockY);
    static EntityInfo* GetLodRenderListBase();
    static void ResetLodRenderLists();
    static void AddToLodRenderList(CEntity* pEntity, float dist);
    static void ProcessLodRenderLists();
};
