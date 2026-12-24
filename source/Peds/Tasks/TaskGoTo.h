#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../World/PathFind.h"
#include "../Ped.h"
#include "Task.h"
#include "TaskAnims.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CEntity;
class CObject;
class CVehicle;
class CColSphere;
class CPed;

// the go-to tasks' look-at: past 3 units from the target (squared) a ped turns its head to a point 2 units ahead at
// head height, for 5 seconds
#define GOTO_IK_MIN_DIST_SQR 9.0f
#define GOTO_IK_LOOK_AHEAD_DIST 2.0f
#define GOTO_IK_HEAD_HEIGHT 0.61f
#define GOTO_IK_LOOK_TIME 5000

// CTaskSimpleGoTo's m_TargetSideFlags: which sides of the target the ped has been on, all four once it has circled it
#define GOTO_SIDE_SMALLER_X 1
#define GOTO_SIDE_LARGER_X 2
#define GOTO_SIDE_SMALLER_Y 4
#define GOTO_SIDE_LARGER_Y 8
#define GOTO_SIDE_ALL 15
#define GOTO_TARGET_HEIGHT_TOLERANCE 2.0f // the height within which the target counts as reached

// CTaskSimpleGoToPoint's ducking move speeds, CTaskComplexGoToPointAndStandStill's sprint distances and its stop
#define GOTO_DUCK_RUN_SPEED 1.1f
#define GOTO_DUCK_WALK_SPEED 0.75f
#define GOTO_NEVER_SPRINT_DIST 100000000.0f // a running ped's sprint distance, never reached
#define GOTO_SPRINT_DIST 10.0f
#define GOTO_STOP_MIN_EXTRACTED_SPEED 0.01f
#define GOTO_STOP_MIN_DIST 0.01f
#define GOTO_STOP_EXACTLY_STAND_TIME 2000

// CTaskComplexGoToPointAiming's and CTaskComplexFollowNodeRouteShooting's guns: the burst, the gun control's time and a
// one in 64 chance a frame to fire while aiming with an arm

// the point and node routes' corners: a turn sharper than 45 degrees slows the ped, by more and over a longer stretch
// when sprinting; and the slowest a route lets it go, above a walk
#define ROUTE_CORNER_MIN_DOT 0.707f
#define ROUTE_CORNER_SLOW_RANGE 1.707f
#define ROUTE_CORNER_SPRINT_SLOW_SCALE 3.0f
#define ROUTE_CORNER_SPRINT_SLOW_DIST 5.0f
#define ROUTE_CORNER_SPRINT_SPEEDUP_DIST 5.0f
#define ROUTE_CORNER_SLOW_SCALE 1.5f
#define ROUTE_CORNER_SLOW_DIST 4.0f
#define ROUTE_CORNER_SPEEDUP_DIST 4.0f

// the standard, cop, criminal and prostitute wanders' scans

// CTaskComplexGoToPointAnyMeans' wait before making the car, the door and entry-exit tasks', the slide's timeouts
#define GOTO_DOOR_TIMEOUT 1000
#define GOTO_DOOR_TARGET1_RADIUS 0.35f
#define GOTO_DOOR_TARGET2_RADIUS 0.2f

// CTaskComplexInvestigateDisturbance: the look (when the target is more than 45 degrees off) or
// duck, the turn, and the seek

class CTaskSimpleGoTo : public CTaskSimple
{
public:
    static const float ms_fTargetRadius;

protected:
    int m_iMoveState;
    CVector m_vTarget;
    float m_fTargetRadius;
    uint8 m_TargetSideFlags : 4;
    uint8 m_bDoingIK : 1;
    uint8 m_bNewTarget : 1;

public:
    CTaskSimpleGoTo(const int, const CVector&, const float);
    virtual ~CTaskSimpleGoTo();
    void SetTarget(const CVector& vTarget, const float fTargetRadius, const bool bForce)
    {
        if (bForce || m_vTarget != vTarget || m_fTargetRadius != fTargetRadius)
        {
            m_vTarget = vTarget;
            m_fTargetRadius = fTargetRadius;
            m_TargetSideFlags = 0;
            m_bNewTarget = true;
        }
    }
    void SetTargetRadius(float r)
    {
        m_fTargetRadius = r;
    }
    void SetMoveState(const int iMoveState)
    {
        m_iMoveState = iMoveState;
    }
    const CVector& GetTarget() const
    {
        return m_vTarget;
    }
    int GetMoveState() const
    {
        return m_iMoveState;
    }
    float GetTargetRadius() const
    {
        return m_fTargetRadius;
    }
    uint8 GetTargetSideFlags()
    {
        return m_TargetSideFlags;
    }
    void SetTargetSideFlags(uint8 sf)
    {
        m_TargetSideFlags = sf;
    }

protected:
    bool HasCircledTarget(CPed* pPed);
    void SetUpIK(CPed* pPed);
    void QuitIK(CPed* pPed);
};

