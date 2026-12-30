#include "NetGame.h"

#include "../App/Input/Keyboard.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioStream.h"
#include "../Audio/Radio/AEAmbienceTrackManager.h"
#include "../Collision/ColStore.h"
#include "../Core/Archive/ArchiveFiles.h"
#include "../Core/Charset.h"
#include "../Core/Console.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/SHA1.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Radar.h"
#include "../GUI/ClientConfig.h"
#include "../GUI/Gui.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PedAttachments.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PlayerSlots.h"
#include "../Peds/Stats.h"
#include "../Peds/Wanted.h"
#include "../Scripts/Native/CarMod.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Buildings/RemovedBuildings.h"
#include "../World/Camera/Camera.h"
#include "../World/Camera/ScriptCamera.h"
#include "../World/EntryExits.h"
#include "../World/Game.h"
#include "../World/Objects/ObjectMaterial.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "Checkpoints.h"
#include "CustomModels/CustomModels.h"
#include "LocalPlayer.h"
#include "NetRPC.h"
#include "Offline.h"
#include "Pools/ActorPool.h"
#include "Pools/GangZonePool.h"
#include "Pools/LabelPool.h"
#include "Pools/MenuPool.h"
#include "Pools/ObjectPool.h"
#include "Pools/PickupPool.h"
#include "Pools/PlayerPool.h"
#include "Pools/TextDrawPool.h"
#include "Pools/VehiclePool.h"
#include "RemotePlayer.h"
#include "RpcQueue.h"
#include "ScriptRPC.h"
#include "SyncRecord.h"
#include "Transport/NetClient.h"
#include "Transport/NetSend.h"

#include <NetworkTypes.h>
#include <RakNetStatistics.h>
#include <tracy/Tracy.hpp>

#include <algorithm>
#include <functional>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

CNetGame* pNetGame = nullptr;

static uint32 dwVehiclePoolCounter = 0;
static uint32 dwPickupPoolCounter = 0;

// script mission audio slot 1
static const uint8 SOUND_SLOT = 0;

enum
{
    SOUND_NONE,
    SOUND_LOADING,
    SOUND_PLAYING,
};
static int s_iSoundState = SOUND_NONE;

// auth key table: first 100 bytes of samp.saa entry 0xbaddea6b (logo.png), for when the archive has none
static const uint8 byteAuthTable[100] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x08,
    0x06, 0x00, 0x00, 0x00, 0xe4, 0xb5, 0xb7, 0x0a, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00, 0x0b, 0x13, 0x00, 0x00, 0x0b, 0x13, 0x01,
    0x00, 0x9a, 0x9c, 0x18, 0x00, 0x00, 0x00, 0x04, 0x67, 0x41, 0x4d, 0x41, 0x00, 0x00, 0xb1, 0x8e, 0x7c, 0xfb, 0x51, 0x93, 0x00, 0x00, 0x00, 0x20, 0x63,
    0x48, 0x52, 0x4d, 0x00, 0x00, 0x7a, 0x25, 0x00, 0x00, 0x80, 0x83, 0x00, 0x00, 0xf9, 0xff, 0x00, 0x00, 0x80, 0xe9, 0x00, 0x00, 0x75, 0x30, 0x00, 0x00,
};

// the 20 code bytes at 0x4d3aa0 of a sa-mp patched gta_sa.exe
static const uint8 byteAuthCode[20] = {
    0xff, 0x25, 0x34, 0x39, 0x4d, 0x00, 0x90, 0x90, 0x90, 0x90, 0x56, 0x57, 0x50, 0x8b, 0x44, 0x24, 0x14, 0x8d, 0x0c, 0x80,
};

static void Sha1WordSwapped(const char* szText, uint8* pOut)
{
    CSHA1 sha1;
    sha1.Update((unsigned char*)szText, (unsigned int)strlen(szText));
    sha1.Final();
    uint8 hash[20];
    sha1.GetHash(hash);
    for (int i = 0; i < 20; i++)
        pOut[i] = hash[(i & ~3) + 3 - (i & 3)];
}

static void GenerateAuthKey(char* szOut, const char* szChallenge)
{
    static const uint8 byteGroupKeys[4] = {0x2f, 0x45, 0x6f, 0xdb};
    uint8 result[20];
    Sha1WordSwapped(szChallenge, result);
    // sa-mp reads the table from samp.saa's entry. without the entry the table's copy here, sa-mp then
    // left the digest unmixed
    uint32 dwTableSize = 0;
    const uint8* pTable = ArchiveGetFile((uint32)0xbaddea6b, &dwTableSize);
    if (!pTable || dwTableSize < sizeof(byteAuthTable))
        pTable = byteAuthTable;
    for (int i = 0; i < 20; i++)
    {
        uint8 value = result[i];
        for (int round = 0; round < 100; round++)
            value = (uint8)(pTable[round] ^ value ^ byteGroupKeys[i / 5]);
        result[i] = value ^ byteAuthCode[i];
    }
    static const char szHex[] = "0123456789ABCDEF";
    for (int i = 0; i < 20; i++)
    {
        szOut[i * 2] = szHex[result[i] >> 4];
        szOut[i * 2 + 1] = szHex[result[i] & 15];
    }
    szOut[40] = 0;
}

static void GenerateGpci(char (&szOut)[101], const char* szSeed, uint32 dwFactor)
{
    uint8 t[20];
    Sha1WordSwapped(szSeed, t);
    for (int i = 0; i < 20; i++)
    {
        uint8 v = t[i];
        uint8 a = v & 3, b = (v >> 2) & 3, c = (v >> 4) & 3, d = v >> 6;
        uint8 lo = a > b ? (uint8)((a << 2) | b) : (uint8)((b << 2) | a);
        uint8 hi = c > d ? (uint8)((c << 2) | d) : (uint8)((d << 2) | c);
        t[i] = (uint8)((hi << 4) | lo);
    }

    uint8 product[24] = {0};
    uint64 carry = 0;
    for (int i = 19; i >= 0; i--)
    {
        uint64 cur = (uint64)t[i] * dwFactor + carry;
        product[i + 4] = (uint8)cur;
        carry = cur >> 8;
    }
    for (int i = 3; i >= 0; i--)
    {
        product[i] = (uint8)carry;
        carry >>= 8;
    }

    static const char szHex[] = "0123456789ABCDEF";
    char* p = szOut;
    bool bStarted = false;
    for (int i = 0; i < 24; i++)
    {
        uint8 nib[2] = {(uint8)(product[i] >> 4), (uint8)(product[i] & 15)};
        for (int n = 0; n < 2; n++)
        {
            if (bStarted || nib[n])
            {
                *p++ = szHex[nib[n]];
                bStarted = true;
            }
        }
    }
    if (!bStarted)
        *p++ = '0';
    *p = 0;
}

