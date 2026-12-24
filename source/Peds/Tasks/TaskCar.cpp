#include "TaskCar.h"

#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/AudioEngine.h"
#include "../../Collision/ColModel.h"
#include "../../Core/General.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/Text.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/DriverlessControl.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Vehicles/VehicleAnimGroupData.h"
#include "../../Weapons/Weapon.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../Events/EventGroup.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Route.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCarAccessories.h"
#include "TaskCarUtils.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskSecondary.h"

#include <float.h>

// how the camera turns while the player gets in (m_nCamMovementChoice): slowly, to the front (braking), behind
// (accelerating), or not at all (aiming)
enum eMovementChoices
{
    GETIN_ROT_SLOW,
    GETIN_ROT_INFRONT,
    GETIN_ROT_BEHIND,
    GETIN_ROT_STILL,
};

CTaskComplexEnterCar::CTaskComplexEnterCar(CVehicle* pTargetVehicle, const bool bAsDriver, const bool bQuitAfterOpeningDoor, const bool bQuitAfterDraggingPedOut,
                                           const bool bCarryOnAfterFallingOff) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_bAsDriver(bAsDriver), m_bQuitAfterOpeningDoor(bQuitAfterOpeningDoor), m_bQuitAfterDraggingPedOut(bQuitAfterDraggingPedOut),
    m_bCarryOnAfterFallingOff(bCarryOnAfterFallingOff), m_iTargetDoor(0), m_iTargetDoorOppositeToFlag(0), m_iTargetSeat(0), m_iDraggedPedDownTime(0), m_iMoveState(PEDMOVE_RUN),
    m_pTaskUtilityLineUpPedWithCar(NULL), m_bIsAborting(false), m_pDraggedPed(NULL), m_nDoorFlagsSet(0), m_nCamMovementChoice(GETIN_ROT_SLOW)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexEnterCar::~CTaskComplexEnterCar()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pTaskUtilityLineUpPedWithCar)
        delete m_pTaskUtilityLineUpPedWithCar;
    if (m_pTargetVehicle)
    {
        m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsSet);
    }
}

static const float MOVEMENT_RATES[GETIN_ROT_STILL] = {0.1f, 0.2f, 0.2f};
static const float MOVEMENT_CAPS[GETIN_ROT_STILL] = {0.1f, 0.2f, 0.2f};
static const float MOVEMENT_EXTRA_BETA_MULT = 0.7f;
static const float MOVEMENT_EXTRA_BETA_BIGVEH = 0.13962634f;

void CTaskComplexEnterCar::GetCameraStickModifier(CPed* pPed, float fCamDist, float& fAlpha, float& fBeta, float& fStickAlpha, float& fStickBeta)
{
    if (m_pTargetVehicle == NULL)
        return;

    if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
        return;

    CPad* pPad = CPad::GetPad(0);

    // original bug: TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE is tested twice
    if (GetSubTask() &&
        (GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE || GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE ||
         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP || GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT ||
         GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_GET_IN || GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE))
    {
        if (CMaths::Abs(pPad->AimWeaponLeftRight(pPed)) > ENTER_CAR_CAM_AIM_STICK_THRESHOLD || CMaths::Abs(pPad->AimWeaponUpDown(pPed)) > ENTER_CAR_CAM_AIM_STICK_THRESHOLD)
            m_nCamMovementChoice = GETIN_ROT_STILL;
        else if (pPad->GetAccelerate())
            m_nCamMovementChoice = GETIN_ROT_BEHIND;
        else if (pPad->GetBrake())
            m_nCamMovementChoice = GETIN_ROT_INFRONT;

        if (m_nCamMovementChoice != GETIN_ROT_STILL)
        {
            float fTargetBeta = m_pTargetVehicle->GetHeading() - HALFPI;
            float fSideOffset = DotProduct(pPed->GetPosition() - m_pTargetVehicle->GetPosition(), m_pTargetVehicle->GetMatrix().GetRight());
            float fExtraBeta = CMaths::ATan2(fSideOffset, fCamDist) * MOVEMENT_EXTRA_BETA_MULT;

            if (-m_pTargetVehicle->GetColModel().GetBoundBoxMin().y > fCamDist)
            {
                if (fExtraBeta > 0.0f)
                    fExtraBeta = -MOVEMENT_EXTRA_BETA_BIGVEH;
                else
                    fExtraBeta = MOVEMENT_EXTRA_BETA_BIGVEH;
            }

            if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
            {
                fTargetBeta += PI;
                fTargetBeta += fExtraBeta;
            }
            else
                fTargetBeta -= fExtraBeta;

            if (fTargetBeta > fBeta + PI)
                fTargetBeta -= TWOPI;
            else if (fTargetBeta < fBeta - PI)
                fTargetBeta += TWOPI;

            fTargetBeta -= fBeta;
            if (fSideOffset > 0.0f)
            {
                if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
                {
                    if (fTargetBeta <= -HALFPI)
                        fTargetBeta *= -1.0f;
                }
                else if (fTargetBeta >= HALFPI)
                    fTargetBeta *= -1.0f;
            }
            else
            {
                if (m_nCamMovementChoice == GETIN_ROT_INFRONT)
                {
                    if (fTargetBeta >= HALFPI)
                        fTargetBeta *= -1.0f;
                }
                else if (fTargetBeta <= -HALFPI)
                    fTargetBeta *= -1.0f;
            }

            if (fTargetBeta > MOVEMENT_CAPS[m_nCamMovementChoice])
                fTargetBeta = MOVEMENT_CAPS[m_nCamMovementChoice];
            else if (fTargetBeta < -MOVEMENT_CAPS[m_nCamMovementChoice])
                fTargetBeta = -MOVEMENT_CAPS[m_nCamMovementChoice];
            fStickBeta += fTargetBeta * MOVEMENT_RATES[m_nCamMovementChoice];

            // -10 degrees
            static const float BASE_GETIN_ALPHA = -0.17453294f;
            if (fAlpha > BASE_GETIN_ALPHA)
                fStickAlpha -= MOVEMENT_RATES[m_nCamMovementChoice] * MOVEMENT_CAPS[m_nCamMovementChoice];
        }
    }
}

// the vehicle the camera has to keep clear of, while the ped is at or in it
CVehicle* CTaskComplexEnterCar::GetCameraAvoidVehicle()
{
    if (m_pTargetVehicle == NULL)
        return NULL;

    if (GetSubTask() == NULL)
        return NULL;

    int nSubTaskType = GetSubTask()->GetTaskType();

    if (nSubTaskType == CTaskTypes::TASK_COMPLEX_LEAVE_CAR || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE || nSubTaskType == CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_STAND_STILL || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT ||
        nSubTaskType == CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_GET_IN || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_ALIGN ||
        nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER || nSubTaskType == CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER)
    {
        return m_pTargetVehicle;
    }

    return NULL;
}

bool CTaskComplexEnterCar::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (m_pTargetVehicle == NULL)
        return true;

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
        {
            CTaskSimpleStandStill taskStandStill(-1, false, false, 8.0f);
            taskStandStill.ProcessPed(pPed);
            if (m_iTargetDoor)
            {
                CTaskSimpleCarSetPedOut taskSetPedOut(m_pTargetVehicle, m_iTargetDoor, false);
                taskSetPedOut.ProcessPed(pPed);
            }
            if (m_iTargetDoor && CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
            {
                CTaskSimpleCarCloseDoorFromOutside taskCloseDoor(m_pTargetVehicle, m_iTargetDoor, NULL);
                taskCloseDoor.MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
            }
        }
        return true;
    }

    bool bIsAbortable = false;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
        bIsAbortable = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return bIsAbortable;
}

