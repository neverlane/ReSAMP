#include "NetRPC.h"

#include "../Core/Charset.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../GUI/Gui.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PlayerSlots.h"
#include "../Scripts/Native/CarMod.h"
#include "../Scripts/Native/World.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/PedShots.h"
#include "../World/EntryExits.h"
#include "../World/Game.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Streaming/StreamingUtil.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "Checkpoints.h"
#include "LocalPlayer.h"
#include "NetGame.h"
#include "Pools/ActorPool.h"
#include "Pools/LabelPool.h"
#include "Pools/PickupPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"
#include "RemotePlayer.h"

#include <BitStream.h>
#include <GetTime.h>
#include <RakClientInterface.h>
#include <StringCompressor.h>

#include <assert.h>
#include <string.h>

// the server's statistics, read raw
static RakNetStatisticsStruct s_srvNetStats;
static uint32 s_srvNetStatsSerial;
static uint32 s_srvNetStatsTick;
static_assert(sizeof(RakNetStatisticsStruct) == 0x128, "SrvNetStats is read raw");

const RakNetStatisticsStruct& NetGetServerStats(uint32* serial, uint32* tick)
{
    *serial = s_srvNetStatsSerial;
    *tick = s_srvNetStatsTick;
    return s_srvNetStats;
}

// as sa-mp's CGame::SetWorldWeather: a running clock only gets the forced type and blends to it
static void SetWorldWeather(uint8 byteWeather)
{
    if (CHud::m_ClockState)
        CWeather::ForceWeather(byteWeather);
    else
        CWeather::ForceWeatherNow(byteWeather);
}

static void ScrInitGame(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    NETGAME_SETTINGS* s = pNetGame->GetSettings();
    uint16 wPlayerID;
    bool bStunt, bLanMode;
    int iLagCompMode = 0;
    // sent, but the client has no use for these
    bool bAllowWeapons, bLimitGlobalChatRadius, bNameTagLOS, bInstagib;
    float fGlobalChatRadius;
    int iDeathDropMoney;
    uint8 byteLength;
    uint8 byteModels[212];
    char szHostName[257], szHostNameUtf8[256 * UTF8_MAX_CHAR + 1];
    float fNameTagDrawDistance = s->fNameTagDrawDistance, fGravity = s->fGravity;

    bs.Read(pNetGame->m_bZoneNames);
    bs.Read(s->bUseCJWalk);
    bs.Read(bAllowWeapons);
    bs.Read(bLimitGlobalChatRadius);
    bs.Read(fGlobalChatRadius);
    bs.Read(bStunt);
    bs.Read(fNameTagDrawDistance);
    bs.Read(s->bDisableEnterExits);
    bs.Read(bNameTagLOS);
    bs.Read(s->bManualVehicleEngineAndLight);
    bs.Read(pNetGame->m_iSpawnsAvailable);
    bs.Read(wPlayerID);
    bs.Read(s->bShowNameTags);
    bs.Read(s->iShowPlayerMarkers);
    bs.Read(s->byteWorldTime_Hour);
    bs.Read(s->byteWeather);
    bs.Read(fGravity);
    bs.Read(bLanMode);
    bs.Read(iDeathDropMoney);
    bs.Read(bInstagib);
    bs.Read(iNetModeNormalOnfootSendRate);
    bs.Read(iNetModeNormalIncarSendRate);
    bs.Read(iNetModeFiringSendRate);
    bs.Read(iNetModeSendMultiplier);
    bs.Read(iLagCompMode);
    s->iLagCompensation = iLagCompMode;
    // sa-mp's DisableAutoAiming has nothing to patch: this build has no lock-on target search
    SetShotCompMode(iLagCompMode);

    bs.Read(byteLength);
    memset(szHostName, 0, sizeof(szHostName));
    if (byteLength)
        bs.Read(szHostName, byteLength);
    szHostName[byteLength] = 0;
    // the client's text is utf-8, the server's in its charset
    ServerToUtf8(szHostName, szHostNameUtf8, sizeof(szHostNameUtf8));
    pNetGame->SetHostName(szHostNameUtf8);

    bs.Read((char*)byteModels, 212);
    SetRequiredVehicleModels(byteModels);
    // checked by CNetVehiclePool::BlockVehicleDamage
    bs.Read(s->bVehicleFriendlyFire);

    // a nan or inf one keeps what it was, the rest of the game init can't be dropped
    if (IsFinite(fNameTagDrawDistance))
        s->fNameTagDrawDistance = fNameTagDrawDistance;
    if (IsFinite(fGravity))
        s->fGravity = fGravity;
    // sa-mp's InitializeGameLogic resets the world bounds
    s->fWorldBoundaries[0] = 20000.0f;
    s->fWorldBoundaries[1] = -20000.0f;
    s->fWorldBoundaries[2] = 20000.0f;
    s->fWorldBoundaries[3] = -20000.0f;

    pPlayerPool->SetLocalPlayerID(wPlayerID);
    CScriptWorld::SetStuntBonusEnabled(bStunt);
    PHYSICAL_GRAVITY = s->fGravity;
    if (bLanMode)
        pNetGame->SetLanMode(true);
    if (s->bDisableEnterExits)
        CEntryExitManager::DisableAllEntryExits(true);
    SetWorldWeather(s->byteWeather);

    // samp's %.64s, in characters
    char szShortHostName[64 * UTF8_MAX_CHAR + 1];
    Utf8Copy(szShortHostName, sizeof(szShortHostName), pNetGame->GetHostName(), 64);
    pChatWindow->AddDebugMessage("Connected to {B9C9BF}%s", szShortHostName);
    pNetGame->SetGameState(GAMESTATE_CONNECTED);
    pPlayerPool->GetLocalPlayer()->HandleClassSelection();
}