static void SetDefaultSettings(NETGAME_SETTINGS* s)
{
    memset(s, 0, sizeof(*s));
    s->bHoldTime = true;
    s->fNameTagDrawDistance = 60.0f;
    s->bShowNameTags = true;
    s->byteWorldTime_Hour = 12;
    s->byteWorldTime_Minute = 0;
    s->byteWeather = 1;
    s->fGravity = PHYSICAL_GRAVITY_DEFAULT;
    s->fWorldBoundaries[0] = 20000.0f;
    s->fWorldBoundaries[1] = -20000.0f;
    s->fWorldBoundaries[2] = 20000.0f;
    s->fWorldBoundaries[3] = -20000.0f;
}

static CConVar<bool> s_customModels("cl_custommodels", false, "Joins as 0.3.DL instead of 0.3.7, for the servers with their own models", CVAR_SAVE);

CNetGame::CNetGame(const char* szHostOrIp, int iPort, const char* szPlayerName, const char* szPass)
{
    CCarMod::ms_EventHandler = NetCarModEvent;
    SetDefaultSettings(&m_Settings);
    memset(m_szHostName, 0, sizeof(m_szHostName));
    memset(m_szHostOrIp, 0, sizeof(m_szHostOrIp));
    StrCopy(m_szHostName, "SA-MP");
    StrCopy(m_szHostOrIp, szHostOrIp);
    m_iPort = iPort;

    m_pPlayerPool = nullptr;
    m_pVehiclePool = nullptr;
    m_pObjectPool = nullptr;
    m_pPickupPool = nullptr;
    m_pTextDrawPool = nullptr;
    m_pLabelPool = nullptr;
    m_pGangZonePool = nullptr;
    m_pMenuPool = nullptr;
    m_pActorPool = nullptr;
    InitPools();
    m_pPlayerPool->SetLocalPlayerName(szPlayerName);

    RegisterRPCs();
    RegisterScriptRPCs();
    CNetClient::Start("");
    SetPassword(szPass);

    memset(m_iMapIcons, 0, sizeof(m_iMapIcons));

    // EnableClock(false): no hud clock, the held world time drives the clock
    CHud::m_ClockState = 0;
    CHud::bScriptDontDisplayAreaName = true;
    NetResetPlayerColors();

    m_bDisableVehicleCollisions = false;
    m_bZoneNames = false;
    m_iSpawnsAvailable = 0;
    m_bUpdateCameraTarget = false;
    m_bShowNameTagStatus = !(g_pConfig && g_pConfig->GetIntValue("nonametagstatus"));
    m_dwLastConnectAttempt = 0;
    m_dwLastScoreUpdate = 0;
    m_iGameState = GAMESTATE_WAIT_CONNECT;
    m_bLanMode = false;
    m_bDL = s_customModels.Get();
    m_bModelWaitActive = false;
    m_nVirtualWorld = 0;

    if (pChatWindow)
        pChatWindow->AddDebugMessage("{FFFFFF}SA-MP {B9C9BF}" NETGAME_CLIENT_VERSION_STRING " {FFFFFF}Started");
}

CNetGame::~CNetGame()
{
    CSyncRecord::Stop();
    CCarMod::ms_EventHandler = nullptr;
    AudioStreamStop();
    CNetClient::Stop();
    CRpcQueue::Clear();

    ResetMapIcons();
    delete m_pPlayerPool;
    delete m_pVehiclePool;
    delete m_pActorPool;
    delete m_pTextDrawPool;
    delete m_pGangZonePool;
    delete m_pLabelPool;
    delete m_pPickupPool;
    delete m_pObjectPool;
    delete m_pMenuPool;
}

void CNetGame::InitPools()
{
    m_pObjectPool = new CNetObjectPool();
    m_pMenuPool = new CMenuPool();
    m_pLabelPool = new CLabelPool();
    m_pTextDrawPool = new CTextDrawPool();
    m_pGangZonePool = new CGangZonePool();
    m_pPlayerPool = new CPlayerPool();
    m_pVehiclePool = new CNetVehiclePool();
    m_pPickupPool = new CPickupPool();
    m_pActorPool = new CActorPool();
}

void CNetGame::SetHostName(const char* szName)
{
    StrCopy(m_szHostName, szName);
}

uint32 CNetGame::GetTime()
{
    return (uint32)RakNet::GetTime();
}

void CNetGame::Process()
{
    // starts the mission audio slot once it has loaded, opcodes 03d0, 03d1
    if (s_iSoundState == SOUND_LOADING && AudioEngine.GetMissionAudioLoadingStatus(SOUND_SLOT) == 1)
    {
        AudioEngine.PlayLoadedMissionAudio(SOUND_SLOT);
        s_iSoundState = SOUND_PLAYING;
    }
    UpdateNetwork();

    if (m_Settings.bHoldTime)
        ApplyHeldWorldTime();

    if (m_iGameState == GAMESTATE_CONNECTED)
    {
        if (m_pCustomModels && !m_pCustomModels->GetStopFlag())
        {
            m_pCustomModels->Process();
            ProcessCustomModelWait();
        }
        else
        {
            if (pDownloadWindow)
                pDownloadWindow->Hide();
            ProcessGameStuff();
        }
    }
    else
        SpawnScreen();

    if (m_iGameState == GAMESTATE_WAIT_CONNECT)
        Connect();
}

