#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// getting to the door and in: the height gap a reached door may have, the heading dot CTaskSimpleCarAlign still fixes,
// the pick-up anim's time (s) the bike starts to rise, the nudge that wakes a car whose door is closed from outside,
// and the blend a shuffle must reach before it moves the ped
#define GO_TO_CAR_DOOR_MAX_HEIGHT_DIFF 3.0f
#define CAR_ALIGN_FIX_HEADING_MAX_DOT 0.1f
#define PICK_UP_BIKE_LIFT_TIME 0.4667f
#define CAR_CLOSE_DOOR_NUDGE 0.001f // added to the car's move and turn speeds
#define CAR_SHUFFLE_MIN_BLEND 0.9f

// CTaskSimpleCarJumpOut's anim times (s): how long the ped keeps the car's speed (bikes, cars) and how fast it decays,
// when it leaves the seat, and when SetPedPosition has it land
#define CAR_JUMP_OUT_BIKE_MOMENTUM_TIME 0.73333335f
#define CAR_JUMP_OUT_CAR_MOMENTUM_TIME 0.45f
#define CAR_JUMP_OUT_SPEED_DECAY 0.96f
#define CAR_JUMP_OUT_DETACH_TIME 0.07f
#define CAR_JUMP_OUT_BIKE_DETACH_TIME 0.35f
#define CAR_JUMP_OUT_LAND_TIME 0.07f
#define CAR_JUMP_OUT_BIKE_LAND_TIME 0.27f

// CTaskSimpleCarSetPedOut: the step tried to get out of collision, the share of the car's speed a ped standing on it
// keeps and its drop, the test spheres' z offset and radius, the speed below which a bike goes on its side stand, and
// a mission char's stand-still time (ms) once out (also CTaskSimpleCarSetPedSlowDraggedOut's)
#define CAR_SET_PED_OUT_NUDGE 0.3f
#define CAR_SET_PED_OUT_KEEP_SPEED 0.9f
#define CAR_SET_PED_OUT_DROP_SPEED 0.1f
#define CAR_SET_PED_OUT_TEST_OFFSET_Z 0.2f
#define CAR_SET_PED_OUT_TEST_RADIUS 0.4f
#define CAR_SET_PED_OUT_SIDE_STAND_SPEED 0.1

// Being dragged out: the anim time (s) the ped and car unlink, and the jacker's anim time a bike rider falls at. Then
// CTaskSimpleSetPedAsAutoDriver's cruise speed, CTaskComplexGoToBoatSteeringWheel's retarget distance, and
// CTaskSimpleCreateCarAndGetIn's give-up time (ms) without a path node (its search has no cutoff: PF_HUGE_DIST)
#define SLOW_BE_DRAGGED_OUT_UNLINK_TIME 1.7f
#define BIKE_JACKED_DRAG_TIME 0.3f
#define GO_TO_BOAT_STEERING_WHEEL_TARGET_MOVED 0.2f

class CPointRoute;
class CTaskSimpleGoToPoint;
class CTaskUtilityLineUpPedWithCar;
class CPointRoute;
class CVehicle;

class CTaskComplexGoToCarDoorAndStandStill : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;
    static const float ms_fMaxSeekDistance;
    static const int ms_iMaxSeekTime;
    static const float ms_fSmallDistSq;

private:
    CVehicle* m_pTargetVehicle;
    int m_iMoveState;
    bool m_bIsDriver;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    float m_fMaxSeekDistance;
    int m_iMaxSeekTime;
    CTaskTimer m_timer;
    int m_iTargetDoor;
    CVector m_vTarget;
    int m_iTargetSeat;
    bool m_bTryingToEnterInWater;
    bool m_bAchievedTargetDoor;
    CPointRoute* m_RouteToDoor;

public:
    CTaskComplexGoToCarDoorAndStandStill(CVehicle* pTargetVehicle, const int iMoveState, const bool bIsDriver, const int iTargetSeat, const float fTargetRadius,
                                         const float fSlowDownDistance, const float fMaxSeekDistance, const int iMaxSeekTime);
    virtual ~CTaskComplexGoToCarDoorAndStandStill();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGoToCarDoorAndStandStill(m_pTargetVehicle, m_iMoveState, m_bIsDriver, m_iTargetSeat, m_fTargetRadius, m_fSlowDownDistance, m_fMaxSeekDistance,
                                                        m_iMaxSeekTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    int GetTargetDoor() const
    {
        return m_iTargetDoor;
    }
    void SetTargetDoor(int iTargetDoor)
    {
        m_iTargetDoor = iTargetDoor;
    }
    void SetTargetDoorPos(CVector& vecTarget)
    {
        m_vTarget = vecTarget;
    }
    const CVector& GetTargetDoorPos() const
    {
        return m_vTarget;
    }
    bool HasAchievedDoor() const
    {
        return m_bAchievedTargetDoor;
    }
    void SetTryingToEnterInWater()
    {
        m_bTryingToEnterInWater = true;
    }

private:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed) const;
    bool IsVehicleInRange(const CPed& ped) const;
    void ComputeRouteToDoor(const CPed& ped);
};

