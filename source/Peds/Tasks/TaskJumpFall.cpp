#include "TaskJumpFall.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/Collision.h"
#include "../../Collision/SurfaceTable.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/World/Effects/FxManager.h"
#include "../../Renderer/World/Effects/FxSystem.h"
#include "../../Renderer/World/PointLights.h"
#include "../../Renderer/World/RtShadows.h"
#include "../../Renderer/World/Shadows.h"
#include "../../Renderer/World/VisibilityPlugins.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Pickups.h"
#include "../../World/Sector.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../Clothes/Clothes.h"
#include "../Events/EventGroup.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../IK/PedIK.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../PedPlacement.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Stats.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCollisionResponse.h"
#include "TaskManager.h"
#include "TaskPlayer.h"

// windows.h's macro would turn CAnimBlendAssociation::GetCurrentTime into GetTickCount
#undef GetCurrentTime

static CColPoint aTempPedColPts[MAX_COLLISION_POINTS];

const float CTaskSimpleFall::ms_fFallingLoopStart = 0.0f;
const float CTaskSimpleFall::ms_fFallingLoopEnd = 0.667f;

// the player's shortened pause (ms)
static const uint32 MAX_PLAYER_DOWNTIME = 500;

int CTaskSimpleInAir::ms_iNumStuckFallingFramesBeforeQuitting = 10;
float CTaskSimpleInAir::ms_fMaxStuckVelocity = -0.05f;

static TweakFloat IN_AIR_PUSH_FRAC = 0.5f;
static TweakFloat IN_AIR_FALLTODEATH_ANIMSTART_VEL = 0.0f;
static TweakFloat IN_AIR_PRETEND_GRAB_UP_FORCE = 0.35f;

float CTaskComplexFallToDeath::ms_NearEdgeDist = 1.5f;
float CTaskComplexFallToDeath::ms_FallVerticalDistance = 4.0f;
float CTaskComplexFallToDeath::ms_PedChestHeightOffset = 0.375f;
float CTaskComplexFallToDeath::ms_PedShinHeightOffset = 0.5f;
float CTaskComplexFallToDeath::ms_NoRailingVerticalForce = 4.5f;
float CTaskComplexFallToDeath::ms_OverRailingVerticalForce = 9.0f;
float CTaskComplexFallToDeath::ms_LateralForceMagnitude = 6.0f;

const float CTaskSimpleJump::ms_fMinJumpSpeed = 0.1f;
const float CTaskSimpleJump::ms_fRunJumpSpeed = 0.17f;
const float CTaskSimpleJump::ms_fSprintJumpSpeed = 0.22f;
const float CTaskSimpleJump::ms_fPedJumpForce = 4.5f;
const float CTaskSimpleJump::ms_fPlayerPedJumpForce = 8.5f;

CColModel CTaskSimpleClimb::ms_ClimbColModel;
CColModel CTaskSimpleClimb::ms_StandupColModel;
CColModel CTaskSimpleClimb::ms_VaultColModel;
CColModel CTaskSimpleClimb::ms_FindEdgeColModel;

float CTaskSimpleClimb::ms_fHangingOffsetHorz = -0.4f;
float CTaskSimpleClimb::ms_fHangingOffsetVert = -1.1f;
float CTaskSimpleClimb::ms_fAtEdgeOffsetHorz = -0.4f;
float CTaskSimpleClimb::ms_fAtEdgeOffsetVert = 0.0f;
float CTaskSimpleClimb::ms_fStandUpOffsetHorz = 0.15f;
float CTaskSimpleClimb::ms_fStandUpOffsetVert = 1.0f;
float CTaskSimpleClimb::ms_fVaultOffsetHorz = 0.5f;
float CTaskSimpleClimb::ms_fVaultOffsetVert = 0.0f;
float CTaskSimpleClimb::ms_fMinForStretchGrab = 1.4f;

// ray traced lights: the jetpack's flames' light, how far down the flames from the nozzles, past the feet when they
// point down: between the legs they'd throw huge shadows to the sides. its range idling and thrusting, its colour at
// full thrust and how much of it idling
static const float RT_JETPACK_LIGHT_DROP = 1.6f;
// how far to the side it goes at most: standing the flames point back, from low behind the legs threw long shadows
// in front
static const float RT_JETPACK_LIGHT_BACK = 0.3f;
static const float RT_JETPACK_LIGHT_RANGE_IDLE = 8.0f;
static const float RT_JETPACK_LIGHT_RANGE_THRUST = 22.0f;
static const float RT_JETPACK_LIGHT_COLOUR[3] = {3.33f, 1.87f, 0.67f};
// standing, how far from it what's round it doesn't shadow it: the flames point back from low behind the legs, the
// jetpack and the legs threw a dark round and long shadows in front
static const float RT_JETPACK_LIGHT_CLEAR_STANDING = 1.6f;
static const float RT_JETPACK_LIGHT_IDLE = 0.4f;
// standing, it's at least this high over the feet: down at the ground its rays grazed the ground's bumps, they
// shadowed a dark ring round the ped
static const float RT_JETPACK_LIGHT_STANDING_HEIGHT = 0.6f;

static TweakFloat CLIMB_VAULT_STAND_DESIRED_ALPHA = -0.1f;
static TweakFloat CLIMB_VAULT_DROP_DESIRED_ALPHA = -0.6f;
static TweakFloat CLIMB_VAULT_DROP_STICK_X_RATE = -0.05f;
static TweakFloat CLIMB_VAULT_DROP_STICK_X_CAP = -0.05f;
static TweakFloat CLIMB_HOLD_IDLE_BETA_RATE = 0.02f;

float CTaskSimpleJetPack::THRUST_NOMINAL = 0.8f;
float CTaskSimpleJetPack::THRUST_FULL = 0.6f;
float CTaskSimpleJetPack::THRUST_STRAFE = 0.3f;
float CTaskSimpleJetPack::THRUST_STOP = 0.5f;
float CTaskSimpleJetPack::THRUST_MAX_ANGLE = DEGTORAD(75.0f);
float CTaskSimpleJetPack::THRUST_MOVE_DAMPING = 0.02f;
float CTaskSimpleJetPack::JETPACK_TURN_RATE = -0.05f;
float CTaskSimpleJetPack::JETPACK_ANGLE_RATE = 0.9f;
float CTaskSimpleJetPack::LEG_SWING_MAX_ANGLE = DEGTORAD(45.0f);
float CTaskSimpleJetPack::LEG_SWING_DELTA_V_MULT = -0.2f;
float CTaskSimpleJetPack::LEG_SWING_GRAVITY_MULT = 0.01f;
float CTaskSimpleJetPack::LEG_SWING_DAMP_FRAC = 0.98f;
rw::V3d JETPACK_POS_OFFSET = {0.1f, 0.08f, 0.0f};
rw::V3d JETPACK_ROT_AXIS = {0.0f, 1.0f, 0.0f};

static TweakFloat JETPACK_HEIGHT_LIMIT_ABOVE_GROUND = 100.0f;
static TweakFloat JETPACK_LIMIT_Z_VEC = 0.75f;

CTaskSimpleGetUp::CTaskSimpleGetUp() : CTaskSimple(), m_bHasPedGotUp(false), m_bIsFinished(false), m_pAnim(NULL) {}

CTaskSimpleGetUp::~CTaskSimpleGetUp()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleGetUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-1000.0f);
        pPed->m_nPedFlags.bStuckUnderCar = false;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        bool bInvalidDamage = false;
        bool bKillDamage = false;
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            if (((const CEventDamage*)pEvent)->HasKilledPed())
                bKillDamage = true;
            // frames at least 30 fps long, so the age limit doesn't shrink to nothing at high fps
            else if (CTimer::GetTimeInMilliseconds() - ((const CEventDamage*)pEvent)->GetDamageTime() >
                     GETUP_DAMAGE_MAX_AGE_FRAMES * CMaths::Max((float)CTimer::GetTimeElapsedInMilliseconds(), 1000.0f / 30.0f))
                bInvalidDamage = true;
        }
        else if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_AIR)
            return false;

        if (m_pAnim && !bInvalidDamage)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
            m_bIsFinished = true;
            m_bHasPedGotUp = true;
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
        if (m_bHasPedGotUp)
        {
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
        else if (bKillDamage)
        {
            pPed->m_nPedFlags.bStuckUnderCar = false;
            return true;
        }
    }
    return false;
}

bool CTaskSimpleGetUp::ProcessPed(CPed* pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    if (m_bIsFinished)
        return true;

    if (!m_pAnim)
        StartAnim(pPed);

    if (m_pAnim)
        pPed->m_nPedFlags.bStuckUnderCar = false;

    if (!m_pAnim || m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() * GETUP_FALLEN_DOWN_ANIM_FRAC)
        pPed->m_nPedFlags.bFallenDown = true;
    return false;
}

bool CTaskSimpleGetUp::StartAnim(CPed* pPed)
{
    CVehicle* pOffendingVehicle = (CVehicle*)CPedPlacement::IsPositionClearOfCars(pPed);

    bool bStuckUnderCar = false;
    if (pOffendingVehicle && pOffendingVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && pOffendingVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE &&
        pOffendingVehicle != pPed->m_pAttachToEntity && pOffendingVehicle != pPed->m_pGroundPhysical)
        bStuckUnderCar = true;
    else if (pPed->m_pNOCollisionVehicle && pPed->m_pNOCollisionVehicle->GetIsTypeVehicle() &&
             ((CVehicle*)pPed->m_pNOCollisionVehicle)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
             ((CVehicle*)pPed->m_pNOCollisionVehicle)->GetVehicleType() != VEHICLE_TYPE_QUADBIKE && IsVehiclePointerValid((CVehicle*)pPed->m_pNOCollisionVehicle))
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + GETUP_CAR_TEST_FRAME_OFFSET) & GETUP_CAR_TEST_FRAME_MASK) == 0)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->m_nModelIndex), pPed->m_pNOCollisionVehicle->GetMatrix(),
                                             CModelInfo::GetColModel(pPed->m_pNOCollisionVehicle->GetModelIndex()), aTempPedColPts, NULL, NULL, false) > 0)
                bStuckUnderCar = true;
        }
        else
            bStuckUnderCar = true;
    }

    if (bStuckUnderCar)
    {
        pPed->m_nPedFlags.bStuckUnderCar = true;
        float fDamage = 0.0f;
        if (pPed->IsPlayer())
            fDamage = CTimer::GetTimeStep();
        else if (CPad::GetPad(0)->DisablePlayerControls)
            fDamage = GETUP_UNDER_CAR_DAMAGE;
        if (fDamage > 0.0f)
        {
            CPedDamageResponseCalculator damageResponseCalculator(pOffendingVehicle, fDamage, WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST, false);
            CEventDamage event(pOffendingVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
            if (event.AffectsPed(pPed))
                damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            else
                event.GetDamageResponseData().SetDamageCalculated();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        return false;
    }
    else
    {
        pPed->m_pNOCollisionVehicle = NULL;
    }

    CAnimBlendAssociation* pFallAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_USER4);
    if (pFallAnim)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GET_UP_FRONT, 1000.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GET_UP, 1000.0f);
    m_pAnim->SetFinishCallback(FinishAnimGetUpCB, this);
    pPed->SetPedState(PED_IDLE);
    return true;
}

void CTaskSimpleGetUp::FinishAnimGetUpCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleGetUp* p = (CTaskSimpleGetUp*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim->SetBlendDelta(-1000.0f);
    p->m_pAnim = NULL;
    p->m_bHasPedGotUp = true;
}

CTaskComplexGetUpAndStandStill::CTaskComplexGetUpAndStandStill() : CTaskComplex() {}

CTaskComplexGetUpAndStandStill::~CTaskComplexGetUpAndStandStill() {}

CTask* CTaskComplexGetUpAndStandStill::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_GET_UP:
            pSubTask = new CTaskSimpleGetUp();
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexGetUpAndStandStill::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_GET_UP:
        {
            CTaskSimpleGetUp* p = (CTaskSimpleGetUp*)m_pSubTask;
            if (p->HasPedGotUp())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexGetUpAndStandStill::CreateFirstSubTask(CPed* pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
}

CTask* CTaskComplexGetUpAndStandStill::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskSimpleFall::CTaskSimpleFall(const AnimationId animID, const AssocGroupId animGroup, uint32 nPauseTime) :
    CTaskSimple(), m_animID(animID), m_animGroup(animGroup), m_nPauseLength(nPauseTime), m_nPauseCountdown(nPauseTime), m_bIsFinished(false), m_pAnim(NULL)
{}

CTaskSimpleFall::~CTaskSimpleFall()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleFall::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    CAnimBlendAssociation* pFallingAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT);
    if (!pFallingAnim)
        pFallingAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK);

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->GetRwObject(), m_animID);
        if (pAnim)
            pAnim->SetBlendDelta(-1000.0f);
        if (pFallingAnim)
            pFallingAnim->SetBlendDelta(-1000.0f);

        m_bIsFinished = true;
        m_nPauseCountdown = 0;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT && pEvent &&
             ((pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && pPed->m_nHealth < 1.0f) || pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER ||
              pEvent->GetEventPriority() == E_PRIORITY_SCRIPT_COMMAND_SP || pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR))
    {
        float fBlendOutDelta = -2.0f;
        if (pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER || pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR)
            fBlendOutDelta = -8.0f;

        if (pFallingAnim)
            pFallingAnim->SetBlendDelta(fBlendOutDelta);

        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(fBlendOutDelta);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        }
        m_pAnim = NULL;
        m_bIsFinished = true;
        m_nPauseCountdown = 0;
        return true;
    }
    return false;
}

bool CTaskSimpleFall::ProcessPed(CPed* pPed)
{
    pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
    pPed->m_nPedFlags.bFallenDown = true;
    if (m_bIsFinished && (pPed->m_nPedFlags.bIsStanding || pPed->m_nPedFlags.bIsDrowning))
    {
        if (m_nPauseCountdown > CTimer::GetTimeElapsedInMilliseconds())
            m_nPauseCountdown -= CTimer::GetTimeElapsedInMilliseconds();
        else
        {
            m_nPauseCountdown = 0;
            return true;
        }

        if (m_nPauseCountdown > MAX_PLAYER_DOWNTIME && pPed->IsPlayer() && ((CPlayerPed*)pPed)->GetPadFromPlayer() &&
            !((CPlayerPed*)pPed)->GetPadFromPlayer()->DisablePlayerControls)
            m_nPauseCountdown = MAX_PLAYER_DOWNTIME - CTimer::GetTimeElapsedInMilliseconds();
        return false;
    }

    if (!m_pAnim && !m_bIsFinished)
        StartAnim(pPed);

    ProcessFall(pPed);
    return false;
}

void CTaskSimpleFall::ProcessFall(CPed* pPed)
{
    if (pPed->IsPlayer() && (pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike) && !pPed->GetIsStanding())
    {
        CAnimBlendAssociation *pFallAnim, *pFallingAnim;
        pFallAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
        if (pFallAnim && (pFallAnim->GetAnimId() == ANIM_STD_FALL_ONBACK || pFallAnim->GetAnimId() == ANIM_STD_FALL_ONFRONT))
            pFallingAnim = pFallAnim;
        else
            pFallingAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK);
        if (!pFallingAnim)
            pFallingAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT);

        if (!pFallingAnim && pFallAnim && pFallAnim->GetCurrentTime() > FALL_TUMBLE_START_ANIM_FRAC * pFallAnim->GetTotalTime())
        {
            if (pFallAnim->IsFlagSet(ABA_FLAG_USER4))
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONFRONT, 8.0f);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_ONBACK, 8.0f);
        }
        else if (pFallingAnim && pFallingAnim->GetBlendAmount() > FALL_TUMBLE_MIN_BLEND && pFallingAnim->GetBlendDelta() >= 0.0f &&
                 pFallingAnim->GetCurrentTime() > ms_fFallingLoopEnd && pFallingAnim->GetCurrentTime() - pFallingAnim->GetTimeStep() <= ms_fFallingLoopEnd)
        {
            // loop the falling anim's tumble until the ped lands
            pFallingAnim->SetCurrentTime(ms_fFallingLoopStart);
            pFallingAnim->SetFlag(ABA_FLAG_ISPLAYING);
        }
    }
    else if ((pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike) && pPed->GetIsStanding() && !pPed->GetWasStanding())
    {
        CAnimBlendAssociation* pAnim;
        if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONBACK)) ||
            (pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_FALL_ONFRONT)))
        {
            pPed->m_nPedFlags.bKnockedUpIntoAir = false;
            pAnim->SetSpeed(FALL_LANDED_ANIM_SPEED);
        }
        else
        {
            pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
            if (pAnim && !pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                pPed->m_nPedFlags.bKnockedUpIntoAir = false;
        }
    }
}

