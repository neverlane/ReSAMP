#include "Trailer.h"

#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Core/Maths/Maths.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/World.h"
#include "HandlingMgr.h"

// this file's own copy of BILLS_EXTENSION_LIMIT
const float TRAILER_BILLS_EXTENSION_LIMIT = 1.0f;
const float TRAILER_SUPPORT_RETRACTION_RATE = 0.002f;
const float TRAILER_SUPPORT_EXTENSION_RATE = 0.002f;
const float TRAILER_SUPPORT_WAIT_EXTENSION_RATE = 0.0005f;
const float TRAILER_TOWBAR_OFFSET_Y = -0.05f;

float CTrailer::m_fTrailerSuspensionForce = 1.5f;
float CTrailer::m_fTrailerDampingForce = 0.1f;

CTrailer::CTrailer(int nModelIndex, uint8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, false)
{
    m_vehicleType = VEHICLE_TYPE_TRAILER;

    m_aSupportRatios[0] = 1.0f;
    m_aSupportRatios[1] = 1.0f;
    m_fSupportExtension = 1.0f;
    m_fSupportMinRatio = 1.0f;

    if (GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
    {
        m_fSupportExtension = TRAILER_NO_SUPPORTS;
    }

    SetupSuspensionLines();

    SetStatus(STATUS_ABANDONED);
}

CTrailer::~CTrailer() {}

float TRAILER_TOWED_MINRATIO = 0.9f;

float RELINK_TRAILER_DIFF_LIMIT_XY = 0.4f;
float RELINK_TRAILER_DIFF_LIMIT_Z = 1.0f;

void CTrailer::SetupSuspensionLines()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
    {
        CAutomobile::SetupSuspensionLines();
        return;
    }

    if (pColData->m_pLineArray == NULL)
    {
        pColData->m_nNoOfLines = NUM_TRAILER_LINES;
        pColData->m_pLineArray = (CColLine*)CMemoryMgr::Malloc(NUM_TRAILER_LINES * sizeof(CColLine), 0);
    }

    CVector posn;
    int16 i;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        pModelInfo->GetWheelPosn(i, posn, false);

        m_aWheelSuspensionHeights[i] = posn.z;

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;

        posn.z += pHandling->fSuspensionLowerLimit - pHandling->fSuspensionUpperLimit - pModelInfo->m_wheelScale * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
    {
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;
    }

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());

    if (colModel.GetBoundRadius() < fMaxDist)
    {
        colModel.SetBoundRadius(fMaxDist);
    }

    if (m_aCarNodes[CAR_MISC_A])
    {
        rw::Matrix tempNodeMatrx;
        rw::Frame* pFrame = m_aCarNodes[CAR_MISC_A];
        rw::Frame* pParentFrame = pFrame;

        tempNodeMatrx = *(&pFrame->matrix);

        pFrame = pFrame->getParent();
        while (pFrame)
        {
            tempNodeMatrx.transform((&pFrame->matrix), rw::COMBINEPOSTCONCAT);

            pFrame = pFrame->getParent();
            if (pFrame == pParentFrame)
            {
                pFrame = NULL;
            }
        }

        posn = CVector(tempNodeMatrx.pos);

        m_fSupportStartZ = posn.z;

        posn = colModel.GetBoundBox().m_vecMax;
    }
    else
    {
        posn = colModel.GetBoundBox().m_vecMax;
    }

    posn.x = colModel.GetBoundBox().m_vecMin.x;
    posn.z = colModel.GetBoundBox().m_vecMax.z;
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart = posn;

    posn.z = colModel.GetBoundBox().m_vecMin.z;
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecEnd = posn;

    posn.x = -1.0f * posn.x;
    posn.z = colModel.GetBoundBox().m_vecMax.z;
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_RIGHT].m_vecStart = posn;

    posn.z = colModel.GetBoundBox().m_vecMin.z;
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_RIGHT].m_vecEnd = posn;

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[0];

    float fFracOnWheels = CMaths::Abs((pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y)) * 0.5f;
    fFracOnWheels =
        CMaths::Abs(pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.y) / (CMaths::Abs(pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.y) + fFracOnWheels);

    m_fHeightAboveRoad = fLength * (1.0f - fFracOnWheels / (pHandling->fSuspensionForce * 4.0f)) + (pModelInfo->m_wheelScale * 0.5f - fStart);

    m_fRearHeightAboveRoad = m_fHeightAboveRoad;

    fStart = pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.z;
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecEnd.z = fStart - (fStart + m_fHeightAboveRoad) / (1.0f - (1.0f - fFracOnWheels) / (m_fTrailerSuspensionForce * 2.0f));
    pColData->m_pLineArray[TRAILER_SUPPORT_LINE_RIGHT].m_vecEnd.z = pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecEnd.z;

    for (i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelSuspensionHeights[i] = pModelInfo->m_wheelScale * 0.5f - m_fHeightAboveRoad;
    }
}

