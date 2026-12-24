#include "RemotePlayer.h"

#include "../Animation/PedAnims.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Radar.h"
#include "../GUI/Gui.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PlayerSlots.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Renderer/Draw.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/PedShots.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "NetGame.h"
#include "Pools/ObjectPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <string.h>

#define FIRST_WEAPON_SKILL_STAT 69
#define NUM_WEAPON_SKILL_STATS 11
// how long after getting into a car an on foot sync that's still entering it is let be
#define ENTER_VEHICLE_SYNC_GRACE 10000

// saved local state while a remote ped's control state is swapped in
struct NetSavedControl
{
    CControllerState pad0New, pad0Old, pad1New, pad1Old;
    CVector front, source, sourceBeforeLookBehind, up, aimingTarget;
    CQueuedMode weaponMode;
    int16 mode;
    float fov;
    float aspect;
    float skills[NUM_WEAPON_SKILL_STATS];
    uint16 pad0Disable, pad1Disable;
    bool bMouseSteering, bMouseFlying;
};
static_assert(sizeof(NetSavedControl) <= 0x150, "NetSavedControl");

// previous pressed state per game slot, sa-mp keeps it in its CPlayerPed wrapper
static CControllerState s_LastKeys[MAX_PLAYER_SLOTS];
// keys are applied for the ped and its vehicle in one frame, only advance once a frame
static CControllerState s_PrevKeys[MAX_PLAYER_SLOTS];
static uint32 s_KeysFrame[MAX_PLAYER_SLOTS];

CRemotePlayer::CRemotePlayer()
{
    m_wPlayerID = INVALID_PLAYER_ID;
    m_pPlayerPed = nullptr;
    m_iGameSlot = -1;
    m_pCurrentVehicle = nullptr;
    m_VehicleID = INVALID_VEHICLE_ID;
    m_byteState = PLAYER_STATE_NONE;
    m_byteUpdateFromNetwork = 0;
    m_byteSeatID = 0;
    m_byteTeam = 255; // no team
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_bIsNPC = false;
    m_bShowNameTag = true;
    m_bPassengerDriveByMode = false;
    m_bJetpack = false;
    m_dwAppliedAnimation = 0;
    m_bScriptedAnimation = false;
    m_fReportedHealth = 0.0f;
    m_fReportedArmour = 0.0f;
    m_dwLastRecvTick = 0;
    m_dwLastHeadUpdate = 0;
    m_dwWaitForEntryExitAnims = 0;
    m_dwPlayerColor = 0;
    m_bRemovedForRC = false;
    m_bShotLHand = false;
    m_bShowGlobalMarker = false;
    m_sGlobalMarkerPos[0] = m_sGlobalMarkerPos[1] = m_sGlobalMarkerPos[2] = 0;
    m_iGlobalMarker = -1;
    m_bControlStateApplied = false;
    m_SavedPlayerInFocus = 0;
    memset(m_SavedPad, 0, sizeof(m_SavedPad));
    ResetAllSyncAttributes();
}

CRemotePlayer::~CRemotePlayer()
{
    HideGlobalMarker();
    Remove();
}

void CRemotePlayer::ResetAllSyncAttributes()
{
    memset(&m_ofSync, 0, sizeof(m_ofSync));
    memset(&m_icSync, 0, sizeof(m_icSync));
    memset(&m_psSync, 0, sizeof(m_psSync));
    memset(&m_aimSync, 0, sizeof(m_aimSync));
    memset(&m_trSync, 0, sizeof(m_trSync));
    m_icSync.fCarHealth = 1000.0f;
    m_vecOnFootTargetPos = CVector(0.0f, 0.0f, 0.0f);
    m_vecOnFootTargetSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecInCarTargetPos = CVector(0.0f, 0.0f, 0.0f);
    m_vecInCarTargetSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecPositionInaccuracy = CVector(0.0f, 0.0f, 0.0f);
    m_InCarQuaternion.w = 1.0f;
    m_InCarQuaternion.x = m_InCarQuaternion.y = m_InCarQuaternion.z = 0.0f;
    m_pCurrentVehicle = nullptr;
    m_VehicleID = INVALID_VEHICLE_ID;
    m_byteSeatID = 0;
    m_bPassengerDriveByMode = false;
    m_byteUpdateFromNetwork = 0;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_dwAppliedAnimation = 0;
    m_fReportedHealth = 0.0f;
    m_fReportedArmour = 0.0f;
    m_byteStatus = 2;
    m_dwLastNetworkTimestamp = pNetGame ? pNetGame->GetTime() : 0;
}

CVehicle* CRemotePlayer::GetVehicle()
{
    if (!pNetGame || m_VehicleID == INVALID_VEHICLE_ID)
        return nullptr;
    return pNetGame->GetVehiclePool()->GetAt(m_VehicleID);
}

// sa-mp's SetKeys(0, 0, 0)
void CRemotePlayer::ClearSyncedKeys()
{
    m_ofSync.lrAnalog = m_ofSync.udAnalog = m_ofSync.wKeys = 0;
    m_icSync.lrAnalog = m_icSync.udAnalog = m_icSync.wKeys = 0;
    m_psSync.lrAnalog = m_psSync.udAnalog = m_psSync.wKeys = 0;
}

void CRemotePlayer::SetState(uint8 byteState)
{
    if (byteState == m_byteState)
        return;
    if (byteState == PLAYER_STATE_DRIVER || byteState == PLAYER_STATE_PASSENGER)
        m_dwWaitForEntryExitAnims = TickCount();
    // sa-mp's ChangeState: car jacked when going from on foot to driving the local player's car
    if (byteState == PLAYER_STATE_DRIVER && m_byteState == PLAYER_STATE_ONFOOT && pNetGame)
    {
        CPed* pLocal = GetLocalPed();
        CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(m_icSync.VehicleID);
        if (pLocal && pVehicle && pVehicle->pDriver == pLocal)
        {
            CVector vecPos = pLocal->GetPosition();
            vecPos.z += 1.0f;
            pLocal->WarpFromVehicle(vecPos);
            DisplayGameText("~r~Car Jacked~w~!", 1000, 5);
        }
    }
    m_byteState = byteState;
}

bool CRemotePlayer::IsPaused()
{
    if (!m_pPlayerPed || m_byteState == PLAYER_STATE_NONE || m_pPlayerPed->HasLeaveCarTask())
        return false;
    CTask* pTask = m_pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTask)
    {
        int iType = pTask->GetTaskType();
        if (iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER || iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
            iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED || iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED)
            return false;
    }
    return m_byteStatus == 2;
}

