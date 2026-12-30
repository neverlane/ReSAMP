#include "TaskCarUtils.h"

#include "../../Animation/AnimBlendSequence.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Collision/ColLine.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/Collision.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Vehicles/VehicleAnimGroupData.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Events/Events.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../PedPlacement.h"
#include "../PlayerPed.h"
#include "Task.h"
#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "TaskTypes.h"

const float CCarEnterExit::ms_fMaxSpeed_PlayerCanDragPedOut = 0.2f;
CVector CCarEnterExit::ms_vecPedGetUpAnimOffset;
CVector CCarEnterExit::ms_vecPedQuickDraggedOutCarAnimOffset;
bool CCarEnterExit::ms_bPedOffsetsCalculated;
CVector CCarEnterExit::ms_vecPedBedLAnimOffset;
CVector CCarEnterExit::ms_vecPedBedRAnimOffset;
CVector CCarEnterExit::ms_vecPedDeskAnimOffset;
CVector CCarEnterExit::ms_vecPedChairAnimOffset;

// The door flags are CVehicle's m_nGettingInFlags/m_nGettingOutFlags bits, one per door: LF 1, LR 2, RF 4, RR 8. With
// bSettingFlags, a bike's or tandem-seated vehicle's seat takes both its sides' bits (front 5, rear 10).
int CCarEnterExit::ComputeDoorFlag(const CVehicle& vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
            case CAR_DOOR_RF:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
            case CAR_DOOR_RR:
                iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
                break;
            case CAR_DOOR_LF:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
            case CAR_DOOR_LR:
                iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
                break;
            case CAR_WINDSCREEN:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
        }
    }
    else
    {
        switch (iDoor)
        {
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                iDoorFlag = CAR_DOOR_FLAG_LF;
                break;
            case CAR_DOOR_LR:
                iDoorFlag = CAR_DOOR_FLAG_LR;
                break;
            case CAR_DOOR_RF:
                iDoorFlag = CAR_DOOR_FLAG_RF;
                break;
            case CAR_DOOR_RR:
                iDoorFlag = CAR_DOOR_FLAG_RR;
                break;
        }
    }
    return iDoorFlag;
}

int CCarEnterExit::ComputeOppositeDoorFlag(const CVehicle& vehicle, const int iDoor, const bool bSettingFlags)
{
    int iDoorFlag = 0;
    if (bSettingFlags && (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
            case CAR_DOOR_RF:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
            case CAR_DOOR_RR:
                iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
                break;
            case CAR_DOOR_LF:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
            case CAR_DOOR_LR:
                iDoorFlag = CAR_DOOR_FLAG_REAR_SEAT;
                break;
            case CAR_WINDSCREEN:
                iDoorFlag = CAR_DOOR_FLAG_FRONT_SEAT;
                break;
        }
    }
    else
    {
        switch (iDoor)
        {
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                iDoorFlag = CAR_DOOR_FLAG_RF;
                break;
            case CAR_DOOR_LR:
                iDoorFlag = CAR_DOOR_FLAG_RR;
                break;
            case CAR_DOOR_RF:
                iDoorFlag = CAR_DOOR_FLAG_LF;
                break;
            case CAR_DOOR_RR:
                iDoorFlag = CAR_DOOR_FLAG_LR;
                break;
        }
    }
    return iDoorFlag;
}

bool CCarEnterExit::IsRoomForPedToLeaveCar(const CVehicle& vehicle, const int iDoor, CVector* pvecCarJackOffset)
{
    CVector vecLocalSeatPosition, Seat, ExitPoint, ExtendedExitPoint, AnimExitPoint, vecAnimPos, Diff;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    CColPoint TestColPoint;
    CEntity* TestEntity = NULL;
    TestColPoint.SetPosition(0.0f, 0.0f, 0.0f);
    float Length, ZCeiling, ZFloor;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
        else
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

        if (iDoor == CAR_DOOR_LF || iDoor == CAR_DOOR_LR)
            vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
    }
    else
    {
        switch (iDoor)
        {
            case CAR_DOOR_LF:
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
                vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
                break;
            case CAR_DOOR_RF:
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
                break;
            case CAR_DOOR_LR:
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
                vecLocalSeatPosition.x = -vecLocalSeatPosition.x;
                break;
            case CAR_DOOR_RR:
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
                break;
            default:
                return false;
        }
    }

    Seat = vehicle.GetMatrix() * vecLocalSeatPosition;
    ExitPoint = GetPositionToOpenCarDoor(vehicle, iDoor);

    if (pvecCarJackOffset)
    {
        vecAnimPos = *pvecCarJackOffset;
        if (iDoor == CAR_DOOR_RF || iDoor == CAR_DOOR_RR)
            vecAnimPos.x = -vecAnimPos.x;
        AnimExitPoint = Multiply3x3(vehicle.GetMatrix(), vecAnimPos);
        ExitPoint += AnimExitPoint;
    }

    if (vehicle.GetMatrix().GetUp().z < 0.0f)
    {
        Seat.z += 0.5f;
        ExitPoint.z += 0.5f;
    }

    Diff = ExitPoint - Seat;
    Diff.z = 0.0f;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ExitPoint.z += CAR_EXIT_BIKE_RAISE;
        ExtendedExitPoint = ExitPoint;
        ExitPoint.z += CAR_EXIT_TEST_RADIUS;
    }
    else
    {
        Length = Diff.Magnitude();
        ExtendedExitPoint = Seat + Diff * ((Length + CAR_EXIT_TEST_RADIUS) / Length);
        ExtendedExitPoint.z = ExitPoint.z;
    }

    if (!CWorld::GetIsLineOfSightClear(Seat, ExtendedExitPoint, true, false, false, true, false, false, false))
        return false;

    bool bTestBuildings = true;
    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        bTestBuildings = false;
    CEntity* pHitEntity = CWorld::TestSphereAgainstWorld(ExitPoint, CAR_EXIT_TEST_RADIUS, (CEntity*)&vehicle, bTestBuildings, true, false, true, false, false);
    if (pHitEntity && !(pHitEntity->GetModelIndex() == MODEL_TUGSTAIR && vehicle.GetModelIndex() == MODEL_AT400))
    {
        if (pHitEntity != vehicle.m_pAttachToEntity)
            return false;
    }

    bool bHit = CWorld::ProcessVerticalLine(ExitPoint, CAR_EXIT_TEST_HEIGHT, TestColPoint, TestEntity, true, false, false, true, false, false, NULL);
    ZCeiling = TestColPoint.GetPosition().z;
    if (bHit && ZCeiling > ExitPoint.z && ExitPoint.z + CAR_EXIT_MIN_HEADROOM > ZCeiling)
        return false;

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT || vehicle.GetModelIndex() == MODEL_SKIMMER || vehicle.GetModelIndex() == MODEL_VORTEX ||
        vehicle.GetModelIndex() == MODEL_SEASPAR || vehicle.GetModelIndex() == MODEL_LEVIATHN)
    {
        ZFloor = ZCeiling - 1.0f;
    }
    else
    {
        bHit = CWorld::ProcessVerticalLine(ExitPoint, -CAR_EXIT_TEST_HEIGHT, TestColPoint, TestEntity, true, false, false, true, false, false, NULL);
        ZFloor = TestColPoint.GetPosition().z;
        if (!bHit)
            return false;
    }

    if (ZCeiling != 0.0f && ZCeiling < ZFloor)
        return false;
    else
        return true;
}

