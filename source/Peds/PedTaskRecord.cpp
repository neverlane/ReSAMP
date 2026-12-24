#include "PedTaskRecord.h"

#include "../Vehicles/HandlingMgr.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "Tasks/TaskBasic.h"

#include <tracy/Tracy.hpp>

CPedScriptedTaskRecordData::CPedScriptedTaskRecordData() : m_iCommandType(-1), m_pEvent(NULL), m_pTask(NULL), m_pPed(NULL), m_iStage(VACANT_STAGE) {}

CPedScriptedTaskRecordData CPedScriptedTaskRecord::ms_scriptedTasks[MAX_NUM_SCRIPTED_TASKS];

void CPedScriptedTaskRecordData::Flush()
{
    if (m_pPed)
    {
        m_pPed->CleanUpOldReference((CEntity**)&m_pPed);
    }

    m_pPed = NULL;
    m_pEvent = NULL;
    m_pTask = NULL;
    m_iStage = VACANT_STAGE;
    m_iCommandType = -1;
}

void CPedScriptedTaskRecordData::Set(CPed* pPed, const int iCommandType, const CEventScriptCommand* pEvent)
{
    Flush();

    m_pPed = pPed;
    REGISTER_REFERENCE(m_pPed, (CEntity**)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = pEvent;
    m_pTask = NULL;
    m_iStage = EVENT_STAGE;
}

void CPedScriptedTaskRecordData::Set(CPed* pPed, const int iCommandType, const CTask* pTask)
{
    Flush();

    m_pPed = pPed;
    REGISTER_REFERENCE(m_pPed, (CEntity**)&m_pPed);
    m_iCommandType = iCommandType;
    m_pEvent = NULL;
    m_pTask = pTask;
    m_iStage = ACTIVE_TASK_STAGE;
}

void CPedScriptedTaskRecordData::AssociateWithEvent(CEventScriptCommand* p)
{
    m_pEvent = p;
    m_iStage = EVENT_STAGE;
}

void CPedScriptedTaskRecordData::AssociateWithTask(CTask* p)
{
    m_pEvent = NULL;
    m_pTask = p;
    m_iStage = ACTIVE_TASK_STAGE;
}

int CPedScriptedTaskRecord::GetVacantSlot()
{
    int iVacantSlot = -1;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].IsVacant())
        {
            iVacantSlot = i;
            break;
        }
    }

    return iVacantSlot;
}

CPedScriptedTaskRecordData* CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(CEventScriptCommand* p)
{
    CPedScriptedTaskRecordData* pRecord = NULL;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        if (ms_scriptedTasks[i].m_pEvent == p)
        {
            pRecord = &ms_scriptedTasks[i];
            break;
        }
    }

    return pRecord;
}

void CPedScriptedTaskRecord::Process()
{
    ZoneScopedN("CPedScriptedTaskRecord::Process");
    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        CPedScriptedTaskRecordData& r = ms_scriptedTasks[i];

        if (r.IsVacant())
            continue;

        if (NULL == r.m_pPed)
        {
            r.Flush();
        }
        else if (r.m_pEvent)
        {
            CPedIntelligence* pPedIntelligence = r.m_pPed->GetPedIntelligence();
            r.m_iStage = CPedScriptedTaskRecordData::EVENT_STAGE;
            if (!pPedIntelligence->HasEvent((const CEvent*)r.m_pEvent))
                r.Flush();
        }
        else if (r.m_pTask)
        {
            CPedIntelligence* pPedIntelligence = r.m_pPed->GetPedIntelligence();
            if (pPedIntelligence->GetTaskActive() == r.m_pTask)
                r.m_iStage = CPedScriptedTaskRecordData::ACTIVE_TASK_STAGE;
            else if (pPedIntelligence->GetTaskEventResponse() == r.m_pTask || pPedIntelligence->GetTaskPrimary() == r.m_pTask || pPedIntelligence->GetTaskDefault() == r.m_pTask)
                r.m_iStage = CPedScriptedTaskRecordData::DORMANT_TASK_STAGE;
            else if (pPedIntelligence->HasTaskSecondary(r.m_pTask))
                r.m_iStage = CPedScriptedTaskRecordData::SECONDARY_TASK_STAGE;
            else
                r.Flush();
        }
    }
}

int CPedScriptedTaskRecord::GetStatus(const CPed* pPed, const int iCommandType)
{
    int iStatus = -1;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        const CPedScriptedTaskRecordData& r = ms_scriptedTasks[i];
        if ((iCommandType == -1 || r.m_iCommandType == iCommandType) && r.m_pPed == pPed)
        {
            iStatus = r.m_iStage;
            break;
        }
    }

    return iStatus;
}

int CPedScriptedTaskRecord::GetStatus(const CPed* pPed)
{
    bool bStatus = false;

    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_TASKS; i++)
    {
        const CPedScriptedTaskRecordData& r = ms_scriptedTasks[i];
        if (r.m_pPed == pPed)
        {
            bStatus = true;
            break;
        }
    }

    return bStatus;
}