void CRemotePlayer::Process()
{
    ZoneScopedN("CRemotePlayer::Process");
    if (!pNetGame || !m_pPlayerPed || m_byteState == PLAYER_STATE_NONE)
        return;

    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    uint32 dwNow = TickCount();
    int iElapsed = (int)(dwNow - m_dwLastRecvTick);

    // sa-mp: the driver of an rc vehicle is taken out of the world, put back once out of it
    bool bRC = m_byteState == PLAYER_STATE_DRIVER && m_pPlayerPed->IsInVehicle() && IsRCVehicleModel(m_pPlayerPed->m_pMyVehicle->GetModelIndex());
    if (bRC != m_bRemovedForRC)
    {
        if (bRC)
            CWorld::Remove(m_pPlayerPed);
        else
            CWorld::Add(m_pPlayerPed);
        m_bRemovedForRC = bRC;
    }

    if (m_byteState == PLAYER_STATE_ONFOOT)
    {
        // the position is corrected once per packet, between packets the ped goes on at its synced speed
        if (m_byteUpdateFromNetwork && !m_pPlayerPed->IsInVehicle())
        {
            m_byteUpdateFromNetwork = 0;
            UpdateOnFootPositionAndSpeed(&m_ofSync.vecPos, &m_ofSync.vecMoveSpeed);
            if (!GetSurfingEntity())
                UpdateOnFootTargetPosition();
            ArmSyncedWeapon(m_ofSync.byteCurrentWeapon & 0x3f);
            // sa-mp: aiming a sniper or rocket launcher holds the sniper stance
            if (m_ofSync.wKeys & 0x80)
            {
                eWeaponType eType = m_pPlayerPed->GetWeapon()->m_eWeaponType;
                if (eType == WEAPONTYPE_SNIPERRIFLE || eType == WEAPONTYPE_ROCKETLAUNCHER || eType == WEAPONTYPE_ROCKETLAUNCHER_HS)
                    m_pPlayerPed->SetPedState(PED_SNIPER_MODE);
            }
            else if (m_pPlayerPed->GetPedState() == PED_SNIPER_MODE)
                m_pPlayerPed->SetPedState(PED_IDLE);
            HandleAnimations();
            // sa-mp drops collision while riding a vehicle and while entering one
            if (GetSurfingEntity())
            {
                if (m_ofSync.wSurfInfo < MAX_VEHICLES)
                    m_pPlayerPed->SetUsesCollision(false);
            }
            else
            {
                // sa-mp drops it for the whole entry, but a ped without collision doesn't apply its move speed
                // (CPhysical::ProcessCollision), so it ran on the spot until the sync teleported it; walking to the door
                // keeps collision
                bool bGoingToDoor = m_pPlayerPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_GO_TO_CAR_DOOR_AND_STAND_STILL) != nullptr;
                m_pPlayerPed->SetUsesCollision(m_ofSync.byteSpecialAction != SPECIAL_ACTION_ENTER_VEHICLE || bGoingToDoor);
            }
        }
        if (!m_pPlayerPed->IsInVehicle())
        {
            UpdateOnFootRotation();
            ProcessSpecialActions(m_ofSync.byteSpecialAction);
            CEntity* pSurf = GetSurfingEntity();
            if (pSurf)
                ApplySurfingMatrix(pSurf);
            const CVector& vecSpeed = m_ofSync.vecMoveSpeed;
            if (vecSpeed.x == 0.0f && vecSpeed.y == 0.0f && vecSpeed.z == 0.0f)
            {
                m_pPlayerPed->SetMoveSpeed(vecSpeed);
                if (iElapsed >= 3000)
                    m_byteStatus = 2;
            }
            else if (iElapsed >= 1500)
                m_byteStatus = 2;
            // stale sync: the sticks are released (keys stay), the ped stops in place at the last synced position
            if (iElapsed > 3000)
            {
                m_ofSync.lrAnalog = m_ofSync.udAnalog = 0;
                m_pPlayerPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
                m_pPlayerPed->SetPosition(m_ofSync.vecPos);
            }
        }
    }
    else if (m_byteState == PLAYER_STATE_DRIVER || m_byteState == PLAYER_STATE_PASSENGER)
    {
        uint16 wVeh = m_byteState == PLAYER_STATE_DRIVER ? m_icSync.VehicleID : m_psSync.VehicleID;
        CVehicle* pVehicle = pVehiclePool->GetAt(wVeh);
        if (!pVehicle)
            return;
        m_VehicleID = wVeh;
        m_pCurrentVehicle = pVehicle;
        m_pPlayerPed->DestroyParachute();
        m_byteSeatID = m_byteState == PLAYER_STATE_PASSENGER ? m_psSync.GetSeatID() : 0;

        // only a packet puts it in, one that has just got out stays out
        bool bUpdate = m_byteUpdateFromNetwork != 0;
        m_byteUpdateFromNetwork = 0;
        if (bUpdate && (!m_pPlayerPed->IsInVehicle() || m_pPlayerPed->m_pMyVehicle != pVehicle))
            HandleVehicleEntryExit();
        bool bDriving = m_byteState == PLAYER_STATE_DRIVER && m_pPlayerPed->IsInVehicle();

        bool bTrain = IsTrainVehicleModel(pVehicle->GetModelIndex());
        if (bDriving && bUpdate)
        {
            float fExtra;
            memcpy(&fExtra, &m_icSync.fTrainSpeed, 4);
            if (bTrain)
            {
                if (IsFinite(fExtra))
                    UpdateTrainDriverMatrixAndSpeed(&m_icSync.vecPos, &m_icSync.vecMoveSpeed, fExtra);
            }
            else
                UpdateInCarMatrixAndSpeed(&m_icSync.quat, &m_icSync.vecPos, &m_icSync.vecMoveSpeed);
            ApplyVehicleExtras(pVehicle, fExtra);
            ArmSyncedWeapon(m_icSync.byteCurrentWeapon & 0x3f);
        }
        if (bDriving && !bTrain)
            UpdateVehicleRotation();
        // npc drivers stop dead on a zero synced speed
        const CVector& vecIcSpeed = m_icSync.vecMoveSpeed;
        if (bDriving && m_bIsNPC && vecIcSpeed.x == 0.0f && vecIcSpeed.y == 0.0f && vecIcSpeed.z == 0.0f)
            pVehicle->SetMoveSpeed(vecIcSpeed);
        if (m_pPlayerPed->IsInVehicle())
        {
            // sa-mp's paused status: a driver after 1.5s (3s standing still), a passenger after 3s
            bool bStill = vecIcSpeed.x == 0.0f && vecIcSpeed.y == 0.0f && vecIcSpeed.z == 0.0f;
            if (m_byteState == PLAYER_STATE_PASSENGER ? iElapsed >= 3000 : iElapsed > (bStill ? 3000 : 1500))
                m_byteStatus = 2;
        }
        if (m_byteState == PLAYER_STATE_PASSENGER && bUpdate && m_pPlayerPed->IsInVehicle())
        {
            ArmSyncedWeapon(m_psSync.byteCurrentWeapon & 0x3f);
            if (m_psSync.GetDriveBy() && !m_pPlayerPed->HasDriveBy())
                m_pPlayerPed->StartDriveBy();
            else if (!m_psSync.GetDriveBy() && m_pPlayerPed->HasDriveBy())
                m_pPlayerPed->StopDriveBy();
            m_pPlayerPed->SetCuffed(m_psSync.GetCuffed());
        }
    }

    // sa-mp: held still while the state doesn't match the ped (spawned, wasted, on foot still in a vehicle)
    bool bInVehicle = m_pPlayerPed->IsInVehicle();
    bool bVehicleState = m_byteState == PLAYER_STATE_DRIVER || m_byteState == PLAYER_STATE_PASSENGER;
    if (bVehicleState != bInVehicle || (!bVehicleState && m_byteState != PLAYER_STATE_ONFOOT))
    {
        m_pPlayerPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        m_bPassengerDriveByMode = false;
    }
    if (m_byteStatus == 2 && iElapsed < 1500)
        m_byteStatus = 0;

    // the ped carries the synced health (sa-mp held it at 1000, so the target triangle stayed green);
    // death comes from the server, so it stays above 0 locally
    if (m_byteState != PLAYER_STATE_WASTED)
    {
        m_pPlayerPed->m_nHealth = MAX(m_fReportedHealth, 1.0f);
        m_pPlayerPed->m_nArmour = m_fReportedArmour;
    }

    m_pPlayerPed->CheckParachuteWeapon();
    if (!m_bIsNPC && m_byteState != PLAYER_STATE_WASTED)
        m_pPlayerPed->ProcessHead(m_aimSync.vecAimf1, 1000);
}

