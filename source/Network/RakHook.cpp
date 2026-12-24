#include "RakHook.h"

#include <array>
#include <deque>

#include <stdlib.h>
#include <string.h>
#include <utility>

#define NUM_RPC_IDS 256

typedef void (*RpcHandler)(RPCParameters* pParams);

static RakHookHandler s_pHandler;
// set while the handler runs, per kind
static bool s_abInHook[NUM_RAKHOOKS];
static RpcHandler s_aRpcHandlers[NUM_RPC_IDS];
static std::deque<Packet*> s_EmulatedPackets;
static class CHookedRakClient* s_pHooked;

static bool CallHandler(int type, tRakHookData* pData)
{
    if (!s_pHandler || s_abInHook[type])
        return true;
    s_abInHook[type] = true;
    bool bResult = s_pHandler(type, pData);
    s_abInHook[type] = false;
    return bResult;
}

static void HandleIncomingRpc(int id, RPCParameters* pParams)
{
    if (!s_pHandler || s_abInHook[RAKHOOK_INCOMING_RPC])
    {
        if (s_aRpcHandlers[id])
            s_aRpcHandlers[id](pParams);
        return;
    }
    RakNet::BitStream bitStream(pParams->input, BITS_TO_BYTES(pParams->numberOfBitsOfData), true);
    bitStream.SetWriteOffset(pParams->numberOfBitsOfData);
    tRakHookData data = {&bitStream, id, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false};
    if (!CallHandler(RAKHOOK_INCOMING_RPC, &data))
        return;
    if (data.id < 0 || data.id >= NUM_RPC_IDS || !s_aRpcHandlers[data.id])
        return;
    RPCParameters params = *pParams;
    data.pBitStream->ResetReadPointer();
    params.input = data.pBitStream->GetData();
    params.numberOfBitsOfData = data.pBitStream->GetNumberOfBitsUsed();
    s_aRpcHandlers[data.id](&params);
}

template <int ID>
static void RpcThunk(RPCParameters* pParams)
{
    HandleIncomingRpc(ID, pParams);
}

template <size_t... I>
static constexpr std::array<RpcHandler, NUM_RPC_IDS> MakeThunks(std::index_sequence<I...>)
{
    return {{&RpcThunk<(int)I>...}};
}

static const std::array<RpcHandler, NUM_RPC_IDS> s_aThunks = MakeThunks(std::make_index_sequence<NUM_RPC_IDS>());

static Packet* NewPacket(const unsigned char* pData, unsigned int numberOfBits, PlayerID sender)
{
    Packet* pPacket = (Packet*)malloc(sizeof(Packet));
    memset(pPacket, 0, sizeof(Packet));
    pPacket->playerId = sender;
    pPacket->length = BITS_TO_BYTES(numberOfBits);
    pPacket->bitSize = numberOfBits;
    pPacket->data = new unsigned char[pPacket->length ? pPacket->length : 1];
    memcpy(pPacket->data, pData, pPacket->length);
    pPacket->deleteData = true;
    return pPacket;
}

class CHookedRakClient : public RakClientInterface
{
public:
    RakClientInterface* m_pClient;

    CHookedRakClient(RakClientInterface* pClient) : m_pClient(pClient) {}

