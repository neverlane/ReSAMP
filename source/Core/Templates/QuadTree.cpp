#include "QuadTree.h"

CPool<CQuadTreeNode, CQuadTreeNode>* CQuadTreeNode::ms_pQuadTreeNodePool;

void CQuadTreeNode::InitPool()
{
    if (ms_pQuadTreeNodePool == NULL)
        ms_pQuadTreeNodePool = new CPool<CQuadTreeNode, CQuadTreeNode>(NUM_QUADTREE_NODES, "QuadTreeNodes");
}

void* CQuadTreeNode::operator new(size_t nSize)
{
    return ms_pQuadTreeNodePool->New();
}

void CQuadTreeNode::operator delete(void* pVoid)
{
    ms_pQuadTreeNodePool->Delete((CQuadTreeNode*)pVoid);
}

CQuadTreeNode::CQuadTreeNode(const CRect& bb, int32 Depth) : m_rect(bb), m_Depth(Depth)
{
    for (int32 i = 0; i < NUM_CHILDREN; i++)
        mp_Children[i] = NULL;
}

CQuadTreeNode::~CQuadTreeNode()
{
    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i])
            delete mp_Children[i];
    }
}

void CQuadTreeNode::GetAllMatching(const CRect& bb, CPtrListSingleLink& Matches)
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        Matches.Add(p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i] && InSector(bb, i))
            mp_Children[i]->GetAllMatching(bb, Matches);
    }
}

void CQuadTreeNode::GetAllMatching(const CVector2D& position, CPtrListSingleLink& matches)
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        matches.Add(p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    int32 ChildIndex = FindSector(position);
    if (ChildIndex != -1 && mp_Children[ChildIndex])
        mp_Children[ChildIndex]->GetAllMatching(position, matches);
}

void CQuadTreeNode::ForAllMatching(const CRect& bb, void (*fn)(const CRect&, void*))
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        fn(bb, p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i] && InSector(bb, i))
            mp_Children[i]->ForAllMatching(bb, fn);
    }
}

void CQuadTreeNode::ForAllMatching(const CVector2D& posn, void (*fn)(const CVector2D&, void*))
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();

    while (p_LinkNode)
    {
        fn(posn, p_LinkNode->GetPtr());
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    int32 ChildIndex = FindSector(posn);
    if (ChildIndex != -1 && mp_Children[ChildIndex])
        mp_Children[ChildIndex]->ForAllMatching(posn, fn);
}

int32 CQuadTreeNode::FindSector(const CRect& bb)
{
    float centreX = (m_rect.left + m_rect.right) * 0.5f;
    float centreY = (m_rect.bottom + m_rect.top) * 0.5f;
    bool bTop;

    if (m_Depth == 0)
        return -1;

    if (bb.top < centreY)
        bTop = false;
    else if (bb.bottom > centreY)
        bTop = true;
    else
        return -1;

    if (bb.right < centreX)
    {
        if (bTop)
        {
            return TOP_LEFT;
        }
        else
        {
            return BOTTOM_LEFT;
        }
    }
    else if (bb.left > centreX)
    {
        if (bTop)
        {
            return TOP_RIGHT;
        }
        else
        {
            return BOTTOM_RIGHT;
        }
    }
    else
        return -1;
}

int32 CQuadTreeNode::FindSector(const CVector2D& Position)
{
    float centreX = (m_rect.left + m_rect.right) * 0.5f;
    float centreY = (m_rect.bottom + m_rect.top) * 0.5f;
    bool bTop;
    int32 ChildIndex = -1;

    if (m_Depth == 0)
        return ChildIndex;

    if (Position.y < centreY)
        bTop = false;
    else
        bTop = true;

    if (Position.x < centreX)
    {
        if (bTop)
        {
            return TOP_LEFT;
        }
        else
        {
            return BOTTOM_LEFT;
        }
    }
    else
    {
        if (bTop)
        {
            return TOP_RIGHT;
        }
        else
        {
            return BOTTOM_RIGHT;
        }
    }
}

bool CQuadTreeNode::InSector(const CRect& bb, int32 sectorIndex)
{
    CRect newBB = m_rect;

    if (m_Depth == 0)
        return false;

    switch (sectorIndex)
    {
        case TOP_LEFT:
            newBB.right = (newBB.right + newBB.left) * 0.5f;
            newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
            break;
        case TOP_RIGHT:
            newBB.left = (newBB.right + newBB.left) * 0.5f;
            newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
            break;
        case BOTTOM_LEFT:
            newBB.right = (newBB.right + newBB.left) * 0.5f;
            newBB.top = (newBB.top + newBB.bottom) * 0.5f;
            break;
        case BOTTOM_RIGHT:
            newBB.left = (newBB.right + newBB.left) * 0.5f;
            newBB.top = (newBB.top + newBB.bottom) * 0.5f;
            break;
    }

    if (newBB.DoesIntersect(bb))
        return true;

    return false;
}

void CQuadTreeNode::AddItem(void* p_vData, const CRect& bb)
{
    if (m_Depth == 0)
    {
        m_DataItems.Add(p_vData);
    }
    else
    {
        for (int32 i = 0; i < NUM_CHILDREN; i++)
        {
            if (InSector(bb, i))
            {
                if (!mp_Children[i])
                {
                    CRect newBB = m_rect;
                    switch (i)
                    {
                        case TOP_LEFT:
                            newBB.right = (newBB.right + newBB.left) * 0.5f;
                            newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
                            break;
                        case TOP_RIGHT:
                            newBB.left = (newBB.right + newBB.left) * 0.5f;
                            newBB.bottom = (newBB.top + newBB.bottom) * 0.5f;
                            break;
                        case BOTTOM_LEFT:
                            newBB.right = (newBB.right + newBB.left) * 0.5f;
                            newBB.top = (newBB.top + newBB.bottom) * 0.5f;
                            break;
                        case BOTTOM_RIGHT:
                            newBB.left = (newBB.right + newBB.left) * 0.5f;
                            newBB.top = (newBB.top + newBB.bottom) * 0.5f;
                            break;
                    }
                    mp_Children[i] = new CQuadTreeNode(newBB, m_Depth - 1);
                }
                mp_Children[i]->AddItem(p_vData, bb);
            }
        }
    }
}

void CQuadTreeNode::DeleteItem(void* p_vData)
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();
    bool bFound = false;

    while (p_LinkNode)
    {
        if (p_LinkNode->GetPtr() == p_vData)
        {
            bFound = true;
            break;
        }
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    if (bFound)
        m_DataItems.Remove(p_vData);

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (mp_Children[i])
            mp_Children[i]->DeleteItem(p_vData);
    }
}

void CQuadTreeNode::DeleteItem(void* p_vData, const CRect& bb)
{
    CPtrNode* p_LinkNode = m_DataItems.GetHeadPtr();
    bool bFound = false;

    while (p_LinkNode)
    {
        if (p_LinkNode->GetPtr() == p_vData)
        {
            bFound = true;
            break;
        }
        p_LinkNode = p_LinkNode->GetNextPtr();
    }

    if (bFound)
        m_DataItems.Remove(p_vData);

    for (int32 i = 0; i < NUM_CHILDREN; i++)
    {
        if (InSector(bb, i))
            mp_Children[i]->DeleteItem(p_vData, bb);
    }
}
