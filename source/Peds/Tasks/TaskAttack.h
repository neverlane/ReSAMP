#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Audio/AEBasicDefinitions.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../Weapons/WeaponInfo.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CColModel;
class CColSphere;
class CCollisionData;
class CEntity;
class CObject;
class CPed;
class CPlayerPed;
class CVector2D;
class CVehicle;

// the attack tasks' tuning, times in ms and distances in metres (a _SQR is a squared distance)
// shared: an anim counts as blended in past ATTACK_ANIM_BLENDED_IN; a player aims through the camera to this range,
// from a gun this high above the ped; the AI's burst length, pause, seek time and seek period; a melee attacker that has
// paused this long gives up
#define ATTACK_ANIM_BLENDED_IN 0.9f
#define ATTACK_CAM_TARGET_RANGE 20.0f
#define ATTACK_GUN_HEIGHT 0.7f
// tMeleeComboSet's per-move arrays: one entry for each eMeleeAttacks move, MATTACK_1 to MATTACK_MOVING
#define MELEE_NUM_ATTACKS 5
// CTaskSimpleFight: the longest idle period, the chainsaw's step back from its fire time, the facing a block needs,
// strike damage, the blocked hit's volume drop (dB) and a double hit's second delay, the hit and miss noise levels,
// blood, sparks and punch impacts, the damage scales for cars and objects, the pushes on objects, the objects looked
// for round a strike, a long strike's step forward, the player's attack 3 roll and the ground target's margins
#define FIGHT_MAX_IDLE_PERIOD 60000
#define FIGHT_CHAINSAW_REWIND_TIME 0.01f
// the chainsaw's strike period at 30 fps (a rewind frame then a strike frame)
#define FIGHT_CHAINSAW_STRIKE_PERIOD_MS 67
#define FIGHT_BLOCK_MIN_FACING_DOT 0.3f // an attacker less in front breaks the block
#define FIGHT_ADRENALINE_STRIKE_DAMAGE 50.0f
#define FIGHT_PLAYER_MIN_MOVE 0.1f // the player's fight movement below this stops the move anims
#define FIGHT_BLOCKED_HIT_VOLUME_DROP 9.0f
#define FIGHT_DOUBLE_HIT_SECOND_DELAY_MULT 2.8f
#define FIGHT_NUM_BLOOD 8
#define FIGHT_NUM_BLOOD_WEAPON 16 // a bat's, knife's, club's, sword's or chainsaw's
#define FIGHT_BLOOD_WEAPON_SPEED_MULT 1.5f
#define FIGHT_CHAINSAW_NUM_SPARKS 32
#define FIGHT_CHAINSAW_SPARK_SPREAD 0.3f
#define FIGHT_CHAINSAW_CAR_DAMAGE_MULT .00075f // per unit of the car's mass
#define FIGHT_CAR_DAMAGE_MULT .01f             // per unit of the car's mass
#define FIGHT_NUM_PUNCH_IMPACTS 4
#define FIGHT_OBJECT_DAMAGE_MULT 10.0f
#define FIGHT_OBJECT_UNPUSHABLE_DAMAGE_MULT 99.9f // an object this high isn't pushed
#define FIGHT_OBJECT_PUSH_FORCE 0.5f
#define FIGHT_POOL_BALL_PUSH_FORCE 0.1f
#define FIGHT_MAX_CLOSE_OBJECTS 16
#define FIGHT_CLOSE_OBJECTS_RANGE 5.0f
#define FIGHT_LONG_STRIKE_STEP 1.5f // times the move's radius
#define FIGHT_GROUND_TARGET_SIDE_MARGIN 0.2f
#define FIGHT_GROUND_TARGET_FWD_MARGIN 0.4f
#define FIGHT_GROUND_TARGET_TORSO_DROP 0.2f // a torso this far below the attacker is on the ground
// CTaskSimpleFightingControl: the collision events' abort test, the default shoot rate (as an int and as the float
// rates are scaled by), the next attack's random time, the shuffle and side step rolls and the range tests
// CTaskSimpleUseGun: no countdown running, the arms' ids for the IK, the pistol whip's fight idle period and head
// height, the blend tests, the dead target's dot, the move control, the look time and the arm's cull distance
#define USE_GUN_NO_COUNTDOWN 0xff
#define USE_GUN_RIGHT_ARM 0
#define USE_GUN_LEFT_ARM 1
#define USE_GUN_WHIP_IDLE_PERIOD 20000
#define USE_GUN_FIRE_ANIM_BLENDED_IN 0.99f
#define USE_GUN_DEAD_TARGET_BELOW_DOT 0.8f
#define USE_GUN_MOVE_MAX_ACCEL 0.07f // per time step
#define USE_GUN_PISTOL_WHIP_MAX_HEAD_HEIGHT 1.5f
#define USE_GUN_MIN_MOVE 0.1f
#define USE_GUN_STANCE_BLENDED_IN 0.95f
#define USE_GUN_SIDE_MOVE 0.75f
#define USE_GUN_PAD_WALK_THRESHOLD 50.0f
#define USE_GUN_IK_ANIM_BLENDED_IN 0.98f
#define USE_GUN_LOOK_TIME 9999999
#define USE_GUN_POINT_ARM_CULL_DIST 100.0f
// CTaskSimpleGunControl: the use gun task's countdowns, no attack time set, the burst length from the shoot rate, the
// next attack's random time and the range it backs off inside
// CTaskSimpleThrowControl
#define THROW_MAX_BUTTON_TIME 533
#define THROW_HIGH_RANGE_SQR 100.0f // a target further away gets the high throw
// CTaskSimpleBeHitWhileMoving, CTaskSimpleBeHit and CTaskSimpleChoking
#define BE_HIT_HARD_HIT_POWER 5
#define CHOKING_MIN_TIME 1000
#define CHOKING_MAX_TIME 2000
#define CHOKING_ANIM_MIN_SPEED 0.75f
#define CHOKING_TIRED_MIN_TIME 8000
#define CHOKING_TIRED_MAX_TIME 12000
#define CHOKING_RESTART_ANIM_MIN_SPEED 0.8f
#define CHOKING_RESTART_ANIM_MAX_SPEED 1.1f
// CTaskComplexReactToAttack
// CTaskComplexKillPedOnFoot and its stealth and melee tasks
// CTaskComplexKillPedOnFootArmed: cover, ducking, strafing, seeking, the leader's firing line and the line of sight
// CTaskSimpleGangDriveBy
#define GANG_DRIVEBY_LOS_CHECK_START_TIME 1000 // the first check's random delay
#define GANG_DRIVEBY_RELOAD_ATTACK_TIME 2000
#define GANG_DRIVEBY_MIN_ATTACK_TIME 200
#define GANG_DRIVEBY_ATTACK_TIME_PER_PERCENT 100
#define GANG_DRIVEBY_SHOT_CLEARANCE 0.2f // past the car's bounding box
#define GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC 0.1f
// CTaskComplexDestroyCarMelee and CTaskComplexDestroyCarArmed
// CTaskComplexRoadRage: the weapon given (rolls out of 100), the cruise speed back in the car and the chase
// CTaskComplexKillPedGroupOnFoot, CTaskSimpleStealthKill and CTaskComplexSeekCoverUntilTargetDead
#define STEALTH_KILL_ANIM_WAIT_TIME 10000

