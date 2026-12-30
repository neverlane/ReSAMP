#include "TaskPlayer.h"

#include "../../Animation/AnimBlendAssocGroup.h"
#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Collision/SurfaceTable.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../Network/NetGame.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Weapons/WeaponEffects.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Scene/Effects/Fx.h"
#include "../../World/Scene/Effects/FxManager.h"
#include "../../World/Scene/Effects/FxSystem.h"
#include "../../World/Scene/Effects/FxUtils.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Water/WaterLevel.h"
#include "../../World/World.h"
#include "../Events/EventTypes.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Stats.h"
#include "TaskAttack.h"
#include "TaskBasic.h"
#include "TaskJumpFall.h"
#include "TaskSecondary.h"

const float FIGHTER_LOCKON_BREAKFIGHT_DISTSQR = 16.0f;
const float FIGHTER_NOLOCK_BREAKFIGHT_COUNTER = 2000.0f;

static const float SWIM_AI_TARGET_RANGE = 1.0f;
static const float SWIM_PLAYER_TARGET_RANGE = 0.5f;

static const float SWIM_HEADING_RATE = -0.03f;
static const float SWIM_PITCH_RATE = 0.02f;
static const float SWIM_ROLL_RATE = 0.04f;
static const float SWIM_TORSO_ROLL_RATE = 0.08f;
static const float SWIM_TORSO_PITCH_RATE = -0.08f;
static const float SURFACE_ROLL_RATE = 0.04f;
static const float SURFACE_TORSO_ROLL_RATE = 0.08f;
static const float SURFACE_TORSO_PITCH_RATE = 0.04f;
static const float SURFACE_DIVE_ANGLE_MULT = 1.0f;
static const float SWIM_PITCHROLL_SCALE_MAX = 0.5f;
static const float SWIM_ROLL_RETURN_RATE = 0.95f;
static const float SWIM_TORSO_RETURN_RATE = 0.92f;
static const float SWIM_TRANSITION_RETURN_RATE = 0.95f;
static const float SWIM_DIVE_GO_VERT = 0.001f;

static const float SWIM_JUMP_LAUNCH_FORCE = 8.0f;
static const float SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM = 0.25f;

static const float SWIM_IDLE_HEIGHT_BELOW_WATER = 0.55f;
static const float SWIM_BREAST_HEIGHT_BELOW_WATER = 0.4f;
static const float SWIM_CRAWL_HEIGHT_BELOW_WATER = 0.2f;
static const float SWIM_UWATER_FLOAT_UP = 0.01f;
static const float SWIM_WATER_RESISTANCE_BASE = 0.9f;
static const float SWIM_BUOYANCY_BOB_SPEED_LIMIT = 0.1f;
static const float SWIM_BUOYANCY_BOB_RATE = 0.02f;
static const float SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE = 0.3f;
static const float SWIM_SURFACE_ROT_MULT = 0.002f;
static const float SWIM_SURFACE_ROT_CAP = 0.05f;
static const float SWIM_SURFACE_UWATER_HEIGHT = 0.65f;
// the head above the root when upright, the dive angle tilting it
static const float SWIM_HEAD_ABOVE_ROOT = 0.6f;

CTaskSimplePlayerOnFoot::CTaskSimplePlayerOnFoot() :
    CTaskSimple(), m_nPlayerIdlesAnimBlock(-1),            // the player idle anims are never loaded
    m_fControlSprint(0.0f)
{
    m_nLastFrameProcessed = CTimer::m_FrameCounter;
    m_nFightIdleMoveCount = 0;
    m_lastLookAtEntity = NULL;
}

CTaskSimplePlayerOnFoot::~CTaskSimplePlayerOnFoot() {}

