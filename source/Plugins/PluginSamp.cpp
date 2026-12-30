#include "../Animation/PedAnims.h"
#include "../Core/Charset.h"
#include "../Core/_stl_extensions.h"
#include "../GUI/Windows/CmdWindow.h"
#include "../GUI/Windows/Dialog.h"
#include "../Network/LocalPlayer.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/ObjectPool.h"
#include "../Network/Pools/PickupPool.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Network/Pools/VehiclePool.h"
#include "../Network/RemotePlayer.h"
#include "../Network/RpcQueue.h"
#include "../Network/Transport/NetClient.h"
#include "../Network/Transport/Synchronization.h"
#include "../Peds/PlayerPed.h"
#include "../Scripts/ScriptMemory.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "PluginApi.h"
#include "PluginManager.h"

#include <BitStream.h>
#include <SDL3/SDL_stdinc.h>
#include <StringCompressor.h>
#include <unordered_map>

#include <map>
#include <string.h>
#include <string>

static_assert(NETHOOK_OUTGOING_RPC == (int)RESAMP_NET_SEND_RPC && NETHOOK_OUTGOING_PACKET == (int)RESAMP_NET_SEND_PACKET && NETHOOK_INCOMING_RPC == (int)RESAMP_NET_RECEIVE_RPC &&
              NETHOOK_INCOMING_PACKET == (int)RESAMP_NET_RECEIVE_PACKET);
static_assert(SYSTEM_PRIORITY == (int)RESAMP_PRIORITY_SYSTEM && LOW_PRIORITY == (int)RESAMP_PRIORITY_LOW && UNRELIABLE == (int)RESAMP_UNRELIABLE &&
              RELIABLE_SEQUENCED == (int)RESAMP_RELIABLE_SEQUENCED);

std::string PluginApiToUtf8(const char* text)
{
    if (!text)
        return "";
    std::string out(strlen(text) * UTF8_MAX_CHAR + 1, '\0');
    ServerToUtf8(text, &out[0], out.size());
    out.resize(strlen(out.c_str()));
    return out;
}

std::string PluginApiFromUtf8(const char* text)
{
    if (!text)
        return "";
    std::string out(strlen(text) + 1, '\0');
    Utf8ToServer(text, &out[0], out.size());
    out.resize(strlen(out.c_str()));
    return out;
}

struct SBitStream
{
    RakNet::BitStream* pBitStream;
    bool bOwned;
};
static std::unordered_map<uint32, SBitStream> s_bitStreams;

static uint32 NewBitStream(RakNet::BitStream* pBitStream, bool bOwned)
{
    uint32 handle = ScriptMemoryAllocate(4);
    if (handle)
        s_bitStreams[handle] = {pBitStream, bOwned};
    return handle;
}

static void FreeBitStream(uint32 handle)
{
    auto it = s_bitStreams.find(handle);
    if (it == s_bitStreams.end())
        return;
    if (it->second.bOwned)
        delete it->second.pBitStream;
    s_bitStreams.erase(it);
    ScriptMemoryFree(handle);
}

static RakNet::BitStream* GetBitStream(uint32 handle)
{
    auto it = s_bitStreams.find(handle);
    return it != s_bitStreams.end() ? it->second.pBitStream : NULL;
}

static bool OnNetHook(int type, tNetHookData* pData)
{
    uint32 handle = NewBitStream(pData->pBitStream, false);
    ReSAMPNetMessage message = {};
    message.type = (eReSAMPNet)type;
    message.id = pData->id;
    message.bitStream = handle;
    message.priority = pData->priority;
    message.reliability = pData->reliability;
    message.orderingChannel = pData->orderingChannel;
    message.shiftTimestamp = pData->bShiftTimestamp;
    bool bResult = CPluginManager::NetMessage(message);

    pData->id = message.id;
    pData->priority = (PacketPriority)message.priority;
    pData->reliability = (PacketReliability)message.reliability;
    pData->orderingChannel = (char)message.orderingChannel;
    pData->bShiftTimestamp = message.shiftTimestamp;
    if (message.bitStream != handle)
    {
        if (RakNet::BitStream* pOther = GetBitStream(message.bitStream))
            pData->pBitStream = pOther;
    }
    FreeBitStream(handle);
    return bResult;
}

struct SChatCommand
{
    void* owner;
    ReSAMPCommandProc proc;
};
static std::map<std::string, SChatCommand> s_chatCommands;

