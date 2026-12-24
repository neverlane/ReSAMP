#pragma once

#include "../_types.h"
#include "Pool.h"

#include <stddef.h>

class CPtrListDoubleLink;
class CPtrListSingleLink;
class CPtrNode;
class CPtrNodeDoubleLink;
class CPtrNodeSingleLink;

class CPtrNode
{
protected:
    friend class CPtrNodeSingleLink;
    friend class CPtrNodeDoubleLink;
    friend class CPtrListSingleLink;
    friend class CPtrListDoubleLink;
    void* m_pVoid;
    CPtrNode* m_pNext;
    CPtrNode();
    CPtrNode(void* pVoid)
    {
        m_pVoid = pVoid;
    }

public:
    void* GetPtr() const
    {
        return m_pVoid;
    }
    CPtrNode* GetNextPtr()
    {
        return m_pNext;
    }
};

class CPtrNodeSingleLink : public CPtrNode
{
protected:
    static CPool<CPtrNodeSingleLink, CPtrNodeSingleLink>* ms_pPool;

public:
    CPtrNodeSingleLink(void* pVoid) : CPtrNode(pVoid) {}
    // the nodes all come from one pool, made before the first list is used
    static void InitPool(int32 nSize);
    static void ShutdownPool();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    void Add(CPtrListSingleLink& list);
    void Remove(CPtrListSingleLink& list);
    void Remove(CPtrListSingleLink& list, CPtrNodeSingleLink* pPrev); // these three are defined after the lists
};

class CPtrNodeDoubleLink : public CPtrNode
{
protected:
    friend class CPtrListDoubleLink;
    CPtrNodeDoubleLink* m_pPrevious;
    static CPool<CPtrNodeDoubleLink, CPtrNodeDoubleLink>* ms_pPool;

public:
    CPtrNodeDoubleLink(void* pVoid) : CPtrNode(pVoid) {}
    static void InitPool(int32 nSize);
    static void ShutdownPool();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    void Add(CPtrListDoubleLink& list);
    void Remove(CPtrListDoubleLink& list); // these two are defined after the lists
};

class CPtrList
{
protected:
    friend class CPtrNodeSingleLink;
    friend class CPtrNodeDoubleLink;
    CPtrNode* m_pHead;
    CPtrList()
    {
        m_pHead = NULL;
    }

public:
    CPtrNode* GetHeadPtr()
    {
        return m_pHead;
    }
};

class CPtrListSingleLink : public CPtrList
{
public:
    ~CPtrListSingleLink()
    {
        Flush();
    }
    void Flush();
    CPtrNodeSingleLink* GetHeadPtr()
    {
        return (CPtrNodeSingleLink*)m_pHead;
    }
    CPtrNodeSingleLink* Add(void* pPtr);
    void Remove(void* pPtr); // these two are defined after the lists, ahead of the nodes' functions
};

class CPtrListDoubleLink : public CPtrList
{
public:
    ~CPtrListDoubleLink()
    {
        Flush();
    }
    void Flush();
    CPtrNodeDoubleLink* GetHeadPtr()
    {
        return (CPtrNodeDoubleLink*)m_pHead;
    }
    CPtrNodeDoubleLink* Add(void* pPtr);
    void Remove(void* pPtr); // these two are defined after the lists, ahead of the nodes' functions
};

inline CPtrNodeSingleLink* CPtrListSingleLink::Add(void* pPtr)
{
    CPtrNodeSingleLink* pNode = new CPtrNodeSingleLink(pPtr);
    pNode->Add(*this);
    return pNode;
}

inline void CPtrListSingleLink::Remove(void* pPtr)
{
    CPtrNodeSingleLink* pNode = GetHeadPtr();
    CPtrNodeSingleLink* pPrev = NULL;
    while (pNode)
    {
        if (pNode->GetPtr() == pPtr)
        {
            CPtrNodeSingleLink* pOldNode = pNode;
            pOldNode->Remove(*this, pPrev);
            delete pOldNode;
            return;
        }
        pPrev = pNode;
        pNode = (CPtrNodeSingleLink*)pNode->m_pNext;
    }
}

inline CPtrNodeDoubleLink* CPtrListDoubleLink::Add(void* pPtr)
{
    CPtrNodeDoubleLink* pNode = new CPtrNodeDoubleLink(pPtr);
    pNode->Add(*this);
    return pNode;
}

inline void CPtrListDoubleLink::Remove(void* pPtr)
{
    CPtrNodeDoubleLink* pNode = GetHeadPtr();
    while (pNode)
    {
        if (pNode->GetPtr() == pPtr)
        {
            CPtrNodeDoubleLink* pOldNode = pNode;
            pOldNode->Remove(*this);
            delete pOldNode;
            return;
        }
        pNode = (CPtrNodeDoubleLink*)pNode->m_pNext;
    }
}

inline void CPtrNodeSingleLink::Add(CPtrListSingleLink& list)
{
    m_pNext = list.m_pHead;
    list.m_pHead = this;
}

inline void CPtrNodeSingleLink::Remove(CPtrListSingleLink& list)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    else
    {
        for (CPtrNodeSingleLink* pPrev = (CPtrNodeSingleLink*)list.m_pHead; pPrev; pPrev = (CPtrNodeSingleLink*)pPrev->m_pNext)
        {
            if (pPrev->m_pNext == this)
            {
                pPrev->m_pNext = m_pNext;
                break;
            }
        }
    }
}

inline void CPtrNodeSingleLink::Remove(CPtrListSingleLink& list, CPtrNodeSingleLink* pPrev)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    else if (pPrev)
        pPrev->m_pNext = m_pNext;
}

inline void CPtrNodeDoubleLink::Add(CPtrListDoubleLink& list)
{
    m_pPrevious = NULL;
    m_pNext = list.m_pHead;
    if (list.m_pHead)
        ((CPtrNodeDoubleLink*)list.m_pHead)->m_pPrevious = this;
    list.m_pHead = this;
}

inline void CPtrNodeDoubleLink::Remove(CPtrListDoubleLink& list)
{
    if (list.m_pHead == this)
        list.m_pHead = m_pNext;
    if (m_pPrevious)
        m_pPrevious->m_pNext = m_pNext;
    if (m_pNext)
        ((CPtrNodeDoubleLink*)m_pNext)->m_pPrevious = m_pPrevious;
}