void CNetGame::ProcessGameStuff()
{
    ZoneScopedN("CNetGame::ProcessGameStuff");
    if (m_bModelWaitActive)
    {
        if (TickCount() - m_dwModelWaitTick <= 1000)
            return;
        EndCustomModelWait();
    }
    // with enter/exits disabled the shop loaded by the last one is dropped once the ped is out
    if (m_Settings.bDisableEnterExits)
    {
        CPlayerPed* pLocalPed = GetLocalPed();
        if (pLocalPed && !pLocalPed->m_pLastEntryExit && strlen(CShopping::GetShopLoaded()))
            CShopping::LoadShop("");
    }

    if (m_pPlayerPool)
        m_pPlayerPool->Process();

    if (m_pVehiclePool && dwVehiclePoolCounter > 2)
    {
        m_pVehiclePool->Process();
        dwVehiclePoolCounter = 0;
    }
    else
        dwVehiclePoolCounter++;

    if (m_pPickupPool && dwPickupPoolCounter > 5)
    {
        m_pPickupPool->Process();
        dwPickupPoolCounter = 0;
    }
    else
        dwPickupPoolCounter++;

    if (m_pMenuPool)
        m_pMenuPool->Process();
    if (m_pObjectPool)
        m_pObjectPool->Process();

    CheckpointsProcess();
    ProcessScriptCamera();
    RemoveStaleAttachedObjects();
    // scores and pings are only asked for while the scoreboard draws (GuiScoreBoardUpdate)
}

// as COMMAND_SET_TIME_OF_DAY
void CNetGame::ApplyHeldWorldTime()
{
    CClock::SetGameClock(m_Settings.byteWorldTime_Hour, m_Settings.byteWorldTime_Minute, 0);
}

void CNetGame::UpdateNetwork()
{
    ZoneScopedN("CNetGame::UpdateNetwork");
    CRpcQueue::Process();
    while (std::unique_ptr<CNetMessage> pMessage = CNetClient::Receive())
    {
        if (pMessage->bCall)
        {
            CRpcQueue::Add(std::move(pMessage));
            continue;
        }
        switch (pMessage->nId)
        {
            case ID_NET_AUTH_KEY:
                OnAuthKey(*pMessage);
                break;
            case ID_CONNECTION_ATTEMPT_FAILED:
                if (pChatWindow)
                    pChatWindow->AddDebugMessage("The server didn't respond. Retrying..");
                m_iGameState = GAMESTATE_WAIT_CONNECT;
                break;
            case ID_NO_FREE_INCOMING_CONNECTIONS:
                if (pChatWindow)
                    pChatWindow->AddDebugMessage("The server is full. Retrying...");
                m_iGameState = GAMESTATE_WAIT_CONNECT;
                break;
            case ID_DISCONNECTION_NOTIFICATION:
                CRpcQueue::Flush();
                OnDisconnected();
                break;
            case ID_CONNECTION_LOST:
                CRpcQueue::Flush();
                OnConnectionLost();
                break;
            case ID_CONNECTION_REQUEST_ACCEPTED:
                OnConnected(*pMessage);
                break;
            case ID_INITIALIZE_ENCRYPTION:
                if (pChatWindow)
                    pChatWindow->AddDebugMessage("Failed to initialize encryption.");
                break;
            case ID_CONNECTION_BANNED:
                if (pChatWindow)
                    pChatWindow->AddDebugMessage("You are banned from this server.");
                break;
            case ID_INVALID_PASSWORD:
                if (pChatWindow)
                    pChatWindow->AddDebugMessage("Wrong server password.");
                CNetClient::Disconnect(0);
                break;
            default:
                if (!CRpcQueue::KeepSync(pMessage))
                    ProcessSync(*pMessage);
                break;
        }
    }
}

void CNetGame::ProcessSync(const CNetMessage& packet)
{
    if (m_iGameState != GAMESTATE_CONNECTED || !packet.bValid)
        return;
    switch (packet.nId)
    {
        case SVehicleSync::ID:
        {
            const SVehicleSync& in = packet.Get<SVehicleSync>();
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(in.nPlayer))
            {
                CSyncRecord::Add(in.nPlayer, in.sync);
                pRemote->StoreInCarFullSyncData(&in.sync, packet.nTime, packet.nCame);
            }
            break;
        }
        case SAimSync::ID:
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(packet.Get<SAimSync>().nPlayer))
                pRemote->StoreAimSyncData(&packet.Get<SAimSync>().sync);
            break;
        case SBulletSync::ID:
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(packet.Get<SBulletSync>().nPlayer))
                pRemote->StoreBulletSyncData(&packet.Get<SBulletSync>().sync);
            break;
        case SPlayerSync::ID:
        {
            const SPlayerSync& in = packet.Get<SPlayerSync>();
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(in.nPlayer))
            {
                CSyncRecord::Add(in.nPlayer, in.sync);
                pRemote->StoreOnFootFullSyncData(&in.sync, packet.nTime, packet.nCame);
            }
            break;
        }
        case SMarkersSync::ID:
            for (const SPlayerMarker& marker : packet.Get<SMarkersSync>().markers)
            {
                CRemotePlayer* pRemote = m_pPlayerPool->GetSlotState(marker.nPlayer) ? m_pPlayerPool->GetAt(marker.nPlayer) : nullptr;
                if (!pRemote)
                    continue;
                if (marker.bActive)
                    pRemote->ShowGlobalMarker(marker.x, marker.y, marker.z);
                else
                    pRemote->HideGlobalMarker();
            }
            break;
        case SUnoccupiedSync::ID:
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(packet.Get<SUnoccupiedSync>().nPlayer))
                pRemote->StoreUnoccupiedSyncData(&packet.Get<SUnoccupiedSync>().sync);
            break;
        case STrailerSync::ID:
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(packet.Get<STrailerSync>().nPlayer))
                pRemote->StoreTrailerSyncData(&packet.Get<STrailerSync>().sync);
            break;
        case SPassengerSync::ID:
            if (CRemotePlayer* pRemote = m_pPlayerPool->GetAt(packet.Get<SPassengerSync>().nPlayer))
                pRemote->StorePassengerFullSyncData(&packet.Get<SPassengerSync>().sync, packet.nCame);
            break;
    }
}

void CNetGame::OnAuthKey(const CNetMessage& packet)
{
    if (m_iGameState < GAMESTATE_WAIT_CONNECT || m_iGameState > GAMESTATE_AWAIT_JOIN)
        return;
    // sa-mp points the camera at the spawn screen view while it builds the key
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    char szResponse[64];
    GenerateAuthKey(szResponse, packet.Get<SAuthKey>().challenge.c_str());
    CNetSend::AuthKey(szResponse);
}

// the console's nick until it's used, a server takes a name only when one joins
static std::string s_nextName;

