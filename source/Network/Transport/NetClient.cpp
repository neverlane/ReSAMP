#include "NetClient.h"

#include "../../Core/Console.h"
#include "../../Core/General.h"
#include "../../Core/Timer.h"
#include "Synchronization.h"

#include <BitStream.h>
#include <RakClientInterface.h>
#include <RakNetworkFactory.h>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <tracy/Tracy.hpp>

#include <string.h>
#include <utility>

// raknet wakes the thread for what has come, this is only in case a wake is missed
static const std::chrono::milliseconds POLL_TIME(50);
// how long raknet's thread waits with nothing to send and nothing coming, its timers are checked then
static const int RAKNET_SLEEP_MS = 10;

static void OnLagChanged(CConVarBase& variable);
// what goes out waits in raknet, what has come waits in the queue here: the server sees only the first half in the ping
static CDebugVar<int32> s_lag("dbg_net_lag", 0, 0, 2000, "Milliseconds of lag added, half of them each way", 0, OnLagChanged);
static CDebugVar<float> s_loss("dbg_net_loss", 0.0f, 0.0f, 100.0f, "Percent of the sync packets lost each way");

struct SOutgoing
{
    enum eKind
    {
        PACKET,
        CALL,
        CONNECT
    } kind;
    uint8 nId;
    // a connection's host
    std::vector<uint8> aData;
    uint32 nBits;
    PacketPriority priority;
    PacketReliability reliability;
    char nChannel;
    bool bShiftTimestamp;
    uint16 nPort;
};

static std::thread s_thread;
// held by whoever works with the client: the thread, and the game when it disconnects
static std::mutex s_clientLock;
static RakClientInterface* s_pClient;
// for the queues, taken inside the other
static std::mutex s_queueLock;
static std::condition_variable s_wake;
static std::vector<SOutgoing> s_aOutgoing;
static std::deque<std::unique_ptr<CNetMessage>> s_aIncoming;
static bool s_bStop;
// raknet has something for us
static bool s_bArrived;
// a connection's asked for and not given up
static std::atomic<bool> s_bActive;
static std::atomic<bool> s_bConnected;

static NetHookHandler s_pHook;
// set while the handler runs, per kind
static bool s_abInHook[NUM_NETHOOKS];
static std::deque<std::unique_ptr<CNetMessage>> s_aEmulated;

// with the client locked
static void ApplyLag()
{
    s_pClient->ApplyNetworkSimulator(0.0, (unsigned short)(s_lag.Get() / 2), 0);
}

static void OnLagChanged(CConVarBase&)
{
    std::lock_guard<std::mutex> lock(s_clientLock);
    if (s_pClient)
        ApplyLag();
}

static bool IsLost()
{
    return s_loss.Get() > 0.0f && CGeneral::GetRandomNumberInRange(0.0f, 100.0f) < s_loss.Get();
}

static bool IsSync(const CNetMessage& message)
{
    return !message.bCall && (message.nId == ID_NET_AIM_SYNC || (message.nId >= ID_NET_BULLET_SYNC && message.nId <= ID_NET_SPECTATOR_SYNC) || message.nId == ID_NET_VEHICLE_SYNC);
}

static bool CallHook(int type, tNetHookData* pData)
{
    if (!s_pHook || s_abInHook[type])
        return true;
    s_abInHook[type] = true;
    const bool bResult = s_pHook(type, pData);
    s_abInHook[type] = false;
    return bResult;
}

static void Put(std::unique_ptr<CNetMessage> pMessage)
{
    if (!pMessage)
        return;
    std::lock_guard<std::mutex> lock(s_queueLock);
    s_aIncoming.push_back(std::move(pMessage));
}

// raknet doesn't tell a handler which call it's run for
template <int ID>
static void OnCall(RPCParameters* pParams)
{
    Put(CNetMessage::Read((uint8)ID, true, pParams->input, pParams->numberOfBitsOfData));
}

typedef void (*RakCallHandler)(RPCParameters* pParams);

template <size_t... I>
static constexpr std::array<RakCallHandler, sizeof...(I)> MakeCallHandlers(std::index_sequence<I...>)
{
    return {{&OnCall<(int)I>...}};
}

static const std::array<RakCallHandler, 256> s_aCallHandlers = MakeCallHandlers(std::make_index_sequence<256>());

static void SendOut(const SOutgoing& out)
{
    if (out.kind == SOutgoing::CONNECT)
    {
        if (!s_pClient->Connect((const char*)out.aData.data(), out.nPort, 0, 0, RAKNET_SLEEP_MS))
        {
            // raknet reports only a server that's silent, not a name that isn't found
            const uint8 nId = ID_CONNECTION_ATTEMPT_FAILED;
            Put(CNetMessage::Read(nId, false, &nId, 8));
        }
        return;
    }
    RakNet::BitStream bs((unsigned char*)out.aData.data(), (unsigned int)out.aData.size(), false);
    bs.SetWriteOffset(out.nBits);
    char nId = (char)out.nId;
    if (out.kind == SOutgoing::PACKET)
        s_pClient->Send(&bs, out.priority, out.reliability, out.nChannel);
    else
        s_pClient->RPC(&nId, &bs, out.priority, out.reliability, out.nChannel, out.bShiftTimestamp);
}