typedef struct
{
    AssocGroupId nAnimGroup;
    float fGroupRange;
    float aFireTime[MELEE_NUM_ATTACKS];
    float aComboTime[MELEE_NUM_ATTACKS];
    float aRadius[MELEE_NUM_ATTACKS];
    float aGroundLoopStart;
    float aBlockLoopStart;
    float aBlockLoopEnd;
    uint8 aHitLevel[MELEE_NUM_ATTACKS];
    uint8 aDamage[MELEE_NUM_ATTACKS];
    tAudioEvent aHitSound[MELEE_NUM_ATTACKS];
    tAudioEvent aAltHitSound[MELEE_NUM_ATTACKS];
    uint16 nFlags;
} tMeleeComboSet;

// tMeleeComboSet::nFlags, read as hex from melee.dat
#define MCOMBO_FLAG_ATTACK_2 0x1 // the set has a second attack
#define MCOMBO_FLAG_ATTACK_3 0x2 // and a third
#define MCOMBO_FLAG_GROUND_ATTACK 0x4
#define MCOMBO_FLAG_MOVING_ATTACK 0x8
#define MCOMBO_FLAG_HIT_FALL 0x10      // << the move: that attack knocks the target down
#define MCOMBO_FLAG_BLOCK 0x200        // the set has its own block anim (else UNARMED_1's)
#define MCOMBO_FLAG_IDLE 0x400         // and its own idle
#define MCOMBO_FLAG_NO_HIT_FALL 0x1000 // << the move (MATTACK_1-3)