CVector CCarEnterExit::GetPositionToOpenCarDoor(const CVehicle& vehicle, const int iDoor)
{
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    float fWideVehicleXBlendOffset = 0.0f;
    CVehicle* pVehicle = (CVehicle*)&vehicle;

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(vehicle.GetModelIndex());

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        if (iDoor == CAR_WINDSCREEN)
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW);
            vecAnimationOffset.x = -vecAnimationOffset.x;
            vecAnimationOffset.z = -vecAnimationOffset.z;
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecPositionToRunAnim = vecAnimationOffset + vecLocalSeatPosition;
            vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
        }
        else
        {
            vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(vehicle.pHandling->AnimGroup, CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR);
            if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            else
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();

            if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_RF)
                    vecAnimationOffset.x *= -1.0f;
                ((CBike*)pVehicle)->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
            }
            else
            {
                fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;
                if (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_RF)
                {
                    vecAnimationOffset.x *= -1.0f;
                    vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
                }
                else
                    vecLocalSeatPosition.x -= fWideVehicleXBlendOffset;

                vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
                vecPositionToRunAnim = vehicle.GetMatrix() * vecPositionToRunAnim;
            }
        }
    }
    else
    {
        // silentpatch: the handling's group counts from ANIM_VEH_STD, so the van's (101) never matched and its rear doors
        // took the side offset
        if (vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_VAN && (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR))
            fWideVehicleXBlendOffset = 0.0f;
        else
            fWideVehicleXBlendOffset = vehicle.pHandling->fSeatOffsetDist;

        int iOffsetType;
        if (iDoor == CAR_DOOR_LF || iDoor == CAR_DOOR_RF)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        else if (iDoor == CAR_DOOR_LR || iDoor == CAR_DOOR_RR)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
        else if (iDoor == CAR_WINDSCREEN)
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
        else            // no door, as for a passenger past the back seats: the offset is dropped below
            iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(vehicle.pHandling->AnimGroup, iOffsetType);

        switch (iDoor)
        {
            case CAR_DOOR_LF:
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
                vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
                break;
            case CAR_DOOR_RF:
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
                vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
                vecAnimationOffset.x = -vecAnimationOffset.x;
                break;
            case CAR_DOOR_LR:
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
                vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
                break;
            case CAR_DOOR_RR:
                vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
                vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
                vecAnimationOffset.x = -vecAnimationOffset.x;
                break;
            default:
                vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
                vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
                break;
        }

        vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;

        if (vehicle.GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK || (vehicle.pHandling->mFlags & MF_IS_BIG && vehicle.GetVehicleType() != VEHICLE_TYPE_PLANE))
            vecPositionToRunAnim.z = OPEN_CAR_DOOR_BIG_VEHICLE_HEIGHT - vehicle.GetHeightAboveRoad();

        vecPositionToRunAnim = Multiply3x3(vehicle.GetMatrix(), vecPositionToRunAnim);
        vecPositionOfCar = vehicle.GetPosition();
        vecPositionToRunAnim += vecPositionOfCar;

        vecLocalSeatPosition = Multiply3x3(vehicle.GetMatrix(), vecLocalSeatPosition);
        vecPositionOfCar = vehicle.GetPosition();
        vecLocalSeatPosition += vecPositionOfCar;
    }

    return vecPositionToRunAnim;
}

bool CCarEnterExit::IsCarDoorInUse(const CVehicle& vehicle, const int iDoor, const int iDoorOpposite)
{
    bool b1 = false;
    if (iDoor)
    {
        int iDoorFlag1 = 0;
        switch (iDoor)
        {
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                iDoorFlag1 = CAR_DOOR_FLAG_LF;
                break;
            case CAR_DOOR_LR:
                iDoorFlag1 = CAR_DOOR_FLAG_LR;
                break;
            case CAR_DOOR_RF:
                iDoorFlag1 = CAR_DOOR_FLAG_RF;
                break;
            case CAR_DOOR_RR:
                iDoorFlag1 = CAR_DOOR_FLAG_RR;
                break;
        }
        b1 = (vehicle.m_nGettingInFlags & iDoorFlag1) || (vehicle.m_nGettingOutFlags & iDoorFlag1);
    }

    bool b2 = false;
    if (iDoorOpposite)
    {
        int iDoorFlag2 = 0;
        switch (iDoorOpposite)
        {
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                iDoorFlag2 = CAR_DOOR_FLAG_LF;
                break;
            case CAR_DOOR_LR:
                iDoorFlag2 = CAR_DOOR_FLAG_LR;
                break;
            case CAR_DOOR_RF:
                iDoorFlag2 = CAR_DOOR_FLAG_RF;
                break;
            case CAR_DOOR_RR:
                iDoorFlag2 = CAR_DOOR_FLAG_RR;
                break;
        }
        b2 = (vehicle.m_nGettingInFlags & iDoorFlag2) || (vehicle.m_nGettingOutFlags & iDoorFlag2);
    }

    return b1 || b2;
}

bool CCarEnterExit::IsCarDoorReady(const CVehicle& vehicle, const int iDoor)
{
    return vehicle.IsDoorReady(iDoor) || vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToOpen(const CVehicle& vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor);
}

bool CCarEnterExit::CarHasDoorToClose(const CVehicle& vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::CarHasOpenableDoor(const CVehicle& vehicle, const int iDoor, const CPed& ped)
{
    return vehicle.CanPedOpenLocks(&ped);
}

bool CCarEnterExit::CarHasPartiallyOpenDoor(const CVehicle& vehicle, const int iDoor)
{
    return !vehicle.IsDoorMissing(iDoor) && !vehicle.IsDoorFullyOpen(iDoor) && !vehicle.IsDoorClosed(iDoor);
}

bool CCarEnterExit::IsVehicleHealthy(const CVehicle& vehicle)
{
    int i1 = vehicle.GetStatus();
    int i2 = STATUS_WRECKED;
    return i1 != i2;
}

bool CCarEnterExit::IsPedHealthy(const CPed& ped)
{
    return ped.m_nHealth > 0.0f;
}

bool CCarEnterExit::IsCarSlowJackRequired(const CVehicle& vehicle, const int iDoor, const CPed& ped)
{
    bool b = false;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iDoor)
        {
            case CAR_DOOR_RF:
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                if (vehicle.pDriver)
                {
                    b = true;
                }
                break;
            case CAR_DOOR_RR:
            case CAR_DOOR_LR:
                if (vehicle.pPassengers[0])
                {
                    b = true;
                }
                break;
        }
    }
    else if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD || ANIM_VEH_BUS == vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
    {
        switch (iDoor)
        {
            case CAR_DOOR_RF:
                b = false;
                break;
            case CAR_DOOR_LF:
                if (vehicle.pDriver)
                {
                    b = true;
                }
                break;
        }
    }
    else
    {
        switch (iDoor)
        {
            case CAR_DOOR_LF:
                if (vehicle.pDriver)
                {
                    b = true;
                }
                break;
            case CAR_DOOR_RF:
                if (vehicle.pPassengers[0])
                {
                    b = true;
                }
                break;
            case CAR_DOOR_LR:
                if (vehicle.pPassengers[1])
                {
                    b = true;
                }
                break;
            case CAR_DOOR_RR:
                if (vehicle.pPassengers[2])
                {
                    b = true;
                }
                break;
        }
    }
    return b;
}