bool CTaskSimpleFall::StartAnim(CPed* pPed)
{
    if (pPed->m_pAttachToEntity)
        return false;

    if (m_animID == ANIM_STD_NUM)
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_BIKE_FALLOFF);
        if (!m_pAnim)
            m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_BIKE_FALLBACK);

        if (m_pAnim)
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);
    }
    else
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_animID);
        if (m_pAnim)
        {
            m_pAnim->SetCurrentTime(0.0f);
            m_pAnim->SetBlendAmount(0.0f);
            m_pAnim->SetBlendDelta(8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING | ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);
        }
        else
        {
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_animGroup, m_animID, 8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            m_pAnim->SetFinishCallback(FinishAnimFallCB, this);

            if (m_animID == ANIM_STD_BIKE_FALLBACK)
                m_pAnim->SetCurrentTime(FALL_BIKE_FALLBACK_START_TIME);
        }
    }
    return true;
}

void CTaskSimpleFall::FinishAnimFallCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleFall* p = (CTaskSimpleFall*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskComplexFallAndGetUp::CTaskComplexFallAndGetUp(const AnimationId animID, const AssocGroupId animGroup, const int iDownTime) :
    CTaskComplex(), m_animID(animID), m_animGroup(animGroup), m_iDownTime(iDownTime)
{}

CTaskComplexFallAndGetUp::CTaskComplexFallAndGetUp(const int iDir, const int iDownTime) : CTaskComplex(), m_iDownTime(iDownTime)
{
    switch (iDir)
    {
        case 0:
            m_animID = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case 2:
            m_animID = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 1:
            m_animID = ANIM_STD_HIGHIMPACT_LEFT;
            break;
        case 3:
            m_animID = ANIM_STD_HIGHIMPACT_RIGHT;
            break;
    }
    m_animGroup = ANIM_STD_PED;
}

CTaskComplexFallAndGetUp::~CTaskComplexFallAndGetUp() {}

void CTaskComplexFallAndGetUp::SetDownTime(const int iDownTime)
{
    m_iDownTime = iDownTime;

    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_FALL:
        {
            CTaskSimpleFall* pTaskFall = (CTaskSimpleFall*)m_pSubTask;
            pTaskFall->SetDownTime(m_iDownTime);
            break;
        }
    }
}

bool CTaskComplexFallAndGetUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);

    if (iPriority == ABORT_PRIORITY_URGENT)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
    else if (m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_FALL)
    {
        m_iDownTime = 0;
        m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    }
    return false;
}

CTask* CTaskComplexFallAndGetUp::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_FALL:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
            break;
        case CTaskTypes::TASK_SIMPLE_GET_UP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexFallAndGetUp::CreateFirstSubTask(CPed* pPed)
{
    return new CTaskSimpleFall(m_animID, m_animGroup, m_iDownTime);
}

CTask* CTaskComplexFallAndGetUp::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexFallAndGetUp::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_FALL:
            pSubTask = new CTaskSimpleFall(m_animID, m_animGroup, m_iDownTime);
            break;
        case CTaskTypes::TASK_SIMPLE_GET_UP:
            pSubTask = new CTaskSimpleGetUp();
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTaskComplexInAirAndLand::CTaskComplexInAirAndLand(bool bJump, bool bToDeath) : CTaskComplex(), m_bIsJumping(bJump), m_bIsFallingToDeath(bToDeath), m_bDisableClimb(false) {}

CTaskComplexInAirAndLand::~CTaskComplexInAirAndLand() {}

CTask* CTaskComplexInAirAndLand::CreateFirstSubTask(CPed* pPed)
{
    return new CTaskSimpleInAir(m_bIsJumping, m_bIsFallingToDeath, false);
}

CTask* CTaskComplexInAirAndLand::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_IN_AIR:
            if (m_bIsFallingToDeath)
            {
                CAnimBlendAssociation* anim = ((CTaskSimpleInAir*)m_pSubTask)->m_pAnim;
                if (anim)
                {
                    anim->SetBlendDelta(-8.0f);
                    anim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                    anim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    ((CTaskSimpleInAir*)m_pSubTask)->m_pAnim = NULL;
                }

                if (pPed->m_vecMoveSpeed.z < -IN_AIR_LAND_IMPACT_SPEED)
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_BACK);
                else
                    pNextSubTask = new CTaskSimpleLand((AnimationId)-1);
            }
            else if (((CTaskSimpleInAir*)m_pSubTask)->m_pAnim && ((CTaskSimpleInAir*)m_pSubTask)->m_pAnim->GetAnimId() == ANIM_STD_FALL)
            {
                if (((CTaskSimpleInAir*)m_pSubTask)->m_fFallVel < -IN_AIR_LAND_FALL_SPEED)
                    pNextSubTask = new CTaskSimpleFall(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED, IN_AIR_LAND_FALL_DOWN_TIME);
                else
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_COLLAPSE);

                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_COLLAPSE_AFTER_FALL, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
            else
            {
                if (pPed->IsPlayer())
                {
                    CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();
                    if (((CTaskSimpleInAir*)m_pSubTask)->m_pAnim && ((CTaskSimpleInAir*)m_pSubTask)->m_pAnim->GetAnimId() == ANIM_STD_IDLE_HBHB)
                        pNextSubTask = new CTaskSimpleLand(ANIM_STD_IDLE_TIRED);
                    else if (pPed->GetPlayerData()->m_moveBlendRatio > IN_AIR_LAND_RUN_BLEND_RATIO && pPad &&
                             (pPad->GetPedWalkLeftRight() != 0.0f || pPad->GetPedWalkUpDown() != 0.0f))
                        pNextSubTask = new CTaskSimpleLand(ANIM_STD_JUMP_LAND);
                    else
                        pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_LAND);
                }
                else
                    pNextSubTask = new CTaskSimpleLand(ANIM_STD_FALL_LAND);

                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
            break;
        case CTaskTypes::TASK_SIMPLE_FALL:
            pNextSubTask = new CTaskSimpleGetUp();
            break;
        case CTaskTypes::TASK_SIMPLE_GET_UP:
        case CTaskTypes::TASK_SIMPLE_LAND:
        case CTaskTypes::TASK_SIMPLE_CLIMB:
            pNextSubTask = NULL;
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexInAirAndLand::ControlSubTask(CPed* pPed)
{
    CTask* pNewSubtask = m_pSubTask;

    if (!m_bIsFallingToDeath && pNewSubtask && pNewSubtask->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)
    {
        CTaskSimpleInAir* pTaskInAir = (CTaskSimpleInAir*)m_pSubTask;
        if (!m_bDisableClimb && pTaskInAir->HasPedFoundEdge())
        {
            // an edge below the stretch-grab height is pulled up onto straight away
            uint8 nHeight = CLIMB_GRAB;
            if (pTaskInAir->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab - IN_AIR_STRETCH_GRAB_MARGIN)
                nHeight = CLIMB_PULLUP;

            pNewSubtask = new CTaskSimpleClimb(pTaskInAir->HasPedFoundEdge(), pTaskInAir->m_vecEdge, pTaskInAir->m_fEdgeHeading, pTaskInAir->m_nEdgeSurfaceType, nHeight, false);
        }
    }
    return pNewSubtask;
}

CTaskSimpleInAir::CTaskSimpleInAir(bool bJump, bool bFallingToDeath, bool bTumbleWhilstFalling) :
    CTaskSimple(), m_pAnim(NULL), m_fFallVel(0.0f), m_bIsJumping(bJump), m_bIsFallingToDeath(bFallingToDeath), m_bTumbleWhilstFalling(bTumbleWhilstFalling), m_iNumStuckFrames(0),
    m_pClimbEnt(NULL)
{
    m_FallScreamTimer.Set(CTimer::GetTimeInMilliseconds(), IN_AIR_FALL_SCREAM_DELAY);
}

CTaskSimpleInAir::~CTaskSimpleInAir()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);
}

bool CTaskSimpleInAir::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    bool bAbort = false;
    if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (pPed->m_nPedFlags.bIsDrowning ||
            (pEvent && ((pEvent->GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND && pEvent->GetEventPriority() == E_PRIORITY_SCRIPT_COMMAND_SP) ||
                        pEvent->GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR)))
            bAbort = true;
    }
    else if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        bAbort = true;

    if (!bAbort)
        return false;
    else
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-8.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        pPed->m_nPedFlags.bIsInTheAir = false;
        return true;
    }
}

bool CTaskSimpleInAir::ProcessPed(CPed* pPed)
{
    CVector vecStart = CVector(pPed->GetMatrix().tx, pPed->GetMatrix().ty, pPed->GetMatrix().tz);
    CVector vecEnd = CVector(pPed->GetMatrix().tx, pPed->GetMatrix().ty, pPed->GetMatrix().tz - IN_AIR_GROUND_TEST_DEPTH);
    CColPoint colPt;
    CEntity* pEntity;

    if (m_FallScreamTimer.IsSet() && m_FallScreamTimer.IsOutOfTime() && pPed->GetPedState() != PED_ABSEIL_FROM_HELI && pPed->m_vecMoveSpeed.z * 50.0f <= -IN_AIR_FALL_SCREAM_SPEED)
    {
        if (pPed->IsPlayer())
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_HIGH_FALL, 0, 1.0f, false, false, false);
        else
            pPed->Say(CONTEXT_GLOBAL_PAIN_ON_FIRE, 0, 1.0f, false, false, false);
        m_FallScreamTimer.Unset();
    }

    if (!m_pAnim)
    {
        pPed->m_nPedFlags.bIsInTheAir = true;

        if (m_bIsJumping)
        {
            m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (!m_pAnim)
                m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (!m_pAnim || (m_pAnim->GetBlendAmount() < 1.0f && m_pAnim->GetBlendDelta() <= 0.0f))
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_GLIDE, 4.0f);
        }
        else if (m_bIsFallingToDeath)
        {
            if (pPed->m_vecMoveSpeed.z <= IN_AIR_FALLTODEATH_ANIMSTART_VEL)
            {
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_GLIDE, 4.0f);
                m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
                m_pAnim->SetBlendDelta(0.5f);
                m_pAnim->SetBlendAmount(1.0f);
            }
        }
        else
        {
            if (!m_pAnim)
                m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (!m_pAnim || (m_pAnim->GetBlendAmount() < 1.0f && m_pAnim->GetBlendDelta() <= 0.0f))
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL_GLIDE, 4.0f);
        }

        if (m_pAnim)
            m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
    }

    if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_GRAB && !pPed->GetIsStanding() && m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() &&
        (m_pAnim->GetBlendAmount() >= 1.0f || m_pAnim->GetBlendDelta() > 0.0f))
    {
        // 0.008f is gravity's acceleration per step
        pPed->ApplyMoveForce(0.0f, 0.0f, PHYSICAL_GRAVITY * IN_AIR_PRETEND_GRAB_UP_FORCE * pPed->m_fMass * CTimer::GetTimeStep());
    }
    else if ((pPed->m_vecMoveSpeed.z <= 0.0f || (pPed->m_vecMoveSpeed.x == 0.0f && pPed->m_vecMoveSpeed.y == 0.0f && pPed->m_vecMoveSpeed.z == 0.0f)) &&
             (m_bIsFallingToDeath || (pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD)))
    {
        if (pPed->m_vecMoveSpeed.z < m_fFallVel)
            m_fFallVel = pPed->m_vecMoveSpeed.z;

        bool bHitGround = pPed->GetIsStanding();
        if (!bHitGround)
            bHitGround = CWorld::ProcessVerticalLine(vecStart, vecEnd.z, colPt, pEntity, true, true, false, true, false, false, NULL);

        if (m_bIsFallingToDeath)
        {
            if (pPed->m_vecMoveSpeed.z <= 0.0f && pPed->m_vecMoveSpeed.z > ms_fMaxStuckVelocity)
            {
                m_iNumStuckFrames++;
                if (m_iNumStuckFrames > ms_iNumStuckFallingFramesBeforeQuitting)
                {
                    pPed->SetIsStanding(true);
                    bHitGround = true;
                }
            }
            else
                m_iNumStuckFrames = 0;
        }

        if (!bHitGround)
        {
            if (pPed->GetPedState() != PED_ABSEIL_FROM_HELI)
            {
                if (pPed->m_vecMoveSpeed.z < -IN_AIR_FALL_ANIM_SPEED && (m_pAnim == NULL || m_pAnim->GetAnimId() != ANIM_STD_FALL) && m_pAnim)
                {
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_FALL, 4.0f);
                    m_pAnim->SetDeleteCallback(DeleteInAirAnimCB, this);
                }
            }
        }
        else
        {
            if (pPed->GetMatrix().GetTranslate().z - colPt.GetPosition().z < IN_AIR_LAND_HEIGHT || pPed->GetIsStanding() || pPed->m_pAttachToEntity)
            {
                if (m_pAnim && m_bIsFallingToDeath)
                {
                    m_pAnim->SetBlendDelta(-1000.0f);
                    m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                    m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = NULL;
                }

                pPed->m_nPedFlags.bIsInTheAir = false;
                return true;
            }
        }
    }
    else if (!m_bIsFallingToDeath && GetParent() && GetParent()->GetParent() && GetParent()->GetParent()->GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP)
    {
        // a stalled jump (against a wall, say) is pushed forward up to half the minimum jump speed, for at most a
        // second (m_iNumStuckFrames counts milliseconds here)
        float fFwdSpeed = DotProduct(pPed->m_vecMoveSpeed, pPed->m_pMat->GetForward());
        if (fFwdSpeed < IN_AIR_PUSH_FRAC * CTaskSimpleJump::ms_fMinJumpSpeed && m_iNumStuckFrames < IN_AIR_MAX_PUSH_TIME)
        {
            fFwdSpeed = (IN_AIR_PUSH_FRAC * CTaskSimpleJump::ms_fMinJumpSpeed - fFwdSpeed) * pPed->m_fMass;
            pPed->ApplyMoveForce(pPed->GetMatrix().GetForward() * fFwdSpeed);
            m_iNumStuckFrames += CTimer::GetTimeElapsedInMilliseconds();
        }
    }

    if (m_bIsJumping && !m_pClimbEnt && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD && pPed->IsPlayer() && CGame::currArea == AREA_MAIN_MAP &&
        pPed->m_vecMoveSpeed.z > -IN_AIR_CLIMB_MAX_FALL_SPEED && pPed->m_vecMoveSpeed.Magnitude2D() > IN_AIR_CLIMB_MIN_SPEED_2D)
    {
        CTaskComplexInAirAndLand* pParent = NULL;
        if (GetParent() && GetParent()->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND)
            pParent = (CTaskComplexInAirAndLand*)GetParent();

        if (pParent == NULL || !pParent->IsClimbDisabled())
        {
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, false);
            if (m_pClimbEnt)
                REGISTER_REFERENCE(m_pClimbEnt, &m_pClimbEnt);
            else if (m_fEdgeHeading < -CLIMB_NO_ROOM_HEADING_TEST && pParent)
                pParent->DisableClimb();
        }
    }
    return false;
}

void CTaskSimpleInAir::DeleteInAirAnimCB(CAnimBlendAssociation* pAnim, void* pData)
{
    if (pData && pAnim)
    {
        if (((CTaskSimpleInAir*)pData)->m_pAnim == pAnim)
            ((CTaskSimpleInAir*)pData)->m_pAnim = NULL;
    }
}

CTaskSimpleLand::CTaskSimpleLand(const AnimationId anim) : CTaskSimple(), m_pAnim(NULL), m_animID(anim), m_bIsFinished(false), m_bFirstTime(true)
{
    m_bDontPlayAnim = (anim == -1);
}

CTaskSimpleLand::~CTaskSimpleLand()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleLand::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }

        pPed->m_nPedFlags.bIsLanding = false;
        return true;
    }
    return false;
}