enum eMeleeCombo
{
    MCOMBO_IDLE,
    MCOMBO_MOVE,
    MCOMBO_BLOCK,
    MCOMBO_END,
    MCOMBO_UNARMED_1,
    MCOMBO_UNARMED_2,
    MCOMBO_UNARMED_3,
    MCOMBO_UNARMED_4,
    MCOMBO_BBALLBAT,
    MCOMBO_KNIFE,
    MCOMBO_GOLFCLUB,
    MCOMBO_SWORD,
    MCOMBO_CHAINSAW,
    MCOMBO_DILDO,
    MCOMBO_FLOWERS,
    MCOMBO_KICK_STD,
    MCOMBO_PISTOL_WHIP,
    MCOMBO_NUM,
};

enum eMeleeCommand
{
    MCOMMAND_IDLE,
    MCOMMAND_END_SLOW,
    MCOMMAND_BLOCK,
    MCOMMAND_MOVE_FWD,
    MCOMMAND_MOVE_LEFT,
    MCOMMAND_MOVE_BACK,
    MCOMMAND_MOVE_RIGHT,
    MCOMMAND_SHUFFLE_FWD,
    MCOMMAND_SHUFFLE_LEFT,
    MCOMMAND_SHUFFLE_BACK,
    MCOMMAND_SHUFFLE_RIGHT,
    MCOMMAND_ATTACK_1,
    MCOMMAND_ATTACK_2,
    MCOMMAND_ATTACK_3,
    MCOMMAND_ATTACK_4,
    MCOMMAND_END_QUICK,
    MCOMMAND_END_RUNAWAY,
    MCOMMAND_END_SPRINTAWAY,
    MCOMMAND_END_DUCK,
    MCOMMAND_STEALTH_KILL,
};

enum eMeleeAttacks
{
    MATTACK_1,
    MATTACK_2,
    MATTACK_3,
    MATTACK_GROUND,
    MATTACK_MOVING,
};

enum eMeleeHitLevel
{
    MHIT_LEVEL_HIGH,
    MHIT_LEVEL_LOW,
    MHIT_LEVEL_GROUND,
    MHIT_LEVEL_BEHIND,
    MHIT_LEVEL_HIGH_LONG,
    MHIT_LEVEL_LOW_LONG,
    MHIT_LEVEL_GROUND_LONG,
    MHIT_LEVEL_NUM,
};

