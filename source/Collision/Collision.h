#pragma once

#include "../Core/Maths/CompressedFloat.h"
#include "../Core/_types.h"
#include "../World/Game.h"

class CColLine;
class CColPoint;
class CMatrix;
class CColModel;
class CColModelView;
class CColBox;
class CColPoint;
class CColSphere;
class CBox;
class CCollisionData;
class CSphere;
class CColTriangle;
class CColTrianglePlane;
class CVector;
class CStoredCollPoly;
class CEntity;
class CMatrix;
class CVehicle;

// CColCacheEntry::type: which of the ids the entry holds (pEnt is set on every entry: NULL for one more volume of the
// previous entry's entity)
#define COL_CACHE_TYPE_NEWENT 0
#define COL_CACHE_TYPE_TRI 1            // triId; a triangle hit from behind is stored as 0xffff - its index
#define COL_CACHE_TYPE_SPHERE 2
#define COL_CACHE_TYPE_BOX 3

#define NUM_COL_CACHE_ENTRIES 100            // the camera's caches (CCollision::CameraConeCastVsWorldCollision's two arrays)
// a COL_CACHE_TYPE_TRI entry's triId: below COL_CACHE_TRI_FRONT_END a triangle's index, and for one hit from behind
// COL_CACHE_TRI_BACK minus its index
#define COL_CACHE_TRI_BACK 0xffff
#define COL_CACHE_TRI_FRONT_END 0x7fff
#define MAX_MADE_INVISIBLE_ENTITIES 10            // gpMadeInvisibleEntities' size: the peds (and what they hold) the camera hides

// CCollision::ProcessColModels' lists: model A's lines and spheres, and the volumes of each model that the
// other's bounding sphere touches (the triangle lists stop one short of their size)
#define MAX_COLMODEL_TEST_SPHERES 128
#define MAX_COLMODEL_TEST_LINES 16
#define MAX_COLMODEL_TEST_BOXES 64
#define MAX_COLMODEL_TEST_TRIANGLES 600

class CColCacheEntry
{
public:
    uint8 type;
    CEntity* pEnt;
    uint16 triId;
    uint16 sphId;
    uint16 boxId;
    bool AddNewEnt(CEntity* pNewEnt)
    {
        pEnt = pNewEnt;
        type = COL_CACHE_TYPE_NEWENT;
        return true;
    }
    bool AddNewTri(int32 id)
    {
        triId = id;
        type = COL_CACHE_TYPE_TRI;
        return true;
    }
    bool AddNewSph(int32 id)
    {
        sphId = id;
        type = COL_CACHE_TYPE_SPHERE;
        return true;
    }
    bool AddNewBox(int32 id)
    {
        boxId = id;
        type = COL_CACHE_TYPE_BOX;
        return true;
    }
};

class CCollision
{
public:
    static bool bCamCollideWithVehicles;
    static bool bCamCollideWithObjects;
    static bool bCamCollideWithBuildings;
    static bool bCamCollideWithPeds;
    static float relVelCamCollisionVehiclesSqr;