bool CTaskSimpleLand::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
    {
        pPed->m_nPedFlags.bIsLanding = false;

        if (!m_bDontPlayAnim)
        {
            AnimationId moveAnims[LAND_NUM_MOVE_ANIMS] = {ANIM_STD_WALK, ANIM_STD_RUN, ANIM_STD_RUNFAST};
            for (int32 i = 0; i < LAND_NUM_MOVE_ANIMS; i++)
            {
                m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, moveAnims[i]);
                if (m_pAnim)
                    m_pAnim->SetCurrentTime(0.0f);
            }

            m_pAnim = NULL;
        }
        return true;
    }

    if (m_pAnim == NULL && !m_bDontPlayAnim)
    {
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, m_animID, 100.0f);
        m_pAnim->SetFinishCallback(FinishAnimLandCB, this);
    }

    if (m_bFirstTime)
    {
        if (pPed->GetMatrix().GetUp().z != 1.0f || pPed->m_vecTurnSpeed.x != 0.0f || pPed->m_vecTurnSpeed.y != 0.0f || pPed->m_vecTurnSpeed.z != 0.0f)
        {
            pPed->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            pPed->SetHeading(pPed->GetCurrentHeading());
        }

        pPed->m_nPedFlags.bIsLanding = true;

        if (pPed->IsPlayer())
        {
            CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();
            if (pPed->GetMoveState() == PEDMOVE_SPRINT && pPad->GetSprint())
                m_pAnim->SetSpeed(LAND_SPRINT_ANIM_SPEED);

            if (m_animID != ANIM_STD_IDLE_TIRED)
                m_pAnim->SetSpeed(m_pAnim->GetSpeed() * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED));
        }

        m_bFirstTime = false;

        if (m_bDontPlayAnim)
            m_bIsFinished = true;
    }
    return false;
}

void CTaskSimpleLand::FinishAnimLandCB(CAnimBlendAssociation* pAnim, void* pData)
{
    if (pData)
    {
        ((CTaskSimpleLand*)pData)->m_bIsFinished = true;
        ((CTaskSimpleLand*)pData)->m_pAnim = NULL;
    }

    if (pAnim && (pAnim->GetAnimId() == ANIM_STD_JUMP_LAND || pAnim->GetAnimId() == ANIM_STD_IDLE_TIRED))
        pAnim->SetBlendDelta(-100.0f);
}

bool CTaskSimpleLand::RightFootLanded()
{
    const float landingTime = 0.1f;
    if (!m_pAnim)
        return false;

    return m_pAnim->GetCurrentTime() >= landingTime && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < landingTime;
}

bool CTaskSimpleLand::LeftFootLanded()
{
    const float landingTime = 0.2f;
    if (!m_pAnim)
        return false;

    return m_pAnim->GetCurrentTime() >= landingTime && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < landingTime;
}

CTaskComplexFallToDeath::CTaskComplexFallToDeath(const int iNudgeDir, const CVector& vNudgeVec, bool over_railing, bool tumble) :
    CTaskComplex(), m_KnockedBackAnimID((AnimationId)-1), m_DeathAnimID((AnimationId)-1), m_NudgeDir(iNudgeDir), m_NudgeVec(vNudgeVec), m_bReadyToDie(false), m_bDying(false),
    m_bLandedWithImpact(false), m_bFallingOverRailing(over_railing), m_bTumbleWhilstFalling(tumble)
{}

CTaskComplexFallToDeath::~CTaskComplexFallToDeath() {}

bool CTaskComplexFallToDeath::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_KnockedBackAnimID != -1)
        {
            CAnimBlendAssociation* pKnockedBackAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_KnockedBackAnimID);
            if (pKnockedBackAnim)
                pKnockedBackAnim->SetBlendDelta(-1000.0f);
        }

        if (m_DeathAnimID != -1)
        {
            CAnimBlendAssociation* pDeathAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_DeathAnimID);
            if (pDeathAnim)
                pDeathAnim->SetBlendDelta(-1000.0f);
        }
        return true;
    }
    return false;
}

CTask* CTaskComplexFallToDeath::CreateFirstSubTask(CPed* pPed)
{
    CVector linear_force = m_NudgeVec;

    linear_force.x *= ms_LateralForceMagnitude;
    linear_force.y *= ms_LateralForceMagnitude;
    linear_force.z = m_bFallingOverRailing ? ms_OverRailingVerticalForce : ms_NoRailingVerticalForce;

    pPed->SetIsStanding(false);
    pPed->ApplyMoveForce(linear_force);

    // the direction CalcFall chose for the fall (0 forward, 1 left, 2 back, 3 right, relative to the ped); the
    // high-impact anim is the one for a hit from the opposite side
    switch (m_NudgeDir)
    {
        case 0:
            m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 1:
            m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_RIGHT;
            break;
        case 2:
            m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case 3:
            m_KnockedBackAnimID = ANIM_STD_HIGHIMPACT_LEFT;
            break;
    }

    // original bug: this tests the anim ID against the nudge directions' range (0..3), but the switch sets it to an
    // ANIM_STD_HIGHIMPACT_* ID (24..27) or leaves it -1, so the knocked-back anim is never blended
    if (m_KnockedBackAnimID >= 0 && m_KnockedBackAnimID < 4)
    {
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, m_KnockedBackAnimID, 1000.0f);
    }

    return new CTaskSimpleInAir(false, true, false);
}

CTask* CTaskComplexFallToDeath::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_IN_AIR:
            if (ABS(pPed->m_vecMoveSpeed.z) < FALL_TO_DEATH_IMPACT_SPEED)
            {
                pNextSubTask = new CTaskSimpleLand((AnimationId)-1);
                m_bLandedWithImpact = false;
            }
            else
            {
                pNextSubTask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_FRONT);
                m_bLandedWithImpact = true;
            }
            break;
        case CTaskTypes::TASK_SIMPLE_LAND:
            if (m_bReadyToDie || ABS(pPed->m_vecMoveSpeed.z) < FALL_TO_DEATH_STOPPED_SPEED ||
                (pPed->m_pEntityStandingOn && pPed->m_pEntityStandingOn->GetType() != ENTITY_TYPE_BUILDING))
            {
                if (!m_bLandedWithImpact)
                {
                    if (m_KnockedBackAnimID != -1)
                    {
                        CAnimBlendAssociation* pKnockedBackAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_KnockedBackAnimID);
                        if (pKnockedBackAnim)
                            pKnockedBackAnim->SetBlendDelta(-1000.0f);
                    }
                    m_DeathAnimID = ANIM_STD_HIGHIMPACT_FRONT;
                    CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, m_DeathAnimID, 8.0f);
                }
                pPed->GetPedIntelligence()->ClearTasks(false, true);
                pNextSubTask = new CTaskSimpleDead(CTimer::GetTimeInMilliseconds(), false);
            }
            else
            {
                m_bReadyToDie = true;
                pNextSubTask = new CTaskSimpleInAir(false, true, false);
            }
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexFallToDeath::ControlSubTask(CPed* pPed)
{
    CTask* pNewSubtask = m_pSubTask;

    if (pPed->m_nPhysicalFlags.bIsInWater && !m_bDying)
    {
        m_bDying = true;
        pPed->m_nPedFlags.bIsDrowning = true;
        pNewSubtask = new CTaskComplexDie(WEAPONTYPE_DROWNING, ANIM_STD_PED, ANIM_STD_DROWN, 4.0f, 1.0f, false, false, 0, false);
    }
    else if (m_bReadyToDie && !m_bDying && m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_DEAD && ABS(pPed->m_vecMoveSpeed.z) < FALL_TO_DEATH_STOPPED_SPEED)
    {
        m_bDying = true;
        m_bLandedWithImpact = true;

        if (m_KnockedBackAnimID != -1)
        {
            CAnimBlendAssociation* pKnockedBackAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_KnockedBackAnimID);
            if (pKnockedBackAnim)
                pKnockedBackAnim->SetBlendDelta(-1000.0f);
        }

        if (m_DeathAnimID != -1)
        {
            CAnimBlendAssociation* pDeathAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_DeathAnimID);
            if (pDeathAnim)
                pDeathAnim->SetBlendDelta(-1000.0f);
        }

        pNewSubtask = new CTaskSimpleLand(ANIM_STD_HIGHIMPACT_FRONT);
    }
    return pNewSubtask;
}

bool CTaskComplexFallToDeath::CalcFall(CPed* pPed, int& iFallDir, bool& bOverRailing)
{
    if (pPed->m_nPedFlags.bInVehicle || pPed->m_nPhysicalFlags.bIsInWater)
        return false;

    CMatrix& mat = pPed->GetMatrix();
    CVector vFallNudgeVec;

    int iNumChecks = 2;
    int iFallDirections[4] = {0, 1, 2, 3};
    int iNumShuffles = 8;
    for (int r = 0; r < iNumShuffles; r++)
    {
        int i1 = CGeneral::GetRandomNumber() & 3;
        int i2 = CGeneral::GetRandomNumber() & 3;
        int tmp = iFallDirections[i1];
        iFallDirections[i1] = iFallDirections[i2];
        iFallDirections[i2] = tmp;
    }

    for (int i = 0; i < iNumChecks; i++)
    {
        iFallDir = iFallDirections[i];

        switch (iFallDir)
        {
            case 0:
                vFallNudgeVec = mat.GetForward();
                break;
            case 1:
                vFallNudgeVec = mat.GetRight() * -1.0f;
                break;
            case 2:
                vFallNudgeVec = mat.GetForward() * -1.0f;
                break;
            case 3:
                vFallNudgeVec = mat.GetRight();
                break;
        }

        CColPoint cp;
        CVector testpt0 = pPed->GetPosition() + CVector(0.0f, 0.0f, ms_PedChestHeightOffset) + vFallNudgeVec * ms_NearEdgeDist;
        bool bNearEdge = CWorld::GetIsLineOfSightClear(testpt0, CVector(testpt0.x, testpt0.y, testpt0.z - ms_FallVerticalDistance), true, true, false, true, false, false, false);

        if (bNearEdge)
        {
            CVector testpt1 = testpt0 + vFallNudgeVec * FALL_TO_DEATH_PAST_EDGE_DIST;
            CVector testpt2 = pPed->GetPosition() + CVector(0.0f, 0.0f, ms_PedChestHeightOffset);
            bool bClearAtChestHeight = CWorld::GetIsLineOfSightClear(testpt1, testpt2, true, true, false, true, false, false, false);
            if (bClearAtChestHeight)
            {
                CVector testpt3 = pPed->GetPosition() - CVector(0.0f, 0.0f, ms_PedShinHeightOffset);
                CVector testpt4 = pPed->GetPosition() - CVector(0.0f, 0.0f, ms_PedShinHeightOffset) + vFallNudgeVec * ms_NearEdgeDist;
                testpt4 += vFallNudgeVec * FALL_TO_DEATH_PAST_EDGE_DIST;
                bool bClearAtShinHeight = CWorld::GetIsLineOfSightClear(testpt3, testpt4, true, true, false, true, false, false, false);
                if (bClearAtShinHeight)
                    bOverRailing = false;
                else
                    bOverRailing = true;
                return true;
            }
        }
    }
    return false;
}

CTaskSimpleJump::CTaskSimpleJump(const bool bForceEdgeSearch) :
    CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL), m_pClimbEnt(NULL), m_bHasHitHead(false), m_bFacingWall(false), m_bHasPedJumped(false), m_bForceEdgeSearch(bForceEdgeSearch),
    m_bUsePlayerLaunchForce(false)
{}

CTaskSimpleJump::~CTaskSimpleJump()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);
}

bool CTaskSimpleJump::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }

    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    return false;
}

bool CTaskSimpleJump::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
    {
        if ((pPed->IsPlayer() || m_bForceEdgeSearch) && CGame::currArea == AREA_MAIN_MAP)
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);

        if (!m_pClimbEnt)
            HasPedHitHead(pPed);

        if (!m_bHasHitHead)
        {
            Launch(pPed);
        }
        return true;
    }

    if (!m_pAnim)
    {
        if (StartLaunchAnim(pPed))
            m_bHasPedJumped = true;
        else
        {
            m_bHasPedJumped = false;
            return true;
        }
    }
    return m_bIsFinished;
}

bool CTaskSimpleJump::HasPedHitHead(CPed* pPed)
{
    if (pPed->GetIsStuck() || pPed->GetPedIntelligence()->GetCurrentEventType() == CEventTypes::EVENT_STUCK_IN_AIR)
        return false;

    CColModel& colModel = CModelInfo::GetColModel(pPed->m_nModelIndex);
    CCollisionData* pColData = colModel.GetCollisionData();

    CVector vecTemp = pPed->GetPosition() + JUMP_WALL_TEST_FWD_OFFSET * pPed->GetMatrix().GetForward();
    vecTemp.z += pColData->m_pSphereArray[PED_COL_SPHERE_HEAD].m_vecCentre.z + JUMP_WALL_TEST_HEIGHT_OFFSET;
    m_bFacingWall = CWorld::TestSphereAgainstWorld(vecTemp, JUMP_WALL_TEST_RADIUS, NULL, true, true, false, true, false, false) != NULL;

    vecTemp = pPed->GetPosition();
    CVector vecTestPos(0.0f, 0.0f, JUMP_HEAD_TEST_HEIGHT);
    vecTestPos = pPed->GetMatrix() * vecTestPos;
    pPed->SetPosition(vecTestPos);

    // test 0.75 higher with the ped's spheres shrunk (0.35 is their radius again afterwards)
    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        pColData->m_pSphereArray[i].m_fRadius = JUMP_HEAD_TEST_SPHERE_RADIUS;

    if (pPed->TestCollision(false))
        m_bHasHitHead = true;

    pPed->SetPosition(vecTemp);

    for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        pColData->m_pSphereArray[i].m_fRadius = JUMP_PED_SPHERE_RADIUS;

    return m_bHasHitHead;
}

bool CTaskSimpleJump::StartLaunchAnim(CPed* pPed)
{
    m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
    if (m_pAnim)
        return false;

    m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_JUMP_LAUNCH_R);
    if (m_pAnim)
        return false;

    if (g_surfaceInfos.IsSteepSlope(pPed->m_LastMaterialToHaveBeenStandingOn))
    {
        if (DotProduct(pPed->GetMatrix().GetForward(), pPed->m_vecGroundNormal) < 0.0f)
        {
            pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
            return false;
        }
    }

    CAnimBlendAssociation* pMoveAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUNFAST);
    if (!pMoveAnim || pMoveAnim->GetBlendAmount() < JUMP_MOVE_ANIM_MIN_BLEND)
        pMoveAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUN);
    if (!pMoveAnim || pMoveAnim->GetBlendAmount() < JUMP_MOVE_ANIM_MIN_BLEND)
        pMoveAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WALK);

    float fAnimTime = 0.0f;
    if (pMoveAnim && pMoveAnim->GetBlendAmount() > JUMP_MOVE_ANIM_MIN_BLEND)
    {
        fAnimTime = pMoveAnim->GetCurrentTime() / pMoveAnim->GetTotalTime();
        fAnimTime += JUMP_LAUNCH_PHASE_OFFSET;
        if (fAnimTime > 1.0f)
            fAnimTime -= 1.0f;
    }

    if (fAnimTime < 0.5)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_LAUNCH, 8.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_LAUNCH_R, 8.0f);

    if (pPed->GetPlayerData())
        m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED));

    m_pAnim->SetFinishCallback(FinishAnimLaunchCB, this);

    pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
    return true;
}

