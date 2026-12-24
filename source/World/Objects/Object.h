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

// ObjectCreatedBy values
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

// m_nCollisionDamageEffect values
enum
{
    D_EFFECT_NONE = 0,
    D_EFFECT_CHANGE_MODEL = 1,
    D_EFFECT_SMASH_COMPLETELY = 20,
    D_EFFECT_CHANGE_THEN_SMASH = 21,
    D_EFFECT_BREAKABLE = 200,
    D_EFFECT_BREAKABLE_REMOVE = 202,
};

// CObjectInfo::m_nCollisionSpecial values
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

// CObject::nNoTempObjects' caps: no temporary object is made at MAX_TEMP_OBJECTS, and a beach towel only while five
// are spare
#define MAX_TEMP_OBJECTS 150
// the temporary objects (and water creatures) CObject::Create frees when the object pool is full
#define NUM_TEMP_OBJECTS_TO_FREE 5

// CObject::m_fHealth's starting value
#define OBJECT_HEALTH_FULL 1000.0f
// CObject::m_fOriginalAngle, a door's closed heading: OBJECT_ANGLE_NOT_SET until SetIsStatic(false) first stores it;
// anything above OBJECT_ANGLE_SET_ABOVE is a stored heading
#define OBJECT_ANGLE_NOT_SET -1001.0f
#define OBJECT_ANGLE_SET_ABOVE -1000.0f
// PreRender's alpha step for a clump that fades out
#define OBJECT_FADE_OUT_STEP 16
// CanBeUsedToTakeCoverBehind: an upright object between these heights is cover

// ObjectDamage: the impulse (times the object's m_fCollisionDamageMultiplier) that damages it, and the one that plays
// an on-hit effect (OBJECT_FX_ON_HIT)
#define OBJECT_DAMAGE_IMPULSE 150.0f
#define OBJECT_FX_HIT_IMPULSE 30.0f
// CObjectInfo::m_fxOffset.x below this: the effect plays at the hit point, not at the offset
#define OBJECT_FX_AT_HIT_POINT_BELOW -500.0f
// ObjectFireDamage: how long a burning grass plant smokes after each hit, in ms
#define OBJECT_BURN_TIME 3000

// the train crossings (ProcessTrainCrossingBehaviour): a train within TRAINCROSSING_TRAIN_RANGE closes them. The barrier turns at
// TRAINCROSSING_BARRIER_SPEED (radians a step) up to TRAINCROSSING_BARRIER_OPEN_ANGLE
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
    uint32 m_nEndOfLifeTime;
    float m_fHealth;
    float m_fOriginalAngle;
    float m_fScale;
    CObjectInfo* m_pObjectInfo;
    CFire* m_pFire;
    int16 StreamedScriptBrainToLoad;
    int16 m_remapTxdIndex; // an index (SetRemapTexture)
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
    // a mission object back to a temporary one
    static void CleanUpThisObject(CObject* pObj);
    static float fDistToNearestTree;

    CObject();
    CObject(int32 nModelIndex, bool bCreate);
    CObject(CDummyObject* pDummy);
    static void* operator new(size_t nSize);
    static void* operator new(size_t nSize, int32 index);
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
    // mod loader: CModStreaming's refresh loaded the remap's dictionary again
    void ReloadRemapTexture();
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
    static void operator delete(void* pVoid, int32 index);
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    virtual void CreateRwObject();
    virtual void ProcessControl();
    virtual void PreRender();
    virtual void Render();
    virtual void SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol);
    virtual uint8 SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed);
    virtual void SetIsStatic(bool bIsStatic);
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);

    // sa-mp's CObject wrappers (ObjectScript.cpp)
    static CObject* CreateScriptObject(int iModel, const CVector& vecPos, const CVector& vecRot, float fDrawDistance);
    static void DestroyScriptObject(CObject* pObject);
    // as sa-mp's CEntity::ApplyMatrix
    void ApplyScriptMatrix(const CMatrix& mat);
    // as COMMAND_SET_OBJECT_COORDINATES / COMMAND_SET_OBJECT_ROTATION, rotation in degrees
    void PlaceAt(const CVector& vecPos, const CVector& vecRot);
    // as sa-mp's CObject::Stop
    void StopMoving();
    void SetNoCameraCollision(CObjectInfo* pInfo);
    void UpdateAttachRotation(const CVector& vecAttachRot);
    void AttachToEntityDeg(CEntity* pParent, const CVector& vecOffset, const CVector& vecRotDeg);
    // sa-mp's CEntity::GetEulerInverted, degrees
    void GetEulerInverted(float* x, float* y, float* z);
};

// the object pool's slot
class CObjectPoolSlot : public CObject
{};

bool IsObjectPointerValid(CObject* pObject);