void CNetGame::OnConnected(const CNetMessage& packet)
{
    if (!s_nextName.empty())
        m_pPlayerPool->SetLocalPlayerName(s_nextName.c_str());
    s_nextName.clear();
    const SConnectionAccepted& in = packet.Get<SConnectionAccepted>();
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Connected. Joining the game...");
    m_iGameState = GAMESTATE_AWAIT_JOIN;
    m_pPlayerPool->SetLocalPlayerID(in.nPlayer);

    // the name goes out in the server's charset, at most MAX_PLAYER_NAME bytes of it
    char szName[MAX_PLAYER_NAME + 1];
    Utf8ToServer(m_pPlayerPool->GetLocalPlayerName(), szName, sizeof(szName));
    char szGpci[101] = {0};
    // sa-mp seeds with the user files path from its 5th char
    const char* szUserDir = CFileMgr::GetUserDirectory();
    GenerateGpci(szGpci, strlen(szUserDir) > 4 ? szUserDir + 4 : szUserDir, 1001);
    CNetSend::ClientJoin(szName, in.nChallenge ^ (m_bDL ? NETGAME_VERSION_DL : NETGAME_VERSION), szGpci, m_bDL);
}

// sa-mp's ResetLocalSkills (every weapon skill back to hitman) and building removal restore
static void ResetLocalWorldChanges()
{
    for (int i = WEAPONTYPE_PISTOL_SKILL; i <= WEAPONTYPE_SNIPERRIFLE_SKILL; i++)
        CStats::StatTypesFloat[i] = 999.0f;
    RestoreRemovedBuildings();
}

void CNetGame::SetPassword(const char* szPass)
{
    // it goes out in the server's charset
    char szServerPass[256];
    Utf8ToServer(szPass, szServerPass, sizeof(szServerPass));
    CNetClient::SetPassword(szServerPass);
}

// to another server, or this one again
void CNetGame::Reconnect(const char* szHostOrIp, int iPort)
{
    if (szHostOrIp != m_szHostOrIp)
        StrCopy(m_szHostOrIp, szHostOrIp);
    m_iPort = iPort;
    m_bDL = s_customModels.Get();
    Disconnect();
    m_iGameState = GAMESTATE_WAIT_CONNECT;
}

void CNetGame::Disconnect()
{
    CNetClient::Disconnect(500);
    // the old server's
    CRpcQueue::Clear();
    LeaveServer();
    m_iGameState = GAMESTATE_NONE;
    m_dwLastConnectAttempt = 0;
}

void CNetGame::OnConnectionLost()
{
    CNetClient::Disconnect(0);
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Lost connection to the server. Reconnecting..");
    LeaveServer();
    m_iGameState = GAMESTATE_WAIT_CONNECT;
}

// what the server opened, there's nobody to answer
static void CloseServerWindows()
{
    if (pDialog && pDialog->IsActive() && pDialog->m_bServerSide)
        pDialog->Hide();
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(false);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(false);
}

void CNetGame::LeaveServer()
{
    CloseServerWindows();
    m_pPlayerPool->GetLocalPlayer()->CloseClassSelection();
    ShutdownForGameModeRestart();
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (m_pPlayerPool->GetSlotState((uint16)i))
            m_pPlayerPool->Delete((uint16)i, 0);
    AudioStreamStop();
}

void CNetGame::OnDisconnected()
{
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Server closed the connection.");
    AudioStreamStop();
    // sa-mp keeps the removed buildings and skills once the server has closed the connection
    ResetLocalWorldChanges();
    // sa-mp waits up to 2 seconds here, there's nobody to say goodbye to
    CNetClient::Disconnect(0);
}

// sa-mp tries every 3 seconds and waits as long before the first time
static CConVar<int32> s_connectInterval("cl_connect_interval", 1000, 150, 3000, "Milliseconds between the attempts to connect to a server", CVAR_SAVE);

void CNetGame::Connect()
{
    if (m_dwLastConnectAttempt == 0 || TickCount() - m_dwLastConnectAttempt >= (uint32)s_connectInterval.Get())
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Connecting to %s:%d...", m_szHostOrIp, m_iPort);
        CNetMessage::SetDL(m_bDL);
        ResetModels();
        CNetClient::Connect(m_szHostOrIp, (uint16)m_iPort);
        m_dwLastConnectAttempt = TickCount();
        m_iGameState = GAMESTATE_CONNECTING;
    }
}

void CNetGame::ResetModels()
{
    EndCustomModelWait();
    m_pCustomModels.reset();
    m_nVirtualWorld = 0;
}

CCustomModels* CNetGame::CreateCustomModels()
{
    if (!m_pCustomModels)
        m_pCustomModels = std::make_unique<CCustomModels>(m_szHostOrIp, m_iPort, m_nVirtualWorld);
    return m_pCustomModels.get();
}

void CNetGame::SetVirtualWorld(int32 nWorld)
{
    m_nVirtualWorld = nWorld;
    if (m_pCustomModels)
        m_pCustomModels->SetActiveVirtualWorld(nWorld);
    FinishWithoutModels();
}

void CNetGame::RefreshCustomModels()
{
    // sa-mp leaves the question marks
    m_pObjectPool->RefreshCustomModels();
    m_pPickupPool->RefreshCustomModels();
    m_pTextDrawPool->RefreshCustomModels();
    RefreshAttachedObjects();
}

// a server that may have models holds its objects back till it's told they're here, and streams nothing in a new world. its
// list comes before the game's init. sa-mp says nothing without one and gets no objects
void CNetGame::FinishWithoutModels()
{
    if (m_bDL && !m_pCustomModels && m_iGameState == GAMESTATE_CONNECTED)
        CNetSend::ModelsFinished();
}

void CNetGame::ProcessCustomModelWait()
{
    CPlayerPed* pPed = GetLocalPed();
    if (!m_bModelWaitActive && pPed && m_pPlayerPool->GetLocalPlayer()->IsActive() && m_pCustomModels->GetActiveVirtualWorld() && m_pCustomModels->CountMissingFiles() > 0)
    {
        m_bModelWaitActive = true;
        m_bModelWaitControllable = !pPed->m_nPhysicalFlags.bCoorsFrozenByScript;
        SetLocalControllable(false);
        pPed->SetUsesCollision(false);
        ScriptCameraRestoreFull();
    }
    if (m_bModelWaitActive)
        m_dwModelWaitTick = TickCount();
}

void CNetGame::EndCustomModelWait()
{
    if (!m_bModelWaitActive)
        return;
    m_bModelWaitActive = false;
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed || !m_pPlayerPool->GetLocalPlayer()->IsActive())
        return;
    pPed->SetUsesCollision(true);
    SetLocalControllable(m_bModelWaitControllable);
}