void CRemotePlayer::HandleVehicleEntryExit()
{
    if (!m_pCurrentVehicle)
        return;
    if (m_pPlayerPed->IsInVehicle())
        m_pPlayerPed->RemoveFromVehicle();
    PutInCurrentVehicle();
}

void CRemotePlayer::PutInCurrentVehicle()
{
    CVehicle* pVehicle = GetVehicle();
    if (!m_pPlayerPed || !pVehicle)
        return;
    m_pPlayerPed->PutIntoVehicle(pVehicle, m_byteState == PLAYER_STATE_DRIVER ? 0 : m_byteSeatID);
}

void CRemotePlayer::UpdateOnFootPositionAndSpeed(CVector* vecPos, CVector* vecMoveSpeed)
{
    m_vecOnFootTargetPos = *vecPos;
    m_vecOnFootTargetSpeed = *vecMoveSpeed;
    m_pPlayerPed->SetMoveSpeed(*vecMoveSpeed);
}

void CRemotePlayer::UpdateOnFootTargetPosition()
{
    if (!m_pPlayerPed || m_pPlayerPed->IsInVehicle())
        return;
    CVector vecPos = m_pPlayerPed->GetPosition();
    CVector vecDelta = m_vecOnFootTargetPos - vecPos;
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector& d = m_vecPositionInaccuracy;
    if (d.x <= 0.00001f && d.y <= 0.00001f && d.z <= 0.00001f)
        return;
    // past 2 (z 1) the matrix position is just set, a teleport would flush the ped's tasks
    if (d.x > 2.0f || d.y > 2.0f || d.z > 1.0f)
    {
        m_pPlayerPed->SetPosition(m_vecOnFootTargetPos);
        return;
    }
    CVector vecSpeed = m_pPlayerPed->GetMoveSpeed();
    if (d.x > 0.00001f)
        vecSpeed.x += vecDelta.x * 0.1f;
    if (d.y > 0.00001f)
        vecSpeed.y += vecDelta.y * 0.1f;
    if (d.z > 0.00001f)
        vecSpeed.z += vecDelta.z * 0.1f;
    m_pPlayerPed->SetMoveSpeed(vecSpeed);
}

// what's left of the way to the synced rotation: sa-mp turns a quarter of it every frame, here as at its 100 fps
static float GetRotationLag()
{
    return powf(0.75f, CTimer::GetTimeStep() / 0.5f);
}

// every frame: turn towards the synced rotation, then set the heading from it
void CRemotePlayer::UpdateOnFootRotation()
{
    CMatrix& mat = m_pPlayerPed->GetMatrix();
    CGameQuaternion qCur, qOut;
    qCur.Set(mat);
    qOut.Slerp(m_ofSync.quat, qCur, GetRotationLag());
    CMatrix matRot;
    qOut.Get(&matRot);
    mat.GetRight() = matRot.GetRight();
    mat.GetForward() = matRot.GetForward();
    mat.GetUp() = matRot.GetUp();
    float fHeading = RADTODEG(atan2f(-mat.GetForward().x, mat.GetForward().y));
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    else if (fHeading >= 360.0f)
        fHeading -= 360.0f;
    m_pPlayerPed->SetHeadingDeg(fHeading);
}

void CRemotePlayer::UpdateInCarMatrixAndSpeed(CGameQuaternion* quat, CVector* vecPos, CVector* vecMoveSpeed)
{
    m_InCarQuaternion = *quat;
    m_InCarQuaternion.Normalise();
    m_vecInCarTargetPos = *vecPos;
    m_vecInCarTargetSpeed = *vecMoveSpeed;
    if (m_pCurrentVehicle)
        m_pCurrentVehicle->SetMoveSpeed(*vecMoveSpeed);
    UpdateInCarTargetPosition();
}

// every frame: clamp the turn speed to +-0.02 and turn towards the synced rotation
void CRemotePlayer::UpdateVehicleRotation()
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecTurn = m_pCurrentVehicle->GetTurnSpeed();
    vecTurn.x = CLAMP(vecTurn.x, -0.02f, 0.02f);
    vecTurn.y = CLAMP(vecTurn.y, -0.02f, 0.02f);
    vecTurn.z = CLAMP(vecTurn.z, -0.02f, 0.02f);
    m_pCurrentVehicle->SetTurnSpeed(vecTurn.x, vecTurn.y, vecTurn.z);

    CMatrix& veh = m_pCurrentVehicle->GetMatrix();
    CGameQuaternion qCur, qOut;
    qCur.Set(veh);
    qOut.Slerp(m_InCarQuaternion, qCur, GetRotationLag());
    qOut.Normalise();
    CMatrix mat;
    qOut.Get(&mat);
    veh.GetRight() = mat.GetRight();
    veh.GetForward() = mat.GetForward();
    *(CVector*)&veh.xz = *(CVector*)&mat.xz;
}

// on each update: teleport past 8 (z 0.5, 2 for air/boats), else nudge the speed by 6% of the error
void CRemotePlayer::UpdateInCarTargetPosition()
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecPos = m_pCurrentVehicle->GetPosition();
    CVector vecDelta = m_vecInCarTargetPos - vecPos;
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector& d = m_vecPositionInaccuracy;
    if (d.x <= 0.05f && d.y <= 0.05f && d.z <= 0.05f)
        return;

    int apr = m_pCurrentVehicle->GetVehicleAppearance();
    float fMaxZ = (apr == APR_PLANE || apr == APR_HELI || apr == APR_BOAT) ? 2.0f : 0.5f;
    if (d.x > 8.0f || d.y > 8.0f || d.z > fMaxZ)
    {
        m_pCurrentVehicle->SetPosition(m_vecInCarTargetPos);
        m_pCurrentVehicle->SetMoveSpeed(m_vecInCarTargetSpeed);
        return;
    }
    CVector vecSpeed = m_pCurrentVehicle->GetMoveSpeed();
    if (d.x > 0.05f)
        vecSpeed.x += vecDelta.x * 0.06f;
    if (d.y > 0.05f)
        vecSpeed.y += vecDelta.y * 0.06f;
    if (d.z > 0.05f)
        vecSpeed.z += vecDelta.z * 0.06f;
    if (fabsf(vecSpeed.x) > 0.01f || fabsf(vecSpeed.y) > 0.01f || fabsf(vecSpeed.z) > 0.01f)
        m_pCurrentVehicle->SetMoveSpeed(vecSpeed);
}

