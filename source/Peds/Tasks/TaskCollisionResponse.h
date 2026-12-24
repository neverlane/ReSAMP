#pragma once

#include "../../Core/Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

#define WALK_ROUND_NUM_BOX_SIDES 4

class CAnimBlendAssociation;
class CEntity;
class CEvent;
class CPed;
class CPointRoute;
class CTask;
class CVector;
class CVehicle;

// a car hitting a ped: the damage normal's z under which a hit from above hurts, and ms_fMinVertDamageImpulse's value
#define HIT_PED_VERT_DAMAGE_NORMAL_Z 0.8f // compared negated
#define HIT_PED_MIN_VERT_DAMAGE_IMPULSE 3.0f

// CTaskSimpleKillPedWithCar::ProcessPed's push directions (left and right as the hit sides), the car's fractions and
// heights that pick them, the pad jolt's frequencies, the bonnet's speeds and the push back on the car (scaled by its
// mass over a reference mass)
#define KILL_PED_WITH_CAR_PUSH_LEFT 1
#define KILL_PED_WITH_CAR_PUSH_RIGHT 3
#define KILL_PED_WITH_CAR_PUSH_UP 4    // knocked up into the air, hit in the midsection
#define KILL_PED_WITH_CAR_PUSH_UNDER 5 // run over, hit in the head
#define KILL_PED_WITH_CAR_SIDE_WIDTH_FRACTION 0.99f
#define KILL_PED_WITH_CAR_RUN_OVER_LENGTH_FRACTION 0.85f
#define KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION 0.9f
#define KILL_PED_WITH_CAR_KNOCK_UP_MIN_HEIGHT 0.1f
#define KILL_PED_WITH_CAR_NOSE_DOWN_Z 0.2f // compared negated
#define KILL_PED_WITH_CAR_NOSE_UP_Z 0.1f
#define KILL_PED_JOLT_MAX_FREQUENCY 250.0f
#define KILL_PED_JOLT_MIN_FREQUENCY 80.0f
#define KILL_PED_JOLT_LENGTH_FREQUENCY 40000 // the jolt's length times its frequency
#define BONNET_SIDE_SPEED 0.1f
#define BONNET_UP_SPEED 0.5f
#define BONNET_TURN_FORCE 10.0f
#define PED_WITH_CAR_FORCE_MASS 1400.0f
#define KILL_PED_WITH_CAR_PUSH_BACK_FORCE 100.0f // applied negated
#define HURT_PED_WITH_CAR_PUSH_BACK_FORCE 60.0f  // applied negated
#define HURT_PED_WITH_CAR_SPEED_FRACTION 0.75f

class CTaskSimpleHitHead : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleHitHead();
    virtual ~CTaskSimpleHitHead();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleHitHead();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_HIT_HEAD;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimHitHeadCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(CPed* pPed);
};

class CTaskSimpleEvasiveStep : public CTaskSimple
{
    // CTaskComplexEvasiveStep creates it through its private constructor
    friend class CTaskComplexEvasiveStep;

    CEntity* m_pTargetEntity;
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    virtual ~CTaskSimpleEvasiveStep();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleEvasiveStep(m_pTargetEntity);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_EVASIVE_STEP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimEvasiveStepCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    CTaskSimpleEvasiveStep(CEntity*);
    void StartAnim(CPed* pPed);
};

