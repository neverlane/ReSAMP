#pragma once

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Core/Maths/Vector.h"
#include "Task.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

#include <string.h>

class CAnimNameDescriptor
{
    char m_animName[24];
    char m_animGroupName[16];

public:
    CAnimNameDescriptor()
    {
        Clear();
    }
    CAnimNameDescriptor(const char* pAnimName, const char* pGroupName)
    {
        strcpy(m_animName, pAnimName);
        strcpy(m_animGroupName, pGroupName);
    }
    CAnimNameDescriptor(const CAnimNameDescriptor& src)
    {
        From(src);
    }
    ~CAnimNameDescriptor() {}
    CAnimNameDescriptor& operator=(const CAnimNameDescriptor& src)
    {
        From(src);
        return *this;
    }
    bool operator==(const CAnimNameDescriptor& src) const
    {
        return strcmp(m_animName, src.m_animName) == 0 && strcmp(m_animGroupName, src.m_animGroupName) == 0;
    }
    bool operator!=(const CAnimNameDescriptor& src) const
    {
        return !(*this == src);
    }
    void Clear()
    {
        m_animName[0] = 0;
        m_animGroupName[0] = 0;
    }
    bool IsEmpty() const
    {
        return 0 == strcmp(m_animName, "");
    }
    const char* GetName() const
    {
        return m_animName;
    }
    const char* GetGroupName() const
    {
        return m_animGroupName;
    }

private:
    void From(const CAnimNameDescriptor& src)
    {
        strcpy(m_animName, src.m_animName);
        strcpy(m_animGroupName, src.m_animGroupName);
    }
};

class CDefaultAnimCallback
{
public:
    CDefaultAnimCallback();
    static void DefaultAnimCB(CAnimBlendAssociation* pAnim, void* pData) {}
};

class CTaskSimpleAnim : public CTaskSimple
{
protected:
    CAnimBlendAssociation* m_pAnim;
    uint8 m_bIsFinished : 1;
    uint8 m_bDontInterrupt : 1;
    uint8 m_bHoldLastFrame : 1;
    uint8 m_bRunInSequence : 1;
    uint8 m_bOffsetAtEnd : 1;
    uint8 m_bOffsetAvailable : 1;

public:
    CTaskSimpleAnim(const bool);
    virtual ~CTaskSimpleAnim();
    virtual bool MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent);
    static void FinishRunAnimCB(CAnimBlendAssociation* pAnim, void* pData);
};

class CTaskSimpleRunAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    uint16 m_iTaskType;

public:
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const bool);
    CTaskSimpleRunAnim(const AssocGroupId, const AnimationId, const float, const int, const char*, const bool);
    virtual CTask* Clone() const
    {
        return new CTaskSimpleRunAnim(m_animGroup, m_animID, m_fBlendDelta, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const
    {
        return m_iTaskType;
    }
    virtual bool ProcessPed(CPed* pPed);

protected:
    void StartAnim(CPed* pPed);
};

class CTaskSimpleRunNamedAnim : public CTaskSimpleAnim
{
protected:
    char m_animName[24];
    char m_animGroupName[16];
    float m_fBlendDelta;
    CAnimBlendHierarchy* m_pAnimHierarchy;
    int m_iTime;
    CTaskTimer m_timer;
    CVector m_offsetAtEnd;
    int32 m_flags;
    int16 m_animID;

public:
    CTaskSimpleRunNamedAnim(const char*, const char*, const int32, const float, const int, const bool, const bool, const bool, const bool);
    virtual CTask* Clone() const
    {
        return new CTaskSimpleRunNamedAnim(m_animName, m_animGroupName, m_flags, m_fBlendDelta, m_iTime, m_bDontInterrupt, m_bRunInSequence, m_bOffsetAtEnd, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const
    {
        return CTaskTypes::TASK_SIMPLE_NAMED_ANIM;
    }
    virtual bool ProcessPed(CPed* pPed);
    bool GetIsDontInterrupt()
    {
        return m_bDontInterrupt;
    }
    // sa-mp's packed anim sync reads these
    const char* GetAnimName() const
    {
        return m_animName;
    }
    const char* GetAnimGroupName() const
    {
        return m_animGroupName;
    }
    int32 GetAnimFlags() const
    {
        return m_flags;
    }
    int GetAnimTime() const
    {
        return m_iTime;
    }
    float GetRawBlendDelta() const
    {
        return m_fBlendDelta;
    }

protected:
    void StartAnim(CPed* pPed);
    void OffsetPedPosition(CPed* pPed);
    static void FinishRunAnimMovePedCB(CAnimBlendAssociation* pAnim, void* pData);
    CTaskSimpleRunNamedAnim() : CTaskSimpleAnim(false) {}
};

class CTaskSimpleRunTimedAnim : public CTaskSimpleAnim
{
protected:
    AssocGroupId m_animGroup;
    AnimationId m_animID;
    float m_fBlendDelta;
    float m_fBlendOutDelta;
    int m_iDuration;
    CTaskTimer m_timer;
    uint16 m_iTaskType;

public:
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const bool);
    CTaskSimpleRunTimedAnim(const AssocGroupId, const AnimationId, const float, const float, const int, const int, const char*, const bool);
    virtual CTask* Clone() const
    {
        return new CTaskSimpleRunTimedAnim(m_animGroup, m_animID, m_fBlendDelta, m_fBlendOutDelta, m_iDuration, m_bHoldLastFrame);
    }
    virtual int GetTaskType() const
    {
        return m_iTaskType;
    }
    virtual bool ProcessPed(CPed* pPed);

protected:
    void StartAnim(CPed* pPed);
};

class CTaskSimpleHitFromBehind : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleHitFromBehind() : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HIT_BEHIND, 4.0f, CTaskTypes::TASK_SIMPLE_HIT_BEHIND, "HitFromBehind", false) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleHitFromBehind();
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};

class CTaskSimpleHandsUp : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleHandsUp(const int iDuration) : CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_HANDSUP, 4.0f, -4.0f, iDuration, CTaskTypes::TASK_SIMPLE_HANDS_UP, "HandsUp", false) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleHandsUp(m_iDuration);
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};

class CTaskSimpleCower : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleCower() : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_HANDSCOWER, 4.0f, CTaskTypes::TASK_SIMPLE_COWER, "Cower", false) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleCower();
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};

class CTaskSimpleScratchHead : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleScratchHead() : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_XPRESS_SCRATCH, 4.0f, CTaskTypes::TASK_SIMPLE_SCRATCH_HEAD, "ScratchHead", false) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleScratchHead();
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};

class CTaskSimpleLookAbout : public CTaskSimpleRunTimedAnim
{
public:
    CTaskSimpleLookAbout(const int iDuration) :
        CTaskSimpleRunTimedAnim(ANIM_STD_PED, ANIM_STD_IDLE_HBHB, 4.0f, -4.0f, iDuration, CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, "LookAbout", false)
    {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleLookAbout(m_iDuration);
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};

class CTaskSimpleUseAtm : public CTaskSimpleRunAnim
{
public:
    CTaskSimpleUseAtm() : CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_ATM, 4.0f, CTaskTypes::TASK_SIMPLE_USE_ATM, "UseAtm", false) {}
    virtual CTask* Clone() const
    {
        return new CTaskSimpleUseAtm();
    }
    virtual bool IsInterruptable(const CPed*) const
    {
        return false;
    }
};