// with the client locked
static void SendAllOut()
{
    std::vector<SOutgoing> aOutgoing;
    {
        std::lock_guard<std::mutex> lock(s_queueLock);
        aOutgoing.swap(s_aOutgoing);
    }
    for (const SOutgoing& out : aOutgoing)
        SendOut(out);
}

static void ReceiveAll()
{
    // the calls are put in the queue from within
    while (Packet* pPacket = s_pClient->Receive())
    {
        s_bConnected = s_pClient->IsConnected();
        if (pPacket->length)
            Put(CNetMessage::Read(pPacket->data[0], false, pPacket->data, pPacket->bitSize));
        s_pClient->DeallocatePacket(pPacket);
    }
    s_bConnected = s_pClient->IsConnected();
}

// in raknet's thread
static void OnArrived()
{
    {
        std::lock_guard<std::mutex> lock(s_queueLock);
        s_bArrived = true;
    }
    s_wake.notify_one();
}

static void ThreadMain()
{
    tracy::SetThreadName("Network");
    for (;;)
    {
        {
            std::unique_lock<std::mutex> lock(s_queueLock);
            const auto hasWork = [] { return s_bStop || s_bArrived || !s_aOutgoing.empty(); };
            if (s_bActive)
                s_wake.wait_for(lock, POLL_TIME, hasWork);
            else
                s_wake.wait(lock, hasWork);
            if (s_bStop)
                return;
            s_bArrived = false;
        }
        std::lock_guard<std::mutex> lock(s_clientLock);
        SendAllOut();
        ReceiveAll();
    }
}

static void PutOut(SOutgoing out)
{
    {
        std::lock_guard<std::mutex> lock(s_queueLock);
        s_aOutgoing.push_back(std::move(out));
    }
    s_wake.notify_one();
}

void CNetClient::Start(const char* szPassword)
{
    s_pClient = RakNetworkFactory::GetRakClientInterface();
    for (int i = 0; i < 256; i++)
    {
        char nId = (char)i;
        if (CNetMessage::IsKnownCall((uint8)i))
            s_pClient->RegisterAsRemoteProcedureCall(&nId, s_aCallHandlers[i]);
    }
    s_pClient->SetPassword(szPassword);
    s_pClient->SetReceiveCallback(OnArrived);
    // the time to resend after comes from the ping, without this it's measured only once
    s_pClient->StartOccasionalPing();
    ApplyLag();
    s_bStop = false;
    s_thread = std::thread(ThreadMain);
}

void CNetClient::Stop()
{
    if (!s_pClient)
        return;
    // without a time to wait raknet closes the socket and tells the server nothing, it's there till it times out then
    Disconnect(500);
    {
        std::lock_guard<std::mutex> lock(s_queueLock);
        s_bStop = true;
    }
    s_wake.notify_one();
    s_thread.join();
    RakNetworkFactory::DestroyRakClientInterface(s_pClient);
    s_pClient = nullptr;
    s_aOutgoing.clear();
}

void CNetClient::SetPassword(const char* szPassword)
{
    std::lock_guard<std::mutex> lock(s_clientLock);
    s_pClient->SetPassword(szPassword);
}

void CNetClient::Connect(const char* szHost, uint16 nPort)
{
    SOutgoing out = {SOutgoing::CONNECT};
    out.aData.assign((const uint8*)szHost, (const uint8*)szHost + strlen(szHost) + 1);
    out.nPort = nPort;
    s_bActive = true;
    PutOut(std::move(out));
}

void CNetClient::Disconnect(uint32 nMs)
{
    if (!s_pClient)
        return;
    std::lock_guard<std::mutex> lock(s_clientLock);
    SendAllOut();
    s_pClient->Disconnect(nMs, 0);
    s_bActive = false;
    s_bConnected = false;
    std::lock_guard<std::mutex> queueLock(s_queueLock);
    s_aIncoming.clear();
}

bool CNetClient::IsConnected()
{
    return s_bConnected;
}

bool CNetClient::GetStatistics(RakNetStatisticsStruct& statistics)
{
    if (!s_bConnected)
        return false;
    std::lock_guard<std::mutex> lock(s_clientLock);
    const RakNetStatisticsStruct* pStatistics = s_pClient->GetStatistics();
    if (pStatistics)
        statistics = *pStatistics;
    return pStatistics != nullptr;
}

