#include "EventGroup.h"

#include "../../Core/Threading/JobManager.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskTypes.h"
#include "EventTypes.h"
#include "Events.h"

CEventGroup::CEventGroup(CPed* pPed) : m_pPed(pPed), m_iNoOfEvents(0)
{
    for (int i = 0; i < MAX_NUM_EVENTS; i++)
        m_events[i] = NULL;
}

CEventGroup::~CEventGroup()
{
    Flush();
}

void CEventGroup::Flush()
{
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        CEvent* pEvent = m_events[i];
        if (pEvent)
        {
            delete pEvent;
            m_events[i] = NULL;
        }
    }
    m_iNoOfEvents = 0;
}

// Record the event for the script when it affects the ped, then store a clone if the ped will respond to it and
// there's room.
// Without a ped (the global group) the event is always stored
CEvent* CEventGroup::Add(CEvent& rEvent, const bool bForcePersistence)
{
    ASSERT_NOT_IN_JOB();
    if (m_pPed)
    {
        // sa-mp: no decision makers, so no response: only damage the ped took itself is kept
        const bool bAcceptEvent = !rEvent.HasEditableResponse() || rEvent.GetEventType() == CEventTypes::EVENT_DAMAGE;
        if (!rEvent.AffectsPed(m_pPed))
            return NULL;
        if (!bAcceptEvent)
            return NULL;
    }
    if (m_iNoOfEvents < MAX_NUM_EVENTS)
    {
        CEvent* pClone = rEvent.Clone();
        pClone->ForcePersistence(bForcePersistence);
        m_events[m_iNoOfEvents] = pClone;
        m_iNoOfEvents++;
        return pClone;
    }
    return NULL;
}

// Leaves a NULL hole in m_events (m_iNoOfEvents is unchanged); Reorganise packs the list again
void CEventGroup::Remove(CEvent* pEvent)
{
    if (pEvent == NULL)
    {
        return;
    }

    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (m_events[i] == pEvent)
        {
            m_events[i] = NULL;
            delete pEvent;
            return;
        }
    }
}

bool CEventGroup::HasEventOfType(const CEvent* pEvent) const
{
    if (!pEvent)
        return true;
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (pEvent->GetEventType() == m_events[i]->GetEventType())
            return true;
    }
    return false;
}

CEvent* CEventGroup::GetEventOfType(const int iEventType) const
{
    CEvent* p = NULL;
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (iEventType == m_events[i]->GetEventType())
        {
            p = m_events[i];
            break;
        }
    }
    return p;
}

bool CEventGroup::HasEvent(const CEvent* pEvent) const
{
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (m_events[i] == pEvent)
            return true;
    }
    return false;
}

void CEventGroup::TickEvents()
{
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        CEvent* p = m_events[i];
        p->Tick();
    }
}

void CEventGroup::Reorganise()
{
    int i;
    int iNoOfEvents = 0;
    CEvent* events[MAX_NUM_EVENTS];
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (m_events[i])
        {
            events[iNoOfEvents++] = m_events[i];
            m_events[i] = NULL;
        }
    }
    m_iNoOfEvents = iNoOfEvents;
    for (i = 0; i < m_iNoOfEvents; i++)
        m_events[i] = events[i];
}

void CEventGroup::RemoveInvalidEvents(bool bEverythingButScriptEvents)
{
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        CEvent* pEvent = m_events[i];
        if (pEvent)
        {
            if (!pEvent->IsValid(m_pPed) || (bEverythingButScriptEvents && pEvent->GetEventType() != CEventTypes::EVENT_SCRIPT_COMMAND))
            {
                delete pEvent;
                m_events[i] = NULL;
            }
        }
    }
}

// On equal priorities the later event wins, except that a script command has to be strictly higher to take over
CEvent* CEventGroup::GetHighestPriorityEvent() const
{
    CEvent* pHighestPriorityEvent = NULL;
    int iHighestPriority = -1;
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        CEvent* pEvent = m_events[i];
        const int iPriority = pEvent->GetEventPriority();
        if (pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND)
        {
            if (iPriority > iHighestPriority)
            {
                if (m_events[i]->AffectsPed(m_pPed))
                {
                    iHighestPriority = iPriority;
                    pHighestPriorityEvent = pEvent;
                }
            }
        }
        else
        {
            if (iPriority >= iHighestPriority)
            {
                if (m_events[i]->AffectsPed(m_pPed))
                {
                    iHighestPriority = iPriority;
                    pHighestPriorityEvent = pEvent;
                }
            }
        }
    }
    return pHighestPriorityEvent;
}

bool CEventGroup::HasScriptCommandOfTaskType(const int iTaskType) const
{
    bool b = false;
    int i;
    for (i = 0; i < m_iNoOfEvents; i++)
    {
        if (m_events[i] && m_events[i]->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND)
        {
            CEventScriptCommand* p = (CEventScriptCommand*)m_events[i];
            if (p->GetTask() && p->GetTask()->GetTaskType() == iTaskType)
            {
                b = true;
                break;
            }
        }
    }
    return b;
}
