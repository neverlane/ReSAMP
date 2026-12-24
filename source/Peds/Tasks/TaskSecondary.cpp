#include "TaskSecondary.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Objects/Object.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Events/EventGroup.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../PlayerPed.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskGoTo.h"
#include "TaskManager.h"

// named float constants of this file
static const float DEFAULT_PICKUP_SLIDE_SPEED = 0.1f;
#define PICKUP_SLIDE_TIME_STEP 2.0f // 25 fps frame in time steps
#define PICKUP_LONG_SIDE_RATIO 2.0f
#define PICKUP_UPRIGHT_MIN_UP_Z 0.9f
#define PICKUP_GOTO_TARGET_RADIUS 0.2f
#define PICKUP_HEADING_CHANGE_RATE 1.0f
#define PICKUP_HEADING_TOLERANCE 0.001f
#define PICKUP_MIDDLE_MAX_HEIGHT 0.55f
#define PICKUP_ABORT_STICK_MAG 0.75f
static const float DEFAULT_PUTDOWN_TIME = 0.6f;
static const float DEFAULT_PUTDOWN_TIME_05 = 11.0f / 30.0f;
static const float DEFAULT_PUTDOWN_TIME_105 = 13.0f / 30.0f;
static const float DEFAULT_PICKUP_ATTACH_XOFFSET = -0.2f;
static const float DEFAULT_PICKUP_ATTACH_YOFFSET = 0.2f;
static const float DEFAULT_PICKUP_GOTO_YOFFSET = 0.4f;
static const float DEFAULT_PICKUP_ATTACH_TIME = 0.6f;
static const float DEFAULT_PICKUP_ATTACH_TIME_05 = 8.0f / 30.0f;
static const float DEFAULT_PICKUP_ATTACH_TIME_105 = 0.2f;

uint32 CTaskComplexGoPickUpEntity::MAX_GOTO_TIME = 5000;
uint32 CTaskComplexGoPickUpEntity::MAX_PICKUP_TIME = 8000;

static const float DUCK_MIN_MOVE_SPEED = 0.6f;

CTaskSimpleFacial::CTaskSimpleFacial(int32 type, int32 time) : CTaskSimple()
{
    m_duration = time;
    m_type = type;
}

CTaskSimpleFacial::~CTaskSimpleFacial() {}

bool CTaskSimpleFacial::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    AnimationId animId = GetAnimId(m_type);
    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, animId);
    if (pAnim)
        pAnim->SetBlendDelta(-4.0f);
    return true;
}

bool CTaskSimpleFacial::ProcessPed(CPed* pPed)
{
    AnimationId animId = GetAnimId(m_type);
    CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, animId);

    if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FACIAL_TALKING))
    {
        if (animId == ANIM_STD_FACIAL_TALKING)
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) < 40)
                pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(0.5f, 3.0f));
            return false;
        }

        if (pAnim)
        {
            pAnim->SetBlendDelta(-4.0f);
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
        return true;
    }
    else
    {
        if (!m_timer.IsSet())
        {
            if (pAnim)
                return true;
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, animId, 4.0f);
            m_timer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            return false;
        }
        else if (!pAnim)
            return true;
        if (m_timer.IsOutOfTime())
        {
            pAnim->SetBlendDelta(-4.0f);
            return true;
        }
        return false;
    }
}

AnimationId CTaskSimpleFacial::GetAnimId(int32 type)
{
    switch (type)
    {
        case FACIAL_SURPRISEPANIC:
            return ANIM_STD_FACIAL_SURPRISEPANIC;
        case FACIAL_SURPRISEMILD:
            return ANIM_STD_FACIAL_SURPRISEMILD;
        case FACIAL_CURIOSITY:
            return ANIM_STD_FACIAL_CURIOSITY;
        case FACIAL_ANGER:
            return ANIM_STD_FACIAL_ANGER;
        case FACIAL_HAPPINESS:
            return ANIM_STD_FACIAL_CURIOSITY;
        case FACIAL_SADNESS:
            return ANIM_STD_FACIAL_ANGER;
        case FACIAL_TALKING:
            return ANIM_STD_FACIAL_TALKING;
        case FACIAL_CHEWING:
            return ANIM_STD_FACIAL_CHEWING;
    }
    return (AnimationId)-1;
}

CTaskComplexFacial::CTaskComplexFacial() : CTaskComplex()
{
    m_request = -1;
    m_request2 = -1;
    m_chews = CGeneral::GetRandomNumberInRange(0, 100) > FACIAL_CHEW_CHANCE;
    m_talkingLastFrame = false;
    m_stopAll = false;
}

CTaskComplexFacial::~CTaskComplexFacial() {}

bool CTaskComplexFacial::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    return false;
}

CTask* CTaskComplexFacial::CreateNextSubTask(CPed* pPed)
{
    if (!pPed->IsAlive())
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL))
            return new CTaskSimplePause(FACIAL_PAUSE_TIME);
    }

    if (m_request2 != -1)
    {
        int32 requestId = m_request2;
        m_request2 = -1;
        return new CTaskSimpleFacial(requestId, m_request2Time);
    }

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FACIAL)
        return new CTaskSimplePause(FACIAL_PAUSE_TIME);

    if (m_chews)
        return new CTaskSimpleFacial(CTaskSimpleFacial::FACIAL_CHEWING, FACIAL_CHEW_TIME);

    return new CTaskSimplePause(FACIAL_PAUSE_TIME);
}

CTask* CTaskComplexFacial::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->IsPlayer())
        m_chews = false;
    return new CTaskSimplePause(FACIAL_PAUSE_TIME);
}

