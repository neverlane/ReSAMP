// optimisation: a bounding volume tree over a col model's triangles. The tests walked every triangle of a model for the
// few its sphere or line reaches; the tree gives those that can be reached, in the triangles' own order, so the tests see
// the same triangles in the same order and keep their results. Built with the triangle planes and freed with them
#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CCollisionData;
class CColLine;
class CColSphere;

class CColTriangleBvh
{
public:
    // null for a model without triangles
    static CColTriangleBvh* Build(CCollisionData* pColData);
    static void Destroy(CColTriangleBvh* pBvh);

    // the triangles whose boxes the sphere's box overlaps, by index, ascending. Returns how many
    int32 FindNearSphere(const CColSphere& sphere, uint16* aIndices) const;
    // as FindNearSphere with a box
    int32 FindNearBox(const CVector& min, const CVector& max, uint16* aIndices) const;
    // the triangles whose boxes the line crosses, by index, ascending. Returns how many
    int32 FindNearLine(const CColLine& line, uint16* aIndices) const;

private:
    struct Node
    {
        CVector min;
        CVector max;
        // a leaf's first index into the triangle indices, else the right child (the left one follows the node)
        uint32 data;
        // a leaf's triangle count, 0 for an inner node
        uint32 count;
    };
    // a triangle's own box, unpadded, in the order of the triangle indices
    struct TriangleBox
    {
        CVector min;
        CVector max;
    };

    int32 m_nNodes;
    int32 m_nTriangles;
    Node* m_pNodes;
    uint16* m_pTriangles;
    TriangleBox* m_pTriangleBoxes;
};