class CTaskSimpleGoToPoint : public CTaskSimpleGoTo
{
    uint8 m_bSlowSmoothlyApproachTarget : 1;
    uint8 m_bAborting : 1;
    uint8 m_bSuccessful : 1;
    uint8 m_bMustOverShootTarget : 1;
    uint8 m_bDontCompleteThisFrame : 1;
    CVector m_vLastPedPos;

public:
    CTaskSimpleGoToPoint(const int, const CVector&, const float, const bool, const bool);
    virtual ~CTaskSimpleGoToPoint();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, m_bSlowSmoothlyApproachTarget, m_bMustOverShootTarget);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    bool WasTaskSuccessful()
    {
        return m_bSuccessful;
    }
    void SetDontCompleteThisFrame()
    {
        m_bDontCompleteThisFrame = true;
    }
};

class CTaskSimpleGoToPointFine : public CTaskSimpleGoTo
{
    float m_moveBlendRatio;

public:
    CTaskSimpleGoToPointFine(float, CVector, float, CEntity*);
    virtual ~CTaskSimpleGoToPointFine();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleGoToPointFine(m_moveBlendRatio, m_vTarget, m_fTargetRadius, NULL);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE;
    }
    void Finish(CPed* pPed);
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void SetTargetPos(CVector targetPos);
    void SetMoveRatio(float moveRatio);
    static float BaseRatio(eMoveState movestate);

private:
    void SetBlendedMoveAnim(CPed* pPed);
};

class CTaskSimpleAchieveHeading : public CTaskSimple
{
public:
    static const float ms_fHeadingTolerance;
    static const float ms_fHeadingChangeRateFrac;

private:
    float m_fDesiredHeading;
    float m_fHeadingChangeRateFrac;
    float m_fHeadingTolerance;
    uint8 m_bDoingIK : 1;

public:
    CTaskSimpleAchieveHeading(const float, const float, const float);
    virtual ~CTaskSimpleAchieveHeading();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleAchieveHeading(m_fDesiredHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void SetHeading(const float fDesiredHeading, const float fHeadingChangeRateFrac, const float fHeadingTolerance, const bool bForce)
    {
        if (bForce || m_fDesiredHeading != fDesiredHeading || m_fHeadingChangeRateFrac != fHeadingChangeRateFrac || m_fHeadingTolerance != fHeadingTolerance)
        {
            m_fDesiredHeading = fDesiredHeading;
            m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
            m_fHeadingTolerance = fHeadingTolerance;
        }
    }

private:
    void SetUpIK(CPed* pPed);
    void QuitIK(CPed* pPed);
};

class CEntity;

class CTaskComplexGoToPointAndStandStill : public CTaskComplex
{
public:
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;

protected:
    int m_iMoveState;
    CVector m_vTarget;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    uint8 m_bMustOverShootTarget : 1;
    uint8 m_bStopExactly : 1;
    uint8 m_bNewTarget : 1;
    uint8 m_bTrackingEntity : 1;
    uint8 m_bWasSuccessful : 1;

public:
    const CVector& GetTarget() const
    {
        return m_vTarget;
    }
    CTaskComplexGoToPointAndStandStill(const int, const CVector&, const float, const float, const bool, const bool);
    virtual ~CTaskComplexGoToPointAndStandStill();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_vTarget, m_fTargetRadius, m_fSlowDownDistance, m_bMustOverShootTarget, m_bStopExactly);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SetTarget(const CVector& vTarget, const float fTargetRadius = ms_fTargetRadius, const float fSlowDownDistance = ms_fSlowDownDistance, const bool bForce = false)
    {
        if (bForce || m_vTarget != vTarget || m_fTargetRadius != m_fTargetRadius || m_fSlowDownDistance != fSlowDownDistance)
        {
            m_vTarget = vTarget;
            m_fTargetRadius = fTargetRadius;
            m_fSlowDownDistance = fSlowDownDistance;
            m_bNewTarget = true;
        }
    }
    void SetMoveState(const int iMoveState)
    {
        m_iMoveState = iMoveState;
    }
    int GetMoveState() const
    {
        return m_iMoveState;
    }
    void SelectMoveState(CTaskSimpleGoToPoint* pGoToPoint, CPed* pPed, float fRunDistance, float fSprintDistance) const;
    void SetTrackingEntity(bool b)
    {
        m_bTrackingEntity = b;
    }
    bool WasTaskSuccessful()
    {
        return m_bWasSuccessful;
    }

protected:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed) const;
};

class CPointRoute;

