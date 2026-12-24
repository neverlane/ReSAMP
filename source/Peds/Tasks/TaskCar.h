#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "../../Vehicles/DriverlessControl.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// CTaskComplexEnterCar's tuning: the aim-stick push that holds the camera still, the pedal travel that counts as
// floored, the get-up time after falling off, a bike passenger's delay behind the jacked driver, and how long the
// people inside look at whoever gets in (friends briefly, strangers longer). Times in ms.
#define ENTER_CAR_CAM_AIM_STICK_THRESHOLD 20.0f
#define ENTER_CAR_FULL_PEDAL 255.0f
#define ENTER_CAR_KNOCKED_DOWN_TIME 2000
#define ENTER_CAR_BIKE_PASSENGER_JACKED_DELAY 200
#define ENTER_CAR_LOOK_AT_FRIEND_MIN_TIME 2000
#define ENTER_CAR_LOOK_AT_FRIEND_MAX_TIME 3000
#define ENTER_CAR_LOOK_AT_STRANGER_MIN_TIME 6000
#define ENTER_CAR_LOOK_AT_STRANGER_MAX_TIME 8000

// CTaskComplexLeaveCar::MakeAbortable's fall-out tests: a plane moving this fast, the ground test's lowest z for a
// parachutist, and a sinking speed in water. CTaskComplexStealCar's and CTaskComplexScreamInCarThenLeave's cruise speed
// and time (ms)
#define LEAVE_CAR_PLANE_MOVING_SPEED 0.2f
#define LEAVE_CAR_PARACHUTE_GROUND_TEST_Z (-10.0f)
#define LEAVE_CAR_IN_WATER_SINK_SPEED 0.3f

// CTaskSimpleCarDrive: a driver's glances at its chase target (percent chance a frame, and ms), aTestAnimList's size,
// the upside-down time before the event, the stolen cop car broadcast's period, the gang drive-by's abort range and
// frequency (percent), the one-in-60 smoking anim, a driverless passenger's wait and wander speed, and the passenger's
// remarks: every 16384 frames, on these speeds
#define CAR_DRIVE_NUM_TEST_ANIMS 12 // aTestAnimList's size
#define CAR_DRIVE_UPSIDE_DOWN_TIME 2000
#define CAR_DRIVE_SMOKE_ODDS 60

// CTaskSimpleCarDrive's bopping to the radio: the passengers whose beat a ped joins, the tempo range (beats a minute),
// the roll above which (of 1000, each frame) a bop starts or stops, its shortest run (ms), the camera range (squared)
// it's drawn within, the head nod's types (1 and 2, below this), depth range (degrees) and blend step, and the arm
// tap's window seat-to-arm heights (trucks and others), start in the beat and wrist angle (degrees)
#define CAR_DRIVE_BOP_TOGGLE_ROLL 995

class CPointRoute;
class CTaskUtilityLineUpPedWithCar;
class CEntity;
class CVehicle;

class CTaskComplexEnterCar : public CTaskComplex
{
protected:
    CVehicle* m_pTargetVehicle;
    uint8 m_bAsDriver : 1;
    uint8 m_bQuitAfterOpeningDoor : 1;
    uint8 m_bQuitAfterDraggingPedOut : 1;
    uint8 m_bCarryOnAfterFallingOff : 1;
    int m_iTargetDoor;
    int m_iTargetDoorOppositeToFlag;
    int m_iTargetSeat;
    int m_iDraggedPedDownTime;
    int m_iMoveState;
    uint8 m_nCamMovementChoice;

private:
    CVector m_vTargetDoorPos;
    CTaskUtilityLineUpPedWithCar* m_pTaskUtilityLineUpPedWithCar;
    bool m_bIsAborting;
    CPed* m_pDraggedPed;
    uint8 m_nDoorFlagsSet;
    int m_iEnterCarStartTime;

public:
    CTaskComplexEnterCar(CVehicle*, const bool, const bool, const bool, const bool);
    virtual ~CTaskComplexEnterCar();
    void SetMoveState(const int iMoveState)
    {
        m_iMoveState = iMoveState;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask_AfterSimpleCarAlign(CPed* pPed);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CVehicle* GetTargetVehicle() const
    {
        return m_pTargetVehicle;
    }
    int GetEnterCarStartTime() const
    {
        return m_iEnterCarStartTime;
    }
    void GetCameraStickModifier(CPed* pPed, float fCamDist, float& fAlpha, float& fBeta, float& fStickAlpha, float& fStickBeta);
    CVehicle* GetCameraAvoidVehicle();

protected:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);

private:
    int ComputeTargetDoorOppositeToFlag();
    void SetVehicleFlags(CPed* pPed);
    void PreparePedForVehicleEnter(CPed* pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed* pPed);
};

