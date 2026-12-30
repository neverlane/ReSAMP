#include "TaskGoTo.h"

#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/SurfaceTable.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/EntryExits.h"
#include "../../World/Interiors/Interior.h"
#include "../../World/Interiors/InteriorManager.h"
#include "../../World/Objects/Object.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Events/EventGroup.h"
#include "../Events/EventHandler.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../PedPlacement.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Route.h"
#include "../Wanted.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarAccessories.h"
#include "TaskCarUtils.h"
#include "TaskCollisionResponse.h"
#include "TaskManager.h"
#include "TaskSecondary.h"

#include <float.h>

#define SLIDE_TO_COORD_TIMEOUT 2000
#define SLIDE_TO_COORD_ANIM_TIMEOUT 500

// the cosine of 22.5 degrees
const float g_PedIkDiffDot = CMaths::Cos(PI / 8.0f);

// the squared speed below which a vehicle counts as stopped
const float g_VehicleAtRestSqr = 0.015625f;

const float CTaskSimpleGoTo::ms_fTargetRadius = 0.5f;

// a cosine ease from 1 down to 0 over s in [0, 1]
#define COSINE_EASE_DOWN(s) ((CMaths::Cos((s) * PI) * 0.5f) + 0.5f)

CTaskSimpleGoTo::CTaskSimpleGoTo(const int iMoveState, const CVector& vTarget, const float fTargetRadius) :
    CTaskSimple(), m_iMoveState(iMoveState), m_vTarget(vTarget), m_fTargetRadius(fTargetRadius), m_bDoingIK(false), m_bNewTarget(false), m_TargetSideFlags(0)
{}

CTaskSimpleGoTo::~CTaskSimpleGoTo() {}

bool CTaskSimpleGoTo::HasCircledTarget(CPed* pPed)
{
    CVector pos = pPed->GetPosition();
    if (pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask || CMaths::Abs(pos.z - m_vTarget.z) < GOTO_TARGET_HEIGHT_TOLERANCE)
    {
        if (pos.x < m_vTarget.x)
            m_TargetSideFlags |= GOTO_SIDE_SMALLER_X;
        else if (pos.x > m_vTarget.x)
            m_TargetSideFlags |= GOTO_SIDE_LARGER_X;
        if (pos.y < m_vTarget.y)
            m_TargetSideFlags |= GOTO_SIDE_SMALLER_Y;
        else if (pos.y > m_vTarget.y)
            m_TargetSideFlags |= GOTO_SIDE_LARGER_Y;
        if (m_TargetSideFlags == GOTO_SIDE_ALL)
            return true;
    }
    return false;
}

void CTaskSimpleGoTo::SetUpIK(CPed* pPed)
{
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) || pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (pPed->IsPlayer() && !((CPlayerPed*)pPed)->GetPadFromPlayer()->DisablePlayerControls)
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING || m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    CVector vecToTarget = m_vTarget - pPed->GetPosition();
    float distToTargetSqr = vecToTarget.MagnitudeSqr();
    if (distToTargetSqr > GOTO_IK_MIN_DIST_SQR)
    {
        vecToTarget.Normalise();
        CMatrix& mat = pPed->GetMatrix();
        float dot = DotProduct(vecToTarget, mat.GetForward());
        if (dot < g_PedIkDiffDot)
        {
            CVector lookAtPos = m_vTarget;
            lookAtPos.z = pPed->GetPosition().z;
            lookAtPos += vecToTarget * GOTO_IK_LOOK_AHEAD_DIST;
            lookAtPos.z += GOTO_IK_HEAD_HEIGHT;
            rw::V3d offsetPos = lookAtPos;
            g_ikChainMan.LookAt("TaskGoTo", pPed, NULL, GOTO_IK_LOOK_TIME, -1, &offsetPos, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                false);
            m_bDoingIK = true;
        }
    }
}

void CTaskSimpleGoTo::QuitIK(CPed* pPed)
{
    if (m_bDoingIK && g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed);
}

CTaskSimpleGoToPoint::CTaskSimpleGoToPoint(const int iMoveState, const CVector& vTarget, const float fTargetRadius, const bool bSlowSmoothlyApproachTarget,
                                           const bool bMustOverShootTarget) :
    CTaskSimpleGoTo(iMoveState, vTarget, fTargetRadius), m_bSlowSmoothlyApproachTarget(bSlowSmoothlyApproachTarget), m_bMustOverShootTarget(bMustOverShootTarget),
    m_bAborting(false), m_bSuccessful(false), m_bDontCompleteThisFrame(false)
{}

CTaskSimpleGoToPoint::~CTaskSimpleGoToPoint() {}

bool CTaskSimpleGoToPoint::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    QuitIK(pPed);
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        {
            CTaskSimpleStandStill task(0, false, false, 8.0f);
            task.ProcessPed(pPed);
        }
        return true;
    }
    m_bAborting = true;
    return false;
}

const float CTaskSimpleAchieveHeading::ms_fHeadingTolerance = 0.2f;
const float CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac = 0.5f;

