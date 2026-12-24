#include "TaskAnims.h"

#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimBlendHierarchy.h"
#include "../../Animation/AnimBlendNode.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "TaskBasic.h"

#include <string.h>

CTaskSimpleAnim::CTaskSimpleAnim(bool bHoldLastFrame) : m_bIsFinished(false), m_bDontInterrupt(false), m_bHoldLastFrame(bHoldLastFrame), m_pAnim(NULL) {}

CTaskSimpleAnim::~CTaskSimpleAnim()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);

        if (!m_bHoldLastFrame)
        {
            if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
                m_pAnim->SetBlendDelta(-4.0f);
        }

        m_pAnim = NULL;
    }
}

bool CTaskSimpleAnim::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    float fBlendOutDelta = -4.0f;

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        fBlendOutDelta = -1000.0f;
        m_bHoldLastFrame = false;
    }
    else if (m_bDontInterrupt && pEvent && pEvent->GetEventType() != CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        return false;
    }

    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND && ((CEventScriptCommand*)pEvent)->GetTask() &&
        ((CEventScriptCommand*)pEvent)->GetTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM)
    {
        if (m_pAnim)
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    }
    else if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);

        if (!m_bHoldLastFrame)
        {
            if (m_pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                m_pAnim->SetBlendDelta(fBlendOutDelta);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, -fBlendOutDelta);
        }
    }

    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE || m_bHoldLastFrame)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_bIsFinished = true;
            m_pAnim = NULL;
        }
        return true;
    }

    return false;
}

void CTaskSimpleAnim::FinishRunAnimCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleAnim* p = (CTaskSimpleAnim*)pData;

    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskSimpleRunAnim::CTaskSimpleRunAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const bool bHoldLastFrame) :
    CTaskSimpleAnim(bHoldLastFrame), m_animGroup(animGroup), m_animID(animID), m_fBlendDelta(fBlendDelta), m_iTaskType(CTaskTypes::TASK_SIMPLE_ANIM)
{}

CTaskSimpleRunAnim::CTaskSimpleRunAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const int iTaskType, const char* pTaskName,
                                       const bool bHoldLastFrame) :
    CTaskSimpleAnim(bHoldLastFrame), m_animGroup(animGroup), m_animID(animID), m_fBlendDelta(fBlendDelta), m_iTaskType(iTaskType)
{}

bool CTaskSimpleRunAnim::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;

    if (m_pAnim == NULL && RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_animID) == NULL)
        StartAnim(pPed);

    return m_bIsFinished;
}

void CTaskSimpleRunAnim::StartAnim(CPed* pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
}

CTaskSimpleRunNamedAnim::CTaskSimpleRunNamedAnim(const char* pAnimName, const char* pAnimGroupName, const int32 flags, const float fBlendDelta, const int iTime,
                                                 const bool bDontInterrupt, const bool bRunInSequence, const bool bOffsetPed, const bool bHoldLastFrame) :
    CTaskSimpleAnim(bHoldLastFrame), m_fBlendDelta(fBlendDelta), m_iTime(iTime), m_offsetAtEnd(0.0f, 0.0f, 0.0f), m_flags(flags)
{
    m_bDontInterrupt = bDontInterrupt;
    m_bRunInSequence = bRunInSequence;
    m_bOffsetAtEnd = bOffsetPed;
    m_bOffsetAvailable = false;

    StrCopy(m_animName, pAnimName);
    StrCopy(m_animGroupName, pAnimGroupName);
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock(m_animGroupName);
    if (pAnimBlock)
        m_pAnimHierarchy = CAnimManager::GetAnimation(m_animName, pAnimBlock);
    else
        m_pAnimHierarchy = NULL;
}