bool CTaskSimplePlayerOnFoot::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    bool bReturn = false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        bReturn = true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_AIR)
                bReturn = false;
            else if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
            {
                if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() == CTaskTypes::TASK_SIMPLE_THROW || ((CEventDamage*)pEvent)->GetFallDown())
                    pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
                bReturn = true;
            }
            else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                bReturn = pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
            else
                bReturn = true;
        }
        else
            bReturn = true;
    }

    if (bReturn == true)
    {
        if (pPed->GetWeaponLockOnTarget() || pPed->GetPlayerData()->m_bFreeAiming || pPed->GetAim().Is1stPersonWeapon())
        {
            if (pEvent && (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE || pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
            {
                CEventDamage* pDamageEvent = (CEventDamage*)pEvent;
                if (pEvent->GetEventType() != CEventTypes::EVENT_DAMAGE || pDamageEvent->HasKilledPed() ||
                    (!pPed->m_pAttachToEntity &&
                     (pDamageEvent->GetFallDown() || (pDamageEvent->GetWeaponUsed() > WEAPONTYPE_LAST_WEAPONTYPE && pDamageEvent->GetWeaponUsed() != WEAPONTYPE_UZI_DRIVEBY))))
                {
                    pPed->ClearWeaponCamMode();
                    if (pPed->IsLocalPlayer())
                        CWeaponEffects::ClearCrossHair(pPed->GetPedType());
                    pPed->SetWeaponLockOnTarget(NULL);
                }
            }
        }
    }
    return bReturn;
}

// no crosshair test, no target vehicle and no magnetize target: the melee code finds its target from the lock-on target,
// or the mouse's recruit ped
void CTaskSimplePlayerOnFoot::ProcessPlayerWeapon(CPlayerPed* pPlayerPed)
{
    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill());

    if (pPlayerPed->GetPlayerData()->m_bHaveTargetSelected && !pPlayerPed->m_pEntLockOnTarget)
    {
        pPlayerPed->ClearWeaponCamMode();
        if (pPlayerPed->IsLocalPlayer())
            CWeaponEffects::ClearCrossHair(pPlayerPed->GetPedType());
    }

    if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        pPlayerPed->SetShootingAccuracy(PLAYER_CANAIM_SHOOTING_ACCURACY);
    else
        pPlayerPed->SetShootingAccuracy(PLAYER_SHOOTING_ACCURACY);

    if (!pPlayerPed->m_pFire && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
    {
        if (pPad->TargetJustDown() || (pPlayerPed->IsLocalPlayer() && TheCamera.m_bLeftFirstPersonByTargeting) ||
            (pPad->GetTarget() && m_nLastFrameProcessed < pPlayerPed->GetTickFrame() - 1))
        {
            if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER)
                pPlayerPed->SetWeaponCamMode(CCam::MODE_ROCKETLAUNCHER);
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
            {
                CPlayerPedData* pPlayerPedData = pPlayerPed->GetPlayerData();
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();
                pPlayerPedData->m_LastHSMissileTarget = NULL;
                pPlayerPed->SetWeaponCamMode(CCam::MODE_ROCKETLAUNCHER_HS);
            }
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SNIPERRIFLE)
                pPlayerPed->SetWeaponCamMode(CCam::MODE_SNIPER);
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CAMERA)
                pPlayerPed->SetWeaponCamMode(CCam::MODE_CAMERA);
            else
                pPlayerPed->SetWeaponCamMode(CCam::MODE_M16_1STPERSON);
            pPlayerPed->SetPedState(PED_SNIPER_MODE);
            return;
        }
        else if (!pPlayerPed->GetAim().Is1stPersonWeapon() &&
                 (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER || pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS ||
                  pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SNIPERRIFLE || pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CAMERA))
        {
            if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();
            pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = false;
            return;
        }
    }
    else if (!pPad->GetTarget() && pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
    {
        CPlayerPedData* pPlayerPedData = pPlayerPed->GetPlayerData();
        pPlayerPedData->m_FireHSMissilePressedTime = 0;
        pPlayerPedData->m_LastHSMissileTarget = NULL;
    }

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        int8 nAttackCombo = 0;
        bool bTargeting = false;
        CPed* pTargetPed = NULL;
        CAnimBlendAssociation* pStealthReadyAnim;

        if (pPlayerPed->GetWeaponLockOnTarget() || pPad->GetTarget() || pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetWeaponLockOnTarget()->GetIsTypePed())
                pTargetPed = (CPed*)pPlayerPed->GetWeaponLockOnTarget();
            if (!pPlayerPed->GetWeaponLockOnTarget() && CCamera::m_bUseMouse3rdPerson && pPlayerPed->m_pMouseLockOnRecruitPed)
                pTargetPed = pPlayerPed->m_pMouseLockOnRecruitPed;

            if (pTargetPed && pPad->GetTarget() && pPlayerPed->GetPlayerData()->m_moveBlendRatio < PLAYER_STEALTH_MAX_MOVE_BLEND && pPlayerPed->GetMoveState() != PEDMOVE_SPRINT &&
                !pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() && pWeaponInfo->GetStealthAnimGroup() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock()->m_loaded &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, false))
            {
                if (pPlayerPed->m_nPedFlags.bIsDucking)
                {
                    if (pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) && pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
                        pStealthReadyAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPlayerPed->GetRwObject());
                    else
                        pStealthReadyAnim = CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetStealthAnimGroup(), ANIM_STEALTH_READY, 8.0f);
                }
                else
                    pStealthReadyAnim = CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetStealthAnimGroup(), ANIM_STEALTH_READY, 8.0f);
            }
            else
            {
                pStealthReadyAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
                if (pStealthReadyAnim)
                    pStealthReadyAnim->SetBlendAmount(-2.0f);
            }

            if (pPlayerPed->GetWeaponLockOnTarget() || pPad->GetTarget())
                bTargeting = true;
            int8 nButtonPress = pPad->MeleeAttackJustDown(bTargeting);
            if (nButtonPress && pStealthReadyAnim && pStealthReadyAnim->GetBlendAmount() > PLAYER_STEALTH_READY_MIN_BLEND && pTargetPed &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, true))
                nAttackCombo = MCOMMAND_STEALTH_KILL;
            else if (nButtonPress == PAD_MELEE_ATTACK_CIRCLE)
                nAttackCombo = MCOMMAND_ATTACK_1;
            else if (nButtonPress == PAD_MELEE_ATTACK_TRIANGLE)
                nAttackCombo = MCOMMAND_ATTACK_2;
            else if (nButtonPress == PAD_MELEE_ATTACK_SQUARE)
                nAttackCombo = MCOMMAND_BLOCK;
            else if (pPad->GetMeleeAttack() && pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW && pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                nAttackCombo = MCOMMAND_ATTACK_1;

            if (nAttackCombo == MCOMMAND_ATTACK_2 && CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY))
                nAttackCombo = MCOMMAND_ATTACK_1;
        }
        else
        {
            if (pPad->MeleeAttackJustDown())
                nAttackCombo = MCOMMAND_ATTACK_1;
            pStealthReadyAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
            if (pStealthReadyAnim)
                pStealthReadyAnim->SetBlendAmount(-2.0f);
        }

        if (nAttackCombo)
        {
            if (nAttackCombo == MCOMMAND_STEALTH_KILL)
            {
                CTask* pTaskKill = new CTaskSimpleStealthKill(true, pTargetPed, pWeaponInfo->GetStealthAnimGroup());
                pPlayerPed->GetPedIntelligence()->AddTaskPrimary(pTaskKill, false);

                CPed* pHitPed = pTargetPed;
                CPedDamageResponseCalculator damageResponseCalculator(pPlayerPed, 0.0f, pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, false);
                CEventDamage event(pPlayerPed, CTimer::GetTimeInMilliseconds(), pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, 0, false,
                                   pHitPed->m_nPedFlags.bInVehicle);
                if (event.AffectsPed(pHitPed))
                {
                    damageResponseCalculator.ComputeDamageResponse(pHitPed, event.GetDamageResponseData(), false);
                    pHitPed->GetPedIntelligence()->AddEvent(event, false);
                    pPlayerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_STEALTH_KILL);
                }
                pPlayerPed->ClearWeaponTarget();
            }
            else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo, PLAYER_FIGHT_IDLE_PERIOD));
            else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
                ((CTaskSimpleFight*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo);
        }
        else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
        {
            CTaskSimpleFight* pFightTask = (CTaskSimpleFight*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack();
            if (pPlayerPed->GetMoveState() == PEDMOVE_STILL && pPad->GetSprint())
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_QUICK);
            else if (pPlayerPed->GetPlayerData()->m_nChosenWeapon != pPlayerPed->m_nCurrentWeapon)
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_SLOW);
            else
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_IDLE);
        }
    }
    else if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE)
    {
        if (pPad->WeaponJustDown(NULL))
        {
            switch (pPlayerPed->GetWeapon()->GetWeaponType())
            {
                case WEAPONTYPE_DETONATOR:
                    pPlayerPed->GetWeapon()->Fire(pPlayerPed, &pPlayerPed->GetPosition(), &pPlayerPed->GetPosition(), NULL, NULL, NULL);
                    break;
                case WEAPONTYPE_NIGHTVISION:
                case WEAPONTYPE_INFRARED:
                    if (!pPlayerPed->GetPedIntelligence()->GetTaskPrimary())
                    {
                        pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexUseGoggles(), false);
                        pPlayerPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
                    }
                    break;
                default:
                    break;
            }
        }
    }
    else if (pPad->GetWeapon(pPlayerPed))
    {
        if (pPlayerPed->GetMoveState() != PEDMOVE_SPRINT && pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon)
        {
            switch (pWeaponInfo->GetWeaponFireType())
            {
                case FIRETYPE_INSTANT_HIT:
                case FIRETYPE_AREA_EFFECT:
                {
                    int8 nCommand = GCOMMAND_FIRE;
                    if (CTaskSimpleUseGun::RequirePistolWhip(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget()))
                        nCommand = GCOMMAND_PISTOLWHIP;
                    else if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                    {
                        if (!pPad->GetTarget() && !pPlayerPed->GetWeaponLockOnTarget() && !pPlayerPed->GetPlayerData()->m_bFreeAiming)
                            break;
                        nCommand = GCOMMAND_AIM;
                    }

                    if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    {
                        pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                            new CTaskSimpleUseGun(pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                        pPlayerPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
                    }
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_USE_GUN)
                        pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                        ((CTaskSimpleUseGun*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);

                    if (!pPad->GetTarget())
                    {
                        if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                            pPlayerPed->GetPlayerData()->m_fLookPitch = -CWeapon::ms_fExtinguisherAimAngle;
                        else
                            pPlayerPed->GetPlayerData()->m_fLookPitch = 0.0f;
                    }
                    break;
                }
                case FIRETYPE_PROJECTILE:
                    if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER || pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
                    {
                        int8 nCommand = GCOMMAND_FIRE;
                        if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                            nCommand = GCOMMAND_AIM;
                        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                                new CTaskSimpleUseGun(pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                        else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_USE_GUN)
                            pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                            ((CTaskSimpleUseGun*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);
                    }
                    else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() && pPad->WeaponJustDown(pPlayerPed))
                        pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleThrowProjectile(NULL, CVector(0.0f, 0.0f, 0.0f)));
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() &&
                             pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_THROW)
                        pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
                        ((CTaskSimpleThrowProjectile*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlThrow(pPad->WeaponJustDown(pPlayerPed), NULL, NULL);
                    break;
                case FIRETYPE_CAMERA:
                    if (pPlayerPed->GetAim().nMode == CCam::MODE_CAMERA && CTimer::GetTimeInMilliseconds() > pPlayerPed->GetWeapon()->m_nTimer)
                    {
                        CVector offset(0.0f, 0.0f, PLAYER_CAMERA_SHOT_HEIGHT);
                        offset = pPlayerPed->GetMatrix() * offset;
                        pPlayerPed->GetWeapon()->Fire(pPlayerPed, &offset, NULL, NULL, NULL, NULL);
                    }
                    break;
                default:
                    break;
            }
        }
    }
    else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
        ((CTaskSimpleThrowProjectile*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlThrow(true, NULL, NULL);

    if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD))
    {
        CAnimBlendAssociation* pReloadAnim;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_RELOAD);
        else if (pPlayerPed->m_nPedFlags.bIsDucking)
        {
            static bool FORCE_CROUCH_RELOAD_ANIMS = true;
            if (pWeaponInfo->GetCrouchReloadAnim() && FORCE_CROUCH_RELOAD_ANIMS && pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) &&
                !pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
            {
                pReloadAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetCrouchReloadAnim());
                if (!pReloadAnim)
                    CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetAnimGroup(), pWeaponInfo->GetCrouchReloadAnim(), 4.0f);
            }
        }
        else
        {
            pReloadAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetReloadAnim());
            if (!pReloadAnim)
                CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pWeaponInfo->GetAnimGroup(), pWeaponInfo->GetReloadAnim(), 4.0f);
        }
    }

    if (pPad->GetTarget() && pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
        (pPlayerPed->GetMoveState() != PEDMOVE_SPRINT || pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE) && !pPlayerPed->GetAim().Is1stPersonWeapon())
    {
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        {
            // Player-controlled weapon aiming is always free aim; vehicle drive-by targeting is separate.
            pPlayerPed->ClearWeaponTarget();
            pPlayerPed->GetPlayerData()->m_bFreeAiming = true;
            // whom a remote player's gun points at is nobody's business here
            if (CCamera::m_bUseMouse3rdPerson && (pPlayerPed->IsLocalPlayer() || pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE))
            {
                const bool bUseCrosshair = pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE;
                pPlayerPed->Compute3rdPersonMouseTarget(bUseCrosshair);
            }
        }
        else if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_ONLYFREEAIM) || pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming)
        {
            if (CCamera::m_bUseMouse3rdPerson && pPlayerPed->GetPlayerData()->m_bFreeAiming && (pPlayerPed->IsLocalPlayer() || pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE))
            {
                bool bUseCrosshair = true;
                if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
                    bUseCrosshair = false;
                pPlayerPed->Compute3rdPersonMouseTarget(bUseCrosshair);
            }
        }
        else
            pPlayerPed->GetPlayerData()->m_bFreeAiming = true;

        if (!pPlayerPed->GetWeaponLockOnTarget() &&
            (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE || pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE || pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE))
            goto LOOK_AT;

        if (pPlayerPed->GetWeaponLockOnTarget() && (pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE || pPlayerPed->m_nPedFlags.bIsDucking))
            pPlayerPed->GetPlayerData()->m_bFreeAiming = false;

        pPlayerPed->SetWeaponCamMode(CCam::MODE_AIMWEAPON);
        // our camera doesn't follow what another player aims at
        if (pPlayerPed->IsLocalPlayer() && pPlayerPed->GetWeaponLockOnTarget())
            TheCamera.UpdateAimingCoors(pPlayerPed->GetWeaponLockOnTarget()->GetPosition());
        else if (pPlayerPed->IsLocalPlayer())
        {
            CVector vecTarget = pPlayerPed->GetMatrix().GetForward();
            vecTarget.z += CMaths::Sin(pPlayerPed->GetPlayerData()->m_fLookPitch);
            vecTarget *= PLAYER_FREE_AIM_DIST;
            vecTarget += pPlayerPed->GetPosition();
            TheCamera.UpdateAimingCoors(vecTarget);
        }

        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else if ((pPad->GetTarget() || pPlayerPed->m_pAttachToEntity) && pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
             pPlayerPed->GetMoveState() != PEDMOVE_SPRINT && pPlayerPed->GetAim().Is1stPersonWeapon())
    {
        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else
    {
        if ((pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming) && pPlayerPed->GetPedIntelligence()->GetTaskFighting())
        {
            if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < -FIGHTER_RUNAWAY_STICK)
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_RUNAWAY);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_QUICK);
        }

        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
        {
            if (!pPad->GetWeapon(NULL) && (pPad->GetPedWalkUpDown() > PLAYER_GUN_END_WALK_STICK || pPad->GetPedWalkUpDown() < -PLAYER_GUN_END_WALK_STICK ||
                                           pPad->GetPedWalkLeftRight() > PLAYER_GUN_END_WALK_STICK || pPad->GetPedWalkLeftRight() < -PLAYER_GUN_END_WALK_STICK))
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_END_NOW);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();

            const SPlayerAim aim = pPlayerPed->GetAim();
            if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && aim.nMode == CCam::MODE_FOLLOWPED)
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-aim.vecFront.x, aim.vecFront.y);

            if (pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming)
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->AbortIK(pPlayerPed);
        }

        if (pPlayerPed->GetWeaponLockOnTarget())
            pPlayerPed->ClearWeaponTarget();
        pPlayerPed->Clear3rdPersonMouseTarget();
        pPlayerPed->GetPlayerData()->m_bFreeAiming = false;
    }