static std::string GetCommandName(const char* name)
{
    return ToLower(name ? name : "");
}

static bool OnChatCommand(const char* name, const char* params)
{
    auto it = s_chatCommands.find(GetCommandName(PluginApiFromUtf8(name).c_str()));
    if (it == s_chatCommands.end())
        return false;
    // it may remove itself
    std::string found = it->first;
    SChatCommand command = it->second;
    command.proc(command.owner, found.c_str(), PluginApiFromUtf8(params).c_str());
    return true;
}

static void OnDialogResponse(uint16 id, uint8 button, uint16 listItem, const char* input)
{
    CPluginManager::DialogResponse((int16)id, button, (int16)listItem, PluginApiFromUtf8(input).c_str());
}

void PluginApiHookNet(bool bHook)
{
    CNetClient::SetHook(bHook ? OnNetHook : NULL);
}

void PluginApiProcessSamp()
{
    // they come and go with the connection
    if (pCmdWindow)
        pCmdWindow->SetCommandHook(OnChatCommand);
    if (pDialog)
        pDialog->SetClientResponseHandler(OnDialogResponse);
}

void PluginApiFreeBitStreams()
{
    while (!s_bitStreams.empty())
        FreeBitStream(s_bitStreams.begin()->first);
}

static CPlayerPool* GetPlayerPool()
{
    return pNetGame ? pNetGame->GetPlayerPool() : NULL;
}

static CLocalPlayer* GetLocal()
{
    CPlayerPool* pPool = GetPlayerPool();
    return pPool ? pPool->GetLocalPlayer() : NULL;
}

static bool IsLocal(int32 player)
{
    CPlayerPool* pPool = GetPlayerPool();
    return pPool && player == pPool->GetLocalPlayerID();
}

static bool IsRemoteConnected(int32 player)
{
    CPlayerPool* pPool = GetPlayerPool();
    return pPool && player >= 0 && player < MAX_PLAYERS && player != pPool->GetLocalPlayerID() && pPool->GetSlotState((uint16)player);
}

static CRemotePlayer* GetRemote(int32 player)
{
    return IsRemoteConnected(player) ? GetPlayerPool()->GetAt((uint16)player) : NULL;
}

static CRemotePlayer* GetStreamedRemote(int32 player)
{
    CRemotePlayer* pRemote = GetRemote(player);
    return pRemote && pRemote->GetPlayerPed() ? pRemote : NULL;
}

static void AskForScores()
{
    if (pNetGame->GetGameState() == GAMESTATE_CONNECTED)
        pNetGame->UpdatePlayerScoresAndPings();
}

class CPluginSamp final : public ISamp
{
public:
    bool AddChatCommand(const char* name, void* owner, ReSAMPCommandProc proc) override
    {
        std::string lower = GetCommandName(name);
        if (!proc || lower.empty() || lower.size() >= MAX_CMD_STRLEN || s_chatCommands.count(lower))
            return false;
        s_chatCommands[lower] = {owner, proc};
        return true;
    }

    bool RemoveChatCommand(const char* name, void* owner) override
    {
        auto it = s_chatCommands.find(GetCommandName(name));
        if (it == s_chatCommands.end() || it->second.owner != owner)
            return false;
        s_chatCommands.erase(it);
        return true;
    }

    void RemoveChatCommands(void* owner) override
    {
        for (auto it = s_chatCommands.begin(); it != s_chatCommands.end();)
        {
            if (it->second.owner == owner)
                it = s_chatCommands.erase(it);
            else
                ++it;
        }
    }