void CTaskSimpleJump::Launch(CPed* pPed)
{
    CAnimBlendAssociation* pRunAnim;
    float fMinJumpSpeed = ms_fMinJumpSpeed;
    if ((pRunAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUNFAST)))
        fMinJumpSpeed = ms_fRunJumpSpeed + (ms_fSprintJumpSpeed - ms_fRunJumpSpeed) * pRunAnim->GetBlendAmount();
    else if ((pRunAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_RUN)))
        fMinJumpSpeed = ms_fMinJumpSpeed + (ms_fRunJumpSpeed - ms_fMinJumpSpeed) * pRunAnim->GetBlendAmount();

    float fJumpUpForce = ms_fPedJumpForce;
    if (pPed->IsPlayer() || m_bUsePlayerLaunchForce)
        fJumpUpForce = ms_fPlayerPedJumpForce;

    if (pPed->GetPlayerData())
    {
        fMinJumpSpeed *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED);
        fJumpUpForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_JUMP_SPEED);
    }

    pPed->ApplyMoveForce(0.0f, 0.0f, fJumpUpForce);

    if (m_bFacingWall)
    {
        pPed->m_vecMoveSpeed.x = 0.0f;
        pPed->m_vecMoveSpeed.y = 0.0f;
    }
    else if ((pPed->m_vecMoveSpeed.x * pPed->m_vecMoveSpeed.x + pPed->m_vecMoveSpeed.y * pPed->m_vecMoveSpeed.y < fMinJumpSpeed * fMinJumpSpeed || pPed->m_pGroundPhysical) &&
             !m_pClimbEnt)
    {
        if (pPed->m_pGroundPhysical)
        {
            pPed->m_vecMoveSpeed.x = -fMinJumpSpeed * CMaths::Sin(pPed->m_fCurrentHeading) + pPed->m_pGroundPhysical->m_vecMoveSpeed.x;
            pPed->m_vecMoveSpeed.y = fMinJumpSpeed * CMaths::Cos(pPed->m_fCurrentHeading) + pPed->m_pGroundPhysical->m_vecMoveSpeed.y;
        }
        else
        {
            pPed->m_vecMoveSpeed.x = -fMinJumpSpeed * CMaths::Sin(pPed->m_fCurrentHeading);
            pPed->m_vecMoveSpeed.y = fMinJumpSpeed * CMaths::Cos(pPed->m_fCurrentHeading);
        }
    }

    pPed->SetIsStanding(false);
    pPed->m_nPedFlags.bIsInTheAir = true;

    if (!m_pClimbEnt)
    {
        if (m_bFacingWall)
        {
            CAnimBlendAssociation* pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
            pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
        else
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_JUMP_GLIDE, 8.0f);
    }

    if (pPed->m_nPedFlags.bDoBloodyFootprints)
    {
        CVector vec(0.0f, 0.0f, 0.0f);
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        int32 bone = pHierarchy->getIndex(pPed->m_aPedFrames[PED_FOOTL]->boneTag);
        rw::Matrix* pMatrix = &pHierarchy->matrices[bone];
        rw::V3d::transformPoints(&vec, &vec, 1, pMatrix);

        const CVector vecFwd = pPed->GetMatrix().GetForward();
        const CVector vecRgt = pPed->GetMatrix().GetRight();
        vec.z += -0.1f;
        vec += 0.2f * vecFwd;
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f, vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 255, 0, 0, 4.0f, 3000,
                                     1.0f);

        vec = CVector(0.0f, 0.0f, 0.0f);
        pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        bone = pHierarchy->getIndex(pPed->m_aPedFrames[PED_FOOTR]->boneTag);
        pMatrix = &pHierarchy->matrices[bone];
        rw::V3d::transformPoints(&vec, &vec, 1, pMatrix);

        vec.z += -0.1f;
        vec += 0.2f * vecFwd;
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vec, vecFwd.x * 0.26f, vecFwd.y * 0.26f, vecRgt.x * 0.14f, vecRgt.y * 0.14f, 255, 255, 0, 0, 4.0f, 3000,
                                     1.0f);

        // m_nTimeOfDeath counts the bloody footprints left (as in CPed's own footprints): 20 a step, 40 for both feet
        if (pPed->m_nTimeOfDeath > 40)
            pPed->m_nTimeOfDeath -= 40;
        else
        {
            pPed->m_nTimeOfDeath = 0;
            pPed->m_nPedFlags.bDoBloodyFootprints = false;
        }
    }
}

void CTaskSimpleJump::FinishAnimLaunchCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleJump* p = (CTaskSimpleJump*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskComplexJump::CTaskComplexJump(int32 nForceClimb) : CTaskComplex(), m_nForceClimb(nForceClimb), m_bUsePlayerLaunchForce(false) {}

CTaskComplexJump::~CTaskComplexJump() {}

bool CTaskComplexJump::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent)
    {
        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
        {
            CEventDamage* pEventDamage = (CEventDamage*)pEvent;
            if (pEventDamage->GetWeaponUsed() == WEAPONTYPE_FALL && pEventDamage->HasKilledPed())
            {
                pPed->m_nPedFlags.bIsInTheAir = false;
                pPed->m_nPedFlags.bIsLanding = false;
                return true;
            }
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_DEATH)
        {
            pPed->m_nPedFlags.bIsInTheAir = false;
            pPed->m_nPedFlags.bIsLanding = false;
            return true;
        }
    }

    bool bResult = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (bResult == true)
    {
        pPed->m_nPedFlags.bIsInTheAir = false;
        pPed->m_nPedFlags.bIsLanding = false;
    }
    return bResult;
}

CTask* CTaskComplexJump::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_JUMP:
        {
            CTaskSimpleJump* pTaskSimpleJump = (CTaskSimpleJump*)m_pSubTask;
            if (!pTaskSimpleJump->HasPedJumped())
            {
                pPed->m_nPedFlags.bIsLanding = false;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            }
            else if (pTaskSimpleJump->HasPedHitHead())
            {
                pPed->m_nPedFlags.bIsLanding = true;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_HIT_HEAD, pPed);
            }
            else if (pTaskSimpleJump->HasPedFoundEdge() && m_nForceClimb != CLIMB_DISABLE)
            {
                pPed->m_nPedFlags.bIsInTheAir = true;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_CLIMB, pPed);
            }
            else
            {
                pPed->m_nPedFlags.bIsInTheAir = true;
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND, pPed);
            }
            break;
        }
        case CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND:
        case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
            pPed->m_nPedFlags.bIsLanding = false;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_CLIMB:
            if (pPed->m_nPedFlags.bIsInTheAir)
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexJump::CreateFirstSubTask(CPed* pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_JUMP, pPed);
}

CTask* CTaskComplexJump::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexJump::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_JUMP:
        {
            CTaskSimpleJump* pTaskJump = new CTaskSimpleJump(m_nForceClimb == CLIMB_FORCE);
            if (m_bUsePlayerLaunchForce)
                pTaskJump->SetUsePlayerLaunchForce(true);
            pSubTask = pTaskJump;
            break;
        }
        case CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND:
        {
            pSubTask = new CTaskComplexInAirAndLand(true, false);
            if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB && ((CTaskSimpleClimb*)m_pSubTask)->WasInvalidClimb())
                ((CTaskComplexInAirAndLand*)pSubTask)->DisableClimb();
            break;
        }
        case CTaskTypes::TASK_SIMPLE_HIT_HEAD:
            pSubTask = new CTaskSimpleHitHead();
            break;
        case CTaskTypes::TASK_SIMPLE_CLIMB:
            if (m_pSubTask && m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_JUMP)
            {
                CTaskSimpleJump* pTaskJump = (CTaskSimpleJump*)m_pSubTask;
                uint8 nHeight = CLIMB_GRAB;
                if (pTaskJump->m_vecEdge.z - pPed->GetPosition().z < CTaskSimpleClimb::ms_fMinForStretchGrab)
                    nHeight = CLIMB_PULLUP;
                bool bForceClimb = m_nForceClimb == CLIMB_FORCE;
                pSubTask = new CTaskSimpleClimb(pTaskJump->HasPedFoundEdge(), pTaskJump->m_vecEdge, pTaskJump->m_fEdgeHeading, pTaskJump->m_nEdgeSurfaceType, nHeight, bForceClimb);
            }
            else
                pSubTask = new CTaskComplexInAirAndLand(true, false);
            break;
        case CTaskTypes::TASK_FINISHED:
            pPed->m_nPedFlags.bIsInTheAir = false;
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTaskSimpleClimb::CTaskSimpleClimb(CEntity* pClimbEnt, const CVector& vecTarget, float fHeading, uint8 nSurfaceType, int8 nHeight, const bool bForceClimb) :
    CTaskSimple(), m_pClimbEnt(pClimbEnt), m_bIsFinished(false), m_bChangeAnimation(false), m_bChangePosition(false), m_bInvalidClimb(false), m_pAnim(NULL)
{
    if (m_pClimbEnt)
        REGISTER_REFERENCE(m_pClimbEnt, &m_pClimbEnt);

    m_vecHandholdPos = vecTarget;
    m_fHandholdHeading = fHeading;
    m_nSurfaceType = nSurfaceType;

    m_nHeightForAnim = nHeight;

    m_bForceClimb = bForceClimb;

    m_nHeightForPos = CLIMB_NOT_READY;
    m_nFallAfterVault = -1;
    m_nGetToPosCounter = 0;
}

CTaskSimpleClimb::~CTaskSimpleClimb()
{
    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
}

void CTaskSimpleClimb::Shutdown()
{
    ms_ClimbColModel.RemoveCollisionVolumes();
    ms_StandupColModel.RemoveCollisionVolumes();
    ms_VaultColModel.RemoveCollisionVolumes();
    ms_FindEdgeColModel.RemoveCollisionVolumes();
}

bool CTaskSimpleClimb::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_SCRIPT_COMMAND_SP && pPed->m_nHealth > 0.0f)
        return false;

    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    pPed->SetMoveSpeed(0.0f, 0.0f, -CLIMB_ABORT_FALL_SPEED);
    m_bIsFinished = true;
    return true;
}

void CTaskSimpleClimb::StartSpeech(CPed* pPed) const
{
    if (pPed->IsPlayer())
    {
        switch (m_nHeightForAnim)
        {
            case CLIMB_PULLUP:
                pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_STRAIN, 0, 1.0f, false, false, false);
                break;
            case CLIMB_STANDUP:
                pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_STRAIN_EXHALE, 0, 1.0f, false, false, false);
                break;
        }
    }
}

// climbs on the jump button alone and lets go on the exit button
bool CTaskSimpleClimb::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
    {
        if (pPed->m_pNOCollisionVehicle == m_pClimbEnt)
            pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }
    else if (m_pClimbEnt == NULL || (m_pClimbEnt->GetIsTypeObject() && !m_pClimbEnt->GetIsStatic() && !((CPhysical*)m_pClimbEnt)->m_nPhysicalFlags.bInfiniteMass) ||
             (m_pClimbEnt->GetIsTypeVehicle() && ((CVehicle*)m_pClimbEnt)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
              ((CPhysical*)m_pClimbEnt)->m_vecMoveSpeed.Magnitude() > CLIMB_TRAIN_MAX_SPEED))
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return true;
    }
    else if (m_pClimbEnt && m_pClimbEnt->GetIsTypeVehicle())
    {
        pPed->m_pNOCollisionVehicle = m_pClimbEnt;
    }

    if (m_pAnim == NULL || m_bChangeAnimation)
    {
        StartAnim(pPed);
        StartSpeech(pPed);
    }

    float fTempHoldHeading = m_fHandholdHeading;
    CVector vecTempHoldPos = m_vecHandholdPos;
    if (m_pClimbEnt->GetIsPhysical())
    {
        vecTempHoldPos = m_pClimbEnt->GetMatrix() * vecTempHoldPos;
        fTempHoldHeading += m_pClimbEnt->GetHeading();
    }

    bool bDoThePositionChange = false;
    if (m_bChangePosition && m_pAnim && m_pAnim->GetBlendAmount() == 1.0f)
    {
        bDoThePositionChange = true;
        m_bChangePosition = false;
        m_nHeightForPos = m_nHeightForAnim;
    }

    if (m_nHeightForPos > CLIMB_NOT_READY)
    {
        CVector vecDiff;
        switch (m_nHeightForPos)
        {
            // lookup tables: hanging while grabbing and pulling up, at the edge while standing up or vaulting, the
            // stand-up and vault offsets once finished
            case CLIMB_GRAB:
            case CLIMB_PULLUP:
                vecDiff.x = ms_fHangingOffsetHorz;
                vecDiff.z = ms_fHangingOffsetVert;
                break;
            case CLIMB_STANDUP:
            case CLIMB_VAULT:
                vecDiff.x = ms_fAtEdgeOffsetHorz;
                vecDiff.z = ms_fAtEdgeOffsetVert;
                break;
            case CLIMB_FINISHED:
                vecDiff.x = ms_fStandUpOffsetHorz;
                vecDiff.z = ms_fStandUpOffsetVert;
                break;
            case CLIMB_FINISHED_V:
                vecDiff.x = ms_fVaultOffsetHorz;
                vecDiff.z = ms_fVaultOffsetVert;
                break;
        }

        CVector vecTargetPos = vecTempHoldPos;
        vecTargetPos.x -= CMaths::Sin(fTempHoldHeading) * vecDiff.x;
        vecTargetPos.y += CMaths::Cos(fTempHoldHeading) * vecDiff.x;
        vecTargetPos.z += vecDiff.z;

        vecDiff = vecTargetPos - pPed->GetPosition();
        float fDiff = vecDiff.MagnitudeSqr();

        CVector vecSpeedOfHandHold(0.0f, 0.0f, 0.0f);
        if (!m_pClimbEnt->GetIsStatic() && m_pClimbEnt->GetIsPhysical())
            vecSpeedOfHandHold = ((CPhysical*)m_pClimbEnt)->GetSpeed(vecTargetPos - m_pClimbEnt->GetPosition());

        if (bDoThePositionChange)
        {
            pPed->SetPosition(vecTargetPos);
            pPed->m_vecMoveSpeed = vecSpeedOfHandHold;
        }
        else if (fDiff < CLIMB_TARGET_NEAR_DIST_SQR)
        {
            pPed->SetIsStanding(false);
            pPed->m_vecMoveSpeed = vecDiff / CTimer::GetTimeStep();
            // no faster than the snap can be at 30 fps, where a high fps one reads as a lethal fall
            float fSnapSpeed = pPed->m_vecMoveSpeed.Magnitude();
            float fMaxSnapSpeed = CMaths::Sqrt(CLIMB_TARGET_NEAR_DIST_SQR) / TIMER_STEP_AT_30FPS;
            if (fSnapSpeed > fMaxSnapSpeed)
                pPed->m_vecMoveSpeed *= fMaxSnapSpeed / fSnapSpeed;
            pPed->m_vecMoveSpeed += vecSpeedOfHandHold;

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nHeightForAnim == CLIMB_STANDUP)
            {
                if (TestForVault(pPed, vecTempHoldPos, fTempHoldHeading))
                {
                    m_nHeightForAnim = CLIMB_VAULT;
                    m_bChangeAnimation = true;
                }
                else
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            }
        }
        else
        {
            pPed->SetIsStanding(false);
            // the share of the gap closed a 30 fps frame, compounded over this frame, as at 30 fps
            pPed->m_vecMoveSpeed = (1.0f - CMaths::Pow(1.0f - CLIMB_TARGET_APPROACH_FRAC, CTimer::GetTimeStepRatio30())) * vecDiff / CTimer::GetTimeStep();
            if ((fDiff = pPed->m_vecMoveSpeed.Magnitude()) > CLIMB_TARGET_MAX_SPEED)
                pPed->m_vecMoveSpeed *= (CLIMB_TARGET_MAX_SPEED / fDiff);
            pPed->m_vecMoveSpeed += vecSpeedOfHandHold;

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) || m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE)
            {
                m_nGetToPosCounter += CTimer::GetTimeElapsedInMilliseconds();
                if (m_nGetToPosCounter > CLIMB_GET_TO_POS_TIMEOUT || (m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE && m_nGetToPosCounter > CLIMB_IDLE_GET_TO_POS_TIMEOUT))
                {
                    m_bInvalidClimb = true;
                    MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
                    pPed->ApplyMoveForce(-CLIMB_INVALID_PUSH_FORCE * pPed->m_fMass * pPed->GetMatrix().GetForward());
                }
            }
        }
    }

    if (bDoThePositionChange && (m_nHeightForPos == CLIMB_FINISHED || m_nHeightForPos == CLIMB_FINISHED_V))
    {
        m_bIsFinished = true;
        pPed->m_nPedFlags.bIsInTheAir = false;
        pPed->m_nPedFlags.bIsLanding = false;

        static const float CLIMB_VAULT_FALL_SPEED_Y = 0.02f;
        static const float CLIMB_VAULT_FALL_SPEED_Z = -0.05f;
        if (m_nHeightForPos == CLIMB_FINISHED_V)
        {
            pPed->m_vecMoveSpeed = CLIMB_VAULT_FALL_SPEED_Y * pPed->GetMatrix().GetForward() + CVector(0.0f, 0.0f, CLIMB_VAULT_FALL_SPEED_Z);
            pPed->SetIsStanding(false);
            pPed->SetWasStanding(true);
        }
        else
        {
            pPed->SetMoveSpeed(CLIMB_STANDUP_FWD_SPEED * pPed->GetMatrix().GetForward() + CVector(0.0f, 0.0f, -CLIMB_STANDUP_FALL_SPEED));
            pPed->SetIsStanding(true);
            pPed->SetWasStanding(true);
        }

        if (m_pAnim)
            m_pAnim->SetBlendDelta(-8.0f);

        if (pPed->m_pNOCollisionVehicle == m_pClimbEnt)
            pPed->m_pNOCollisionVehicle = NULL;
        return true;
    }

    CPad* pPad = NULL;
    if (pPed->IsPlayer())
        pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();

    if (m_pAnim && m_pAnim->GetBlendAmount() == 1.0f)
    {
        switch (m_pAnim->GetAnimId())
        {
            case ANIM_STD_CLIMB_PULLUP:
            case ANIM_STD_CLIMB_STANDUP:
                if (m_pAnim->GetCurrentTime() == m_pAnim->GetTotalTime())
                {
                    m_nHeightForAnim++;
                    m_bChangeAnimation = true;
                }
                break;
            case ANIM_STD_CLIMB_VAULTOVER:
                if (m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= m_pAnim->GetTotalTime())
                {
                    m_nHeightForAnim++;
                    m_bChangeAnimation = true;
                }
                break;
            case ANIM_STD_CLIMB_IDLE:
                if (m_bForceClimb || !pPad || pPad->GetJump())
                {
                    m_nHeightForAnim++;
                    m_bChangeAnimation = true;
                }
                break;
            case ANIM_STD_CLIMB_GRAB:
                if (m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= m_pAnim->GetTotalTime())
                {
                    if (m_bForceClimb || (pPad && pPad->GetJump()))
                    {
                        m_nHeightForAnim++;
                        m_bChangeAnimation = true;
                        StartAnim(pPed);
                    }
                    else
                        StartAnim(pPed);
                }
                break;
            default:
                if (m_pAnim->GetCurrentTime() == m_pAnim->GetTotalTime() && ((pPad && pPad->JumpJustDown()) || m_bForceClimb))
                {
                    m_nHeightForAnim++;
                    m_bChangeAnimation = true;
                }
                break;
        }
    }

    if (pPad && pPad->GetExitVehicle())
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    else if ((m_nHeightForPos == CLIMB_STANDUP || m_nHeightForPos == CLIMB_VAULT) && m_pAnim && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        if (!TestForStandUp(pPed, vecTempHoldPos, fTempHoldHeading))
            MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    }
    else if (m_nHeightForAnim == CLIMB_STANDUP && m_nHeightForPos < CLIMB_STANDUP)
    {
        if (TestForVault(pPed, vecTempHoldPos, fTempHoldHeading))
            m_nHeightForAnim = CLIMB_VAULT;
    }

    pPed->m_fDesiredHeading = fTempHoldHeading;
    pPed->m_fCurrentHeading = fTempHoldHeading;
    pPed->SetOrientation(0.0f, 0.0f, fTempHoldHeading);
    return false;
}