LOOK_AT:
    pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = pPlayerPed->GetWeaponLockOnTarget() ? true : false;

    CEntity* currTarget = pPlayerPed->GetWeaponLockOnTarget();
    bool targetOnGround = false;
    if (currTarget && currTarget->GetIsTypePed())
        targetOnGround = ((CPed*)currTarget)->m_nPedFlags.bFallenDown || ((CPed*)currTarget)->GetPedState() == PED_DEAD;

    if (currTarget && ((pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE && (!pPlayerPed->GetPedIntelligence()->GetTaskFighting() || targetOnGround)) ||
                       (!pPlayerPed->m_nPedFlags.bIsDucking && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))))
    {
        CVector playerToTarget = currTarget->GetPosition() - pPlayerPed->GetPosition();
        float dotProd = DotProduct(playerToTarget, pPlayerPed->GetForward());
        if (dotProd > 0.0f)
        {
            if (!g_ikChainMan.IsLooking(pPlayerPed) || g_ikChainMan.GetLookAtEntity(pPlayerPed) != currTarget)
            {
                int32 boneTag = -1;
                if (currTarget->GetIsTypePed())
                    boneTag = BONETAG_HEAD;
                g_ikChainMan.LookAt("ProcPlyrWeapon", pPlayerPed, currTarget, PLAYER_WEAPON_LOOK_TIME, boneTag, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                    LOOK_AT_DEFAULT_PRIORITY, false);
            }
            goto SET_LAST;
        }
    }

    if (m_lastLookAtEntity && g_ikChainMan.IsLooking(pPlayerPed) && g_ikChainMan.GetLookAtEntity(pPlayerPed) == m_lastLookAtEntity)
        g_ikChainMan.AbortLookAt(pPlayerPed);
SET_LAST:
    m_lastLookAtEntity = currTarget;
}

void CTaskSimplePlayerOnFoot::PlayerControlFighter(CPlayerPed* pPlayerPed)
{
    CTaskSimpleFight* pFightTask = pPlayerPed->m_pPedIntelligence->GetTaskFighting();
    if (pFightTask == NULL)
        return;

    bool bForceEndFight = false;
    if (CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() != FIRETYPE_MELEE)
        bForceEndFight = true;
    float fStickX, fStickY, fStickAngle;
    float moveBlendRatio, diff;
    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    fStickX = pPad->GetPedWalkLeftRight();
    fStickY = pPad->GetPedWalkUpDown();
    CVector2D vec2dStickVector(fStickX, fStickY);
    vec2dStickVector /= PAD_STICK_RANGE;
    float maxAccel = CTimer::GetTimeStep() * PLAYER_MOVE_BLEND_ACCEL;
    uint32 nBreakOutCommand = 0;

    if (pPlayerPed->m_pEntLockOnTarget || (CCamera::m_bUseMouse3rdPerson && pPad->GetTarget()))
    {
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            if (moveBlendRatio > 1.0f)
                moveBlendRatio = 1.0f;
            fStickAngle = CMaths::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) - pPlayerPed->GetAim().fOrientation;
            fStickAngle = CMaths::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            vec2dStickVector.x = moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
            vec2dStickVector.y = -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
        }
    }

    if (pPlayerPed->m_pEntLockOnTarget || (CCamera::m_bUseMouse3rdPerson && pPad->GetTarget()))
    {
        diff = vec2dStickVector.y - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
        if (CMaths::Abs(diff) > maxAccel)
        {
            if (diff > 0.0f)
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y -= maxAccel;
        }
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = vec2dStickVector.y;
        diff = vec2dStickVector.x - pPlayerPed->GetPlayerData()->m_vecFightMovement.x;
        if (CMaths::Abs(diff) > maxAccel)
        {
            if (diff > 0.0f)
                pPlayerPed->GetPlayerData()->m_vecFightMovement.x += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.x -= maxAccel;
        }
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = vec2dStickVector.x;

        if ((pPlayerPed->m_pEntLockOnTarget &&
             (pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition()).MagnitudeSqr() > FIGHTER_LOCKON_BREAKFIGHT_DISTSQR &&
             pFightTask->GetCurrentCommand() < MCOMMAND_ATTACK_1) ||
            pPad->GetSprint() || bForceEndFight)
        {
            // no block test for the quick end
            if (pPad->GetSprint())
                nBreakOutCommand = MCOMMAND_END_SPRINTAWAY;
            else if (vec2dStickVector.y < -FIGHTER_RUNAWAY_STICK)
                nBreakOutCommand = MCOMMAND_END_RUNAWAY;
            else
                nBreakOutCommand = MCOMMAND_END_QUICK;
        }
    }
    else
    {
        fStickAngle = CMaths::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 1.0f)
            moveBlendRatio = 1.0f;
        if (moveBlendRatio == 0.0f)
        {
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = 0.0f;
        }
        else if (vec2dStickVector.y <= 0.0f)
        {
            diff = -moveBlendRatio - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
            if (CMaths::Abs(diff) > maxAccel)
            {
                if (diff > 0.0f)
                    pPlayerPed->GetPlayerData()->m_vecFightMovement.y += maxAccel;
                else
                    pPlayerPed->GetPlayerData()->m_vecFightMovement.y -= maxAccel;
            }
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y = -moveBlendRatio;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            fStickAngle -= pPlayerPed->GetAim().fOrientation;
            pPlayerPed->m_fDesiredHeading = CMaths::LimitRadianAngle(fStickAngle);
        }

        if (!pPlayerPed->m_pEntLockOnTarget && vec2dStickVector.y <= 0.0f && pFightTask->GetCurrentCommand() < MCOMMAND_ATTACK_1)
            m_nFightIdleMoveCount += CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nFightIdleMoveCount = 0;

        if (pPad->GetSprint() || pPad->GetDuck() || bForceEndFight || vec2dStickVector.y > 0.0f || m_nFightIdleMoveCount >= FIGHTER_NOLOCK_BREAKFIGHT_COUNTER)
        {
            if (pPad->GetSprint())
                nBreakOutCommand = MCOMMAND_END_SPRINTAWAY;
            if (moveBlendRatio > FIGHTER_RUNAWAY_STICK)
                nBreakOutCommand = MCOMMAND_END_RUNAWAY;
            else
                nBreakOutCommand = MCOMMAND_END_QUICK;
            if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed))
            {
                pPlayerPed->m_pPedIntelligence->SetTaskDuckSecondary(0);
                nBreakOutCommand = MCOMMAND_END_DUCK;
            }
        }
    }

    if (nBreakOutCommand > 0)
        pFightTask->ControlFight(NULL, nBreakOutCommand);
    else if (CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y) > 0.0f &&
             CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y) > CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x))
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_FWD);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_BACK);
    }
    else if (CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x) > 0.0f)
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.x > 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_RIGHT);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_LEFT);
    }
}

void CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon(CPlayerPed* pPlayerPed)
{
    CTaskSimpleUseGun* pGunTask = pPlayerPed->GetPedIntelligence()->GetTaskUseGun();
    if (pGunTask == NULL)
        return;
    if (pPlayerPed->m_pAttachToEntity)
        return;

    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector(0.0f, 0.0f);
    if (pGunTask->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
    {
        if (pPlayerPed->GetAim().Is1stPersonWeapon())
            vec2dStickVector = CVector2D(pPad->SniperModeMoveLeftRight(pPlayerPed), pPad->SniperModeMoveUpDown(pPlayerPed));
    }
    else
        vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= PAD_STICK_RANGE;

    float fTempMag = vec2dStickVector.Magnitude();
    if (fTempMag > 1.0f)
        vec2dStickVector /= fTempMag;
    pGunTask->ControlGunMove(&vec2dStickVector);

    if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed))
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);
}

void CTaskSimplePlayerOnFoot::PlayerControlDucked(CPlayerPed* pPlayerPed)
{
    static const float fStandUpBlendDelta = 4.0f;
    CTaskSimpleDuck* pDuckTask = (CTaskSimpleDuck*)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryDuck();
    if (pDuckTask == NULL)
        return;

    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= PAD_STICK_RANGE;
    float moveBlendRatio = vec2dStickVector.Magnitude();
    if (pPlayerPed->m_pAttachToEntity)
        moveBlendRatio = 0.0f;
    else if (moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (pDuckTask->GetIsFinished() || pDuckTask->GetIsAborting())
        return;

    // also stands up on sprint
    if (pPad->DuckJustDown() || pPad->GetSprint() || pPad->JumpJustDown() || pPad->ExitVehicleJustDown() || !CTaskSimpleDuck::CanPedDuck(pPlayerPed))
    {
        CAnimBlendAssociation* pAnim;
        pPlayerPed->GetPedIntelligence()->ClearTaskDuckSecondary();
        float TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED = 1.5f;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() && !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            if (moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
                CVector2D vecTempGunMove(1.0f, 0.0f);
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGunMove(&vecTempGunMove);
            }
        }
        else
        {
            if (pPad->GetSprint() && moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup, ANIM_STD_RUN, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveState = PEDMOVE_RUN;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_RUN;
            }
            else if (moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup, ANIM_STD_WALK, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveState = PEDMOVE_WALK;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_WALK;
            }
        }
    }
    // aims only with the target button
    else if (pPad->GetTarget() && !pPlayerPed->GetWeapon()->IsTypeMelee())
    {
        pDuckTask->ControlDuckMove(vec2dStickVector);
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
    }
    else
    {
        if (moveBlendRatio > 0.0)
        {
            float fStickAngle = CMaths::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) - pPlayerPed->GetAim().fOrientation;
            fStickAngle = CMaths::LimitRadianAngle(fStickAngle);
            // sa-mp: only the local ped steers with the stick, a remote one keeps its synced heading
            if (pPlayerPed->IsLocalPlayer())
                pPlayerPed->m_fDesiredHeading = fStickAngle;
        }
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        pDuckTask->ControlDuckMove(CVector2D(0.0f, -moveBlendRatio));
    }
}

void CTaskSimplePlayerOnFoot::PlayerControlZelda(CPlayerPed* pPlayerPed, const bool bMoveOnly)
{
    float fCamOrientation = pPlayerPed->GetAim().fOrientation;
    pPlayerPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    float moveBlendRatio;
    float fStickX = pPad->GetPedWalkLeftRight();
    float fStickY = pPad->GetPedWalkUpDown();
    {
        CVector2D vec2DStickVector(fStickX, fStickY);
        moveBlendRatio = vec2DStickVector.Magnitude() / PLAYER_STICK_PER_MOVE_BLEND;
    }
    // keeps the stick when attached
    if (pPlayerPed->m_pAttachToEntity)
        moveBlendRatio = 0.0f;
    if (pPad->GetPedWalk() && moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (moveBlendRatio > 0.0f)
    {
        float fStickAngle = CMaths::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY) - fCamOrientation;
        fStickAngle = CMaths::LimitRadianAngle(fStickAngle);
        // sa-mp: only the local ped steers with the stick
        if (pPlayerPed->IsLocalPlayer())
            pPlayerPed->m_fDesiredHeading = fStickAngle;
        float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
        if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
            pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
        else if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio < -maxAccel)
            pPlayerPed->GetPlayerData()->m_moveBlendRatio -= maxAccel;
        else
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

    if (!CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
        !(pPlayerPed->m_pGroundPhysical && pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass && !pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed) &&
        !(pPlayerPed->GetPedIntelligence()->GetTaskHold(false) && pPlayerPed->GetPedIntelligence()->GetTaskHold(false)->GetIsAnimPlaying()))
    {
        CAnimBlendAssocGroup* pAssocGroup = CAnimManager::GetAnimBlendAssoc(pPlayerPed->m_motionAnimGroup);
        if (!pPlayerPed->GetPlayerData()->m_bPlayerSprintDisabled && !g_surfaceInfos.CantSprintOn(pPlayerPed->m_LastMaterialToHaveBeenStandingOn) &&
            pAssocGroup->GetAnimation(ANIM_STD_RUN)->GetAnimHierarchy() != pAssocGroup->GetAnimation(ANIM_STD_RUNFAST)->GetAnimHierarchy())
        {
            if (pPlayerPed->ControlButtonSprint(SPRINT_ON_FOOT) >= 1.0f)
                pPlayerPed->m_eMoveState = PEDMOVE_SPRINT;
        }
        else if (pPad->GetSprint())
            pPlayerPed->m_eMoveState = PEDMOVE_RUN;
    }

    pPlayerPed->SetRealMoveAnim();

    const int16 nCamMode = pPlayerPed->GetAim().nMode;
    if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed) && !bMoveOnly)
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);

    if (!bMoveOnly && !pPlayerPed->m_nPedFlags.bIsInTheAir &&
        !CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY) && pPad->JumpJustDown() && !pPad->GetTarget() &&
        !pPlayerPed->m_pAttachToEntity &&
        !(nCamMode == CCam::MODE_SNIPER || nCamMode == CCam::MODE_ROCKETLAUNCHER || nCamMode == CCam::MODE_ROCKETLAUNCHER_HS || nCamMode == CCam::MODE_M16_1STPERSON ||
          nCamMode == CCam::MODE_HELICANNON_1STPERSON || nCamMode == CCam::MODE_CAMERA))
    {
        pPlayerPed->ClearWeaponTarget();
        if (pPlayerPed->GetPedIntelligence()->GetTaskActive() && pPlayerPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_JUMP)
            pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexJump(0), false);
    }

    pPlayerPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
}

bool CTaskSimplePlayerOnFoot::ProcessPed(CPed* pPed)
{
    CPlayerPed* pPlayerPed = (CPlayerPed*)pPed;
    if (pPlayerPed->GetPadFromPlayer())
    {
        bool bWasMoving = pPlayerPed->GetMoveState() >= PEDMOVE_WALK;
        if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW && pPlayerPed->GetPedIntelligence()->GetTaskFighting() &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentMove() == MATTACK_MOVING)
            bWasMoving = true;

        pPlayerPed->SetMoveState(PEDMOVE_STILL);

        if (pPlayerPed->m_nPedFlags.bIsDucking)
            PlayerControlDucked(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting() && !bWasMoving)
            PlayerControlFighter(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() && pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
                 !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
            PlayerControlZeldaWeapon(pPlayerPed);
        else
            PlayerControlZelda(pPlayerPed, false);

        ProcessPlayerWeapon(pPlayerPed);
    }
    m_nLastFrameProcessed = pPlayerPed->GetTickFrame();
    return false;
}

CTaskSimpleSwim::CTaskSimpleSwim(const CVector* pTargetPos, CPed* pTargetPed) :
    CTaskSimple(), m_bAddedIdleAnim(false), m_bAnimsReferenced(false), m_fControlSpeed(-1.0f), m_fDiveAngle(0.0f), m_fRollAngle(0.0f), m_vecTargetPos(0.0f, 0.0f, 0.0f),
    m_fPitchTorso(0.0f), m_fRollTorso(0.0f), m_fStopTimer(0.0f), m_fDiveSurfaceSpeed(0.0f), m_pClimbEnt(NULL), m_pTargetPed(pTargetPed), m_nSwimTimer(0)
{
    m_nSwimState = SWIM_IDLE;
    m_nSwimAnim = ANIM_STD_NUM;
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (m_pTargetPed)
        REGISTER_REFERENCE(m_pTargetPed, (CEntity**)&m_pTargetPed);
    m_pFxSys = NULL;
    m_playedDiveSplash = false;
    fDistanceOffset = 0.0f;
}

CTaskSimpleSwim::~CTaskSimpleSwim()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    if (m_pClimbEnt)
        m_pClimbEnt->CleanUpOldReference(&m_pClimbEnt);
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity**)&m_pTargetPed);
}

bool CTaskSimpleSwim::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        pPed->m_eMoveState = PEDMOVE_STILL;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        if (m_nSwimAnim != ANIM_STD_NUM)
        {
            CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_nSwimAnim);
            if (pAnim)
                pAnim->SetBlendDelta(-1000.0f);
        }
        pPed->RestoreHeadingRate();
    }
    else if (pEvent)
    {
        if (pEvent->GetEventPriority() >= E_PRIORITY_SCRIPT_COMMAND_SP || (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage*)pEvent)->HasKilledPed()))
        {
            DestroyFxSystem();
            return true;
        }
        return false;
    }
    else
        return false;
    DestroyFxSystem();
    return true;
}

