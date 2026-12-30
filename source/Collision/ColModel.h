#pragma once

#include "../Core/Maths/CompressedFloat.h"
#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "ColBox.h"
#include "ColLine.h"
#include "ColSphere.h"

#include <stddef.h>

class CColTriangle;
class CColTrianglePlane;
class CColTriangleBvh;

class CBoundingBox
{
    friend class CWorld;
    CBox m_boxBound;
    CSphere m_sphereBound;

public:
    CBoundingBox();
    const CSphere& GetBoundSphere() const
    {
        return m_sphereBound;
    }
    CSphere& GetBoundSphere()
    {
        return m_sphereBound;
    }
    const CBox& GetBoundBox() const
    {
        return m_boxBound;
    }
    CBox& GetBoundBox()
    {
        return m_boxBound;
    }
    void SetBoundRadius(float r)
    {
        m_sphereBound.m_fRadius = r;
    }
    float GetBoundRadius() const
    {
        return m_sphereBound.m_fRadius;
    }
    void SetBoundOffset(const CVector& v)
    {
        m_sphereBound.m_vecCentre = v;
    }
    const CVector& GetBoundOffset() const
    {
        return m_sphereBound.m_vecCentre;
    }
    const CVector& GetBoundBoxMin() const
    {
        return m_boxBound.m_vecMin;
    }
    const CVector& GetBoundBoxMax() const
    {
        return m_boxBound.m_vecMax;
    }
    void SetBoundBoxMin(const CVector& vec)
    {
        m_boxBound.m_vecMin = vec;
    }
    void SetBoundBoxMax(const CVector& vec)
    {
        m_boxBound.m_vecMax = vec;
    }
    void SetBoundBoxMinZ(float fMinZ)
    {
        m_boxBound.m_vecMin.z = fMinZ;
    }
    void SetBoundBoxMaxZ(float fMaxZ)
    {
        m_boxBound.m_vecMax.z = fMaxZ;
    }
};

struct CColModelSection
{
    CBox bb;
    int16 startIndex;
    int16 endIndex;
};

class CCollisionData
{
public:
    int16 m_nNoOfSpheres;
    int16 m_nNoOfBoxes;
    int16 m_nNoOfTriangles;
    union
    {
        int8 m_nNoOfLines;
        int8 m_nNoOfDisks;
    };
    union
    {
        uint8 m_flags;
        struct
        {
            uint8 m_useDisksNotLines : 1;
            uint8 m_useColModelSections : 1;
            uint8 m_hasShadowTris : 1;
        };
    };
    CColSphere* m_pSphereArray;
    CColBox* m_pBoxArray;
    union
    {
        CColLine* m_pLineArray;
        CColDisk* m_pDiskArray;
    };
    CollisionVector* m_pTriCompressedVectorArray;
    CColTriangle* m_pTriangleArray;
    CColTrianglePlane* m_pTrianglePlaneArray;
    int32 m_nNoOfShadTriangles;
    int32 m_nNoOfShadTriangleVerts;
    CollisionVector* m_pTriCompressedShadVectorArray;
    CColTriangle* m_pShadTriangleArray;
    CCollisionData();
    CColLine& GetLine(int32 index)
    {
        return m_pLineArray[index];
    }
    CColDisk& GetDisk(int32 index)
    {
        return m_pDiskArray[index];
    }
    CCollisionData& Copy(const CCollisionData& cCol);
    void RemoveCollisionVolumes();
    int32 GetNoOfSpheres()
    {
        return m_nNoOfSpheres;
    }
    CColSphere& GetSphere(int32 index)
    {
        return m_pSphereArray[index];
    }
    void GetTrianglePoint(CVector& pt, int32 index) const;
    void GetShadTrianglePoint(CVector& pt, int32 index) const;
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
    CColTriangleBvh* GetTriangleBvh();            // optimisation: the triangles' tree, kept after the planes; null with no planes or few triangles
    // the count and the sections come right before the triangles here
    int32 GetNoOfColModelSections()
    {
        return m_useColModelSections ? ((int32*)m_pTriangleArray)[-1] : 0;
    }
    const CColModelSection& GetColModelSection(int32 i)
    {
        return ((const CColModelSection*)((int32*)m_pTriangleArray - 1))[-1 - i];
    }
};

class CColModel : public CBoundingBox
{
public:
    uint16 m_level;            // the col slot, there can be more than 255
    uint8 m_hasCollisionVolumes : 1;
    uint8 m_useSingleAlloc : 1;
    uint8 m_deleteUncompressed : 1;            // the constructor sets it and the destructor frees the data only when it's set
    CCollisionData* m_pColData;
    void SetLevel(uint16 level)
    {
        m_level = level;
    }
    uint16 GetLevel()
    {
        return m_level;
    }
    CColModel();
    CColModel(CColModel&& other);
    ~CColModel();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    CColModel& operator=(const CColModel& cCol);
    void Take(CColModel& other);
    void AllocateData();
    void AllocateData(int32 numSpheres, int32 numBoxes, int32 numLines, int32 numVertices, int32 numTriangles, bool bUseDisksNotLines);
    void AllocateData(int32 size);
    void RemoveCollisionVolumes();
    CCollisionData* GetCollisionData()
    {
        return m_pColData;
    }
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
    void MakeMultipleAlloc();
};

// a col model as one test takes it: a test with other bounds, or with other or no lines or triangles, sets them here and
// not in the model, which all the entities of it share
class CColModelView : public CBoundingBox
{
public:
    CCollisionData* m_pColData;
    int32 m_nNoOfTriangles;
    int32 m_nNoOfLines;            // or disks
    const CColLine* m_pLineArray;

    CColModelView(CColModel& colModel) : CBoundingBox(colModel), m_pColData(colModel.m_pColData), m_nNoOfTriangles(0), m_nNoOfLines(0), m_pLineArray(NULL)
    {
        if (m_pColData)
        {
            m_nNoOfTriangles = m_pColData->m_nNoOfTriangles;
            m_nNoOfLines = m_pColData->m_nNoOfLines;
            m_pLineArray = m_pColData->m_pLineArray;
        }
    }
};
