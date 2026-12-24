#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/PedAnims.h"
#include "../Collision/ColPoint.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Scripts/Commands.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "Events/Events.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PedTaskRecord.h"
#include "PlayerPed.h"
#include "PlayerSlots.h"
#include "Tasks/TaskAnims.h"
#include "Tasks/TaskCar.h"
#include "Tasks/TaskCarAccessories.h"
#include "Tasks/TaskCarUtils.h"
#include "Tasks/TaskManager.h"
#include "Tasks/TaskTypes.h"

#include <string.h>

// as COMMAND_SET_CHAR_HEADING
void CPed::SetHeadingDeg(float fDegrees)
{
    if (fDegrees < 0.0f)
        fDegrees += 360.0f;
    if (fDegrees > 360.0f)
        fDegrees -= 360.0f;
    m_fCurrentHeading = DEGTORAD(fDegrees);
    m_fDesiredHeading = DEGTORAD(fDegrees);
    if (!m_nPedFlags.bInVehicle)
    {
        SetHeading(DEGTORAD(fDegrees));
        UpdateRwMatrix();
    }
}

// as COMMAND_WARP_CHAR_FROM_CAR_TO_COORD (also fine on foot)
void CPed::TeleportTo(const CVector& vecPos)
{
    CVector vecPlace = vecPos;
    if (m_nPedFlags.bInVehicle && m_pMyVehicle)
        RemoveFromVehicle();
    Teleport(vecPlace, false);
}

// sa-mp's WarpFromVehicle, COMMAND_WARP_CHAR_FROM_CAR_TO_COORD: only for a ped in a car, tasks flushed, placed with
// its base on the coords
void CPed::WarpFromVehicle(CVector vecPos)
{
    if (!m_nPedFlags.bInVehicle || !m_pMyVehicle)
        return;
    // the ped is set out of the car first, where the opcode only flushes and teleports
    RemoveFromVehicle();
    GetPedIntelligence()->FlushImmediately(true);
    if (vecPos.z <= -100.0f)
        vecPos.z = CWorld::FindGroundZForCoord(vecPos.x, vecPos.y);
    vecPos.z += GetDistanceFromCentreOfMassToBaseOfModel();
    Teleport(vecPos, false);
}

// as COMMAND_SET_PLAYER_MODEL
void CPed::SetSkin(int iSkin)
{
    if (!LoadModel(iSkin) || !IsValidPedModel(iSkin))
        return;
    if (m_nModelIndex == iSkin)
        return;
    // the tasks hold anims of the old clump, which go with it: they're flushed first, or they read freed
    // anims (sa-mp's crash on a skin change mid anim); a ped in a car is put back in its seat after,
    // with what getting out and in changes on the car kept as it was
    CVehicle* pVehicle = m_nPedFlags.bInVehicle ? m_pMyVehicle : NULL;
    int iSeat = -1;
    bool bEngineOn = false, bLightsOn = false, bOnSideStand = false;
    uint8 nOverrideLights = 0;
    eCarLockState eLockState = CARLOCK_NONE;
    if (pVehicle)
    {
        if (pVehicle->pDriver == this)
            iSeat = 0;
        for (int i = 0; i < MAX_PASSENGERS && iSeat < 0; i++)
            if (pVehicle->pPassengers[i] == this)
                iSeat = i + 1;
        bEngineOn = pVehicle->m_nVehicleFlags.bEngineOn;
        bLightsOn = pVehicle->m_nVehicleFlags.bLightsOn;
        nOverrideLights = pVehicle->OverrideLights;
        eLockState = pVehicle->m_eDoorLockState;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            bOnSideStand = ((CBike*)pVehicle)->m_nBikeFlags.bOnSideStand;
        RemoveFromVehicle();
    }
    GetPedIntelligence()->FlushImmediately(true);
    DeleteRwObject();
    m_nModelIndex = -1;
    SetModelIndex(iSkin);
    if (pVehicle && iSeat >= 0)
    {
        PutIntoVehicle(pVehicle, iSeat);
        pVehicle->m_nVehicleFlags.bEngineOn = bEngineOn;
        pVehicle->m_nVehicleFlags.bLightsOn = bLightsOn;
        pVehicle->OverrideLights = nOverrideLights;
        pVehicle->m_eDoorLockState = eLockState;
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            ((CBike*)pVehicle)->m_nBikeFlags.bOnSideStand = bOnSideStand;
    }
    // sa-mp's CPed::SetModelIndex re-inits the speech entity so the voice follows the skin
    m_PedSpeechAudioEntity.Initialise(this);
}

