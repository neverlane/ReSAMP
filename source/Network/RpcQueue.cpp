#include "RpcQueue.h"

#include "../Animation/AnimManager.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../World/Streaming/Streaming.h"
#include "NetGame.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"
#include "Transport/NetClient.h"

#include <SDL3/SDL_timer.h>
#include <deque>
#include <initializer_list>
#include <tracy/Tracy.hpp>

#include <algorithm>
#include <vector>

// the calls for the world and their models share the streaming's time of a frame. a server that sends more than that takes
// would leave them ever further behind: past this wait they get more, up to MOST_MORE_NS
static const uint32 LATE_MS = 2000;
static const uint64 MORE_NS_PER_MS = 5000;
static const uint64 MOST_MORE_NS = 10000000;
// nothing has come for that long, or the first one's still hasn't: it loads its models itself then, as sa-mp does
static const uint32 MOST_IDLE_MS = 1000;
static const uint32 MOST_WAIT_MS = 5000;
// no more of a frame counts as waiting: nothing comes in the menu or while the game stands still
static const uint32 MOST_FRAME_MS = 100;

static const uint16 NO_ID = 0xFFFF;

struct SCall
{
    std::unique_ptr<CNetMessage> pCall;
    std::vector<int32> aModels;
    // what came for its player or vehicle since, the newest of each kind
    std::vector<std::unique_ptr<CNetMessage>> aSyncs;
};
static std::deque<SCall> s_aCalls;
static CallHandler s_aHandlers[256];
// since something was last read or run, and since the first one is the first
static uint32 s_nIdleMs, s_nWaitedMs;
static uint32 s_nReads;

static bool IsOneOf(uint8 nId, std::initializer_list<uint8> aIds)
{
    return std::find(aIds.begin(), aIds.end(), nId) != aIds.end();
}

// a call that waits and makes this player or vehicle
static bool Makes(const CNetMessage& call, uint16 nPlayer, uint16 nVehicle)
{
    if (!call.bValid)
        return false;
    switch (call.nId)
    {
        case SServerJoin::ID:
            return nPlayer != NO_ID && call.Get<SServerJoin>().nPlayer == nPlayer;
        case SWorldPlayerAdd::ID:
            return nPlayer != NO_ID && call.Get<SWorldPlayerAdd>().nPlayer == nPlayer;
        case SWorldVehicleAdd::ID:
            return nVehicle != NO_ID && call.Get<SWorldVehicleAdd>().vehicle.VehicleId == nVehicle;
    }
    return false;
}

// the call changes the name or the colour of this player
static bool IsAbout(const CNetMessage& call, uint16 nPlayer)
{
    switch (call.nId)
    {
        case SServerQuit::ID:
            return call.Get<SServerQuit>().nPlayer == nPlayer;
        case SSetPlayerName::ID:
            return call.Get<SSetPlayerName>().nPlayer == nPlayer;
        case SSetPlayerColor::ID:
            return call.Get<SSetPlayerColor>().nPlayer == nPlayer;
    }
    return Makes(call, nPlayer, NO_ID);
}

static void AddModel(std::vector<int32>& aModels, int32 nModel)
{
    if (nModel >= 0 && nModel < NUM_STOCK_MODEL_INFOS && CModelInfo::GetModelInfo(nModel))
        aModels.push_back(nModel);
}

static void AddPedModel(std::vector<int32>& aModels, int32 nBaseSkin, int32 nCustomSkin = 0)
{
    const int32 nModel = GetSkinModel(nBaseSkin, nCustomSkin);
    if (nModel >= 0)
        aModels.push_back(nModel);
}