CTask* CTaskComplexEnterCar::CreateFirstSubTask(CPed* pPed)
{
    m_iEnterCarStartTime = CTimer::GetTimeInMilliseconds();

    if (!m_pTargetVehicle || m_pTargetVehicle->m_pFire || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) || !CCarEnterExit::IsPedHealthy(*pPed))
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    if (!m_bAsDriver && m_pTargetVehicle->m_nMaxPassengers == 0)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN && ((CTrain*)m_pTargetVehicle)->m_nTrainFlags.bDerailed)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);

    {
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle == m_pTargetVehicle)
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
        }

        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER, pPed);
        else
        {
            CTask* pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL, pPed);
            if (pNewTask && pPed->m_nPhysicalFlags.bIsInWater && !pPed->GetIsStanding() &&
                (m_pTargetVehicle->GetModelIndex() == MODEL_SKIMMER || m_pTargetVehicle->GetModelIndex() == MODEL_VORTEX || m_pTargetVehicle->GetModelIndex() == MODEL_SEASPAR ||
                 m_pTargetVehicle->GetModelIndex() == MODEL_LEVIATHN))
            {
                if (CCarEnterExit::GetNearestCarDoor(*pPed, *m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor))
                {
                    ((CTaskComplexGoToCarDoorAndStandStill*)pNewTask)->SetTargetDoor(m_iTargetDoor);
                    ((CTaskComplexGoToCarDoorAndStandStill*)pNewTask)->SetTargetDoorPos(m_vTargetDoorPos);
                    ((CTaskComplexGoToCarDoorAndStandStill*)pNewTask)->SetTryingToEnterInWater();
                }
            }
            return pNewTask;
        }
    }
}

CTask* CTaskComplexEnterCar::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            pSubTask = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, -1);
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
            pSubTask = new CTaskComplexGoToCarDoorAndStandStill(m_pTargetVehicle, m_iMoveState, m_bAsDriver, m_iTargetSeat, CTaskComplexGoToCarDoorAndStandStill::ms_fTargetRadius,
                                                                CTaskComplexGoToCarDoorAndStandStill::ms_fSlowDownDistance,
                                                                CTaskComplexGoToCarDoorAndStandStill::ms_fMaxSeekDistance, CTaskComplexGoToCarDoorAndStandStill::ms_iMaxSeekTime);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            pSubTask = new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOppositeToFlag);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
            pSubTask = new CTaskSimpleCarAlign(m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
            pSubTask = new CTaskSimpleCarOpenDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar, m_bQuitAfterOpeningDoor);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
            pSubTask = new CTaskSimpleCarOpenLockedDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
            pSubTask = new CTaskSimplePickUpBike(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            if (pPed && !CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText)
            {
                CPlayerPed::bHasDisplayedPlayerQuitEnterCarHelpText = true;
            }
            pSubTask = new CTaskSimpleCarSlowDragPedOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar, m_bQuitAfterDraggingPedOut);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
            pSubTask = new CTaskSimpleCarGetIn(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
            pSubTask = new CTaskSimpleCarCloseDoorFromInside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            pSubTask = new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
            pSubTask = new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, true);
            break;
        case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
            pSubTask = new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle);
            break;
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_LR)
                pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_RIGHT, ANIM_STD_PED, ENTER_CAR_KNOCKED_DOWN_TIME);
            else
                pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_LEFT, ANIM_STD_PED, ENTER_CAR_KNOCKED_DOWN_TIME);

            if (FindPlayerPed() == pPed)
                CWorld::Players[CWorld::PlayerInFocus].SetLastTargetVehicle(m_pTargetVehicle);

            if (pPed && !pPed->m_nPedFlags.bInVehicle)
                pPed->SetUsesCollision(true);

            if (m_pTargetVehicle)
                CTaskSimpleCarSetPedOut::PositionPedOutOfCollision(pPed, m_pTargetVehicle, m_iTargetDoor);

            if (m_pTargetVehicle)
            {
                m_pTargetVehicle->ClearGettingInFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
                if (!m_pTargetVehicle->IsDoorMissing(m_iTargetDoor))
                {
                    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                                                                                       ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED))
                    {
                        uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                        ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                    }
                }
            }
            break;
        case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
        {
            CVector vDir = m_pTargetVehicle->GetMatrix().GetRight();
            if (m_iTargetDoor >= CAR_DOOR_LF && m_iTargetDoor <= CAR_DOOR_LR)
                vDir *= -1.0f;
            pSubTask = new CTaskSimpleWaitUntilPedIsOutCar(m_pDraggedPed, vDir);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
            pSubTask = new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            if (pPed)
            {
                if (!pPed->m_nPedFlags.bInVehicle)
                {
                    if (!pPed->GetUsesCollision())
                    {
                        pPed->SetUsesCollision(true);
                        if (m_pTargetVehicle && m_iTargetDoor)
                            CTaskSimpleCarSetPedOut::PositionPedOutOfCollision(pPed, m_pTargetVehicle, m_iTargetDoor);
                    }
                }
            }
            break;
        case CTaskTypes::TASK_NONE:
            pSubTask = new CTaskSimpleNone;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexEnterCar::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;

    if (m_bIsAborting)
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_NONE:
            case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
            case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
            case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
            case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
                break;
        }
    }
    else if (!m_pTargetVehicle || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle))
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
                if (pPed->m_nPedFlags.bInVehicle)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                else if (m_bAsDriver && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL, pPed);
                break;
            case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
            {
                CTaskComplexGoToCarDoorAndStandStill* p = (CTaskComplexGoToCarDoorAndStandStill*)m_pSubTask;
                bool bSkipAlignAndGoOn = false;
                if (p->HasAchievedDoor())
                {
                    m_iTargetDoor = p->GetTargetDoor();
                    m_vTargetDoorPos = p->GetTargetDoorPos();
                    m_iTargetDoorOppositeToFlag = ComputeTargetDoorOppositeToFlag();
                    if (CCarEnterExit::IsCarDoorInUse(*m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOppositeToFlag))
                    {
                        pPed->SetMoveState(PEDMOVE_STILL);
                        if (pPed->IsPlayer())
                        {
                            pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
                            ((CPlayerPed*)pPed)->SetRealMoveAnim();
                        }
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE, pPed);
                        break;
                    }
                    if (CCarEnterExit::IsCarDoorReady(*m_pTargetVehicle, m_iTargetDoor) || CCarEnterExit::CarHasPartiallyOpenDoor(*m_pTargetVehicle, m_iTargetDoor))
                    {
                        SetVehicleFlags(pPed);
                        PreparePedForVehicleEnter(pPed);
                        CreateTaskUtilityLineUpPedWithCar(pPed);
                        if (m_pTargetVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && !bSkipAlignAndGoOn)
                        {
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_ALIGN, pPed);
                            break;
                        }
                    }
                    else
                    {
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                        break;
                    }
                }
                else
                {
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                    break;
                }
            }
            // fall through: bikes don't align
            case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
                pNextSubTask = CreateNextSubTask_AfterSimpleCarAlign(pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
                if (CCarEnterExit::IsCarDoorReady(*m_pTargetVehicle, m_iTargetDoor) || CCarEnterExit::CarHasPartiallyOpenDoor(*m_pTargetVehicle, m_iTargetDoor))
                {
                    SetVehicleFlags(pPed);
                    PreparePedForVehicleEnter(pPed);
                    CreateTaskUtilityLineUpPedWithCar(pPed);
                    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                        pNextSubTask = CreateNextSubTask_AfterSimpleCarAlign(pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_ALIGN, pPed);
                }
                else
                    pNextSubTask = NULL;
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
                if (m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut)
                {
                    pPed->SetUsesCollision(true);
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else if (m_bQuitAfterOpeningDoor)
                {
                    m_bQuitAfterOpeningDoor = false;
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else if (m_bQuitAfterDraggingPedOut || CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed))
                {
                    m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
                    if (m_pDraggedPed)
                        REGISTER_REFERENCE(m_pDraggedPed, (CEntity**)&m_pDraggedPed);

                    if (!m_bQuitAfterDraggingPedOut && (!m_pDraggedPed || m_pDraggedPed->m_nPedFlags.bDontDragMeOutCar))
                    {
                        if (m_pDraggedPed && m_bAsDriver && m_pTargetVehicle->IsDriver(m_pDraggedPed))
                        {
                            if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                            else
                                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                        }
                        else if (m_pDraggedPed && !m_bAsDriver &&
                                 m_pDraggedPed == m_pTargetVehicle->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetDoor)])
                        {
                            if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                            else
                                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                        }
                        else
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                    }
                    else if (m_pDraggedPed)
                    {
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
                        m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor), true);
                    }
                    else if (m_bQuitAfterDraggingPedOut)
                    {
                        if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        {
                            if (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                                ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
                            {
                                uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                                ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                            }
                        }
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                    }
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
                if (m_bQuitAfterDraggingPedOut)
                {
                    m_bQuitAfterDraggingPedOut = false;
                    if (m_pDraggedPed)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
            {
                bool bSwingDoor = false;
                if (m_bAsDriver && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                    m_pTargetVehicle->GetVehicleType() != VEHICLE_TYPE_HELI)
                {
                    // pedal to the floor: leave the door swinging rather than close it
                    if (Pads[0].GetAccelerate() >= ENTER_CAR_FULL_PEDAL || Pads[0].GetBrake() >= ENTER_CAR_FULL_PEDAL)
                    {
                        if (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                            ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
                        {
                            if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                            {
                                uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                                ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                            }
                        }
                        bSwingDoor = true;
                    }
                }

                if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor) && !bSwingDoor)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE, pPed);
                else if (m_bAsDriver)
                {
                    if (m_iTargetDoor == CAR_DOOR_RF && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && !m_pTargetVehicle->UsesTandemSeating())
                    {
                        if (m_pTargetVehicle->pDriver)
                        {
                            // silentpatch: was inverted, live drivers got the leave and die task
                            if (!m_pTargetVehicle->pDriver->IsAlive())
                                m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                    new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pDriver), 0),
                                    true);
                            else
                                m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                    new CTaskComplexLeaveCar(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pDriver), 0, false,
                                                             true),
                                    true);
                        }
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
                    }
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER, pPed);
                break;
            }
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
                if (m_pTargetVehicle && CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) && CCarEnterExit::IsPedHealthy(*pPed))
                {
                    if (m_bAsDriver && m_iTargetDoor == CAR_DOOR_RF)
                    {
                        if (m_pTargetVehicle->pDriver)
                        {
                            if (!m_pTargetVehicle->pDriver->IsAlive() || m_pTargetVehicle->pDriver->m_nHealth <= 0.0f)
                                m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                    new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pDriver), 0),
                                    true);
                            else
                                m_pTargetVehicle->pDriver->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                                    new CTaskComplexLeaveCar(m_pTargetVehicle, CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *m_pTargetVehicle->pDriver), 0, false,
                                                             true),
                                    true);
                        }
                        if (m_pTargetVehicle->UsesTandemSeating())
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                        else
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
                    }
                    else if (m_bAsDriver)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER, pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                break;
            case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
                if (FindPlayerPed() == pPed)
                    CWorld::Players[CWorld::PlayerInFocus].SetLastTargetVehicle(NULL);
                if (m_bCarryOnAfterFallingOff)
                {
                    CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                    pNextSubTask = CreateFirstSubTask(pPed);
                }
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_NONE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_STAND_STILL:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
        }
    }
    return pNextSubTask;
}

