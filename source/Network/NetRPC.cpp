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
#include "CustomModels/CustomModels.h"
#include "LocalPlayer.h"
#include "NetGame.h"
#include "Pools/ActorPool.h"
#include "Pools/LabelPool.h"
#include "Pools/PickupPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"
#include "RemotePlayer.h"
#include "RpcQueue.h"
#include "Transport/NetClient.h"
#include "Transport/NetSend.h"

#include <NetworkTypes.h>

#include <string.h>

static RakNetStatisticsStruct s_srvNetStats;
static uint32 s_srvNetStatsSerial;
static uint32 s_srvNetStatsTick;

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

static void Apply(const SInitGame& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    NETGAME_SETTINGS* s = pNetGame->GetSettings();
    pNetGame->m_bZoneNames = call.bZoneNames;
    s->bUseCJWalk = call.bUseCJWalk;
    s->bDisableEnterExits = call.bDisableEnterExits;
    s->bManualVehicleEngineAndLight = call.bManualVehicleEngineAndLight;
    pNetGame->m_iSpawnsAvailable = call.nSpawnsAvailable;
    s->bShowNameTags = call.bShowNameTags;
    s->iShowPlayerMarkers = call.nShowPlayerMarkers;
    s->byteWorldTime_Hour = call.nHour;
    s->byteWeather = call.nWeather;
    iNetModeNormalOnfootSendRate = call.nOnfootSendRate;
    iNetModeNormalIncarSendRate = call.nIncarSendRate;
    iNetModeFiringSendRate = call.nFiringSendRate;
    iNetModeSendMultiplier = call.nSendMultiplier;
    s->iLagCompensation = call.nLagCompensation;
    // sa-mp's DisableAutoAiming has nothing to patch: this build has no lock-on target search
    SetShotCompMode(call.nLagCompensation);
    pNetGame->SetHostName(call.hostName.c_str());
    SetRequiredVehicleModels(call.aVehicleModels);
    // checked by CNetVehiclePool::BlockVehicleDamage
    s->bVehicleFriendlyFire = call.bVehicleFriendlyFire;

    // a nan or inf one keeps what it was, the rest of the game init can't be dropped
    if (IsFinite(call.fNameTagDrawDistance))
        s->fNameTagDrawDistance = call.fNameTagDrawDistance;
    if (IsFinite(call.fGravity))
        s->fGravity = call.fGravity;
    // sa-mp's InitializeGameLogic resets the world bounds
    s->fWorldBoundaries[0] = 20000.0f;
    s->fWorldBoundaries[1] = -20000.0f;
    s->fWorldBoundaries[2] = 20000.0f;
    s->fWorldBoundaries[3] = -20000.0f;

    pPlayerPool->SetLocalPlayerID(call.nPlayer);
    CScriptWorld::SetStuntBonusEnabled(call.bStuntBonus);
    PHYSICAL_GRAVITY = s->fGravity;
    if (call.bLanMode)
        pNetGame->SetLanMode(true);
    if (s->bDisableEnterExits)
        CEntryExitManager::DisableAllEntryExits(true);
    SetWorldWeather(s->byteWeather);

    // samp's %.64s, in characters
    char szShortHostName[64 * UTF8_MAX_CHAR + 1];
    Utf8Copy(szShortHostName, sizeof(szShortHostName), pNetGame->GetHostName(), 64);
    pChatWindow->AddDebugMessage("Connected to {B9C9BF}%s", szShortHostName);
    pNetGame->SetGameState(GAMESTATE_CONNECTED);
    pNetGame->FinishWithoutModels();
    pPlayerPool->GetLocalPlayer()->HandleClassSelection();
}

static void Apply(const SGamemodeRestart&)
{
    pNetGame->ShutdownForGameModeRestart();
    pChatWindow->AddInfoMessage("The server is restarting..");
}

