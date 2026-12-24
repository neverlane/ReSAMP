#include "NetGame.h"

#include "../App/Input/Keyboard.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioStream.h"
#include "../Audio/Radio/AEAmbienceTrackManager.h"
#include "../Collision/ColStore.h"
#include "../Core/Archive/ArchiveFiles.h"
#include "../Core/Charset.h"
#include "../Core/FileMgr.h"
#include "../Core/Platform/platform.h"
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
#include "RakHook.h"
#include "RemotePlayer.h"
#include "ScriptRPC.h"

#include <GetTime.h>
#include <PacketEnumerations.h>
#include <RakNetStatistics.h>
#include <RakNetworkFactory.h>
#include <SHA1.h>
#include <SocketLayer.h>
#include <tracy/Tracy.hpp>

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

CNetGame* pNetGame = nullptr;

static int iRPC_ClientJoin = 25;
static int iRPC_UpdateScoresPingsIPs = 155;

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

CNetGame::CNetGame(const char* szHostOrIp, int iPort, const char* szPlayerName, const char* szPass)
{
    CCarMod::ms_EventHandler = NetCarModEvent;
    SetDefaultSettings(&m_Settings);
    memset(m_szHostName, 0, sizeof(m_szHostName));
    memset(m_szHostOrIp, 0, sizeof(m_szHostOrIp));
    StrCopy(m_szHostName, "SA-MP");
    StrCopy(m_szHostOrIp, szHostOrIp);
    m_iPort = iPort;

    // the scripts' raknet hooks go in front
    m_pRakClient = RakHookCreate(RakNetworkFactory::GetRakClientInterface());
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

    SocketLayer::Instance()->SetDatagramPort((unsigned short)iPort);
    RegisterRPCs(m_pRakClient);
    RegisterScriptRPCs(m_pRakClient);
    // the password goes out in the server's charset
    char szServerPass[256];
    Utf8ToServer(szPass, szServerPass, sizeof(szServerPass));
    m_pRakClient->SetPassword(szServerPass);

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
    m_dwLastConnectAttempt = TickCount();
    m_dwLastScoreUpdate = 0;
    m_iGameState = GAMESTATE_WAIT_CONNECT;
    m_bLanMode = false;

    if (pChatWindow)
        pChatWindow->AddDebugMessage("{FFFFFF}SA-MP {B9C9BF}" NETGAME_CLIENT_VERSION_STRING " {FFFFFF}Started");
}

CNetGame::~CNetGame()
{
    CCarMod::ms_EventHandler = nullptr;
    AudioStreamStop();
    m_pRakClient->Disconnect(0, 0);
    UnRegisterRPCs(m_pRakClient);
    UnRegisterScriptRPCs(m_pRakClient);
    RakNetworkFactory::DestroyRakClientInterface(RakHookDestroy(m_pRakClient));
    m_pRakClient = nullptr;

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
    if (!m_pRakClient)
        return;

    if (m_Settings.bHoldTime)
        ApplyHeldWorldTime();

    if (m_iGameState == GAMESTATE_CONNECTED)
        ProcessGameStuff();
    else
        SpawnScreen();

    if (m_iGameState == GAMESTATE_WAIT_CONNECT)
        Connect();
}

void CNetGame::ProcessGameStuff()
{
    ZoneScopedN("CNetGame::ProcessGameStuff");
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
    if (!m_pRakClient)
        return;
    Packet* p;
    while ((p = m_pRakClient->Receive()) != nullptr)
    {
        uint8 id = p->data[0];
        if (id == ID_NET_TIMESTAMP && p->length > 5)
            id = p->data[5];
        switch (id)
        {
            case ID_NET_AUTH_KEY:
                Packet_AuthKey(p);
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
                Packet_DisconnectionNotification(p);
                break;
            case ID_CONNECTION_LOST:
                Packet_ConnectionLost(p);
                break;
            case ID_CONNECTION_REQUEST_ACCEPTED:
                Packet_ConnectionSucceeded(p);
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
                m_pRakClient->Disconnect(0, 0);
                break;
            case ID_NET_VEHICLE_SYNC:
                Packet_VehicleSync(p);
                break;
            case ID_NET_AIM_SYNC:
                Packet_AimSync(p);
                break;
            case ID_NET_BULLET_SYNC:
                Packet_BulletSync(p);
                break;
            case ID_NET_PLAYER_SYNC:
                Packet_PlayerSync(p);
                break;
            case ID_NET_MARKERS_SYNC:
                Packet_MarkersSync(p);
                break;
            case ID_NET_UNOCCUPIED_SYNC:
                Packet_UnoccupiedSync(p);
                break;
            case ID_NET_TRAILER_SYNC:
                Packet_TrailerSync(p);
                break;
            case ID_NET_PASSENGER_SYNC:
                Packet_PassengerSync(p);
                break;
        }
        m_pRakClient->DeallocatePacket(p);
        if (!m_pRakClient)
            break;
    }
}

