#include "MonsterTruck.h"

#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/Pools/VehiclePool.h"
#include "../World/Camera/Camera.h"
#include "HandlingMgr.h"

float CMonsterTruck::DUMPER_COL_ANGLEMULT = 0.0002f;
float fWheelExtensionRate = 0.1f;

CMonsterTruck::CMonsterTruck(int nModelIndex, uint8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, false)
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aBigTyreCompression[i] = 1.0f;
    }

    SetupSuspensionLines();

    m_vehicleType = VEHICLE_TYPE_MONSTERTRUCK;
    m_nAutomobileFlags.bIsMonsterTruck = true;
}

CMonsterTruck::~CMonsterTruck() {}

void CMonsterTruck::ResetSuspension()
{
    CAutomobile::ResetSuspension();

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        m_aBigTyreCompression[i] = 1.0f;
    }
}

void CMonsterTruck::SetupSuspensionLines()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel& colModel = pModelInfo->GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();
    int16 i;

    m_fWheelRadius = pModelInfo->m_wheelScale * 0.5f;

    if (pColData->m_pDiskArray == NULL)
    {
        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = MAX_WHEELS;
        pColData->m_pDiskArray = (CColDisk*)CMemoryMgr::Malloc(MAX_WHEELS * sizeof(CColDisk), 0);
    }
    else if (!pColData->m_useDisksNotLines)
    {
        CMemoryMgr::Free(pColData->m_pDiskArray);

        pColData->m_useDisksNotLines = true;
        pColData->m_nNoOfDisks = MAX_WHEELS;
        pColData->m_pDiskArray = (CColDisk*)CMemoryMgr::Malloc(MAX_WHEELS * sizeof(CColDisk), 0);
    }

    CVector vecDiskDepth(0.0f, 0.0f, 0.0f);

    for (i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (i < 2)
            vecDiskDepth.x = -1.0f;
        else
            vecDiskDepth.x = 1.0f;

        pColData->m_pDiskArray[i].Set(m_fWheelRadius, posn, vecDiskDepth, m_fWheelRadius * 0.6f, SURFACE_TYPE_WHEELBASE, COLPOINT_PIECETYPE_FRONTLEFTWHEEL, 255);

        switch (i)
        {
            case REAR_LEFT_WHEEL:
                pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARLEFTWHEEL;
                break;
            case FRONT_RIGHT_WHEEL:
                pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_FRONTRIGHTWHEEL;
                break;
            case REAR_RIGHT_WHEEL:
                pColData->m_pDiskArray[i].m_data.m_nPieceType = COLPOINT_PIECETYPE_REARRIGHTWHEEL;
                break;
        }

        m_fSuspensionLength[i] = posn.z + pHandling->fSuspensionUpperLimit;
        m_fLineLength[i] = posn.z + pHandling->fSuspensionLowerLimit;
    }

    m_fHeightAboveRoad = (1.0f - 1.0f / (pHandling->fSuspensionForce * 4.0f)) * (m_fSuspensionLength[0] - m_fLineLength[0]) + (m_fWheelRadius - m_fSuspensionLength[0]);

    m_fRearHeightAboveRoad = m_fHeightAboveRoad;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] = pModelInfo->m_wheelScale * 0.5f - m_fHeightAboveRoad;
        m_aWheelRatios[i] = 1.0f;
    }

    if (m_fHeightAboveRoad - m_fWheelRadius < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = m_fHeightAboveRoad - m_fWheelRadius;

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fMaxDist)
        colModel.GetBoundSphere().m_fRadius = fMaxDist;
}

void CMonsterTruck::ProcessControl()
{
    int32 i;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];

            static bool MONSTER_TRUCK_CAP_RATIOS = true;
            if (m_aWheelRatios[i] < 0.0f && MONSTER_TRUCK_CAP_RATIOS)
                m_aWheelRatios[i] = 0.0f;
        }
        else
        {
            m_aWheelRatios[i] = 1.0f;
        }
    }

    CAutomobile::ProcessControl();

    if (GetWasPostponed())
        return;

    if (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f || m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f)
    {
        ExtendSuspension();
    }
}

void CMonsterTruck::ProcessControlCollisionCheck(bool bDoMovement)
{
    ExtendSuspension();

    CAutomobile::ProcessControlCollisionCheck(bDoMovement);

    for (int i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            m_aWheelRatios[i] = m_fSuspensionLength[i] - m_aWheelSuspensionHeights[i];
            m_aWheelRatios[i] /= m_fSuspensionLength[i] - m_fLineLength[i];
        }
        else
        {
            m_aWheelRatios[i] = 1.0f;
        }
    }
}

void CMonsterTruck::ExtendSuspension()
{
    for (int i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] -= CTimer::GetTimeStep() * m_fWheelRadius * fWheelExtensionRate;

        if (m_aWheelSuspensionHeights[i] < m_fLineLength[i])
            m_aWheelSuspensionHeights[i] = m_fLineLength[i];
        else if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];

        m_aWheelRatios[i] = 1.0f;
    }
}