    bool ReadBitStream(uint32_t bitStream, void* data, uint32_t size) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream && pBitStream->Read((char*)data, (int)size);
    }

    bool WriteBitStream(uint32_t bitStream, const void* data, uint32_t size) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream)
            pBitStream->Write((const char*)data, (int)size);
        return pBitStream != NULL;
    }

    bool ResetBitStream(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream)
            pBitStream->ResetReadPointer();
        return pBitStream != NULL;
    }

    void* GetBitStreamData(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream ? pBitStream->GetData() : NULL;
    }

    bool HasChatCommand(const char* name) override
    {
        return s_chatCommands.count(GetCommandName(name)) != 0;
    }

    uint32_t CreateBitStream() override
    {
        RakNet::BitStream* pBitStream = new RakNet::BitStream;
        uint32 handle = NewBitStream(pBitStream, true);
        if (!handle)
            delete pBitStream;
        return handle;
    }

    bool ReleaseBitStream(uint32_t bitStream) override
    {
        auto it = s_bitStreams.find(bitStream);
        if (it == s_bitStreams.end() || !it->second.bOwned)
            return false;
        FreeBitStream(bitStream);
        return true;
    }

    bool ClearBitStream(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream)
            pBitStream->Reset();
        return pBitStream != NULL;
    }

    bool ReadBit(uint32_t bitStream, bool* value) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream && pBitStream->Read(*value);
    }

    bool WriteBit(uint32_t bitStream, bool value) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream)
            pBitStream->Write(value);
        return pBitStream != NULL;
    }

    int32_t GetBitStreamSize(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream ? pBitStream->GetNumberOfBitsUsed() : -1;
    }

    int32_t GetReadOffset(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream ? pBitStream->GetReadOffset() : -1;
    }

    void SetReadOffset(uint32_t bitStream, int32_t offset) override
    {
        if (RakNet::BitStream* pBitStream = GetBitStream(bitStream))
            pBitStream->SetReadOffset(offset);
    }

    void SetWriteOffset(uint32_t bitStream, int32_t offset) override
    {
        // past what's written there's no data
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream && offset >= 0 && BITS_TO_BYTES(offset) <= pBitStream->GetNumberOfBytesUsed())
            pBitStream->SetWriteOffset(offset);
    }

    bool ReadCompressed(uint32_t bitStream, char* buffer, int32_t size) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pBitStream && buffer && size > 0 && stringCompressor->DecodeString(buffer, size, pBitStream);
    }

    bool WriteCompressed(uint32_t bitStream, const char* text, int32_t size) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (pBitStream)
            stringCompressor->EncodeString(text, size, pBitStream);
        return pBitStream != NULL;
    }

    bool AppendBitStream(uint32_t bitStream, uint32_t other) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        RakNet::BitStream* pOther = GetBitStream(other);
        if (!pBitStream || !pOther)
            return false;
        pBitStream->Write(pOther);
        return true;
    }

    bool SendRpc(int32_t id, uint32_t bitStream, eReSAMPPriority priority, eReSAMPReliability reliability, int32_t channel, bool shiftTimestamp) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pNetGame && pBitStream && CNetClient::SendCall((uint8)id, *pBitStream, (PacketPriority)priority, (PacketReliability)reliability, (char)channel, shiftTimestamp);
    }

    bool SendPacket(uint32_t bitStream, eReSAMPPriority priority, eReSAMPReliability reliability, int32_t channel) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        return pNetGame && pBitStream && CNetClient::SendPacket(*pBitStream, (PacketPriority)priority, (PacketReliability)reliability, (char)channel);
    }

    bool ReceiveRpc(int32_t id, uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (!pNetGame || !pBitStream || !CRpcQueue::HasHandler((uint8)id))
            return false;
        // there and then, past the hook
        CRpcQueue::RunNow(*CNetMessage::Read((uint8)id, true, pBitStream->GetData(), pBitStream->GetNumberOfBitsUsed()));
        return true;
    }

    bool ReceivePacket(uint32_t bitStream) override
    {
        RakNet::BitStream* pBitStream = GetBitStream(bitStream);
        if (!pNetGame || !pBitStream || pBitStream->GetNumberOfBitsUsed() <= 0)
            return false;
        CNetClient::EmulatePacket(*pBitStream);
        return true;
    }

    bool IsAvailable() override
    {
        return GetLocal() != NULL;
    }

    eReSAMPGameState GetGameState() override
    {
        switch (pNetGame ? pNetGame->GetGameState() : GAMESTATE_NONE)
        {
            case GAMESTATE_WAIT_CONNECT:
                return RESAMP_GAME_WAIT_CONNECT;
            case GAMESTATE_AWAIT_JOIN:
                return RESAMP_GAME_AWAIT_JOIN;
            case GAMESTATE_CONNECTED:
                return RESAMP_GAME_CONNECTED;
            case GAMESTATE_RESTARTING:
                return RESAMP_GAME_RESTARTING;
            case GAMESTATE_CONNECTING:
                return RESAMP_GAME_CONNECTING;
        }
        return RESAMP_GAME_NONE;
    }

    void SetGameState(eReSAMPGameState state) override
    {
        static const int states[] = {GAMESTATE_NONE, GAMESTATE_WAIT_CONNECT, GAMESTATE_AWAIT_JOIN, GAMESTATE_CONNECTED, GAMESTATE_RESTARTING, GAMESTATE_CONNECTING};
        if (pNetGame)
            pNetGame->SetGameState(state >= 0 && state < (int32)SDL_arraysize(states) ? states[state] : GAMESTATE_NONE);
    }

    void Connect(const char* host, int32_t port) override
    {
        if (pNetGame)
            pNetGame->Reconnect(host, port);
    }

    void Disconnect(int32_t time, bool resetGame) override
    {
        if (!pNetGame)
            return;
        if (resetGame)
        {
            // those that wait would go into the new game
            CRpcQueue::Clear();
            pNetGame->ShutdownForGameModeRestart();
        }
        CNetClient::Disconnect(time);
    }

    const char* GetServerAddress(int32_t* port) override
    {
        if (port)
            *port = pNetGame ? pNetGame->GetPort() : 0;
        return pNetGame ? pNetGame->GetHostOrIp() : "";
    }

    const char* GetServerName() override
    {
        return Return(pNetGame ? pNetGame->GetHostName() : "");
    }

    int32_t GetLocalPlayer() override
    {
        CPlayerPool* pPool = GetPlayerPool();
        return pPool ? pPool->GetLocalPlayerID() : -1;
    }

    bool IsPlayerConnected(int32_t player) override
    {
        return player >= 0 && player < MAX_PLAYERS && (IsLocal(player) || IsRemoteConnected(player));
    }

    bool IsPlayerStreamed(int32_t player) override
    {
        return player >= 0 && player < MAX_PLAYERS && (IsLocal(player) || GetStreamedRemote(player));
    }

    bool IsPlayerPaused(int32_t player) override
    {
        CRemotePlayer* pRemote = GetStreamedRemote(player);
        return pRemote && pRemote->IsPaused();
    }

    bool IsPlayerNpc(int32_t player) override
    {
        return IsRemoteConnected(player) && GetPlayerPool()->IsNPC((uint16)player);
    }

    const char* GetPlayerName(int32_t player) override
    {
        if (IsLocal(player))
            return Return(GetPlayerPool()->GetLocalPlayerName());
        return IsRemoteConnected(player) ? Return(GetPlayerPool()->GetPlayerName((uint16)player)) : NULL;
    }

    uint32_t GetPlayerColor(int32_t player) override
    {
        // the alpha as the server set it, as in sampfuncs: scripts leave a player with 0 off their maps
        uint32 rgba = 0;
        if (IsLocal(player))
        {
            CLocalPlayer* pLocal = GetLocal();
            rgba = pLocal ? pLocal->GetPlayerColorAsRGBA() : 0;
        }
        else if (player >= 0 && player < MAX_PLAYERS)
        {
            rgba = NetGetPlayerColor((uint32)player);
        }
        return (rgba >> 8) | (rgba << 24);
    }

    int32_t GetPlayerScore(int32_t player) override
    {
        if (!IsPlayerConnected(player))
            return 0;
        AskForScores();
        return IsLocal(player) ? GetPlayerPool()->GetLocalPlayerScore() : GetPlayerPool()->GetPlayerScore((uint16)player);
    }

    int32_t GetPlayerPing(int32_t player) override
    {
        if (!IsPlayerConnected(player))
            return 0;
        AskForScores();
        return (int32_t)(IsLocal(player) ? GetPlayerPool()->GetLocalPlayerPing() : GetPlayerPool()->GetPlayerPing((uint16)player));
    }

    float GetPlayerHealth(int32_t player) override
    {
        CPed* pPed = IsLocal(player) ? FindPlayerPed() : NULL;
        CRemotePlayer* pRemote = GetStreamedRemote(player);
        return pPed ? pPed->m_nHealth : pRemote ? pRemote->GetReportedHealth() : 0.0f;
    }

    float GetPlayerArmour(int32_t player) override
    {
        CPed* pPed = IsLocal(player) ? FindPlayerPed() : NULL;
        CRemotePlayer* pRemote = GetStreamedRemote(player);
        return pPed ? pPed->m_nArmour : pRemote ? pRemote->GetReportedArmour() : 0.0f;
    }

    int32_t GetPlayerSpecialAction(int32_t player) override
    {
        if (IsLocal(player))
        {
            CLocalPlayer* pLocal = GetLocal();
            return pLocal ? pLocal->GetSpecialAction() : 0;
        }
        CRemotePlayer* pRemote = GetStreamedRemote(player);
        return pRemote ? pRemote->GetSpecialAction() : 0;
    }

    int32_t GetPlayerAnimation(int32_t player) override
    {
        if (IsLocal(player))
        {
            CPed* pPed = FindPlayerPed();
            return pPed ? (int16)pPed->GetPackedAnimation() : 0;
        }
        CRemotePlayer* pRemote = GetRemote(player);
        return pRemote ? (int16)pRemote->m_ofSync.iCurrentAnimationID : 0;
    }

    bool GetPlayerMarker(int32_t player, float* position) override
    {
        CVector pos(0.0f, 0.0f, 0.0f);
        CRemotePlayer* pRemote = GetRemote(player);
        bool bShown = pRemote && pRemote->GetGlobalMarkerPos(&pos);
        position[0] = pos.x;
        position[1] = pos.y;
        position[2] = pos.z;
        return bShown;
    }

    const void* GetPlayerSync(int32_t player, eReSAMPSync type, uint32_t* size) override
    {
        CRemotePlayer* pRemote = GetRemote(player);
        *size = 0;
        if (!pRemote)
            return NULL;
        switch (type)
        {
            case RESAMP_SYNC_ONFOOT:
                *size = sizeof(ONFOOT_SYNC_DATA);
                return &pRemote->m_ofSync;
            case RESAMP_SYNC_INCAR:
                *size = sizeof(INCAR_SYNC_DATA);
                return &pRemote->m_icSync;
            case RESAMP_SYNC_PASSENGER:
                *size = sizeof(PASSENGER_SYNC_DATA);
                return &pRemote->m_psSync;
            case RESAMP_SYNC_TRAILER:
                *size = sizeof(TRAILER_SYNC_DATA);
                return &pRemote->m_trSync;
            case RESAMP_SYNC_AIM:
                *size = sizeof(AIM_SYNC_DATA);
                return &pRemote->m_aimSync;
            default:
                return NULL;
        }
    }

    int32_t GetHandle(eReSAMPEntity type, int32_t id) override
    {
        if (!pNetGame || id < 0)
            return -1;
        if (type == RESAMP_ENTITY_PED)
        {
            CRemotePlayer* pRemote = GetRemote(id);
            CPed* pPed = IsLocal(id) ? (CPed*)FindPlayerPed() : pRemote ? (CPed*)pRemote->GetPlayerPed() : NULL;
            return pPed ? CPools::GetPedPool().GetIndex(pPed) : -1;
        }
        if (type == RESAMP_ENTITY_VEHICLE)
        {
            CNetVehiclePool* pPool = pNetGame->GetVehiclePool();
            CVehicle* pVehicle = pPool && id < MAX_VEHICLES && pPool->GetSlotState((uint16)id) ? pPool->GetAt((uint16)id) : NULL;
            return pVehicle ? CPools::GetVehiclePool().GetIndex(pVehicle) : -1;
        }
        if (type == RESAMP_ENTITY_OBJECT)
        {
            CNetObjectPool* pPool = pNetGame->GetObjectPool();
            CObject* pObject = pPool && id < MAX_OBJECTS && pPool->GetSlotState((uint16)id) ? pPool->GetAt((uint16)id) : NULL;
            return pObject ? CPools::GetObjectPool().GetIndex(pObject) : -1;
        }
        return -1;
    }

    int32_t GetId(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = pNetGame ? PluginApiGetEntity(type, handle) : NULL;
        if (!pEntity)
            return -1;
        uint16 id = 0xffff;
        if (type == RESAMP_ENTITY_PED && pEntity == FindPlayerPed())
            return GetLocalPlayer();
        if (type == RESAMP_ENTITY_PED && GetPlayerPool())
            id = GetPlayerPool()->FindRemotePlayerIDFromPed((CPed*)pEntity);
        else if (type == RESAMP_ENTITY_VEHICLE && pNetGame->GetVehiclePool())
            id = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pEntity);
        else if (type == RESAMP_ENTITY_OBJECT && pNetGame->GetObjectPool())
            id = pNetGame->GetObjectPool()->FindIDFromGtaPtr(pEntity);
        return id == 0xffff ? -1 : id;
    }

    int32_t GetPickupHandle(int32_t pickup) override
    {
        CPickupPool* pPool = pNetGame ? pNetGame->GetPickupPool() : NULL;
        return pPool && pickup >= 0 && pickup < MAX_PICKUPS ? pPool->GetHandle(pickup) : 0;
    }

    int32_t GetPickupId(int32_t handle) override
    {
        CPickupPool* pPool = pNetGame ? pNetGame->GetPickupPool() : NULL;
        for (int32 i = 0; pPool && handle && i < MAX_PICKUPS; i++)
        {
            if (pPool->GetHandle(i) == handle)
                return i;
        }
        return -1;
    }

    const char* GetAnimationName(int32_t animation) override
    {
        return ::GetAnimationName((int16)animation);
    }

    int32_t FindAnimation(const char* file, const char* name) override
    {
        return (int16)::FindAnimation(file, name);
    }

    bool IsSpawned() override
    {
        CLocalPlayer* pLocal = GetLocal();
        return pLocal && pLocal->IsActive() && !pLocal->IsWasted();
    }

    void SetName(const char* name) override
    {
        if (CPlayerPool* pPool = GetPlayerPool())
            pPool->SetLocalPlayerName(PluginApiToUtf8(name).c_str());
    }

    void Spawn() override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->Spawn();
    }

    void RequestClass(int32_t classId) override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->RequestClass(classId);
    }

    void RequestSpawn() override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->RequestSpawn();
    }

    void SetSpecialAction(int32_t action) override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->ApplySpecialAction((uint8)action);
    }

    void Say(const char* text) override
    {
        CLocalPlayer* pLocal = GetLocal();
        if (!pLocal)
            return;
        // sampfuncs': one with a slash is a server's command
        if (text[0] == '/')
            pLocal->SendCommand(PluginApiToUtf8(text).c_str());
        else
            pLocal->Say(PluginApiToUtf8(text).c_str());
    }

    void SendEnterVehicle(int32_t vehicle, bool passenger) override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->SendEnterVehicleNotification((uint16)vehicle, passenger);
    }

    void SendExitVehicle(int32_t vehicle) override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->SendExitVehicleNotification((uint16)vehicle);
    }

    void SendDamage(int32_t player, float amount, int32_t weapon, int32_t bodyPart, bool taken) override
    {
        CLocalPlayer* pLocal = GetLocal();
        if (pLocal && taken)
            pLocal->SendTakeDamage((uint16)player, amount, weapon, bodyPart);
        else if (pLocal)
            pLocal->SendGiveDamage((uint16)player, amount, weapon, bodyPart);
    }

    void SendInterior(int32_t interior) override
    {
        if (CLocalPlayer* pLocal = GetLocal())
            pLocal->SendInteriorChange((uint8)interior);
    }

    void SendSync(eReSAMPSync type, int32_t id, int32_t seat) override
    {
        CLocalPlayer* pLocal = GetLocal();
        if (!pLocal)
            return;
        switch (type)
        {
            case RESAMP_SYNC_ONFOOT:
                pLocal->SendOnFootFullSyncData();
                break;
            case RESAMP_SYNC_INCAR:
                pLocal->SendInCarFullSyncData();
                break;
            case RESAMP_SYNC_PASSENGER:
                pLocal->SendPassengerFullSyncData();
                break;
            case RESAMP_SYNC_TRAILER:
                pLocal->SendTrailerData((uint16)id);
                break;
            case RESAMP_SYNC_AIM:
                pLocal->SendAimSyncData();
                break;
            case RESAMP_SYNC_UNOCCUPIED:
                pLocal->SendUnoccupiedData((uint16)id, (uint8)seat);
                break;
            case RESAMP_SYNC_STATS:
                pLocal->SendStatsUpdate();
                break;
            case RESAMP_SYNC_WEAPONS:
                pLocal->UpdateWeapons();
                break;
        }
    }

    void SetSendRate(eReSAMPSendRate type, int32_t time) override
    {
        if (time < 0)
            return;
        if (type == RESAMP_RATE_ONFOOT)
            iNetModeNormalOnfootSendRate = time;
        else if (type == RESAMP_RATE_INCAR)
            iNetModeNormalIncarSendRate = time;
        else if (type == RESAMP_RATE_FIRING)
            iNetModeFiringSendRate = time;
    }

private:
    const char* Return(const char* utf8)
    {
        m_text = PluginApiFromUtf8(utf8);
        return m_text.c_str();
    }

    std::string m_text;
};

ISamp* PluginApiGetSamp()
{
    static CPluginSamp s_samp;
    return &s_samp;
}
