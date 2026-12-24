#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../../Weapons/WeaponInfo.h"
#include "../Ped.h"
#include "../PlayerPed.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CEntity;
class CEvent;
class C2dEffect;
class CObject;
class CPed;
class CPedDamageResponse;
class CTask;
class CVehicle;
class IKChain_c;

// a ped's local directions, as the hit responses' m_iHitSide and CTaskComplexDie's fall-to-death direction number them
#define PED_LOCAL_DIR_FRONT 0
#define PED_LOCAL_DIR_LEFT 1
#define PED_LOCAL_DIR_BACK 2
#define PED_LOCAL_DIR_RIGHT 3

// standing still till the idle is fully blended in, and the dying ped's car: the handbrake and the pause at the wheel
#define STAND_STILL_IDLE_BLENDED 0.99f
#define DIE_IN_CAR_HANDBRAKE_TIME 2000
#define DIE_IN_CAR_PAUSE_TIME 2000

// CTaskSimpleDead's blood pool: it starts 2 seconds after death and grows for 5 (full at 7), then stays as a permanent
// shadow; and the bloody footprints a ped standing in it gets
#define BLOOD_POOL_START_TIME 2000
#define BLOOD_POOL_FULL_TIME 7000
#define BLOOD_POOL_GROW_TIME 5000
#define BLOOD_POOL_GROW_RATE 0.00015f // the pool's radius per ms
#define BLOODY_FOOTPRINTS_COUNT 200
#define BLOOD_POOL_SHADOW_ID_OFFSET 17 // added to the task's address for the static shadow's id
#define BLOOD_POOL_SHADOW_Z_DIST 4.0f
#define BLOOD_POOL_LIFETIME 40000

// the on-fire tasks' scream odds, and the phone's model: in at 0.85 s into taking it out, away at 1.566 s into putting
// it back
#define ON_FIRE_SCREAM_PROBABILITY 0.1f
#define PHONE_IN_MODEL_ANIM_TIME 0.85f
#define PHONE_OUT_MODEL_ANIM_TIME 1.566 // a double

class CTaskSimpleNone : public CTaskSimple
{
public:
    CTaskSimpleNone() {}
    virtual ~CTaskSimpleNone() {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleNone();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_NONE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed)
    {
        return true;
    }
};

class CTaskSimpleUninterruptable : public CTaskSimple
{
public:
    CTaskSimpleUninterruptable() {}
    virtual ~CTaskSimpleUninterruptable() {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleUninterruptable();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_UNINTERRUPTABLE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        if (ABORT_PRIORITY_IMMEDIATE == iPriority)
            return true;
        return false;
    }
    virtual bool ProcessPed(CPed* pPed)
    {
        return false;
    }
};

class CTaskSimplePause : public CTaskSimple
{
    CTaskTimer m_timer;
    int m_iPauseTime;

public:
    CTaskSimplePause(const int iPauseTime) : m_iPauseTime(iPauseTime) {}
    virtual ~CTaskSimplePause() {}
    virtual CTask* Clone() const
    {
        return new CTaskSimplePause(m_iPauseTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_PAUSE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
        return true;
    }
    virtual bool ProcessPed(CPed* pPed)
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iPauseTime);
        return m_timer.IsOutOfTime();
    }
};

