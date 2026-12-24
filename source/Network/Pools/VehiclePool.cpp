#include "VehiclePool.h"

#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Radar.h"
#include "../../GUI/Gui.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/PlayerSlots.h"
#include "../../Renderer/CustomCarPlateMgr.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Heli.h"
#include "../../Vehicles/Planes.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Pools.h"
#include "../../World/World.h"
#include "../LocalPlayer.h"
#include "../NetGame.h"
#include "../RemotePlayer.h"
#include "PlayerPool.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <string.h>

#define VEHICLE_RESPAWN_DELAY 15000
#define VEHICLE_MARKER_RANGE 200.0f
#define UNOCCUPIED_SYNC_RATE 100

CNetVehiclePool::CNetVehiclePool()
{
    m_pLastTrain = nullptr;
}

CNetVehiclePool::~CNetVehiclePool()
{
    for (uint16 i = 0; i < MAX_VEHICLES; i++)
        Delete(i);
}

static float DistToLocalPed(CVehicle* pVehicle)
{
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return 99999.0f;
    return (pVehicle->GetPosition() - pPed->GetPosition()).Magnitude();
}

void CNetVehiclePool::SetTires(uint16 VehicleID, uint8 byteTires)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (nv && nv->pVehicle)
        nv->pVehicle->ApplyTireStatus(byteTires);
}

bool CNetVehiclePool::Create(NEW_VEHICLE* pNew)
{
    uint16 id = pNew->VehicleId;
    int iModel = pNew->iVehicleType;
    CVehicle* pVehicle = nullptr;

    // sa-mp: the tram (449) is a train too, and a failed carriage clears the cursor
    if (IsTrainPartModel(iModel))
    {
        pVehicle = CVehicle::CreateScriptTrain(iModel, pNew->vecPos, pNew->fRotation, m_pLastTrain);
        m_pLastTrain = pVehicle;
    }
    else
        pVehicle = CVehicle::CreateScriptVehicle(iModel, pNew->vecPos, pNew->fRotation);

    if (!pVehicle)
        return false;

    NetVehicle* nv = TakeSlot(id);
    nv->pVehicle = pVehicle;
    pVehicle->m_wNetPoolID = id;
    nv->wTrailerID = 0xFFFF;
    nv->wUnoccupiedSyncer = INVALID_PLAYER_ID;
    nv->iObjectiveMarker = -1;
    nv->iMarker = -1;
    nv->iEngineState = -1;
    nv->iLightsState = -1;
    nv->bSiren = pNew->byteAddSiren != 0;
    nv->vecSpawnPos = pNew->vecPos;

    if (pNew->aColor1 != -1 || pNew->aColor2 != -1)
    {
        if (pNew->aColor1 != -1)
            pVehicle->m_colour1 = (uint8)pNew->aColor1;
        if (pNew->aColor2 != -1)
            pVehicle->m_colour2 = (uint8)pNew->aColor2;
    }
    nv->byteColor1 = pVehicle->m_colour1;
    nv->byteColor2 = pVehicle->m_colour2;

    pVehicle->m_nHealth = pNew->fHealth;
    pVehicle->SetAreaCode(pNew->byteInterior);
    nv->iInterior = pNew->byteInterior;

    pVehicle->ApplyDamageStatus(pNew->dwPanelDamageStatus, pNew->dwDoorDamageStatus, pNew->byteLightDamageStatus, pNew->byteTireDamageStatus);
    // mods, paintjob and tuning colours ride on the create, so queued vehicles get them too
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        for (int i = 0; i < 14; i++)
            if (pNew->byteModSlots[i] && LoadVehicleUpgrade(pNew->byteModSlots[i] + 999))
                pVehicle->AddVehicleUpgrade(pNew->byteModSlots[i] + 999);
        if (pNew->bytePaintjob)
            pVehicle->SetRemap(pNew->bytePaintjob - 1);
    }
    if (pNew->cColor1 != -1)
        pVehicle->m_colour1 = (uint8)pNew->cColor1;
    if (pNew->cColor2 != -1)
        pVehicle->m_colour2 = (uint8)pNew->cColor2;
    nv->byteColor1 = pVehicle->m_colour1;
    nv->byteColor2 = pVehicle->m_colour2;
    return true;
}