bool CTaskSimpleGoToPoint::ProcessPed(CPed* pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (HasCircledTarget(pPed) && !m_bDontCompleteThisFrame)
    {
        m_bSuccessful = true;
        QuitIK(pPed);
        return true;
    }
    if (pPed->m_nPedFlags.bHasJustLeftCar)
        pPed->m_nPedFlags.bHasJustLeftCar = false;
    else if (pPed->m_nPedFlags.bHasJustSoughtCover)
        pPed->m_nPedFlags.bHasJustSoughtCover = false;
    else
    {
        const CVector& vPedPos = pPed->GetPosition();
        const CVector& vTarget = m_vTarget;
        CVector vDiff;
        CVector2D vDir;
        vDiff.FromSubtract(vTarget, vPedPos);
        const float dz = CMaths::Abs(vPedPos.z - vTarget.z);
        vDir = vDiff;
        const float fDistSqr = vDir.MagnitudeSqr();
        vDir.Normalise();
        if (pPed->GetPedIntelligence()->GetTaskDuck(false))
        {
            float fSpeed = GOTO_DUCK_RUN_SPEED;
            if (m_iMoveState == PEDMOVE_WALK)
                fSpeed = GOTO_DUCK_WALK_SPEED;
            pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, -fSpeed));
        }
        else
        {
            pPed->SetMoveState((eMoveState)m_iMoveState);
            if (pPed->IsPlayer())
            {
                if (((CPlayerPed*)pPed)->GetPadFromPlayer()->DisablePlayerControls)
                {
                    ((CPlayerPed*)pPed)->SetPlayerMoveBlendRatio(NULL);
                    ((CPlayerPed*)pPed)->SetRealMoveAnim();
                }
                else
                {
                    bool bCanSprint = false;
                    if (!CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
                        !(pPed->GetPedIntelligence()->GetTaskHold(false) && pPed->GetPedIntelligence()->GetTaskHold(false)->GetIsAnimPlaying()))
                    {
                        CAnimBlendAssocGroup* pAssocGroup = CAnimManager::GetAnimBlendAssoc(pPed->m_motionAnimGroup);
                        if (!pPed->GetPlayerData()->m_bPlayerSprintDisabled && !g_surfaceInfos.CantSprintOn(pPed->m_LastMaterialToHaveBeenStandingOn) &&
                            pAssocGroup->GetAnimation(ANIM_STD_RUN)->GetAnimHierarchy() != pAssocGroup->GetAnimation(ANIM_STD_RUNFAST)->GetAnimHierarchy())
                            bCanSprint = true;
                    }
                    if (bCanSprint && ((CPlayerPed*)pPed)->ControlButtonSprint(SPRINT_ON_FOOT) >= 1.0f)
                        pPed->SetMoveState(PEDMOVE_SPRINT);
                    else if (pPed->GetMoveState() == PEDMOVE_SPRINT)
                        pPed->SetMoveState(PEDMOVE_RUN);
                    if (m_bSlowSmoothlyApproachTarget)
                        ((CPlayerPed*)pPed)->SetPlayerMoveBlendRatio(&m_vTarget);
                    else
                        ((CPlayerPed*)pPed)->SetPlayerMoveBlendRatio(NULL);
                    ((CPlayerPed*)pPed)->SetRealMoveAnim();
                }
            }
            else
                pPed->SetMoveAnim();
        }
        const bool bInRange = fDistSqr < m_fTargetRadius * m_fTargetRadius;
        CVector vDiffLast;
        vDiffLast.FromSubtract(vTarget, m_vLastPedPos);
        const bool bHasOverShotTarget = vDiff.x * vDiffLast.x + vDiff.y * vDiffLast.y < 0.0f;
        m_vLastPedPos = vPedPos;
        if (bInRange && !m_bDontCompleteThisFrame && (pPed->m_nPedFlags.bIgnoreHeightCheckOnGotoPointTask || dz < GOTO_TARGET_HEIGHT_TOLERANCE) &&
            (!m_bMustOverShootTarget || bHasOverShotTarget))
        {
            m_bSuccessful = true;
            QuitIK(pPed);
            return true;
        }
        if (!m_bMustOverShootTarget)
        {
            CVector projDiff;
            projDiff.FromAdd(vPedPos, pPed->m_vecMoveSpeed * CTimer::GetTimeStep());
            projDiff.FromSubtract(vTarget, projDiff);
            float d1 = vDiff.x * projDiff.x + vDiff.y * projDiff.y;
            if (d1 <= 0.0f && !m_bDontCompleteThisFrame)
            {
                m_bSuccessful = true;
                QuitIK(pPed);
                return true;
            }
        }
        if (m_bAborting)
        {
            QuitIK(pPed);
            return true;
        }
        float fDesiredHeading = CMaths::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
        fDesiredHeading = CMaths::LimitRadianAngle(fDesiredHeading);
        pPed->SetDesiredHeading(fDesiredHeading);
    }
    if (m_bNewTarget)
    {
        QuitIK(pPed);
        m_bNewTarget = false;
    }
    SetUpIK(pPed);
    m_bDontCompleteThisFrame = false;
    return false;
}

CTaskSimpleGoToPointFine::CTaskSimpleGoToPointFine(float moveBlendRatio, CVector targetPos, float targetRadius, CEntity* pEntityWhichMayObscureWaypoint) :
    CTaskSimpleGoTo(PEDMOVE_WALK, targetPos, targetRadius)
{
    m_moveBlendRatio = moveBlendRatio;
}

CTaskSimpleGoToPointFine::~CTaskSimpleGoToPointFine() {}

bool CTaskSimpleGoToPointFine::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    QuitIK(pPed);
    Finish(pPed);
    return true;
}

void CTaskSimpleGoToPointFine::Finish(CPed* pPed)
{
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    pPed->SetMoveState((eMoveState)m_iMoveState);
    pPed->SetMoveAnim();
}

bool CTaskSimpleGoToPointFine::ProcessPed(CPed* pPed)
{
    CVector pedToTarget = m_vTarget - pPed->GetPosition();
    pedToTarget.z = 0.0f;
    float distToTargetSq = pedToTarget.MagnitudeSqr();
    if (distToTargetSq <= m_fTargetRadius * m_fTargetRadius)
    {
        QuitIK(pPed);
        Finish(pPed);
        return true;
    }
    if (HasCircledTarget(pPed))
    {
        QuitIK(pPed);
        Finish(pPed);
        return true;
    }

    SetBlendedMoveAnim(pPed);
    float heading = CMaths::GetRadianAngleBetweenPoints(pedToTarget.x, pedToTarget.y, 0.0f, 0.0f);
    heading = CMaths::LimitRadianAngle(heading);
    pPed->SetDesiredHeading(heading);
    SetUpIK(pPed);
    return false;
}

float CTaskSimpleGoToPointFine::BaseRatio(eMoveState movestate)
{
    switch (movestate)
    {
        case PEDMOVE_NONE:
            return 0.0f;
        case PEDMOVE_WALK:
            return 1.0f;
        case PEDMOVE_RUN:
            return 2.0f;
        case PEDMOVE_SPRINT:
            return 3.0f;
        default:
            return 0.0f;
    }
}