void CNetGame::SetPlayerControllable(bool bControllable)
{
    if (m_bModelWaitActive)
        m_bModelWaitControllable = bControllable;
    else
        SetLocalControllable(bControllable);
}

void CNetGame::SpawnScreen()
{
    CPlayerPed* pPed = GetLocalPed();
    if (pPed)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            pPed->WarpFromVehicle(CVector(1093.4f, -2036.5f, 82.7106f));
        else
            pPed->TeleportTo(CVector(1133.0504f, -2038.4034f, 69.1f));
    }
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    CWeather::ForceWeatherNow(1);
}

void CNetGame::ShutdownForGameModeRestart()
{
    // the models themselves stay, the server doesn't send them again
    EndCustomModelWait();
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        CRemotePlayer* pRemote = m_pPlayerPool->GetAt((uint16)i);
        if (pRemote)
        {
            pRemote->SetTeam(255);
            pRemote->SetState(PLAYER_STATE_NONE);
            pRemote->ResetAllSyncAttributes();
        }
    }
    CLocalPlayer* pLocal = m_pPlayerPool->GetLocalPlayer();
    pLocal->ResetData();
    pLocal->ToggleSpectating(false);
    m_iGameState = GAMESTATE_RESTARTING;
    m_pPlayerPool->DeactivateAll();
    m_pPlayerPool->Process();

    ResetVehiclePool();
    ResetActorPool();
    ResetTextDrawPool();
    ResetGangZonePool();
    ResetLabelPool();
    ResetMapIcons();
    ResetPickupPool();
    ResetObjectPool();
    ResetMenuPool();
    CheckpointsReset();

    SetDefaultSettings(&m_Settings);
    m_bZoneNames = false;
    CHud::bScriptDontDisplayAreaName = true;
    FindPlayerWanted()->SetWantedLevel(0);

    CPlayerPed* pPed = GetLocalPed();
    if (pPed)
    {
        // sa-mp's LinkToInterior(0, TRUE): 04bb, 0860 and 04e4
        CGame::currArea = 0;
        CStreaming::RemoveBuildingsNotInArea(0);
        pPed->SetAreaCode(0);
        CEntryExitManager::PlayerPutOutside(pPed);
        CColStore::RequestCollision(CVector(pPed->GetPosition().x, pPed->GetPosition().y, 0.0f), 0);
        pPed->ClearWeapons();
        pPed->NetKill();
        pPed->m_nArmour = 0.0f;
    }
    CWorld::Players[0].Score = 0;
    CWorld::Players[0].DisplayScore = 0;
    NetResetPlayerColors();
    CEntryExitManager::DisableAllEntryExits(false);
    CHud::m_ClockState = 0;
    PHYSICAL_GRAVITY = m_Settings.fGravity;
    CWeather::ForceWeatherNow(m_Settings.byteWeather);
    ApplyHeldWorldTime();
    ResetLocalWorldChanges();
    ScriptCameraRestore();
    RemoveAllAttachedObjects();
    TheCamera.PersistLookAt(false);
}

#define RESET_POOL(member, type)                                                                                                                                                   \
    delete member;                                                                                                                                                                 \
    member = new type()

void CNetGame::ResetVehiclePool()
{
    RESET_POOL(m_pVehiclePool, CNetVehiclePool);
}
void CNetGame::ResetObjectPool()
{
    RESET_POOL(m_pObjectPool, CNetObjectPool);
}
void CNetGame::ResetPickupPool()
{
    RESET_POOL(m_pPickupPool, CPickupPool);
}
void CNetGame::ResetMenuPool()
{
    RESET_POOL(m_pMenuPool, CMenuPool);
}
void CNetGame::ResetTextDrawPool()
{
    RESET_POOL(m_pTextDrawPool, CTextDrawPool);
}
void CNetGame::ResetGangZonePool()
{
    RESET_POOL(m_pGangZonePool, CGangZonePool);
}
void CNetGame::ResetLabelPool()
{
    RESET_POOL(m_pLabelPool, CLabelPool);
}
void CNetGame::ResetActorPool()
{
    RESET_POOL(m_pActorPool, CActorPool);
}

void CNetGame::ResetMapIcons()
{
    for (int i = 0; i < MAX_MAP_ICONS; i++)
        DisableMapIcon((uint8)i);
}

void CNetGame::DisableMapIcon(uint8 byteIndex)
{
    if (byteIndex >= MAX_MAP_ICONS || !m_iMapIcons[byteIndex])
        return;
    CRadar::ClearBlip(m_iMapIcons[byteIndex]);
    m_iMapIcons[byteIndex] = 0;
}

// style 0..3 map to opcodes 04ce, 02a8, 0570, 02a7 (the *_SPRITE_BLIP_FOR_* commands)
void CNetGame::SetMapIcon(uint8 byteIndex, float fX, float fY, float fZ, uint8 byteIcon, uint32 dwColor, int iStyle)
{
    if (byteIndex >= MAX_MAP_ICONS)
        return;
    DisableMapIcon(byteIndex);

    CVector vecPos(fX, fY, fZ);
    int iBlip;
    switch (iStyle)
    {
        case 1:
            iBlip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, vecPos, 5, BLIPDISPLAY_BOTH, nullptr);
            break;
        case 2:
            iBlip = CRadar::SetShortRangeCoordBlip(BLIPTYPE_CONTACT, vecPos, 2, BLIPDISPLAY_BOTH, nullptr);
            break;
        case 3:
            iBlip = CRadar::SetCoordBlip(BLIPTYPE_CONTACT, vecPos, 2, BLIPDISPLAY_BOTH, nullptr);
            break;
        default:
            iBlip = CRadar::SetShortRangeCoordBlip(BLIPTYPE_COORDS, vecPos, 5, BLIPDISPLAY_BOTH, nullptr);
            break;
    }
    CRadar::SetBlipSprite(iBlip, byteIcon);
    if (byteIcon == 0)
    {
        CRadar::ChangeBlipColour(iBlip, dwColor);
        CRadar::ChangeBlipScale(iBlip, dwColor < 1004 ? 2 : 3);
    }
    m_iMapIcons[byteIndex] = iBlip;
}

void CNetGame::UpdatePlayerScoresAndPings()
{
    if (TickCount() - m_dwLastScoreUpdate > 3000)
    {
        m_dwLastScoreUpdate = TickCount();
        CNetSend::RequestScoresPings();
    }
}