class CTaskComplexFollowPointRoute : public CTaskComplex
{
public:
    static CPointRoute ms_pointRoute;
    // m_iMode's values: follow the route once, there and back once, there and back for ever, or round in a loop
    enum
    {
        TICKET_SINGLE,
        TICKET_RETURN,
        TICKET_SEASON,
        TICKET_LOOP,
    };
    static const float ms_fTargetRadius;
    static const float ms_fSlowDownDistance;

private:
    int m_iMode;
    int m_iRouteTraversals;
    int m_iMoveState;
    float m_fTargetRadius;
    float m_fSlowDownDistance;
    CPointRoute* m_pRoute;
    int m_iProgress;
    uint32 m_bMustOvershootTarget : 1;
    uint32 m_bNewRoute : 1;
    uint32 m_bStandStillAfterMove : 1;
    uint32 m_bUseBlending : 1;
    uint32 m_bWillSlowDown : 1;
    uint32 m_bSlowingDown : 1;
    uint32 m_bSpeedingUp : 1;
    float m_SpeedDecreaseDistance;
    float m_SpeedIncreaseDistance;
    float m_SpeedDecreaseAmt;
    float m_SpeedIncreaseAmt;

public:
    CTaskComplexFollowPointRoute(const int, const CPointRoute&, const int, const float, const float, const bool, const bool, const bool);
    virtual ~CTaskComplexFollowPointRoute();
    virtual CTask* Clone() const
    {
        return new CTaskComplexFollowPointRoute(m_iMoveState, *m_pRoute, m_iMode, m_fTargetRadius, m_fSlowDownDistance, m_bMustOvershootTarget, m_bUseBlending,
                                                m_bStandStillAfterMove);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_FOLLOW_POINT_ROUTE;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SetRoute(const CPointRoute& route, const float fTargetRadius, const float fSlowDownDistance, const bool bForce);

private:
    int GetSubTaskType();
    CTask* CreateSubTask(const int iTaskType, CPed* pPed);
    int CalcGoToTaskType(CPed* pPed, int iSubTaskType);
    float CalcBlendRatio(CPed* ped, bool slowing);
    CVector GetLastWaypoint(CPed* ped);
    CVector GetNextWaypoint(CPed* ped);
};

class CColSphere;

class CTaskComplexGotoDoorAndOpen : public CTaskComplex
{
    CObject* m_pDoor;
    CVector m_target1;
    CVector m_target2;
    CTaskTimer m_timer;
    uint8 m_bDoor : 1;
    uint8 m_bOpenedDoor : 1;
    uint8 m_bDoorWasLocked : 1;
    uint8 m_bPlayerControlDisabled : 1;

public:
    CTaskComplexGotoDoorAndOpen(CObject*);
    CTaskComplexGotoDoorAndOpen(const CVector&, const CVector&);
    virtual ~CTaskComplexGotoDoorAndOpen();
    virtual CTask* Clone() const;
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

class CEntryExit;

class CTaskComplexGoToPointAndStandStillTimed : public CTaskComplexGoToPointAndStandStill
{
public:
    static const int ms_iTime;

private:
    int m_iTime;
    CTaskTimer m_timer;

public:
    CTaskComplexGoToPointAndStandStillTimed(const int, const CVector&, const float, const float, const int);
    virtual ~CTaskComplexGoToPointAndStandStillTimed();
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* Clone() const
    {
        return new CTaskComplexGoToPointAndStandStillTimed(m_iMoveState, m_vTarget, m_fTargetRadius, m_fSlowDownDistance, m_iTime);
    }
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    virtual void StopTimer(const CEvent* pEvent);
};

class CTaskComplexTurnToFaceEntityOrCoord : public CTaskComplex
{
    CEntity* m_pEntity;
    bool m_bFacingEntity;
    CVector m_vTarget;
    float m_fHeadingChangeRateFrac;
    float m_fHeadingTolerance;

public:
    CTaskComplexTurnToFaceEntityOrCoord(CEntity*, const float, const float);
    CTaskComplexTurnToFaceEntityOrCoord(const CVector&, const float, const float);
    virtual ~CTaskComplexTurnToFaceEntityOrCoord();
    virtual CTask* Clone() const
    {
        if (m_bFacingEntity)
            return new CTaskComplexTurnToFaceEntityOrCoord(m_pEntity, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
        return new CTaskComplexTurnToFaceEntityOrCoord(m_vTarget, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    float ComputeTargetHeading(CPed* pPed) const;
};

class CTaskSimpleSlideToCoord : public CTaskSimpleRunNamedAnim
{
public:
    static const float ms_fPosAccuracy;
    static const float ms_fHeadingAccuracy;

private:
    CVector m_vPos;
    float m_fHeading;
    float m_fSpeed;
    uint8 m_bFirstTime : 1;
    uint8 m_bRunningAnim : 1;
    int m_iTimer;

public:
    CTaskSimpleSlideToCoord(const CVector&, const float, const float);
    CTaskSimpleSlideToCoord(const CVector&, const float, const float, const char*, const char*, const int32, const float, const bool, const int);
    virtual ~CTaskSimpleSlideToCoord();
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* Clone() const
    {
        if (m_bRunningAnim)
            return new CTaskSimpleSlideToCoord(m_vPos, m_fHeading, m_fSpeed, m_animName, m_animGroupName, m_flags, m_fBlendDelta, m_bRunInSequence, m_iTime);
        else
            return new CTaskSimpleSlideToCoord(m_vPos, m_fHeading, m_fSpeed);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SLIDE_TO_COORD;
    }
    virtual bool ProcessPed(CPed* pPed);
};
