#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../Core/_types.h"
#include "../Ped.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlock;
class CEntity;
class CObject;
class CPed;
class CTaskUtilityLineUpPedWithCar;
class CVehicle;

// CTaskComplexFacial's pause between expressions, how long a chewing ped chews and the chance (out of 100) that a ped
// chews
#define FACIAL_PAUSE_TIME 5000
#define FACIAL_CHEW_TIME 5000
#define FACIAL_CHEW_CHANCE 70 // a ped chews if the 0 to 100 roll is above it

// CTaskSimpleHoldEntity's m_nOrientateFlags: only 0x10 is tested (the entity takes the bone's whole matrix and turns
// with the hand); without it, it keeps the ped's matrix turned by m_fHeadingOffset
#define HOLD_ENTITY_ORIENTATE_PED 1
#define HOLD_ENTITY_ORIENTATE_BONE 0x10

// DropEntity: a thrown entity's extra speed, along the ped's forward (a random range), right (either way) and up
// axes, and the quiet sound a stealable one makes when the player throws it
#define HOLD_ENTITY_THROW_MIN_FORWARD_SPEED 0.03f
#define HOLD_ENTITY_THROW_MAX_FORWARD_SPEED 0.06f
#define HOLD_ENTITY_THROW_MAX_SIDE_SPEED 0.03f
#define HOLD_ENTITY_THROW_UP_SPEED 0.01f

// ChoosePutDownHeight's line test, ahead of the ped's feet, and the heights (below the ped's position) that pick the
// high (ANIM_CARRY_BOX_105) and middle (ANIM_CARRY_BOX_05) put-down anims
#define PUTDOWN_TEST_FORWARD_DIST 0.65f
#define PUTDOWN_TEST_START_HEIGHT 0.2f
#define PUTDOWN_TEST_DEPTH 1.5f
#define PUTDOWN_HIGH_MAX_DROP 0.2f
#define PUTDOWN_MIDDLE_MAX_DROP 0.7f

// CTaskComplexGoPickUpEntity: an entity this many times longer than it is wide is picked up across its long side;
// one tipped further than this up.z is set upright first; the go-to's target radius, the heading it then achieves,
// the height under which the middle pick-up anim plays, and the stick push that, away from the target, aborts the
// player's walk to it

// CTaskSimpleDuck: m_nCountDownFrames' no countdown and its reset while the duck is in control; the random time (ms)
// a restarted shots-whizzing duck's counter starts from; ControlDuckMove's per-step change of the forward command and
// the stick thresholds that turn it into a full sidestep
#define DUCK_NO_COUNTDOWN 0xff
#define DUCK_IN_CONTROL_COUNTDOWN_FRAMES 4
#define DUCK_MOVE_ACCEL 0.07f
#define DUCK_SIDESTEP_MAX_FORWARD 0.1f
#define DUCK_SIDESTEP_MIN_SIDE 0.9f

class CTaskSimpleFacial : public CTaskSimple
{
public:
    // m_type's values
    enum
    {
        FACIAL_SURPRISEPANIC,
        FACIAL_SURPRISEMILD,
        FACIAL_CURIOSITY,
        FACIAL_ANGER,
        FACIAL_HAPPINESS,
        FACIAL_SADNESS,
        MAX_NUM_EMOTIONS,
        FACIAL_TALKING,
        FACIAL_CHEWING,
    };
    CTaskTimer m_timer;

private:
    int32 m_type;
    int32 m_duration;

public:
    CTaskSimpleFacial(int32, int32);
    virtual ~CTaskSimpleFacial();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleFacial(m_type, m_duration);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_FACIAL;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    static AnimationId GetAnimId(int32 type);
    int GetFacialType()
    {
        return m_type;
    }
};

class CTaskComplexFacial : public CTaskComplex
{
protected:
    bool m_chews;
    bool m_talkingLastFrame;
    bool m_stopAll;
    int32 m_request;
    int32 m_requestTime;
    int32 m_request2;
    int32 m_request2Time;

public:
    CTaskComplexFacial();
    virtual ~CTaskComplexFacial();
    virtual CTask* Clone() const
    {
        return new CTaskComplexFacial();
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_FACIAL;
    }
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    void SetRequest(int32 type, int32 time, int32 type2, int32 time2);
    void StopAll();
};