bool CTaskSimpleRunNamedAnim::ProcessPed(CPed* pPed)
{
    if (m_bOffsetAvailable)
        OffsetPedPosition(pPed);

    if (m_bIsFinished)
    {
        if (!m_bOffsetAtEnd)
        {
            CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, true, m_pAnimHierarchy);
            CVector vec(0.0f, 0.0f, 0.0f);
            pPed->GetBonePosition((rw::V3d&)vec, BONETAG_SPINE1, false);
            if (m_fBlendDelta > 100.0f && pAnim && (pPed->GetPosition() - vec).Magnitude() > 1.0f)
            {
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                pAnim->SetBlendDelta(m_fBlendDelta * -1.0f);
            }
        }
        return true;
    }

    if (m_pAnimHierarchy == NULL || m_pAnimHierarchy->GetAnimSequences() == NULL)
        return true;

    if (m_bDontInterrupt && (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE) || (m_flags & ABA_FLAG_ISLOOPED)))
    {
        pPed->GetPedIntelligence()->RemoveInvalidEvents(true);
        pPed->GetPedIntelligence()->ReorganiseEvents();
    }

    if (m_timer.IsSet() && m_timer.IsOutOfTime())
    {
        if (m_flags & ABA_FLAG_ISFINISHAUTOREMOVE)
        {
            MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        }
        else
        {
            if (m_pAnim)
                m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_bIsFinished = true;
            m_pAnim = NULL;
            return true;
        }
    }

    if (m_pAnim == NULL)
    {
        CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, true, m_pAnimHierarchy);
        if (pAnim && pAnim->HasCallBackDataPtr())
            return true;

        StartAnim(pPed);
    }

    return m_bIsFinished;
}

void CTaskSimpleRunNamedAnim::StartAnim(CPed* pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);

    if (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE))
        m_flags |= ABA_FLAG_ISBLENDAUTOREMOVE;

    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pAnimHierarchy, m_flags, m_fBlendDelta);

    if (m_bOffsetAtEnd)
        m_pAnim->SetFinishCallback(FinishRunAnimMovePedCB, this);
    else if (!(m_flags & ABA_FLAG_ISFINISHAUTOREMOVE) && !m_bRunInSequence)
        m_pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
    else
        m_pAnim->SetFinishCallback(CTaskSimpleAnim::FinishRunAnimCB, this);

    m_animID = m_pAnim->GetAnimId();
}

void CTaskSimpleRunNamedAnim::FinishRunAnimMovePedCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleRunNamedAnim* p = (CTaskSimpleRunNamedAnim*)pData;

    CAnimBlendNode* pNode = pAnim->GetNode(0);
    pNode->GetCurrentTranslation(p->m_offsetAtEnd, 0.0f);
    p->m_bOffsetAvailable = true;

    pAnim->SetFlag(ABA_FLAG_IGNORE_ROOT_TRANSLATION);

    if (pAnim->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE) || pAnim->GetCallbackType() == ABCB_DELETE)
    {
        p->m_bIsFinished = true;
        p->m_pAnim = NULL;
    }
    else
    {
        pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, p);
    }
}

void CTaskSimpleRunNamedAnim::OffsetPedPosition(CPed* pPed)
{
    pPed->UpdateRpHAnim();
    pPed->m_nFlags.bDontUpdateHierarchy = true;

    pPed->GetPosition() += Multiply3x3(pPed->GetMatrix(), m_offsetAtEnd);
    m_bOffsetAvailable = false;
}

CTaskSimpleRunTimedAnim::CTaskSimpleRunTimedAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const float fBlendOutDelta, const int iDuration,
                                                 const bool bHoldLastFrame) :
    CTaskSimpleAnim(bHoldLastFrame), m_animGroup(animGroup), m_animID(animID), m_fBlendDelta(fBlendDelta), m_fBlendOutDelta(fBlendOutDelta), m_iDuration(iDuration),
    m_iTaskType(CTaskTypes::TASK_SIMPLE_TIMED_ANIM)
{}

CTaskSimpleRunTimedAnim::CTaskSimpleRunTimedAnim(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const float fBlendOutDelta, const int iDuration,
                                                 const int iTaskType, const char* pTaskName, const bool bHoldLastFrame) :
    CTaskSimpleAnim(bHoldLastFrame), m_animGroup(animGroup), m_animID(animID), m_fBlendDelta(fBlendDelta), m_fBlendOutDelta(fBlendOutDelta), m_iDuration(iDuration),
    m_iTaskType(iTaskType)
{}

bool CTaskSimpleRunTimedAnim::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;

    if (m_timer.IsOutOfTime())
        MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);

    if (m_pAnim == NULL && RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_animID) == NULL)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        StartAnim(pPed);
    }

    return m_bIsFinished;
}

void CTaskSimpleRunTimedAnim::StartAnim(CPed* pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetDeleteCallback(CTaskSimpleAnim::FinishRunAnimCB, this);
}