void CTaskSimpleGoToPointFine::SetBlendedMoveAnim(CPed* pPed)
{
    CAnimBlendAssociation* pIdle = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE);
    CAnimBlendAssociation* pWalk = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WALK);
    CAnimBlendAssociation* pRun = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUN);
    CAnimBlendAssociation* pSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUNFAST);
    CAnimBlendAssociation* pIdleTired = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        if (pPed->GetPedIntelligence()->GetTaskDuck(false))
        {
            float fSpeed = m_moveBlendRatio * 0.5f;
            if (fSpeed > 1.0f)
                fSpeed = 1.0f;
            pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, -fSpeed));
            return;
        }
    }

    if (pPed->m_nPedFlags.bResetWalkAnims)
    {
        if (pWalk)
            pWalk->SetCurrentTime(0.0f);
        if (pRun)
            pRun->SetCurrentTime(0.0f);
        if (pSprint)
            pSprint->SetCurrentTime(0.0f);
        pPed->m_nPedFlags.bResetWalkAnims = false;
    }

    if (m_moveBlendRatio == 0.0f)
    {
        if (!pIdle)
            pIdle = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
        if (pWalk)
            delete pWalk;
        if (pRun)
            delete pRun;
        if (pSprint)
            delete pSprint;
        pPed->m_eMoveState = PEDMOVE_STILL;
        m_iMoveState = PEDMOVE_STILL;
    }
    else
    {
        if (pIdle)
        {
            if (pWalk)
                pWalk->SetCurrentTime(0.0f);
            if (pRun)
                pRun->SetCurrentTime(0.0f);
            delete pIdle;
        }

        if (pIdleTired)
        {
            pIdleTired->SetBlendDelta(-4.0f);
            delete pIdleTired;
        }

        if (m_moveBlendRatio <= 1.0)
        {
            if (!pWalk)
            {
                pWalk = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(1.0f);
            pWalk->SetBlendDelta(0.0f);
            if (pRun)
                delete pRun;
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            m_iMoveState = PEDMOVE_WALK;
        }
        else if (m_moveBlendRatio <= 2.0)
        {
            if (!pWalk)
            {
                pWalk = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK);
                pWalk->SetBlendAmount(0.0f);
                pWalk->SetSpeed(1.0f);
            }
            pWalk->SetFlag(ABA_FLAG_ISPLAYING);
            pWalk->SetBlendAmount(2.0f - m_moveBlendRatio);
            pWalk->SetBlendDelta(0.0f);
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(m_moveBlendRatio - 1.0f);
            pRun->SetBlendDelta(0.0f);
            if (pSprint)
                delete pSprint;
            pPed->SetMoveState(PEDMOVE_RUN);
            pPed->m_eMoveStateAnim = PEDMOVE_RUN;
            m_iMoveState = PEDMOVE_RUN;
        }
        else if (m_moveBlendRatio <= 3.0)
        {
            if (pWalk)
                delete pWalk;
            if (!pRun)
            {
                pRun = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN);
                pRun->SetBlendAmount(0.0f);
                pRun->SetSpeed(1.0f);
            }
            pRun->SetFlag(ABA_FLAG_ISPLAYING);
            pRun->SetBlendAmount(3.0f - m_moveBlendRatio);
            pRun->SetBlendDelta(0.0f);
            if (!pSprint)
            {
                pSprint = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUNFAST);
                pSprint->SetBlendAmount(0.0f);
                pSprint->SetSpeed(1.0f);
            }
            pSprint->SetFlag(ABA_FLAG_ISPLAYING);
            pSprint->SetBlendAmount(m_moveBlendRatio - 2.0f);
            pSprint->SetBlendDelta(0.0f);
            pPed->SetMoveState(PEDMOVE_SPRINT);
            pPed->m_eMoveStateAnim = PEDMOVE_SPRINT;
            m_iMoveState = PEDMOVE_SPRINT;
        }
    }
}

void CTaskSimpleGoToPointFine::SetTargetPos(CVector targetPos)
{
    SetTarget(targetPos, CTaskSimpleGoTo::ms_fTargetRadius, false);
}

void CTaskSimpleGoToPointFine::SetMoveRatio(float moveRatio)
{
    m_moveBlendRatio = moveRatio;
}

CTaskSimpleAchieveHeading::CTaskSimpleAchieveHeading(const float fDesiredHeading, const float fHeadingChangeRateFrac, const float fHeadingTolerance) :
    CTaskSimple(), m_bDoingIK(false)
{
    SetHeading(fDesiredHeading, fHeadingChangeRateFrac, fHeadingTolerance, true);
}

CTaskSimpleAchieveHeading::~CTaskSimpleAchieveHeading() {}

void CTaskSimpleAchieveHeading::QuitIK(CPed* pPed)
{
    if (m_bDoingIK && g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed);
}

bool CTaskSimpleAchieveHeading::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    QuitIK(pPed);
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        pPed->SetDesiredHeading(pPed->GetCurrentHeading());
        pPed->RestoreHeadingRate();
        return true;
    }
    m_fHeadingTolerance = TWOPI;
    pPed->SetDesiredHeading(pPed->GetCurrentHeading());
    return false;
}

void CTaskSimpleAchieveHeading::SetUpIK(CPed* pPed)
{
    if (pPed->IsPlayer() && !((CPlayerPed*)pPed)->GetPadFromPlayer()->DisablePlayerControls)
        return;
    if (!pPed->GetIsOnScreen() || m_bDoingIK || g_ikChainMan.GetLookAtEntity(pPed) || pPed->GetPedIntelligence()->GetTaskSecondaryIK())
        return;
    if (m_pParent && (m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_OTHER_PED_WHILE_WANDERING || m_pParent->GetTaskType() == CTaskTypes::TASK_COMPLEX_AVOID_ENTITY))
        return;
    CVector lookAtPos;
    lookAtPos.x = pPed->GetPosition().x + GOTO_IK_LOOK_AHEAD_DIST * CMaths::Sin(m_fDesiredHeading);
    lookAtPos.y = pPed->GetPosition().y + GOTO_IK_LOOK_AHEAD_DIST * CMaths::Cos(m_fDesiredHeading);
    lookAtPos.z = pPed->GetPosition().z + GOTO_IK_HEAD_HEIGHT;
    rw::V3d offsetPos = lookAtPos;
    g_ikChainMan.LookAt("TaskAchvHeading", pPed, NULL, GOTO_IK_LOOK_TIME, -1, &offsetPos, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                        false);
    m_bDoingIK = true;
}

const float CTaskComplexGoToPointAndStandStill::ms_fTargetRadius = 0.5f;
const float CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance = 2.0f;

bool CTaskSimpleAchieveHeading::ProcessPed(CPed* pPed)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return true;
    pPed->RestoreHeadingRate();
    pPed->SetHeadingChangeRate(pPed->GetHeadingChangeRate() * m_fHeadingChangeRateFrac);
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    pPed->SetDesiredHeading(m_fDesiredHeading);
    float fDiff = CMaths::Abs(CMaths::LimitRadianAngle(CMaths::Abs(m_fDesiredHeading - pPed->GetCurrentHeading())));
    if (fDiff < m_fHeadingTolerance)
    {
        pPed->SetDesiredHeading(pPed->GetCurrentHeading());
        pPed->RestoreHeadingRate();
        QuitIK(pPed);
        return true;
    }
    SetUpIK(pPed);
    return false;
}

CTaskComplexGoToPointAndStandStill::CTaskComplexGoToPointAndStandStill(const int iMoveState, const CVector& vTarget, const float fTargetRadius, const float fSlowDownDistance,
                                                                       const bool bMustOvershootTarget, const bool bStopExactly) :
    CTaskComplex(), m_iMoveState(iMoveState), m_bMustOverShootTarget(bMustOvershootTarget), m_bStopExactly(bStopExactly), m_bTrackingEntity(false), m_bWasSuccessful(false)
{
    SetTarget(vTarget, fTargetRadius, fSlowDownDistance);
    if (m_bStopExactly)
    {
        m_bMustOverShootTarget = false;
        if (iMoveState > PEDMOVE_WALK)
            m_fTargetRadius = 1.0f > m_fTargetRadius ? 1.0f : m_fTargetRadius;
        else
            m_fTargetRadius = 0.5f > m_fTargetRadius ? 0.5f : m_fTargetRadius;
        m_fSlowDownDistance = 0.0f;
    }
}

