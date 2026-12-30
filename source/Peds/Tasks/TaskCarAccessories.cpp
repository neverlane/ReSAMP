#include "TaskCarAccessories.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/DamageMgr.h"
#include "../../Vehicles/Heli.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Vehicles/VehicleAnimGroupData.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Garages.h"
#include "../../World/PathFind.h"
#include "../../World/Pools.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Events/EventGroup.h"
#include "../Events/Events.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../PedPlacement.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Route.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskPlayer.h"
#include "TaskTypes.h"

const float CTaskComplexGoToCarDoorAndStandStill::ms_fTargetRadius = 0.5f;
const float CTaskComplexGoToCarDoorAndStandStill::ms_fSlowDownDistance = 4.0f;
const float CTaskComplexGoToCarDoorAndStandStill::ms_fMaxSeekDistance = 50.0f;
const int CTaskComplexGoToCarDoorAndStandStill::ms_iMaxSeekTime = 30000;
const float CTaskComplexGoToCarDoorAndStandStill::ms_fSmallDistSq = 0.1f * 0.1f;

CTaskComplexGoToCarDoorAndStandStill::CTaskComplexGoToCarDoorAndStandStill(CVehicle* pTargetVehicle, const int iMoveState, const bool bIsDriver, const int iTargetSeat,
                                                                           const float fTargetRadius, const float fSlowDownDistance, const float fMaxSeekDistance,
                                                                           const int iMaxSeekTime) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iMoveState(iMoveState), m_bIsDriver(bIsDriver), m_fTargetRadius(fTargetRadius), m_fSlowDownDistance(fSlowDownDistance),
    m_fMaxSeekDistance(fMaxSeekDistance), m_iMaxSeekTime(iMaxSeekTime), m_iTargetDoor(0), m_vTarget(0.0f, 0.0f, 0.0f), m_iTargetSeat(iTargetSeat), m_bTryingToEnterInWater(false),
    m_bAchievedTargetDoor(false), m_RouteToDoor(NULL)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexGoToCarDoorAndStandStill::~CTaskComplexGoToCarDoorAndStandStill()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_RouteToDoor)
        delete m_RouteToDoor;
}

CTask* CTaskComplexGoToCarDoorAndStandStill::CreateNextSubTask(CPed* pPed)
{
    CTask* p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
            m_vTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        {
            const float dz = CMaths::Abs(((CTaskSimpleGoToPoint*)m_pSubTask)->GetTarget().z - pPed->GetPosition().z);
            if (((CTaskSimpleGoToPoint*)m_pSubTask)->WasTaskSuccessful() && dz < GO_TO_CAR_DOOR_MAX_HEIGHT_DIFF)
                m_bAchievedTargetDoor = true;
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE:
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            p = CreateFirstSubTask(pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            if (m_bTryingToEnterInWater && (m_vTarget - pPed->GetPosition()).Magnitude2D() < 0.5f)
                m_bAchievedTargetDoor = true;
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
    }
    return p;
}

bool CTaskComplexGoToCarDoorAndStandStill::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (m_bTryingToEnterInWater && m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE && pEvent &&
        (pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER || pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR))
        return false;
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

bool CTaskComplexGoToCarDoorAndStandStill::IsVehicleInRange(const CPed& ped) const
{
    const CVector& vVehiclePos = m_pTargetVehicle->GetPosition();
    const CVector& vPedPos = ped.GetPosition();
    CVector vDiff;
    vDiff.FromSubtract(vVehiclePos, vPedPos);
    return vDiff.MagnitudeSqr() < m_fMaxSeekDistance * m_fMaxSeekDistance;
}

CTask* CTaskComplexGoToCarDoorAndStandStill::CreateFirstSubTask(CPed* pPed)
{
    if (!IsVehicleInRange(*pPed))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    if (m_bTryingToEnterInWater)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    if (m_bIsDriver)
    {
        if (m_iTargetSeat)
        {
            m_iTargetDoor = m_iTargetSeat;
            m_vTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, m_vTarget);
            if (blocked)
            {
                ComputeRouteToDoor(*pPed);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
            }
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
        }
        if (CCarEnterExit::GetNearestCarDoor(*pPed, *m_pTargetVehicle, m_vTarget, m_iTargetDoor))
        {
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iMaxSeekTime);
            bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, m_vTarget);
            if (blocked)
            {
                ComputeRouteToDoor(*pPed);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
            }
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    }
    if (m_iTargetSeat == 0)
    {
        bool bRequirePassengerSeatNotBeingUsed = true;
        bool bRequirePassengerDoorNotBeingUsed = true;
        bool bRequirePassengerDoorNotBlocked = true;
        if (CCarEnterExit::GetNearestCarPassengerDoor(*pPed, *m_pTargetVehicle, m_vTarget, m_iTargetDoor, bRequirePassengerSeatNotBeingUsed, bRequirePassengerDoorNotBeingUsed,
                                                      bRequirePassengerDoorNotBlocked))
        {
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iMaxSeekTime);
            bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, m_vTarget);
            if (blocked)
            {
                ComputeRouteToDoor(*pPed);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
            }
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
        }
        bRequirePassengerDoorNotBeingUsed = false;
        if (CCarEnterExit::GetNearestCarPassengerDoor(*pPed, *m_pTargetVehicle, m_vTarget, m_iTargetDoor, bRequirePassengerSeatNotBeingUsed, bRequirePassengerDoorNotBeingUsed,
                                                      bRequirePassengerDoorNotBlocked))
        {
            bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, m_vTarget);
            if (blocked)
            {
                ComputeRouteToDoor(*pPed);
                return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
            }
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE, pPed);
        }
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    }
    const int iPassengerIndex = CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetSeat);
    if (m_pTargetVehicle->pPassengers[iPassengerIndex] && m_pTargetVehicle->pPassengers[iPassengerIndex]->m_nPedFlags.bDontDragMeOutCar)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
    m_iTargetDoor = m_iTargetSeat;
    m_vTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iMaxSeekTime);
    bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, m_vTarget);
    if (blocked)
    {
        ComputeRouteToDoor(*pPed);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
}

void CTaskComplexGoToCarDoorAndStandStill::ComputeRouteToDoor(const CPed& ped)
{
    if (!m_RouteToDoor)
        m_RouteToDoor = new CPointRoute;
    m_RouteToDoor->Clear();
    int ped_side = CPedGeometryAnalyser::ComputeEntityHitSide(ped.GetPosition(), *m_pTargetVehicle);
    int door_side = CPedGeometryAnalyser::ComputeEntityHitSide(m_vTarget, *m_pTargetVehicle);
    CVector normals[4];
    float dists[4];
    float d;
    CVector proj_pedpos, proj_doorpos;
    CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(ped.GetPosition().z, *m_pTargetVehicle, normals, dists);
    d = DotProduct(normals[ped_side], ped.GetPosition());
    proj_pedpos.FromAdd(ped.GetPosition(), normals[ped_side] * -(d + dists[ped_side]));
    d = DotProduct(normals[door_side], m_vTarget);
    proj_doorpos.FromAdd(m_vTarget, normals[door_side] * -(d + dists[door_side]));
    CPointRoute tmproute;
    CPedGeometryAnalyser::ComputeRouteRoundEntityBoundingBox(ped, proj_pedpos, *m_pTargetVehicle, proj_doorpos, tmproute, 0);
    m_RouteToDoor->Add(proj_pedpos);
    for (int i = 0; i < tmproute.GetSize(); i++)
        m_RouteToDoor->Add(tmproute.Get(i));
    m_RouteToDoor->Add(proj_doorpos);
}

CTask* CTaskComplexGoToCarDoorAndStandStill::CreateSubTask(const int iSubTaskType, CPed* pPed) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            pPed->m_nPedFlags.bHasJustLeftCar = true;
            pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, true, false);
            break;
        case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
            pSubTask = new CTaskComplexFollowPointRoute(m_iMoveState, *m_RouteToDoor, 0, CTaskComplexFollowPointRoute::ms_fTargetRadius,
                                                        CTaskComplexFollowPointRoute::ms_fSlowDownDistance, false, false, false);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pSubTask = new CTaskSimpleStandStill(1, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            pSubTask = new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, 0);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE:
            pPed->m_nPedFlags.bHasJustLeftCar = true;
            pSubTask = new CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse(m_pTargetVehicle, m_iTargetDoor, m_vTarget, m_iMoveState);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            pSubTask = new CTaskSimplePause(1);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
        default:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexGoToCarDoorAndStandStill::ControlSubTask(CPed* pPed)
{
    CTask* pReturnTask = NULL;
    CVector vNewTarget, vDiff;
    if (!m_pTargetVehicle)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE:
            vNewTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            if (!IsVehicleInRange(*pPed))
            {
                m_vTarget = vNewTarget;
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
            else
            {
                bool blocked = CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(*pPed, *m_pTargetVehicle, vNewTarget);
                if (!blocked)
                {
                    m_vTarget = vNewTarget;
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
                }
                else
                {
                    vDiff = m_vTarget - vNewTarget;
                    if (vDiff.MagnitudeSqr() > ms_fSmallDistSq)
                    {
                        m_vTarget = vNewTarget;
                        pReturnTask = CreateFirstSubTask(pPed);
                    }
                    else
                        pReturnTask = m_pSubTask;
                }
            }
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            vNewTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            if (!IsVehicleInRange(*pPed))
            {
                m_vTarget = vNewTarget;
                pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            }
            else if (0 == m_iTargetSeat)
            {
                int iNewTargetDoor = 0;
                bool bFoundValidDoor;
                if (m_bIsDriver)
                    bFoundValidDoor = CCarEnterExit::GetNearestCarDoor(*pPed, *m_pTargetVehicle, vNewTarget, iNewTargetDoor);
                else
                {
                    const bool bRequirePassengerSeatNotBeingUsed = true;
                    const bool bRequirePassengerDoorNotBeingUsed = true;
                    const bool bRequirePassengerDoorNotBlocked = true;
                    bFoundValidDoor = CCarEnterExit::GetNearestCarPassengerDoor(*pPed, *m_pTargetVehicle, vNewTarget, iNewTargetDoor, bRequirePassengerSeatNotBeingUsed,
                                                                                bRequirePassengerDoorNotBeingUsed, bRequirePassengerDoorNotBlocked);
                }
                if (bFoundValidDoor)
                {
                    pReturnTask = m_pSubTask;
                    m_vTarget = vNewTarget;
                    m_iTargetDoor = iNewTargetDoor;
                    CTaskSimpleGoToPoint* p = (CTaskSimpleGoToPoint*)m_pSubTask;
                    p->SetTarget(m_vTarget, m_fTargetRadius, false);
                }
                else if (m_bIsDriver)
                {
                    m_vTarget = vNewTarget;
                    pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
                }
                else
                {
                    const bool bRequirePassengerSeatNotBeingUsed = true;
                    const bool bRequirePassengerDoorNotBeingUsed = false;
                    const bool bRequirePassengerDoorNotBlocked = true;
                    bFoundValidDoor = CCarEnterExit::GetNearestCarPassengerDoor(*pPed, *m_pTargetVehicle, vNewTarget, iNewTargetDoor, bRequirePassengerSeatNotBeingUsed,
                                                                                bRequirePassengerDoorNotBeingUsed, bRequirePassengerDoorNotBlocked);
                    if (bFoundValidDoor)
                    {
                        m_iTargetDoor = iNewTargetDoor;
                        m_vTarget = vNewTarget;
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE, pPed);
                    }
                    else
                    {
                        m_vTarget = vNewTarget;
                        pReturnTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
                    }
                }
            }
            else
            {
                vNewTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
                m_vTarget = vNewTarget;
                CTaskSimpleGoToPoint* p = (CTaskSimpleGoToPoint*)m_pSubTask;
                p->SetTarget(m_vTarget, m_fTargetRadius, false);
                pReturnTask = m_pSubTask;
            }
            pPed->m_nPedFlags.bPushOtherPeds = true;
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE:
            if (m_iTargetDoor)
                m_vTarget = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            pReturnTask = m_pSubTask;
            break;
    }
    return pReturnTask;
}