CTask* CTaskComplexEnterCar::ControlSubTask(CPed* pPed)
{
    CTask* pReturnSubTask = m_pSubTask;

    if (!m_bQuitAfterDraggingPedOut && m_pTargetVehicle && CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pTargetVehicle, m_iEnterCarStartTime, m_pSubTask))
    {
        CPed* pTempDraggedPed = NULL;
        if (m_iTargetDoor > 0)
            pTempDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
        if (pTempDraggedPed && pTempDraggedPed->m_nPedFlags.bDontDragMeOutCar)
            m_bQuitAfterOpeningDoor = true;
        else
            m_bQuitAfterDraggingPedOut = true;
    }

    if (!m_pTargetVehicle || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) || !CCarEnterExit::IsPedHealthy(*pPed))
    {
        m_bIsAborting = true;
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_NONE:
            case CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER:
            case CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL:
            case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
                if (CCarEnterExit::IsPlayerToQuitCarEnter(*pPed, *m_pTargetVehicle, m_iEnterCarStartTime, m_pSubTask))
                {
                    pReturnSubTask = NULL;
                }
                break;
        }
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL)
    {
        CTaskComplexGoToCarDoorAndStandStill* p = (CTaskComplexGoToCarDoorAndStandStill*)m_pSubTask;
        if (p->GetTargetDoor())
            m_vTargetDoorPos = p->GetTargetDoorPos();
    }

    return pReturnSubTask;
}

