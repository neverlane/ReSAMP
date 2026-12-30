#pragma once

#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../Game.h"
#include "Placeable.h"

typedef const float TweakFloat;

class C2dEffect;
class CColModel;
class CPhysical;
class CRect;
class CReference;
template <class T>
class CLink;

enum
{
    ENTITY_TYPE_NOTHING,
    ENTITY_TYPE_BUILDING,
    ENTITY_TYPE_VEHICLE,
    ENTITY_TYPE_PED,
    ENTITY_TYPE_OBJECT,
    ENTITY_TYPE_DUMMY,
    ENTITY_TYPE_NOTINPOOLS,
};

enum
{
    STATUS_PLAYER,
    STATUS_PLAYER_PLAYBACKFROMBUFFER,
    STATUS_SIMPLE,
    STATUS_PHYSICS,
    STATUS_ABANDONED,
    STATUS_WRECKED,
    STATUS_TRAIN_MOVING,
    STATUS_TRAIN_NOT_MOVING,
    STATUS_PLAYER_REMOTE,
    STATUS_PLAYER_DISABLED,
    STATUS_TRAILER,
    STATUS_SIMPLE_TRAILER,
};
#define AREA_CODE_ALL 13                        // visible in every area
#define LOD_CHILD_CANNOT_RENDER -128            // numLodChildrenRendered

class CEntity : public CPlaceable
{
public:
    CVector FindTriggerPointCoors(int32 ArgIndex);
    rw::Object* m_pRwObject;
    struct CFlags
    {
        uint32 bUsesCollision : 1;
        uint32 bCollisionProcessed : 1;
        uint32 bIsStatic : 1;
        uint32 bHasContacted : 1;
        uint32 bIsStuck : 1;
        uint32 bIsInSafePosition : 1;
        uint32 bWasPostponed : 1;
        uint32 bIsVisible : 1;
        uint32 bIsBIGBuilding : 1;
        uint32 bRenderDamaged : 1;
        uint32 bStreamingDontDelete : 1;
        uint32 bRemoveFromWorld : 1;
        uint32 bHasHitWall : 1;
        uint32 bImBeingRendered : 1;
        uint32 bDrawLast : 1;
        uint32 bDistanceFade : 1;
        uint32 bDontCastShadowsOn : 1;
        uint32 bOffscreen : 1;
        uint32 bIsStaticWaitingForCollision : 1;
        uint32 bDontStream : 1;
        uint32 bUnderwater : 1;
        uint32 bHasPreRenderEffects : 1;
        uint32 bIsTempBuilding : 1;
        uint32 bDontUpdateHierarchy : 1;
        uint32 bHasRoadsignText : 1;
        uint32 bDisplayedSuperLowLOD : 1;
        uint32 bIsProcObject : 1;
        uint32 bBackfaceCulled : 1;
        uint32 bLightObject : 1;
        uint32 bUnimportantStream : 1;
        uint32 bTunnel : 1;
        uint32 bTunnelTransition : 1;
    };
    CEntity::CFlags m_nFlags;
    uint16 RandomSeed;
    int16 m_nModelIndex;
    CReference* pReferences;

protected:
    CLink<CEntity*>* m_pLastRenderedLink;
    uint16 m_nScanCode;
    uint8 m_iplIndex;
    uint8 m_areaCode;
    CEntity* m_pLod;
    uint8 numLodChildren;
    int8 numLodChildrenRendered;

public:
    struct CEntityInfo
    {
        uint8 nType : 3;
        uint8 nStatus : 5;
    };

protected:
    CEntity::CEntityInfo m_info;
    // optimisation: world bound sphere of a non-physical entity, valid while the generation and model match
    mutable CVector m_vecBoundCentreCache;
    mutable float m_fBoundRadiusCache;
    mutable uint32 m_nBoundCacheGen;
    mutable int16 m_nBoundCacheModel;
    mutable CBox m_boundBoxCache;
    void UpdateBoundCache() const;

public:
    // CGpuScene's instance (-1 none) and the frame it's a candidate in
    int32 m_gpuSlot;
    uint32 m_gpuFrame;
    void RenderedOnGpu();            // the streaming's as Render's, for what the gpu draws