bool CNetVehiclePool::New(NEW_VEHICLE* pNewVehicle)
{
    uint16 id = pNewVehicle->VehicleId;
    if (id >= MAX_VEHICLES)
        return false;

    if (GetSlotState(id))
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Warning: vehicle %u was not deleted", id);
        Delete(id);
    }

    int iModel = pNewVehicle->iVehicleType;
    if (!IsValidVehicleModel(iModel))
        return false;
    // sa-mp's CVehicle ctor waits until the model is in. fix: for good when its file is missing or broken
    if (!IsTrainPartModel(iModel))
    {
        bool bLoaded = false;
        for (int i = 0; i < 16 && !bLoaded; i++) // one try can stop before it, the request list is long
            bLoaded = LoadModel(iModel);
        if (!bLoaded)
            return false;
    }
    return Create(pNewVehicle);
}

bool CNetVehiclePool::Delete(uint16 VehicleID)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv)
        return false;

    CVehicle* pVehicle = nv->pVehicle;

    if (nv->iMarker != -1)
        CRadar::ClearBlip(nv->iMarker);
    if (nv->iObjectiveMarker != -1)
        CRadar::ClearBlip(nv->iObjectiveMarker);

    if (pVehicle)
    {
        if (pVehicle == m_pLastTrain)
            m_pLastTrain = nullptr;
        CVehicle::DestroyScriptVehicle(pVehicle);
    }

    FreeSlot(VehicleID);
    return true;
}

uint16 CNetVehiclePool::FindIDFromGtaPtr(CEntity* pGtaVehicle)
{
    // optimisation: the id the pool gave the vehicle, not a search of the pool
    if (!pGtaVehicle || !pGtaVehicle->GetIsTypeVehicle())
        return 0xFFFF;
    uint16 id = ((CVehicle*)pGtaVehicle)->m_wNetPoolID;
    return GetAt(id) == pGtaVehicle ? id : 0xFFFF;
}

uint16 CNetVehiclePool::FindNearestToLocalPlayerPed()
{
    float fNearest = 10000.0f;
    uint16 wNearest = 0xFFFF;
    for (int i = 0; i <= GetLastId(); i++)
    {
        CVehicle* pVehicle = GetAt((uint16)i);
        if (!pVehicle)
            continue;
        float d = DistToLocalPed(pVehicle);
        if (d < fNearest)
        {
            fNearest = d;
            wNearest = (uint16)i;
        }
    }
    return wNearest;
}

void CNetVehiclePool::SendDestroyNotification(uint16 VehicleID)
{
    CLocalPlayer* pLocal = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer() : nullptr;
    if (!pLocal || pLocal->m_wLastVehicleID != VehicleID)
        return;
    RakNet::BitStream bs;
    bs.Write(VehicleID);
    pNetGame->GetRakClient()->RPC(&RPC_VehicleDestroyed, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
    pLocal->m_wLastVehicleID = 0xFFFF;
}

void CNetVehiclePool::AssignSpecialParams(uint16 VehicleID, uint8 byteObjective, uint8 byteDoorsLocked)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    nv->byteObjective = byteObjective;
    nv->bLocked = byteDoorsLocked != 0;
    nv->pVehicle->SetDoorsLocked(byteDoorsLocked != 0);
}

void CNetVehiclePool::LinkToInterior(uint16 VehicleID, int iInterior)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    nv->iInterior = iInterior;
    nv->pVehicle->SetAreaCode((uint8)iInterior);
}

void CNetVehiclePool::SetNumberPlate(uint16 VehicleID, const char* szPlate)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv)
        return;
    strncpy(nv->szNumberPlate, szPlate, sizeof(nv->szNumberPlate) - 1);
    nv->szNumberPlate[sizeof(nv->szNumberPlate) - 1] = 0;
    CVehicle* pVehicle = nv->pVehicle;
    if (!pVehicle)
        return;
    pVehicle->SetNumberPlateText(nv->szNumberPlate);
}

void CNetVehiclePool::SetParamsEx(uint16 VehicleID, const uint8 params[16])
{
    uint8 engine = params[0], lights = params[1], alarm = params[2], doors = params[3];
    uint8 objective = params[6];
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    CVehicle* pVehicle = nv->pVehicle;
    // as sa-mp, only 0 / 1 set a param, anything else keeps the previous value
    if (engine <= 1)
        nv->iEngineState = engine;
    if (lights <= 1)
        nv->iLightsState = lights;
    pVehicle->SetAlarmParams(alarm, params[7]);
    if (doors <= 1)
        AssignSpecialParams(VehicleID, objective <= 1 ? objective : nv->byteObjective, doors);
    else if (objective <= 1)
        nv->byteObjective = objective;
    pVehicle->SetDoorParams(params);
}