static void AddMaterialTxds(std::vector<int32>& aModels, const std::vector<SObjectMaterial>& materials)
{
    for (const SObjectMaterial& material : materials)
    {
        if (material.bText || material.nModel == 0 || material.nModel >= NUM_STOCK_MODEL_INFOS || !CModelInfo::GetModelInfo(material.nModel))
            continue;
        const int32 nSlot = CTxdStore::FindTxdSlot(material.txd.c_str());
        if (nSlot >= 0 && !CTxdStore::GetTxd(nSlot) && CStreaming::IsObjectInCdImage(nSlot + RESOURCE_ID_TXD))
            aModels.push_back(nSlot + RESOURCE_ID_TXD);
    }
}

static void AddAnimations(std::vector<int32>& aModels, const char* szLibrary)
{
    if (!StrICmp(szLibrary, "SEX"))
        return;
    const int32 nBlock = CAnimManager::GetAnimationBlockIndex(szLibrary);
    if (nBlock >= 0 && !CAnimManager::GetAnimationBlock(nBlock)->m_loaded && CStreaming::IsObjectInCdImage(nBlock + RESOURCE_ID_IFP))
        aModels.push_back(nBlock + RESOURCE_ID_IFP);
}

// a call for a player with no ped does nothing
static bool HasPed(uint16 nPlayer)
{
    CPlayerPool* pPool = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (pPool && (nPlayer == pPool->GetLocalPlayerID() || pPool->GetRemotePlayerPed(nPlayer)))
        return true;
    for (const SCall& call : s_aCalls)
        if (Makes(*call.pCall, nPlayer, NO_ID))
            return true;
    return false;
}

static std::vector<int32> GetModels(const CNetMessage& call)
{
    std::vector<int32> aModels;
    if (!call.bValid)
        return aModels;
    switch (call.nId)
    {
        case SWorldVehicleAdd::ID:
        {
            const NEW_VEHICLE& vehicle = call.Get<SWorldVehicleAdd>().vehicle;
            const int32 nModel = vehicle.iVehicleType;
            if (!IsValidVehicleModel(nModel))
                break;
            aModels.push_back(nModel);
            // the freight's and the streak's carriages
            if (nModel == 537 || nModel == 538)
                AddModel(aModels, nModel == 537 ? 569 : 570);
            for (uint8 nMod : vehicle.byteModSlots)
            {
                if (!nMod)
                    continue;
                AddModel(aModels, nMod + 999);
                AddModel(aModels, CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(nMod + 999));
            }
            break;
        }
        case SWorldPlayerAdd::ID:
            AddPedModel(aModels, call.Get<SWorldPlayerAdd>().nSkin, call.Get<SWorldPlayerAdd>().nCustomSkin);
            break;
        case SCreateActor::ID:
            AddPedModel(aModels, call.Get<SCreateActor>().actor.iSkinID, call.Get<SCreateActor>().nCustomSkin);
            break;
        case SSetPlayerSkin::ID:
            if (HasPed((uint16)call.Get<SSetPlayerSkin>().nPlayer))
                AddPedModel(aModels, call.Get<SSetPlayerSkin>().nModel, call.Get<SSetPlayerSkin>().nCustomSkin);
            break;
        case SSetPlayerAttachedObject::ID:
        {
            const SSetPlayerAttachedObject& attached = call.Get<SSetPlayerAttachedObject>();
            if (attached.bCreate && HasPed(attached.nPlayer))
                aModels.push_back(GetObjectModel(attached.object.iModel));
            break;
        }
        case SCreatePickup::ID:
            aModels.push_back(GetObjectModel(call.Get<SCreatePickup>().pickup.iModel));
            break;
        case SCreateObject::ID:
            aModels.push_back(GetObjectModel(call.Get<SCreateObject>().nModel));
            AddMaterialTxds(aModels, call.Get<SCreateObject>().materials);
            break;
        case SSetObjectMaterial::ID:
            AddMaterialTxds(aModels, call.Get<SSetObjectMaterial>().materials);
            break;
        case SGivePlayerWeapon::ID:
            AddModel(aModels, GetWeaponModel(call.Get<SGivePlayerWeapon>().nWeapon));
            break;
        case SApplyAnimation::ID:
            if (HasPed(call.Get<SApplyAnimation>().nPlayer))
                AddAnimations(aModels, call.Get<SApplyAnimation>().animation.library.c_str());
            break;
    }
    return aModels;
}