void CRemotePlayer::UpdateTrainDriverMatrixAndSpeed(CVector* vecPos, CVector* vecMoveSpeed, float fSpeed)
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecCur = m_pCurrentVehicle->GetPosition();
    bool bMoved = fabsf(vecPos->x - vecCur.x) > 10.0f || fabsf(vecPos->y - vecCur.y) > 10.0f;
    if (bMoved)
        CTrain::SetNewTrainPosition((CTrain*)m_pCurrentVehicle, *vecPos); // sa-mp: moved along its track
    m_pCurrentVehicle->SetMoveSpeed(*vecMoveSpeed);
    if (fSpeed >= -100.0f && fSpeed <= 100.0f && m_pCurrentVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        CTrain* pTrain = (CTrain*)m_pCurrentVehicle;
        // nudge the speed by 6% of the error along the track, the track position runs against the front
        // when the train runs backwards
        float fError = 0.0f;
        if (!bMoved)
        {
            fError = DotProduct(*vecPos - vecCur, pTrain->GetForward());
            if (!pTrain->m_nTrainFlags.bDirection)
                fError = -fError;
            if (fabsf(fError) <= 0.05f)
                fError = 0.0f;
        }
        pTrain->LinearSpeed = fSpeed + fError * 0.06f;
    }
}

// siren, landing gear, hydra nozzles, bike lean, health and trailer detach from the driver sync
void CRemotePlayer::ApplyVehicleExtras(CVehicle* pVehicle, float fExtra)
{
    int iModel = pVehicle->GetModelIndex();
    int iType = pVehicle->GetVehicleType();
    if (iModel == 520)
        memcpy(&((CAutomobile*)pVehicle)->m_nSuspensionHydraulics, &m_icSync.fTrainSpeed, 4);
    if ((iType == VEHICLE_TYPE_BIKE || iType == VEHICLE_TYPE_BMX) && fExtra >= -1.0f && fExtra <= 1.0f)
        ((CBike*)pVehicle)->RideAnimData.m_fDesiredLeanAngle = fExtra;
    pVehicle->m_nVehicleFlags.bSirenOrAlarm = m_icSync.byteSirenOn != 0;
    if (iType == VEHICLE_TYPE_PLANE)
    {
        CPlane* pPlane = (CPlane*)pVehicle;
        if (m_icSync.byteLandingGearState == 1 && pPlane->m_fLGearAngle == 0.0f)
            pPlane->SetGearUp();
        else if (m_icSync.byteLandingGearState == 0 && pPlane->m_fLGearAngle == 1.0f)
            pPlane->SetGearDown();
    }
    pVehicle->m_nHealth = m_icSync.fCarHealth;
    uint16 wTrailer = m_icSync.TrailerID;
    if (!wTrailer || wTrailer >= MAX_VEHICLES)
    {
        CVehicle* pTowed = pVehicle->m_pVehicleBeingTowed;
        if (pTowed && pTowed->m_pTowingVehicle == pVehicle)
            CNetVehiclePool::DetachTowed(pTowed);
    }
}

void CRemotePlayer::ProcessSpecialActions(uint8 byteSpecialAction)
{
    m_byteSpecialAction = byteSpecialAction;
    CPlayerPed* pPed = m_pPlayerPed;
    m_bJetpack = byteSpecialAction == SPECIAL_ACTION_USEJETPACK;
    // sa-mp's CRemotePlayer::ProcessSpecialAction, every frame on foot; the crouch key only toggles, a missed
    // toggle is caught up here
    if (byteSpecialAction == SPECIAL_ACTION_DUCK && !pPed->m_nPedFlags.bIsDucking)
    {
        if (!pPed->m_nPedFlags.bInVehicle)
            pPed->GetPedIntelligence()->SetTaskDuckSecondary(0);
        return;
    }
    if (byteSpecialAction != SPECIAL_ACTION_DUCK && pPed->m_nPedFlags.bIsDucking)
        pPed->m_nPedFlags.bIsDucking = false;
    bool bPhone = byteSpecialAction == SPECIAL_ACTION_USECELLPHONE;
    if (bPhone != pPed->UsingCellphone())
    {
        pPed->SetCellphone(bPhone);
        return;
    }
    if (m_bJetpack != pPed->HasJetpack())
    {
        pPed->SetJetpack(m_bJetpack);
        return;
    }
    bool bHandsUp = byteSpecialAction == SPECIAL_ACTION_HANDSUP;
    if (bHandsUp != pPed->HasHandsUp())
        pPed->SetHandsUp(bHandsUp);
    bool bUrinate = byteSpecialAction == SPECIAL_ACTION_URINATE;
    if (bUrinate && !pPed->IsUrinating())
        pPed->StartUrinating(false);
    else if (!bUrinate && pPed->IsUrinating())
        pPed->StopUrinating();
    int iStuff = STUFF_NONE;
    switch (byteSpecialAction)
    {
        case SPECIAL_ACTION_DRINK_BEER:
            iStuff = STUFF_BEER;
            break;
        case SPECIAL_ACTION_DRINK_WINE:
            iStuff = STUFF_WINE;
            break;
        case SPECIAL_ACTION_DRINK_SPRUNK:
            iStuff = STUFF_SPRUNK;
            break;
        case SPECIAL_ACTION_SMOKE_CIGGY:
            iStuff = STUFF_CIGAR;
            break;
    }
    if (iStuff && pPed->GetStuff() != iStuff)
        pPed->GiveStuff(iStuff);
    if (pPed->GetStuff())
    {
        if (iStuff)
            pPed->ApplyStuff(false, false);
        else
            pPed->DropStuff();
    }
    // entering/exiting keep cuffed and carry
    bool bKeep = byteSpecialAction == SPECIAL_ACTION_ENTER_VEHICLE || byteSpecialAction == SPECIAL_ACTION_EXIT_VEHICLE;
    if (byteSpecialAction == SPECIAL_ACTION_CUFFED)
        pPed->SetCuffed(true);
    else if (!bKeep)
        pPed->SetCuffed(false);
    if (byteSpecialAction == SPECIAL_ACTION_CARRY)
        pPed->SetCarrying(true);
    else if (!bKeep)
        pPed->SetCarrying(false);
}

void CRemotePlayer::HandleAnimations()
{
    uint32 dwAnim = m_ofSync.iCurrentAnimationID;
    if (m_dwAppliedAnimation != dwAnim)
    {
        if (dwAnim)
            m_pPlayerPed->ApplyPackedAnimation(dwAnim);
        // sa-mp finishes the vending anim when the eat anim stops
        if (!dwAnim && m_dwAppliedAnimation == 0x1804067c)
        {
            m_pPlayerPed->ApplyAnimation("VENDING", "VEND_EAT_P", 4.0f, false, false, false, false, -1);
            m_ofSync.iCurrentAnimationID = 0xffffffff;
        }
        dwAnim = m_ofSync.iCurrentAnimationID;
        m_dwAppliedAnimation = dwAnim;
        m_bScriptedAnimation = false;
    }
    // the remote's anim ended: a zero length partial anim stops ours
    if (!m_bScriptedAnimation && !dwAnim && m_pPlayerPed->HasNamedAnim())
        m_pPlayerPed->ApplyAnimation("CARRY", "crry_prtial", 4.0f, false, false, false, false, 0);
}