void CMonsterTruck::PreRender()
{
    for (int i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelSuspensionHeights[i] > m_fSuspensionLength[i])
            m_aWheelSuspensionHeights[i] = m_fSuspensionLength[i];
    }

    CAutomobile::PreRender();

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);

    CMatrix matrix;
    CVector wheelPosn, posn;

    pModelInfo->GetWheelPosn(0, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_F], m_aWheelSuspensionHeights[0], m_aWheelSuspensionHeights[2], wheelPosn, true);

    pModelInfo->GetWheelPosn(1, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[TRUCK_TRANSMISSION_R], m_aWheelSuspensionHeights[1], m_aWheelSuspensionHeights[3], wheelPosn, false);

    if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[TRUCK_MISC_A])
    {
        SetComponentRotation(m_aCarNodes[TRUCK_MISC_A], ROT_AXIS_X, DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics, true);
    }
}

void CMonsterTruck::ProcessSuspension()
{
    int32 i;
    float aWheelSpringForces[MAX_WHEELS];
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    for (i = 0; i < MAX_WHEELS; i++)
    {
        aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

        if (m_aWheelRatios[i] < 1.0f)
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
        else
            aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            float fSusBias = pHandling->fSuspensionBias;

            if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                fSusBias = 1.0f - fSusBias;

            ApplySpringCollisionAlt(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i], m_aWheelRatios[i], fSusBias, m_aWheelColPoints[i].GetNormal(),
                                    aWheelSpringForces[i]);
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);

        if (m_aGroundPhysicalPtrs[i])
        {
            aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
        {
            aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f)
        {
            ApplySpringDampening(pHandling->fSuspensionDamping, aWheelSpringForces[i], aWheelDirections[i], aWheelOffsets[i], aWheelSpeeds[i]);
        }
    }

    for (i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelRatios[i] < 1.0f && m_aGroundPhysicalPtrs[i] && m_aGroundPhysicalPtrs[i]->GetIsTypeVehicle())
        {
            static const float MONSTER_TRUCK_WHEEL_FORCE_MULT = -0.05f;
            static const float MONSTER_TRUCK_WHEEL_DAMAGE_MULT = 0.05f;

            if (m_aWheelRatios[i] < 0.5f)
            {
                float fDamage = (1.0f - m_aWheelRatios[i]) * m_fMass * MONSTER_TRUCK_WHEEL_DAMAGE_MULT;
                ((CVehicle*)m_aGroundPhysicalPtrs[i])
                    ->VehicleDamage(fDamage, m_aWheelColPoints[i].GetPieceTypeB(), this, &m_aWheelColPoints[i].GetPosition(), &m_aWheelColPoints[i].GetNormal(),
                                    WEAPONTYPE_RAMMEDBYCAR);
            }

            if (m_aWheelColPoints[i].GetNormal().z > 0.5f)
            {
                CVector vecForce = m_aWheelColPoints[i].GetNormal();
                vecForce.x *= 0.25f;
                vecForce.y *= 0.25f;

                m_aGroundPhysicalPtrs[i]->ApplyForce(vecForce * MONSTER_TRUCK_WHEEL_FORCE_MULT * (1.0f - m_aWheelRatios[i]) * m_aGroundPhysicalPtrs[i]->m_fMass,
                                                     m_aWheelColPoints[i].GetPosition() - m_aGroundPhysicalPtrs[i]->GetPosition(), true);
            }
        }

        m_aGroundPhysicalPtrs[i] = NULL;
    }
}

int32 CMonsterTruck::ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints)
{
    if (CNetVehiclePool::BlockVehicleCollision(this, pEntity)) // sa-mp: /DisableVehicleCollisions
        return 0;

    m_nVehicleFlags.bVehicleColProcessed = true;

    {
        int32 i;
        CColModel& colModel = GetColModel();
        CCollisionData* pColData = colModel.GetCollisionData();
        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions = 0;
        float aTempWheelRatios[MAX_WHEELS];

        for (i = 0; i < MAX_WHEELS; i++)
            aTempWheelRatios[i] = m_aWheelSuspensionHeights[i];

        if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed())
        {
            pColData->m_nNoOfDisks = 0;
        }

        nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints, m_aWheelColPoints, aTempWheelRatios, false);

        if (pColData->m_nNoOfDisks == 0)
        {
            pColData->m_nNoOfDisks = MAX_WHEELS;
        }
        else
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (aTempWheelRatios[i] > m_aWheelSuspensionHeights[i] && (GetUsesCollision() || nNoOfCollisions == 0))
                {
                    nNoOfWheelCollisions++;

                    m_aWheelRatios[i] = 0.0f;
                    m_aWheelSuspensionHeights[i] = aTempWheelRatios[i];
                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical*)pEntity;
                        REGISTER_REFERENCE(pEntity, (CEntity**)&m_aGroundPhysicalPtrs[i]);

                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                            m_storedCollisionLighting[i] = ((CVehicle*)pEntity)->m_storedCollisionLighting[i];
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);

            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical*)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() || (pEntity->GetIsTypeObject() && ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        return nNoOfCollisions;
    }
}