CPed* CCarEnterExit::ComputeSlowJackedPed(const CVehicle& vehicle, const int iTargetDoor)
{
    CPed* pPed = NULL;
    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
    {
        switch (iTargetDoor)
        {
            case CAR_DOOR_RF:
            case CAR_DOOR_LF:
            case CAR_WINDSCREEN:
                pPed = vehicle.pDriver;
                break;
            case CAR_DOOR_RR:
            case CAR_DOOR_LR:
                pPed = vehicle.pPassengers[0];
                break;
        }
    }
    else
    {
        switch (iTargetDoor)
        {
            case CAR_DOOR_LF:
                pPed = vehicle.pDriver;
                break;
            case CAR_DOOR_RF:
                pPed = vehicle.pPassengers[0];
                break;
            case CAR_DOOR_LR:
                pPed = vehicle.pPassengers[1];
                break;
            case CAR_DOOR_RR:
                pPed = vehicle.pPassengers[2];
                break;
        }
    }
    return pPed;
}

int CCarEnterExit::ComputeTargetDoorToExit(const CVehicle& vehicle, const CPed& ped)
{
    int iTargetDoor = -1;

    if (vehicle.pDriver == &ped)
        iTargetDoor = CAR_DOOR_LF;
    else if (vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH || vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
        iTargetDoor = CAR_DOOR_RF;
    else if (vehicle.pPassengers[0] == &ped)
    {
        if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
            iTargetDoor = CAR_DOOR_LR;
        else
            iTargetDoor = CAR_DOOR_RF;
    }
    else if (vehicle.pPassengers[1] == &ped)
        iTargetDoor = CAR_DOOR_LR;
    else if (vehicle.pPassengers[2] == &ped)
        iTargetDoor = CAR_DOOR_RR;
    return iTargetDoor;
}

int CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(const CVehicle& vehicle, const int iSeat)
{
    int iTargetDoor = -1;

    if (vehicle.m_nVehicleFlags.bIsBus)
        iTargetDoor = CAR_DOOR_RF;
    else
    {
        switch (iSeat)
        {
            case 0:
                if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
                    iTargetDoor = CAR_DOOR_LR;
                else
                    iTargetDoor = CAR_DOOR_RF;
                break;
            case 1:
                iTargetDoor = CAR_DOOR_LR;
                break;
            case 2:
                iTargetDoor = CAR_DOOR_RR;
                break;
        }
    }
    return iTargetDoor;
}

int CCarEnterExit::ComputePassengerIndexFromCarDoor(const CVehicle& vehicle, const int iDoor)
{
    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        switch (iDoor)
        {
            case CAR_DOOR_RR:
            case CAR_DOOR_LR:
                return 0;
        }
    }
    else
    {
        switch (iDoor)
        {
            case CAR_DOOR_RF:
                return 0;
            case CAR_DOOR_RR:
                return 2;
            case CAR_DOOR_LR:
                return 1;
        }
    }
    return -1;
}

bool CCarEnterExit::IsPlayerToQuitCarEnter(const CPed& ped, const CVehicle& vehicle, const int iEnterCarStartTime, CTask* pSubTask)
{
    CPad* pPad = ((CPlayerPed*)&ped)->GetPadFromPlayer();
    if (!pPad)
        return false;
    float fTaskHeading = ped.GetCurrentHeading();
    bool bResult = false;
    bool bAtTheCar = false;

    if (pSubTask)
    {
        switch (pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE:
            case CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP:
            case CTaskTypes::TASK_SIMPLE_CAR_QUICK_DRAG_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT:
                bAtTheCar = true;
            case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            case CTaskTypes::TASK_SIMPLE_CAR_ALIGN:
            case CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE:
            case CTaskTypes::TASK_SIMPLE_CAR_GET_IN:
            case CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE:
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER:
            case CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT:
            case CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR:
                if (DotProduct(ped.GetPosition() - vehicle.GetPosition(), vehicle.m_pMat->GetRight()) > 0.0f)
                    fTaskHeading = (PI / 2.0f) + vehicle.GetHeading();
                else
                    fTaskHeading = -(PI / 2.0f) + vehicle.GetHeading();

                if (vehicle.GetMatrix().GetUp().z < 0.0f)
                {
                    fTaskHeading += PI;
                    if (fTaskHeading > PI)
                        fTaskHeading -= (2.0f * PI);
                }
                if (fTaskHeading > PI)
                    fTaskHeading -= (2.0f * PI);
                else if (fTaskHeading < -PI)
                    fTaskHeading += (2.0f * PI);
                break;
        }
    }

    if (vehicle.m_pFire)
        bResult = true;
    else if (pPad->DisablePlayerControls)
    {
    }
    else if (bAtTheCar && pPad->MeleeAttackJustDown())
        bResult = true;
    else if (bAtTheCar || (float)(CTimer::GetTimeInMilliseconds() - iEnterCarStartTime) > ms_fPlayerMinQuitTime)
    {
        CVector2D vecStick(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
        float fInputDirn = CMaths::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vecStick.x, vecStick.y) - ped.GetAim().fOrientation;
        float fInputMag = vecStick.Magnitude() * (1.0f / PAD_STICK_RANGE);
        if (fInputDirn > fTaskHeading + PI)
            fInputDirn -= (2.0f * PI);
        else if (fInputDirn < fTaskHeading - PI)
            fInputDirn += (2.0f * PI);
        if (fInputMag > QUIT_CAR_ENTER_MIN_STICK && CMaths::Abs(fInputDirn - fTaskHeading) > (PI / 4.0f))
            bResult = true;
    }
    return bResult;
}

