#include "Task.h"

#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Pools.h"
#include "TaskTypes.h"

CTask::CTask()
{
    m_pParent = NULL;
}

CTask::~CTask() {}

bool CTask::IsGoToTask(const CTask* pTask)
{
    if (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT || pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
    {
        return true;
    }

    return false;
}

void* CTask::operator new(size_t nSize)
{
    return CPools::GetTaskPool().New();
}

void CTask::operator delete(void* pVoid)
{
    CPools::GetTaskPool().Delete((CTask*)pVoid);
}

CTaskSimple::CTaskSimple() {}

CTaskSimple::~CTaskSimple() {}

CTaskComplex::CTaskComplex() : m_pSubTask(NULL) {}

CTaskComplex::~CTaskComplex()
{
    if (m_pSubTask)
        delete m_pSubTask;
    m_pSubTask = NULL;
}

void CTaskComplex::SetSubTask(CTask* pSubTask)
{
    if (m_pSubTask != pSubTask)
    {
        if (m_pSubTask)
            delete m_pSubTask;
        m_pSubTask = pSubTask;
        if (pSubTask)
            pSubTask->SetParent(this);
    }
}