// wSurfInfo: vehicle id below MAX_VEHICLES, object id + MAX_VEHICLES above
CEntity* CRemotePlayer::GetSurfingEntity()
{
    uint16 wID = m_ofSync.wSurfInfo;
    if (m_byteState != PLAYER_STATE_ONFOOT || !wID || wID == 0xffff || wID >= MAX_VEHICLES + MAX_OBJECTS + 1100)
        return nullptr;
    if (wID < MAX_VEHICLES)
        return (CEntity*)pNetGame->GetVehiclePool()->GetAt(wID);
    if (!pNetGame->GetObjectPool())
        return nullptr;
    return (CEntity*)pNetGame->GetObjectPool()->GetAt((uint16)(wID - MAX_VEHICLES));
}

void CRemotePlayer::ApplySurfingMatrix(CEntity* pEntity)
{
    // sa-mp ignores offsets past +-100
    const CVector& vecOff = m_ofSync.vecSurfOffsets;
    if (fabsf(vecOff.x) > 100.0f || fabsf(vecOff.y) > 100.0f || fabsf(vecOff.z) > 100.0f)
        return;
    CVector vecPos = pEntity->GetMatrix() * vecOff;
    m_pPlayerPed->SetPosition(vecPos);
}

void CRemotePlayer::ArmSyncedWeapon(uint8 byteWeapon)
{
    if (byteWeapon >= WEAPONTYPE_LAST_WEAPONTYPE)
        return;
    eWeaponType eType = (eWeaponType)byteWeapon;
    if ((uint8)m_pPlayerPed->GetWeapon()->m_eWeaponType == byteWeapon)
        return;
    m_pPlayerPed->SetCurrentWeapon(eType);
    if ((uint8)m_pPlayerPed->GetWeapon()->m_eWeaponType == byteWeapon)
        return;
    // sa-mp gives the weapon with 9999 ammo then arms it
    if (eType != WEAPONTYPE_UNARMED)
    {
        CWeaponInfo* pInfo = CWeaponInfo::GetWeaponInfo(eType, 1);
        if (pInfo && pInfo->GetModelId() > 0)
            LoadModel(pInfo->GetModelId());
        m_pPlayerPed->GiveWeapon(eType, 9999, false);
    }
    m_pPlayerPed->SetCurrentWeapon(eType);
}

void CRemotePlayer::StoreOnFootFullSyncData(ONFOOT_SYNC_DATA* pData, uint32 dwTime)
{
    m_pCurrentVehicle = nullptr;
    // drop packets older than the last one applied
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    memcpy(&m_ofSync, pData, sizeof(ONFOOT_SYNC_DATA));
    if ((int)m_ofSync.iCurrentAnimationID < 0)
        m_ofSync.iCurrentAnimationID = 0;
    m_byteSpecialAction = pData->byteSpecialAction;
    m_fReportedHealth = pData->byteHealth;
    m_fReportedArmour = pData->byteArmour;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = TickCount();
    // sa-mp: on foot while still in a car warps out where the ped stands. one leaving it gets out as the exit rpc
    // does (which may never come), one entering it is let be only just after it got in
    if (m_pPlayerPed && m_pPlayerPed->IsInVehicle() && !m_pPlayerPed->HasLeaveCarTask())
    {
        if (m_byteSpecialAction == SPECIAL_ACTION_EXIT_VEHICLE)
            ExitVehicle();
        else if (m_byteSpecialAction != SPECIAL_ACTION_ENTER_VEHICLE || TickCount() - m_dwWaitForEntryExitAnims > ENTER_VEHICLE_SYNC_GRACE)
            m_pPlayerPed->WarpFromVehicle(m_pPlayerPed->GetPosition());
    }
    SetState(PLAYER_STATE_ONFOOT);
}

