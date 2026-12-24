#pragma once

#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../Core/_types.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Objects/Object.h"
#include "../IK/IKChain.h"
#include "../Ped.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskTypes.h"
#include "../Wanted.h"
#include "EventTypes.h"

#include <stddef.h>

// CEventSoundLoud: only this loud at the ped

// CEventVehicleCollision: only a vehicle the ped is walking into this squarely (the dot of its forward with the normal)
#define VEHICLE_COLLISION_MIN_FACING_DOT 0.35f

// CPedDamageResponseCalculator: the frames a bleeding weapon's hit bleeds for; the share of the damage the player
// takes; friendly fire's share and cap; the health a fall from a moving car leaves at least; and the low pain line's
// most damage and least health
#define DAMAGE_BLEEDING_FRAMES 200
#define PLAYER_DAMAGE_MULT 0.33f
#define FRIENDLY_DAMAGE_MULT 0.1f
#define FRIENDLY_DAMAGE_MAX 12.5f
#define FALL_OUT_OF_CAR_MIN_HEALTH 5.0f
#define PAIN_LOW_MAX_DAMAGE 5.0f
#define PAIN_LOW_MIN_HEALTH 10.0f

// CEventDamage::ComputeDamageAnim: a weapon doing more damage than this knocks the ped down
#define KNOCKDOWN_WEAPON_DAMAGE 50

// CEventPotentialWalkIntoFire: the fire's radius by its strength (below 1, below 2, the rest), and the margin added

class C2dEffect;
class CBuilding;
class CEntity;
class CObject;
class CPed;
class CTask;
class CVector;
class CVehicle;

class CEvent
{
    int m_iAccumulatedTime;
    bool m_bIsPersistent;

public:
    CEvent();
    virtual ~CEvent();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    void ForcePersistence(const bool b)
    {
        m_bIsPersistent = b;
    }
    virtual int GetEventType() const = 0;
    virtual int GetEventPriority() const = 0;
    virtual int GetLifeTime() const = 0;
    virtual CEvent* Clone() const = 0;
    virtual bool AffectsPed(CPed* pPed) const
    {
        return true;
    }
    virtual bool HasEditableResponse() const
    {
        return false;
    }
    virtual CEntity* GetSourceEntity() const
    {
        return NULL;
    }
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const
    {
        return GetEventPriority() >= otherEvent.GetEventPriority();
    }
    void Tick()
    {
        m_iAccumulatedTime++;
    }
    void UnTick()
    {
        m_iAccumulatedTime--;
    }
    virtual bool IsValid(CPed* pPed) const;
    virtual bool CanBeInterruptedBySameEvent() const
    {
        return false;
    }
};

class CEventEditableResponse : public CEvent
{
public:
    CEventEditableResponse();
    virtual ~CEventEditableResponse();
    virtual CEvent* Clone() const
    {
        CEventEditableResponse* p = (CEventEditableResponse*)CloneEditable();
        return p;
    }
    virtual bool HasEditableResponse() const
    {
        return true;
    }
    virtual CEvent* CloneEditable() const = 0;
};

class CEventVehicleCollision : public CEvent
{
public:
    static const float ms_fDamageThresholdSpeed;

private:
    uint16 m_iPieceType;
    float m_fImpulseMagnitude;
    CVehicle* m_pVehicle;
    CVector m_vNormal;
    CVector m_vPos;
    int8 m_iMoveState;

public:
    CEventVehicleCollision(const uint16, const float, const CVehicle*, const CVector&, const CVector&, const int);
    virtual ~CEventVehicleCollision();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_VEHICLE_COLLISION;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventVehicleCollision(m_iPieceType, m_fImpulseMagnitude, m_pVehicle, m_vNormal, m_vPos, m_iMoveState);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
    float GetDamageImpulseMagnitude() const
    {
        return m_fImpulseMagnitude;
    }
    const CVehicle* GetVehicle() const
    {
        return m_pVehicle;
    }
    const CVector& GetNormal() const
    {
        return m_vNormal;
    }
    const int GetMoveState() const
    {
        return m_iMoveState;
    }
};

