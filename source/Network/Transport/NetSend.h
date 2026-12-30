#pragma once

#include "NetRecords.h"

#include <vector>

struct SWeaponSlot
{
    uint8 nSlot, nWeapon;
    uint16 nAmmo;
};

// what the game tells the server, put in the network's queue: false if there's nobody to send it to. text comes in the
// server's charset
class CNetSend
{
public:
    static bool PlayerSync(const ONFOOT_SYNC_DATA& sync);
    static bool VehicleSync(const INCAR_SYNC_DATA& sync);
    static bool TrailerSync(const TRAILER_SYNC_DATA& sync);
    static bool PassengerSync(const PASSENGER_SYNC_DATA& sync);
    static bool AimSync(const AIM_SYNC_DATA& sync);
    static bool UnoccupiedSync(const UNOCCUPIED_SYNC_DATA& sync);
    static bool SpectatorSync(const SPECTATOR_SYNC_DATA& sync);
    static bool BulletSync(const BULLET_SYNC_DATA& sync);
    static bool Stats(int32 nMoney, uint32 nDrunkLevel);
    static bool Weapons(uint16 nAimedPlayer, uint16 nAimedActor, const std::vector<SWeaponSlot>& slots);
    static bool AuthKey(const char* szKey);
    static bool Rcon(const char* szCommand);

    static bool ClientJoin(const char* szName, uint32 nChallenge, const char* szGpci, bool bDL);
    static bool Chat(const char* szText);
    static bool Command(const char* szCommand);
    static bool RequestClass(int32 nClass);
    static bool RequestSpawn();
    static bool Spawn();
    static bool Death(uint8 nReason, uint16 nKiller);
    static bool Damage(bool bTaken, uint16 nPlayer, float fDamage, int32 nWeapon, int32 nBodyPart);
    static bool ActorDamage(uint16 nActor, float fDamage, int32 nWeapon, int32 nBodyPart);
    static bool EnterVehicle(uint16 nVehicle, bool bPassenger);
    static bool ExitVehicle(uint16 nVehicle);
    static bool VehicleDamage(uint16 nVehicle, uint32 nPanels, uint32 nDoors, uint8 nLights, uint8 nTires);
    static bool VehicleDestroyed(uint16 nVehicle);
    static bool CarModEvent(uint32 nVehicle, uint32 nParam1, uint32 nParam2, uint32 nEvent);
    static bool Interior(uint8 nInterior);
    static bool CameraTarget(uint16 nObject, uint16 nVehicle, uint16 nPlayer, uint16 nActor);
    static bool MapMarker(const CVector& vecPos);
    static bool PickedUpPickup(int32 nPickup, bool bFromVehicle);
    static bool PickedUpWeapon(uint16 nFromPlayer);
    static bool MenuSelect(uint8 nRow);
    static bool MenuQuit();
    static bool DialogResponse(uint16 nDialog, uint8 nButton, uint16 nListItem, const char* szInput);
    static bool ClickPlayer(uint16 nPlayer, uint8 nSource);
    static bool ClickTextDraw(uint16 nTextDraw);
    static bool SelectObject(uint16 nObject, uint32 nModel, const CVector& vecPos);
    static bool EditObject(bool bPlayerObject, uint16 nObject, uint32 nStatus, const CVector& vecPos, const CVector& vecRot);
    static bool EditAttachedObject(uint32 nStatus, uint32 nIndex, const NET_ATTACHED_OBJECT& object);
    static bool ClientCheck(uint8 nType, uint32 nArg, uint8 nResult);
    static bool RequestModelFile(bool bTxd, uint32 nCrc);            // 0.3.DL's, SModelFile answers
    static bool ModelsFinished();                                    // 0.3.DL's, its server sends no objects before it
    static bool RequestScoresPings();
    static bool RequestStatistics();
};
