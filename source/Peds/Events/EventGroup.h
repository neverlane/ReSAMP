#pragma once

class CEntity;
class CEvent;
class CPed;
class CVector;
class CTask;
template <class T>
class SArray;

class CEventGroup
{
public:
    enum
    {
        MAX_NUM_EVENTS = 16,
    };

protected:
    CPed* m_pPed;
    int m_iNoOfEvents;
    CEvent* m_events[MAX_NUM_EVENTS];

public:
    CEventGroup(CPed*);
    virtual ~CEventGroup();
    CEvent* Add(CEvent& rEvent, const bool bForcePersistence);
    void Remove(CEvent* pEvent);
    bool HasEventOfType(const CEvent* pEvent) const;
    CEvent* GetEventOfType(const int iEventType) const;
    bool HasEvent(const CEvent* pEvent) const;
    void TickEvents();
    void Reorganise();
    void RemoveInvalidEvents(bool bEverythingButScriptEvents);
    CEvent* GetHighestPriorityEvent() const;
    int GetNumEventsInQueue() const
    {
        return m_iNoOfEvents;
    }
    void Flush();
    int CountTasks(SArray<CTask*>&) const;
    int CountEvents() const;
    bool HasScriptCommandOfTaskType(const int iTaskType) const;
};
