#include "Collision.h"

#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/SIMD.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../World/Camera/Camera.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "ColBox.h"
#include "ColBvh.h"
#include "ColLine.h"
#include "ColModel.h"
#include "ColPoint.h"
#include "ColSphere.h"
#include "ColStore.h"
#include "ColTriangle.h"
#include "SurfaceTable.h"

#include <tracy/Tracy.hpp>

#include <algorithm>
#include <new>

// unused loop timer; UpdateAverage's body isn't known (nothing calls it)
class CLoopTimer
{
public:
    uint32 v0[100];
    uint32 v1[100];
    uint32 average0;
    uint32 average1;
    uint32 num;

    CLoopTimer()
    {
        num = 0;
    }

    void UpdateAverage();
};

static bool gbTryDoubleSidedCollision;
bool gTopSphereCastTest = false;
int32 gNumEntitiesSetInvisible;
int32 gNumColCacheEntries;
CColCacheEntry* gpColCache;
CColCacheEntry* gpColCache2;
CEntity* gpMadeInvisibleEntities[MAX_MADE_INVISIBLE_ENTITIES];
int32 gnLeft;
int32 gnBottom;
int32 gnRight;
int32 gnTop;

// unused
uint8 Reds[1] = {255};
uint8 Greens[1] = {255};
uint8 Blues[1] = {255};

// DISK_MOVEMENT_HIT: ProcessColModels takes a disk's line hit when its ratio moved by more than this share of the radius
static const float DISK_MOVEMENT_HIT = 0.35f;
// DISK_NORM_DOTPROD_LIM: a disk hits as a wheel only where the normal is this far off its axis
static const float DISK_NORM_DOTPROD_LIM = 0.77f;

// how much further than their real size triangles are looked for, more than the packed planes' rounding can add
static const float TRIANGLE_REACH_SLACK = 0.25f;

#define DECOMPRESS_COL_COORD(i) ((i) / COMPRESSED_TRANSLATION_SCALE)

static const float gLimitPrecisionOfBinarySearch = 0.001f;
bool CCollision::bCamCollideWithVehicles = true;
bool CCollision::bCamCollideWithObjects = true;
bool CCollision::bCamCollideWithBuildings = true;
bool CCollision::bCamCollideWithPeds = true;
float CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;

void CCollision::Init()
{
    CColStore::Initialise();
}

void CCollision::Shutdown()
{
    CColStore::Shutdown();
}

static thread_local uint16 s_aNearTriangles[32768];

void CCollision::CalculateTrianglePlanes(CColModel* pModel)
{
    CCollisionData* pColData = pModel->GetCollisionData();
    if (pColData)
        CalculateTrianglePlanes(pColData);
}

// optimisation: the planes and the tree stay until the model's gone, 50 models had them at a time and each test moved its
// model in their list
void CCollision::CalculateTrianglePlanes(CCollisionData* pColData)
{
    if (pColData->m_nNoOfTriangles != 0 && !pColData->m_pTrianglePlaneArray)
        pColData->CalculateTrianglePlanes();
}

void CCollision::RemoveTrianglePlanes(CColModel* pModel)
{
    CCollisionData* pColData = pModel->GetCollisionData();
    if (pColData)
        RemoveTrianglePlanes(pColData);
}

void CCollision::RemoveTrianglePlanes(CCollisionData* pColData)
{
    pColData->RemoveTrianglePlanes();
}

bool CCollision::TestSphereSphere(const CColSphere& sphereA, const CColSphere& sphereB)
{
    return (sphereA.m_vecCentre - sphereB.m_vecCentre).MagnitudeSqr() < CMaths::Sqr(sphereA.m_fRadius + sphereB.m_fRadius);
}

bool CCollision::ProcessSphereSphere(const CColSphere& sphereA, const CColSphere& sphereB, CColPoint& colPoint, float& fDistanceSqr)
{
    CVector vec = sphereA.m_vecCentre - sphereB.m_vecCentre;
    // optimisation: most pairs are apart, leave them out before the square root. The margin keeps the
    // rounding of the root from ever turning a hit into a miss
    if (vec.MagnitudeSqr() > CMaths::Sqr(sphereA.m_fRadius + sphereB.m_fRadius) * 1.0001f)
        return false;
    float fMagnitude = vec.Magnitude() - sphereB.m_fRadius;
    float fDepth = sphereA.m_fRadius - fMagnitude;
    if (fMagnitude < 0.0f)
        fMagnitude = 0.0f;

    float fMagnitudeSqr = CMaths::Sqr(fMagnitude);
    if (fMagnitudeSqr < fDistanceSqr && fMagnitude < sphereA.m_fRadius)
    {
        vec.Normalise();
        colPoint.SetPosition(sphereA.m_vecCentre - vec * fMagnitude);
        colPoint.SetNormal(vec);
        colPoint.SetDataA(sphereA.m_data);
        colPoint.SetDataB(sphereB.m_data);
        colPoint.SetDepth(fDepth);
        fDistanceSqr = fMagnitudeSqr;
        return true;
    }
    return false;
}

void CalculateColPointInsideBox(const CBox& box, const CVector& vec, CColPoint& colPoint)
{
    CVector vecDistanceAlt = vec - (box.m_vecMax + box.m_vecMin) / 2.0f;
    float fDepthX = vecDistanceAlt.x > 0.0f ? (box.m_vecMax.x - vec.x) : (vec.x - box.m_vecMin.x);
    float fDepthY = vecDistanceAlt.y > 0.0f ? (box.m_vecMax.y - vec.y) : (vec.y - box.m_vecMin.y);
    float fDepthZ = vecDistanceAlt.z > 0.0f ? (box.m_vecMax.z - vec.z) : (vec.z - box.m_vecMin.z);

    colPoint.SetPosition(vec);

    if (fDepthX < fDepthY && fDepthX < fDepthZ)
    {
        if (vecDistanceAlt.x > 0.0f)
            colPoint.SetNormal(CVector(1.0f, 0.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(-1.0f, 0.0f, 0.0f));
        colPoint.SetDepth(fDepthX);
    }
    else if (fDepthY < fDepthX && fDepthY < fDepthZ)
    {
        if (vecDistanceAlt.y > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 1.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(0.0f, -1.0f, 0.0f));
        colPoint.SetDepth(fDepthY);
    }
    else
    {
        if (vecDistanceAlt.z > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 0.0f, 1.0f));
        else
            colPoint.SetNormal(CVector(0.0f, 0.0f, -1.0f));
        colPoint.SetDepth(fDepthZ);
    }
}

bool CCollision::TestSphereBox(const CSphere& sphere, const CBox& box)
{
    if ((sphere.m_vecCentre.x + sphere.m_fRadius) < box.m_vecMin.x || (sphere.m_vecCentre.x - sphere.m_fRadius) > box.m_vecMax.x)
        return false;
    if ((sphere.m_fRadius + sphere.m_vecCentre.y) < box.m_vecMin.y || (sphere.m_vecCentre.y - sphere.m_fRadius) > box.m_vecMax.y)
        return false;
    if ((sphere.m_fRadius + sphere.m_vecCentre.z) < box.m_vecMin.z || (sphere.m_vecCentre.z - sphere.m_fRadius) > box.m_vecMax.z)
        return false;
    return true;
}
bool CCollision::ProcessSphereBox(const CColSphere& sphere, const CColBox& box, CColPoint& colPoint, float& fDistanceSqr)
{
    CVector vec;

    if (sphere.m_vecCentre.x + sphere.m_fRadius < box.m_vecMin.x || sphere.m_vecCentre.x - sphere.m_fRadius > box.m_vecMax.x)
        return false;
    if (sphere.m_vecCentre.x < box.m_vecMin.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y || sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else if (sphere.m_vecCentre.x > box.m_vecMax.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y || sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y || sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z || sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                CalculateColPointInsideBox(box, sphere.m_vecCentre, colPoint);
                colPoint.SetDepth(colPoint.GetDepth() + sphere.m_fRadius);
                colPoint.SetPosition(colPoint.GetPosition() - colPoint.GetNormal() * sphere.m_fRadius);
                colPoint.SetDataA(sphere.m_data);
                colPoint.SetDataB(box.m_data);
                fDistanceSqr = 0.0f;
                return true;
            }
        }
    }

    CVector vecDistance = sphere.m_vecCentre - vec;
    float fMagnitudeSqr = vecDistance.MagnitudeSqr();
    if (fMagnitudeSqr < fDistanceSqr)
    {
        float fMagnitude = CMaths::Sqrt(fMagnitudeSqr);
        if (fMagnitude <= sphere.m_fRadius)
        {
            colPoint.SetPosition(vec);
            colPoint.SetNormal(vecDistance / fMagnitude);
            colPoint.SetDataA(sphere.m_data);
            colPoint.SetDataB(box.m_data);
            colPoint.SetDepth(sphere.m_fRadius - fMagnitude);
            fDistanceSqr = fMagnitudeSqr;
            return true;
        }
    }
    return false;
}

