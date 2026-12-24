#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

class CVehicle;
class CEntity;

#pragma pack(push, 1)
// wire layout of WorldVehicleAdd (0.3.7): 40 byte record and 23 bytes of tuning
struct NEW_VEHICLE
{
    uint16_t VehicleId;
    int32_t iVehicleType;
    CVector vecPos;
    float fRotation;
    int8_t aColor1; // signed on every target, -1 is random
    int8_t aColor2;
    float fHealth;
    uint8_t byteInterior;
    uint32_t dwDoorDamageStatus;
    uint32_t dwPanelDamageStatus;
    uint8_t byteLightDamageStatus;
    uint8_t byteTireDamageStatus;
    uint8_t byteAddSiren;
    uint8_t byteModSlots[14];
    uint8_t bytePaintjob;
    int32_t cColor1;
    int32_t cColor2;
};
#pragma pack(pop)
static_assert(sizeof(NEW_VEHICLE) == 63, "NEW_VEHICLE wire size");

// sa-mp side state for one networked vehicle (what sa-mp's CVehicle wrapper held)
struct NetVehicle
{
    CVehicle* pVehicle;
    uint16 wTrailerID;
    bool bLocked;         // doors locked for us (SetVehicleParamsForPlayer)
    uint8 byteObjective;  // objective arrow requested
    int iObjectiveMarker; // radar blip handle for the objective
    int iMarker;          // vehicle blip handle
    uint8 byteColor1, byteColor2;
    bool bColorChanged;
    bool bInModShop; // the colours aren't forced while the driver is in a mod shop
    bool bSiren;
    char szNumberPlate[33];
    int iInterior;
    uint32 dwLastUnoccupiedSync;
    uint16 wUnoccupiedSyncer; // player id that last synced it while empty
    bool bLocalUnoccupiedSync, bRemoteUnoccupiedSync;
    bool bEngineOn;
    bool bLightsOn;
    int iEngineState; // -1 auto, 0 off, 1 on (SetVehicleParamsEx)
    int iLightsState; // -1 auto, 0 off, 1 on
    bool bWasted;     // blown up, it goes a while after
    uint32 dwWastedTick;
    CVector vecSpawnPos; // where the server created it, /dl's sPos
};

class CNetVehiclePool : public CNetPool<NetVehicle, MAX_VEHICLES>
{
public:
    // as sa-mp's siren override: a vehicle added with a siren gets one whatever its model
    static bool VehicleHasSiren(const CVehicle* pVehicle);
    // a towed car keeps its link while the tow truck is a server vehicle with a remote driver
    static bool BlockBreakTowLink(CVehicle* pTowed);
    // /DisableVehicleCollisions: two vehicles that both have a driver pass through each other
    static bool BlockVehicleCollision(CEntity* pThis, CEntity* pOther);
    // vehicle friendly fire: a teammate can't hurt the vehicle the local player drives
    static bool BlockVehicleDamage(CVehicle* pVehicle, CEntity* pInflictor);

    CNetVehiclePool();
    ~CNetVehiclePool();

    void Process();

    bool New(NEW_VEHICLE* pNewVehicle);
    bool Delete(uint16 VehicleID);

    CVehicle* GetAt(uint16 VehicleID)
    {
        return GetSlotState(VehicleID) ? m_aSlots[VehicleID].pVehicle : nullptr;
    }
    uint16 FindIDFromGtaPtr(CEntity* pGtaVehicle);
    // sa-mp's DetachTrailer: breaks the link even while a remote driver tows it
    static void DetachTowed(CVehicle* pTowed);
    uint16 FindNearestToLocalPlayerPed();
    void AssignSpecialParams(uint16 VehicleID, uint8 byteObjective, uint8 byteDoorsLocked);
    void LinkToInterior(uint16 VehicleID, int iInterior);
    void SetNumberPlate(uint16 VehicleID, const char* szPlate);
    void SetParamsEx(uint16 VehicleID, const uint8 params[16]);
    void SetTires(uint16 VehicleID, uint8 byteTires);
    void UpdateDamage(uint16 VehicleID, uint32 dwPanels, uint32 dwDoors, uint8 byteLights, uint8 byteTires);

private:
    bool Create(NEW_VEHICLE* pNew);
    void SendDestroyNotification(uint16 VehicleID);
    void ProcessMarkers(uint16 VehicleID);
    CVehicle* m_pLastTrain; // cursor for carriages 569/570
};