bool CTaskSimpleSwim::ProcessPed(CPed* pPed)
{
    if (m_pClimbEnt)
    {
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        pPed->m_eMoveState = PEDMOVE_STILL;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        DestroyFxSystem();
        return true;
    }

    if (m_fStopTimer > SWIM_STOP_TIME || pPed->m_nPedFlags.bInVehicle)
    {
        CAnimBlendAssociation* pAnim = NULL;
        if (m_nSwimAnim != ANIM_STD_NUM)
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_nSwimAnim);
        AnimationId nAddAnimId = ANIM_STD_IDLE;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        pPed->m_eMoveState = PEDMOVE_STILL;
        if (pAnim)
        {
            if (pAnim->GetAnimId() == ANIM_STD_CLIMB_GRAB)
                pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            else
                pAnim->SetBlendDelta(-4.0f);

            if (m_nSwimAnim == ANIM_SWIM_BREAST)
            {
                nAddAnimId = ANIM_STD_WALK;
                pPed->m_eMoveStateAnim = PEDMOVE_WALK;
                pPed->m_eMoveState = PEDMOVE_WALK;
            }
            else if (m_nSwimAnim == ANIM_SWIM_CRAWL)
            {
                nAddAnimId = ANIM_STD_RUN;
                pPed->m_eMoveStateAnim = PEDMOVE_RUN;
                pPed->m_eMoveState = PEDMOVE_RUN;
            }
        }
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, nAddAnimId, 4.0f);
        pPed->RestoreHeadingRate();
        DestroyFxSystem();
        return true;
    }

    pPed->m_nPedFlags.bIsInTheAir = false;

    if (pPed->IsPlayer())
    {
        if (m_nSwimTimer > 0 && m_nSwimState != SWIM_UNDERWATER)
        {
            ProcessControlAI(pPed);
            if (m_nSwimTimer > CTimer::GetTimeElapsedInMilliseconds())
                m_nSwimTimer -= CTimer::GetTimeElapsedInMilliseconds();
            else
                m_nSwimTimer = 0;
            pPed->GetPlayerData()->m_moveBlendRatio = (m_vecTargetPos - pPed->GetPosition()).Magnitude2D();
            if (pPed->GetPlayerData()->m_moveBlendRatio < SWIM_PLAYER_TARGET_RANGE)
            {
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
                pPed->RestoreHeadingRate();
                DestroyFxSystem();
                return true;
            }
            if (pPed->GetPlayerData()->m_moveBlendRatio > 1.0)
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            ProcessControlInput((CPlayerPed*)pPed);
            m_nSwimTimer = 0;
        }

        bool bUnderWater = false;
        float fUseBreathRate = 1.0f;
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            bUnderWater = true;
            CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER);
            if (pAnim)
                fUseBreathRate = 1.0f + pAnim->GetSpeed() * pAnim->GetBlendAmount();
        }
        ((CPlayerPed*)pPed)->HandlePlayerBreath(bUnderWater, fUseBreathRate);

        // CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP
        if (m_bAddedIdleAnim && m_nSwimState != SWIM_UNDERWATER && pPed->GetPlayerData()->m_fBreath < (CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER) * 0.5f))
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP, 0, 1.0f, false, false, false);

        pPed->SetMoveState(PEDMOVE_NONE);
    }
    else
    {
        ProcessControlAI(pPed);
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            CPedDamageResponseCalculator damageResponseCalculator(NULL, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
            CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
            if (event.AffectsPed(pPed))
                damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            else
                event.GetDamageResponseData().SetDamageCalculated();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    ProcessSwimAnims(pPed);
    ProcessSwimmingResistance(pPed);
    ProcessEffects(pPed);
    return false;
}

// only idle and breast stroke can jump or dive (with the fire button), the mouse takes the keyboard's place, the
// pitch isn't inverted by a setting, and the roll and dive return at the same rate
void CTaskSimpleSwim::ProcessControlInput(CPlayerPed* pPlayerPed)
{
    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
    {
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        return;
    }

    CPad* pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2DStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown()) / PAD_STICK_RANGE;
    float moveBlendRatio = vec2DStickVector.Magnitude();

    if (m_nSwimState < SWIM_CRAWL)
    {
        if (pPad->JumpJustDown())
            m_nSwimState = SWIM_JUMP;
        else if (pPad->WeaponJustDown(pPlayerPed))
        {
            m_nSwimState = SWIM_DIVE;
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }

    switch (m_nSwimState)
    {
        case SWIM_DIVE:
            if (m_fDiveSurfaceSpeed > 0.0f)
                m_fDiveSurfaceSpeed = 0.0f;
            break;
        case SWIM_UNDERWATER:
            if (CCamera::m_bUseMouse3rdPerson)
            {
                const SPlayerAim aim = pPlayerPed->GetAim();
                CVector vecCamFront = aim.vecFront;
                if (aim.nLookDirection != LOOKING_FORWARD)
                {
                    vecCamFront *= -1.0f;
                    vecCamFront.z = 0.0f;
                }

                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFront.x, vecCamFront.y);

                vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
                if (vec2DStickVector.x > PI)
                    vec2DStickVector.x -= TWOPI;
                else if (vec2DStickVector.x < -PI)
                    vec2DStickVector.x += TWOPI;

                vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * SWIM_MOUSE_STICK_SCALE));

                m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
                m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

                float fCameraDiveAngle = CMaths::ASin(vecCamFront.z);
                vec2DStickVector.y = fCameraDiveAngle - m_fDiveAngle;

                vec2DStickVector.y = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.y * SWIM_MOUSE_STICK_SCALE));

                if (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y > 0.0f)
                    m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

                float fTorsoPitchAdd = vec2DStickVector.y;
                fTorsoPitchAdd += CLAMP(m_fRollAngle / SWIM_PITCHROLL_SCALE_MAX, -1.0f, 1.0f) * SWIM_TORSO_PITCH_RATE * vec2DStickVector.x;
                fTorsoPitchAdd = CLAMP(fTorsoPitchAdd, -1.0f, 1.0f);
                m_fPitchTorso += CTimer::GetTimeStep() * SWIM_TORSO_PITCH_RATE * fTorsoPitchAdd;
            }
            else if (moveBlendRatio > 0.0f)
            {
                vec2DStickVector /= moveBlendRatio;

                pPlayerPed->m_fDesiredHeading += CTimer::GetTimeStep() * SWIM_HEADING_RATE * vec2DStickVector.x;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
                m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

                if (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y > 0.0f)
                    m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

                float fTorsoPitchAdd = vec2DStickVector.y;
                fTorsoPitchAdd += CLAMP(m_fRollAngle / SWIM_PITCHROLL_SCALE_MAX, -1.0f, 1.0f) * SWIM_TORSO_PITCH_RATE * vec2DStickVector.x;
                fTorsoPitchAdd = CLAMP(fTorsoPitchAdd, -1.0f, 1.0f);
                m_fPitchTorso += CTimer::GetTimeStep() * SWIM_TORSO_PITCH_RATE * fTorsoPitchAdd;
            }

            m_fDiveAngle += CTimer::GetTimeStep() * SWIM_DIVE_GO_VERT;

            m_fDiveAngle = CLAMP(m_fDiveAngle, -SWIM_MAX_DIVE_ANGLE * PI / 180.0f, SWIM_MAX_DIVE_ANGLE * PI / 180.0f);

            if (pPlayerPed->GetPlayerData()->m_fSprintEnergy <= 0.0f)
                pPlayerPed->GetPlayerData()->m_fSprintEnergy = SWIM_UWATER_MIN_SPRINT_ENERGY;

            pPlayerPed->ControlButtonSprint(SPRINT_UNDER_WATER);
            break;
        case SWIM_IDLE:
        case SWIM_BREAST:
        case SWIM_CRAWL:
        {
            if (CCamera::m_bUseMouse3rdPerson)
            {
                const SPlayerAim aim = pPlayerPed->GetAim();
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-aim.vecFront.x, aim.vecFront.y);
                if (aim.nLookDirection != LOOKING_FORWARD)
                {
                    pPlayerPed->m_fDesiredHeading += PI;
                    if (pPlayerPed->m_fDesiredHeading > PI)
                        pPlayerPed->m_fDesiredHeading -= TWOPI;
                }

                moveBlendRatio = -vec2DStickVector.y;

                float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
                if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                    pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
                else
                    pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;

                vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
                if (vec2DStickVector.x > PI)
                    vec2DStickVector.x -= TWOPI;
                else if (vec2DStickVector.x < -PI)
                    vec2DStickVector.x += TWOPI;

                vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * SWIM_MOUSE_STICK_SCALE));
            }
            else if (moveBlendRatio > 0.0f)
            {
                pPlayerPed->m_fDesiredHeading += CTimer::GetTimeStep() * SWIM_HEADING_RATE * vec2DStickVector.x;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                if (m_nSwimState == SWIM_IDLE)
                    moveBlendRatio = -vec2DStickVector.y;
                else if (vec2DStickVector.y > 0.0f)
                    moveBlendRatio -= vec2DStickVector.y;

                if (moveBlendRatio < 0.0f)
                    moveBlendRatio = 0.0f;

                float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
                if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                    pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
                else
                    pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
            }
            else
            {
                if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > 0.0f)
                    pPlayerPed->GetPlayerData()->m_moveBlendRatio = MAX(0.0f, pPlayerPed->GetPlayerData()->m_moveBlendRatio - SWIM_MOVE_BLEND_FALL_OFF * CTimer::GetTimeStep());
            }

            m_fRollTorso += CTimer::GetTimeStep() * SURFACE_TORSO_ROLL_RATE * vec2DStickVector.x;
            if (m_nSwimState == SWIM_CRAWL)
                m_fRollAngle += CTimer::GetTimeStep() * SURFACE_ROLL_RATE * vec2DStickVector.x;
            else if (m_nSwimState == SWIM_BREAST)
                m_fPitchTorso += CMaths::Abs(vec2DStickVector.x) * CTimer::GetTimeStep() * SURFACE_TORSO_PITCH_RATE;

            if (m_nSwimState == SWIM_CRAWL)
            {
                float fWaterZ1 = 0.0f, fWaterZ2 = 0.0f;
                CVector vec1 = pPlayerPed->GetPosition() + pPlayerPed->GetMatrix().GetForward();
                CVector vec2 = pPlayerPed->GetPosition() - pPlayerPed->GetMatrix().GetForward();
                if (CWaterLevel::GetWaterLevel(vec1.x, vec1.y, vec1.z, &fWaterZ1, true, NULL) && CWaterLevel::GetWaterLevel(vec2.x, vec2.y, vec2.z, &fWaterZ2, true, NULL))
                    m_fDiveAngle = CMaths::ATan2(fWaterZ1 - fWaterZ2, 2.0f) * SURFACE_DIVE_ANGLE_MULT;
            }

            if (pPlayerPed->ControlButtonSprint(SPRINT_ON_WATER) >= 1.0f)
                m_nSwimState = SWIM_CRAWL;
            else if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > SWIM_BREAST_MIN_MOVE_BLEND)
                m_nSwimState = SWIM_BREAST;
            else
                m_nSwimState = SWIM_IDLE;
            break;
        }
    }

    float fReturnRate = 0.95f;
    if (m_nSwimState != SWIM_UNDERWATER && m_nSwimState != SWIM_CRAWL)
        fReturnRate = SWIM_TRANSITION_RETURN_RATE;
    else
        fReturnRate = SWIM_ROLL_RETURN_RATE;

    if (m_fRollAngle > SWIM_MIN_RETURN_ANGLE || m_fRollAngle < -SWIM_MIN_RETURN_ANGLE)
        m_fRollAngle *= CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
    else
        m_fRollAngle = 0.0f;

    if (m_nSwimState != SWIM_UNDERWATER && m_nSwimState != SWIM_CRAWL)
    {
        if (m_fDiveAngle > SWIM_MIN_RETURN_ANGLE || m_fDiveAngle < -SWIM_MIN_RETURN_ANGLE)
            m_fDiveAngle *= CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
        else
            m_fDiveAngle = 0.0f;
    }

    if (m_nSwimState != SWIM_DIVE && m_nSwimState != SWIM_JUMP)
        fReturnRate = SWIM_TORSO_RETURN_RATE;
    else
        fReturnRate = SWIM_TRANSITION_RETURN_RATE;

    if (m_fRollTorso > SWIM_MIN_RETURN_ANGLE || m_fRollTorso < -SWIM_MIN_RETURN_ANGLE || m_fPitchTorso > SWIM_MIN_RETURN_ANGLE || m_fPitchTorso < -SWIM_MIN_RETURN_ANGLE)
    {
        fReturnRate = CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
        m_fRollTorso *= fReturnRate;
        m_fPitchTorso *= fReturnRate;
    }
    else
    {
        m_fRollTorso = 0.0f;
        m_fPitchTorso = 0.0f;
    }

    if (m_nSwimState == SWIM_BREAST)
        pPlayerPed->HandleSprintEnergy(false, SWIM_BREAST_SPRINT_RECOVER_RATE);
    else if (m_nSwimState != SWIM_CRAWL)
        pPlayerPed->HandleSprintEnergy(false, 1.0f);
}