void CNetGame::ToggleNameTagStatus()
{
    m_bShowNameTagStatus = !m_bShowNameTagStatus;
    if (pChatWindow)
        pChatWindow->AddInfoMessage(m_bShowNameTagStatus ? "NameTag Player Status: ON" : "NameTag Player Status: OFF");
    if (g_pConfig)
        g_pConfig->Write("nonametagstatus", m_bShowNameTagStatus ? 0 : 1);
}

float DistanceToCamera(CEntity* pEntity)
{
    return (pEntity->GetPosition() - TheCamera.GetPosition()).Magnitude();
}

void NetSendChat(const char* szText)
{
    if (pNetGame && pNetGame->GetPlayerPool() && pNetGame->GetPlayerPool()->GetLocalPlayer())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->Say(szText);
}

void NetSendCommand(const char* szCommand)
{
    if (pNetGame && pNetGame->GetPlayerPool() && pNetGame->GetPlayerPool()->GetLocalPlayer())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->SendCommand(szCommand);
}

void NetSendRcon(const char* szCommand)
{
    if (!pNetGame)
        return;
    char szServerCommand[256 * 4 + 1];
    Utf8ToServer(szCommand, szServerCommand, sizeof(szServerCommand));
    CNetSend::Rcon(szServerCommand);
}

static void GuiDialogResponse(uint16 wDialogID, uint8 byteButton, uint16 wListItem, const char* szInput)
{
    // the input goes out in the server's charset
    char szServerInput[256];
    Utf8ToServer(szInput ? szInput : "", szServerInput, sizeof(szServerInput));
    CNetSend::DialogResponse(wDialogID, byteButton, wListItem, szServerInput);
}

static void GuiClickPlayer(uint16 wPlayerID, uint8 byteSource)
{
    CNetSend::ClickPlayer(wPlayerID, byteSource);
}

static void GuiScoreBoardUpdate()
{
    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED)
        pNetGame->UpdatePlayerScoresAndPings();
}

static void GuiClickTextDraw(uint16 wTextDrawID)
{
    CNetSend::ClickTextDraw(wTextDrawID);
}

// startup like sa-mp's launcher: -c -h host -p port -n name [-z password]; without them there's no network

static bool bNetStartupDone = false;

#define NETGAME_DEFAULT_PORT 7777

struct NetLaunchArgs
{
    bool bConnect = false;
    char szHost[256] = "";
    // utf-8 like the rest of the client's text, MAX_PLAYER_NAME characters
    char szName[MAX_PLAYER_NAME * UTF8_MAX_CHAR + 1] = "Player";
    char szPass[256] = "";
    int iPort = NETGAME_DEFAULT_PORT;
};

static void ReadCommandLine(NetLaunchArgs& args)
{
    int argc = 0;
    char** argv = GetCommandLineArgs(&argc);
    if (!argv)
        return;
    for (int i = 1; i < argc; i++)
    {
        if (argv[i][0] != '-' || !argv[i][1] || argv[i][2])
            continue;
        // -c takes no value
        if (argv[i][1] == 'c')
        {
            args.bConnect = true;
            continue;
        }
        if (i + 1 >= argc)
            break;
        // utf-8 in place of CP_ACP, the client converts its text at the network
        char szValue[256 * UTF8_MAX_CHAR];
        // one that doesn't fit is none, as the conversion failing on it was
        if (strlen(argv[i + 1]) >= sizeof(szValue))
            szValue[0] = 0;
        else
            StrCopy(szValue, argv[i + 1]);
        switch (argv[i][1])
        {
            case 'h':
                StrCopy(args.szHost, szValue);
                break;
            case 'p':
                args.iPort = atoi(szValue);
                break;
            case 'n':
                Utf8Copy(args.szName, sizeof(args.szName), szValue, MAX_PLAYER_NAME);
                break;
            case 'z':
                Utf8Copy(args.szPass, sizeof(args.szPass), szValue, 255);
                break;
            default:
                continue;
        }
        i++;
    }
}

static bool IsNetworkLaunch(const NetLaunchArgs& args)
{
    return args.bConnect && args.szHost[0] && args.szName[0];
}

bool NetIsNetworkLaunch()
{
    static int s_iNetwork = -1;
    if (s_iNetwork < 0)
    {
        NetLaunchArgs args;
        ReadCommandLine(args);
        s_iNetwork = IsNetworkLaunch(args);
    }
    return s_iNetwork != 0;
}

bool NetCheckClientFiles()
{
    static const char* s_aszFiles[] = {
        "sampgui.png",   "mouse.png",     "gtaweap3.ttf",    "sampaux3.ttf",    "samp.saa",          "SAMP/SAMP.img",   "SAMP/SAMPCOL.img",
        "SAMP/SAMP.ide", "SAMP/SAMP.ipl", "SAMP/CUSTOM.ide", "SAMP/custom.img", "SAMP/blanktex.txd", "SAMP/samaps.txd",
    };
    char szMissing[512] = "";
    for (const char* szFile : s_aszFiles)
    {
        // an image can be compressed
        if (PathExists(szFile) || PathExists((std::string(szFile) + ".zst").c_str()))
            continue;
        StrCat(szMissing, szFile);
        StrCat(szMissing, "\n");
    }
    if (!szMissing[0])
        return true;
    char szText[640];
    snprintf(szText, sizeof(szText), "These files are missing from the game folder:\n\n%s", szMissing);
    ShowMessageBox("SA-MP", szText, MESSAGEBOX_ERROR);
    return false;
}

bool CNetGame::ms_bStatsLocked;

void NetGameStartup()
{
    bNetStartupDone = true;
    NetLaunchArgs args;
    ReadCommandLine(args);
    // sa-mp's CGame::SetMaxStats: the vehicle and weapon skill cheats, then the stats stay locked
    static const uint16 aVehicleStats[] = {160, 223, 229, 230};
    for (uint16 stat : aVehicleStats)
        CStats::SetStatValue(stat, 1000.0f);
    for (uint16 stat = WEAPONTYPE_PISTOL_SKILL; stat <= WEAPONTYPE_SNIPERRIFLE_SKILL; stat++)
        CStats::SetStatValue(stat, 1000.0f);
    CNetGame::ms_bStatsLocked = true;
    if (!IsNetworkLaunch(args))
    {
        OfflineStartup();
        return;
    }
    // the gui must exist before the first rpc lands in the chat window
    GuiInitialise();
    pDialog->SetResponseHandler(GuiDialogResponse);
    pScoreBoard->m_pClickProc = GuiClickPlayer;
    pScoreBoard->m_pUpdateProc = GuiScoreBoardUpdate;
    pTextDrawSelection->SetClickHandler(GuiClickTextDraw);
    pNetGame = new CNetGame(args.szHost, args.iPort, args.szName, args.szPass);
}