// as COMMAND_REMOVE_CHAR_FROM_CAR_MAINTAIN_POSITION
void CPed::RemoveFromVehicle()
{
    CVehicle* pVehicle = m_pMyVehicle;
    if (!pVehicle || !m_nPedFlags.bInVehicle)
        return;
    const CVector vStartPos = GetPosition();
    const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pVehicle, *this);
    // the ped stays where it was, so it isn't positioned out of the car's collision, which stops the car dead
    m_nPedFlags.bDonePositionOutOfCollision = true;
    CTaskSimpleCarSetPedOut task(pVehicle, iTargetDoor, false);
    task.ProcessPed(this);
    SetPosition(vStartPos);
}

// as sa-mp's CPed::ExitVehicle: COMMAND_TASK_LEAVE_CAR, but never out of the brown streak (538, 570)
void CPed::ExitVehicle()
{
    if (!m_nPedFlags.bInVehicle || !m_pMyVehicle)
        return;
    int iModel = m_pMyVehicle->GetModelIndex();
    if (iModel == 570 || iModel == 538)
        return;
    GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveCar(m_pMyVehicle, 0, 0, true, false), false);
}

// as sa-mp's CPed::EnterVehicle: no parachute in hand, then COMMAND_TASK_ENTER_CAR_AS_DRIVER or
// COMMAND_TASK_ENTER_CAR_AS_PASSENGER (any seat), 3000 ms
void CPed::EnterVehicle(CVehicle* pVehicle, bool bPassenger)
{
    if (!pVehicle)
        return;
    if (GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        SetArmedWeapon(WEAPONTYPE_UNARMED);
    CTask* pTask;
    if (bPassenger)
        pTask = new CTaskComplexEnterCarAsPassengerTimed(pVehicle, 0, 3000, false); // the opcode's seat -1 is the task's 0, any seat
    else
        pTask = new CTaskComplexEnterCarAsDriverTimed(pVehicle, 3000);
    GetPedIntelligence()->AddTaskPrimary(pTask, false);
}

void CPed::ExtinguishPedAndVehicleFire()
{
    if (m_pFire)
        m_pFire->Extinguish();
    if (m_nPedFlags.bInVehicle && m_pMyVehicle && m_pMyVehicle->m_pFire)
        m_pMyVehicle->m_pFire->Extinguish();
}

bool CPed::HasLeaveCarTask()
{
    CPedIntelligence* pIntel = GetPedIntelligence();
    return pIntel->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) || pIntel->FindTaskDefaultByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR);
}

// as sa-mp's CPed::SetArmedWeapon(weapon, 0): COMMAND_SET_CURRENT_CHAR_WEAPON on foot (the last slot holding the
// type wins), CPed::SetCurrentWeapon in a vehicle
void CPed::SetArmedWeapon(int iWeapon)
{
    if (m_nPedFlags.bInVehicle)
    {
        SetCurrentWeapon((eWeaponType)iWeapon);
        return;
    }
    for (int i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (m_WeaponSlots[i].m_eWeaponType != iWeapon)
            continue;
        if (IsPlayer() && GetPlayerData())
            GetPlayerData()->m_nChosenWeapon = i;
        else
            SetCurrentWeapon(i);
    }
}

// as sa-mp's CPed::GiveWeapon: unknown weapons refused, the model loaded first, then armed
bool CPed::GiveAndArmWeapon(int iWeapon, int iAmmo)
{
    int iModel = GetWeaponModel(iWeapon);
    if (iModel == -1 || !LoadModel(iModel))
        return false;
    GiveWeapon((eWeaponType)iWeapon, (uint32)iAmmo, true);
    SetArmedWeapon(iWeapon);
    return true;
}

