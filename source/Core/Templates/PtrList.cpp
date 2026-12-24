#include "PtrList.h"

CPool<CPtrNodeSingleLink, CPtrNodeSingleLink>* CPtrNodeSingleLink::ms_pPool;
CPool<CPtrNodeDoubleLink, CPtrNodeDoubleLink>* CPtrNodeDoubleLink::ms_pPool;

void CPtrNodeSingleLink::InitPool(int32 nSize)
{
    ms_pPool = new CPool<CPtrNodeSingleLink, CPtrNodeSingleLink>(nSize, "PtrNode Single");
}

void CPtrNodeSingleLink::ShutdownPool()
{
    delete ms_pPool;
    ms_pPool = NULL;
}

void* CPtrNodeSingleLink::operator new(size_t nSize)
{
    return ms_pPool->New();
}

void CPtrNodeSingleLink::operator delete(void* pVoid)
{
    ms_pPool->Delete((CPtrNodeSingleLink*)pVoid);
}

void CPtrNodeDoubleLink::InitPool(int32 nSize)
{
    ms_pPool = new CPool<CPtrNodeDoubleLink, CPtrNodeDoubleLink>(nSize, "PtrNode Double");
}

void CPtrNodeDoubleLink::ShutdownPool()
{
    delete ms_pPool;
    ms_pPool = NULL;
}

void* CPtrNodeDoubleLink::operator new(size_t nSize)
{
    return ms_pPool->New();
}

void CPtrNodeDoubleLink::operator delete(void* pVoid)
{
    ms_pPool->Delete((CPtrNodeDoubleLink*)pVoid);
}

void CPtrListSingleLink::Flush()
{
    CPtrNodeSingleLink* pNode = (CPtrNodeSingleLink*)m_pHead;
    while (pNode)
    {
        CPtrNodeSingleLink* pOldNode = pNode;
        pNode = (CPtrNodeSingleLink*)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

void CPtrListDoubleLink::Flush()
{
    CPtrNodeDoubleLink* pNode = (CPtrNodeDoubleLink*)m_pHead;
    while (pNode)
    {
        CPtrNodeDoubleLink* pOldNode = pNode;
        pNode = (CPtrNodeDoubleLink*)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}
