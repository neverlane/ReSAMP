#include "PedParachute.h"

#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioEvents.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Scripts/Commands.h"
#include "../Vehicles/Train.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Objects/Object.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "Events/Events.h"
#include "Input/Pad.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PedTaskRecord.h"
#include "PlayerPed.h"
#include "Tasks/TaskAnims.h"
#include "Tasks/TaskBasic.h"
#include "Tasks/TaskTypes.h"

// main.scm's tuning globals
#define PARACHUTE_FLOAT_SPEED 5.0f        // $1500
#define PARACHUTE_SINK_SPEED -5.0f        // $1501
#define PARACHUTE_DECEL_SINK_SPEED -1.5f  // $1503
#define PARACHUTE_SKYDIVE_MAX_FALL -30.0f // $1504
#define PARACHUTE_SKYDIVE_SPEED 32.0f     // $1505
#define PARACHUTE_SKYDIVE_DRIFT_Y 0.0f    // $1506

#define PARACHUTE_STICK_DEADZONE 40
#define PARACHUTE_ANIM_BLOCK "PARACHUTE"
// the script's -1000, -1000, -1000: a frontend sound
static CVector ParachuteFrontendSoundPos(-1000.0f, -1000.0f, -1000.0f);

CPedParachute CPedParachute::ms_aParachutes[MAX_PARACHUTES];

// shared streaming refs, so one ped's cleanup doesn't unload what another (or a script) still uses
struct CParachuteResource
{
    int32 m_index;
    int32 m_users;
    bool m_bOwned;

    void Request(int32 flags)
    {
        if (m_users++ == 0)
            m_bOwned = !(CStreaming::GetModelFlags(m_index) & STRFLAG_MISSION_REQUIRED);
        CStreaming::RequestModel(m_index, flags);
    }
    void Release()
    {
        if (m_users > 0 && --m_users == 0 && m_bOwned)
            CStreaming::SetMissionDoesntRequireModel(m_index);
    }
};

static CParachuteResource gChuteModel = {MODEL_PARACHUTE, 0, false};
static CParachuteResource gChuteAnims = {-1, 0, false};

static int32 GetParachuteAnimBlockIndex()
{
    return CAnimManager::GetAnimationBlockIndex(PARACHUTE_ANIM_BLOCK);
}

static bool HaveParachuteAnimsLoaded()
{
    CAnimBlock* pBlock = CAnimManager::GetAnimationBlock(PARACHUTE_ANIM_BLOCK);
    return pBlock && pBlock->m_loaded;
}

static bool IsPedDeadForScript(CPed* pPed)
{
    return pPed->GetPedState() == PED_DEAD || pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DIE_BY_STEALTH;
}

static bool HasParachuteWeapon(CPed* pPed)
{
    for (int32 i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (pPed->m_WeaponSlots[i].m_eWeaponType == WEAPONTYPE_PARACHUTE)
            return true;
    }
    return false;
}

// IS_CHAR_IN_AIR
static bool IsPedInAir(CPed* pPed)
{
    if (pPed->m_nPedFlags.bIsInTheAir)
        return true;
    if (!pPed->m_nPedFlags.bIsStanding && (pPed->m_nPedFlags.bKnockedUpIntoAir || pPed->m_nPedFlags.bKnockedOffBike))
    {
        CTask* pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
            return true;
    }
    return false;
}

// GET_CHAR_HEIGHT_ABOVE_GROUND
static float GetHeightAboveGround(CPed* pPed)
{
    const CVector& pos = pPed->GetPosition();
    return pos.z - CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z, NULL, NULL);
}

// GET_CHAR_VELOCITY, in units a second
static CVector GetPedVelocity(CPed* pPed)
{
    return pPed->GetMoveSpeed() * TIMER_STEPS_PER_SECOND;
}

// the script ran its eases and turns once a frame, tuned at 30 fps: this frame's share of a 30 fps frame
static float GetParachuteStep30()
{
    return CTimer::GetTimeStepRatio30();
}

// the share k of a gap a 30 fps frame closes, compounded over this frame
static float GetParachuteEase30(float k)
{
    return 1.0f - CMaths::Pow(1.0f - k, GetParachuteStep30());
}

// the else branch of CRunningScript::GivePedScriptedTask, so GET_SCRIPT_TASK_STATUS-style checks still work
static void GiveParachuteTask(CPed* pPed, CTask* pTask, int32 command)
{
    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
    CEvent* pEvent = pPed->GetPedIntelligence()->AddEvent(event, false);
    if (pEvent)
    {
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, command, (const CEventScriptCommand*)pEvent);
    }
}

