#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../Core/_types.h"
#include "../Ped.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CColModel;
class CPtrList;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CObject;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;
class CEvent;
class CPlayerPed;
class CTask;
class FxSystem_c;

// CTaskSimpleGetUp's tuning: damage more than three frames old doesn't stop the get-up, the ped counts as fallen down
// until three quarters of the anim, the stuck-under-car test runs every 8th frame (offset by the ped's seed), and a
// ped under a car while the player's controls are off takes enough damage to kill it
#define GETUP_DAMAGE_MAX_AGE_FRAMES 3.0f
#define GETUP_FALLEN_DOWN_ANIM_FRAC 0.75f
#define GETUP_CAR_TEST_FRAME_OFFSET 5
#define GETUP_CAR_TEST_FRAME_MASK 7
#define GETUP_UNDER_CAR_DAMAGE 1000.0f

class CTaskSimpleGetUp : public CTaskSimple
{
    bool m_bHasPedGotUp;
    bool m_bIsFinished;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleGetUp();
    virtual ~CTaskSimpleGetUp();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleGetUp();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GET_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    bool HasPedGotUp() const
    {
        return m_bHasPedGotUp;
    }
    CAnimBlendAssociation* GetAnim()
    {
        return m_pAnim;
    }
    static void FinishAnimGetUpCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    bool StartAnim(CPed* pPed);
};

class CTaskComplexGetUpAndStandStill : public CTaskComplex
{
public:
    CTaskComplexGetUpAndStandStill();
    virtual ~CTaskComplexGetUpAndStandStill();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGetUpAndStandStill();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GET_UP_AND_STAND_STILL;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType);
};

// CTaskSimpleFall's anims: a knocked-up player's tumble starts after 80% of the fall anim and loops while it's blended
// in over 0.3, the fall anim plays three times as fast once the ped lands, and the bike fall-back anim starts 0.4 in
#define FALL_TUMBLE_START_ANIM_FRAC 0.8f
#define FALL_TUMBLE_MIN_BLEND 0.3f
#define FALL_LANDED_ANIM_SPEED 3.0f
#define FALL_BIKE_FALLBACK_START_TIME 0.4f

class CTaskSimpleFall : public CTaskSimple
{
public:
    static const float ms_fFallingLoopStart;
    static const float ms_fFallingLoopEnd;

private:
    bool m_bIsFinished;
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    CAnimBlendAssociation* m_pAnim;
    uint32 m_nPauseLength;
    uint32 m_nPauseCountdown;

public:
    CTaskSimpleFall(const AnimationId, const AssocGroupId, uint32);
    virtual ~CTaskSimpleFall();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleFall(m_animID, m_animGroup, m_nPauseLength);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_FALL;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    CAnimBlendAssociation* GetAnim()
    {
        return m_pAnim;
    }
    bool GetIsFinished()
    {
        return m_bIsFinished;
    }
    static void FinishAnimFallCB(CAnimBlendAssociation* pAnim, void* pData);
    void SetDownTime(const int nPauseLength)
    {
        m_nPauseCountdown = nPauseLength;
        m_nPauseLength = nPauseLength;
    }

private:
    bool StartAnim(CPed* pPed);
    void ProcessFall(CPed* pPed);
};

