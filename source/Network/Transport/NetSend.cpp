#include "NetSend.h"

#include "NetClient.h"

#include <BitStream.h>

#include <algorithm>
#include <string.h>

template <class... T>
static void WriteAll(RakNet::BitStream& bs, const T&... values)
{
    (bs.Write(values), ...);
}

// with its length in a byte before it
static void WriteText(RakNet::BitStream& bs, const char* szText)
{
    const uint8 nLength = (uint8)std::min(strlen(szText), (size_t)255);
    bs.Write(nLength);
    bs.Write(szText, nLength);
}

// with its length in four
static void WriteLongText(RakNet::BitStream& bs, const char* szText)
{
    const int32 nLength = (int32)strlen(szText);
    bs.Write(nLength);
    bs.Write(szText, nLength);
}

// a record goes as it is
static bool SendSync(uint8 nId, const void* pSync, int nSize, PacketReliability reliability = UNRELIABLE_SEQUENCED, char nChannel = 1)
{
    RakNet::BitStream bs;
    bs.Write(nId);
    bs.Write((const char*)pSync, nSize);
    return CNetClient::SendPacket(bs, HIGH_PRIORITY, reliability, nChannel);
}

bool CNetSend::PlayerSync(const ONFOOT_SYNC_DATA& sync)
{
    return SendSync(ID_NET_PLAYER_SYNC, &sync, sizeof(sync));
}

bool CNetSend::VehicleSync(const INCAR_SYNC_DATA& sync)
{
    return SendSync(ID_NET_VEHICLE_SYNC, &sync, sizeof(sync));
}

bool CNetSend::TrailerSync(const TRAILER_SYNC_DATA& sync)
{
    return SendSync(ID_NET_TRAILER_SYNC, &sync, sizeof(sync));
}

bool CNetSend::PassengerSync(const PASSENGER_SYNC_DATA& sync)
{
    return SendSync(ID_NET_PASSENGER_SYNC, &sync, sizeof(sync));
}

bool CNetSend::AimSync(const AIM_SYNC_DATA& sync)
{
    return SendSync(ID_NET_AIM_SYNC, &sync, sizeof(sync));
}

bool CNetSend::UnoccupiedSync(const UNOCCUPIED_SYNC_DATA& sync)
{
    return SendSync(ID_NET_UNOCCUPIED_SYNC, &sync, sizeof(sync));
}

bool CNetSend::SpectatorSync(const SPECTATOR_SYNC_DATA& sync)
{
    return SendSync(ID_NET_SPECTATOR_SYNC, &sync, sizeof(sync), UNRELIABLE);
}

bool CNetSend::BulletSync(const BULLET_SYNC_DATA& sync)
{
    return SendSync(ID_NET_BULLET_SYNC, &sync, sizeof(sync), UNRELIABLE_SEQUENCED, 0);
}

bool CNetSend::Stats(int32 nMoney, uint32 nDrunkLevel)
{
    RakNet::BitStream bs;
    bs.Write((uint8)ID_NET_STATS_UPDATE);
    WriteAll(bs, nMoney, nDrunkLevel);
    return CNetClient::SendPacket(bs, HIGH_PRIORITY, UNRELIABLE, 0);
}

bool CNetSend::Weapons(uint16 nAimedPlayer, uint16 nAimedActor, const std::vector<SWeaponSlot>& slots)
{
    RakNet::BitStream bs;
    bs.Write((uint8)ID_NET_WEAPONS_UPDATE);
    WriteAll(bs, nAimedPlayer, nAimedActor);
    for (const SWeaponSlot& slot : slots)
        WriteAll(bs, slot.nSlot, slot.nWeapon, slot.nAmmo);
    return CNetClient::SendPacket(bs, HIGH_PRIORITY, UNRELIABLE, 0);
}

bool CNetSend::AuthKey(const char* szKey)
{
    RakNet::BitStream bs;
    bs.Write((uint8)ID_NET_AUTH_KEY);
    WriteText(bs, szKey);
    return CNetClient::SendPacket(bs, SYSTEM_PRIORITY, RELIABLE, 0);
}