void CTrailer::ProcessControl()
{
    CAutomobile::ProcessControl();

    if (GetWasPostponed())
    {
        return;
    }

    if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
    {
        return;
    }

    if (m_pTowingVehicle && m_fSupportExtension > 0.0f)
    {
        m_fSupportExtension = CMaths::Max(0.0f, m_fSupportExtension - CTimer::GetTimeStep() * TRAILER_SUPPORT_RETRACTION_RATE);
    }
    else if (!m_pTowingVehicle && m_fSupportExtension < 1.0f)
    {
        if (m_fSupportExtension > 0.1f)
        {
            m_fSupportExtension = CMaths::Min(1.0f, m_fSupportExtension + TRAILER_SUPPORT_EXTENSION_RATE * CTimer::GetTimeStep());
        }
        else
        {
            m_fSupportExtension += TRAILER_SUPPORT_WAIT_EXTENSION_RATE * CTimer::GetTimeStep();
        }

        m_nNoOfStaticFrames = 0;
    }

    if (GetStatus() == STATUS_TRAILER)
    {
        m_fSupportMinRatio = MAX(TRAILER_TOWED_MINRATIO, m_fSupportExtension);
    }
    else
    {
        m_fSupportMinRatio = m_fSupportExtension;
    }

    m_aSupportRatios[0] = m_fSupportMinRatio;
    m_aSupportRatios[1] = m_fSupportMinRatio;
}

bool CTrailer::ProcessAI(uint32& nProcContFlags)
{
    bool nReturnValue = CAutomobile::ProcessAI(nProcContFlags);

    if (GetStatus() == STATUS_ABANDONED && (m_fSupportExtension > 0.5f || m_fSupportExtension == TRAILER_NO_SUPPORTS))
    {
        ScanForTowLink();
    }
    else if (GetStatus() == STATUS_TRAILER && m_pTowingVehicle)
    {
        if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
        {
            float fHeadingDiff = m_pTowingVehicle->GetHeading();
            float fThisHeading = GetHeading();

            if (fHeadingDiff > fThisHeading + PI)
            {
                fHeadingDiff -= TWOPI;
            }
            else if (fHeadingDiff < fThisHeading - PI)
            {
                fHeadingDiff += TWOPI;
            }

            fHeadingDiff -= fThisHeading;
            SetSteerAngle(fHeadingDiff);
        }
        else
        {
            SetBrakePedal(m_pTowingVehicle->GetBrakePedal());
        }
    }

    return nReturnValue;
}