CTaskComplexGoToPointAndStandStill::~CTaskComplexGoToPointAndStandStill() {}

CTask* CTaskComplexGoToPointAndStandStill::CreateNextSubTask(CPed* pPed)
{
    CTask* p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            if (pPed->m_nPedFlags.bInVehicle)
                p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            m_bWasSuccessful = ((CTaskSimpleGoToPoint*)m_pSubTask)->WasTaskSuccessful();
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
    }
    return p;
}

void CTaskComplexGoToPointAndStandStill::SelectMoveState(CTaskSimpleGoToPoint* pGoToPoint, CPed* pPed, float fRunDistance, float fSprintDistance) const
{
    CVector vDiff = pPed->GetPosition() - pGoToPoint->GetTarget();
    vDiff.z = 0.0f;
    float fDistSqr = vDiff.MagnitudeSqr();
    if (fDistSqr < fRunDistance * fRunDistance)
        pGoToPoint->SetMoveState(PEDMOVE_WALK);
    else if (fDistSqr < fSprintDistance * fSprintDistance)
        pGoToPoint->SetMoveState(PEDMOVE_RUN);
    else
        pGoToPoint->SetMoveState(PEDMOVE_SPRINT);
}

CTask* CTaskComplexGoToPointAndStandStill::CreateFirstSubTask(CPed* pPed)
{
    m_bNewTarget = false;
    if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
}

CTask* CTaskComplexGoToPointAndStandStill::CreateSubTask(int iSubTaskType, CPed* pPed) const
{
    CTask* pSubTask;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            pSubTask = new CTaskSimpleGoToPoint(m_iMoveState, m_vTarget, m_fTargetRadius, false, m_bMustOverShootTarget);
            {
                CTaskSimpleGoToPoint* p = (CTaskSimpleGoToPoint*)pSubTask;
                if (m_bTrackingEntity)
                    p->SetDontCompleteThisFrame();
                if (m_iMoveState == PEDMOVE_RUN)
                    SelectMoveState(p, pPed, m_fSlowDownDistance, GOTO_NEVER_SPRINT_DIST);
                else if (m_iMoveState == PEDMOVE_SPRINT)
                    SelectMoveState(p, pPed, m_fSlowDownDistance, GOTO_SPRINT_DIST);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (m_bStopExactly && m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
            {
                float fDist = DotProduct(m_vTarget - pPed->GetPosition(), pPed->m_pMat->GetForward());
                if (pPed->m_extractedVelocity.y < GOTO_STOP_MIN_EXTRACTED_SPEED)
                    fDist = 8.0f;
                else
                {
                    if (fDist > GOTO_STOP_MIN_DIST)
                    {
                        fDist = fDist / (pPed->m_extractedVelocity.y * 0.5f);
                        fDist = 50.0f / ((fDist - 1.0f) * CTimer::GetTimeStep());
                        if (fDist > 16.0f)
                            fDist = 16.0f;
                    }
                    else
                        fDist = 16.0f;
                }
                pSubTask = new CTaskSimpleStandStill(GOTO_STOP_EXACTLY_STAND_TIME, false, true, fDist);
            }
            else
                pSubTask = new CTaskSimpleStandStill(1, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            pSubTask = new CTaskSimplePause(1);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
        default:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexGoToPointAndStandStill::ControlSubTask(CPed* pPed)
{
    if (m_bNewTarget)
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            return CreateFirstSubTask(pPed);
    }
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CTaskSimpleGoToPoint* p = (CTaskSimpleGoToPoint*)m_pSubTask;
        if (m_iMoveState == PEDMOVE_RUN)
            SelectMoveState(p, pPed, m_fSlowDownDistance, GOTO_NEVER_SPRINT_DIST);
        else if (m_iMoveState == PEDMOVE_SPRINT)
            SelectMoveState(p, pPed, m_fSlowDownDistance, GOTO_SPRINT_DIST);
    }
    return m_pSubTask;
}

CPointRoute CTaskComplexFollowPointRoute::ms_pointRoute;
const float CTaskComplexFollowPointRoute::ms_fTargetRadius = 0.5f;
const float CTaskComplexFollowPointRoute::ms_fSlowDownDistance = 5.0f;

CTaskComplexFollowPointRoute::CTaskComplexFollowPointRoute(const int iMoveState, const CPointRoute& route, const int iMode, const float fTargetRadius,
                                                           const float fSlowDownDistance, const bool bMustOvershootTarget, const bool bUseBlending,
                                                           const bool bStandStillAfterMove) :
    CTaskComplex(), m_iMoveState(iMoveState), m_iMode(iMode), m_bMustOvershootTarget(bMustOvershootTarget), m_bUseBlending(bUseBlending),
    m_bStandStillAfterMove(bStandStillAfterMove)
{
    if (m_bUseBlending)
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    m_pRoute = new CPointRoute;
    SetRoute(route, fTargetRadius, fSlowDownDistance, true);
}

CTaskComplexFollowPointRoute::~CTaskComplexFollowPointRoute()
{
    if (m_pRoute)
        delete m_pRoute;
}

void CTaskComplexFollowPointRoute::SetRoute(const CPointRoute& route, const float fTargetRadius, const float fSlowDownDistance, const bool bForce)
{
    if (bForce || *m_pRoute != route || m_fTargetRadius != fTargetRadius || m_fSlowDownDistance != fSlowDownDistance)
    {
        *m_pRoute = route;
        m_fTargetRadius = fTargetRadius;
        m_fSlowDownDistance = fSlowDownDistance;
        m_iProgress = 0;
        m_iRouteTraversals = 0;
        m_bNewRoute = true;
        if (m_bUseBlending)
        {
            m_SpeedDecreaseDistance = 0.0f;
            m_SpeedIncreaseDistance = 0.0f;
            m_SpeedDecreaseAmt = 0.0f;
            m_SpeedIncreaseAmt = 0.0f;
            m_bSlowingDown = false;
            m_bSpeedingUp = true;
        }
    }
}

bool CTaskComplexFollowPointRoute::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (pEvent && m_iProgress + 1 < m_pRoute->GetSize())
    {
        const CVehicle* pVehicle;
        CTaskSimpleGoTo* gotoTask = NULL;
        switch (pEvent->GetEventType())
        {
            case CEventTypes::EVENT_VEHICLE_COLLISION:
                pVehicle = ((const CEventVehicleCollision*)pEvent)->GetVehicle();
                break;
            default:
                pVehicle = NULL;
                break;
        }
        switch (m_pSubTask->GetTaskType())
        {
            case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
            case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
                gotoTask = (CTaskSimpleGoTo*)m_pSubTask;
                break;
        }
        if (gotoTask && pVehicle && ((CVehicle*)pVehicle)->m_vecMoveSpeed.MagnitudeSqr() < g_VehicleAtRestSqr &&
            CPedGeometryAnalyser::IsEntityBlockingTarget((CEntity*)pVehicle, gotoTask->GetTarget(), gotoTask->GetTargetRadius()))
            gotoTask->SetTargetRadius((pPed->GetPosition() - pVehicle->GetPosition()).Magnitude2D());
    }
    if (iPriority == ABORT_PRIORITY_LEISURE)
        m_pRoute->Clear();
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

int CTaskComplexFollowPointRoute::GetSubTaskType()
{
    int iSubTaskType = CTaskTypes::TASK_NONE;
    if (m_pRoute->GetSize() == 0)
        iSubTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_iProgress + 1 < m_pRoute->GetSize())
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    else if (m_iProgress + 1 == m_pRoute->GetSize())
    {
        if (m_bStandStillAfterMove)
            iSubTaskType = CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL;
        else
            iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT;
    }
    else if (m_iProgress == m_pRoute->GetSize())
    {
        m_iRouteTraversals++;
        switch (m_iMode)
        {
            case TICKET_SINGLE:
                iSubTaskType = CTaskTypes::TASK_FINISHED;
                if (m_bUseBlending)
                {
                    m_bWillSlowDown = false;
                    m_bSlowingDown = false;
                    m_bSpeedingUp = false;
                }
                break;
            case TICKET_RETURN:
                if (m_iRouteTraversals == 1)
                {
                    m_pRoute->Reverse();
                    m_iProgress = 0;
                    iSubTaskType = GetSubTaskType();
                }
                else
                    iSubTaskType = CTaskTypes::TASK_FINISHED;
                break;
            case TICKET_SEASON:
                m_pRoute->Reverse();
                m_iProgress = 0;
                iSubTaskType = GetSubTaskType();
                break;
            case TICKET_LOOP:
                m_iProgress = 0;
                iSubTaskType = GetSubTaskType();
                break;
        }
    }
    return iSubTaskType;
}

CTask* CTaskComplexFollowPointRoute::CreateSubTask(const int iTaskType, CPed* pPed)
{
    CTask* p = NULL;
    switch (iTaskType)
    {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            p = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
            p = new CTaskSimpleGoToPoint(m_iMoveState, m_pRoute->Get(m_iProgress), CTaskSimpleGoTo::ms_fTargetRadius, false, m_bMustOvershootTarget);
            break;
        case CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE:
            p = new CTaskSimpleGoToPointFine(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState), m_pRoute->Get(m_iProgress), CTaskSimpleGoTo::ms_fTargetRadius, NULL);
            if (m_bSlowingDown && m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
                ((CTaskSimpleGoTo*)p)->SetTargetSideFlags(((CTaskSimpleGoTo*)m_pSubTask)->GetTargetSideFlags());
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        {
            float fSlowDownDistance = m_fSlowDownDistance;
            switch (m_iMode)
            {
                case TICKET_RETURN:
                    if (m_iRouteTraversals == 0)
                        fSlowDownDistance = 0.0f;
                    break;
                case TICKET_SEASON:
                    fSlowDownDistance = 0.0f;
                    break;
                case TICKET_LOOP:
                    fSlowDownDistance = 0.0f;
                    break;
            }
            p = new CTaskComplexGoToPointAndStandStill(m_iMoveState, m_pRoute->Get(m_iProgress), m_fTargetRadius, fSlowDownDistance, false, false);
            break;
        }
        case CTaskTypes::TASK_NONE:
            p = new CTaskSimpleNone();
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            p = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_FINISHED:
            p = NULL;
            break;
    }
    return p;
}

CTask* CTaskComplexFollowPointRoute::CreateNextSubTask(CPed* pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_FINISHED)
        return NULL;
    else
    {
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
        {
            if (pPed->m_nPedFlags.bInVehicle)
                return NULL;
            return CreateFirstSubTask(pPed);
        }
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_NONE)
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT && m_iProgress + 1 == m_pRoute->GetSize() && !m_bStandStillAfterMove)
            return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        m_iProgress++;
        int iSubTaskType = GetSubTaskType();
        if (m_bUseBlending)
            iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
        return CreateSubTask(iSubTaskType, pPed);
    }
}