const float CTaskSimpleCarAlign::ms_fMinHeightForJump = 4.4f;

CTaskSimpleCarAlign::CTaskSimpleCarAlign(CVehicle* pTargetVehicle, const CVector& vTargetDoorPos, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_vTargetDoorPos(vTargetDoorPos), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarAlign::~CTaskSimpleCarAlign()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarAlign::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

bool CTaskSimpleCarAlign::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!m_pAnim)
    {
        FixHeading(pPed);
        StartAnim(pPed);
    }
    return false;
}

bool CTaskSimpleCarAlign::SetPedPosition(CPed* pPed)
{
    CVector realDoorPos = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarAlign::FixHeading(CPed* pPed)
{
    if (m_pTargetVehicle && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        bool bIsLeftDoor = false;
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
            bIsLeftDoor = true;
        CVector vCar = m_pTargetVehicle->GetMatrix().GetRight();
        if (bIsLeftDoor)
            vCar *= -1.0f;
        const float fDot = DotProduct(vCar, pPed->GetForward());
        if (fDot > 0.0f && fDot < CAR_ALIGN_FIX_HEADING_MAX_DOT)
        {
            // the first GetForward's result is dropped
            CVector vPed = pPed->GetForward();
            const float alpha = DotProduct(vCar, pPed->GetForward());
            CVector APrime = vCar;
            APrime *= alpha;
            CVector B;
            B.FromSubtract(pPed->GetForward(), APrime);
            CVector vForward;
            vForward.FromSubtract(B, APrime);
            float fDesiredHeading = CMaths::GetRadianAngleBetweenPoints(vForward.x, vForward.y, 0.0f, 0.0f);
            fDesiredHeading = CMaths::LimitRadianAngle(fDesiredHeading);
            pPed->SetDesiredHeading(fDesiredHeading);
            pPed->SetCurrentHeading(fDesiredHeading);
        }
    }
}

void CTaskSimpleCarAlign::StartAnim(const CPed* pPed)
{
    int animID;

    const CVector vecDoorPos = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor);
    float fHeight = vecDoorPos.z - pPed->GetPosition().z;
    if (fHeight < 0.0f)
        fHeight = 0.0f;
    if (CAR_DOOR_LF == m_iTargetDoor || m_iTargetDoor == CAR_DOOR_LR)
    {
        if (fHeight > ms_fMinHeightForJump)
            animID = ANIM_VEH_ALIGNHI_LHS;
        else
            animID = ANIM_VEH_ALIGN_LHS;
    }
    else
    {
        if (fHeight > ms_fMinHeightForJump)
            animID = ANIM_VEH_ALIGNHI_RHS;
        else
            animID = ANIM_VEH_ALIGN_RHS;
    }
    const int animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarAlignCB, this);
}

void CTaskSimpleCarAlign::FinishAnimCarAlignCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarAlign* pTask = (CTaskSimpleCarAlign*)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

CTaskSimpleCarOpenDoorFromOutside::CTaskSimpleCarOpenDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility,
                                                                     const bool bQuitAfterOpeningDoor) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility),
    m_bQuitAfterOpeningDoor(bQuitAfterOpeningDoor), m_fDoorStartRatio(0.0f)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarOpenDoorFromOutside::~CTaskSimpleCarOpenDoorFromOutside()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarOpenDoorFromOutside::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        if (m_pTargetVehicle)
        {
            int animGroup;
            int animID;
            ComputeAnimID(animGroup, animID);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroup, animID, 1.0f);
        }
        return true;
    }
    return false;
}

bool CTaskSimpleCarOpenDoorFromOutside::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!CVehicleAnimGroupData::DoOpenDoorBeforeGettingIn(m_pTargetVehicle->pHandling->AnimGroup))
    {
        int animGroupId, animId;
        ComputeAnimID(animGroupId, animId);
        m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, 1.0f);
        return true;
    }
    if (!m_pAnim)
    {
        m_fDoorStartRatio = m_pTargetVehicle->GetDooorAngleOpenRatio((uint32)m_iTargetDoor);
        StartAnim(pPed);
    }
    float fTimeToBeginOpenDoor;
    float fTimeToEndOpenDoor;
    CVehicleAnimGroupData::ComputeProcessDoorTimes(m_pTargetVehicle->pHandling->AnimGroup, 0, fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
    const float fCurrTime = m_pAnim->GetCurrentTime();
    if (fCurrTime < fTimeToBeginOpenDoor && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        eDoors DoorId;
        switch (m_iTargetDoor)
        {
            case CAR_DOOR_LF:
                DoorId = FRONT_LEFT_DOOR;
                break;
            case CAR_DOOR_LR:
                DoorId = REAR_LEFT_DOOR;
                break;
            case CAR_DOOR_RF:
                DoorId = FRONT_RIGHT_DOOR;
                break;
            case CAR_DOOR_RR:
            default:
                DoorId = REAR_RIGHT_DOOR;
                break;
        }
        const float fRatio = m_fDoorStartRatio * (1 - fCurrTime / fTimeToBeginOpenDoor);
        m_pTargetVehicle->OpenDoor(pPed, m_iTargetDoor, DoorId, fRatio, false);
    }
    else
    {
        const int animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, m_pAnim->GetAnimId());
        m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroup, m_pAnim->GetAnimId(), m_pAnim->GetCurrentTime());
    }
    return false;
}

bool CTaskSimpleCarOpenDoorFromOutside::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarOpenDoorFromOutside::ComputeAnimID(int& animGroup, int& animID) const
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            animID = ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS;
            break;
        case CAR_DOOR_LR:
            animID = ANIM_VEH_OPEN_OUTSIDE_REAR_LHS;
            break;
        case CAR_DOOR_RF:
            animID = ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS;
            break;
        case CAR_DOOR_RR:
            animID = ANIM_VEH_OPEN_OUTSIDE_REAR_RHS;
            break;
    }
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
}

void CTaskSimpleCarOpenDoorFromOutside::StartAnim(const CPed* pPed)
{
    int animGroup;
    int animID;
    ComputeAnimID(animGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarOpenDoorFromOutsideCB, this);
}

void CTaskSimpleCarOpenDoorFromOutside::FinishAnimCarOpenDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarOpenDoorFromOutside* p = (CTaskSimpleCarOpenDoorFromOutside*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
    // the server may have taken the car away meanwhile
    if (p->m_pTargetVehicle == NULL)
        return;
    int animGroupId;
    int animId;
    p->ComputeAnimID(animGroupId, animId);
    p->m_pTargetVehicle->ProcessOpenDoor(NULL, p->m_iTargetDoor, animGroupId, animId, 1.0f);
}

CTaskSimpleCarOpenLockedDoorFromOutside::CTaskSimpleCarOpenLockedDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarOpenLockedDoorFromOutside::~CTaskSimpleCarOpenLockedDoorFromOutside()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarOpenLockedDoorFromOutside::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

bool CTaskSimpleCarOpenLockedDoorFromOutside::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

bool CTaskSimpleCarOpenLockedDoorFromOutside::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarOpenLockedDoorFromOutside::StartAnim(const CPed* pPed)
{
    int animID, animGroup;
    if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
        animID = ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS;
    else
        animID = ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS;
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarOpenLockedDoorFromOutsideCB, this);
}

void CTaskSimpleCarOpenLockedDoorFromOutside::FinishAnimCarOpenLockedDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarOpenLockedDoorFromOutside* p = (CTaskSimpleCarOpenLockedDoorFromOutside*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimplePickUpBike::CTaskSimplePickUpBike(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimplePickUpBike::~CTaskSimplePickUpBike()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimplePickUpBike::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        ((CBike*)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp = false;
        return true;
    }
    return false;
}

bool CTaskSimplePickUpBike::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    if (!((CBike*)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp && m_pAnim)
    {
        if ((m_pAnim->GetAnimId() == ANIM_VEH_ALIGN_LHS || m_pAnim->GetAnimId() == ANIM_VEH_ALIGN_RHS) && m_pAnim->GetCurrentTime() > PICK_UP_BIKE_LIFT_TIME)
            ((CBike*)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp = true;
        else if ((m_pAnim->GetAnimId() == ANIM_VEH_ALIGNHI_LHS || m_pAnim->GetAnimId() == ANIM_VEH_ALIGNHI_RHS) && m_pAnim->GetCurrentTime() > PICK_UP_BIKE_LIFT_TIME)
            ((CBike*)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp = true;
    }
    return false;
}

bool CTaskSimplePickUpBike::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimplePickUpBike::StartAnim(const CPed* pPed)
{
    int animGroup;
    int animID;
    if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
    {
        if (m_pTargetVehicle->GetMatrix().GetRight().z > 0.0f)
            animID = ANIM_VEH_ALIGN_LHS;
        else
            animID = ANIM_VEH_ALIGNHI_LHS;
    }
    else
    {
        if (m_pTargetVehicle->GetMatrix().GetRight().z < 0.0f)
            animID = ANIM_VEH_ALIGN_RHS;
        else
            animID = ANIM_VEH_ALIGNHI_RHS;
    }
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimPickUpBikeCB, this);
}

void CTaskSimplePickUpBike::FinishAnimPickUpBikeCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimplePickUpBike* p = (CTaskSimplePickUpBike*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleCarCloseDoorFromInside::CTaskSimpleCarCloseDoorFromInside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarCloseDoorFromInside::~CTaskSimpleCarCloseDoorFromInside()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarCloseDoorFromInside::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        if (m_pTargetVehicle)
        {
            int animGroupID;
            int animID;
            ComputeAnimID(animGroupID, animID);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupID, animID, 1.0f);
        }
    }
    return false;
}