CTask* CTaskComplexEnterCar::CreateNextSubTask_AfterSimpleCarAlign(CPed* pPed)
{
    CTask* pNextSubTask = NULL;

    if (m_pTargetVehicle->GetMoveSpeed().Magnitude2D() > CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut)
    {
        pPed->SetUsesCollision(true);
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    }
    else if (m_bQuitAfterOpeningDoor)
    {
        if (CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor))
        {
            if (CCarEnterExit::CarHasOpenableDoor(*m_pTargetVehicle, m_iTargetDoor, *pPed))
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE, pPed);
        }
        else
        {
            m_bQuitAfterOpeningDoor = false;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        }
    }
    else if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        if (CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed))
        {
            m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
            if (m_pDraggedPed)
                REGISTER_REFERENCE(m_pDraggedPed, (CEntity**)&m_pDraggedPed);

            // CAR_WINDSCREEN: one more door number bikes have, flagged as the driver's (ComputeDoorFlag)
            if (!m_bQuitAfterDraggingPedOut && m_iTargetDoor == CAR_WINDSCREEN)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);

            int nExitDoor;
            if (m_iTargetDoor == CAR_WINDSCREEN && m_pTargetVehicle->pPassengers[0] == NULL)
                nExitDoor = CAR_DOOR_LR;
            else
                nExitDoor = CAR_DOOR_LF;
            m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(new CTaskSimpleBikeJacked(m_pTargetVehicle, nExitDoor, m_iDraggedPedDownTime, pPed, true), true);

            int iDownTimeOffset = ENTER_CAR_BIKE_PASSENGER_JACKED_DELAY;

            if (m_pDraggedPed == m_pTargetVehicle->pDriver && m_pTargetVehicle->pPassengers[0])
            {
                m_pTargetVehicle->pPassengers[0]->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(
                    new CTaskSimpleBikeJacked(m_pTargetVehicle, CAR_DOOR_LR, m_iDraggedPedDownTime + iDownTimeOffset, pPed, false), true);
            }
        }
        else if (m_bQuitAfterDraggingPedOut)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else if (m_pTargetVehicle->GetStatus() == STATUS_ABANDONED && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (m_pTargetVehicle->GetMatrix().GetRight().z < 0.5f && m_pTargetVehicle->GetMatrix().GetRight().z > -0.5f && m_pTargetVehicle->GetMatrix().GetUp().z > 0.0f)
            {
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
                ((CBike*)m_pTargetVehicle)->m_nBikeFlags.bGettingPickedUp = true;
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
    }
    else if (CCarEnterExit::CarHasDoorToOpen(*m_pTargetVehicle, m_iTargetDoor))
    {
        if (CCarEnterExit::CarHasOpenableDoor(*m_pTargetVehicle, m_iTargetDoor, *pPed))
        {
            if (m_bQuitAfterOpeningDoor || m_bQuitAfterDraggingPedOut)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
            else if (ANIM_VEH_CONVERTIBLE == m_pTargetVehicle->pHandling->AnimGroup + ANIM_VEH_STD && m_iTargetDoor == CAR_DOOR_LF && !m_pTargetVehicle->pDriver)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE, pPed);
        }
        else
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE, pPed);
    }
    else if (CCarEnterExit::IsCarSlowJackRequired(*m_pTargetVehicle, m_iTargetDoor, *pPed))
    {
        m_pDraggedPed = CCarEnterExit::ComputeSlowJackedPed(*m_pTargetVehicle, m_iTargetDoor);
        if (m_pDraggedPed)
            REGISTER_REFERENCE(m_pDraggedPed, (CEntity**)&m_pDraggedPed);

        if (!m_bQuitAfterDraggingPedOut && (!m_pDraggedPed || m_pDraggedPed->m_nPedFlags.bDontDragMeOutCar))
        {
            if (m_pDraggedPed && m_bAsDriver && m_pTargetVehicle->IsDriver(m_pDraggedPed))
            {
                if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else if (m_pDraggedPed && !m_bAsDriver &&
                     m_pDraggedPed == m_pTargetVehicle->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetDoor)])
            {
                if (CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);
        }
        else if (m_bQuitAfterDraggingPedOut && !m_pDraggedPed)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        else
        {
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT, pPed);
            m_pDraggedPed->GetPedIntelligence()->AddTaskPrimaryMaybeInGroup(new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor), true);
        }
    }
    else if (m_bQuitAfterDraggingPedOut)
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_IN, pPed);

    if (!m_pTargetVehicle->m_nVehicleFlags.bIsBus)
    {
        int32 time;
        for (int32 i = 0; i < MAX_PASSENGERS; i++)
        {
            if (m_pTargetVehicle->pPassengers[i])
            {
                if (pPed->GetPedIntelligence()->IsFriendlyWith(*m_pTargetVehicle->pPassengers[i]))
                    time = CGeneral::GetRandomNumberInRange(ENTER_CAR_LOOK_AT_FRIEND_MIN_TIME, ENTER_CAR_LOOK_AT_FRIEND_MAX_TIME);
                else
                    time = CGeneral::GetRandomNumberInRange(ENTER_CAR_LOOK_AT_STRANGER_MIN_TIME, ENTER_CAR_LOOK_AT_STRANGER_MAX_TIME);
                g_ikChainMan.LookAt("TaskEnterCar", m_pTargetVehicle->pPassengers[i], pPed, time, BONETAG_HEAD, NULL, false, 0.5f, 350, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
        if (m_pTargetVehicle->pDriver)
        {
            if (pPed->GetPedIntelligence()->IsFriendlyWith(*m_pTargetVehicle->pDriver))
                time = CGeneral::GetRandomNumberInRange(ENTER_CAR_LOOK_AT_FRIEND_MIN_TIME, ENTER_CAR_LOOK_AT_FRIEND_MAX_TIME);
            else
                time = CGeneral::GetRandomNumberInRange(ENTER_CAR_LOOK_AT_STRANGER_MIN_TIME, ENTER_CAR_LOOK_AT_STRANGER_MAX_TIME);
            g_ikChainMan.LookAt("TaskEnterCar", m_pTargetVehicle->pDriver, pPed, time, BONETAG_HEAD, NULL, false, 0.5f, 350, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }
    return pNextSubTask;
}

// A driver getting in through the passenger's door also takes the driver's door
int CTaskComplexEnterCar::ComputeTargetDoorOppositeToFlag()
{
    int iTargetDoorOppositeToFlag = 0;
    if (m_bAsDriver)
    {
        if (m_iTargetDoor == CAR_DOOR_RF)
            iTargetDoorOppositeToFlag = CAR_DOOR_LF;
    }
    return iTargetDoorOppositeToFlag;
}

void CTaskComplexEnterCar::SetVehicleFlags(CPed* pPed)
{
    const uint32 nDoorGettingInFlag = CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoor, true);
    m_pTargetVehicle->SetGettingInFlags(nDoorGettingInFlag);
    m_nDoorFlagsSet = nDoorGettingInFlag;
    if (m_iTargetDoorOppositeToFlag)
    {
        const uint8 nOppositeDoorFlag = CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoorOppositeToFlag, true);
        if (nOppositeDoorFlag != nDoorGettingInFlag)
        {
            m_pTargetVehicle->SetGettingInFlags(nOppositeDoorFlag);
            m_nDoorFlagsSet |= nOppositeDoorFlag;
        }
    }
}

void CTaskComplexEnterCar::PreparePedForVehicleEnter(CPed* pPed)
{
    pPed->SetUsesCollision(false);
    if (pPed->GetPedIntelligence()->GetTaskDuck(true))
        pPed->GetPedIntelligence()->GetTaskDuck(true)->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
}

void CTaskComplexEnterCar::CreateTaskUtilityLineUpPedWithCar(CPed* pPed)
{
    CVector vInitialBlendVector;
    vInitialBlendVector.FromSubtract(CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iTargetDoor), pPed->GetPosition());
    const int iBlendTime = 600;
    m_pTaskUtilityLineUpPedWithCar = new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iTargetDoor);
}

CTaskComplexEnterCarAsDriver::CTaskComplexEnterCarAsDriver(CVehicle* pTargetVehicle) : CTaskComplexEnterCar(pTargetVehicle, true, false, false, false) {}

CTaskComplexEnterCarAsDriver::~CTaskComplexEnterCarAsDriver() {}

CTaskComplexEnterCarAsPassenger::CTaskComplexEnterCarAsPassenger(CVehicle* pTargetVehicle, const int iTargetSeat, const bool bCarryOnAfterFallingOff) :
    CTaskComplexEnterCar(pTargetVehicle, false, false, false, bCarryOnAfterFallingOff)
{
    m_iTargetSeat = iTargetSeat;
}

CTaskComplexEnterCarAsPassenger::~CTaskComplexEnterCarAsPassenger() {}

const int CTaskComplexEnterCarAsDriverTimed::ms_iTime = 20000;
const int CTaskComplexEnterCarAsPassengerTimed::ms_iTime = 20000;

CTaskComplexEnterCarAsDriverTimed::CTaskComplexEnterCarAsDriverTimed(CVehicle* pTargetVehicle, const int iTime) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iTime(iTime), m_iMoveState(PEDMOVE_RUN)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexEnterCarAsDriverTimed::~CTaskComplexEnterCarAsDriverTimed()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity**)&m_pTargetVehicle);
}

bool CTaskComplexEnterCarAsDriverTimed::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE))
    {
        if (pEvent == NULL || !CEventHandler::IsTemporaryEvent(*pEvent))
            m_timer.Stop();
    }
    return b;
}

CTask* CTaskComplexEnterCarAsDriverTimed::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexEnterCarAsDriverTimed::CreateFirstSubTask(CPed* pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
    CTaskComplexEnterCarAsDriver* p = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
    p->SetMoveState(m_iMoveState);
    return p;
}

CTask* CTaskComplexEnterCarAsDriverTimed::ControlSubTask(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    if (m_timer.IsOutOfTime() && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) && !pPed->m_nPedFlags.bInVehicle && m_pTargetVehicle->pDriver == NULL)
    {
        CTaskSimpleCarSetPedInAsDriver* p = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, NULL);
        p->SetIsWarpingPedIntoCar();
        return p;
    }
    return m_pSubTask;
}

void CTaskComplexEnterCarAsDriverTimed::StopTimer(const CEvent* pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

CTaskComplexEnterCarAsPassengerTimed::CTaskComplexEnterCarAsPassengerTimed(CVehicle* pTargetVehicle, const int iTargetSeat, const int iTime, const bool bCarryOnAfterFallingOff) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iTime(iTime), m_iTargetSeat(iTargetSeat), m_bCarryOnAfterFallingOff(bCarryOnAfterFallingOff), m_iMoveState(PEDMOVE_RUN)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexEnterCarAsPassengerTimed::~CTaskComplexEnterCarAsPassengerTimed()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskComplexEnterCarAsPassengerTimed::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE))
    {
        if (pEvent == NULL || !CEventHandler::IsTemporaryEvent(*pEvent))
            m_timer.Stop();
    }
    return b;
}