void CTaskSimpleClimb::StartAnim(CPed* pPed)
{
    switch (m_nHeightForAnim)
    {
        case CLIMB_GRAB:
            if (m_pAnim)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_IDLE, 4.0f);
            }
            else
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
            m_nHeightForPos = CLIMB_GRAB;
            m_bChangePosition = false;
            m_bChangeAnimation = false;
            break;
        case CLIMB_PULLUP:
            // pulling up straight from the jump (no grab first): start standing up at once
            if (m_nHeightForPos == CLIMB_NOT_READY)
            {
                m_nHeightForAnim = CLIMB_STANDUP;
                m_nHeightForPos = CLIMB_STANDUP;
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_STANDUP, 4.0f);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            }
            else
            {
                if (m_pAnim)
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_PULLUP, 1000.0f);
                m_nHeightForPos = CLIMB_PULLUP;
            }
            m_bChangePosition = false;
            m_bChangeAnimation = false;
            break;
        case CLIMB_STANDUP:
            if (m_pAnim)
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_STANDUP, 1000.0f);
            m_bChangeAnimation = false;
            m_bChangePosition = true;
            break;
        case CLIMB_VAULT:
        {
            if (m_pAnim)
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_STANDUP)
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_VAULTOVER, 16.0f);
            else
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_VAULTOVER, 1000.0f);
            m_bChangeAnimation = false;
            m_bChangePosition = true;
            break;
        }
        case CLIMB_FINISHED:
        case CLIMB_FINISHED_V:
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
            pPed->SetMoveState(PEDMOVE_STILL);
            pPed->SetMoveAnim();
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

            if (m_pAnim)
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

            if (m_nHeightForAnim == CLIMB_FINISHED_V)
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_VAULTFINISH, 1000.0f);
            else
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_STANDFINISH, 1000.0f);
            m_bChangeAnimation = false;
            m_bChangePosition = true;
            break;
    }

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(DeleteAnimClimbCB, this);

        if (pPed->GetPlayerData() && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
        {
            if (m_pAnim->GetAnimId() == ANIM_STD_CLIMB_PULLUP || m_pAnim->GetAnimId() == ANIM_STD_CLIMB_STANDUP || m_pAnim->GetAnimId() == ANIM_STD_CLIMB_VAULTOVER)
                m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CLIMB_SPEED));
        }
    }
}

void CTaskSimpleClimb::DeleteAnimClimbCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleClimb* pTask = (CTaskSimpleClimb*)pData;
    pTask->m_pAnim = NULL;
}

void CTaskSimpleClimb::GetCameraTargetPos(CPed* pPed, CVector& vecTarget)
{
    vecTarget = pPed->GetPosition();

    if (m_pAnim)
    {
        float fAnimProgress = m_pAnim->GetCurrentTime() / m_pAnim->GetTotalTime();
        CVector vecDiff;

        switch (m_pAnim->GetAnimId())
        {
            case ANIM_STD_CLIMB_PULLUP:
                vecDiff.x = fAnimProgress * ms_fAtEdgeOffsetHorz;
                vecDiff.z = fAnimProgress * ms_fAtEdgeOffsetVert;

                vecDiff.x += (1.0f - fAnimProgress) * ms_fHangingOffsetHorz;
                vecDiff.z += (1.0f - fAnimProgress) * ms_fHangingOffsetVert;
                break;
            case ANIM_STD_CLIMB_STANDUP:
                vecDiff.x = fAnimProgress * ms_fStandUpOffsetHorz;
                vecDiff.z = fAnimProgress * ms_fStandUpOffsetVert;

                vecDiff.x += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetHorz;
                vecDiff.z += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetVert;
                break;
            case ANIM_STD_CLIMB_VAULTOVER:
                vecDiff.x = fAnimProgress * ms_fVaultOffsetHorz;
                vecDiff.z = fAnimProgress * ms_fVaultOffsetVert;

                vecDiff.x += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetHorz;
                vecDiff.z += (1.0f - fAnimProgress) * ms_fAtEdgeOffsetVert;
                break;
            case ANIM_STD_CLIMB_STANDFINISH:
                vecDiff.x = ms_fStandUpOffsetHorz;
                vecDiff.z = ms_fStandUpOffsetVert;
                break;
            case ANIM_STD_FALL_GLIDE:
            case ANIM_STD_CLIMB_VAULTFINISH:
                vecDiff.x = ms_fVaultOffsetHorz;
                vecDiff.z = ms_fVaultOffsetVert;
                break;
            default:
                return;
        }

        float fTempHoldHeading = m_fHandholdHeading;
        CVector vecTempHoldPos = m_vecHandholdPos;
        if (m_pClimbEnt->GetIsPhysical())
        {
            vecTempHoldPos = m_pClimbEnt->GetMatrix() * vecTempHoldPos;
            fTempHoldHeading += m_pClimbEnt->GetHeading();
        }

        vecTarget = vecTempHoldPos;
        vecTarget.x -= vecDiff.x * CMaths::Sin(fTempHoldHeading);
        vecTarget.y += vecDiff.x * CMaths::Cos(fTempHoldHeading);
        vecTarget.z += vecDiff.z;
    }
}

void CTaskSimpleClimb::GetCameraStickModifier(CPed* pPed, float& fAlpha, float& fBeta, float& fStickAlpha, float& fStickBeta)
{
    if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_VAULTOVER)
    {
        if (m_nFallAfterVault < 0)
        {
            float fTempHoldHeading = m_fHandholdHeading;
            CVector vecTargetPos = m_vecHandholdPos;
            if (m_pClimbEnt->GetIsPhysical())
            {
                vecTargetPos = m_pClimbEnt->GetMatrix() * vecTargetPos;
                fTempHoldHeading += m_pClimbEnt->GetHeading();
            }

            vecTargetPos.x -= CMaths::Sin(fTempHoldHeading) * ms_fVaultOffsetHorz;
            vecTargetPos.y += CMaths::Cos(fTempHoldHeading) * ms_fVaultOffsetHorz;
            vecTargetPos.z += ms_fVaultOffsetVert;

            CColPoint colPointStand;
            CEntity* pStandEnt = NULL;
            if (CWorld::ProcessVerticalLine(vecTargetPos, vecTargetPos.z - CLIMB_VAULT_FALL_TEST_DEPTH, colPointStand, pStandEnt, true, true, false, true, false, false, NULL))
                m_nFallAfterVault = CMaths::Max(0.0f, vecTargetPos.z - colPointStand.GetPosition().z - 1.0f) * CLIMB_VAULT_FALL_SCALE;
            else
                m_nFallAfterVault = CLIMB_VAULT_FALL_NO_GROUND;
        }

        float fAlphaTarget = CLIMB_VAULT_STAND_DESIRED_ALPHA;
        if (m_nFallAfterVault > CLIMB_VAULT_FALL_DROP_MIN)
            fAlphaTarget = CLIMB_VAULT_DROP_DESIRED_ALPHA;
        if (fAlpha > fAlphaTarget)
            fStickAlpha = CMaths::Max(CLIMB_VAULT_DROP_STICK_X_CAP, (fAlpha - fAlphaTarget) * CLIMB_VAULT_DROP_STICK_X_RATE);
    }
    else if (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_CLIMB_IDLE)
    {
        float fPedBeta = pPed->GetHeading() - HALFPI;
        if (fPedBeta > fBeta + PI)
            fPedBeta -= TWOPI;
        else if (fPedBeta < fBeta - PI)
            fPedBeta += TWOPI;

        if (fPedBeta > fBeta + HALFPI + CLIMB_HOLD_IDLE_BETA_MARGIN)
            fStickBeta = CLIMB_HOLD_IDLE_BETA_RATE;
        else if (fPedBeta > fBeta + HALFPI && fStickBeta < 0.0f)
            fStickBeta = 0.0f;
        else if (fPedBeta < fBeta - HALFPI - CLIMB_HOLD_IDLE_BETA_MARGIN)
            fStickBeta = -CLIMB_HOLD_IDLE_BETA_RATE;
        else if (fPedBeta < fBeta - HALFPI && fStickBeta > 0.0f)
            fStickBeta = 0.0f;
    }
}

CEntity* CTaskSimpleClimb::TestForClimb(CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch)
{
    CEntity* pGrabEnt = ScanToGrab(pPed, vecTargetPos, fGrabHeading, nSurfaceType, bLaunch, false, false, NULL);
    if (pGrabEnt)
    {
        float fTemp;
        CVector vecTemp;
        uint8 nTemp;

        CVector vecTempHoldPos = vecTargetPos;
        float fTempHoldHeading = fGrabHeading;
        if (pGrabEnt->GetIsPhysical())
        {
            vecTempHoldPos = pGrabEnt->GetMatrix() * vecTempHoldPos;
            fTempHoldHeading += pGrabEnt->GetHeading();
        }

        vecTempHoldPos.x -= CMaths::Sin(fTempHoldHeading) * ms_fAtEdgeOffsetHorz;
        vecTempHoldPos.y += CMaths::Cos(fTempHoldHeading) * ms_fAtEdgeOffsetHorz;
        vecTempHoldPos.z += ms_fAtEdgeOffsetVert;

        if (!ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, true, false, &vecTempHoldPos))
            return pGrabEnt;
        else
        {
            // no room to stand up at the edge: a heading below -1000 tells CTaskSimpleInAir to stop trying to climb
            fGrabHeading = -CLIMB_NO_ROOM_HEADING;
            return NULL;
        }
    }
    return pGrabEnt;
}

bool CTaskSimpleClimb::TestForVault(CPed* pPed, CVector& vecHoldPos, float fHoldHeading)
{
    float fTemp;
    CVector vecTemp;
    uint8 nTemp;

    CVector vecTargetPos = vecHoldPos;
    vecTargetPos.x -= CMaths::Sin(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.y += CMaths::Cos(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.z += ms_fAtEdgeOffsetVert;

    if (!m_pClimbEnt->GetIsTypeVehicle() && !ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, false, true, &vecTargetPos))
        return true;
    return false;
}

bool CTaskSimpleClimb::TestForStandUp(CPed* pPed, CVector& vecHoldPos, float fHoldHeading)
{
    float fTemp;
    CVector vecTemp;
    uint8 nTemp;

    CVector vecTargetPos = vecHoldPos;
    vecTargetPos.x -= CMaths::Sin(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.y += CMaths::Cos(fHoldHeading) * ms_fAtEdgeOffsetHorz;
    vecTargetPos.z += ms_fAtEdgeOffsetVert;

    if (ScanToGrab(pPed, vecTemp, fTemp, nTemp, false, true, false, &vecTargetPos))
        return false;
    return true;
}

CEntity* CTaskSimpleClimb::ScanToGrab(CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch, bool bTestStandup, bool bTestDropOtherSide,
                                      CVector* pAbsPos)
{
    if (!ms_ClimbColModel.m_pColData)
        CreateColModel();

    CVector vecOrigPos = pPed->GetPosition();
    if (pAbsPos)
        pPed->SetPosition(*pAbsPos);

    vecTargetPos = pPed->GetPosition();
    vecTargetPos += CLIMB_SCAN_TARGET_DIST * pPed->GetMatrix().GetForward();

    CEntity* pColEnt = NULL;
    CVector vecColCentre = pPed->GetMatrix() * ms_ClimbColModel.GetBoundSphere().m_vecCentre;

    // the sectors (50 units square, the map centred on sector 60, 60) the climb col model's bounding sphere covers
    int32 nLeft = SECTOR_FROM_COORD(vecColCentre.x - ms_ClimbColModel.GetBoundSphere().m_fRadius);
    int32 nBottom = SECTOR_FROM_COORD(vecColCentre.y - ms_ClimbColModel.GetBoundSphere().m_fRadius);
    int32 nRight = SECTOR_FROM_COORD(vecColCentre.x + ms_ClimbColModel.GetBoundSphere().m_fRadius);
    int32 nTop = SECTOR_FROM_COORD(ms_ClimbColModel.GetBoundSphere().m_fRadius + vecColCentre.y);

    CWorld::AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = CWorld::GetSector(x, y);
            CRepeatSector& rsector = CWorld::GetRepeatSector(x, y);

            CEntity* pTempEnt = ScanToGrabSectorList(sector.GetOverlapBuildingPtrList(), pPed, vecTargetPos, fGrabHeading, nSurfaceType, bLaunch, bTestStandup, bTestDropOtherSide);
            CEntity* pTempObj = ScanToGrabSectorList(rsector.GetOverlapObjectPtrList(), pPed, vecTargetPos, fGrabHeading, nSurfaceType, bLaunch, bTestStandup, bTestDropOtherSide);
            if (!pTempObj)
                pTempObj = ScanToGrabSectorList(rsector.GetOverlapVehiclePtrList(), pPed, vecTargetPos, fGrabHeading, nSurfaceType, bLaunch, bTestStandup, bTestDropOtherSide);

            if (pTempEnt == (CEntity*)1 || pTempObj == (CEntity*)1)
                return NULL;

            if (pTempObj)
                pTempEnt = pTempObj;

            if (pTempEnt)
            {
                if (bTestStandup || bTestDropOtherSide)
                {
                    if (pAbsPos)
                        pPed->SetPosition(vecOrigPos);
                    return pTempEnt;
                }
                pColEnt = pTempEnt;
            }
        }
    }

    if (pAbsPos)
        pPed->SetPosition(vecOrigPos);

    if (pColEnt && pColEnt->GetIsPhysical())
    {
        vecTargetPos = Invert(pColEnt->GetMatrix()) * vecTargetPos;
        fGrabHeading -= pColEnt->GetHeading();
    }
    return pColEnt;
}