class CTaskSimpleFight : public CTaskSimple
{
    friend class CTaskSimpleUseGun; // its ProcessPed strikes with a temporary fight task
public:
    static tMeleeComboSet m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
    static CVector m_aHitOffset[MHIT_LEVEL_NUM];
    static CColModel m_sStrikeColModel;
    static CCollisionData m_sStrikeColData;
    static CColSphere m_sStrikeSpheres[1];

private:
    bool m_bIsFinished;
    bool m_bIsInControl;
    bool m_bAnimsReferenced;
    AssocGroupId m_nRequiredAnimGroup;
    uint16 m_nIdlePeriod;
    uint16 m_nIdleCounter;
    int8 m_nContinueStrike;
    int8 m_nChainCounter;
    CEntity* m_pTargetEntity;
    CAnimBlendAssociation* m_pAnim;
    CAnimBlendAssociation* m_pIdleAnim;

public:
    int8 m_nComboSet;
    int8 m_nCurrentMove;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    // when the chainsaw may strike again, so it strikes at the 30 fps rate
    uint32 m_nNextChainsawStrikeTime;
    CTaskSimpleFight(CEntity*, int, uint32);
    virtual ~CTaskSimpleFight();
    static void Shutdown()
    {
        m_sStrikeColData.m_pSphereArray = NULL;
        m_sStrikeColModel.m_pColData = NULL;
    }
    virtual CTask* Clone() const
    {
        return new CTaskSimpleFight(m_pTargetEntity, m_nLastCommand, m_nIdlePeriod);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_FIGHT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    bool ControlFight(CEntity* pTargetEntity, int8 nCommand);
    int8 GetCurrentCombo() const
    {
        return m_nComboSet;
    }
    float GetAttackRange() const
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].fGroupRange;
    }
    int8 GetCurrentMove() const
    {
        return m_nCurrentMove;
    }
    AssocGroupId GetAnimGroup()
    {
        return m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
    }
    bool GetHitFallFlagSet()
    {
        return (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags & (MCOMBO_FLAG_HIT_FALL << m_nCurrentMove)) ? true : false;
    }
    bool GetNoHitFallFlagSet()
    {
        return m_nCurrentMove <= MATTACK_3 &&
               (m_aComboData[m_nComboSet - MCOMBO_UNARMED_1 < 0 ? 0 : m_nComboSet - MCOMBO_UNARMED_1].nFlags & (MCOMBO_FLAG_NO_HIT_FALL << m_nCurrentMove)) != 0;
    }
    int8 GetCurrentCommand() const
    {
        return m_nLastCommand;
    }
    float GetStrikeDamage(CPed* pPed);
    bool BeHitWhileBlocking(CPed* pPed, CPed* pAttacker, int8 nAttackCombo, int8 nAttackMove);
    static float GetBaseAttackRange()
    {
        return m_aComboData[MCOMBO_UNARMED_1 - MCOMBO_UNARMED_1].fGroupRange;
    }
    static eMeleeCombo GetComboType(char* pComboName);
    static void LoadMeleeData();
    static uint8 GetHitLevel(const char* pString);
    static int16 GetHitSound(const int32 nHitSound);

private:
    void StartAnim(CPed* pPed, int nNewMove);
    int8 GetAvailableComboSet(CPed* pPed, int8 nNextCommand);
    void SetPlayerMoveAnim(CPlayerPed* pPlayerPed);
    CPed* FightHitPed(CPed* pPed, CPed* pHitPed, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType);
    void FightHitObj(CPed* pPed, CObject* pHitObj, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType, uint8 nColSurfaceType);
    uint8 FightStrike(CPed* pPed, CVector& vec);
    int16 ChooseAttackPlayer(CPed* pPed);
    bool FindTargetOnGround(CPed* pPed);

public:
    static void FinishMeleeAnimCB(CAnimBlendAssociation* pAnim, void* pData);
    void FightSetUpCol(float fRadius);
    void FightHitCar(CPed* pPed, CVehicle* pHitCar, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType, uint8 nColSurfaceType);
};

enum eGunCommand
{
    GCOMMAND_NONE,
    GCOMMAND_AIM,
    GCOMMAND_FIRE,
    GCOMMAND_FIREBURST,
    GCOMMAND_RELOAD,
    GCOMMAND_PISTOLWHIP,
    GCOMMAND_END_LEISURE,
    GCOMMAND_END_NOW,
};

// CTaskSimpleGunControl's firing tasks
enum eFiringTasks
{
    FTASK_AIM,
    FTASK_FIRE_1_BURST,
    FTASK_FIRE_1_THEN_AIM,
    FTASK_FIRE_RANDOM_BURSTS,
    FTASK_FIRE_CLIP,
    FTASK_FIRE_CONTINUOUS,
    FTASK_END,
};