static void ScrGamemodeRestart(RPCParameters* p)
{
    pNetGame->ShutdownForGameModeRestart();
}

static void ScrWorldPlayerAdd(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    uint16 wPlayerID;
    uint8 byteTeam = 0, byteFightingStyle = 4;
    int iSkin = 0;
    CVector vecPos;
    float fRotation = 0.0f;
    uint32 dwColor = 0;
    uint16 wSkills[11];

    bs.Read(wPlayerID);
    bs.Read(byteTeam);
    bs.Read(iSkin);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fRotation);
    bs.Read(dwColor);
    bs.Read(byteFightingStyle);
    bs.Read((char*)wSkills, 22);
    if (!IsFinite(vecPos, fRotation))
        return;

    if (!pPlayerPool || !pPlayerPool->GetSlotState(wPlayerID))
        return;
    CRemotePlayer* pRemote = pPlayerPool->GetAt(wPlayerID);
    if (!pRemote)
        return;
    if (!pRemote->Spawn(byteTeam, iSkin, &vecPos, fRotation, dwColor, byteFightingStyle))
    {
        pChatWindow->AddDebugMessage("Warning: Couldn't spawn player(%u)", (unsigned)wPlayerID);
        return;
    }
    CPlayerPed* pPed = pRemote->GetPlayerPed();
    if (pPed)
        for (int i = 0; i < NUM_WEAPON_SKILLS; i++)
            pPed->SetWeaponSkillLevel(i, wSkills[i]);
    if (byteTeam != 0xFF)
        pRemote->SetTeam(byteTeam);
    // npcs are fire and explosion proof (COMMAND_SET_CHAR_PROOFS 0 1 1 0 0)
    if (pPed && pRemote->IsNPC())
    {
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
    }
}

static void ScrWorldVehicleAdd(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    NEW_VEHICLE nv;
    memset(&nv, 0, sizeof(nv));
    bs.Read((char*)&nv, 40);
    bs.Read((char*)&nv.byteModSlots, 23);
    if (!IsFinite(nv.vecPos, nv.fRotation, nv.fHealth))
        return;

    if (nv.iVehicleType < 400 || nv.iVehicleType > 611)
        return;
    pVehiclePool->New(&nv);
    CVehicle* pVehicle = pVehiclePool->GetAt(nv.VehicleId);
    if (!pVehicle)
        return;

    // freight/streak trains: three carriages on the following ids
    if (nv.iVehicleType == 537 || nv.iVehicleType == 538)
    {
        NEW_VEHICLE car = nv;
        car.iVehicleType = nv.iVehicleType == 537 ? 569 : 570;
        // sa-mp gives the carriages only the 40 byte record, the tuning colours stay on the engine
        car.cColor1 = car.cColor2 = -1;
        for (int i = 0; i < 3; i++)
        {
            car.VehicleId++;
            pVehiclePool->New(&car);
        }
    }
}

static void ScrWorldVehicleRemove(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    uint16 wVehicleID;
    bs.Read(wVehicleID);
    CVehicle* pVehicle = pVehiclePool->GetAt(wVehicleID);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pVehicle || !pPlayerPool)
        return;

    CPlayerPed* pLocalPed = GetLocalPed();
    if (pLocalPed && pLocalPed->m_nPedFlags.bInVehicle && pLocalPed->m_pMyVehicle == pVehicle)
        // sa-mp warps out at the current spot (0362), without its one frame process skip
        pLocalPed->WarpFromVehicle(pLocalPed->GetPosition());
    pPlayerPool->GetLocalPlayer()->ClearSurfing(pVehicle);

    for (uint16 i = 0; i < MAX_PLAYERS; i++)
    {
        if (!pPlayerPool->GetSlotState(i))
            continue;
        CRemotePlayer* pRemote = pPlayerPool->GetAt(i);
        if (pRemote && pRemote->GetPlayerPed() && pRemote->GetState() != PLAYER_STATE_NONE && pRemote->GetVehicle() == pVehicle)
            pRemote->ExitVehicle();
    }

    for (uint16 i = 1; i < MAX_VEHICLES; i++)
    {
        if (i == wVehicleID || !pVehiclePool->GetSlotState(i))
            continue;
        CVehicle* pOther = pVehiclePool->GetAt(i);
        if (pOther && pOther->m_pVehicleBeingTowed == pVehicle)
            CNetVehiclePool::DetachTowed(pVehicle);
    }

    int iModel = pVehicle->GetModelIndex();
    pVehiclePool->Delete(wVehicleID);
    if (iModel == 537 || iModel == 538)
    {
        pVehiclePool->Delete(wVehicleID + 1);
        pVehiclePool->Delete(wVehicleID + 2);
        pVehiclePool->Delete(wVehicleID + 3);
    }
}