// the bits the handler left, if it changed them
static bool PassHook(std::unique_ptr<CNetMessage>& pMessage, int type)
{
    if (!s_pHook || s_abInHook[type])
        return true;
    RakNet::BitStream bs(pMessage->aData.data(), BITS_TO_BYTES(pMessage->nBits), true);
    bs.SetWriteOffset(pMessage->nBits);
    tNetHookData data = {&bs, pMessage->bCall ? pMessage->nId : pMessage->aData[0], HIGH_PRIORITY, RELIABLE_ORDERED, 0, false};
    const int nId = data.id;
    if (!CallHook(type, &data))
        return false;
    const uint32 nBits = data.pBitStream->GetNumberOfBitsUsed();
    if (data.id == nId && nBits == pMessage->nBits && memcmp(data.pBitStream->GetData(), pMessage->aData.data(), BITS_TO_BYTES(nBits)) == 0)
        return true;
    if (pMessage->bCall ? data.id < 0 || data.id > 255 : !nBits)
        return false;
    const uint32 nCame = pMessage->nCame;
    // a packet's id is in its bits
    pMessage = CNetMessage::Read(pMessage->bCall ? (uint8)data.id : data.pBitStream->GetData()[0], pMessage->bCall, data.pBitStream->GetData(), nBits);
    if (pMessage)
        pMessage->nCame = nCame;
    return pMessage != nullptr;
}

bool CNetClient::PassHook(std::unique_ptr<CNetMessage>& pCall)
{
    return ::PassHook(pCall, NETHOOK_INCOMING_RPC);
}

std::unique_ptr<CNetMessage> CNetClient::Receive()
{
    for (;;)
    {
        std::unique_ptr<CNetMessage> pMessage;
        if (!s_aEmulated.empty())
        {
            pMessage = std::move(s_aEmulated.front());
            s_aEmulated.pop_front();
        }
        else
        {
            std::lock_guard<std::mutex> lock(s_queueLock);
            if (s_aIncoming.empty())
                return nullptr;
            uint32 nLag = (uint32)(s_lag.Get() - s_lag.Get() / 2);
            if (nLag && TickCount() - s_aIncoming.front()->nCame < nLag)
                return nullptr;
            pMessage = std::move(s_aIncoming.front());
            s_aIncoming.pop_front();
            pMessage->nCame += nLag;
            if (IsSync(*pMessage) && IsLost())
                continue;
        }
        if (pMessage->bCall || ::PassHook(pMessage, NETHOOK_INCOMING_PACKET))
            return pMessage;
    }
}

static SOutgoing MakeOutgoing(SOutgoing::eKind kind, const tNetHookData& data)
{
    SOutgoing out = {kind};
    const unsigned char* pData = data.pBitStream->GetData();
    out.nId = (uint8)data.id;
    out.nBits = data.pBitStream->GetNumberOfBitsUsed();
    if (out.nBits)
        out.aData.assign(pData, pData + BITS_TO_BYTES(out.nBits));
    out.priority = data.priority;
    out.reliability = data.reliability;
    out.nChannel = data.orderingChannel;
    out.bShiftTimestamp = data.bShiftTimestamp;
    return out;
}

bool CNetClient::SendPacket(RakNet::BitStream& bs, PacketPriority priority, PacketReliability reliability, char nChannel)
{
    if (bs.GetNumberOfBytesUsed() == 0)
        return false;
    tNetHookData data = {&bs, bs.GetData()[0], priority, reliability, nChannel, false};
    if (!CallHook(NETHOOK_OUTGOING_PACKET, &data) || !s_bActive || data.pBitStream->GetNumberOfBytesUsed() == 0)
        return false;
    if ((data.reliability == UNRELIABLE || data.reliability == UNRELIABLE_SEQUENCED) && IsLost())
        return true;
    PutOut(MakeOutgoing(SOutgoing::PACKET, data));
    return true;
}

bool CNetClient::SendCall(uint8 nId, RakNet::BitStream& bs, PacketPriority priority, PacketReliability reliability, char nChannel, bool bShiftTimestamp)
{
    tNetHookData data = {&bs, nId, priority, reliability, nChannel, bShiftTimestamp};
    if (!CallHook(NETHOOK_OUTGOING_RPC, &data) || !s_bActive)
        return false;
    PutOut(MakeOutgoing(SOutgoing::CALL, data));
    return true;
}

void CNetClient::SetHook(NetHookHandler handler)
{
    s_pHook = handler;
}

void CNetClient::EmulatePacket(RakNet::BitStream& bs)
{
    if (s_pClient && bs.GetNumberOfBitsUsed() > 0)
        s_aEmulated.push_back(CNetMessage::Read(bs.GetData()[0], false, bs.GetData(), bs.GetNumberOfBitsUsed()));
}