bool CTaskSimpleCarCloseDoorFromInside::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!CVehicleAnimGroupData::DoCloseDoorAfterGettingIn(m_pTargetVehicle->pHandling->AnimGroup))
    {
        int animGroupId, animId;
        ComputeAnimID(animGroupId, animId);
        m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, 1.0f);
        return true;
    }
    if (!m_pAnim)
    {
        StartAnim(pPed);
    }
    const int animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, m_pAnim->GetAnimId());
    m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, m_pAnim->GetAnimId(), m_pAnim->GetCurrentTime());
    return false;
}

bool CTaskSimpleCarCloseDoorFromInside::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarCloseDoorFromInside::ComputeAnimID(int& animGroupId, int& animId) const
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            animId = ANIM_VEH_CLOSE_INSIDE_FRONT_LHS;
            break;
        case CAR_DOOR_LR:
            animId = ANIM_VEH_CLOSE_INSIDE_REAR_LHS;
            break;
        case CAR_DOOR_RF:
            animId = ANIM_VEH_CLOSE_INSIDE_FRONT_RHS;
            break;
        case CAR_DOOR_RR:
            animId = ANIM_VEH_CLOSE_INSIDE_REAR_RHS;
            break;
    }
    animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animId);
}

void CTaskSimpleCarCloseDoorFromInside::StartAnim(const CPed* pPed)
{
    int animGroupID;
    int animID;
    ComputeAnimID(animGroupID, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroupID, (AnimationId)animID, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarCloseDoorFromInsideCB, this);
}

void CTaskSimpleCarCloseDoorFromInside::FinishAnimCarCloseDoorFromInsideCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarCloseDoorFromInside* p = (CTaskSimpleCarCloseDoorFromInside*)pData;
    p->m_bIsFinished = true;
    if (p->m_pTargetVehicle)
    {
        int animGroup;
        int animID;
        p->ComputeAnimID(animGroup, animID);
        p->m_pTargetVehicle->ProcessOpenDoor(NULL, p->m_iTargetDoor, animGroup, animID, 1.0f);
    }
    if (p->m_pAnim)
        p->m_pAnim->SetBlendDelta(-1000.0f);
    p->m_pAnim = NULL;
}

CTaskSimpleCarCloseDoorFromOutside::CTaskSimpleCarCloseDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarCloseDoorFromOutside::~CTaskSimpleCarCloseDoorFromOutside()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarCloseDoorFromOutside::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        if (m_pTargetVehicle)
        {
            int animGroupId;
            int animId;
            ComputeAnimID(animGroupId, animId);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, 1.0f);
        }
        return true;
    }
    return false;
}

bool CTaskSimpleCarCloseDoorFromOutside::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!CVehicleAnimGroupData::DoCloseDoorAfterGettingOut(m_pTargetVehicle->pHandling->AnimGroup))
        return true;
    if (!m_pAnim)
    {
        StartAnim(pPed);
        if (!m_pAnim)
            return true;
    }
    int animGroupId, animId;
    ComputeAnimID(animGroupId, animId);
    m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, m_pAnim->GetCurrentTime());
    return false;
}

bool CTaskSimpleCarCloseDoorFromOutside::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarCloseDoorFromOutside::StartAnim(const CPed* pPed)
{
    bool bEngineOnFire;
    CVector vecRoadHeight = pPed->GetPosition();
    CPedPlacement::FindZCoorForPed(&vecRoadHeight);
    if (vecRoadHeight.z < pPed->GetPosition().z - 1.0f)
    {
        m_bIsFinished = true;
        return;
    }
    m_pTargetVehicle->m_nNoOfStaticFrames = 0;
    m_pTargetVehicle->m_vecMoveSpeed += CVector(CAR_CLOSE_DOOR_NUDGE, CAR_CLOSE_DOOR_NUDGE, CAR_CLOSE_DOOR_NUDGE);
    m_pTargetVehicle->m_vecTurnSpeed += CVector(CAR_CLOSE_DOOR_NUDGE, CAR_CLOSE_DOOR_NUDGE, CAR_CLOSE_DOOR_NUDGE);
    CPad* pPad = pPed->IsPlayer() ? ((CPlayerPed*)pPed)->GetPadFromPlayer() : NULL;
    bEngineOnFire = false;
    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (((CAutomobile*)m_pTargetVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
            bEngineOnFire = true;
    }
    if ((pPad && !pPad->IsDisabled() && m_pTargetVehicle->m_eDoorLockState != CARLOCK_FORCE_SHUT_DOORS &&
         (pPad->GetTarget() || pPad->GetLeftStickX() || pPad->GetLeftStickY() || pPad->GetDPadUp() || pPad->GetDPadDown() || pPad->GetDPadLeft() || pPad->GetDPadRight())) ||
        m_pTargetVehicle->m_pFire || bEngineOnFire)
    {
        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            if (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
            {
                // the door now swings free (DT_DOOR_SWINGING_FREE or DT_DOOR_BASHED_AND_SWINGING_FREE)
                uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
            }
        }
        m_bIsFinished = true;
        return;
    }
    int animGroupId, animId;
    ComputeAnimID(animGroupId, animId);
    m_pAnim = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroupId, (AnimationId)animId);
    m_pAnim->SetFinishCallback(FinishAnimCarCloseDoorFromOutsideCB, this);
}

void CTaskSimpleCarCloseDoorFromOutside::ComputeAnimID(int& animGroupId, int& animId)
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            animId = ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS;
            break;
        case CAR_DOOR_LR:
            animId = ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS;
            break;
        case CAR_DOOR_RF:
            animId = ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS;
            break;
        case CAR_DOOR_RR:
            animId = ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS;
            break;
    }
    animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animId);
}

void CTaskSimpleCarCloseDoorFromOutside::FinishAnimCarCloseDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarCloseDoorFromOutside* p = (CTaskSimpleCarCloseDoorFromOutside*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleCarGetIn::CTaskSimpleCarGetIn(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarGetIn::~CTaskSimpleCarGetIn()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarGetIn::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

static const float BMX_PUSHOFF_FORCE_MULT = 0.01f;
static const float BMX_PUSHOFF_START_FRAME = 10.0f;

bool CTaskSimpleCarGetIn::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_bIsFinished)
    {
        // sa-mp: keep the weapon in the vehicle (no RemoveWeaponWhenEnteringVehicle)
        return true;
    }
    if (!m_pAnim)
        StartAnim(pPed);
    if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && m_pAnim && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
        (m_pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || m_pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS || m_pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS ||
         m_pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS) &&
        m_pAnim->GetCurrentTime() > BMX_PUSHOFF_START_FRAME / 30.0f)
    {
        float fPushForce = 1.0f;
        fPushForce = BMX_PUSHOFF_FORCE_MULT * m_pTargetVehicle->m_fMass * CTimer::GetTimeStep();
        m_pTargetVehicle->ApplyMoveForce(fPushForce * m_pTargetVehicle->GetMatrix().GetForward());
    }
    return false;
}

bool CTaskSimpleCarGetIn::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarGetIn::StartAnim(const CPed* pPed)
{
    int animGroup;
    int animID = ANIM_VEH_GETIN_FRONT_LHS;
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            animID = ANIM_VEH_GETIN_FRONT_LHS;
            break;
        case CAR_DOOR_LR:
            animID = ANIM_VEH_GETIN_REAR_LHS;
            break;
        case CAR_DOOR_RF:
            animID = ANIM_VEH_GETIN_FRONT_RHS;
            break;
        case CAR_DOOR_RR:
            animID = ANIM_VEH_GETIN_REAR_RHS;
            break;
        case CAR_WINDSCREEN:
            animID = ANIM_VEH_GETIN_WINDOW;
            break;
    }
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
    if (animGroup == ANIM_VEH_CONVERTIBLE && m_iTargetDoor == CAR_DOOR_LF &&
        (m_pTargetVehicle->IsDoorMissing((uint32)m_iTargetDoor) || !m_pTargetVehicle->IsDoorClosed((uint32)m_iTargetDoor)))
        animGroup = ANIM_VEH_STD;
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarGetInCB, this);
}

void CTaskSimpleCarGetIn::FinishAnimCarGetInCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarGetIn* pTask = (CTaskSimpleCarGetIn*)pData;
    pTask->m_bIsFinished = true;
    if (pTask->m_pAnim)
        pTask->m_pAnim->SetBlendDelta(-1000.0f);
    pTask->m_pAnim = NULL;
}

CTaskSimpleCarShuffle::CTaskSimpleCarShuffle(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarShuffle::~CTaskSimpleCarShuffle()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarShuffle::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

bool CTaskSimpleCarShuffle::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

bool CTaskSimpleCarShuffle::SetPedPosition(CPed* pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (m_pAnim && m_pAnim->GetBlendAmount() > CAR_SHUFFLE_MIN_BLEND)
            m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
        else
            pPed->SetPedPositionInCar();
    }
    else
        m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarShuffle::StartAnim(const CPed* pPed)
{
    const int animId = ANIM_VEH_SHUFFLE_RHS;
    const int animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animId);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroupId, (AnimationId)animId, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarShuffleCB, this);
}

void CTaskSimpleCarShuffle::FinishAnimCarShuffleCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarShuffle* p = (CTaskSimpleCarShuffle*)pData;
    if (p->m_pAnim)
        p->m_pAnim->SetBlendDelta(-1000.0f);
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleCarWaitToSlowDown::CTaskSimpleCarWaitToSlowDown(CVehicle* pTargetVehicle, const int iSlowType) : CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_iSlowType(iSlowType)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarWaitToSlowDown::~CTaskSimpleCarWaitToSlowDown()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarWaitToSlowDown::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage*)pEvent)->HasKilledPed())
        return true;
    m_iSlowType = DONT_WAIT;
    return false;
}

bool CTaskSimpleCarWaitToSlowDown::SetPedPosition(CPed* pPed)
{
    if (m_pTargetVehicle)
        pPed->SetPedPositionInCar();
    return true;
}

