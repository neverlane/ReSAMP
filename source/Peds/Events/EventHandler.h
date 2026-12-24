#pragma once

#include <stddef.h>

template <class T>
class SArray;
#include "../../Weapons/WeaponInfo.h"
#include "../Tasks/TaskTimer.h"

class CEntity;
class CEvent;
class CEventDamage;
class CPed;
class CTask;
class CTaskSimple;

class CEventHandlerHistory
{
    CTask* m_pAbortedTask;
    CEvent* m_pCurrentEventActive;
    CEvent* m_pCurrentEventPassive;
    CEvent* m_pStoredEventActive;
    CTaskTimer m_storeTimer;

public:
    CEventHandlerHistory() : m_pAbortedTask(NULL), m_pCurrentEventActive(NULL), m_pCurrentEventPassive(NULL), m_pStoredEventActive(NULL) {}
    ~CEventHandlerHistory();
    void Flush();
    CTask* GetAbortedTask() const
    {
        return m_pAbortedTask;
    }
    void RecordAbortedTask(CTask* pAbortedTask)
    {
        m_pAbortedTask = pAbortedTask;
    }
    void RecordCurrentEvent(CPed* pPed, const CEvent& rCurrentEvent);
    void ClearAllEvents();
    void ClearTempEvent();
    void ClearNonTempEvent();
    CEvent* GetCurrentEvent() const;
    void TickStoredEvent(CPed* pPed);
    bool TakesPriorityOverCurrentEvent(const CEvent& newEvent);

private:
    void StoreActiveEvent();
};

class CEventHandler
{
    CPed* m_pPed;
    CEventHandlerHistory m_history;
    CTask* m_pTaskPhysResponse;
    CTask* m_pTaskEventResponse;
    CTaskSimple* m_pTaskSecondaryAim;
    CTaskSimple* m_pTaskSecondarySay;
    CTaskSimple* m_pTaskSecondaryPartialAnim;

public:
    CEventHandler(CPed*);
    ~CEventHandler();
    int GetCurrentEventType() const;
    CEvent* GetCurrentEvent() const
    {
        return m_history.GetCurrentEvent();
    }
    void Flush();
    void FlushImmediately();
    void HandleEvents();
    static CTask* ComputeEventResponseTask(const CPed& ped, const CEvent& rEvent);
    static bool IsTemporaryEvent(const CEvent& event);
    void ResetResponse()
    {
        m_pTaskPhysResponse = NULL;
        m_pTaskEventResponse = NULL;
        m_pTaskSecondaryAim = NULL;
        m_pTaskSecondarySay = NULL;
        m_pTaskSecondaryPartialAnim = NULL;
    }
    void ResetHistory()
    {
        m_history.ClearAllEvents();
    }

private:
    void ComputeEventResponseTask(CEvent* pEvent, CTask* pAbortedTaskEventResponse);
    void ComputeVehicleCollisionResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeDamageResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest, CTask* pAbortedTaskEventResponse);
    void ComputeDeathResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeKnockOffBikeResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeScriptCommandResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeVehicleDiedResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeOnFireResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeWaterCannonResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeInWaterResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeCarUpsideDownResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void ComputeOnEscalatorResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest);
    void SetEventResponseTask(const CEvent& event) const;
};