CTask* CTaskComplexFacial::ControlSubTask(CPed* pPed)
{
    if (!pPed->IsAlive())
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL))
            return new CTaskSimplePause(FACIAL_PAUSE_TIME);
    }

    if (m_stopAll)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            m_stopAll = false;
            m_talkingLastFrame = false;
            return new CTaskSimplePause(FACIAL_PAUSE_TIME);
        }
    }

    CAnimBlendAssociation* pChatAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CHAT);
    if (pChatAnim)
    {
        CAnimBlendAssociation* pTalkAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FACIAL_TALKING);
        m_request2 = -1;
        m_talkingLastFrame = true;
        if (!pTalkAnim)
            return new CTaskSimpleFacial(CTaskSimpleFacial::FACIAL_TALKING, 0);
    }
    else
    {
        if (m_talkingLastFrame)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                m_talkingLastFrame = false;
                return new CTaskSimplePause(FACIAL_PAUSE_TIME);
            }
        }
        if (m_request != -1)
        {
            bool createNewFacial = true;
            if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FACIAL)
            {
                if (((CTaskSimpleFacial*)m_pSubTask)->GetFacialType() == m_request)
                {
                    ((CTaskSimpleFacial*)m_pSubTask)->m_timer.Set(CTimer::GetTimeInMilliseconds(), m_requestTime);
                    createNewFacial = false;
                }
            }
            int32 requestId = m_request;
            m_request = -1;
            if (createNewFacial)
                return new CTaskSimpleFacial(requestId, m_requestTime);
        }
    }

    return m_pSubTask;
}

void CTaskComplexFacial::SetRequest(int32 type, int32 time, int32 type2, int32 time2)
{
    m_request = type;
    m_requestTime = time;
    m_request2 = type2;
    m_request2Time = time2;
}

void CTaskComplexFacial::StopAll()
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FACIAL)
        m_stopAll = true;
}

CTaskSimpleHoldEntity::CTaskSimpleHoldEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, AnimationId nAnimId, AssocGroupId nAnimGroup,
                                             bool bDontDropWhenAnimDone) :
    CTaskSimple(), m_bIsFinished(false), m_pHoldEntity(pEntity), m_vecAttachOffset(0.0f, 0.0f, 0.0f), m_nBoneId(nBone), m_nOrientateFlags(nOrientateFlags), m_nAnimId(nAnimId),
    m_nAnimGroup(nAnimGroup), m_bDontDropWhenAnimDone(bDontDropWhenAnimDone), m_pAnimHierarchy(NULL), m_pAnimBlock(NULL), m_pAnim(NULL), m_bIsFirstTime(true)
{
    if (pVecOffset)
        m_vecAttachOffset = *pVecOffset;

    if (m_pHoldEntity)
    {
        m_pHoldEntity->m_nFlags.bStreamingDontDelete = true;
        REGISTER_REFERENCE(m_pHoldEntity, &m_pHoldEntity);
    }
}

CTaskSimpleHoldEntity::CTaskSimpleHoldEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, const char* pAnimName, const char* pAnimGroupName,
                                             int32 nFlags) :
    CTaskSimple(), m_pHoldEntity(pEntity), m_vecAttachOffset(0.0f, 0.0f, 0.0f), m_nBoneId(nBone), m_nOrientateFlags(nOrientateFlags), m_nAnimId(ANIM_STD_NUM),
    m_nAnimGroup(ANIM_STD_PED), m_bIsFinished(false), m_bIsFirstTime(true), m_bDontDropWhenAnimDone(false), m_pAnim(NULL)
{
    if (pVecOffset)
        m_vecAttachOffset = *pVecOffset;

    if (m_pHoldEntity)
    {
        m_pHoldEntity->m_nFlags.bStreamingDontDelete = true;
        REGISTER_REFERENCE(m_pHoldEntity, &m_pHoldEntity);
    }

    m_nAnimFlags = nFlags;
    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimGroupName);
    m_pAnimHierarchy = CAnimManager::GetAnimation(pAnimName, m_pAnimBlock);
    CAnimManager::AddAnimBlockRef((int32)(m_pAnimBlock - CAnimManager::ms_aAnimBlocks));
}

CTaskSimpleHoldEntity::CTaskSimpleHoldEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, CAnimBlock* pAnimBlock,
                                             CAnimBlendHierarchy* pAnimHierarchy, int32 nFlags) :
    CTaskSimple(), m_bIsFinished(false), m_pHoldEntity(pEntity), m_vecAttachOffset(0.0f, 0.0f, 0.0f), m_nBoneId(nBone), m_nOrientateFlags(nOrientateFlags), m_fHeadingOffset(0.0f),
    m_nAnimId(ANIM_STD_NUM), m_nAnimGroup(ANIM_STD_PED), m_pAnim(NULL), m_bIsFirstTime(true), m_bDontDropWhenAnimDone(false)
{
    if (pVecOffset)
        m_vecAttachOffset = *pVecOffset;

    if (m_pHoldEntity)
    {
        m_pHoldEntity->m_nFlags.bStreamingDontDelete = true;
        REGISTER_REFERENCE(m_pHoldEntity, &m_pHoldEntity);
    }

    m_nAnimFlags = nFlags;
    m_pAnimBlock = pAnimBlock;
    m_pAnimHierarchy = pAnimHierarchy;
    CAnimManager::AddAnimBlockRef((int32)(m_pAnimBlock - CAnimManager::ms_aAnimBlocks));
}

CTaskSimpleHoldEntity::~CTaskSimpleHoldEntity()
{
    if (!m_bIsFirstTime && m_pHoldEntity)
    {
        m_pHoldEntity->m_nFlags.bStreamingDontDelete = false;
        m_pHoldEntity->CleanUpOldReference(&m_pHoldEntity);
        m_pHoldEntity->m_nFlags.bRemoveFromWorld = true;
        m_pHoldEntity = NULL;
    }

    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    if (m_pAnimBlock)
        CAnimManager::RemoveAnimBlockRef((int32)(m_pAnimBlock - CAnimManager::ms_aAnimBlocks));
}

bool CTaskSimpleHoldEntity::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        DropEntity(pPed, true);
        m_bIsFinished = true;
        return true;
    }

    if (m_pAnim)
        m_pAnim->SetBlendDelta(-4.0f);
    return false;
}