    static void Init();
    static void Shutdown();
    static void CalculateTrianglePlanes(CColModel* pModel);
    static void RemoveTrianglePlanes(CColModel* pModel);
    static void CalculateTrianglePlanes(CCollisionData* pColData);
    static bool TestSphereSphere(const CColSphere& sphereA, const CColSphere& sphereB);
    static bool ProcessSphereSphere(const CColSphere& sphereA, const CColSphere& sphereB, CColPoint& colPoint, float& fDistanceSqr);
    static bool TestSphereBox(const CSphere& sphere, const CBox& box);
    static bool ProcessSphereBox(const CColSphere& sphere, const CColBox& box, CColPoint& colPoint, float& fDistanceSqr);
    static bool TestSphereTriangle(const CColSphere& sphere, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane);
    static bool ProcessLineSphere(const CColLine& line, const CColSphere& sphere, CColPoint& colPoint, float& fCollisionRatio);
    static bool TestLineBox(const CColLine& line, const CBox& box);
    static bool ProcessLineBox(const CColLine& line, const CColBox& box, CColPoint& colPoint, float& fCollisionRatio);
    static bool TestLineTriangle(const CColLine& line, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane);
    static bool ProcessLineTriangle(const CColLine& line, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane, CColPoint& colPoint,
                                    float& fCollisionRatio, CStoredCollPoly* pStoredPoly);
    static bool ProcessSphereTriangle(const CColSphere& sphere, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane, CColPoint& colPoint,
                                      float& fDistanceSqr);
    static bool TestLineSphere(const CColLine& line, const CColSphere& sphere);
    static void RemoveTrianglePlanes(CCollisionData* pColData);
    static float DistToLine(const CVector* pVecStart, const CVector* pVecEnd, const CVector* pPoint);
    static float DistToLineSqr(const CVector* pVecStart, const CVector* pVecEnd, const CVector* pPoint);
    static bool CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB);
    static bool TestLineOfSight(const CColLine& line, const CMatrix& mat, CColModel& colModel, bool bSeeThroughStuff, bool bShootThroughStuff);
    // fGrowth widens the model's bound box and spheres for this test
    static bool ProcessLineOfSight(const CColLine& line, const CMatrix& mat, CColModel& colModel, CColPoint& colPoint, float& fCollisionRatio, bool bSeeThroughStuff,
                                   bool bShootThroughStuff, float fGrowth = 0.0f);
    static bool ProcessVerticalLine(const CColLine& Line, const CMatrix& mat, CColModel& colModel, CColPoint& colPoint, float& fCollisionRatio, bool bSeeThroughStuff,
                                    bool bShootThroughStuff, CStoredCollPoly* pStoredPoly);
    static bool IsAnythingNear(CColModel& colModel, const CColSphere& sphere);
    // changes neither model, but for the disks of a monster truck as A, which are moved to their ratios
    static int32 ProcessColModels(const CMatrix& matA, const CColModelView& colModelA, const CMatrix& matB, const CColModelView& colModelB, CColPoint* aColPoints,
                                  CColPoint* aLineColPoints, float* aLineRatios, bool bReturnAllCollisions);
    static bool CameraConeCastVsWorldCollision(CColSphere* pA, CColSphere* pB, float* pDist, float minDist);
    static bool CheckCameraCollisionObjects(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB);
    static bool CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB, CVector* pMyVel);
    static bool BuildCacheOfCameraCollision(CColSphere* pA, CColSphere* pB);
    static void GetBoundingBoxFromTwoSpheres(CColBox* pBox, CColSphere* pA, CColSphere* pB);
    static bool SphereCastVsSphere(CColSphere* pA, CColSphere* pB, CColSphere* pS);
    static bool SphereCastVersusVsPoly(CColSphere* pA, CColSphere* pB, CColTriangle* pP, CColTrianglePlane* pPlane, CollisionVector* pVerts);
    static bool SphereCastVsEntity(CColSphere* pA, CColSphere* pB, CEntity* pEntity);
    static bool SphereCastVsCaches(CColSphere* pA, CVector* pVel, int32 numTest, CColCacheEntry* pTest, int32* pNumWrite, CColCacheEntry* pWrite);
    static bool SphereCastVsBBox(CColSphere* pA, CColSphere* pB, CColBox* pBox);
    static int32 GetPrincipleAxis(CVector* pNormal);
    static bool PointInPoly(CVector* pP, CColTriangle* pPoly, CVector* pNormal, CVector* pV);
    static bool CheckCameraCollisionPeds(int32 X, int32 Y, CVector* pPos, CVector* pNorm, float* pNearestDist);
    static bool CheckPeds(CVector* pSource, CVector* pNorm, float* pNearest);
    static bool IsThisVehicleSittingOnMe(CVehicle* pVehicleMe, CVehicle* pVehicleTest);
};

extern bool gTopSphereCastTest;
void ResetMadeInvisibleObjects();