class CTaskSimpleStandStill : public CTaskSimple
{
public:
    static const int ms_iStandStillTime;

protected:
    int m_iDuration;
    CTaskTimer m_timer;
    bool m_bForever;
    bool m_bTillStopped;
    float m_fIdleBlendDelta;

public:
    CTaskSimpleStandStill(const int, const bool, const bool, float);
    virtual ~CTaskSimpleStandStill();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleStandStill(m_iDuration, m_bForever, m_bTillStopped, m_fIdleBlendDelta);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_STAND_STILL;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        if (iPriority == ABORT_PRIORITY_LEISURE)
            m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleOnEscalator : public CTaskSimpleStandStill
{
public:
    CTaskSimpleOnEscalator() : CTaskSimpleStandStill(0, true, false, 8.0f) {}
    virtual ~CTaskSimpleOnEscalator() {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleOnEscalator();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_ON_ESCALATOR;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleDie : public CTaskSimple
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;

private:
    CAnimBlendHierarchy* m_pAnimHierarchy;
    int32 m_flags;
    float m_fBlendDelta;
    float m_fAnimSpeed;
    uint8 m_bIsFinished : 1;
    uint8 m_bSentDeathEvent : 1;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleDie(const char*, const char*, const int32, const float, const float);
    virtual ~CTaskSimpleDie();
    virtual CTask* Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimpleDie(m_pAnimHierarchy, m_flags, m_fBlendDelta, m_fAnimSpeed);
        else
            return new CTaskSimpleDie(m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DIE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimDieCB(CAnimBlendAssociation* pAnim, void* pData);
    CTaskSimpleDie(const AssocGroupId, const AnimationId, const float, const float);
    CTaskSimpleDie(CAnimBlendHierarchy*, const int32, const float, const float);
    void StartAnim(CPed* pPed);
};

class CTaskSimpleDrown : public CTaskSimpleDie
{
    bool m_bFirstTime;

public:
    virtual ~CTaskSimpleDrown();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDrown();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DROWN;
    }
    virtual bool ProcessPed(CPed* pPed);
    CTaskSimpleDrown();
};

class CTaskSimpleDieInCar : public CTaskSimpleDie
{
public:
    virtual ~CTaskSimpleDieInCar();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDieInCar(m_animGroup, m_animID);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DIE_IN_CAR;
    }
    virtual bool ProcessPed(CPed* pPed);
    CTaskSimpleDieInCar(const AssocGroupId, const AnimationId);
};

class CTaskComplexDieInCar : public CTaskComplex
{
    eWeaponType m_eMeansOfDeath;
    CTaskTimer m_pauseTimer;

public:
    virtual ~CTaskComplexDieInCar();
    virtual CTask* Clone() const
    {
        return new CTaskComplexDieInCar(m_eMeansOfDeath);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_DIE_IN_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
            return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return false;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CTaskComplexDieInCar(const eWeaponType);
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed) const;
    void PreparePedVehicleForPedDeath(CVehicle* pVehicle) const;
};

class CTaskSimpleDrownInCar : public CTaskSimple
{
public:
    virtual ~CTaskSimpleDrownInCar();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDrownInCar();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DROWN_IN_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
    CTaskSimpleDrownInCar();
};

class CTaskComplexDie : public CTaskComplex
{
    eWeaponType m_eMeansOfDeath;
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    float m_fAnimSpeed;
    uint32 m_bBeingKilledByStealth : 1;
    uint32 m_bFallingToDeath : 1;
    uint32 m_bFallToDeathOverRailing : 1;
    int m_iFallToDeathDir;

public:
    CTaskComplexDie(const eWeaponType, const AssocGroupId, const AnimationId, const float, const float, const bool, const bool, const int, const bool);
    virtual ~CTaskComplexDie();
    virtual CTask* Clone() const
    {
        return new CTaskComplexDie(m_eMeansOfDeath, m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed, m_bBeingKilledByStealth, m_bFallingToDeath, m_iFallToDeathDir,
                                   m_bFallToDeathOverRailing);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_DIE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SayDeathSample(CPed* pPed) const;
};

class CTaskSimpleDead : public CTaskSimple
{
    int m_iTimeOfDeath;
    uint8 m_bFirstTime : 1;
    uint8 m_bHasDrowned : 1;
    uint8 m_bBloodPuddleCreated : 1;

public:
    CTaskSimpleDead(const int, const bool);
    virtual ~CTaskSimpleDead();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDead(m_iTimeOfDeath, m_bHasDrowned);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DEAD;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
    // the full-grown blood pool's radius, ProcessPed's 5000 * 0.00015f
    static float GetMaxBloodPoolRadius()
    {
        return 5000 * 0.00015f;
    }
};

class CTaskComplexSequence : public CTaskComplex
{
public:
    enum
    {
        MAX_SEQUENCE_SIZE = 8,
    };
    // m_iRepeatMode: play the tasks once, loop forever, or (any other value) play them that many times
    enum
    {
        REPEAT_NOT,
        REPEAT_FOREVER,
    };
    CTaskComplexSequence();
    virtual ~CTaskComplexSequence();
    void Flush();
    virtual CTask* Clone() const
    {
        CTaskComplexSequence* p = new CTaskComplexSequence();
        int i;
        for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
        {
            if (m_tasks[i])
                p->m_tasks[i] = m_tasks[i]->Clone();
            else
                p->m_tasks[i] = NULL;
        }
        p->m_iRepeatMode = m_iRepeatMode;
        p->m_iProgress = m_iProgress;
        return p;
    }
    virtual int GetTaskType() const;
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CTask* CreateFirstSubTask(CPed* pPed, int& iProgress, int& iRepeatProgress);
    CTask* CreateNextSubTask(CPed* pPed, int& iProgress, int& iRepeatProgress);
    bool AddTask(CTask* pTask);
    void AddTask(const int index, CTask* pTask);
    bool IsEmpty() const
    {
        return m_tasks[0] == NULL;
    }
    // unused
    const CTask* GetTask(const int i)
    {
        return m_tasks[i];
    }
    void SetRepeatMode(const int iRepeatMode)
    {
        m_iRepeatMode = iRepeatMode;
    }
    void Register()
    {
        m_iRefCount++;
    }
    void DeRegister()
    {
        m_iRefCount--;
        if (0 == m_iRefCount && m_bCanBeEmptied)
        {
            m_bCanBeEmptied = false;
            Flush();
        }
    }
    void SetCanBeEmptied(const bool b)
    {
        if (0 == m_iRefCount && b)
        {
            m_bCanBeEmptied = false;
            Flush();
        }
        else
            m_bCanBeEmptied = b;
    }

private:
    int m_iProgress;
    CTask* m_tasks[MAX_SEQUENCE_SIZE];
    int m_iRepeatMode;
    int m_iRepeatProgress;
    bool m_bCanBeEmptied;
    int m_iRefCount;
};

class CTaskSimplePlayerOnFire : public CTaskSimple
{
public:
    static const int ms_iOnFireTime;
    static const float ms_fHealthRate;
    static void ComputeFireDamage(CPed* pPed, CPedDamageResponse& damageResponse);

private:
    CTaskTimer m_timer;
    bool m_bAddedDamageEvent;

public:
    CTaskSimplePlayerOnFire();
    virtual ~CTaskSimplePlayerOnFire();
    virtual CTask* Clone() const
    {
        return new CTaskSimplePlayerOnFire();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_PLAYER_ON_FIRE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleIKChain : public CTaskSimple
{
protected:
    int32 m_time;
    int32 m_blendTime;
    IKChain_c* m_pIKChain;
    int16 m_pivotBoneTag;
    int16 m_effectorBoneTag;
    rw::V3d m_effectorVec;
    CEntity* m_pEntity;
    int32 m_offsetBoneTag;
    rw::V3d m_offsetPos;
    float m_speed;
    bool m_nonNullEntity;
    float m_blend;
    int32 m_endTime;
    float m_targetBlend;
    int32 m_targetTime;
    int32 m_isBlendingOut;

public:
    CTaskSimpleIKChain() {}
    CTaskSimpleIKChain(const char*, int32, rw::V3d, int32, CEntity*, int32, rw::V3d, float, int32, int32);
    virtual ~CTaskSimpleIKChain();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_IK_CHAIN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool CreateIKChain(CPed* pPed);
    void BlendOut(int32 blendOutTime);
    IKChain_c* GetIKChain();
};

class CTaskSimpleIKLookAt : public CTaskSimpleIKChain
{
public:
    bool m_useTorso;
    int8 m_priority;
    CTaskSimpleIKLookAt(const char*, CEntity*, int32, int32, rw::V3d, bool, float, int32, int32);
    virtual ~CTaskSimpleIKLookAt();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_IK_LOOK_AT;
    }
    virtual bool CreateIKChain(CPed* pPed);
    void UpdateLookAtInfo(const char* idString, CPed* pPed, CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d offsetPos, bool useTorso, float speed, int32 blendTime,
                          int32 priority);
    CEntity* GetLookAtEntity();
    CVector GetLookAtOffset();
};

class CTaskSimpleIKPointArm : public CTaskSimpleIKChain
{
    int32 m_armId;

public:
    CTaskSimpleIKPointArm(const char*, int32, CEntity*, int32, rw::V3d, float, int32);
    virtual ~CTaskSimpleIKPointArm();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_IK_POINT_R_ARM;
    }
    virtual bool CreateIKChain(CPed* pPed);
    void UpdatePointArmInfo(const char* idString, CEntity* pEntity, int32 offsetBoneTag, rw::V3d offsetPos, float speed, int32 blendTime);
};

// CTaskSimpleIKManager's slots, as IKChainManager_c uses them: the look-at, then one per pointing arm (armId 0 and 1)
#define IK_SLOT_LOOK_AT 0
#define IK_SLOT_POINT_ARM 1
#define IK_MANAGER_NUM_SLOTS 4 // CTaskSimpleIKManager's chain slots

class CTaskSimpleIKManager : public CTaskSimple
{
    CTaskSimpleIKChain* m_pIKChainTasks[IK_MANAGER_NUM_SLOTS];
    bool m_aborting;

public:
    CTaskSimpleIKManager();
    virtual ~CTaskSimpleIKManager();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_IK_MANAGER;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    int32 AddIKChainTask(CTaskSimpleIKChain* pIKChainTask, int32 slotID);
    void BlendOut(int32 slotID, int32 blendOutTime);
    CTaskSimpleIKChain* GetTaskAtSlot(int32 slotID);
};

class CTaskComplexUseMobilePhone : public CTaskComplex
{
    int m_iDuration;
    CTaskTimer m_timer;
    bool m_bIsAborting;
    bool m_bQuit;

public:
    CTaskComplexUseMobilePhone(const int);
    virtual ~CTaskComplexUseMobilePhone();
    virtual CTask* Clone() const
    {
        return new CTaskComplexUseMobilePhone(m_iDuration);
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void Stop(CPed* pPed);
    void RemovePhoneModel(CPed* pPed);
};

class CTaskComplexUseGoggles : public CTaskComplex
{
public:
    CTaskComplexUseGoggles();
    virtual ~CTaskComplexUseGoggles();
    virtual CTask* Clone() const
    {
        return new CTaskComplexUseGoggles();
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_GOGGLES;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

class CTaskComplexInWater : public CTaskComplex
{
public:
    CTaskComplexInWater();
    virtual ~CTaskComplexInWater();
    virtual CTask* Clone() const
    {
        return new CTaskComplexInWater();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_IN_WATER;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

class CTaskSimpleSetStayInSamePlace : public CTaskSimple
{
    bool m_bStayInSamePlace;

public:
    CTaskSimpleSetStayInSamePlace(const bool bStayInSamePlace);
    virtual ~CTaskSimpleSetStayInSamePlace();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSetStayInSamePlace(m_bStayInSamePlace);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SET_STAY_IN_SAME_PLACE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleSetKindaStayInSamePlace : public CTaskSimple
{
    bool m_bKindaStayInSamePlace;

public:
    CTaskSimpleSetKindaStayInSamePlace(const bool bKindaStayInSamePlace);
    virtual ~CTaskSimpleSetKindaStayInSamePlace();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSetKindaStayInSamePlace(m_bKindaStayInSamePlace);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SET_KINDA_STAY_IN_SAME_PLACE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleDuckToggle : public CTaskSimple
{
public:
    // auto stops a duck the ped is doing and starts one otherwise
    enum
    {
        TOGGLE_DUCK_AUTO = -1,
        TOGGLE_DUCK_OFF,
        TOGGLE_DUCK_ON,
    };

private:
    int m_nToggleType;

public:
    CTaskSimpleDuckToggle(int);
    virtual ~CTaskSimpleDuckToggle();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDuckToggle(m_nToggleType);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DUCK_TOGGLE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleTired : public CTaskSimple
{
    int m_iDuration;
    CTaskTimer m_timer;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleTired(const int);
    virtual ~CTaskSimpleTired();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleTired(m_iDuration);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_TIRED;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void StartAnim(CPed* pPed);
};

class CTaskSimpleSitDown : public CTaskSimple
{
    bool m_sitOnStep;
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSitDown(m_sitOnStep);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SIT_DOWN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void StartAnim(CPed* pPed);
    static void FinishAnimSitDownCB(CAnimBlendAssociation* pAnim, void* pData);
    CTaskSimpleSitDown(bool);
    virtual ~CTaskSimpleSitDown();
};

class CTaskSimpleSitIdle : public CTaskSimple
{
    bool m_sitOnStep;
    bool m_bIsFinished;
    int m_iDuration;
    CAnimBlendAssociation* m_pAnim;
    CTaskTimer m_timer;

public:
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSitIdle(m_iDuration, m_sitOnStep);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SIT_IDLE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void SetTimer(const int iDuration);
    CTaskSimpleSitIdle(const int, bool);
    virtual ~CTaskSimpleSitIdle();
    void StartAnim(CPed* pPed);
};

class CTaskSimpleStandUp : public CTaskSimple
{
    bool m_sitOnStep;
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    virtual CTask* Clone() const
    {
        return new CTaskSimpleStandUp(m_sitOnStep);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_STAND_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void StartAnim(CPed* pPed);
    static void FinishAnimStandUpCB(CAnimBlendAssociation* pAnim, void* pData);
    CTaskSimpleStandUp(bool);
    virtual ~CTaskSimpleStandUp();
};

class CTaskComplexSitDownThenIdleThenStandUp : public CTaskComplex
{
public:
    static const int ms_iDuration;

private:
    int m_iDuration;
    bool m_sitOnStep;
    bool m_doInstantly;
    bool m_animsReferenced;

public:
    CTaskComplexSitDownThenIdleThenStandUp(const int, bool, bool);
    virtual ~CTaskComplexSitDownThenIdleThenStandUp();
    virtual CTask* Clone() const
    {
        return new CTaskComplexSitDownThenIdleThenStandUp(m_iDuration, m_sitOnStep, m_doInstantly);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_SIT_DOWN_THEN_IDLE_THEN_STAND_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CTask* CreateSubTask(const int iSubTaskType);
};

class CTaskSimpleTriggerLookAt : public CTaskSimple
{
    CEntity* m_pEntity;
    int32 m_time;
    int32 m_offsetBoneTag;
    rw::V3d m_offsetPos;
    bool m_useTorso;
    float m_speed;
    int32 m_blendTime;
    bool m_nonNullEntity;
    int8 m_priority;

public:
    CTaskSimpleTriggerLookAt(CEntity*, int32, int32, rw::V3d, bool, float, int32, int32);
    virtual ~CTaskSimpleTriggerLookAt();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_TRIGGER_LOOK_AT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleClearLookAt : public CTaskSimple
{
public:
    CTaskSimpleClearLookAt();
    virtual ~CTaskSimpleClearLookAt();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleClearLookAt();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CLEAR_LOOK_AT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSequences
{
public:
    enum
    {
        MAX_NUM_SEQUENCE_TASKS = 64,
    };
    static int ms_iActiveSequence;
    static bool ms_bIsOpened[MAX_NUM_SEQUENCE_TASKS];
    static CTaskComplexSequence ms_taskSequence[MAX_NUM_SEQUENCE_TASKS];
    static void CleanUpForShutdown();
    static void Init();
    static int32 GetAvailableSlot(bool bSequenceForMission);
};

class CTaskComplexUseSequence : public CTaskComplex
{
    int m_id;
    int m_iProgress1;
    int m_iProgress2;
    int m_iRepeatProgress;

public:
    CTaskComplexUseSequence(const int id);
    virtual ~CTaskComplexUseSequence();
    virtual CTask* Clone() const
    {
        CTaskComplexUseSequence* p = new CTaskComplexUseSequence(m_id);
        p->m_iProgress1 = m_iProgress1;
        p->m_iProgress2 = m_iProgress2;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_USE_SEQUENCE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    int GetProgress1() const
    {
        return m_iProgress1;
    }
    int GetProgress2() const
    {
        return m_iProgress2;
    }
    void SetProgress(const int iProgress1, const int iProgress2)
    {
        m_iProgress1 = iProgress1;
        m_iProgress2 = iProgress2;
    }
};
