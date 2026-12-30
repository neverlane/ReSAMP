#include "PedGeometryAnalyser.h"

#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Maths/Vector2D.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Vehicles/HandlingMgr.h"
#include "../World/Entity/Entity.h"
#include "../World/Entity/Physical.h"
#include "../World/Interiors/InteriorManager.h"
#include "../World/Pools.h"
#include "../World/Water/WaterLevel.h"
#include "../World/World.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PlayerPed.h"
#include "Route.h"
#include "Tasks/Task.h"
#include "Tasks/TaskTypes.h"

#include <float.h>

const float CPedGeometryAnalyser::ms_fInAirOffset = 1.5f;
const float CPedGeometryAnalyser::ms_fTargetRange = 40.0f;
const float CPedGeometryAnalyser::ms_fClearTargetSearchDistance = 5.0f;
float CPedGeometryAnalyser::ms_fPedNominalRadius = 0.35f;

static const float ms_EntityIsTall = 6.0f;

int CPedGeometryAnalyser::ComputePedShotSide(const CPed& ped, const CVector& ShotOrigin)
{
    CVector2D vec2DPedDist(ShotOrigin.x - ped.GetPosition().x, ShotOrigin.y - ped.GetPosition().y);

    float theta = CMaths::ATan2(-vec2DPedDist.x, vec2DPedDist.y);

    float angle = theta - ped.m_fCurrentHeading;

    angle += PI / 4.0f;

    // a remote player's heading isn't kept within pi
    while (angle < 0.0f)
        angle += TWOPI;

    int quadrant = angle / HALFPI;

    return quadrant % 4;
}

int CPedGeometryAnalyser::ComputeEntityHitSide(const CVector& vPos, const CVector* segmentplane_normals, const float* segmentplane_ds)
{
    // counts the sides modulo 4 from i + 4, as ComputeRouteRoundEntityBoundingBox does, and returns that
    int iDir = 0;
    int i;
    for (i = 0; i < 4; i++)
    {
        const int i0 = (i + 4 - 1) % 4;
        const int i1 = (i + 4) % 4;
        const float f0 = DotProduct(vPos, segmentplane_normals[i0]) + segmentplane_ds[i0];
        const float f1 = DotProduct(vPos, segmentplane_normals[i1]) + segmentplane_ds[i1];
        if (f0 >= 0.0f && f1 < 0.0f)
        {
            iDir = i1;
            break;
        }
    }
    return iDir;
}