void CRemotePlayer::StoreInCarFullSyncData(INCAR_SYNC_DATA* pData, uint32 dwTime)
{
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    memcpy(&m_icSync, pData, sizeof(INCAR_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = TickCount();
    SetState(PLAYER_STATE_DRIVER);
}

void CRemotePlayer::StorePassengerFullSyncData(PASSENGER_SYNC_DATA* pData)
{
    memcpy(&m_psSync, pData, sizeof(PASSENGER_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_bPassengerDriveByMode = pData->GetDriveBy();
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = TickCount();
    SetState(PLAYER_STATE_PASSENGER);
}

void CRemotePlayer::StoreAimSyncData(AIM_SYNC_DATA* pData)
{
    memcpy(&m_aimSync, pData, sizeof(AIM_SYNC_DATA));
    if (!m_pPlayerPed)
        return;
    // sa-mp ignores aim pitches outside +-100
    if (pData->fAimZ >= -100.0f && pData->fAimZ <= 100.0f && m_pPlayerPed->GetPlayerData())
        m_pPlayerPed->GetPlayerData()->m_fLookPitch = pData->fAimZ;
    // 3 reloading, 2 more than one bullet, 0/1 last bullet or none
    CWeapon* pWeapon = m_pPlayerPed->GetWeapon();
    uint8 byteState = pData->GetWeaponState();
    if (byteState == 3)
        pWeapon->m_eState = WEAPONSTATE_RELOADING;
    else if (byteState != 2)
        pWeapon->m_nAmmoInClip = byteState;
    else if (pWeapon->m_nAmmoInClip < 2)
        pWeapon->m_nAmmoInClip = 2;
}

void CRemotePlayer::StoreTrailerSyncData(TRAILER_SYNC_DATA* pData)
{
    memcpy(&m_trSync, pData, sizeof(TRAILER_SYNC_DATA));
    uint16 wID = pData->trailerID;
    if (!wID || wID == 0xffff || !pNetGame)
        return;
    CVehicle* pTrailer = pNetGame->GetVehiclePool()->GetAt(wID);
    // looked up again, the vehicle may have been deleted since the last frame
    CVehicle* pTractor = m_pCurrentVehicle ? pNetGame->GetVehiclePool()->GetAt(m_VehicleID) : nullptr;
    if (!pTractor || !pTrailer)
        return;
    if (!IsTrailerVehicleModel(pTrailer->GetModelIndex()) && pTractor->GetModelIndex() != 525)
        return;
    // COMMAND_ATTACH_TRAILER_TO_CAB
    if (pTractor->m_pVehicleBeingTowed != pTrailer)
        pTrailer->SetTowLink(pTractor, true);

    CVector vecCur = pTrailer->GetPosition();
    CVector vecDelta = pData->vecPos - vecCur;
    if (fabsf(vecDelta.x) <= 0.5f && fabsf(vecDelta.y) <= 0.5f && fabsf(vecDelta.z) <= 0.5f)
        return;

    CGameQuaternion q = pData->quat;
    CMatrix mat;
    q.Get(&mat);
    CMatrix& tm = pTrailer->GetMatrix();
    tm.GetRight() = mat.GetRight();
    tm.GetForward() = mat.GetForward();
    *(CVector*)&tm.xz = *(CVector*)&mat.xz;

    if (fabsf(vecDelta.x) > 6.0f || fabsf(vecDelta.y) > 6.0f || fabsf(vecDelta.z) > 3.0f)
    {
        pTrailer->SetPosition(pData->vecPos);
        pTrailer->SetMoveSpeed(pData->vecMoveSpeed);
        pTrailer->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
        return;
    }
    pTrailer->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
    CVector vecSpeed = pTrailer->GetMoveSpeed();
    if (fabsf(vecDelta.x) > 0.05f)
        vecSpeed.x += vecDelta.x * 0.025f;
    if (fabsf(vecDelta.y) > 0.05f)
        vecSpeed.y += vecDelta.y * 0.025f;
    if (fabsf(vecDelta.z) > 0.05f)
        vecSpeed.z += vecDelta.z * 0.025f;
    pTrailer->SetMoveSpeed(vecSpeed);
}

static bool IsWithin(const CVector& vec, float fLimit)
{
    return fabsf(vec.x) <= fLimit && fabsf(vec.y) <= fLimit && fabsf(vec.z) <= fLimit;
}

void CRemotePlayer::StoreUnoccupiedSyncData(UNOCCUPIED_SYNC_DATA* pData)
{
    uint16 wID = pData->VehicleID;
    if (!wID || wID == 0xffff || !pNetGame)
        return;
    CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(wID);
    NetVehicle* pNet = pNetGame->GetVehiclePool()->GetSlot(wID);
    if (pNet)
        pNet->wUnoccupiedSyncer = m_wPlayerID;
    if (!pVehicle || pVehicle->pDriver || pVehicle->m_pTowingVehicle)
        return;
    const CVector& vecPos = pData->vecPos;
    if (!IsWithin(pData->vecRoll, 1.0f) || !IsWithin(pData->vecDirection, 1.0f) || !IsWithin(pData->vecMoveSpeed, 100.0f) || !IsWithin(pData->vecTurnSpeed, 100.0f) ||
        fabsf(vecPos.x) >= 20000.0f || fabsf(vecPos.y) >= 20000.0f || vecPos.z <= -10000.0f || vecPos.z >= 100000.0f)
        return;
    CVector vecCur = pVehicle->GetPosition();
    CVector vecDelta = pData->vecPos - vecCur;
    if (fabsf(vecDelta.x) <= 0.1f && fabsf(vecDelta.y) <= 0.1f && fabsf(vecDelta.z) <= 0.1f)
        return;
    CMatrix& mat = pVehicle->GetMatrix();
    mat.GetRight() = pData->vecRoll;
    mat.GetForward() = pData->vecDirection;
    *(CVector*)&mat.xz = CrossProduct(pData->vecRoll, pData->vecDirection);
    pVehicle->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
    // teleport past 6 (z 3), else 6% speed correction
    if (fabsf(vecDelta.x) > 6.0f || fabsf(vecDelta.y) > 6.0f || fabsf(vecDelta.z) > 3.0f)
    {
        pVehicle->SetPosition(pData->vecPos);
        pVehicle->SetMoveSpeed(pData->vecMoveSpeed);
        return;
    }
    CVector vecSpeed = pData->vecMoveSpeed;
    if (fabsf(vecDelta.x) > 0.05f)
        vecSpeed.x += vecDelta.x * 0.06f;
    if (fabsf(vecDelta.y) > 0.05f)
        vecSpeed.y += vecDelta.y * 0.06f;
    if (fabsf(vecDelta.z) > 0.05f)
        vecSpeed.z += vecDelta.z * 0.06f;
    pVehicle->SetMoveSpeed(vecSpeed);
    if (pNet)
        pNet->bRemoteUnoccupiedSync = true;
}

// sa-mp's UpdateBullet: arm the weapon and fire it from the synced origin at the synced hit for the effects
// sa-mp's CRemotePlayer::UpdateBullet: the shot is fired here toward what it hit there (Weapons/PedShots.cpp)
void CRemotePlayer::StoreBulletSyncData(BULLET_SYNC_DATA* pData)
{
    if (!m_pPlayerPed || !pNetGame)
        return;
    ShotData shot;
    shot.vecOrigin = pData->vecOrigin;
    shot.vecTarget = pData->vecHitPos;
    shot.vecOffset = pData->vecOffsets;
    shot.pEntity = nullptr;
    if (pData->byteHitType != BULLET_HIT_TYPE_NONE)
    {
        const CVector& o = shot.vecOffset;
        if (o.x > 300.0f || o.x < -300.0f || o.y > 300.0f || o.y < -300.0f || o.z > 300.0f || o.z < -300.0f)
            return;
        if (pData->byteHitType == BULLET_HIT_TYPE_PLAYER)
        {
            CPlayerPool* pPool = pNetGame->GetPlayerPool();
            if (pData->wHitID == pPool->GetLocalPlayerID())
                shot.pEntity = GetLocalPed();
            else
            {
                if (pData->wHitID == m_wPlayerID)
                    return;
                CRemotePlayer* pRemote = pPool->GetSlotState(pData->wHitID) ? pPool->GetAt(pData->wHitID) : nullptr;
                if (pRemote)
                    shot.pEntity = pRemote->GetPlayerPed();
            }
        }
        else if (pData->byteHitType == BULLET_HIT_TYPE_VEHICLE)
            shot.pEntity = pNetGame->GetVehiclePool()->GetAt(pData->wHitID);
    }
    ArmSyncedWeapon(pData->byteWeaponID);
    // the synced shot doesn't say the hand: twin weapons' take turns, as their fire does
    bool bLHand = false;
    if (CWeaponInfo::GetWeaponInfo(m_pPlayerPed->GetWeapon()->m_eWeaponType, m_pPlayerPed->GetWeaponSkill())->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) &&
        !m_pPlayerPed->m_nPedFlags.bLeftArmBlocked && !m_pPlayerPed->m_nPedFlags.bInVehicle)
    {
        m_bShotLHand = !m_bShotLHand;
        bLHand = m_bShotLHand;
    }
    m_pPlayerPed->FireWeapon(&shot, bLHand);
}

void CRemotePlayer::ShowGlobalMarker(short sX, short sY, short sZ)
{
    if (!pNetGame || m_pPlayerPed)
    {
        HideGlobalMarker();
        return;
    }
    m_sGlobalMarkerPos[0] = sX;
    m_sGlobalMarkerPos[1] = sY;
    m_sGlobalMarkerPos[2] = sZ;
    HideGlobalMarker();
    m_iGlobalMarker = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(sX, sY, sZ), 0, BLIPDISPLAY_BLIPONLY, NULL);
    CRadar::ChangeBlipColour(m_iGlobalMarker, m_wPlayerID);
    m_bShowGlobalMarker = true;
}

void CRemotePlayer::HideGlobalMarker()
{
    if (m_iGlobalMarker != -1)
        CRadar::ClearBlip(m_iGlobalMarker);
    m_iGlobalMarker = -1;
    m_bShowGlobalMarker = false;
}

bool CRemotePlayer::Spawn(uint8 byteTeam, int iSkin, CVector* vecPos, float fRotation, uint32 dwColor, uint8 byteFightingStyle)
{
    if (m_pPlayerPed)
        Remove();
    HideGlobalMarker();

    int iSlot = AllocPlayerSlot();
    if (iSlot < 0)
        return false;
    CPlayerPed* pPed = CreatePlayerPedInSlot(iSlot, iSkin, *vecPos, fRotation);
    if (!pPed)
    {
        FreePlayerSlot(iSlot);
        return false;
    }
    m_iGameSlot = iSlot;
    m_pPlayerPed = pPed;
    pPed->m_wNetPoolID = m_wPlayerID;
    m_byteTeam = byteTeam;
    if (dwColor)
        SetPlayerColor(dwColor);
    memset(&s_LastKeys[iSlot], 0, sizeof(CControllerState));
    memset(&s_PrevKeys[iSlot], 0, sizeof(CControllerState));
    s_KeysFrame[iSlot] = ~0u;
    if (byteFightingStyle != 4)
        pPed->SetFightingStyle(byteFightingStyle);
    ResetAllSyncAttributes();
    // ped arrow blip when the server shows player markers
    if (m_iArrowMarker != -1)
        CRadar::ClearBlip(m_iArrowMarker);
    m_iArrowMarker = -1;
    if (pNetGame->GetSettings()->iShowPlayerMarkers)
    {
        // as ADD_BLIP_FOR_CHAR (scale 3), then sa-mp's colour (player id, see the radar colour hook) and blip only mode
        m_iArrowMarker = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed), 1, BLIPDISPLAY_BOTH, "");
        CRadar::ChangeBlipScale(m_iArrowMarker, 3);
        CRadar::ChangeBlipColour(m_iArrowMarker, m_wPlayerID);
        CRadar::ChangeBlipDisplay(m_iArrowMarker, BLIPDISPLAY_BLIPONLY);
    }
    m_vecOnFootTargetPos = *vecPos;
    m_fReportedHealth = 100.0f;
    m_dwLastRecvTick = TickCount();
    m_byteState = PLAYER_STATE_SPAWNED;
    return true;
}

