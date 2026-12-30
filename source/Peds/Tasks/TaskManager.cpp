#include "TaskManager.h"

#include "../../Core/Threading/JobManager.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "Task.h"

CTaskManager::CTaskManager(CPed* pPed) : m_pPed(pPed)
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        m_tasks[i] = NULL;
    }
    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        m_tasksSecondary[i] = NULL;
    }
}

CTaskManager::~CTaskManager()
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        delete m_tasks[i];
        m_tasks[i] = NULL;
    }
    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        delete m_tasksSecondary[i];
        m_tasksSecondary[i] = NULL;
    }
}

void CTaskManager::SetTask(CTask* pTask, const int iPriority, const bool bForceNewTask)
{
    ASSERT_NOT_IN_JOB();
    if (!pTask && m_tasks[iPriority])
    {
        delete m_tasks[iPriority];
        m_tasks[iPriority] = NULL;
    }
    else if (m_tasks[iPriority] != pTask)
    {
        delete m_tasks[iPriority];
        m_tasks[iPriority] = pTask;
        AddSubTasks(pTask);

        if (m_tasks[iPriority])
        {
            CTask* pSimplestTask = GetSimplestTask(m_tasks[iPriority]);
            if (!pSimplestTask->IsSimpleTask())
            {
                delete m_tasks[iPriority];
                m_tasks[iPriority] = NULL;
            }
        }
    }
}

CTask* CTaskManager::GetActiveTask() const
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        if (m_tasks[i])
        {
            return m_tasks[i];
        }
    }
    return NULL;
}

CTask* CTaskManager::GetSimplestActiveTask() const
{
    return GetSimplestTask(GetActiveTask());
}

CTask* CTaskManager::GetSimplestTask(const int iPriority) const
{
    return GetSimplestTask(m_tasks[iPriority]);
}

CTask* CTaskManager::FindActiveTaskByType(const int iTaskType) const
{
    CTask* pTaskOfType = NULL;
    CTask* pTask;
    pTask = GetActiveTask();

    while (pTask && !pTaskOfType)
    {
        if (pTask->GetTaskType() == iTaskType)
        {
            pTaskOfType = pTask;
        }
        pTask = pTask->GetSubTask();
    }

    if (pTaskOfType)
    {
        return pTaskOfType;
    }

    for (int i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        pTask = m_tasksSecondary[i];
        while (pTask && !pTaskOfType)
        {
            if (pTask->GetTaskType() == iTaskType)
            {
                pTaskOfType = pTask;
            }
            pTask = pTask->GetSubTask();
        }
    }

    return pTaskOfType;
}

CTask* CTaskManager::FindTaskByType(const int iPriority, const int iTaskType) const
{
    CTask* pTaskOfType = NULL;
    CTask* pTask;

    pTask = m_tasks[iPriority];
    while (pTask && !pTaskOfType)
    {
        if (pTask->GetTaskType() == iTaskType)
        {
            pTaskOfType = pTask;
        }
        pTask = pTask->GetSubTask();
    }

    return pTaskOfType;
}

void CTaskManager::SetTaskSecondary(CTask* pTaskSecondary, const int iType)
{
    if (m_tasksSecondary[iType] != pTaskSecondary)
    {
        delete m_tasksSecondary[iType];
        m_tasksSecondary[iType] = pTaskSecondary;
        AddSubTasks(pTaskSecondary);

        if (m_tasksSecondary[iType])
        {
            CTask* pSimplestTask = GetSimplestTask(m_tasksSecondary[iType]);
            if (!pSimplestTask->IsSimpleTask())
            {
                delete m_tasksSecondary[iType];
                m_tasksSecondary[iType] = NULL;
            }
        }
    }
}

CTask* CTaskManager::GetTaskSecondary(const int iType) const
{
    return m_tasksSecondary[iType];
}

bool CTaskManager::HasTaskSecondary(const CTask* pTaskSecondary) const
{
    bool b = false;
    int i;
    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        if (pTaskSecondary == m_tasksSecondary[i])
        {
            b = true;
            break;
        }
    }
    return b;
}

void CTaskManager::ClearTaskEventResponse()
{
    if (m_tasks[TASK_PRIORITY_EVENT_RESPONSE_TEMP])
    {
        SetTask(NULL, TASK_PRIORITY_EVENT_RESPONSE_TEMP, false);
    }
    else if (m_tasks[TASK_PRIORITY_EVENT_RESPONSE_NONTEMP])
    {
        SetTask(NULL, TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, false);
    }
}

void CTaskManager::AddSubTasks(CTask* pTask)
{
    while (pTask && !pTask->IsSimpleTask())
    {
        CTaskComplex* pComplexTask = (CTaskComplex*)pTask;
        CTask* pSubTask = pComplexTask->CreateFirstSubTask(m_pPed);
        if (pSubTask)
        {
            pComplexTask->SetSubTask(pSubTask);
        }
        else
        {
            SetNextSubTask(pComplexTask->GetParent());
        }
        pTask = pSubTask;
    }
}