bool CCarEnterExit::IsPathToDoorBlockedByVehicleCollisionModel(const CPed& ped, CVehicle& vehicle, const CVector& door_pos)
{
    if (vehicle.GetModelIndex() == MODEL_AT400)
        return false;

    CColModel& cm = vehicle.GetColModel();
    CCollisionData* pColData = cm.GetCollisionData();
    CMatrix& mat = vehicle.GetMatrix();
    CMatrix objspace_mat;
    Invert(mat, objspace_mat);
    CVector objspace_pedpos;
    objspace_pedpos.FromMultiply(objspace_mat, ped.GetPosition());
    CVector objspace_doorpos;
    objspace_doorpos.FromMultiply(objspace_mat, door_pos);

    CColSphere csphere;
    CColLine line;
    int i;

    line.m_vecStart = objspace_pedpos;
    line.m_vecEnd = objspace_doorpos;
    line.m_vecEnd.z = line.m_vecStart.z;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        csphere.m_vecCentre = pColData->m_pSphereArray[i].m_vecCentre;
        csphere.m_vecCentre.z = line.m_vecStart.z;
        csphere.m_fRadius = pColData->m_pSphereArray[i].m_fRadius;
        bool isects = CCollision::TestLineSphere(line, csphere);
        if (isects)
            break;
    }

    if (i != pColData->m_nNoOfSpheres)
        return true;
    return false;
}

void CCarEnterExit::RemoveCarSitAnim(const CPed& ped)
{
    CAnimBlendAssociation* pAnim;
    pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)ped.m_pRwObject, ABA_FLAG_USER5);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_USER5);
    }

    CAnimManager::BlendAnimation((rw::Clump*)ped.m_pRwObject, ped.m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
}

void CCarEnterExit::RemoveGetInAnims(const CPed& ped)
{
    CAnimBlendAssociation* pAnim;
    pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)ped.m_pRwObject, ABA_FLAG_ISPARTIAL);
    while (pAnim)
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        pAnim->SetBlendDelta(-1000.0f);
        pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_ISPARTIAL);
    }
}

void CCarEnterExit::AddInCarAnim(const CVehicle& Vehicle, CPed* pPed, bool bDriver)
{
    if (bDriver)
    {
        if (((CVehicle&)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ((CVehicle&)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE, 1000.0f);
        }
        else if (Vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        {
            if (Vehicle.pHandling->mFlags & MF_SIT_IN_BOAT)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT, 1000.0f);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_BOAT_DRIVE, 1000.0f);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_LO, 1000.0f);
        else
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT, 1000.0f);
    }
    else
    {
        if (((CVehicle&)Vehicle).GetRideAnimData())
        {
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ((CVehicle&)Vehicle).GetRideAnimData()->m_animGroup, ANIM_BIKE_RIDE, 1000.0f);
        }
        else if (Vehicle.m_nVehicleFlags.bLowVehicle)
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P_LO, 1000.0f);
        else
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_SIT_P, 1000.0f);
    }
    pPed->StopNonPartialAnims();
}

void CCarEnterExit::SetAnimOffsetForEnterOrExitVehicle()
{
    if (ms_bPedOffsetsCalculated)
        return;

    int32 intHouseIndex = CAnimManager::GetAnimationBlockIndex("int_house");
    int32 intOfficeIndex = CAnimManager::GetAnimationBlockIndex("int_office");
    CStreaming::RequestAnimations(intOfficeIndex, STRFLAG_FORCE_LOAD);
    CStreaming::RequestAnimations(intHouseIndex, STRFLAG_FORCE_LOAD);
    CStreaming::LoadAllRequestedModels(false);
    CAnimManager::AddAnimBlockRef(intOfficeIndex);
    CAnimManager::AddAnimBlockRef(intHouseIndex);

    // each offset is how far the animation moves the ped: its last key frame's translation less its first's
    CAnimBlendStaticAssociation* pAnim = CAnimManager::GetAnimAssociation(ANIM_STD_PED, ANIM_STD_GET_UP);
    CAnimBlendHierarchy* pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    CAnimBlendSequence* pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimBlendKeyFrame* pKF;
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
        ms_vecPedGetUpAnimOffset = pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;

    ms_vecPedQuickDraggedOutCarAnimOffset = CVector(-1.841797f, -0.3261719f, -0.01269531f);

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_L);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedLAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedLAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_BEDRM_BED_IN_R);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedBedRAnimOffset = pKF->m_vecTranslation;
        ms_vecPedBedRAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_OFFICE_PED, ANIM_INT_OFFICE_DESK_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedDeskAnimOffset = pKF->m_vecTranslation;
        ms_vecPedDeskAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    pAnim = CAnimManager::GetAnimAssociation(ANIM_INT_HOUSE_PED, ANIM_INT_LOUNGE_CHAIR_IN);
    pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
    pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequences();
    CAnimManager::UncompressAnimation(pAnimBlendHierarchy);
    if (pAnimBlendSequence->GetNumKeyFrames() > 0)
    {
        pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
        ms_vecPedChairAnimOffset = pKF->m_vecTranslation;
        ms_vecPedChairAnimOffset -= pAnimBlendSequence->GetKeyFrame(0).m_vecTranslation;
    }

    CAnimManager::RemoveAnimBlockRef(intHouseIndex);
    CAnimManager::RemoveAnimBlockRef(intOfficeIndex);
    ms_bPedOffsetsCalculated = true;
}

CTaskUtilityLineUpPedWithCar::CTaskUtilityLineUpPedWithCar(const CVector& vInitialBlendVector, const int iBlendTime, const int nZflag, const int iTargetDoor) :
    m_vInitialBlendVector(vInitialBlendVector), m_fGroundZCoord(LINE_UP_NO_GROUND_Z), m_iBlendTime(CTimer::GetTimeInMilliseconds() + iBlendTime), m_nZFlag(nZflag),
    m_iTargetDoor(iTargetDoor)
{}

CTaskUtilityLineUpPedWithCar::~CTaskUtilityLineUpPedWithCar() {}