void CTrailer::ProcessSuspension()
{
    CAutomobile::ProcessSuspension();

    if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
    {
        return;
    }

    float aWheelSpringForces[NUM_TRAILER_SUPPORTS];
    CVector aSpeeds[NUM_TRAILER_SUPPORTS];
    CVector aOffsets[NUM_TRAILER_SUPPORTS];
    int i;

    for (i = 0; i < NUM_TRAILER_SUPPORTS; i++)
    {
        aWheelSpringForces[i] = 0.0f;
        aSpeeds[i] = CVector(0.0f, 0.0f, 0.0f);
        aOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < NUM_TRAILER_SUPPORTS; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            float fTempSupportRatio = m_aSupportRatios[i] / m_fSupportMinRatio;

            CVector vecDirn = -1.0f * GetMatrix().GetUp();

            aOffsets[i] = m_aSupportColPoints[i].GetPosition() - GetPosition();

            ApplySpringCollisionAlt(m_fTrailerSuspensionForce, vecDirn, aOffsets[i], fTempSupportRatio, 1.0f, m_aSupportColPoints[i].GetNormal(), aWheelSpringForces[i]);
        }
    }

    for (i = 0; i < NUM_TRAILER_SUPPORTS; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            aSpeeds[i] = GetSpeed(aOffsets[i]);
        }
    }

    for (i = 0; i < NUM_TRAILER_SUPPORTS; i++)
    {
        if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
        {
            CVector vecDirn = -1.0f * GetMatrix().GetUp();

            if (m_aSupportColPoints[i].GetNormal().z > 0.35f)
            {
                vecDirn = -m_aSupportColPoints[i].GetNormal();
            }

            ApplySpringDampening(m_fTrailerDampingForce, aWheelSpringForces[i], vecDirn, aOffsets[i], aSpeeds[i]);
        }
    }

    if (GetStatus() != STATUS_TRAILER)
    {
        uint8 tempWheelState[2];

        for (int i = 0; i < NUM_TRAILER_SUPPORTS; i++)
        {
            tempWheelState[i] = Damage.GetWheelStatus(i);

            if (m_aSupportRatios[i] < m_fSupportMinRatio && m_fSupportMinRatio > 0.1f)
            {
                aSpeeds[i] = GetSpeed(aOffsets[i]);
                Damage.SetWheelStatus(i, DT_WHEEL_INTACT);
            }
            else
            {
                Damage.SetWheelStatus(i, DT_WHEEL_MISSING);
            }
        }

        float fAdhesiveScalar = G_fGravity * pHandling->fTractionMultiplier * 0.25f;

        ProcessCarWheelPair(0, 1, 0.0f, aSpeeds, aOffsets, fAdhesiveScalar, 0.0f, 1000.0f, true);

        Damage.SetWheelStatus(0, tempWheelState[0]);
        Damage.SetWheelStatus(1, tempWheelState[1]);
    }
}

void CTrailer::PreRender()
{
    CAutomobile::PreRender();

    CColModel& colModel = CModelInfo::GetColModel(GetModelIndex());
    CCollisionData* pColData = colModel.GetCollisionData();
    CMatrix matrix;
    CVector posn;

    if (m_aCarNodes[CAR_MISC_A] && pColData->m_nNoOfLines > MAX_WHEELS &&
        (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0 || m_vecTurnSpeed.x != 0.0f || m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f ||
         !m_nNoOfStaticFrames))
    {
        matrix.Attach((&m_aCarNodes[CAR_MISC_A]->matrix), false);

        posn = matrix.GetTranslate();

        float fAveSupportRatio = 0.5f * (m_aSupportRatios[0] + m_aSupportRatios[1]);
        if (fAveSupportRatio > m_fSupportExtension)
        {
            fAveSupportRatio = m_fSupportExtension;
        }

        float fAvePosY = posn.y / pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.y;

        posn.z = pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.z +
                 fAveSupportRatio * (pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecEnd.z - pColData->m_pLineArray[TRAILER_SUPPORT_LINE_LEFT].m_vecStart.z);
        posn.z = fAvePosY * posn.z - (1.0f - fAvePosY) * m_fHeightAboveRoad;

        if (posn.z > m_fSupportStartZ)
        {
            posn.z = m_fSupportStartZ;
        }

        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }

    if (GetModelIndex() == MODEL_FARMTR1)
    {
        float fRotCarbAngle = 0.0f;

        if (PropRotate > TWOPI)
        {
            PropRotate -= TWOPI;
        }

        fRotCarbAngle = PropRotate = PropRotate - CLAMP(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()), 0.0f, 0.1f) * CTimer::GetTimeStep();
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotCarbAngle, true);
    }
}

