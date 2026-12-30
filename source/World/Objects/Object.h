#pragma once

#include "../../Core/_types.h"
#include "../../Weapons/WeaponInfo.h"
#include "../Entity/Physical.h"

#include <stddef.h>

class CDummyObject;
class CFire;
class CMatrix;
class CObjectInfo;
class CPtrNodeDoubleLink;

enum
{
    UNUSED_OBJECT,
    RANDOM_OBJECT,
    MISSION_OBJECT,
    TEMP_OBJECT,
    CUTSCENE_OBJECT,
    GAME_OBJECT,
    MISSION_BRAIN_OBJECT
};

enum
{
    CAMERA_DISALLOW_COLLISION,
    CAMERA_ALLOW_COLLISION_PED_ONLY,
    CAMERA_ALLOW_COLLISION,
    CAMERA_ALLOW_COLLISION_VEHICLE_ONLY,
};

enum
{
    D_EFFECT_NONE = 0,
    D_EFFECT_CHANGE_MODEL = 1,
    D_EFFECT_SMASH_COMPLETELY = 20,
    D_EFFECT_CHANGE_THEN_SMASH = 21,
    D_EFFECT_BREAKABLE = 200,
    D_EFFECT_BREAKABLE_REMOVE = 202,
};

enum
{
    OB_COL_DEFAULT,
    OB_COL_LPOST,
    OB_COL_SMALLBOX,
    OB_COL_BIGBOX,
    OB_COL_FENCE,
    OB_COL_GRENADE,
    OB_COL_SWINGDOOR,
    OB_COL_LOCKDOOR,
    OB_COL_HANGING,
    OB_COL_POOLBALL,
};

#define MAX_TEMP_OBJECTS 150                  // no temporary object is made at MAX_TEMP_OBJECTS, a beach towel only while five are spare
#define NUM_TEMP_OBJECTS_TO_FREE 5            // freed by CObject::Create when the object pool is full

#define OBJECT_HEALTH_FULL 1000.0f
// anything above OBJECT_ANGLE_SET_ABOVE is a stored heading
#define OBJECT_ANGLE_NOT_SET -1001.0f
#define OBJECT_ANGLE_SET_ABOVE -1000.0f
#define OBJECT_FADE_OUT_STEP 16
// CanBeUsedToTakeCoverBehind: an upright object between these heights is cover

#define OBJECT_DAMAGE_IMPULSE 150.0f            // times the object's m_fCollisionDamageMultiplier
#define OBJECT_FX_HIT_IMPULSE 30.0f
#define OBJECT_FX_AT_HIT_POINT_BELOW -500.0f            // m_fxOffset.x below this: the effect plays at the hit point
#define OBJECT_BURN_TIME 3000                           // how long a burning grass plant smokes after each hit, in ms

// the barrier's speed is in radians a step
#define TRAINCROSSING_TRAIN_RANGE 120.0f
#define TRAINCROSSING_BARRIER_SPEED 0.005f
#define TRAINCROSSING_BARRIER_OPEN_ANGLE 1.3508849f

class CObject : public CPhysical
{
public:
    float GetRopeHeight();
    void SetRopeHeight(float Val);
    CPhysical* GetObjectCarriedWithRope();
    void ReleaseObjectCarriedWithRope();
    bool IsObjectDamaged()
    {
        return m_nFlags.bRenderDamaged || !m_nFlags.bIsVisible;
    }
    enum
    {
        OBJECT_DOESNT_USE_SCRIPT_BRAIN,
        OBJECT_SCRIPT_BRAIN_NOT_LOADED,
        OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD,
        OBJECT_RUNNING_SCRIPT_BRAIN,
    };
    CPtrNodeDoubleLink* m_pControlListNode;
    uint8 ObjectCreatedBy;
    uint8 ObjectMessage;
    uint16 ObjectMessageAmount;
    struct CObjectFlags
    {
        uint32 bIsPickUp : 1;
        uint32 bNoPickUpEffects : 1;
        uint32 bPickUpCostsMoney : 1;
        uint32 bPickUpOutOfStock : 1;
        uint32 bGlassShattered : 1;
        uint32 bGlassBrokenAltogether : 1;
        uint32 bHasExploded : 1;
        uint32 bParentIsACar : 1;
        uint32 bLampPostCollision : 1;
        uint32 bCanBeTargettedByPlayer : 1;
        uint32 bHasBeenShattered : 1;
        uint32 bTrainNearby : 1;
        uint32 bIsStealable : 1;
        uint32 bWasDoorLocked : 1;
        uint32 bDoorOpenedEnough : 1;
        uint32 bReferencedCollision : 1;
        uint32 bScaled : 1;
        uint32 bWinchCanPickMeUp : 1;
        uint32 bLandedOnMovingCol : 1;
        uint32 ScriptBrainStatus : 2;
        uint32 bFadeOut : 1;
        uint32 bCalculateLighting : 1;
        uint32 bEnableDisabledAttractors : 1;
        uint32 bDoPreRenderButDontRender : 1;
        uint32 bOnlyCarried : 1;            // off the moving list, see IsOnlyCarried
    };
    CObject::CObjectFlags m_nObjectFlags;
    uint8 m_nCollisionDamageEffect;
    uint8 m_nStoredCollisionDamageEffect;
    uint8 KeepieUppyCounter;
    int8 m_Garage;
    int8 LastDamagedWeaponType;
    uint8 m_storedCollisionLighting;
    int16 m_nParentModelIndex;
    uint8 m_colour1;
    uint8 m_colour2;
    uint8 m_colour3;
    uint8 m_colour4;
    uint8 m_dirtLevel;            // of the car it flew off
    uint32 m_nEndOfLifeTime;
    float m_fHealth;
    float m_fOriginalAngle;
    float m_fScale;
    CObjectInfo* m_pObjectInfo;
    CFire* m_pFire;
    int16 StreamedScriptBrainToLoad;
    int16 m_remapTxdIndex;            // an index (SetRemapTexture)
private:
    rw::Texture* m_pRemapTexture;
    CDummyObject* m_pRelatedDummy;
    int32 m_burnTimer;
    float m_burnMult;

public:
    CDummyObject* GetRelatedDummy()
    {
        return m_pRelatedDummy;
    }
    void SetRelatedDummy(CDummyObject* pDummy);

