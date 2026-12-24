#include "TaskBasic.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/World/Shadows.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/2dEffect.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Physical.h"
#include "../../World/EntryExits.h"
#include "../../World/Fire.h"
#include "../../World/Objects/Object.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/TrafficLights.h"
#include "../../World/Water/WaterLevel.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../Clothes/Clothes.h"
#include "../Events/EventGroup.h"
#include "../Events/EventHandler.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "TaskAnims.h"
#include "TaskAttack.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskManager.h"
#include "TaskPlayer.h"
#include "TaskSecondary.h"

#include <float.h>
#include <new>

#define SIT_IDLE_LOOK_PERCENT 5
#define SIT_IDLE_LOOK_MIN_TIME 3000
#define SIT_IDLE_LOOK_MAX_TIME 8000
#define SIT_IDLE_LOOK_PED_MIN_DOT 0.2f
#define SIT_IDLE_LOOK_PED_PERCENT 25
#define SIT_IDLE_LOOK_MAX_FWD 5.0f
#define SIT_IDLE_LOOK_MAX_SIDE 4.0f
#define SIT_IDLE_ANIM_MIN_SPEED 0.9f
#define SIT_IDLE_ANIM_MAX_SPEED 1.5f
#define SIT_DOWN_WAIT_TIME 100

const int CTaskSimpleStandStill::ms_iStandStillTime = 20000;

const float CTaskSimplePlayerOnFire::ms_fHealthRate = 500.0f;

const int CTaskSimplePlayerOnFire::ms_iOnFireTime = 5000;

CTaskSimpleStandStill::CTaskSimpleStandStill(const int iDuration, const bool bForever, const bool bTillStopped, float fIdleBlendDelta) :
    m_iDuration(iDuration), m_bForever(bForever), m_bTillStopped(bTillStopped), m_fIdleBlendDelta(fIdleBlendDelta)
{}

CTaskSimpleStandStill::~CTaskSimpleStandStill() {}

bool CTaskSimpleStandStill::ProcessPed(CPed* pPed)
{
    if (!m_timer.IsSet() && m_iDuration >= 0)
    {
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        if (!pPed->m_nPedFlags.bInVehicle)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            pPed->m_eMoveStateAnim = PEDMOVE_STILL;
            if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(false))
                pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, 0.0f));
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, m_fIdleBlendDelta);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }

    if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(false))
        pPed->GetPedIntelligence()->GetTaskDuck(false)->ControlDuckMove(CVector2D(0.0f, 0.0f));
    else
        pPed->SetMoveState(PEDMOVE_STILL);

    if (m_bTillStopped)
    {
        CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE);
        if (pAnim && pAnim->GetBlendAmount() > STAND_STILL_IDLE_BLENDED)
            return true;
    }

    return !m_bForever && m_timer.IsOutOfTime();
}

bool CTaskSimpleOnEscalator::ProcessPed(CPed* pPed)
{
    CTaskSimpleStandStill::ProcessPed(pPed);
    if (pPed->m_pEntityStandingOn && (pPed->m_pEntityStandingOn->GetModelIndex() == MODEL_ESC_STEP || pPed->m_pEntityStandingOn->GetModelIndex() == MODEL_ESC_STEP8))
    {
        // face the way the step moves
        CPhysical* pPhysical = (CPhysical*)pPed->m_pEntityStandingOn;
        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(pPhysical->m_vecMoveSpeed.x, pPhysical->m_vecMoveSpeed.y, 0.0f, 0.0f);
        pPed->SetDesiredHeading(CGeneral::LimitRadianAngle(fDesiredHeading));
        return false;
    }
    return true;
}

CTaskSimpleDie::CTaskSimpleDie(const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const float fAnimSpeed) :
    CTaskSimple(), m_animGroup(animGroup), m_animID(animID), m_pAnimHierarchy(NULL), m_flags(0), m_fBlendDelta(fBlendDelta), m_fAnimSpeed(fAnimSpeed), m_pAnim(NULL),
    m_bIsFinished(false), m_bSentDeathEvent(false)
{}

CTaskSimpleDie::CTaskSimpleDie(const char* pAnimName, const char* pAnimGroupName, const int32 flags, const float fBlendDelta, const float fAnimSpeed) :
    CTaskSimple(), m_animGroup(ANIM_STD_PED), m_animID(ANIM_STD_KO_FRONT), m_pAnimHierarchy(NULL), m_flags(flags), m_fBlendDelta(fBlendDelta), m_fAnimSpeed(fAnimSpeed),
    m_pAnim(NULL), m_bIsFinished(false), m_bSentDeathEvent(false)
{
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock(pAnimGroupName);
    m_pAnimHierarchy = CAnimManager::GetAnimation(pAnimName, pAnimBlock);
}

CTaskSimpleDie::CTaskSimpleDie(CAnimBlendHierarchy* pAnimHierarchy, const int32 flags, const float fBlendDelta, const float fAnimSpeed) :
    CTaskSimple(), m_animGroup(ANIM_STD_PED), m_animID(ANIM_STD_KO_FRONT), m_pAnimHierarchy(pAnimHierarchy), m_flags(flags), m_fBlendDelta(fBlendDelta), m_fAnimSpeed(fAnimSpeed),
    m_pAnim(NULL), m_bIsFinished(false), m_bSentDeathEvent(false)
{}

CTaskSimpleDie::~CTaskSimpleDie()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleDie::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        pPed->SetPedState(PED_IDLE);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->SetMoveAnim();
        pPed->m_nPedFlags.bIsDyingStuck = false;
        return true;
    }
    else if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DEATH)
    {
        pPed->m_nPedFlags.bIsDyingStuck = false;
        return true;
    }
    return false;
}

bool CTaskSimpleDie::ProcessPed(CPed* pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (m_bIsFinished || m_animID == ANIM_STD_NUM)
    {
        pPed->m_nPedFlags.bIsDyingStuck = true;
        if (!m_bSentDeathEvent && (pPed->m_nPhysicalFlags.bIsInWater || !pPed->GetUsesCollision() || pPed->m_nPhysicalFlags.bCoorsFrozenByScript ||
                                   (pPed->GetIsStanding() && (pPed->m_pGroundPhysical == NULL || pPed->IsPlayer() || pPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass))))
        {
            CEventDeath event(m_animID == ANIM_STD_DROWN);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            m_bSentDeathEvent = true;
            pPed->m_nPedFlags.bIsDyingStuck = false;
        }
    }
    else if (!m_pAnim)
    {
        StartAnim(pPed);
        pPed->SetPedState(PED_DIE);
    }
    return false;
}

void CTaskSimpleDie::StartAnim(CPed* pPed)
{
    if (m_pAnimHierarchy)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pAnimHierarchy, m_flags, m_fBlendDelta);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_animGroup, m_animID, m_fBlendDelta);
    m_pAnim->SetFinishCallback(FinishAnimDieCB, this);
    m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    if (m_fAnimSpeed > 0.0f)
        m_pAnim->SetSpeed(m_fAnimSpeed);
    pPed->ClearAll();
    pPed->m_nHealth = 0.0f;
    pPed->StopNonPartialAnims();
    pPed->m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();
}