bool CTaskSimpleCarWaitToSlowDown::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_iSlowType == DONT_WAIT)
        return true;
    bool bReturnValue = false;
    switch (m_iSlowType)
    {
        case SLOW_ENOUGH_TO_STEP_OR_JUMP:
            bReturnValue = m_pTargetVehicle->CanPedStepOutCar(false) || m_pTargetVehicle->CanPedJumpOutCar(pPed);
            break;
        case SLOW_ENOUGH_TO_STEP:
            bReturnValue = m_pTargetVehicle->CanPedStepOutCar(false);
            break;
    }
    return bReturnValue;
}

CTaskSimpleCarWaitForDoorNotToBeInUse::CTaskSimpleCarWaitForDoorNotToBeInUse(CVehicle* pTargetVehicle, const int iTargetDoor, const int iTargetDoorOpposite) :
    m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_iTargetDoorOpposite(iTargetDoorOpposite)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarWaitForDoorNotToBeInUse::~CTaskSimpleCarWaitForDoorNotToBeInUse()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarWaitForDoorNotToBeInUse::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    return CCarEnterExit::IsCarDoorInUse(*m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOpposite) ? false : true;
}

bool CTaskSimpleCarWaitForDoorNotToBeInUse::SetPedPosition(CPed* pPed)
{
    if (m_pTargetVehicle && m_pTargetVehicle == pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->SetPedPositionInCar();
    return true;
}

void CTaskSimpleCarWaitForDoorNotToBeInUse::CheckDoorsFreeOfPeds(const CVehicle& vehicle, const int iTargetDoor, bool& bQuit, bool& bWait)
{
    switch (iTargetDoor)
    {
        case CAR_DOOR_LF:
            if (vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LF)
                bQuit = true;
            if (vehicle.m_nGettingOutFlags & CAR_DOOR_FLAG_LF)
                bWait = true;
            break;
        case CAR_DOOR_LR:
            if (vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LR)
                bQuit = true;
            if (vehicle.m_nGettingOutFlags & CAR_DOOR_FLAG_LR)
                bWait = true;
            break;
        case CAR_DOOR_RF:
            if (vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)
                bQuit = true;
            if (vehicle.m_nGettingOutFlags & CAR_DOOR_FLAG_RF)
                bWait = true;
            break;
        case CAR_DOOR_RR:
            if (vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)
                bQuit = true;
            if (vehicle.m_nGettingOutFlags & CAR_DOOR_FLAG_RR)
                bWait = true;
            break;
    }
}

CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse::CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse(CVehicle* pTargetVehicle, const int iTargetDoor, const CVector& vTargetPos,
                                                                                                   const int iMoveState) :
    CTaskSimple(), m_pTaskGoToPoint(new CTaskSimpleGoToPoint(iMoveState, vTargetPos, CTaskSimpleGoTo::ms_fTargetRadius, false, false)),
    m_pTaskWaitForDoor(new CTaskSimpleCarWaitForDoorNotToBeInUse(pTargetVehicle, iTargetDoor, 0))
{}

CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse::~CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse()
{
    if (m_pTaskGoToPoint)
        delete m_pTaskGoToPoint;
    if (m_pTaskWaitForDoor)
        delete m_pTaskWaitForDoor;
}

CTask* CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse::Clone() const
{
    return new CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse(m_pTaskWaitForDoor->GetTargetVehicle(), m_pTaskWaitForDoor->GetTargetDoor(), m_pTaskGoToPoint->GetTarget(),
                                                                m_pTaskGoToPoint->GetMoveState());
}

bool CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse::ProcessPed(CPed* pPed)
{
    CVector vTarget;
    ComputeTarget(vTarget);
    m_pTaskGoToPoint->SetTarget(vTarget, CTaskSimpleGoTo::ms_fTargetRadius, false);
    if (m_pTaskGoToPoint->ProcessPed(pPed))
    {
        CTaskSimpleStandStill taskStandStill(-1, false, false, 8.0f);
        taskStandStill.ProcessPed(pPed);
        return true;
    }
    if (m_pTaskWaitForDoor->ProcessPed(pPed))
        return true;
    return false;
}

void CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse::ComputeTarget(CVector& vTarget) const
{
    CVector vPosToOpenDoor = CCarEnterExit::GetPositionToOpenCarDoor(*m_pTaskWaitForDoor->GetTargetVehicle(), m_pTaskWaitForDoor->m_iTargetDoor);
    const CVector vVehiclePos = m_pTaskWaitForDoor->GetTargetVehicle()->GetPosition();
    CVector vDir;
    vDir.FromSubtract(vPosToOpenDoor, vVehiclePos);
    vDir *= 2.0f;
    vTarget.FromAdd(vVehiclePos, vDir);
}

CTaskSimpleCarSetPedInAsPassenger::CTaskSimpleCarSetPedInAsPassenger(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility), m_bWarpingInToCar(false),
    m_nDoorFlagsToClear(0)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSetPedInAsPassenger::~CTaskSimpleCarSetPedInAsPassenger()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarSetPedInAsPassenger::ProcessPed(CPed* pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (GetParent())
            GetParent()->GetTaskType();
    }
    CLEAR_REFERENCE(pPed->m_pMyVehicle);
    pPed->m_pMyVehicle = m_pTargetVehicle;
    REGISTER_REFERENCE(pPed->m_pMyVehicle, (CEntity**)&pPed->m_pMyVehicle);
    pPed->m_nPedFlags.bInVehicle = true;
    pPed->SetDesiredHeading(pPed->GetCurrentHeading());
    if (pPed->IsPlayer())
    {
        ((CPlayerPed*)pPed)->ClearAdrenaline();
        m_pTargetVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
    }
    int32 iSeat = -1;
    if (m_pTargetVehicle->m_nVehicleFlags.bIsBus)
        iSeat = -1;
    else
    {
        iSeat = CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetDoor);
        if (iSeat != -1 && m_pTargetVehicle->pPassengers[iSeat] != pPed && m_pTargetVehicle->pPassengers[iSeat] &&
            !m_pTargetVehicle->pPassengers[iSeat]->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) &&
            !m_pTargetVehicle->pPassengers[iSeat]->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP) &&
            !m_pTargetVehicle->pPassengers[iSeat]->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE) &&
            !m_pTargetVehicle->pPassengers[iSeat]->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_BIKE_JACKED))
        {
            CTaskSimpleCarSetPedOut taskSetPedOut(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pPassengers[iSeat]), true);
            taskSetPedOut.SetIsWarpingPedOutOfCar();
            taskSetPedOut.ProcessPed(m_pTargetVehicle->pPassengers[iSeat]);
        }
    }
    if (m_bWarpingInToCar)
        pPed->SetPosition(m_pTargetVehicle->GetPosition());
    if (iSeat != -1)
        m_pTargetVehicle->AddPassenger(pPed, (uint8)iSeat);
    else
        m_pTargetVehicle->AddPassenger(pPed);
    pPed->SetMoveState(PEDMOVE_NONE);
    pPed->SetMoveAnim();
    pPed->SetUsesCollision(false);
    // 0xffff: an armed alarm (a generated car's); getting in sets it off for 15 seconds
    if (m_pTargetVehicle->CarAlarmState == 0xffff)
        m_pTargetVehicle->CarAlarmState = 15000;
    pPed->SetPedState(PED_DRIVING);
    if (m_nDoorFlagsToClear)
        m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsToClear);
    // sa-mp: keep the weapon in the vehicle (no RemoveWeaponWhenEnteringVehicle)
    if (m_pTargetVehicle->m_nVehicleFlags.bIsBus)
        pPed->m_nPedFlags.bRenderPedInCar = false;
    else
        pPed->m_nPedFlags.bRenderPedInCar = true;
    CCarEnterExit::RemoveGetInAnims(*pPed);
    CCarEnterExit::AddInCarAnim(*m_pTargetVehicle, pPed, false);
    if (!m_bWarpingInToCar)
        m_pUtility->ProcessPed(pPed, m_pTargetVehicle, NULL);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(m_pTargetVehicle, m_pUtility, false), false);
    return true;
}

CTaskSimpleCarSetPedInAsDriver::CTaskSimpleCarSetPedInAsDriver(CVehicle* pTargetVehicle, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_pUtility(pUtility), m_bWarpingInToCar(false), m_nDoorFlagsToClear(0)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSetPedInAsDriver::~CTaskSimpleCarSetPedInAsDriver()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarSetPedInAsDriver::ProcessPed(CPed* pPed)
{
    CLEAR_REFERENCE(pPed->m_pMyVehicle);
    pPed->m_pMyVehicle = m_pTargetVehicle;
    REGISTER_REFERENCE(pPed->m_pMyVehicle, (CEntity**)&pPed->m_pMyVehicle);
    if (m_pTargetVehicle->pDriver != pPed && m_pTargetVehicle->pDriver &&
        !m_pTargetVehicle->pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) &&
        !m_pTargetVehicle->pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP) &&
        !m_pTargetVehicle->pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE) &&
        !m_pTargetVehicle->pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_BIKE_JACKED))
    {
        CTaskSimpleCarSetPedOut taskSetPedOut(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pDriver), true);
        taskSetPedOut.SetIsWarpingPedOutOfCar();
        taskSetPedOut.ProcessPed(m_pTargetVehicle->pDriver);
    }
    pPed->SetDesiredHeading(pPed->GetCurrentHeading());
    if (m_bWarpingInToCar)
        pPed->SetPosition(m_pTargetVehicle->GetPosition());
    m_pTargetVehicle->SetDriver(pPed);
    pPed->m_nPedFlags.bInVehicle = true;
    if (pPed->IsPlayer())
    {
        ((CPlayerPed*)pPed)->ClearAdrenaline();
        m_pTargetVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
    }
    pPed->SetMoveState(PEDMOVE_NONE);
    pPed->SetMoveAnim();
    pPed->SetUsesCollision(false);
    // 0xffff: an armed alarm (a generated car's); getting in sets it off for 15 seconds
    if (m_pTargetVehicle->CarAlarmState == 0xffff)
        m_pTargetVehicle->CarAlarmState = 15000;
    m_pTargetVehicle->SetEngineOn(true);
    pPed->SetPedState(PED_DRIVING);
    // with a script's ped the car just stands, CDriverlessControl
    m_pTargetVehicle->SetStatus(pPed->IsPlayer() ? STATUS_PLAYER : STATUS_PHYSICS);
    if (m_nDoorFlagsToClear)
        m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsToClear);
    CCarEnterExit::RemoveGetInAnims(*pPed);
    CCarEnterExit::AddInCarAnim(*m_pTargetVehicle, pPed, true);
    // sa-mp: keep the weapon in the vehicle (no RemoveWeaponWhenEnteringVehicle)
    if (m_pTargetVehicle->m_nVehicleFlags.bIsBus && m_pTargetVehicle->GetModelIndex() != MODEL_BUS)            // the bus model
        pPed->m_nPedFlags.bRenderPedInCar = false;
    else
        pPed->m_nPedFlags.bRenderPedInCar = true;
    if (!m_bWarpingInToCar)
        pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(m_pTargetVehicle, m_pUtility, false), false);
    else
        pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false), false);
    return true;
}