// sa-mp's IsPassenger: not the driver, or in a train carriage
// sa-mp's GameProcessIncomingEvent
static void ScmEvent(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID;
    uint32 dwEvent, dwVehicle, dwParam1, dwParam2;
    bs.Read(wPlayerID);
    bs.Read(dwEvent);
    bs.Read(dwVehicle);
    bs.Read(dwParam1);
    bs.Read(dwParam2);

    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    // sa-mp drops events until the local player's first spawn
    if (!pVehiclePool || !pPlayerPool || !pPlayerPool->GetLocalPlayer()->HasSpawnedOnce())
        return;
    CVehicle* pVehicle = pVehiclePool->GetAt((uint16)dwVehicle);
    switch (dwEvent)
    {
        case 1: // paintjob, cars only
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && (uint8)dwParam1 <= 3)
                pVehicle->SetRemap((uint8)dwParam1);
            break;
        case 2: // component
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && LoadVehicleUpgrade((uint16)dwParam1))
                pVehicle->AddVehicleUpgrade((uint16)dwParam1);
            break;
        case 3: // colours, kept so the vehicle pool reapplies them
            if (pVehicle)
            {
                pVehicle->m_colour1 = (uint8)dwParam1;
                pVehicle->m_colour2 = (uint8)dwParam2;
                if (NetVehicle* nv = pVehiclePool->GetSlot((uint16)dwVehicle))
                {
                    nv->byteColor1 = (uint8)dwParam1;
                    nv->byteColor2 = (uint8)dwParam2;
                    nv->bColorChanged = true;
                }
            }
            break;
        case 4: // the driver entered (param 1) or left a mod shop, moves us along when we're their passenger
        {
            if (wPlayerID > MAX_PLAYERS)
                break;
            CRemotePlayer* pRemote = pPlayerPool->GetAt(wPlayerID);
            CPlayerPed* pLocalPed = GetLocalPed();
            if (!pVehicle || !pRemote || !pLocalPed || !pRemote->GetPlayerPed())
                break;
            CPed* pRemotePed = pRemote->GetPlayerPed();
            if (!pRemotePed->m_nPedFlags.bInVehicle || !pLocalPed->m_nPedFlags.bInVehicle || pRemotePed->IsPassenger() || !pLocalPed->IsPassenger() ||
                pRemotePed->m_pMyVehicle != pLocalPed->m_pMyVehicle)
                break;
            uint8 byteInterior = dwParam1 ? (uint8)dwParam2 : 0;
            if (CVehicle* pRemoteVehicle = pRemote->GetVehicle())
                pRemoteVehicle->SetAreaCode(byteInterior);
            // as COMMAND_SET_AREA_VISIBLE + COMMAND_LINK_CHAR_TO_INTERIOR, then COMMAND_SET_PLAYER_CONTROL
            CGame::currArea = byteInterior;
            CStreaming::RemoveBuildingsNotInArea(byteInterior);
            pLocalPed->SetAreaCode(byteInterior);
            SetLocalControllable(dwParam1 == 0);
            break;
        }
    }
}

// sa-mp's GameProcessOutgoingEvent: the mod shop's paintjob, component, colours and enter/leave go to the server
void NetCarModEvent(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2)
{
    if (!pNetGame)
        return;
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool || Event < 1 || Event > 4)
        return;
    uint16 wID = pVehiclePool->FindIDFromGtaPtr((CEntity*)pVehicle);
    if (wID == 0xffff)
        return;
    RakNet::BitStream bs;
    bs.Write((uint32)wID);
    bs.Write((uint32)Param1);
    bs.Write((uint32)Param2);
    bs.Write((uint32)Event);
    pNetGame->GetRakClient()->RPC(&RPC_ScmEvent, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
    NetVehicle* nv = pVehiclePool->GetSlot(wID);
    if (!nv)
        return;
    if (Event == CARMOD_EVENT_COLOURS)
    {
        nv->byteColor1 = (uint8)Param1;
        nv->byteColor2 = (uint8)Param2;
        nv->bColorChanged = true;
    }
    else if (Event == CARMOD_EVENT_SHOP)
    {
        if (Param1 == 0)
        {
            // leaving keeps what the car wears now
            nv->byteColor1 = pVehicle->m_colour1;
            nv->byteColor2 = pVehicle->m_colour2;
            nv->bColorChanged = true;
            nv->bInModShop = false;
        }
        else
            nv->bInModShop = true;
    }
}

// ClientCheck hashes these gta_sa objects (server offset + length) as the 32-bit original lays them out, so they
// are hashed from images built in that layout
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof" // ccolmodel has a constructor, its layout is still the plain one
#endif
static_assert(offsetof(CColModel, m_level) == 0x28, "CColModel::m_level gta_sa offset");
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
#pragma GCC diagnostic pop
#endif
static_assert(sizeof(CPhysical::CPhysicalFlags) == 4, "CPhysical flags are one dword");