enum eEventPriorityList
{
    E_PRIORITY_ATTRACTOR,
    E_PRIORITY_PED_TO_CHASE,
    E_PRIORITY_PED_TO_FLEE,
    E_PRIORITY_SEXY_VEHICLE,
    E_PRIORITY_SEXY_PED,
    E_PRIORITY_CHAT_PARTNER,
    E_PRIORITY_CREATE_PARTNER_TASK,
    E_PRIORITY_VEHICLE_TO_STEAL,
    E_PRIORITY_SOUND_QUIET,
    E_PRIORITY_INTERIOR_USE_INFO,
    E_PRIORITY_SIGNAL_AT_PED,
    E_PRIORITY_PASS_OBJECT,
    E_PRIORITY_LEAN_ON_VEHICLE,
    E_PRIORITY_SEEN_PANICKED_PED,
    E_PRIORITY_VEHICLE_HIT_AND_RUN,
    E_PRIORITY_DEAD_PED,
    E_PRIORITY_SOUND_LOUD,
    E_PRIORITY_FIRE_NEARBY,
    E_PRIORITY_CAR_UPSIDE_DOWN,
    E_PRIORITY_VEHICLE_THREAT,
    E_PRIORITY_DANGER,
    E_PRIORITY_SEEN_COP,
    E_PRIORITY_PED_LIKE,
    E_PRIORITY_PED_RESPECT,
    E_PRIORITY_PED_DISLIKE,
    E_PRIORITY_PED_HATE_BADLY_LIT,
    E_PRIORITY_PED_HATE,
    E_PRIORITY_POTENTIAL_WALK_INTO_OBJECT,
    E_PRIORITY_POTENTIAL_WALK_INTO_PED,
    E_PRIORITY_POTENTIAL_WALK_INTO_VEHICLE,
    E_PRIORITY_POTENTIAL_WALK_INTO_BUILDING,
    E_PRIORITY_POTENTAIL_WALK_INTO_FIRE,
    E_PRIORITY_INTERIOR_LEAVE,
    E_PRIORITY_LOW_ANGER_AT_PLAYER,
    E_PRIORITY_HIGH_ANGER_AT_PLAYER,
    E_PRIORITY_SHOT_FIRED,
    E_PRIORITY_SHOT_FIRED_WHIZZED_BY,
    E_PRIORITY_GOT_KNOCKED_OVER_BY_CAR,
    E_PRIORITY_COP_CAR_BEING_STOLEN,
    E_PRIORITY_PED_ENTERED_MY_VEHICLE,
    E_PRIORITY_DRAGGED_OUT_CAR,
    E_PRIORITY_GROUP_EVENT,
    E_PRIORITY_NEW_GROUP_MEMBER,
    E_PRIORITY_DONT_JOIN_GROUP,
    E_PRIORITY_LEADER_ISSUED_GROUP_COMMAND_ATTACK,
    E_PRIORITY_LEADER_ISSUED_GROUP_COMMAND_GATHER,
    E_PRIORITY_LEADER_ENTERED_CAR_AS_DRIVER,
    E_PRIORITY_LEADER_EXITED_CAR_AS_DRIVER,
    E_PRIORITY_LEADER_QUIT_ENTERING_CAR_AS_DRIVER,
    E_PRIORITY_VEHICLE_DAMAGE,
    E_PRIORITY_GUN_AIMED_AT,
    E_PRIORITY_POTENTIAL_GET_RUN_OVER,
    E_PRIORITY_SPECIAL,
    E_PRIORITY_SCRIPT_COMMAND,
    E_PRIORITY_VEHICLE_ON_FIRE,
    E_PRIORITY_AREA_CODE,
    E_PRIORITY_ON_ESCALATOR,
    E_PRIORITY_BUILDING_COLLISION,
    E_PRIORITY_VEHICLE_COLLISION,
    E_PRIORITY_OBJECT_COLLISION,
    E_PRIORITY_PED_COLLISION_WITH_PED,
    E_PRIORITY_IN_AIR,
    E_PRIORITY_IN_WATER,
    E_PRIORITY_STUCK_IN_AIR,
    E_PRIORITY_HIT_BY_WATER_CANNON,
    E_PRIORITY_DAMAGE,
    E_PRIORITY_ON_FIRE,
    E_PRIORITY_PHYSICAL_DAMAGE,
    E_PRIORITY_HEALTH_LOW,
    E_PRIORITY_HEALTH_REALLY_LOW,
    E_PRIORITY_KNOCK_OFF_BIKE,
    E_PRIORITY_SCRIPT_COMMAND_SP,
    E_PRIORITY_VEHICLE_DIED,
    E_PRIORITY_DEATH,
    E_PRIORITY_REVIVED,
    E_PRIORITY_MAX,
};