CTask* CTaskComplexEnterCarAsPassengerTimed::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexEnterCarAsPassengerTimed::CreateFirstSubTask(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    else
    {
        if (m_iTime >= 0)
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
        CTaskComplexEnterCarAsPassenger* pTask = new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        pTask->SetMoveState(m_iMoveState);
        return pTask;
    }
}

CTask* CTaskComplexEnterCarAsPassengerTimed::ControlSubTask(CPed* pPed)
{
    if (!m_pTargetVehicle)
        return NULL;
    if (m_timer.IsOutOfTime() && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL) && !pPed->m_nPedFlags.bInVehicle)
    {
        if ((m_iTargetSeat == 0 && m_pTargetVehicle->m_nNumPassengers < m_pTargetVehicle->m_nMaxPassengers) ||
            m_pTargetVehicle->pPassengers[CCarEnterExit::ComputePassengerIndexFromCarDoor(*m_pTargetVehicle, m_iTargetSeat)] == NULL)
        {
            CTaskSimpleCarSetPedInAsPassenger* p = new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetSeat, NULL);
            p->SetIsWarpingPedIntoCar();
            return p;
        }
    }
    return m_pSubTask;
}

void CTaskComplexEnterCarAsPassengerTimed::StopTimer(const CEvent* pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

CTaskComplexEnterBoatAsDriver::CTaskComplexEnterBoatAsDriver(CVehicle* pVehicle) : CTaskComplex(), m_pTargetVehicle(pVehicle)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexEnterBoatAsDriver::~CTaskComplexEnterBoatAsDriver()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTask* CTaskComplexEnterBoatAsDriver::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        case CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL:
            if (!((CTaskComplexGoToBoatSteeringWheel*)m_pSubTask)->GetAchievedSteeringWheel())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexEnterBoatAsDriver::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->m_pEntityStandingOn == m_pTargetVehicle || pPed->m_pGroundPhysical == m_pTargetVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL);
    return CreateSubTask(CTaskTypes::TASK_FINISHED);
}

CTask* CTaskComplexEnterBoatAsDriver::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexEnterBoatAsDriver::CreateSubTask(const int iSubTaskType) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, NULL);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL:
            pSubTask = new CTaskComplexGoToBoatSteeringWheel(m_pTargetVehicle);
            break;
        case CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT:
            pSubTask = new CTaskComplexGetOnBoatSeat(m_pTargetVehicle);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTaskComplexLeaveCar::CTaskComplexLeaveCar(CVehicle* pTargetVehicle, const int iTargetDoor, const int iDelayTime, const bool bSensibleLeaveCar, const bool bForceGetOut) :
    m_pTargetVehicle(pTargetVehicle), m_iTargetDoor(iTargetDoor), m_pTaskUtilityLineUpPedWithCar(NULL), m_iDelayTime(iDelayTime), m_bSensibleLeaveCar(bSensibleLeaveCar),
    m_bForceGetOut(bForceGetOut), m_nDoorFlagsSet(0), m_bDie(false), m_dieAnim(ANIM_STD_KO_FRONT), m_fDieAnimBlendDelta(4.0f), m_fDieAnimSpeed(1.0f), m_bIsInAir(false)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexLeaveCar::~CTaskComplexLeaveCar()
{
    if (m_pTargetVehicle)
    {
        m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
        m_pTargetVehicle->CleanUpOldReference((CEntity**)&m_pTargetVehicle);
    }
    if (m_pTaskUtilityLineUpPedWithCar)
        delete m_pTaskUtilityLineUpPedWithCar;
}

bool CTaskComplexLeaveCar::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (m_pTargetVehicle == NULL)
        return true;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
        if (pPed->m_nPedFlags.bInVehicle)
        {
            // the original tests the door here too, though ComputeTargetDoor does
            if (m_iTargetDoor == 0)
                ComputeTargetDoor(pPed);
            CTaskSimpleCarCloseDoorFromOutside taskCloseDoor(m_pTargetVehicle, m_iTargetDoor, NULL);
            taskCloseDoor.MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
            CTaskSimpleCarSetPedOut task(m_pTargetVehicle, m_iTargetDoor, m_bSensibleLeaveCar);
            task.ProcessPed(pPed);
        }
        m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
        m_nDoorFlagsSet = 0;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DIE)
        {
            // always true: the subtask is a TASK_SIMPLE_DIE
            if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
            {
                const bool bAborted = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
                if (bAborted)
                {
                    m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                    m_nDoorFlagsSet = 0;
                }
                return bAborted;
            }
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
                 ((CEventDamage*)pEvent)->HasKilledPed())
        {
            const bool bAborted = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
            if (bAborted)
            {
                m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
            }
            return bAborted;
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
                 ((CEventDamage*)pEvent)->HasKilledPed())
        {
            const bool bAborted = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
            if (bAborted)
            {
                m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
            }
            return bAborted;
        }
        else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT && pEvent &&
                 (pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR || pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
        {
            if (pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR)
                m_bIsInAir = true;
            bool bAborted = m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
            float fDoFallFrontBlend = 0.0f;
            if (bAborted)
            {
                if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE && pEvent->GetEventType() == CEventTypes::EVENT_IN_AIR &&
                    m_pTargetVehicle->GetNumContactWheels() == 0)
                {
                    CColPoint TestColPoint;
                    CEntity* pTestEntity;
                    if (m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE && m_pTargetVehicle->m_vecMoveSpeed.Magnitude() > LEAVE_CAR_PLANE_MOVING_SPEED)
                        fDoFallFrontBlend = 8.0f;
                    else if (!CWorld::ProcessVerticalLine(pPed->GetPosition(), LEAVE_CAR_PARACHUTE_GROUND_TEST_Z, TestColPoint, pTestEntity, true, false, false, false, true, false,
                                                          NULL))
                        fDoFallFrontBlend = 8.0f;
                }
                else if (pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER && pPed->m_vecMoveSpeed.z < -LEAVE_CAR_IN_WATER_SINK_SPEED)
                    fDoFallFrontBlend = 16.0f;
                if (fDoFallFrontBlend > 0.0f)
                    CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONFRONT, fDoFallFrontBlend);
            }
        }
        else if (pEvent && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED)
            return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
    }
    return false;
}