CTaskSimpleCarGetOut::CTaskSimpleCarGetOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_bHasDoorToOpen(false), m_pAnim(NULL), m_bIsUpsideDown(false), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor),
    m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarGetOut::~CTaskSimpleCarGetOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarGetOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

bool CTaskSimpleCarGetOut::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_bIsFinished)
    {
        return true;
    }
    if (!m_pAnim)
    {
        StartAnim(pPed);
        pPed->SetPedPositionInCar();
        pPed->ReplaceWeaponWhenExitingVehicle();
        m_bHasDoorToOpen = CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor);
    }
    else
    {
        if (m_pAnim->GetBlendAmount() == 1.0f)
            pPed->m_nPedFlags.bRenderPedInCar = true;
        if (m_bHasDoorToOpen && !m_bIsUpsideDown)
        {
            int animGroupId, animId;
            ComputeAnimID(animGroupId, animId);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, m_pAnim->GetAnimId(), m_pAnim->GetCurrentTime());
        }
    }
    return false;
}

bool CTaskSimpleCarGetOut::SetPedPosition(CPed* pPed)
{
    if (!m_pAnim || m_pAnim->GetBlendAmount() == 0.0f)
        pPed->SetPedPositionInCar();
    else
        m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarGetOut::StartAnim(const CPed* pPed)
{
    CCarEnterExit::RemoveCarSitAnim(*pPed);
    int animGroupId, animId;
    ComputeAnimID(animGroupId, animId);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroupId, (AnimationId)animId, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarGetOutCB, this);
}

void CTaskSimpleCarGetOut::ComputeAnimID(int& animGroupId, int& animId)
{
    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CUpsideDownCarCheck upsideDownCarChecker;
        m_bIsUpsideDown = upsideDownCarChecker.IsCarUpsideDown(m_pTargetVehicle);
    }
    if (m_bIsUpsideDown)
    {
        if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
        {
            if (m_pTargetVehicle->GetMatrix().GetRight().z < -0.5f)
                m_bIsUpsideDown = false;
        }
        else
        {
            if (m_pTargetVehicle->GetMatrix().GetRight().z > 0.5f)
                m_bIsUpsideDown = false;
        }
    }
    if (m_bIsUpsideDown)
    {
        switch (m_iTargetDoor)
        {
            case CAR_DOOR_LF:
            case CAR_DOOR_LR:
                animId = ANIM_STD_CRAWLOUT_LHS;
                break;
            case CAR_DOOR_RF:
            case CAR_DOOR_RR:
                animId = ANIM_STD_CRAWLOUT_RHS;
                break;
        }
        animGroupId = ANIM_STD_PED;
        return;
    }
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            animId = ANIM_VEH_GETOUT_FRONT_LHS;
            break;
        case CAR_DOOR_LR:
            animId = ANIM_VEH_GETOUT_REAR_LHS;
            break;
        case CAR_DOOR_RF:
            animId = ANIM_VEH_GETOUT_FRONT_RHS;
            break;
        case CAR_DOOR_RR:
            animId = ANIM_VEH_GETOUT_REAR_RHS;
            break;
    }
    animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animId);
}

void CTaskSimpleCarGetOut::FinishAnimCarGetOutCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarGetOut* p = (CTaskSimpleCarGetOut*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleCarJumpOut::CTaskSimpleCarJumpOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_fStartCarSpeed(0.0f), m_iTargetDoor(iTargetDoor), m_nDoorFlagsToClear(0),
    m_pUtility(pUtility)
{
    if (m_pTargetVehicle)
    {
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
        m_fStartCarSpeed = m_pTargetVehicle->m_vecMoveSpeed.Magnitude();
    }
}

CTaskSimpleCarJumpOut::~CTaskSimpleCarJumpOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarJumpOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent && (pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR || pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
    {
        if (m_pAnim && !pPed->m_nPedFlags.bInVehicle)
        {
            m_pAnim->SetBlendDelta(-2.0f);
            m_bIsFinished = true;
            return true;
        }
    }
    return false;
}

static TweakFloat PLANE_ROLLOUT_TIME = 0.15f;

bool CTaskSimpleCarJumpOut::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished || !m_pTargetVehicle)
        return true;
    if (!m_pAnim ||
        (m_pAnim->GetCurrentTime() < CAR_JUMP_OUT_BIKE_MOMENTUM_TIME &&
         (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)) ||
        (m_pAnim->GetCurrentTime() < CAR_JUMP_OUT_CAR_MOMENTUM_TIME && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR))
    {
        m_fStartCarSpeed *= CMaths::Pow(CAR_JUMP_OUT_SPEED_DECAY, CTimer::GetTimeStep());
        pPed->m_extractedVelocity.y += CTimer::GetTimeStep() * m_fStartCarSpeed;
    }
    if (!pPed->m_nPedFlags.bInVehicle)
    {
        if (m_pTargetVehicle && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
            pPed->m_nPedFlags.bFallenDown = true;
        }
        if (m_pAnim)
            return false;
        return true;
    }
    if (!m_pAnim)
    {
        StartAnim(pPed);
        return false;
    }
    float fDetachTime = CAR_JUMP_OUT_DETACH_TIME;
    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fDetachTime = CAR_JUMP_OUT_BIKE_DETACH_TIME;
    else if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
        fDetachTime = PLANE_ROLLOUT_TIME;
    if (m_pAnim->GetCurrentTime() > fDetachTime)
    {
        CTaskSimpleCarSetPedOut taskSetPedOut(m_pTargetVehicle, m_iTargetDoor, true);
        taskSetPedOut.SetDoorFlagsToClear(m_nDoorFlagsToClear);
        taskSetPedOut.ProcessPed(pPed);
        CCarEnterExit::RemoveCarSitAnim(*pPed);
        if (m_pTargetVehicle->GetMatrix().GetUp().z < 0.0f)
            pPed->m_fDesiredHeading = CMaths::LimitRadianAngle(m_pTargetVehicle->GetHeading() + PI);
        else
            pPed->m_fDesiredHeading = m_pTargetVehicle->GetHeading();
        pPed->SetHeading(pPed->m_fCurrentHeading = pPed->m_fDesiredHeading);
        pPed->SetMoveSpeed(m_pTargetVehicle->GetMoveSpeed());
        pPed->m_pNOCollisionVehicle = m_pTargetVehicle;
        pPed->m_nPedFlags.bKnockedOffBike = true;
        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            if (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
            {
                // the door now swings free (DT_DOOR_SWINGING_FREE or DT_DOOR_BASHED_AND_SWINGING_FREE)
                uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
            }
        }
    }
    else if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        int animId, animGroupId;
        ComputeAnimID(animGroupId, animId);
        m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, m_pAnim->GetCurrentTime());
    }
    return false;
}

bool CTaskSimpleCarJumpOut::SetPedPosition(CPed* pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
    {
        pPed->SetPedPositionInCar();
        if (m_pAnim)
        {
            CVector vecRoadHeight = pPed->GetPosition();
            CWorld::pIgnoreEntity = m_pTargetVehicle;
            CPedPlacement::FindZCoorForPed(&vecRoadHeight);
            CWorld::pIgnoreEntity = NULL;
            float jumpOutTime = CAR_JUMP_OUT_LAND_TIME;
            if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                jumpOutTime = CAR_JUMP_OUT_BIKE_LAND_TIME;
            if (m_pAnim && (m_pAnim->GetAnimId() == ANIM_VEH_JUMPOUT_LHS || m_pAnim->GetAnimId() == ANIM_VEH_JUMPOUT_RHS) && vecRoadHeight.z > pPed->GetPosition().z)
                pPed->GetMatrix().tz += (vecRoadHeight.z - pPed->GetMatrix().tz) * (m_pAnim->GetCurrentTime() / jumpOutTime);
        }
        return true;
    }
    return false;
}

void CTaskSimpleCarJumpOut::ComputeAnimID(int& animGroupId, int& animId)
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
        case CAR_DOOR_LR:
            animId = ANIM_VEH_JUMPOUT_LHS;
            break;
        case CAR_DOOR_RF:
        case CAR_DOOR_RR:
            animId = ANIM_VEH_JUMPOUT_RHS;
            break;
    }
    animGroupId = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animId);
}

void CTaskSimpleCarJumpOut::StartAnim(const CPed* pPed)
{
    int animGroupId, animId;
    ComputeAnimID(animGroupId, animId);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroupId, (AnimationId)animId, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarJumpOutCB, this);
}

void CTaskSimpleCarJumpOut::FinishAnimCarJumpOutCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarJumpOut* p = (CTaskSimpleCarJumpOut*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleCarForcePedOut::CTaskSimpleCarForcePedOut(CVehicle* pTargetVehicle, const int iTargetDoor) : CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarForcePedOut::~CTaskSimpleCarForcePedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarForcePedOut::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_pTargetVehicle->IsDriver(pPed))
    {
        pPed->PositionPedOutOfCollision(m_iTargetDoor, m_pTargetVehicle, true);
        return true;
    }
    CPed* pWaitForPed = NULL;
    const int iOppositeDoorFlag = CCarEnterExit::ComputeOppositeDoorFlag(*m_pTargetVehicle, m_iTargetDoor, false);
    if (m_pTargetVehicle->m_nGettingOutFlags & iOppositeDoorFlag)
    {
        if (m_pTargetVehicle->pDriver)
            pWaitForPed = m_pTargetVehicle->pDriver;
        else
        {
            const int N = CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetDoor);
            int i;
            for (i = 0; i < N; i++)
            {
                if (m_pTargetVehicle->pPassengers[i])
                {
                    pWaitForPed = m_pTargetVehicle->pPassengers[i];
                    break;
                }
            }
        }
    }
    if (!pWaitForPed)
    {
        pPed->PositionPedOutOfCollision(m_iTargetDoor, m_pTargetVehicle, true);
        return true;
    }
    return false;
}

CTaskSimpleCarSetPedOut::CTaskSimpleCarSetPedOut(CVehicle* pTargetVehicle, const int iTargetDoor, const bool bSwitchOffEngine) :
    CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_bSwitchOffEngine(bSwitchOffEngine), m_bWarpingOutOfCar(false), m_bFallingOutOfCar(false),
    m_bKnockedOffBike(false), m_nDoorFlagsToClear(0)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSetPedOut::~CTaskSimpleCarSetPedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