void CTaskSimpleSwim::ProcessControlAI(CPed* pPed)
{
    m_nSwimState = SWIM_IDLE;
    if (m_pTargetPed)
    {
        CVector vecDirn = m_pTargetPed->GetPosition() - pPed->GetPosition();
        vecDirn.Normalise();
        if (fDistanceOffset == 0.0f)
            fDistanceOffset = (CGeneral::GetRandomNumber() & SWIM_FOLLOW_DIST_RANDOM_MASK) * SWIM_FOLLOW_DIST_STEP + SWIM_FOLLOW_DIST_MIN;
        m_vecTargetPos = m_pTargetPed->GetPosition() - fDistanceOffset * vecDirn;
    }

    if (m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f || m_vecTargetPos.z != 0.0f)
    {
        pPed->m_fDesiredHeading = CMaths::ATan2(-(m_vecTargetPos - pPed->GetPosition()).x, (m_vecTargetPos - pPed->GetPosition()).y);
        float fTargetRange = SWIM_AI_TARGET_RANGE;
        if (pPed->IsPlayer())
            fTargetRange = SWIM_PLAYER_TARGET_RANGE;
        if ((m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > fTargetRange)
        {
            m_nSwimState = SWIM_BREAST;
            if (m_fControlSpeed > 1.0f && (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > SWIM_AI_CRAWL_DIST)
                m_nSwimState = SWIM_CRAWL;
        }
    }

    if (m_pTargetPed && m_pTargetPed->GetIsStanding() && !m_pTargetPed->m_nPhysicalFlags.bIsInWater)
    {
        if (((pPed->GetTickFrame() + pPed->RandomSeed + SWIM_CLIMB_TEST_FRAME_OFFSET) & SWIM_CLIMB_TEST_FRAME_MASK) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }
    else if (pPed->m_nPedFlags.bCanClimbOntoBoat && !m_pTargetPed->m_nPhysicalFlags.bIsInWater && (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() < SWIM_CLIMB_ONTO_BOAT_DIST)
    {
        if (((pPed->GetTickFrame() + pPed->RandomSeed + SWIM_CLIMB_TEST_FRAME_OFFSET) & SWIM_CLIMB_TEST_FRAME_MASK) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }

    m_fRollTorso = 0.0f;
    m_fPitchTorso = 0.0f;
    static const float SWIM_AI_PED_MOVESPEED_MULT = 0.5f;
    if (!pPed->IsPlayer() && m_fControlSpeed < 0.0f)
        pPed->m_extractedVelocity *= SWIM_AI_PED_MOVESPEED_MULT;
}

void CTaskSimpleSwim::ProcessSwimAnims(CPed* pPed)
{
    CAnimBlendAssociation* pIdle = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_IDLE_SWIM);
    if (!m_bAddedIdleAnim)
    {
        if (pIdle == NULL)
            pIdle = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);
        if (pIdle && pIdle->GetBlendAmount() >= 1.0f)
            m_bAddedIdleAnim = true;
        RpAnimBlendClumpSetBlendDeltas((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL, -8.0f);
        if (pPed->GetWeapon()->m_pWeaponFxSys)
        {
            pPed->GetWeapon()->m_pWeaponFxSys->Kill();
            pPed->GetWeapon()->m_pWeaponFxSys = NULL;
        }
        float fWaterZPos = 0.0f;
        if (pPed->IsPlayer() && m_nSwimState == SWIM_IDLE &&
            CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &fWaterZPos, true, NULL))
        {
            if (pPed->GetPosition().z < fWaterZPos - SWIM_START_UWATER_DEPTH)
                m_nSwimState = SWIM_UNDERWATER;
        }
    }
    else if (pIdle && pIdle->GetBlendAmount() < 1.0f && pIdle->GetBlendDelta() <= 0.0f)
        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);

    if (!m_bAnimsReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(ANIM_SWIM_PED));
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        if (pAnimBlock->m_loaded != true)
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
    }

    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
        return;

    CAnimBlendAssociation* pAnim;
    switch (m_nSwimState)
    {
        case SWIM_JUMP:
            if (m_nSwimAnim == ANIM_SWIM_JUMP)
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_JUMP);
                if (pAnim)
                {
                    if (pAnim->GetCurrentTime() + pAnim->GetTimeStep() >= pAnim->GetTotalTime() * SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM)
                    {
                        pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB, 8.0f);
                        pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                        m_nSwimAnim = ANIM_STD_CLIMB_GRAB;
                    }
                }
                else
                    m_nSwimState = SWIM_IDLE;
            }
            else if (m_nSwimAnim == ANIM_STD_CLIMB_GRAB)
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
                if (pAnim)
                {
                    float fWaterZPos = 0.0f;
                    if (CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &fWaterZPos, true, NULL) &&
                        fWaterZPos > pPed->GetPosition().z + SWIM_CLIMB_GRAB_MAX_DEPTH)
                        m_nSwimState = SWIM_IDLE;
                }
                else
                    m_nSwimState = SWIM_IDLE;
            }
            else
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_JUMP, 8.0f);
                m_nSwimAnim = ANIM_SWIM_JUMP;
                pPed->m_vecMoveSpeed.z = SWIM_JUMP_LAUNCH_FORCE / pPed->m_fMass;
                m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);
                if (m_pClimbEnt)
                    REGISTER_REFERENCE(m_pClimbEnt, &m_pClimbEnt);
            }
            break;
        case SWIM_DIVE:
            if (m_nSwimAnim != ANIM_SWIM_DIVE)
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_DIVE, 8.0f);
                m_nSwimAnim = ANIM_SWIM_DIVE;
            }
            else
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_DIVE);
                if (pAnim)
                {
                    if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                        m_nSwimState = SWIM_UNDERWATER;
                }
                else
                    m_nSwimState = SWIM_IDLE;
            }
            break;
        case SWIM_UNDERWATER:
            if ((m_nSwimAnim != ANIM_SWIM_UWATER && m_nSwimAnim != ANIM_SWIM_UWATER_IDLE) || m_fDiveSurfaceSpeed < 0.0f)
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER);
                if (pAnim == NULL)
                {
                    CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER, 1000.0f);
                    if (m_nSwimAnim == ANIM_STD_IDLE_SWIM || m_nSwimAnim == ANIM_STD_NUM)
                        m_fDiveSurfaceSpeed = -SWIM_DIVE_FROM_IDLE_SPEED;
                    else
                        m_fDiveSurfaceSpeed = -SWIM_DIVE_FROM_STROKE_SPEED;
                    m_nSwimAnim = ANIM_SWIM_UWATER;
                }
                else if (m_fDiveSurfaceSpeed < 0.0f && pAnim->GetBlendAmount() >= SWIM_UWATER_BLENDED_IN)
                {
                    if (m_fDiveSurfaceSpeed <= -SWIM_DIVE_FROM_IDLE_SPEED)
                        m_fDiveAngle = SWIM_MAX_DIVE_ANGLE * PI / 180.0f;
                    else
                        m_fDiveAngle = DEGTORAD(SWIM_DIVE_UNDER_ANGLE);
                    m_fDiveSurfaceSpeed = 0.0f;
                }
            }
            else
            {
                if (pPed->GetPlayerData() && ((CPlayerPed*)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER) >= 1.0f)
                {
                    pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER);
                    if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                        pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER, 4.0f);
                    if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                    {
                        pAnim->Start(0.0f);
                        pAnim->SetSpeed(CMaths::Max(SWIM_UWATER_MIN_ANIM_SPEED, ((CPlayerPed*)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER)));
                    }
                    m_nSwimAnim = ANIM_SWIM_UWATER;
                }
                else
                {
                    pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE);
                    if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                        CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER_IDLE, 4.0f);
                    m_nSwimAnim = ANIM_SWIM_UWATER_IDLE;
                }
            }
            break;
        case SWIM_BREAST:
            if (m_nSwimAnim != ANIM_SWIM_BREAST)
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_BREAST, 2.0f);
                m_nSwimAnim = ANIM_SWIM_BREAST;
            }
            else
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_BREAST);
                if (pAnim)
                {
                    if (pPed->IsPlayer())
                        pAnim->SetSpeed(pPed->GetPlayerData()->m_moveBlendRatio);
                    else if (m_fControlSpeed > 0.0f && m_fControlSpeed <= 1.0f)
                        pAnim->SetSpeed(m_fControlSpeed);
                }
                else
                    m_nSwimState = SWIM_IDLE;
            }
            break;
        case SWIM_CRAWL:
            if (m_nSwimAnim != ANIM_SWIM_CRAWL)
            {
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_CRAWL, 2.0f);
                m_nSwimAnim = ANIM_SWIM_CRAWL;
            }
            else
            {
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
                if (pAnim)
                {
                    if (pPed->GetPlayerData())
                        pAnim->SetSpeed(CMaths::Max(1.0f, ((CPlayerPed*)pPed)->GetButtonSprintResults(SPRINT_ON_WATER)));
                    else if (m_fControlSpeed > 1.0f)
                        pAnim->SetSpeed(CMaths::Min(SWIM_AI_CRAWL_MAX_ANIM_SPEED, m_fControlSpeed - 1.0f));
                }
                else
                    m_nSwimState = SWIM_IDLE;
            }
            break;
        case SWIM_IDLE:
            if (m_nSwimAnim != ANIM_STD_IDLE_SWIM)
            {
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_BREAST)))
                    pAnim->SetBlendDelta(-1.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_CRAWL)))
                    pAnim->SetBlendDelta(-1.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_DIVE)))
                    pAnim->SetBlendDelta(-4.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER)))
                    pAnim->SetBlendDelta(-2.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE)))
                    pAnim->SetBlendDelta(-2.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_JUMP)))
                    pAnim->SetBlendDelta(-4.0f);
                if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB)))
                    pAnim->SetBlendDelta(-4.0f);
                m_nSwimAnim = ANIM_STD_IDLE_SWIM;
            }
            break;
    }
}