void CPedGeometryAnalyser::ComputeEntityDirs(const CEntity& entity, CVector* dirs)
{
    const CVector& vEntityForward = entity.GetForward();
    const CVector& vEntityRight = entity.GetRight();
    dirs[0] = vEntityForward;
    dirs[1].FromMultiply(vEntityRight, -1.0f);
    dirs[2].FromMultiply(vEntityForward, -1.0f);
    dirs[3] = vEntityRight;
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxCentreUncached(const float fHeight, const CVector* corners, CVector& vCentre)
{
    vCentre.x = vCentre.y = 0.0f;
    vCentre.z = fHeight;
    for (int32 i = 0; i < 4; i++)
    {
        vCentre.x += corners[i].x;
        vCentre.y += corners[i].y;
    }
    vCentre.x *= 0.25f;
    vCentre.y *= 0.25f;
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanesUncached(const float fHeight, const CVector* in_corners, CVector* out_normals, float* out_ds)
{
    CVector v0 = in_corners[3];
    int i;
    for (i = 0; i < 4; i++)
    {
        const CVector& v1 = in_corners[i];
        CVector w = v1 - v0;
        w.Normalise();
        out_normals[i] = CVector(w.y, -w.x, 0.0f);
        out_ds[i] = -DotProduct(v0, out_normals[i]);
        v0 = v1;
    }
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxSegmentPlanesUncached(const CVector* in_corners, CVector& in_center, CVector* normals, float* ds)
{
    int i;
    for (i = 0; i < 4; i++)
    {
        CVector vDir;
        vDir.FromSubtract(in_corners[i], in_center);
        normals[i] = CVector(-vDir.y, vDir.x, 0.0f);
        ds[i] = -DotProduct(normals[i], in_corners[i]);
    }
}

void CPedGeometryAnalyser::ComputeEntityBoundingSphere(const CPed& ped, CEntity& entity, CColSphere& sphere)
{
    CVector corners[4];
    ComputeEntityBoundingBoxCorners(ped.GetPosition().z, entity, corners);
    CVector vCentre;
    ComputeEntityBoundingBoxCentre(ped.GetPosition().z, entity, vCentre);
    float fRadius = 0.0f;
    int i;
    for (i = 0; i < 4; i++)
    {
        const float fRadiusSquared = (corners[i] - vCentre).MagnitudeSqr();
        if (fRadiusSquared > fRadius)
            fRadius = fRadiusSquared;
    }
    fRadius = CMaths::Sqrt(fRadius) * 1.1f;
    sphere.Set(fRadius, vCentre, 0, 0, 255);
}

int CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(const CPed& ped, const CVector& vStartPos, CEntity& entity, const CVector& vTargetPos, CPointRoute& route,
                                                             int iForceDirection)
{
    route.Clear();

    CVector corners[4];
    CVector normals[4];
    float ds[4];
    int i;

    float fInitialPedRadius = ms_fPedNominalRadius;
    ms_fPedNominalRadius = 0.175f;
    ComputeEntityBoundingBoxCorners(ped.GetPosition().z, entity, corners);
    ComputeEntityBoundingBoxPlanes(ped.GetPosition().z, entity, normals, ds);
    ms_fPedNominalRadius = fInitialPedRadius;

    for (i = 0; i < 4; i++)
    {
        const float fStartDist = DotProduct(normals[i], vStartPos) + ds[i];
        const float fTargetDist = DotProduct(normals[i], vTargetPos) + ds[i];
        if (fStartDist > 0.0f && fTargetDist > 0.0f)
            return 0;
    }

    CVector seg_normals[4];
    float seg_ds[4];
    ComputeEntityBoundingBoxSegmentPlanes(ped.GetPosition().z, entity, seg_normals, seg_ds);
    const int iStartSide = ComputeEntityHitSide(vStartPos, seg_normals, seg_ds);
    const int iTargetSide = ComputeEntityHitSide(vTargetPos, seg_normals, seg_ds);
    if (iStartSide == iTargetSide)
        return 0;

    ComputeEntityBoundingBoxCorners(ped.GetPosition().z, entity, corners);
    ComputeEntityBoundingBoxPlanes(ped.GetPosition().z, entity, normals, ds);

    CVector vPos1;
    CVector vPos2;
    bool bLiesOutside = false;

    vPos1 = vStartPos;
    vPos2 = vTargetPos;
    CVector w = vPos2 - vPos1;
    w.Normalise();
    CVector v = vPos1;
    const float fTolerance = 0.2f;

    for (i = 0; i < 4; i++)
    {
        const float fSide1 = DotProduct(normals[i], vPos1) + ds[i];
        const int iSide1 = fSide1 > fTolerance ? 1 : (fSide1 < -fTolerance ? -1 : 0);
        const float fSide2 = DotProduct(normals[i], vPos2) + ds[i];
        const int iSide2 = fSide2 > fTolerance ? 1 : (fSide2 < -fTolerance ? -1 : 0);

        if (iSide1 != -1 && iSide2 != -1)
        {
            bLiesOutside = true;
            if (iSide1 == 0)
            {
                const float fNewDist1 = fTolerance - fSide1;
                vPos1 += normals[i] * fNewDist1;
            }
            if (iSide2 == 0)
            {
                const float fNewDist2 = fTolerance - fSide2;
                vPos2 += normals[i] * fNewDist2;
            }
        }
        else if (iSide1 == -1 && iSide2 == 1)
        {
            const float t = -(DotProduct(v, normals[i]) + ds[i]) / DotProduct(normals[i], w);
            vPos2 = v + w * t;
        }
        else if (iSide1 == 1 && iSide2 == -1)
        {
            const float t = -(DotProduct(v, normals[i]) + ds[i]) / DotProduct(normals[i], w);
            vPos1 = v + w * t;
        }
    }

    if (!bLiesOutside)
    {
        CColSphere sphere;
        ComputeEntityBoundingSphere(ped, entity, sphere);

        w = vTargetPos - vStartPos;
        w.z = 0.0f;
        if (w.Magnitude() == 0.0f)
            return 0;

        w.Normalise();
        v = vStartPos;
        if (!sphere.IntersectRay(v, w, vPos1, vPos2))
            return 0;
    }

    int iPlane1 = -1;
    int iPlane2 = -1;
    v = vPos1;
    w = vPos2 - vPos1;
    w.Normalise();

    for (i = 0; i < 4; i++)
    {
        const float ffSide1 = DotProduct(normals[i], vPos1) + ds[i];
        const float ffSide2 = DotProduct(normals[i], vPos2) + ds[i];

        if (ffSide1 == 0.0f && ffSide2 == 0.0f)
        {
        }
        else if (ffSide1 >= 0.0f && ffSide2 <= 0.0f)
        {
            iPlane1 = i;
            const float t = -(ds[i] + DotProduct(v, normals[i])) / DotProduct(normals[i], w);
            vPos1 = v + w * t;
        }
        else if (ffSide1 <= 0.0f && ffSide2 >= 0.0f)
        {
            iPlane2 = i;
            const float t = -(ds[i] + DotProduct(v, normals[i])) / DotProduct(normals[i], w);
            vPos2 = v + w * t;
        }
    }

    if (iPlane2 < 0 || iPlane1 < 0)
        return 0;

    const int iTargetCorner1 = (iPlane2 + 4 - 1) % 4;
    const int iTargetCorner2 = (iPlane2 + 4) % 4;
    const int iStartCorner1 = (iPlane1 + 4 - 1) % 4;
    const int iStartCorner2 = (iPlane1 + 4) % 4;

    CVector vPath1[5];
    int iPath1Size = 0;
    vPath1[iPath1Size++] = vStartPos;
    vPath1[iPath1Size++] = corners[iStartCorner1];
    {
        int iStart1 = iStartCorner1;
        while (iStart1 != iTargetCorner2)
        {
            iStart1 = (iStart1 + 3) % 4;
            vPath1[iPath1Size] = corners[iStart1];
            iPath1Size++;
        }
    }
    vPath1[iPath1Size] = vTargetPos;
    iPath1Size++;

    CVector vPath2[5];
    int iPath2Size = 0;
    vPath2[iPath2Size++] = vStartPos;
    vPath2[iPath2Size++] = corners[iStartCorner2];
    {
        int iStart2 = iStartCorner2;
        while (iStart2 != iTargetCorner1)
        {
            iStart2 = (iStart2 + 5) % 4;
            vPath2[iPath2Size] = corners[iStart2];
            iPath2Size++;
        }
    }
    vPath2[iPath2Size] = vTargetPos;
    iPath2Size++;

    int iChosenPath;

    if (iForceDirection == 0)
    {
        CVector vCentre(0.0f, 0.0f, 0.0f);
        int k;
        for (k = 0; k < 4; k++)
            vCentre += corners[k];
        vCentre *= 0.25f;

        CEntity* pHitEntity1 = NULL;
        int iPath1Block = iPath1Size;
        bool bIsPath1Clear = true;
        {
            CVector v0 = vPath1[0];
            for (k = 1; k < iPath1Size; k++)
            {
                const CVector& v1 = vPath1[k];
                CVector vDir = v1 - v0;
                vDir.z = 0.0f;
                vDir.Normalise();
                vDir *= 0.5f;
                vDir = CVector(vDir.y, -vDir.x, 0.0f);
                if (DotProduct(v1 - vCentre, vDir) < 0.0f)
                    vDir *= -1.0f;
                CVector v0prime = v0 + vDir;
                CVector v1prime = v1 + vDir;
                CColPoint colPoint;
                bool bHit = CWorld::ProcessLineOfSight(v0, v1, colPoint, pHitEntity1, true, true, true, true, false, false, false, false);
                if (!bHit)
                    bHit = CWorld::ProcessLineOfSight(v0prime, v1prime, colPoint, pHitEntity1, true, true, true, true, false, false, false, false);
                if (bHit)
                {
                    if (pHitEntity1 != &entity && pHitEntity1 != (const CEntity*)&ped)
                    {
                        if (pHitEntity1->GetType() == ENTITY_TYPE_PED)
                        {
                            if (((CPed*)pHitEntity1)->GetMoveState() == PEDMOVE_STILL)
                            {
                                bIsPath1Clear = false;
                                iPath1Block = k;
                                break;
                            }
                            else
                            {
                                const float fDir = DotProduct(v1 - v0, pHitEntity1->GetMatrix().GetForward());
                                if (fDir < 0.0f)
                                {
                                    bIsPath1Clear = false;
                                    iPath1Block = k;
                                    break;
                                }
                            }
                        }
                        else
                        {
                            bIsPath1Clear = false;
                            iPath1Block = k;
                            break;
                        }
                    }
                    else
                        pHitEntity1 = NULL;
                }
                v0 = v1;
            }
        }

        CEntity* pHitEntity2 = NULL;
        int iPath2Block = iPath2Size;
        bool bIsPath2Clear = true;
        {
            CVector v0 = vPath2[0];
            for (k = 1; k < iPath2Size; k++)
            {
                const CVector& v1 = vPath2[k];
                CVector vDir = v1 - v0;
                vDir.z = 0.0f;
                vDir.Normalise();
                vDir *= 0.5f;
                vDir = CVector(vDir.y, -vDir.x, 0.0f);
                if (DotProduct(v1 - vCentre, vDir) < 0.0f)
                    vDir *= -1.0f;
                CVector v0prime = v0 + vDir;
                CVector v1prime = v1 + vDir;
                CColPoint colPoint;
                bool bHit = CWorld::ProcessLineOfSight(v0, v1, colPoint, pHitEntity2, true, true, true, true, false, false, false, false);
                if (!bHit)
                    bHit = CWorld::ProcessLineOfSight(v0prime, v1prime, colPoint, pHitEntity2, true, true, true, true, false, false, false, false);
                if (bHit)
                {
                    if (pHitEntity2 != &entity && pHitEntity2 != (const CEntity*)&ped)
                    {
                        if (pHitEntity2->GetType() == ENTITY_TYPE_PED)
                        {
                            if (((CPed*)pHitEntity2)->GetMoveState() == PEDMOVE_STILL)
                            {
                                bIsPath2Clear = false;
                                iPath2Block = k;
                                break;
                            }
                            else if (DotProduct(v1 - v0, pHitEntity2->GetMatrix().GetForward()) < 0.0f)
                            {
                                bIsPath2Clear = false;
                                iPath2Block = k;
                                break;
                            }
                        }
                        else
                        {
                            bIsPath2Clear = false;
                            iPath2Block = k;
                            break;
                        }
                    }
                    else
                        pHitEntity2 = NULL;
                }
                v0 = v1;
            }
        }

        float fLength1 = 0.0f;
        for (k = 0; k < iPath1Size - 1; k++)
            fLength1 += (vPath1[k + 1] - vPath1[k]).Magnitude();
        float fLength2 = 0.0f;
        for (k = 0; k < iPath2Size - 1; k++)
            fLength2 += (vPath2[k + 1] - vPath2[k]).Magnitude();

        if (bIsPath1Clear && bIsPath2Clear)
        {
            if (fLength1 < fLength2)
                iChosenPath = 1;
            else
                iChosenPath = 2;
        }
        else if (bIsPath1Clear && !bIsPath2Clear)
            iChosenPath = 1;
        else if (!bIsPath1Clear && bIsPath2Clear)
            iChosenPath = 2;
        else if (iPath1Block == 1 && iPath2Block > 1)
            iChosenPath = 2;
        else if (iPath1Block > 1 && iPath2Block == 1)
            iChosenPath = 1;
        else if (pHitEntity1 == pHitEntity2)
        {
            if (fLength1 < fLength2)
                iChosenPath = 1;
            else
                iChosenPath = 2;
        }
        else
        {
            const float fRadiusBlockage1 = CModelInfo::GetColModel(pHitEntity1->GetModelIndex()).GetBoundSphere().m_fRadius;
            const float fRadiusBlockage2 = CModelInfo::GetColModel(pHitEntity2->GetModelIndex()).GetBoundSphere().m_fRadius;
            if (fRadiusBlockage1 < fRadiusBlockage2)
                iChosenPath = 1;
            else
                iChosenPath = 2;
        }
    }
    else
        iChosenPath = iForceDirection == 1 ? 1 : 2;

    if (iChosenPath == 1)
    {
        for (i = 1; i < iPath1Size - 1; i++)
            route.Add(vPath1[i]);
    }
    else if (iChosenPath == 2)
    {
        for (i = 1; i < iPath2Size - 1; i++)
            route.Add(vPath2[i]);
    }

    const CVector& vStartPos2 = vStartPos;
    route.Add(vTargetPos);
    if (route.GetSize() > 1)
    {
        const CVector& v0 = vStartPos2;
        const CVector& v2 = route.Get(1);
        const int iSide0 = ComputeEntityHitSide(v0, entity);
        const int iSide2 = ComputeEntityHitSide(v2, entity);
        if (iSide0 == iSide2)
            route.Remove(0);
    }
    route.Remove(route.GetSize() - 1);

    return iChosenPath == 1 ? 1 : 2;
}

bool CPedGeometryAnalyser::IsInAir(const CPed& ped)
{
    if (ped.m_nPedFlags.bInVehicle ||
        (ped.GetPedIntelligence()->GetTaskActive() && (ped.GetPedIntelligence()->GetTaskSwim() || ped.GetPedIntelligence()->GetTaskJetPack() ||
                                                       ped.GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)))
        return false;
    else
    {
        bool bIsJumping = false;
        if (ped.GetPedIntelligence()->GetTaskActive() && ped.GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP)
            bIsJumping = true;
        CVector vecStart = ped.GetPosition();
        float fEndZ = ped.GetPosition().z - ms_fInAirOffset;
        CColPoint colPoint;
        CEntity* pEntity;
        bool bGetGround = CWorld::ProcessVerticalLine(vecStart, fEndZ, colPoint, pEntity, true, true, false, true, false, false, NULL);
        if (!bGetGround && !bIsJumping)
        {
            vecStart.z -= 1.0f;
            if (CWorld::TestSphereAgainstWorld(vecStart, 0.15f, (CEntity*)&ped, true, false, false, false, false, false))
                bGetGround = true;
        }
        return !bGetGround;
    }
}

bool CPedGeometryAnalyser::ComputeEntityBoundingBoxCornersUncached(const float fHeight, CEntity& entity, CVector* corners)
{
    CVector bbmin, bbmax;
    int i;

    if (entity.GetType() == ENTITY_TYPE_BUILDING && entity.m_nFlags.bIsTempBuilding && g_interiorMan.GetBoundingBox(&entity, corners))
    {
        for (i = 0; i < 4; i++)
            corners[i].z = fHeight;
    }
    else
    {
        const CMatrix& mat = entity.GetMatrix();
        CColModel& colModel = CModelInfo::GetColModel(entity.GetModelIndex());
        CCollisionData* pColData = colModel.GetCollisionData();

        bool is_tall = ((colModel.GetBoundBox().m_vecMax.z - colModel.GetBoundBox().m_vecMin.z) > ms_EntityIsTall);

        if (entity.GetType() != ENTITY_TYPE_OBJECT || pColData == NULL || !is_tall || (!pColData->m_nNoOfBoxes && !pColData->m_nNoOfSpheres))
        {
            bbmin = colModel.GetBoundBox().m_vecMin;
            bbmax = colModel.GetBoundBox().m_vecMax;
        }
        else
        {
            bbmin.x = bbmin.y = bbmin.z = FLT_MAX;
            bbmax.x = bbmax.y = bbmax.z = -FLT_MAX;

            float ped_base = fHeight - 1.0f;
            float ped_top = fHeight + 1.0f;
            CVector wld_min, wld_max;
            CVector sphere_min, sphere_max;

            for (i = 0; i < pColData->m_nNoOfBoxes; i++)
            {
                wld_min.FromMultiply(mat, pColData->m_pBoxArray[i].m_vecMin);
                wld_max.FromMultiply(mat, pColData->m_pBoxArray[i].m_vecMax);

                if (wld_min.z < ped_base && wld_max.z < ped_base)
                    continue;
                if (wld_min.z > ped_top && wld_max.z > ped_top)
                    continue;

                bbmin.x = CMaths::Min(bbmin.x, pColData->m_pBoxArray[i].m_vecMin.x);
                bbmin.y = CMaths::Min(bbmin.y, pColData->m_pBoxArray[i].m_vecMin.y);
                bbmin.z = CMaths::Min(bbmin.z, pColData->m_pBoxArray[i].m_vecMin.z);
                bbmax.x = CMaths::Max(bbmax.x, pColData->m_pBoxArray[i].m_vecMax.x);
                bbmax.y = CMaths::Max(bbmax.y, pColData->m_pBoxArray[i].m_vecMax.y);
                bbmax.z = CMaths::Max(bbmax.z, pColData->m_pBoxArray[i].m_vecMax.z);
            }

            for (i = 0; i < pColData->m_nNoOfSpheres; i++)
            {
                sphere_min = pColData->m_pSphereArray[i].m_vecCentre;
                sphere_min.x -= pColData->m_pSphereArray[i].m_fRadius;
                sphere_min.y -= pColData->m_pSphereArray[i].m_fRadius;
                sphere_min.z -= pColData->m_pSphereArray[i].m_fRadius;
                sphere_max = pColData->m_pSphereArray[i].m_vecCentre;
                sphere_max.x += pColData->m_pSphereArray[i].m_fRadius;
                sphere_max.y += pColData->m_pSphereArray[i].m_fRadius;
                sphere_max.z += pColData->m_pSphereArray[i].m_fRadius;

                wld_min.FromMultiply(mat, sphere_min);
                wld_max.FromMultiply(mat, sphere_max);

                if (wld_min.z < ped_base && wld_max.z < ped_base)
                    continue;
                if (wld_min.z > ped_top && wld_max.z > ped_top)
                    continue;

                bbmin.x = CMaths::Min(bbmin.x, pColData->m_pSphereArray[i].m_vecCentre.x - pColData->m_pSphereArray[i].m_fRadius);
                bbmin.y = CMaths::Min(bbmin.y, pColData->m_pSphereArray[i].m_vecCentre.y - pColData->m_pSphereArray[i].m_fRadius);
                bbmin.z = CMaths::Min(bbmin.z, pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius);
                bbmax.x = CMaths::Max(bbmax.x, pColData->m_pSphereArray[i].m_vecCentre.x + pColData->m_pSphereArray[i].m_fRadius);
                bbmax.y = CMaths::Max(bbmax.y, pColData->m_pSphereArray[i].m_vecCentre.y + pColData->m_pSphereArray[i].m_fRadius);
                bbmax.z = CMaths::Max(bbmax.z, pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius);
            }
        }

        bbmin.x -= ms_fPedNominalRadius;
        bbmin.y -= ms_fPedNominalRadius;
        bbmin.z -= ms_fPedNominalRadius;
        bbmax.x += ms_fPedNominalRadius;
        bbmax.y += ms_fPedNominalRadius;
        bbmax.z += ms_fPedNominalRadius;

        float LengthXProj = (mat.xx * mat.xx + mat.yx * mat.yx);
        float LengthYProj = (mat.xy * mat.xy + mat.yy * mat.yy);
        float LengthZProj = (mat.xz * mat.xz + mat.yz * mat.yz);

        float SizeBBX = (bbmax.x - bbmin.x) * 0.5f;
        float SizeBBY = (bbmax.y - bbmin.y) * 0.5f;
        float SizeBBZ = (bbmax.z - bbmin.z) * 0.5f;

        CVector center = (bbmax + bbmin) * 0.5f;
        CVector world_center;
        world_center.FromMultiply(mat, center);

        float TotalSizeX = LengthXProj * SizeBBX * 2.0f;
        float TotalSizeY = LengthYProj * SizeBBY * 2.0f;
        float TotalSizeZ = LengthZProj * SizeBBZ * 2.0f;

        float OffsetLength, OffsetLength1, OffsetLength2;
        float OffsetWidth, OffsetWidth1, OffsetWidth2;
        CVector MainVec, MainVecPerp;
        CVector HigherPoint, LowerPoint;

        if (TotalSizeX > TotalSizeY && TotalSizeX > TotalSizeZ)
        {
            MainVec = CVector(mat.xx, mat.yx, 0.0f);
            HigherPoint = world_center + SizeBBX * MainVec;
            LowerPoint = world_center - SizeBBX * MainVec;
            MainVec.Normalise();

            OffsetLength1 = SizeBBY * (MainVec.y * mat.yy + MainVec.x * mat.xy);
            OffsetWidth1 = SizeBBY * (MainVec.x * mat.yy - MainVec.y * mat.xy);
            OffsetLength2 = SizeBBZ * (MainVec.y * mat.yz + MainVec.x * mat.xz);
            OffsetWidth2 = SizeBBZ * (MainVec.x * mat.yz - MainVec.y * mat.xz);
        }
        else if (TotalSizeY > TotalSizeZ)
        {
            MainVec = CVector(mat.xy, mat.yy, 0.0f);
            HigherPoint = world_center + SizeBBY * MainVec;
            LowerPoint = world_center - SizeBBY * MainVec;
            MainVec.Normalise();

            OffsetLength1 = SizeBBX * (MainVec.y * mat.yx + MainVec.x * mat.xx);
            OffsetWidth1 = SizeBBX * (MainVec.x * mat.yx - MainVec.y * mat.xx);
            OffsetLength2 = SizeBBZ * (MainVec.y * mat.yz + MainVec.x * mat.xz);
            OffsetWidth2 = SizeBBZ * (MainVec.x * mat.yz - MainVec.y * mat.xz);
        }
        else
        {
            MainVec = CVector(mat.xz, mat.yz, 0.0f);
            HigherPoint = world_center + SizeBBZ * MainVec;
            LowerPoint = world_center - SizeBBZ * MainVec;
            MainVec.Normalise();

            OffsetLength1 = SizeBBX * (MainVec.y * mat.yx + MainVec.x * mat.xx);
            OffsetWidth1 = SizeBBX * (MainVec.x * mat.yx - MainVec.y * mat.xx);
            OffsetLength2 = SizeBBY * (MainVec.y * mat.yy + MainVec.x * mat.xy);
            OffsetWidth2 = SizeBBY * (MainVec.x * mat.yy - MainVec.y * mat.xy);
        }

        MainVecPerp = CVector(MainVec.y, -MainVec.x, 0.0f);

        OffsetLength = ABS(OffsetLength1) + ABS(OffsetLength2);
        OffsetWidth = ABS(OffsetWidth1) + ABS(OffsetWidth2);

        corners[0] = HigherPoint + OffsetLength * MainVec - OffsetWidth * MainVecPerp;
        corners[1] = LowerPoint - OffsetLength * MainVec - OffsetWidth * MainVecPerp;
        corners[2] = LowerPoint - OffsetLength * MainVec + OffsetWidth * MainVecPerp;
        corners[3] = HigherPoint + OffsetLength * MainVec + OffsetWidth * MainVecPerp;

        corners[0].z = corners[1].z = corners[2].z = corners[3].z = fHeight;
    }

    return true;
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanesUncachedAll(const float fHeight, CEntity& entity, CVector* out_normals, float* out_ds)
{
    CVector corners[4];
    ComputeEntityBoundingBoxCornersUncached(fHeight, entity, corners);
    ComputeEntityBoundingBoxPlanesUncached(fHeight, corners, out_normals, out_ds);
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxSegmentPlanesUncachedAll(const float fHeight, CEntity& entity, CVector* normals, float* ds)
{
    CVector corners[4];
    ComputeEntityBoundingBoxCornersUncached(fHeight, entity, corners);
    CVector vCenter;
    ComputeEntityBoundingBoxCentreUncached(fHeight, corners, vCenter);
    ComputeEntityBoundingBoxSegmentPlanesUncached(corners, vCenter, normals, ds);
}

bool CPedGeometryAnalyser::ComputeClosestSurfacePoint(const CVector& pos, const CVector* corners, CVector& vClosestPoint)
{
    bool bFoundPoint = false;
    float fMin2 = FLT_MAX;
    int i;

    for (i = 0; i < 4; i++)
    {
        const int i0 = i % 4;
        const int i1 = (i + 1) % 4;
        const CVector& v0 = corners[i0];
        const CVector& v1 = corners[i1];
        CVector w;
        w.FromSubtract(v1, v0);
        const float l = w.Magnitude();
        const float lInverse = 1.0f / l;
        w *= lInverse;
        CVector pv;
        pv.FromSubtract(pos, v0);
        const float t = DotProduct(pv, w);
        if (t >= 0.0f && t <= l)
        {
            CVector vt = w;
            vt *= t;
            vt += v0;
            CVector vDiff;
            vDiff.FromSubtract(pos, vt);
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 < fMin2)
            {
                fMin2 = f2;
                vClosestPoint = vt;
                bFoundPoint = true;
            }
        }
    }

    if (!bFoundPoint)
    {
        for (i = 0; i < 4; i++)
        {
            CVector vDiff;
            vDiff.FromSubtract(corners[i], pos);
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 < fMin2)
            {
                fMin2 = f2;
                vClosestPoint = corners[i];
                bFoundPoint = true;
            }
        }
    }

    return bFoundPoint;
}

bool CPedGeometryAnalyser::GetIsLineOfSightClear(const CVector& vStart, const CVector& vTarget, CEntity& entity)
{
    CColLine line(vStart, vTarget);
    return !CCollision::TestLineOfSight(line, entity.GetMatrix(), CModelInfo::GetColModel(entity.GetModelIndex()), false, false);
}

int CPedGeometryAnalyser::ComputePedHitSide(const CPed& ped, const CPhysical& physical)
{
    return ComputePedHitSide(ped, physical.m_vecMoveSpeed);
}

int CPedGeometryAnalyser::ComputePedHitSide(const CPed& ped, const CVector& vHitVel)
{
    CVector vPhysicalDir;
    vPhysicalDir.FromMultiply(vHitVel, -1.0f);
    vPhysicalDir.Normalise();

    CVector vPedDirs[4];
    ComputeEntityDirs(ped, vPedDirs);

    float fBestDot = -1.0f;
    int iDir = 0;            // stays for a speed that isn't a number
    int i;
    for (i = 0; i < 4; i++)
    {
        const float fDot = DotProduct(vPhysicalDir, vPedDirs[i]);
        if (fDot >= fBestDot)
        {
            fBestDot = fDot;
            iDir = i;
        }
    }
    return iDir;
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxCorners(const float fHeight, CEntity& entity, CVector* corners)
{
    ComputeEntityBoundingBoxCornersUncached(fHeight, entity, corners);
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(const float fHeight, CEntity& entity, CVector* out_normals, float* out_ds)
{
    ComputeEntityBoundingBoxPlanesUncachedAll(fHeight, entity, out_normals, out_ds);
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxSegmentPlanes(const float fHeight, CEntity& entity, CVector* normals, float* ds)
{
    ComputeEntityBoundingBoxSegmentPlanesUncachedAll(fHeight, entity, normals, ds);
}

bool CPedGeometryAnalyser::ComputeClosestSurfacePoint(const CVector& pos, CEntity& entity, CVector& vClosestPoint)
{
    CVector corners[4];
    ComputeEntityBoundingBoxCorners(pos.z, entity, corners);
    return ComputeClosestSurfacePoint(pos, corners, vClosestPoint);
}

bool CPedGeometryAnalyser::LiesInsideBoundingBox(const CPed& ped, const CVector& vPos, CEntity& entity)
{
    CVector vDiff;
    vDiff.FromSubtract(vPos, entity.GetPosition());
    const float f2 = vDiff.MagnitudeSqr();
    const float fRadius = entity.GetBoundRadius();
    if (f2 < (fRadius * fRadius))
    {
        CVector normals[4];
        float ds[4];
        ComputeEntityBoundingBoxPlanes(ped.GetPosition().z, entity, normals, ds);
        int i;
        for (i = 0; i < 4; i++)
        {
            const float f = DotProduct(vPos, normals[i]) + ds[i];
            if (f < 0.0f)
                return true;
        }
    }
    return false;
}

bool CPedGeometryAnalyser::IsEntityBlockingTarget(CEntity* pEntity, const CVector& pos, float radius)
{
    CVector vDiff = pEntity->GetPosition() - pos;
    if (CMaths::Abs(vDiff.z) > 3.0f)
        return false;
    if (vDiff.Magnitude2D() > (pEntity->GetBoundRadius() * pEntity->GetBoundRadius() + radius * radius))
        return false;

    CVector normals[4];
    float dists[4];
    float dot;
    float obscVal = (radius * 0.5f);
    ComputeEntityBoundingBoxPlanes(pEntity->GetPosition().z, *pEntity, normals, dists);
    for (int s = 0; s < 4; s++)
    {
        dot = DotProduct(normals[s], pos) + dists[s];
        if (dot + obscVal > 0.0f)
            return false;
    }
    return true;
}

int CPedGeometryAnalyser::ComputeEntityHitSide(const CVector& vPos, CEntity& entity)
{
    CVector normals[4];
    float ds[4];
    ComputeEntityBoundingBoxSegmentPlanes(vPos.z, entity, normals, ds);
    return ComputeEntityHitSide(vPos, normals, ds);
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxCentreUncachedAll(float fHeight, CEntity& entity, CVector& vCentre)
{
    CVector corners[4];
    ComputeEntityBoundingBoxCorners(fHeight, entity, corners);
    ComputeEntityBoundingBoxCentreUncached(fHeight, corners, vCentre);
}

bool CPedGeometryAnalyser::ComputeClosestSurfacePoint(const CPed& ped, CEntity& entity, CVector& vClosestPoint)
{
    return ComputeClosestSurfacePoint(ped.GetPosition(), entity, vClosestPoint);
}

int CPedGeometryAnalyser::ComputeEntityHitSide(const CPed& ped, CEntity& entity)
{
    return ComputeEntityHitSide(ped.GetPosition(), entity);
}

void CPedGeometryAnalyser::ComputeEntityBoundingBoxCentre(const float fHeight, CEntity& entity, CVector& vCentre)
{
    ComputeEntityBoundingBoxCentreUncachedAll(fHeight, entity, vCentre);
}

bool CPedGeometryAnalyser::GetIsLineOfSightClear(const CPed& ped, const CVector& vTarget, CEntity& entity, float& fIntersectionLength)
{
    CVector v1 = ped.GetPosition();
    CVector v2 = vTarget;

    CColSphere sphere;
    ComputeEntityBoundingSphere(ped, entity, sphere);
    CVector w;
    w.FromSubtract(v2, v1);
    w.NormaliseAndMag();
    CVector vTmp1, vTmp2;
    if (!sphere.IntersectRay(v1, w, vTmp1, vTmp2))
        return true;

    CVector normals[4];
    float ds[4];
    ComputeEntityBoundingBoxPlanes(ped.GetPosition().z, entity, normals, ds);

    bool bIntersection = true;
    fIntersectionLength = 0.0f;
    const float fTolerance = ms_fPedNominalRadius;

    int i;
    for (i = 0; i < 4; i++)
    {
        const float f1 = DotProduct(v1, normals[i]) + ds[i];
        const float f2 = DotProduct(v2, normals[i]) + ds[i];

        int iSide1 = 0;
        if (f1 > fTolerance)
            iSide1 = 1;
        else if (f1 < -fTolerance)
            iSide1 = -1;

        int iSide2 = 0;
        if (f2 > fTolerance)
            iSide2 = 1;
        else if (f2 < -fTolerance)
            iSide2 = -1;

        if (iSide1 >= 0 && iSide2 >= 0)
        {
            bIntersection = false;
            break;
        }

        if (iSide1 > 0)
        {
            const float fDot = DotProduct(normals[i], w);
            if (fDot > 0.001f)
            {
                const float t = -(DotProduct(v1, normals[i]) + ds[i]) / fDot;
                CVector wt = w;
                wt *= t;
                v1.FromAdd(v1, wt);
            }
        }
        else if (iSide2 > 0)
        {
            const float fDot = DotProduct(normals[i], w);
            if (fDot > 0.001f)
            {
                const float t = -(DotProduct(v1, normals[i]) + ds[i]) / fDot;
                CVector wt = w;
                wt *= t;
                v2.FromAdd(v1, wt);
            }
        }
    }

    if (bIntersection)
    {
        w.FromSubtract(v2, v1);
        fIntersectionLength = w.Magnitude();
    }
    return !bIntersection;
}

int CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(const CPed& ped, CEntity& entity, const CVector& vTargetPos, CPointRoute& route, int iForceDirection)
{
    return ComputeRouteRoundEntityBoundingBox(ped, ped.GetPosition(), entity, vTargetPos, route, iForceDirection);
}

bool CPedGeometryAnalyser::CanPedTargetPoint(const CPed& ped, const CVector& vTarget, const bool bUseDirectionTest)
{
    CVector vDiff = vTarget - ped.GetPosition();
    if (bUseDirectionTest && DotProduct(vDiff, ped.GetMatrix().GetForward()) < 0.0f)
        return false;
    if (vDiff.MagnitudeSqr() > ms_fTargetRange * ms_fTargetRange)
        return false;

    CVector vEye = ped.GetPosition() + CVector(0.0f, 0.0f, 0.75f);
    return CWorld::GetIsLineOfSightClear(vEye, vTarget, true, false, false, true, false, true, false);
}

bool CPedGeometryAnalyser::CanPedTargetPed(CPed& targetter, CPed& targettee, const bool bUseDirectionTest)
{
    CVector vEye = targettee.GetPosition() + CVector(0.0f, 0.0f, 0.75f);
    if (targettee.GetPedIntelligence()->GetTaskSecondaryDuck())
        vEye.z -= 1.0f;
    return CanPedTargetPoint(targetter, vEye, bUseDirectionTest);
}