    bool Send(const char* data, const int length, PacketPriority priority, PacketReliability reliability, char orderingChannel) override
    {
        if (!s_pHandler || length <= 0)
            return m_pClient->Send(data, length, priority, reliability, orderingChannel);
        RakNet::BitStream bitStream((char*)data, length, false);
        return Send(&bitStream, priority, reliability, orderingChannel);
    }
    bool Send(RakNet::BitStream* bitStream, PacketPriority priority, PacketReliability reliability, char orderingChannel) override
    {
        if (bitStream && bitStream->GetNumberOfBytesUsed() > 0)
        {
            tRakHookData data = {bitStream, bitStream->GetData()[0], priority, reliability, orderingChannel, false};
            if (!CallHandler(RAKHOOK_OUTGOING_PACKET, &data))
                return false;
            return m_pClient->Send(data.pBitStream, data.priority, data.reliability, data.orderingChannel);
        }
        return m_pClient->Send(bitStream, priority, reliability, orderingChannel);
    }
    Packet* Receive() override
    {
        for (;;)
        {
            Packet* pPacket;
            if (!s_EmulatedPackets.empty())
            {
                pPacket = s_EmulatedPackets.front();
                s_EmulatedPackets.pop_front();
            }
            else
                pPacket = m_pClient->Receive();
            if (!pPacket || !s_pHandler || !pPacket->length)
                return pPacket;
            RakNet::BitStream bitStream(pPacket->data, pPacket->length, true);
            bitStream.SetWriteOffset(pPacket->bitSize);
            tRakHookData data = {&bitStream, pPacket->data[0], HIGH_PRIORITY, RELIABLE_ORDERED, 0, false};
            if (!CallHandler(RAKHOOK_INCOMING_PACKET, &data))
            {
                m_pClient->DeallocatePacket(pPacket);
                continue;
            }
            // what the handler left
            RakNet::BitStream* pResult = data.pBitStream;
            unsigned int numberOfBits = pResult->GetNumberOfBitsUsed();
            if (numberOfBits != pPacket->bitSize || memcmp(pResult->GetData(), pPacket->data, pPacket->length) != 0)
            {
                if (pPacket->deleteData)
                    delete[] pPacket->data;
                pPacket->length = BITS_TO_BYTES(numberOfBits);
                pPacket->bitSize = numberOfBits;
                pPacket->data = new unsigned char[pPacket->length ? pPacket->length : 1];
                memcpy(pPacket->data, pResult->GetData(), pPacket->length);
                pPacket->deleteData = true;
            }
            if (!pPacket->length)
            {
                m_pClient->DeallocatePacket(pPacket);
                continue;
            }
            return pPacket;
        }
    }
    void RegisterAsRemoteProcedureCall(int* uniqueID, void (*functionPointer)(RPCParameters* rpcParms)) override
    {
        if (*uniqueID < 0 || *uniqueID >= NUM_RPC_IDS)
        {
            m_pClient->RegisterAsRemoteProcedureCall(uniqueID, functionPointer);
            return;
        }
        s_aRpcHandlers[*uniqueID] = functionPointer;
        m_pClient->RegisterAsRemoteProcedureCall(uniqueID, s_aThunks[*uniqueID]);
    }
    void UnregisterAsRemoteProcedureCall(int* uniqueID) override
    {
        if (*uniqueID >= 0 && *uniqueID < NUM_RPC_IDS)
            s_aRpcHandlers[*uniqueID] = nullptr;
        m_pClient->UnregisterAsRemoteProcedureCall(uniqueID);
    }
    bool RPC(int* uniqueID, const char* data, unsigned int bitLength, PacketPriority priority, PacketReliability reliability, char orderingChannel, bool shiftTimestamp,
             NetworkID networkID, RakNet::BitStream* replyFromTarget) override
    {
        if (!s_pHandler)
            return m_pClient->RPC(uniqueID, data, bitLength, priority, reliability, orderingChannel, shiftTimestamp, networkID, replyFromTarget);
        RakNet::BitStream bitStream((char*)data, BITS_TO_BYTES(bitLength), true);
        bitStream.SetWriteOffset(bitLength);
        return RPC(uniqueID, &bitStream, priority, reliability, orderingChannel, shiftTimestamp, networkID, replyFromTarget);
    }
    bool RPC(int* uniqueID, RakNet::BitStream* bitStream, PacketPriority priority, PacketReliability reliability, char orderingChannel, bool shiftTimestamp, NetworkID networkID,
             RakNet::BitStream* replyFromTarget) override
    {
        RakNet::BitStream empty;
        tRakHookData data = {bitStream ? bitStream : &empty, *uniqueID, priority, reliability, orderingChannel, shiftTimestamp};
        if (!CallHandler(RAKHOOK_OUTGOING_RPC, &data))
            return false;
        int id = data.id;
        return m_pClient->RPC(&id, data.pBitStream, data.priority, data.reliability, data.orderingChannel, data.bShiftTimestamp, networkID, replyFromTarget);
    }
    bool RPC(int* uniqueID, RakNet::BitStream* bitStream, PacketPriority priority, PacketReliability reliability, char orderingChannel, bool shiftTimestamp) override
    {
        RakNet::BitStream empty;
        tRakHookData data = {bitStream ? bitStream : &empty, *uniqueID, priority, reliability, orderingChannel, shiftTimestamp};
        if (!CallHandler(RAKHOOK_OUTGOING_RPC, &data))
            return false;
        int id = data.id;
        return m_pClient->RPC(&id, data.pBitStream, data.priority, data.reliability, data.orderingChannel, data.bShiftTimestamp);
    }