static void Apply(const SWorldPlayerAdd& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool || !pPlayerPool->GetSlotState(call.nPlayer))
        return;
    CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer);
    if (!pRemote)
        return;
    CVector vecPos = call.vecPos;
    if (!pRemote->Spawn(call.nTeam, LoadSkinModel(call.nSkin, call.nCustomSkin), &vecPos, call.fRotation, call.nColor, call.nFightingStyle))
    {
        pChatWindow->AddDebugMessage("Warning: Couldn't spawn player(%u)", (unsigned)call.nPlayer);
        return;
    }
    CPlayerPed* pPed = pRemote->GetPlayerPed();
    if (pPed)
        for (int i = 0; i < NUM_WEAPON_SKILLS; i++)
            pPed->SetWeaponSkillLevel(i, call.aSkills[i]);
    if (call.nTeam != 0xFF)
        pRemote->SetTeam(call.nTeam);
    // npcs are fire and explosion proof (COMMAND_SET_CHAR_PROOFS 0 1 1 0 0)
    if (pPed && pRemote->IsNPC())
    {
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
    }
}

static void Apply(const SWorldVehicleAdd& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    const NEW_VEHICLE& nv = call.vehicle;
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

static void Apply(const SWorldVehicleRemove& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    const uint16 wVehicleID = call.nVehicle;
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

static void Apply(const SScmEvent& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    // sa-mp drops events until the local player's first spawn
    if (!pVehiclePool || !pPlayerPool || !pPlayerPool->GetLocalPlayer()->HasSpawnedOnce())
        return;
    CVehicle* pVehicle = pVehiclePool->GetAt((uint16)call.nVehicle);
    switch (call.nEvent)
    {
        case 1:            // paintjob, cars only
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && (uint8)call.nParam1 <= 3)
                pVehicle->SetRemap((uint8)call.nParam1);
            break;
        case 2:            // component
            if (pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && LoadVehicleUpgrade((uint16)call.nParam1))
                pVehicle->AddVehicleUpgrade((uint16)call.nParam1);
            break;
        case 3:            // colours, kept so the vehicle pool reapplies them
            if (pVehicle)
            {
                pVehicle->m_colour1 = (uint8)call.nParam1;
                pVehicle->m_colour2 = (uint8)call.nParam2;
                if (NetVehicle* nv = pVehiclePool->GetSlot((uint16)call.nVehicle))
                {
                    nv->byteColor1 = (uint8)call.nParam1;
                    nv->byteColor2 = (uint8)call.nParam2;
                    nv->bColorChanged = true;
                }
            }
            break;
        case 4:            // the driver entered (param 1) or left a mod shop, moves us along when we're their passenger
        {
            if (call.nPlayer > MAX_PLAYERS)
                break;
            CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer);
            CPlayerPed* pLocalPed = GetLocalPed();
            if (!pVehicle || !pRemote || !pLocalPed || !pRemote->GetPlayerPed())
                break;
            CPed* pRemotePed = pRemote->GetPlayerPed();
            if (!pRemotePed->m_nPedFlags.bInVehicle || !pLocalPed->m_nPedFlags.bInVehicle || pRemotePed->IsPassenger() || !pLocalPed->IsPassenger() ||
                pRemotePed->m_pMyVehicle != pLocalPed->m_pMyVehicle)
                break;
            uint8 byteInterior = call.nParam1 ? (uint8)call.nParam2 : 0;
            if (CVehicle* pRemoteVehicle = pRemote->GetVehicle())
                pRemoteVehicle->SetAreaCode(byteInterior);
            // as COMMAND_SET_AREA_VISIBLE + COMMAND_LINK_CHAR_TO_INTERIOR, then COMMAND_SET_PLAYER_CONTROL
            CGame::currArea = byteInterior;
            CStreaming::RemoveBuildingsNotInArea(byteInterior);
            pLocalPed->SetAreaCode(byteInterior);
            if (byteInterior == AREA_MAIN_MAP)
                CEntryExitManager::PlayerPutOutside(pLocalPed);
            SetLocalControllable(call.nParam1 == 0);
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
    CNetSend::CarModEvent(wID, (uint32)Param1, (uint32)Param2, (uint32)Event);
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
#pragma GCC diagnostic ignored "-Winvalid-offsetof"            // ccolmodel has a constructor, its layout is still the plain one
#endif
VALIDATE_OFFSET(CColModel, m_level, 0x28);            // as in gta_sa
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
#pragma GCC diagnostic pop
#endif
VALIDATE_SIZE(CPhysical::CPhysicalFlags, 4);            // one dword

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

// an image hashed past its end reads what follows it in the game's memory, which an image hasn't got: zeros
static uint8 ChecksumImage(const uint8* pImage, size_t imageSize, uint16 wOffset, uint16 wLength)
{
    uint8 buffer[512] = {};
    memcpy(buffer, pImage, imageSize);
    return ClientCheckChecksum(buffer + wOffset, wLength);
}

static void Apply(const SClientCheck& call)
{
    const uint16 wOffset = call.nOffset, wLength = call.nLength;
    uint32 dwArg = call.nArg;
    uint8 byteResult = 0;

    switch (call.nType)
    {
        case 0x46:            // model info
            if (dwArg < NUM_STOCK_MODEL_INFOS)
            {
                CBaseModelInfo* pInfo = CModelInfo::GetModelInfo((int)dwArg);
                if (pInfo)
                {
                    uint8 image[0x20];
                    pInfo->GetOriginalImage(image);
                    byteResult = ChecksumImage(image, sizeof(image), wOffset, wLength);
                }
            }
            CNetSend::ClientCheck(0x46, dwArg, byteResult);
            break;
        case 2:            // physical flags of the ped or the driven vehicle
        {
            ASSERT(PhysicalFlagsLayoutIsOriginal());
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
            CNetSend::ClientCheck(2, dwArg, byteResult);
            break;
        }
        case 0x47:            // collision model
            if (dwArg < NUM_STOCK_MODEL_INFOS && CModelInfo::GetModelInfo((int)dwArg))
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
            CNetSend::ClientCheck(0x47, dwArg, byteResult);
            break;
        case 5:            // gta_sa.exe memory: our image is not the original's, so this only hashes what is mapped there
        {
            if (dwArg < 0x400000 || dwArg > 0x856E00)
                return;
            const uint8* pData = (const uint8*)(uintptr_t)dwArg + wOffset;
            if (IsMemoryReadable(pData, wLength))
                byteResult = ClientCheckChecksum(pData, wLength);
            CNetSend::ClientCheck(5, dwArg, byteResult);
            break;
        }
        case 0x45:            // samp.dll memory
            if (dwArg > 800000)
                return;
            // there is no samp.dll image to hash, so the answer is unreadable memory's (0); hashing our own
            // module in its place gave a value no server knows either
            CNetSend::ClientCheck(0x45, dwArg, byteResult);
            break;
        case 0x48:
            CNetSend::ClientCheck(0x48, pNetGame->IsDL() ? RakNet::GetTime() : (RakNet::GetTime() & 0xfffffff) | 0x30000000, 0);
            break;
    }
}

static void Apply(const SRequestClassReply& call)
{
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (call.nOutcome && IsFinite(call.spawn.vecPos, call.spawn.fRotation))
        pLocal->SetSpawnInfo(&call.spawn, call.nCustomSkin);
    pLocal->HandleClassSelectionOutcome(call.nOutcome != 0);
}

static void Apply(const SRequestSpawnReply& call)
{
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (call.nOutcome == 2 || (call.nOutcome && pLocal->m_bWaitingForSpawnRequestReply))
        pLocal->Spawn();
    else
        pLocal->m_bWaitingForSpawnRequestReply = false;
}

static void Apply(const SConnectionRejected& call)
{
    switch (call.nReason)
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
    CNetClient::Disconnect(500);
}

static void Apply(const SEnterVehicle& call)
{
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->GetAt(call.nPlayer);
    // sa-mp's g_vehicleMarkerDistance
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->EnterVehicle(call.nVehicle, call.bPassenger != 0);
}

static void Apply(const SExitVehicle& call)
{
    CRemotePlayer* pRemote = pNetGame->GetPlayerPool()->GetAt(call.nPlayer);
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->ExitVehicle();
}

static void Apply(const SChat& call)
{
    if (pNetGame->GetGameState() != GAMESTATE_CONNECTED)
        return;
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pChatWindow->AddChatMessage(pPlayerPool->GetLocalPlayerName(), pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB(), call.text.c_str());
    else if (CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer))
        pRemote->Say(call.text.c_str());
}

static void Apply(const SWorldPlayerDeath& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer* pRemote = pPlayerPool ? pPlayerPool->GetAt(call.nPlayer) : nullptr)
        pRemote->HandleDeath();
}

static void Apply(const SWorldPlayerRemove& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer* pRemote = pPlayerPool ? pPlayerPool->GetAt(call.nPlayer) : nullptr)
        pRemote->Remove();
}