class CTaskComplexFallAndGetUp : public CTaskComplex
{
    AnimationId m_animID;
    AssocGroupId m_animGroup;
    int m_iDownTime;

public:
    CTaskComplexFallAndGetUp(const AnimationId, const AssocGroupId, const int);
    CTaskComplexFallAndGetUp(const int, const int);
    virtual ~CTaskComplexFallAndGetUp();
    virtual CTask* Clone() const
    {
        return new CTaskComplexFallAndGetUp(m_animID, m_animGroup, m_iDownTime);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SetDownTime(const int iDownTime);

private:
    CTask* CreateSubTask(const int iSubTaskType);
};

// CTaskComplexInAirAndLand's landings: falling to death, a drop faster than 0.1 a step lands with the high-impact anim;
// from the fall anim, a fall speed past 0.4 knocks the ped down for 700 ms; a player with a move blend ratio over 1.5
// and the stick held lands running. The margin under
// the stretch-grab height below which an edge found in the air is pulled up onto at once
#define IN_AIR_LAND_IMPACT_SPEED 0.1f
#define IN_AIR_LAND_FALL_SPEED 0.4f
#define IN_AIR_LAND_FALL_DOWN_TIME 700
#define IN_AIR_LAND_RUN_BLEND_RATIO 1.5f
#define IN_AIR_STRETCH_GRAB_MARGIN 0.3f

class CTaskComplexInAirAndLand : public CTaskComplex
{
    uint8 m_bIsJumping;
    uint8 m_bIsFallingToDeath;
    uint8 m_bDisableClimb;

public:
    CTaskComplexInAirAndLand(bool, bool);
    virtual ~CTaskComplexInAirAndLand();
    virtual CTask* Clone() const
    {
        return new CTaskComplexInAirAndLand(m_bIsJumping, m_bIsFallingToDeath);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND;
    }
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void DisableClimb()
    {
        m_bDisableClimb = true;
    }
    bool IsClimbDisabled()
    {
        return m_bDisableClimb;
    }
};

// CTaskSimpleInAir's tuning: the fall scream's delay (ms) and speed (units a second, the step's speed times 50), the
// ground probe's depth and the height above the ground that counts as landed, the drop speed that switches to the
// fall anim, how long a stalled jump is pushed (ms), and the speeds a jumping player needs to test for a climb
#define IN_AIR_FALL_SCREAM_DELAY 500
#define IN_AIR_FALL_SCREAM_SPEED 20.0f
#define IN_AIR_GROUND_TEST_DEPTH 4.0f
#define IN_AIR_LAND_HEIGHT 1.3f
#define IN_AIR_FALL_ANIM_SPEED 0.1f
#define IN_AIR_MAX_PUSH_TIME 1000
#define IN_AIR_CLIMB_MAX_FALL_SPEED 0.2f
#define IN_AIR_CLIMB_MIN_SPEED_2D 0.05f

class CTaskSimpleInAir : public CTaskSimple
{
    // CTaskComplexInAirAndLand::CreateNextSubTask reads m_pAnim
    friend class CTaskComplexInAirAndLand;

public:
    static int ms_iNumStuckFallingFramesBeforeQuitting;
    static float ms_fMaxStuckVelocity;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;

private:
    CAnimBlendAssociation* m_pAnim;
    float m_fFallVel;
    uint8 m_bIsJumping : 1;
    uint8 m_bIsFallingToDeath : 1;
    uint8 m_bTumbleWhilstFalling : 1;
    int m_iNumStuckFrames;
    CTaskTimer m_FallScreamTimer;
    CEntity* m_pClimbEnt;

public:
    CTaskSimpleInAir(bool, bool, bool);
    virtual ~CTaskSimpleInAir();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, m_bTumbleWhilstFalling);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_IN_AIR;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    CEntity* HasPedFoundEdge() const
    {
        return m_pClimbEnt;
    }
    static void DeleteInAirAnimCB(CAnimBlendAssociation* pAnim, void* pData);
};

// CTaskSimpleLand's move anims reset when it ends (walk, run and sprint), and a sprinting player's landing anim speed
#define LAND_NUM_MOVE_ANIMS 3
#define LAND_SPRINT_ANIM_SPEED 2.0f

class CTaskSimpleLand : public CTaskSimple
{
    CAnimBlendAssociation* m_pAnim;
    AnimationId m_animID;
    uint8 m_bIsFinished : 1;
    uint8 m_bDontPlayAnim : 1;
    uint8 m_bFirstTime : 1;

public:
    CTaskSimpleLand(const AnimationId);
    virtual ~CTaskSimpleLand();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleLand(m_animID);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_LAND;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimLandCB(CAnimBlendAssociation* pAnim, void* pData);
    bool LeftFootLanded();
    bool RightFootLanded();
};

// CTaskComplexFallToDeath's tuning: the drop speed below which the ped lands without impact, the speed that counts
// as stopped, and how far past the edge CalcFall's chest and shin tests reach
#define FALL_TO_DEATH_IMPACT_SPEED 0.1f
#define FALL_TO_DEATH_STOPPED_SPEED 0.01f
#define FALL_TO_DEATH_PAST_EDGE_DIST 0.7f