class CTaskSimpleHoldEntity : public CTaskSimple
{
protected:
    CEntity* m_pHoldEntity;
    CVector m_vecAttachOffset;
    uint8 m_nBoneId;
    uint8 m_nOrientateFlags;
    float m_fHeadingOffset;
    AnimationId m_nAnimId;
    AssocGroupId m_nAnimGroup;
    int32 m_nAnimFlags;
    CAnimBlock* m_pAnimBlock;
    CAnimBlendHierarchy* m_pAnimHierarchy;

private:
    bool m_bIsFinished;
    bool m_bIsFirstTime;
    bool m_bDontDropWhenAnimDone;
    CAnimBlendAssociation* m_pAnim;

public:
    CTaskSimpleHoldEntity(CEntity*, const CVector*, uint8, uint8, AnimationId, AssocGroupId, bool);
    CTaskSimpleHoldEntity(CEntity*, const CVector*, uint8, uint8, const char*, const char*, int32);
    CTaskSimpleHoldEntity(CEntity*, const CVector*, uint8, uint8, CAnimBlock*, CAnimBlendHierarchy*, int32);
    virtual ~CTaskSimpleHoldEntity();
    virtual CTask* Clone() const
    {
        CTaskSimpleHoldEntity* pClone;
        if (m_pAnimHierarchy)
            pClone = new CTaskSimpleHoldEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags);
        else
            pClone = new CTaskSimpleHoldEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_nAnimId, m_nAnimGroup, false);
        return pClone;
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_HOLD_ENTITY;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    virtual bool ProcessPed(CPed* pPed);
    virtual bool SetPedPosition(CPed* pPed);
    void ReleaseEntity();
    void DropEntity(CPed* pPed, bool bAtSpeed);
    void PlayAnim(AnimationId nAnimId, AssocGroupId nAnimGroup);
    static void FinishAnimHoldEntityCB(CAnimBlendAssociation* pAnim, void* pData);
    CEntity* GetEntityBeingHeld()
    {
        return m_pHoldEntity;
    }
    bool GetIsAnimPlaying()
    {
        if (m_pAnim != NULL)
            return true;
        return false;
    }
    bool GetIsFinished()
    {
        return m_bIsFinished;
    }
    uint8 GetBoneId()
    {
        return m_nBoneId;
    }
    bool CanThrowEntity();
    void ChoosePutDownHeight(CPed* pPed);

private:
    void StartAnim(CPed* pPed);
};

class CTaskSimplePickUpEntity : public CTaskSimpleHoldEntity
{
protected:
    float m_fTimeToAttach;
    CVector m_vecTargetOffset;

public:
    CTaskSimplePickUpEntity(CEntity*, const CVector*, uint8, uint8, AnimationId, AssocGroupId, float);
    CTaskSimplePickUpEntity(CEntity*, const CVector*, uint8, uint8, const char*, const char*, int32, float);
    CTaskSimplePickUpEntity(CEntity*, const CVector*, uint8, uint8, CAnimBlock*, CAnimBlendHierarchy*, int32, float);
    virtual CTask* Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimplePickUpEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags, m_fTimeToAttach);
        else
            return new CTaskSimplePickUpEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_nAnimId, m_nAnimGroup, m_fTimeToAttach);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY;
    }
    float GetTimeToAttach()
    {
        return m_fTimeToAttach;
    }
    CVector* GetTargetOffset()
    {
        return &m_vecTargetOffset;
    }
    void SetTargetOffset(CVector vecTargetOffset)
    {
        m_vecTargetOffset = vecTargetOffset;
    }
};

class CTaskComplexGoPickUpEntity : public CTaskComplex
{
    CEntity* m_pHoldEntity;
    CVector m_vecAttachOffset;
    CVector m_vecGoTargetOffset;
    uint32 m_nStartTime;
    static uint32 MAX_GOTO_TIME;
    static uint32 MAX_PICKUP_TIME;
    AssocGroupId m_nAnimGroup;
    bool m_bAnimsReferenced;

public:
    CTaskComplexGoPickUpEntity(CEntity*, AssocGroupId);
    virtual ~CTaskComplexGoPickUpEntity();
    virtual CTask* Clone() const
    {
        return new CTaskComplexGoPickUpEntity(m_pHoldEntity, m_nAnimGroup);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_COMPLEX_GO_PICKUP_ENTITY;
    }
    virtual CTask* CreateFirstSubTask(CPed* pPed);
    virtual CTask* CreateNextSubTask(CPed* pPed);
    virtual CTask* ControlSubTask(CPed* pPed);
    CEntity* GetEntityBeingHeld()
    {
        return m_pHoldEntity;
    }
};