static void Apply(const SScoresPings& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    for (const SPlayerScore& player : call.players)
    {
        if (player.nPlayer >= MAX_PLAYERS)
            continue;
        if (player.nPlayer == pPlayerPool->GetLocalPlayerID())
        {
            pPlayerPool->SetLocalPlayerScore(player.nScore);
            pPlayerPool->SetLocalPlayerPing(player.nPing);
        }
        else
        {
            pPlayerPool->SetPlayerScore(player.nPlayer, player.nScore);
            pPlayerPool->SetPlayerPing(player.nPlayer, player.nPing);
        }
    }
    if (pScoreBoard)
        pScoreBoard->UpdateList();
}

static void Apply(const SEnterEditObject&)
{
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection)
        pObjectSelection->Enable(TRUE);
}

static void Apply(const SCancelEdit&)
{
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
}

static void Apply(const SUpdateCameraTarget& call)
{
    pNetGame->m_bUpdateCameraTarget = call.bEnabled;
}

static void Apply(const SEditAttachedObject& call)
{
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pObjectEdit)
        pObjectEdit->EnterEditAttachedObject(call.nIndex);
}

static void Apply(const SEditObject& call)
{
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit)
        pObjectEdit->EnterEditObject(call.nObject, call.bPlayerObject ? TRUE : FALSE);
}