bool CTaskSimpleHoldEntity::ProcessPed(CPed* pPed)
{
    if (m_bIsFirstTime)
    {
        m_bIsFirstTime = false;

        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY && m_pHoldEntity == NULL && m_pAnimHierarchy == NULL && m_nAnimGroup == ANIM_STD_PED)
        {
            CTaskSimpleHoldEntity* pTaskHold = NULL;
            if (pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim() &&
                pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim()->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
                pTaskHold = (CTaskSimpleHoldEntity*)pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim();

            if (pTaskHold && pTaskHold->m_pHoldEntity && pTaskHold->m_nAnimGroup != ANIM_STD_PED)
            {
                m_pHoldEntity = pTaskHold->GetEntityBeingHeld();
                REGISTER_REFERENCE(m_pHoldEntity, &m_pHoldEntity);
                m_vecAttachOffset = pTaskHold->m_vecAttachOffset;
                m_nAnimId = ANIM_CARRY_PUTDOWN;
                m_nAnimGroup = pTaskHold->m_nAnimGroup;
                ChoosePutDownHeight(pPed);
                pTaskHold->ReleaseEntity();
            }
            else
                m_bIsFinished = true;
        }

        if (m_pHoldEntity && !m_bIsFinished)
        {
            m_pHoldEntity->m_nFlags.bUsesCollision = false;
            if (m_pHoldEntity->GetIsTypeObject())
            {
                if (m_pHoldEntity->GetIsStatic())
                {
                    m_pHoldEntity->SetIsStatic(false);
                    ((CPhysical*)m_pHoldEntity)->AddToMovingList();
                }
                ((CPhysical*)m_pHoldEntity)->SetNeverGoStatic(true);
                ((CPhysical*)m_pHoldEntity)->m_nNoOfStaticFrames = 0;
            }
            m_fHeadingOffset = m_pHoldEntity->GetHeading() - pPed->GetCurrentHeading();
        }
        else
            m_bIsFinished = true;
    }

    if (m_bIsFinished)
        return true;

    if (m_nAnimId != ANIM_STD_NUM || m_pAnimHierarchy)
    {
        if (m_pAnim == NULL)
            StartAnim(pPed);
        else if (m_pAnim->GetBlendDelta() < 0.0f && !m_bDontDropWhenAnimDone)
            DropEntity(pPed, true);
    }

    if (m_pHoldEntity)
    {
        switch (GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY:
            {
                CTaskSimplePickUpEntity* pTaskPickUp = (CTaskSimplePickUpEntity*)this;
                if ((m_pAnim == NULL || m_pAnim->GetCurrentTime() < pTaskPickUp->GetTimeToAttach()) &&
                    (pTaskPickUp->GetTargetOffset()->x != 0.0f || pTaskPickUp->GetTargetOffset()->y != 0.0f))
                {
                    CVector vecTargetPos = m_pHoldEntity->GetMatrix() * *pTaskPickUp->GetTargetOffset();
                    vecTargetPos -= pPed->GetPosition();
                    const float fSlideShare = DEFAULT_PICKUP_SLIDE_SPEED / PICKUP_SLIDE_TIME_STEP * (CTimer::GetTimeStep() / PICKUP_SLIDE_TIME_STEP);
                    pPed->m_extractedVelocity.x += DotProduct(vecTargetPos, pPed->GetMatrix().GetRight()) * fSlideShare;
                    pPed->m_extractedVelocity.y += DotProduct(vecTargetPos, pPed->GetMatrix().GetForward()) * fSlideShare;

                    vecTargetPos = m_pHoldEntity->GetPosition() - pPed->GetPosition();
                    pPed->SetDesiredHeading(CMaths::ATan2(-vecTargetPos.x, vecTargetPos.y));
                }
                break;
            }
            case CTaskTypes::TASK_SIMPLE_HOLD_ENTITY:
                if ((m_nAnimGroup == ANIM_CARRY_BOX || m_nAnimGroup == ANIM_CARRY_BOX_05 || m_nAnimGroup == ANIM_CARRY_BOX_105) && pPed->IsPlayer() &&
                    ((CPlayerPed*)pPed)->GetPadFromPlayer()->ExitVehicleJustDown())
                {
                    CTask* pTask = new CTaskSimplePutDownEntity();
                    CEventScriptCommand cEvent(TASK_PRIORITY_PRIMARY, pTask, false);
                    pPed->GetPedIntelligence()->AddEvent(cEvent, false);
                }
                break;
            case CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY:
                if (pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim() &&
                    pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim()->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
                    pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                break;
        }
    }

    return false;
}

bool CTaskSimpleHoldEntity::SetPedPosition(CPed* pPed)
{
    if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY)
    {
        if (!m_pAnim || m_pAnim->GetCurrentTime() < ((CTaskSimplePickUpEntity*)this)->GetTimeToAttach())
            return false;
    }
    else if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY && !m_bIsFirstTime)
    {
        if (m_pAnim == NULL || m_pAnim->GetCurrentTime() > ((CTaskSimplePutDownEntity*)this)->GetTimeToDrop())
        {
            if (m_pHoldEntity)
                DropEntity(pPed, false);
            return false;
        }
    }

    if (!m_pHoldEntity)
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }

    m_pHoldEntity->m_nFlags.bIsVisible = pPed->m_nFlags.bIsVisible;

    if (!pPed->m_nPedFlags.bCalledPreRender)
        m_pHoldEntity->SetPosition(pPed->GetPosition());
    else if (m_nOrientateFlags & HOLD_ENTITY_ORIENTATE_BONE)
    {
        CVector vec = m_vecAttachOffset;
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        int32 bone = pHierarchy->getIndex(pPed->m_aPedFrames[m_nBoneId]->boneTag);
        rw::Matrix* pMatrix = &pHierarchy->matrices[bone];
        rw::V3d::transformPoints(&vec, &vec, 1, pMatrix);
        m_pHoldEntity->GetMatrix().UpdateMatrix(pMatrix);
        m_pHoldEntity->SetPosition(vec);
    }
    else
    {
        CVector vec = m_vecAttachOffset;
        vec = Multiply3x3(pPed->GetMatrix(), vec);
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        int32 bone = pHierarchy->getIndex(pPed->m_aPedFrames[m_nBoneId]->boneTag);
        rw::Matrix* pMatrix = &pHierarchy->matrices[bone];
        vec += CVector(pMatrix->pos);
        CMatrix OrientateMat(pPed->GetMatrix());
        OrientateMat.RotateZ(m_fHeadingOffset);
        m_pHoldEntity->GetMatrix() = OrientateMat;
        m_pHoldEntity->SetPosition(vec);
    }

    m_pHoldEntity->UpdateRwMatrix();
    m_pHoldEntity->UpdateRwFrame();
    return true;
}

