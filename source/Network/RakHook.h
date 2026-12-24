#pragma once

// a RakClientInterface in front of the real one for the scripts' raknet hooks (sampfuncs'): what goes out and what
// comes in, rpcs and packets, passes the handler first, which may change it or drop it. Sends made while the
// handler runs aren't hooked again

#include <BitStream.h>
#include <PacketPriority.h>
#include <RakClientInterface.h>

enum
{
    RAKHOOK_OUTGOING_RPC,
    RAKHOOK_OUTGOING_PACKET,
    RAKHOOK_INCOMING_RPC,
    RAKHOOK_INCOMING_PACKET,
    NUM_RAKHOOKS
};

struct tRakHookData
{
    // what's sent or received: the handler may write it or point it elsewhere
    RakNet::BitStream* pBitStream;
    // the rpc's, or the packet's first byte
    int id;
    PacketPriority priority;
    PacketReliability reliability;
    char orderingChannel;
    bool bShiftTimestamp;
};

// false drops it
typedef bool (*RakHookHandler)(int type, tRakHookData* pData);

RakClientInterface* RakHookCreate(RakClientInterface* pClient);
// the real one back
RakClientInterface* RakHookDestroy(RakClientInterface* pHooked);
void RakHookSetHandler(RakHookHandler handler);
// as if the server sent it: the rpc to its handler there and then, the packet out of the next Receive
bool RakHookEmulateIncomingRpc(int id, RakNet::BitStream* pBitStream);
bool RakHookEmulateIncomingPacket(RakNet::BitStream* pBitStream);