class CPedDamageResponse
{
public:
    float m_fHealthLost;
    float m_fArmourLost;
    bool m_bKilled;
    bool m_bInstantKill;
    bool m_bDamageCalculated;
    bool m_bAffectsPed;
    CPedDamageResponse()
    {
        m_fHealthLost = 0.0f;
        m_fArmourLost = 0.0f;
        m_bKilled = false;
        m_bInstantKill = false;
        m_bDamageCalculated = false;
        m_bAffectsPed = false;
    }
    ~CPedDamageResponse() {}
    void SetDamageCalculated()
    {
        m_bDamageCalculated = true;
    }
};

class CPedDamageResponseCalculator
{
public:
    static float ms_fStealthKillDamage;

private:
    const CEntity* m_pInflictor;
    float m_fRawDamage;
    ePedPieceTypes m_eHitZone;
    eWeaponType m_eWeaponUsed;
    bool m_bJumpedOutOfMovingCar;

public:
    CPedDamageResponseCalculator(const CEntity*, const float, const eWeaponType, const ePedPieceTypes, const bool);
    ~CPedDamageResponseCalculator();
    void ComputeDamageResponse(CPed* pVictim, CPedDamageResponse& damageResponse, const bool bTriggerPainAudio);

private:
    void AccountForPedDamageStats(CPed* pVictim, CPedDamageResponse& damageResponse);
    void AccountForPedArmour(CPed* pVictim, CPedDamageResponse& damageResponse);
    void ComputeWillKillPed(CPed* pVictim, CPedDamageResponse& damageResponse, const bool bTriggerPainAudio);
    bool ComputeWillForceDeath(CPed* pVictim, CPedDamageResponse& damageResponse);
    bool IsBleedingWeapon(CPed* pVictim);
};

class CEventDamage : public CEventEditableResponse
{
    // CWorld::TriggerExplosionSectorList passes m_pedDamageResponse directly
    friend class CWorld;
    // CVehicle::BladeColSectorList too
    friend class CVehicle;
    friend class CTaskSimplePlayerOnFire;
    CEntity* m_pInflictor;
    uint32 m_nDamageTime;
    eWeaponType m_eWeaponUsed;
    ePedPieceTypes m_eHitZone;
    uint8 m_iPedHitDir;
    uint8 m_bJumpedOutOfMovingCar : 1;
    uint8 m_bFallDown : 1;
    uint8 m_bAnimAdded : 1;
    uint8 m_bWitnessedInVehicle : 1;
    uint8 m_bStealthMode : 1;
    AssocGroupId m_nAnimGroup;
    AnimationId m_nAnimId;
    float m_fAnimBlendSpeed;
    float m_fAnimPlaySpeed;
    CPedDamageResponse m_pedDamageResponse;

public:
    CEventDamage(CEntity*, const uint32, const eWeaponType, const ePedPieceTypes, const uint8, const bool, const bool);
    CEventDamage(const CEventDamage&);
    virtual ~CEventDamage();
    CEventDamage& operator=(const CEventDamage& src);
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_DAMAGE;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* CloneEditable() const;
    virtual bool AffectsPed(CPed* pPed) const;
    virtual CEntity* GetSourceEntity() const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
    virtual bool CanBeInterruptedBySameEvent() const
    {
        return true;
    }
    bool HasKilledPed() const
    {
        return m_pedDamageResponse.m_bKilled;
    }
    void ComputeDeathAnim(CPed* pPed, bool bAtGenerateEventStage);
    void ComputeDamageAnim(CPed* pPed, bool bAtGenerateEventStage);
    void ComputeBodyPartToRemove(int& iBodyPartToRemove) const;
    CEntity* GetInflictor() const
    {
        return m_pInflictor;
    }
    uint32 GetDamageTime() const
    {
        return m_nDamageTime;
    }
    eWeaponType GetWeaponUsed() const
    {
        return m_eWeaponUsed;
    }
    float GetDamageApplied() const
    {
        return m_pedDamageResponse.m_fHealthLost + m_pedDamageResponse.m_fArmourLost;
    }
    ePedPieceTypes GetHitZone() const
    {
        return m_eHitZone;
    }
    void SetHitZone(ePedPieceTypes eHitZone)
    {
        m_eHitZone = eHitZone;
    }
    uint8 GetPedHitDir() const
    {
        return m_iPedHitDir;
    }
    bool GetFallDown()
    {
        return m_bFallDown;
    }
    void SetIsStealthMode(const bool b)
    {
        m_bStealthMode = b;
    }
    bool GetIsStealthMode() const
    {
        return m_bStealthMode;
    }
    AssocGroupId GetAnimGroup()
    {
        return m_nAnimGroup;
    }
    AnimationId GetAnimId()
    {
        return m_nAnimId;
    }
    float GetAnimBlend()
    {
        return m_fAnimBlendSpeed;
    }
    float GetAnimSpeed()
    {
        return m_fAnimPlaySpeed;
    }
    bool GetAnimAdded()
    {
        return m_bAnimAdded;
    }
    void SetAnimInfo(AssocGroupId nAnimGroup, AnimationId nAnimId, float fAnimBlend, float fAnimSpeed)
    {
        m_nAnimGroup = nAnimGroup;
        m_nAnimId = nAnimId;
        m_fAnimBlendSpeed = fAnimBlend;
        m_fAnimPlaySpeed = fAnimSpeed;
    }
    void SetAnimAdded()
    {
        m_bAnimAdded = true;
    }
    CPedDamageResponse& GetDamageResponseData()
    {
        return m_pedDamageResponse;
    }
    void ProcessDamage(CPed* pPed) const;

private:
    void From(const CEventDamage& src);
};