void CTaskManager::ManageTasks()
{
    int i;
    CTask* pSimplestTask;
    int iPriority = -1;

    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        if (m_tasks[i])
        {
            iPriority = i;
            break;
        }
    }

    if (iPriority > -1)
    {
        pSimplestTask = GetSimplestTask(m_tasks[iPriority]);
        if (!pSimplestTask->IsSimpleTask())
        {
            delete m_tasks[iPriority];
            m_tasks[iPriority] = NULL;
            return;
        }

        int iAttempts = 0;
        bool bFoundSimpleTaskThatIsntFinished = false;
        while (!bFoundSimpleTaskThatIsntFinished)
        {
            iAttempts++;
            if (iAttempts > TASKMANAGER_MAX_SIMPLEST_TASK_TRIES)
            {
                bFoundSimpleTaskThatIsntFinished = true;
            }

            ParentsControlChildren(m_tasks[iPriority]);

            pSimplestTask = GetSimplestTask(m_tasks[iPriority]);
            if (!pSimplestTask->IsSimpleTask())
            {
                SetNextSubTask(pSimplestTask->GetParent());
                pSimplestTask = GetSimplestTask(m_tasks[iPriority]);
                if (!pSimplestTask->IsSimpleTask())
                {
                    delete m_tasks[iPriority];
                    m_tasks[iPriority] = NULL;
                    break;
                }
            }

            pSimplestTask = GetSimplestTask(m_tasks[iPriority]);
            if (((CTaskSimple*)pSimplestTask)->ProcessPed(m_pPed))
            {
                SetNextSubTask(pSimplestTask->GetParent());
                if (!m_tasks[iPriority]->GetSubTask())
                {
                    delete m_tasks[iPriority];
                    m_tasks[iPriority] = NULL;
                    break;
                }
            }
            else
            {
                bFoundSimpleTaskThatIsntFinished = true;
            }
        }
    }

    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        CTask* pTaskSecondary = m_tasksSecondary[i];
        if (pTaskSecondary)
        {
            bool bFoundSimpleTaskThatIsntFinished = false;
            while (!bFoundSimpleTaskThatIsntFinished)
            {
                ParentsControlChildren(pTaskSecondary);

                pSimplestTask = GetSimplestTask(pTaskSecondary);
                if (!pSimplestTask->IsSimpleTask())
                {
                    delete pTaskSecondary;
                    m_tasksSecondary[i] = NULL;
                    bFoundSimpleTaskThatIsntFinished = true;
                }
                else
                {
                    pSimplestTask = GetSimplestTask(pTaskSecondary);
                    if (((CTaskSimple*)pSimplestTask)->ProcessPed(m_pPed))
                    {
                        SetNextSubTask(pSimplestTask->GetParent());
                        if (!pTaskSecondary->GetSubTask())
                        {
                            delete pTaskSecondary;
                            m_tasksSecondary[i] = NULL;
                            bFoundSimpleTaskThatIsntFinished = true;
                        }
                    }
                    else
                    {
                        bFoundSimpleTaskThatIsntFinished = true;
                    }
                }
            }
        }
    }
}

void CTaskManager::Flush()
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        delete m_tasks[i];
        m_tasks[i] = NULL;
    }
    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        delete m_tasksSecondary[i];
        m_tasksSecondary[i] = NULL;
    }
}

void CTaskManager::FlushImmediately()
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        if (m_tasks[i])
        {
            if (m_tasks[i]->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_IMMEDIATE, NULL))
            {
                delete m_tasks[i];
                m_tasks[i] = NULL;
            }
        }
    }
    for (i = 0; i < TASK_SECONDARY_MAX; i++)
    {
        if (m_tasksSecondary[i])
        {
            if (m_tasksSecondary[i]->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_IMMEDIATE, NULL))
            {
                delete m_tasksSecondary[i];
                m_tasksSecondary[i] = NULL;
            }
        }
    }
}

void CTaskManager::SetNextSubTask(CTask* pTask)
{
    if (pTask == NULL)
        return;

    CTaskComplex* pComplexTask = (CTaskComplex*)pTask;
    CTask* pSubTask = pComplexTask->CreateNextSubTask(m_pPed);

    if (pSubTask)
    {
        pComplexTask->SetSubTask(pSubTask);
        AddSubTasks(pSubTask);
    }
    else
    {
        pComplexTask->SetSubTask(NULL);
        SetNextSubTask(pComplexTask->GetParent());
    }
}

CTask* CTaskManager::GetSimplestTask(CTask* pTask)
{
    CTask* pSimplestTask = NULL;
    while (pTask)
    {
        pSimplestTask = pTask;
        pTask = pTask->GetSubTask();
    }
    return pSimplestTask;
}

void CTaskManager::ParentsControlChildren(CTask* pTask)
{
    if (pTask == NULL)
        return;

    if (pTask->IsSimpleTask())
        return;

    CTaskComplex* pComplexTask = (CTaskComplex*)pTask;
    CTask* pOldSubTask = pComplexTask->GetSubTask();
    CTask* pNewSubTask = pComplexTask->ControlSubTask(m_pPed);

    if (pOldSubTask != pNewSubTask)
    {
        pOldSubTask->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, NULL);
        pComplexTask->SetSubTask(pNewSubTask);
        AddSubTasks(pNewSubTask);
    }
    else
    {
        ParentsControlChildren(pComplexTask->GetSubTask());
    }
}

void CTaskManager::StopTimers(const CEvent* pEvent)
{
    int i;
    for (i = 0; i < TASK_PRIORITY_MAX; i++)
    {
        CTask* pTask = m_tasks[i];
        if (pTask)
        {
            pTask->StopTimer(pEvent);
        }
    }
}