void CTrailer::ResetSuspension()
{
    CAutomobile::ResetSuspension();

    m_aSupportRatios[0] = 1.0f;
    m_aSupportRatios[1] = 1.0f;

    if (m_pTowingVehicle && m_fSupportExtension > TRAILER_NO_SUPPORTS)
    {
        m_fSupportExtension = 0.0f;
    }
    else
    {
        m_fSupportExtension = 1.0f;
    }
}

bool CTrailer::GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    vecResult = pModelInfo->GetPosnOnVehicle(VEHICLE_HOOKUP_POSN);

    if (pVeh && pVeh->GetModelIndex() == MODEL_TOWTRUCK)
    {
        return false;
    }

    if (vecResult.x != 0.0f || vecResult.y != 0.0f || vecResult.z != 0.0f)
    {
        vecResult = GetMatrix() * vecResult;

        return true;
    }

    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = pModelInfo->GetColModel().GetBoundBoxMax().y + 1.0f;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;

        return true;
    }

    return false;
}

bool CTrailer::GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    if (bGenericPosOk || GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y - TRAILER_TOWBAR_OFFSET_Y;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;

        return true;
    }

    return false;
}

bool CTrailer::SetTowLink(CVehicle* pTractor, bool bWarpPosition)
{
    if (!pTractor)
    {
        return false;
    }

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_ABANDONED)
    {
        SetStatus(STATUS_TRAILER);

        m_pTowingVehicle = pTractor;
        REGISTER_REFERENCE(m_pTowingVehicle, (CEntity**)&m_pTowingVehicle);

        pTractor->m_pVehicleBeingTowed = this;
        RegisterReference((CEntity**)&pTractor->m_pVehicleBeingTowed);

        RemoveFromMovingList();
        pTractor->RemoveFromMovingList();

        AddToMovingList();
        pTractor->AddToMovingList();

        if (bWarpPosition)
        {
            if (m_fSupportExtension > TRAILER_NO_SUPPORTS)
            {
                m_fSupportExtension = 0.0f;
            }

            SetHeading(pTractor->GetHeading());

            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (!GetTowHitchPos(vecTowHitchPos, true, this))
            {
                return false;
            }

            if (!pTractor->GetTowBarPos(vecTowBarPos, true, this))
            {
                return false;
            }

            vecTowHitchPos -= GetPosition();

            SetPosition(vecTowBarPos - vecTowHitchPos);

            SetMoveSpeed(pTractor->GetMoveSpeed());

            PlaceOnRoadProperly();
        }
        else
        {
            pTractor->UpdateTractorLink(true, false);
        }

        pTractor->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAILER_ATTACH, 0.0f);

        return true;
    }

    return false;
}

bool CTrailer::BreakTowLink()
{
    if (m_pTowingVehicle)
    {
        m_pTowingVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAILER_DETACH, 0.0f);
    }

    if (m_pTowingVehicle)
    {
        if (m_pTowingVehicle->m_pVehicleBeingTowed)
        {
            m_pTowingVehicle->m_pVehicleBeingTowed->CleanUpOldReference((CEntity**)&m_pTowingVehicle->m_pVehicleBeingTowed);
            m_pTowingVehicle->m_pVehicleBeingTowed = NULL;
        }

        m_pTowingVehicle->CleanUpOldReference((CEntity**)&m_pTowingVehicle);
        m_pTowingVehicle = NULL;
    }

    if (GetStatus() == STATUS_TRAILER)
    {
        SetStatus(STATUS_ABANDONED);

        return true;
    }

    return false;
}