CEntity* CTaskSimpleClimb::ScanToGrabSectorList(CPtrList& list, CPed* pPed, CVector& vecTargetPos, float& fGrabHeading, uint8& nSurfaceType, bool bLaunch, bool bTestStandup,
                                                bool bTestDropOtherSide)
{
    static CMatrix matTestForEdge;
    CEntity* pFoundEntity = NULL;
    CVector vecCoords, vecDiff, vecNormal;
    float fRadius, fDistance;
    int32 nNumCols = 0;
    bool bSwimming = pPed->GetPedIntelligence()->GetTaskSwim() != NULL;

    int32 nFatPed = 0;
    if (pPed->GetPlayerData() && !pPed->GetPedIntelligence()->GetTaskSwim())
        nFatPed = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CLIMB_HEIGHT);

    CColModel* pUseColModel = &ms_ClimbColModel;
    if (bTestStandup)
        pUseColModel = &ms_StandupColModel;
    else if (bTestDropOtherSide)
        pUseColModel = &ms_VaultColModel;

    vecCoords = pPed->GetMatrix() * pUseColModel->GetBoundSphere().m_vecCentre;
    fRadius = pUseColModel->GetBoundSphere().m_fRadius;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetUsesCollision() &&
                (pEntity->GetIsTypeBuilding() ||
                 (pEntity->GetIsTypeObject() && (pEntity->GetIsStatic() || ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMass) &&
                  !((CPhysical*)pEntity)->m_nPhysicalFlags.bHangingPhysics) ||
                 (pEntity->GetIsTypeVehicle() &&
                  (bTestStandup || bTestDropOtherSide || (bSwimming && ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_BOAT) ||
                   (((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN && ((CPhysical*)pEntity)->m_vecMoveSpeed.Magnitude() < CLIMB_TRAIN_MAX_SPEED)))))
            {
                vecDiff = vecCoords - pEntity->GetBoundCentre();
                fDistance = vecDiff.Magnitude();

                if (fDistance < fRadius + pEntity->GetBoundRadius())
                {
                    int16 nNoOfSpheres = -1;
                    if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        nNoOfSpheres = pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres;
                        pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = 0;
                    }

                    nNumCols =
                        CCollision::ProcessColModels(pPed->GetMatrix(), *pUseColModel, pEntity->GetMatrix(), pEntity->GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false);
                    if (nNumCols > 0)
                    {
                        if (bTestStandup || bTestDropOtherSide)
                        {
                            if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                                pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                            return pEntity;
                        }

                        // the piece types are the climb col model's sphere indices (CreateColModel): 0..3 straight up
                        // above the ped, then columns of six (4..9, 10..15, 16..21) further forward, each top to bottom
                        float fChangeInForwardPos = DotProduct(CWorld::m_aTempColPts[0].GetPosition() - vecTargetPos, pPed->GetMatrix().GetForward());
                        if (CWorld::m_aTempColPts[0].GetPieceTypeA() != 0 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 1 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 2 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 3 && (!(CWorld::m_aTempColPts[0].GetPosition().z <= vecTargetPos.z) || !(fChangeInForwardPos >= 0.0f)) &&
                            g_surfaceInfos.CanClimb(CWorld::m_aTempColPts[0].GetSurfaceTypeB()) && CWorld::m_aTempColPts[0].GetPieceTypeA() != 4 &&
                            CWorld::m_aTempColPts[0].GetPieceTypeA() != 10 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 16 &&
                            ((bLaunch && nFatPed < 1) ||
                             (CWorld::m_aTempColPts[0].GetPieceTypeA() != 5 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 11 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 17)) &&
                            (nFatPed < 1 || (bLaunch && nFatPed < 2) ||
                             (CWorld::m_aTempColPts[0].GetPieceTypeA() != 6 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 12 && CWorld::m_aTempColPts[0].GetPieceTypeA() != 18)))
                        {
                            vecNormal = CWorld::m_aTempColPts[0].GetNormal();
                            if (vecNormal.x > CLIMB_EDGE_NORMAL_FLAT_LIMIT || vecNormal.x < -CLIMB_EDGE_NORMAL_FLAT_LIMIT || vecNormal.y > CLIMB_EDGE_NORMAL_FLAT_LIMIT ||
                                vecNormal.y < -CLIMB_EDGE_NORMAL_FLAT_LIMIT)
                            {
                                vecDiff = CWorld::m_aTempColPts[0].GetPosition() - pPed->GetPosition();
                                vecDiff.z = 0.0f;
                                if (DotProduct(vecNormal, vecDiff) < 0.0f)
                                    vecNormal *= -1.0f;

                                if (DotProduct(vecNormal, pPed->GetMatrix().GetForward()) > CLIMB_EDGE_FACING_MIN_DOT)
                                {
                                    vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                    fGrabHeading = CMaths::ATan2(-vecNormal.x, vecNormal.y);
                                    nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                    pFoundEntity = pEntity;
                                }
                            }
                            else
                            {
                                vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                fGrabHeading = pPed->m_fCurrentHeading;
                                nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                pFoundEntity = pEntity;
                            }

                            matTestForEdge = pPed->GetMatrix();
                            matTestForEdge.SetTranslateOnly(CWorld::m_aTempColPts[0].GetPosition());
                            nNumCols = CCollision::ProcessColModels(matTestForEdge, ms_FindEdgeColModel, pEntity->GetMatrix(), pEntity->GetColModel(), CWorld::m_aTempColPts, NULL,
                                                                    NULL, false);
                            if (nNumCols > 0)
                            {
                                vecNormal = CWorld::m_aTempColPts[0].GetNormal();
                                if (vecNormal.x > CLIMB_EDGE_NORMAL_FLAT_LIMIT || vecNormal.x < -CLIMB_EDGE_NORMAL_FLAT_LIMIT || vecNormal.y > CLIMB_EDGE_NORMAL_FLAT_LIMIT ||
                                    vecNormal.y < -CLIMB_EDGE_NORMAL_FLAT_LIMIT)
                                {
                                    vecDiff = CWorld::m_aTempColPts[0].GetPosition() - pPed->GetPosition();
                                    vecDiff.z = 0.0f;
                                    if (DotProduct(vecNormal, vecDiff) < 0.0f)
                                        vecNormal *= -1.0f;

                                    if (DotProduct(vecNormal, pPed->GetMatrix().GetForward()) > CLIMB_EDGE_FACING_MIN_DOT)
                                    {
                                        vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                        fGrabHeading = CMaths::ATan2(-vecNormal.x, vecNormal.y);
                                        nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                        pFoundEntity = pEntity;
                                    }
                                }
                                else
                                {
                                    vecTargetPos = CWorld::m_aTempColPts[0].GetPosition();
                                    nSurfaceType = CWorld::m_aTempColPts[0].GetSurfaceTypeB();
                                }
                            }
                        }
                        else
                        {
                            if (CWorld::m_aTempColPts[0].GetPieceTypeA() == 0 || CWorld::m_aTempColPts[0].GetPieceTypeA() == 1 || CWorld::m_aTempColPts[0].GetPieceTypeA() == 2 ||
                                CWorld::m_aTempColPts[0].GetPieceTypeA() == 3 || CWorld::m_aTempColPts[0].GetPieceTypeA() == 4 || CWorld::m_aTempColPts[0].GetPieceTypeA() == 10)
                            {
                                if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                                    pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                                return (CEntity*)1; // something is in the way: a sentinel, not an entity
                            }
                        }
                    }
                    if (pEntity->GetIsTypeVehicle() && nNoOfSpheres > -1)
                        pEntity->GetColModel().GetCollisionData()->m_nNoOfSpheres = nNoOfSpheres;
                }
            }
        }
    }
    return pFoundEntity;
}

bool CTaskSimpleClimb::CreateColModel()
{
    ms_ClimbColModel.AllocateData(CLIMB_COL_NUM_SPHERES, 0, 0, 0, 0, false);
    CCollisionData* pColData = ms_ClimbColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, -0.06f, 1.2f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, -0.06f, 1.7f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, -0.06f, 2.2f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, -0.06f, 2.5f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 2.9f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 2.4f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 1.9f), 6, 6, 255);
    pColData->m_pSphereArray[7].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 1.4f), 7, 7, 255);
    pColData->m_pSphereArray[8].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 0.9f), 8, 8, 255);
    pColData->m_pSphereArray[9].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 0.5f, 0.4f), 9, 9, 255);
    pColData->m_pSphereArray[10].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 2.9f), 10, 10, 255);
    pColData->m_pSphereArray[11].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 2.4f), 11, 11, 255);
    pColData->m_pSphereArray[12].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 1.9f), 12, 12, 255);
    pColData->m_pSphereArray[13].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 1.4f), 13, 13, 255);
    pColData->m_pSphereArray[14].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 0.9f), 14, 14, 255);
    pColData->m_pSphereArray[15].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.0f, 0.4f), 15, 15, 255);
    pColData->m_pSphereArray[16].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 2.9f), 16, 16, 255);
    pColData->m_pSphereArray[17].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 2.4f), 17, 17, 255);
    pColData->m_pSphereArray[18].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 1.9f), 18, 18, 255);
    pColData->m_pSphereArray[19].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 1.4f), 19, 19, 255);
    pColData->m_pSphereArray[20].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 0.9f), 20, 20, 255);
    pColData->m_pSphereArray[21].Set(CLIMB_COL_SPHERE_RADIUS, CVector(0.0f, 1.5f, 0.4f), 21, 21, 255);
    ms_ClimbColModel.GetBoundSphere().Set(2.02f, CVector(0.0f, 0.75f, 1.65f));
    ms_ClimbColModel.GetBoundBox().Set(CVector(-0.4f, -0.46f, 0.0f), CVector(0.4f, 1.9f, 3.3f));
    ms_ClimbColModel.m_level = 0;

    ms_StandupColModel.AllocateData(CLIMB_STANDUP_COL_NUM_SPHERES, 0, 0, 0, 0, false);
    pColData = ms_StandupColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.6f, 1.75f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.6f, 1.3f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.6f, 0.85f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.3f, 0.65f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.0f, 0.5f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.0f, 0.1f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(CLIMB_STANDUP_COL_SPHERE_RADIUS, CVector(0.0f, 0.0f, -0.3f), 6, 6, 255);
    ms_StandupColModel.GetBoundSphere().Set(1.5f, CVector(0.0f, 0.3f, 0.7f));
    ms_StandupColModel.GetBoundBox().Set(CVector(-0.35f, -0.35f, -0.65f), CVector(0.35f, 0.95f, 2.1f));
    ms_StandupColModel.m_level = 0;

    ms_VaultColModel.AllocateData(CLIMB_VAULT_COL_NUM_SPHERES, 0, 0, 0, 0, false);
    pColData = ms_VaultColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 1.1f, -0.2f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 1.1f, 0.2f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 1.1f, 0.6f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 0.7f, 0.6f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 0.35f, 0.6f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(CLIMB_VAULT_COL_SPHERE_RADIUS, CVector(0.0f, 0.0f, 0.6f), 5, 5, 255);
    ms_VaultColModel.GetBoundSphere().Set(1.15f, CVector(0.0f, 0.5f, 0.1f));
    ms_VaultColModel.GetBoundBox().Set(CVector(-0.35f, -0.35f, -0.6f), CVector(0.35f, 1.3f, 0.85f));
    ms_VaultColModel.m_level = 0;

    ms_FindEdgeColModel.AllocateData(CLIMB_FIND_EDGE_COL_NUM_SPHERES, 0, 0, 0, 0, false);
    pColData = ms_FindEdgeColModel.GetCollisionData();
    pColData->m_pSphereArray[0].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.5f, 0.5f), 0, 0, 255);
    pColData->m_pSphereArray[1].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.5f, 0.3f), 1, 1, 255);
    pColData->m_pSphereArray[2].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.5f, 0.1f), 2, 2, 255);
    pColData->m_pSphereArray[3].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.5f, -0.1f), 3, 3, 255);
    pColData->m_pSphereArray[4].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.3f, 0.5f), 4, 4, 255);
    pColData->m_pSphereArray[5].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.3f, 0.3f), 5, 5, 255);
    pColData->m_pSphereArray[6].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.3f, 0.1f), 6, 6, 255);
    pColData->m_pSphereArray[7].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.3f, -0.1f), 7, 7, 255);
    pColData->m_pSphereArray[8].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.1f, 0.5f), 8, 8, 255);
    pColData->m_pSphereArray[9].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.1f, 0.3f), 9, 9, 255);
    pColData->m_pSphereArray[10].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.1f, 0.1f), 10, 10, 255);
    pColData->m_pSphereArray[11].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, -0.1f, -0.1f), 11, 11, 255);
    pColData->m_pSphereArray[12].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, 0.1f, 0.5f), 12, 12, 255);
    pColData->m_pSphereArray[13].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, 0.1f, 0.3f), 13, 13, 255);
    pColData->m_pSphereArray[14].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, 0.1f, 0.1f), 14, 14, 255);
    pColData->m_pSphereArray[15].Set(CLIMB_FIND_EDGE_COL_SPHERE_RADIUS, CVector(0.0f, 0.1f, -0.1f), 15, 15, 255);
    ms_FindEdgeColModel.GetBoundSphere().Set(0.9f, CVector(0.0f, -0.2f, 0.2f));
    ms_FindEdgeColModel.GetBoundBox().Set(CVector(-0.3f, -0.8f, -0.4f), CVector(0.3f, 0.4f, 0.8f));
    ms_FindEdgeColModel.m_level = 0;
    return true;
}

CTaskSimpleJetPack::CTaskSimpleJetPack(const CVector* pVecTargetPos, float fCruiseHeight, int32 nHoverTime, CEntity* pTargetEnt) :
    CTaskSimple(), m_bIsFinished(false), m_bAddedIdleAnim(false), m_bAnimsReferenced(false), m_bAttackButtonPressed(false), m_bSwitchedWeapons(false),
    m_vecOldSpeed(0.0f, 0.0f, 0.0f), m_fOldHeading(0.0f), m_pJetPackClump(NULL), m_pAnim(NULL), m_vecTargetPos(0.0f, 0.0f, 0.0f), m_fCruiseHeight(fCruiseHeight),
    m_nHoverTime(nHoverTime), m_nStartHover(0), m_pTargetEnt(pTargetEnt)
{
    m_nThrustStop = 0;
    m_nThrustFwd = 0;
    m_fThrustStrafe = 0.0f;
    m_fThrustAngle = 0.0f;
    m_fLegSwingFwd = 0.0f;
    m_fLegSwingSide = 0.0f;
    m_fLegTwist = 0.0f;
    m_fLegSwingFwdSpeed = 0.0f;
    m_fLegSwingSideSpeed = 0.0f;

    if (m_pTargetEnt)
        REGISTER_REFERENCE(m_pTargetEnt, &m_pTargetEnt);

    if (pVecTargetPos)
        m_vecTargetPos = *pVecTargetPos;

    m_pFxSysL = NULL;
    m_pFxSysR = NULL;
}

