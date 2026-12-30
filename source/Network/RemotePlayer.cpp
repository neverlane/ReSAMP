#include "RemotePlayer.h"

#include "../Animation/AnimManager.h"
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
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Tasks/TaskCarUtils.h"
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
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "LocalPlayer.h"
#include "NetGame.h"
#include "Pools/ObjectPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <string.h>

// how long after getting into a car an on foot sync that's still entering it is let be
#define ENTER_VEHICLE_SYNC_GRACE 10000
// one on foot without packets for so long stands where the last one had it
#define SYNC_OVER_MS 3000
#define REMOTE_AMMO 9999
#define REMOTE_AMMO_MIN 500

// how far ahead of its last packet a driven vehicle is shown at most
static const float SYNC_MOST_AHEAD_MS = 300.0f;
// a driven vehicle this near its synced place is there
static const float SYNC_LEAST_ERROR = 0.05f;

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
    m_byteTeam = 255;            // no team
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
    m_wLastKeys = m_wPressedKeys = 0;
    m_nKeysFrame = ~0u;
    m_fSprint = 1.0f;
    m_bShowGlobalMarker = false;
    m_sGlobalMarkerPos[0] = m_sGlobalMarkerPos[1] = m_sGlobalMarkerPos[2] = 0;
    m_iGlobalMarker = -1;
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
    m_vecOnFootSpeedFromError = CVector(0.0f, 0.0f, 0.0f);
    m_vecPositionInaccuracy = CVector(0.0f, 0.0f, 0.0f);
    m_fInCarTurnSpeed = 0.0f;
    m_fLate = 0.0f;
    m_fUsualLate = 0.0f;
    m_vecInCarTurnFrom = CVector(0.0f, 0.0f, 0.0f);
    m_dwInCarTurnTick = 0;
    m_dwInCarTouchTick = 0;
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

bool CRemotePlayer::WalksBySync()
{
    if (!m_pPlayerPed || m_byteState != PLAYER_STATE_ONFOOT || GetSurfingEntity() || m_ofSync.byteSpecialAction == SPECIAL_ACTION_ENTER_VEHICLE ||
        m_ofSync.byteSpecialAction == SPECIAL_ACTION_EXIT_VEHICLE || m_pPlayerPed->HasLeaveCarTask())
        return false;
    CTask* pTask = m_pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    int iType = pTask ? pTask->GetTaskType() : CTaskTypes::TASK_NONE;
    return iType != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER && iType != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER &&
           iType != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED && iType != CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED;
}

bool CRemotePlayer::GetWalkedPlace(uint32 nNow, CVector& vecPos, CVector& vecSpeed)
{
    const uint32 SYNC_GOES_ON_MS = 500;
    if (m_byteState != PLAYER_STATE_ONFOOT)
        return false;
    // where it is at its last turn's time, the packet may have come after that
    const uint32 nElapsed = (uint32)CMaths::Max((int32)(nNow - m_dwLastRecvTick) + m_fLate - CWorldTick::GetLateMs(m_pPlayerPed), 0.0f);
    vecPos = m_ofSync.vecPos;
    if (nElapsed <= SYNC_OVER_MS)
        vecPos += m_ofSync.vecMoveSpeed * (CMaths::Min(nElapsed, SYNC_GOES_ON_MS) * TIMER_STEPS_PER_SECOND / 1000.0f);
    vecSpeed = nElapsed > SYNC_GOES_ON_MS ? CVector(0.0f, 0.0f, 0.0f) : m_ofSync.vecMoveSpeed;
    return true;
}

bool CRemotePlayer::OnlyWalks()
{
    const uint16 KEY_SPRINT_HELD = 0x8, KEY_WALK_HELD = 0x400;
    return m_byteState == PLAYER_STATE_ONFOOT && m_ofSync.byteSpecialAction == SPECIAL_ACTION_NONE && !(m_ofSync.wKeys & ~(KEY_SPRINT_HELD | KEY_WALK_HELD));
}

bool CRemotePlayer::HasNewPlace()
{
    const float LEAST_WAY = 0.05f;
    const bool bDrives = m_byteState == PLAYER_STATE_DRIVER && m_pCurrentVehicle;
    const CVector& vecSpeed = bDrives ? m_icSync.vecMoveSpeed : m_ofSync.vecMoveSpeed;
    if (GetSyncedKeys() != m_wLastKeys || vecSpeed.x != 0.0f || vecSpeed.y != 0.0f || vecSpeed.z != 0.0f)
        return true;
    if (bDrives)
        return (m_icSync.vecPos - m_pCurrentVehicle->GetPosition()).Magnitude2D() > LEAST_WAY;
    return (m_ofSync.vecPos - m_pPlayerPed->GetPosition()).Magnitude2D() > LEAST_WAY || m_pPlayerPed->GetMoveState() > PEDMOVE_STILL;
}