static void Apply(const SCreateActor& call)
{
    CActorPool* pActorPool = pNetGame->GetActorPool();
    NEW_ACTOR actor = call.actor;
    actor.iSkinID = LoadSkinModel(call.actor.iSkinID, call.nCustomSkin);
    if (pActorPool && actor.iSkinID >= 0)
        pActorPool->New(&actor);
}

static void Apply(const SDestroyActor& call)
{
    if (CActorPool* pActorPool = pNetGame->GetActorPool())
        pActorPool->Delete(call.nActor);
}

static void Apply(const SModelInfo& call)
{
    CCustomModels* pModels = pNetGame->CreateCustomModels();
    pModels->AddRecord(call);
    pModels->SetExpectedRecordCount(call.nCount);
}

static void Apply(const SRemoveModel& call)
{
    if (CCustomModels* pModels = pNetGame->GetCustomModels())
        pModels->DeleteRecord(call.nIndex);
}

static void Apply(const SModelFile& call)
{
    CCustomModels* pModels = pNetGame->GetCustomModels();
    if (!pModels)
        return;
    switch (call.nStatus)
    {
        case SModelFile::TRANSFER_ERROR:
            pModels->OnRequestRefused();
            break;
        case SModelFile::TRANSFER_CHUNK:
            pModels->ProcessCompressedChunk(call);
            break;
        case SModelFile::TRANSFER_END:
            pModels->FinishDirectDownload();
            break;
        case SModelFile::TRANSFER_BEGIN:
            pModels->BeginDirectDownload(call.nType, call.nCrc);
            break;
        case SModelFile::TRANSFER_URL:
            pModels->BeginUrlDownload(call.nType, call.nCrc, call.url.c_str());
            break;
    }
}

static void Apply(const SModelsFinished&)
{
    if (CCustomModels* pModels = pNetGame->GetCustomModels())
        pModels->RequestStop();
}

static void Apply(const SSetPlayerVirtualWorld& call)
{
    pNetGame->SetVirtualWorld(call.nWorld);
}

