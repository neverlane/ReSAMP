#include "ColBvh.h"

#include "../Core/Maths/CompressedFloat.h"
#include "../Core/MemoryMgr.h"
#include "ColLine.h"
#include "ColModel.h"
#include "ColSphere.h"
#include "ColTriangle.h"

#include <algorithm>
#include <vector>

#define COL_BVH_LEAF_TRIANGLES 4

struct BuildTriangle
{
    CVector min;
    CVector max;
    CVector centre;
    CVector boxMin;
    CVector boxMax;
    uint16 index;
};

struct BuildNode
{
    CVector min;
    CVector max;
    uint32 data;
    uint32 count;
};

static void Grow(CVector& min, CVector& max, const CVector& boxMin, const CVector& boxMax)
{
    min.x = std::min(min.x, boxMin.x);
    min.y = std::min(min.y, boxMin.y);
    min.z = std::min(min.z, boxMin.z);
    max.x = std::max(max.x, boxMax.x);
    max.y = std::max(max.y, boxMax.y);
    max.z = std::max(max.z, boxMax.z);
}

static void BuildRange(std::vector<BuildNode>& nodes, std::vector<BuildTriangle>& tris, uint32 first, uint32 count)
{
    uint32 nodeIndex = (uint32)nodes.size();
    nodes.push_back(BuildNode());

    CVector min = tris[first].min, max = tris[first].max;
    CVector centreMin = tris[first].centre, centreMax = tris[first].centre;
    for (uint32 i = first + 1; i < first + count; i++)
    {
        Grow(min, max, tris[i].min, tris[i].max);
        Grow(centreMin, centreMax, tris[i].centre, tris[i].centre);
    }
    nodes[nodeIndex].min = min;
    nodes[nodeIndex].max = max;

    if (count <= COL_BVH_LEAF_TRIANGLES)
    {
        nodes[nodeIndex].data = first;
        nodes[nodeIndex].count = count;
        return;
    }

    // halved at the median along the centres' longest axis
    CVector extent = centreMax - centreMin;
    int axis = extent.x > extent.y ? (extent.x > extent.z ? 0 : 2) : (extent.y > extent.z ? 1 : 2);
    uint32 half = count / 2;
    std::nth_element(tris.begin() + first, tris.begin() + first + half, tris.begin() + first + count,
                     [axis](const BuildTriangle& a, const BuildTriangle& b) { return (&a.centre.x)[axis] < (&b.centre.x)[axis]; });

    BuildRange(nodes, tris, first, half);
    nodes[nodeIndex].data = (uint32)nodes.size();
    nodes[nodeIndex].count = 0;
    BuildRange(nodes, tris, first + half, count - half);
}

CColTriangleBvh* CColTriangleBvh::Build(CCollisionData* pColData)
{
    int32 nTriangles = pColData->m_nNoOfTriangles;
    if (nTriangles <= 0)
        return NULL;

    std::vector<BuildTriangle> tris(nTriangles);
    for (int32 i = 0; i < nTriangles; i++)
    {
        const CColTriangle& triangle = pColData->m_pTriangleArray[i];
        CVector v1, v2, v3;
        DecompressTranslationVector(v1, pColData->m_pTriCompressedVectorArray[triangle.m_nIndex1]);
        DecompressTranslationVector(v2, pColData->m_pTriCompressedVectorArray[triangle.m_nIndex2]);
        DecompressTranslationVector(v3, pColData->m_pTriCompressedVectorArray[triangle.m_nIndex3]);

        CVector min = v1, max = v1;
        Grow(min, max, v2, v2);
        Grow(min, max, v3, v3);

        // the line tests take the crossing of the triangle's plane, which is compressed (normal to 1/4096, offset to
        // 1/128): off the triangle along its normal by up to about this much, so the box grows by it
        float fPad = 0.02f + 0.001f * (max - min).Magnitude();
        tris[i].min = min - CVector(fPad, fPad, fPad);
        tris[i].max = max + CVector(fPad, fPad, fPad);
        tris[i].centre = (min + max) * 0.5f;
        tris[i].boxMin = min;
        tris[i].boxMax = max;
        tris[i].index = (uint16)i;
    }

    std::vector<BuildNode> nodes;
    nodes.reserve(2 * nTriangles);
    BuildRange(nodes, tris, 0, nTriangles);

    // one block: the tree, the nodes, the triangle boxes, the triangle indices
    size_t nodesOffset = (sizeof(CColTriangleBvh) + 15) & ~(size_t)15;
    size_t boxesOffset = nodesOffset + nodes.size() * sizeof(Node);
    size_t trianglesOffset = boxesOffset + nTriangles * sizeof(TriangleBox);
    uint8* pBlock = (uint8*)CMemoryMgr::Malloc((uint32)(trianglesOffset + nTriangles * sizeof(uint16)), 0);

    CColTriangleBvh* pBvh = (CColTriangleBvh*)pBlock;
    pBvh->m_nNodes = (int32)nodes.size();
    pBvh->m_nTriangles = nTriangles;
    pBvh->m_pNodes = (Node*)(pBlock + nodesOffset);
    pBvh->m_pTriangles = (uint16*)(pBlock + trianglesOffset);
    pBvh->m_pTriangleBoxes = (TriangleBox*)(pBlock + boxesOffset);
    for (size_t i = 0; i < nodes.size(); i++)
    {
        pBvh->m_pNodes[i].min = nodes[i].min;
        pBvh->m_pNodes[i].max = nodes[i].max;
        pBvh->m_pNodes[i].data = nodes[i].data;
        pBvh->m_pNodes[i].count = nodes[i].count;
    }
    for (int32 i = 0; i < nTriangles; i++)
    {
        pBvh->m_pTriangles[i] = tris[i].index;
        pBvh->m_pTriangleBoxes[i].min = tris[i].boxMin;
        pBvh->m_pTriangleBoxes[i].max = tris[i].boxMax;
    }
    return pBvh;
}