void CTaskSimpleCarSetPedOut::PositionPedOutOfCollision(CPed* pPed, CVehicle* pVehicle, int nDoor)
{
    CVehicle* pTestVehicle = pVehicle;
    if (!pTestVehicle)
        pTestVehicle = pPed->m_pMyVehicle;
    if (!pTestVehicle)
        return;
    pPed->m_fCurrentHeading = pPed->m_fDesiredHeading = pTestVehicle->GetHeading();
    pPed->SetHeading(pPed->m_fCurrentHeading);
    if (pTestVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        if (pTestVehicle->pHandling->mFlags & MF_SIT_IN_BOAT)
            pPed->GetMatrix().GetTranslate() += pTestVehicle->GetMatrix().GetUp() * 0.5f;
        if (pPed->TestCollision(false))
        {
            if (pTestVehicle->m_nVehicleFlags.bIsDrowning)
            {
                pPed->GetMatrix().GetTranslate().z -= CAR_SET_PED_OUT_NUDGE;
                if (pPed->TestCollision(false))
                {
                    pPed->GetMatrix().GetTranslate().z += CAR_SET_PED_OUT_NUDGE;
                    pPed->PositionPedOutOfCollision(nDoor, pTestVehicle, true);
                }
                return;
            }
            pPed->GetMatrix().GetTranslate() -= pPed->GetMatrix().GetForward() * CAR_SET_PED_OUT_NUDGE;
            if (pPed->TestCollision(false))
            {
                pPed->GetMatrix().GetTranslate() += CAR_SET_PED_OUT_NUDGE * pPed->GetMatrix().GetForward();
                pPed->PositionPedOutOfCollision(nDoor, pTestVehicle, true);
                return;
            }
        }
        pPed->SetMoveSpeed(CAR_SET_PED_OUT_KEEP_SPEED * pTestVehicle->m_vecMoveSpeed);
        pPed->m_vecMoveSpeed.z -= CAR_SET_PED_OUT_DROP_SPEED;
        pPed->SetIsStanding(true);
        if (!pPed->m_pGroundPhysical)
        {
            pPed->m_pGroundPhysical = pTestVehicle;
            REGISTER_REFERENCE(pTestVehicle, (CEntity**)&pPed->m_pGroundPhysical);
        }
        return;
    }
    CWorld::pIgnoreEntity = pTestVehicle;
    bool bPositionPed = false;
    CEntity* pHitEntity;
    pHitEntity = CWorld::TestSphereAgainstWorld(pPed->GetPosition() - CVector(0.0f, 0.0f, CAR_SET_PED_OUT_TEST_OFFSET_Z), CAR_SET_PED_OUT_TEST_RADIUS, pTestVehicle, true, true,
                                                false, false, false, false);
    if (pHitEntity && pHitEntity != pTestVehicle->m_pAttachToEntity)
        bPositionPed = true;
    pHitEntity = CWorld::TestSphereAgainstWorld(pPed->GetPosition() + CVector(0.0f, 0.0f, CAR_SET_PED_OUT_TEST_OFFSET_Z), CAR_SET_PED_OUT_TEST_RADIUS, pTestVehicle, true, true,
                                                false, false, false, false);
    if (pHitEntity && pHitEntity != pTestVehicle->m_pAttachToEntity)
        bPositionPed = true;
    if (!CWorld::GetIsLineOfSightClear(pTestVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true, false, false, false))
        bPositionPed = true;
    if (bPositionPed)
        pPed->PositionPedOutOfCollision(nDoor, pTestVehicle, true);
    CWorld::pIgnoreEntity = NULL;
}

bool CTaskSimpleCarSetPedOut::ProcessPed(CPed* pPed)
{
    CVector vecNewPosition;
    pPed->SetUsesCollision(true);
    pPed->m_nPedFlags.bInVehicle = false;
    if (!m_bKnockedOffBike)
        PositionPedOutOfCollision(pPed, NULL, m_iTargetDoor);
    CCarEnterExit::RemoveCarSitAnim(*pPed);
    pPed->RestartNonPartialAnims();
    if (!m_bKnockedOffBike && !m_bFallingOutOfCar && m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT)
        pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
    if (pPed->m_pMyVehicle)
    {
        if (m_nDoorFlagsToClear)
            m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsToClear);
        if (pPed->m_pMyVehicle->pDriver == pPed)
        {
            pPed->m_pMyVehicle->RemoveDriver(!m_bSwitchOffEngine);
            pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
            if (pPed->m_pMyVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
                pPed->m_pMyVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
        }
        else
            pPed->m_pMyVehicle->RemovePassenger(pPed);
        CVector TempoVect = pPed->GetPosition();
        if (CGarages::IsPointWithinAnyGarage(TempoVect))
        {
            pPed->m_pMyVehicle->OverrideLights = 0;
            pPed->m_pMyVehicle->m_nVehicleFlags.bLightsOn = false;
        }
    }
    if (!m_bFallingOutOfCar && !m_bKnockedOffBike)
    {
        if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
            CMaths::Abs(pPed->m_pMyVehicle->m_vecMoveSpeed.x) < CAR_SET_PED_OUT_SIDE_STAND_SPEED &&
            CMaths::Abs(pPed->m_pMyVehicle->m_vecMoveSpeed.y) < CAR_SET_PED_OUT_SIDE_STAND_SPEED)
            ((CBike*)pPed->m_pMyVehicle)->m_nBikeFlags.bOnSideStand = true;
    }
    pPed->GetPedIntelligence()->RestartDefaultTask();
    pPed->ReplaceWeaponWhenExitingVehicle();
    pPed->m_nPedFlags.bHasJustLeftCar = true;
    pPed->m_nPedState = PED_IDLE;
    if (m_pTargetVehicle && m_pTargetVehicle->m_nPhysicalFlags.bForceFullWaterCheck)
        pPed->m_nPhysicalFlags.bForceFullWaterCheck = true;
    return true;
}

CTaskSimpleCarSlowDragPedOut::CTaskSimpleCarSlowDragPedOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility,
                                                           const bool bQuitAfterDraggingPedOut) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility),
    m_bQuitAfterDraggingPedOut(bQuitAfterDraggingPedOut)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSlowDragPedOut::~CTaskSimpleCarSlowDragPedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarSlowDragPedOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        if (m_pTargetVehicle)
        {
            int animGroup;
            int animID;
            ComputeAnimID(animGroup, animID);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroup, animID, 1.0f);
        }
        return true;
    }
    return false;
}

bool CTaskSimpleCarSlowDragPedOut::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH)
        return true;
    if (m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_TANK)
        return true;
    if (CAR_DOOR_RF == m_iTargetDoor && m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
        return true;
    if (!m_pAnim)
    {
        StartAnim(pPed);
        if (m_pTargetVehicle)
        {
            CPed* pTargetPed;
            if (m_iTargetDoor == CAR_DOOR_LF)
                pTargetPed = m_pTargetVehicle->pDriver;
            else
            {
                const int iPassengerIndex = CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetDoor);
                pTargetPed = m_pTargetVehicle->pPassengers[iPassengerIndex];
            }
            if (pTargetPed)
            {
            }
        }
    }
    int animGroupId, animId;
    ComputeAnimID(animGroupId, animId);
    m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, m_pAnim->GetCurrentTime());
    return false;
}

bool CTaskSimpleCarSlowDragPedOut::SetPedPosition(CPed* pPed)
{
    m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    return true;
}

void CTaskSimpleCarSlowDragPedOut::ComputeAnimID(int& animGroup, int& animID) const
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
        case CAR_DOOR_LR:
            animID = ANIM_VEH_PULLOUT_LHS;
            break;
        case CAR_DOOR_RF:
        case CAR_DOOR_RR:
            animID = ANIM_VEH_PULLOUT_RHS;
            break;
        case CAR_WINDSCREEN:
            animID = ANIM_VEH_PULLOUT_WINDOW;
            break;
    }
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
}

void CTaskSimpleCarSlowDragPedOut::StartAnim(const CPed* pPed)
{
    int animGroup, animID;
    ComputeAnimID(animGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarSlowDragPedOutCB, this);
}

void CTaskSimpleCarSlowDragPedOut::FinishAnimCarSlowDragPedOutCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarSlowDragPedOut* p = (CTaskSimpleCarSlowDragPedOut*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
    if (p->m_pTargetVehicle)
    {
        int animGroupId, animId;
        p->ComputeAnimID(animGroupId, animId);
        p->m_pTargetVehicle->ProcessOpenDoor(NULL, p->m_iTargetDoor, animGroupId, animId, 1.0f);
    }
    if (p->m_pTargetVehicle && p->m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (((CAutomobile*)p->m_pTargetVehicle)->Damage.GetDoorStatus(p->m_iTargetDoor) == DT_DOOR_INTACT ||
            ((CAutomobile*)p->m_pTargetVehicle)->Damage.GetDoorStatus(p->m_iTargetDoor) == DT_DOOR_BASHED)
        {
            // the door now swings free (DT_DOOR_SWINGING_FREE or DT_DOOR_BASHED_AND_SWINGING_FREE)
            uint32 nStatus = ((CAutomobile*)p->m_pTargetVehicle)->Damage.GetDoorStatus(p->m_iTargetDoor) + 1;
            ((CAutomobile*)p->m_pTargetVehicle)->Damage.SetDoorStatus(p->m_iTargetDoor, nStatus);
        }
    }
}

CTaskSimpleCarSlowBeDraggedOut::CTaskSimpleCarSlowBeDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility, const bool bDraggedBySelf) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility), m_bDraggedBySelf(bDraggedBySelf),
    m_bFrontAnim(false)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSlowBeDraggedOut::~CTaskSimpleCarSlowBeDraggedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleCarSlowBeDraggedOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        if (m_pTargetVehicle)
        {
            int animGroup;
            int animID;
            ComputeAnimID(animGroup, animID);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroup, animID, 1.0f);
        }
        return true;
    }
    return false;
}

bool CTaskSimpleCarSlowBeDraggedOut::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_bIsFinished)
    {
        if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_HIT_FLOOR_FRONT) ||
            RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_HIT_FLOOR))
            return true;
        CAnimBlendAssociation* pNewAnim;
        if (m_bFrontAnim)
            pNewAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 1000.0f);
        else
            pNewAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 1000.0f);
        return false;
    }
    if (!m_pAnim)
    {
        StartAnim(pPed);
        return false;
    }
    if (pPed->m_nPedFlags.bInVehicle)
    {
        if (m_pAnim->GetCurrentTime() > SLOW_BE_DRAGGED_OUT_UNLINK_TIME)
            m_pUtility->SetPedAndCarLinkState(2);
        if (m_bDraggedBySelf)
        {
            int animId, animGroupId;
            ComputeAnimID(animGroupId, animId);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, m_pAnim->GetCurrentTime());
        }
        return false;
    }
    return true;
}