void CNetGame::Packet_AuthKey(Packet* p)
{
    if (m_iGameState < GAMESTATE_WAIT_CONNECT || m_iGameState > GAMESTATE_AWAIT_JOIN)
        return;
    RakNet::BitStream bsIn(p->data, p->length, false);
    uint8 byteId = 0, byteLen = 0;
    char szChallenge[260], szResponse[64];
    bsIn.Read(byteId);
    bsIn.Read(byteLen);
    bsIn.Read(szChallenge, byteLen);
    szChallenge[byteLen] = 0;

    // sa-mp points the camera at the spawn screen view while it builds the key
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    GenerateAuthKey(szResponse, szChallenge);

    uint8 byteRespLen = (uint8)strlen(szResponse);
    RakNet::BitStream bsOut;
    bsOut.Write((uint8)ID_NET_AUTH_KEY);
    bsOut.Write(byteRespLen);
    bsOut.Write(szResponse, byteRespLen);
    m_pRakClient->Send(&bsOut, SYSTEM_PRIORITY, RELIABLE, 0);
}

void CNetGame::Packet_ConnectionSucceeded(Packet* p)
{
    RakNet::BitStream bsIn(p->data, p->length, true);
    uint8 byteId = 0;
    uint32 dwAddr = 0, dwChallenge = 0;
    uint16 wPort = 0, wPlayerID = 0;
    bsIn.Read(byteId);
    bsIn.Read(dwAddr);
    bsIn.Read(wPort);
    bsIn.Read(wPlayerID);
    bsIn.Read(dwChallenge);
    dwChallenge ^= NETGAME_VERSION;

    if (pChatWindow)
        pChatWindow->AddDebugMessage("Connected. Joining the game...");
    m_iGameState = GAMESTATE_AWAIT_JOIN;
    m_pPlayerPool->SetLocalPlayerID(wPlayerID);

    // the name goes out in the server's charset, at most MAX_PLAYER_NAME bytes of it
    char szName[MAX_PLAYER_NAME + 1];
    Utf8ToServer(m_pPlayerPool->GetLocalPlayerName(), szName, sizeof(szName));
    char szGpci[101] = {0};
    // sa-mp seeds with the user files path from its 5th char
    const char* szUserDir = CFileMgr::GetUserDirectory();
    GenerateGpci(szGpci, strlen(szUserDir) > 4 ? szUserDir + 4 : szUserDir, 1001);

    RakNet::BitStream bsOut;
    bsOut.Write((uint32)NETGAME_VERSION);
    bsOut.Write((uint8)1);
    uint8 byteNameLen = (uint8)strlen(szName);
    bsOut.Write(byteNameLen);
    bsOut.Write(szName, byteNameLen);
    bsOut.Write(dwChallenge);
    uint8 byteGpciLen = (uint8)strlen(szGpci);
    bsOut.Write(byteGpciLen);
    bsOut.Write(szGpci, byteGpciLen);
    const uint8 byteVerLen = (uint8)strlen(NETGAME_CLIENT_VERSION_STRING);
    bsOut.Write(byteVerLen);
    bsOut.Write(NETGAME_CLIENT_VERSION_STRING, byteVerLen);
    bsOut.Write(dwChallenge);
    m_pRakClient->RPC(&iRPC_ClientJoin, &bsOut, HIGH_PRIORITY, RELIABLE, 0, false);
}