void CTaskSimpleHoldEntity::StartAnim(CPed* pPed)
{
    if (m_pAnimHierarchy)
    {
        m_nAnimFlags |= ABA_FLAG_USER3 | ABA_FLAG_ISPARTIAL | ABA_FLAG_ISBLENDAUTOREMOVE;
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pAnimHierarchy, m_nAnimFlags, 4.0f);
    }
    else
    {
        if (m_nAnimGroup && m_pAnimBlock == NULL)
        {
            CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
            if (pAnimBlock == NULL)
                pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nAnimGroup));
            int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
            if (pAnimBlock->m_loaded)
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_pAnimBlock = pAnimBlock;
            }
            else
            {
                CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
                return;
            }
        }
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nAnimGroup, m_nAnimId, 4.0f);
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        if (GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
            m_pAnim->SetFlag(ABA_FLAG_USER3);
    }

    if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY)
        m_pAnim->SetFinishCallback(FinishAnimHoldEntityCB, this);
    else
        m_pAnim->SetDeleteCallback(FinishAnimHoldEntityCB, this);
}

void CTaskSimpleHoldEntity::ReleaseEntity()
{
    if (m_pHoldEntity)
    {
        m_pHoldEntity->CleanUpOldReference(&m_pHoldEntity);
        m_pHoldEntity = NULL;
    }
}

void CTaskSimpleHoldEntity::DropEntity(CPed* pPed, bool bAtSpeed)
{
    if (m_pHoldEntity)
    {
        m_pHoldEntity->m_nFlags.bUsesCollision = true;
        bool bPlaceOnGroundAtPlayersFeet = false;

        if (m_pHoldEntity->GetIsTypeObject())
        {
            CObject* pObj = (CObject*)m_pHoldEntity;
            pObj->m_pNOCollisionVehicle = pPed;

            if (pObj->m_nPhysicalFlags.bInfiniteMass && bAtSpeed)
            {
                if (pObj->m_nObjectFlags.bIsStealable || pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
                    bPlaceOnGroundAtPlayersFeet = true;
                else
                {
                    if (pObj->ObjectCreatedBy != TEMP_OBJECT)
                        CObject::nNoTempObjects++;
                    pObj->ObjectCreatedBy = TEMP_OBJECT;
                    pObj->m_nEndOfLifeTime = 0;
                    pObj->m_nFlags.bUsesCollision = false;
                    pObj->m_nFlags.bIsVisible = false;
                }
            }
            else
            {
                pObj->SetNeverGoStatic(false);
                if (bAtSpeed)
                {
                    if (pObj->GetIsStatic())
                    {
                        pObj->SetIsStatic(false);
                        pObj->AddToMovingList();
                    }
                    pObj->m_vecMoveSpeed = pPed->m_vecMoveSpeed;
                    pObj->m_vecMoveSpeed +=
                        CGeneral::GetRandomNumberInRange(HOLD_ENTITY_THROW_MIN_FORWARD_SPEED, HOLD_ENTITY_THROW_MAX_FORWARD_SPEED) * pPed->GetMatrix().GetForward();
                    pObj->m_vecMoveSpeed += CGeneral::GetRandomNumberInRange(-HOLD_ENTITY_THROW_MAX_SIDE_SPEED, HOLD_ENTITY_THROW_MAX_SIDE_SPEED) * pPed->GetMatrix().GetRight();
                    pObj->m_vecMoveSpeed += HOLD_ENTITY_THROW_UP_SPEED * pPed->GetMatrix().GetUp();
                    if (pObj->TestCollision(false))
                        bPlaceOnGroundAtPlayersFeet = true;
                }
                else
                    pObj->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            }

            if (bPlaceOnGroundAtPlayersFeet)
            {
                pObj->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                pObj->SetIsStatic(true);
                pObj->RemoveFromMovingList();
                CVector vecPos = pPed->GetPosition();
                vecPos.z = vecPos.z - 1.0f - pObj->GetColModel().GetBoundBoxMin().z;
                pObj->SetPosition(vecPos);
                pObj->UpdateRwMatrix();
                pObj->UpdateRwFrame();
            }
        }

        m_pHoldEntity->CleanUpOldReference(&m_pHoldEntity);
        m_pHoldEntity = NULL;
    }
}

void CTaskSimpleHoldEntity::ChoosePutDownHeight(CPed* pPed)
{
    CVector vecTestPos = pPed->GetPosition() + PUTDOWN_TEST_FORWARD_DIST * pPed->GetMatrix().GetForward();
    vecTestPos.z += PUTDOWN_TEST_START_HEIGHT;
    CColPoint colPoint;
    CEntity* pHitEntity = NULL;

    if (CWorld::ProcessVerticalLine(vecTestPos, vecTestPos.z - PUTDOWN_TEST_DEPTH, colPoint, pHitEntity, true, false, false, true, false, false, NULL))
    {
        if (colPoint.GetPosition().z >= pPed->GetPosition().z - PUTDOWN_HIGH_MAX_DROP)
            m_nAnimGroup = ANIM_CARRY_BOX_105;
        else if (colPoint.GetPosition().z >= pPed->GetPosition().z - PUTDOWN_MIDDLE_MAX_DROP)
            m_nAnimGroup = ANIM_CARRY_BOX_05;
        else
            m_nAnimGroup = ANIM_CARRY_BOX;
    }
    else
        m_nAnimGroup = ANIM_CARRY_BOX;

    if (GetTaskType() == CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY)
    {
        if (m_nAnimGroup == ANIM_CARRY_BOX_105)
            ((CTaskSimplePutDownEntity*)this)->SetTimeToDrop(DEFAULT_PUTDOWN_TIME_105);
        else if (m_nAnimGroup == ANIM_CARRY_BOX_05)
            ((CTaskSimplePutDownEntity*)this)->SetTimeToDrop(DEFAULT_PUTDOWN_TIME_05);
        else
            ((CTaskSimplePutDownEntity*)this)->SetTimeToDrop(DEFAULT_PUTDOWN_TIME);
    }
}

void CTaskSimpleHoldEntity::PlayAnim(AnimationId nAnimId, AssocGroupId nAnimGroup)
{
    m_nAnimId = nAnimId;
    m_nAnimGroup = nAnimGroup;
}

void CTaskSimpleHoldEntity::FinishAnimHoldEntityCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleHoldEntity* p = (CTaskSimpleHoldEntity*)pData;

    if (p->m_bDontDropWhenAnimDone)
    {
        p->m_pAnim = NULL;
        p->PlayAnim(ANIM_STD_NUM, ANIM_STD_PED);
        return;
    }

    if (p->GetTaskType() == CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY && pAnim->GetBlendAmount() > 0.0f && p->m_pHoldEntity)
    {
        p->m_pHoldEntity->CleanUpOldReference(&p->m_pHoldEntity);
        p->m_pHoldEntity = NULL;
    }

    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimplePutDownEntity::CTaskSimplePutDownEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, AnimationId nAnimId, AssocGroupId nAnimGroup,
                                                   float fTimeToDrop) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, nAnimId, nAnimGroup, false), m_fTimeToDrop(fTimeToDrop)
{}