// bitfield order is the compiler's choice and can't be checked at compile time before c++20: msvc puts
// bExtraHeavy in bit 0 and bCarriedByRope in bit 31, which is what the server gets for type 2
static bool PhysicalFlagsLayoutIsOriginal()
{
    CPhysical::CPhysicalFlags flags;
    memset(&flags, 0, sizeof(flags));
    flags.bExtraHeavy = 1;
    flags.bCarriedByRope = 1;
    uint32_t value;
    memcpy(&value, &flags, sizeof(value));
    return value == 0x80000001u;
}

static uint8 ClientCheckChecksum(const void* pData, uint16 wLength)
{
    uint8 result = 0;
    const uint8* pBytes = (const uint8*)pData;
    for (unsigned i = 0; i < wLength; i++)
        result ^= pBytes[i] & 0xCC;
    return result;
}

static void SendClientCheckResponse(uint8 byteType, uint32 dwArg, uint8 byteResult)
{
    RakNet::BitStream bs;
    bs.Write(byteType);
    bs.Write(dwArg);
    bs.Write(byteResult);
    pNetGame->GetRakClient()->RPC(&RPC_ClientCheck, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

// an image hashed past its end reads what follows it in the game's memory, which an image hasn't got: zeros
static uint8 ChecksumImage(const uint8* pImage, size_t imageSize, uint16 wOffset, uint16 wLength)
{
    uint8 buffer[512] = {};
    memcpy(buffer, pImage, imageSize);
    return ClientCheckChecksum(buffer + wOffset, wLength);
}

static void ClientCheck(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteType = 0, byteResult = 0;
    uint32 dwArg = 0;
    uint16 wOffset = 0, wLength = 0;
    bs.Read(byteType);
    bs.Read(dwArg);
    bs.Read(wOffset);
    bs.Read(wLength);
    if (wOffset > 256 || wLength > 256 || wLength < 2)
        return;

    switch (byteType)
    {
        case 0x46: // model info
            if (dwArg < NUM_MODEL_INFOS)
            {
                CBaseModelInfo* pInfo = CModelInfo::GetModelInfo((int)dwArg);
                if (pInfo)
                {
                    uint8 image[0x20];
                    pInfo->GetOriginalImage(image);
                    byteResult = ChecksumImage(image, sizeof(image), wOffset, wLength);
                }
            }
            SendClientCheckResponse(0x46, dwArg, byteResult);
            break;
        case 2: // physical flags of the ped or the driven vehicle
        {
            assert(PhysicalFlagsLayoutIsOriginal());
            CPlayerPed* pPed = GetLocalPed();
            if (pPed)
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
                {
                    memcpy(&dwArg, &pPed->m_pMyVehicle->m_nPhysicalFlags, sizeof(dwArg));
                    byteResult = 2;
                }
                else
                {
                    memcpy(&dwArg, &pPed->m_nPhysicalFlags, sizeof(dwArg));
                    byteResult = 1;
                }
            }
            SendClientCheckResponse(2, dwArg, byteResult);
            break;
        }
        case 0x47: // collision model
            if (dwArg < NUM_MODEL_INFOS && CModelInfo::GetModelInfo((int)dwArg))
            {
                if (LoadModel((int)dwArg))
                {
                    CBaseModelInfo* pInfo = CModelInfo::GetModelInfo((int)dwArg);
                    const CColModel& col = pInfo->GetColModel();
                    // the bounds and the flag bytes are the same in both layouts, the data pointer keeps its low dword
                    uint32 dwColData = (uint32)(uintptr_t)col.m_pColData;
                    uint8 image[0x30] = {};
                    memcpy(image, &col, 0x2c);
                    memcpy(image + 0x2c, &dwColData, 4);
                    byteResult = ChecksumImage(image, sizeof(image), wOffset, wLength);
                    if (!pInfo->GetNumRefs())
                        CStreaming::SetMissionDoesntRequireModel((int)dwArg);
                }
            }
            SendClientCheckResponse(0x47, dwArg, byteResult);
            break;
        case 5: // gta_sa.exe memory: our image is not the original's, so this only hashes what is mapped there
        {
            if (dwArg < 0x400000 || dwArg > 0x856E00)
                return;
            const uint8* pData = (const uint8*)(uintptr_t)dwArg + wOffset;
            if (IsMemoryReadable(pData, wLength))
                byteResult = ClientCheckChecksum(pData, wLength);
            SendClientCheckResponse(5, dwArg, byteResult);
            break;
        }
        case 0x45: // samp.dll memory
            if (dwArg > 800000)
                return;
            // there is no samp.dll image to hash, so the answer is unreadable memory's (0); hashing our own
            // module in its place gave a value no server knows either
            SendClientCheckResponse(0x45, dwArg, byteResult);
            break;
        case 0x48:
            SendClientCheckResponse(0x48, RakNet::GetTime(), 0);
            break;
    }
}

static void RequestClass(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    uint8 byteOutcome = 0;
    PLAYER_SPAWN_INFO spawn;
    memset(&spawn, 0, sizeof(spawn));
    bs.Read(byteOutcome);
    bs.Read((char*)&spawn, sizeof(PLAYER_SPAWN_INFO));
    if (byteOutcome && IsFinite(spawn.vecPos, spawn.fRotation))
        pLocal->SetSpawnInfo(&spawn);
    pLocal->HandleClassSelectionOutcome(byteOutcome != 0);
}

static void RequestSpawn(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteOutcome = 0;
    bs.Read(byteOutcome);
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (byteOutcome == 2 || (byteOutcome && pLocal->m_bWaitingForSpawnRequestReply))
        pLocal->Spawn();
    else
        pLocal->m_bWaitingForSpawnRequestReply = false;
}

static void ConnectionRejected(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteReason;
    bs.Read(byteReason);
    switch (byteReason)
    {
        case 1:
            pChatWindow->AddInfoMessage("CONNECTION REJECTED: Incorrect Version.");
            break;
        case 2:
            pChatWindow->AddInfoMessage("CONNECTION REJECTED: Unacceptable NickName");
            pChatWindow->AddInfoMessage("Please choose another nick between and 3-20 characters");
            pChatWindow->AddInfoMessage("Please use only a-z, A-Z, 0-9");
            pChatWindow->AddInfoMessage("Use /quit to exit or press ESC and select Quit Game");
            break;
        case 3:
            pChatWindow->AddInfoMessage("CONNECTION REJECTED: Bad mod version.");
            break;
        case 4:
            pChatWindow->AddInfoMessage("CONNECTION REJECTED: Unable to allocate a player slot.");
            break;
    }
    pNetGame->GetRakClient()->Disconnect(500, 0);
}

static void EnterVehicle(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID, wVehicleID = 0;
    uint8 bytePassenger = 0;
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    bs.Read(bytePassenger);
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    // sa-mp's g_vehicleMarkerDistance
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->EnterVehicle(wVehicleID, bytePassenger != 0);
}

static void ExitVehicle(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID, wVehicleID = 0;
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->ExitVehicle();
}

static void Chat(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    if (pNetGame->GetGameState() != GAMESTATE_CONNECTED)
        return;
    char szText[256], szTextUtf8[255 * UTF8_MAX_CHAR + 1];
    memset(szText, 0, sizeof(szText));
    uint16 wPlayerID;
    uint8 byteLength;
    bs.Read(wPlayerID);
    bs.Read(byteLength);
    bs.Read(szText, byteLength);
    szText[byteLength] = 0;
    ServerToUtf8(szText, szTextUtf8, sizeof(szTextUtf8));
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pChatWindow->AddChatMessage(pPlayerPool->GetLocalPlayerName(), pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB(), szTextUtf8);
    else if (CRemotePlayer* pRemote = pPlayerPool->GetAt(wPlayerID))
        pRemote->Say(szTextUtf8);
}

static void ScrWorldPlayerDeath(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID;
    bs.Read(wPlayerID);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer* pRemote = pPlayerPool ? pPlayerPool->GetAt(wPlayerID) : nullptr)
        pRemote->HandleDeath();
}