int CTaskComplexFollowPointRoute::CalcGoToTaskType(CPed* pPed, int iSubTaskType)
{
    m_bWillSlowDown = false;
    m_SpeedIncreaseAmt = m_SpeedDecreaseAmt;
    if (m_iMoveState > PEDMOVE_WALK)
    {
        int index = m_iProgress;
        if (index >= m_pRoute->GetSize())
            index = m_pRoute->GetSize() - 1;
        if (index < 0)
            return iSubTaskType;
        CVector vec_to_current;
        vec_to_current = m_pRoute->Get(index) - GetLastWaypoint(pPed);
        vec_to_current.z = 0.0f;
        vec_to_current.Normalise();
        CVector vec_to_next = GetNextWaypoint(pPed) - m_pRoute->Get(index);
        vec_to_next.z = 0.0f;
        vec_to_next.Normalise();
        float dot = DotProduct(vec_to_current, vec_to_next);
        if (dot < ROUTE_CORNER_MIN_DOT)
        {
            float amt = 1.0f + (dot + 1.0f) / -ROUTE_CORNER_SLOW_RANGE;
            if (amt < 0.0f)
                amt = 0.0f;
            else if (amt > 1.0f)
                amt = 1.0f;
            if (m_iMoveState == PEDMOVE_SPRINT)
            {
                amt *= ROUTE_CORNER_SPRINT_SLOW_SCALE;
                m_SpeedDecreaseDistance = ROUTE_CORNER_SPRINT_SLOW_DIST;
                m_SpeedIncreaseDistance = ROUTE_CORNER_SPRINT_SPEEDUP_DIST;
            }
            else
            {
                amt *= ROUTE_CORNER_SLOW_SCALE;
                m_SpeedDecreaseDistance = ROUTE_CORNER_SLOW_DIST;
                m_SpeedIncreaseDistance = ROUTE_CORNER_SPEEDUP_DIST;
            }
            m_SpeedDecreaseAmt = amt;
            m_bWillSlowDown = true;
        }
        else
            m_bWillSlowDown = false;
    }
    if (m_bSlowingDown && (iSubTaskType == CTaskTypes::TASK_SIMPLE_GO_TO_POINT || iSubTaskType == CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL))
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = true;
        iSubTaskType = CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE;
    }
    else
    {
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
    }
    return iSubTaskType;
}