class CEventDeath : public CEvent
{
    bool m_bHasDrowned;
    int m_iTimeOfDeath;

public:
    CEventDeath(const bool);
    CEventDeath(const bool, const int);
    virtual ~CEventDeath();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_DEATH;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventDeath(m_bHasDrowned, m_iTimeOfDeath);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    int GetTimeOfDeath() const
    {
        return m_iTimeOfDeath;
    }
    bool HasDrowned() const
    {
        return m_bHasDrowned;
    }
};

class CEventKnockOffBike : public CEvent
{
public:
    CVector m_vecColSpeed;
    CVector m_vecColNormal;
    float m_fCollisionImpulse;
    float m_fPedDamage;
    int m_nDownTime;
    CPed* m_pDraggingPed;
    int8 m_nDirn;
    mutable int8 m_bWasDriver : 1; // set by AffectsPed (const)
    int8 m_bForce : 1;

private:
    int8 m_eWeaponUsed;
    int8 m_nExitDoor;
    CVehicle* m_pVehicle;

public:
    CEventKnockOffBike();
    CEventKnockOffBike(CVehicle*, const CVector&, const CVector&, float, float, eWeaponType, int8, const int, CPed*, const bool, const bool);
    CEventKnockOffBike(const CEventKnockOffBike&);
    virtual ~CEventKnockOffBike();
    CEventKnockOffBike& operator=(const CEventKnockOffBike& src);
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_KNOCK_OFF_BIKE;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventKnockOffBike(m_pVehicle, m_vecColSpeed, m_vecColNormal, m_fCollisionImpulse, m_fPedDamage, (eWeaponType)m_eWeaponUsed, m_nDirn, m_nDownTime,
                                      m_pDraggingPed, m_bWasDriver, m_bForce);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    const CVehicle* GetVehicle() const
    {
        return m_pVehicle;
    }
    int GetDownTime() const
    {
        return m_nDownTime;
    }
    void SetPedOutCar(CPed* pPed);
    AnimationId CalcForcesAndAnims(CPed* pPed);
    bool SetPedSafePosition(CPed* pPed);
    CPed* GetDraggingPed() const
    {
        return m_pDraggingPed;
    }
    bool GetWasDriver() const
    {
        return m_bWasDriver;
    }
    void ForceKnockOffBike()
    {
        m_bForce = true;
    }
    eWeaponType GetWeaponUsed()
    {
        return (eWeaponType)m_eWeaponUsed;
    }

private:
    void From(const CEventKnockOffBike& src);
};