CTaskSimplePutDownEntity::CTaskSimplePutDownEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, const char* pAnimName,
                                                   const char* pAnimGroupName, int32 nFlags, float fTimeToDrop) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, pAnimName, pAnimGroupName, nFlags), m_fTimeToDrop(fTimeToDrop)
{}

CTaskSimplePutDownEntity::CTaskSimplePutDownEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, CAnimBlock* pAnimBlock,
                                                   CAnimBlendHierarchy* pAnimHierarchy, int32 nFlags, float fTimeToDrop) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, pAnimBlock, pAnimHierarchy, nFlags), m_fTimeToDrop(fTimeToDrop)
{}

CTaskSimplePutDownEntity::CTaskSimplePutDownEntity() : CTaskSimpleHoldEntity(NULL, NULL, PED_HANDR, 1, ANIM_STD_NUM, ANIM_STD_PED, false), m_fTimeToDrop(DEFAULT_PUTDOWN_TIME) {}

const uint16 CTaskSimpleDuck::ms_nLengthOfDuck = 20000;

CTaskSimpleDuck::CTaskSimpleDuck(uint8 nDuckControl, uint16 nLengthOfDuck, int16 nUseShotsWhizzingEvents) : CTaskSimple()
{
    m_bIsFinished = false;
    m_bIsAborting = false;
    m_bNeedToSetDuckFlag = true;
    m_bIsInControl = true;
    m_vecMoveCommand = CVector2D(0.0f, 0.0f);

    m_nCountDownFrames = DUCK_NO_COUNTDOWN;
    m_nDuckControlType = nDuckControl;
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_nLengthOfDuck = nLengthOfDuck;
    m_nShotWhizzingCounter = nUseShotsWhizzingEvents;
    m_pDuckAnim = NULL;
    m_pMoveAnim = NULL;
}

CTaskSimpleDuck::~CTaskSimpleDuck()
{
    if (m_pDuckAnim)
    {
        m_pDuckAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        if (m_pDuckAnim->GetBlendAmount() > 0.0f && m_pDuckAnim->GetBlendDelta() >= 0.0f && m_pDuckAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
            m_pDuckAnim->SetBlendDelta(-8.0f);
    }

    if (m_pMoveAnim)
    {
        m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        if (m_pMoveAnim->GetBlendAmount() > 0.0f && m_pMoveAnim->GetBlendDelta() >= 0.0f)
            m_pMoveAnim->SetBlendDelta(-8.0f);
    }
}

bool CTaskSimpleDuck::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pDuckAnim)
        {
            if (m_pDuckAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                m_pDuckAnim->SetBlendDelta(-1000.0f);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
            m_pDuckAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pDuckAnim = NULL;
        }
        if (m_pMoveAnim)
        {
            m_pMoveAnim->SetBlendDelta(-1000.0f);
            m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pMoveAnim = NULL;
        }
        pPed->m_nPedFlags.bIsDucking = false;
        m_bNeedToSetDuckFlag = true;
        return true;
    }
    else
    {
        if (m_pMoveAnim && (m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_LEFT || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_RIGHT))
            return false;

        float fBlendDelta = -4.0f;
        if (iPriority == ABORT_PRIORITY_URGENT)
            fBlendDelta = -8.0f;

        if (m_pDuckAnim)
        {
            if (m_pDuckAnim->GetBlendAmount() > 0.0f && m_pDuckAnim->GetBlendDelta() >= 0.0f)
            {
                if (m_pDuckAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                    m_pDuckAnim->SetBlendDelta(fBlendDelta);
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, -fBlendDelta);
                pPed->m_eMoveStateAnim = PEDMOVE_STILL;
            }
            if (iPriority == ABORT_PRIORITY_URGENT)
            {
                m_pDuckAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pDuckAnim = NULL;
            }
        }

        if (m_pMoveAnim)
        {
            if (m_pMoveAnim->GetBlendAmount() > 0.0f && m_pMoveAnim->GetBlendDelta() >= 0.0f &&
                (iPriority == ABORT_PRIORITY_URGENT || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_FWD || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_BACK))
            {
                m_pMoveAnim->SetBlendDelta(fBlendDelta);
                m_pMoveAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            }
            if (iPriority == ABORT_PRIORITY_URGENT)
            {
                m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pMoveAnim = NULL;
            }
        }

        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);

        if (iPriority == ABORT_PRIORITY_URGENT)
        {
            m_bIsFinished = true;
            pPed->m_nPedFlags.bIsDucking = false;
            m_bNeedToSetDuckFlag = true;
            return true;
        }

        m_bIsAborting = true;
        return false;
    }
}

bool CTaskSimpleDuck::AbortBecauseOfOtherDuck(CPed* pPed)
{
    if (m_pDuckAnim)
    {
        m_pDuckAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pDuckAnim = NULL;
    }
    if (m_pMoveAnim)
    {
        m_pMoveAnim->SetBlendDelta(-8.0f);
        m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pMoveAnim = NULL;
    }
    m_bNeedToSetDuckFlag = true;
    m_bIsFinished = true;
    return true;
}

