#pragma once

#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../_types.h"
#include "Pool.h"
#include "PtrList.h"

#include <stddef.h>

#define NUM_QUADTREE_NODES 400 // the node pool's size

class CQuadTreeNode
{
public:
    // the children's indices and count
    enum
    {
        TOP_LEFT,
        TOP_RIGHT,
        BOTTOM_LEFT,
        BOTTOM_RIGHT,
        NUM_CHILDREN,
    };

    CRect m_rect;
    CPtrListSingleLink m_DataItems;
    CQuadTreeNode* mp_Children[NUM_CHILDREN];
    int32 m_Depth;

protected:
    static CPool<CQuadTreeNode, CQuadTreeNode>* ms_pQuadTreeNodePool;

public:
    CQuadTreeNode(const CRect&, int32);
    ~CQuadTreeNode();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    void AddItem(void* p_vData, const CRect& bb);
    void DeleteItem(void* p_vData);
    void DeleteItem(void* p_vData, const CRect& bb);
    void GetAllMatching(const CRect& bb, CPtrListSingleLink& Matches);
    void GetAllMatching(const CVector2D& position, CPtrListSingleLink& matches);
    void ForAllMatching(const CRect& bb, void (*fn)(const CRect&, void*));
    void ForAllMatching(const CVector2D& posn, void (*fn)(const CVector2D&, void*));
    static void InitPool();

protected:
    bool InSector(const CRect& bb, int32 sectorIndex);
    int32 FindSector(const CRect& bb);
    int32 FindSector(const CVector2D& Position);
};