CTask* CTaskComplexLeaveCar::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            pSubTask = new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iDelayTime);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            pSubTask = new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, 0);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN:
            if (m_bDie)
                pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, CTaskSimpleCarWaitToSlowDown::DONT_WAIT);
            else if (m_bSensibleLeaveCar)
            {
                pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, CTaskSimpleCarWaitToSlowDown::SLOW_ENOUGH_TO_STEP_OR_JUMP);
            }
            else
                pSubTask = new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, CTaskSimpleCarWaitToSlowDown::DONT_WAIT);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT:
            pSubTask = new CTaskSimpleCarForcePedOut(m_pTargetVehicle, m_iTargetDoor);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_GET_OUT:
            pSubTask = new CTaskSimpleCarGetOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT:
            pSubTask = new CTaskSimpleCarJumpOut(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
            pSubTask = new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, m_bSensibleLeaveCar);
            break;
        case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
            pSubTask = new CTaskComplexCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, true);
            break;
        case CTaskTypes::TASK_SIMPLE_DIE:
            pSubTask = new CTaskSimpleDie(ANIM_STD_PED, m_dieAnim, m_fDieAnimBlendDelta, m_fDieAnimSpeed);
            break;
        case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
            pSubTask = new CTaskComplexGetUpAndStandStill();
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_BOAT:
            pSubTask = new CTaskComplexLeaveBoat(m_pTargetVehicle, 0);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            pSubTask = new CTaskSimplePause(-1);
            break;
        default:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexLeaveCar::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            if (!pPed->m_nPedFlags.bInVehicle)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else if (!pPed->m_pMyVehicle->IsPassenger(pPed) && !pPed->m_pMyVehicle->IsDriver(pPed))
            {
                pPed->m_nPedFlags.bInVehicle = false;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else
            {
                ComputeTargetDoor(pPed);
                bool bQuit = false;
                bool bWait = false;
                CTaskSimpleCarWaitForDoorNotToBeInUse::CheckDoorsFreeOfPeds(*m_pTargetVehicle, m_iTargetDoor, bQuit, bWait);
                if (!m_bForceGetOut && bWait)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE, pPed);
                else if (!m_bForceGetOut && bQuit)
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                else
                    pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN, pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN:
            if (m_pTargetVehicle->CanPedStepOutCar(false))
            {
                if (!CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetVehicle, m_iTargetDoor, NULL))
                {
                    int iNewTargetDoor = 0;
                    bool bPassengerBlocking = false;
                    switch (m_iTargetDoor)
                    {
                        case CAR_DOOR_LF:
                            if (!(m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->UsesTandemSeating()) &&
                                (m_pTargetVehicle->pPassengers[0] || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_RF)))
                                bPassengerBlocking = true;
                            else
                                iNewTargetDoor = CAR_DOOR_RF;
                            break;
                        case CAR_DOOR_LR:
                            if (!(m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->UsesTandemSeating()) &&
                                (m_pTargetVehicle->pPassengers[2] || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_RR)))
                                bPassengerBlocking = true;
                            else
                                iNewTargetDoor = CAR_DOOR_RR;
                            break;
                        case CAR_DOOR_RF:
                            if (m_pTargetVehicle->pDriver || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_LF))
                                bPassengerBlocking = true;
                            else
                                iNewTargetDoor = CAR_DOOR_LF;
                            break;
                        case CAR_DOOR_RR:
                            if (m_pTargetVehicle->pPassengers[1] || (m_pTargetVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_LR))
                                bPassengerBlocking = true;
                            else
                                iNewTargetDoor = CAR_DOOR_LR;
                            break;
                    }
                    if (bPassengerBlocking || !CCarEnterExit::IsRoomForPedToLeaveCar(*m_pTargetVehicle, iNewTargetDoor, NULL))
                    {
                        PrepareVehicleForPedExit(pPed);
                        PreparePedForVehicleExit(pPed);
                        CreateTaskUtilityLineUpPedWithCar(pPed);
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT, pPed);
                    }
                    else if ((m_pTargetVehicle->pHandling->mFlags & MF_FORCE_DOORS_CHECK) && m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                             !((CAutomobile*)m_pTargetVehicle)->m_aCarNodes[iNewTargetDoor])
                    {
                        PrepareVehicleForPedExit(pPed);
                        PreparePedForVehicleExit(pPed);
                        CreateTaskUtilityLineUpPedWithCar(pPed);
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT, pPed);
                    }
                    else
                    {
                        m_iTargetDoor = iNewTargetDoor;
                        PrepareVehicleForPedExit(pPed);
                        PreparePedForVehicleExit(pPed);
                        if (m_bDie)
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT, pPed);
                        else
                        {
                            CreateTaskUtilityLineUpPedWithCar(pPed);
                            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_OUT, pPed);
                        }
                    }
                }
                else
                {
                    PrepareVehicleForPedExit(pPed);
                    PreparePedForVehicleExit(pPed);
                    if (m_bDie)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT, pPed);
                    else
                    {
                        CreateTaskUtilityLineUpPedWithCar(pPed);
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_GET_OUT, pPed);
                    }
                }
            }
            else
            {
                PrepareVehicleForPedExit(pPed);
                PreparePedForVehicleExit(pPed);
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT, pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_GET_OUT:
            m_pTaskUtilityLineUpPedWithCar->SetPedAndCarLinkState(2);
            if (!(m_bForceGetOut && m_pTargetVehicle->m_eDoorLockState == CARLOCK_UNLOCKED) && CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE, pPed);
            else
            {
                if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && CCarEnterExit::CarHasDoorToClose(*m_pTargetVehicle, m_iTargetDoor))
                {
                    if (((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_INTACT ||
                        ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) == DT_DOOR_BASHED)
                    {
                        uint32 nStatus = ((CAutomobile*)m_pTargetVehicle)->Damage.GetDoorStatus(m_iTargetDoor) + 1;
                        ((CAutomobile*)m_pTargetVehicle)->Damage.SetDoorStatus(m_iTargetDoor, nStatus);
                    }
                }
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT:
            if (m_bDie)
            {
                m_dieAnim = ANIM_STD_KO_FRONT;
                m_fDieAnimBlendDelta = 1000.0f;
                m_fDieAnimSpeed = 0.5f;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
            }
            else if (m_pTargetVehicle == NULL || m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else if (m_bIsInAir)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            else if (pPed->m_nPedFlags.bIsDrowning)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            else
            {
                m_pTargetVehicle->ClearGettingOutFlags(m_nDoorFlagsSet);
                m_nDoorFlagsSet = 0;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL:
            if (pPed->m_nPedFlags.bInVehicle)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE:
            m_dieAnim = ANIM_STD_KO_FRONT;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT:
            m_dieAnim = ANIM_STD_HIT_FLOOR;
            m_fDieAnimBlendDelta = 1000.0f;
            m_fDieAnimSpeed = 0.5f;
            if (m_pTargetVehicle && m_pTargetVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
                m_pTargetVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            if (m_bDie)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_BOAT:
            if (m_bDie)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_DIE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexLeaveCar::CreateFirstSubTask(CPed* pPed)
{
    if (!pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    if (m_pTargetVehicle->pDriver == pPed)
    {
        if (pPed->m_pMyVehicle)
            pPed->m_pMyVehicle->m_VehicleAudioEntity.PlayerAboutToExitVehicleAsDriver();
    }
    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_BOAT, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
}

CTask* CTaskComplexLeaveCar::ControlSubTask(CPed* pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    if (!pPed->m_nPedFlags.bInVehicle && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT &&
        m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT && m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL &&
        m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_DIE)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
    if (!m_bSensibleLeaveCar && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    return m_pSubTask;
}

void CTaskComplexLeaveCar::PrepareVehicleForPedExit(CPed* pPed)
{
    const uint8 nDoorFlags = CCarEnterExit::ComputeDoorFlag(*m_pTargetVehicle, m_iTargetDoor, true);
    m_nDoorFlagsSet = nDoorFlags;
    m_pTargetVehicle->SetGettingOutFlags(nDoorFlags);
    if (pPed == m_pTargetVehicle->pDriver)
        m_pTargetVehicle->SetStatus(STATUS_PLAYER_DISABLED);
}

void CTaskComplexLeaveCar::PreparePedForVehicleExit(CPed* pPed)
{
    pPed->SetPedState(PED_NONE);
}

// 0: no door picked yet
void CTaskComplexLeaveCar::ComputeTargetDoor(CPed* pPed)
{
    if (m_iTargetDoor == 0)
        m_iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetVehicle, *pPed);
}

void CTaskComplexLeaveCar::CreateTaskUtilityLineUpPedWithCar(CPed* pPed)
{
    const CVector vInitialBlendVector(0.0f, 0.0f, 0.0f);
    const int iBlendTime = 0;
    m_pTaskUtilityLineUpPedWithCar = new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iTargetDoor);
}

CTaskComplexLeaveBoat::CTaskComplexLeaveBoat(CVehicle* pTargetVehicle, const int iDelayTime) : CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iDelayTime(iDelayTime)
{
    if (m_pTargetVehicle)
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexLeaveBoat::~CTaskComplexLeaveBoat()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTask* CTaskComplexLeaveBoat::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexLeaveBoat::CreateFirstSubTask(CPed* pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT);
}

CTask* CTaskComplexLeaveBoat::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexLeaveBoat::CreateSubTask(const int iSubTaskType) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            pSubTask = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, 0, true);
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexLeaveCarAndDie::CreateFirstSubTask(CPed* pPed)
{
    pPed->m_nPedState = PED_DIE;
    return CTaskComplexLeaveCar::CreateFirstSubTask(pPed);
}

CTaskSimpleCarDrive::CTaskSimpleCarDrive(CVehicle* pTargetVehicle, CTaskUtilityLineUpPedWithCar* pUtility, const bool bDriveAnyCar) :
    CTaskSimple(), m_pTargetVehicle(pTargetVehicle), m_pAnimCloseDoor(NULL), m_pUtility(NULL), m_bSetGettingInFlag(false), m_bDriveAnyCar(bDriveAnyCar), m_bFirstTime(true),
    m_bAddedPassengerAnim(false), m_nUpsideDownCounter(0)
{
    if (m_pTargetVehicle)
    {
        REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    }

    if (pUtility)
    {
        m_pUtility = new CTaskUtilityLineUpPedWithCar(CVector(0.0f, 0.0f, 0.0f), 0, pUtility->GetZFlag(), pUtility->GetTargetDoor());
    }

    m_isHeadBopActive = false;
    m_isArmBopActive = false;
    m_bopStartTime = -1;
}

CTaskSimpleCarDrive::~CTaskSimpleCarDrive()
{
    if (m_pTargetVehicle)
    {
        m_pTargetVehicle->CleanUpOldReference((CEntity**)&m_pTargetVehicle);
    }

    if (m_pUtility)
    {
        delete m_pUtility;
        m_pUtility = NULL;
    }

    if (m_bSetGettingInFlag)
    {
        m_pAnimCloseDoor->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        if (m_pTargetVehicle)
        {
            m_pTargetVehicle->ClearGettingOutFlags(1);
        }
    }
}

void CTaskSimpleCarDrive::AbortIK(CPed* pPed)
{
    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed);
}

bool CTaskSimpleCarDrive::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
            CTaskSimpleCarSetPedOut task(m_pTargetVehicle, iTargetDoor, false);
            if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && pEvent)
                task.SetIsFallingOutOfCar();
            task.ProcessPed(pPed);
        }
        AbortIK(pPed);
        return true;
    }
    m_bFirstTime = true;
    return !m_bSetGettingInFlag;
}