bool CTaskUtilityLineUpPedWithCar::ProcessPed(CPed* pPed, CVehicle* pVehicle, CAnimBlendAssociation* pAnim)
{
    CVector vecOffset;
    float fTotalTime;
    float fTimeleft, fBlendDelta, fTimeStep;
    float fXBlend, fZBlend;
    bool bIsUpsideDown = false;

    if (m_nZFlag == 0)
        pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));

    if (pVehicle->GetMatrix().GetUp().z <= -LINE_UP_UPSIDE_DOWN_UP_Z)
    {
        bIsUpsideDown = true;
    }

    if (bIsUpsideDown)
    {
        if (m_iTargetDoor == CAR_DOOR_RF || m_iTargetDoor == CAR_DOOR_RR)
            pPed->m_fDesiredHeading = pVehicle->GetHeading() - PI;
        else
            pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }
    else if (m_iTargetDoor == CAR_WINDSCREEN)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading() + PI;
    }
    else if (m_nZFlag != 2)
    {
        pPed->m_fDesiredHeading = pVehicle->GetHeading();
    }

    fXBlend = 0.0f;
    fZBlend = 0.0f;
    if (pAnim)
    {
        switch (pAnim->GetAnimId())
        {
            case ANIM_VEH_ALIGN_LHS:
            case ANIM_VEH_ALIGN_RHS:
            case ANIM_VEH_ALIGNHI_LHS:
            case ANIM_VEH_ALIGNHI_RHS:
            {
                fXBlend = 1.0f;
                float f = CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                float fMod = CMaths::Abs(f);
                if (fMod < LINE_UP_CRITICAL_TIME_Z_LIMIT)
                    fZBlend = 0.0f;
                else
                {
                    f -= LINE_UP_CRITICAL_TIME_Z_OFFSET;
                    fMod -= LINE_UP_CRITICAL_TIME_Z_OFFSET;
                    const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                    if (f > 0.0f)
                    {
                        if (t < fMod)
                            fZBlend = t / fMod;
                        else
                            fZBlend = 1.0f;
                    }
                    else
                    {
                        if (t < fMod)
                            fZBlend = 0.0f;
                        else
                            fZBlend = (t - fMod) / (1.0f - fMod);
                    }
                }
                if (pVehicle->GetModelIndex() == MODEL_AT400)
                    fZBlend = 1.0f;
                break;
            }
            case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
            case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
            {
                fXBlend = 1.0f;
                float f = CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                if (CMaths::Abs(f) < LINE_UP_CRITICAL_TIME_Z_LIMIT)
                    fZBlend = 0.0f;
                else
                    fZBlend = 1.0f;
                if (pVehicle->GetModelIndex() == MODEL_AT400)
                    fZBlend = 1.0f;
                break;
            }
            case ANIM_VEH_GETIN_FRONT_LHS:
            case ANIM_VEH_GETIN_FRONT_RHS:
            case ANIM_VEH_GETIN_REAR_LHS:
            case ANIM_VEH_GETIN_REAR_RHS:
            case ANIM_VEH_GETIN_WINDOW:
            {
                fXBlend = 1.0f - pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                const float f = CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                const float fMod = CMaths::Abs(f);
                if (fMod < LINE_UP_CRITICAL_TIME_Z_LIMIT)
                {
                    const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                    if (f > 0.0f)
                    {
                        if (t < fMod)
                            fZBlend = t / fMod;
                        else
                            fZBlend = 1.0f;
                    }
                    else
                    {
                        if (t < fMod)
                            fZBlend = 0.0f;
                        else
                            fZBlend = (t - fMod) / (1.0f - fMod);
                    }
                }
                else
                    fZBlend = 1.0f;
                if (pVehicle->GetModelIndex() == MODEL_AT400)
                    fZBlend = 1.0f;
                break;
            }
            case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
            case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
            case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
            case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
                fXBlend = 1.0f;
                fZBlend = 0.0f;
                break;
            case ANIM_VEH_PULLOUT_LHS:
            case ANIM_VEH_PULLOUT_RHS:
            case ANIM_VEH_PULLOUT_WINDOW:
                fXBlend = 1.0f;
                fZBlend = 0.0f;
                break;
            case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
                fXBlend = 1.0f;
                if (CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
                    fZBlend = 1.0f;
                else
                    fZBlend = 0.0f;
                break;
            case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
            case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
            case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
            case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
            case ANIM_VEH_SHUFFLE_LHS:
            case ANIM_VEH_SHUFFLE_RHS:
            case ANIM_VEH_CLOSE_DOOR_ROLLING:
                fXBlend = 0.0f;
                fZBlend = 1.0f;
                break;
            case ANIM_VEH_GETOUT_FRONT_LHS:
            case ANIM_VEH_GETOUT_FRONT_RHS:
            case ANIM_VEH_GETOUT_REAR_LHS:
            case ANIM_VEH_GETOUT_REAR_RHS:
            case ANIM_VEH_JACKED_LHS:
            case ANIM_VEH_JACKED_RHS:
            case ANIM_VEH_JUMPOUT_LHS:
            case ANIM_VEH_JUMPOUT_RHS:
            case ANIM_VEH_FALL_OUT_LHS:
            case ANIM_VEH_FALL_OUT_RHS:
            {
                fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                const float f = CVehicleAnimGroupData::ComputeCriticalBlendTime(pVehicle->pHandling->AnimGroup, pAnim->GetAnimId());
                const float fMod = CMaths::Abs(f);
                const float t = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                if (f > 0.0f)
                {
                    if (t < fMod)
                        fZBlend = 1.0f - t / fMod;
                    else
                        fZBlend = 0.0f;
                }
                else
                {
                    if (t < fMod)
                        fZBlend = 1.0f;
                    else
                        fZBlend = 1.0f - (t - fMod) / (1.0f - fMod);
                }
                break;
            }
            case ANIM_STD_CRAWLOUT_LHS:
            case ANIM_STD_CRAWLOUT_RHS:
                fZBlend = 0.0f;
                fXBlend = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
                break;
            default:
                break;
        }
    }

    if (m_nZFlag == 2)
        vecOffset = pPed->GetPosition();
    else
        vecOffset = GetPositionToOpenCarDoor(pVehicle, fXBlend, pAnim);

    {
        CVector vecRoadHeight = vecOffset;
        if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && m_nZFlag != 2)
            vecRoadHeight = GetPositionToOpenCarDoor(pVehicle, 1.0f, pAnim);

        if (!pVehicle->m_nPhysicalFlags.bIsInWater)
        {
            float fSidePos = DotProduct(vecRoadHeight - pVehicle->GetPosition(), pVehicle->GetRight());
            float fMinHeight = pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + fSidePos * pVehicle->GetRight().z + 1.0f;
            float fOriginalHeight = vecRoadHeight.z;
            CPedPlacement::FindZCoorForPed(&vecRoadHeight);
            if (vecRoadHeight.z < fMinHeight - 0.5f)
                vecRoadHeight.z = fOriginalHeight;
        }
        else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && pVehicle->IsUpsideDown())
            vecRoadHeight.z += 1.0f;

        m_fGroundZCoord = vecRoadHeight.z;
    }

    if (m_nZFlag == 1 || m_nZFlag == 2)
    {
        float fGravityZStep;

        vecOffset.z = pPed->GetPosition().z;
        fGravityZStep = pPed->m_vecMoveSpeed.z - CTimer::GetTimeStep() * LINE_UP_GRAVITY_STEP;
        if (vecOffset.z + fGravityZStep < m_fGroundZCoord)
        {
            vecOffset.z = m_fGroundZCoord;
            pPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        }
        else
        {
            pPed->m_vecMoveSpeed.z = fGravityZStep;
            vecOffset.z = pPed->GetPosition().z;
        }
    }

    if (m_fGroundZCoord > vecOffset.z)
    {
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && pAnim && pAnim->GetAnimId() != ANIM_VEH_GETIN_WINDOW)
        {
            if (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS ||
                pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS)
                fBlendDelta = 1.0f - fXBlend;
            else if (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS ||
                     pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS)
            {
                fBlendDelta = MIN(1.0f, 2.0f * pAnim->GetCurrentTime() / pAnim->GetTotalTime());
            }
            else
                fBlendDelta = 0.0f;
            float fFlatRoadHeight = pVehicle->GetPosition().z - pVehicle->GetHeightAboveRoad() + 1.0f;
            vecOffset.z = m_fGroundZCoord + fBlendDelta * (fFlatRoadHeight - m_fGroundZCoord);
        }
        else
            vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);
    }
    else if (m_nZFlag == 0)
        vecOffset.z = m_fGroundZCoord + fZBlend * (vecOffset.z - m_fGroundZCoord);

    if (CTimer::GetTimeInMilliseconds() < (uint32)m_iBlendTime)
    {
        CVector vecDiffToBlend;
        float fDesiredHeading = CMaths::LimitRadianAngle(pPed->m_fDesiredHeading);
        float fCurrentHeading = pPed->m_fCurrentHeading;

        fTimeleft = m_iBlendTime - CTimer::GetTimeInMilliseconds();
        fTotalTime = 600.0f;
        fBlendDelta = fTimeleft / fTotalTime;

        if (fBlendDelta <= 0.0f)
        {
            m_vInitialBlendVector.x = 0.0f;
            m_vInitialBlendVector.y = 0.0f;
        }
        m_vInitialBlendVector.z = 0.0f;
        vecOffset = vecOffset - m_vInitialBlendVector * fBlendDelta;

        if (fCurrentHeading + PI < fDesiredHeading)
            fDesiredHeading -= (2.0f * PI);
        else
        {
            if (fCurrentHeading - PI > fDesiredHeading)
                fDesiredHeading += (2.0f * PI);
        }

        float fHeadingChange = fCurrentHeading - fDesiredHeading;
        fHeadingChange *= 1.0f - fBlendDelta;
        fCurrentHeading -= fHeadingChange;
        pPed->m_fCurrentHeading = fCurrentHeading;
    }
    else
        pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;

    if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_FRONT_RHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_LHS ||
                  pAnim->GetAnimId() == ANIM_VEH_GETIN_REAR_RHS || pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        if (pAnim->GetAnimId() == ANIM_VEH_GETIN_WINDOW)
        {
            CMatrix matRotZ;
            matRotZ.SetRotateZ(PI);
            matCar *= matRotZ;
        }
        rw::Matrix rwMatrixCar;
        rw::Quat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        rwQuatCar = rwMatrixCar.getRotation();

        CMatrix matPed(pPed->GetMatrix());
        rw::Matrix rwMatrixPed;
        rw::Quat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        rwQuatPed = rwMatrixPed.getRotation();

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        rw::Quat rwQuatSlerp;
        rwQuatSlerp = QuatSlerp(rwQuatPed, rwQuatCar, fFrac);

        CMatrix matNew;
        rw::Matrix rwNewMatrix;
        QuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        matNew.tx = vecOffset.x;
        matNew.ty = vecOffset.y;
        matNew.tz = vecOffset.z;
        pPed->SetMatrix(matNew);
    }
    else if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_LHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_FRONT_RHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_LHS ||
                       pAnim->GetAnimId() == ANIM_VEH_GETOUT_REAR_RHS || pAnim->GetAnimId() == ANIM_VEH_GETOUT_WINDOW))
    {
        CMatrix matCar(pVehicle->GetMatrix());
        rw::Matrix rwMatrixCar;
        rw::Quat rwQuatCar;
        matCar.CopyToRwMatrix(&rwMatrixCar);
        rwQuatCar = rwMatrixCar.getRotation();

        CMatrix matPed(pPed->GetMatrix());
        fTimeStep = pPed->m_fCurrentHeading;
        matPed.SetRotateZOnly(fTimeStep);
        rw::Matrix rwMatrixPed;
        rw::Quat rwQuatPed;
        matPed.CopyToRwMatrix(&rwMatrixPed);
        rwQuatPed = rwMatrixPed.getRotation();

        const float fFrac = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
        rw::Quat rwQuatSlerp;
        rwQuatSlerp = QuatSlerp(rwQuatCar, rwQuatPed, fFrac);

        CMatrix matNew;
        rw::Matrix rwNewMatrix;
        QuatConvertToMatrix(&rwQuatSlerp, &rwNewMatrix);
        matNew.UpdateMatrix(&rwNewMatrix);
        matNew.tx = vecOffset.x;
        matNew.ty = vecOffset.y;
        matNew.tz = vecOffset.z;
        pPed->SetMatrix(matNew);
    }
    else if (fXBlend <= LINE_UP_MAX_X_BLEND_TO_LEAN && !bIsUpsideDown && pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE)
    {
        CMatrix Matrix(pVehicle->GetMatrix());
        CVector vecDiff, vecFinal;
        vecDiff = GetLocalPositionToOpenCarDoor(pVehicle, 0.0f, pAnim);
        vecFinal = Multiply3x3(Matrix, vecDiff);
        Matrix.GetTranslate().x += vecFinal.x;
        Matrix.GetTranslate().y += vecFinal.y;
        Matrix.GetTranslate().z += vecFinal.z;
        pPed->SetMatrix(Matrix);
    }
    else
    {
        pPed->SetPosition(vecOffset);
        pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
    }

    return false;
}