// sa-mp's ResetLocalSkills (every weapon skill back to hitman) and building removal restore
static void ResetLocalWorldChanges()
{
    for (int i = WEAPONTYPE_PISTOL_SKILL; i <= WEAPONTYPE_SNIPERRIFLE_SKILL; i++)
        CStats::StatTypesFloat[i] = 999.0f;
    RestoreRemovedBuildings();
}

// to another server, or this one again
void CNetGame::Reconnect(const char* szHostOrIp, int iPort)
{
    StrCopy(m_szHostOrIp, szHostOrIp);
    m_iPort = iPort;
    m_pRakClient->Disconnect(500, 0);
    ShutdownForGameModeRestart();
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (m_pPlayerPool->GetSlotState((uint16)i))
            m_pPlayerPool->Delete((uint16)i, 0);
    AudioStreamStop();
    m_iGameState = GAMESTATE_WAIT_CONNECT;
}

void CNetGame::Packet_ConnectionLost(Packet* p)
{
    (void)p;
    m_pRakClient->Disconnect(0, 0);
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Lost connection to the server. Reconnecting..");
    ShutdownForGameModeRestart();
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (m_pPlayerPool->GetSlotState((uint16)i))
            m_pPlayerPool->Delete((uint16)i, 0);
    AudioStreamStop();
    m_iGameState = GAMESTATE_WAIT_CONNECT;
}

void CNetGame::Packet_DisconnectionNotification(Packet* p)
{
    (void)p;
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Server closed the connection.");
    AudioStreamStop();
    // sa-mp keeps the removed buildings and skills once the server has closed the connection
    ResetLocalWorldChanges();
    m_pRakClient->Disconnect(2000, 0);
}

// compressed sync reads shared by onfoot and incar
static void ReadHealthArmour(RakNet::BitStream* bs, uint8* pHealth, uint8* pArmour)
{
    uint8 byteHA = 0;
    bs->Read(byteHA);
    uint8 a = byteHA & 15, h = byteHA >> 4;
    *pArmour = a == 15 ? 100 : a * 7;
    *pHealth = h == 15 ? 100 : h * 7;
}

void CNetGame::Packet_PlayerSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    ONFOOT_SYNC_DATA ofSync;
    memset(&ofSync, 0, sizeof(ofSync));
    uint8 byteId = 0;
    uint32 dwTime = 0;
    uint16 wPlayerID = 0;
    bool bPresent = false;

    if (p->data[0] == ID_NET_TIMESTAMP)
    {
        bs.Read(byteId);
        bs.Read(dwTime);
    }
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.lrAnalog);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.udAnalog);
    bs.Read(ofSync.wKeys);
    bs.Read((char*)&ofSync.vecPos, sizeof(CVector));
    NetReadNormQuat(&bs, &ofSync.quat);
    ReadHealthArmour(&bs, &ofSync.byteHealth, &ofSync.byteArmour);
    uint8 byteWeapon = 0;
    bs.Read(byteWeapon);
    ofSync.byteCurrentWeapon = (ofSync.byteCurrentWeapon & 0xc0) | (byteWeapon & 0x3f);
    bs.Read(ofSync.byteSpecialAction);
    NetReadVector(&bs, &ofSync.vecMoveSpeed);
    bs.Read(bPresent);
    if (bPresent)
    {
        bs.Read(ofSync.wSurfInfo);
        bs.Read((char*)&ofSync.vecSurfOffsets, sizeof(CVector));
    }
    else
        ofSync.wSurfInfo = INVALID_VEHICLE_ID;
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.iCurrentAnimationID);

    if (!IsFinite(ofSync.vecPos, ofSync.vecMoveSpeed, ofSync.vecSurfOffsets))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreOnFootFullSyncData(&ofSync, dwTime);
}