bool CNetSend::Rcon(const char* szCommand)
{
    RakNet::BitStream bs;
    bs.Write((uint8)ID_NET_RCON_COMMAND);
    WriteLongText(bs, szCommand);
    return CNetClient::SendPacket(bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::ClientJoin(const char* szName, uint32 nChallenge, const char* szGpci, bool bDL)
{
    RakNet::BitStream bs;
    WriteAll(bs, (uint32)(bDL ? NETGAME_VERSION_DL : NETGAME_VERSION), (uint8)1);
    WriteText(bs, szName);
    bs.Write(nChallenge);
    WriteText(bs, szGpci);
    WriteText(bs, bDL ? NETGAME_CLIENT_VERSION_STRING_DL : NETGAME_CLIENT_VERSION_STRING);
    bs.Write(nChallenge);
    return CNetClient::SendCall(RPC_ClientJoin, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::Chat(const char* szText)
{
    RakNet::BitStream bs;
    WriteText(bs, szText);
    return CNetClient::SendCall(RPC_Chat, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::Command(const char* szCommand)
{
    RakNet::BitStream bs;
    WriteLongText(bs, szCommand);
    return CNetClient::SendCall(RPC_ServerCommand, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::RequestClass(int32 nClass)
{
    RakNet::BitStream bs;
    bs.Write(nClass);
    return CNetClient::SendCall(RPC_RequestClass, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::RequestSpawn()
{
    RakNet::BitStream bs;
    return CNetClient::SendCall(RPC_RequestSpawn, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::Spawn()
{
    RakNet::BitStream bs;
    return CNetClient::SendCall(RPC_Spawn, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::Death(uint8 nReason, uint16 nKiller)
{
    RakNet::BitStream bs;
    WriteAll(bs, nReason, nKiller);
    return CNetClient::SendCall(RPC_Death, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::Damage(bool bTaken, uint16 nPlayer, float fDamage, int32 nWeapon, int32 nBodyPart)
{
    RakNet::BitStream bs;
    WriteAll(bs, bTaken, nPlayer, fDamage, nWeapon, nBodyPart);
    return CNetClient::SendCall(RPC_GiveTakeDamage, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::ActorDamage(uint16 nActor, float fDamage, int32 nWeapon, int32 nBodyPart)
{
    RakNet::BitStream bs;
    WriteAll(bs, false, nActor, fDamage, nWeapon, nBodyPart);
    return CNetClient::SendCall(RPC_GiveActorDamage, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::EnterVehicle(uint16 nVehicle, bool bPassenger)
{
    RakNet::BitStream bs;
    WriteAll(bs, nVehicle, (uint8)bPassenger);
    return CNetClient::SendCall(RPC_EnterVehicle, bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0);
}

bool CNetSend::ExitVehicle(uint16 nVehicle)
{
    RakNet::BitStream bs;
    bs.Write(nVehicle);
    return CNetClient::SendCall(RPC_ExitVehicle, bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0);
}

bool CNetSend::VehicleDamage(uint16 nVehicle, uint32 nPanels, uint32 nDoors, uint8 nLights, uint8 nTires)
{
    RakNet::BitStream bs;
    WriteAll(bs, nVehicle, nPanels, nDoors, nLights, nTires);
    return CNetClient::SendCall(RPC_DamageVehicle, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::VehicleDestroyed(uint16 nVehicle)
{
    RakNet::BitStream bs;
    bs.Write(nVehicle);
    return CNetClient::SendCall(RPC_VehicleDestroyed, bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0);
}

bool CNetSend::CarModEvent(uint32 nVehicle, uint32 nParam1, uint32 nParam2, uint32 nEvent)
{
    RakNet::BitStream bs;
    WriteAll(bs, nVehicle, nParam1, nParam2, nEvent);
    return CNetClient::SendCall(RPC_ScmEvent, bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0);
}

bool CNetSend::Interior(uint8 nInterior)
{
    RakNet::BitStream bs;
    bs.Write(nInterior);
    return CNetClient::SendCall(RPC_SetInteriorId, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::CameraTarget(uint16 nObject, uint16 nVehicle, uint16 nPlayer, uint16 nActor)
{
    RakNet::BitStream bs;
    WriteAll(bs, nObject, nVehicle, nPlayer, nActor);
    return CNetClient::SendCall(RPC_CameraTarget, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::MapMarker(const CVector& vecPos)
{
    RakNet::BitStream bs;
    WriteAll(bs, vecPos.x, vecPos.y, vecPos.z);
    return CNetClient::SendCall(RPC_MapMarker, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::PickedUpPickup(int32 nPickup, bool bFromVehicle)
{
    RakNet::BitStream bs;
    bs.Write(nPickup);
    // sa-mp's on foot path is ordered, only the one from vehicles is sequenced
    return CNetClient::SendCall(RPC_PickedUpPickup, bs, HIGH_PRIORITY, bFromVehicle ? RELIABLE_SEQUENCED : RELIABLE_ORDERED, 0);
}

bool CNetSend::PickedUpWeapon(uint16 nFromPlayer)
{
    RakNet::BitStream bs;
    bs.Write(nFromPlayer);
    return CNetClient::SendCall(RPC_PickedUpWeapon, bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0);
}

bool CNetSend::MenuSelect(uint8 nRow)
{
    RakNet::BitStream bs;
    bs.Write(nRow);
    return CNetClient::SendCall(RPC_MenuSelect, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::MenuQuit()
{
    RakNet::BitStream bs;
    return CNetClient::SendCall(RPC_MenuQuit, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::DialogResponse(uint16 nDialog, uint8 nButton, uint16 nListItem, const char* szInput)
{
    RakNet::BitStream bs;
    WriteAll(bs, nDialog, nButton, nListItem);
    WriteText(bs, szInput);
    return CNetClient::SendCall(RPC_DialogResponse, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::ClickPlayer(uint16 nPlayer, uint8 nSource)
{
    RakNet::BitStream bs;
    WriteAll(bs, nPlayer, nSource);
    return CNetClient::SendCall(RPC_ClickPlayer, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::ClickTextDraw(uint16 nTextDraw)
{
    RakNet::BitStream bs;
    bs.Write(nTextDraw);
    return CNetClient::SendCall(RPC_ClickTextDraw, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::SelectObject(uint16 nObject, uint32 nModel, const CVector& vecPos)
{
    RakNet::BitStream bs;
    WriteAll(bs, (uint32)0, nObject, nModel, vecPos.x, vecPos.y, vecPos.z);
    return CNetClient::SendCall(RPC_EnterEditObject, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::EditObject(bool bPlayerObject, uint16 nObject, uint32 nStatus, const CVector& vecPos, const CVector& vecRot)
{
    RakNet::BitStream bs;
    WriteAll(bs, bPlayerObject, nObject, nStatus, vecPos.x, vecPos.y, vecPos.z, vecRot.x, vecRot.y, vecRot.z);
    return CNetClient::SendCall(RPC_EditObject, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::EditAttachedObject(uint32 nStatus, uint32 nIndex, const NET_ATTACHED_OBJECT& object)
{
    RakNet::BitStream bs;
    WriteAll(bs, nStatus, nIndex);
    bs.Write((const char*)&object, sizeof(object));
    return CNetClient::SendCall(RPC_EditAttachedObject, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::ClientCheck(uint8 nType, uint32 nArg, uint8 nResult)
{
    RakNet::BitStream bs;
    WriteAll(bs, nType, nArg, nResult);
    return CNetClient::SendCall(RPC_ClientCheck, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::RequestModelFile(bool bTxd, uint32 nCrc)
{
    RakNet::BitStream bs;
    bs.Write(nCrc);
    return CNetClient::SendCall(bTxd ? RPC_RequestTXD : RPC_RequestDFF, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::ModelsFinished()
{
    RakNet::BitStream bs;
    bs.Write(true);
    return CNetClient::SendCall(RPC_RequestsComplete, bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

bool CNetSend::RequestScoresPings()
{
    RakNet::BitStream bs;
    return CNetClient::SendCall(RPC_UpdateScoresPingsIPs, bs, HIGH_PRIORITY, RELIABLE, 0);
}

bool CNetSend::RequestStatistics()
{
    RakNet::BitStream bs;
    return CNetClient::SendCall(RPC_SrvNetStats, bs, HIGH_PRIORITY, RELIABLE, 0);
}