static bool AreComing(const std::vector<int32>& aModels)
{
    for (int32 nModel : aModels)
        if (CStreaming::IsModelComing(nModel))
            return true;
    return false;
}

// the chat, dialogs, text draws and game texts touch nothing in the world, they needn't wait for it. true if nothing that
// waits would clear, restart or come before what this one shows
static bool CanPass(const CNetMessage& call)
{
    static const std::initializer_list<uint8> s_aPassing = {
        SClientMessage::ID, SChat::ID, SShowDialog::ID, SDisplayGametext::ID, SShowTextDraw::ID, SHideTextDraw::ID, STextDrawSetString::ID,
    };
    if (!IsOneOf(call.nId, s_aPassing))
        return false;
    // one with a model loads all that's asked for at once
    static const uint8 STYLE_MODEL = 5;
    if (call.nId == SShowTextDraw::ID && call.Get<SShowTextDraw>().format.byteStyle == STYLE_MODEL)
        return false;
    for (const SCall& waiting : s_aCalls)
    {
        // their own order stays
        if (IsOneOf(waiting.pCall->nId, s_aPassing))
            return false;
        // a restart, and what closes or opens the other windows
        if (IsOneOf(waiting.pCall->nId, {SGamemodeRestart::ID, SInitGame::ID, SConnectionRejected::ID, SClickTextDraw::ID, SEnterEditObject::ID, SCancelEdit::ID,
                                         SEditAttachedObject::ID, SEditObject::ID}))
            return false;
        if (call.nId == SChat::ID && IsAbout(*waiting.pCall, call.Get<SChat>().nPlayer))
            return false;
    }
    return true;
}

void CRpcQueue::RunNow(const CNetMessage& call)
{
    if (call.bValid && s_aHandlers[call.nId])
        s_aHandlers[call.nId](call);
}

static void Run(std::unique_ptr<CNetMessage> pCall, bool bModels)
{
    const uint64 nStart = SDL_GetTicksNS();
    if (CNetClient::PassHook(pCall))
        CRpcQueue::RunNow(*pCall);
    if (bModels)
        CStreaming::AddFrameTime(SDL_GetTicksNS() - nStart);
}

static void RunFirst()
{
    // it may add to them or clear them
    SCall call = std::move(s_aCalls.front());
    s_aCalls.pop_front();
    Run(std::move(call.pCall), !call.aModels.empty());
    s_nIdleMs = s_nWaitedMs = 0;
    for (const auto& pSync : call.aSyncs)
    {
        // the player is there from now on
        pSync->nCame = TickCount();
        if (pNetGame)
            pNetGame->ProcessSync(*pSync);
    }
}

static uint64 GetMoreNs(const SCall& call)
{
    const uint32 nAge = TickCount() - call.pCall->nCame;
    return nAge > LATE_MS ? std::min((nAge - LATE_MS) * MORE_NS_PER_MS, MOST_MORE_NS) : 0;
}

// true if something was read since the last time, here or in the streaming's own turn
static bool HasRead()
{
    const uint32 nReads = CStreaming::GetNumReads();
    if (nReads == s_nReads)
        return false;
    s_nReads = nReads;
    s_nIdleMs = 0;
    return true;
}

void CRpcQueue::SetHandler(const SCallHandler& handler)
{
    s_aHandlers[handler.nId] = handler.pHandler;
}

bool CRpcQueue::HasHandler(uint8 nId)
{
    return s_aHandlers[nId] != nullptr;
}