class CTaskComplexFallToDeath : public CTaskComplex
{
public:
    static float ms_NearEdgeDist;
    static float ms_FallVerticalDistance;
    static float ms_PedChestHeightOffset;
    static float ms_PedShinHeightOffset;
    static float ms_NoRailingVerticalForce;
    static float ms_OverRailingVerticalForce;
    static float ms_LateralForceMagnitude;

private:
    CVector m_NudgeVec;
    AnimationId m_KnockedBackAnimID;
    AnimationId m_DeathAnimID;
    uint8 m_NudgeDir;
    uint8 m_bReadyToDie : 1;
    uint8 m_bDying : 1;
    uint8 m_bLandedWithImpact : 1;
    uint8 m_bFallingOverRailing : 1;
    uint8 m_bTumbleWhilstFalling : 1;

public:
    CTaskComplexFallToDeath(const int, const CVector&, bool, bool);
    virtual ~CTaskComplexFallToDeath();
    static bool CalcFall(CPed* pPed, int& iFallDir, bool& bOverRailing);
    virtual CTask* Clone() const
    {
        return new CTaskComplexFallToDeath(m_NudgeDir, m_NudgeVec, m_bFallingOverRailing, m_bTumbleWhilstFalling);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_FALL_TO_DEATH;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
};

// CTaskSimpleJump's tuning: the wall test's sphere (ahead of and above the ped's head sphere, and its radius); the
// head test's lift and shrunk sphere radius, and the ped's own sphere radius put back after it; the move anim blend
// that sets the launch anim's phase, and the offset from the move anim's phase
#define JUMP_WALL_TEST_FWD_OFFSET 0.25f
#define JUMP_WALL_TEST_HEIGHT_OFFSET 0.25f
#define JUMP_WALL_TEST_RADIUS 0.25f
#define JUMP_HEAD_TEST_HEIGHT 0.75f
#define JUMP_HEAD_TEST_SPHERE_RADIUS 0.3f
#define JUMP_PED_SPHERE_RADIUS 0.35f // the ped col model's sphere radius
#define JUMP_MOVE_ANIM_MIN_BLEND 0.3f
#define JUMP_LAUNCH_PHASE_OFFSET 0.367f

class CTaskSimpleJump : public CTaskSimple
{
public:
    static const float ms_fMinJumpSpeed;
    static const float ms_fRunJumpSpeed;
    static const float ms_fSprintJumpSpeed;
    static const float ms_fPedJumpForce;
    static const float ms_fPlayerPedJumpForce;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    CEntity* m_pClimbEnt;

private:
    bool m_bIsFinished;
    bool m_bHasHitHead;
    bool m_bFacingWall;
    bool m_bHasPedJumped;
    bool m_bForceEdgeSearch;
    bool m_bUsePlayerLaunchForce;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleJump(const bool);
    virtual ~CTaskSimpleJump();
    virtual CTask* Clone() const
    {
        CTaskSimpleJump* p = new CTaskSimpleJump(m_bForceEdgeSearch);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_JUMP;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    void SetUsePlayerLaunchForce(const bool b)
    {
        m_bUsePlayerLaunchForce = b;
    }
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimLaunchCB(CAnimBlendAssociation* pAnim, void* pData);
    bool HasPedJumped() const
    {
        return m_bHasPedJumped;
    }
    bool HasPedHitHead() const
    {
        return m_bHasHitHead;
    }
    CEntity* HasPedFoundEdge() const
    {
        return m_pClimbEnt;
    }

private:
    bool StartLaunchAnim(CPed* pPed);
    void Launch(CPed* pPed);
    bool HasPedHitHead(CPed* pPed);
};

class CTaskComplexJump : public CTaskComplex
{
    int32 m_nForceClimb;
    bool m_bUsePlayerLaunchForce;

public:
    // m_nForceClimb's values: no climbing, climb if an edge is found, always try to climb
    enum
    {
        CLIMB_DISABLE = -1,
        CLIMB_OK,
        CLIMB_FORCE,
    };