void CTaskSimpleDie::FinishAnimDieCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleDie* p = (CTaskSimpleDie*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskSimpleDieInCar::CTaskSimpleDieInCar(const AssocGroupId group, const AnimationId anim) : CTaskSimpleDie(group, anim, 4.0f, 0.0f) {}

CTaskSimpleDieInCar::~CTaskSimpleDieInCar() {}

bool CTaskSimpleDieInCar::ProcessPed(CPed* pPed)
{
    return CTaskSimpleDie::ProcessPed(pPed);
}

CTaskComplexDieInCar::CTaskComplexDieInCar(const eWeaponType eMeansOfDeath) : CTaskComplex(), m_eMeansOfDeath(eMeansOfDeath) {}

CTaskComplexDieInCar::~CTaskComplexDieInCar() {}

void CTaskComplexDieInCar::PreparePedVehicleForPedDeath(CVehicle* pVehicle) const
{
    pVehicle->DriverlessControl.Mission = CDriverlessControl::MISSION_NONE;
    pVehicle->DriverlessControl.SetTempAction(CDriverlessControl::TEMPACT_HANDBRAKESTRAIGHT, DIE_IN_CAR_HANDBRAKE_TIME);
}

CTask* CTaskComplexDieInCar::CreateFirstSubTask(CPed* pPed)
{
    pPed->SetPedState(PED_DIE);
    CTask* pFirstSubTask;
    // sa-mp: the second-hand damage events the other occupants got were never accepted, so none is sent

    if (!pPed->m_nPedFlags.bForceDieInCar && m_eMeansOfDeath != WEAPONTYPE_EXPLOSION && pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
        pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI)
    {
        if (pPed->m_pMyVehicle->CanPedStepOutCar(false))
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE, pPed);
        }
        else if (pPed->m_pMyVehicle->GetVehicleAppearance() == APR_CAR && pPed->m_pMyVehicle->pDriver == pPed)
        {
            PreparePedVehicleForPedDeath(pPed->m_pMyVehicle);
            m_pauseTimer.Set(CTimer::GetTimeInMilliseconds(), DIE_IN_CAR_PAUSE_TIME);
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE, pPed);
        }
        else
        {
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
        }
    }
    else
    {
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
    }
    return pFirstSubTask;
}

CTask* CTaskComplexDieInCar::ControlSubTask(CPed* pPed)
{
    CTask* pReturnTask = m_pSubTask;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        if (m_pauseTimer.IsOutOfTime())
        {
            pReturnTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE, pPed);
        }
    }
    return pReturnTask;
}

CTask* CTaskComplexDieInCar::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE:
            if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_DIE_IN_CAR, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_DIE_IN_CAR:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexDieInCar::CreateSubTask(const int iSubTaskType, CPed* pPed) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE:
            pSubTask = new CTaskSimpleCarDrive(pPed->m_pMyVehicle, NULL, false);
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_DIE:
            pSubTask = new CTaskComplexLeaveCarAndDie(pPed->m_pMyVehicle, 0, 0);
            break;
        case CTaskTypes::TASK_SIMPLE_DIE_IN_CAR:
            if (pPed->m_pMyVehicle->IsDriver(pPed))
                pSubTask = new CTaskSimpleDieInCar(ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_LHS);
            else
                pSubTask = new CTaskSimpleDieInCar(ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_RHS);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTaskSimpleDrown::CTaskSimpleDrown() : CTaskSimpleDie(ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 0.0f), m_bFirstTime(true) {}

CTaskSimpleDrown::~CTaskSimpleDrown() {}

bool CTaskSimpleDrown::ProcessPed(CPed* pPed)
{
    if (m_bFirstTime)
    {
        pPed->SetPedState(PED_DIE);
        pPed->m_nPedFlags.bIsInTheAir = false;
        m_bFirstTime = false;
    }
    return CTaskSimpleDie::ProcessPed(pPed);
}

CTaskSimpleDrownInCar::CTaskSimpleDrownInCar() : CTaskSimple() {}

CTaskSimpleDrownInCar::~CTaskSimpleDrownInCar() {}

bool CTaskSimpleDrownInCar::ProcessPed(CPed* pPed)
{
    pPed->SetPedState(PED_DIE);
    pPed->m_nPedFlags.bIsInTheAir = false;
    if (pPed == FindPlayerPed())
        pPed->m_pMyVehicle->SetStatus(STATUS_PLAYER_DISABLED);
    CEventDeath event(true);
    pPed->GetPedIntelligence()->AddEvent(event, false);
    return true;
}

CTaskComplexDie::CTaskComplexDie(const eWeaponType eMeansOfDeath, const AssocGroupId animGroup, const AnimationId animID, const float fBlendDelta, const float fAnimSpeed,
                                 const bool bBeingKilledByStealth, const bool bFallingToDeath, const int iFallToDeathDir, const bool bFallToDeathOverRailing) :
    CTaskComplex(), m_eMeansOfDeath(eMeansOfDeath), m_animGroup(animGroup), m_animID(animID), m_fBlendDelta(fBlendDelta), m_fAnimSpeed(fAnimSpeed),
    m_bBeingKilledByStealth(bBeingKilledByStealth), m_bFallingToDeath(bFallingToDeath), m_iFallToDeathDir(iFallToDeathDir), m_bFallToDeathOverRailing(bFallToDeathOverRailing)
{}

CTaskComplexDie::~CTaskComplexDie() {}

bool CTaskComplexDie::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

void CTaskComplexDie::SayDeathSample(CPed* pPed) const
{
    switch (m_eMeansOfDeath)
    {
        // drowning first
        case WEAPONTYPE_DROWNING:
            pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_DROWN, 0, 1.0f, false, false, false);
            break;
        case WEAPONTYPE_RAMMEDBYCAR:
        case WEAPONTYPE_RUNOVERBYCAR:
            pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
            break;
        case WEAPONTYPE_EXPLOSION:
            break;
        case WEAPONTYPE_FALL:
            pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f, 1.0f, pPed, 0, 0, 0);
            break;
        default:
            pPed->Say(CONTEXT_GLOBAL_PAIN_DEATH_LOW, 0, 1.0f, false, false, false);
            break;
    }
}

CTask* CTaskComplexDie::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_DIE:
        case CTaskTypes::TASK_SIMPLE_DROWN:
        case CTaskTypes::TASK_COMPLEX_DIE_IN_CAR:
        case CTaskTypes::TASK_SIMPLE_DROWN_IN_CAR:
            pPed->m_nPedFlags.bKilledByStealth = true;
            pNextSubTask = NULL;
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
            if (pPed->m_nPedFlags.bInVehicle)
                pNextSubTask = new CTaskSimpleDrownInCar();
            else
                pNextSubTask = CreateFirstSubTask(pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexDie::CreateFirstSubTask(CPed* pPed)
{
    CTask* pFirstSubTask = NULL;
    SayDeathSample(pPed);
    if (WEAPONTYPE_DROWNING == m_eMeansOfDeath && pPed->m_nPedFlags.bInVehicle && !pPed->m_nPedFlags.bForceDieInCar &&
        (!pPed->m_pMyVehicle || (pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE && pPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI)))
        pFirstSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, false, true);
    else
    {
        pPed->SetPedState(PED_DIE);
        pPed->GetPedIntelligence()->ClearTasks(false, true);
        if (pPed->m_nPedFlags.bInVehicle)
            pFirstSubTask = new CTaskComplexDieInCar(m_eMeansOfDeath);
        else if (m_eMeansOfDeath == WEAPONTYPE_DROWNING)
            pFirstSubTask = new CTaskSimpleDrown();
        else if (m_bFallingToDeath)
        {
            CMatrix& mat = pPed->GetMatrix();
            CVector nudgeVec;
            // the way the ped falls: 0 forwards, 1 to its left, 2 backwards, 3 to its right
            switch (m_iFallToDeathDir)
            {
                case PED_LOCAL_DIR_FRONT:
                    nudgeVec = mat.GetForward();
                    break;
                case PED_LOCAL_DIR_LEFT:
                    nudgeVec = mat.GetRight() * -1.0f;
                    break;
                case PED_LOCAL_DIR_BACK:
                    nudgeVec = mat.GetForward() * -1.0f;
                    break;
                case PED_LOCAL_DIR_RIGHT:
                    nudgeVec = mat.GetRight();
                    break;
            }
            pFirstSubTask = new CTaskComplexFallToDeath(m_iFallToDeathDir, nudgeVec, m_bFallToDeathOverRailing, false);
        }
        else
            pFirstSubTask = new CTaskSimpleDie(m_animGroup, m_animID, m_fBlendDelta, m_fAnimSpeed);
    }
    return pFirstSubTask;
}