class CTaskComplexEnterCarAsDriver : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsDriver(CVehicle*);
    virtual ~CTaskComplexEnterCarAsDriver();
    virtual CTask* Clone() const
    {
        CTaskComplexEnterCarAsDriver* p = new CTaskComplexEnterCarAsDriver(m_pTargetVehicle);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER;
    }
};

class CTaskComplexEnterCarAsPassenger : public CTaskComplexEnterCar
{
public:
    CTaskComplexEnterCarAsPassenger(CVehicle*, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassenger();
    virtual CTask* Clone() const
    {
        CTaskComplexEnterCarAsPassenger* p = new CTaskComplexEnterCarAsPassenger(m_pTargetVehicle, m_iTargetSeat, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER;
    }
};

class CTaskComplexEnterCarAsDriverTimed : public CTaskComplex
{
public:
    static const int ms_iTime;

private:
    CVehicle* m_pTargetVehicle;
    int m_iTime;
    int m_iMoveState;
    CTaskTimer m_timer;

public:
    CTaskComplexEnterCarAsDriverTimed(CVehicle*, const int);
    virtual ~CTaskComplexEnterCarAsDriverTimed();
    void SetMoveState(const int iMoveState)
    {
        m_iMoveState = iMoveState;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* Clone() const
    {
        CTaskComplexEnterCarAsDriverTimed* p = new CTaskComplexEnterCarAsDriverTimed(m_pTargetVehicle, m_iTime);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    virtual void StopTimer(const CEvent* pEvent);
};

class CTaskComplexEnterCarAsPassengerTimed : public CTaskComplex
{
public:
    static const int ms_iTime;

private:
    CVehicle* m_pTargetVehicle;
    int m_iTime;
    int m_iTargetSeat;
    bool m_bCarryOnAfterFallingOff;
    int m_iMoveState;
    CTaskTimer m_timer;

public:
    CTaskComplexEnterCarAsPassengerTimed(CVehicle*, const int, const int, const bool);
    virtual ~CTaskComplexEnterCarAsPassengerTimed();
    void SetMoveState(const int iMoveState)
    {
        m_iMoveState = iMoveState;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* Clone() const
    {
        CTaskComplexEnterCarAsPassengerTimed* p = new CTaskComplexEnterCarAsPassengerTimed(m_pTargetVehicle, m_iTargetSeat, m_iTime, m_bCarryOnAfterFallingOff);
        p->m_iMoveState = m_iMoveState;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    virtual void StopTimer(const CEvent* pEvent);
};

class CTaskComplexEnterBoatAsDriver : public CTaskComplex
{
    friend class CTaskComplexEnterCar;
    CVehicle* m_pTargetVehicle;

public:
    virtual ~CTaskComplexEnterBoatAsDriver();
    virtual CTask* Clone() const
    {
        return new CTaskComplexEnterBoatAsDriver(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CVehicle* GetTargetVehicle() const
    {
        return m_pTargetVehicle;
    }
    CTaskComplexEnterBoatAsDriver(CVehicle*);

private:
    CTask* CreateSubTask(const int iSubTaskType) const;
};

class CTaskComplexLeaveCar : public CTaskComplex
{
protected:
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForceGetOut;
    bool m_bDie;
    CTaskUtilityLineUpPedWithCar* m_pTaskUtilityLineUpPedWithCar;

private:
    uint8 m_nDoorFlagsSet;
    AnimationId m_dieAnim;
    float m_fDieAnimBlendDelta;
    float m_fDieAnimSpeed;
    uint8 m_bIsInAir;

public:
    CTaskComplexLeaveCar(CVehicle*, const int, const int, const bool, const bool);
    virtual ~CTaskComplexLeaveCar();
    virtual CTask* Clone() const
    {
        return new CTaskComplexLeaveCar(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime, m_bSensibleLeaveCar, m_bForceGetOut);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_LEAVE_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

protected:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);
    void ComputeTargetDoor(CPed* pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed* pPed);
    void PrepareVehicleForPedExit(CPed* pPed);
    void PreparePedForVehicleExit(CPed* pPed);
};

class CTaskComplexLeaveCarAndDie : public CTaskComplexLeaveCar
{
public:
    CTaskComplexLeaveCarAndDie(CVehicle* pTargetVehicle, const int iTargetDoor, const int iDelayTime) : CTaskComplexLeaveCar(pTargetVehicle, iTargetDoor, iDelayTime, false, true)
    {
        m_bDie = true;
    }
    virtual ~CTaskComplexLeaveCarAndDie() {}
    virtual CTask* Clone() const
    {
        return new CTaskComplexLeaveCarAndDie(m_pTargetVehicle, m_iTargetDoor, m_iDelayTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE;
    }
    virtual CTask* CreateFirstSubTask(CPed* pPed);
};

class CTaskComplexLeaveBoat : public CTaskComplex
{
    CVehicle* m_pTargetVehicle;
    int m_iDelayTime;

public:
    virtual ~CTaskComplexLeaveBoat();
    virtual CTask* Clone() const
    {
        return new CTaskComplexLeaveBoat(m_pTargetVehicle, m_iDelayTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_LEAVE_BOAT;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    // CTaskComplexLeaveCar::CreateSubTask constructs it
    CTaskComplexLeaveBoat(CVehicle*, const int);

private:
    CTask* CreateSubTask(const int iSubTaskType) const;
};

class CTaskSimpleCarDrive : public CTaskSimple
{
public:
    CVehicle* m_pTargetVehicle;
    CAnimBlendAssociation* m_pAnimCloseDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

private:
    int32 m_bopStartTime;
    uint32 m_nUpsideDownCounter;
    uint8 m_isHeadBopActive : 1;
    uint8 m_isArmBopActive : 1;
    uint8 m_bDriveAnyCar : 1;
    uint8 m_bFirstTime : 1;
    uint8 m_bAddedPassengerAnim : 1;
    uint8 m_bSetGettingInFlag : 1;

public:
    CTaskSimpleCarDrive(CVehicle* pTargetVehicle, CTaskUtilityLineUpPedWithCar* pUtility, const bool bDriveAnyCar);
    virtual ~CTaskSimpleCarDrive();
    virtual CTask* Clone() const
    {
        CTaskSimpleCarDrive* p = new CTaskSimpleCarDrive(m_pTargetVehicle, NULL, false);
        p->m_bDriveAnyCar = m_bDriveAnyCar;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_DRIVE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    void AbortIK(CPed* pPed);
    void StartAnimDoorCloseRolling(const CPed* pPed);
    static void FinishAnimCloseDoorRollingCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    bool IsBopping();
    void StopBopping();
};

class CTaskSimpleCarDriveTimed : public CTaskSimpleCarDrive
{
    int m_iTime;
    CTaskTimer m_timer;

public:
    CTaskSimpleCarDriveTimed(CVehicle* pTargetVehicle, const int iTime) : CTaskSimpleCarDrive(pTargetVehicle, NULL, false), m_iTime(iTime) {}
    virtual ~CTaskSimpleCarDriveTimed() {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarDriveTimed(m_pTargetVehicle, m_iTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED;
    }
    virtual bool ProcessPed(CPed* pPed)
    {
        if (!m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
        if (m_timer.IsOutOfTime())
            return true;
        return CTaskSimpleCarDrive::ProcessPed(pPed);
    }
};

class CTaskComplexLeaveAnyCar : public CTaskComplex
{
    int m_iDelayTime;
    bool m_bSensibleLeaveCar;
    bool m_bForcePedOut;

public:
    CTaskComplexLeaveAnyCar(const int iDelayTime, const bool bLeaveSensibly, const bool bForcePedOut) :
        m_iDelayTime(iDelayTime), m_bSensibleLeaveCar(bLeaveSensibly), m_bForcePedOut(bForcePedOut)
    {}
    virtual ~CTaskComplexLeaveAnyCar() {}
    virtual CTask* Clone() const
    {
        return new CTaskComplexLeaveAnyCar(m_iDelayTime, m_bSensibleLeaveCar, m_bForcePedOut);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_LEAVE_ANY_CAR;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

class CTaskComplexShuffleSeats : public CTaskComplex
{
    CVehicle* m_pTargetVehicle;
    int m_iStartDoor;
    int m_iDestinationDoor;
    CVector m_vTargetDoorPos;
    CTaskUtilityLineUpPedWithCar* m_pTaskUtilityLineUpPedWithCar;
    bool m_bIsAborting;

public:
    CTaskComplexShuffleSeats(CVehicle*);
    virtual ~CTaskComplexShuffleSeats();
    virtual CTask* Clone() const
    {
        return new CTaskComplexShuffleSeats(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_SHUFFLE_SEATS;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);
    void CreateTaskUtilityLineUpPedWithCar(CPed* pPed);
};