void CRemotePlayer::Remove()
{
    if (m_iArrowMarker != -1)
        CRadar::ClearBlip(m_iArrowMarker);
    m_iArrowMarker = -1;
    if (m_iGameSlot >= 0)
    {
        DestroyPlayerPedInSlot(m_iGameSlot);
        FreePlayerSlot(m_iGameSlot);
    }
    m_iGameSlot = -1;
    m_pPlayerPed = nullptr;
    m_bRemovedForRC = false;
    m_byteState = PLAYER_STATE_NONE;
    m_bShowNameTag = true;
    ResetAllSyncAttributes();
}

void CRemotePlayer::HandleDeath()
{
    if (m_pPlayerPed)
        m_pPlayerPed->NetKill();
    SetState(PLAYER_STATE_WASTED);
    ResetAllSyncAttributes();
}

void CRemotePlayer::EnterVehicle(uint16 wVehicleID, bool bPassenger)
{
    if (!pNetGame || !m_pPlayerPed)
        return;
    CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (!pVehicle || m_pPlayerPed->IsInVehicle())
        return;
    ClearSyncedKeys();
    m_pPlayerPed->EnterVehicle(pVehicle, bPassenger);
    m_dwWaitForEntryExitAnims = TickCount();
}

void CRemotePlayer::ExitVehicle()
{
    if (!m_pPlayerPed || !m_pPlayerPed->IsInVehicle())
        return;
    ClearSyncedKeys();
    m_pPlayerPed->ExitVehicle();
    m_dwWaitForEntryExitAnims = TickCount();
}

void CRemotePlayer::Say(const char* szText)
{
    if (!pNetGame || !pChatWindow)
        return;
    const char* szName = pNetGame->GetPlayerPool()->GetPlayerName(m_wPlayerID);
    if (szName)
        pChatWindow->AddChatMessage(szName, GetPlayerColorAsARGB(), szText);
}

void CRemotePlayer::SetPlayerColor(uint32 dwColor)
{
    m_dwPlayerColor = dwColor;
    NetSetPlayerColor(m_wPlayerID, dwColor);
    if (m_iGlobalMarker != -1)
        CRadar::ChangeBlipColour(m_iGlobalMarker, dwColor);
    if (m_iArrowMarker != -1)
        CRadar::ChangeBlipColour(m_iArrowMarker, dwColor);
}

// sa-mp reads the shared colour table, so an unset colour is the id's palette entry
uint32 CRemotePlayer::GetPlayerColorAsRGBA()
{
    return NetGetPlayerColor(m_wPlayerID);
}

// alpha forced opaque as sa-mp, a hidden marker colour still shows the name
uint32 CRemotePlayer::GetPlayerColorAsARGB()
{
    return (NetGetPlayerColor(m_wPlayerID) >> 8) | 0xff000000;
}

float CRemotePlayer::GetDistanceFromLocalPlayer()
{
    CPed* pLocal = GetLocalPed();
    if (!m_pPlayerPed || !pLocal)
        return 10000.0f;
    return (m_pPlayerPed->GetPosition() - pLocal->GetPosition()).Magnitude();
}

// sa-mp CPed::SetKeys: synced key word to an engine controller state
static void BuildControllerState(CControllerState& out, const CControllerState& last, uint16 lr, uint16 ud, uint16 keys, bool bInVehicle, bool bJetpack)
{
    memset(&out, 0, sizeof(out));
    out.LeftStickX = (int16)lr;
    out.LeftStickY = (int16)ud;
    if (keys & 0x1)
        out.LeftShoulder1 = 255;
    if ((keys & 0x2) && bInVehicle)
        out.ShockButtonL = 255;
    if (keys & 0x4)
        out.ButtonCircle = 255;
    if (keys & 0x8)
        out.ButtonCross = 255;
    if ((keys & 0x10) && !bJetpack)
        out.ButtonTriangle = 255;
    if (keys & 0x20)
        out.ButtonSquare = 255;
    if (keys & 0x40)
        out.RightShoulder2 = 255;
    if (keys & 0x80)
        out.RightShoulder1 = 255;
    if (keys & 0x100)
        out.LeftShoulder2 = 255;
    if (keys & 0x200)
        out.ShockButtonR = 255;
    if (keys & 0x400)
        out.m_bPedWalk = 255;
    int ry = (keys >> 11) & 3;
    out.RightStickY = ry == 2 ? 128 : ry == 1 ? -128 : 0;
    int rx = (keys >> 13) & 3;
    out.RightStickX = rx == 2 ? 128 : rx == 1 ? -128 : 0;
    (void)last;
}