    bool Connect(const char* host, unsigned short serverPort, unsigned short clientPort, unsigned int depreciated, int threadSleepTimer) override
    {
        return m_pClient->Connect(host, serverPort, clientPort, depreciated, threadSleepTimer);
    }
    void Disconnect(unsigned int blockDuration, unsigned char orderingChannel) override
    {
        m_pClient->Disconnect(blockDuration, orderingChannel);
    }
    void InitializeSecurity(const char* privKeyP, const char* privKeyQ) override
    {
        m_pClient->InitializeSecurity(privKeyP, privKeyQ);
    }
    void SetPassword(const char* _password) override
    {
        m_pClient->SetPassword(_password);
    }
    bool HasPassword() const override
    {
        return m_pClient->HasPassword();
    }
    void DeallocatePacket(Packet* packet) override
    {
        m_pClient->DeallocatePacket(packet);
    }
    void PingServer() override
    {
        m_pClient->PingServer();
    }
    void PingServer(const char* host, unsigned short serverPort, unsigned short clientPort, bool onlyReplyOnAcceptingConnections) override
    {
        m_pClient->PingServer(host, serverPort, clientPort, onlyReplyOnAcceptingConnections);
    }
    int GetAveragePing() override
    {
        return m_pClient->GetAveragePing();
    }
    int GetLastPing() const override
    {
        return m_pClient->GetLastPing();
    }
    int GetLowestPing() const override
    {
        return m_pClient->GetLowestPing();
    }
    int GetPlayerPing(const PlayerID playerId) override
    {
        return m_pClient->GetPlayerPing(playerId);
    }
    void StartOccasionalPing() override
    {
        m_pClient->StartOccasionalPing();
    }
    void StopOccasionalPing() override
    {
        m_pClient->StopOccasionalPing();
    }
    bool IsConnected() const override
    {
        return m_pClient->IsConnected();
    }
    unsigned int GetSynchronizedRandomInteger() const override
    {
        return m_pClient->GetSynchronizedRandomInteger();
    }
    bool GenerateCompressionLayer(unsigned int inputFrequencyTable[256], bool inputLayer) override
    {
        return m_pClient->GenerateCompressionLayer(inputFrequencyTable, inputLayer);
    }
    bool DeleteCompressionLayer(bool inputLayer) override
    {
        return m_pClient->DeleteCompressionLayer(inputLayer);
    }
    void RegisterClassMemberRPC(int* uniqueID, void* functionPointer) override
    {
        m_pClient->RegisterClassMemberRPC(uniqueID, functionPointer);
    }
    void SetTrackFrequencyTable(bool b) override
    {
        m_pClient->SetTrackFrequencyTable(b);
    }
    bool GetSendFrequencyTable(unsigned int outputFrequencyTable[256]) override
    {
        return m_pClient->GetSendFrequencyTable(outputFrequencyTable);
    }
    float GetCompressionRatio() const override
    {
        return m_pClient->GetCompressionRatio();
    }
    float GetDecompressionRatio() const override
    {
        return m_pClient->GetDecompressionRatio();
    }
    void AttachPlugin(PluginInterface* messageHandler) override
    {
        m_pClient->AttachPlugin(messageHandler);
    }
    void DetachPlugin(PluginInterface* messageHandler) override
    {
        m_pClient->DetachPlugin(messageHandler);
    }
    RakNet::BitStream* GetStaticServerData() override
    {
        return m_pClient->GetStaticServerData();
    }
    void SetStaticServerData(const char* data, const int length) override
    {
        m_pClient->SetStaticServerData(data, length);
    }
    RakNet::BitStream* GetStaticClientData(const PlayerID playerId) override
    {
        return m_pClient->GetStaticClientData(playerId);
    }
    void SetStaticClientData(const PlayerID playerId, const char* data, const int length) override
    {
        m_pClient->SetStaticClientData(playerId, data, length);
    }
    void SendStaticClientDataToServer() override
    {
        m_pClient->SendStaticClientDataToServer();
    }
    PlayerID GetServerID() const override
    {
        return m_pClient->GetServerID();
    }
    PlayerID GetPlayerID() const override
    {
        return m_pClient->GetPlayerID();
    }
    PlayerID GetInternalID() const override
    {
        return m_pClient->GetInternalID();
    }
    const char* PlayerIDToDottedIP(const PlayerID playerId) const override
    {
        return m_pClient->PlayerIDToDottedIP(playerId);
    }
    void PushBackPacket(Packet* packet, bool pushAtHead) override
    {
        m_pClient->PushBackPacket(packet, pushAtHead);
    }
    void SetRouterInterface(RouterInterface* routerInterface) override
    {
        m_pClient->SetRouterInterface(routerInterface);
    }
    void RemoveRouterInterface(RouterInterface* routerInterface) override
    {
        m_pClient->RemoveRouterInterface(routerInterface);
    }
    void SetTimeoutTime(RakNetTime timeMS) override
    {
        m_pClient->SetTimeoutTime(timeMS);
    }
    bool SetMTUSize(int size) override
    {
        return m_pClient->SetMTUSize(size);
    }
    int GetMTUSize() const override
    {
        return m_pClient->GetMTUSize();
    }
    void AllowConnectionResponseIPMigration(bool allow) override
    {
        m_pClient->AllowConnectionResponseIPMigration(allow);
    }
    void AdvertiseSystem(const char* host, unsigned short remotePort, const char* data, int dataLength) override
    {
        m_pClient->AdvertiseSystem(host, remotePort, data, dataLength);
    }
    RakNetStatisticsStruct* const GetStatistics() override
    {
        return m_pClient->GetStatistics();
    }
    void ApplyNetworkSimulator(double maxSendBPS, unsigned short minExtraPing, unsigned short extraPingVariance) override
    {
        m_pClient->ApplyNetworkSimulator(maxSendBPS, minExtraPing, extraPingVariance);
    }
    bool IsNetworkSimulatorActive() override
    {
        return m_pClient->IsNetworkSimulatorActive();
    }
    PlayerIndex GetPlayerIndex() override
    {
        return m_pClient->GetPlayerIndex();
    }
};

