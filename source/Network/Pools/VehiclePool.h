#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

class CVehicle;
class CEntity;

// sa-mp side state for one networked vehicle (what sa-mp's CVehicle wrapper held)
struct NetVehicle
{
    CVehicle* pVehicle;
    uint16 wTrailerID;
    bool bLocked;                    // doors locked for us (SetVehicleParamsForPlayer)
    uint8 byteObjective;             // objective arrow requested
    int iObjectiveMarker;            // radar blip handle for the objective
    int iMarker;                     // vehicle blip handle
    uint8 byteColor1, byteColor2;
    bool bColorChanged;            // the server or a mod shop gave the colours
    bool bInModShop;               // the colours aren't forced while the driver is in a mod shop
    bool bSiren;
    int iInterior;
    uint32 dwLastUnoccupiedSync;
    uint16 wUnoccupiedSyncer;            // player id that last synced it while empty
    bool bLocalUnoccupiedSync, bRemoteUnoccupiedSync;
    bool bEngineOn;
    bool bLightsOn;
    int iEngineState;            // -1 auto, 0 off, 1 on (SetVehicleParamsEx)
    int iLightsState;            // -1 auto, 0 off, 1 on
    bool bWasted;                // blown up, it goes a while after
    uint32 dwWastedTick;
    CVector vecSpawnPos;            // where the server created it, /dl's sPos
};

class CNetVehiclePool : public CNetPool<NetVehicle, MAX_VEHICLES>
{
public:
    static bool VehicleHasSiren(const CVehicle* pVehicle);            // as sa-mp's siren override: a vehicle added with a siren gets one whatever its model
    static bool BlockBreakTowLink(CVehicle* pTowed);                  // a towed car keeps its link while the tow truck is a server vehicle with a remote driver
    // /DisableVehicleCollisions: two vehicles that both have a driver pass through each other
    static bool BlockVehicleCollision(CEntity* pThis, CEntity* pOther);
    // vehicle friendly fire: a teammate can't hurt the vehicle the local player drives
    static bool BlockVehicleDamage(CVehicle* pVehicle, CEntity* pInflictor);

    CNetVehiclePool();
    ~CNetVehiclePool();

    void Process();

    bool New(const NEW_VEHICLE* pNewVehicle);
    bool Delete(uint16 VehicleID);

    CVehicle* GetAt(uint16 VehicleID)
    {
        return GetSlotState(VehicleID) ? m_aSlots[VehicleID].pVehicle : nullptr;
    }
    uint16 FindIDFromGtaPtr(CEntity* pGtaVehicle);
    static void DetachTowed(CVehicle* pTowed);            // sa-mp's DetachTrailer: breaks the link even while a remote driver tows it
    uint16 FindNearestToLocalPlayerPed();
    void AssignSpecialParams(uint16 VehicleID, uint8 byteObjective, uint8 byteDoorsLocked);
    void LinkToInterior(uint16 VehicleID, int iInterior);
    void SetNumberPlate(uint16 VehicleID, const char* szPlate);
    void SetParamsEx(uint16 VehicleID, const uint8 params[16]);
    void SetTires(uint16 VehicleID, uint8 byteTires);
    void UpdateDamage(uint16 VehicleID, uint32 dwPanels, uint32 dwDoors, uint8 byteLights, uint8 byteTires);

private:
    bool Create(const NEW_VEHICLE* pNew);
    void SendDestroyNotification(uint16 VehicleID);
    void ProcessMarkers(uint16 VehicleID);
    CVehicle* m_pLastTrain;            // cursor for carriages 569/570
};