class CEventScriptCommand : public CEvent
{
protected:
    int m_iTaskPriority;
    CTask* m_pTask;
    bool m_bAcceptWhenDead;

public:
    CEventScriptCommand(const int, CTask*, const bool);
    virtual ~CEventScriptCommand();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_SCRIPT_COMMAND;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const;
    virtual bool AffectsPed(CPed* pPed) const;
    virtual bool IsValid(CPed* pPed) const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
    virtual CTask* CloneScriptTask() const;
    int GetTaskPriority() const
    {
        return m_iTaskPriority;
    }
    CTask* GetTask() const
    {
        return m_pTask;
    }
};

class CEventInAir : public CEvent
{
public:
    CEventInAir();
    virtual ~CEventInAir();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_IN_AIR;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventInAir();
    }
    virtual bool AffectsPed(CPed* pPed) const;
};

class CEventVehicleDied : public CEvent
{
    CVehicle* m_pDeadVehicle;
    mutable bool m_bLeavingVehicle; // set by AffectsPed (const)
public:
    CEventVehicleDied(CVehicle*);
    virtual ~CEventVehicleDied();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_VEHICLE_DIED;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventVehicleDied(m_pDeadVehicle);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    CVehicle* GetDeadVehicle()
    {
        return m_pDeadVehicle;
    }
};

class CEventOnFire : public CEvent
{
public:
    CEventOnFire() {}
    virtual ~CEventOnFire() {}
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_ON_FIRE;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventOnFire();
    }
    virtual bool AffectsPed(CPed* pPed) const;
};

class CEventHitByWaterCannon : public CEvent
{
    CVector m_vPos;
    CVector m_vVel;

public:
    CEventHitByWaterCannon(const CVector&, const CVector&);
    virtual ~CEventHitByWaterCannon();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_HIT_BY_WATER_CANNON;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventHitByWaterCannon(m_vPos, m_vVel);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    const CVector& GetPosition() const
    {
        return m_vPos;
    }
    const CVector& GetVelocity() const
    {
        return m_vVel;
    }
};

class CEventInWater : public CEvent
{
    float m_fBuoyancyFraction;

public:
    CEventInWater(float);
    virtual ~CEventInWater();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_IN_WATER;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventInWater(m_fBuoyancyFraction);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
    float GetBuoyancyFraction()
    {
        return m_fBuoyancyFraction;
    }
};

class CEventStuckInAir : public CEvent
{
    CPed* m_pPed;

public:
    CEventStuckInAir(CPed*);
    virtual ~CEventStuckInAir();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_STUCK_IN_AIR;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventStuckInAir(m_pPed);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
    virtual bool CanBeInterruptedBySameEvent() const
    {
        return true;
    }
};

class CEventCarUpsideDown : public CEvent
{
    CVehicle* m_pVehicle;

public:
    CEventCarUpsideDown(CVehicle*);
    virtual ~CEventCarUpsideDown();
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_CAR_UPSIDE_DOWN;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventCarUpsideDown(m_pVehicle);
    }
    virtual bool AffectsPed(CPed* pPed) const;
    CVehicle* GetVehicle() const
    {
        return m_pVehicle;
    }
};

class CEventEscalator : public CEvent
{
public:
    virtual int GetEventType() const
    {
        return CEventTypes::EVENT_ON_ESCALATOR;
    }
    virtual int GetEventPriority() const;
    virtual int GetLifeTime() const
    {
        return 0;
    }
    virtual CEvent* Clone() const
    {
        return new CEventEscalator();
    }
    virtual bool AffectsPed(CPed* pPed) const;
    virtual bool TakesPriorityOver(const CEvent& otherEvent) const;
};
// the priorities are defined out of their classes, after all of them
inline int CEventEscalator::GetEventPriority() const
{
    return 56;
}
inline int CEventDeath::GetEventPriority() const
{
    return 73;
}
inline int CEventDamage::GetEventPriority() const
{
    return 65;
}
inline int CEventHitByWaterCannon::GetEventPriority() const
{
    return 64;
}
inline int CEventInWater::GetEventPriority() const
{
    return 62;
}
inline int CEventKnockOffBike::GetEventPriority() const
{
    return 70;
}
inline int CEventInAir::GetEventPriority() const
{
    return 61;
}
inline int CEventVehicleDied::GetEventPriority() const
{
    return 72;
}
inline int CEventVehicleCollision::GetEventPriority() const
{
    return 58;
}
inline int CEventOnFire::GetEventPriority() const
{
    return 66;
}
inline int CEventCarUpsideDown::GetEventPriority() const
{
    return 18;
}