CVector CTaskUtilityLineUpPedWithCar::GetPositionToOpenCarDoor(CVehicle* pVehicle, float XBlend, CAnimBlendAssociation* pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecPositionOfCar;
    CMatrix Matrix(pVehicle->GetMatrix());
    vecPositionToRunAnim = GetLocalPositionToOpenCarDoor(pVehicle, XBlend, pAnim);
    vecPositionToRunAnim = Multiply3x3(Matrix, vecPositionToRunAnim);
    vecPositionOfCar = pVehicle->GetPosition();
    vecPositionToRunAnim += vecPositionOfCar;
    return vecPositionToRunAnim;
}

CVector CTaskUtilityLineUpPedWithCar::GetLocalPositionToOpenCarDoor(CVehicle* pVehicle, float XBlend, CAnimBlendAssociation* pAnim)
{
    CVector vecPositionToRunAnim;
    CVector vecLocalSeatPosition;
    CVector vecAnimationOffset;
    float fWideVehicleXBlendOffset;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pVehicle->m_nVehicleFlags.bIsVan && (m_iTargetDoor == CAR_DOOR_LR || m_iTargetDoor == CAR_DOOR_RR))
        fWideVehicleXBlendOffset = 0.0f;
    else
        fWideVehicleXBlendOffset = pVehicle->pHandling->fSeatOffsetDist * XBlend;

    int iOffsetType;
    if (pAnim == NULL)
        iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
    else
    {
        switch (pAnim->GetAnimId())
        {
            case ANIM_VEH_ALIGN_LHS:
            case ANIM_VEH_ALIGN_RHS:
            case ANIM_VEH_ALIGNHI_LHS:
            case ANIM_VEH_ALIGNHI_RHS:
            case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
            case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
            case ANIM_VEH_GETIN_FRONT_LHS:
            case ANIM_VEH_GETIN_FRONT_RHS:
            case ANIM_VEH_GETIN_REAR_LHS:
            case ANIM_VEH_GETIN_REAR_RHS:
            case ANIM_VEH_GETIN_WINDOW:
            case ANIM_VEH_PULLOUT_LHS:
            case ANIM_VEH_PULLOUT_RHS:
            case ANIM_VEH_PULLOUT_WINDOW:
            case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
            case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
            case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
            case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
            case ANIM_VEH_SHUFFLE_LHS:
            case ANIM_VEH_SHUFFLE_RHS:
            case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
            case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
            default:            // the rolling close, the jump outs, ANIM_VEH_GETOUT_WINDOW
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
                break;
            case ANIM_STD_CRAWLOUT_LHS:
            case ANIM_STD_CRAWLOUT_RHS:
            case ANIM_VEH_GETOUT_FRONT_LHS:
            case ANIM_VEH_GETOUT_FRONT_RHS:
            case ANIM_VEH_GETOUT_REAR_LHS:
            case ANIM_VEH_GETOUT_REAR_RHS:
            case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
            case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
            case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
            case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
            case ANIM_VEH_FALL_OUT_LHS:
            case ANIM_VEH_FALL_OUT_RHS:
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_OUT_FRONT_DOOR;
                break;
            case ANIM_VEH_JACKED_LHS:
            case ANIM_VEH_JACKED_RHS:
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_JACKED_LHS;
                break;
        }
    }

    switch (iOffsetType)
    {
        case CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR:
        case CVehicleAnimGroup::ANIM_OFFSET_GET_OUT_FRONT_DOOR:
            if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_RF)
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
            else if (m_iTargetDoor == CAR_DOOR_LR || m_iTargetDoor == CAR_DOOR_RR)
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_REAR_DOOR;
            else if (m_iTargetDoor == CAR_WINDSCREEN)
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_WINDOW;
            break;
        case CVehicleAnimGroup::ANIM_OFFSET_JACKED_LHS:
            // both arms are the same
            if (m_iTargetDoor == CAR_DOOR_LF || m_iTargetDoor == CAR_DOOR_RF)
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
            else
                iOffsetType = CVehicleAnimGroup::ANIM_OFFSET_GET_IN_FRONT_DOOR;
            break;
    }

    if (pAnim && (pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS || pAnim->GetAnimId() == ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS) &&
        CVehicleAnimGroupData::RunSpecialLockedDoor(pVehicle->pHandling->AnimGroup))
    {
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);
        vecAnimationOffset = pAnim->GetBlendAmount() * CVehicleAnimGroupData::ComputeAnimDoorOffsets(0, iOffsetType) + (1.0f - pAnim->GetBlendAmount()) * vecAnimationOffset;
    }
    else
        vecAnimationOffset = CVehicleAnimGroupData::ComputeAnimDoorOffsets(pVehicle->pHandling->AnimGroup, iOffsetType);

    switch (m_iTargetDoor)
    {
        case CAR_DOOR_LF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            break;
        case CAR_DOOR_RF:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            break;
        case CAR_DOOR_LR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x = -(vecLocalSeatPosition.x + fWideVehicleXBlendOffset);
            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            break;
        case CAR_DOOR_RR:
            vecLocalSeatPosition = pModelInfo->GetBackSeatPosn();
            vecLocalSeatPosition.x += fWideVehicleXBlendOffset;
            vecAnimationOffset.x = -vecAnimationOffset.x;
            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            break;
        case CAR_WINDSCREEN:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecPositionToRunAnim = vecAnimationOffset + vecLocalSeatPosition;
            break;
        default:
            vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
            vecAnimationOffset = CVector(0.0f, 0.0f, 0.0f);
            vecPositionToRunAnim = vecLocalSeatPosition - vecAnimationOffset;
            break;
    }

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && m_iTargetDoor != CAR_WINDSCREEN)
    {
        ((CBike*)pVehicle)->GetCorrectedWorldDoorPosition(vecPositionToRunAnim, vecAnimationOffset, vecLocalSeatPosition);
        vecPositionToRunAnim -= pVehicle->GetPosition();
        vecPositionToRunAnim = Multiply3x3(vecPositionToRunAnim, pVehicle->GetMatrix());
    }

    return vecPositionToRunAnim;
}

