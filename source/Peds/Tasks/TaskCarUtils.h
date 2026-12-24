#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CAnimBlendAssociation;
class CPed;
class CTask;
class CVehicle;

// CVehicle's m_nGettingInFlags/m_nGettingOutFlags bits, one per door, and the pairs ComputeDoorFlag sets for a bike's
// or tandem seat's both sides (front, rear) and QuitEnteringCar clears for a car without passenger seats (left side).
#define UPSIDEDOWN_CAR_MAX_UP_Z 0.3f

#define NUM_UPSIDEDOWN_CARS 6

struct upsidedown_car_data
{
    int32 CarID;
    uint32 UpsideDownTimer;
};

class CUpsideDownCarCheck
{
    upsidedown_car_data Cars[NUM_UPSIDEDOWN_CARS];
    bool IsCarUpsideDown(int32 CarToCheckID);

public:
    bool IsCarUpsideDown(const CVehicle* pVehicleToCheck);
    void Init();
    void UpdateTimers();
    bool AreAnyCarsUpsideDown();
    void AddCarToCheck(int32 NewCarID);
    void RemoveCarFromCheck(int32 RemoveCarID);
    bool HasCarBeenUpsideDownForAWhile(int32 CheckCarID);
};

#define CAR_DOOR_FLAG_LF 1
#define CAR_DOOR_FLAG_LR 2
#define CAR_DOOR_FLAG_RF 4
#define CAR_DOOR_FLAG_RR 8
#define CAR_DOOR_FLAG_FRONT_SEAT 5 // LF and RF
#define CAR_DOOR_FLAG_REAR_SEAT 10 // LR and RR

// IsRoomForPedToLeaveCar: a bike's exit point raise, the test sphere's radius (also the raise above that and the
// line's extension), the vertical tests' reach up and down, and the headroom a ped needs. GetPositionToOpenCarDoor's
// anim height for big vehicles, IsVehicleStealable's lowest health, and the push (of Pad.h's PAD_STICK_RANGE) that
// quits IsPlayerToQuitCarEnter
#define CAR_EXIT_BIKE_RAISE 0.2f
#define CAR_EXIT_TEST_RADIUS 0.35f
#define CAR_EXIT_TEST_HEIGHT 1000.0f
#define CAR_EXIT_MIN_HEADROOM 0.6f
#define OPEN_CAR_DOOR_BIG_VEHICLE_HEIGHT 0.95f
#define QUIT_CAR_ENTER_MIN_STICK 0.75f

// CTaskUtilityLineUpPedWithCar: the ground z before it's found, the up z below which the car is upside down, the
// critical blend times' encoding (from 10 on, the time less 11 starts the z blend), the gravity per step, and the x
// blend below which the ped leans to the car. IsClearToDriveAway's reach past the car's half length
#define LINE_UP_NO_GROUND_Z (-999.99f)
#define LINE_UP_UPSIDE_DOWN_UP_Z 0.8f
#define LINE_UP_CRITICAL_TIME_Z_LIMIT 10.0f
#define LINE_UP_CRITICAL_TIME_Z_OFFSET 11.0f
#define LINE_UP_GRAVITY_STEP 0.008f
#define LINE_UP_MAX_X_BLEND_TO_LEAN 0.2f

// GetNearestCarPassengerDoor's and GetNearestCarDoor's distances for a door not yet found or blocked, and the
// windscreen's tests: the car's most roll, the player's running move blend and a ped's temper
#define NEAREST_PASSENGER_DOOR_FAR_AWAY 999.0f
#define NEAREST_DOOR_BLOCKED_DISTANCE 999.9f
#define NEAREST_DOOR_WINDSCREEN_MAX_ROLL 0.1f
#define NEAREST_DOOR_WINDSCREEN_PLAYER_MIN_MOVE_BLEND 1.5f

