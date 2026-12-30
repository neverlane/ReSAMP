#pragma once

#include <stddef.h>

class CEventScriptCommand;
class CPed;
class CTask;

class CPedScriptedTaskRecordData
{
public:
    // where the task is (CPedScriptedTaskRecord::Process): its event is still queued, it's the active task, it's
    // waiting in another primary slot, none (a free record), a group's task, a scripted brain's task, secondary
    enum
    {
        EVENT_STAGE,
        ACTIVE_TASK_STAGE,
        DORMANT_TASK_STAGE,
        VACANT_STAGE,
        GROUP_TASK_STAGE,
        ATTRACTOR_SCRIPT_TASK_STAGE,
        SECONDARY_TASK_STAGE,
        MAX_NUM_STAGES,
    };
    int m_iCommandType;
    const CEventScriptCommand* m_pEvent;
    const CTask* m_pTask;
    CPed* m_pPed;
    int m_iStage;
    CPedScriptedTaskRecordData();
    ~CPedScriptedTaskRecordData() {}
    bool IsVacant() const
    {
        return m_pEvent == NULL && m_pTask == NULL && m_pPed == NULL;
    }
    void Flush();
    void Set(CPed* pPed, const int iCommandType, const CEventScriptCommand* pEvent);
    void Set(CPed* pPed, const int iCommandType, const CTask* pTask);
    void AssociateWithEvent(CEventScriptCommand* p);
    void AssociateWithTask(CTask* p);
};

class CPedScriptedTaskRecord
{
public:
    CPedScriptedTaskRecord();
    enum
    {
        // more than two for every ped there can be: a server's looping animations keep theirs
        MAX_NUM_SCRIPTED_TASKS = 512
    };
    static CPedScriptedTaskRecordData ms_scriptedTasks[MAX_NUM_SCRIPTED_TASKS];
    // -1 when every place is taken: the task runs all the same, only its status can't be asked for
    static int GetVacantSlot();
    static void Process();
    static int GetStatus(const CPed* pPed, const int iCommandType);
    static int GetStatus(const CPed* pPed);
    static CPedScriptedTaskRecordData* GetRecordAssociatedWithEvent(CEventScriptCommand* p);
};
