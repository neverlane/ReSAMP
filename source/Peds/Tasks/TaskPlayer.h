#pragma once

#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "Task.h"
#include "TaskTypes.h"

class CEntity;
class CEvent;
class CPed;
class CPlayerPed;
class FxSystem_c;

// CTaskSimplePlayerOnFoot, times in ms
#define PLAYER_CANAIM_SHOOTING_ACCURACY 95
#define PLAYER_SHOOTING_ACCURACY 100
#define PLAYER_STEALTH_MAX_MOVE_BLEND 1.9f
#define PLAYER_STEALTH_READY_MIN_BLEND 0.5f
#define PLAYER_FIGHT_IDLE_PERIOD 2000
#define PLAYER_CAMERA_SHOT_HEIGHT 0.6f
#define PLAYER_FREE_AIM_DIST 5.0f
#define PLAYER_GUN_END_WALK_STICK 50.0f
#define PLAYER_WEAPON_LOOK_TIME 9999999

#define PLAYER_MOVE_BLEND_ACCEL 0.07f
#define PLAYER_STICK_PER_MOVE_BLEND 60.0f
#define FIGHTER_RUNAWAY_STICK 0.5f
#define PLAYER_DUCK_STAND_UP_STICK 0.5f

class CTaskSimplePlayerOnFoot : public CTaskSimple
{
public:
    int32 m_nPlayerIdlesAnimBlock;
    uint32 m_nLastFrameProcessed;
    uint32 m_nFightIdleMoveCount;
    float m_fControlSprint;
    CEntity* m_lastLookAtEntity;
    CTaskSimplePlayerOnFoot();
    virtual ~CTaskSimplePlayerOnFoot();
    virtual CTask* Clone() const
    {
        return new CTaskSimplePlayerOnFoot();
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void ProcessPlayerWeapon(CPlayerPed* pPlayerPed);
    void PlayerControlZelda(CPlayerPed* pPlayerPed, const bool bMoveOnly);

private:
    void PlayerControlZeldaWeapon(CPlayerPed* pPlayerPed);
    void PlayerControlFighter(CPlayerPed* pPlayerPed);
    void PlayerControlDucked(CPlayerPed* pPlayerPed);
};

enum eSwimStates
{
    SWIM_IDLE,
    SWIM_BREAST,
    SWIM_CRAWL,
    SWIM_DIVE,
    SWIM_UNDERWATER,
    SWIM_JUMP,
    SWIM_JUST_ENTERED_WATER,
};

#define SWIM_MOUSE_STICK_SCALE 10.0f
#define SWIM_MAX_DIVE_ANGLE 80.0f
#define SWIM_UWATER_MIN_SPRINT_ENERGY 0.1f
#define SWIM_MOVE_BLEND_FALL_OFF 0.05f
#define SWIM_BREAST_MIN_MOVE_BLEND 0.5f
#define SWIM_MIN_RETURN_ANGLE 0.01f
#define SWIM_BREAST_SPRINT_RECOVER_RATE 0.5f

// the climb test runs every 128th frame, offset by the ped's seed
#define SWIM_FOLLOW_DIST_MIN 1.5f
#define SWIM_FOLLOW_DIST_STEP 0.5f
#define SWIM_FOLLOW_DIST_RANDOM_MASK 3
#define SWIM_AI_CRAWL_DIST 2.0f
#define SWIM_CLIMB_TEST_FRAME_OFFSET 124
#define SWIM_CLIMB_TEST_FRAME_MASK 127
#define SWIM_CLIMB_ONTO_BOAT_DIST 1.0f

#define SWIM_START_UWATER_DEPTH 2.0f
#define SWIM_CLIMB_GRAB_MAX_DEPTH 0.5f
#define SWIM_DIVE_FROM_IDLE_SPEED 2.0f
#define SWIM_DIVE_FROM_STROKE_SPEED 1.0f
#define SWIM_UWATER_BLENDED_IN 0.99f
#define SWIM_UWATER_MIN_ANIM_SPEED 0.7f
#define SWIM_AI_CRAWL_MAX_ANIM_SPEED 1.5f

#define SWIM_DIVE_SINK_SPEED 0.1f
#define SWIM_SURFACING_HEIGHT_FRAC 0.75f
#define SWIM_SURFACE_SPEED_MIN 0.001f
#define SWIM_SURFACE_SPEED_DECAY 0.95f
#define SWIM_MAX_DEPTH 69.0f

// CTaskSimpleSwim::ProcessEffects, chances in %
#define SWIM_RIPPLE_FWD_OFFSET 0.4f
#define SWIM_AI_RIPPLE_HEIGHT 0.5f
#define SWIM_WAKE_ALPHA 0.2f
#define SWIM_WAKE_SIZE 0.4f
#define SWIM_WAKE_LIFE 0.5f
#define SWIM_STROKE_SPLASH_HEIGHT 0.05f
#define SWIM_AI_BUBBLE_CHANCE 5
#define SWIM_PLAYER_BUBBLE_CHANCE_DIV 3.0f
#define SWIM_BUBBLE_NODE 3
#define SWIM_BUBBLE_ALPHA 0.25f
#define SWIM_BUBBLE_SIZE 0.3f
#define SWIM_BUBBLE_LIFE 0.5f
#define SWIM_BUBBLE_RISE_SPEED 2.0f

class CTaskSimpleSwim : public CTaskSimple
{
public:
    void SetSwimSpeed(float fSpeed)
    {
        m_fControlSpeed = fSpeed;
    }
    bool m_bAddedIdleAnim;
    bool m_bAnimsReferenced;
    int16 m_nSwimState;
    AnimationId m_nSwimAnim;
    float m_fControlSpeed;
    CVector m_vecTargetPos;
    CPed* m_pTargetPed;
    float m_fDiveAngle;
    float m_fRollAngle;
    float m_fPitchTorso;
    float m_fRollTorso;
    float m_fDiveSurfaceSpeed;
    CEntity* m_pClimbEnt;
    CVector m_vecEdge;
    float m_fEdgeHeading;
    uint8 m_nEdgeSurfaceType;
    float fDistanceOffset;
    static constexpr float SWIM_STOP_TIME = 15.0f;
    static constexpr float SWIM_DIVE_UNDER_ANGLE = -35.0f;

private:
    float m_fStopTimer;
    uint32 m_nSwimTimer;
    FxSystem_c* m_pFxSys;
    bool m_playedDiveSplash;

public:
    CTaskSimpleSwim(const CVector* pTargetPos, CPed* pTargetPed);
    virtual ~CTaskSimpleSwim();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSwim(&m_vecTargetPos, m_pTargetPed);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SWIM;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void SetStopTimer(float fTime)
    {
        m_fStopTimer = fTime;
    }
    float AddToStopTimer(float fTime)
    {
        return m_fStopTimer += fTime;
    }
    void SetTargetPos(CVector& vecTarget)
    {
        m_vecTargetPos = vecTarget;
    }
    void SetPlayerSwimToTarget(CVector& vecTarget, uint32 nTime)
    {
        m_vecTargetPos = vecTarget;
        m_nSwimTimer = nTime;
    }
    void ApplyRollAndPitch(CPed* pPed);

private:
    void ProcessControlInput(CPlayerPed* pPlayerPed);
    void ProcessControlAI(CPed* pPed);
    void ProcessSwimAnims(CPed* pPed);
    void ProcessSwimmingResistance(CPed* pPed);
    void ProcessEffects(CPed* pPed);
    void CreateFxSystem(CPed* pPed, rw::Matrix* pMat);
    void DestroyFxSystem();
};