RakClientInterface* RakHookCreate(RakClientInterface* pClient)
{
    s_pHooked = new CHookedRakClient(pClient);
    return s_pHooked;
}

RakClientInterface* RakHookDestroy(RakClientInterface* pHooked)
{
    CHookedRakClient* pClient = (CHookedRakClient*)pHooked;
    RakClientInterface* pReal = pClient->m_pClient;
    for (Packet* pPacket : s_EmulatedPackets)
        pReal->DeallocatePacket(pPacket);
    s_EmulatedPackets.clear();
    memset(s_aRpcHandlers, 0, sizeof(s_aRpcHandlers));
    if (s_pHooked == pClient)
        s_pHooked = nullptr;
    delete pClient;
    return pReal;
}

void RakHookSetHandler(RakHookHandler handler)
{
    s_pHandler = handler;
}

bool RakHookEmulateIncomingRpc(int id, RakNet::BitStream* pBitStream)
{
    if (!s_pHooked || id < 0 || id >= NUM_RPC_IDS || !s_aRpcHandlers[id])
        return false;
    RakNet::BitStream copy(pBitStream->GetData(), pBitStream->GetNumberOfBytesUsed(), true);
    copy.SetWriteOffset(pBitStream->GetNumberOfBitsUsed());
    RPCParameters params;
    memset(&params, 0, sizeof(params));
    params.input = copy.GetData();
    params.numberOfBitsOfData = copy.GetNumberOfBitsUsed();
    params.sender = s_pHooked->GetServerID();
    s_aRpcHandlers[id](&params);
    return true;
}

bool RakHookEmulateIncomingPacket(RakNet::BitStream* pBitStream)
{
    if (!s_pHooked || pBitStream->GetNumberOfBitsUsed() <= 0)
        return false;
    s_EmulatedPackets.push_back(NewPacket(pBitStream->GetData(), pBitStream->GetNumberOfBitsUsed(), s_pHooked->GetServerID()));
    return true;
}