    CTaskComplexJump(int32);
    virtual ~CTaskComplexJump();
    virtual CTask* Clone() const
    {
        CTaskComplexJump* p = new CTaskComplexJump(m_nForceClimb);
        p->m_bUsePlayerLaunchForce = m_bUsePlayerLaunchForce;
        return p;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_JUMP;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SetUsePlayerLaunchForce(const bool b)
    {
        m_bUsePlayerLaunchForce = b;
    }

private:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);
};

enum eClimbHeights
{
    CLIMB_NOT_READY,
    CLIMB_GRAB,
    CLIMB_PULLUP,
    CLIMB_STANDUP,
    CLIMB_FINISHED,
    CLIMB_VAULT,
    CLIMB_FINISHED_V,
};

// CTaskSimpleClimb's tuning: the drop speed after an abort; how fast a train may move and still be climbed; getting
// to the hold position (the squared distance that counts as there, the fraction of the gap closed a step, the speed
// cap, the time limits in ms, while playing and while idle, and the push away on giving up); the move speed after
// standing up; the drop after a vault (the probe's depth, tenths of a unit, the drop
// when there's no ground, and the drop past which the camera looks down); the idle hold's camera margin
#define CLIMB_ABORT_FALL_SPEED 0.05f
#define CLIMB_TRAIN_MAX_SPEED 0.1f
#define CLIMB_TARGET_NEAR_DIST_SQR 0.1f
#define CLIMB_TARGET_APPROACH_FRAC 0.25f
#define CLIMB_TARGET_MAX_SPEED 0.2f
#define CLIMB_GET_TO_POS_TIMEOUT 1000
#define CLIMB_IDLE_GET_TO_POS_TIMEOUT 500
#define CLIMB_INVALID_PUSH_FORCE 0.1f
#define CLIMB_STANDUP_FWD_SPEED 0.05f
#define CLIMB_STANDUP_FALL_SPEED 0.01f
#define CLIMB_VAULT_FALL_TEST_DEPTH 3.0f
#define CLIMB_VAULT_FALL_SCALE 10.0f
#define CLIMB_VAULT_FALL_NO_GROUND 20
#define CLIMB_VAULT_FALL_DROP_MIN 8
#define CLIMB_HOLD_IDLE_BETA_MARGIN 0.2f
// TestForClimb's heading when there's no room to stand at the edge, and CTaskSimpleInAir's test for it
#define CLIMB_NO_ROOM_HEADING 9999.9f
#define CLIMB_NO_ROOM_HEADING_TEST 1000.0f
// ScanToGrab's first target, far ahead of the ped; the edge normal's horizontal parts below which it's flat, and the
// least dot product with the ped's forward vector for an edge it faces
#define CLIMB_SCAN_TARGET_DIST 10.0f
#define CLIMB_EDGE_NORMAL_FLAT_LIMIT 0.05f
#define CLIMB_EDGE_FACING_MIN_DOT 0.3f
// CreateColModel's four col models: their sphere counts and radii
#define CLIMB_COL_NUM_SPHERES 22
#define CLIMB_COL_SPHERE_RADIUS 0.4f
#define CLIMB_STANDUP_COL_NUM_SPHERES 7
#define CLIMB_STANDUP_COL_SPHERE_RADIUS 0.35f
#define CLIMB_VAULT_COL_NUM_SPHERES 6
#define CLIMB_VAULT_COL_SPHERE_RADIUS 0.3f
#define CLIMB_FIND_EDGE_COL_NUM_SPHERES 16
#define CLIMB_FIND_EDGE_COL_SPHERE_RADIUS 0.3f

class CTaskSimpleClimb : public CTaskSimple
{
public:
    static float ms_fMinForStretchGrab;

private:
    bool m_bIsFinished;
    bool m_bChangeAnimation;
    bool m_bChangePosition;
    bool m_bForceClimb;
    bool m_bInvalidClimb;
    int8 m_nHeightForAnim;
    int8 m_nHeightForPos;
    uint8 m_nSurfaceType;
    int8 m_nFallAfterVault;
    float m_fHandholdHeading;
    CVector m_vecHandholdPos;
    CEntity* m_pClimbEnt;
    int16 m_nGetToPosCounter;
    CAnimBlendAssociation* m_pAnim;
    static float ms_fHangingOffsetHorz;
    static float ms_fHangingOffsetVert;
    static float ms_fAtEdgeOffsetHorz;
    static float ms_fAtEdgeOffsetVert;
    static float ms_fStandUpOffsetHorz;
    static float ms_fStandUpOffsetVert;
    static float ms_fVaultOffsetHorz;
    static float ms_fVaultOffsetVert;
    static CColModel ms_ClimbColModel;
    static CColModel ms_StandupColModel;
    static CColModel ms_VaultColModel;
    static CColModel ms_FindEdgeColModel;

public:
    CTaskSimpleClimb(CEntity*, const CVector&, float, uint8, int8, const bool);
    virtual ~CTaskSimpleClimb();
    static void Shutdown();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleClimb(m_pClimbEnt, m_vecHandholdPos, m_fHandholdHeading, m_nSurfaceType, m_nHeightForAnim, m_bForceClimb);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CLIMB;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void DeleteAnimClimbCB(CAnimBlendAssociation* pAnim, void* pData);
    void GetCameraTargetPos(CPed* pPed, CVector& vecTarget);
    void GetCameraStickModifier(CPed* pPed, float& fAlpha, float& fBeta, float& fStickAlpha, float& fStickBeta);
    bool GetSkipLegCollision()
    {
        return m_nHeightForPos == CLIMB_GRAB || m_nHeightForPos == CLIMB_PULLUP || m_nHeightForPos == CLIMB_STANDUP || m_nHeightForPos == CLIMB_VAULT;
    }
    static CEntity* TestForClimb(CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch);
    bool TestForVault(CPed* pPed, CVector& vecHoldPos, float fHoldHeading);
    bool TestForStandUp(CPed* pPed, CVector& vecHoldPos, float fHoldHeading);
    bool WasInvalidClimb()
    {
        return m_bInvalidClimb;
    }
    static CEntity* ScanToGrab(CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch, bool bTestStandup, bool bTestDropOtherSide,
                               CVector* pAbsPos);
    static CEntity* ScanToGrabSectorList(CPtrList& list, CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch, bool bTestStandup,
                                         bool bTestDropOtherSide);
    static bool CreateColModel();

private:
    void StartAnim(CPed* pPed);
    void StartSpeech(CPed* pPed) const;
};

// CTaskSimpleJetPack's tuning: a dying ped's strafe limit; the strafe that lifts the ped off the ground; the strafe's
// build-up and decay a step; the keyboard thrust angle's fraction of the maximum and the move blend ratio's scale back
// to the stick's (60 / 128); the lock-on target's keep-away range (and its growth with height), its least range and
// push; the move blend ratio's rise a step; the hover's brake reduction; the fade distance above the height limit;
// the jet pack model's turn on the spine; the nozzles' maximum angle, their wobble while hovering and their strafe
// angle; the effects' offset below the nozzles and their key time's change a frame
#define JETPACK_DEAD_STRAFE_LIMIT 3.0f
#define JETPACK_STRAFE_LIFT_MIN 0.1f
#define JETPACK_STRAFE_RATE 0.1f
#define JETPACK_STRAFE_DECAY_RATE 0.05f
#define JETPACK_STICK_THRUST_ANGLE_FRAC 0.75f
#define JETPACK_BLEND_RATIO_TO_STICK 0.46875f
#define JETPACK_LOCKON_RANGE 3.0f
#define JETPACK_LOCKON_RANGE_PER_HEIGHT 0.2f
#define JETPACK_LOCKON_MIN_RANGE 0.1f
#define JETPACK_LOCKON_PUSH 3.0f
#define JETPACK_MOVE_BLEND_ACCEL 0.07f
#define JETPACK_STOP_FORCE_REDUCE 0.75f
#define JETPACK_HEIGHT_LIMIT_FADE 20.0f
#define JETPACK_ROT_ANGLE 90.0f // about JETPACK_ROT_AXIS, in degrees
#define JETPACK_NOZZLE_MAX_ANGLE 90.0f
#define JETPACK_NOZZLE_WOBBLE_ANGLE 45.0f
#define JETPACK_NOZZLE_STRAFE_ANGLE 45.0f
#define JETPACK_FX_NOZZLE_OFFSET 0.15f
#define JETPACK_FX_KEY_TIME_STEP 0.1f

class CTaskSimpleJetPack : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bAddedIdleAnim;
    bool m_bAnimsReferenced;
    bool m_bAttackButtonPressed;
    bool m_bSwitchedWeapons;
    int8 m_nThrustStop;
    int8 m_nThrustFwd;
    float m_fThrustStrafe;
    float m_fThrustAngle;
    float m_fLegSwingFwd;
    float m_fLegSwingSide;
    float m_fLegTwist;
    float m_fLegSwingFwdSpeed;
    float m_fLegSwingSideSpeed;
    CVector m_vecOldSpeed;
    float m_fOldHeading;
    rw::Clump* m_pJetPackClump;
    CAnimBlendAssociation* m_pAnim;
    CVector m_vecTargetPos;
    float m_fCruiseHeight;
    int32 m_nHoverTime;
    uint32 m_nStartHover;
    CEntity* m_pTargetEnt;
    FxSystem_c* m_pFxSysL;
    FxSystem_c* m_pFxSysR;
    float m_fxKeyTime;
    static float THRUST_NOMINAL;
    static float THRUST_FULL;
    static float THRUST_STRAFE;
    static float THRUST_STOP;
    static float THRUST_MAX_ANGLE;
    static float THRUST_MOVE_DAMPING;
    static float JETPACK_TURN_RATE;
    static float JETPACK_ANGLE_RATE;
    static float LEG_SWING_MAX_ANGLE;
    static float LEG_SWING_DELTA_V_MULT;
    static float LEG_SWING_GRAVITY_MULT;
    static float LEG_SWING_DAMP_FRAC;

public:
    CTaskSimpleJetPack(const CVector*, float, int32, CEntity*);
    virtual ~CTaskSimpleJetPack();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleJetPack(&m_vecTargetPos, m_fCruiseHeight, m_nHoverTime, m_pTargetEnt);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_JETPACK;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void ApplyRollAndPitch(CPed* pPed);
    void RenderJetPack(CPed* pPed);
    rw::Clump* PlaceJetPack(CPed* pPed);
    // not going down: the flames flared up to full while it slowed the fall or sat on the ground
    int8 GetThrust()
    {
        return m_nThrustFwd > 0 || m_fThrustStrafe != 0.0f;
    }
    void DropJetPack(CPed* pPed);

private:
    void ProcessControlInput(CPlayerPed* pPlayerPed);
    bool ProcessAnims(CPed* pPed);
    void ProcessThrust(CPed* pPed);
    void DoJetPackEffect(CPed* pPed);
    // ray traced lights: the flames' light, before the frame's lights are gathered, from where the nozzles were drawn
    void AddJetPackLight(CPed* pPed);
    void StopJetPackEffect();
};

// CTaskComplexStuckInAir's subtasks: the stand-still's and the fall's times (ms), and the flee's point (half a unit
// behind and to one side), safe distance and time (ms)
#define STUCK_IN_AIR_STAND_STILL_TIME 5000
#define STUCK_IN_AIR_DOWN_TIME 1000

class CTaskComplexStuckInAir : public CTaskComplex
{
public:
    CTaskComplexStuckInAir();
    virtual ~CTaskComplexStuckInAir();
    virtual CTask* Clone() const
    {
        return new CTaskComplexStuckInAir();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_STUCK_IN_AIR;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);

private:
    CTask* CreateSubTask(const int iSubTaskType, CPed* pPed);
};

class CTaskComplexClimb : public CTaskComplexJump
{
public:
    CTaskComplexClimb() : CTaskComplexJump(1) {}
    virtual ~CTaskComplexClimb() {}
    virtual CTask* Clone() const
    {
        return new CTaskComplexClimb();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_CLIMB;
    }
};
