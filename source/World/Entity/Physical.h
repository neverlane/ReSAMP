#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../../Weapons/WeaponInfo.h"
#include "../EntryInfoList.h"
#include "../WorldTick.h"
#include "Entity.h"

class CColPoint;
class CPtrNodeDoubleLink;
class CRealTimeShadow;
class CRepeatSector;

#define PHYSICAL_GRAVITY_DEFAULT 0.008f             // the speed it takes off an entity each 50 fps step
extern float PHYSICAL_GRAVITY;                      // runtime value (sa-mp's SetGravity changes it)
#define PHYSICAL_MAX_STATIC_FRAMES 10               // the frames an object or a bike has to stay still before it goes static (m_nNoOfStaticFrames' cap)
#define PHYSICAL_MAX_COLLISION_RECORDS 6            // what an entity remembers hitting (m_aCollisionRecordPtrs)
// the longest time step ApplySpringCollision, ApplySpringCollisionAlt, ApplySpringDampening and
// ApplySpringDampeningOld work with
#define PHYSICAL_SPRING_MAX_TIMESTEP 3.0f

class CPhysical : public CEntity
{
public:
    float GetTurnMass()
    {
        return m_fTurnMass;
    }
    uint32 m_LastCollisionTime;
    uint16 m_wNetPoolID;            // sa-mp: the id its net pool (vehicles, objects, actors) gave it, 0xffff when none did
    struct CPhysicalFlags
    {
        uint32 bExtraHeavy : 1;
        uint32 bDoGravity : 1;
        uint32 bInfiniteMass : 1;
        uint32 bInfiniteMassFixed : 1;
        uint32 bPedPhysics : 1;
        uint32 bDoorPhysics : 1;
        uint32 bHangingPhysics : 1;
        uint32 bPoolBallPhysics : 1;
        uint32 bIsInWater : 1;
        uint32 bCollidedThisFrame : 1;
        uint32 bUnFreezable : 1;
        uint32 bTrainForceCol : 1;
        uint32 bSkipLineCol : 1;
        uint32 bCoorsFrozenByScript : 1;
        uint32 bDontLoadCollision : 1;
        uint32 bHalfSpeedCollision : 1;
        uint32 bForceHitReturnFalse : 1;
        uint32 bDontProcessCollisionOurSelves : 1;
        uint32 bNotDamagedByBullets : 1;
        uint32 bNotDamagedByFlames : 1;
        uint32 bNotDamagedByCollisions : 1;
        uint32 bNotDamagedByMelee : 1;
        uint32 bOnlyDamagedByPlayer : 1;
        uint32 bIgnoresExplosions : 1;
        uint32 bFlyer : 1;
        uint32 bNeverGoStatic : 1;
        uint32 bUsingSpecialColModel : 1;
        uint32 bForceFullWaterCheck : 1;
        uint32 bUsesCollisionRecords : 1;
        uint32 bRenderScorched : 1;
        uint32 bDoorHitEndStop : 1;
        uint32 bCarriedByRope : 1;
    };
    CPhysical::CPhysicalFlags m_nPhysicalFlags;
    CVector m_vecMoveSpeed;
    CVector& GetMoveSpeed()
    {
        return m_vecMoveSpeed;
    }
    CVector m_vecTurnSpeed;
    CVector m_vecMoveFriction;
    CVector m_vecTurnFriction;
    CVector m_vecAverageMoveSpeed;
    CVector m_vecAverageTurnSpeed;
    float m_fMass;
    float m_fTurnMass;
    float m_fMassMultiplier;
    float m_fAirResistance;
    float m_fElasticity;
    float m_fBuoyancyConstant;
    CVector m_vecCOM;
    CEntryInfoList m_listEntryInfo;
    CPtrNodeDoubleLink* m_pMovingListNode;
    uint8 m_nNoOfStaticFrames;
    uint8 m_nNoOfCollisionRecords;
    uint8 m_LastMaterialToHaveBeenStandingOn;
    CEntity* m_aCollisionRecordPtrs[PHYSICAL_MAX_COLLISION_RECORDS];
    // optimisation: for CWorld::Process, which leaves out the collision passes that can't free a ped in a crowd or a
    // parked vehicle. it touched something that moves and isn't a remote player this frame, and last frame's passes didn't
    // free it
    bool m_bHitOtherThanCrowd;
    bool m_bWedged;
    STick m_tick;
    uint32 GetTickFrame() const;            // CTimer::m_FrameCounter without the frames it waited, for what's done once in some frames
    float m_fTrueDistanceTravelled;
    float m_fDamageImpulseMagnitude;
    CEntity* m_pDamageEntity;
    CVector m_vecDamageNormal;
    CVector m_vecDamagePos;
    uint16 m_nDamagedPieceType;
    CEntity* m_pAttachToEntity;
    CVector m_vecAttachPosnOffset;
    CVector m_vecAttachTiltOffset;
    rw::Quat m_AttachQuat;
    CEntity* m_pNOCollisionVehicle;
    float m_lightingFromCollision;
    float m_lightingFromPointLights;
    float GetLightingFromCol(bool bLightForRender) const;
    CRealTimeShadow* m_pRealTimeShadow;
    // optimisation: when Add or RemoveAndAdd last put this at the head of its sector lists, so a later stamp is nearer
    // a list's head (CCollisionGrid orders by it)
    uint64 m_nSectorListStamp;
    static uint64 ms_nSectorListStamp;