CTask* CTaskComplexDie::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskSimpleDead::CTaskSimpleDead(const int iTimeOfDeath, const bool bHasDrowned) :
    m_iTimeOfDeath(iTimeOfDeath), m_bHasDrowned(bHasDrowned), m_bFirstTime(true), m_bBloodPuddleCreated(false)
{}

CTaskSimpleDead::~CTaskSimpleDead() {}

bool CTaskSimpleDead::ProcessPed(CPed* pPed)
{
    bool bSetSlopeAngles = false;
    bool bTargetedByPlayer = false;
    if (m_bFirstTime)
    {
        if (pPed->m_nPedFlags.bInVehicle)
        {
            const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pPed->m_pMyVehicle, *pPed);
            if (iTargetDoor == CAR_DOOR_LF || iTargetDoor == CAR_DOOR_LR)
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_LHS, 4.0f);
            }
            else
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_DEAD_IN_CAR_RHS, 4.0f);
            }
        }
        pPed->SetPedState(PED_DEAD);
        m_bFirstTime = false;
        if (pPed->GetIsStanding() || pPed->GetWasStanding())
            bSetSlopeAngles = true;
        if (FindPlayerPed(0)->GetWeaponLockOnTarget() == pPed)
            bTargetedByPlayer = true;
        if (!this->m_bHasDrowned && !pPed->m_pGroundPhysical && !bTargetedByPlayer)
            pPed->SetUsesCollision(false);
        pPed->m_nHealth = 0.0f;
        pPed->RemoveWeaponModel(CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), 1)->GetModelId());
        pPed->m_nCurrentWeapon = 0;
        if (!pPed->IsPlayer())
        {
            // sa-mp: actors drop no weapons or money
            pPed->RemoveWeaponAnims(0, -1000.0f);
        }
    }
    if (!m_bFirstTime && m_bHasDrowned && pPed->GetIsStanding())
    {
        pPed->SetUsesCollision(false);
        m_bHasDrowned = false;
        CAnimBlendAssociation* pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
        pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        bSetSlopeAngles = true;
    }
    else if (pPed->GetUsesCollision() && !m_bHasDrowned && pPed->GetIsStanding() && pPed->m_pGroundPhysical == NULL)
    {
        if (FindPlayerPed(0)->GetWeaponLockOnTarget() == pPed)
            bTargetedByPlayer = true;
        if (!bTargetedByPlayer)
        {
            pPed->SetUsesCollision(false);
            bSetSlopeAngles = true;
        }
    }
    if (bSetSlopeAngles)
    {
        float fGroundNormalFwd = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetForward());
        float fGroundNormalRight = DotProduct(pPed->m_vecGroundNormal, pPed->GetMatrix().GetRight());
        pPed->m_ik.SetSlopeRollAngle(CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalRight))));
        pPed->m_ik.SetSlopeAngle(CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd))));
    }
    pPed->DeadPedMakesTyresBloody();
    if (!m_bHasDrowned)
    {
        uint32 TimeSinceDeath = CTimer::GetTimeInMilliseconds() - m_iTimeOfDeath;
        float fBloodRadius = 0.0f;
        if (TimeSinceDeath < BLOOD_POOL_START_TIME)
            fBloodRadius = 0.0f;
        else if (TimeSinceDeath > BLOOD_POOL_FULL_TIME)
            fBloodRadius = BLOOD_POOL_GROW_TIME * BLOOD_POOL_GROW_RATE;
        else
            fBloodRadius = (TimeSinceDeath - BLOOD_POOL_START_TIME) * BLOOD_POOL_GROW_RATE;
        int i;
        const int N = CEntityScanner::MAX_NUM_ENTITIES;
        CEntity** ppNearbyEntities = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (i = 0; i < N; i++)
        {
            CEntity* pNearbyEntity = ppNearbyEntities[i];
            if (pNearbyEntity)
            {
                CPed* pNearbyPed = (CPed*)pNearbyEntity;
                CVector vDiff;
                vDiff.FromSubtract(pNearbyPed->GetPosition(), pPed->GetPosition());
                if (vDiff.MagnitudeSqr() < fBloodRadius * fBloodRadius)
                {
                    // a living ped's m_nTimeOfDeath counts its bloody footprints down (CPed's footprint code in
                    // Ped.cpp): standing in the pool starts 200 of them
                    pNearbyPed->m_nTimeOfDeath = BLOODY_FOOTPRINTS_COUNT;
                    pNearbyPed->m_nPedFlags.bDoBloodyFootprints = true;
                }
            }
        }
        if (TimeSinceDeath > BLOOD_POOL_START_TIME && !m_bBloodPuddleCreated)
        {
            CVector TempVec = pPed->GetPosition();
            TimeSinceDeath -= BLOOD_POOL_START_TIME;
            if (TimeSinceDeath <= CTimer::GetTimeInMilliseconds() - CTimer::GetPreviousTimeInMilliseconds())
            {
                float WaterZ;
                if (CWaterLevel::GetWaterLevelNoWaves(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &WaterZ, NULL, NULL))
                {
                    if (pPed->GetPosition().z <= WaterZ)
                        m_bBloodPuddleCreated = true;
                }
            }
            if (!m_bBloodPuddleCreated)
            {
                if (TimeSinceDeath < BLOOD_POOL_GROW_TIME)
                    CShadows::StoreStaticShadow((uintptr_t)this + BLOOD_POOL_SHADOW_ID_OFFSET, SHAD_TYPE_DARK, gpBloodPoolTex, &TempVec, BLOOD_POOL_GROW_RATE * TimeSinceDeath,
                                                0.0f, 0.0f, -BLOOD_POOL_GROW_RATE * TimeSinceDeath, 255, 200, 0, 0, BLOOD_POOL_SHADOW_Z_DIST, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST,
                                                false, 0.0f);
                else
                {
                    CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &TempVec, BLOOD_POOL_GROW_TIME * BLOOD_POOL_GROW_RATE, 0.0f, 0.0f,
                                                 -BLOOD_POOL_GROW_TIME * BLOOD_POOL_GROW_RATE, 255, 200, 0, 0, BLOOD_POOL_SHADOW_Z_DIST, BLOOD_POOL_LIFETIME, 1.0f);
                    m_bBloodPuddleCreated = true;
                }
            }
        }
    }
    if (m_bHasDrowned)
    {
        pPed->SetIsStanding(false);
        pPed->SetWasStanding(false);
    }
    else
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
    }
    return false;
}

CTaskComplexSequence::CTaskComplexSequence() : CTaskComplex(), m_iProgress(0), m_iRepeatMode(REPEAT_NOT), m_iRepeatProgress(0), m_bCanBeEmptied(false), m_iRefCount(0)
{
    int i;
    for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
        m_tasks[i] = NULL;
}

CTaskComplexSequence::~CTaskComplexSequence()
{
    Flush();
}

void CTaskComplexSequence::Flush()
{
    int i;
    for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
    {
        if (m_tasks[i])
            delete m_tasks[i];
        m_tasks[i] = NULL;
    }
    m_iProgress = 0;
    m_iRepeatMode = REPEAT_NOT;
    m_iRepeatProgress = 0;
}

int CTaskComplexSequence::GetTaskType() const
{
    return CTaskTypes::TASK_COMPLEX_SEQUENCE;
}

CTask* CTaskComplexSequence::CreateNextSubTask(CPed* pPed)
{
    return CreateNextSubTask(pPed, m_iProgress, m_iRepeatProgress);
}

CTask* CTaskComplexSequence::CreateNextSubTask(CPed* pPed, int& iProgress, int& iRepeatProgress)
{
    CTask* pNextSubTask = NULL;
    iProgress++;
    if (m_iRepeatMode == REPEAT_NOT)
    {
        if (iProgress != MAX_SEQUENCE_SIZE && m_tasks[iProgress])
            pNextSubTask = m_tasks[iProgress]->Clone();
        else
            pNextSubTask = NULL;
    }
    else
    {
        // past the last task: back to the first, one more time through
        if (iProgress == MAX_SEQUENCE_SIZE || !m_tasks[iProgress])
        {
            iProgress = 0;
            iRepeatProgress++;
        }
        if (m_iRepeatMode == REPEAT_FOREVER)
            pNextSubTask = m_tasks[iProgress]->Clone();
        else
        {
            // a repeat count: done once it has gone through that many times
            if (iRepeatProgress == m_iRepeatMode)
                pNextSubTask = NULL;
            else
                pNextSubTask = m_tasks[iProgress]->Clone();
        }
    }
    return pNextSubTask;
}