CTask* CTaskComplexFollowPointRoute::CreateFirstSubTask(CPed* pPed)
{
    m_bNewRoute = false;
    if (m_bUseBlending)
    {
        m_SpeedDecreaseDistance = 0.0f;
        m_SpeedIncreaseDistance = 0.0f;
        m_SpeedDecreaseAmt = 0.0f;
        m_SpeedIncreaseAmt = 0.0f;
    }
    if (m_pRoute->GetSize() == 0)
        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
    else if (pPed->m_nPedFlags.bInVehicle)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else
    {
        if (m_iMode != TICKET_SINGLE)
        {
            int iBestProgress = -1;
            float fMinDist = FLT_MAX;
            int i;
            const CVector& vPos = pPed->GetPosition();
            const int N = m_pRoute->GetSize();
            for (i = 0; i < N; i++)
            {
                const int i0 = i % N;
                const int i1 = (i + 1) % N;
                const CVector& v0 = m_pRoute->Get(i0);
                const CVector& v1 = m_pRoute->Get(i1);
                CVector w;
                w.FromSubtract(v1, v0);
                const float l = w.Magnitude();
                w.Normalise();
                CVector vDiff;
                vDiff.FromSubtract(vPos, v0);
                const float t = DotProduct(w, vDiff);
                if (t > 0.0f && t < l)
                {
                    CVector p = w;
                    p *= t;
                    p += v0;
                    vDiff.FromSubtract(vPos, p);
                    const float f2 = vDiff.MagnitudeSqr();
                    if (f2 < fMinDist * fMinDist)
                    {
                        fMinDist = f2;
                        iBestProgress = i1;
                    }
                }
            }
            fMinDist = FLT_MAX;
            if (iBestProgress == -1)
            {
                for (i = 0; i < N; i++)
                {
                    CVector vDiff;
                    vDiff.FromSubtract(vPos, m_pRoute->Get(i));
                    const float f2 = vDiff.MagnitudeSqr();
                    if (f2 < fMinDist * fMinDist)
                    {
                        fMinDist = f2;
                        iBestProgress = i;
                    }
                }
            }
            m_iProgress = iBestProgress;
        }
        int iSubTaskType = GetSubTaskType();
        if (m_bUseBlending)
            iSubTaskType = CalcGoToTaskType(pPed, iSubTaskType);
        return CreateSubTask(iSubTaskType, pPed);
    }
}

float CTaskComplexFollowPointRoute::CalcBlendRatio(CPed* ped, bool slowing)
{
    float sd2, d2, s, m;
    if (slowing)
    {
        d2 = (m_pRoute->Get(m_iProgress) - ped->GetPosition()).MagnitudeSqr();
        sd2 = m_SpeedDecreaseDistance * m_SpeedDecreaseDistance;
    }
    else
    {
        d2 = (ped->GetPosition() - GetLastWaypoint(ped)).MagnitudeSqr();
        sd2 = m_SpeedIncreaseDistance * m_SpeedIncreaseDistance;
    }
    if (d2 < sd2)
    {
        s = d2 / sd2;
        if (s < 0.0f)
            s = 0.0f;
        else if (s > 1.0f)
            s = 1.0f;
        m = COSINE_EASE_DOWN(s);
        if (slowing)
            m *= m_SpeedDecreaseAmt;
        else
            m *= m_SpeedIncreaseAmt;
        return CMaths::Max(CTaskSimpleGoToPointFine::BaseRatio(PEDMOVE_WALK), CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState) - m);
    }
    return -1.0f;
}

CVector CTaskComplexFollowPointRoute::GetLastWaypoint(CPed* ped)
{
    if (m_pRoute->GetSize() == 1)
        return m_pRoute->Get(0);
    switch (m_iMode)
    {
        case TICKET_SINGLE:
        case TICKET_RETURN:
        case TICKET_SEASON:
        case TICKET_LOOP:
            if (m_iProgress == 0)
            {
                if (m_iRouteTraversals > 0)
                    return m_pRoute->Get(m_pRoute->GetSize() - 1);
                return ped->GetPosition();
            }
            return m_pRoute->Get(m_iProgress - 1);
    }
    return CVector(0.0f, 0.0f, 0.0f);
}

CVector CTaskComplexFollowPointRoute::GetNextWaypoint(CPed* ped)
{
    if (m_pRoute->GetSize() == 1)
        return m_pRoute->Get(0);
    switch (m_iMode)
    {
        case TICKET_SINGLE:
        case TICKET_RETURN:
        case TICKET_SEASON:
            if (m_iProgress + 1 >= m_pRoute->GetSize())
                return m_pRoute->Get(m_iProgress - 1);
            return m_pRoute->Get(m_iProgress + 1);
        case TICKET_LOOP:
            if (m_iProgress + 1 == m_pRoute->GetSize())
                return m_pRoute->Get(0);
            return m_pRoute->Get(m_iProgress + 1);
        default:
            return CVector(0.0f, 0.0f, 0.0f);
    }
}

CTask* CTaskComplexFollowPointRoute::ControlSubTask(CPed* pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
        return m_pSubTask;
    if (pPed->GetPedIntelligence()->GetStaticCounter() > CPedIntelligence::ms_iStaticCounterStuckCount)
        return NULL;
    if (m_pRoute->GetSize() <= 0)
        return NULL;
    if (m_bNewRoute)
        return CreateFirstSubTask(pPed);
    if (m_bUseBlending && m_pSubTask->GetTaskType() == CTaskTypes::TASK_NONE)
    {
        m_bWillSlowDown = false;
        m_bSlowingDown = false;
        m_bSpeedingUp = false;
        return m_pSubTask;
    }
    if (m_bUseBlending)
    {
        float r;
        if (m_bSlowingDown && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, true);
            if (r < 0.0f)
                r = CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState);
            ((CTaskSimpleGoToPointFine*)m_pSubTask)->SetMoveRatio(r);
        }
        else if (m_bSpeedingUp && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
        {
            r = CalcBlendRatio(pPed, false);
            if (r >= 0.0f)
                ((CTaskSimpleGoToPointFine*)m_pSubTask)->SetMoveRatio(r);
            else
            {
                m_bSpeedingUp = false;
                ((CTaskSimpleGoToPointFine*)m_pSubTask)->SetMoveRatio(CTaskSimpleGoToPointFine::BaseRatio((eMoveState)m_iMoveState));
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT, pPed);
            }
        }
        if (m_bWillSlowDown && !m_bSlowingDown)
        {
            r = CalcBlendRatio(pPed, true);
            if (r >= 0.0f)
            {
                m_bWillSlowDown = false;
                m_bSlowingDown = true;
                m_bSpeedingUp = false;
                if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE)
                {
                    CTask* gtpf = CreateSubTask(CTaskTypes::TASK_SIMPLE_GO_TO_POINT_FINE, pPed);
                    ((CTaskSimpleGoToPointFine*)gtpf)->SetMoveRatio(r);
                    return gtpf;
                }
                ((CTaskSimpleGoToPointFine*)m_pSubTask)->SetMoveRatio(r);
            }
        }
    }
    return m_pSubTask;
}