// TASK_PLAY_ANIM_NON_INTERRUPTABLE's task (CRunningScript::PlayAnimScriptCommand)
static CTask* CreateNamedAnimTask(const char* pAnim, const char* pBlock, float blend, bool bLoop, bool bLockX, bool bLockY, bool bHoldLastFrame, int32 time, bool bInSequence)
{
    int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop || (time > 0 && !bHoldLastFrame))
        flags |= ABA_FLAG_ISLOOPED;
    if (bLockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (bLockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!bHoldLastFrame)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    return new CTaskSimpleRunNamedAnim(pAnim, pBlock, flags, blend, time > 0 ? time : -1, true, bInSequence, false, false);
}

static void PlayPedAnim(CPed* pPed, const char* pAnim, const char* pBlock, float blend, bool bLoop, bool bLockX, bool bLockY, bool bHoldLastFrame, int32 time)
{
    GiveParachuteTask(pPed, CreateNamedAnimTask(pAnim, pBlock, blend, bLoop, bLockX, bLockY, bHoldLastFrame, time, false), COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
}

// GET_SCRIPT_TASK_STATUS ped TASK_PLAY_ANIM_NON_INTERRUPTABLE == 7
static bool HasPedAnimTaskFinished(CPed* pPed)
{
    int32 status = CPedScriptedTaskRecord::GetStatus(pPed, COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
    if (status == -1)
        status = CPedScriptedTaskRecordData::MAX_NUM_STAGES;
    return status == CPedScriptedTaskRecordData::MAX_NUM_STAGES;
}

// PLAY_OBJECT_ANIM
static void PlayObjectAnim(CObject* pObj, const char* pAnim, float blend, bool bLoop, bool bHoldLastFrame)
{
    if (!pObj || !pObj->m_pRwObject)
        return;
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock(PARACHUTE_ANIM_BLOCK);
    CAnimBlendHierarchy* pHier = CAnimManager::GetAnimation(pAnim, pAnimBlock);
    if (!pHier)
        return;
    int32 flags = 0;
    if (bLoop)
        flags |= ABA_FLAG_ISLOOPED;
    if (!bHoldLastFrame)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    if (!RpAnimBlendClumpIsInitialized((rw::Clump*)pObj->m_pRwObject))
        RpAnimBlendClumpInit((rw::Clump*)pObj->GetRwObject());
    CAnimManager::BlendAnimation((rw::Clump*)pObj->m_pRwObject, pHier, flags, blend);
}

// IS_OBJECT_PLAYING_ANIM
static bool IsObjectPlayingAnim(CObject* pObj, const char* pAnim)
{
    return pObj && pObj->m_pRwObject && pObj->m_pRwObject->type == rw::Clump::ID && RpAnimBlendClumpIsInitialized((rw::Clump*)pObj->m_pRwObject) &&
           RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, pAnim);
}

// GET_OBJECT_ANIM_CURRENT_TIME, 0 to 1
static float GetObjectAnimTime(CObject* pObj, const char* pAnim)
{
    CAnimBlendAssociation* pAnimAssoc = RpAnimBlendClumpGetAssociation((rw::Clump*)pObj->m_pRwObject, pAnim);
    if (!pAnimAssoc)
        return 0.0f;
    return pAnimAssoc->GetCurrentTime() / pAnimAssoc->GetTotalTime();
}

// CREATE_OBJECT, as a streamed script's
static CObject* CreateParachuteObject(int32 model, const CVector& pos)
{
    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(model);
    pModel->SetAlpha(255);
    CObject* pObject = CObject::Create(model, false);
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    CVector posn = pos;
    posn.z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(posn);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CWorld::ClearSpaceForMissionEntity(posn, pObject);
    CWorld::Add(pObject);
    return pObject;
}

// SET_OBJECT_COORDINATES_AND_VELOCITY
static void MoveObjectWithVelocity(CObject* pObj, const CVector& pos)
{
    CVector speed = (pos - pObj->GetPosition()) / CTimer::GetTimeStep();
    speed.x = CMaths::Clamp(speed.x, -1.0f, 1.0f);
    speed.y = CMaths::Clamp(speed.y, -1.0f, 1.0f);
    speed.z = CMaths::Clamp(speed.z, -1.0f, 1.0f);
    pObj->SetMoveSpeed(speed);
    MarkSurroundingEntitiesForCollisionWithTrain(pos, 25.0f, pObj, false);
    pObj->Teleport(pos, false);
    CWorld::ClearSpaceForMissionEntity(pos, pObj);
}

// SET_CHAR_HEADING
static void SetPedHeadingDegrees(CPed* pPed, float heading)
{
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return;
    pPed->m_fCurrentHeading = DEGTORAD(heading);
    pPed->m_fDesiredHeading = DEGTORAD(heading);
    pPed->SetHeading(DEGTORAD(heading));
    pPed->UpdateRwMatrix();
}

static float WrapHeading180(float heading)
{
    if (heading > 180.0f)
        heading -= 360.0f;
    if (-180.0f > heading)
        heading += 360.0f;
    return heading;
}

CPedParachute* CPedParachute::Find(const CPed* pPed)
{
    for (int32 i = 0; i < MAX_PARACHUTES; i++)
    {
        if (ms_aParachutes[i].m_pPed == pPed)
            return &ms_aParachutes[i];
    }
    return NULL;
}

CPedParachute* CPedParachute::Add(CPed* pPed)
{
    for (int32 i = 0; i < MAX_PARACHUTES; i++)
    {
        CPedParachute* pChute = &ms_aParachutes[i];
        if (!pChute->m_pPed)
        {
            pChute->Reset();
            pChute->m_pPed = pPed;
            return pChute;
        }
    }
    return NULL;
}

void CPedParachute::Reset()
{
    m_pPed = NULL;
    m_pPad = NULL;
    m_state = PARACHUTE_NONE;
    m_objectState = CHUTE_NONE;
    m_step = 0;
    m_heading = 0.0f;
    m_roll = 0.0f;
    m_pitch = 0.0f;
    m_forward = 0.0f;
    m_openForward = 0.0f;
    m_openVelZ = 0.0f;
    m_anim = 0;
    m_pChute = NULL;
    m_time18 = 0;
    m_time19 = 0;
    m_pCollision = NULL;
    m_pitchRate = 0.0f;
    m_rollRate = 0.0f;
    m_timer = 0;
    m_velocity = CVector(0.0f, 0.0f, 0.0f);
    m_minVelZ = 0.0f;
    m_openSoundTime = 0;
    m_bWaiting = false;
    m_bHasChuteModel = false;
    m_bHasAnims = false;
}

void CPedParachute::Update(CPed* pPed, CPad* pPad)
{
    CPedParachute* pChute = Find(pPed);
    if (!pChute)
    {
        // main.scm only starts the script once the player has the parachute
        if (!HasParachuteWeapon(pPed))
            return;
        pChute = Add(pPed);
        if (!pChute)
            return;
    }
    pChute->Process(pPad);
    // the script terminated: free the slot until the ped gets another parachute
    if (pChute->m_objectState == CHUTE_NONE && pChute->m_state == PARACHUTE_NONE)
        pChute->Reset();
}

void CPedParachute::Remove(CPed* pPed)
{
    CPedParachute* pChute = Find(pPed);
    if (!pChute)
        return;
    pChute->DeleteObjects();
    pChute->ReleaseChuteModel();
    pChute->ReleaseAnims();
    pChute->Reset();
}

void CPedParachute::RequestChuteModel()
{
    if (m_bHasChuteModel)
        return;
    gChuteModel.Request(STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
    m_bHasChuteModel = true;
}

void CPedParachute::ReleaseChuteModel()
{
    if (!m_bHasChuteModel)
        return;
    gChuteModel.Release();
    m_bHasChuteModel = false;
}

void CPedParachute::RequestAnims()
{
    if (m_bHasAnims)
        return;
    gChuteAnims.m_index = GetParachuteAnimBlockIndex() + RESOURCE_ID_IFP;
    gChuteAnims.Request(STRFLAG_MISSION_REQUIRED);
    m_bHasAnims = true;
}

void CPedParachute::ReleaseAnims()
{
    if (!m_bHasAnims)
        return;
    gChuteAnims.Release();
    m_bHasAnims = false;
}

// SET_CHAR_ROTATION
void CPedParachute::SetRotation(float x, float y, float z)
{
    if (m_pPed->m_nPedFlags.bInVehicle)
        return;
    CWorld::Remove(m_pPed);
    m_pPed->SetOrientation(DEGTORAD(x), DEGTORAD(y), DEGTORAD(z));
    CWorld::Add(m_pPed);
}

// DETACH_OBJECT and REMOVE_OBJECT_ELEGANTLY on the chute, DELETE_OBJECT on the collision box
void CPedParachute::DeleteObjects()
{
    if (m_pChute)
    {
        if (m_pChute->m_pAttachToEntity)
            m_pChute->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
        CObject::CleanUpThisObject(m_pChute);
        if (m_pChute->GetRwObject())
            FORLIST(lnk, ((rw::Clump*)m_pChute->m_pRwObject)->atomics)
        if (!CClumpModelInfo::SetAtomicRendererCB(rw::Atomic::fromClump(lnk), (void*)CVisibilityPlugins::RenderFadingClumpCB))
            break;
        m_pChute->m_nObjectFlags.bFadeOut = TRUE;
        m_pChute->CleanUpOldReference((CEntity**)&m_pChute);
        m_pChute = NULL;
    }
    if (m_pCollision)
    {
        CObject* pObj = m_pCollision;
        pObj->CleanUpOldReference((CEntity**)&m_pCollision);
        m_pCollision = NULL;
        // the script deleted it outside the world's processing, here the player's ProcessControl runs
        // inside CWorld::Process's walk of the moving list, which a deleted moving object would break
        if (pObj->m_pMovingListNode)
            pObj->m_nFlags.bRemoveFromWorld = true;
        else
        {
            CWorld::Remove(pObj);
            CWorld::RemoveReferencesToDeletedObject(pObj);
            delete pObj;
        }
    }
}

// the script's gosub to its end (@L5736): drops everything and terminates
void CPedParachute::Terminate()
{
    CPed* pPed = m_pPed;
    DeleteObjects();
    pPed->ClearWeapon(WEAPONTYPE_PARACHUTE);
    ReleaseChuteModel();
    ReleaseAnims();
    SetRotation(0.0f, 0.0f, m_heading);
    if (m_pPad)
        m_pPad->bDisablePlayerCycleWeapon = FALSE;
    // TERMINATE_THIS_SCRIPT: main.scm starts it again with fresh locals
    CPad* pPad = m_pPad;
    Reset();
    m_pPed = pPed;
    m_pPad = pPad;
}

// @L5678: back to waiting for a jump, the chute stays attached
void CPedParachute::EndSkydive()
{
    m_state = PARACHUTE_NONE;
    m_step = 0;
    ReleaseChuteModel();
    ReleaseAnims();
    SetRotation(0.0f, 0.0f, m_heading);
    if (m_pPad)
        m_pPad->bDisablePlayerCycleWeapon = FALSE;
}

void CPedParachute::Process(CPad* pPad)
{
    CPed* pPed = m_pPed;
    m_pPad = pPad;
    m_timer += CTimer::GetTimeElapsedInMillisecondsNonClipped();

    if (m_bWaiting)
    {
        // the rest of the frame after the script's wait 0 in the opening
        m_bWaiting = false;
        PlayObjectAnim(m_pChute, "PARA_OPEN_O", 1000.0f, false, true);
        m_step = 3;
        ProcessOpen(pPad, true);
        ProcessLand();
        return;
    }

    if (IsPedDeadForScript(pPed))
        return;

    if (m_state != PARACHUTE_NONE && pPad)
        pPad->bDisablePlayerCycleWeapon = TRUE;

    if (m_objectState > CHUTE_NONE && !HasParachuteWeapon(pPed))
    {
        Terminate();
        return;
    }
    if (m_objectState == CHUTE_NONE && HasParachuteWeapon(pPed))
    {
        RequestChuteModel();
        m_objectState = CHUTE_MODEL_REQUESTED;
    }
    if (m_objectState == CHUTE_MODEL_REQUESTED && CStreaming::HasModelLoaded(MODEL_PARACHUTE))
    {
        m_pChute = CreateParachuteObject(MODEL_PARACHUTE, pPed->GetPosition());
        m_pChute->RegisterReference((CEntity**)&m_pChute);
        m_pChute->AttachEntityToEntity(pPed, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f));
        m_pChute->m_nFlags.bIsVisible = false;
        m_objectState = CHUTE_ATTACHED;
    }
    if (m_objectState == CHUTE_ATTACHED && m_state == PARACHUTE_SKYDIVE)
        m_objectState = CHUTE_ARMED;

    if (m_state == PARACHUTE_NONE && m_objectState > CHUTE_NONE && IsPedInAir(pPed))
    {
        m_velocity = GetPedVelocity(pPed);
        if (-10.0f > m_velocity.z && GetHeightAboveGround(pPed) > 20.0f)
        {
            AudioEngine.ReportMissionAudioEvent(SOUND_FREEFALL_START, ParachuteFrontendSoundPos);
            m_state = PARACHUTE_SKYDIVE;
            // SET_CURRENT_CHAR_WEAPON
            for (int32 i = 0; i < NUM_WEAPON_SLOTS; i++)
            {
                if (pPed->m_WeaponSlots[i].m_eWeaponType == WEAPONTYPE_PARACHUTE)
                {
                    if (pPed->IsPlayer())
                        pPed->GetPlayerData()->m_nChosenWeapon = i;
                    else
                        pPed->SetCurrentWeapon(i);
                }
            }
            m_step = 0;
            m_minVelZ = 0.0f;
        }
    }

    if (m_state == PARACHUTE_SKYDIVE)
        ProcessSkydive(pPad);

    if (m_state == PARACHUTE_DIE)
    {
        if (HaveParachuteAnimsLoaded())
        {
            SetPedHeadingDegrees(pPed, m_heading);
            GiveParachuteTask(pPed, new CTaskSimpleDie("FALL_SKYDIVE_DIE", PARACHUTE_ANIM_BLOCK, ABA_FLAG_ISPARTIAL, 1000.0f, 1.0f), COMMAND_TASK_DIE_NAMED_ANIM);
            AudioEngine.ReportMissionAudioEvent(SOUND_PED_DEATH_CRUNCH, pPed);
        }
        else
        {
            GiveParachuteTask(pPed, new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false), COMMAND_TASK_DIE);
        }
        Terminate();
        return;
    }

    if (m_state == PARACHUTE_OPEN)
    {
        ProcessOpen(pPad, false);
        if (m_bWaiting)
            return;
    }

    ProcessLand();
}