bool CTaskSimpleDuck::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished || pPed->m_nHealth < 1.0f)
    {
        if (!m_bIsAborting)
            MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        if (!m_bNeedToSetDuckFlag)
            pPed->m_nPedFlags.bIsDucking = false;
        return true;
    }

    if (m_bNeedToSetDuckFlag)
    {
        CTaskSimpleDuck* pLoneDuck = (CTaskSimpleDuck*)pPed->GetPedIntelligence()->GetTaskActiveSimplest();
        if (pLoneDuck && pLoneDuck->GetTaskType() != CTaskTypes::TASK_SIMPLE_DUCK)
            pLoneDuck = NULL;

        CTaskSimpleDuck* pSecondaryDuck = (CTaskSimpleDuck*)pPed->GetPedIntelligence()->GetTaskSecondaryDuck();
        if (pSecondaryDuck && pSecondaryDuck->GetTaskType() != CTaskTypes::TASK_SIMPLE_DUCK)
            pSecondaryDuck = NULL;

        if (pSecondaryDuck == this && pLoneDuck)
            pLoneDuck->AbortBecauseOfOtherDuck(pPed);
        else if (pLoneDuck == this && pSecondaryDuck)
        {
            MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            return false;
        }

        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);
        pPed->m_nPedFlags.bIsDucking = true;
        m_bNeedToSetDuckFlag = false;
    }
    else if (!pPed->m_nPedFlags.bIsDucking)
        m_bIsFinished = true;

    if (m_bIsAborting)
        return false;

    if (m_bIsInControl)
    {
        m_nCountDownFrames = DUCK_IN_CONTROL_COUNTDOWN_FRAMES;
        if (m_nLengthOfDuck > 0 && CTimer::GetTimeInMilliseconds() > m_nStartTime + m_nLengthOfDuck)
            MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    else
    {
        if (m_nCountDownFrames-- == 0)
        {
            if (MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            {
                pPed->m_nPedFlags.bIsDucking = false;
                return true;
            }
        }
        return false;
    }

    if (m_nShotWhizzingCounter > 0)
        m_nShotWhizzingCounter = m_nLengthOfDuck - CTimer::GetTimeElapsedInMilliseconds();

    if (m_pDuckAnim == NULL)
    {
        CAnimBlendAssociation* pTiredAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED);
        if (pTiredAnim)
            pTiredAnim->SetBlendDelta(-2.0f);

        AnimationId nBlendInAnim = ANIM_STD_WEAPON_CROUCH;
        AnimationId nCheckForAnim = ANIM_STD_DUCK_COWER;
        if (m_nDuckControlType == DUCK_STANDALONE)
        {
            nBlendInAnim = ANIM_STD_DUCK_COWER;
            nCheckForAnim = ANIM_STD_WEAPON_CROUCH;
        }
        m_pDuckAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, nBlendInAnim, 4.0f);
        m_pDuckAnim->SetDeleteCallback(DeleteDuckAnimCB, this);

        CAnimBlendAssociation* pCheckAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, nCheckForAnim);
        if (pCheckAnim && pCheckAnim->GetBlendAmount() > 0.0f && pCheckAnim->GetBlendDelta() >= 0.0f)
        {
            if (pCheckAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                pCheckAnim->SetBlendDelta(-4.0f);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE, 4.0f);
        }
    }
    else if (m_pDuckAnim->GetBlendAmount() > 0.99f && (m_nDuckControlType == DUCK_TASK_CONTROLLED || m_nDuckControlType == DUCK_SCRIPT_CONTROLLED))
        SetMoveAnim(pPed);

    if (m_nDuckControlType == DUCK_TASK_CONTROLLED)
        m_bIsInControl = false;

    return false;
}

bool CTaskSimpleDuck::ControlDuckMove(CVector2D vecMove)
{
    m_bIsInControl = true;

    if (m_vecMoveCommand.x == 1.0f || m_vecMoveCommand.x == -1.0f)
        return true;

    float maxAccel = CTimer::GetTimeStep() * DUCK_MOVE_ACCEL;
    if (vecMove.y - m_vecMoveCommand.y > maxAccel)
        m_vecMoveCommand.y += maxAccel;
    else if (vecMove.y - m_vecMoveCommand.y < -maxAccel)
        m_vecMoveCommand.y -= maxAccel;
    else
        m_vecMoveCommand.y = vecMove.y;

    if (CMaths::Abs(vecMove.y) < DUCK_SIDESTEP_MAX_FORWARD && CMaths::Abs(vecMove.x) > DUCK_SIDESTEP_MIN_SIDE)
    {
        m_vecMoveCommand.y = 0.0f;
        if (vecMove.x > 0.0f)
            m_vecMoveCommand.x = 1.0f;
        else
            m_vecMoveCommand.x = -1.0f;
    }

    return true;
}

void CTaskSimpleDuck::ForceStopMove()
{
    m_bIsInControl = true;
    m_vecMoveCommand.y = 0.0f;
}

void CTaskSimpleDuck::SetMoveAnim(CPed* pPed)
{
    if (m_vecMoveCommand.x != 0.0f)
    {
        if (m_pMoveAnim == NULL || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_FWD || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_BACK)
        {
            if (m_pMoveAnim)
                m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_vecMoveCommand.x > 0.0f)
                m_pMoveAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_RIGHT, 8.0f);
            else
                m_pMoveAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_LEFT, 8.0f);
            m_pMoveAnim->SetFinishCallback(DeleteDuckAnimCB, this);
        }
    }
    else if (m_vecMoveCommand.y > 0.0f)
    {
        if (m_pMoveAnim == NULL || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_FWD)
        {
            if (m_pMoveAnim)
                m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pMoveAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_BACK, 8.0f);
            m_pMoveAnim->SetDeleteCallback(DeleteDuckAnimCB, this);
        }
        m_pMoveAnim->SetSpeed(CMaths::Max(DUCK_MIN_MOVE_SPEED, m_vecMoveCommand.y));
    }
    else if (m_vecMoveCommand.y < 0.0f)
    {
        if (m_pMoveAnim == NULL || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_BACK)
        {
            if (m_pMoveAnim)
                m_pMoveAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pMoveAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_FWD, 8.0f);
            m_pMoveAnim->SetDeleteCallback(DeleteDuckAnimCB, this);
        }
        m_pMoveAnim->SetSpeed(CMaths::Max(DUCK_MIN_MOVE_SPEED, -m_vecMoveCommand.y));
    }
    else if (m_pMoveAnim && (m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_FWD || m_pMoveAnim->GetAnimId() == ANIM_STD_WEAPON_CROUCH_BACK))
    {
        m_pMoveAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        m_pMoveAnim->SetBlendDelta(-4.0f);
    }
}

