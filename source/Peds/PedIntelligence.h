#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "Events/EventGroup.h"
#include "Events/EventHandler.h"
#include "Tasks/TaskManager.h"
#include "Tasks/TaskTimer.h"
#include "Tasks/TaskTypes.h"

#include <stddef.h>

class C2dEffect;
class CEntity;
class CObject;
class CPed;
class CPtrList;
class CTaskSimpleSwim;
class CVector;
class CVehicle;

class CEntityScanner
{
    friend class CPedIntelligence;

public:
    // ScanForEntitiesInRange's iScanType: which sector list it scans
    enum
    {
        VEHICLE_SCAN,
        PED_SCAN,
        OBJECT_SCAN,
    };
    enum
    {
        MAX_NUM_ENTITIES = 16
    };
    static const int ms_iScanPeriod;

protected:
    CTickCounter m_timer;
    CEntity* m_entities[MAX_NUM_ENTITIES];
    CEntity* m_pClosestEntity;

public:
    CEntityScanner();
    ~CEntityScanner();
    CEntity** GetEntitiesInRange()
    {
        return m_entities;
    }
    CTickCounter* GetTimer()
    {
        return &m_timer;
    }

protected:
    virtual void ScanForEntitiesInRange(const int iScanType, const CPed& ped);
    CEntity* GetClosestEntity() const
    {
        return m_pClosestEntity;
    }

public:
    void Clear();
};

class CVehicleScanner : public CEntityScanner
{
public:
    CVehicleScanner() {}
    ~CVehicleScanner() {}
    void ScanForVehiclesInRange(const CPed& ped);
    CVehicle* GetClosestVehicleInRange() const;
};

class CPedScanner : public CEntityScanner
{
public:
    CPedScanner() {}
    ~CPedScanner() {}
    void ScanForPedsInRange(const CPed& ped);
    CPed* GetClosestPedInRange() const;
};

class CObjectScanner : public CEntityScanner
{
public:
    CObjectScanner() {}
    ~CObjectScanner() {}
};

class CVehicleThreats
{
public:
    CVehicleThreats();
    ~CVehicleThreats() {}
    bool IsThreat(const CVehicle&) const
    {
        return false;
    }
};

class CVehicleThreatScanner
{
public:
    CVehicleThreatScanner();
    ~CVehicleThreatScanner() {}
};

class CEventScanner
{
    friend class CPedIntelligence;

private:
    int32 m_startTime;

public:
    CEventScanner();
    ~CEventScanner();
    void ScanForEvents(CPed& ped);
    static uint32 m_sDeadPedWalkingTimer;
};

class CPedStuckChecker
{
    CVector m_vecPreviousPos;
    uint16 m_nStuckCounter;
    uint16 m_nStuck;

public:
    CPedStuckChecker();
    bool TestPedStuck(CPed* pPed, CEventGroup* pEventGroup);
    uint16 IsPedStuck()
    {
        return m_nStuck;
    }
    void ClearPedStuck()
    {
        m_nStuckCounter = 0;
        m_nStuck = 0;
    }
    // m_nStuck's values
    enum
    {
        PED_NOT_STUCK,
        PED_STUCK_STAND_FOR_JUMP,
        PED_STUCK_JUMP_FALLOFF_SIDE,
    };
};

class CCollisionEventScanner
{
public:
    bool m_bAlreadyHitByCar;
    static const float ms_fMinVelToDamagePedSqr;
    static const float ms_fTrailerMinVelToDamagePedSqr;
    CCollisionEventScanner()
    {
        m_bAlreadyHitByCar = false;
    }
    ~CCollisionEventScanner() {}
    void SetHitByCar()
    {
        m_bAlreadyHitByCar = true;
    }
    void ScanForCollisionEvents(CPed& ped, CEventGroup* pEventGroup);
};