static void ScrWorldPlayerRemove(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID = 0;
    bs.Read(wPlayerID);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer* pRemote = pPlayerPool ? pPlayerPool->GetAt(wPlayerID) : nullptr)
        pRemote->Remove();
}

static void UpdateScoresPingsIPs(RPCParameters* p)
{
    unsigned bytes = p->numberOfBitsOfData / 8;
    RakNet::BitStream bs(p->input, bytes + 1, false);
    if (!bytes)
        return;
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    unsigned count = bytes / 10;
    for (unsigned i = 0; i < count; i++)
    {
        uint16 wPlayerID;
        int iScore;
        uint32 dwPing;
        bs.Read(wPlayerID);
        bs.Read(iScore);
        bs.Read(dwPing);
        if (wPlayerID >= MAX_PLAYERS)
            continue;
        if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        {
            pPlayerPool->SetLocalPlayerScore(iScore);
            pPlayerPool->SetLocalPlayerPing(dwPing);
        }
        else
        {
            pPlayerPool->SetPlayerScore(wPlayerID, iScore);
            pPlayerPool->SetPlayerPing(wPlayerID, dwPing);
        }
    }
    if (pScoreBoard)
        pScoreBoard->UpdateList();
}

static void EnterEditObject(RPCParameters* p)
{
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection)
        pObjectSelection->Enable(TRUE);
}

static void ScrCancelEdit(RPCParameters* p)
{
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
}

static void ScrUpdateCameraTarget(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    bool bEnabled = false;
    bs.Read(bEnabled);
    pNetGame->m_bUpdateCameraTarget = bEnabled;
}

static void EditAttachedObject(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iIndex = 0;
    bs.Read(iIndex);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pObjectEdit)
        pObjectEdit->EnterEditAttachedObject(iIndex);
}

static void EditObject(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    bool bPlayerObject = false;
    uint16 wObjectID = 0xFFFF;
    bs.Read(bPlayerObject);
    bs.Read(wObjectID);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit)
        pObjectEdit->EnterEditObject(wObjectID, bPlayerObject ? TRUE : FALSE);
}