void CTaskSimpleDuck::DeleteDuckAnimCB(CAnimBlendAssociation* pAnim, void* pData)
{
    if (pData == NULL || pAnim == NULL)
        return;

    CTaskSimpleDuck* pDuckTask = (CTaskSimpleDuck*)pData;
    switch (pAnim->GetAnimId())
    {
        case ANIM_STD_WEAPON_CROUCH:
        case ANIM_STD_DUCK_COWER:
            pDuckTask->m_pDuckAnim = NULL;
            if (pDuckTask->m_pMoveAnim == NULL || !pDuckTask->m_bIsAborting)
                pDuckTask->m_bIsFinished = true;
            break;
        case ANIM_STD_WEAPON_CROUCH_FWD:
        case ANIM_STD_WEAPON_CROUCH_BACK:
            pDuckTask->m_pMoveAnim = NULL;
            if (pDuckTask->m_bIsAborting)
                pDuckTask->m_bIsFinished = true;
            break;
        case ANIM_STD_WEAPON_CROUCH_LEFT:
        case ANIM_STD_WEAPON_CROUCH_RIGHT:
            pDuckTask->m_pMoveAnim = NULL;
            pDuckTask->m_vecMoveCommand.x = 0.0f;
            if (pDuckTask->m_bIsAborting)
                pDuckTask->m_bIsFinished = true;
            break;
    }
}

bool CTaskSimpleDuck::CanPedDuck(CPed* pPed)
{
    if (pPed->IsPlayer() && pPed->GetMoveState() >= PEDMOVE_RUN)
        return false;

    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());

    if (!(pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE || pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE || pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SPRAYCAN ||
          pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE)))
        return false;

    return true;
}

bool CTaskSimpleHoldEntity::CanThrowEntity()
{
    if (m_pHoldEntity && m_nOrientateFlags == HOLD_ENTITY_ORIENTATE_BONE && m_nBoneId == PED_HANDR)
        return true;
    return false;
}

CTaskSimplePickUpEntity::CTaskSimplePickUpEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, AnimationId nAnimId, AssocGroupId nAnimGroup,
                                                 float fTimeToAttach) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, nAnimId, nAnimGroup, false), m_fTimeToAttach(fTimeToAttach), m_vecTargetOffset(0.0f, 0.0f, 0.0f)
{}
CTaskSimplePickUpEntity::CTaskSimplePickUpEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, const char* pAnimName, const char* pAnimGroupName,
                                                 int32 nFlags, float fTimeToAttach) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, pAnimName, pAnimGroupName, nFlags), m_fTimeToAttach(fTimeToAttach), m_vecTargetOffset(0.0f, 0.0f, 0.0f)
{}
CTaskSimplePickUpEntity::CTaskSimplePickUpEntity(CEntity* pEntity, const CVector* pVecOffset, uint8 nBone, uint8 nOrientateFlags, CAnimBlock* pAnimBlock,
                                                 CAnimBlendHierarchy* pAnimHierarchy, int32 nFlags, float fTimeToAttach) :
    CTaskSimpleHoldEntity(pEntity, pVecOffset, nBone, nOrientateFlags, pAnimBlock, pAnimHierarchy, nFlags), m_fTimeToAttach(fTimeToAttach), m_vecTargetOffset(0.0f, 0.0f, 0.0f)
{}

CTaskComplexGoPickUpEntity::CTaskComplexGoPickUpEntity(CEntity* pEntity, AssocGroupId nAnimGroup) :
    CTaskComplex(), m_pHoldEntity(pEntity), m_vecAttachOffset(-999.0f, 0.0f, 0.0f), m_vecGoTargetOffset(-999.0f, 0.0f, 0.0f), m_nAnimGroup(nAnimGroup)
{
    if (m_pHoldEntity)
        REGISTER_REFERENCE(m_pHoldEntity, &m_pHoldEntity);
    m_nStartTime = 0;
    m_bAnimsReferenced = false;
}

CTaskComplexGoPickUpEntity::~CTaskComplexGoPickUpEntity()
{
    CLEAR_REFERENCE(m_pHoldEntity);

    if (m_bAnimsReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
        CAnimManager::RemoveAnimBlockRef((int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks));
        m_bAnimsReferenced = false;
    }
}

CTask* CTaskComplexGoPickUpEntity::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    if (m_pHoldEntity == NULL)
        return NULL;

    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        {
            CVector vecDelta = m_pHoldEntity->GetPosition() - pPed->GetPosition();
            pNextSubTask = new CTaskSimpleAchieveHeading(CMaths::ATan2(-vecDelta.x, vecDelta.y), PICKUP_HEADING_CHANGE_RATE, PICKUP_HEADING_TOLERANCE);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
        {
            float fAttachTime = DEFAULT_PICKUP_ATTACH_TIME;
            if (m_nAnimGroup == ANIM_CARRY_BOX)
            {
                float fBoxBottomZ = m_pHoldEntity->GetPosition().z + m_pHoldEntity->GetColModel().GetBoundBoxMin().z;
                if (pPed->GetPosition().z < fBoxBottomZ)
                {
                    m_nAnimGroup = ANIM_CARRY_BOX_105;
                    fAttachTime = DEFAULT_PICKUP_ATTACH_TIME_105;
                }
                else if (pPed->GetPosition().z < fBoxBottomZ + PICKUP_MIDDLE_MAX_HEIGHT)
                {
                    m_nAnimGroup = ANIM_CARRY_BOX_05;
                    fAttachTime = DEFAULT_PICKUP_ATTACH_TIME_05;
                }
            }
            CTaskSimplePickUpEntity* pTask =
                new CTaskSimplePickUpEntity(m_pHoldEntity, &m_vecAttachOffset, PED_HANDR, HOLD_ENTITY_ORIENTATE_PED, ANIM_CARRY_PICKUP, m_nAnimGroup, fAttachTime);
            pNextSubTask = pTask;
            pTask->SetTargetOffset(m_vecGoTargetOffset);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY:
            m_nStartTime = CTimer::GetTimeInMilliseconds();
            if (pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim() == NULL)
                pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(
                    new CTaskSimpleHoldEntity(m_pHoldEntity, &m_vecAttachOffset, PED_HANDR, HOLD_ENTITY_ORIENTATE_PED, ANIM_CARRY_HOLD, ANIM_CARRY_BOX, false));
            return NULL;
    }

    return pNextSubTask;
}