void CTrailer::ScanForTowLink()
{
    if (m_pTowingVehicle)
    {
        return;
    }

    if (GetModelIndex() == MODEL_FARMTR1)
    {
        return;
    }

    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

    if (!GetTowHitchPos(vecTowHitchPos, false, this))
        return;

    CEntity* ppResults[TRAILER_TOW_SCAN_MAX_ENTITIES];
    int16 nNum, i;
    CWorld::FindObjectsInRange(vecTowHitchPos, TRAILER_TOW_SCAN_RANGE, true, &nNum, TRAILER_TOW_SCAN_MAX_ENTITIES, ppResults, false, true, false, false, false);

    CVehicle* pVehicle;
    CVector vecDiff;
    for (i = 0; i < nNum; i++)
    {
        pVehicle = (CVehicle*)ppResults[i];

        if (pVehicle != this && pVehicle->GetTowBarPos(vecTowBarPos, false, this))
        {
            CVector vecDiff = vecTowHitchPos - vecTowBarPos;

            if (vecDiff.Magnitude2D() < RELINK_TRAILER_DIFF_LIMIT_XY && CMaths::Abs(vecDiff.z) < RELINK_TRAILER_DIFF_LIMIT_Z)
            {
                SetTowLink(pVehicle, false);

                return;
            }
        }
    }
}

int32 CTrailer::ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints)
{
    if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
    {
        return CAutomobile::ProcessEntityCollision(pEntity, aColPoints);
    }

    m_nVehicleFlags.bVehicleColProcessed = true;

    {
        CColModel& colModel = GetColModel();
        CCollisionData* pColData = colModel.GetCollisionData();

        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions = 0;

        float aWheelRatios[NUM_TRAILER_LINES] = {m_aWheelRatios[0], m_aWheelRatios[1], m_aWheelRatios[2], m_aWheelRatios[3], m_aSupportRatios[0], m_aSupportRatios[1]};

        CColPoint aWheelColPoints[NUM_TRAILER_LINES];

        if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        {
            pColData->m_nNoOfLines = 0;
        }

        int32 nNoOfTris = -1;
        int32 nOtherNoOfTris = -1;

        if (m_pTowingVehicle == pEntity || m_pVehicleBeingTowed == pEntity)
        {
            nNoOfTris = pColData->m_nNoOfTriangles;
            pColData->m_nNoOfTriangles = 0;

            nOtherNoOfTris = pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles;
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = 0;
        }

        nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(), aColPoints, aWheelColPoints, aWheelRatios, false);

        if (nNoOfTris >= 0)
        {
            pColData->m_nNoOfTriangles = nNoOfTris;
        }

        if (nOtherNoOfTris >= 0)
        {
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = nOtherNoOfTris;
        }

        if (pColData->m_nNoOfLines == 0)
        {
            pColData->m_nNoOfLines = NUM_TRAILER_LINES;
        }
        else
        {
            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                if (aWheelRatios[i] < TRAILER_BILLS_EXTENSION_LIMIT && aWheelRatios[i] < m_aWheelRatios[i])
                {
                    nNoOfWheelCollisions++;

                    m_aWheelRatios[i] = aWheelRatios[i];
                    m_aWheelColPoints[i] = aWheelColPoints[i];
                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical*)pEntity;
                        REGISTER_REFERENCE(pEntity, (CEntity**)&m_aGroundPhysicalPtrs[i]);

                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }

            // the support lines are 4 and 5
            for (int i = 0; i < NUM_TRAILER_SUPPORTS; i++)
            {
                if (aWheelRatios[i + TRAILER_SUPPORT_LINE_LEFT] < TRAILER_BILLS_EXTENSION_LIMIT && aWheelRatios[i + TRAILER_SUPPORT_LINE_LEFT] < m_aSupportRatios[i])
                {
                    nNoOfWheelCollisions++;

                    m_aSupportRatios[i] = aWheelRatios[i + TRAILER_SUPPORT_LINE_LEFT];
                    m_aSupportColPoints[i] = aWheelColPoints[i + TRAILER_SUPPORT_LINE_LEFT];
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