CTaskComplexGotoDoorAndOpen::CTaskComplexGotoDoorAndOpen(CObject* pDoor) :
    m_pDoor(pDoor), m_bDoor(true), m_bOpenedDoor(false), m_bDoorWasLocked(false), m_bPlayerControlDisabled(false)
{
    if (m_pDoor)
        REGISTER_REFERENCE(m_pDoor, (CEntity**)&m_pDoor);
}

static const float offsetFromDoorHinge = 0.75f;
static const float offsetBeforeOpen = -0.5f;
static const float offsetGoingIn = 2.0f;

CTaskComplexGotoDoorAndOpen::CTaskComplexGotoDoorAndOpen(const CVector& target1, const CVector& target2) :
    m_pDoor(NULL), m_bDoor(false), m_bOpenedDoor(false), m_target1(target1), m_target2(target2), m_bPlayerControlDisabled(false)
{}

CTaskComplexGotoDoorAndOpen::~CTaskComplexGotoDoorAndOpen()
{
    if (m_pDoor)
        CLEAN_UP_REFERENCE(m_pDoor, (CEntity**)&m_pDoor);
    if (m_bPlayerControlDisabled)
        CPad::GetPad(0)->EnableControlsPedCode();
}

bool CTaskComplexGotoDoorAndOpen::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (ABORT_PRIORITY_IMMEDIATE == iPriority)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask* CTaskComplexGotoDoorAndOpen::Clone() const
{
    if (m_bDoor)
        return new CTaskComplexGotoDoorAndOpen(m_pDoor);
    else
        return new CTaskComplexGotoDoorAndOpen(m_target1, m_target2);
}

CTask* CTaskComplexGotoDoorAndOpen::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->IsPlayer())
    {
        ((CPlayerPed*)pPed)->GetPadFromPlayer()->DisableControlsPedCode();
        // a remote player's are back by themselves (CRemotePlayer::UpdatePedControl)
        m_bPlayerControlDisabled = pPed->IsLocalPlayer();
    }

    m_timer.Set(CTimer::GetTimeInMilliseconds(), GOTO_DOOR_TIMEOUT);

    if (m_pDoor)
    {
        CVector posn = m_pDoor->GetPosition();
        CVector right = m_pDoor->GetMatrix().GetRight();
        CVector forward = m_pDoor->GetMatrix().GetForward();
        bool bGoingIn;
        bGoingIn = DotProduct(forward, posn - pPed->GetPosition()) > 0.0f;
        CVector vec;            // unused
        posn += right * offsetFromDoorHinge;
        if (bGoingIn)
        {
            m_target1 = posn + forward * offsetBeforeOpen;
            m_target2 = posn + forward * offsetGoingIn;
        }
        else
        {
            m_target1 = posn - forward * offsetBeforeOpen;
            m_target2 = posn - forward * offsetGoingIn;
        }

        if (m_pDoor->m_nPhysicalFlags.bInfiniteMassFixed)
        {
            m_bDoorWasLocked = true;
            m_pDoor->m_nPhysicalFlags.bInfiniteMassFixed = false;
            m_pDoor->m_nPhysicalFlags.bInfiniteMass = false;
        }

        CAnimBlendAssociation* pSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUNFAST);
        if (pSprint)
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 1000.0f);

        CTask* p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target1, GOTO_DOOR_TARGET1_RADIUS, false, false);
        return p;
    }
    else if (m_bDoor)
        return NULL;
    else
    {
        m_bOpenedDoor = true;
        CTask* p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target2, 0.5f, false, false);
        return p;
    }
}

CTask* CTaskComplexGotoDoorAndOpen::CreateNextSubTask(CPed* pPed)
{
    CTask* pTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        if (m_bOpenedDoor)
        {
            if (pPed->IsPlayer())
                ((CPlayerPed*)pPed)->GetPadFromPlayer()->DisableControlsPedCode();
            return NULL;
        }
        else
        {
            if (!pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim())
                pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_OPENDOOR, 8.0f, false));
            pTask = new CTaskSimpleGoToPoint(PEDMOVE_WALK, m_target2, GOTO_DOOR_TARGET2_RADIUS, false, false);
            m_bOpenedDoor = true;
        }
    }
    return pTask;
}

CTask* CTaskComplexGotoDoorAndOpen::ControlSubTask(CPed* pPed)
{
    if (m_timer.IsOutOfTime() || (!m_pDoor && m_bDoor))
    {
        if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            if (pPed->IsPlayer())
                ((CPlayerPed*)pPed)->GetPadFromPlayer()->DisableControlsPedCode();
            return NULL;
        }
    }
    return m_pSubTask;
}

const int CTaskComplexGoToPointAndStandStillTimed::ms_iTime = 20000;

CTaskComplexGoToPointAndStandStillTimed::CTaskComplexGoToPointAndStandStillTimed(const int iMoveState, const CVector& vTarget, const float fTargetRadius,
                                                                                 const float fSlowDownDistance, const int iTime) :
    CTaskComplexGoToPointAndStandStill(iMoveState, vTarget, fTargetRadius, fSlowDownDistance, false, false), m_iTime(iTime)
{}

CTaskComplexGoToPointAndStandStillTimed::~CTaskComplexGoToPointAndStandStillTimed() {}

bool CTaskComplexGoToPointAndStandStillTimed::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && iPriority == ABORT_PRIORITY_URGENT && (!pEvent || !CEventHandler::IsTemporaryEvent(*pEvent)))
        m_timer.Stop();
    return b;
}

CTask* CTaskComplexGoToPointAndStandStillTimed::CreateFirstSubTask(CPed* pPed)
{
    if (m_iTime >= 0)
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iTime);
    return CTaskComplexGoToPointAndStandStill::CreateFirstSubTask(pPed);
}

CTask* CTaskComplexGoToPointAndStandStillTimed::ControlSubTask(CPed* pPed)
{
    if (m_timer.IsOutOfTime() && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_STAND_STILL && CPedPlacement::FindZCoorForPed(&m_vTarget))
        pPed->SetPosition(m_vTarget);
    return CTaskComplexGoToPointAndStandStill::ControlSubTask(pPed);
}