AnimationId aTestAnimList[CAR_DRIVE_NUM_TEST_ANIMS] = {
    ANIM_VEH_GETIN_FRONT_LHS,
    ANIM_VEH_GETIN_FRONT_RHS,
    ANIM_VEH_GETIN_REAR_LHS,
    ANIM_VEH_GETIN_REAR_RHS,
    ANIM_VEH_GETIN_WINDOW,
    ANIM_VEH_CLOSE_INSIDE_FRONT_LHS,
    ANIM_VEH_CLOSE_INSIDE_FRONT_RHS,
    ANIM_VEH_CLOSE_INSIDE_REAR_LHS,
    ANIM_VEH_CLOSE_INSIDE_REAR_RHS,
    ANIM_VEH_SHUFFLE_LHS,
    ANIM_VEH_SHUFFLE_RHS,
    ANIM_VEH_CLOSE_DOOR_ROLLING,
};

bool CTaskSimpleCarDrive::ProcessPed(CPed* pPed)
{
    bool playRadioAnim = AudioEngine.HasRadioRetuneJustStarted();

    if (m_bDriveAnyCar && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle != m_pTargetVehicle)
    {
        if (m_pTargetVehicle)
            CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
        m_pTargetVehicle = pPed->m_pMyVehicle;
        if (m_pTargetVehicle)
            REGISTER_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    }

    if (!m_pTargetVehicle || !pPed->m_nPedFlags.bInVehicle)
    {
        pPed->m_nPedFlags.bInVehicle = false;
        AbortIK(pPed);
        return true;
    }

    if (CUpsideDownCarCheck().IsCarUpsideDown(m_pTargetVehicle))
    {
        m_nUpsideDownCounter += CTimer::GetTimeElapsedInMilliseconds();
        if (m_nUpsideDownCounter > CAR_DRIVE_UPSIDE_DOWN_TIME)
        {
            CEventCarUpsideDown event(m_pTargetVehicle);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    else
        m_nUpsideDownCounter = 0;

    // 531: the tractor
    if (m_pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE ||
        m_pTargetVehicle->GetModelIndex() == MODEL_TRACTOR)
    {
        pPed->m_nPedFlags.bTestForShotInVehicle = true;
    }

    if (m_pTargetVehicle->pDriver == pPed)
    {
        CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();

        // 570: the Streak's carriage
        if (pPed->m_pMyVehicle->GetModelIndex() != MODEL_STREAKC && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN &&
            !((CTrain*)pPed->m_pMyVehicle)->Door[FRONT_LEFT_DOOR].IsClosed())
        {
            if (!pPad || (pPad->GetAccelerate() == 0.0f && pPad->GetSteeringLeftRight() == 0.0f && pPad->GetBrake() == 0.0f))
            {
                const int animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
                pPed->m_pMyVehicle->ProcessOpenDoor(pPed, CAR_DOOR_LF, animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING, 1.0f);
            }
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pPed->m_pMyVehicle)->Damage.GetDoorStatus(FRONT_LEFT_DOOR) == DT_DOOR_SWINGING_FREE)
        {
            if (!pPed->m_pMyVehicle->IsDoorMissing(FRONT_LEFT_DOOR))
            {
                CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_VEH_CLOSE_DOOR_ROLLING);
                if (!(pPed->m_pMyVehicle->m_nGettingOutFlags & CAR_DOOR_FLAG_LF) && !(pPed->m_pMyVehicle->m_nGettingInFlags & CAR_DOOR_FLAG_LF) && !pAnim)
                {
                    if (!pPad || (pPad->GetAccelerate() == 0.0f && pPad->GetSteeringLeftRight() == 0.0f && pPad->GetBrake() == 0.0f))
                    {
                        pPed->m_pMyVehicle->SetGettingOutFlags(1); // 1: CAR_DOOR_LF's bit
                        m_bSetGettingInFlag = true;
                        StartAnimDoorCloseRolling(pPed);
                        return false;
                    }
                }
                if (pAnim)
                {
                    const int animGroup = CVehicleAnimGroupData::GetAnimGroup(m_pTargetVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                    pPed->m_pMyVehicle->ProcessOpenDoor(pPed, CAR_DOOR_LF, animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING, pAnim->GetCurrentTime());
                }
            }
        }
        else
        {
            m_pTargetVehicle->ProcessDrivingAnims(pPed, playRadioAnim);
        }
    }
    else if (m_pTargetVehicle->pDriver == pPed)
    {
        m_pTargetVehicle->ProcessDrivingAnims(pPed, playRadioAnim);
    }
    else if (m_pTargetVehicle->IsPassenger(pPed))
    {
        if (!m_bFirstTime && !m_bAddedPassengerAnim)
        {
            if (m_pTargetVehicle->GetRideAnimData())
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pTargetVehicle->GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE_P, 8.0f);
            m_bAddedPassengerAnim = true;
        }
    }

    CEntity* pHoldingEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldingEntity && pHoldingEntity->m_nModelIndex == MODEL_CJ_CIGGY && !g_ikChainMan.IsLooking(pPed) && CGeneral::GetRandomNumberInRange(0, CAR_DRIVE_SMOKE_ODDS) == 15)
    {
        CTaskSimpleHoldEntity* pTask = (CTaskSimpleHoldEntity*)pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_HOLD_ENTITY);
        if (pTask)
        {
            if (m_pTargetVehicle->IsPassenger(pPed))
                pTask->PlayAnim(ANIM_STD_CAR_SMOKING_PASS, ANIM_STD_PED);
            else
                pTask->PlayAnim(ANIM_STD_CAR_SMOKING, ANIM_STD_PED);
        }
    }

    CAnimBlendAssociation* pAnimSmoke = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_SMOKING);
    if (pAnimSmoke)
    {
        AbortIK(pPed);
        if (IsBopping())
            StopBopping();
    }
    return false;
}