CTask* CTaskComplexSequence::CreateFirstSubTask(CPed* pPed)
{
    return CreateFirstSubTask(pPed, m_iProgress, m_iRepeatProgress);
}

CTask* CTaskComplexSequence::CreateFirstSubTask(CPed* pPed, int& iProgress, int& iRepeatProgress)
{
    if (0 == m_tasks[iProgress])
    {
        return NULL;
    }
    else
    {
        return m_tasks[iProgress]->Clone();
    }
}

CTask* CTaskComplexSequence::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

bool CTaskComplexSequence::AddTask(CTask* pTask)
{
    int i;
    for (i = 0; i < MAX_SEQUENCE_SIZE; i++)
    {
        if (!m_tasks[i])
        {
            m_tasks[i] = pTask;
            return true;
        }
    }
    if (pTask)
        delete pTask;
    return false;
}

void CTaskComplexSequence::AddTask(const int index, CTask* pTask)
{
    if (index < MAX_SEQUENCE_SIZE)
    {
        if (m_tasks[index])
            delete m_tasks[index];
        m_tasks[index] = pTask;
    }
    else if (pTask)
        delete pTask;
}

void CTaskSimplePlayerOnFire::ComputeFireDamage(CPed* pPed, CPedDamageResponse& damageResponse)
{
    if (!pPed->m_nPhysicalFlags.bNotDamagedByFlames)
    {
        CEntity* pInflictor = NULL;
        if (pPed->m_pFire)
            pInflictor = pPed->m_pFire->m_pEntityStartedFire;
        const float fDamage = CTimer::GetTimeStep() * pPed->FireDamageMultiplier * ms_fHealthRate / 1000.0f;
        CPedDamageResponseCalculator damageResponseCalculator(pInflictor, fDamage, WEAPONTYPE_FLAMETHROWER, PED_SPHERE_CHEST, false);
        damageResponseCalculator.ComputeDamageResponse(pPed, damageResponse, false);
    }
}

CTaskSimplePlayerOnFire::CTaskSimplePlayerOnFire() : CTaskSimple(), m_bAddedDamageEvent(false) {}

CTaskSimplePlayerOnFire::~CTaskSimplePlayerOnFire() {}

bool CTaskSimplePlayerOnFire::ProcessPed(CPed* pPed)
{
    if (!m_timer.IsSet())
        m_timer.Set(CTimer::GetTimeInMilliseconds(), ms_iOnFireTime);

    if (!pPed->m_pFire)
        return true;

    if (m_timer.IsOutOfTime() || pPed->GetPedIntelligence()->GetTaskSwim())
    {
        pPed->m_pFire->Extinguish();
        return true;
    }

    if (CWorld::Players[0].pPed == pPed && CWorld::Players[0].FireProof)
        return false;

    {
        CPedDamageResponse damageResponse;
        ComputeFireDamage(pPed, damageResponse);
        if (damageResponse.m_bKilled)
        {
            if (!m_bAddedDamageEvent)
            {
                pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, ON_FIRE_SCREAM_PROBABILITY, false, false, false);
                CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FLAMETHROWER, PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
                event.m_pedDamageResponse = damageResponse;
                pPed->GetPedIntelligence()->AddEvent(event, false);
                m_bAddedDamageEvent = true;
                return false;
            }
            else
                return true;
        }
        else
        {
            pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, ON_FIRE_SCREAM_PROBABILITY, false, false, false);
        }
    }
    return false;
}