void CColTriangleBvh::Destroy(CColTriangleBvh* pBvh)
{
    if (pBvh)
        CMemoryMgr::Free(pBvh);
}

int32 CColTriangleBvh::FindNearSphere(const CColSphere& sphere, uint16* aIndices) const
{
    // the same comparisons as TestSphereTriangle's box test, so a triangle it passes is never left out
    const CVector& centre = sphere.m_vecCentre;
    float fRadius = sphere.m_fRadius;
    return FindNearBox(CVector(centre.x - fRadius, centre.y - fRadius, centre.z - fRadius), CVector(centre.x + fRadius, centre.y + fRadius, centre.z + fRadius), aIndices);
}

int32 CColTriangleBvh::FindNearBox(const CVector& min, const CVector& max, uint16* aIndices) const
{
    uint32 aStack[64];
    int32 nStack = 0;
    int32 nFound = 0;
    uint32 nodeIndex = 0;
    for (;;)
    {
        const Node& node = m_pNodes[nodeIndex];
        if (node.min.x <= max.x && node.max.x >= min.x && node.min.y <= max.y && node.max.y >= min.y && node.min.z <= max.z && node.max.z >= min.z)
        {
            if (node.count)
            {
                // optimisation: a triangle whose own box a sphere's box misses fails TestSphereTriangle's box test,
                // left out here before its vertices are unpacked
                for (uint32 i = 0; i < node.count; i++)
                {
                    const TriangleBox& box = m_pTriangleBoxes[node.data + i];
                    if (box.min.x > max.x || box.max.x < min.x || box.min.y > max.y || box.max.y < min.y || box.min.z > max.z || box.max.z < min.z)
                        continue;
                    aIndices[nFound++] = m_pTriangles[node.data + i];
                }
            }
            else
            {
                aStack[nStack++] = node.data;
                nodeIndex++;
                continue;
            }
        }
        if (nStack == 0)
            break;
        nodeIndex = aStack[--nStack];
    }

    std::sort(aIndices, aIndices + nFound);
    return nFound;
}

int32 CColTriangleBvh::FindNearLine(const CColLine& line, uint16* aIndices) const
{
    const CVector& start = line.m_vecStart;
    CVector delta = line.m_vecEnd - line.m_vecStart;
    // the line's own box rejects first, then the slabs for the boxes it passes beside
    CVector lineMin(std::min(start.x, line.m_vecEnd.x), std::min(start.y, line.m_vecEnd.y), std::min(start.z, line.m_vecEnd.z));
    CVector lineMax(std::max(start.x, line.m_vecEnd.x), std::max(start.y, line.m_vecEnd.y), std::max(start.z, line.m_vecEnd.z));

    uint32 aStack[64];
    int32 nStack = 0;
    int32 nFound = 0;
    uint32 nodeIndex = 0;
    for (;;)
    {
        const Node& node = m_pNodes[nodeIndex];
        bool bHit = node.min.x <= lineMax.x && node.max.x >= lineMin.x && node.min.y <= lineMax.y && node.max.y >= lineMin.y && node.min.z <= lineMax.z && node.max.z >= lineMin.z;
        if (bHit)
        {
            float tMin = 0.0f, tMax = 1.0f;
            for (int axis = 0; axis < 3 && bHit; axis++)
            {
                float d = (&delta.x)[axis];
                float s = (&start.x)[axis];
                float lo = (&node.min.x)[axis];
                float hi = (&node.max.x)[axis];
                // a line along the slab is within it, the box test above said so
                if (d == 0.0f)
                    continue;
                float t1 = (lo - s) / d;
                float t2 = (hi - s) / d;
                if (t1 > t2)
                    std::swap(t1, t2);
                tMin = std::max(tMin, t1);
                tMax = std::min(tMax, t2);
                // a hair of slack for the division's rounding
                bHit = tMin <= tMax + 1.0e-4f;
            }
        }
        if (bHit)
        {
            if (node.count)
            {
                for (uint32 i = 0; i < node.count; i++)
                    aIndices[nFound++] = m_pTriangles[node.data + i];
            }
            else
            {
                aStack[nStack++] = node.data;
                nodeIndex++;
                continue;
            }
        }
        if (nStack == 0)
            break;
        nodeIndex = aStack[--nStack];
    }

    std::sort(aIndices, aIndices + nFound);
    return nFound;
}