bool CTaskSimpleCarDrive::SetPedPosition(CPed* pPed)
{
    if (m_bFirstTime)
    {
        CTaskSimpleCarDrive* pDefault = (CTaskSimpleCarDrive*)pPed->GetPedIntelligence()->FindTaskDefaultByType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE);
        if (pDefault && pDefault != this)
        {
            if (pDefault->m_pUtility)
            {
                m_pUtility = pDefault->m_pUtility;
                pDefault->m_pUtility = NULL;
            }
        }
        m_bFirstTime = false;
    }

    if (m_pUtility)
    {
        CAnimBlendAssociation* pAnim = NULL;
        for (int i = 0; i < CAR_DRIVE_NUM_TEST_ANIMS; i++)
        {
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, aTestAnimList[i]);
            if (pAnim)
                break;
        }
        m_pUtility->ProcessPed(pPed, m_pTargetVehicle, pAnim);
        delete m_pUtility;
        m_pUtility = NULL;
    }
    else if (m_pTargetVehicle && pPed->m_pMyVehicle == m_pTargetVehicle && pPed->m_nPedFlags.bInVehicle)
    {
        pPed->SetPedPositionInCar();
    }
    return true;
}

void CTaskSimpleCarDrive::FinishAnimCloseDoorRollingCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleCarDrive* pTask = (CTaskSimpleCarDrive*)pData;
    pTask->m_pAnimCloseDoor = NULL;
    pTask->m_bSetGettingInFlag = false;
    if (pTask->m_pTargetVehicle)
    {
        pTask->m_pTargetVehicle->ClearGettingOutFlags(1);
        if (pTask->m_pTargetVehicle->pDriver)
        {
            const int animGroup = CVehicleAnimGroupData::GetAnimGroup(pTask->m_pTargetVehicle->pHandling->AnimGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
            pTask->m_pTargetVehicle->ProcessOpenDoor(pTask->m_pTargetVehicle->pDriver, CAR_DOOR_LF, animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING, 1.0f);
        }
    }
}

void CTaskSimpleCarDrive::StartAnimDoorCloseRolling(const CPed* pPed)
{
    const int animGroup = CVehicleAnimGroupData::GetAnimGroup(pPed->m_pMyVehicle->pHandling->AnimGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
    m_pAnimCloseDoor = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, (AssocGroupId)animGroup, ANIM_VEH_CLOSE_DOOR_ROLLING);
    m_pAnimCloseDoor->SetFinishCallback(FinishAnimCloseDoorRollingCB, this);
}

bool CTaskSimpleCarDrive::IsBopping()
{
    return m_bopStartTime != -1;
}

void CTaskSimpleCarDrive::StopBopping()
{
    m_bopStartTime = -1;
}

// the toggle roll's chance per 30 fps frame, so bopping starts and stops as at 30 fps
static bool RollHeadBopToggle30()
{
    const float fChance30 = (999 - CAR_DRIVE_BOP_TOGGLE_ROLL) / 1000.0f;
    return CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 1.0f - CMaths::Pow(1.0f - fChance30, CTimer::GetTimeStepRatio30());
}

CTask* CTaskComplexLeaveAnyCar::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexLeaveAnyCar::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
    return new CTaskSimpleNone();
}

CTask* CTaskComplexLeaveAnyCar::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskComplexShuffleSeats::CTaskComplexShuffleSeats(CVehicle* pTargetVehicle) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_pTaskUtilityLineUpPedWithCar(NULL), m_bIsAborting(false)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexShuffleSeats::~CTaskComplexShuffleSeats()
{
    TIDYREF(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    delete m_pTaskUtilityLineUpPedWithCar;
}

bool CTaskComplexShuffleSeats::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask* CTaskComplexShuffleSeats::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            pSubTask = new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iStartDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            m_pTargetVehicle->RemovePassenger(pPed);
            pSubTask = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
            if (m_pTargetVehicle->pDriver == pPed)
                m_pTargetVehicle->RemoveDriver(true);
            else
                m_pTargetVehicle->RemovePassenger(pPed);
            pSubTask = new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iDestinationDoor, m_pTaskUtilityLineUpPedWithCar);
            break;
        case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
        {
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
            pSubTask = new CTaskSimpleCarSetPedOut(pPed->m_pMyVehicle, iTargetDoor, true);
            break;
        }
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            if (pPed && !pPed->m_nPedFlags.bInVehicle)
                pPed->SetUsesCollision(true);
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexShuffleSeats::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    if (m_bIsAborting)
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_NONE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
        }
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
                switch (m_iStartDoor)
                {
                    case CAR_DOOR_LF:
                        m_iDestinationDoor = CAR_DOOR_RF;
                        break;
                    case CAR_DOOR_RF:
                        m_iDestinationDoor = CAR_DOOR_LF;
                        break;
                    case CAR_DOOR_LR:
                        m_iDestinationDoor = CAR_DOOR_RR;
                        break;
                    case CAR_DOOR_RR:
                        m_iDestinationDoor = CAR_DOOR_LR;
                        break;
                }
                if (m_iDestinationDoor == CAR_DOOR_LF)
                {
                    if (m_pTargetVehicle->pDriver == NULL)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                else
                {
                    if (CCarEnterExit::ComputePassengerFromCarDoor(*m_pTargetVehicle, m_iDestinationDoor) == NULL)
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER, pPed);
                    else
                        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                }
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
            case CTaskTypes::TASK_NONE:
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
                break;
        }
    }
    return pNextSubTask;
}

CTask* CTaskComplexShuffleSeats::CreateFirstSubTask(CPed* pPed)
{
    if (m_pTargetVehicle && CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) && CCarEnterExit::IsPedHealthy(*pPed))
    {
        CreateTaskUtilityLineUpPedWithCar(pPed);
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE, pPed);
    }
    return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
}

CTask* CTaskComplexShuffleSeats::ControlSubTask(CPed* pPed)
{
    CTask* pReturnSubTask = m_pSubTask;
    m_pSubTask->GetTaskType();
    if (!m_pTargetVehicle || !CCarEnterExit::IsVehicleHealthy(*m_pTargetVehicle) || !CCarEnterExit::IsPedHealthy(*pPed))
    {
        m_bIsAborting = true;
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    return pReturnSubTask;
}

void CTaskComplexShuffleSeats::CreateTaskUtilityLineUpPedWithCar(CPed* pPed)
{
    CVector vInitialBlendVector;
    if (m_pTargetVehicle->pDriver == pPed)
        m_iStartDoor = CAR_DOOR_LF;
    else if (m_pTargetVehicle->pPassengers[0] == pPed)
        m_iStartDoor = CAR_DOOR_RF;
    else if (m_pTargetVehicle->pPassengers[1] == pPed)
        m_iStartDoor = CAR_DOOR_LR;
    else
        m_iStartDoor = CAR_DOOR_RR;
    vInitialBlendVector.FromSubtract(CCarEnterExit::GetPositionToOpenCarDoor(*m_pTargetVehicle, m_iStartDoor), pPed->GetPosition());
    const int iBlendTime = 600;
    m_pTaskUtilityLineUpPedWithCar = new CTaskUtilityLineUpPedWithCar(vInitialBlendVector, iBlendTime, 0, m_iStartDoor);
}