CTaskSimpleIKManager::CTaskSimpleIKManager()
{
    for (int32 i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
        m_pIKChainTasks[i] = NULL;
    m_aborting = false;
}

CTaskSimpleIKManager::~CTaskSimpleIKManager()
{
    int32 i;
    for (i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
    {
        if (m_pIKChainTasks[i])
            delete m_pIKChainTasks[i];
    }
}

CTask* CTaskSimpleIKManager::Clone() const
{
    CTaskSimpleIKManager* pTask = new CTaskSimpleIKManager();

    for (int32 i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
    {
        if (m_pIKChainTasks[i])
            pTask->AddIKChainTask((CTaskSimpleIKChain*)m_pIKChainTasks[i]->Clone(), i);
    }

    return pTask;
}

bool CTaskSimpleIKManager::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        int32 i;
        for (i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
        {
            if (m_pIKChainTasks[i])
            {
                delete m_pIKChainTasks[i];
                m_pIKChainTasks[i] = NULL;
            }
        }
        return true;
    }
    m_aborting = true;
    return false;
}

bool CTaskSimpleIKManager::ProcessPed(CPed* pPed)
{
    if (m_aborting)
        return true;

    bool endTask = true;

    for (int32 i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
    {
        if (m_pIKChainTasks[i])
        {
            if (m_pIKChainTasks[i]->ProcessPed(pPed))
            {
                delete m_pIKChainTasks[i];
                m_pIKChainTasks[i] = NULL;
            }
            else
                endTask = false;
        }
    }

    if (endTask)
        return true;
    return false;
}

int32 CTaskSimpleIKManager::AddIKChainTask(CTaskSimpleIKChain* pIKChainTask, int32 slotID)
{
    if (slotID < 0)
    {
        for (int32 i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
        {
            if (m_pIKChainTasks[i] == NULL)
            {
                m_pIKChainTasks[i] = pIKChainTask;
                return i;
            }
        }
        return 0;
    }
    else
    {
        m_pIKChainTasks[slotID] = pIKChainTask;
    }

    return slotID;
}

void CTaskSimpleIKManager::BlendOut(int32 slotID, int32 blendOutTime)
{
    m_pIKChainTasks[slotID]->BlendOut(blendOutTime);
}

CTaskSimpleIKChain* CTaskSimpleIKManager::GetTaskAtSlot(int32 slotID)
{
    return m_pIKChainTasks[slotID];
}

CTaskSimpleIKChain::CTaskSimpleIKChain(const char* idString, int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, CEntity* pEntity, int32 offsetBoneTag,
                                       rw::V3d offsetPos, float speed, int32 time, int32 blendTime)
{
    m_pIKChain = NULL;
    m_time = time;
    m_blendTime = blendTime;
    m_effectorBoneTag = effectorBoneTag;
    m_effectorVec = effectorVec;
    m_pivotBoneTag = pivotBoneTag;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    if (m_pEntity)
    {
        REGISTER_REFERENCE(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_isBlendingOut = false;
}

CTaskSimpleIKChain::~CTaskSimpleIKChain()
{
    if (m_pIKChain)
        g_ikChainMan.RemoveIKChain(m_pIKChain);
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
}

CTask* CTaskSimpleIKChain::Clone() const
{
    CTaskSimpleIKChain* pTask = new CTaskSimpleIKChain("", m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, m_time, m_blendTime);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
    }
    return pTask;
}

bool CTaskSimpleIKChain::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    BlendOut(250);
    return false;
}

bool CTaskSimpleIKChain::CreateIKChain(CPed* pPed)
{
    m_pIKChain = g_ikChainMan.AddIKChain("", 3, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, 3);
    if (m_pIKChain == NULL)
        return false;
    return true;
}

void CTaskSimpleIKChain::BlendOut(int32 blendOutTime)
{
    if (m_isBlendingOut)
        return;
    if (m_time == -1)
        m_time = 0;
    m_endTime = CTimer::GetTimeInMilliseconds() + blendOutTime;
    m_isBlendingOut = true;
}

IKChain_c* CTaskSimpleIKChain::GetIKChain()
{
    return m_pIKChain;
}

bool CTaskSimpleIKChain::ProcessPed(CPed* pPed)
{
    int32 currTime = CTimer::GetTimeInMilliseconds();
    int32 timeStep = (int32)(CTimer::GetTimeStepInSeconds() * 1000.0f);

    if (m_pIKChain == NULL)
    {
        if (m_nonNullEntity && m_pEntity == NULL)
            return true;
        if (!CreateIKChain(pPed))
            return true;
        int32 currTime = CTimer::GetTimeInMilliseconds();
        if (-1 == m_time)
            m_endTime = m_time;
        else
            m_endTime = m_time + currTime;
        m_targetBlend = 1.0f;
        m_targetTime = currTime + m_blendTime;
        m_pIKChain->SetBlend(m_blend);
    }
    else
    {
        if (m_time != -1 && currTime > m_endTime)
        {
            g_ikChainMan.RemoveIKChain(m_pIKChain);
            m_pIKChain = NULL;
            return true;
        }
        if (m_nonNullEntity && m_pEntity == NULL)
        {
            m_nonNullEntity = false;
            m_pIKChain->UpdateTarget(false);
            BlendOut(250);
        }
        if (m_time != -1 && currTime >= m_endTime - m_blendTime)
        {
            m_targetBlend = 0.0f;
            m_targetTime = m_endTime;
        }
        if (currTime > m_targetTime)
        {
            m_blend = m_targetBlend;
        }
        else
        {
            float d = (float)(timeStep) / (float)(m_targetTime - currTime - timeStep);
            if (d > 1.0f)
                d = 1.0f;
            m_blend += (m_targetBlend - m_blend) * d;
        }
        m_pIKChain->SetBlend(m_blend);
    }
    return false;
}

CTaskSimpleIKLookAt::CTaskSimpleIKLookAt(const char* idString, CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d offsetPos, bool useTorso, float speed, int32 blendTime,
                                         int32 priority)
{
    rw::V3d dir = {0.0f, 0.05f, 0.0f};
    m_pIKChain = NULL;
    m_time = time;
    m_blendTime = blendTime;
    m_effectorBoneTag = BONETAG_HEAD;
    m_effectorVec = dir;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_useTorso = useTorso;
    m_blend = 0.0f;
    m_priority = priority;
    m_isBlendingOut = false;
    if (m_pEntity)
    {
        REGISTER_REFERENCE(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleIKLookAt::~CTaskSimpleIKLookAt() {}

CTask* CTaskSimpleIKLookAt::Clone() const
{
    CTaskSimpleIKLookAt* pTask = new CTaskSimpleIKLookAt("", m_pEntity, m_time, m_offsetBoneTag, m_offsetPos, m_useTorso, m_speed, m_blendTime, m_priority);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
        pTask->m_pivotBoneTag = m_pivotBoneTag;
    }

    return pTask;
}

bool CTaskSimpleIKLookAt::CreateIKChain(CPed* pPed)
{
    m_pivotBoneTag = BONETAG_NECK;
    m_pIKChain = g_ikChainMan.AddIKChain("", 0, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, m_priority);
    if (!m_pIKChain)
        return false;
    m_pIKChain->ClampLimits(BONETAG_HEAD, false, true, false, 1);
    return true;
}

void CTaskSimpleIKLookAt::UpdateLookAtInfo(const char* idString, CPed* pPed, CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d offsetPos, bool useTorso, float speed,
                                           int32 blendTime, int32 priority)
{
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
    m_pEntity = pEntity;
    if (pEntity)
    {
        REGISTER_REFERENCE(pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_useTorso = useTorso;
    m_time = time;
    m_blendTime = blendTime;

    int32 currTime = CTimer::GetTimeInMilliseconds();
    m_endTime = currTime + m_time;
    m_targetBlend = 1.0f;
    m_targetTime = currTime + m_blendTime;
    m_isBlendingOut = false;

    if (m_pIKChain)
    {
        m_pIKChain->UpdateEntity(m_pEntity);
        m_pIKChain->UpdateOffset(m_offsetBoneTag, m_offsetPos);
        m_pIKChain->UpdateTarget(true);
    }
}

CEntity* CTaskSimpleIKLookAt::GetLookAtEntity()
{
    return m_pEntity;
}

CVector CTaskSimpleIKLookAt::GetLookAtOffset()
{
    return CVector(m_offsetPos);
}

CTaskSimpleIKPointArm::CTaskSimpleIKPointArm(const char* idString, int32 armId, CEntity* pEntity, int32 offsetBoneTag, rw::V3d offsetPos, float speed, int32 blendTime)
{
    rw::V3d dir = {0.05f, 0.0f, 0.0f};

    m_armId = armId;

    m_pIKChain = NULL;
    m_blendTime = blendTime;
    if (m_armId == 0)
        m_effectorBoneTag = BONETAG_R_HAND;
    else
        m_effectorBoneTag = BONETAG_L_HAND;
    m_effectorVec = dir;
    m_pEntity = pEntity;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_blend = 0.0f;
    m_time = 999999;
    m_isBlendingOut = false;
    if (m_pEntity)
    {
        REGISTER_REFERENCE(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleIKPointArm::~CTaskSimpleIKPointArm() {}

CTask* CTaskSimpleIKPointArm::Clone() const
{
    CTaskSimpleIKPointArm* pTask = new CTaskSimpleIKPointArm("", m_armId, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, m_blendTime);
    if (m_pIKChain)
    {
        pTask->m_blend = m_blend;
        pTask->m_endTime = m_endTime;
        pTask->m_targetBlend = m_targetBlend;
        pTask->m_targetTime = m_targetTime;
    }
    return pTask;
}

bool CTaskSimpleIKPointArm::CreateIKChain(CPed* pPed)
{
    m_pivotBoneTag = BONETAG_NECK;
    int32 slotId;
    if (m_armId == 0)
        slotId = 1;
    else
        slotId = 2;
    m_pIKChain = g_ikChainMan.AddIKChain("", slotId, pPed, m_effectorBoneTag, m_effectorVec, m_pivotBoneTag, m_pEntity, m_offsetBoneTag, m_offsetPos, m_speed, 3);
    if (m_pIKChain == NULL)
        return false;
    return true;
}

void CTaskSimpleIKPointArm::UpdatePointArmInfo(const char* idString, CEntity* pEntity, int32 offsetBoneTag, rw::V3d offsetPos, float speed, int32 blendTime)
{
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
    m_pEntity = pEntity;
    if (pEntity)
    {
        REGISTER_REFERENCE(pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_blendTime = blendTime;
    int32 currTime = CTimer::GetTimeInMilliseconds();
    m_endTime = currTime + 999999;
    m_targetBlend = 1.0f;
    m_targetTime = currTime + blendTime;
    m_isBlendingOut = false;
    if (m_pIKChain)
    {
        m_pIKChain->UpdateEntity(m_pEntity);
        m_pIKChain->UpdateOffset(m_offsetBoneTag, m_offsetPos);
        m_pIKChain->UpdateTarget(true);
    }
}

CTaskComplexUseMobilePhone::CTaskComplexUseMobilePhone(const int iDuration) : m_iDuration(iDuration), m_bIsAborting(false), m_bQuit(false) {}

CTaskComplexUseMobilePhone::~CTaskComplexUseMobilePhone() {}

void CTaskComplexUseMobilePhone::RemovePhoneModel(CPed* pPed)
{
    if (CStreaming::HasModelLoaded(330)) // sa-mp: the phone model may not be loaded
        pPed->RemoveWeaponModel(330);
    pPed->SetCurrentWeapon(pPed->m_eStoredWeapon);
    pPed->m_eStoredWeapon = WEAPONTYPE_UNIDENTIFIED;
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = false;
}

bool CTaskComplexUseMobilePhone::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    bool rt = false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        rt = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        if (rt)
        {
            pPed->m_nPedFlags.bUsingMobilePhone = false;
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            if (pPed->m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
                RemovePhoneModel(pPed);
        }
        return rt;
    }
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        pPed->m_nPedFlags.bUsingMobilePhone = false;
        pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
        return true;
    }
    else
    {
        if (pEvent)
        {
            if (pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE && pPed->IsPlayer())
                return true;
            m_bIsAborting = true;
        }
        m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PHONE_OUT)
            m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    return rt;
}

void CTaskComplexUseMobilePhone::Stop(CPed* pPed)
{
    if (m_bQuit)
        return;
    m_bQuit = true;
    MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
}

CTask* CTaskComplexUseMobilePhone::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_PHONE_IN:
            if (m_iDuration >= 0)
                m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
            pNextSubTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_TALK, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_TALK, "PhoneChat", false);
            break;
        case CTaskTypes::TASK_SIMPLE_PHONE_TALK:
            pNextSubTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_OUT, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_OUT, "PhoneOut", false);
            break;
        case CTaskTypes::TASK_SIMPLE_PHONE_OUT:
            if (!m_bQuit && m_bIsAborting)
                return new CTaskSimplePause(1000);
            pPed->m_nPedFlags.bUsingMobilePhone = false;
            pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
            pNextSubTask = NULL;
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            m_bIsAborting = false;
            m_timer.Unset();
            if (m_bQuit)
            {
                pPed->m_nPedFlags.bUsingMobilePhone = false;
                pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
                pNextSubTask = NULL;
            }
            else
                pNextSubTask = CreateFirstSubTask(pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexUseMobilePhone::CreateFirstSubTask(CPed* pPed)
{
    pPed->m_nPedFlags.bUsingMobilePhone = true;
    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
    if (pPed->IsPlayer())
        ((CPlayerPed*)pPed)->ClearWeaponTarget();
    if (pPed->m_eStoredWeapon == WEAPONTYPE_UNIDENTIFIED)
    {
        pPed->m_eStoredWeapon = pPed->GetWeapon()->GetWeaponType();
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
    }
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (pPed->IsPlayer())
        TheCamera.ClearPlayerWeaponMode();
    CTaskSimpleStandStill taskStandStill(0, false, false, 8.0f);
    taskStandStill.ProcessPed(pPed);
    return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_IN, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_IN, "PhoneIn", false);
}

CTask* CTaskComplexUseMobilePhone::ControlSubTask(CPed* pPed)
{
    CTask* pReturnTask = m_pSubTask;
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        CAnimBlendAssociation* pStartAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PHONE_IN);
        CAnimBlendAssociation* pEndAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PHONE_OUT);
        if (pStartAnim)
        {
            if (pStartAnim->GetCurrentTime() >= PHONE_IN_MODEL_ANIM_TIME)
            {
                if (CStreaming::HasModelLoaded(330)) // sa-mp: the phone model may not be loaded
                    pPed->AddWeaponModel(330);
            }
        }
        else if (pEndAnim)
        {
            if (pEndAnim->GetCurrentTime() >= PHONE_OUT_MODEL_ANIM_TIME && pEndAnim->GetCurrentTime() - pEndAnim->GetTimeStep() < PHONE_OUT_MODEL_ANIM_TIME)
                RemovePhoneModel(pPed);
        }
        else if (m_timer.IsOutOfTime())
            pReturnTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_PHONE_OUT, 4.0f, CTaskTypes::TASK_SIMPLE_PHONE_OUT, "PhoneOut", false);
    }
    if (pPed->GetPlayerData())
    {
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = true;
        if (pPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
            pPed->GetPlayerData()->m_fSprintEnergy = 0.0f;
        CTaskSimplePlayerOnFoot* pTaskPlayerOnFoot = (CTaskSimplePlayerOnFoot*)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT);
        if (pTaskPlayerOnFoot)
            pTaskPlayerOnFoot->PlayerControlZelda((CPlayerPed*)pPed, true);
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = false;
    }
    return pReturnTask;
}

CTaskComplexUseGoggles::CTaskComplexUseGoggles() {}

CTaskComplexUseGoggles::~CTaskComplexUseGoggles() {}

bool CTaskComplexUseGoggles::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask* CTaskComplexUseGoggles::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_GOGGLES_ON:
            pPed->PutOnGoggles();
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);
            break;
        case CTaskTypes::TASK_SIMPLE_GOGGLES_OFF:
            pPed->TakeOffGoggles();
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexUseGoggles::CreateFirstSubTask(CPed* pPed)
{
    CTask* pReturnTask;
    pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (!pPed->m_pGogglesClump)
        pReturnTask = new CTaskSimpleRunAnim(ANIM_ATTACK_GOGGLES, ANIM_WEAPON_ATTACK, 4.0f, CTaskTypes::TASK_SIMPLE_GOGGLES_ON, "GogglesOn", false);
    else
        pReturnTask = new CTaskSimpleRunAnim(ANIM_ATTACK_GOGGLES, ANIM_WEAPON_ATTACK, 4.0f, CTaskTypes::TASK_SIMPLE_GOGGLES_OFF, "GogglesOff", false);
    return pReturnTask;
}

CTask* CTaskComplexUseGoggles::ControlSubTask(CPed* pPed)
{
    CTask* pReturnTask = m_pSubTask;
    pPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
    if (pPed->GetPlayerData())
    {
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = true;
        if (pPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
            pPed->GetPlayerData()->m_fSprintEnergy = 0.0f;
        CTaskSimplePlayerOnFoot* pTaskPlayerOnFoot = (CTaskSimplePlayerOnFoot*)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT);
        if (pTaskPlayerOnFoot)
            pTaskPlayerOnFoot->PlayerControlZelda((CPlayerPed*)pPed, true);
        pPed->GetPlayerData()->m_bPlayerSprintDisabled = false;
    }
    return pReturnTask;
}

CTaskComplexInWater::CTaskComplexInWater() : CTaskComplex() {}

CTaskComplexInWater::~CTaskComplexInWater() {}

CTask* CTaskComplexInWater::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM)
    {
        CTaskSimpleSwim* pTaskSwim = (CTaskSimpleSwim*)m_pSubTask;
        if (pTaskSwim->m_pClimbEnt)
        {
            pPed->m_nPedFlags.bIsInTheAir = true;
            uint8 nHeight = CLIMB_GRAB;
            if (pTaskSwim->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab)
                nHeight = CLIMB_PULLUP;
            pNextSubTask = new CTaskSimpleClimb(pTaskSwim->m_pClimbEnt, pTaskSwim->m_vecEdge, pTaskSwim->m_fEdgeHeading, pTaskSwim->m_nEdgeSurfaceType, nHeight, false);
        }
    }
    return pNextSubTask;
}

// the beach peds swim
static bool IsSunbather(const int32 iModelID)
{
    CPedModelInfo* pModelInfo = (CPedModelInfo*)CModelInfo::GetModelInfo(iModelID);
    return pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GUY || pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GIRL;
}

CTask* CTaskComplexInWater::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->IsPlayer() || IsSunbather(pPed->GetModelIndex()))
        return new CTaskSimpleSwim(NULL, NULL);
    if (pPed->m_nPedFlags.bDrownsInWater)
        return new CTaskComplexDie(WEAPONTYPE_DROWNING, ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 0.0f, false, false, 0, false);
    else
    {
        if (pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GO_TO_POINT))
        {
            CVector vecTargetPos = ((CTaskSimpleGoToPoint*)pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_SIMPLE_GO_TO_POINT))->GetTarget();
            return new CTaskSimpleSwim(&vecTargetPos, NULL);
        }
        return new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f, false);
    }
}