CTask* CTaskComplexGoPickUpEntity::CreateFirstSubTask(CPed* pPed)
{
    if (m_pHoldEntity == NULL)
        return NULL;
    else
    {
        m_nStartTime = CTimer::GetTimeInMilliseconds();
        CVector vecDelta = pPed->GetPosition() - m_pHoldEntity->GetPosition();
        CColModel& HoldCol = CModelInfo::GetColModel(m_pHoldEntity->GetModelIndex());

        m_vecAttachOffset.x = DEFAULT_PICKUP_ATTACH_XOFFSET;
        m_vecAttachOffset.y = -HoldCol.GetBoundBoxMin().y - DEFAULT_PICKUP_ATTACH_YOFFSET;
        m_vecAttachOffset.z = -HoldCol.GetBoundBoxMin().z;

        if (HoldCol.GetBoundBoxMax().x > PICKUP_LONG_SIDE_RATIO * HoldCol.GetBoundBoxMax().y)
            m_pHoldEntity->SetHeading(CMaths::ATan2(-vecDelta.x, vecDelta.y));
        else if (HoldCol.GetBoundBoxMax().y > PICKUP_LONG_SIDE_RATIO * HoldCol.GetBoundBoxMax().x)
            m_pHoldEntity->SetHeading(CMaths::ATan2(-vecDelta.x, vecDelta.y) - HALFPI);
        else if (m_pHoldEntity->GetMatrix().GetUp().z < PICKUP_UPRIGHT_MIN_UP_Z)
            m_pHoldEntity->SetHeading(m_pHoldEntity->GetHeading());

        if (m_pHoldEntity->GetIsTypeObject())
        {
            ((CPhysical*)m_pHoldEntity)->SetMoveSpeed(0.0f, 0.0f, 0.0f);
            ((CPhysical*)m_pHoldEntity)->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            m_pHoldEntity->SetIsStatic(true);
        }
        m_pHoldEntity->UpdateRwMatrix();

        float fSideDot = DotProduct(vecDelta, m_pHoldEntity->GetMatrix().GetRight());
        float fFrontDot = DotProduct(vecDelta, m_pHoldEntity->GetMatrix().GetForward());
        if (fSideDot > CMaths::Abs(fFrontDot))
        {
            m_vecGoTargetOffset.x = HoldCol.GetBoundBoxMax().x + DEFAULT_PICKUP_GOTO_YOFFSET;
            m_vecGoTargetOffset.y = 0.0f;
        }
        else if (fSideDot < -CMaths::Abs(fFrontDot))
        {
            m_vecGoTargetOffset.x = HoldCol.GetBoundBoxMin().x - DEFAULT_PICKUP_GOTO_YOFFSET;
            m_vecGoTargetOffset.y = 0.0f;
        }
        else
        {
            m_vecGoTargetOffset.x = 0.0f;
            if (fFrontDot > 0.0f)
                m_vecGoTargetOffset.y = HoldCol.GetBoundBoxMax().y + DEFAULT_PICKUP_GOTO_YOFFSET;
            else
                m_vecGoTargetOffset.y = HoldCol.GetBoundBoxMin().y - DEFAULT_PICKUP_GOTO_YOFFSET;
        }
        m_vecGoTargetOffset.z = HoldCol.GetBoundBoxMin().z + 1.0f;

        vecDelta = m_pHoldEntity->GetMatrix() * m_vecGoTargetOffset;
        return new CTaskComplexGoToPointAndStandStill(PEDMOVE_WALK, vecDelta, PICKUP_GOTO_TARGET_RADIUS, 0.0f, false, true);
    }
}

CTask* CTaskComplexGoPickUpEntity::ControlSubTask(CPed* pPed)
{
    if (m_nAnimGroup && !m_bAnimsReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nAnimGroup));
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        if (pAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
        else
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
    }

    if (m_pSubTask)
    {
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
                if (CTimer::GetTimeInMilliseconds() > m_nStartTime + MAX_GOTO_TIME)
                {
                    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                    return NULL;
                }
                if (pPed->GetPlayerData())
                {
                    CTaskComplexGoToPointAndStandStill* pTaskGoTo = (CTaskComplexGoToPointAndStandStill*)m_pSubTask;
                    CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();
                    if (pPad)
                    {
                        CVector2D vecStick(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
                        float fInputMag = vecStick.Magnitude() / PAD_STICK_RANGE;
                        float fTargetHeading = CMaths::ATan2(-(pTaskGoTo->GetTarget().x - pPed->GetPosition().x), pTaskGoTo->GetTarget().y - pPed->GetPosition().y);
                        float fInputDirn = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vecStick.x, vecStick.y) - TheCamera.Orientation;
                        if (fInputDirn > fTargetHeading + PI)
                            fInputDirn -= TWOPI;
                        else if (fInputDirn < fTargetHeading - PI)
                            fInputDirn += TWOPI;
                        if (pPad->JumpJustDown() || pPad->SprintJustDown() || (fInputMag > PICKUP_ABORT_STICK_MAG && CMaths::Abs(fInputDirn - fTargetHeading) > PI / 4.0f))
                        {
                            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                            return NULL;
                        }
                    }
                }
                break;
            case CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY:
                if (!((CTaskSimpleHoldEntity*)m_pSubTask)->GetIsAnimPlaying() && !((CTaskSimpleHoldEntity*)m_pSubTask)->GetIsFinished() &&
                    CTimer::GetTimeInMilliseconds() > m_nStartTime + MAX_PICKUP_TIME)
                {
                    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                    return NULL;
                }
                break;
        }
    }

    return m_pSubTask;
}