void CTaskComplexGoToPointAndStandStillTimed::StopTimer(const CEvent* pEvent)
{
    if (!CEventHandler::IsTemporaryEvent(*pEvent))
        m_timer.Stop();
}

CTaskComplexTurnToFaceEntityOrCoord::CTaskComplexTurnToFaceEntityOrCoord(CEntity* pEntity, const float fHeadingChangeRateFrac, const float fHeadingTolerance) :
    CTaskComplex(), m_pEntity(pEntity), m_bFacingEntity(true)
{
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);
    m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
    m_fHeadingTolerance = fHeadingTolerance;
}

CTaskComplexTurnToFaceEntityOrCoord::CTaskComplexTurnToFaceEntityOrCoord(const CVector& vTarget, const float fHeadingChangeRateFrac, const float fHeadingTolerance) :
    CTaskComplex(), m_pEntity(NULL), m_bFacingEntity(false), m_vTarget(vTarget)
{
    m_fHeadingChangeRateFrac = fHeadingChangeRateFrac;
    m_fHeadingTolerance = fHeadingTolerance;
}

CTaskComplexTurnToFaceEntityOrCoord::~CTaskComplexTurnToFaceEntityOrCoord()
{
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
}

CTask* CTaskComplexTurnToFaceEntityOrCoord::CreateNextSubTask(CPed* pPed)
{
    return NULL;
}

CTask* CTaskComplexTurnToFaceEntityOrCoord::CreateFirstSubTask(CPed* pPed)
{
    if (m_bFacingEntity && !m_pEntity)
        return NULL;
    const float fTargetHeading = ComputeTargetHeading(pPed);
    return new CTaskSimpleAchieveHeading(fTargetHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance);
}

CTask* CTaskComplexTurnToFaceEntityOrCoord::ControlSubTask(CPed* pPed)
{
    if (m_bFacingEntity)
    {
        if (m_pEntity)
        {
            const float fTargetHeading = ComputeTargetHeading(pPed);
            ((CTaskSimpleAchieveHeading*)m_pSubTask)->SetHeading(fTargetHeading, m_fHeadingChangeRateFrac, m_fHeadingTolerance, false);
        }
        else
        {
            // the entity is gone: stop turning
            ((CTaskSimpleAchieveHeading*)m_pSubTask)->SetHeading(pPed->GetCurrentHeading(), m_fHeadingChangeRateFrac, m_fHeadingTolerance, false);
        }
    }
    return m_pSubTask;
}

float CTaskComplexTurnToFaceEntityOrCoord::ComputeTargetHeading(CPed* pPed) const
{
    CVector vTarget;
    if (m_bFacingEntity)
        vTarget = m_pEntity->GetPosition();
    else
        vTarget = m_vTarget;

    CVector vDir;
    vDir.FromSubtract(vTarget, pPed->GetPosition());
    vDir.Normalise();
    const float fTargetHeading = CMaths::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTaskSimpleSlideToCoord::CTaskSimpleSlideToCoord(const CVector& vPos, const float fHeading, const float fSpeed) :
    CTaskSimpleRunNamedAnim(), m_vPos(vPos), m_fHeading(fHeading), m_fSpeed(fSpeed), m_bRunningAnim(false), m_bFirstTime(true)
{
    m_iTimer = -1;
}

const float CTaskSimpleSlideToCoord::ms_fPosAccuracy = 0.05f;

const float CTaskSimpleSlideToCoord::ms_fHeadingAccuracy = 0.1f;

CTaskSimpleSlideToCoord::CTaskSimpleSlideToCoord(const CVector& vPos, const float fHeading, const float fSpeed, const char* pAnimName, const char* pAnimGroupName,
                                                 const int32 flags, const float fBlendDelta, const bool bRunInSequence, const int iTime) :
    CTaskSimpleRunNamedAnim(pAnimName, pAnimGroupName, flags, fBlendDelta, iTime, false, bRunInSequence, false, false), m_vPos(vPos), m_fHeading(fHeading), m_fSpeed(fSpeed),
    m_bRunningAnim(true), m_bFirstTime(true), m_iTimer(-1)
{}

CTaskSimpleSlideToCoord::~CTaskSimpleSlideToCoord() {}

bool CTaskSimpleSlideToCoord::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    bool b = false;
    if (m_bRunningAnim)
    {
        b = CTaskSimpleAnim::MakeAbortable(pPed, iPriority, pEvent);
        return b;
    }
    return true;
}

bool CTaskSimpleSlideToCoord::ProcessPed(CPed* pPed)
{
    bool bFinishedAnim = true;
    if (m_bRunningAnim)
        bFinishedAnim = CTaskSimpleRunNamedAnim::ProcessPed(pPed);

    if (m_iTimer == -1)
    {
        if (!m_bRunningAnim)
            m_iTimer = CTimer::GetTimeInMilliseconds() + SLIDE_TO_COORD_TIMEOUT;
        else if (bFinishedAnim)
            m_iTimer = CTimer::GetTimeInMilliseconds() + SLIDE_TO_COORD_ANIM_TIMEOUT;
    }

    if (m_bFirstTime)
    {
        CTaskSimpleStandStill taskStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        taskStandStill.ProcessPed(pPed);
        if (pPed->IsPlayer())
            pPed->GetPedIntelligence()->GetTaskDefault()->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, NULL);
        pPed->SetDesiredHeading(m_fHeading);
        m_bFirstTime = false;
    }

    CVector vDiff;
    vDiff.FromSubtract(pPed->GetPosition(), m_vPos);
    vDiff.z = 0.0f;
    const float f2 = vDiff.MagnitudeSqr();
    if (f2 >= ms_fPosAccuracy * ms_fPosAccuracy)
    {
        CVector w;
        w.FromSubtract(m_vPos, pPed->GetPosition());
        w *= m_fSpeed;
        const float wy = DotProduct(w, pPed->GetMatrix().GetForward());
        const float wx = DotProduct(w, pPed->GetMatrix().GetRight());
        pPed->m_extractedVelocity.x = wx;
        pPed->m_extractedVelocity.y = wy;
    }
    else
    {
        pPed->m_extractedVelocity.x = 0.0f;
        pPed->m_extractedVelocity.y = 0.0f;
    }

    if ((uint32)m_iTimer < CTimer::GetTimeInMilliseconds())
        return true;

    if (bFinishedAnim && f2 < ms_fPosAccuracy * ms_fPosAccuracy)
    {
        float fHeadingDiff = pPed->GetCurrentHeading() - pPed->GetDesireadHeading();
        fHeadingDiff = CMaths::LimitRadianAngle(fHeadingDiff);
        if (CMaths::Abs(fHeadingDiff) < ms_fHeadingAccuracy)
            return true;
    }

    return false;
}