void CNetVehiclePool::UpdateDamage(uint16 VehicleID, uint32 dwPanels, uint32 dwDoors, uint8 byteLights, uint8 byteTires)
{
    NetVehicle* nv = GetSlot(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    nv->pVehicle->ApplyDamageStatus(dwPanels, dwDoors, byteLights, byteTires);
}

void CNetVehiclePool::ProcessMarkers(uint16 VehicleID)
{
    NetVehicle* nv = GetSlot(VehicleID);
    CVehicle* pVehicle = nv->pVehicle;
    int iPoolIndex = CPools::GetVehiclePool().GetIndex(pVehicle);

    if (nv->byteObjective)
    {
        if (nv->iMarker != -1)
        {
            CRadar::ClearBlip(nv->iMarker);
            nv->iMarker = -1;
        }
        if (nv->iObjectiveMarker == -1)
        {
            // as ADD_BLIP_FOR_CAR_OLD (SetEntityBlip ignores the colour), then sa-mp's colour 1006 (yellow, see the
            // radar colour hook)
            nv->iObjectiveMarker = CRadar::SetEntityBlip(BLIPTYPE_CAR, iPoolIndex, 1, BLIPDISPLAY_BOTH, "");
            CRadar::ChangeBlipColour(nv->iObjectiveMarker, 1006);
            CRadar::ChangeBlipDisplay(nv->iObjectiveMarker, BLIPDISPLAY_BOTH);
        }
        return;
    }

    if (nv->iObjectiveMarker != -1)
    {
        CRadar::ClearBlip(nv->iObjectiveMarker);
        nv->iObjectiveMarker = -1;
    }

    bool bOccupied = pVehicle->IsOccupied();
    bool bShow = !bOccupied && DistToLocalPed(pVehicle) < VEHICLE_MARKER_RANGE;
    if (bShow && nv->iMarker == -1)
    {
        // sa-mp's colour 1004: faint grey-blue, alpha 0x40
        nv->iMarker = CRadar::SetEntityBlip(BLIPTYPE_CAR, iPoolIndex, 1, BLIPDISPLAY_BLIPONLY, "");
        CRadar::ChangeBlipColour(nv->iMarker, 1004);
    }
    else if (!bShow && nv->iMarker != -1)
    {
        CRadar::ClearBlip(nv->iMarker);
        nv->iMarker = -1;
    }
}

void CNetVehiclePool::Process()
{
    ZoneScopedN("CNetVehiclePool::Process");
    CPlayerPed* pLocalPed = GetLocalPed();
    CLocalPlayer* pLocal = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer() : nullptr;
    bool bManual = pNetGame && pNetGame->GetSettings()->bManualVehicleEngineAndLight;
    uint32 dwNow = TickCount();
    int iUnoccupiedSent = 0;

    for (int i = 0; i <= GetLastId(); i++)
    {
        NetVehicle* nv = GetSlot(i);
        if (!nv)
            continue;
        CVehicle* pVehicle = nv->pVehicle;

        if (nv->bWasted)
        {
            if (dwNow - nv->dwWastedTick > VEHICLE_RESPAWN_DELAY)
                Delete((uint16)i);
            continue;
        }
        if (!pVehicle)
            continue;

        // remote driven vehicles only take damage from their driver's sync
        bool bInvulnerable = pVehicle->pDriver != (CPed*)pLocalPed;
        pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bIgnoresExplosions = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = bInvulnerable;
        // 053f SET_CAN_BURST_CAR_TYRES
        pVehicle->m_nVehicleFlags.bTyresDontBurst = bInvulnerable;

        if (pVehicle->m_nHealth <= 0.0f)
        {
            SendDestroyNotification((uint16)i);
            nv->bWasted = true;
            nv->dwWastedTick = dwNow;
            continue;
        }

        // sa-mp: 02bf IS_CAR_IN_WATER, the rest of its processing is skipped
        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT && pVehicle->m_nPhysicalFlags.bIsInWater && DistToLocalPed(pVehicle) < VEHICLE_MARKER_RANGE)
        {
            SendDestroyNotification((uint16)i);
            continue;
        }

        // unoccupied sync, at most 3 vehicles a frame, each every 100ms
        bool bTowedTrailer = IsTrailerVehicleModel(pVehicle->GetModelIndex()) && pVehicle->m_pTowingVehicle;
        // a driven one only clears its unoccupied flags, one without a driver is synced by its passenger too
        if (pLocal && !bTowedTrailer && iUnoccupiedSent < 3 && dwNow - nv->dwLastUnoccupiedSync > UNOCCUPIED_SYNC_RATE && pLocal->ProcessUnoccupiedSync((uint16)i, pVehicle))
        {
            nv->dwLastUnoccupiedSync = TickCount();
            iUnoccupiedSent++;
        }

        // engine and lights
        bool bEngine, bLights;
        if (bManual)
        {
            bEngine = nv->iEngineState > 0;
            bLights = nv->iLightsState > 0;
        }
        else
        {
            bEngine = nv->iEngineState == -1 ? pVehicle->pDriver != nullptr : nv->iEngineState == 1;
            bLights = nv->iLightsState != 0;
        }
        pVehicle->m_nVehicleFlags.bEngineOn = bEngine;
        nv->bEngineOn = bEngine;
        if (!bLights)
        {
            pVehicle->OverrideLights = FORCE_CAR_LIGHTS_OFF;
            pVehicle->m_nVehicleFlags.bLightsOn = false;
        }
        else
        {
            pVehicle->OverrideLights = nv->iLightsState == 1 ? FORCE_CAR_LIGHTS_ON : NO_CAR_LIGHT_OVERRIDE;
        }
        nv->bLightsOn = bLights;

        // colours
        if (nv->bColorChanged && !nv->bInModShop && (pVehicle->m_colour1 != nv->byteColor1 || pVehicle->m_colour2 != nv->byteColor2))
        {
            pVehicle->m_colour1 = nv->byteColor1;
            pVehicle->m_colour2 = nv->byteColor2;
            nv->bColorChanged = false;
        }

        ProcessMarkers((uint16)i);
    }
}