// as sa-mp's CPed::ApplyAnimation: name checks, the SEX library refused, the block loaded synchronously, then
// COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE (opcode 0x812)
bool CPed::ApplyScriptAnimation(const char* szLib, const char* szName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime)
{
    if (!szLib || !szName)
        return false;
    // only anims in sa-mp's table, never the SEX library
    if (FindAnimation(szLib, szName) == 0xffff || !StrICmp(szLib, "SEX"))
        return false;

    int iBlock = CAnimManager::GetAnimationBlockIndex(szLib);
    if (iBlock < 0)
        return false;
    if (!CAnimManager::GetAnimationBlock(iBlock)->m_loaded)
    {
        CStreaming::RequestAnimations(iBlock, STRFLAG_MISSION_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        if (!CAnimManager::GetAnimationBlock(iBlock)->m_loaded)
            return false;
    }
    // an unknown name would leave the task without an animation
    if (!CAnimManager::GetAnimation(szName, CAnimManager::GetAnimationBlock(iBlock)))
        return false;

    int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop || (iTime > 0 && !bFreeze))
        flags |= ABA_FLAG_ISLOOPED;
    if (bLockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (bLockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!bFreeze)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    CTask* pTask = new CTaskSimpleRunNamedAnim(szName, szLib, flags, fDelta, iTime > 0 ? iTime : -1, true, false, false, false);
    // GivePedScriptedTask: a script command event plus its task record
    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
    CEvent* pEvent = GetPedIntelligence()->AddEvent(event, false);
    if (pEvent)
    {
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(this, COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE, (const CEventScriptCommand*)pEvent);
    }
    return true;
}

// sa-mp's CPed::PutIntoVehicle: the warp script commands, which flush the ped's tasks first
void CPed::PutIntoVehicle(CVehicle* pVehicle, int iSeat)
{
    if (!pVehicle)
        return;
    if (GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        SetCurrentWeapon(WEAPONTYPE_UNARMED);
    // sa-mp: not into a wrecked vehicle, nor past a car's or bike's passenger seats
    if (pVehicle->m_nHealth == 0.0f)
        return;
    int iType = pVehicle->GetVehicleType();
    if ((iType == VEHICLE_TYPE_CAR || iType == VEHICLE_TYPE_BIKE) && iSeat > pVehicle->m_nMaxPassengers)
        return;
    if (iSeat == 0)
    {
        if (pVehicle->pDriver && pVehicle->pDriver->m_nPedFlags.bInVehicle)
            return;
        // COMMAND_WARP_CHAR_INTO_CAR
        GetPedIntelligence()->FlushImmediately(false);
        CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(this);
    }
    else
    {
        // COMMAND_WARP_CHAR_INTO_CAR_AS_PASSENGER
        GetPedIntelligence()->FlushImmediately(false);
        int iDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat - 1);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(this);
    }
    if (this == GetLocalPed() && m_nPedFlags.bIsInTheAir)
        TheCamera.Restore();
    // sa-mp: opcode 0158 follows a train the local ped is put into
    if (this == GetLocalPed() && IsTrainPartModel(pVehicle->GetModelIndex()))
        TheCamera.TakeControl(pVehicle, CCam::MODE_BEHINDCAR, CCamera::TRANS_JUMP_CUT, SCRIPT_CAM_CONTROL);
}

// sa-mp's CPed::IsPassenger: not the driver, or in a train carriage
bool CPed::IsPassenger()
{
    CVehicle* pVehicle = m_pMyVehicle;
    return pVehicle && m_nPedFlags.bInVehicle && (pVehicle->pDriver != this || pVehicle->GetModelIndex() == 570 || pVehicle->GetModelIndex() == 569);
}

bool CPed::IsInVehicle()
{
    return m_nPedFlags.bInVehicle && m_pMyVehicle;
}

// sa-mp CPed::GetFloor: a ray 1.75 down from 0.25 under the ped, vehicles and objects only
CEntity* CPed::GetFloor()
{
    CVector vecStart = GetPosition();
    vecStart.z -= 0.25f;
    CVector vecEnd = vecStart;
    vecEnd.z -= 1.75f;
    CColPoint colPoint;
    CEntity* pEntity = nullptr;
    CWorld::ProcessLineOfSight(vecStart, vecEnd, colPoint, pEntity, false, true, false, true, false, false, false, false);
    return pEntity;
}

CTask* CPed::GetTaskAtPriority(int iPriority)
{
    return GetPedIntelligence()->GetTaskManager().GetTask(iPriority);
}

// falling and getting up, leaving a car or a car transition in progress
bool CPed::IsInCarTransitionOrGettingUp()
{
    CTask* pTemp = GetTaskAtPriority(TASK_PRIORITY_EVENT_RESPONSE_TEMP);
    CTask* pDefault = GetTaskAtPriority(TASK_PRIORITY_DEFAULT);
    int iDefault = pDefault ? pDefault->GetTaskType() : -1;
    return (pTemp && pTemp->GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP) || iDefault == CTaskTypes::TASK_COMPLEX_LEAVE_CAR ||
           iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER || iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED ||
           iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER || iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED;
}

bool CPed::IsDoingJumpTask()
{
    CTask* pDefault = GetTaskAtPriority(TASK_PRIORITY_DEFAULT);
    return pDefault && pDefault->GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP;
}

// surfing: stand at vecOffset in the entity's space and move with it; z speed stays the ped's own
void CPed::RideOnEntity(CPhysical* pEntity, const CVector& vecOffset)
{
    SetPosition(pEntity->GetMatrix() * vecOffset);
    m_vecMoveSpeed.x = pEntity->m_vecMoveSpeed.x;
    m_vecMoveSpeed.y = pEntity->m_vecMoveSpeed.y;
    m_vecTurnSpeed.z = pEntity->m_vecTurnSpeed.z;
}

// the ped's position in the entity's space
CVector CPed::GetOffsetFromEntity(CPhysical* pEntity)
{
    CMatrix matInv = Invert(pEntity->GetMatrix());
    return matInv * GetPosition();
}
