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

// CTaskSimplePlayerOnFoot's weapon tuning (ProcessPlayerWeapon): the player's shooting accuracy with a weapon that can
// aim and with one that can't; the move blend ratio under which a stealth kill is readied, and the ready anim's blend
// past which a press is the kill; the fight's idle period (ms); the camera shot's height; the aim stick's push that
// breaks a lock-on; the free aim point's distance; the walk stick's push that ends the gun task; and how long the
// player's head follows the target (ms)
#define PLAYER_CANAIM_SHOOTING_ACCURACY 95
#define PLAYER_SHOOTING_ACCURACY 100
#define PLAYER_STEALTH_MAX_MOVE_BLEND 1.9f
#define PLAYER_STEALTH_READY_MIN_BLEND 0.5f
#define PLAYER_FIGHT_IDLE_PERIOD 2000
#define PLAYER_CAMERA_SHOT_HEIGHT 0.6f
#define PLAYER_FREE_AIM_DIST 5.0f
#define PLAYER_GUN_END_WALK_STICK 50.0f
#define PLAYER_WEAPON_LOOK_TIME 9999999

// The on-foot controls: the move blend ratio's most change a step (also the swim's), the walk stick's magnitude for
// each unit of the move blend ratio, the stick past which a fighting player runs away and a ducked one gets up to
// move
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

// CTaskSimpleSwim's control tuning: the mouse's heading and pitch differences scaled onto the stick, the dive angle's
// limit (degrees), the sprint energy kept under water, the move blend ratio's fall-off a step with the stick
// released, the move blend ratio from which the player swims breast stroke (and the swim stats count), the angle
// under which a roll, dive or torso angle snaps back to 0, and the breast stroke's sprint energy recovery rate
#define SWIM_MOUSE_STICK_SCALE 10.0f
#define SWIM_MAX_DIVE_ANGLE 80.0f
#define SWIM_UWATER_MIN_SPRINT_ENERGY 0.1f
#define SWIM_MOVE_BLEND_FALL_OFF 0.05f
#define SWIM_BREAST_MIN_MOVE_BLEND 0.5f
#define SWIM_MIN_RETURN_ANGLE 0.01f
#define SWIM_BREAST_SPRINT_RECOVER_RATE 0.5f

// ProcessControlAI: the distance a follower keeps from its target (1.5 plus 0 to 3 steps of 0.5), the distances past
// which a follower of a crawling leader and a fast swimmer crawl, the climb test every 128th frame (offset by the
// ped's seed), and the distance from a boat it climbs onto
#define SWIM_FOLLOW_DIST_MIN 1.5f
#define SWIM_FOLLOW_DIST_STEP 0.5f
#define SWIM_FOLLOW_DIST_RANDOM_MASK 3
#define SWIM_AI_CRAWL_DIST 2.0f
#define SWIM_CLIMB_TEST_FRAME_OFFSET 124
#define SWIM_CLIMB_TEST_FRAME_MASK 127
#define SWIM_CLIMB_ONTO_BOAT_DIST 1.0f

// ProcessSwimAnims: the depth under the surface at which a player starts under water, the water over the ped that ends
// a climb grab, the dive surface speeds that mark a dive from the idle and from a stroke, the underwater anim's blend
// that counts as blended in, the underwater anim's least speed, and a fast AI swimmer's crawl anim's top speed
#define SWIM_START_UWATER_DEPTH 2.0f
#define SWIM_CLIMB_GRAB_MAX_DEPTH 0.5f
#define SWIM_DIVE_FROM_IDLE_SPEED 2.0f
#define SWIM_DIVE_FROM_STROKE_SPEED 1.0f
#define SWIM_UWATER_BLENDED_IN 0.99f
#define SWIM_UWATER_MIN_ANIM_SPEED 0.7f
#define SWIM_AI_CRAWL_MAX_ANIM_SPEED 1.5f

// ProcessSwimmingResistance: the dive anim's sink speed, the share of the height between idle and crawl that a
// surfacing swimmer is held at, the dive surface speed's floor and its fall-off, and the lowest z a swimmer reaches
#define SWIM_DIVE_SINK_SPEED 0.1f
#define SWIM_SURFACING_HEIGHT_FRAC 0.75f
#define SWIM_SURFACE_SPEED_MIN 0.001f
#define SWIM_SURFACE_SPEED_DECAY 0.95f
#define SWIM_MAX_DEPTH 69.0f

// ProcessEffects: the ripples' place ahead of the ped (and above an AI ped), the wake's alpha, size and life, the
// hand's or foot's height from the ped's that splashes, an AI ped's bubble chance (%) and the divisor of the player's
// (the breath used, in %), the skin hierarchy node the bubbles start at, and the bubbles' alpha, size, life and rise
// speed.
// The particles' light multiplier and its limit are FxSystem.h's FX_LIGHT_MULT_FULL and FX_LIGHT_MULT_LIMIT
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
    static float SWIM_STOP_TIME;
    static float SWIM_DIVE_UNDER_ANGLE;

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