CTask* CTaskComplexInWater::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskSimpleSetStayInSamePlace::CTaskSimpleSetStayInSamePlace(const bool bStayInSamePlace) : m_bStayInSamePlace(bStayInSamePlace) {}

CTaskSimpleSetStayInSamePlace::~CTaskSimpleSetStayInSamePlace() {}

bool CTaskSimpleSetStayInSamePlace::ProcessPed(CPed* pPed)
{
    pPed->m_nPedFlags.bStayInSamePlace = m_bStayInSamePlace;
    return true;
}

CTaskSimpleSetKindaStayInSamePlace::CTaskSimpleSetKindaStayInSamePlace(const bool bKindaStayInSamePlace) : m_bKindaStayInSamePlace(bKindaStayInSamePlace) {}

CTaskSimpleSetKindaStayInSamePlace::~CTaskSimpleSetKindaStayInSamePlace() {}

bool CTaskSimpleSetKindaStayInSamePlace::ProcessPed(CPed* pPed)
{
    pPed->m_nPedFlags.bKindaStayInSamePlace = m_bKindaStayInSamePlace;
    return true;
}

CTaskSimpleDuckToggle::CTaskSimpleDuckToggle(int nSwitchOn) : m_nToggleType(nSwitchOn) {}

CTaskSimpleDuckToggle::~CTaskSimpleDuckToggle() {}