void CTaskSimpleSwim::ProcessSwimmingResistance(CPed* pPed)
{
    CVector vecNewSpeed(0.0f, 0.0f, 0.0f);
    float fHeightBelowWater = -1.0f;
    CAnimBlendAssociation* pAnim;

    // the extracted velocity isn't divided by the time step
    // the frame's anim offset as a 30 fps frame's, so the strokes are as strong at any frame rate
    CVector2D vecExtracted = pPed->m_extractedVelocity / CTimer::GetTimeStepRatio30();
    switch (m_nSwimState)
    {
        case SWIM_IDLE:
        case SWIM_BREAST:
        case SWIM_CRAWL:
        {
            CAnimBlendAssociation* pBreast = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_BREAST);
            CAnimBlendAssociation* pCrawl = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
            float fIdleBlend = 1.0f;
            fHeightBelowWater = 0.0f;
            if (pBreast)
            {
                fHeightBelowWater = pBreast->GetBlendAmount() * SWIM_BREAST_HEIGHT_BELOW_WATER;
                fIdleBlend -= pBreast->GetBlendAmount();
            }
            if (pCrawl)
            {
                fHeightBelowWater += SWIM_CRAWL_HEIGHT_BELOW_WATER * pCrawl->GetBlendAmount();
                fIdleBlend -= pCrawl->GetBlendAmount();
            }
            fHeightBelowWater += CMaths::Max(0.0f, fIdleBlend) * SWIM_IDLE_HEIGHT_BELOW_WATER;
            vecNewSpeed += pPed->GetMatrix().GetRight() * vecExtracted.x;
            vecNewSpeed += pPed->GetMatrix().GetForward() * vecExtracted.y;
            break;
        }
        case SWIM_JUMP:
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (pAnim == NULL)
                pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_JUMP);
            if (pAnim && pAnim->GetCurrentTime() < pAnim->GetTotalTime() && (pAnim->GetBlendAmount() >= 1.0f || pAnim->GetBlendDelta() > 0.0f))
                pPed->ApplyMoveForce(0.0f, 0.0f, PHYSICAL_GRAVITY * SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE * pPed->m_fMass * CTimer::GetTimeStep());
            return;
        case SWIM_DIVE:
            vecNewSpeed += pPed->GetMatrix().GetRight() * vecExtracted.x;
            vecNewSpeed += pPed->GetMatrix().GetForward() * vecExtracted.y;
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_SWIM_DIVE);
            if (pAnim)
                vecNewSpeed.z = pAnim->GetCurrentTime() / pAnim->GetTotalTime() * -SWIM_DIVE_SINK_SPEED;
            break;
        case SWIM_UNDERWATER:
            vecNewSpeed += pPed->GetMatrix().GetRight() * vecExtracted.x;
            vecNewSpeed += CMaths::Cos(m_fDiveAngle) * pPed->GetMatrix().GetForward() * vecExtracted.y;
            vecNewSpeed.z += vecExtracted.y * CMaths::Sin(m_fDiveAngle);
            vecNewSpeed.z += SWIM_UWATER_FLOAT_UP;
            break;
    }

    float fResistance = CMaths::Pow(SWIM_WATER_RESISTANCE_BASE, CTimer::GetTimeStep());
    pPed->m_vecMoveSpeed = fResistance * pPed->m_vecMoveSpeed + (1.0f - fResistance) * vecNewSpeed;
    CVector vecNewPos = pPed->GetPosition() + pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
    float fWaterZPos = 0.0f;
    // the per-frame surfacing decay as at 30 fps
    float fSurfaceSpeedDecay = CMaths::Pow(SWIM_SURFACE_SPEED_DECAY, CTimer::GetTimeStepRatio30());
    if (CWaterLevel::GetWaterLevel(vecNewPos.x, vecNewPos.y, pPed->GetPosition().z, &fWaterZPos, true, NULL))
    {
        if (m_nSwimState == SWIM_UNDERWATER && !(m_fDiveSurfaceSpeed < 0.0f))
        {
            // by the head, not the root: buoyancy holds an upright ped with its root below the surfacing height
            float fHeadZ = pPed->GetPosition().z + SWIM_HEAD_ABOVE_ROOT * CMaths::Sin(m_fDiveAngle);
            if (fWaterZPos < fHeadZ + SWIM_SURFACE_UWATER_HEIGHT && m_fDiveAngle > PI / 4.0f)
            {
                m_nSwimState = SWIM_IDLE;
                m_fDiveSurfaceSpeed = 0.0f;
            }
            else if (m_fDiveAngle < 0.0f)
            {
                float fFootPos = -CMaths::Sin(m_fDiveAngle) + pPed->GetPosition().z;
                if (fWaterZPos < fFootPos + SWIM_SURFACE_UWATER_HEIGHT)
                {
                    m_fDiveSurfaceSpeed += CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT;
                    if (m_fDiveSurfaceSpeed > SWIM_SURFACE_ROT_CAP)
                        m_fDiveSurfaceSpeed = SWIM_SURFACE_ROT_CAP;
                }
                else if (m_fDiveSurfaceSpeed > SWIM_SURFACE_SPEED_MIN)
                    m_fDiveSurfaceSpeed *= fSurfaceSpeedDecay;
                else
                    m_fDiveSurfaceSpeed = 0.0f;
                m_fDiveAngle += CTimer::GetTimeStep() * m_fDiveSurfaceSpeed;
            }
            else if (fWaterZPos < pPed->GetPosition().z + SWIM_SURFACE_UWATER_HEIGHT)
            {
                float fHalfCap = SWIM_SURFACE_ROT_CAP * 0.5f;
                if (m_fDiveSurfaceSpeed > fHalfCap)
                    m_fDiveSurfaceSpeed *= fSurfaceSpeedDecay;
                if (m_fDiveSurfaceSpeed < fHalfCap)
                    m_fDiveSurfaceSpeed = CMaths::Min(fHalfCap, m_fDiveSurfaceSpeed + CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT);
                m_fDiveAngle += CTimer::GetTimeStep() * m_fDiveSurfaceSpeed;
                fHeightBelowWater =
                    (SWIM_IDLE_HEIGHT_BELOW_WATER - SWIM_CRAWL_HEIGHT_BELOW_WATER) * (m_fDiveAngle / (PI / 4.0f)) * SWIM_SURFACING_HEIGHT_FRAC + SWIM_CRAWL_HEIGHT_BELOW_WATER;
            }
            else if (m_fDiveSurfaceSpeed > SWIM_SURFACE_SPEED_MIN)
                m_fDiveSurfaceSpeed *= fSurfaceSpeedDecay;
            else
                m_fDiveSurfaceSpeed = 0.0f;
        }

        if (fHeightBelowWater > 0.0f)
        {
            fWaterZPos -= fHeightBelowWater + pPed->GetPosition().z;
            float fReqZSpeed = fWaterZPos / CTimer::GetTimeStep();
            // the speed cap at its 30 fps value, as at 30 fps
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_SPEED_LIMIT * TIMER_STEP_AT_30FPS, CMaths::Min(SWIM_BUOYANCY_BOB_SPEED_LIMIT * TIMER_STEP_AT_30FPS, fReqZSpeed));
            fReqZSpeed -= pPed->m_vecMoveSpeed.z;
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(), CMaths::Min(SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(), fReqZSpeed));
            pPed->m_vecMoveSpeed.z += fReqZSpeed;
        }
    }

    if (pPed->GetPosition().z < -SWIM_MAX_DEPTH)
    {
        pPed->GetPosition().z = -SWIM_MAX_DEPTH;
        pPed->m_vecMoveSpeed.z = CMaths::Max(0.0f, pPed->m_vecMoveSpeed.z);
    }
}