class CPedIntelligence
{
    friend class CRunningScript;
    CPed* m_pPed;
    CTaskManager m_taskManager;
    CEventHandler m_eventHandler;
    CEventGroup m_eventGroup;
    float m_fHearingRange;
    float m_fSeeingRange;
    int8 m_iNextEventResponseSequence;
    CVehicleScanner m_vehicleScanner;
    CPedScanner m_pedScanner;
    CEventScanner m_eventScanner;
    CCollisionEventScanner m_collisionEventScanner;
    CPedStuckChecker m_stuckChecker;
    int m_iStaticCounter;
    uint32 m_iNumFramesWithoutCollision;
    CVector m_vPedPositionAtFirstCollision;

public:
    static int ms_iDesiredMoveState;
    CPedIntelligence(CPed* pPed);
    ~CPedIntelligence();
    static void* operator new(size_t nSize);
    static void* operator new(size_t nSize, int32 index);
    static void operator delete(void* pVoid);
    static void operator delete(void* pVoid, int32 index);
    void ProcessFirst();
    static const int ms_iStaticCounterStuckCount;
    static const float ms_fSenseRange;
    static const float ms_fSenseRangeOfMissionPeds;
    int GetCurrentEventType() const
    {
        return m_eventHandler.GetCurrentEventType();
    }
    CEvent* GetCurrentEvent() const
    {
        return m_eventHandler.GetCurrentEvent();
    }
    int GetNumEventsInQueue() const
    {
        return m_eventGroup.GetNumEventsInQueue();
    }
    int GetStaticCounter() const
    {
        return m_iStaticCounter;
    }
    CEventScanner* GetEventScanner()
    {
        return &m_eventScanner;
    }
    float GetSenseRange() const
    {
        return MAX(m_fHearingRange, m_fSeeingRange);
    }
    void FlushIntelligence();
    class CEntity** GetNearbyPeds()
    {
        return m_pedScanner.GetEntitiesInRange();
    }
    void AddTaskPrimary(CTask* pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, TASK_PRIORITY_PRIMARY, bForce);
    }
    CTask* GetTaskSecondaryFacialComplex() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_FACIAL_COMPLEX);
    }
    class CEntity** GetNearbyVehicles()
    {
        return m_vehicleScanner.GetEntitiesInRange();
    }
    int GetMaxNumVehiclesInRange() const
    {
        return CEntityScanner::MAX_NUM_ENTITIES;
    }
    CTaskManager& GetTaskManager()
    {
        return m_taskManager;
    }
    void AddTaskDefault(CTask* pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, TASK_PRIORITY_DEFAULT, bForce);
    }
    void AddTaskSecondarySay(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_SAY);
    }
    void AddTaskSecondaryAttack(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_ATTACK);
    }
    void AddTaskSecondaryFacialComplex(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_FACIAL_COMPLEX);
    }
    void AddTaskSecondaryPartialAnim(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_PARTIAL_ANIM);
    }
    void AddTaskSecondaryIK(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_IK);
    }
    void AddTaskSecondary(CTask* pTask, const int iType)
    {
        m_taskManager.SetTaskSecondary(pTask, iType);
    }
    int GetNextEventResponseSequence() const
    {
        return m_iNextEventResponseSequence;
    }
    void StopTimers(const CEvent* pEvent)
    {
        m_taskManager.StopTimers(pEvent);
    }
    CTask* GetTaskPhysResponse() const
    {
        return m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
    }
    CTask* GetTaskEventResponse() const
    {
        CTask* p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask* GetTempTaskEventResponse() const
    {
        return m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP);
    }
    CTask* GetNonTempTaskEventResponse() const
    {
        CTask* p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask* GetTaskPrimary() const
    {
        return m_taskManager.GetTask(TASK_PRIORITY_PRIMARY);
    }
    CTask* GetTaskDefault() const
    {
        return m_taskManager.GetTask(TASK_PRIORITY_DEFAULT);
    }
    CTask* GetTaskSecondaryDuck() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK);
    }
    CTask* GetTaskSecondarySay() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_SAY);
    }
    void ClearTaskEventResponse()
    {
        m_taskManager.ClearTaskEventResponse();
    }
    CTask* GetTaskSecondaryAttack() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    }
    uint16 IsPedStuckInAir()
    {
        return m_stuckChecker.IsPedStuck();
    }
    CTask* GetTaskSecondaryPartialAnim() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM);
    }
    CTask* GetTaskSecondaryIK() const
    {
        return m_taskManager.GetTaskSecondary(TASK_SECONDARY_IK);
    }
    CTask* GetTaskSecondary(const int iType) const
    {
        return m_taskManager.GetTaskSecondary(iType);
    }
    CTask* GetTaskActive() const
    {
        return m_taskManager.GetActiveTask();
    }
    CTask* GetTaskActiveSimplest() const
    {
        return m_taskManager.GetSimplestActiveTask();
    }
    bool HasTaskSecondary(const CTask* pTask) const
    {
        return m_taskManager.HasTaskSecondary(pTask);
    }
    void ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask);
    void FlushImmediately(const bool bRestartDefaultTasks);
    // what a ped does on foot when it has nothing else to do
    void RestartDefaultTask();
    CEvent* AddEvent(CEvent& rEvent, const bool bForcePersistence)
    {
        return m_eventGroup.Add(rEvent, bForcePersistence);
    }
    void RemoveEvent(CEvent* pEvent)
    {
        m_eventGroup.Remove(pEvent);
    }
    CEvent* GetEventOfType(const int iEventType) const
    {
        return m_eventGroup.GetEventOfType(iEventType);
    }
    bool HasEvent(const CEvent* pEvent) const
    {
        return m_eventGroup.HasEvent(pEvent);
    }
    void TickEvents()
    {
        m_eventGroup.TickEvents();
    }
    void RemoveInvalidEvents(bool bEverythingButScriptEvents)
    {
        m_eventGroup.RemoveInvalidEvents(bEverythingButScriptEvents);
    }
    void ReorganiseEvents()
    {
        m_eventGroup.Reorganise();
    }
    CEvent* GetHighestPriorityEvent() const
    {
        return m_eventGroup.GetHighestPriorityEvent();
    }
    bool IsFriendlyWith(const CPed& otherPed) const;
    CPed* GetClosestPedInRange() const
    {
        return m_pedScanner.GetClosestPedInRange();
    }
    CVehicle* GetClosestVehicleInRange() const
    {
        return m_vehicleScanner.GetClosestVehicleInRange();
    }
    void Process();
    void ProcessAfterPreRender();
    void ClearPedStuckInAir()
    {
        m_stuckChecker.ClearPedStuck();
    }
    class CTaskSimpleFight* GetTaskFighting() const;
    void AddTaskSecondaryDuck(CTask* pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_DUCK);
    }
    CTask* FindTaskEventResponseByType(const int iType) const
    {
        CTask* p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_TEMP, iType);
        if (!p)
            p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, iType);
        return p;
    }
    CTask* FindTaskPrimaryByType(const int iType) const
    {
        return m_taskManager.FindTaskByType(TASK_PRIORITY_PRIMARY, iType);
    }
    CTask* FindTaskDefaultByType(const int iType) const
    {
        return m_taskManager.FindTaskByType(TASK_PRIORITY_DEFAULT, iType);
    }
    CTask* FindTaskByType(const int iType) const;
    int GetMoveStateFromGoToTask() const;
    class CTaskSimpleUseGun* GetTaskUseGun() const;
    CTask* FindTaskActiveByType(const int iType) const
    {
        return m_taskManager.FindActiveTaskByType(iType);
    }
    CTaskSimpleSwim* GetTaskSwim() const;
    void SetTaskDuckSecondary(uint16 nTime);
    class CTaskSimpleHoldEntity* GetTaskHold(const bool bOnlyReturnSecondaryTask) const;
    class CTaskSimpleJetPack* GetTaskJetPack() const;
    class CTaskSimpleInAir* GetTaskInAir() const;
    class CTaskSimpleClimb* GetTaskClimb() const;
    void AddTaskPhysResponse(CTask* pTask, const bool bForce);
    void AddTaskEventResponseTemp(CTask* pTask, const bool bForce);
    void AddTaskEventResponseNonTemp(CTask* pTask, const bool bForce);
    void AddTaskPrimaryMaybeInGroup(CTask* pTask, const bool bAcceptWhenDead);
    int GetMaxNumPedsInRange() const
    {
        return CEntityScanner::MAX_NUM_ENTITIES;
    }
    CCollisionEventScanner* GetCollisionScanner()
    {
        return &m_collisionEventScanner;
    }
    void SetHearingRange(const float fRange);
    void SetSeeingRange(const float fRange);
    class CTaskSimpleThrowProjectile* GetTaskThrow() const;
    bool GetUsingParachute() const;
    void ClearTaskDuckSecondary();
    class CTaskSimpleDuck* GetTaskDuck(bool bSecondaryVersionOnly) const;
    static bool AreFriends(const CPed& ped1, const CPed& ped2);
    void ProcessAfterProcCol();
    bool TestForStealthKill(CPed* pTargetPed, bool bAboutToDoKill);

private:
    static const uint32 ms_iNumCollisionFramesTolerance;
    static const float ms_iStaticCountColPosToleranceSqr;
    void ProcessStaticCounter();

public:
    bool HasEventOfType(const CEvent* pEvent) const
    {
        return m_eventGroup.HasEventOfType(pEvent);
    }
};