    CPhysical();
    virtual ~CPhysical();
    void RemoveAndAdd();
    bool IsInSectorsOf(const CRect& rect);
    virtual void Add();
    virtual void Remove();
    virtual CRect GetBoundRect() const;
    virtual void ProcessControl();
    virtual void ProcessCollision();
    virtual void ProcessShift();
    void DampShiftSpeed();            // what's in a wall loses its speed there, its shift does that
    virtual bool TestCollision(bool bApplySpeed);
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
    int32 TestEntity(CEntity* pEntity, CColPoint* aColPoints);            // the same, by what's kept of the buildings near
    void AddToMovingList();
    void RemoveFromMovingList();
    CMatrix& GetMatrix()
    {
        return *m_pMat;
    }
    const CMatrix& GetMatrix() const
    {
        return *m_pMat;
    }
    void SetMoveSpeed(const CVector& vecMoveSpeed)
    {
        m_vecMoveSpeed = vecMoveSpeed;
    }
    void SetMoveSpeed(float x, float y, float z)
    {
        m_vecMoveSpeed = CVector(x, y, z);
    }
    void SetTurnSpeed(float x, float y, float z)
    {
        m_vecTurnSpeed = CVector(x, y, z);
    }
    void SetTurnSpeed(const CVector& vecTurnSpeed)
    {
        m_vecTurnSpeed = vecTurnSpeed;
    }
    const CVector& GetTurnSpeed() const
    {
        return m_vecTurnSpeed;
    }
    void SetMass(float fMass)
    {
        m_fMass = fMass;
    }
    float GetMass()
    {
        return m_fMass;
    }
    void SetTurnMass(float fTurnMass)
    {
        m_fTurnMass = fTurnMass;
    }
    void SetAirResistance(float fAirResistance)
    {
        m_fAirResistance = fAirResistance;
    }
    void SetElasticity(float fElasticity)
    {
        m_fElasticity = fElasticity;
    }
    void SetBuoyancyConstant(float fBuoyancyConstant)
    {
        m_fBuoyancyConstant = fBuoyancyConstant;
    }
    void SetCentreOfMass(float x, float y, float z)
    {
        m_vecCOM = CVector(x, y, z);
    }
    void SetIgnoresExplosions(bool bIgnore)
    {
        m_nPhysicalFlags.bIgnoresExplosions = bIgnore;
    }
    bool GetIgnoresExplosions() const
    {
        return m_nPhysicalFlags.bIgnoresExplosions;
    }
    void SetNeverGoStatic(bool bArg)
    {
        m_nPhysicalFlags.bNeverGoStatic = bArg;
    }
    bool GetNeverGoStatic() const
    {
        return m_nPhysicalFlags.bNeverGoStatic;
    }
    void SetUsesCollisionRecords(bool bUsesCollRecords)
    {
        m_nPhysicalFlags.bUsesCollisionRecords = bUsesCollRecords;
    }
    bool GetUsesCollisionRecords() const
    {
        return m_nPhysicalFlags.bUsesCollisionRecords;
    }
    bool GetHasCollidedWith(CEntity* pEntity) const
    {
        if (!GetUsesCollisionRecords())
            return false;
        for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
        {
            if (m_aCollisionRecordPtrs[i] == pEntity)
                return true;
        }
        return false;
    }
    void SkipPhysics();
    void FlushCollisionRecords()
    {
        m_nNoOfCollisionRecords = 0;
        m_bHitOtherThanCrowd = false;
    }
    void AddCollisionRecord(CEntity* pEntity);
    float GetDamageImpulseMagnitude() const
    {
        return m_fDamageImpulseMagnitude;
    }
    void FlushDamagedPieceRecord()
    {
        m_nDamagedPieceType = 0;
        m_fDamageImpulseMagnitude = 0.0f;
        if (m_pDamageEntity)
            m_pDamageEntity->CleanUpOldReference(&m_pDamageEntity);
        m_pDamageEntity = NULL;
    }
    void SetDamagedPieceRecord(float fImpulseMagnitude, CEntity* pEntity, CColPoint& colPoint, float fReverseNormal);
    uint16 GetDamagedPieceType() const
    {
        return m_nDamagedPieceType;
    }
    CEntity* GetDamageEntity() const
    {
        return m_pDamageEntity;
    }
    void ApplyMoveForce(CVector vecForce);
    void ApplyMoveForce(float fx, float fy, float fz)
    {
        ApplyMoveForce(CVector(fx, fy, fz));
    }
    void ApplyTurnForce(CVector vecForce, CVector vecOffset);
    void ApplyTurnForce(float fx, float fy, float fz, float ox, float oy, float oz)
    {
        ApplyTurnForce(CVector(fx, fy, fz), CVector(ox, oy, oz));
    }
    void ApplyForce(float, float, float, float, float, float);
    void ApplyForce(CVector vecForce, CVector vecOffset, bool bValidTorque);
    CVector GetSpeed(float xo, float yo, float zo)
    {
        return GetSpeed(CVector(xo, yo, zo));
    }
    CVector GetSpeed(CVector vecOffset);
    float GetDistanceTravelled()
    {
        return m_fTrueDistanceTravelled;
    }
    void RemoveRefsToEntity(CEntity* pEntity);
    static void PlacePhysicalRelativeToOtherPhysical(CPhysical* pBasePhysical, CPhysical* pToBePlacedPhysical, CVector Offset);
    CEntity* AttachEntityToEntity(CEntity* pEnt, CVector* pVecPos, rw::Quat* pQuat);
    CEntity* AttachEntityToEntity(CEntity* pEnt, CVector vecPos, CVector vecTilt);
    void DettachEntityFromEntity(float height, float direction, float strength, bool bMakeSpin);
    void DettachAutoAttachedEntity();
    void PositionAttachedEntity();
    void ApplyMoveSpeed();
    void ApplyTurnSpeed();
    void ApplySpeed();
    void UnsetIsInSafePosition();
    float GetLightingTotal() const;
    bool CanPhysicalBeDamaged(eWeaponType WeaponUsed, bool* pBeingShotAt);
    void ApplyGravity();
    void ApplyFriction();
    void ApplyAirResistance();
    bool CheckCollision();
    bool ApplyCollision(CEntity* pEntity, CColPoint& colPoint, float& fImpulseMagnitude);
    bool ApplyCollision(CPhysical* pPhysical, CColPoint& colPoint, float& fImpulseMagnitudeA, float& fImpulseMagnitudeB);
    bool ApplyCollisionAlt(CEntity* pEntity, CColPoint& colPoint, float& fImpulseMagnitude, CVector& vecMoveInc, CVector& vecTurnInc);
    bool ApplySoftCollision(CEntity* pEntity, CColPoint& colPoint, float& fImpulseMagnitude);
    bool ApplySoftCollision(CPhysical* pPhysical, CColPoint& colPoint, float& fImpulseMagnitudeA, float& fImpulseMagnitudeB);
    bool ApplySpringCollision(float fSpringStrength, CVector& vecDirection, CVector& vecOffset, float fCompressionRatio, float fSuspensionBias, float& fImpulseMagnitude);
    bool ApplySpringCollisionAlt(float fSpringStrength, CVector& vecDirection, CVector& vecOffset, float fCompressionRatio, float fSuspensionBias, CVector& vecColNormal,
                                 float& fImpulseMagnitude);
    bool ApplySpringDampening(float fDampeningScalar, float fSpringForce, CVector& vecDirection, CVector& vecOffset, CVector& vecSpeed);
    void ApplyFrictionMoveForce(float, float, float);
    void ApplyFrictionMoveForce(CVector vecForce);
    void ApplyFrictionForce(float, float, float, float, float, float);
    void ApplyFrictionForce(CVector vecForce, CVector vecOffset);
    bool ApplyFriction(float fAdhesiveLimit, CColPoint& colPoint);
    bool ApplyFriction(CPhysical* pPhysical, float fAdhesiveLimit, CColPoint& colPoint);
    bool ProcessCollisionSectorList(int32 x, int32 y);
    bool ProcessShiftSectorList(int32 x, int32 y);
};