class CTaskComplexEvasiveStep : public CTaskComplex
{
    CVector m_vMoveDir;
    CEntity* m_pTargetEntity;

public:
    CTaskComplexEvasiveStep(CEntity*, const CVector&);
    virtual ~CTaskComplexEvasiveStep();
    virtual CTask* Clone() const
    {
        return new CTaskComplexEvasiveStep(m_pTargetEntity, m_vMoveDir);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_EVASIVE_STEP;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexHitPedWithCar : public CTaskComplex
{
public:
    static const float ms_iDownTime;
    static const float ms_fMinDamageImpulse;
    static const float ms_fMinDieImpulse;
    static const float ms_fMinPlayerDamageImpulse;
    static const float ms_fMinPlayerDieImpulse;

private:
    CVehicle* m_pVehicle;
    float m_fImpulseMagnitude;
    int m_iPedHitSide;
    int m_iDownTime;
    CVector m_vMoveDir;

public:
    CTaskComplexHitPedWithCar(CVehicle*, const float);
    virtual ~CTaskComplexHitPedWithCar();
    virtual CTask* Clone() const
    {
        return new CTaskComplexHitPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CVehicle* GetVehicle() const
    {
        return m_pVehicle;
    }
    static CVector ComputeEvasiveStepMoveDir(const CPed& ped, CVehicle* pVehicle);

private:
    CTask* CreateSubTask(const int iSubTaskType);
    bool HitKillsPed(CPed* pPed) const;
    bool HitHurtsPed(CPed* pPed) const;
};

class CTaskSimpleKillPedWithCar : public CTaskSimple
{
    // CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;

private:
    CVehicle* m_pVehicle;
    float m_fImpulseMagnitude;

public:
    virtual ~CTaskSimpleKillPedWithCar();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);

private:
    CTaskSimpleKillPedWithCar(CVehicle*, const float);
    void SetPlayerPadJolt() const;
    void DamageCarBonnet(const CPed* pPed) const;
};

class CTaskSimpleHurtPedWithCar : public CTaskSimple
{
    // CTaskComplexHitPedWithCar creates it through its private constructor
    friend class CTaskComplexHitPedWithCar;

public:
    static const float ms_fDamage;

private:
    CVehicle* m_pVehicle;
    float m_fImpulseMagnitude;
    bool m_bWillKillPed;

public:
    virtual ~CTaskSimpleHurtPedWithCar();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
    bool WillKillPed() const
    {
        return m_bWillKillPed;
    }

private:
    CTaskSimpleHurtPedWithCar(CVehicle*, const float);
};

class CTaskSimpleEvasiveDive : public CTaskSimple
{
    friend class CTaskComplexEvasiveDiveAndGetUp;

    CVehicle* m_pTargetVehicle;
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    virtual ~CTaskSimpleEvasiveDive();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleEvasiveDive(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimEvasiveDiveCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    CTaskSimpleEvasiveDive(CVehicle*);
    void StartAnim(CPed* pPed);
};

class CTaskComplexEvasiveDiveAndGetUp : public CTaskComplex
{
protected:
    CVehicle* m_pTargetVehicle;
    int m_iUnconsciousTime;
    CVector m_vDiveDir;
    bool m_bAchieveHeadingFirst;

public:
    CTaskComplexEvasiveDiveAndGetUp(CVehicle*, const int, const CVector&, bool);
    virtual ~CTaskComplexEvasiveDiveAndGetUp();
    virtual CTask* Clone() const
    {
        return new CTaskComplexEvasiveDiveAndGetUp(m_pTargetVehicle, m_iUnconsciousTime, m_vDiveDir, m_bAchieveHeadingFirst);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_EVASIVE_DIVE_AND_GET_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    friend class CTaskComplexDiveFromAttachedEntityAndGetUp;
    CTask* CreateSubTask(const int iSubTaskType) const;
    float ComputeTargetHeading() const;
};

class CTaskComplexDiveFromAttachedEntityAndGetUp : public CTaskComplexEvasiveDiveAndGetUp
{
public:
    CTaskComplexDiveFromAttachedEntityAndGetUp(const int iUnconsciousTime) : CTaskComplexEvasiveDiveAndGetUp(NULL, iUnconsciousTime, CVector(0.0f, 0.0f, 0.0f), true) {}
    virtual ~CTaskComplexDiveFromAttachedEntityAndGetUp() {}
    virtual CTask* Clone() const
    {
        return new CTaskComplexDiveFromAttachedEntityAndGetUp(m_iUnconsciousTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};
