#pragma once

#include "../../Core/Templates/LinkList.h"
#include "../../Core/_types.h"

class CBaseModelInfo;
class CClumpModelInfo;
class CEntity;
class CPed;

class CVisibilityPlugins
{
    friend class CRenderer;

public:
    typedef void (*RenderFunction)(void*, float);
    struct AlphaObjectInfo
    {
        void* pObj;
        CVisibilityPlugins::RenderFunction RenderFn;
        float dist;
    };
    static rw::bool32 PluginAttach();
    static void Initialise();
    static void Shutdown();
    static void InitAlphaAtomicList();
    static void SetClumpForAllAtomicsFlag(rw::Clump* pClump, int32 id);
    static void InitAlphaEntityList();
    static void RenderEntity(void* pObj, float dist);
    static void RenderAtomic(void* pObj, float dist);
    static void RenderBlurredAtomic(void* pObj, float dist);
    static void RenderAlphaAtomics();
    static void RenderBoatAlphaAtomics();
    // a boat drawn on its own (a model preview), whose atomics can't wait in the boat list for the fading entities
    static void RenderClumpBoatAlphaAtomics(rw::Clump* pClump);
    static void RenderFadingEntities();
    // the opaque meshes of the sorted buildings and objects that aren't fading, with the rest of the world
    static void RenderSortedEntitiesOpaqueMeshes();
    static void RenderFadingUnderwaterEntities();
    static void RenderReallyDrawLastObjects();
    static void RenderFadingEntities(CLinkList<CVisibilityPlugins::AlphaObjectInfo>&);
    static void RenderOrderedList(CLinkList<CVisibilityPlugins::AlphaObjectInfo>& list);
    static bool InsertAtomicIntoSortedList(rw::Atomic* pAtomic, float dist, RenderFunction renderFn = RenderAtomic);
    static bool InsertAtomicIntoBoatSortedList(rw::Atomic* pAtomic, float dist);
    static bool InsertEntityIntoSortedList(CEntity* pEntity, float dist);
    static bool InsertEntityIntoUnderwaterList(CEntity* pEntity, float dist);
    static bool InsertEntityIntoReallyDrawLastList(CEntity* pEntity, float dist);
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo>& GetAlphaList()
    {
        return m_alphaEntityList;
    }
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo>& GetAlphaUnderwaterList()
    {
        return m_alphaUnderwaterEntityList;
    }
    static void SetModelInfoIndex(rw::Atomic* pAtomic, int32 index);
    static int32 GetModelInfoIndex(rw::Atomic* pAtomic);
    static CBaseModelInfo* GetModelInfo(rw::Atomic* pAtomic);
    static void SetAtomicId(rw::Atomic* pAtomic, int32 id);
    static void SetAtomicFlag(rw::Atomic* pAtomic, uint16 flag);
    static void ClearAtomicFlag(rw::Atomic* pAtomic, uint16 flag);
    static int32 GetAtomicId(rw::Atomic* pAtomic);
    static void SetFrameHierarchyId(rw::Frame* pFrame, intptr_t value);
    static intptr_t GetFrameHierarchyId(rw::Frame* pFrame);
    static void SetClumpModelInfo(rw::Clump* pClump, CClumpModelInfo* pModelInfo);
    static CClumpModelInfo* GetClumpModelInfo(rw::Clump* pClump);
    static void SetClumpAlpha(rw::Clump* pClump, int32 alpha);
    static int32 GetClumpAlpha(rw::Clump* pClump);
    static void SetupVehicleVariables(rw::Clump* pClump);
    static void RenderVehicleReallyLowDetailCB(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailCB(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailAlphaCB(rw::Atomic* pAtomic);
    static void RenderTrainHiDetailCB(rw::Atomic* pAtomic);
    static void RenderTrainHiDetailAlphaCB(rw::Atomic* pAtomic);
    static void RenderWheelAtomicCB(rw::Atomic* pAtomic);
    static void RenderHeliRotorAlphaCB(rw::Atomic* pAtomic);
    static void RenderHeliTailRotorAlphaCB(rw::Atomic* pAtomic);
    static void RenderPlanePropAlphaCB(rw::Atomic* pAtomic);
    static void RenderBigVehicleAlpha(rw::Atomic* pAtomic, RenderFunction renderFn);
    static void RenderVehicleReallyLowDetailCB_BigVehicle(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailCB_BigVehicle(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailAlphaCB_BigVehicle(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailCB_Boat(rw::Atomic* pAtomic);
    static void RenderVehicleHiDetailAlphaCB_Boat(rw::Atomic* pAtomic);
    static void RenderVehicleLoDetailCB_Boat(rw::Atomic* pAtomic);
    static void RenderPedCB(rw::Atomic* pAtomic);
    static void RenderWeaponCB(rw::Atomic* pAtomic);
    static void RenderFadingClumpCB(rw::Atomic* pAtomic);
    static void SetAtomicRenderCallback(rw::Atomic* pAtomic, rw::Atomic::RenderCB renderCB);
    static void SetRenderWareCamera(rw::Camera* pCamera);
    static float GetDistanceSquaredFromCamera(rw::V3d* pVec);
    static void RenderWeaponPedsForPC();
    static void ResetWeaponPedsForPC()
    {
        ms_weaponPedsForPC.Clear();
    }
    static void AddWeaponPedForPC(CPed* pPed)
    {
        ms_weaponPedsForPC.Insert(pPed);
    }

private:
    static void* AtomicConstructor(void* atom, int32 offset, int32 size);
    static void* AtomicCopyConstructor(void* pDestAtom, void* pSrcAtom, int32 offset, int32 size);
    static void* AtomicDestructor(void* atom, int32 offset, int32 size);
    static void* ClumpConstructor(void* pClump, int32 offset, int32 size);
    static void* ClumpCopyConstructor(void* pDestClump, void* pSrcClump, int32 offset, int32 size);
    static void* ClumpDestructor(void* pClump, int32 offset, int32 size);
    static void* FrameConstructor(void* pFrame, int32 offset, int32 size);
    static void* FrameCopyConstructor(void* pDestFrame, void* pSrcFrame, int32 offset, int32 size);
    static void* FrameDestructor(void* pFrame, int32 offset, int32 size);
    static void RenderAtomicWithAlpha(rw::Atomic* pAtomic, int32 alpha);
    static int32 CalculateFadingAtomicAlpha(CBaseModelInfo* pModelInfo, CEntity* pEntity, float dist);
    static void SetupRenderFadingAtomic(CBaseModelInfo* pModelInfo, int32 alpha);
    static void ResetRenderFadingAtomic(CBaseModelInfo* pModelInfo);
    static void RenderFadingAtomic(CBaseModelInfo* pModelInfo, rw::Atomic* pAtomic, int32 alpha);
    static void RenderFadingClump(CBaseModelInfo* pModelInfo, rw::Clump* pClump, int32 alpha);
    static rw::Atomic* RenderAtomicWithAlphaCB(rw::Atomic* pAtomic, void* pAlpha);
    static rw::bool32 DefaultVisibilityCB(rw::Clump* pClump);
    static rw::bool32 FrustumSphereCB(rw::Clump* pClump);
    static rw::bool32 VehicleVisibilityCB(rw::Clump* pClump);
    static rw::bool32 VehicleVisibilityCB_BigVehicle(rw::Clump* pClump);
    static float GetDistanceSquaredFromCamera(rw::Frame* pFrame);
    static float GetDotProductWithCameraVector(rw::Matrix* pMatrix, rw::Matrix* pCarMatrix, uint32 atomicId);
    static void RenderVehicleCB_ControlRenderMultiPassLOD(rw::Atomic* pAtomic, float vehicleDistanceFromCamera);
    static int32 ms_atomicPluginOffset;
    static int32 ms_framePluginOffset;
    static int32 ms_clumpPluginOffset;
    static rw::Camera* ms_pCamera;
    static rw::V3d* ms_pCameraPosn;
    static float ms_vehicleLod0RenderMultiPassDist;
    static float ms_vehicleLod0Dist;
    static float ms_vehicleLod1Dist;
    static float ms_bigVehicleLod0Dist;
    static float ms_pedLodDist;
    static float ms_pedFadeDist;
    static float ms_cullCompsDist;
    static float ms_cullBigCompsDist;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaEntityList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaUnderwaterEntityList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaBoatAtomicList;
    static CLinkList<CVisibilityPlugins::AlphaObjectInfo> m_alphaReallyDrawLastList;
    static CLinkList<CPed*> ms_weaponPedsForPC;
};

inline bool operator>=(const CVisibilityPlugins::AlphaObjectInfo& a, const CVisibilityPlugins::AlphaObjectInfo& b)
{
    return a.dist >= b.dist;
}

extern "C" float gVehicleDistanceFromCamera;