// this is ProcessSphereTriangle's algorithm with no colpoint
bool CCollision::TestSphereTriangle(const CColSphere& sphere, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    // optimisation: a sphere off the triangle's box can't reach it, and the test below only passes with some point of the
    // triangle within the radius. on flat ground every triangle of a section is near the sphere's plane, so the plane
    // test above let them all through to the square roots
    float fRadius = sphere.m_fRadius;
    const CVector& centre = sphere.m_vecCentre;
    if (CMaths::Min(vec1.x, CMaths::Min(vec2.x, vec3.x)) > centre.x + fRadius || CMaths::Max(vec1.x, CMaths::Max(vec2.x, vec3.x)) < centre.x - fRadius ||
        CMaths::Min(vec1.y, CMaths::Min(vec2.y, vec3.y)) > centre.y + fRadius || CMaths::Max(vec1.y, CMaths::Max(vec2.y, vec3.y)) < centre.y - fRadius ||
        CMaths::Min(vec1.z, CMaths::Min(vec2.z, vec3.z)) > centre.z + fRadius || CMaths::Max(vec1.z, CMaths::Max(vec2.z, vec3.z)) < centre.z - fRadius)
    {
        return false;
    }

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vec, vecAxisA);
    float fCoorVec2B = DotProduct(vec, vecAxisB);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vec, vecAxisA);
    float fCoorPointB = DotProduct(vec, vecAxisB);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorPointA * fCoorVec2B - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) - (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;

    switch (nNoOfEdgesWithin)
    {
        case 3:
            fFinalDistance = CMaths::Abs(fDistanceToPlane);
            break;
        case 2:
            if (!bWithin1)
            {
                float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
                float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                else if (fOnAxis >= 1.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                else
                {
                    float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
                }
            }
            else if (!bWithin2)
            {
                float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
                float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                else if (fOnAxis >= 1.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                else
                {
                    float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
                }
            }
            else
            {
                float fDeltaA = fCoorVec2A - fCoorVec1A;
                float fDeltaB = fCoorVec2B - fCoorVec1B;
                float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
                float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                else if (fOnAxis >= 1.0f)
                    fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                else
                {
                    float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fDistanceToPlane * fDistanceToPlane + fToLineDist * fToLineDist);
                }
            }
            break;
        case 1:
            if (bWithin1)
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            else if (bWithin2)
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            else
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            break;
        case 0:
        default:
            return false;
    }

    if (fFinalDistance < sphere.m_fRadius)
        return true;
    return false;
}
bool CCollision::ProcessSphereTriangle(const CColSphere& sphere, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane, CColPoint& colPoint,
                                       float& fDistanceSqr)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius || CMaths::Sqr(fDistanceToPlane) > fDistanceSqr)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    // optimisation: a sphere well off the triangle's box can't reach it, most of a model's small spheres are
    float fReach = sphere.m_fRadius + TRIANGLE_REACH_SLACK;
    const CVector& centre = sphere.m_vecCentre;
    if (CMaths::Min(vec1.x, CMaths::Min(vec2.x, vec3.x)) > centre.x + fReach || CMaths::Max(vec1.x, CMaths::Max(vec2.x, vec3.x)) < centre.x - fReach ||
        CMaths::Min(vec1.y, CMaths::Min(vec2.y, vec3.y)) > centre.y + fReach || CMaths::Max(vec1.y, CMaths::Max(vec2.y, vec3.y)) < centre.y - fReach ||
        CMaths::Min(vec1.z, CMaths::Min(vec2.z, vec3.z)) > centre.z + fReach || CMaths::Max(vec1.z, CMaths::Max(vec2.z, vec3.z)) < centre.z - fReach)
    {
        return false;
    }

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vecAxisA, vec);
    float fCoorVec2B = DotProduct(vecAxisB, vec);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vecAxisA, vec);
    float fCoorPointB = DotProduct(vecAxisB, vec);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorVec1B * fCoorPointA) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorVec2B * fCoorPointA - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) - (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;
    CVector vecFinalPoint;

    switch (nNoOfEdgesWithin)
    {
        case 3:
            fFinalDistance = CMaths::Abs(fDistanceToPlane);
            vecFinalPoint = sphere.m_vecCentre - normal * fDistanceToPlane;
            break;
        case 2:
            if (!bWithin1)
            {
                float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
                float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                    vecFinalPoint = vec1;
                }
                else if (fOnAxis >= 1.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                    vecFinalPoint = vec2;
                }
                else
                {
                    float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                    vecFinalPoint = vec1 + (vec2 - vec1) * fOnAxis;
                }
            }
            else if (!bWithin2)
            {
                float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
                float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                    vecFinalPoint = vec1;
                }
                else if (fOnAxis >= 1.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                    vecFinalPoint = vec3;
                }
                else
                {
                    float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                    vecFinalPoint = vec1 + (vec3 - vec1) * fOnAxis;
                }
            }
            else
            {
                float fDeltaA = fCoorVec2A - fCoorVec1A;
                float fDeltaB = fCoorVec2B - fCoorVec1B;
                float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
                float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

                if (fOnAxis <= 0.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                    vecFinalPoint = vec2;
                }
                else if (fOnAxis >= 1.0f)
                {
                    fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                    vecFinalPoint = vec3;
                }
                else
                {
                    float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) / CMaths::Sqrt(fLengthSqr);
                    fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                    vecFinalPoint = vec2 + (vec3 - vec2) * fOnAxis;
                }
            }
            break;
        case 1:
            if (bWithin1)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else if (bWithin2)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            break;
        default:            // a degenerate triangle
            return false;
    }

    float fFinalDistanceSqr = CMaths::Sqr(fFinalDistance);

    if (fFinalDistance < sphere.m_fRadius && fFinalDistanceSqr < fDistanceSqr)
    {
        CVector vecNormal = sphere.m_vecCentre - vecFinalPoint;
        vecNormal.Normalise();
        colPoint.SetPosition(vecFinalPoint);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataA(sphere.m_data);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        // the triangle's lighting too, the point kept whatever an earlier test left there
        colPoint.SetLightingB(triangle.m_nLighting);
        colPoint.SetDepth(sphere.m_fRadius - fFinalDistance);
        fDistanceSqr = fFinalDistanceSqr;
        return true;
    }

    return false;
}
// fMagSqr is the start's squared magnitude
bool CCollision::TestLineSphere(const CColLine& line, const CColSphere& sphere)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitude = vecDirection.Magnitude();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;

    if (fMagnitude < 0.000001f)
    {
        if (!(vec.MagnitudeSqr() <= sphere.m_fRadius * sphere.m_fRadius))
            return false;
        return true;
    }

    float fDistance = DotProduct(vecDirection, vec);

    float b = -2.0f * fDistance;
    float fMagSqr = CMaths::Sqr(fMagnitude);
    float c = sphere.m_vecCentre.MagnitudeSqr() + line.m_vecStart.MagnitudeSqr() - 2.0f * DotProduct(sphere.m_vecCentre, line.m_vecStart) - CMaths::Sqr(sphere.m_fRadius);
    float d = b * b - 4.0f * fMagSqr * c;
    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / (2.0f * CMaths::Sqr(fMagnitude));
    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;
    return true;
}

float CCollision::DistToLine(const CVector* pVecStart, const CVector* pVecEnd, const CVector* pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.Magnitude();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).Magnitude();

    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / fMagnitudeSqr;
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToLineSqr(const CVector* pVecStart, const CVector* pVecEnd, const CVector* pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.MagnitudeSqr();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).MagnitudeSqr();

    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / fMagnitudeSqr;
    if (Val <= 0.0f)
        Val = 0.0f;
    return Val;
}

bool CCollision::ProcessLineSphere(const CColLine& line, const CColSphere& sphere, CColPoint& colPoint, float& fCollisionRatio)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitudeSqr = vecDirection.MagnitudeSqr();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;
    float fDistance = DotProduct(vecDirection, vec);

    float b = -fDistance;
    float c = vec.MagnitudeSqr() - CMaths::Sqr(sphere.m_fRadius);
    float d = CMaths::Sqr(b) - fMagnitudeSqr * c;

    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / fMagnitudeSqr;

    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;

    if (fRatio < fCollisionRatio)
    {
        CVector vecPosition = line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * fRatio;
        CVector vecNormal = vecPosition - sphere.m_vecCentre;
        vecNormal.Normalise();
        colPoint.SetPosition(vecPosition);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataB(sphere.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        // a line's A lighting and depth are set too, the point kept whatever an earlier test left there
        colPoint.SetLightingA(0);
        colPoint.SetDepth(0.0f);
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CCollision::TestLineBox(const CColLine& line, const CBox& box)
{
    CVector d[4] = {box.m_vecMax - line.m_vecStart, line.m_vecStart - box.m_vecMin, box.m_vecMax - line.m_vecEnd, line.m_vecEnd - box.m_vecMin};

    // An outcode per point from the differences' sign bits: a bit per box face the point is outside (bit 0: x below
    // the minimum, bit 1: above the maximum, then y and z). Both points outside one face: no hit; either inside the
    // box: a hit; otherwise the line is tested against each face it crosses. Here each sign bit is shifted down into
    // place one at a time, with the bits already there masked out of the next difference
    uint32* p = (uint32*)d;
    int32 s = (((((p[0] & 0xBFFFFFFF | p[3] >> 1) >> 1 | p[4] & 0x9FFFFFFF) >> 1 | p[1] & 0x8FFFFFFF) >> 1 | p[5] & 0x87FFFFFF) >> 1 | p[2] & 0x83FFFFFF) >> 26;
    int32 e = (((((p[6] & 0xBFFFFFFF | p[9] >> 1) >> 1 | p[10] & 0x9FFFFFFF) >> 1 | p[7] & 0x8FFFFFFF) >> 1 | p[11] & 0x87FFFFFF) >> 1 | p[8] & 0x83FFFFFF) >> 26;
    if (e & s)
        return false;
    if (e * s == 0)
        return true;
    int32 b = s | e;
    CVector rd = line.m_vecEnd - line.m_vecStart;
    float recip, x, y, z, r;

    if (b & 3)
    {
        recip = 1.0f / rd.x;
        if (b & 1)
        {
            r = -(d[1].x * recip);
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & 2)
        {
            r = d[0].x * recip;
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & 12)
    {
        recip = 1.0f / rd.y;
        if (b & 4)
        {
            r = -(d[1].y * recip);
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & 8)
        {
            r = d[0].y * recip;
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & 48)
    {
        recip = 1.0f / rd.z;
        if (b & 16)
        {
            r = -(d[1].z * recip);
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
        if (b & 32)
        {
            r = d[0].z * recip;
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
    }
    return false;
}

bool CCollision::ProcessLineBox(const CColLine& line, const CColBox& box, CColPoint& colPoint, float& fCollisionRatio)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float fFinalRatio = 1.0f;

    if (line.m_vecStart.x > box.m_vecMin.x && line.m_vecStart.y > box.m_vecMin.y && line.m_vecStart.z > box.m_vecMin.z && line.m_vecStart.x < box.m_vecMax.x &&
        line.m_vecStart.y < box.m_vecMax.y && line.m_vecStart.z < box.m_vecMax.z)
    {
        CalculateColPointInsideBox(box, line.m_vecStart, colPoint);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetLightingA(0);
        colPoint.SetDataB(box.m_data);
        fCollisionRatio = 0.0f;
        return true;
    }

    float fDistance1 = box.m_vecMin.x - line.m_vecStart.x;
    float fDistance2 = box.m_vecMin.x - line.m_vecEnd.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMin.x, y, z);
                vecFinalNormal = CVector(-1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.x - box.m_vecMax.x;
    fDistance2 = line.m_vecEnd.x - box.m_vecMax.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMax.x, y, z);
                vecFinalNormal = CVector(1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.y - line.m_vecStart.y;
    fDistance2 = box.m_vecMin.y - line.m_vecEnd.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMin.y, z);
                vecFinalNormal = CVector(0.0f, -1.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.y - box.m_vecMax.y;
    fDistance2 = line.m_vecEnd.y - box.m_vecMax.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMax.y, z);
                vecFinalNormal = CVector(0.0f, 1.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.z - line.m_vecStart.z;
    fDistance2 = box.m_vecMin.z - line.m_vecEnd.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMin.z);
                vecFinalNormal = CVector(0.0f, 0.0f, -1.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.z - box.m_vecMax.z;
    fDistance2 = line.m_vecEnd.z - box.m_vecMax.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMax.z);
                vecFinalNormal = CVector(0.0f, 0.0f, 1.0f);
            }
        }
    }

    if (fFinalRatio < fCollisionRatio)
    {
        colPoint.SetPosition(vecFinalPosition);
        colPoint.SetNormal(vecFinalNormal);
        colPoint.SetDataB(box.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetLightingA(0);
        colPoint.SetDepth(0.0f);
        fCollisionRatio = fFinalRatio;
        return true;
    }
    return false;
}

bool ProcessDiscCollision(CColPoint& tempTriCol, const CMatrix& matBA, const CColDisk& disk, CColPoint& colPoint, bool& lineCollision, float& lineRatio, CColPoint& lineColPoint)
{
    CVector vecTempColPt, vecTempColNorm;
    bool bCollided = false;
    float fWheelOffsetCalc;

    vecTempColPt = matBA * tempTriCol.GetPosition();
    vecTempColNorm = Multiply3x3(matBA, tempTriCol.GetNormal());

    if (CMaths::Abs(DotProduct(vecTempColNorm, disk.m_vecThickness)) < DISK_NORM_DOTPROD_LIM &&
        CMaths::Abs(DotProduct(disk.m_vecThickness, vecTempColPt - disk.m_vecCentre)) < disk.m_fThickness)
    {
        fWheelOffsetCalc = disk.m_fRadius * disk.m_fRadius - CMaths::Sqr(vecTempColPt.y - disk.m_vecCentre.y) - CMaths::Sqr(vecTempColPt.x - disk.m_vecCentre.x);
        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

        if (fWheelOffsetCalc >= lineRatio)
        {
            lineCollision = true;
            lineRatio = fWheelOffsetCalc;
            lineColPoint = tempTriCol;
            lineColPoint.SetDepth(tempTriCol.GetDepth());
        }
    }
    else if (disk.m_data.m_nPieceType < COLPOINT_PIECETYPE_FRONTBIKEWHEEL && tempTriCol.GetDepth() > colPoint.GetDepth())
    {
        colPoint = tempTriCol;
        colPoint.SetDepth(tempTriCol.GetDepth());
        colPoint.SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);
        bCollided = true;
    }
    return bCollided;
}

bool CCollision::TestLineTriangle(const CColLine& line, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
            case COLTRIANGLE_AXIS_POSX:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fInterA = vecInter.y;
                fInterB = vecInter.z;
                break;
            case COLTRIANGLE_AXIS_NEGX:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fInterA = vecInter.y;
                fInterB = vecInter.z;
                break;
            case COLTRIANGLE_AXIS_POSY:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fInterA = vecInter.z;
                fInterB = vecInter.x;
                break;
            case COLTRIANGLE_AXIS_NEGY:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fInterA = vecInter.z;
                fInterB = vecInter.x;
                break;
            case COLTRIANGLE_AXIS_POSZ:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fInterA = vecInter.x;
                fInterB = vecInter.y;
                break;
            case COLTRIANGLE_AXIS_NEGZ:
            default:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fInterA = vecInter.x;
                fInterB = vecInter.y;
                break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        return true;
    }
    return false;
}

