// the plugins' vehicles
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Game.h"
#include "../World/Pools.h"
#include "PluginApi.h"

#define PLUGIN_VEHICLE_FULL_HEALTH 1000.0f

static CVehicle* GetVehicle(int32 handle)
{
    return (CVehicle*)PluginApiGetEntity(RESAMP_ENTITY_VEHICLE, handle);
}

class CPluginVehicles final : public IVehicles
{
public:
    int32_t Create(int32_t model, const float* position, float heading) override
    {
        if (!PluginApiIsGameLoaded() || !IsValidVehicleModel(model) || IsTrainPartModel(model) || !CPools::GetVehiclePool().GetNoOfFreeSpaces() || !LoadModel(model))
            return -1;
        CVehicle* pVehicle = CVehicle::CreateScriptVehicle(model, CVector(position[0], position[1], position[2]), heading);
        if (!pVehicle)
            return -1;
        pVehicle->SetAreaCode(CGame::currArea);
        int32 handle = CPools::GetVehiclePool().GetIndex(pVehicle);
        PluginApiOwnEntity(RESAMP_ENTITY_VEHICLE, handle);
        return handle;
    }

    float GetHealth(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        return pVehicle ? pVehicle->m_nHealth : 0.0f;
    }

    bool SetHealth(int32_t vehicle, float health) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (pVehicle)
            pVehicle->m_nHealth = MAX(health, 0.0f);
        return pVehicle != NULL;
    }

    bool Repair(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || pVehicle->GetStatus() == STATUS_WRECKED)
            return false;
        pVehicle->Fix();
        pVehicle->m_nHealth = PLUGIN_VEHICLE_FULL_HEALTH;
        return true;
    }

    bool Explode(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || pVehicle->GetStatus() == STATUS_WRECKED)
            return false;
        pVehicle->BlowUpCar(NULL, false);
        return true;
    }

    bool GetColours(int32_t vehicle, int32_t* colours) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle)
            return false;
        colours[0] = pVehicle->m_colour1;
        colours[1] = pVehicle->m_colour2;
        colours[2] = pVehicle->m_colour3;
        colours[3] = pVehicle->m_colour4;
        return true;
    }

    bool SetColours(int32_t vehicle, const int32_t* colours) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle)
            return false;
        pVehicle->m_colour1 = (uint8)colours[0];
        pVehicle->m_colour2 = (uint8)colours[1];
        pVehicle->m_colour3 = (uint8)colours[2];
        pVehicle->m_colour4 = (uint8)colours[3];
        return true;
    }

    bool IsLocked(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        return pVehicle && pVehicle->m_eDoorLockState == CARLOCK_LOCKED;
    }

    bool SetLocked(int32_t vehicle, bool locked) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (pVehicle)
            pVehicle->SetDoorsLocked(locked);
        return pVehicle != NULL;
    }

    bool SetSirenOn(int32_t vehicle, bool on) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || !pVehicle->UsesSiren())
            return false;
        pVehicle->m_nVehicleFlags.bSirenOrAlarm = on;
        return true;
    }

    bool SetNumberPlate(int32_t vehicle, const char* text) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || !text || !((CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex()))->CustomCarPlatingAvailable())
            return false;
        pVehicle->SetNumberPlateText(text);
        return true;
    }

    bool AddUpgrade(int32_t vehicle, int32_t model) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR || !pVehicle->m_pRwObject || !IsValidUpgradeModel(model) || !LoadVehicleUpgrade(model))
            return false;
        pVehicle->AddVehicleUpgrade(model);
        return true;
    }

    bool RemoveUpgrade(int32_t vehicle, int32_t model) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || !pVehicle->m_pRwObject || !IsValidUpgradeModel(model))
            return false;
        pVehicle->RemoveVehicleUpgrade(model);
        return true;
    }

    int32_t GetNumSeats(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        return pVehicle ? pVehicle->m_nMaxPassengers + 1 : 0;
    }

    int32_t GetOccupant(int32_t vehicle, int32_t seat) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        if (!pVehicle || seat < 0 || seat > MAX_PASSENGERS)
            return -1;
        CPed* pPed = seat == 0 ? pVehicle->pDriver : pVehicle->pPassengers[seat - 1];
        return pPed ? CPools::GetPedPool().GetIndex(pPed) : -1;
    }

    int32_t GetTrailer(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        CVehicle* pTrailer = pVehicle ? pVehicle->m_pVehicleBeingTowed : NULL;
        return pTrailer ? CPools::GetVehiclePool().GetIndex(pTrailer) : -1;
    }
};

IVehicles* PluginApiGetVehicles()
{
    static CPluginVehicles s_vehicles;
    return &s_vehicles;
}