class CTaskSimpleUseGun : public CTaskSimple
{
public:
    static float WEAPON_RE_AIM_RATE;

private:
    bool m_bIsFinished;
    bool m_bIsInControl;
    bool m_bMoveControl;
    bool m_bFiredGun;
    uint8 m_nFireGunThisFrame;
    bool m_bSkipAim;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    CVector2D m_vecMoveCommand;
    CEntity* m_pTargetEntity;
    CVector m_vecCoords;
    CAnimBlendAssociation* m_pAnim;
    CWeaponInfo* m_pWeaponInfo;
    int16 m_nBurstLength;
    int16 m_nBurstShots;
    uint8 m_nCountDownFrames;
    bool m_armIkInUse;
    bool m_lookIkInUse;
    bool m_bAimImmediate;
    bool m_bLHandNext; // a twin's continuous fire's next shot from the left hand
    bool m_bBlockedLOS;

public:
    CTaskSimpleUseGun(CEntity*, CVector, int8, int16, bool);
    virtual ~CTaskSimpleUseGun();
    void Reset(CPed* pPed, CEntity* pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength);
    virtual CTask* Clone() const
    {
        return new CTaskSimpleUseGun(m_pTargetEntity, m_vecCoords, m_nLastCommand, m_nBurstLength, m_bAimImmediate);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_USE_GUN;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    bool ControlGun(CPed* pPed, CEntity* pTargetEntity, int8 nCommand);
    bool PlayerPassiveControlGun();
    bool ControlGunMove(CVector2D* pMoveVec);
    void SetBurstLength(int16 nBurstLength)
    {
        m_nBurstLength = nBurstLength;
    }
    virtual bool SetPedPosition(CPed* pPed);
    CWeaponInfo* GetWeaponInfo()
    {
        return m_pWeaponInfo;
    }
    int8 GetCurrentCommand() const
    {
        return m_nLastCommand;
    }
    bool IsLineOfSightBlocked() const
    {
        return m_bBlockedLOS;
    }
    void StartCountDown(const uint8 nNumIdleFrames, const bool bMax)
    {
        if (bMax)
            m_nCountDownFrames = MIN(m_nCountDownFrames, nNumIdleFrames);
        else
            m_nCountDownFrames = nNumIdleFrames;
        m_bFiredGun = false;
    }
    bool GetDoneFiring() const
    {
        return m_bFiredGun && m_nLastCommand != GCOMMAND_FIRE && m_nLastCommand != GCOMMAND_FIREBURST;
    }
    bool GetIsFiring() const
    {
        return m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST;
    }
    bool GetIsReloading() const
    {
        return m_nLastCommand == GCOMMAND_RELOAD && m_pAnim;
    }
    CAnimBlendAssociation* GetAnim()
    {
        return m_pAnim;
    }
    bool GetIsFinished() const
    {
        return m_bIsFinished;
    }
    void ClearAnim(CPed* pPed);
    static bool RequirePistolWhip(CPed* pPed, CEntity* pTargetEnt);
    void AbortIK(CPed* pPed);
    bool GetSkipAim() const
    {
        return m_bSkipAim;
    }
    static void FinishGunAnimCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(CPed* pPed);
    void SetMoveAnim(CPed* pPed);
    void RemoveStanceAnims(CPed* pPed, float fBlendDelta);
    void FireGun(CPed* pPed, bool bLHand);
    void AimGun(CPed* pPed);
};

class CTaskSimpleThrowProjectile : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartThrowFinished;
    bool m_bButtonReleased;
    CAnimBlendAssociation* m_pAnim;
    CEntity* m_pTargetEntity;
    CVector m_vecTargetPos;
    int32 m_nButtonCounter;

public:
    CTaskSimpleThrowProjectile(CEntity*, CVector);
    virtual ~CTaskSimpleThrowProjectile();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_THROW;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    bool ControlThrow(bool bButtonReleased, CEntity* pEntity, CVector* pVecCoords);
    static void FinishAnimThrowProjectileCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(CPed* pPed);
};