static void ScrCreateActor(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CActorPool* pActorPool = pNetGame->GetActorPool();
    if (!pActorPool)
        return;
    NEW_ACTOR actor;
    memset(&actor, 0, sizeof(actor));
    bs.Read((char*)&actor, sizeof(NEW_ACTOR));
    if (!IsFinite(actor.vecPos, actor.fRotation, actor.fHealth))
        return;
    if (IsValidPedModel(actor.iSkinID))
        pActorPool->New(&actor);
}

static void ScrDestroyActor(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CActorPool* pActorPool = pNetGame->GetActorPool();
    if (!pActorPool)
        return;
    uint16 wActorID;
    bs.Read(wActorID);
    pActorPool->Delete(wActorID);
}

static void DamageVehicle(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wVehicleID;
    uint32 dwPanels, dwDoors;
    uint8 byteLights, byteTires;
    bs.Read(wVehicleID);
    bs.Read(dwPanels);
    bs.Read(dwDoors);
    bs.Read(byteLights);
    bs.Read(byteTires);
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (pVehiclePool && pVehiclePool->GetAt(wVehicleID))
        pVehiclePool->UpdateDamage(wVehicleID, dwPanels, dwDoors, byteLights, byteTires);
}

static void ScrSetVehicleParamsEx(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    uint16 wVehicleID;
    uint8 params[16];
    bs.Read(wVehicleID);
    bs.Read((char*)params, 16);
    if (!pVehiclePool->GetAt(wVehicleID))
        return;
    // engine, lights, alarm, doors, bonnet, boot, objective
    pVehiclePool->SetParamsEx(wVehicleID, params);
}

static void ScrSetPlayerSkillLevel(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID, wValue;
    int iSkill;
    bs.Read(wPlayerID);
    bs.Read(iSkill);
    bs.Read(wValue);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool || iSkill < 0 || iSkill > 10)
        return;
    CPed* pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = GetLocalPed();
    else if (pPlayerPool->GetSlotState(wPlayerID))
    {
        // sa-mp skips remotes that aren't spawned
        CRemotePlayer* pRemote = pPlayerPool->GetAt(wPlayerID);
        if (pRemote && pRemote->IsActive())
            pPed = pRemote->GetPlayerPed();
    }
    if (pPed)
        pPed->SetWeaponSkillLevel(iSkill, wValue);
}

static void ScrCreate3DTextLabel(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLabelPool* pLabelPool = pNetGame->GetLabelPool();
    if (!pLabelPool)
        return;
    char szText[2049];
    static char szTextUtf8[2048 * UTF8_MAX_CHAR + 1];
    memset(szText, 0, sizeof(szText));
    uint16 wLabelID, wPlayerID, wVehicleID;
    uint32 dwColor;
    CVector vecPos;
    float fDistance;
    uint8 byteLOS = 0;
    bs.Read(wLabelID);
    bs.Read(dwColor);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fDistance);
    bs.Read(byteLOS);
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    if (!IsFinite(vecPos, fDistance))
        return;
    StringCompressor::Instance()->DecodeString(szText, 2048, &bs, 0);
    ServerToUtf8(szText, szTextUtf8, sizeof(szTextUtf8));
    if (wLabelID < MAX_LABELS)
        pLabelPool->New(wLabelID, szTextUtf8, dwColor, vecPos, fDistance, byteLOS != 0, wPlayerID, wVehicleID);
}

static void ScrDestroy3DTextLabel(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLabelPool* pLabelPool = pNetGame->GetLabelPool();
    if (!pLabelPool)
        return;
    uint16 wLabelID;
    bs.Read(wLabelID);
    if (wLabelID < MAX_LABELS && pLabelPool->GetSlotState(wLabelID))
        pLabelPool->Delete(wLabelID);
}

static void ScrChatBubble(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool)
        return;
    char szText[257], szTextUtf8[256 * UTF8_MAX_CHAR + 1];
    memset(szText, 0, sizeof(szText));
    uint16 wPlayerID;
    uint32 dwColor;
    float fDistance;
    int iDuration;
    uint8 byteLength;
    bs.Read(wPlayerID);
    bs.Read(dwColor);
    bs.Read(fDistance);
    bs.Read(iDuration);
    bs.Read(byteLength);
    if (!IsFinite(fDistance))
        return;
    if (byteLength >= 145)
        return;
    bs.Read(szText, byteLength);
    szText[byteLength] = 0;
    ServerToUtf8(szText, szTextUtf8, sizeof(szTextUtf8));
    if (pPlayerPool->GetSlotState(wPlayerID))
        pChatBubble->Add(wPlayerID, szTextUtf8, dwColor, fDistance, iDuration);
}

