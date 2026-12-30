#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CBaseModelInfo;
class CEntity;
class CPhysical;
class CPtrList;
struct EntityInfo;

#define MAX_VISIBLE_ENTITY_PTRS 4000
#define MAX_VISIBLE_LOD_PTRS 2000
#define MAX_INVISIBLE_ENTITY_PTRS 150
#define STENCIL_PED_MARK 0x80            // what the peds leave in the stencil buffer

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
    struct CullStats
    {
        int32 numScanned;
        int32 numTested;
        int32 numFrustum;
        int32 numBehindDepth;
        int32 numBuildings;
        int32 numLods;
        int32 numObjects;
        int32 numPeds;
        int32 numVehicles;
        int32 numFading;
        int32 numGpu;            // left to the gpu to cull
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
    static bool IsEntityCulled(CEntity* pEntity, bool bGpu = true);            // off the screen or behind an occluder, counted. bGpu: CGpuScene's candidates aren't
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
    static constexpr float LOD_Z_SHIFT = -100.0f;

    // the scene's start, on the main thread: the visible vehicles and faded peds in the sorted lists, the peds left for
    // CollectDeferredPeds with bDeferPeds (after the wet surfaces' pass, they don't get wet), and what of them only the
    // main thread can do once a frame
    static void SortMovingEntities(bool bDeferPeds);
    static void PrepareParts();            // after it, before the parts are opened: what their jobs put in their lists made ready
    static void PrepareRastersOfParts();
    static void SplitParts();
    static bool HasSortedBoats();            // whether there's a boat among what they sort, with glass to wait for

    static void CollectSortedOpaqueMeshes();            // each pass' entities put in the list the thread has begun. the sorted ones' opaque meshes come before the halves
    static void CollectRoads();
    static void CollectEverythingBarRoads();
    static void CollectDeferredAlpha();
    static void CollectDeferredPeds();
    static void CollectFadingInEntities(int32 half);            // what's sorted, its far half (0) and its near one (1), as SplitFadingEntities has them
    static void CollectFadingInUnderwaterEntities();
    static void CollectFirstPersonVehicle();

    static void RenderRoads();
    static void RenderEverythingBarRoads();
    static void RenderDeferredAlpha();            // after the sky
    static void RenderDeferredPeds();
    static void RenderFadingInVehiclesSolid(int32 half);
    static void RenderFadingInEntities(int32 half);
    static void RenderFadingInUnderwaterEntities();
    static void RenderFirstPersonVehicle();
    static void RenderOneRoad(CEntity* pEntity);
    static void RenderOneNonRoad(CEntity* pEntity);
    static void PrefetchRenderData(CEntity* const* apEntities, int32 i, int32 n);            // NULL ones are skipped
    static void AddGpuFallback(CEntity* pEntity, bool bLod);                                 // a CGpuScene candidate the cpu draws after all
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
    static bool PutInSortedList(CEntity* pEntity);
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