CTaskSimpleJetPack::~CTaskSimpleJetPack()
{
    if (m_pJetPackClump)
    {
        CClumpModelInfo* pModelInfo = CVisibilityPlugins::GetClumpModelInfo(m_pJetPackClump);
        pModelInfo->RemoveRef();
        if (IsClumpSkinned(m_pJetPackClump))
            FORLIST(lnk, m_pJetPackClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;
        m_pJetPackClump->destroy();
        m_pJetPackClump = NULL;
    }
    StopJetPackEffect();

    if (m_pTargetEnt)
        m_pTargetEnt->CleanUpOldReference(&m_pTargetEnt);
}

bool CTaskSimpleJetPack::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (pEvent)
    {
        if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && (pPed->m_nHealth > 0.0f || (!pPed->GetIsStanding() && !pPed->m_nPhysicalFlags.bIsInWater)))
            return false;

        if (pPed->IsPlayer() && pEvent->GetEventType() == CEventTypes::EVENT_ON_FIRE)
            return true;

        if (pEvent->GetEventPriority() < E_PRIORITY_STUCK_IN_AIR)
            return false;
    }

    if (m_bSwitchedWeapons && pPed->IsPlayer())
    {
        pPed->ReplaceWeaponWhenExitingVehicle();
        m_bSwitchedWeapons = false;
    }

    m_bIsFinished = true;
    StopJetPackEffect();

    pPed->m_PedAudioEntity.TurnOffJetPack();
    return true;
}

bool CTaskSimpleJetPack::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
    {
        if (m_bSwitchedWeapons && pPed->IsPlayer())
            pPed->ReplaceWeaponWhenExitingVehicle();
        StopJetPackEffect();
        return true;
    }

    if (!m_bSwitchedWeapons)
    {
        if (pPed->IsPlayer())
            pPed->RemoveWeaponWhenEnteringVehicle(1);
        m_bSwitchedWeapons = true;
    }

    pPed->m_nPedFlags.bCheckColAboveHead = true;

    if (ProcessAnims(pPed))
    {
        if (pPed->m_nHealth < 1.0f)
        {
            m_nThrustStop = 0;
            m_nThrustFwd = 0;
            m_fThrustAngle = 0.0f;
            if (CGeneral::GetRandomNumber() & 1)
                m_fThrustStrafe += 1.0f;
            else
                m_fThrustStrafe -= 1.0f;
            if (m_fThrustStrafe > JETPACK_DEAD_STRAFE_LIMIT)
                m_fThrustStrafe = JETPACK_DEAD_STRAFE_LIMIT;
            else if (m_fThrustStrafe < -JETPACK_DEAD_STRAFE_LIMIT)
                m_fThrustStrafe = -JETPACK_DEAD_STRAFE_LIMIT;

            pPed->m_fDesiredHeading +=
                JETPACK_TURN_RATE * CMaths::Sin(CTimer::GetTimeAngle(HALFPI / 1000.0f)) * CGeneral::GetRandomNumberInRange(0.0f, 1.0f) * CTimer::GetTimeStep();

            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
        else if (pPed->IsPlayer())
            ProcessControlInput((CPlayerPed*)pPed);

        ProcessThrust(pPed);

        if (m_nThrustFwd > 0 || CMaths::Abs(m_fThrustStrafe) > JETPACK_STRAFE_LIFT_MIN)
            pPed->SetIsStanding(false);
    }
    AddJetPackLight(pPed);
    return false;
}

bool CTaskSimpleJetPack::ProcessAnims(CPed* pPed)
{
    if (!CStreaming::HasModelLoaded(MODEL_JETPACK))
        CStreaming::RequestModel(MODEL_JETPACK, STRFLAG_FORCE_LOAD);
    else if (!m_pJetPackClump)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(MODEL_JETPACK);
        m_pJetPackClump = (rw::Clump*)pModelInfo->CreateInstance();
        pModelInfo->AddRef();
    }

    if (!m_pJetPackClump)
        return false;

    if (pPed->GetIsStanding())
    {
        if (pPed->IsPlayer())
            ((CPlayerPed*)pPed)->SetRealMoveAnim();
    }
    else
    {
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
        pPed->SetMoveState(PEDMOVE_STILL);
    }
    return true;
}