bool CRemotePlayer::HoldsFire()
{
    const uint16 KEY_FIRE_HELD = 0x4, KEY_AIM_HELD = 0x80;
    return m_pPlayerPed && (GetSyncedKeys() & (KEY_FIRE_HELD | KEY_AIM_HELD));
}

static CVector RotatedZ(const CVector& vec, float fAngle)
{
    const float fSin = sinf(fAngle), fCos = cosf(fAngle);
    return CVector(vec.x * fCos - vec.y * fSin, vec.x * fSin + vec.y * fCos, vec.z);
}

// sa-mp has a vehicle where its packet says, so as far behind as the packet is old. here it's carried on from there by its
// speed and its turning since the packet should have come. past the most it stays there: its driver has paused or left
bool CRemotePlayer::GetDrivenPlace(SDrivenPlace& place)
{
    if (m_byteState != PLAYER_STATE_DRIVER)
        return false;
    // it goes with the ground, which isn't known ahead: up and down not steeper than this
    const float MOST_SLOPE = 0.35f, FREE_HEIGHT = 0.2f;
    const CVector& vecSpeed = m_icSync.vecMoveSpeed;
    place.vecPos = m_icSync.vecPos;
    place.vecSpeed = CVector(0.0f, 0.0f, 0.0f);
    place.fTurnSpeed = 0.0f;
    m_InCarQuaternion.Get(&place.mat);
    if (vecSpeed.x == 0.0f && vecSpeed.y == 0.0f && vecSpeed.z == 0.0f)
        return true;

    // where it is at its vehicle's last turn's time
    const float fAhead = CMaths::Max(TickCount() - m_dwLastRecvTick + m_fLate, 0.0f) - (m_pCurrentVehicle ? CWorldTick::GetLateMs(m_pCurrentVehicle) : 0.0f);
    const float fSteps = CMaths::Min(fAhead, SYNC_MOST_AHEAD_MS) * TIMER_STEPS_PER_SECOND / 1000.0f;
    const float fAngle = m_fInCarTurnSpeed * fSteps;
    CVector vecAhead = RotatedZ(vecSpeed, fAngle * 0.5f) * fSteps;
    const int32 type = m_pCurrentVehicle ? m_pCurrentVehicle->GetVehicleType() : VEHICLE_TYPE_CAR;
    if (type != VEHICLE_TYPE_PLANE && type != VEHICLE_TYPE_HELI)
    {
        const float fMostHeight = vecAhead.Magnitude2D() * MOST_SLOPE + FREE_HEIGHT;
        vecAhead.z = CLAMP(vecAhead.z, -fMostHeight, fMostHeight);
    }
    place.vecPos += vecAhead;
    place.mat.GetRight() = RotatedZ(place.mat.GetRight(), fAngle);
    place.mat.GetForward() = RotatedZ(place.mat.GetForward(), fAngle);
    place.mat.GetUp() = RotatedZ(place.mat.GetUp(), fAngle);
    if (fAhead > SYNC_MOST_AHEAD_MS)
        return true;
    place.vecSpeed = RotatedZ(vecSpeed, fAngle);
    place.fTurnSpeed = m_fInCarTurnSpeed;
    return true;
}

// how long a player went from one packet's place to the next one's, in milliseconds: the way and the speeds tell it to one or
// two. there's no time in the packets, and they come up to 100 ms late, each by another time. 0 when it stands or was put there
template <typename T>
static float GetWayTime(const T& from, const T& to)
{
    const float LEAST_SPEED = 0.04f, MOST_MS = 600.0f, MOST_ASIDE = 0.35f, FREE_ASIDE = 0.1f;
    CVector vecWay = to.vecPos - from.vecPos, vecSpeed = (from.vecMoveSpeed + to.vecMoveSpeed) * 0.5f;
    vecWay.z = vecSpeed.z = 0.0f;
    const float fSpeed = vecSpeed.Magnitude2D();
    if (from.vecMoveSpeed.Magnitude2D() < LEAST_SPEED || to.vecMoveSpeed.Magnitude2D() < LEAST_SPEED || fSpeed < LEAST_SPEED)
        return 0.0f;
    const float fAside = fabsf(vecWay.x * vecSpeed.y - vecWay.y * vecSpeed.x) / fSpeed;
    const float fTime = DotProduct(vecWay, vecSpeed) / (fSpeed * fSpeed) * 1000.0f / TIMER_STEPS_PER_SECOND;
    return fTime > 0.0f && fTime < MOST_MS && fAside < vecWay.Magnitude2D() * MOST_ASIDE + FREE_ASIDE ? fTime : 0.0f;
}