class CCarEnterExit
{
public:
    CCarEnterExit();
    static CVector ms_vecPedGetUpAnimOffset;
    static CVector ms_vecPedQuickDraggedOutCarAnimOffset;
    static bool ms_bPedOffsetsCalculated;
    static CVector ms_vecPedBedLAnimOffset;
    static CVector ms_vecPedBedRAnimOffset;
    static CVector ms_vecPedDeskAnimOffset;
    static CVector ms_vecPedChairAnimOffset;
    static const float ms_fMaxSpeed_PlayerCanDragPedOut;
    static float ms_fPlayerMinQuitTime;
    static bool GetNearestCarPassengerDoor(const CPed& ped, const CVehicle& vehicle, CVector& vDoorPos, int& iDoor, const bool bRequireSeatNotBeingUsed,
                                           const bool bRequireDoorNotBeingUsed, const bool bRequireDoorNotBlocked);
    static bool GetNearestCarDoor(const CPed& ped, const CVehicle& vehicle, CVector& vDoorPos, int& iDoor);
    static int ComputeDoorFlag(const CVehicle& vehicle, const int iDoor, const bool bSettingFlags);
    static int ComputeOppositeDoorFlag(const CVehicle& vehicle, const int iDoor, const bool bSettingFlags);
    static bool CarHasDoorToOpen(const CVehicle& vehicle, const int iDoor);
    static bool IsCarDoorReady(const CVehicle& vehicle, const int iDoor);
    static bool CarHasPartiallyOpenDoor(const CVehicle& vehicle, const int iDoor);
    static bool IsRoomForPedToLeaveCar(const CVehicle& vehicle, const int iDoor, CVector* pvecCarJackOffset);
    static CVector GetPositionToOpenCarDoor(const CVehicle& vehicle, const int iDoor);
    static bool CarHasOpenableDoor(const CVehicle& vehicle, const int iDoor, const CPed& ped);
    static bool IsCarSlowJackRequired(const CVehicle& vehicle, const int iDoor, const CPed& ped);
    static CPed* ComputeSlowJackedPed(const CVehicle& vehicle, const int iTargetDoor);
    static bool CarHasDoorToClose(const CVehicle& vehicle, const int iDoor);
    static bool IsCarDoorInUse(const CVehicle& vehicle, const int iDoor, const int iDoorOpposite);
    static bool IsVehicleHealthy(const CVehicle& vehicle);
    static bool IsPedHealthy(const CPed& ped);
    static int ComputeTargetDoorToExit(const CVehicle& vehicle, const CPed& ped);
    static int ComputeTargetDoorToEnterAsPassenger(const CVehicle& vehicle, const int iSeat);
    static int ComputePassengerIndexFromCarDoor(const CVehicle& vehicle, const int iDoor);
    static CPed* ComputePassengerFromCarDoor(const CVehicle& vehicle, const int iDoor);
    static bool IsPlayerToQuitCarEnter(const CPed& ped, const CVehicle& vehicle, const int iEnterCarStartTime, CTask* pSubTask);
    static bool IsPathToDoorBlockedByVehicleCollisionModel(const CPed& ped, CVehicle& vehicle, const CVector& door_pos);
    static void RemoveCarSitAnim(const CPed& ped);
    static void RemoveGetInAnims(const CPed& ped);
    static void AddInCarAnim(const CVehicle& Vehicle, CPed* pPed, bool bDriver);
    static void SetAnimOffsetForEnterOrExitVehicle();
};

class CTaskUtilityLineUpPedWithCar
{
    CVector m_vInitialBlendVector;
    float m_fGroundZCoord;
    int m_iBlendTime;
    int m_nZFlag;
    int m_iTargetDoor;

public:
    CTaskUtilityLineUpPedWithCar(const CVector&, const int, const int, const int);
    ~CTaskUtilityLineUpPedWithCar();
    bool ProcessPed(CPed* pPed, CVehicle* pVehicle, CAnimBlendAssociation* pAnim);
    CVector GetPositionToOpenCarDoor(CVehicle* pVehicle, float XBlend, CAnimBlendAssociation* pAnim);
    CVector GetLocalPositionToOpenCarDoor(CVehicle* pVehicle, float XBlend, CAnimBlendAssociation* pAnim);
    void SetPedAndCarLinkState(int nState)
    {
        m_nZFlag = nState;
    }
    int GetZFlag()
    {
        return m_nZFlag;
    }
    int GetTargetDoor()
    {
        return m_iTargetDoor;
    }
};