// steers with the mouse when m_bUseMouse3rdPerson is set, hovers with the look-behind button, strafes with the
// look buttons and drops the jet pack on the exit button
void CTaskSimpleJetPack::ProcessControlInput(CPlayerPed* pPlayerPed)
{
    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill());

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_INSTANT_HIT && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && pPlayerPed->GetPedIntelligence()->GetTaskDefault() &&
        pPlayerPed->GetPedIntelligence()->GetTaskDefault()->GetTaskType() == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FOOT)
        ((CTaskSimplePlayerOnFoot*)pPlayerPed->GetPedIntelligence()->GetTaskDefault())->ProcessPlayerWeapon(pPlayerPed);

    if (pPlayerPed->GetIsStanding() && pPlayerPed->GetMoveState() < PEDMOVE_WALK && pPad->GetExitVehicle())
    {
        DropJetPack(pPlayerPed);
        return;
    }

    CVector2D vec2DStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    float moveBlendRatio = vec2DStickVector.Magnitude() / 60.0f;

    if (CCamera::m_bUseMouse3rdPerson && !pPlayerPed->GetIsStanding())
    {
        vec2DStickVector = vec2DStickVector / PAD_STICK_RANGE;

        CVector vecCamFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            vecCamFront *= -1.0f;

        pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFront.x, vecCamFront.y);

        float fAngleRate = CMaths::Pow(JETPACK_ANGLE_RATE, CTimer::GetTimeStep());
        m_fThrustAngle = fAngleRate * m_fThrustAngle + (1.0f - fAngleRate) * vec2DStickVector.y * THRUST_MAX_ANGLE;

        if (vec2DStickVector.x < 0.0f)
            m_fThrustStrafe = CMaths::Max(-1.0f, m_fThrustStrafe - JETPACK_STRAFE_RATE * CTimer::GetTimeStep());
        else if (vec2DStickVector.x > 0.0f)
            m_fThrustStrafe = CMaths::Min(1.0f, m_fThrustStrafe + JETPACK_STRAFE_RATE * CTimer::GetTimeStep());
        else if (m_fThrustStrafe > 0.0f)
            m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
        else if (m_fThrustStrafe < 0.0f)
            m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
    }
    else if (!pPlayerPed->GetWeaponLockOnTarget() && !pPlayerPed->GetIsStanding() && !pPad->GetTarget())
    {
        vec2DStickVector = vec2DStickVector / PAD_STICK_RANGE;

        if (vec2DStickVector.x != 0.0f)
        {
            pPlayerPed->m_fDesiredHeading += vec2DStickVector.x * CTimer::GetTimeStep() * JETPACK_TURN_RATE;
            if (pPlayerPed->m_fDesiredHeading > PI)
                pPlayerPed->m_fDesiredHeading -= TWOPI;
            else if (pPlayerPed->m_fDesiredHeading < -PI)
                pPlayerPed->m_fDesiredHeading += TWOPI;
        }

        float fAngleRate = CMaths::Pow(JETPACK_ANGLE_RATE, CTimer::GetTimeStep());
        m_fThrustAngle = fAngleRate * m_fThrustAngle + (1.0f - fAngleRate) * vec2DStickVector.y * THRUST_MAX_ANGLE;
    }
    else if (moveBlendRatio > 0.0f)
    {
        float fStickAngle = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2DStickVector.x, vec2DStickVector.y);
        fStickAngle = fStickAngle - TheCamera.Orientation;
        pPlayerPed->m_fDesiredHeading = CGeneral::LimitRadianAngle(fStickAngle);

        m_fThrustAngle = THRUST_MAX_ANGLE * moveBlendRatio * (-JETPACK_STICK_THRUST_ANGLE_FRAC * JETPACK_BLEND_RATIO_TO_STICK);
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

    if (pPlayerPed->GetWeaponLockOnTarget() && !pPlayerPed->GetIsStanding())
    {
        CVector vecDelta = pPlayerPed->GetPosition() - pPlayerPed->GetWeaponLockOnTarget()->GetPosition();
        float fRangeLimit = JETPACK_LOCKON_RANGE + JETPACK_LOCKON_RANGE_PER_HEIGHT * CMaths::Abs(vecDelta.z);
        float fRange2D = vecDelta.Magnitude2D();
        if (fRange2D < fRangeLimit)
        {
            vecDelta.z = 0.0f;
            vecDelta /= CMaths::Max(JETPACK_LOCKON_MIN_RANGE, fRange2D);
            vecDelta *= JETPACK_LOCKON_PUSH * (1.0f - fRange2D / fRangeLimit);
            pPlayerPed->ApplyMoveForce(vecDelta * PHYSICAL_GRAVITY * THRUST_FULL * pPlayerPed->m_fMass * CTimer::GetTimeStep());
        }
    }

    // silentpatch: checked first so hovering works with mouse steering too
    if (pPad->GetLookBehindForCar())
    {
        m_nThrustStop = 1;
        m_nThrustFwd = 0;
        m_fThrustStrafe = 0.0f;
    }
    else if (CCamera::m_bUseMouse3rdPerson && !pPlayerPed->GetIsStanding())
    {
        m_nThrustStop = 0;
        if (pPad->GetBrake())
            m_nThrustFwd = -1;
        else if (pPad->GetAccelerate() || vec2DStickVector.y != 0.0f)
            m_nThrustFwd = 1;
        else
            m_nThrustFwd = 0;

        if (m_fThrustStrafe > 0.0f)
            m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
        else if (m_fThrustStrafe < 0.0f)
            m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
    }
    else
    {
        m_nThrustStop = 0;
        if (pPad->GetBrake())
            m_nThrustFwd = -1;
        else
            m_nThrustFwd = pPad->GetAccelerate() != 0;

        if (pPad->GetLookLeft() && !pPad->GetTarget())
            m_fThrustStrafe = CMaths::Max(-1.0f, m_fThrustStrafe - JETPACK_STRAFE_RATE * CTimer::GetTimeStep());
        else if (pPad->GetLookRight() && !pPad->GetTarget())
            m_fThrustStrafe = CMaths::Min(1.0f, m_fThrustStrafe + JETPACK_STRAFE_RATE * CTimer::GetTimeStep());
        else if (m_fThrustStrafe > 0.0f)
            m_fThrustStrafe = CMaths::Max(0.0f, m_fThrustStrafe - JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
        else if (m_fThrustStrafe < 0.0f)
            m_fThrustStrafe = CMaths::Min(0.0f, m_fThrustStrafe + JETPACK_STRAFE_DECAY_RATE * CTimer::GetTimeStep());
    }

    if (moveBlendRatio > 0.0f)
    {
        float maxAccel = JETPACK_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
        if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
            pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
        else
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
}

void CTaskSimpleJetPack::DropJetPack(CPed* pPed)
{
    if (!m_bIsFinished)
    {
        CVector vecPickUpPos;
        CPickups::CreatePickupCoorsCloseToCoors(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &vecPickUpPos.x, &vecPickUpPos.y, &vecPickUpPos.z);
        CPickups::GenerateNewOne(vecPickUpPos, MODEL_JETPACK, PICKUP_ONCE_TIMEOUT_SLOW, 0, 0, true, NULL);
    }

    MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    m_nThrustStop = 0;
    m_nThrustFwd = 0;
    m_fThrustStrafe = 0.0f;
}

void CTaskSimpleJetPack::ProcessThrust(CPed* pPed)
{
    CVector vecPreThrustSpeed = pPed->GetMoveSpeed();
    if (m_nThrustStop)
    {
        pPed->ApplyMoveForce(pPed->GetMatrix().GetUp() * PHYSICAL_GRAVITY * pPed->m_fMass * CTimer::GetTimeStep());

        float fSpeed = pPed->m_vecMoveSpeed.MagnitudeSqr();
        float fForce = THRUST_STOP * PHYSICAL_GRAVITY * CTimer::GetTimeStep();
        if (fForce * fForce > fSpeed)
            fForce *= JETPACK_STOP_FORCE_REDUCE;

        if (fForce * fForce > fSpeed)
            pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        else
        {
            // brake against the motion
            CVector vecDirn = -1.0f * pPed->m_vecMoveSpeed / CMaths::Sqrt(fSpeed);
            pPed->ApplyMoveForce(vecDirn * fForce * pPed->m_fMass);
        }
    }
    else
    {
        float fHoverForce = THRUST_NOMINAL;
        if (m_nThrustFwd < 0)
            fHoverForce *= 0.5f;

        pPed->ApplyMoveForce(pPed->GetMatrix().GetUp() * PHYSICAL_GRAVITY * fHoverForce * pPed->m_fMass * CTimer::GetTimeStep());

        if (m_nThrustFwd > 0)
        {
            CVector vecForce = -CMaths::Sin(m_fThrustAngle) * pPed->GetMatrix().GetForward() + CMaths::Cos(m_fThrustAngle) * pPed->GetMatrix().GetUp();
            if (vecForce.z > JETPACK_LIMIT_Z_VEC)
                vecForce.z = JETPACK_LIMIT_Z_VEC;

            float fThrustLimit = 1.0f;
            if (pPed->GetPosition().z > TheCamera.CalculateGroundHeight(2) + JETPACK_HEIGHT_LIMIT_ABOVE_GROUND)
                fThrustLimit =
                    CMaths::Max(0.0f, (pPed->GetPosition().z - (TheCamera.CalculateGroundHeight(2) + JETPACK_HEIGHT_LIMIT_ABOVE_GROUND)) / -JETPACK_HEIGHT_LIMIT_FADE + 1.0f);

            pPed->ApplyMoveForce(vecForce * PHYSICAL_GRAVITY * fThrustLimit * THRUST_FULL * pPed->m_fMass * CTimer::GetTimeStep());
        }

        if (m_fThrustStrafe != 0.0f)
            pPed->ApplyMoveForce(pPed->GetMatrix().GetRight() * m_fThrustStrafe * PHYSICAL_GRAVITY * THRUST_STRAFE * pPed->m_fMass * CTimer::GetTimeStep());
    }

    CVector vecSpeedDelta = (pPed->GetMoveSpeed() - m_vecOldSpeed) + (pPed->GetMoveSpeed() - vecPreThrustSpeed);
    float fDampMult = CMaths::Pow(LEG_SWING_DAMP_FRAC, CTimer::GetTimeStep());

    float fChange = DotProduct(vecSpeedDelta, pPed->GetMatrix().GetForward());
    if (pPed->GetIsStanding() || pPed->GetWasStanding())
        fChange = 0.0f;

    m_fLegSwingFwdSpeed -= LEG_SWING_DELTA_V_MULT * fChange;
    m_fLegSwingFwdSpeed -= CMaths::Sin(m_fLegSwingFwd) * LEG_SWING_GRAVITY_MULT * CTimer::GetTimeStep();
    m_fLegSwingFwdSpeed *= fDampMult;

    m_fLegSwingFwd += CTimer::GetTimeStep() * m_fLegSwingFwdSpeed;
    if (m_fLegSwingFwd > LEG_SWING_MAX_ANGLE)
        m_fLegSwingFwd = LEG_SWING_MAX_ANGLE;
    else if (m_fLegSwingFwd < -LEG_SWING_MAX_ANGLE)
        m_fLegSwingFwd = -LEG_SWING_MAX_ANGLE;

    fChange = DotProduct(vecSpeedDelta, pPed->GetMatrix().GetRight());
    if (pPed->GetIsStanding() || pPed->GetWasStanding())
        fChange = 0.0f;

    m_fLegSwingSideSpeed -= LEG_SWING_DELTA_V_MULT * fChange;
    m_fLegSwingSideSpeed -= CMaths::Sin(m_fLegSwingSide) * LEG_SWING_GRAVITY_MULT * CTimer::GetTimeStep();
    m_fLegSwingSideSpeed *= fDampMult;

    m_fLegSwingSide += CTimer::GetTimeStep() * m_fLegSwingSideSpeed;
    if (m_fLegSwingSide > LEG_SWING_MAX_ANGLE)
        m_fLegSwingSide = LEG_SWING_MAX_ANGLE;
    else if (m_fLegSwingSide < -LEG_SWING_MAX_ANGLE)
        m_fLegSwingSide = -LEG_SWING_MAX_ANGLE;

    m_fLegTwist *= fDampMult;

    float dragDv = 1.0f - THRUST_MOVE_DAMPING * pPed->m_vecMoveSpeed.Magnitude();
    pPed->SetMoveSpeed(pPed->m_vecMoveSpeed * CMaths::Pow(dragDv, CTimer::GetTimeStep()));

    m_vecOldSpeed = pPed->GetMoveSpeed();

    if (!m_bIsFinished)
    {
        pPed->m_PedAudioEntity.TurnOnJetPack();
        pPed->m_PedAudioEntity.UpdateJetPack(m_nThrustFwd, m_fThrustAngle);
    }
}

void CTaskSimpleJetPack::ApplyRollAndPitch(CPed* pPed)
{
    if (!pPed->GetIsStanding() && !pPed->GetWasStanding())
    {
        RpHAnimBlendInterpFrame* iFrame = pPed->m_aPedFrames[PED_UPPERLEGL]->pStdKeyFrame;
        QuatRotate(&iFrame->q, &CPedIK::ZaxisIK, RADTODEG(m_fLegSwingFwd), rw::COMBINEPOSTCONCAT);
        QuatRotate(&iFrame->q, &CPedIK::YaxisIK, RADTODEG(m_fLegSwingSide), rw::COMBINEPOSTCONCAT);
        iFrame = pPed->m_aPedFrames[PED_UPPERLEGR]->pStdKeyFrame;
        QuatRotate(&iFrame->q, &CPedIK::ZaxisIK, RADTODEG(m_fLegSwingFwd), rw::COMBINEPOSTCONCAT);
        QuatRotate(&iFrame->q, &CPedIK::YaxisIK, RADTODEG(m_fLegSwingSide), rw::COMBINEPOSTCONCAT);

        pPed->m_nPedFlags.bUpdateMatricesRequired = true;
    }
}

void CTaskSimpleJetPack::RenderJetPack(CPed* pPed)
{
    if (PlaceJetPack(pPed))
    {
        m_pJetPackClump->render();

        DoJetPackEffect(pPed);
    }
    else
        StopJetPackEffect();

    m_fOldHeading = pPed->m_fCurrentHeading;
}

// the jetpack on the ped's back with its nozzles turned, null when it has none
rw::Clump* CTaskSimpleJetPack::PlaceJetPack(CPed* pPed)
{
    if (m_pJetPackClump && !m_bIsFinished)
    {
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        // the jetpack hangs off the upper spine (BONETAG_SPINE1's tag is also its index)
        rw::Matrix* pNodeMatrix = &pHierarchy->matrices[BONETAG_SPINE1];
        rw::Frame* pJetPackFrame = m_pJetPackClump->getFrame();
        rw::Matrix* pJetPackMatrix = (&pJetPackFrame->matrix);

        *pJetPackMatrix = *pNodeMatrix;

        pJetPackMatrix->translate(&JETPACK_POS_OFFSET, rw::COMBINEPRECONCAT);
        pJetPackMatrix->rotate(&JETPACK_ROT_AXIS, JETPACK_ROT_ANGLE, rw::COMBINEPRECONCAT);

        float fHeadingRotate = pPed->m_fDesiredHeading;
        if (fHeadingRotate > m_fOldHeading + PI)
            fHeadingRotate -= TWOPI;
        else if (fHeadingRotate < m_fOldHeading - PI)
            fHeadingRotate += TWOPI;

        static const float JETPACK_STATIC_NOZZLE_HEADING_LIMIT = 0.2f;
        static const float JETPACK_STATIC_NOZZLE_HEADING_MULT = 10.0f;
        static float JETPACK_STATIC_NOZZLE_ROTATE_PERIOD = 500.0f / TWOPI;

        fHeadingRotate -= m_fOldHeading;
        if (fHeadingRotate > JETPACK_STATIC_NOZZLE_HEADING_LIMIT)
            fHeadingRotate = JETPACK_STATIC_NOZZLE_HEADING_LIMIT;
        else if (fHeadingRotate < -JETPACK_STATIC_NOZZLE_HEADING_LIMIT)
            fHeadingRotate = -JETPACK_STATIC_NOZZLE_HEADING_LIMIT;
        fHeadingRotate = RADTODEG(fHeadingRotate) * JETPACK_STATIC_NOZZLE_HEADING_MULT;

        rw::V3d pos;
        float fXRot, fYRot;
        rw::Matrix* pNozzleMatrix;

        rw::Frame* pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball1");
        if (pNozzleFrame)
        {
            pNozzleMatrix = (&pNozzleFrame->matrix);
            pos = pNozzleMatrix->pos;
            if (m_nThrustStop)
            {
                fXRot = CMaths::Sin(CTimer::GetTimeAngle(1.0f / JETPACK_STATIC_NOZZLE_ROTATE_PERIOD)) * JETPACK_NOZZLE_WOBBLE_ANGLE;
                fYRot = CMaths::Cos(CTimer::GetTimeAngle(1.0f / JETPACK_STATIC_NOZZLE_ROTATE_PERIOD)) * JETPACK_NOZZLE_WOBBLE_ANGLE;
            }
            else
            {
                fXRot = CMaths::Max(-JETPACK_NOZZLE_MAX_ANGLE, CMaths::Min(JETPACK_NOZZLE_MAX_ANGLE, RADTODEG(m_fThrustAngle) + fHeadingRotate));
                fYRot = CMaths::Max(0.0f, JETPACK_NOZZLE_STRAFE_ANGLE * m_fThrustStrafe);
            }
            pNozzleMatrix->rotate(&CPedIK::XaxisIK, fXRot, rw::COMBINEREPLACE);
            pNozzleMatrix->rotate(&CPedIK::YaxisIK, fYRot, rw::COMBINEPRECONCAT);
            pNozzleMatrix->pos = pos;
        }

        pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball2");
        if (pNozzleFrame)
        {
            pNozzleMatrix = (&pNozzleFrame->matrix);
            pos = pNozzleMatrix->pos;
            if (m_nThrustStop)
            {
                fXRot = CMaths::Sin(CTimer::GetTimeAngle(1.0f / JETPACK_STATIC_NOZZLE_ROTATE_PERIOD)) * -JETPACK_NOZZLE_WOBBLE_ANGLE;
                fYRot = CMaths::Cos(CTimer::GetTimeAngle(1.0f / JETPACK_STATIC_NOZZLE_ROTATE_PERIOD)) * JETPACK_NOZZLE_WOBBLE_ANGLE;
            }
            else
            {
                fXRot = CMaths::Max(-JETPACK_NOZZLE_MAX_ANGLE, CMaths::Min(JETPACK_NOZZLE_MAX_ANGLE, RADTODEG(m_fThrustAngle) - fHeadingRotate));
                fYRot = CMaths::Min(0.0f, JETPACK_NOZZLE_STRAFE_ANGLE * m_fThrustStrafe);
            }
            pNozzleMatrix->rotate(&CPedIK::XaxisIK, fXRot, rw::COMBINEREPLACE);
            pNozzleMatrix->rotate(&CPedIK::YaxisIK, fYRot, rw::COMBINEPRECONCAT);
            pNozzleMatrix->pos = pos;
        }

        pJetPackFrame->updateObjects();

        return m_pJetPackClump;
    }
    return NULL;
}

void CTaskSimpleJetPack::DoJetPackEffect(CPed* pPed)
{
    rw::Matrix* pParentMat = pPed->GetRwMatrix();
    if (pParentMat)
    {
        if (!m_pFxSysL)
        {
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pFxSysL = g_fxMan.CreateFxSystem("jetpack", &offset, pParentMat, false);
            if (m_pFxSysL)
            {
                m_pFxSysL->Play();
                m_pFxSysL->SetLocalParticles(true);
                m_pFxSysL->CopyParentMatrix();
                m_fxKeyTime = 0.0f;
            }
        }

        if (!m_pFxSysR)
        {
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pFxSysR = g_fxMan.CreateFxSystem("jetpack", &offset, pParentMat, false);
            if (m_pFxSysR)
            {
                m_pFxSysR->Play();
                m_pFxSysR->SetLocalParticles(true);
                m_pFxSysR->CopyParentMatrix();
                m_fxKeyTime = 0.0f;
            }
        }
    }

    static CVector offset(0.0f, 0.0f, -JETPACK_FX_NOZZLE_OFFSET);

    if (m_pFxSysL)
    {
        rw::Frame* pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball1");
        rw::Matrix* pNozzleMatrix = pNozzleFrame->getLTM();
        m_pFxSysL->SetMatrix(pNozzleMatrix);
        m_pFxSysL->SetOffsetPos(&offset);
    }

    if (m_pFxSysR)
    {
        rw::Frame* pNozzleFrame = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball2");
        rw::Matrix* pNozzleMatrix = pNozzleFrame->getLTM();
        m_pFxSysR->SetMatrix(pNozzleMatrix);
        m_pFxSysR->SetOffsetPos(&offset);
    }

    // the effect's key time (its flame size) eases toward 1 while thrusting, toward 0 otherwise
    int32 targetTime = GetThrust();
    // the step a 30 fps frame's share of this frame, as at 30 fps
    float fKeyTimeStep = JETPACK_FX_KEY_TIME_STEP * CTimer::GetTimeStepRatio30();

    if (m_fxKeyTime < targetTime)
    {
        m_fxKeyTime += fKeyTimeStep;
        if (m_fxKeyTime > 1.0f)
            m_fxKeyTime = 1.0f;
    }
    else if (m_fxKeyTime > targetTime)
    {
        m_fxKeyTime -= fKeyTimeStep;
        if (m_fxKeyTime < 0.0f)
            m_fxKeyTime = 0.0f;
    }

    if (m_pFxSysL)
        m_pFxSysL->SetConstTime(true, m_fxKeyTime);

    if (m_pFxSysR)
        m_pFxSysR->SetConstTime(true, m_fxKeyTime);
}

void CTaskSimpleJetPack::AddJetPackLight(CPed* pPed)
{
    // the flames light round them, one light down them from the nozzles, brighter and further the more they thrust
    if (AreRtLightsEnabled() && m_pJetPackClump && (m_pFxSysL || m_pFxSysR))
    {
        rw::Frame* pNozzleL = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball1");
        rw::Frame* pNozzleR = CClumpModelInfo::GetFrameFromName(m_pJetPackClump, "jetball2");
        if (pNozzleL && pNozzleR)
        {
            rw::Matrix* pMatL = pNozzleL->getLTM();
            rw::Matrix* pMatR = pNozzleR->getLTM();
            CVector vecPos = (*(CVector*)&pMatL->pos + *(CVector*)&pMatR->pos) * 0.5f;
            // the flames go down the nozzles' z, down in flight, back when standing
            CVector vecFlame = *(CVector*)&pMatL->at * -(JETPACK_FX_NOZZLE_OFFSET + RT_JETPACK_LIGHT_DROP);
            float fSide = vecFlame.Magnitude2D();
            if (fSide > RT_JETPACK_LIGHT_BACK)
            {
                vecFlame.x *= RT_JETPACK_LIGHT_BACK / fSide;
                vecFlame.y *= RT_JETPACK_LIGHT_BACK / fSide;
            }
            // the air glows round the flames, not where they light from
            CVector vecHaze = *(CVector*)&pMatL->at * -JETPACK_FX_NOZZLE_OFFSET - vecFlame;
            vecPos += vecFlame;
            if (pPed->m_nPedFlags.bIsStanding)
            {
                float fLowest = pPed->GetPosition().z - pPed->GetDistanceFromCentreOfMassToBaseOfModel() + RT_JETPACK_LIGHT_STANDING_HEIGHT;
                if (vecPos.z < fLowest)
                {
                    vecHaze.z -= fLowest - vecPos.z;
                    vecPos.z = fLowest;
                }
            }
            float fRange = RT_JETPACK_LIGHT_RANGE_IDLE + (RT_JETPACK_LIGHT_RANGE_THRUST - RT_JETPACK_LIGHT_RANGE_IDLE) * m_fxKeyTime;
            float fBrightness = (RT_JETPACK_LIGHT_IDLE + (1.0f - RT_JETPACK_LIGHT_IDLE) * m_fxKeyTime) * RtShadowsFlicker((uint32)(uintptr_t)this);
            RtShadowsAddLight(vecPos, fRange, RT_JETPACK_LIGHT_COLOUR[0] * fBrightness, RT_JETPACK_LIGHT_COLOUR[1] * fBrightness, RT_JETPACK_LIGHT_COLOUR[2] * fBrightness,
                              pPed->m_nPedFlags.bIsStanding ? RT_JETPACK_LIGHT_CLEAR_STANDING : 0.0f, vecHaze);
        }
    }
}

void CTaskSimpleJetPack::StopJetPackEffect()
{
    if (m_pFxSysL)
    {
        m_pFxSysL->Kill();
        m_pFxSysL = NULL;
    }
    if (m_pFxSysR)
    {
        m_pFxSysR->Kill();
        m_pFxSysR = NULL;
    }
}

CTaskComplexStuckInAir::CTaskComplexStuckInAir() : CTaskComplex() {}

CTaskComplexStuckInAir::~CTaskComplexStuckInAir() {}

CTask* CTaskComplexStuckInAir::CreateSubTask(const int iSubTaskType, CPed* pPed)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            pPed->SetIsStanding(true);
            pSubTask = new CTaskSimpleStandStill(STUCK_IN_AIR_STAND_STILL_TIME, false, false, 8.0f);
            break;
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            pPed->GetPedIntelligence()->ClearPedStuckInAir();
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED, STUCK_IN_AIR_DOWN_TIME);
            break;
        case CTaskTypes::TASK_COMPLEX_JUMP:
            pPed->SetIsStanding(true);
            pPed->GetPedIntelligence()->ClearPedStuckInAir();
            pSubTask = new CTaskComplexJump(CTaskComplexJump::CLIMB_DISABLE);
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexStuckInAir::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            if (!pPed->GetPedIntelligence()->IsPedStuckInAir())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (!pPed->GetPedIntelligence()->IsPedStuckInAir())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else if (!pPed->GetPlayerData())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_JUMP, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_JUMP:
            // sa-mp: an actor that jumped free stops there, it doesn't run off
            if (!pPed->GetPedIntelligence()->IsPedStuckInAir())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            else
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexStuckInAir::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->GetPedIntelligence()->IsPedStuckInAir() == CPedStuckChecker::PED_STUCK_JUMP_FALLOFF_SIDE)
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP, pPed);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
}

CTask* CTaskComplexStuckInAir::ControlSubTask(CPed* pPed)
{
    CTask* pNewSubTask = m_pSubTask;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (!pPed->GetPedIntelligence()->IsPedStuckInAir())
                pNewSubTask = NULL;
            else
            {
                if (pPed->GetPlayerData())
                {
                    CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();
                    float fStickX = pPad->GetPedWalkLeftRight();
                    float fStickY = pPad->GetPedWalkUpDown();
                    if (CMaths::Abs(fStickX) > 0.0f || CMaths::Abs(fStickY) > 0.0f)
                    {
                        float fNewHeading = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
                        fNewHeading -= TheCamera.Orientation;
                        fNewHeading = CGeneral::LimitRadianAngle(fNewHeading);
                        pPed->m_fDesiredHeading = fNewHeading;
                    }

                    if (pPad->JumpJustDown())
                    {
                        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_JUMP, pPed);
                    }
                }

                pPed->m_nPedFlags.bIsInTheAir = false;
                pPed->SetIsStanding(true);

                // blend out the jump and fall anims (ANIM_STD_JUMP_LAUNCH to ANIM_STD_FALL_GLIDE)
                CAnimBlendAssociation* pAnim;
                for (int i = ANIM_STD_JUMP_LAUNCH; i <= ANIM_STD_FALL_GLIDE; i++)
                {
                    pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->GetRwObject(), i);
                    if (pAnim && pAnim->GetBlendAmount() > 0.0f && pAnim->GetBlendDelta() >= 0.0f)
                        pAnim->SetBlendDelta(-8.0f);
                }
            }
            break;
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            if (m_pSubTask->GetSubTask() && m_pSubTask->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL &&
                ((CTaskSimpleFall*)m_pSubTask->GetSubTask())->GetIsFinished())
            {
                if (pPed->GetPedIntelligence()->IsPedStuckInAir())
                    pPed->SetIsStanding(true);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_JUMP:
            if (pPed->GetPedIntelligence()->IsPedStuckInAir() && m_pSubTask->GetSubTask() &&
                (m_pSubTask->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR ||
                 (m_pSubTask->GetSubTask()->GetSubTask() && m_pSubTask->GetSubTask()->GetSubTask()->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)))
                pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_FLEE_POINT:
            if (pPed->GetPedIntelligence()->IsPedStuckInAir())
                pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
            break;
    }

    if (pNewSubTask != m_pSubTask)
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
    return pNewSubTask;
}