// the console's connect, disconnect and reconnect wait for the network's step: they delete what the frame that runs them
// may still draw, and autoexec.cfg runs before there's a CNetGame
static std::function<void()> s_pRequest;

static bool CheckNetwork()
{
    if (NetIsNetworkLaunch())
        return true;
    CLog::Print("! there's no network in single player, start the game with -c -h <host> -p <port> -n <name>");
    return false;
}

static void RequestConnection(std::function<void()> pRequest)
{
    if (CheckNetwork())
        s_pRequest = std::move(pRequest);
}

static void CmdConnect(const char* params)
{
    const std::string line = params;
    const size_t space = line.find(' ');
    const std::string address = line.substr(0, space);
    const size_t colon = address.find(':');
    const std::string host = address.substr(0, colon);
    const int port = colon == std::string::npos ? NETGAME_DEFAULT_PORT : atoi(address.c_str() + colon + 1);
    if (host.empty() || port <= 0 || port > 65535)
    {
        CLog::Print("! connect where? connect <host>[:port] [password]");
        return;
    }
    const std::string password = space == std::string::npos ? std::string() : CConsole::Unquote(line.substr(line.find_first_not_of(' ', space)));
    RequestConnection([host, port, password] {
        // none if there's none, the last server's isn't for this one
        pNetGame->SetPassword(password.c_str());
        pNetGame->Reconnect(host.c_str(), port);
    });
}

static void CmdDisconnect(const char*)
{
    RequestConnection([] {
        if (pNetGame->GetGameState() == GAMESTATE_NONE)
            return;
        pNetGame->Disconnect();
        pChatWindow->AddDebugMessage("Disconnected.");
    });
}

static void CmdReconnect(const char*)
{
    RequestConnection([] { pNetGame->Reconnect(pNetGame->GetHostOrIp(), pNetGame->GetPort()); });
}

static void CmdNick(const char* params)
{
    if (!CheckNetwork())
        return;
    const std::string name = CConsole::Unquote(params);
    // which letters a name may have is the server's, it tells when it doesn't like one
    if (!name.empty() && (name.size() < 3 || name.size() > MAX_PLAYER_NAME || name.find(' ') != std::string::npos))
    {
        CLog::Print("! a nick has 3 to %d characters and no spaces", MAX_PLAYER_NAME);
        return;
    }
    if (!name.empty())
        s_nextName = name;
    if (!s_nextName.empty())
        CLog::Print("nick = %s (from the next connection, reconnect does it now)", s_nextName.c_str());
    else if (pNetGame)
        CLog::Print("nick = %s", pNetGame->GetPlayerPool()->GetLocalPlayerName());
}

void NetInitCommands()
{
    CConsole::AddCommand("nick", "show your name, or set it for the next connection: nick <name>", CmdNick, true);
    CConsole::AddCommand("connect", "go to a server: connect <host>[:port] [password]", CmdConnect, true);
    CConsole::AddCommand("disconnect", "leave the server", CmdDisconnect, true);
    CConsole::AddCommand("reconnect", "leave the server and join it again", CmdReconnect, true);
}

void NetGameProcess()
{
    ZoneScopedN("NetGameProcess");
    if (!bNetStartupDone)
        NetGameStartup();
    if (s_pRequest && pNetGame)
    {
        s_pRequest();
        s_pRequest = nullptr;
    }
    if (pNetGame)
        pNetGame->Process();
    else
        OfflineProcess();
}

// sa-mp's hook after CWorld::ProcessPedsAfterPreRender (CPlayerPool::ProcessPlayerPosesAndAccessories): the poses and
// the attached objects on the bones as they're rendered
void NetGameProcessPedsAfterPreRender()
{
    ZoneScopedN("NetGameProcessPedsAfterPreRender");
    if (!pNetGame)
        return;
    ProcessPedPoses();
    ProcessAttachedObjects();
}

// sa-mp's Present hook: right click in the pause menu while a waypoint exists sends the waypoint, ground z + 2
static void NetProcessMapClick()
{
    // the click is read every frame, so one from before the map was opened isn't taken for one on it
    const bool bClicked = (AsyncKeyState(VK_RBUTTON) & 1) != 0;
    if (!bClicked || !FrontEndMenuManager.m_bMenuActive || !pNetGame || !FrontEndMenuManager.waypoint_blip)
        return;
    // sa-mp tests DrawStandardMenus's static background kind, 0 only on the map screen
    if (!FrontEndMenuManager.IsOnMapScreen())
        return;
    // the menu's own waypoint blip. sa-mp scans for the last blip with its flags, which other players' global
    // markers and the checkpoint's blip have too, so it could send one of those
    const int iFound = CRadar::GetActualBlipArrayIndex(FrontEndMenuManager.waypoint_blip);
    if (iFound < 0)
        return;
    float fX = CRadar::ms_RadarTrace[iFound].position.x;
    float fY = CRadar::ms_RadarTrace[iFound].position.y;
    float fZ = CWorld::FindGroundZForCoord(fX, fY) + 2.0f;
    CNetSend::MapMarker(CVector(fX, fY, fZ));
}

// sa-mp's Present hook, every frame, the menu's too
void NetGameProcessFrame()
{
    ZoneScopedN("NetGameProcessFrame");
    NetProcessMapClick();
    // sa-mp's stream thread mutes it in the menu, which the network's step doesn't run in
    if (pNetGame)
        AudioStreamProcess();
}

void NetGameShutdown()
{
    delete pNetGame;
    pNetGame = nullptr;
    bNetStartupDone = false;
    ObjectMaterialsShutdown();
    GuiShutdown();
}