bool CCollision::ProcessLineTriangle(const CColLine& line, const CollisionVector* aVectors, const CColTriangle& triangle, const CColTrianglePlane& plane, CColPoint& colPoint,
                                     float& fCollisionRatio, CStoredCollPoly* pStoredPoly)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
            case COLTRIANGLE_AXIS_POSX:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fInterA = vecInter.y;
                fInterB = vecInter.z;
                break;
            case COLTRIANGLE_AXIS_NEGX:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fInterA = vecInter.y;
                fInterB = vecInter.z;
                break;
            case COLTRIANGLE_AXIS_POSY:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fInterA = vecInter.z;
                fInterB = vecInter.x;
                break;
            case COLTRIANGLE_AXIS_NEGY:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fInterA = vecInter.z;
                fInterB = vecInter.x;
                break;
            case COLTRIANGLE_AXIS_POSZ:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fInterA = vecInter.x;
                fInterB = vecInter.y;
                break;
            case COLTRIANGLE_AXIS_NEGZ:
            default:
                fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
                fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
                fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
                fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
                fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
                fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
                fInterA = vecInter.x;
                fInterB = vecInter.y;
                break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        if (t < fCollisionRatio)
        {
            colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
            colPoint.SetNormal(normal);
            colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
            colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingB(triangle.m_nLighting);
            colPoint.SetSurfaceTypeA(0);
            colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingA(0);
            colPoint.SetDepth(0.0f);

            if (pStoredPoly)
            {
                DecompressTranslationVector(pStoredPoly->V1, aVectors[triangle.m_nIndex1]);
                DecompressTranslationVector(pStoredPoly->V2, aVectors[triangle.m_nIndex2]);
                DecompressTranslationVector(pStoredPoly->V3, aVectors[triangle.m_nIndex3]);
                pStoredPoly->bValidPolyStored = true;
                pStoredPoly->lighting = triangle.m_nLighting;
            }

            fCollisionRatio = t;
            return true;
        }
    }
    return false;
}

bool CCollision::TestLineOfSight(const CColLine& line, const CMatrix& mat, CColModel& colModel, bool bSeeThroughStuff, bool bShootThroughStuff)
{
    CCollisionData* pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    CMatrix matTransform;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        if (TestLineSphere(lineTransform, pColData->m_pSphereArray[i]))
            return true;
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)))
            continue;

        if (TestLineBox(lineTransform, pColData->m_pBoxArray[i]))
            return true;
    }

    CalculateTrianglePlanes(pColData);

    // optimisation: only the triangles the tree finds along the line, in the same order
    const CColTriangleBvh* pBvh = pColData->GetTriangleBvh();
    int32 nTriangles = pBvh ? pBvh->FindNearLine(lineTransform, s_aNearTriangles) : pColData->m_nNoOfTriangles;
    for (int32 k = 0; k < nTriangles; k++)
    {
        int32 i = pBvh ? s_aNearTriangles[k] : k;
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)))
            continue;

        if (TestLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i]))
            return true;
    }
    return false;
}

bool CCollision::ProcessLineOfSight(const CColLine& line, const CMatrix& mat, CColModel& colModel, CColPoint& colPoint, float& fCollisionRatio, bool bSeeThroughStuff,
                                    bool bShootThroughStuff, float fGrowth)
{
    CMatrix matTransform;
    CCollisionData* pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    CBox box = colModel.GetBoundBox();
    box.m_vecMin -= CVector(fGrowth, fGrowth, fGrowth);
    box.m_vecMax += CVector(fGrowth, fGrowth, fGrowth);
    if (!TestLineBox(lineTransform, box))
        return false;

    float fRatio = fCollisionRatio;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        CColSphere sphere = pColData->m_pSphereArray[i];
        sphere.m_fRadius += fGrowth;
        ProcessLineSphere(lineTransform, sphere, colPoint, fRatio);
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(lineTransform, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);

    const CColTriangleBvh* pBvh = pColData->GetTriangleBvh();
    int32 nTriangles = pBvh ? pBvh->FindNearLine(lineTransform, s_aNearTriangles) : pColData->m_nNoOfTriangles;
    for (int32 k = 0; k < nTriangles; k++)
    {
        int32 i = pBvh ? s_aNearTriangles[k] : k;
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        ProcessLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, NULL);
    }

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CCollision::ProcessVerticalLine(const CColLine& Line, const CMatrix& mat, CColModel& colModel, CColPoint& colPoint, float& fCollisionRatio, bool bSeeThroughStuff,
                                     bool bShootThroughStuff, CStoredCollPoly* pStoredPoly)
{
    CCollisionData* pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    CStoredCollPoly TempStoredPoly;
    float DeltaX, DeltaY, DeltaZ;
    CColLine TempLine;
    int32 i;

    DeltaX = Line.m_vecStart.x - mat.tx;
    DeltaY = Line.m_vecStart.y - mat.ty;
    DeltaZ = Line.m_vecStart.z - mat.tz;
    TempLine.m_vecStart.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecStart.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecStart.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    DeltaX = Line.m_vecEnd.x - mat.tx;
    DeltaY = Line.m_vecEnd.y - mat.ty;
    DeltaZ = Line.m_vecEnd.z - mat.tz;
    TempLine.m_vecEnd.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecEnd.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecEnd.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    if (!TestLineBox(TempLine, colModel.GetBoundBox()))
        return false;

    float fRatio = fCollisionRatio;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(TempLine, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(TempLine, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);
    TempStoredPoly.bValidPolyStored = false;

    const CColTriangleBvh* pBvh = pColData->GetTriangleBvh();
    int32 nTriangles = pBvh ? pBvh->FindNearLine(TempLine, s_aNearTriangles) : pColData->m_nNoOfTriangles;
    for (int32 k = 0; k < nTriangles; k++)
    {
        i = pBvh ? s_aNearTriangles[k] : k;
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        ProcessLineTriangle(TempLine, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, &TempStoredPoly);
    }

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        if (TempStoredPoly.bValidPolyStored && pStoredPoly)
        {
            *pStoredPoly = TempStoredPoly;
            pStoredPoly->V1 = mat * pStoredPoly->V1;
            pStoredPoly->V2 = mat * pStoredPoly->V2;
            pStoredPoly->V3 = mat * pStoredPoly->V3;
        }
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

// the axis aligned box, in the matrix's target space, around the box taken there, padded for rounding
static void GetLooseBoxInSpace(const CMatrix& mat, const CBox& box, CBox& result)
{
    CVector centre = (box.m_vecMin + box.m_vecMax) * 0.5f;
    CVector extent = (box.m_vecMax - box.m_vecMin) * 0.5f;
    CVector newCentre = mat * centre;
    CVector newExtent(CMaths::Abs(mat.xx) * extent.x + CMaths::Abs(mat.xy) * extent.y + CMaths::Abs(mat.xz) * extent.z + 0.01f,
                      CMaths::Abs(mat.yx) * extent.x + CMaths::Abs(mat.yy) * extent.y + CMaths::Abs(mat.yz) * extent.z + 0.01f,
                      CMaths::Abs(mat.zx) * extent.x + CMaths::Abs(mat.zy) * extent.y + CMaths::Abs(mat.zz) * extent.z + 0.01f);
    result.m_vecMin = newCentre - newExtent;
    result.m_vecMax = newCentre + newExtent;
}

// TestSphereBox in the other space compares the sphere's own box there, which a sphere of sqrt(3) times the radius holds
static bool TestLooseSphereBox(const CSphere& sphere, const CBox& box)
{
    float fRadius = sphere.m_fRadius * 1.7321f;
    const CVector& centre = sphere.m_vecCentre;
    return centre.x + fRadius >= box.m_vecMin.x && centre.x - fRadius <= box.m_vecMax.x && centre.y + fRadius >= box.m_vecMin.y && centre.y - fRadius <= box.m_vecMax.y &&
           centre.z + fRadius >= box.m_vecMin.z && centre.z - fRadius <= box.m_vecMax.z;
}

// moves the spheres that pass the loose test into the other space and keeps the ones touching box there, returns how
// many. Only the kept ones are written to aOut
// optimisation: four spheres at a time with sse, the same operations in the same order as the plain loop
static int32 FilterSpheres(const CColSphere* aSpheres, int32 nSpheres, const CMatrix& mat, bool bLoose, const CBox& looseBox, const CBox& box, CColSphere* aOut, int32* aIndices)
{
    // fix: aOut has room for so many, a model with more wrote past it. The rest don't touch
    nSpheres = MIN(nSpheres, MAX_COLMODEL_TEST_SPHERES);
    int32 n = 0;
    int32 i = 0;
#ifdef SIMD_SSE2
    const __m128 vLooseMul = _mm_set1_ps(1.7321f);
    for (; i + 4 <= nSpheres; i += 4)
    {
        const CColSphere* s = &aSpheres[i];
        __m128 cx = _mm_setr_ps(s[0].m_vecCentre.x, s[1].m_vecCentre.x, s[2].m_vecCentre.x, s[3].m_vecCentre.x);
        __m128 cy = _mm_setr_ps(s[0].m_vecCentre.y, s[1].m_vecCentre.y, s[2].m_vecCentre.y, s[3].m_vecCentre.y);
        __m128 cz = _mm_setr_ps(s[0].m_vecCentre.z, s[1].m_vecCentre.z, s[2].m_vecCentre.z, s[3].m_vecCentre.z);
        __m128 r = _mm_setr_ps(s[0].m_fRadius, s[1].m_fRadius, s[2].m_fRadius, s[3].m_fRadius);

        __m128 vPass = _mm_castsi128_ps(_mm_set1_epi32(-1));
        if (bLoose)
        {
            __m128 lr = _mm_mul_ps(r, vLooseMul);
            vPass = _mm_and_ps(_mm_cmpge_ps(_mm_add_ps(cx, lr), _mm_set1_ps(looseBox.m_vecMin.x)), _mm_cmple_ps(_mm_sub_ps(cx, lr), _mm_set1_ps(looseBox.m_vecMax.x)));
            vPass = _mm_and_ps(vPass,
                               _mm_and_ps(_mm_cmpge_ps(_mm_add_ps(cy, lr), _mm_set1_ps(looseBox.m_vecMin.y)), _mm_cmple_ps(_mm_sub_ps(cy, lr), _mm_set1_ps(looseBox.m_vecMax.y))));
            vPass = _mm_and_ps(vPass,
                               _mm_and_ps(_mm_cmpge_ps(_mm_add_ps(cz, lr), _mm_set1_ps(looseBox.m_vecMin.z)), _mm_cmple_ps(_mm_sub_ps(cz, lr), _mm_set1_ps(looseBox.m_vecMax.z))));
            if (_mm_movemask_ps(vPass) == 0)
                continue;
        }

        __m128 tx =
            _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(mat.xx), cx), _mm_mul_ps(_mm_set1_ps(mat.xy), cy)), _mm_mul_ps(_mm_set1_ps(mat.xz), cz)), _mm_set1_ps(mat.tx));
        __m128 ty =
            _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(mat.yx), cx), _mm_mul_ps(_mm_set1_ps(mat.yy), cy)), _mm_mul_ps(_mm_set1_ps(mat.yz), cz)), _mm_set1_ps(mat.ty));
        __m128 tz =
            _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(mat.zx), cx), _mm_mul_ps(_mm_set1_ps(mat.zy), cy)), _mm_mul_ps(_mm_set1_ps(mat.zz), cz)), _mm_set1_ps(mat.tz));

        // TestSphereBox's rejections, a nan rejects nothing there either
        __m128 vOut = _mm_or_ps(_mm_cmplt_ps(_mm_add_ps(tx, r), _mm_set1_ps(box.m_vecMin.x)), _mm_cmpgt_ps(_mm_sub_ps(tx, r), _mm_set1_ps(box.m_vecMax.x)));
        vOut = _mm_or_ps(vOut, _mm_or_ps(_mm_cmplt_ps(_mm_add_ps(r, ty), _mm_set1_ps(box.m_vecMin.y)), _mm_cmpgt_ps(_mm_sub_ps(ty, r), _mm_set1_ps(box.m_vecMax.y))));
        vOut = _mm_or_ps(vOut, _mm_or_ps(_mm_cmplt_ps(_mm_add_ps(r, tz), _mm_set1_ps(box.m_vecMin.z)), _mm_cmpgt_ps(_mm_sub_ps(tz, r), _mm_set1_ps(box.m_vecMax.z))));
        int32 nKeep = _mm_movemask_ps(_mm_andnot_ps(vOut, vPass));
        if (nKeep == 0)
            continue;

        alignas(16) float afX[4], afY[4], afZ[4];
        _mm_store_ps(afX, tx);
        _mm_store_ps(afY, ty);
        _mm_store_ps(afZ, tz);
        for (int32 k = 0; k < 4; k++)
        {
            if (!(nKeep & (1 << k)))
                continue;
            aOut[i + k].m_fRadius = s[k].m_fRadius;
            aOut[i + k].m_vecCentre = CVector(afX[k], afY[k], afZ[k]);
            aOut[i + k].m_data = s[k].m_data;
            aIndices[n++] = i + k;
        }
    }