bool CTaskSimpleDuckToggle::ProcessPed(CPed* pPed)
{
    if ((m_nToggleType == TOGGLE_DUCK_OFF || m_nToggleType == TOGGLE_DUCK_AUTO) && pPed->GetPedIntelligence()->GetTaskDuck(false))
    {
        pPed->GetPedIntelligence()->GetTaskDuck(false)->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);
    }
    else if (m_nToggleType == TOGGLE_DUCK_ON || m_nToggleType == TOGGLE_DUCK_AUTO)
    {
        CTaskSimpleDuck* pUncontrolledDuck = NULL;
        if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() && pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
            pUncontrolledDuck = (CTaskSimpleDuck*)pPed->GetPedIntelligence()->GetTaskActiveSimplest();

        if (pPed->GetPedIntelligence()->GetTaskDuck(true) == NULL)
        {
            if (pUncontrolledDuck)
                pUncontrolledDuck->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            pPed->GetPedIntelligence()->AddTaskSecondaryDuck(new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1));
            if (pPed->GetPedIntelligence()->GetTaskUseGun())
                pPed->GetPedIntelligence()->GetTaskUseGun()->ClearAnim(pPed);
        }
        else
        {
            if (pPed->GetPedIntelligence()->GetTaskDuck(true)->GetControlType() != DUCK_SCRIPT_CONTROLLED)
            {
                if (pUncontrolledDuck)
                    pUncontrolledDuck->AbortBecauseOfOtherDuck(pPed);

                if (!pPed->GetPedIntelligence()->GetTaskDuck(true)->SetControlType(DUCK_SCRIPT_CONTROLLED))
                {
                    pPed->GetPedIntelligence()->GetTaskDuck(true)->AbortBecauseOfOtherDuck(pPed);
                    pPed->GetPedIntelligence()->AddTaskSecondaryDuck(new CTaskSimpleDuck(DUCK_SCRIPT_CONTROLLED, 0, -1));
                }
            }
        }
    }

    return true;
}

CTaskSimpleTired::CTaskSimpleTired(const int iDuration) : CTaskSimple(), m_iDuration(iDuration), m_pAnim(NULL) {}

CTaskSimpleTired::~CTaskSimpleTired() {}

bool CTaskSimpleTired::ProcessPed(CPed* pPed)
{
    if (!m_pAnim)
        StartAnim(pPed);
    if (m_timer.IsOutOfTime())
    {
        MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
        return true;
    }
    return false;
}

void CTaskSimpleTired::StartAnim(CPed* pPed)
{
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->SetMoveAnim();
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
    if (pPed == FindPlayerPed() && CClothes::GetDefaultPlayerMotionGroup() == ANIM_PLAYER_FAT_PED)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_PLAYER_FAT_TIRED_PED, ANIM_STD_IDLE_TIRED, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
}

bool CTaskSimpleTired::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (m_pAnim && m_pAnim == RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE_TIRED))
        m_pAnim->SetBlendDelta(-4.0f);
    return true;
}

CTaskSimpleSitDown::CTaskSimpleSitDown(bool sitOnStep) : CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_sitOnStep(sitOnStep) {}

CTaskSimpleSitDown::~CTaskSimpleSitDown()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleSitDown::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

bool CTaskSimpleSitDown::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleSitDown::StartAnim(CPed* pPed)
{
    if (m_sitOnStep)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_DOWN, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_DOWN, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimSitDownCB, this);
}

void CTaskSimpleSitDown::FinishAnimSitDownCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleSitDown* p = (CTaskSimpleSitDown*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleSitIdle::CTaskSimpleSitIdle(const int iDuration, bool sitOnStep) : CTaskSimple(), m_iDuration(iDuration), m_pAnim(NULL), m_sitOnStep(sitOnStep) {}

CTaskSimpleSitIdle::~CTaskSimpleSitIdle() {}

void CTaskSimpleSitIdle::SetTimer(const int iDuration)
{
    m_iDuration = iDuration;
    m_timer.Set(CTimer::GetTimeInMilliseconds(), iDuration);
}

bool CTaskSimpleSitIdle::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed, 750);
        return true;
    }
    SetTimer(-1);
    return false;
}

bool CTaskSimpleSitIdle::ProcessPed(CPed* pPed)
{
    if (!m_pAnim)
        StartAnim(pPed);

    if (!g_ikChainMan.IsLooking(pPed))
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) < SIT_IDLE_LOOK_PERCENT)
        {
            CPed* pClosestPed = pPed->GetPedIntelligence()->GetClosestPedInRange();
            bool triggeredLookAt = false;
            float timeToLook = CGeneral::GetRandomNumberInRange(SIT_IDLE_LOOK_MIN_TIME, SIT_IDLE_LOOK_MAX_TIME);
            if (pClosestPed)
            {
                CVector pedToPed = pClosestPed->GetPosition() - pPed->GetPosition();
                float dot = DotProduct(pedToPed, pPed->GetForward());
                if (dot > SIT_IDLE_LOOK_PED_MIN_DOT && CGeneral::GetRandomNumberInRange(0, 100) < SIT_IDLE_LOOK_PED_PERCENT)
                {
                    triggeredLookAt = true;
                    g_ikChainMan.LookAt("TaskSitIdle", pPed, pClosestPed, (int32)timeToLook, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, 750, LOOK_AT_DEFAULT_PRIORITY,
                                        false);
                }
            }
            if (!triggeredLookAt)
            {
                CVector lookAtPos = pPed->GetPosition();
                lookAtPos += pPed->GetForward() * CGeneral::GetRandomNumberInRange(1.0f, SIT_IDLE_LOOK_MAX_FWD);
                lookAtPos += pPed->GetRight() * CGeneral::GetRandomNumberInRange(-SIT_IDLE_LOOK_MAX_SIDE, SIT_IDLE_LOOK_MAX_SIDE);
                g_ikChainMan.LookAt("TaskSitIdle", pPed, NULL, (int32)timeToLook, -1, &lookAtPos, false, LOOK_AT_DEFAULT_SPEED, 750, LOOK_AT_DEFAULT_PRIORITY, false);
            }
        }
    }

    if (m_timer.IsOutOfTime())
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed, 750);
        return true;
    }
    return false;
}

void CTaskSimpleSitIdle::StartAnim(CPed* pPed)
{
    m_timer.Set(CTimer::GetTimeInMilliseconds(), m_iDuration);
    if (m_sitOnStep)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_IDLE, 256.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_IDLE, 256.0f);
    if (m_pAnim)
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(SIT_IDLE_ANIM_MIN_SPEED, SIT_IDLE_ANIM_MAX_SPEED));
}

CTaskSimpleStandUp::CTaskSimpleStandUp(bool sitOnStep) : CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_sitOnStep(sitOnStep) {}

CTaskSimpleStandUp::~CTaskSimpleStandUp()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleStandUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

bool CTaskSimpleStandUp::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleStandUp::FinishAnimStandUpCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleStandUp* p = (CTaskSimpleStandUp*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

void CTaskSimpleStandUp::StartAnim(CPed* pPed)
{
    if (m_sitOnStep)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_ATTR_PED, ANIM_ATTR_SEATSTEP_UP, 4.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_SEAT_UP, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimStandUpCB, this);
}