// as sa-mp's siren override: a vehicle added with a siren gets one whatever its model
bool CNetVehiclePool::VehicleHasSiren(const CVehicle* pVehicle)
{
    if (!pNetGame || !pNetGame->GetVehiclePool())
        return false;
    uint16 wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr((CEntity*)pVehicle);
    if (wID == INVALID_VEHICLE_ID)
        return false;
    NetVehicle* pNet = pNetGame->GetVehiclePool()->GetSlot(wID);
    return pNet && pNet->bSiren;
}

static bool s_bDetachingTowed;

void CNetVehiclePool::DetachTowed(CVehicle* pTowed)
{
    s_bDetachingTowed = true;
    pTowed->BreakTowLink();
    s_bDetachingTowed = false;
}

// sa-mp: a towed car keeps its link while the tow truck is a server vehicle with a remote driver
bool CNetVehiclePool::BlockBreakTowLink(CVehicle* pTowed)
{
    if (!pNetGame || !pNetGame->GetVehiclePool() || s_bDetachingTowed || !(pTowed->m_nHealth > 0.0f))
        return false;
    CNetVehiclePool* pPool = pNetGame->GetVehiclePool();
    uint16 wID = pPool->FindIDFromGtaPtr((CEntity*)pTowed->m_pTowingVehicle);
    if (wID == INVALID_VEHICLE_ID)
        return false;
    CVehicle* pTractor = pPool->GetAt(wID);
    return pTractor && pTractor->pDriver != (CPed*)GetLocalPed();
}

// as sa-mp's collision filters: with /DisableVehicleCollisions two vehicles that both have a driver pass through each other
bool CNetVehiclePool::BlockVehicleCollision(CEntity* pThis, CEntity* pOther)
{
    if (!pNetGame || !pNetGame->m_bDisableVehicleCollisions || !pThis || !pOther)
        return false;
    if (!pThis->GetIsTypeVehicle() || !pOther->GetIsTypeVehicle())
        return false;
    if (pOther->m_nModelIndex < 400 || pOther->m_nModelIndex > 611)
        return false;
    return ((CVehicle*)pThis)->pDriver && ((CVehicle*)pOther)->pDriver;
}

// as sa-mp's vehicle damage filter: only the vehicle the local player drives, only from a teammate
bool CNetVehiclePool::BlockVehicleDamage(CVehicle* pVehicle, CEntity* pInflictor)
{
    if (!pNetGame || !pInflictor || !pNetGame->GetSettings()->bVehicleFriendlyFire)
        return false;
    CPlayerPed* pLocalPed = GetLocalPed();
    if (!pLocalPed || pVehicle->pDriver != (CPed*)pLocalPed)
        return false;
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool)
        return false;
    CPed* pAttacker = nullptr;
    if (pInflictor->GetIsTypePed())
        pAttacker = (CPed*)pInflictor;
    else if (pInflictor->GetIsTypeVehicle())
        pAttacker = ((CVehicle*)pInflictor)->pDriver;
    if (!pAttacker)
        return false;
    uint16 wAttacker = pPlayerPool->FindRemotePlayerIDFromPed(pAttacker);
    CRemotePlayer* pRemote = wAttacker != INVALID_PLAYER_ID ? pPlayerPool->GetAt(wAttacker) : nullptr;
    uint8 byteTeam = pPlayerPool->GetLocalPlayer()->GetTeam();
    return pRemote && byteTeam != 0xFF && pRemote->GetTeam() == byteTeam;
}