#endif
    for (; i < nSpheres; i++)
    {
        if (bLoose && !TestLooseSphereBox(aSpheres[i], looseBox))
            continue;
        aOut[i].m_fRadius = aSpheres[i].m_fRadius;
        aOut[i].m_vecCentre = mat * aSpheres[i].m_vecCentre;
        aOut[i].m_data = aSpheres[i].m_data;
        if (CCollision::TestSphereBox(aOut[i], box))
            aIndices[n++] = i;
    }
    return n;
}

SIMD_BEGIN

// Invert(matTo) * matFrom, from matFrom's space to matTo's
// optimisation: the same sums in the same order without the temporary matrices
static void GetMatrixBetween(const CMatrix& matTo, const CMatrix& matFrom, CMatrix& result)
{
    const CMatrix& f = matFrom;
    Vec4 right = Vec4::LoadColumn(&matTo.xx);
    Vec4 forward = Vec4::LoadColumn(&matTo.xy);
    Vec4 up = Vec4::LoadColumn(&matTo.xz);
    Vec4::Transpose3(right, forward, up);
    const Vec4 pos = (right * Vec4::Splat(matTo.tx) + forward * Vec4::Splat(matTo.ty) + up * Vec4::Splat(matTo.tz)) * Vec4::Splat(-1.0f);
    (right * Vec4::Splat(f.xx) + forward * Vec4::Splat(f.yx) + up * Vec4::Splat(f.zx)).Store4(&result.xx);
    (right * Vec4::Splat(f.xy) + forward * Vec4::Splat(f.yy) + up * Vec4::Splat(f.zy)).Store4(&result.xy);
    (right * Vec4::Splat(f.xz) + forward * Vec4::Splat(f.yz) + up * Vec4::Splat(f.zz)).Store4(&result.xz);
    (right * Vec4::Splat(f.tx) + forward * Vec4::Splat(f.ty) + up * Vec4::Splat(f.tz) + pos).Store4(&result.tx);
}

SIMD_END

static void GrowBox(CBox& box, const CVector& point, float radius)
{
    box.m_vecMin.x = CMaths::Min(box.m_vecMin.x, point.x - radius);
    box.m_vecMin.y = CMaths::Min(box.m_vecMin.y, point.y - radius);
    box.m_vecMin.z = CMaths::Min(box.m_vecMin.z, point.z - radius);
    box.m_vecMax.x = CMaths::Max(box.m_vecMax.x, point.x + radius);
    box.m_vecMax.y = CMaths::Max(box.m_vecMax.y, point.y + radius);
    box.m_vecMax.z = CMaths::Max(box.m_vecMax.z, point.z + radius);
}

static void ShrinkBox(CBox& box, const CBox& other)
{
    box.m_vecMin.x = CMaths::Max(box.m_vecMin.x, other.m_vecMin.x);
    box.m_vecMin.y = CMaths::Max(box.m_vecMin.y, other.m_vecMin.y);
    box.m_vecMin.z = CMaths::Max(box.m_vecMin.z, other.m_vecMin.z);
    box.m_vecMax.x = CMaths::Min(box.m_vecMax.x, other.m_vecMax.x);
    box.m_vecMax.y = CMaths::Min(box.m_vecMax.y, other.m_vecMax.y);
    box.m_vecMax.z = CMaths::Min(box.m_vecMax.z, other.m_vecMax.z);
}

static CBox GetSphereBox(const CSphere& sphere)
{
    const CVector& centre = sphere.m_vecCentre;
    float fRadius = sphere.m_fRadius;
    CBox box;
    box.m_vecMin = CVector(centre.x - fRadius, centre.y - fRadius, centre.z - fRadius);
    box.m_vecMax = CVector(centre.x + fRadius, centre.y + fRadius, centre.z + fRadius);
    return box;
}

bool CCollision::IsAnythingNear(CColModel& colModel, const CColSphere& sphere)
{
    CCollisionData* pColData = colModel.GetCollisionData();
    if (!pColData || !TestSphereBox(sphere, colModel.GetBoundBox()))
        return false;
    if (pColData->m_useDisksNotLines)
        return true;
    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (TestSphereSphere(sphere, pColData->m_pSphereArray[i]))
            return true;
    }
    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (TestSphereBox(sphere, pColData->m_pBoxArray[i]))
            return true;
    }
    if (pColData->m_nNoOfTriangles == 0)
        return false;
    CalculateTrianglePlanes(pColData);
    const CColTriangleBvh* pBvh = pColData->GetTriangleBvh();
    const int32 nTriangles = pBvh ? pBvh->FindNearSphere(sphere, s_aNearTriangles) : pColData->m_nNoOfTriangles;
    for (int32 k = 0; k < nTriangles; k++)
    {
        const int32 i = pBvh ? s_aNearTriangles[k] : k;
        if (TestSphereTriangle(sphere, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i]))
            return true;
    }
    return false;
}

static CBox GetReach(const CColSphere* aSpheres, const int32* aIndices, int32 nIndices)
{
    CBox reach;
    reach.m_vecMin = CVector(1.0e24f, 1.0e24f, 1.0e24f);
    reach.m_vecMax = CVector(-1.0e24f, -1.0e24f, -1.0e24f);
    for (int32 i = 0; i < nIndices; i++)
        GrowBox(reach, aSpheres[aIndices[i]].m_vecCentre, aSpheres[aIndices[i]].m_fRadius + TRIANGLE_REACH_SLACK);
    return reach;
}