    bool CanBeDeleted();

    static uint16 nNoTempObjects;
    static void CleanUpThisObject(CObject* pObj);            // a mission object back to a temporary one
    static float fDistToNearestTree;

    CObject();
    CObject(int32 nModelIndex, bool bCreate);
    CObject(CDummyObject* pDummy);
    static void* operator new(size_t nSize);
    virtual ~CObject();
    static CObject* Create(int32 nModelIndex, bool CreateRWObject);
    static CObject* Create(CDummyObject* pDummy);
    void ProcessGarageDoorBehaviour();
    void Init();
    void ProcessControlLogic();
    static void SetMatrixForTrainCrossing(CMatrix* pMatr, float Angle);
    void ProcessTrainCrossingBehaviour();
    void ObjectFireDamage(float Amount, CEntity* pEntityResponsible);
    void GetLightingFromCollisionBelow();
    bool TryToExplode();
    void Explode();
    void ObjectDamage(float fImpulse, CVector* colPos, CVector* colNormal, CEntity* pEntityResponsible, eWeaponType WeaponUsed);
    void SetObjectTargettable(bool bTargettable);
    void RefModelInfo(int32 nModelIdx);
    static void TryToFreeUpTempObjects(int32 num);
    static void DeleteAllTempObjectsInArea(CVector Centre, float Radius);
    void SetRemapTexture(rw::Texture* pTexture, int32 txdIndex);
    void ReloadRemapTexture();            // mod loader: CModStreaming's refresh loaded the remap's dictionary again
    void AddToControlCodeList();
    void RemoveFromControlCodeList();
    void SetObjectScale(float scale)
    {
        m_fScale = scale;
    }
    void ResetDoorAngle();
    void LockDoor();
    void DoBurnEffect();
    void SetDamageEffect(int nEffect)
    {
        m_nCollisionDamageEffect = nEffect;
    }
    static void operator delete(void* pVoid);
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    virtual void CreateRwObject();
    virtual void ProcessControl();
    virtual void PreRender();
    virtual void Render();
    virtual void SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol);
    virtual uint8 SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed);
    virtual void SetIsStatic(bool bIsStatic);
    bool IsOnlyCarried() const;
    void SetNoCollisionWith(CPhysical* pPhysical);            // till they don't touch
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);

    static CObject* CreateScriptObject(int iModel, const CVector& vecPos, const CVector& vecRot, float fDrawDistance);
    static void DestroyScriptObject(CObject* pObject);
    void ChangeModel(int iModel);            // where it is, with what's attached
    void ApplyScriptMatrix(const CMatrix& mat);
    void PlaceAt(const CVector& vecPos, const CVector& vecRot);            // rotation in degrees
    void StopMoving();
    void SetNoCameraCollision(CObjectInfo* pInfo);
    void UpdateAttachRotation(const CVector& vecAttachRot);
    void AttachToEntityDeg(CEntity* pParent, const CVector& vecOffset, const CVector& vecRotDeg);
    void GetEulerInverted(float* x, float* y, float* z);            // degrees
};

class CObjectPoolSlot : public CObject
{};

bool IsObjectPointerValid(CObject* pObject);