class CTaskSimpleCarAlign : public CTaskSimple
{
public:
    static const float ms_fMinHeightForJump;

private:
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    CVector m_vTargetDoorPos;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarAlign(CVehicle* pTargetVehicle, const CVector& vTargetDoorPos, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarAlign();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarAlign(m_pTargetVehicle, m_vTargetDoorPos, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_ALIGN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarAlignCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
    void FixHeading(CPed* pPed);
};

class CTaskSimpleCarOpenDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bQuitAfterOpeningDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;
    float m_fDoorStartRatio;

public:
    CTaskSimpleCarOpenDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility, const bool bQuitAfterOpeningDoor);
    virtual ~CTaskSimpleCarOpenDoorFromOutside();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarOpenDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility, m_bQuitAfterOpeningDoor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_OPEN_DOOR_FROM_OUTSIDE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarOpenDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void ComputeAnimID(int& animGroup, int& animID) const;
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarOpenLockedDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarOpenLockedDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarOpenLockedDoorFromOutside();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarOpenLockedDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_OPEN_LOCKED_DOOR_FROM_OUTSIDE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarOpenLockedDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
};

class CTaskSimplePickUpBike : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimplePickUpBike(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimplePickUpBike();
    virtual CTask* Clone() const
    {
        return new CTaskSimplePickUpBike(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_BIKE_PICK_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimPickUpBikeCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarCloseDoorFromInside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarCloseDoorFromInside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarCloseDoorFromInside();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarCloseDoorFromInside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_INSIDE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarCloseDoorFromInsideCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void ComputeAnimID(int& animGroupId, int& animId) const;
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarCloseDoorFromOutside : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarCloseDoorFromOutside(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarCloseDoorFromOutside();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarCloseDoorFromOutside(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_CLOSE_DOOR_FROM_OUTSIDE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarCloseDoorFromOutsideCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
    void ComputeAnimID(int& animGroupId, int& animId);
};

class CTaskSimpleCarGetIn : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CAnimBlendAssocationCallback m_cb;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarGetIn(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarGetIn();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarGetIn(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_GET_IN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarGetInCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarShuffle : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarShuffle(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarShuffle();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarShuffle(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SHUFFLE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarShuffleCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarWaitToSlowDown : public CTaskSimple
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iSlowType;

public:
    CTaskSimpleCarWaitToSlowDown(CVehicle* pTargetVehicle, const int iSlowType);
    // m_iSlowType's values
    enum
    {
        SLOW_ENOUGH_TO_STEP_OR_JUMP,
        SLOW_ENOUGH_TO_STEP,
        DONT_WAIT,
    };
    virtual ~CTaskSimpleCarWaitToSlowDown();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarWaitToSlowDown(m_pTargetVehicle, m_iSlowType);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
};

class CTaskSimpleCarWaitForDoorNotToBeInUse : public CTaskSimple
{
    // ComputeTarget reads m_iTargetDoor without an inline getter
    friend class CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse;

    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iTargetDoorOpposite;

public:
    CTaskSimpleCarWaitForDoorNotToBeInUse(CVehicle* pTargetVehicle, const int iTargetDoor, const int iTargetDoorOpposite);
    virtual ~CTaskSimpleCarWaitForDoorNotToBeInUse();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarWaitForDoorNotToBeInUse(m_pTargetVehicle, m_iTargetDoor, m_iTargetDoorOpposite);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_WAIT_FOR_DOOR_NOT_TO_BE_IN_USE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void CheckDoorsFreeOfPeds(const CVehicle& vehicle, const int iTargetDoor, bool& bQuit, bool& bWait);
    CVehicle* GetTargetVehicle() const
    {
        return m_pTargetVehicle;
    }
    int GetTargetDoor() const
    {
        return m_iTargetDoor;
    }
};

class CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse : public CTaskSimple
{
    CTaskSimpleGoToPoint* m_pTaskGoToPoint;
    CTaskSimpleCarWaitForDoorNotToBeInUse* m_pTaskWaitForDoor;

public:
    CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse(CVehicle* pTargetVehicle, const int iTargetDoor, const CVector& vTarget, const int iMoveState);
    virtual ~CTaskSimpleCarGoToPointNearDoorUntilDoorNotInUse();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GO_TO_POINT_NEAR_CAR_DOOR_UNTIL_DOOR_NOT_IN_USE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);

private:
    void ComputeTarget(CVector& vTarget) const;
};

class CTaskSimpleCarSetPedInAsPassenger : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;
    bool m_bWarpingInToCar;
    uint8 m_nDoorFlagsToClear;

public:
    CTaskSimpleCarSetPedInAsPassenger(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarSetPedInAsPassenger();
    virtual CTask* Clone() const
    {
        CTaskSimpleCarSetPedInAsPassenger* p = new CTaskSimpleCarSetPedInAsPassenger(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
        p->m_bWarpingInToCar = m_bWarpingInToCar;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_PASSENGER;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
    void SetIsWarpingPedIntoCar()
    {
        m_bWarpingInToCar = true;
    }
};

class CTaskSimpleCarSetPedInAsDriver : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    CTaskUtilityLineUpPedWithCar* m_pUtility;
    bool m_bWarpingInToCar;
    uint8 m_nDoorFlagsToClear;

public:
    CTaskSimpleCarSetPedInAsDriver(CVehicle* pTargetVehicle, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarSetPedInAsDriver();
    virtual CTask* Clone() const
    {
        CTaskSimpleCarSetPedInAsDriver* p = new CTaskSimpleCarSetPedInAsDriver(m_pTargetVehicle, m_pUtility);
        p->m_bWarpingInToCar = m_bWarpingInToCar;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    void SetIsWarpingPedIntoCar()
    {
        m_bWarpingInToCar = true;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleCarGetOut : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bHasDoorToOpen;
    CAnimBlendAssociation* m_pAnim;
    bool m_bIsUpsideDown;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarGetOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarGetOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarGetOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_GET_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarGetOutCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
    void ComputeAnimID(int& animGroupId, int& animId);
};

class CTaskSimpleCarJumpOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    float m_fStartCarSpeed;
    int m_iTargetDoor;
    uint8 m_nDoorFlagsToClear;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarJumpOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarJumpOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarJumpOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarJumpOutCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(const CPed* pPed);
    void ComputeAnimID(int& animGroupId, int& animId);
};

class CTaskSimpleCarForcePedOut : public CTaskSimple
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;

public:
    CTaskSimpleCarForcePedOut(CVehicle* pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskSimpleCarForcePedOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarForcePedOut(m_pTargetVehicle, m_iTargetDoor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_FORCE_PED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleCarSetPedOut : public CTaskSimple
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bSwitchOffEngine;
    bool m_bWarpingOutOfCar;
    bool m_bFallingOutOfCar;
    bool m_bKnockedOffBike;
    uint8 m_nDoorFlagsToClear;

public:
    CTaskSimpleCarSetPedOut(CVehicle* pTargetVehicle, const int iTargetDoor, const bool bSwitchOffEngine);
    virtual ~CTaskSimpleCarSetPedOut();
    virtual CTask* Clone() const
    {
        CTaskSimpleCarSetPedOut* p = new CTaskSimpleCarSetPedOut(m_pTargetVehicle, m_iTargetDoor, m_bSwitchOffEngine);
        p->m_bWarpingOutOfCar = m_bWarpingOutOfCar;
        p->m_bFallingOutOfCar = m_bFallingOutOfCar;
        p->m_bKnockedOffBike = m_bKnockedOffBike;
        p->m_nDoorFlagsToClear = m_nDoorFlagsToClear;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
    void SetIsWarpingPedOutOfCar()
    {
        m_bWarpingOutOfCar = true;
    }
    void SetIsFallingOutOfCar()
    {
        m_bFallingOutOfCar = true;
    }
    void SetKnockedOffBike()
    {
        m_bKnockedOffBike = true;
        m_bSwitchOffEngine = false;
    }
    void SetDoorFlagsToClear(const uint8 nDoorFlagsToClear)
    {
        m_nDoorFlagsToClear = nDoorFlagsToClear;
    }
    static void PositionPedOutOfCollision(CPed* pPed, CVehicle* pVehicle, int nDoor);
};

class CTaskSimpleCarSlowDragPedOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;
    bool m_bQuitAfterDraggingPedOut;

public:
    CTaskSimpleCarSlowDragPedOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility, const bool bQuitAfterDraggingPedOut);
    virtual ~CTaskSimpleCarSlowDragPedOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarSlowDragPedOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility, m_bQuitAfterDraggingPedOut);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SLOW_DRAG_PED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarSlowDragPedOutCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void ComputeAnimID(int& animGroup, int& animID) const;
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarSlowBeDraggedOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bDraggedBySelf;
    bool m_bFrontAnim;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarSlowBeDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility, const bool bDraggedBySelf);
    virtual ~CTaskSimpleCarSlowBeDraggedOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility, false);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SLOW_BE_DRAGGED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimCarSlowBeDraggedOutCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void ComputeAnimID(int& animGroup, int& animID) const;
    void StartAnim(const CPed* pPed);
};

class CTaskSimpleCarSetPedSlowDraggedOut : public CTaskSimple
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;

public:
    CTaskSimpleCarSetPedSlowDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskSimpleCarSetPedSlowDraggedOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarSetPedSlowDraggedOut(m_pTargetVehicle, m_iTargetDoor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_SET_PED_SLOW_DRAGGED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskComplexCarSlowBeDraggedOut : public CTaskComplex
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    bool m_bDraggedBySelf;
    CTaskUtilityLineUpPedWithCar* m_pTaskUtilityLineUpPedWithCar;

public:
    CTaskComplexCarSlowBeDraggedOut(CVehicle* pTargetVehicle, const int iTargetDoor, const bool bDraggedBySelf);
    virtual ~CTaskComplexCarSlowBeDraggedOut();
    virtual CTask* Clone() const
    {
        return new CTaskComplexCarSlowBeDraggedOut(m_pTargetVehicle, m_iTargetDoor, m_bDraggedBySelf);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType);
    void CreateTaskUtilityLineUpPedWithCar(CPed* pPed);
    void PrepareVehicleForPedExit(CPed* pPed);
    void PreparePedForVehicleExit(CPed* pPed);
};

class CTaskComplexCarSlowBeDraggedOutAndStandUp : public CTaskComplex
{
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;

public:
    CTaskComplexCarSlowBeDraggedOutAndStandUp(CVehicle* pTargetVehicle, const int iTargetDoor);
    virtual ~CTaskComplexCarSlowBeDraggedOutAndStandUp();
    virtual CTask* Clone() const
    {
        return new CTaskComplexCarSlowBeDraggedOutAndStandUp(m_pTargetVehicle, m_iTargetDoor);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT_AND_STAND_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);
};

class CTaskSimpleBikeJacked : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    AnimationId m_nFinishAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    int m_iDownTime;
    CPed* m_pDraggingPed;
    bool m_bWasDriver;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleBikeJacked(CVehicle* pTargetVehicle, const int iTargetDoor, const int iDownTime, CPed* pDraggingPed, const bool bWasDriver);
    virtual ~CTaskSimpleBikeJacked();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleBikeJacked(m_pTargetVehicle, m_iTargetDoor, m_iDownTime, m_pDraggingPed, m_bWasDriver);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_BIKE_JACKED;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimBikeHitCB(CAnimBlendAssociation* pAnim, void* pData);
};

class CTaskSimpleCarFallOut : public CTaskSimple
{
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;
    CVehicle* m_pTargetVehicle;
    int m_iTargetDoor;
    CTaskUtilityLineUpPedWithCar* m_pUtility;

public:
    CTaskSimpleCarFallOut(CVehicle* pTargetVehicle, const int iTargetDoor, CTaskUtilityLineUpPedWithCar* pUtility);
    virtual ~CTaskSimpleCarFallOut();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCarFallOut(m_pTargetVehicle, m_iTargetDoor, m_pUtility);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CAR_FALL_OUT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    static void FinishAnimFallOutCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void ComputeAnimID(int& animGroup, int& animID) const;
    void StartAnim(const CPed* pPed);
};

class CTaskComplexGoToBoatSteeringWheel : public CTaskComplex
{
    CVector m_vTargetPos;
    CVehicle* m_pTargetVehicle;
    bool m_bAchievedPoint;
    int m_iStartTime;

public:
    CTaskComplexGoToBoatSteeringWheel(CVehicle* pTargetVehicle);
    virtual ~CTaskComplexGoToBoatSteeringWheel();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGoToBoatSteeringWheel(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GO_TO_BOAT_STEERING_WHEEL;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    bool GetAchievedSteeringWheel() const
    {
        return m_bAchievedPoint;
    }

private:
    CTask* CreateSubTask(const int iSubTaskType);
    void ComputeTargetPos();
};

class CTaskComplexGetOnBoatSeat : public CTaskComplex
{
    CVehicle* m_pTargetVehicle;

public:
    CTaskComplexGetOnBoatSeat(CVehicle* pTargetVehicle);
    virtual ~CTaskComplexGetOnBoatSeat();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGetOnBoatSeat(m_pTargetVehicle);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GET_ON_BOAT_SEAT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

class CTaskSimpleWaitUntilPedIsOutCar : public CTaskSimple
{
    CPed* m_pTargetPed;
    bool m_bFirstTime;
    CVector m_vDir;

public:
    CTaskSimpleWaitUntilPedIsOutCar(CPed* pTargetPed, const CVector& vDir);
    virtual ~CTaskSimpleWaitUntilPedIsOutCar();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleWaitUntilPedIsOutCar(m_pTargetPed, m_vDir);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_WAIT_UNTIL_PED_OUT_CAR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return true;
    }
    virtual bool ProcessPed(CPed* pPed);
};