void CNetGame::Packet_VehicleSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    INCAR_SYNC_DATA icSync;
    memset(&icSync, 0, sizeof(icSync));
    uint8 byteId = 0;
    uint32 dwTime = 0;
    uint16 wPlayerID = 0, wVehicleHealth = 0;
    bool bPresent = false;

    if (p->data[0] == ID_NET_TIMESTAMP)
    {
        bs.Read(byteId);
        bs.Read(dwTime);
    }
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read(icSync.VehicleID);
    bs.Read(icSync.lrAnalog);
    bs.Read(icSync.udAnalog);
    bs.Read(icSync.wKeys);
    NetReadNormQuat(&bs, &icSync.quat);
    bs.Read((char*)&icSync.vecPos, sizeof(CVector));
    NetReadVector(&bs, &icSync.vecMoveSpeed);
    bs.Read(wVehicleHealth);
    icSync.fCarHealth = (float)wVehicleHealth;
    ReadHealthArmour(&bs, &icSync.bytePlayerHealth, &icSync.bytePlayerArmour);
    uint8 byteWeapon = 0;
    bs.Read(byteWeapon);
    icSync.byteCurrentWeapon = (icSync.byteCurrentWeapon & 0xc0) | (byteWeapon & 0x3f);
    bs.Read(bPresent);
    if (bPresent)
        icSync.byteSirenOn = 1;
    bs.Read(bPresent);
    if (bPresent)
        icSync.byteLandingGearState = 1;
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(icSync.fTrainSpeed);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(icSync.TrailerID);

    // the train speed is checked where it's used, other vehicles send it as ints
    if (!IsFinite(icSync.vecPos, icSync.vecMoveSpeed))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreInCarFullSyncData(&icSync, dwTime);
}

void CNetGame::Packet_PassengerSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    PASSENGER_SYNC_DATA psSync;
    uint8 byteId = 0;
    uint16 wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char*)&psSync, sizeof(psSync));
    if (!IsFinite(psSync.vecPos))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StorePassengerFullSyncData(&psSync);
}

void CNetGame::Packet_AimSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    AIM_SYNC_DATA aimSync;
    uint8 byteId = 0;
    uint16 wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char*)&aimSync, sizeof(aimSync));
    if (!IsFinite(aimSync.vecAimf1, aimSync.vecAimPos, aimSync.fAimZ))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreAimSyncData(&aimSync);
}

void CNetGame::Packet_BulletSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    BULLET_SYNC_DATA btSync;
    uint8 byteId = 0;
    uint16 wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char*)&btSync, sizeof(btSync));
    if (!IsFinite(btSync.vecOrigin, btSync.vecHitPos, btSync.vecOffsets))
        return;
    if (!m_pPlayerPool->GetSlotState(wPlayerID))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreBulletSyncData(&btSync);
}

void CNetGame::Packet_UnoccupiedSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    UNOCCUPIED_SYNC_DATA unocSync;
    memset(&unocSync, 0, sizeof(unocSync));
    uint8 byteId = 0;
    uint16 wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char*)&unocSync, sizeof(unocSync));
    if (!IsFinite(unocSync.vecRoll, unocSync.vecDirection, unocSync.vecPos, unocSync.vecMoveSpeed, unocSync.vecTurnSpeed, unocSync.fHealth))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreUnoccupiedSyncData(&unocSync);
}

void CNetGame::Packet_TrailerSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    TRAILER_SYNC_DATA trSync;
    uint8 byteId = 0;
    uint16 wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char*)&trSync, sizeof(trSync));
    if (!IsFinite(trSync.vecPos, trSync.quat, trSync.vecMoveSpeed, trSync.vecTurnSpeed))
        return;
    CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreTrailerSyncData(&trSync);
}

void CNetGame::Packet_MarkersSync(Packet* p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    uint8 byteId = 0;
    uint32 dwCount = 0;
    bs.Read(byteId);
    bs.Read(dwCount);
    for (uint32 i = 0; i < dwCount; i++)
    {
        uint16 wPlayerID = 0;
        bool bActive = false;
        short x = 0, y = 0, z = 0;
        bs.Read(wPlayerID);
        bs.Read(bActive);
        if (bActive)
        {
            bs.Read(x);
            bs.Read(y);
            bs.Read(z);
        }
        if (m_pPlayerPool->GetSlotState(wPlayerID))
        {
            CRemotePlayer* pRemote = m_pPlayerPool->GetAt(wPlayerID);
            if (!pRemote)
                continue;
            if (bActive)
                pRemote->ShowGlobalMarker(x, y, z);
            else
                pRemote->HideGlobalMarker();
        }
    }
}