bool CCarEnterExit::GetNearestCarPassengerDoor(const CPed& ped, const CVehicle& vehicle, CVector& vDoorPos, int& iDoor, const bool bRequireSeatNotBeingUsed,
                                               const bool bRequireDoorNotBeingUsed, const bool bRequireDoorNotBlocked)
{
    CVector vDoorPositionFrontRight;
    CVector vDoorPositionBackLeft;
    CVector vDoorPositionBackRight;

    CVector2D v2DToFrontRight(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);
    CVector2D v2DToBackLeft(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);
    CVector2D v2DToBackRight(NEAREST_PASSENGER_DOOR_FAR_AWAY, NEAREST_PASSENGER_DOOR_FAR_AWAY);

    CVector2D v2DToNearestDoor;

    bool bFreeDoor = false;

    if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD || vehicle.pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
    {
        if ((!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) && (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
            bFreeDoor = true;
        if (bFreeDoor)
        {
            vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            iDoor = CAR_DOOR_RF;
            return true;
        }
        return false;
    }

    if (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating())
    {
        if (((bRequireSeatNotBeingUsed && !vehicle.pPassengers[0]) || !bRequireSeatNotBeingUsed) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LR)) && (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
        {
            vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
            v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
            v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
            bFreeDoor = true;
        }

        // the first test has bRequireSeatNotBeingUsed twice
        if (((bRequireSeatNotBeingUsed && !vehicle.pPassengers[0]) || !bRequireSeatNotBeingUsed) &&
            (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)) && (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL)))
        {
            vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
            v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
            v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
            bFreeDoor = true;
        }
    }
    else
    {
        if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[0]) && (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF)) &&
            (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, NULL)))
        {
            vDoorPositionFrontRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);
            v2DToFrontRight.x = vDoorPositionFrontRight.x - ped.GetPosition().x;
            v2DToFrontRight.y = vDoorPositionFrontRight.y - ped.GetPosition().y;
            bFreeDoor = true;
        }
    }

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(vehicle.GetModelIndex());
    if (pModelInfo->GetNumberOfDoors() > 2)
    {
        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) || (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_LR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[1]) && (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_LR)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LR, NULL)))
            {
                vDoorPositionBackLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LR);
                v2DToBackLeft.x = vDoorPositionBackLeft.x - ped.GetPosition().x;
                v2DToBackLeft.y = vDoorPositionBackLeft.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }

        if (!(vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) || (vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_RR]))
        {
            if ((!bRequireSeatNotBeingUsed || !vehicle.pPassengers[2]) && (!bRequireDoorNotBeingUsed || !(vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RR)) &&
                (!bRequireDoorNotBlocked || IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RR, NULL)))
            {
                vDoorPositionBackRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RR);
                v2DToBackRight.x = vDoorPositionBackRight.x - ped.GetPosition().x;
                v2DToBackRight.y = vDoorPositionBackRight.y - ped.GetPosition().y;
                bFreeDoor = true;
            }
        }
    }

    vDoorPos = vDoorPositionFrontRight;
    iDoor = CAR_DOOR_RF;
    v2DToNearestDoor = v2DToFrontRight;

    if (v2DToBackLeft.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_LR;
        v2DToNearestDoor = v2DToBackLeft;
        vDoorPos = vDoorPositionBackLeft;
    }

    if (v2DToBackRight.MagnitudeSqr() < v2DToNearestDoor.MagnitudeSqr())
    {
        iDoor = CAR_DOOR_RR;
        vDoorPos = vDoorPositionBackRight;
    }

    return bFreeDoor;
}