int32 CCollision::ProcessColModels(const CMatrix& matA, const CColModelView& colModelA, const CMatrix& matB, const CColModelView& colModelB, CColPoint* aColPoints,
                                   CColPoint* aLineColPoints, float* aLineRatios, bool bReturnAllCollisions)
{
    ZoneScopedN("CCollision::ProcessColModels");
    CColSphere aSpheresA[MAX_COLMODEL_TEST_SPHERES];
    CColSphere aSpheresB[MAX_COLMODEL_TEST_SPHERES];
    CColLine aLinesA[MAX_COLMODEL_TEST_LINES];
    int32 aSphereIndicesA[MAX_COLMODEL_TEST_SPHERES];
    int32 aSphereIndicesB[MAX_COLMODEL_TEST_SPHERES];
    int32 aBoxIndicesA[MAX_COLMODEL_TEST_BOXES];
    int32 aBoxIndicesB[MAX_COLMODEL_TEST_BOXES];
    int32 aTriangleIndicesA[MAX_COLMODEL_TEST_TRIANGLES];
    int32 aTriangleIndicesB[MAX_COLMODEL_TEST_TRIANGLES];
    int32 aLineIndicesA[MAX_COLMODEL_TEST_LINES];
    bool aCollided[MAX_COLMODEL_TEST_LINES];
    CMatrix matAB;
    CMatrix matBA;

    CColSphere* pSphere;

    CCollisionData* pColDataA = colModelA.m_pColData;
    CCollisionData* pColDataB = colModelB.m_pColData;
    // two of one model: the original leaves both without disks, the count is the model's
    const int32 nNoOfDisksB = pColDataA == pColDataB ? colModelA.m_nNoOfLines : colModelB.m_nNoOfLines;

    bool bCollided = false;
    int32 i, j;

    if (pColDataA == NULL || pColDataB == NULL)
        return 0;

    GetMatrixBetween(matB, matA, matAB);

    CColSphere sphereBoundA;
    sphereBoundA.m_fRadius = colModelA.GetBoundSphere().m_fRadius;
    sphereBoundA.m_vecCentre = matAB * colModelA.GetBoundSphere().m_vecCentre;

    if (!TestSphereBox(sphereBoundA, colModelB.GetBoundBox()))
        return 0;

    GetMatrixBetween(matA, matB, matBA);

    // optimisation: only the spheres that can reach the other model's box are moved into its space and tested there,
    // the others are left out by a looser test in their own space, worth it for a model of many spheres. Only the chosen
    // ones are read after this
    const int32 LOOSE_TEST_MIN_SPHERES = 5;
    bool bLooseA = pColDataA->m_nNoOfSpheres >= LOOSE_TEST_MIN_SPHERES;
    bool bLooseB = pColDataB->m_nNoOfSpheres >= LOOSE_TEST_MIN_SPHERES;
    CBox boxBInA, boxAInB;
    if (bLooseA)
        GetLooseBoxInSpace(matBA, colModelB.GetBoundBox(), boxBInA);
    if (bLooseB)
        GetLooseBoxInSpace(matAB, colModelA.GetBoundBox(), boxAInB);

    int32 nNoOfSphereIndicesA = FilterSpheres(pColDataA->m_pSphereArray, pColDataA->m_nNoOfSpheres, matAB, bLooseA, boxBInA, colModelB.GetBoundBox(), aSpheresA, aSphereIndicesA);

    // optimisation: B's spheres only meet A's spheres, lines, disks, boxes and triangles
    if (nNoOfSphereIndicesA == 0 && colModelA.m_nNoOfLines == 0 && !pColDataA->m_useDisksNotLines && pColDataA->m_nNoOfBoxes == 0 && colModelA.m_nNoOfTriangles == 0)
        return 0;

    int32 nNoOfSphereIndicesB = FilterSpheres(pColDataB->m_pSphereArray, pColDataB->m_nNoOfSpheres, matBA, bLooseB, boxAInB, colModelA.GetBoundBox(), aSpheresB, aSphereIndicesB);

    if (nNoOfSphereIndicesA == 0 && colModelA.m_nNoOfLines == 0 && nNoOfSphereIndicesB == 0)
        return 0;

    int32 nNoOfDiskIndicesB = 0;
    if (pColDataB->m_useDisksNotLines && nNoOfDisksB)
    {
        // the disks go after the spheres, as indices past the sphere count
        for (i = 0; i < nNoOfDisksB && i + pColDataB->m_nNoOfSpheres < MAX_COLMODEL_TEST_SPHERES; i++)
        {
            CColSphere& disk = aSpheresB[i + pColDataB->m_nNoOfSpheres];
            disk.m_fRadius = pColDataB->m_pDiskArray[i].m_fRadius;
            disk.m_vecCentre = matBA * pColDataB->m_pDiskArray[i].m_vecCentre;
            disk.m_data = pColDataB->m_pDiskArray[i].m_data;

            if (nNoOfSphereIndicesB < MAX_COLMODEL_TEST_SPHERES && TestSphereBox(disk, colModelA.GetBoundBox()))
            {
                aSphereIndicesB[nNoOfSphereIndicesB] = i + pColDataB->m_nNoOfSpheres;
                nNoOfSphereIndicesB++;
                nNoOfDiskIndicesB++;
            }
        }
    }

    // optimisation: B's triangles are only looked for around A's chosen spheres and its lines, its bound sphere is much
    // bigger. Not for disks, a triangle near the bound alone still resets their ratios
    CBox boxNearA = GetSphereBox(sphereBoundA);
    if (!pColDataA->m_useDisksNotLines)
    {
        CBox reach = GetReach(aSpheresA, aSphereIndicesA, nNoOfSphereIndicesA);
        for (i = 0; i < colModelA.m_nNoOfLines; i++)
        {
            GrowBox(reach, matAB * colModelA.m_pLineArray[i].m_vecStart, TRIANGLE_REACH_SLACK);
            GrowBox(reach, matAB * colModelA.m_pLineArray[i].m_vecEnd, TRIANGLE_REACH_SLACK);
        }
        ShrinkBox(boxNearA, reach);
    }

    int32 nNoOfBoxIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfBoxes; i++)
    {
        if (TestSphereBox(sphereBoundA, pColDataB->m_pBoxArray[i]))
        {
            aBoxIndicesB[nNoOfBoxIndicesB] = i;
            nNoOfBoxIndicesB++;

            if (nNoOfBoxIndicesB >= MAX_COLMODEL_TEST_BOXES)
                break;
        }
    }

    if (colModelB.m_nNoOfTriangles)
        CalculateTrianglePlanes(pColDataB);
    CColTrianglePlane* pPlanesB = pColDataB->m_pTrianglePlaneArray;

    int32 nNoOfTriangleIndicesB = 0;
    if (colModelB.m_nNoOfTriangles)
    {
        const CColTriangleBvh* pBvh = pColDataB->GetTriangleBvh();
        if (pColDataB->m_useColModelSections && pBvh)
        {
            // optimisation: the tree's triangles near the sphere, taken section by section as the walk below takes them.
            // The game's files have the sections last to first
            int32 nNear = pBvh->FindNearBox(boxNearA.m_vecMin, boxNearA.m_vecMax, s_aNearTriangles);
            for (i = 0; i < pColDataB->GetNoOfColModelSections() && nNear > 0 && nNoOfTriangleIndicesB < MAX_COLMODEL_TEST_TRIANGLES - 1; i++)
            {
                const CColModelSection& section = pColDataB->GetColModelSection(i);
                int32 k = (int32)(std::lower_bound(s_aNearTriangles, s_aNearTriangles + nNear, section.startIndex) - s_aNearTriangles);
                if (k == nNear || s_aNearTriangles[k] > section.endIndex || !TestSphereBox(sphereBoundA, section.bb))
                    continue;

                for (; k < nNear && s_aNearTriangles[k] <= section.endIndex; k++)
                {
                    j = s_aNearTriangles[k];
                    if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[j], pColDataB->m_pTrianglePlaneArray[j]))
                    {
                        aTriangleIndicesB[nNoOfTriangleIndicesB] = j;
                        nNoOfTriangleIndicesB++;

                        if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                            break;
                    }
                }
            }
        }
        else if (pColDataB->m_useColModelSections)
        {
            for (i = 0; i < pColDataB->GetNoOfColModelSections(); i++)
            {
                const CColModelSection& section = pColDataB->GetColModelSection(i);
                if (TestSphereBox(sphereBoundA, section.bb))
                {
                    for (j = section.startIndex; j <= section.endIndex; j++)
                    {
                        if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[j], pColDataB->m_pTrianglePlaneArray[j]))
                        {
                            aTriangleIndicesB[nNoOfTriangleIndicesB] = j;
                            nNoOfTriangleIndicesB++;

                            if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                                break;
                        }
                    }
                }
            }
        }
        else if (pBvh)
        {
            int32 nNear = pBvh->FindNearBox(boxNearA.m_vecMin, boxNearA.m_vecMax, s_aNearTriangles);
            for (int32 k = 0; k < nNear; k++)
            {
                i = s_aNearTriangles[k];
                if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[i], pColDataB->m_pTrianglePlaneArray[i]))
                {
                    aTriangleIndicesB[nNoOfTriangleIndicesB] = i;
                    nNoOfTriangleIndicesB++;

                    if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                        break;
                }
            }
        }
        else
        {
            for (i = 0; i < colModelB.m_nNoOfTriangles; i++)
            {
                if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[i], pColDataB->m_pTrianglePlaneArray[i]))
                {
                    aTriangleIndicesB[nNoOfTriangleIndicesB] = i;
                    nNoOfTriangleIndicesB++;

                    if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                        break;
                }
            }
        }
    }

    if (nNoOfSphereIndicesB == 0 && nNoOfBoxIndicesB == 0 && nNoOfTriangleIndicesB == 0)
        return 0;

    int32 nNoOfCollisions = 0;
    aColPoints[nNoOfCollisions].SetDepth(-1.0f);

    for (j = 0; j < nNoOfSphereIndicesA; j++)
    {
        bCollided = false;
        pSphere = &pColDataA->m_pSphereArray[aSphereIndicesA[j]];
        float fDistanceSqr = 1.0e24f;

        for (i = 0; i < nNoOfSphereIndicesB; i++)
        {
            if (aSphereIndicesB[i] < pColDataB->m_nNoOfSpheres)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]], aColPoints[nNoOfCollisions], fDistanceSqr))
                    bCollided = true;
            }
            else if (pColDataB->m_useDisksNotLines && nNoOfDisksB)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pDiskArray[aSphereIndicesB[i] - pColDataB->m_nNoOfSpheres], aColPoints[nNoOfCollisions],
                                        fDistanceSqr))
                    bCollided = true;
            }
        }

        for (i = 0; i < nNoOfBoxIndicesB; i++)
        {
            if (ProcessSphereBox(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]], aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 && nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        for (i = 0; i < nNoOfTriangleIndicesB; i++)
        {
            if (ProcessSphereTriangle(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                      pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]], aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 && nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        if (bCollided)
        {
            if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                nNoOfCollisions++;
            else
                break;

            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
        }
    }

    if (pColDataA->m_useDisksNotLines)
    {
        CVector vecTemp;
        CVector vecTempColPt, vecTempColNorm;
        float fWheelOffsetCalc;

        for (int32 k = 0; k < colModelA.m_nNoOfLines; k++)
            pColDataA->m_pDiskArray[k].m_vecCentre.z = aLineRatios[k];

        for (i = 0; i < colModelA.m_nNoOfLines; i++)
        {
            aSpheresA[i].m_fRadius = pColDataA->m_pDiskArray[i].m_fRadius;
            aSpheresA[i].m_vecCentre = matAB * pColDataA->m_pDiskArray[i].m_vecCentre;
            aSpheresA[i].m_data = pColDataA->m_pDiskArray[i].m_data;
        }

        for (i = 0; i < colModelA.m_nNoOfLines; i++)
        {
            aCollided[i] = false;
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            if (TestSphereBox(aSpheresA[i], colModelB.GetBoundBox()))
            {
                pSphere = &pColDataA->m_pDiskArray[i];
                bCollided = false;
                float fDistanceSqr = 1.0e24f;
                float fCollisionDistSqr = 1.0e24f;

                for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
                {
                    if (ProcessSphereSphere(aSpheresA[i], pColDataB->m_pSphereArray[aSphereIndicesB[j]], aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                        vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                        fWheelOffsetCalc =
                            pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius - (vecTempColPt.y * vecTempColPt.y) - (vecTempColPt.x * vecTempColPt.x);
                        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                        if (fWheelOffsetCalc >= aLineRatios[i])
                        {
                            aCollided[i] = true;
                            aLineRatios[i] = fWheelOffsetCalc;
                            aLineColPoints[i] = aColPoints[nNoOfCollisions];
                            aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                            aLineColPoints[i].SetDataA(pSphere->m_data);
                        }
                        fDistanceSqr = 1.0e24f;
                    }
                }

                for (j = 0; j < nNoOfBoxIndicesB; j++)
                {
                    if (ProcessSphereBox(aSpheresA[i], pColDataB->m_pBoxArray[aBoxIndicesB[j]], aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        if (vecTempColPt.z < pColDataA->m_pDiskArray[i].m_vecCentre.z && vecTempColNorm.z > 0.5f)
                        {
                            vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                            vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                            fWheelOffsetCalc =
                                pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius - vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                            fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                            if (fWheelOffsetCalc >= aLineRatios[i])
                            {
                                if (fWheelOffsetCalc - aLineRatios[i] > pColDataA->m_pDiskArray[i].m_fRadius * DISK_MOVEMENT_HIT)
                                {
                                    fCollisionDistSqr = fDistanceSqr;
                                    bCollided = true;
                                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                                }

                                aCollided[i] = true;
                                aLineRatios[i] = fWheelOffsetCalc;
                                aLineColPoints[i] = aColPoints[nNoOfCollisions];
                                aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                                aLineColPoints[i].SetDataA(pSphere->m_data);
                            }
                        }
                        else if (fDistanceSqr < fCollisionDistSqr)
                        {
                            fCollisionDistSqr = fDistanceSqr;
                            bCollided = true;
                            aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                        }
                    }
                    fDistanceSqr = 1.0e24f;
                }

                CColPoint tempTriCol = aColPoints[nNoOfCollisions];
                for (j = 0; j < nNoOfTriangleIndicesB; j++)
                {
                    tempTriCol.SetDepth(-1.0f);
                    if (ProcessSphereTriangle(aSpheresA[i], pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[aTriangleIndicesB[j]],
                                              pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[j]], tempTriCol, fDistanceSqr))
                    {
                        pPlanesB[aTriangleIndicesB[j]].GetNormal(vecTemp);
                        if (vecTemp.z > 0.3f && matB.GetUp().z > 0.9f)
                            tempTriCol.SetNormal(vecTemp);

                        if (ProcessDiscCollision(tempTriCol, matBA, pColDataA->m_pDiskArray[i], aColPoints[nNoOfCollisions], aCollided[i], aLineRatios[i], aLineColPoints[i]))
                            bCollided = true;
                    }
                }

                if (bCollided && nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }

                if (aCollided[i])
                {
                    aLineColPoints[i].GetPosition() = matB * aLineColPoints[i].GetPosition();
                    aLineColPoints[i].GetNormal() = Multiply3x3(matB, aLineColPoints[i].GetNormal());
                }
                else
                    aLineRatios[i] = -1.0e8f;
            }
        }
    }
    else
    {
        for (i = 0; i < colModelA.m_nNoOfLines; i++)
        {
            aLinesA[i].m_vecStart = matAB * colModelA.m_pLineArray[i].m_vecStart;
            aLinesA[i].m_vecEnd = matAB * colModelA.m_pLineArray[i].m_vecEnd;
        }

        int32 nNoOfLineIndicesA = 0;
        for (i = 0; i < colModelA.m_nNoOfLines; i++)
        {
            aLineIndicesA[nNoOfLineIndicesA] = i;
            nNoOfLineIndicesA++;
        }

        for (j = 0; j < nNoOfLineIndicesA; j++)
        {
            aCollided[j] = false;

            for (i = 0; i < nNoOfSphereIndicesB - nNoOfDiskIndicesB; i++)
            {
                if (ProcessLineSphere(aLinesA[aLineIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]], aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfBoxIndicesB; i++)
            {
                if (ProcessLineBox(aLinesA[aLineIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]], aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfTriangleIndicesB; i++)
            {
                if (ProcessLineTriangle(aLinesA[aLineIndicesA[j]], pColDataB->m_pTriCompressedVectorArray, pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                        pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]], aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]], NULL))
                    aCollided[j] = true;
            }

            if (aCollided[j])
            {
                aLineColPoints[aLineIndicesA[j]].SetPosition(matB * aLineColPoints[aLineIndicesA[j]].GetPosition());
                aLineColPoints[aLineIndicesA[j]].SetNormal(Multiply3x3(matB, aLineColPoints[aLineIndicesA[j]].GetNormal()));
            }
        }
    }

    for (i = 0; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matB * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matB, aColPoints[i].GetNormal()));
    }

    int32 nNoOfTriangleIndicesA = 0;
    int32 nNoOfBoxIndicesA = 0;
    int32 nExtraCollisions = 0;

    if (nNoOfSphereIndicesB > 0 && (colModelA.m_nNoOfTriangles || pColDataA->m_nNoOfBoxes))
    {
        CColSphere sphereBoundB;
        sphereBoundB.m_fRadius = colModelB.GetBoundSphere().m_fRadius;
        sphereBoundB.m_vecCentre = matBA * colModelB.GetBoundSphere().m_vecCentre;

        if (colModelA.m_nNoOfTriangles)
        {
            CalculateTrianglePlanes(pColDataA);

            CBox boxNearB = GetSphereBox(sphereBoundB);
            ShrinkBox(boxNearB, GetReach(aSpheresB, aSphereIndicesB, nNoOfSphereIndicesB));
            const CColTriangleBvh* pBvhA = pColDataA->GetTriangleBvh();
            int32 nTrianglesA = pBvhA ? pBvhA->FindNearBox(boxNearB.m_vecMin, boxNearB.m_vecMax, s_aNearTriangles) : colModelA.m_nNoOfTriangles;
            for (int32 k = 0; k < nTrianglesA; k++)
            {
                i = pBvhA ? s_aNearTriangles[k] : k;
                if (TestSphereTriangle(sphereBoundB, pColDataA->m_pTriCompressedVectorArray, pColDataA->m_pTriangleArray[i], pColDataA->m_pTrianglePlaneArray[i]))
                {
                    aTriangleIndicesA[nNoOfTriangleIndicesA] = i;
                    nNoOfTriangleIndicesA++;

                    if (nNoOfTriangleIndicesA >= MAX_COLMODEL_TEST_TRIANGLES - 1)
                        break;
                }
            }
        }

        for (i = 0; i < pColDataA->m_nNoOfBoxes; i++)
        {
            if (TestSphereBox(sphereBoundB, pColDataA->m_pBoxArray[i]))
            {
                aBoxIndicesA[nNoOfBoxIndicesA] = i;
                nNoOfBoxIndicesA++;

                // fix: as the other loops, a model with more ran past the array
                if (nNoOfBoxIndicesA >= MAX_COLMODEL_TEST_BOXES)
                    break;
            }
        }

        if (nNoOfTriangleIndicesA)
        {
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                bCollided = false;

                for (i = 0; i < nNoOfTriangleIndicesA; i++)
                {
                    if (ProcessSphereTriangle(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pTriCompressedVectorArray, pColDataA->m_pTriangleArray[aTriangleIndicesA[i]],
                                              pColDataA->m_pTrianglePlaneArray[aTriangleIndicesA[i]], aColPoints[nNoOfCollisions], fDistanceSqr))
                        bCollided = true;
                }

                if (bCollided)
                {
                    aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                    if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        nNoOfCollisions++;
                        nExtraCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                    else
                        break;
                }
            }
        }

        if (nNoOfBoxIndicesA)
        {
            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                pSphere = &pColDataB->m_pSphereArray[aSphereIndicesB[j]];
                bCollided = false;

                for (i = 0; i < nNoOfBoxIndicesA; i++)
                {
                    if (ProcessSphereBox(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pBoxArray[aBoxIndicesA[i]], aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        bCollided = true;
                        aColPoints[nNoOfCollisions].SetDataA(pColDataA->m_pBoxArray[aBoxIndicesA[i]].m_data);
                        aColPoints[nNoOfCollisions].SetDataB(pSphere->m_data);
                        aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                        if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                        {
                            nNoOfCollisions++;
                            nExtraCollisions++;
                            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                        }
                        else
                            break;
                    }
                }
            }
        }
    }

    for (i = nNoOfCollisions - nExtraCollisions; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matA * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matA, aColPoints[i].GetNormal()));

        ColData tempData = aColPoints[i].GetDataA();
        aColPoints[i].SetDataA(aColPoints[i].GetDataB());
        aColPoints[i].SetDataB(tempData);
    }

    return nNoOfCollisions;
}