// before the packet is stored: how late it came by its player's clock. returns the time from the last one by that clock, 0
// when it can't be told
template <typename T>
float CRemotePlayer::UpdateLate(const T& last, const T& next, bool bGoesOn, uint32 nSinceLast, float fForgotten)
{
    // the earliest packets are in time. that's forgotten slowly: the way here may get longer
    const float MOST_LATE_MS = 300.0f, USUAL_PART = 0.05f;
    const uint32 PAUSED_MS = 1000;
    const float fWay = bGoesOn && nSinceLast < PAUSED_MS ? GetWayTime(last, next) : 0.0f;
    if (fWay > 0.0f)
    {
        m_fLate = CMaths::Max(m_fLate + nSinceLast - fWay - fWay * fForgotten, 0.0f);
        if (m_fLate > MOST_LATE_MS)
            m_fLate = 0.0f;
        m_fUsualLate += (m_fLate - m_fUsualLate) * USUAL_PART;
    }
    else
        m_fLate = m_fUsualLate;
    return fWay;
}

static CVector GetForward(CGameQuaternion quat)
{
    CMatrix mat;
    quat.Normalise();
    quat.Get(&mat);
    return mat.GetForward();
}

// before the packet is stored: how late it came and how fast the vehicle turns, by its driver's clock
void CRemotePlayer::UpdateInCarClock(const INCAR_SYNC_DATA& next, uint32 nCame)
{
    // without the driver's clock the direction is looked at no more often than this, the packets come unevenly
    const uint32 LEAST_MS = 70, MOST_MS = 400;
    // faster than any car turns: it was put there
    const float MOST_TURN_SPEED = 0.08f;

    const uint32 nNow = nCame;
    const bool bGoesOn = m_byteState == PLAYER_STATE_DRIVER && next.VehicleID == m_icSync.VehicleID;
    const float fDriven = UpdateLate(m_icSync, next, bGoesOn, nNow - m_dwLastRecvTick, 0.005f);

    const CVector vecTo = GetForward(next.quat), vecFrom = fDriven > 0.0f ? GetForward(m_icSync.quat) : m_vecInCarTurnFrom;
    const float fElapsed = fDriven > 0.0f ? fDriven : (float)(nNow - m_dwInCarTurnTick);
    if (fDriven == 0.0f && fElapsed < LEAST_MS)
        return;
    m_vecInCarTurnFrom = vecTo;
    m_dwInCarTurnTick = nNow;
    m_fInCarTurnSpeed = 0.0f;
    if (fElapsed > MOST_MS || vecFrom.Magnitude2D() < 0.3f || vecTo.Magnitude2D() < 0.3f)
        return;
    const float fAngle = atan2f(vecFrom.x * vecTo.y - vecFrom.y * vecTo.x, vecFrom.x * vecTo.x + vecFrom.y * vecTo.y);
    const float fSpeed = fAngle / (fElapsed * TIMER_STEPS_PER_SECOND / 1000.0f);
    if (fabsf(fSpeed) < MOST_TURN_SPEED)
        m_fInCarTurnSpeed = fSpeed;
}

uint16 CRemotePlayer::GetSyncedKeys()
{
    bool bInVehicle = m_pPlayerPed->IsInVehicle();
    if (m_byteState == PLAYER_STATE_DRIVER && bInVehicle)
        return m_icSync.wKeys;
    if (m_byteState == PLAYER_STATE_PASSENGER && bInVehicle)
        return m_psSync.wKeys;
    return m_byteState == PLAYER_STATE_ONFOOT && !bInVehicle ? m_ofSync.wKeys : 0;
}

// a ped held in place still falls to the height it stands at, without its speed it hung in the air
static CVector GetStandingSpeed(CPlayerPed* pPed, float fHeight)
{
    const float FALL_HEIGHT = 0.05f;
    bool bFalls = !pPed->GetIsStanding() && pPed->GetPosition().z > fHeight + FALL_HEIGHT;
    return CVector(0.0f, 0.0f, bFalls ? CMaths::Min(pPed->GetMoveSpeed().z, 0.0f) : 0.0f);
}