class CTaskSimplePutDownEntity : public CTaskSimpleHoldEntity
{
protected:
    float m_fTimeToDrop;

public:
    CTaskSimplePutDownEntity(CEntity*, const CVector*, uint8, uint8, AnimationId, AssocGroupId, float);
    CTaskSimplePutDownEntity(CEntity*, const CVector*, uint8, uint8, const char*, const char*, int32, float);
    CTaskSimplePutDownEntity(CEntity*, const CVector*, uint8, uint8, CAnimBlock*, CAnimBlendHierarchy*, int32, float);
    CTaskSimplePutDownEntity();
    virtual CTask* Clone() const
    {
        if (m_pAnimHierarchy)
            return new CTaskSimplePutDownEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_pAnimBlock, m_pAnimHierarchy, m_nAnimFlags, m_fTimeToDrop);
        else
            return new CTaskSimplePutDownEntity(m_pHoldEntity, &m_vecAttachOffset, m_nBoneId, m_nOrientateFlags, m_nAnimId, m_nAnimGroup, m_fTimeToDrop);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY;
    }
    float GetTimeToDrop()
    {
        return m_fTimeToDrop;
    }
    void SetTimeToDrop(float fTimeToDrop)
    {
        m_fTimeToDrop = fTimeToDrop;
    }
};

enum eDuckControlTypes
{
    DUCK_STANDALONE,
    DUCK_STANDALONE_WEAPON_CROUCH,
    DUCK_TASK_CONTROLLED,
    DUCK_ANIM_CONTROLLED,
    DUCK_SCRIPT_CONTROLLED,
};

class CTaskSimpleDuck : public CTaskSimple
{
public:
    static const uint16 ms_nLengthOfDuck;

protected:
    uint32 m_nStartTime;
    uint16 m_nLengthOfDuck;
    int16 m_nShotWhizzingCounter;
    CAnimBlendAssociation* m_pDuckAnim;
    CAnimBlendAssociation* m_pMoveAnim;

private:
    bool m_bIsFinished;
    bool m_bIsAborting;
    bool m_bNeedToSetDuckFlag;
    bool m_bIsInControl;
    CVector2D m_vecMoveCommand;
    uint8 m_nDuckControlType;
    uint8 m_nCountDownFrames;

public:
    CTaskSimpleDuck(uint8, uint16, int16);
    virtual ~CTaskSimpleDuck();
    virtual CTask* Clone() const
    {
        return new CTaskSimpleDuck(m_nDuckControlType, m_nLengthOfDuck, m_nShotWhizzingCounter);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_DUCK;
    }
    uint8 GetControlType() const
    {
        return m_nDuckControlType;
    }
    bool SetControlType(const uint8 nType)
    {
        if (m_bIsFinished || m_bIsAborting)
            return false;
        if (nType == DUCK_SCRIPT_CONTROLLED)
            m_nLengthOfDuck = 0;
        m_nStartTime = CTimer::GetTimeInMilliseconds();
        m_nDuckControlType = nType;
        m_bIsInControl = true;
        return true;
    }
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    bool AcceptShotsWhizzing()
    {
        return m_nShotWhizzingCounter > -1;
    }
    bool AbortBecauseOfOtherDuck(CPed* pPed);
    virtual bool ProcessPed(CPed* pPed);
    bool ControlDuckMove(CVector2D vecMove);
    void PassiveControlDuck()
    {
        m_bIsInControl = true;
    }
    bool GetIsFinished() const
    {
        return m_bIsFinished;
    }
    bool GetIsAborting()
    {
        return m_bIsAborting;
    }
    void ForceStopMove();
    bool StopAimGun()
    {
        return m_vecMoveCommand.x != 0.0f || m_vecMoveCommand.y != 0.0f || m_pDuckAnim == NULL || m_pDuckAnim->GetBlendAmount() < 1.0f || m_bIsAborting ||
               m_nShotWhizzingCounter > 0;
    }
    bool StopFireGun()
    {
        return m_vecMoveCommand.x != 0.0f || m_pDuckAnim == NULL || m_pDuckAnim->GetBlendAmount() < 1.0f || m_bIsAborting || m_nShotWhizzingCounter > 0;
    }
    static bool CanPedDuck(CPed* pPed);

protected:
    static void DeleteDuckAnimCB(CAnimBlendAssociation* pAnim, void* pData);

private:
    void SetMoveAnim(CPed* pPed);
};