void CCollision::GetBoundingBoxFromTwoSpheres(CColBox* pBox, CColSphere* pA, CColSphere* pB)
{
    CVector* pPosA = &pA->m_vecCentre;
    CVector* pPosB = &pB->m_vecCentre;
    float rad = pA->m_fRadius;

    if (pPosA->x < pPosB->x)
    {
        pBox->m_vecMin.x = pPosA->x - rad;
        pBox->m_vecMax.x = pPosB->x + rad;
    }
    else
    {
        pBox->m_vecMin.x = pPosB->x - rad;
        pBox->m_vecMax.x = pPosA->x + rad;
    }

    if (pPosA->y < pPosB->y)
    {
        pBox->m_vecMin.y = pPosA->y - rad;
        pBox->m_vecMax.y = pPosB->y + rad;
    }
    else
    {
        pBox->m_vecMin.y = pPosB->y - rad;
        pBox->m_vecMax.y = pPosA->y + rad;
    }

    if (pPosA->z < pPosB->z)
    {
        pBox->m_vecMin.z = pPosA->z - rad;
        pBox->m_vecMax.z = pPosB->z + rad;
    }
    else
    {
        pBox->m_vecMin.z = pPosB->z - rad;
        pBox->m_vecMax.z = pPosA->z + rad;
    }
}