bool CTaskSimpleCarSlowBeDraggedOut::SetPedPosition(CPed* pPed)
{
    if (m_pTargetVehicle)
    {
        if (!m_bIsFinished && (!m_pAnim || m_pAnim->GetBlendAmount() == 0.0f))
            pPed->SetPedPositionInCar();
        else if (m_pAnim)
            m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
        else
        {
            int animID, animGroup;
            ComputeAnimID(animGroup, animID);
            m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, animID);
            if (m_pAnim)
                m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
            m_pAnim = NULL;
        }
    }
    return true;
}

void CTaskSimpleCarSlowBeDraggedOut::ComputeAnimID(int& animGroup, int& animID) const
{
    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
        case CAR_DOOR_LR:
            animID = ANIM_VEH_JACKED_LHS;
            break;
        case CAR_DOOR_RF:
        case CAR_DOOR_RR:
            animID = ANIM_VEH_JACKED_RHS;
            break;
    }
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
}

void CTaskSimpleCarSlowBeDraggedOut::StartAnim(const CPed* pPed)
{
    CCarEnterExit::RemoveCarSitAnim(*pPed);
    int animID, animGroup;
    ComputeAnimID(animGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimCarSlowBeDraggedOutCB, this);
    // 0x800 isn't one of the named m_bitsFlag bits
    m_bFrontAnim = m_pAnim->IsFlagSet(ABA_FLAG_USER4);
}

void CTaskSimpleCarSlowBeDraggedOut::FinishAnimCarSlowBeDraggedOutCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarSlowBeDraggedOut* p = (CTaskSimpleCarSlowBeDraggedOut*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskSimpleCarSetPedSlowDraggedOut::CTaskSimpleCarSetPedSlowDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor) :
    CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarSetPedSlowDraggedOut::~CTaskSimpleCarSetPedSlowDraggedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarSetPedSlowDraggedOut::ProcessPed(CPed* pPed)
{
    if (!pPed->m_pMyVehicle)
        return true;
    if (!m_pTargetVehicle)
        return true;
    if (m_pTargetVehicle->pDriver == pPed)
    {
        m_pTargetVehicle->RemoveDriver(true);
        if (m_pTargetVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
            m_pTargetVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
    }
    else
    {
        for (int i = 0; i < m_pTargetVehicle->m_nMaxPassengers; i++)
        {
            if (m_pTargetVehicle->pPassengers[i] == pPed)
                m_pTargetVehicle->RemovePassenger(pPed);
        }
    }
    pPed->m_nPedFlags.bInVehicle = false;
    pPed->GetPedIntelligence()->RestartDefaultTask();
    pPed->RestartNonPartialAnims();
    pPed->SetUsesCollision(true);
    pPed->ReplaceWeaponWhenExitingVehicle();
    const CMatrix& Matrix = pPed->GetMatrix();
    CVector vecAnimPos;
    CVector vecAnimPos2 = CCarEnterExit::ms_vecPedGetUpAnimOffset;
    if (m_iTargetDoor == CAR_DOOR_RF || m_iTargetDoor == CAR_DOOR_RR)
        vecAnimPos = CVehicleAnimGroupData::ComputeAnimDoorOffsets(m_pTargetVehicle->pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_JACKED_RHS);
    else
        vecAnimPos = CVehicleAnimGroupData::ComputeAnimDoorOffsets(m_pTargetVehicle->pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_JACKED_LHS);
    vecAnimPos -= vecAnimPos2;
    vecAnimPos.z = 0.0f;
    CVector vecNewPosition = Multiply3x3(Matrix, vecAnimPos);
    vecNewPosition += pPed->GetPosition();
    CPedPlacement::FindZCoorForPed(&vecNewPosition);
    pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
    pPed->SetPosition(vecNewPosition);
    pPed->m_fDesiredHeading = m_pTargetVehicle->GetHeading();
    pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;
    pPed->CalculateNewOrientation();
    if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetVehicle, m_iTargetDoor, &vecAnimPos))
        pPed->PositionPedOutOfCollision(m_iTargetDoor, m_pTargetVehicle, true);
    pPed->m_nPedFlags.bHasJustLeftCar = true;
    pPed->m_nPedState = PED_IDLE;
    pPed->m_eMoveStateAnim = PEDMOVE_STILL;
    pPed->SetMoveAnim();
    return true;
}

CTaskComplexCarSlowBeDraggedOut::CTaskComplexCarSlowBeDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor, const bool bDraggedBySelf) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_bDraggedBySelf(bDraggedBySelf), m_pTaskUtilityLineUpPedWithCar(NULL)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexCarSlowBeDraggedOut::~CTaskComplexCarSlowBeDraggedOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pTaskUtilityLineUpPedWithCar)
        delete m_pTaskUtilityLineUpPedWithCar;
}

bool CTaskComplexCarSlowBeDraggedOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
        CTaskSimpleCarSetPedSlowDraggedOut taskSetPedOut(m_pTargetVehicle, m_iTargetDoor);
        taskSetPedOut.ProcessPed(pPed);
        return true;
    }
    return false;
}

CTask* CTaskComplexCarSlowBeDraggedOut::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT:
            pSubTask = new CTaskSimpleCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar, m_bDraggedBySelf);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT:
            pSubTask = new CTaskSimpleCarFallOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_SLOW_DRAGGED_OUT:
            pSubTask = new CTaskSimpleCarSetPedSlowDraggedOut(m_pTargetVehicle, m_iTargetDoor);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, !m_bDraggedBySelf);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexCarSlowBeDraggedOut::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_SLOW_DRAGGED_OUT);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_SLOW_DRAGGED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
                break;
        }
    }
    return pNextSubTask;
}

CTask* CTaskComplexCarSlowBeDraggedOut::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        PrepareVehicleForPedExit(pPed);
        PreparePedForVehicleExit(pPed);
        CreateTaskUtilityLineUpPedWithCar(pPed);
        if (m_bDraggedBySelf)
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT);
        else
            return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT);
    }
    return NULL;
}

CTask* CTaskComplexCarSlowBeDraggedOut::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

void CTaskComplexCarSlowBeDraggedOut::CreateTaskUtilityLineUpPedWithCar(CPed* pPed)
{
    const CVector vInitialBlendVector(0.0f, 0.0f, 0.0f);
    const int iBlendTime = 0;
    m_pTaskUtilityLineUpPedWithCar = new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iTargetDoor);
}

void CTaskComplexCarSlowBeDraggedOut::PrepareVehicleForPedExit(CPed* pPed)
{
    // the server may have taken the car away meanwhile
    if (m_pTargetVehicle == NULL)
        return;

    // silentpatch: a driver leaving a wreck set it back to abandoned and it exploded again
    if (m_pTargetVehicle->GetStatus() == STATUS_WRECKED)
        return;

    if (m_iTargetDoor == CAR_DOOR_LF)
    {
        // 9 isn't named in the status enum
        if (m_pTargetVehicle->pDriver)
            m_pTargetVehicle->SetStatus(STATUS_PLAYER_DISABLED);
        else
            m_pTargetVehicle->SetStatus(STATUS_ABANDONED);
    }
}

void CTaskComplexCarSlowBeDraggedOut::PreparePedForVehicleExit(CPed* pPed)
{
    pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
    pPed->SetPedState(PED_NONE);
}

CTaskComplexCarSlowBeDraggedOutAndStandUp::CTaskComplexCarSlowBeDraggedOutAndStandUp(CVehicle* pTargetVehicle, const int iTargetDoor) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexCarSlowBeDraggedOutAndStandUp::~CTaskComplexCarSlowBeDraggedOutAndStandUp()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity**)&m_pTargetVehicle);
}

bool CTaskComplexCarSlowBeDraggedOutAndStandUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    return false;
}

CTask* CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
            pSubTask = new CTaskComplexCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, false);
            break;
        case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
            pSubTask = new CTaskComplexGetUpAndStandStill();
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            if (m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH)
                pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, CAR_DOOR_RF, 0, false, true);
            else if (m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_TANK)
                pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, CAR_DOOR_LF, 0, false, true);
            else if (m_iTargetDoor == CAR_DOOR_RF && m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
                pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, CAR_DOOR_RF, 0, false, true);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pSubTask = new CTaskSimpleCarSetPedOut(pPed->m_pMyVehicle, m_iTargetDoor, true);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
            if (!pPed->IsAlive() || pPed->m_nHealth <= 0.0f)
            {
                CEventDeath eventDeath(false);
                pPed->GetPedIntelligence()->AddEvent(eventDeath, false);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateFirstSubTask(CPed* pPed)
{
    // the server may have taken the car away meanwhile
    if (pPed->m_pMyVehicle == NULL || m_pTargetVehicle == NULL)
        return NULL;

    if (pPed == FindPlayerPed(0))
    {
        if (pPed->m_pMyVehicle)
            pPed->m_pMyVehicle->m_VehicleAudioEntity.PlayerAboutToExitVehicleAsDriver();
    }
    else
    {
        if (pPed->m_pMyVehicle->pDriver == pPed)
            pPed->SetRadioStation();
    }
    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH ||
        pPed->m_pMyVehicle && pPed->m_pMyVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_TANK)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else if (pPed->m_pMyVehicle && m_iTargetDoor == CAR_DOOR_RF && pPed->m_pMyVehicle->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    switch (pPed->m_pMyVehicle->pHandling->AnimGroup)
    {
        case 0:
        case 13:
        case 14:
        case 18:
        case 19:
        case 22:
        case 23:
        case 28:
            if (m_iTargetDoor == CAR_DOOR_LF)
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_JACKED_CAR_PUNCH, 0.0f, 1.0f, NULL, 0, 0, 0);
            else if (m_iTargetDoor == CAR_DOOR_RF)
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG, 0.0f, 1.0f, NULL, 0, 0, 0);
            break;
        case 1:
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_JACKED_CAR_KICK, 0.0f, 1.0f, NULL, 0, 0, 0);
            break;
        case 17:
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_JACKED_DOZER, 0.0f, 1.0f, NULL, 0, 0, 0);
            break;
    }
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT, pPed);
}