bool CCarEnterExit::GetNearestCarDoor(const CPed& ped, const CVehicle& vehicle, CVector& vDoorPos, int& iDoor)
{
    CVector* pvecJackingDriverDoor = vehicle.pDriver ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;
    CVector* pvecJackingPassengerDoor = vehicle.pPassengers[0] ? &ms_vecPedQuickDraggedOutCarAnimOffset : NULL;

    const CVector vecDoorPositionLeft = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_LF);
    const CVector vecDoorPositionRight = GetPositionToOpenCarDoor(vehicle, CAR_DOOR_RF);

    if ((vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE && vehicle.GetVehicleType() != VEHICLE_TYPE_BMX) || vehicle.GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;

        if (ped.GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER &&
            CMaths::Abs(vehicle.m_pMat->GetRight().z) < NEAREST_DOOR_WINDSCREEN_MAX_ROLL)
        {
            CVector vecTemp = ped.GetPosition() - vehicle.GetPosition();
            float f2PedHeading = CMaths::ATan2(-vecTemp.x, vecTemp.y);
            f2PedHeading -= vehicle.GetHeading();

            if (f2PedHeading > PI)
                f2PedHeading -= TWOPI;
            else if (f2PedHeading < -PI)
                f2PedHeading += TWOPI;

            if (CMaths::Abs(f2PedHeading) < PI / 6.0f)
            {
                if ((ped.IsPlayer() && ped.GetPlayerData()->m_moveBlendRatio > NEAREST_DOOR_WINDSCREEN_PLAYER_MIN_MOVE_BLEND && iDoor == 0) || iDoor == CAR_WINDSCREEN)
                {
                    if (IsRoomForPedToLeaveCar(vehicle, CAR_WINDSCREEN, pvecJackingDriverDoor))
                    {
                        iDoor = CAR_WINDSCREEN;
                        vDoorPos = GetPositionToOpenCarDoor(vehicle, CAR_WINDSCREEN);
                        return true;
                    }
                }
            }
        }
    }
    else if (vehicle.m_nVehicleFlags.bIsBus || vehicle.m_nVehicleFlags.bLowVehicle)
    {
        pvecJackingDriverDoor = NULL;
        pvecJackingPassengerDoor = NULL;
    }

    CVector2D vec2DToLeft;
    vec2DToLeft.x = vecDoorPositionLeft.x - ped.GetPosition().x;
    vec2DToLeft.y = vecDoorPositionLeft.y - ped.GetPosition().y;

    CVector2D vec2DToRight;
    vec2DToRight.x = vecDoorPositionRight.x - ped.GetPosition().x;
    vec2DToRight.y = vecDoorPositionRight.y - ped.GetPosition().y;

    if (vehicle.m_pVehicleBeingTowed)
    {
        if (vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionLeft))
            {
                vec2DToLeft.x = NEAREST_DOOR_BLOCKED_DISTANCE;
                vec2DToLeft.y = NEAREST_DOOR_BLOCKED_DISTANCE;
            }
        }
        else
        {
            if (IsPathToDoorBlockedByVehicleCollisionModel(ped, *vehicle.m_pVehicleBeingTowed, vecDoorPositionRight))
            {
                vec2DToRight.x = NEAREST_DOOR_BLOCKED_DISTANCE;
                vec2DToRight.y = NEAREST_DOOR_BLOCKED_DISTANCE;
            }
        }
    }

    if ((vehicle.pHandling->mFlags & MF_FORCE_DOORS_CHECK) && vehicle.GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        (!((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_LF] || !((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_RF]))
    {
        if (((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_LF] && IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (((CAutomobile&)vehicle).m_aCarNodes[CAR_DOOR_RF] && IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        return false;
    }

    if (iDoor && IsRoomForPedToLeaveCar(vehicle, iDoor, pvecJackingDriverDoor))
    {
        if (iDoor == CAR_DOOR_LF)
        {
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (iDoor == CAR_DOOR_RF)
        {
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (vehicle.pDriver && vehicle.pDriver->m_nPedFlags.bDontDragMeOutCar)
        return false;

    if (vehicle.m_nVehicleFlags.bIsBus || vec2DToLeft.MagnitudeSqr() < vec2DToRight.MagnitudeSqr())
    {
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }
        if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
        {
            iDoor = CAR_DOOR_RF;
            vDoorPos = vecDoorPositionRight;
            return true;
        }
        return false;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_RF, pvecJackingPassengerDoor))
    {
        if (vehicle.pPassengers[0] && !(vehicle.GetBaseVehicleType() == VEHICLE_TYPE_BIKE || vehicle.UsesTandemSeating()))
        {
            if (vehicle.pPassengers[0]->m_nPedFlags.bDontDragMeOutCar || vehicle.GetVehicleCreatedBy() == MISSION_VEHICLE)
            {
                if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
                {
                    iDoor = CAR_DOOR_LF;
                    vDoorPos = vecDoorPositionLeft;
                    return true;
                }
            }
        }

        if ((vehicle.m_nGettingInFlags & CAR_DOOR_FLAG_RF) && IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
        {
            iDoor = CAR_DOOR_LF;
            vDoorPos = vecDoorPositionLeft;
            return true;
        }

        iDoor = CAR_DOOR_RF;
        vDoorPos = vecDoorPositionRight;
        return true;
    }

    if (IsRoomForPedToLeaveCar(vehicle, CAR_DOOR_LF, pvecJackingDriverDoor))
    {
        iDoor = CAR_DOOR_LF;
        vDoorPos = vecDoorPositionLeft;
        return true;
    }
    return false;
}

bool CUpsideDownCarCheck::IsCarUpsideDown(const CVehicle* pVehicleToCheck)
{
    uint32 nNumWheelsOnGround = 0;

    if (pVehicleToCheck->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        nNumWheelsOnGround = ((CAutomobile*)pVehicleToCheck)->nNoOfContactWheels;
    else if (pVehicleToCheck->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        nNumWheelsOnGround = ((CBike*)pVehicleToCheck)->nNoOfContactWheels;

    if ((pVehicleToCheck->GetMatrix().GetUp().z < UPSIDEDOWN_CAR_MAX_UP_Z && nNumWheelsOnGround < 4) || pVehicleToCheck->GetMatrix().GetUp().z < 0.0f)
    {
        if (pVehicleToCheck->CanPedStepOutCar(false))
            return true;
    }
    return false;
}

// a door with no passenger seat gives -1, that is the driver's door
CPed* CCarEnterExit::ComputePassengerFromCarDoor(const CVehicle& vehicle, const int iDoor)
{
    const int iPassengerIndex = ComputePassengerIndexFromCarDoor(vehicle, iDoor);
    return iPassengerIndex >= 0 ? vehicle.pPassengers[iPassengerIndex] : vehicle.pDriver;
}