bool CCollision::CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB)
{
    CSector& Sector = CWorld::GetSector(X, Y);
    CPtrListSingleLink& List = Sector.GetOverlapBuildingPtrList();
    CPtrNode* pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    CVehicle* pVehicle = FindPlayerVehicle();
    bool bCheckFlyingStuff = pVehicle && pVehicle->m_nPhysicalFlags.bFlyer;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (bCheckFlyingStuff && pEntity->DoesNotCollideWithFlyers())
                continue;

            if (CWorld::pIgnoreEntity != pEntity)
            {
                sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                if (TestSphereSphere(*pSph, sph))
                {
                    if (SphereCastVsEntity(pA, pB, pEntity))
                        bCollided = true;
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::IsThisVehicleSittingOnMe(CVehicle* pVehicleMe, CVehicle* pVehicleTest)
{
    if (pVehicleMe && pVehicleTest)
    {
        if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            CAutomobile* pAuto = (CAutomobile*)pVehicleTest;
            for (int32 i = 0; i < 4; i++)
            {
                if (pAuto->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
        else if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CBike* pBike = (CBike*)pVehicleTest;
            for (int32 i = 0; i < 4; i++)
            {
                if (pBike->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
    }
    return false;
}

bool CCollision::CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB, CVector* pMyVel)
{
    CRepeatSector& SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink& List = SectorR.GetOverlapVehiclePtrList();
    CPtrNode* pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    static CEntity* gpLastSittingOnEntity = NULL;
    static int32 gFramesSittingOnTimeOut = 0;
    static const int32 gFramesToConsiderSittingOnStillTrue = 30;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (CWorld::pIgnoreEntity != pEntity)
            {
                bool bIsPossiblySittingOnMyVehicle = IsThisVehicleSittingOnMe((CVehicle*)CWorld::pIgnoreEntity, (CVehicle*)pEntity);

                if (!bIsPossiblySittingOnMyVehicle)
                {
                    if (gpLastSittingOnEntity != pEntity)
                    {
                        if (pMyVel)
                        {
                            CVehicle* pVehicle = (CVehicle*)pEntity;
                            CVector relVel = *pMyVel - pVehicle->GetMoveSpeed();
                            if (relVel.MagnitudeSqr() < relVelCamCollisionVehiclesSqr)
                            {
                                sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                                if (TestSphereSphere(*pSph, sph))
                                {
                                    if (SphereCastVsEntity(pA, pB, pEntity))
                                        bCollided = true;
                                }
                            }
                        }
                        else
                        {
                            sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                            if (TestSphereSphere(*pSph, sph))
                            {
                                if (SphereCastVsEntity(pA, pB, pEntity))
                                    bCollided = true;
                            }
                        }
                    }
                    else
                    {
                        if (gFramesSittingOnTimeOut-- == 0)
                            gpLastSittingOnEntity = NULL;
                    }
                }
                else
                {
                    gpLastSittingOnEntity = pEntity;
                    gFramesSittingOnTimeOut = gFramesToConsiderSittingOnStillTrue;
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionObjects(int32 X, int32 Y, CColBox* pBox, CColSphere* pSph, CColSphere* pA, CColSphere* pB)
{
    CRepeatSector& SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink& List = SectorR.GetOverlapObjectPtrList();
    CPtrNode* pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            // sa-mp: attached objects never block the camera (0x41ab78)
            if (pNetGame && ((CPhysical*)pEntity)->m_pAttachToEntity)
                continue;

            if (!CWorld::CameraToIgnoreThisObject(pEntity))
            {
                if (CWorld::pIgnoreEntity != pEntity)
                {
                    sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                    if (TestSphereSphere(*pSph, sph))
                    {
                        if (SphereCastVsEntity(pA, pB, pEntity))
                            bCollided = true;
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionPeds(int32 X, int32 Y, CVector* pPos, CVector* pNorm, float* pNearestDist)
{
    CRepeatSector& SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink& List = SectorR.GetOverlapPedPtrList();
    CPtrNode* pNode = List.GetHeadPtr();
    bool bCollided = false;

    float pedCylWidthSqr = CMaths::Sqr(gPedCylinderWidth);

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetIsVisible() && CWorld::pIgnoreEntity != pEntity)
            {
                CPed* pPed = (CPed*)pEntity;
                if (!pPed->IsPlayer())
                {
                    CVector d = *pPos - pPed->GetBoundCentre();

                    float delta = d.x * d.x + d.y * d.y;
                    if (delta < pedCylWidthSqr)
                    {
                        float distanceToPed = GetNearestDistanceOfPedSphereToCameraNearClip(pPed);
                        if (distanceToPed <= 0.0f && gNumEntitiesSetInvisible < MAX_MADE_INVISIBLE_ENTITIES)
                        {
                            gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pPed;
                            pPed->RegisterReference(&gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                            gNumEntitiesSetInvisible++;

                            CTaskSimpleHoldEntity* pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
                            if (pTaskHold && pTaskHold->GetEntityBeingHeld())
                            {
                                CEntity* pHeld = pTaskHold->GetEntityBeingHeld();
                                if (pHeld->GetIsVisible() && gNumEntitiesSetInvisible < MAX_MADE_INVISIBLE_ENTITIES)
                                {
                                    pHeld->SetIsVisible(false);
                                    gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pHeld;
                                    pHeld->RegisterReference(&gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                                    gNumEntitiesSetInvisible++;
                                }
                            }
                            pPed->SetIsVisible(false);
                            bCollided = true;
                        }
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::BuildCacheOfCameraCollision(CColSphere* pA, CColSphere* pB)
{
    CColBox bBox;

    GetBoundingBoxFromTwoSpheres(&bBox, pA, pB);

    CColSphere bSph;
    CVector d = bBox.m_vecMax - bBox.m_vecMin;
    CVector c = bBox.m_vecMin + d * 0.5f;
    float rad = d.Magnitude() * 0.5f;
    bSph.Set(rad, c, 0, 0, COL_LIGHTING_FULL);

    const int32 nLeft = (int32)CMaths::Floor(bBox.m_vecMin.x / 50.0f + 60.0f) > 0 ? (int32)CMaths::Floor(bBox.m_vecMin.x / 50.0f + 60.0f) : 0;
    const int32 nBottom = (int32)CMaths::Floor(bBox.m_vecMin.y / 50.0f + 60.0f) > 0 ? (int32)CMaths::Floor(bBox.m_vecMin.y / 50.0f + 60.0f) : 0;
    const int32 nRight = (int32)CMaths::Floor(bBox.m_vecMax.x / 50.0f + 60.0f) < NUM_SECTORS_X - 1 ? (int32)CMaths::Floor(bBox.m_vecMax.x / 50.0f + 60.0f) : NUM_SECTORS_X - 1;
    const int32 nTop = (int32)CMaths::Floor(bBox.m_vecMax.y / 50.0f + 60.0f) < NUM_SECTORS_Y - 1 ? (int32)CMaths::Floor(bBox.m_vecMax.y / 50.0f + 60.0f) : NUM_SECTORS_Y - 1;

    gnLeft = nLeft;
    gnBottom = nBottom;
    gnRight = nRight;
    gnTop = nTop;

    CWorld::AdvanceCurrentScanCode();

    gNumColCacheEntries = 0;
    bool bCollided = false;
    bool bCollideBuildings = bCamCollideWithBuildings;
    bool bCollideVehicles = bCamCollideWithVehicles;
    bool bCollideObjects = bCamCollideWithObjects;

    CEntity* pOldIgnore = CWorld::pIgnoreEntity;

    if (pOldIgnore == NULL)
    {
        CPed* pPlayer = FindPlayerPed(0);

        CTask* pTask = pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        if (pTask == NULL)
            pTask = pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
        {
            CTaskComplexEnterCar* pCarEnterTask = (CTaskComplexEnterCar*)pTask;
            CWorld::pIgnoreEntity = pCarEnterTask->GetCameraAvoidVehicle();
        }
    }

    bool bUseRelVel = false;
    CVector playerVel;
    CVector* pPlayerVel = NULL;
    if (FindPlayerVehicle(0))
    {
        playerVel = FindPlayerSpeed(0);
        pPlayerVel = &playerVel;
        bUseRelVel = true;
    }

    for (int32 Y = nBottom; Y <= nTop; Y++)
    {
        for (int32 X = nLeft; X <= nRight; X++)
        {
            if (bCollideBuildings)
            {
                gbTryDoubleSidedCollision = true;
                if (CheckCameraCollisionBuildings(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
                gbTryDoubleSidedCollision = false;
            }

            if (bCollideVehicles && !(pNetGame && pNetGame->m_bDisableVehicleCollisions))            // sa-mp: camera ignores vehicles too
            {
                if (CheckCameraCollisionVehicles(X, Y, &bBox, &bSph, pA, pB, pPlayerVel))
                    bCollided = true;
            }

            if (bCollideObjects)
            {
                if (CheckCameraCollisionObjects(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
            }
        }
    }

    CWorld::pIgnoreEntity = pOldIgnore;
    return bCollided;
}

bool CCollision::CheckPeds(CVector* pSource, CVector* pNorm, float* pNearest)
{
    if (!bCamCollideWithPeds)
        return false;

    bool bCollided = false;

    const int32 nLeft = gnLeft;
    const int32 nBottom = gnBottom;
    const int32 nRight = gnRight;
    const int32 nTop = gnTop;

    for (int32 Y = nBottom; Y <= nTop; Y++)
        for (int32 X = nLeft; X <= nRight; X++)
            if (CheckCameraCollisionPeds(X, Y, pSource, pNorm, pNearest))
                bCollided = true;

    return bCollided;
}

void ResetMadeInvisibleObjects()
{
    for (int32 i = 0; i < gNumEntitiesSetInvisible; i++)
    {
        if (gpMadeInvisibleEntities[i])
        {
            gpMadeInvisibleEntities[i]->SetIsVisible(true);
            CLEAR_REFERENCE(gpMadeInvisibleEntities[i]);
            gpMadeInvisibleEntities[i] = NULL;
        }
    }
    gNumEntitiesSetInvisible = 0;
}

bool CCollision::CameraConeCastVsWorldCollision(CColSphere* pA, CColSphere* pB, float* pDist, float minDist)
{
    CColCacheEntry colCache[NUM_COL_CACHE_ENTRIES];
    CColCacheEntry colCache2[NUM_COL_CACHE_ENTRIES];

    gpColCache = colCache;
    gpColCache2 = colCache2;

    bool bCollided = BuildCacheOfCameraCollision(pA, pB);

    if (bCollided)
    {
        CVector toCamera = pB->m_vecCentre - pA->m_vecCentre;
        float ratio;
        float lowest = minDist;
        float highest = 1.0f;

        CColCacheEntry* pTest = gpColCache;
        CColCacheEntry* pWrite = gpColCache2;

        float delta = highest - lowest;
        float lim = gLimitPrecisionOfBinarySearch;
        float rad = pA->m_fRadius;
        int32 numTest = gNumColCacheEntries;
        CColSphere predSph;
        predSph.m_vecCentre = pA->m_vecCentre;

        do
        {
            ratio = lowest + delta * 0.5f;
            predSph.m_fRadius = rad * ratio;
            CVector player2Camera2 = toCamera * ratio;
            int32 numWrite = 0;

            if (SphereCastVsCaches(&predSph, &player2Camera2, numTest, pTest, &numWrite, pWrite))
            {
                CColCacheEntry* pTemp = pWrite;
                pWrite = pTest;
                pTest = pTemp;
                numTest = numWrite;
                highest = ratio;
            }
            else
            {
                lowest = ratio;
            }
        }
        while ((delta = highest - lowest) > lim);

        *pDist = ratio;
        gLastRadiusUsedInCollisionPreventionOfCamera = predSph.m_fRadius;
    }
    return bCollided;
}

bool CCollision::SphereCastVsBBox(CColSphere* pA, CColSphere* pB, CColBox* pBox)
{
    CColBox bigBox = *pBox;
    float rad = pA->m_fRadius;

    bigBox.m_vecMin.x -= rad;
    bigBox.m_vecMin.y -= rad;
    bigBox.m_vecMin.z -= rad;

    bigBox.m_vecMax.x += rad;
    bigBox.m_vecMax.y += rad;
    bigBox.m_vecMax.z += rad;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    if (TestLineBox(line, bigBox))
        return true;
    return false;
}

bool CCollision::SphereCastVsSphere(CColSphere* pA, CColSphere* pB, CColSphere* pS)
{
    if (TestSphereSphere(*pA, *pS))
        return true;

    if (TestSphereSphere(*pB, *pS))
        return true;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    CColSphere sph = *pS;
    sph.m_fRadius += pA->m_fRadius;

    if (TestLineSphere(line, sph))
        return true;
    return false;
}

int32 CCollision::GetPrincipleAxis(CVector* pNormal)
{
    CVector a(CMaths::Abs(pNormal->x), CMaths::Abs(pNormal->y), CMaths::Abs(pNormal->z));
    if (a.x > a.y && a.x > a.z)
        return COLTRIANGLE_AXIS_POSX;
    if (a.y > a.z)
        return COLTRIANGLE_AXIS_POSY;
    return COLTRIANGLE_AXIS_POSZ;
}

// three adjacent bools in index order (read uninitialised when no case is taken)
bool CCollision::PointInPoly(CVector* pP, CColTriangle* pPoly, CVector* pNormal, CVector* pV)
{
    bool b[3];
    switch (GetPrincipleAxis(pNormal))
    {
        case COLTRIANGLE_AXIS_POSY:
            b[0] = (pP->x - pV[0].x) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].x - pV[0].x) <= 0.0f;
            b[1] = (pP->x - pV[1].x) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].x - pV[1].x) <= 0.0f;
            b[2] = (pP->x - pV[2].x) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].x - pV[2].x) <= 0.0f;
            break;
        case COLTRIANGLE_AXIS_POSX:
            b[0] = (pP->y - pV[0].y) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].y - pV[0].y) >= 0.0f;
            b[1] = (pP->y - pV[1].y) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].y - pV[1].y) >= 0.0f;
            b[2] = (pP->y - pV[2].y) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].y - pV[2].y) >= 0.0f;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            b[0] = (pP->x - pV[0].x) * (pV[1].y - pV[0].y) - (pP->y - pV[0].y) * (pV[1].x - pV[0].x) >= 0.0f;
            b[1] = (pP->x - pV[1].x) * (pV[2].y - pV[1].y) - (pP->y - pV[1].y) * (pV[2].x - pV[1].x) >= 0.0f;
            b[2] = (pP->x - pV[2].x) * (pV[0].y - pV[2].y) - (pP->y - pV[2].y) * (pV[0].x - pV[2].x) >= 0.0f;
            break;
    }
    return b[0] == b[1] && b[0] == b[2];
}

float ClosestSquaredDistanceBetweenFiniteLines(CVector* p1, CVector* p3, CVector* p4, CVector* u, float a)
{
    CVector v = *p4 - *p3;
    CVector w = *p1 - *p3;
    float b = DotProduct(*u, v);
    float c = DotProduct(v, v);
    float d = DotProduct(*u, w);
    float e = DotProduct(v, w);
    float D = a * c - b * b;
    float sc, sN, sD = D;
    float tc, tN, tD = D;

    if (D < 0.00001f)
    {
        sN = 0.0f;
        sD = 1.0f;
        tN = e;
        tD = c;
    }
    else
    {
        sN = b * e - c * d;
        tN = a * e - b * d;
        if (sN < 0.0f)
        {
            sN = 0.0f;
            tN = e;
            tD = c;
        }
        else if (sN > sD)
        {
            sN = sD;
            tN = e + b;
            tD = c;
        }
    }

    if (tN < 0.0f)
    {
        tN = 0.0f;
        if (-d < 0.0f)
            sN = 0.0f;
        else if (-d > a)
            sN = sD;
        else
        {
            sN = -d;
            sD = a;
        }
    }
    else if (tN > tD)
    {
        tN = tD;
        float x = b - d;
        if (x < 0.0f)
            sN = 0.0f;
        else if (x > a)
            sN = sD;
        else
        {
            sN = x;
            sD = a;
        }
    }

    sc = CMaths::Abs(sN) < 0.00001f ? 0.0f : sN / sD;
    tc = CMaths::Abs(tN) < 0.00001f ? 0.0f : tN / tD;

    CVector dP = w + sc * *u - tc * v;
    return dP.MagnitudeSqr();
}

bool CCollision::SphereCastVersusVsPoly(CColSphere* pA, CColSphere* pB, CColTriangle* pP, CColTrianglePlane* pPlane, CollisionVector* pVerts)
{
    CVector vel = pB->m_vecCentre - pA->m_vecCentre;
    CVector* v = &vel;
    float v2 = vel.MagnitudeSqr();
    CVector V[3], n, pip, a = pA->m_vecCentre;
    float r = pA->m_fRadius;

    pPlane->GetNormal(n);
    float pdtp = DotProduct(a, n) - pPlane->GetNormalOffset();
    DecompressTranslationVector(V[0], pVerts[pP->m_nIndex1]);
    if (CMaths::Abs(pdtp) > r)
    {
        pip = a - n * r;
        CVector d = V[0] - pip;
        float t = DotProduct(d, n);
        if (t > 0.0f)
            return false;
        float s = DotProduct(n, *v);
        if (t <= s)
            return false;
        pip += *v * (t / s);
    }
    else
    {
        pip = a - n * pdtp;
    }
    DecompressTranslationVector(V[1], pVerts[pP->m_nIndex2]);
    DecompressTranslationVector(V[2], pVerts[pP->m_nIndex3]);

    if (PointInPoly(&pip, pP, &n, V))
        return true;

    r = r * r;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[1], v, v2) < r)
        return true;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[2], &V[1], v, v2) < r)
        return true;
    return ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[2], v, v2) < r;
}

bool CCollision::SphereCastVsEntity(CColSphere* pA, CColSphere* pB, CEntity* pEntity)
{
    bool bCollided = false;

    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix& mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
        CColLine line(pA->m_vecCentre, pB->m_vecCentre);
        CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
        CVector v = lineTransform.m_vecStart;
        sphA.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
        v = lineTransform.m_vecEnd;
        sphB.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
    }

    CColModel& colModel = pEntity->GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    {
        const CBox& box = colModel.GetBoundBox();
        CColBox colBox;
        colBox.Set(box.m_vecMin, box.m_vecMax, 0, 0, COL_LIGHTING_FULL);
        if (!SphereCastVsBBox(&sphA, &sphB, &colBox))
            return false;
    }

    CColCacheEntry* pCache = gpColCache;
    int32* pNumCacheEntries = &gNumColCacheEntries;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere& colSphere = pColData->GetSphere(i);
        if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewSph(i);
        }
    }

    {
        bool bTryDoubleSided = gbTryDoubleSidedCollision;
        float zTolDoubleSided = 0.05f;
        CalculateTrianglePlanes(&colModel);
        CollisionVector* pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane* pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle* pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles)
        {
            if (pColData->m_useColModelSections)
            {
                CColBox box;
                for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
                {
                    const CColModelSection& section = pColData->GetColModelSection(j);
                    box.Set(section.bb.m_vecMin, section.bb.m_vecMax, 0, 0, COL_LIGHTING_FULL);
                    if (SphereCastVsBBox(&sphA, &sphB, &box))
                    {
                        for (int32 i = section.startIndex; i <= section.endIndex; i++)
                        {
                            CColTriangle* pTriangle = &pTriangles[i];
                            CColTrianglePlane* pPlane = &pPlanes[i];
                            bool bCollides = SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices);
                            if (bCollides)
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(i);
                            }
                            if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided && SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                            }
                        }
                    }
                }
            }
            else
            {
                for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
                {
                    CColTriangle* pTriangle = &pTriangles[i];
                    CColTrianglePlane* pPlane = &pPlanes[i];
                    if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(i);
                    }
                    if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided && SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                    }
                }
            }
        }
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox* pBox = &pColData->m_pBoxArray[i];
        if (SphereCastVsBBox(&sphA, &sphB, pBox))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewBox(i);
        }
    }

    return bCollided;
}