CTask* CTaskComplexCarSlowBeDraggedOutAndStandUp::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskSimpleBikeJacked::CTaskSimpleBikeJacked(CVehicle* pTargetVehicle, const int iTargetDoor, const int iDownTime, CPed* pDraggingPed, const bool bWasDriver) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_nFinishAnim(ANIM_STD_NUM), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_iDownTime(iDownTime),
    m_pDraggingPed(pDraggingPed), m_bWasDriver(bWasDriver), m_pUtility(NULL)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pDraggingPed)
        REGISTER_REFERENCE(m_pDraggingPed, (CEntity**)&m_pDraggingPed);
}

CTaskSimpleBikeJacked::~CTaskSimpleBikeJacked()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pDraggingPed)
        CLEAN_UP_REFERENCE(m_pDraggingPed, (CEntity**)&m_pDraggingPed);
    if (m_pUtility)
        delete m_pUtility;
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleBikeJacked::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        return true;
    }
    return false;
}

bool CTaskSimpleBikeJacked::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (!pPed->m_nPedFlags.bInVehicle && !m_pAnim)
        return true;
    if (m_bIsFinished)
    {
        if (m_nFinishAnim == ANIM_STD_NUM)
            return true;
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, m_nFinishAnim, 100.0f);
        CEventKnockOffBike event(m_pTargetVehicle, m_pTargetVehicle->m_vecMoveSpeed, m_pTargetVehicle->m_vecDamageNormal, 0.0f, 0.0f, WEAPONTYPE_UNIDENTIFIED, 0, m_iDownTime,
                                 m_pDraggingPed, m_bWasDriver, true);
        event.ForceKnockOffBike();
        pPed->GetPedIntelligence()->AddEvent(event, true);
        m_nFinishAnim = ANIM_STD_NUM;
        return false;
    }
    if (pPed->m_pMyVehicle)
        pPed->m_pMyVehicle->m_VehicleAudioEntity.PlayerAboutToExitVehicleAsDriver();
    if (!m_pAnim)
    {
        CAnimBlendAssociation* pAnim = NULL;
        if (m_pDraggingPed)
        {
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pDraggingPed->m_pRwObject, ANIM_VEH_PULLOUT_RHS);
            if (!pAnim)
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pDraggingPed->m_pRwObject, ANIM_VEH_PULLOUT_LHS);
                if (!pAnim)
                    pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pDraggingPed->m_pRwObject, ANIM_VEH_GETIN_WINDOW);
            }
        }
        if (!m_pDraggingPed || !pAnim || pAnim->GetCurrentTime() > BIKE_JACKED_DRAG_TIME)
        {
            if (m_pDraggingPed)
            {
            }
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pTargetVehicle->GetRideAnimData()->m_animGroup, ANIM_BIKE_HIT, 8.0f);
            m_pAnim->SetFinishCallback(FinishAnimBikeHitCB, this);
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_JACKED_BIKE, 0.0f, 1.0f, NULL, 0, 0, 0);
        }
    }
    if (!m_pUtility)
        m_pUtility = new CTaskUtilityLineUpPedWithCar(CVector(0.0f, 0.0f, 0.0f), 0, 0, m_iTargetDoor);
    return false;
}

bool CTaskSimpleBikeJacked::SetPedPosition(CPed* pPed)
{
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->SetPedPositionInCar();
    return true;
}

void CTaskSimpleBikeJacked::FinishAnimBikeHitCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleBikeJacked* p = (CTaskSimpleBikeJacked*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
    if (p->m_iTargetDoor == CAR_DOOR_LF || p->m_iTargetDoor == CAR_DOOR_RF)
        p->m_nFinishAnim = ANIM_STD_BIKE_FALLOFF;
    else
        p->m_nFinishAnim = ANIM_STD_BIKE_FALLBACK;
}

CTaskSimpleCarFallOut::CTaskSimpleCarFallOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility) :
    CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pUtility(pUtility), m_bIsFinished(false), m_pAnim(NULL)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleCarFallOut::~CTaskSimpleCarFallOut()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskSimpleCarFallOut::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (m_pTargetVehicle)
        {
            int animGroup, animID;
            ComputeAnimID(animGroup, animID);
            m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroup, animID, 1.0f);
        }
        return true;
    }
    return false;
}

bool CTaskSimpleCarFallOut::ProcessPed(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return true;
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
    {
        StartAnim(pPed);
        return false;
    }
    if (pPed->m_nPedFlags.bInVehicle)
    {
        int animId, animGroupId;
        ComputeAnimID(animGroupId, animId);
        m_pTargetVehicle->ProcessOpenDoor(pPed, m_iTargetDoor, animGroupId, animId, m_pAnim->GetCurrentTime());
        return false;
    }
    return true;
}

bool CTaskSimpleCarFallOut::SetPedPosition(CPed* pPed)
{
    if (m_pTargetVehicle)
    {
        if (!m_bIsFinished && (!m_pAnim || m_pAnim->GetBlendAmount() == 0.0f))
            pPed->SetPedPositionInCar();
        else
            m_pUtility->ProcessPed(pPed, m_pTargetVehicle, m_pAnim);
    }
    return true;
}

void CTaskSimpleCarFallOut::StartAnim(const CPed* pPed)
{
    CCarEnterExit::RemoveCarSitAnim(*pPed);
    int animGroup, animID;
    ComputeAnimID(animGroup, animID);
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, (AnimationId)animID, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimFallOutCB, this);
}

void CTaskSimpleCarFallOut::ComputeAnimID(int& animGroup, int& animID) const
{
    if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
        animID = ANIM_VEH_FALL_OUT_LHS;
    else
        animID = ANIM_VEH_FALL_OUT_RHS;
    animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, animID);
}

void CTaskSimpleCarFallOut::FinishAnimFallOutCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarFallOut* p = (CTaskSimpleCarFallOut*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
    CVehicle* pVeh = p->m_pTargetVehicle;
    if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        const int iTargetDoor = p->m_iTargetDoor;
        if (((CAutomobile*)pVeh)->Damage.GetDoorStatus(iTargetDoor) == DT_DOOR_INTACT || ((CAutomobile*)pVeh)->Damage.GetDoorStatus(iTargetDoor) == DT_DOOR_BASHED)
        {
            // the door now swings free (DT_DOOR_SWINGING_FREE or DT_DOOR_BASHED_AND_SWINGING_FREE)
            uint32 nStatus = ((CAutomobile*)pVeh)->Damage.GetDoorStatus(iTargetDoor) + 1;
            ((CAutomobile*)pVeh)->Damage.SetDoorStatus(iTargetDoor, nStatus);
        }
    }
}

CTaskComplexGoToBoatSteeringWheel::CTaskComplexGoToBoatSteeringWheel(CVehicle* pVehicle) : CTaskComplex(), m_pTargetVehicle(pVehicle), m_bAchievedPoint(false), m_iStartTime(0)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexGoToBoatSteeringWheel::~CTaskComplexGoToBoatSteeringWheel()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTask* CTaskComplexGoToBoatSteeringWheel::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
            m_bAchievedPoint = true;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexGoToBoatSteeringWheel::CreateFirstSubTask(CPed* pPed)
{
    m_iStartTime = CTimer::GetTimeInMilliseconds();
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL);
}

CTask* CTaskComplexGoToBoatSteeringWheel::ControlSubTask(CPed* pPed)
{
    if (m_pTargetVehicle && CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pTargetVehicle, m_iStartTime, m_pSubTask))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
    else
    {
        CTaskComplexGoToPointAndStandStill* p = (CTaskComplexGoToPointAndStandStill*)m_pSubTask;
        if (p->GetSubTask() && p->GetSubTask()->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL)
        {
            CVector vDiff;
            ComputeTargetPos();
            vDiff.FromSubtract(p->GetTarget(), m_vTargetPos);
            if (vDiff.MagnitudeSqr() > GO_TO_BOAT_STEERING_WHEEL_TARGET_MOVED * GO_TO_BOAT_STEERING_WHEEL_TARGET_MOVED)
                p->SetTarget(m_vTargetPos);
        }
        return m_pSubTask;
    }
}

CTask* CTaskComplexGoToBoatSteeringWheel::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pSubTask = new CTaskSimpleStandStill(-1, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
            ComputeTargetPos();
            pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, m_vTargetPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                                              CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

void CTaskComplexGoToBoatSteeringWheel::ComputeTargetPos()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_pTargetVehicle->GetModelIndex());
    CVector vecWheelPosition;
    vecWheelPosition = pModelInfo->GetFrontSeatPosn();
    const CMatrix& Matrix = m_pTargetVehicle->GetMatrix();
    vecWheelPosition = Multiply3x3(Matrix, vecWheelPosition);
    vecWheelPosition += m_pTargetVehicle->GetPosition();
    m_vTargetPos = vecWheelPosition;
}

CTaskComplexGetOnBoatSeat::CTaskComplexGetOnBoatSeat(CVehicle* pVehicle) : CTaskComplex(), m_pTargetVehicle(pVehicle)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexGetOnBoatSeat::~CTaskComplexGetOnBoatSeat()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskComplexGetOnBoatSeat::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    return false;
}

CTask* CTaskComplexGetOnBoatSeat::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexGetOnBoatSeat::CreateFirstSubTask(CPed* pPed)
{
    if (m_pTargetVehicle->pHandling->mFlags & MF_SIT_IN_BOAT)
        return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_CAR_SIT, 1.0f, false);
    else
        return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_BOAT_DRIVE, 1.0f, false);
}

CTask* CTaskComplexGetOnBoatSeat::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskSimpleWaitUntilPedIsOutCar::CTaskSimpleWaitUntilPedIsOutCar(CPed* pTargetPed, const CVector& vDir) : CTaskSimple(), m_pTargetPed(pTargetPed), m_vDir(vDir), m_bFirstTime(true)
{
    if (m_pTargetPed)
        REGISTER_REFERENCE(m_pTargetPed, (CEntity**)&m_pTargetPed);
}

CTaskSimpleWaitUntilPedIsOutCar::~CTaskSimpleWaitUntilPedIsOutCar()
{
    if (m_pTargetPed)
        CLEAN_UP_REFERENCE(m_pTargetPed, (CEntity**)&m_pTargetPed);
}

bool CTaskSimpleWaitUntilPedIsOutCar::ProcessPed(CPed* pPed)
{
    if (!m_pTargetPed)
        return true;
    if (m_bFirstTime)
    {
        m_bFirstTime = false;
        CTaskSimpleStandStill task(0, false, false, 8.0f);
        task.ProcessPed(pPed);
        float fDesiredHeading = CMaths::GetRadianAngleBetweenPoints(m_vDir.x, m_vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CMaths::LimitRadianAngle(fDesiredHeading);
        pPed->SetDesiredHeading(fDesiredHeading);
    }
    if (m_pTargetPed->m_nPedFlags.bInVehicle)
        return false;
    return true;
}