static void Apply(const SDamageVehicle& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (pVehiclePool && pVehiclePool->GetAt(call.nVehicle))
        pVehiclePool->UpdateDamage(call.nVehicle, call.nPanels, call.nDoors, call.nLights, call.nTires);
}

static void Apply(const SSetVehicleParamsEx& call)
{
    CNetVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (pVehiclePool && pVehiclePool->GetAt(call.nVehicle))
        pVehiclePool->SetParamsEx(call.nVehicle, call.aParams);
}

static void Apply(const SSetPlayerSkillLevel& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool || call.nSkill < 0 || call.nSkill > 10)
        return;
    CPed* pPed = nullptr;
    if (call.nPlayer == pPlayerPool->GetLocalPlayerID())
        pPed = GetLocalPed();
    else if (pPlayerPool->GetSlotState(call.nPlayer))
    {
        // sa-mp skips remotes that aren't spawned
        CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer);
        if (pRemote && pRemote->IsActive())
            pPed = pRemote->GetPlayerPed();
    }
    if (pPed)
        pPed->SetWeaponSkillLevel(call.nSkill, call.nLevel);
}

static void Apply(const SCreate3DTextLabel& call)
{
    if (CLabelPool* pLabelPool = pNetGame->GetLabelPool())
        pLabelPool->New(call.nLabel, call.text.c_str(), call.nColor, call.vecPos, call.fDistance, call.bLineOfSight != 0, call.nPlayer, call.nVehicle);
}

static void Apply(const SDestroy3DTextLabel& call)
{
    CLabelPool* pLabelPool = pNetGame->GetLabelPool();
    if (pLabelPool && pLabelPool->GetSlotState(call.nLabel))
        pLabelPool->Delete(call.nLabel);
}

static void Apply(const SChatBubble& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (pPlayerPool && pPlayerPool->GetSlotState(call.nPlayer))
        pChatBubble->Add(call.nPlayer, call.text.c_str(), call.nColor, call.fDistance, call.nDuration);
}

static void Apply(const SShowDialog& call)
{
    // id < 0 hides inside Show, so like sa-mp it needs a caption and text too
    if (!call.caption.empty() && !call.info.empty())
        pDialog->Show(call.nDialog, call.nStyle, call.caption.c_str(), call.info.c_str(), call.button1.c_str(), call.button2.c_str(), TRUE);
}

static void Apply(const SClientMessage& call)
{
    pChatWindow->AddClientMessage(call.nColor, call.text.c_str());
}

static void Apply(const SServerJoin& call)
{
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    pPlayerPool->New(call.nPlayer, call.name.c_str(), call.bNPC != 0);
    if (call.nColor && pPlayerPool->GetSlotState(call.nPlayer))
        if (CRemotePlayer* pRemote = pPlayerPool->GetAt(call.nPlayer))
            pRemote->SetPlayerColor(call.nColor);
}

static void Apply(const SServerQuit& call)
{
    pNetGame->GetPlayerPool()->Delete(call.nPlayer, call.nReason);
}

static void Apply(const SServerStatistics& call)
{
    s_srvNetStats = call.statistics;
    s_srvNetStatsSerial++;
    s_srvNetStatsTick = TickCount();
}

static void Apply(const SSetCheckpoint& call)
{
    CheckpointsSetNormal(call.vecPos, call.fSize);
}

static void Apply(const SDisableCheckpoint&)
{
    CheckpointsDisableNormal();
}

static void Apply(const SSetRaceCheckpoint& call)
{
    CheckpointsSetRace(call.nType, call.vecPos, call.vecNext, call.fSize);
}

static void Apply(const SDisableRaceCheckpoint&)
{
    CheckpointsDisableRace();
}

static void Apply(const SCreatePickup& call)
{
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->New(&call.pickup, call.nPickup);
}

static void Apply(const SDestroyPickup& call)
{
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->Destroy(call.nPickup);
}

