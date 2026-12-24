#pragma once

#include "../../Core/_types.h"

#include <stddef.h>

class CEvent;
class CPed;

class CTask
{
public:
    // MakeAbortable's priorities
    enum
    {
        ABORT_PRIORITY_LEISURE,
        ABORT_PRIORITY_URGENT,
        ABORT_PRIORITY_IMMEDIATE
    };

protected:
    CTask* m_pParent;

public:
    CTask();
    virtual ~CTask();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    virtual CTask* Clone() const = 0;
    void SetParent(CTask* pParent)
    {
        m_pParent = pParent;
    }
    CTask* GetParent() const
    {
        return m_pParent;
    }
    virtual CTask* GetSubTask() const = 0;
    virtual bool IsSimpleTask() const = 0;
    virtual int GetTaskType() const = 0;
    virtual void StopTimer(const CEvent* pEvent) {}
    virtual bool MakeAbortable(CPed*, const int, const CEvent*) = 0;
    static bool IsGoToTask(const CTask* pTask);
};

class CTaskSimple : public CTask
{
public:
    CTaskSimple();
    virtual ~CTaskSimple();
    virtual CTask* GetSubTask() const
    {
        return NULL;
    }
    virtual bool IsSimpleTask() const
    {
        return true;
    }
    virtual bool ProcessPed(CPed*) = 0;
    virtual bool SetPedPosition(CPed* pPed)
    {
        return false;
    }
};

class CTaskComplex : public CTask
{
protected:
    CTask* m_pSubTask;

public:
    CTaskComplex();
    virtual ~CTaskComplex();
    virtual void SetSubTask(CTask* pSubTask);
    virtual CTask* GetSubTask() const
    {
        return m_pSubTask;
    }
    virtual bool IsSimpleTask() const
    {
        return false;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    virtual CTask* CreateNextSubTask(CPed*) = 0;
    virtual CTask* CreateFirstSubTask(CPed*) = 0;
    virtual CTask* ControlSubTask(CPed*) = 0;
};