void CRpcQueue::Add(std::unique_ptr<CNetMessage> pCall)
{
    std::vector<int32> aModels = GetModels(*pCall);
    for (int32 nModel : aModels)
        if (!CStreaming::HasModelLoaded(nModel))            // as their handlers ask for them, a txd is kept by who uses it
            CStreaming::RequestModel(nModel, nModel >= RESOURCE_ID_TXD && nModel < RESOURCE_ID_COL ? STRFLAG_FORCE_LOAD : STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
    if (s_aCalls.empty() ? !AreComing(aModels) && (aModels.empty() || CStreaming::HasFrameTime()) : CanPass(*pCall))
    {
        Run(std::move(pCall), !aModels.empty());
        return;
    }
    if (s_aCalls.empty())
        s_nIdleMs = s_nWaitedMs = 0;
    s_aCalls.push_back({std::move(pCall), std::move(aModels), {}});
}

struct SSyncOf
{
    uint16 nPlayer = NO_ID, nVehicle = NO_ID;

    bool operator==(const SSyncOf& other) const
    {
        return nPlayer == other.nPlayer && nVehicle == other.nVehicle;
    }
};

static SSyncOf GetSyncOf(const CNetMessage& packet)
{
    switch (packet.nId)
    {
        case SUnoccupiedSync::ID:
            return {packet.Get<SUnoccupiedSync>().nPlayer, packet.Get<SUnoccupiedSync>().sync.VehicleID};
        case STrailerSync::ID:
            return {packet.Get<STrailerSync>().nPlayer, packet.Get<STrailerSync>().sync.trailerID};
        case SPlayerSync::ID:
            return {packet.Get<SPlayerSync>().nPlayer, NO_ID};
        case SVehicleSync::ID:
            return {packet.Get<SVehicleSync>().nPlayer, NO_ID};
        case SPassengerSync::ID:
            return {packet.Get<SPassengerSync>().nPlayer, NO_ID};
        case SAimSync::ID:
            return {packet.Get<SAimSync>().nPlayer, NO_ID};
    }
    return {};
}

bool CRpcQueue::KeepSync(std::unique_ptr<CNetMessage>& pPacket)
{
    if (s_aCalls.empty() || !pPacket->bValid)
        return false;
    const SSyncOf of = GetSyncOf(*pPacket);
    auto call = std::find_if(s_aCalls.rbegin(), s_aCalls.rend(), [&](const SCall& c) { return Makes(*c.pCall, of.nPlayer, of.nVehicle); });
    if (call == s_aCalls.rend())
        return false;
    auto& aSyncs = call->aSyncs;
    aSyncs.erase(std::remove_if(aSyncs.begin(), aSyncs.end(), [&](const auto& pSync) { return pSync->nId == pPacket->nId && GetSyncOf(*pSync) == of; }), aSyncs.end());
    aSyncs.push_back(std::move(pPacket));
    return true;
}

void CRpcQueue::Process()
{
    ZoneScopedN("CRpcQueue::Process");
    static uint32 s_nLastTime;
    const uint32 nPassed = std::min(TickCount() - s_nLastTime, MOST_FRAME_MS);
    s_nLastTime = TickCount();
    s_nIdleMs += nPassed;
    s_nWaitedMs += nPassed;
    HasRead();
    // the channels take turns, two with nothing read and there's nothing
    int32 nNothingRead = 0;
    while (!s_aCalls.empty())
    {
        const SCall& call = s_aCalls.front();
        if (s_nIdleMs < MOST_IDLE_MS && s_nWaitedMs < MOST_WAIT_MS && AreComing(call.aModels))
        {
            if (nNothingRead == 2 || !CStreaming::HasFrameTime())
                return;
            CStreaming::LoadRequestedModels();
            nNothingRead = HasRead() ? 0 : nNothingRead + 1;
            continue;
        }
        if (!call.aModels.empty() && !CStreaming::HasFrameTime(GetMoreNs(call)))
            return;
        RunFirst();
    }
}

void CRpcQueue::Flush()
{
    while (!s_aCalls.empty())
        RunFirst();
}

void CRpcQueue::Clear()
{
    s_aCalls.clear();
}

bool CRpcQueue::IsEmpty()
{
    return s_aCalls.empty();
}