// sa-mp's CNetStats::Draw up to the streaming memory: rates, pools, send rate
bool NetGetStatsHeader(char* buffer, int size)
{
    if (size <= 0)
        return false;
    buffer[0] = 0;
    // sa-mp's CNetStats::Draw skips the stats until connected
    RakNetStatisticsStruct stats;
    if (!pNetGame || !CNetClient::GetStatistics(stats))
        return false;

    // bytes a second, sampled once a second
    static uint32 s_dwLastTick, s_dwLastReceived, s_dwLastSent, s_dwDownload, s_dwUpload;
    if (TickCount() - s_dwLastTick > 1000)
    {
        s_dwLastTick = TickCount();
        uint32 dwReceived = (uint32)(stats.bitsReceived >> 3);
        uint32 dwSent = (uint32)(stats.totalBitsSent >> 3);
        s_dwDownload = dwReceived - s_dwLastReceived;
        s_dwUpload = dwSent - s_dwLastSent;
        s_dwLastReceived = dwReceived;
        s_dwLastSent = dwSent;
    }
    char line[512];
    snprintf(line, sizeof(line), "Download Rate: %.2f KB/s\nUpload Rate: %.2f KB/s\n", s_dwDownload / 1024.0, s_dwUpload / 1024.0);
    StrCat(buffer, size, line);

    CNetVehiclePool* pVehicles = pNetGame->GetVehiclePool();
    if (pVehicles)
    {
        uint32 dwVehicles = 0, dwModels = 0, dwModelsLoaded = 0, dwObjects = 0, dwFreeIDEs = 0;
        uint8 aModelCounts[212] = {};
        for (uint16 i = 0; i < MAX_VEHICLES; i++)
        {
            CVehicle* pVehicle = pVehicles->GetAt(i);
            if (!pVehicles->GetSlotState(i))
                continue;
            dwVehicles++;
            if (pVehicle)
            {
                int iModel = pVehicle->GetModelIndex() - 400;
                if (iModel >= 0 && iModel < 212)
                    aModelCounts[iModel]++;
            }
        }
        for (int i = 0; i < 212; i++)
        {
            if (aModelCounts[i])
                dwModels++;
            // sa-mp counts the vehicles' streaming entries that are in a list, here the loaded ones
            if (i < 211 && CStreaming::HasModelLoaded(400 + i))
                dwModelsLoaded++;
        }
        CNetObjectPool* pObjects = pNetGame->GetObjectPool();
        if (pObjects)
        {
            for (uint16 i = 0; i < MAX_OBJECTS; i++)
            {
                if (pObjects->GetSlotState(i))
                    dwObjects++;
            }
        }
        // the model slots from 1000 that have no model info
        for (int i = 1000; i < NUM_STOCK_MODEL_INFOS; i++)
        {
            if (!CModelInfo::GetModelInfo(i))
                dwFreeIDEs++;
        }
        // sa-mp's shot compensation mode: 0 and 1 for the server's lag comp 1 and 2, otherwise 2
        int iLagComp = pNetGame->GetSettings()->iLagCompensation;
        uint32 dwShotComp = iLagComp == 1 ? 0 : iLagComp == 2 ? 1 : 2;
        snprintf(line, sizeof(line),
                 "Vehicles: %u\nVehicle Models: %u\nVehicle Models Loaded: %u\nRWObjects: %u\nPedSlotsUsed: %u\nObjectSlotsUsed: %u\nShotCompMode: %u\nFreeIDEs: %u\n", dwVehicles,
                 dwModels, dwModelsLoaded, (uint32)gBuildings, (uint32)CountUsedPlayerSlots(), dwObjects, dwShotComp, dwFreeIDEs);
        StrCat(buffer, size, line);
    }

    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    CPlayerPed* pPed = pLocal ? pLocal->GetPed() : nullptr;
    if (pPed)
    {
        if (!pPed->IsInVehicle())
            snprintf(line, sizeof(line), "OnFoot Send Rate: %u\n", (uint32)pLocal->GetOptimumOnFootSendRate());
        else
            snprintf(line, sizeof(line), "InCar Send Rate: %u\n", (uint32)pLocal->GetOptimumInCarSendRate());
        StrCat(buffer, size, line);
    }

    if (CStreaming::GetMemoryUsed() && CStreaming::ms_memoryAvailable)
    {
        snprintf(line, sizeof(line), "Streaming Mem: %uMB Total: %uMB System: %uMB\n", (uint32)CStreaming::GetMemoryUsed() >> 20, CStreaming::ms_memoryAvailable >> 20,
                 (uint32_t)SDL_GetSystemRAM());
        StrCat(buffer, size, line);
    }
    return true;
}

// raknet's own counters at sa-mp's verbosity
bool NetRequestServerStats()
{
    if (!pNetGame || !CNetClient::IsConnected() || pNetGame->GetGameState() != GAMESTATE_CONNECTED)
        return false;
    return CNetSend::RequestStatistics();
}

void NetGetStatisticsString(char* buffer, int size)
{
    if (size <= 0)
        return;
    buffer[0] = 0;
    RakNetStatisticsStruct stats;
    if (!pNetGame || !CNetClient::GetStatistics(stats))
        return;
    // StatisticsToString has no size parameter
    static char szBuf[16384];
    StatisticsToString(&stats, szBuf, 4);
    StrCopy(buffer, size, szBuf);
}

bool CNetGame::ms_bOutdoorAmbienceDisabled;

void NetPlaySound(int iSound, const CVector& vecPos)
{
    CVector vecSound = vecPos;
    if (iSound == 0)
    {
        // opcode 040d
        if (s_iSoundState != SOUND_NONE)
        {
            AudioEngine.ClearMissionAudio(SOUND_SLOT);
            s_iSoundState = SOUND_NONE;
        }
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
        CNetGame::ms_bOutdoorAmbienceDisabled = false;
    }
    else if (iSound == 1)
    {
        // sa-mp: read by the weather audio's UpdateParameters hook
        CNetGame::ms_bOutdoorAmbienceDisabled = true;
    }
    else if (iSound < 1000)
        AEAmbienceTrackManager.PlaySpecialMissionAmbienceTrack(iSound);
    else if (iSound < 2000)
        AudioEngine.ReportMissionAudioEvent((uint16)iSound, vecSound);            // opcode 018c
    else
    {
        // opcodes 040d, 03cf, 03d7
        AudioEngine.ClearMissionAudio(SOUND_SLOT);
        AudioEngine.PreloadMissionAudio(SOUND_SLOT, (tAudioEvent)iSound);
        AudioEngine.SetMissionAudioPosition(SOUND_SLOT, vecSound);
        s_iSoundState = SOUND_LOADING;
    }
}