void CTaskSimpleSwim::ApplyRollAndPitch(CPed* pPed)
{
    LimbOrientation torso;
    torso.yaw = m_fRollTorso;
    torso.pitch = m_fPitchTorso;
    pPed->m_ik.RotateTorso(pPed->m_aPedFrames[PED_TORSO], torso, false);

    CMatrix bodyMat(pPed->GetRwMatrix(), false);
    CMatrix rotMat;
    rotMat.SetTranslate(0.0f, 0.0f, 0.0f);
    rotMat.RotateY(m_fRollAngle);
    rotMat.RotateX(m_fDiveAngle);
    bodyMat *= rotMat;
    bodyMat.UpdateRW();
    pPed->UpdateRwFrame();
}

void CTaskSimpleSwim::CreateFxSystem(CPed* pPed, rw::Matrix* pMat)
{
    CVector offset(0.0f, 0.0f, 0.0f);
    m_pFxSys = g_fxMan.CreateFxSystem("water_ripples", &offset, pMat, false);
    if (m_pFxSys)
    {
        m_pFxSys->CopyParentMatrix();
        m_pFxSys->Play();
    }
}

void CTaskSimpleSwim::DestroyFxSystem()
{
    if (m_pFxSys)
    {
        m_pFxSys->Kill();
        m_pFxSys = NULL;
    }
}

// the wake and the bubbles aren't held back
void CTaskSimpleSwim::ProcessEffects(CPed* pPed)
{
    CVector ripplePos = pPed->GetPosition() + SWIM_RIPPLE_FWD_OFFSET * pPed->GetForward();
    if (pPed->GetPlayerData())
        ripplePos.z = pPed->GetPlayerData()->m_waterHeight;
    else
        ripplePos.z += SWIM_AI_RIPPLE_HEIGHT;

    if (m_nSwimState == SWIM_IDLE)
    {
        rw::Matrix* pMat = rw::Matrix::create();
        pMat->pos.x = ripplePos.x;
        pMat->pos.y = ripplePos.y;
        pMat->pos.z = ripplePos.z;
        pMat->update();
        if (m_pFxSys == NULL)
            CreateFxSystem(pPed, pMat);
        if (m_pFxSys)
        {
            m_pFxSys->SetMatrix(pMat);
            m_pFxSys->SetLocalParticles(true);
        }
        pMat->destroy();
    }
    else
        DestroyFxSystem();

    if (m_nSwimState != SWIM_DIVE)
        m_playedDiveSplash = false;
    // the wake, stroke splashes and bubbles at the 30 fps rate, as at 30 fps
    bool bEffectsTick = CTimer::GetTicks30() > 0;
    {
        if (m_nSwimState == SWIM_BREAST || m_nSwimState == SWIM_CRAWL)
        {
            CVector forward = pPed->GetMatrix().GetForward();
            float angle = CMaths::GetAngleBetweenPoints(forward.x, forward.y, 0.0f, 0.0f);
            angle = CMaths::LimitAngle(angle) + 180.0f;
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, SWIM_WAKE_ALPHA, SWIM_WAKE_SIZE, 0.0f, SWIM_WAKE_LIFE);
            CVector vel(0.0f, 0.0f, 0.0f);
            if (bEffectsTick)
                g_fx.m_fxSysWake->AddParticle(&ripplePos, &vel, 0.0f, &fxMults, angle, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_WAKE, 0.0f, 1.0f, NULL, 0, 0, 0);

            if (m_nSwimState == SWIM_CRAWL && bEffectsTick)
            {
                rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->GetRwObject());
                int32 boneId = pHierarchy->getIndex(BONETAG_R_HAND);
                rw::V3d* pRHandPos = &pHierarchy->matrices[boneId].pos;
                boneId = pHierarchy->getIndex(BONETAG_L_HAND);
                rw::V3d* pLHandPos = &pHierarchy->matrices[boneId].pos;
                boneId = pHierarchy->getIndex(BONETAG_R_FOOT);
                rw::V3d* pRFootPos = &pHierarchy->matrices[boneId].pos;
                boneId = pHierarchy->getIndex(BONETAG_L_FOOT);
                rw::V3d* pLFootPos = &pHierarchy->matrices[boneId].pos;

                float pedZ = pPed->GetPosition().z;
                if (CMaths::Abs(pRHandPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c* fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
                    }
                }
                if (CMaths::Abs(pLHandPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c* fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
                    }
                }
                if (CMaths::Abs(pRFootPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c* fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
                    }
                }
                if (CMaths::Abs(pLFootPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c* fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
                    }
                }
            }
        }
        else if (m_nSwimState == SWIM_DIVE)
        {
            if (!m_playedDiveSplash)
            {
                CVector splashPos = ripplePos;
                g_fx.TriggerWaterSplash(splashPos);
                m_playedDiveSplash = true;
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_DIVE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
        }
        else if (m_nSwimState == SWIM_UNDERWATER)
        {
            int32 chance = SWIM_AI_BUBBLE_CHANCE;
            if (pPed->IsPlayer())
            {
                float fBreathRatio = pPed->GetPlayerData()->m_fBreath / CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
                chance = (100.0f - fBreathRatio * 100.0f) / SWIM_PLAYER_BUBBLE_CHANCE_DIV;
            }
            if (bEffectsTick && CGeneral::GetRandomNumberInRange(0, 100) < chance)
            {
                rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
                // node 3 of the skin hierarchy: the head (headPos), by index, not through RpHAnimIDGetIndex
                rw::Matrix* pNodeMatrix = &pHierarchy->matrices[SWIM_BUBBLE_NODE];
                CVector headPos(pNodeMatrix->pos);
                static FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, SWIM_BUBBLE_ALPHA, SWIM_BUBBLE_SIZE, 0.0f, SWIM_BUBBLE_LIFE);
                CVector vel(0.0f, 0.0f, SWIM_BUBBLE_RISE_SPEED);
                g_fx.m_fxSysBubble->AddParticle(&headPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}