const int CTaskComplexSitDownThenIdleThenStandUp::ms_iDuration = 20000;

CTaskComplexSitDownThenIdleThenStandUp::CTaskComplexSitDownThenIdleThenStandUp(const int iDuration, bool sitOnStep, bool doInstantly) :
    CTaskComplex(), m_iDuration(iDuration), m_sitOnStep(sitOnStep), m_doInstantly(doInstantly)
{
    m_animsReferenced = false;
}

CTaskComplexSitDownThenIdleThenStandUp::~CTaskComplexSitDownThenIdleThenStandUp()
{
    if (m_animsReferenced)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("attractors");
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_animsReferenced = false;
    }
}

bool CTaskComplexSitDownThenIdleThenStandUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    m_iDuration = 0;
    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, pEvent);
    return false;
}

CTask* CTaskComplexSitDownThenIdleThenStandUp::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (m_sitOnStep)
            {
                if (m_animsReferenced)
                {
                    if (m_doInstantly)
                        return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
                    else
                        return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_DOWN);
                }
                else
                    return new CTaskSimpleStandStill(SIT_DOWN_WAIT_TIME, false, false, 8.0f);
            }
            else
            {
                if (m_doInstantly)
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
                else
                    return CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_DOWN);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_SIT_DOWN:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SIT_IDLE);
            break;
        case CTaskTypes::TASK_SIMPLE_SIT_IDLE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_UP);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_UP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexSitDownThenIdleThenStandUp::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_SIT_DOWN:
            pSubTask = new CTaskSimpleSitDown(m_sitOnStep);
            break;
        case CTaskTypes::TASK_SIMPLE_SIT_IDLE:
            pSubTask = new CTaskSimpleSitIdle(m_iDuration, m_sitOnStep);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_UP:
            pSubTask = new CTaskSimpleStandUp(m_sitOnStep);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexSitDownThenIdleThenStandUp::CreateFirstSubTask(CPed* pPed)
{
    return new CTaskSimpleStandStill(SIT_DOWN_WAIT_TIME, false, false, 8.0f);
}

CTask* CTaskComplexSitDownThenIdleThenStandUp::ControlSubTask(CPed* pPed)
{
    if (!m_animsReferenced && m_sitOnStep)
    {
        int32 blockIndex = CAnimManager::GetAnimationBlockIndex("attractors");
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock(blockIndex);
        if (pAnimBlock->m_loaded != true)
        {
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        }
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_animsReferenced = true;
        }
    }
    return m_pSubTask;
}

CTaskSimpleTriggerLookAt::CTaskSimpleTriggerLookAt(CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d offsetPos, bool useTorso, float speed, int32 blendTime,
                                                   int32 priority)
{
    m_pEntity = pEntity;
    m_time = time;
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_useTorso = useTorso;
    m_speed = speed;
    m_blendTime = blendTime;
    m_priority = priority;
    if (m_pEntity)
    {
        REGREF(m_pEntity, &m_pEntity);
        m_nonNullEntity = true;
    }
    else
        m_nonNullEntity = false;
}

CTaskSimpleTriggerLookAt::~CTaskSimpleTriggerLookAt()
{
    if (m_pEntity)
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
}

CTask* CTaskSimpleTriggerLookAt::Clone() const
{
    int32 offsetBoneTag = m_offsetBoneTag;
    int32 time = m_time;

    if (offsetBoneTag > -1)
    {
        if (m_pEntity == NULL)
        {
            offsetBoneTag = -1;
            time = 100;
        }
    }
    return new CTaskSimpleTriggerLookAt(m_pEntity, time, offsetBoneTag, m_offsetPos, m_useTorso, m_speed, m_blendTime, m_priority);
}

bool CTaskSimpleTriggerLookAt::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    return true;
}

bool CTaskSimpleTriggerLookAt::ProcessPed(CPed* pPed)
{
    if (m_nonNullEntity && !m_pEntity)
        return true;
    g_ikChainMan.LookAt("TaskTriggerLookAt", pPed, m_pEntity, m_time, m_offsetBoneTag, &m_offsetPos, m_useTorso, m_speed, m_blendTime, m_priority, false);
    return true;
}

CTaskSimpleClearLookAt::CTaskSimpleClearLookAt() {}

CTaskSimpleClearLookAt::~CTaskSimpleClearLookAt() {}

bool CTaskSimpleClearLookAt::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    return true;
}

bool CTaskSimpleClearLookAt::ProcessPed(CPed* pPed)
{
    if (g_ikChainMan.IsLooking(pPed))
        g_ikChainMan.AbortLookAt(pPed, 500);
    return true;
}

bool CTaskSequences::ms_bIsOpened[MAX_NUM_SEQUENCE_TASKS];

CTaskComplexSequence CTaskSequences::ms_taskSequence[MAX_NUM_SEQUENCE_TASKS];

int CTaskSequences::ms_iActiveSequence = -1;

void CTaskSequences::Init()
{
    ms_iActiveSequence = -1;
    int i;
    for (i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        ms_bIsOpened[i] = false;
        ms_taskSequence[i].Flush();
    }
}

void CTaskSequences::CleanUpForShutdown()
{
    int i;
    for (i = 0; i < MAX_NUM_SEQUENCE_TASKS; i++)
    {
        ms_bIsOpened[i] = false;
        ms_taskSequence[i].Flush();
    }
}

int32 CTaskSequences::GetAvailableSlot(bool bSequenceForMission)
{
    int32 iSequenceID = -1;
    int32 i;
    int32 StartIndex, EndIndex;
    // the first half of the slots is for ambient sequences, the second for missions'
    if (bSequenceForMission)
    {
        StartIndex = MAX_NUM_SEQUENCE_TASKS / 2;
        EndIndex = MAX_NUM_SEQUENCE_TASKS;
    }
    else
    {
        StartIndex = 0;
        EndIndex = MAX_NUM_SEQUENCE_TASKS / 2;
    }

    for (i = StartIndex; i < EndIndex; i++)
    {
        if (!ms_bIsOpened[i])
        {
            const CTaskComplexSequence& sequence = ms_taskSequence[i];
            if (sequence.IsEmpty())
            {
                iSequenceID = i;
                break;
            }
        }
    }
    return iSequenceID;
}

CTaskComplexUseSequence::CTaskComplexUseSequence(const int id) : CTaskComplex(), m_id(id), m_iProgress1(0), m_iProgress2(-1), m_iRepeatProgress(0)
{
    CTaskSequences::ms_taskSequence[m_id].Register();
}

CTaskComplexUseSequence::~CTaskComplexUseSequence()
{
    if (m_id != -1)
        CTaskSequences::ms_taskSequence[m_id].DeRegister();
}

bool CTaskComplexUseSequence::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage*)pEvent)->HasKilledPed())
    {
        CTaskSequences::ms_taskSequence[m_id].DeRegister();
        m_id = -1;
    }
    return b;
}

CTask* CTaskComplexUseSequence::CreateNextSubTask(CPed* pPed)
{
    if (m_id == -1)
        return NULL;
    return CTaskSequences::ms_taskSequence[m_id].CreateNextSubTask(pPed, m_iProgress1, m_iRepeatProgress);
}

CTask* CTaskComplexUseSequence::CreateFirstSubTask(CPed* pPed)
{
    if (m_id == -1)
        return NULL;

    CTask* p = CTaskSequences::ms_taskSequence[m_id].CreateFirstSubTask(pPed, m_iProgress1, m_iRepeatProgress);
    if (m_iProgress2 != -1 && p)
    {
        if (p->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
        {
            CTaskComplexUseSequence* pTaskUseSequence = (CTaskComplexUseSequence*)p;
            pTaskUseSequence->SetProgress(m_iProgress2, -1);
        }
    }
    return p;
}

CTask* CTaskComplexUseSequence::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}