static void ScrShowDialog(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    static char szCaption[257], szButton1[257], szButton2[257], szInfo[4097];
    memset(szCaption, 0, sizeof(szCaption));
    memset(szButton1, 0, sizeof(szButton1));
    memset(szButton2, 0, sizeof(szButton2));
    memset(szInfo, 0, sizeof(szInfo));
    short sDialogID;
    uint8 byteStyle, byteLength;
    bs.Read(sDialogID);
    bs.Read(byteStyle);
    bs.Read(byteLength);
    bs.Read(szCaption, byteLength);
    bs.Read(byteLength);
    bs.Read(szButton1, byteLength);
    bs.Read(byteLength);
    bs.Read(szButton2, byteLength);
    StringCompressor::Instance()->DecodeString(szInfo, 4096, &bs, 0);
    // the dialog's text is utf-8
    static char szCaptionUtf8[256 * UTF8_MAX_CHAR + 1], szButton1Utf8[256 * UTF8_MAX_CHAR + 1], szButton2Utf8[256 * UTF8_MAX_CHAR + 1], szInfoUtf8[4096 * UTF8_MAX_CHAR + 1];
    ServerToUtf8(szCaption, szCaptionUtf8, sizeof(szCaptionUtf8));
    ServerToUtf8(szButton1, szButton1Utf8, sizeof(szButton1Utf8));
    ServerToUtf8(szButton2, szButton2Utf8, sizeof(szButton2Utf8));
    ServerToUtf8(szInfo, szInfoUtf8, sizeof(szInfoUtf8));
    // id < 0 hides inside Show, so like sa-mp it needs a caption and text too
    if (strlen(szCaptionUtf8) && strlen(szInfoUtf8))
        pDialog->Show(sDialogID, byteStyle, szCaptionUtf8, szInfoUtf8, szButton1Utf8, szButton2Utf8, TRUE);
}

static void ScrClientMessage(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    char szText[256];
    memset(szText, 0, sizeof(szText));
    uint32 dwColor, dwLength;
    bs.Read(dwColor);
    bs.Read(dwLength);
    if (dwLength >= 256)
        return;
    bs.Read(szText, dwLength);
    szText[dwLength] = 0;
    char szTextUtf8[255 * UTF8_MAX_CHAR + 1];
    ServerToUtf8(szText, szTextUtf8, sizeof(szTextUtf8));
    pChatWindow->AddClientMessage(dwColor, szTextUtf8);
}

static void ScrServerJoin(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    char szName[256];
    memset(szName, 0, sizeof(szName));
    uint16 wPlayerID;
    uint32 dwColor;
    uint8 byteNPC = 0, byteLength = 0;
    bs.Read(wPlayerID);
    bs.Read(dwColor);
    bs.Read(byteNPC);
    bs.Read(byteLength);
    bs.Read(szName, byteLength);
    szName[byteLength] = 0;
    if (strlen(szName) >= 25)
        return;
    char szNameUtf8[24 * UTF8_MAX_CHAR + 1];
    ServerToUtf8(szName, szNameUtf8, sizeof(szNameUtf8));
    pPlayerPool->New(wPlayerID, szNameUtf8, byteNPC != 0);
    if (dwColor && pPlayerPool->GetSlotState(wPlayerID))
        if (CRemotePlayer* pRemote = pPlayerPool->GetAt(wPlayerID))
            pRemote->SetPlayerColor(dwColor);
}

static void ScrServerQuit(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint16 wPlayerID;
    uint8 byteReason;
    bs.Read(wPlayerID);
    bs.Read(byteReason);
    pNetGame->GetPlayerPool()->Delete(wPlayerID, byteReason);
}

static void SrvNetStats(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    RakNetStatisticsStruct stats;
    if (!bs.Read((char*)&stats, sizeof(stats)))
        return;
    s_srvNetStats = stats;
    s_srvNetStatsSerial++;
    s_srvNetStatsTick = TickCount();
}

static void ScrSetCheckpoint(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CVector vecPos;
    float fSize;
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fSize);
    if (!IsFinite(vecPos, fSize))
        return;
    CheckpointsSetNormal(vecPos, fSize);
}

static void ScrDisableCheckpoint(RPCParameters* p)
{
    CheckpointsDisableNormal();
}

static void ScrSetRaceCheckpoint(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteType;
    CVector vecPos, vecNext;
    float fSize;
    bs.Read(byteType);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(vecNext.x);
    bs.Read(vecNext.y);
    bs.Read(vecNext.z);
    bs.Read(fSize);
    if (!IsFinite(vecPos, vecNext, fSize))
        return;
    CheckpointsSetRace(byteType, vecPos, vecNext, fSize);
}

static void ScrDisableRaceCheckpoint(RPCParameters* p)
{
    CheckpointsDisableRace();
}

static void ScrCreatePickup(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iPickup;
    PICKUP pickup;
    bs.Read(iPickup);
    bs.Read((char*)&pickup, sizeof(PICKUP));
    if (!IsFinite(pickup.fX, pickup.fY, pickup.fZ))
        return;
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->New(&pickup, iPickup);
}

static void ScrDestroyPickup(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iPickup;
    bs.Read(iPickup);
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->Destroy(iPickup);
}

static void ScrDestroyWeaponPickup(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteOwner;
    bs.Read(byteOwner);
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->DestroyDropped(byteOwner);
}

static void ScrSetWorldTime(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteHour;
    bs.Read(byteHour);
    pNetGame->GetSettings()->byteWorldTime_Hour = byteHour;
}

static void ScrSetWeather(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteWeather;
    bs.Read(byteWeather);
    pNetGame->GetSettings()->byteWeather = byteWeather;
    SetWorldWeather(byteWeather);
}

static void ScrSetPlayerTime(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteHour, byteMinute;
    bs.Read(byteHour);
    bs.Read(byteMinute);
    CClock::SetGameClock(byteHour, byteMinute, 0);
    pNetGame->GetSettings()->byteWorldTime_Hour = byteHour;
    pNetGame->GetSettings()->byteWorldTime_Minute = byteMinute;
}