// $1513 == 1
void CPedParachute::ProcessSkydive(CPad* pPad)
{
    CPed* pPed = m_pPed;

    if (m_step == 0)
        m_step = 2;

    if (m_step == 2 && HasPedAnimTaskFinished(pPed))
    {
        PlayPedAnim(pPed, "FALL_SKYDIVE", "PED", 1.0f, true, false, false, false, -1);
        RequestAnims();
        m_anim = 1;
        float heading = RADTODEG(pPed->GetHeading());
        if (heading < 0.0f)
            heading += 360.0f;
        if (heading > 360.0f)
            heading -= 360.0f;
        m_heading = heading;
        m_step = 3;
    }

    if (m_step != 3)
        return;

    if (HasPedAnimTaskFinished(pPed))
        PlayPedAnim(pPed, "FALL_SKYDIVE", "PED", 1.0f, true, false, false, false, -1);

    float height = GetHeightAboveGround(pPed);
    if (100.0f > height && height > 60.0f && HaveParachuteAnimsLoaded() && pPed->IsPlayer())
    {
        CMessages::AddMessageJumpQ(TheText.Get("PARA_01"), 1000, 1);
    }

    int32 stickX = pPad ? pPad->NewState.LeftStickX : 0;
    int32 stickY = pPad ? pPad->NewState.LeftStickY : 0;

    float delta = stickX / 4.267f;
    delta -= m_roll;
    delta *= GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
    m_roll += delta;
    m_heading -= m_roll / 5.0f * GetParachuteStep30(); // as at 30 fps
    m_heading = WrapHeading180(m_heading);

    delta = stickY / 4.267f;
    delta -= m_pitch;
    delta *= GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
    m_pitch += delta;

    CVector vel = GetPedVelocity(pPed);
    m_velocity.z = vel.z;
    if (PARACHUTE_SKYDIVE_MAX_FALL > m_velocity.z)
        m_velocity.z = PARACHUTE_SKYDIVE_MAX_FALL;
    if (m_minVelZ > m_velocity.z)
        m_minVelZ = m_velocity.z;
    if (PARACHUTE_SKYDIVE_MAX_FALL > m_minVelZ)
        m_minVelZ = PARACHUTE_SKYDIVE_MAX_FALL;

    // slowing down means the ped hit something
    if (m_velocity.z > m_minVelZ)
    {
        if (!pPed->m_nPhysicalFlags.bIsInWater && -20.0f > m_minVelZ)
            m_state = PARACHUTE_DIE;
        else
        {
            PlayPedAnim(pPed, "FALL_SKYDIVE", "PED", 1.0f, true, false, false, false, 100);
            m_state = PARACHUTE_ABORT_SKYDIVE;
        }
    }

    m_forward = m_pitch / 30.0f * PARACHUTE_SKYDIVE_SPEED;
    m_velocity.x = CMaths::Sin(DEGTORAD(m_heading)) * m_forward;
    m_velocity.y = -(CMaths::Cos(DEGTORAD(m_heading)) * m_forward) + PARACHUTE_SKYDIVE_DRIFT_Y;
    // the 1% a frame as at 30 fps
    m_velocity.x = vel.x - (vel.x - m_velocity.x) * GetParachuteEase30(0.01f);
    m_velocity.y = vel.y - (vel.y - m_velocity.y) * GetParachuteEase30(0.01f);

    const int32 absX = (stickX < 0 ? -stickX : stickX);
    const int32 absY = (stickY < 0 ? -stickY : stickY);
    if (absX > PARACHUTE_STICK_DEADZONE || absY > PARACHUTE_STICK_DEADZONE)
    {
        if (absX > absY)
        {
            if (stickX >= 0 && m_anim != 2)
            {
                if (HaveParachuteAnimsLoaded())
                    PlayPedAnim(pPed, "FALL_SKYDIVE_R", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                m_anim = 2;
            }
            if (0 > stickX && m_anim != 3)
            {
                if (HaveParachuteAnimsLoaded())
                    PlayPedAnim(pPed, "FALL_SKYDIVE_L", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                m_anim = 3;
            }
        }
        else
        {
            if (stickY >= 0 && m_anim != 4)
            {
                if (HaveParachuteAnimsLoaded())
                    PlayPedAnim(pPed, "FALL_SKYDIVE", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                m_anim = 4;
            }
            if (0 > stickY && m_anim != 5)
            {
                if (HaveParachuteAnimsLoaded())
                    PlayPedAnim(pPed, "FALL_SKYDIVE_ACCEL", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                m_anim = 5;
            }
        }
    }
    else if (m_anim != 1 && HaveParachuteAnimsLoaded())
    {
        PlayPedAnim(pPed, "FALL_SKYDIVE", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
        m_anim = 1;
    }

    // fire (circle) opens the chute
    if (pPad && pPad->GetButtonCircle() && !CPad::GetPad(0)->JustOutOfFrontEnd && HaveParachuteAnimsLoaded() && m_objectState == CHUTE_ARMED)
    {
        PlayPedAnim(pPed, "PARA_OPEN", PARACHUTE_ANIM_BLOCK, 8.0f, false, false, false, true, -2);
        AudioEngine.ReportMissionAudioEvent(SOUND_FREEFALL_STOP, ParachuteFrontendSoundPos);
        m_openSoundTime = m_timer + 1100;
        m_state = PARACHUTE_OPEN;
        m_step = 0;
    }
}

// $1513 == 3, from the top or after the wait in the opening
void CPedParachute::ProcessOpen(CPad* pPad, bool bResumed)
{
    CPed* pPed = m_pPed;

    if (!bResumed)
    {
        if (m_openSoundTime > 0 && m_timer > m_openSoundTime)
        {
            AudioEngine.ReportMissionAudioEvent(SOUND_PARACHUTE_OPEN, ParachuteFrontendSoundPos);
            m_openSoundTime = 0;
        }

        // level out over half a second
        if (m_step == 0)
        {
            m_pitchRate = m_pitch / 500.0f;
            m_rollRate = m_roll / 500.0f;
            m_time18 = m_timer;
            m_time19 = m_timer;
            m_openForward = -m_forward;
            m_openVelZ = m_velocity.z;
            m_step = 1;
        }
        if (m_step == 1)
        {
            if (500 > m_timer - m_time19)
            {
                const float dt = (float)(m_timer - m_time18);
                m_time18 = m_timer;
                m_pitch -= m_pitchRate * dt;
                m_roll -= m_rollRate * dt;
            }
            else
            {
                m_roll = 0.0f;
                m_pitch = 0.0f;
                m_step = 2;
            }
        }
        if (m_step == 2 && m_pChute)
        {
            m_pChute->m_nFlags.bIsVisible = true;
            m_pChute->SetObjectScale(0.0f);
            m_time19 = m_timer;
            // the script's wait 0: the open anim starts next frame
            m_bWaiting = true;
            return;
        }
    }

    // grow the chute over half a second
    if (m_step == 3 && m_pChute)
    {
        const int32 dt = m_timer - m_time19;
        if (500 > dt)
            m_pChute->SetObjectScale(dt / 500.0f);
        else
        {
            m_pChute->SetObjectScale(1.0f);
            m_step = 4;
        }
    }

    if (m_step == 5)
    {
        m_pCollision = CreateParachuteObject(MODEL_PARA_COLLISION, CVector(0.0f, 0.0f, 0.0f));
        m_pCollision->RegisterReference((CEntity**)&m_pCollision);
        m_pCollision->m_nFlags.bIsVisible = false;
        // SET_OBJECT_DYNAMIC
        if (m_pCollision->m_nFlags.bIsStatic)
        {
            m_pCollision->SetIsStatic(false);
            m_pCollision->AddToMovingList();
        }
        m_pCollision->SetUsesCollisionRecords(true);
        m_step = 6;
    }

    // steering under the open chute
    if (m_step == 6)
    {
        int32 stickX = pPad ? pPad->NewState.LeftStickX : 0;
        int32 stickY = pPad ? pPad->NewState.LeftStickY : 0;

        float delta = stickX / 4.267f;
        delta -= m_roll;
        delta *= GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
        m_roll += delta;
        m_heading -= m_roll / 15.0f * GetParachuteStep30(); // as at 30 fps
        m_heading = WrapHeading180(m_heading);

        m_velocity.x = -(CMaths::Sin(DEGTORAD(m_heading)) * PARACHUTE_FLOAT_SPEED);
        m_velocity.y = CMaths::Cos(DEGTORAD(m_heading)) * PARACHUTE_FLOAT_SPEED;

        const int32 absX = (stickX < 0 ? -stickX : stickX);
        const int32 absY = (stickY < 0 ? -stickY : stickY);
        if (absX > PARACHUTE_STICK_DEADZONE || absY > PARACHUTE_STICK_DEADZONE)
        {
            if (absX > absY)
            {
                m_velocity.z += (PARACHUTE_SINK_SPEED - m_velocity.z) * GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
                if (stickX >= 0 && m_anim != 2)
                {
                    PlayPedAnim(pPed, "PARA_STEERR", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                    PlayObjectAnim(m_pChute, "PARA_STEERR_O", 1.0f, true, true);
                    m_anim = 2;
                }
                if (0 > stickX && m_anim != 3)
                {
                    PlayPedAnim(pPed, "PARA_STEERL", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                    PlayObjectAnim(m_pChute, "PARA_STEERL_O", 1.0f, true, true);
                    m_anim = 3;
                }
            }
            else
            {
                if (stickY >= 0)
                {
                    // pulling back slows the fall
                    m_velocity.z += (PARACHUTE_DECEL_SINK_SPEED - m_velocity.z) * GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
                    if (m_anim != 4)
                    {
                        PlayPedAnim(pPed, "PARA_DECEL", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                        PlayObjectAnim(m_pChute, "PARA_DECEL_O", 1.0f, true, true);
                        m_anim = 4;
                    }
                }
                if (0 > stickY)
                {
                    m_velocity.z += (PARACHUTE_SINK_SPEED - m_velocity.z) * GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
                    if (m_anim != 5)
                    {
                        PlayPedAnim(pPed, "PARA_FLOAT", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                        PlayObjectAnim(m_pChute, "PARA_FLOAT_O", 1.0f, true, true);
                        m_anim = 5;
                    }
                }
            }
        }
        else
        {
            m_velocity.z += (PARACHUTE_SINK_SPEED - m_velocity.z) * GetParachuteEase30(1.0f / 20.0f); // as at 30 fps
            if (m_anim != 5 && m_anim != 1)
            {
                PlayPedAnim(pPed, "PARA_FLOAT", PARACHUTE_ANIM_BLOCK, 1.0f, true, false, false, true, -2);
                PlayObjectAnim(m_pChute, "PARA_FLOAT_O", 1.0f, true, true);
                m_anim = 1;
            }
        }

        // the collision box follows the chute: touching anything rips it
        if (m_pChute && m_pCollision)
        {
            MoveObjectWithVelocity(m_pCollision, m_pChute->GetPosition());
            if (m_pCollision->m_nNoOfCollisionRecords > 0)
            {
                PlayObjectAnim(m_pChute, "PARA_RIP_LOOP_O", 8.0f, true, true);
                m_step = 7;
            }
        }

        // triangle drops the chute
        if (pPad && pPad->GetButtonTriangle() && !CPad::GetPad(0)->JustOutOfFrontEnd)
        {
            pPed->GetPedIntelligence()->FlushImmediately(true);
            m_state = PARACHUTE_CANCEL;
        }
    }

    // blend from the skydive into the chute's speeds while it opens
    if (m_pChute && IsObjectPlayingAnim(m_pChute, "PARA_OPEN_O"))
    {
        const float t = GetObjectAnimTime(m_pChute, "PARA_OPEN_O");
        m_velocity.z = m_openVelZ - (m_openVelZ - PARACHUTE_SINK_SPEED) * t;
        m_forward = m_openForward - (m_openForward - PARACHUTE_FLOAT_SPEED) * t;
        m_velocity.x = -(CMaths::Sin(DEGTORAD(m_heading)) * m_forward);
        m_velocity.y = CMaths::Cos(DEGTORAD(m_heading)) * m_forward;
        if (t == 1.0f && m_step == 4)
            m_step = 5;
    }

    if (!IsPedDeadForScript(pPed))
    {
        if (pPed->m_nPhysicalFlags.bIsInWater)
        {
            PlayPedAnim(pPed, "PARA_LAND_WATER", PARACHUTE_ANIM_BLOCK, 8.0f, true, true, false, false, 1000);
            PlayObjectAnim(m_pChute, "PARA_LAND_WATER_O", 1000.0f, false, true);
            m_state = PARACHUTE_LAND_WATER;
            m_step = 0;
        }
        if (GetPedVelocity(pPed).z > -0.1f)
        {
            m_state = PARACHUTE_LAND;
            m_step = 0;
        }
    }
}

// $1513 4 to 7 and the per-frame velocity
void CPedParachute::ProcessLand()
{
    CPed* pPed = m_pPed;

    if (m_state == PARACHUTE_LAND)
    {
        if (m_step == 0)
        {
            // SET_CHAR_COORDINATES, a metre down
            CVector pos = pPed->GetPosition();
            pos.z -= 1.0f;
            pos.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
            CWorld::ClearSpaceForMissionEntity(pos, pPed);
            pPed->Teleport(pos, false);
            SetRotation(0.0f, 0.0f, m_heading);
            if (-10.0f > m_velocity.z)
            {
                m_state = PARACHUTE_DIE;
                m_step = 0;
            }
            else
            {
                if (-4.0f > m_velocity.z)
                {
                    // a hard landing: fall over and get up
                    CTaskComplexSequence* pSequence = new CTaskComplexSequence();
                    pSequence->AddTask(CreateNamedAnimTask("FALL_FRONT", "PED", 20.0f, false, false, false, true, 700, true));
                    pSequence->AddTask(CreateNamedAnimTask("GETUP_FRONT", "PED", 8.0f, false, true, false, false, -2, true));
                    GiveParachuteTask(pPed, pSequence, COMMAND_PERFORM_SEQUENCE_TASK);
                }
                else
                    PlayPedAnim(pPed, "RUN_PLAYER", "PED", 8.0f, true, true, false, false, 1000);
                m_step = 1;
            }
            PlayObjectAnim(m_pChute, "PARA_LAND_O", 1000.0f, false, true);
            if (m_pChute && m_pChute->m_pAttachToEntity)
                m_pChute->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
            m_time18 = m_timer + 1000;
        }
        if (m_step == 1 && IsObjectPlayingAnim(m_pChute, "PARA_LAND_O") && GetObjectAnimTime(m_pChute, "PARA_LAND_O") == 1.0f)
        {
            Terminate();
            return;
        }
    }

    if (m_state == PARACHUTE_LAND_WATER && m_step == 0)
    {
        Terminate();
        return;
    }

    if (m_state > PARACHUTE_NONE && PARACHUTE_LAND > m_state && !IsPedDeadForScript(pPed))
    {
        pPed->SetMoveSpeed(m_velocity / TIMER_STEPS_PER_SECOND);
        SetPedHeadingDegrees(pPed, m_heading);
        SetRotation(m_pitch, m_roll, m_heading);
    }

    if (m_state == PARACHUTE_CANCEL)
    {
        Terminate();
        return;
    }

    if (m_state == PARACHUTE_ABORT_SKYDIVE)
        EndSkydive();
}