bool CCollision::SphereCastVsCaches(CColSphere* pA, CVector* pVel, int32 numTest, CColCacheEntry* pTest, int32* pNumWrite, CColCacheEntry* pWrite)
{
    CColSphere sphA = *pA;
    CColSphere sphB;
    sphB.m_vecCentre = pA->m_vecCentre + *pVel;
    sphB.m_fRadius = pA->m_fRadius;
    CColSphere sphOrigA = sphA;
    CColSphere sphOrigB = sphB;

    CollisionVector* pVertices = NULL;
    CColTrianglePlane* pPlanes = NULL;
    CColTriangle* pTriangles = NULL;
    CColModel* pColModel;
    CCollisionData* pColData = NULL;
    CMatrix* pMat;
    CEntity* pNewEntity;

    for (int32 i = 0; i < numTest; i++)
    {
        CColCacheEntry* pT = &pTest[i];

        if (pT->pEnt)
        {
            pNewEntity = pT->pEnt;
            sphA = sphOrigA;
            sphB = sphOrigB;
            pMat = &pNewEntity->GetMatrix();
            pColModel = &pNewEntity->GetColModel();
            pColData = pColModel->GetCollisionData();
            if (pColData == NULL)
                continue;

            pVertices = pColData->m_pTriCompressedVectorArray;
            pPlanes = pColData->m_pTrianglePlaneArray;
            pTriangles = pColData->m_pTriangleArray;

            CMatrix matTransform;
            Invert(*pMat, matTransform);
            CColLine line(sphA.m_vecCentre, sphB.m_vecCentre);
            CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
            sphA.m_vecCentre = lineTransform.m_vecStart;
            sphB.m_vecCentre = lineTransform.m_vecEnd;

            pWrite[*pNumWrite].AddNewEnt(pNewEntity);
        }

        switch (pT->type)
        {
            case COL_CACHE_TYPE_TRI:
            {
                uint16 triId = pT->triId;

                // a triangle hit from behind (SphereCastVsEntity's double-sided test) is stored as 0xffff - its index,
                // and tested from behind again
                if (triId < COL_CACHE_TRI_FRONT_END)
                {
                    CColTriangle* pTriangle = &pTriangles[triId];
                    CColTrianglePlane* pPlane = &pPlanes[triId];
                    if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                    {
                        pWrite[(*pNumWrite)++].AddNewTri(triId);
                        pWrite[*pNumWrite].AddNewEnt(NULL);
                    }
                }
                else
                {
                    triId = COL_CACHE_TRI_BACK - triId;
                    CColTriangle* pTriangle = &pTriangles[triId];
                    CColTrianglePlane* pPlane = &pPlanes[triId];
                    if (SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                    {
                        pWrite[(*pNumWrite)++].AddNewTri(COL_CACHE_TRI_BACK - triId);
                        pWrite[*pNumWrite].AddNewEnt(NULL);
                    }
                }
                break;
            }
            case COL_CACHE_TYPE_SPHERE:
            {
                uint16 sphId = pT->sphId;
                CColSphere& colSphere = pColData->GetSphere(sphId);
                if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
                {
                    pWrite[(*pNumWrite)++].AddNewSph(sphId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
                break;
            }
            case COL_CACHE_TYPE_BOX:
            {
                uint16 boxId = pT->boxId;
                CColBox* pBox = &pColData->m_pBoxArray[boxId];
                if (SphereCastVsBBox(&sphA, &sphB, pBox))
                {
                    pWrite[(*pNumWrite)++].AddNewBox(boxId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
                break;
            }
        }
    }

    return *pNumWrite > 0;
}