class CTaskSimpleChoking : public CTaskSimple
{
    CPed* m_pAttacker;
    CAnimBlendAssociation* m_pAnim;
    uint32 m_nTimeRemaining;
    uint32 m_nTimeStarted;
    bool m_bIsTeargas;
    bool m_bIsFinished;

public:
    CTaskSimpleChoking(CPed*, bool);
    virtual ~CTaskSimpleChoking();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleChoking(m_pAttacker, m_bIsTeargas);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_CHOKING;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void UpdateChoke(CPed* pPed, CPed* pAttacker, bool isTeargas);
    static void DeleteAnimChokeCB(CAnimBlendAssociation* pAnim, void* pData);
};

class CTaskSimpleBeHit : public CTaskSimple
{
    CPed* m_pAttacker;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    AnimationId m_nAnimId;
    AssocGroupId m_nAnimGroup;
    const ePedPieceTypes m_eHitZone;
    int m_nHitPower;
    int m_nDirn;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleBeHit(CPed*, const ePedPieceTypes, const int, const int);
    virtual ~CTaskSimpleBeHit();
    virtual CTask* Clone() const
    {
        CTaskSimpleBeHit* pTask = new CTaskSimpleBeHit(m_pAttacker, m_eHitZone, m_nDirn, m_nHitPower);
        pTask->AnimAdded(m_nAnimId, m_nAnimGroup, m_bAnimAdded);
        return pTask;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_BE_HIT;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void AnimAdded(AnimationId nAnimId, AssocGroupId nAnimGroup, bool bAnimAdded)
    {
        m_nAnimId = nAnimId;
        m_nAnimGroup = nAnimGroup;
        m_bAnimAdded = bAnimAdded;
    }
    static void FinishAnimBeHitCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void StartAnim(CPed* pPed);
};

enum eDrivebyStyle
{
    DRIVEBY_FIXED_LHS,
    DRIVEBY_FIXED_RHS,
    DRIVEBY_START_FROM_LHS,
    DRIVEBY_START_FROM_RHS,
    DRIVEBY_AI_SIDE,
    DRIVEBY_FIXED_FWD,
    DRIVEBY_FIXED_BAK,
    DRIVEBY_AI_FWD_BAK,
    DRIVEBY_AI_ALL_DIRN,
};

class CTaskSimpleGangDriveBy : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bAnimsReferenced;
    bool m_bSeatRHS;
    bool m_bInRangeToShoot;
    bool m_bInWeaponRange;
    bool m_bReachedAbortRange;
    bool m_bFromScriptCommand;
    int8 m_nNextCommand;
    int8 m_nLastCommand;
    int8 m_nBurstShots;
    int8 m_nDrivebyStyle;
    int8 m_nFrequencyPercentage;
    int8 m_nFakeShootDirn;
    int16 m_nAttackTimer;
    uint32 m_nLOSCheckTime;
    float m_fAbortRange;
    AnimationId m_nRequiredAnim;
    AssocGroupId m_nRequiredAnimGroup;
    CAnimBlendAssociation* m_pAnim;
    CWeaponInfo* m_pWeaponInfo;
    static float ANIM_LOOP_START;
    static float ANIM_LOOP_END;
    static float ANIM_LOOP_FIRE;

public:
    CTaskSimpleGangDriveBy(float, int8, int8, bool);
    virtual ~CTaskSimpleGangDriveBy();
    virtual CTask* Clone() const
    {
        CTaskSimpleGangDriveBy* p = new CTaskSimpleGangDriveBy(m_fAbortRange, m_nFrequencyPercentage, m_nDrivebyStyle, m_bSeatRHS);
        p->m_bFromScriptCommand = m_bFromScriptCommand;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimGangDriveByCB(CAnimBlendAssociation* pAnim, void* pData);
    void SetFromScriptCommand(const bool b)
    {
        m_bFromScriptCommand = b;
    }
    void FireGun(CPed* pPed);

private:
    void PlayerTarget(CPed* pPed);
    bool ManageAnim(CPed* pPed);
    void AimGun(CPed* pPed);
};

class CTaskSimpleStealthKill : public CTaskSimple
{
    bool m_bAttacker;
    CPed* m_pOtherPed;
    AssocGroupId m_nAnimGroup;
    bool m_bIsFinished;
    bool m_bAnimAdded;
    CAnimBlendAssociation* m_pAnim;
    uint32 m_nWaitForAnimCounter;

public:
    CTaskSimpleStealthKill(bool, CPed*, AssocGroupId);
    virtual ~CTaskSimpleStealthKill();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleStealthKill(m_bAttacker, m_pOtherPed, m_nAnimGroup);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_STEALTH_KILL;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static void FinishAnimStealthKillCB(CAnimBlendAssociation* pAnim, void* pData);
    const bool GetIsAttacker() const
    {
        return m_bAttacker;
    }
    const AssocGroupId GetAnimGroup() const
    {
        return m_nAnimGroup;
    }

private:
    void ManageAnim(CPed* pPed);
};

class CTaskSimpleGunControl : public CTaskSimple
{
    bool m_bIsFinished;
    CEntity* m_pTargetEntity;
    CVector m_vecTargetPos;
    CVector m_vecMoveTarget;
    int32 m_nDuration;
    int16 m_nBurstLength;
    int8 m_nFiringTask;
    float m_fAttackFreq;
    uint32 m_nNextAttackTime;
    bool m_bFirstTime;
    bool m_bBlockedLOS;
    bool m_bAimImmediate;
    static uint32 DEFAULT_GUN_ATTACK_PERIOD;

public:
    CTaskSimpleGunControl(CEntity*, const CVector*, const CVector*, int8, int16, int32);
    virtual ~CTaskSimpleGunControl();
    virtual CTask* Clone() const
    {
        CTaskSimpleGunControl* p = new CTaskSimpleGunControl(m_pTargetEntity, &m_vecTargetPos, &m_vecMoveTarget, m_nFiringTask, m_nBurstLength, m_nDuration);
        p->m_bAimImmediate = m_bAimImmediate;
        return p;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_GUN_CTRL;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    void SetAimImmediate(const bool b)
    {
        m_bAimImmediate = b;
    }
    bool IsLineOfSightBlocked()
    {
        return m_bBlockedLOS;
    }
    void ChangeFiringTask(int8 nFiringTask, CEntity* pTargetEntity, CVector* pTargetPos, CVector* pMoveTarget);
};

class CTaskSimpleSetCharIgnoreWeaponRangeFlag : public CTaskSimple
{
    bool m_bIgnoreRange;

public:
    CTaskSimpleSetCharIgnoreWeaponRangeFlag(const bool bIgnoreRange) : CTaskSimple(), m_bIgnoreRange(bIgnoreRange) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleSetCharIgnoreWeaponRangeFlag(m_bIgnoreRange);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_SET_CHAR_IGNORE_WEAPON_RANGE_FLAG;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
    {
        return false;
    }
    virtual bool ProcessPed(CPed* pPed);
};

class CTaskSimpleThrowControl : public CTaskSimple
{
    bool m_bIsFinished;
    bool m_bStartedThrowTask;
    CEntity* m_pTargetEntity;
    CVector m_vecTargetPos;

public:
    CTaskSimpleThrowControl(CEntity*, const CVector*);
    virtual ~CTaskSimpleThrowControl(); // vtable 0
    virtual CTask* Clone() const
    {
        return new CTaskSimpleThrowControl(m_pTargetEntity, &m_vecTargetPos);
    } // vtable 2
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_THROW_CTRL;
    } // vtable 5
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent); // vtable 7
    virtual bool ProcessPed(CPed* pPed);                                               // vtable 9
};