void CRemotePlayer::ApplyControlState(bool bSwapFocus)
{
    if (m_bControlStateApplied || !m_pPlayerPed || m_iGameSlot < 0)
        return;
    NetSavedControl* s = (NetSavedControl*)m_SavedPad;
    CPad* pad0 = CPad::GetPad(0);
    CPad* pad1 = CPad::GetPad(1);
    s->pad0New = pad0->NewState;
    s->pad0Old = pad0->OldState;
    s->pad1New = pad1->NewState;
    s->pad1Old = pad1->OldState;
    // sa-mp swaps the whole pad, the remote one has no disabled controls (local togglecontrollable)
    s->pad0Disable = pad0->DisablePlayerControls;
    s->pad1Disable = pad1->DisablePlayerControls;
    pad0->DisablePlayerControls = pad1->DisablePlayerControls = 0;
    // the local mouse doesn't steer a remote player's vehicle
    s->bMouseSteering = CVehicle::m_bEnableMouseSteering;
    s->bMouseFlying = CVehicle::m_bEnableMouseFlying;
    CVehicle::m_bEnableMouseSteering = CVehicle::m_bEnableMouseFlying = false;

    // sa-mp: no keys while the state doesn't match the ped (spawned, wasted, on foot still in a vehicle)
    uint16 lr = 0, ud = 0, keys = 0;
    bool bInVehicle = m_pPlayerPed->IsInVehicle();
    if (m_byteState == PLAYER_STATE_DRIVER && bInVehicle)
        lr = m_icSync.lrAnalog, ud = m_icSync.udAnalog, keys = m_icSync.wKeys;
    else if (m_byteState == PLAYER_STATE_PASSENGER && bInVehicle)
        lr = m_psSync.lrAnalog, ud = m_psSync.udAnalog, keys = m_psSync.wKeys;
    else if (m_byteState == PLAYER_STATE_ONFOOT && !bInVehicle)
        lr = m_ofSync.lrAnalog, ud = m_ofSync.udAnalog, keys = m_ofSync.wKeys;

    CControllerState& last = s_LastKeys[m_iGameSlot];
    CControllerState& prev = s_PrevKeys[m_iGameSlot];
    if (s_KeysFrame[m_iGameSlot] != CTimer::m_FrameCounter)
    {
        CControllerState now;
        BuildControllerState(now, last, lr, ud, keys, bInVehicle, m_bJetpack);
        prev = last;
        last = now;
        s_KeysFrame[m_iGameSlot] = CTimer::m_FrameCounter;
    }
    // remote peds read pad 1, engine code also reads pad 0 for the focused player
    pad0->NewState = pad1->NewState = last;
    pad0->OldState = pad1->OldState = prev;

    m_SavedPlayerInFocus = CWorld::PlayerInFocus;
    if (bSwapFocus)
        CWorld::PlayerInFocus = (uint8)m_iGameSlot;

    // aim: sa-mp swaps TheCamera.Cams[0]
    CCam& cam = TheCamera.Cams[0];
    s->front = cam.Front;
    s->source = cam.Source;
    s->sourceBeforeLookBehind = cam.SourceBeforeLookBehind;
    s->up = cam.Up;
    s->mode = cam.Mode;
    s->weaponMode = TheCamera.PlayerWeaponMode;
    s->aimingTarget = TheCamera.m_cvecAimingTargetCoors;
    s->fov = cam.FOV;
    s->aspect = CDraw::GetAspectRatio();
    for (int i = 0; i < NUM_WEAPON_SKILL_STATS; i++)
    {
        s->skills[i] = CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i];
        CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i] = 999.0f;
    }

    cam.Front = m_aimSync.vecAimf1;
    cam.Source = m_aimSync.vecAimPos;
    cam.SourceBeforeLookBehind = m_aimSync.vecAimPos;
    CVector vecRight = CrossProduct(cam.Front, CVector(0.0f, 0.0f, 1.0f));
    vecRight.Normalise();
    cam.Up = CrossProduct(vecRight, cam.Front);
    cam.Mode = m_aimSync.byteCamMode;
    // the ped's tasks set and clear the weapon camera, that must not reach the local player's
    TheCamera.PlayerWeaponMode.Mode = m_aimSync.byteCamMode == CCam::MODE_FOLLOWPED ? CCam::MODE_NONE : m_aimSync.byteCamMode;
    cam.FOV = m_aimSync.GetCamExtZoom() * (1.0f / 63.0f) * 35.0f + 35.0f;
    CDraw::SetAspectRatio(m_aimSync.aspect_ratio * (1.0f / 255.0f) + 1.0f);

    m_bControlStateApplied = true;
}

void CRemotePlayer::RestoreControlState()
{
    if (!m_bControlStateApplied)
        return;
    NetSavedControl* s = (NetSavedControl*)m_SavedPad;
    CPad* pad0 = CPad::GetPad(0);
    CPad* pad1 = CPad::GetPad(1);
    pad0->NewState = s->pad0New;
    pad0->OldState = s->pad0Old;
    pad1->NewState = s->pad1New;
    pad1->OldState = s->pad1Old;
    pad0->DisablePlayerControls = s->pad0Disable;
    pad1->DisablePlayerControls = s->pad1Disable;
    CVehicle::m_bEnableMouseSteering = s->bMouseSteering;
    CVehicle::m_bEnableMouseFlying = s->bMouseFlying;
    CWorld::PlayerInFocus = m_SavedPlayerInFocus;

    CCam& cam = TheCamera.Cams[0];
    cam.Front = s->front;
    cam.Source = s->source;
    cam.SourceBeforeLookBehind = s->sourceBeforeLookBehind;
    cam.Up = s->up;
    cam.Mode = s->mode;
    TheCamera.PlayerWeaponMode = s->weaponMode;
    TheCamera.m_cvecAimingTargetCoors = s->aimingTarget;
    cam.FOV = s->fov;
    CDraw::SetAspectRatio(s->aspect);
    for (int i = 0; i < NUM_WEAPON_SKILL_STATS; i++)
        CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i] = s->skills[i];

    m_bControlStateApplied = false;
}

bool CRemotePlayer::BeginPedControl(CPlayerPed* pPed)
{
    if (!pNetGame || !pPed)
        return false;
    if (pPed == CWorld::Players[0].pPed)
    {
        // cuffed / carry block buttons of the local pad (sa-mp's ped process hook)
        pPed->BlockInput(CPad::GetPad(0)->NewState);
        return false;
    }
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromPed(pPed);
    if (!pRemote)
        return false;
    pRemote->ApplyControlState();
    return true;
}

void CRemotePlayer::EndPedControl(CPlayerPed* pPed)
{
    if (!pNetGame || !pPed)
        return;
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromPed(pPed);
    if (pRemote)
        pRemote->RestoreControlState();
}

CRemotePlayer* CRemotePlayer::FindFromPed(CPed* pPed)
{
    if (!pNetGame || !pNetGame->GetPlayerPool() || !pPed)
        return nullptr;
    return pNetGame->GetPlayerPool()->FindRemotePlayerFromPed(pPed);
}

// sa-mp's remote vehicle and shot hooks: the remote player's synced pad, without the focus, around a call
bool CRemotePlayer::BeginControl(CPed* pPed)
{
    CRemotePlayer* pRemote = FindFromPed(pPed);
    if (!pRemote || pRemote->IsControlStateApplied())
        return false;
    pRemote->ApplyControlState(false);
    return true;
}

void CRemotePlayer::EndControl(CPed* pPed)
{
    if (CRemotePlayer* pRemote = FindFromPed(pPed))
        pRemote->RestoreControlState();
}