void CNetGame::Connect()
{
    if (TickCount() - m_dwLastConnectAttempt > 3000)
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Connecting to %s:%d...", m_szHostOrIp, m_iPort);
        m_pRakClient->Connect(m_szHostOrIp, (unsigned short)m_iPort, 0, 0, 2);
        m_dwLastConnectAttempt = TickCount();
        m_iGameState = GAMESTATE_CONNECTING;
    }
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
    // as COMMAND_SET_FIXED_CAMERA_POSITION and COMMAND_POINT_CAMERA_AT_POINT
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    CWeather::ForceWeatherNow(1);
}

void CNetGame::ShutdownForGameModeRestart()
{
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

    if (pChatWindow)
        pChatWindow->AddInfoMessage("The server is restarting..");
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

// as COMMAND_REMOVE_BLIP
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
        // as COMMAND_CHANGE_BLIP_COLOUR and COMMAND_CHANGE_BLIP_SCALE (0165, 0168)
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
        RakNet::BitStream bs;
        m_pRakClient->RPC(&iRPC_UpdateScoresPingsIPs, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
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

// bitstream helpers

void NetReadNormQuat(RakNet::BitStream* bs, CGameQuaternion* q)
{
    bool bW, bX, bY, bZ;
    unsigned short cx = 0, cy = 0, cz = 0;
    bs->Read(bW);
    bs->Read(bX);
    bs->Read(bY);
    bs->Read(bZ);
    bs->Read(cx);
    bs->Read(cy);
    bs->Read(cz);
    q->x = (float)(cx * (1.0 / 65535.0));
    q->y = (float)(cy * (1.0 / 65535.0));
    q->z = (float)(cz * (1.0 / 65535.0));
    if (bX)
        q->x = -q->x;
    if (bY)
        q->y = -q->y;
    if (bZ)
        q->z = -q->z;
    double r = 1.0 - (double)q->x * q->x - (double)q->y * q->y - (double)q->z * q->z;
    if (r < 0.0)
        r = 0.0;
    q->w = (float)sqrt(r);
    if (bW)
        q->w = -q->w;
}

void NetReadVector(RakNet::BitStream* bs, CVector* v)
{
    float fMagnitude = 0.0f;
    bs->Read(fMagnitude);
    // negated compare so a nan magnitude also reads as zero
    if (!(fMagnitude > 0.00001f))
    {
        v->x = v->y = v->z = 0.0f;
        return;
    }
    unsigned short cx = 0, cy = 0, cz = 0;
    bs->Read(cx);
    bs->Read(cy);
    bs->Read(cz);
    v->x = ((float)cx * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    v->y = ((float)cy * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    v->z = ((float)cz * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
}

float DistanceToCamera(CEntity* pEntity)
{
    return (pEntity->GetPosition() - TheCamera.GetPosition()).Magnitude();
}

// gui input box entry points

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
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    char szServerCommand[256 * 4 + 1];
    Utf8ToServer(szCommand, szServerCommand, sizeof(szServerCommand));
    RakNet::BitStream bs;
    bs.Write((uint8)ID_NET_RCON_COMMAND);
    uint32 dwLen = (uint32)strlen(szServerCommand);
    bs.Write(dwLen);
    bs.Write(szServerCommand, dwLen);
    pNetGame->GetRakClient()->Send(&bs, HIGH_PRIORITY, RELIABLE, 0);
}

// gui callbacks, each sends its rpc

static void GuiDialogResponse(uint16 wDialogID, uint8 byteButton, uint16 wListItem, const char* szInput)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    // the input goes out in the server's charset
    char szServerInput[256];
    Utf8ToServer(szInput ? szInput : "", szServerInput, sizeof(szServerInput));
    uint8 byteLen = (uint8)(std::min)(strlen(szServerInput), (size_t)255);
    RakNet::BitStream bs;
    bs.Write(wDialogID);
    bs.Write(byteButton);
    bs.Write(wListItem);
    bs.Write(byteLen);
    bs.Write(szServerInput, byteLen);
    pNetGame->GetRakClient()->RPC(&RPC_DialogResponse, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

static void GuiClickPlayer(uint16 wPlayerID, uint8 byteSource)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    RakNet::BitStream bs;
    bs.Write(wPlayerID);
    bs.Write(byteSource);
    pNetGame->GetRakClient()->RPC(&RPC_ClickPlayer, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

static void GuiScoreBoardUpdate()
{
    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED)
        pNetGame->UpdatePlayerScoresAndPings();
}

static void GuiClickTextDraw(uint16 wTextDrawID)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    RakNet::BitStream bs;
    bs.Write(wTextDrawID);
    pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

// startup like sa-mp's launcher: -c -h host -p port -n name [-z password]; without them there's no network

static bool bNetStartupDone = false;

struct NetLaunchArgs
{
    bool bConnect = false;
    char szHost[256] = "";
    // utf-8 like the rest of the client's text, MAX_PLAYER_NAME characters
    char szName[MAX_PLAYER_NAME * UTF8_MAX_CHAR + 1] = "Player";
    char szPass[256] = "";
    int iPort = 7777;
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

void NetGameProcess()
{
    ZoneScopedN("NetGameProcess");
    if (!bNetStartupDone)
        NetGameStartup();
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
    if (!bClicked || !FrontEndMenuManager.m_field5c || !pNetGame || !FrontEndMenuManager.m_field2c)
        return;
    // sa-mp tests DrawStandardMenus's static background kind, 0 only on the map screen
    if (!FrontEndMenuManager.IsOnMapScreen())
        return;
    // the menu's own waypoint blip. sa-mp scans for the last blip with its flags, which other players' global
    // markers and the checkpoint's blip have too, so it could send one of those
    const int iFound = CRadar::GetActualBlipArrayIndex(FrontEndMenuManager.m_field2c);
    if (iFound < 0)
        return;
    float fX = CRadar::ms_RadarTrace[iFound].position.x;
    float fY = CRadar::ms_RadarTrace[iFound].position.y;
    float fZ = CWorld::FindGroundZForCoord(fX, fY) + 2.0f;
    RakNet::BitStream bs;
    bs.Write(fX);
    bs.Write(fY);
    bs.Write(fZ);
    pNetGame->GetRakClient()->RPC(&RPC_MapMarker, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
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
    RakClientInterface* pRak = pNetGame ? pNetGame->GetRakClient() : nullptr;
    // sa-mp's CNetStats::Draw skips the stats until connected
    if (!pRak || !pRak->IsConnected())
        return false;
    RakNetStatisticsStruct* pStats = pRak->GetStatistics();
    if (!pStats)
        return false;

    // bytes a second, sampled once a second
    static uint32 s_dwLastTick, s_dwLastReceived, s_dwLastSent, s_dwDownload, s_dwUpload;
    if (TickCount() - s_dwLastTick > 1000)
    {
        s_dwLastTick = TickCount();
        uint32 dwReceived = (uint32)(pStats->bitsReceived >> 3);
        uint32 dwSent = (uint32)(pStats->totalBitsSent >> 3);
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
        for (int i = 1000; i < NUM_MODEL_INFOS; i++)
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
    RakClientInterface* pRak = pNetGame ? pNetGame->GetRakClient() : nullptr;
    if (!pRak || !pRak->IsConnected() || pNetGame->GetGameState() != GAMESTATE_CONNECTED)
        return false;
    RakNet::BitStream bs;
    return pRak->RPC(&RPC_SrvNetStats, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

void NetGetStatisticsString(char* buffer, int size)
{
    if (size <= 0)
        return;
    buffer[0] = 0;
    RakClientInterface* pRak = pNetGame ? pNetGame->GetRakClient() : nullptr;
    if (!pRak || !pRak->IsConnected())
        return;
    RakNetStatisticsStruct* pStats = pRak->GetStatistics();
    if (!pStats)
        return;
    // StatisticsToString has no size parameter
    static char szBuf[16384];
    StatisticsToString(pStats, szBuf, 4);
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
        AudioEngine.ReportMissionAudioEvent((uint16)iSound, vecSound); // opcode 018c
    else
    {
        // opcodes 040d, 03cf, 03d7
        AudioEngine.ClearMissionAudio(SOUND_SLOT);
        AudioEngine.PreloadMissionAudio(SOUND_SLOT, (tAudioEvent)iSound);
        AudioEngine.SetMissionAudioPosition(SOUND_SLOT, vecSound);
        s_iSoundState = SOUND_LOADING;
    }
}