static void ScrToggleClock(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint8 byteEnabled;
    bs.Read(byteEnabled);
    NETGAME_SETTINGS* s = pNetGame->GetSettings();
    CHud::m_ClockState = byteEnabled ? 1 : 0;
    if (byteEnabled)
        s->bHoldTime = false;
    else
    {
        s->bHoldTime = true;
        s->byteWorldTime_Hour = CClock::GetGameClockHours();
        s->byteWorldTime_Minute = CClock::GetGameClockMinutes();
    }
}

static void ScrSetIngameTimer(RPCParameters* p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    uint32 dwTime = 0;
    bs.Read(dwTime);
    // as sa-mp's CGame::SetTimer: only while the clock is off, top two bits dropped
    if (!CHud::m_ClockState)
        CTimer::m_snTimeInMilliseconds = dwTime & 0x3FFFFFFF;
}

struct NetRpcEntry
{
    int* pID;
    void (*pfn)(RPCParameters*);
};

static const NetRpcEntry s_RPCs[] = {
    {&RPC_ScrSetPlayerSkillLevel, ScrSetPlayerSkillLevel},
    {&RPC_ScrCreate3DTextLabel, ScrCreate3DTextLabel},
    {&RPC_ScrDestroy3DTextLabel, ScrDestroy3DTextLabel},
    {&RPC_ScrChatBubble, ScrChatBubble},
    {&RPC_ScrShowDialog, ScrShowDialog},
    {&RPC_ScrSetCheckpoint, ScrSetCheckpoint},
    {&RPC_ScrDisableCheckpoint, ScrDisableCheckpoint},
    {&RPC_ScrSetRaceCheckpoint, ScrSetRaceCheckpoint},
    {&RPC_ScrDisableRaceCheckpoint, ScrDisableRaceCheckpoint},
    {&RPC_UpdateScoresPingsIPs, UpdateScoresPingsIPs},
    {&RPC_SrvNetStats, SrvNetStats},
    {&RPC_ScrGamemodeRestart, ScrGamemodeRestart},
    {&RPC_ConnectionRejected, ConnectionRejected},
    {&RPC_ScrClientMessage, ScrClientMessage},
    {&RPC_ScrSetWorldTime, ScrSetWorldTime},
    {&RPC_ScrCreatePickup, ScrCreatePickup},
    {&RPC_ScrDestroyPickup, ScrDestroyPickup},
    {&RPC_ScrDestroyWeaponPickup, ScrDestroyWeaponPickup},
    {&RPC_ScmEvent, ScmEvent},
    {&RPC_ScrSetWeather, ScrSetWeather},
    {&RPC_ScrSetPlayerTime, ScrSetPlayerTime},
    {&RPC_ScrToggleClock, ScrToggleClock},
    {&RPC_ScrSetIngameTimer, ScrSetIngameTimer},
    {&RPC_ScrWorldPlayerAdd, ScrWorldPlayerAdd},
    {&RPC_ScrWorldPlayerDeath, ScrWorldPlayerDeath},
    {&RPC_ScrWorldPlayerRemove, ScrWorldPlayerRemove},
    {&RPC_ScrWorldVehicleAdd, ScrWorldVehicleAdd},
    {&RPC_ScrWorldVehicleRemove, ScrWorldVehicleRemove},
    {&RPC_DamageVehicle, DamageVehicle},
    {&RPC_ScrSetVehicleParamsEx, ScrSetVehicleParamsEx},
    {&RPC_EnterVehicle, EnterVehicle},
    {&RPC_ExitVehicle, ExitVehicle},
    {&RPC_ScrServerJoin, ScrServerJoin},
    {&RPC_ScrServerQuit, ScrServerQuit},
    {&RPC_ScrInitGame, ScrInitGame},
    {&RPC_Chat, Chat},
    {&RPC_RequestClass, RequestClass},
    {&RPC_RequestSpawn, RequestSpawn},
    {&RPC_EditAttachedObject, EditAttachedObject},
    {&RPC_EditObject, EditObject},
    {&RPC_EnterEditObject, EnterEditObject},
    {&RPC_ScrCancelEdit, ScrCancelEdit},
    {&RPC_ScrUpdateCameraTarget, ScrUpdateCameraTarget},
    {&RPC_ClientCheck, ClientCheck},
    {&RPC_ScrCreateActor, ScrCreateActor},
    {&RPC_ScrDestroyActor, ScrDestroyActor},
#pragma todo("dl custom model rpcs (179 ModelInfo, 180 CustomModelsReset, 183 ModelFile, 185 FinishedDownloading)")
};

void RegisterRPCs(RakClientInterface* pRakClient)
{
    for (const NetRpcEntry& e : s_RPCs)
        pRakClient->RegisterAsRemoteProcedureCall(e.pID, e.pfn);
}

void UnRegisterRPCs(RakClientInterface* pRakClient)
{
    for (const NetRpcEntry& e : s_RPCs)
        pRakClient->UnregisterAsRemoteProcedureCall(e.pID);
}