    void GetBoundSphere(CVector& centre, float& radius) const;
    // padded world aabb of the col box, for non-physical entities only
    const CBox& GetWorldBoundBox() const
    {
        UpdateBoundCache();
        return m_boundBoxCache;
    }
    // it can be read in a job then
    bool IsBoundCached() const
    {
        return m_nBoundCacheGen == ms_nBoundsGeneration && m_nBoundCacheModel == m_nModelIndex;
    }
    static uint32 ms_nBoundsGeneration;            // bumped whenever col model bounds change
    static void InvalidateAllBounds()
    {
        ms_nBoundsGeneration++;
    }
    CEntity();
    virtual ~CEntity();
    virtual void Add();
    virtual void Add(const CRect& unclippedRect);
    virtual void Remove();
    void SetTypeBuilding()
    {
        m_info.nType = ENTITY_TYPE_BUILDING;
    }
    void SetTypeVehicle()
    {
        m_info.nType = ENTITY_TYPE_VEHICLE;
    }
    void SetTypePed()
    {
        m_info.nType = ENTITY_TYPE_PED;
    }
    void SetTypeObject()
    {
        m_info.nType = ENTITY_TYPE_OBJECT;
    }
    void SetTypeDummy()
    {
        m_info.nType = ENTITY_TYPE_DUMMY;
    }
    bool GetIsTypeBuilding() const
    {
        return m_info.nType == ENTITY_TYPE_BUILDING;
    }
    bool GetIsTypeVehicle() const
    {
        return m_info.nType == ENTITY_TYPE_VEHICLE;
    }
    bool GetIsTypePed() const
    {
        return m_info.nType == ENTITY_TYPE_PED;
    }
    bool GetIsTypeObject() const
    {
        return m_info.nType == ENTITY_TYPE_OBJECT;
    }
    bool GetIsTypeDummy() const
    {
        return m_info.nType == ENTITY_TYPE_DUMMY;
    }
    bool GetIsPhysical() const
    {
        return m_info.nType > ENTITY_TYPE_BUILDING && m_info.nType < ENTITY_TYPE_DUMMY;
    }
    void SetType(int32 nType)
    {
        m_info.nType = nType;
    }
    int32 GetType() const
    {
        return m_info.nType;
    }
    void SetStatus(int32 nStatus)
    {
        m_info.nStatus = nStatus;
    }
    int32 GetStatus() const
    {
        return m_info.nStatus;
    }
    bool TreatAsPlayerForCollisions()
    {
        return GetStatus() == STATUS_PLAYER ? true : false;
    }
    void SetUsesCollision(bool bUsesCollision)
    {
        m_nFlags.bUsesCollision = bUsesCollision;
    }
    bool GetUsesCollision() const
    {
        return m_nFlags.bUsesCollision;
    }
    void SetCollisionProcessed(bool bCollisionProcessed)
    {
        m_nFlags.bCollisionProcessed = bCollisionProcessed;
    }
    bool GetCollisionProcessed() const
    {
        return m_nFlags.bCollisionProcessed;
    }
    virtual void SetIsStatic(bool bIsStatic)
    {
        m_nFlags.bIsStatic = bIsStatic;
    }
    bool GetIsStatic() const
    {
        return m_nFlags.bIsStatic || m_nFlags.bIsStaticWaitingForCollision;
    }
    void SetHasContacted(bool bHasContacted)
    {
        m_nFlags.bHasContacted = bHasContacted;
    }
    bool GetHasContacted() const
    {
        return m_nFlags.bHasContacted;
    }
    void SetIsStuck(bool bIsStuck)
    {
        m_nFlags.bIsStuck = bIsStuck;
    }
    bool GetIsStuck() const
    {
        return m_nFlags.bIsStuck;
    }
    void SetIsInSafePosition(bool bIsInSafePosition)
    {
        m_nFlags.bIsInSafePosition = bIsInSafePosition;
    }
    bool GetIsInSafePosition() const
    {
        return m_nFlags.bIsInSafePosition;
    }
    void SetWasPostponed(bool bWasPostponed)
    {
        m_nFlags.bWasPostponed = bWasPostponed;
    }
    bool GetWasPostponed() const
    {
        return m_nFlags.bWasPostponed;
    }
    void SetIsVisible(bool bIsVisible)
    {
        m_nFlags.bIsVisible = bIsVisible;
    }
    bool GetIsVisible() const
    {
        return m_nFlags.bIsVisible;
    }
    void SetHasHitWall(bool bHitWall)
    {
        m_nFlags.bHasHitWall = bHitWall;
    }
    bool GetHasHitWall() const
    {
        return m_nFlags.bHasHitWall;
    }
    void SetIsUnimportantStream(bool bUnimportantStream)
    {
        m_nFlags.bUnimportantStream = bUnimportantStream;
    }
    void SetScanCode(uint16 nScanCode)
    {
        m_nScanCode = nScanCode;
    }
    uint16 GetScanCode() const
    {
        return m_nScanCode;
    }
    void SetAreaCode(uint8 areaCode)
    {
        m_areaCode = areaCode;
    }
    uint8 GetAreaCode() const
    {
        return m_areaCode;
    }
    void SetIplIndex(uint8 index)
    {
        m_iplIndex = index;
    }
    // CIplStore reads m_iplIndex directly
    friend class CIplStore;
    friend class CStreaming;            // DeleteLeastUsedEntityRwObject walks m_pLod directly
    uint8 GetIplIndex()
    {
        return m_iplIndex;
    }
    virtual void SetModelIndex(uint32 index);
    virtual void SetModelIndexNoCreate(uint32 index);
    uint32 GetModelIndex() const
    {
        return m_nModelIndex;
    }
    rw::Object* GetRwObject() const
    {
        return m_pRwObject;
    }
    virtual void CreateRwObject();
    void AttachToRwObject(rw::Object* pObj, bool bUpdateMatrix);
    void DetachFromRwObject();
    virtual void DeleteRwObject();
    rw::Matrix* GetRwMatrix()
    {
        if (m_pRwObject)
            return &((rw::Frame*)m_pRwObject->parent)->matrix;
        return NULL;
    }
    void UpdateRwMatrix()
    {
        if (m_pRwObject)
        {
            rw::Matrix* pRwMatrix = &((rw::Frame*)m_pRwObject->parent)->matrix;
            if (m_pMat)
                m_pMat->UpdateRwMatrix(pRwMatrix);
            else
                m_transform.UpdateRwMatrix(pRwMatrix);
        }
    }
    CVector GetBoundCentre() const;
    void GetBoundCentre(CVector& centre) const;
    float GetBoundRadius() const;
    virtual CRect GetBoundRect() const;
    CColModel& GetColModel();
    bool GetIsTouching(CEntity* pEntity) const;
    bool GetIsTouching(const CVector& centre, float radius) const;
    bool GetIsOnScreen();
    CEntity* GetLod()
    {
        return m_pLod;
    }
    bool IsInCurrentArea()
    {
        return m_areaCode == CGame::currArea || m_areaCode == AREA_CODE_ALL ? true : false;
    }
    bool IsInArea(int32 area)
    {
        return (GetAreaCode() == area || GetAreaCode() == AREA_CODE_ALL) ? true : false;
    }
    bool IsVisible();
    virtual void ProcessControl() {}
    virtual void ProcessCollision() {}
    virtual void ProcessShift() {}
    virtual bool TestCollision(bool bApplySpeed)
    {
        return false;
    }
    virtual void Teleport(CVector NewCoors, bool bClearOrientation) {}
    virtual void SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol) {}
    virtual uint8 SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed)
    {
        return 1;
    }
    void UpdateRwFrame();
    void UpdateRpHAnim();
    bool HasPreRenderEffects();
    bool DoesNotCollideWithFlyers();
    virtual void PreRender();
    virtual void Render();
    void UpdateAnim();
    void BuildWindSockMatrix();
    float GetDistanceFromCentreOfMassToBaseOfModel();
    void ProcessLightsForEntity();
    void RemoveEscalatorsForEntity();
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    void SetupBigBuilding();
    void RegisterReference(CEntity** ppAddress);
    void CleanUpOldReference(CEntity** ppAddress);
    void ResolveReferences();
    void PruneReferences();
    void ModifyMatrixForTreeInWind();
    void ModifyMatrixForCrane();
    void PreRenderForGlassWindow();
    virtual void FlagToDestroyWhenNextProcessed() {}
    void CreateEffects();
    void DestroyEffects();
    void RenderEffects();
    void SetLodIndex(intptr_t index)
    {
        m_pLod = (CEntity*)index;
    }
    intptr_t GetLodIndex()
    {
        return (intptr_t)m_pLod;
    }
    void SetLod(CEntity* pEntity)
    {
        m_pLod = pEntity;
    }
    void AddLodChild()
    {
        numLodChildren++;
    }
    void RemoveLodChild()
    {
        numLodChildren--;
    }
    int32 GetNumLodChildren()
    {
        return numLodChildren;
    }
    void AddLodChildRendered()
    {
        numLodChildrenRendered++;
    }
    void ResetLodRenderedCounter()
    {
        numLodChildrenRendered = 0;
    }
    bool HasLodChildBeenRendered()
    {
        return numLodChildrenRendered > 0;
    }
    int32 GetNumLodChildrenRendered()
    {
        return numLodChildrenRendered;
    }
    void SetLodChildCannotRender()
    {
        numLodChildrenRendered = LOD_CHILD_CANNOT_RENDER;
    }
    bool CanLodChildRender()
    {
        return numLodChildrenRendered != LOD_CHILD_CANNOT_RENDER;
    }
};

inline float CEntity::GetBoundRadius() const
{
    return CModelInfo::GetModelInfo(m_nModelIndex)->GetBoundRadius(ms_nBoundsGeneration);
}

#define CLEAR_REFERENCE(p)                                                                                                                                                         \
    if (p)                                                                                                                                                                         \
    {                                                                                                                                                                              \
        (p)->CleanUpOldReference((CEntity**)&(p));                                                                                                                                 \
    }

#define REGISTER_REFERENCE(p, pp) (p)->RegisterReference(pp)
#define CLEAN_UP_REFERENCE(p, pp) (p)->CleanUpOldReference(pp)
#define TIDYREF(ent, ref)                                                                                                                                                          \
    if (ent)                                                                                                                                                                       \
    {                                                                                                                                                                              \
        (ent)->CleanUpOldReference(ref);                                                                                                                                           \
    }
#define REGREF(ent, ref) ((ent)->RegisterReference(ref))

bool IsEntityPointerValid(CEntity* pEntity);
extern float WindTabel[16];
extern int32 gBuildings;            // entities with an rw object (sa-mp's f5 rwobjects)
