#include "EntryInfoList.h"

#include "../Vehicles/HandlingMgr.h"
#include "Camera/Camera.h"
#include "EntryInfoNode.h"
#include "Pools.h"

void* CEntryInfoNode::operator new(size_t nSize)
{
    return CPools::GetEntryInfoNodePool().New();
}

void CEntryInfoNode::operator delete(void* pVoid)
{
    CPools::GetEntryInfoNodePool().Delete((CEntryInfoNode*)pVoid);
}

void CEntryInfoList::Flush()
{
    CEntryInfoNode* pNode = m_pHead;
    while (pNode)
    {
        CEntryInfoNode* pOldNode = pNode;
        pNode = pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}