static void Apply(const SDestroyWeaponPickup& call)
{
    if (CPickupPool* pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->DestroyDropped(call.nOwner);
}

static void Apply(const SSetWorldTime& call)
{
    pNetGame->GetSettings()->byteWorldTime_Hour = call.nHour;
}

static void Apply(const SSetWeather& call)
{
    pNetGame->GetSettings()->byteWeather = call.nWeather;
    SetWorldWeather(call.nWeather);
}

static void Apply(const SSetPlayerTime& call)
{
    CClock::SetGameClock(call.nHour, call.nMinute, 0);
    pNetGame->GetSettings()->byteWorldTime_Hour = call.nHour;
    pNetGame->GetSettings()->byteWorldTime_Minute = call.nMinute;
}

static void Apply(const SToggleClock& call)
{
    NETGAME_SETTINGS* s = pNetGame->GetSettings();
    CHud::m_ClockState = call.bEnabled ? 1 : 0;
    if (call.bEnabled)
        s->bHoldTime = false;
    else
    {
        s->bHoldTime = true;
        s->byteWorldTime_Hour = CClock::GetGameClockHours();
        s->byteWorldTime_Minute = CClock::GetGameClockMinutes();
    }
}

static void Apply(const SSetIngameTimer& call)
{
    // as sa-mp's CGame::SetTimer: only while the clock is off, top two bits dropped
    if (!CHud::m_ClockState)
        CTimer::m_snTimeInMilliseconds = call.nTime & 0x3FFFFFFF;
}

static const SCallHandler s_aCalls[] = {
    HandleCall<SInitGame>(),
    HandleCall<SGamemodeRestart>(),
    HandleCall<SWorldPlayerAdd>(),
    HandleCall<SWorldVehicleAdd>(),
    HandleCall<SWorldVehicleRemove>(),
    HandleCall<SScmEvent>(),
    HandleCall<SClientCheck>(),
    HandleCall<SRequestClassReply>(),
    HandleCall<SRequestSpawnReply>(),
    HandleCall<SConnectionRejected>(),
    HandleCall<SEnterVehicle>(),
    HandleCall<SExitVehicle>(),
    HandleCall<SChat>(),
    HandleCall<SWorldPlayerDeath>(),
    HandleCall<SWorldPlayerRemove>(),
    HandleCall<SScoresPings>(),
    HandleCall<SEnterEditObject>(),
    HandleCall<SCancelEdit>(),
    HandleCall<SUpdateCameraTarget>(),
    HandleCall<SEditAttachedObject>(),
    HandleCall<SEditObject>(),
    HandleCall<SCreateActor>(),
    HandleCall<SDestroyActor>(),
    HandleCall<SModelInfo>(),
    HandleCall<SRemoveModel>(),
    HandleCall<SModelFile>(),
    HandleCall<SModelsFinished>(),
    HandleCall<SSetPlayerVirtualWorld>(),
    HandleCall<SDamageVehicle>(),
    HandleCall<SSetVehicleParamsEx>(),
    HandleCall<SSetPlayerSkillLevel>(),
    HandleCall<SCreate3DTextLabel>(),
    HandleCall<SDestroy3DTextLabel>(),
    HandleCall<SChatBubble>(),
    HandleCall<SShowDialog>(),
    HandleCall<SClientMessage>(),
    HandleCall<SServerJoin>(),
    HandleCall<SServerQuit>(),
    HandleCall<SServerStatistics>(),
    HandleCall<SSetCheckpoint>(),
    HandleCall<SDisableCheckpoint>(),
    HandleCall<SSetRaceCheckpoint>(),
    HandleCall<SDisableRaceCheckpoint>(),
    HandleCall<SCreatePickup>(),
    HandleCall<SDestroyPickup>(),
    HandleCall<SDestroyWeaponPickup>(),
    HandleCall<SSetWorldTime>(),
    HandleCall<SSetWeather>(),
    HandleCall<SSetPlayerTime>(),
    HandleCall<SToggleClock>(),
    HandleCall<SSetIngameTimer>(),
};

void RegisterRPCs()
{
    for (const SCallHandler& handler : s_aCalls)
        CRpcQueue::SetHandler(handler);
}