void CRemotePlayer::Process()
{
    ZoneScopedN("CRemotePlayer::Process");
    if (!pNetGame || !m_pPlayerPed || m_byteState == PLAYER_STATE_NONE)
        return;

    m_wPressedKeys |= GetSyncedKeys();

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
        CWorldTickPlace tickPlace(m_pPlayerPed);
        // between packets the ped goes on at its synced speed
        if (m_byteUpdateFromNetwork && !m_pPlayerPed->IsInVehicle())
        {
            m_byteUpdateFromNetwork = 0;
            UpdateOnFootPositionAndSpeed(&m_ofSync.vecPos, &m_ofSync.vecMoveSpeed);
            UpdateOnFootTargetPosition(true);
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
                m_pPlayerPed->SetMoveSpeed((pSurf ? vecSpeed : GetStandingSpeed(m_pPlayerPed, m_ofSync.vecPos.z)) + m_vecOnFootSpeedFromError);
                if (iElapsed >= 3000)
                    m_byteStatus = 2;
            }
            else if (iElapsed >= 1500)
                m_byteStatus = 2;
            UpdateOnFootTargetPosition(false);
            // stale sync: the sticks are released (keys stay), the ped stops in place at the last synced position
            if (iElapsed > SYNC_OVER_MS)
            {
                m_ofSync.lrAnalog = m_ofSync.udAnalog = 0;
                m_pPlayerPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
                if (!CWorldTick::IsLed(m_pPlayerPed))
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
            {
                m_InCarQuaternion = m_icSync.quat;
                m_InCarQuaternion.Normalise();
            }
            ApplyVehicleExtras(pVehicle, fExtra);
            ArmSyncedWeapon(m_icSync.byteCurrentWeapon & 0x3f);
        }
        if (bDriving && !bTrain)
        {
            SDrivenPlace place;
            CWorldTickPlace tickPlace(pVehicle);
            if (GetDrivenPlace(place))
            {
                UpdateInCarPosition(place, bUpdate);
                UpdateVehicleRotation(place);
            }
        }
        // npc drivers stop dead on a zero synced speed, once they're where they stop
        const CVector& vecIcSpeed = m_icSync.vecMoveSpeed;
        if (bDriving && m_bIsNPC && vecIcSpeed.x == 0.0f && vecIcSpeed.y == 0.0f && vecIcSpeed.z == 0.0f && m_vecPositionInaccuracy.Magnitude2D() <= SYNC_LEAST_ERROR)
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
        // just spawned it's a little above the ground, and its first sync can be a second away
        bool bFalls = m_byteState == PLAYER_STATE_SPAWNED && !bInVehicle;
        m_pPlayerPed->SetMoveSpeed(bFalls ? GetStandingSpeed(m_pPlayerPed, m_vecOnFootTargetPos.z) : CVector(0.0f, 0.0f, 0.0f));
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

// to where it walks now: sa-mp goes to where the packet has it, that's as far behind as the packet is old, and only once for
// each. a part of what's left of the way is in its speed, the rest of that is its sync's and what it runs into takes away.
// up and down it's the packet's height, once
void CRemotePlayer::UpdateOnFootTargetPosition(bool bUpdate)
{
    const float SPEED_FROM_ERROR = 0.15f;
    CVector vecTarget, vecSynced;
    if (bUpdate || m_pPlayerPed->IsInVehicle() || CWorldTick::IsLed(m_pPlayerPed) || GetSurfingEntity())
        m_vecOnFootSpeedFromError = CVector(0.0f, 0.0f, 0.0f);
    if (m_pPlayerPed->IsInVehicle() || CWorldTick::IsLed(m_pPlayerPed) || GetSurfingEntity() || !GetWalkedPlace(TickCount(), vecTarget, vecSynced))
        return;
    vecTarget.z = m_vecOnFootTargetPos.z;
    const CVector vecDelta = vecTarget - m_pPlayerPed->GetPosition();
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector& d = m_vecPositionInaccuracy;
    CVector vecSpeed = m_pPlayerPed->GetMoveSpeed();
    if (bUpdate)
    {
        // past 2 (z 1) from what it can have walked since, the matrix position is just set, a teleport would flush the ped's
        // tasks
        const float fMost = 2.0f + (vecTarget - m_vecOnFootTargetPos).Magnitude2D();
        if (d.x > fMost || d.y > fMost || d.z > 1.0f)
        {
            m_pPlayerPed->SetPosition(vecTarget);
            return;
        }
        vecSpeed.z += vecDelta.z * 0.1f;
    }
    CVector vecFromError(0.0f, 0.0f, 0.0f);
    // ours and it push each other: only the packets move it then
    const bool bTouchesOurs = !bUpdate && GetLocalPed() && m_pPlayerPed->GetHasCollidedWith(GetLocalPed());
    if (!bTouchesOurs && (vecDelta.Magnitude2D() > SYNC_LEAST_ERROR || vecSynced.x != 0.0f || vecSynced.y != 0.0f))
        vecFromError = CVector(vecDelta.x, vecDelta.y, 0.0f) * SPEED_FROM_ERROR;
    m_pPlayerPed->SetMoveSpeed(vecSpeed + vecFromError - m_vecOnFootSpeedFromError);
    m_vecOnFootSpeedFromError = vecFromError;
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

// every frame: clamp the turn speed to +-0.02 and turn towards the synced rotation, turned on till now
void CRemotePlayer::UpdateVehicleRotation(const SDrivenPlace& place)
{
    if (!m_pCurrentVehicle)
        return;
    if (!CWorldTick::IsLed(m_pCurrentVehicle))
    {
        CVector vecTurn = m_pCurrentVehicle->GetTurnSpeed();
        vecTurn.x = CLAMP(vecTurn.x, -0.02f, 0.02f);
        vecTurn.y = CLAMP(vecTurn.y, -0.02f, 0.02f);
        vecTurn.z = CLAMP(vecTurn.z, -0.02f, 0.02f);
        m_pCurrentVehicle->SetTurnSpeed(vecTurn.x, vecTurn.y, vecTurn.z);
    }

    CMatrix& veh = m_pCurrentVehicle->GetMatrix();
    CGameQuaternion qCur, qTo, qOut;
    qCur.Set(veh);
    qTo.Set(place.mat);
    qOut.Slerp(qTo, qCur, GetRotationLag());
    qOut.Normalise();
    CMatrix mat;
    qOut.Get(&mat);
    veh.GetRight() = mat.GetRight();
    veh.GetForward() = mat.GetForward();
    *(CVector*)&veh.xz = *(CVector*)&mat.xz;
}

// ours and it push each other: only the packets move it then, as in sa-mp, and it isn't pulled into us between them
bool CRemotePlayer::IsVehicleTouchingOurs()
{
    const uint32 TOUCHES_FOR_MS = 300;
    CPed* pOurs = GetLocalPed();
    if (pOurs && (m_pCurrentVehicle->GetHasCollidedWith(pOurs) || (pOurs->IsInVehicle() && m_pCurrentVehicle->GetHasCollidedWith(pOurs->m_pMyVehicle))))
        m_dwInCarTouchTick = TickCount();
    return m_dwInCarTouchTick && TickCount() - m_dwInCarTouchTick < TOUCHES_FOR_MS;
}

// to where it is now. on each update, as in sa-mp: teleport when it's far, else its speed is that of its sync and a part of
// what's left of the way. between them it's held to that, but not up and down: there it goes with the ground
void CRemotePlayer::UpdateInCarPosition(const SDrivenPlace& place, bool bUpdate)
{
    // what's left of the way takes about 200 ms
    const float SPEED_FROM_ERROR = 0.1f, MOST_SPEED_FROM_ERROR = 0.4f, SPEED_LEFT = 0.5f;
    const float TELEPORT_DISTANCE = 15.0f, SPEED_FROM_ERROR_UPDATE = 0.06f;
    // later its driver has paused, what moves it then moves it till the next update
    const uint32 PAUSED_MS = 1000;
    if (!m_pCurrentVehicle || CWorldTick::IsLed(m_pCurrentVehicle))
        return;
    CVector vecDelta = place.vecPos - m_pCurrentVehicle->GetPosition();
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector& d = m_vecPositionInaccuracy;
    if (!bUpdate && TickCount() - m_dwLastRecvTick > PAUSED_MS)
        return;

    int apr = m_pCurrentVehicle->GetVehicleAppearance();
    const float fMaxZ = ((apr == APR_PLANE || apr == APR_HELI || apr == APR_BOAT) ? 2.0f : 0.5f) + fabsf(place.vecPos.z - m_icSync.vecPos.z);
    // what something holds back gets all of it at once, as in sa-mp: little by little it wouldn't get past
    const bool bHeld = m_pCurrentVehicle->GetHasHitWall() || m_pCurrentVehicle->GetIsStuck();
    const bool bFar = vecDelta.Magnitude2D() > TELEPORT_DISTANCE;
    if (bUpdate && (bFar || d.z > fMaxZ))
    {
        // only up or down when it's only that, the rest of the way it goes
        CVector vecTo = place.vecPos;
        if (!bFar && !bHeld)
            vecTo -= CVector(vecDelta.x, vecDelta.y, 0.0f);
        m_pCurrentVehicle->SetPosition(vecTo);
        m_pCurrentVehicle->SetMoveSpeed(place.vecSpeed);
        return;
    }
    CVector vecSpeed = m_pCurrentVehicle->GetMoveSpeed();
    if (!IsVehicleTouchingOurs())
    {
        const float fError = vecDelta.Magnitude2D();
        CVector vecWanted = place.vecSpeed;
        if (fError > SYNC_LEAST_ERROR)
            vecWanted += vecDelta * CMaths::Min(SPEED_FROM_ERROR, MOST_SPEED_FROM_ERROR / fError);
        const float fLeft = bUpdate && bHeld ? 0.0f : powf(SPEED_LEFT, CTimer::GetTimeStep());
        vecSpeed.x = vecWanted.x + (vecSpeed.x - vecWanted.x) * fLeft;
        vecSpeed.y = vecWanted.y + (vecSpeed.y - vecWanted.y) * fLeft;
    }
    else if (bUpdate)
    {
        vecSpeed.x = place.vecSpeed.x + vecDelta.x * SPEED_FROM_ERROR_UPDATE;
        vecSpeed.y = place.vecSpeed.y + vecDelta.y * SPEED_FROM_ERROR_UPDATE;
    }
    if (bUpdate)
        vecSpeed.z = place.vecSpeed.z + (d.z > SYNC_LEAST_ERROR ? vecDelta.z * SPEED_FROM_ERROR_UPDATE : 0.0f);
    m_pCurrentVehicle->SetMoveSpeed(vecSpeed);
}

void CRemotePlayer::UpdateTrainDriverMatrixAndSpeed(CVector* vecPos, CVector* vecMoveSpeed, float fSpeed)
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecCur = m_pCurrentVehicle->GetPosition();
    bool bMoved = fabsf(vecPos->x - vecCur.x) > 10.0f || fabsf(vecPos->y - vecCur.y) > 10.0f;
    if (bMoved)
        CTrain::SetNewTrainPosition((CTrain*)m_pCurrentVehicle, *vecPos);            // sa-mp: moved along its track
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
    // entering/exiting keep cuffed and carry, a crouch hides the cuffs of the one who's sending
    bool bKeep = byteSpecialAction == SPECIAL_ACTION_ENTER_VEHICLE || byteSpecialAction == SPECIAL_ACTION_EXIT_VEHICLE;
    if (byteSpecialAction == SPECIAL_ACTION_CUFFED)
        pPed->SetCuffed(true);
    else if (!bKeep && byteSpecialAction != SPECIAL_ACTION_DUCK)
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
    if (m_byteState != PLAYER_STATE_ONFOOT || !wID || wID == 0xffff || wID >= MAX_VEHICLES + MAX_OBJECTS)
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
    {
        // it doesn't run out of what it was given here
        if (eType != WEAPONTYPE_UNARMED && m_pPlayerPed->GetWeapon()->m_nAmmoTotal < REMOTE_AMMO_MIN)
            m_pPlayerPed->GetWeapon()->m_nAmmoTotal = REMOTE_AMMO;
        return;
    }
    m_pPlayerPed->SetCurrentWeapon(eType);
    if ((uint8)m_pPlayerPed->GetWeapon()->m_eWeaponType == byteWeapon)
        return;
    // sa-mp gives the weapon with 9999 ammo then arms it
    if (eType != WEAPONTYPE_UNARMED)
    {
        CWeaponInfo* pInfo = CWeaponInfo::GetWeaponInfo(eType, 1);
        if (pInfo && pInfo->GetModelId() > 0 && !CStreaming::HasModelLoaded(pInfo->GetModelId()))
        {
            // a later packet arms it, sa-mp stood still while it was read
            CStreaming::RequestModel(pInfo->GetModelId(), STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            if (CStreaming::IsModelComing(pInfo->GetModelId()))
                return;
        }
        m_pPlayerPed->GiveWeapon(eType, REMOTE_AMMO, false);
    }
    m_pPlayerPed->SetCurrentWeapon(eType);
}

void CRemotePlayer::StoreOnFootFullSyncData(const ONFOOT_SYNC_DATA* pData, uint32 dwTime, uint32 nCame)
{
    m_pCurrentVehicle = nullptr;
    // drop packets older than the last one applied
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    UpdateLate(m_ofSync, *pData, m_byteState == PLAYER_STATE_ONFOOT && !GetSurfingEntity(), nCame - m_dwLastRecvTick, 0.015f);
    memcpy(&m_ofSync, pData, sizeof(ONFOOT_SYNC_DATA));
    if ((int)m_ofSync.iCurrentAnimationID < 0)
        m_ofSync.iCurrentAnimationID = 0;
    m_byteSpecialAction = pData->byteSpecialAction;
    m_fReportedHealth = pData->byteHealth;
    m_fReportedArmour = pData->byteArmour;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = nCame;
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

void CRemotePlayer::StoreInCarFullSyncData(const INCAR_SYNC_DATA* pData, uint32 dwTime, uint32 nCame)
{
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    UpdateInCarClock(*pData, nCame);
    memcpy(&m_icSync, pData, sizeof(INCAR_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = nCame;
    SetState(PLAYER_STATE_DRIVER);
}

void CRemotePlayer::StorePassengerFullSyncData(const PASSENGER_SYNC_DATA* pData, uint32 nCame)
{
    memcpy(&m_psSync, pData, sizeof(PASSENGER_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_bPassengerDriveByMode = pData->GetDriveBy();
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = nCame;
    SetState(PLAYER_STATE_PASSENGER);
}

void CRemotePlayer::StoreAimSyncData(const AIM_SYNC_DATA* pData)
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

void CRemotePlayer::StoreTrailerSyncData(const TRAILER_SYNC_DATA* pData)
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

void CRemotePlayer::StoreUnoccupiedSyncData(const UNOCCUPIED_SYNC_DATA* pData)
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

// the shot is fired here toward what it hit there (Weapons/PedShots.cpp)
void CRemotePlayer::StoreBulletSyncData(const BULLET_SYNC_DATA* pData)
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
    m_nKeysFrame = ~0u;
    m_fSprint = 1.0f;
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
    if (!m_pPlayerPed || !GetLocalPed())
        return 10000.0f;
    return (m_pPlayerPed->GetPosition() - pNetGame->GetPlayerPool()->GetLocalPlayer()->GetViewPosition()).Magnitude();
}

// sa-mp CPed::SetKeys: synced key word to an engine controller state
static void BuildControllerState(CControllerState& out, uint16 lr, uint16 ud, uint16 keys, bool bInVehicle, bool bJetpack)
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
}

void CRemotePlayer::UpdatePedControl()
{
    if (!m_pPlayerPed)
        return;
    CRemotePlayerPed* pPed = (CRemotePlayerPed*)m_pPlayerPed;
    // a task may have disabled its controls, a remote player's never are
    pPed->m_Pad.DisablePlayerControls = 0;
    UpdatePedKeys(pPed);
    UpdatePedAim(pPed);
}

void CRemotePlayer::UpdatePedKeys(CRemotePlayerPed* pPed)
{
    // the ped and its vehicle have the same keys in one frame. a shot between the ped's turns doesn't take a press from
    // the next one
    if (m_nKeysFrame == CTimer::m_FrameCounter || pPed->m_tick.bWaits)
        return;

    // sa-mp: no keys while the state doesn't match the ped (spawned, wasted, on foot still in a vehicle)
    uint16 lr = 0, ud = 0, keys = 0;
    bool bInVehicle = pPed->IsInVehicle();
    if (m_byteState == PLAYER_STATE_DRIVER && bInVehicle)
        lr = m_icSync.lrAnalog, ud = m_icSync.udAnalog, keys = m_icSync.wKeys;
    else if (m_byteState == PLAYER_STATE_PASSENGER && bInVehicle)
        lr = m_psSync.lrAnalog, ud = m_psSync.udAnalog, keys = m_psSync.wKeys;
    else if (m_byteState == PLAYER_STATE_ONFOOT && !bInVehicle)
        lr = m_ofSync.lrAnalog, ud = m_ofSync.udAnalog, keys = m_ofSync.wKeys;

    // pressed and released since the last turn, the right stick's bits aren't keys
    if (pPed->m_tick.nFramesWaited)
        keys |= m_wPressedKeys & ~m_wLastKeys & 0x7ff;
    m_wLastKeys = keys;
    m_wPressedKeys = 0;
    pPed->m_Pad.OldState = pPed->m_Pad.NewState;
    BuildControllerState(pPed->m_Pad.NewState, lr, ud, keys, bInVehicle, m_bJetpack);
    m_nKeysFrame = CTimer::m_FrameCounter;
    UpdatePedTired(pPed, !bInVehicle && (keys & 0x8) != 0);
}

// metres a time step an animation moves its ped by, 0 if it doesn't
static float GetAnimMoveSpeed(AssocGroupId group, AnimationId anim)
{
    CAnimBlendStaticAssociation* pAssociation = CAnimManager::GetAnimAssociation(group, anim);
    CAnimBlendHierarchy* pAnim = pAssociation ? pAssociation->GetAnimHierarchy() : NULL;
    if (!pAnim || !pAnim->GetAnimSequences() || pAnim->GetTotalTime() <= 0.0f)
        return 0.0f;

    CAnimBlendSequence* pRoot = pAnim->GetAnimSequence(0);
    const int32 nLast = pRoot->GetNumKeyFrames() - 1;
    if (nLast < 1 || !pRoot->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return 0.0f;

    CVector vecFirst, vecLast;
    if (pAnim->IsUncompressed())
    {
        vecFirst = pRoot->GetKeyFrame(0).m_vecTranslation;
        vecLast = pRoot->GetKeyFrame(nLast).m_vecTranslation;
    }
    else
    {
        DecompressAnimTranslationVector(vecFirst, pRoot->GetCompressedKeyFrame(0).m_vecTranslation);
        DecompressAnimTranslationVector(vecLast, pRoot->GetCompressedKeyFrame(nLast).m_vecTranslation);
    }
    return (vecLast - vecFirst).Magnitude2D() / (pAnim->GetTotalTime() * 50.0f);
}

// a tired player still holds sprint but only runs: its synced speed is nearer to the run of its own animations than to
// their sprint then. sa-mp tires it here too, as if it had started to run when it was streamed in
void CRemotePlayer::UpdatePedTired(CRemotePlayerPed* pPed, bool bSprint)
{
    // where its speed is between the run's, 0, and the sprint's, 1
    const float TIRED_SPRINT = 0.3f;
    const float RESTED_SPRINT = 0.7f;
    // slower than this much of the run it's stopped by something, that doesn't tell
    const float MIN_RUN = 0.75f;
    // a group whose sprint is hardly faster than its run (heavy weapons') has none
    const float MIN_SPRINT = 1.05f;
    // of the difference that's left after a time step, the speeds go up and down with the steps
    const float SPRINT_LEFT = 0.96f;
    if (!bSprint || pPed->GetPedIntelligence()->GetTaskSwim())
    {
        m_fSprint = 1.0f;
        pPed->m_bTired = false;
        return;
    }
    if (pPed->GetMoveState() != (pPed->m_bTired ? PEDMOVE_RUN : PEDMOVE_SPRINT) || !pPed->GetIsStanding() || pPed->m_pGroundPhysical)
        return;

    const float fRun = GetAnimMoveSpeed(pPed->m_motionAnimGroup, ANIM_STD_RUN);
    const float fSprint = GetAnimMoveSpeed(pPed->m_motionAnimGroup, ANIM_STD_RUNFAST);
    const float fSpeed = m_ofSync.vecMoveSpeed.Magnitude2D();
    // it's still speeding up here, so it may be there
    const bool bSpeedingUp = !pPed->m_bTired && pPed->m_vecCurrentVelocity.Magnitude() < (fRun + fSprint) * 0.5f;
    if (fSprint < fRun * MIN_SPRINT || fSpeed < fRun * MIN_RUN || bSpeedingUp)
        return;

    const float fNow = CMaths::Clamp((fSpeed - fRun) / (fSprint - fRun), 0.0f, 1.0f);
    m_fSprint += (fNow - m_fSprint) * (1.0f - CMaths::Pow(SPRINT_LEFT, CTimer::GetTimeStep()));
    pPed->m_bTired = m_fSprint < (pPed->m_bTired ? RESTED_SPRINT : TIRED_SPRINT);
}

// sa-mp put it in TheCamera.Cams[0]
void CRemotePlayer::UpdatePedAim(CRemotePlayerPed* pPed)
{
    SPlayerAim& aim = pPed->m_aim;
    aim.vecSource = m_aimSync.vecAimPos;
    aim.vecFront = m_aimSync.vecAimf1;
    CVector vecRight = CrossProduct(aim.vecFront, CVector(0.0f, 0.0f, 1.0f));
    vecRight.Normalise();
    aim.vecUp = CrossProduct(vecRight, aim.vecFront);
    aim.fOrientation = CMaths::ATan2(aim.vecFront.x, aim.vecFront.y);
    aim.nMode = m_aimSync.byteCamMode;
    aim.nWeaponMode = m_aimSync.byteCamMode == CCam::MODE_FOLLOWPED ? CCam::MODE_NONE : m_aimSync.byteCamMode;
    aim.fFOV = m_aimSync.GetCamExtZoom() * (1.0f / 63.0f) * 35.0f + 35.0f;
    aim.fAspectRatio = m_aimSync.aspect_ratio * (1.0f / 255.0f) + 1.0f;
}

CRemotePlayer* CRemotePlayer::FindFromPed(CPed* pPed)
{
    if (!pNetGame || !pNetGame->GetPlayerPool() || !pPed)
        return nullptr;
    return pNetGame->GetPlayerPool()->FindRemotePlayerFromPed(pPed);
}
