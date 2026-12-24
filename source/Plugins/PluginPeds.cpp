// the plugins' peds
#include "../ModelInfo/ModelUtil.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Game.h"
#include "../World/Pools.h"
#include "PluginApi.h"

static CPed* GetPed(int32 handle)
{
    return (CPed*)PluginApiGetEntity(RESAMP_ENTITY_PED, handle);
}

static CVehicle* GetVehicleOf(CPed* pPed)
{
    return pPed && pPed->m_nPedFlags.bInVehicle ? pPed->m_pMyVehicle : NULL;
}

static int32 FindSeat(CPed* pPed)
{
    CVehicle* pVehicle = GetVehicleOf(pPed);
    if (!pVehicle)
        return -1;
    if (pVehicle->pDriver == pPed)
        return 0;
    for (int32 i = 0; i < MAX_PASSENGERS; i++)
        if (pVehicle->pPassengers[i] == pPed)
            return i + 1;
    return -1;
}

// the slot of a weapon the ped has, -1 if it hasn't
static int32 FindWeapon(CPed* pPed, int32 weapon)
{
    for (int32 i = 0; pPed && weapon > 0 && i < NUM_WEAPON_SLOTS; i++)
        if (pPed->m_WeaponSlots[i].m_eWeaponType == weapon)
            return i;
    return -1;
}

class CPluginPeds final : public IPeds
{
public:
    int32_t Create(int32_t skin, const float* position, float heading) override
    {
        if (!PluginApiIsGameLoaded() || !IsValidPedModel(skin) || !CPools::GetPedPool().GetNoOfFreeSpaces() || !LoadModel(skin))
            return -1;
        CPed* pPed = CPed::CreateScriptActor(skin, CVector(position[0], position[1], position[2]), heading);
        pPed->SetAreaCode(CGame::currArea);
        int32 handle = CPools::GetPedPool().GetIndex(pPed);
        PluginApiOwnEntity(RESAMP_ENTITY_PED, handle);
        return handle;
    }

    bool SetSkin(int32_t ped, int32_t skin) override
    {
        CPed* pPed = GetPed(ped);
        if (!pPed || !IsValidPedModel(skin))
            return false;
        pPed->SetSkin(skin);
        return pPed->GetModelIndex() == skin;
    }

    float GetHealth(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        return pPed ? pPed->m_nHealth : 0.0f;
    }

    bool SetHealth(int32_t ped, float health) override
    {
        CPed* pPed = GetPed(ped);
        if (!pPed)
            return false;
        // a player's death is found by sa-mp
        if (pPed->IsPlayer())
            pPed->m_nHealth = MAX(health, 0.0f);
        else if (pPed->IsAlive())
            pPed->SetActorHealth(MAX(health, 0.0f));
        return true;
    }

    float GetArmour(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        return pPed ? pPed->m_nArmour : 0.0f;
    }

    bool SetArmour(int32_t ped, float armour) override
    {
        CPed* pPed = GetPed(ped);
        if (pPed)
            pPed->m_nArmour = MAX(armour, 0.0f);
        return pPed != NULL;
    }

    int32_t GetWeaponSlot(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        return pPed ? pPed->m_nCurrentWeapon : -1;
    }

    bool GetWeapon(int32_t ped, int32_t slot, ReSAMPWeapon* weapon) override
    {
        CPed* pPed = GetPed(ped);
        if (!pPed || slot < 0 || slot >= NUM_WEAPON_SLOTS)
            return false;
        const CWeapon& held = pPed->m_WeaponSlots[slot];
        weapon->weapon = held.m_eWeaponType;
        weapon->ammo = held.m_nAmmoTotal;
        weapon->ammoInClip = held.m_nAmmoInClip;
        return true;
    }

    bool GiveWeapon(int32_t ped, int32_t weapon, int32_t ammo) override
    {
        CPed* pPed = GetPed(ped);
        return pPed && pPed->GiveAndArmWeapon(weapon, MAX(ammo, 0));
    }

    bool ArmWeapon(int32_t ped, int32_t weapon) override
    {
        CPed* pPed = GetPed(ped);
        if (!pPed || (weapon != 0 && FindWeapon(pPed, weapon) == -1))
            return false;
        // fists and brass knuckles share a slot
        if (weapon == 0 && !pPed->m_nPedFlags.bInVehicle && pPed->m_WeaponSlots[0].m_eWeaponType != 0)
            return false;
        pPed->SetArmedWeapon(weapon);
        return true;
    }

    bool SetAmmo(int32_t ped, int32_t weapon, int32_t ammo) override
    {
        CPed* pPed = GetPed(ped);
        if (FindWeapon(pPed, weapon) == -1)
            return false;
        pPed->SetAmmo((eWeaponType)weapon, MAX(ammo, 0));
        return true;
    }

    bool RemoveWeapon(int32_t ped, int32_t weapon) override
    {
        CPed* pPed = GetPed(ped);
        if (FindWeapon(pPed, weapon) == -1)
            return false;
        pPed->ClearWeapon((eWeaponType)weapon);
        return true;
    }

    bool RemoveWeapons(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        if (pPed)
            pPed->ClearWeapons();
        return pPed != NULL;
    }

    int32_t GetVehicle(int32_t ped) override
    {
        CVehicle* pVehicle = GetVehicleOf(GetPed(ped));
        return pVehicle ? CPools::GetVehiclePool().GetIndex(pVehicle) : -1;
    }

    int32_t GetSeat(int32_t ped) override
    {
        return FindSeat(GetPed(ped));
    }

    bool PutInVehicle(int32_t ped, int32_t vehicle, int32_t seat) override
    {
        CPed* pPed = GetPed(ped);
        CVehicle* pVehicle = (CVehicle*)PluginApiGetEntity(RESAMP_ENTITY_VEHICLE, vehicle);
        if (!pPed || !pVehicle || !pPed->IsAlive() || seat < 0 || seat > pVehicle->m_nMaxPassengers || pVehicle->m_nHealth == 0.0f)
            return false;
        if (seat == 0 ? pVehicle->pDriver != NULL : pVehicle->pPassengers[seat - 1] != NULL)
            return false;
        pPed->RemoveFromVehicle();
        pPed->PutIntoVehicle(pVehicle, seat);
        return GetVehicleOf(pPed) == pVehicle;
    }

    bool RemoveFromVehicle(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        if (!GetVehicleOf(pPed))
            return false;
        pPed->WarpFromVehicle(pPed->GetPosition());
        return true;
    }

    bool EnterVehicle(int32_t ped, int32_t vehicle, bool passenger) override
    {
        CPed* pPed = GetPed(ped);
        CVehicle* pVehicle = (CVehicle*)PluginApiGetEntity(RESAMP_ENTITY_VEHICLE, vehicle);
        if (!pPed || !pVehicle || GetVehicleOf(pPed) || !pPed->IsAlive())
            return false;
        pPed->EnterVehicle(pVehicle, passenger);
        return true;
    }

    bool LeaveVehicle(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        if (!GetVehicleOf(pPed))
            return false;
        pPed->ExitVehicle();
        return true;
    }

    bool PlayAnimation(int32_t ped, const char* library, const char* name, float blend, uint32_t flags, int32_t time) override
    {
        CPed* pPed = GetPed(ped);
        return pPed && pPed->ApplyScriptAnimation(library, name, blend, (flags & RESAMP_ANIM_LOOP) != 0, (flags & RESAMP_ANIM_MOVE_X) != 0, (flags & RESAMP_ANIM_MOVE_Y) != 0,
                                                  (flags & RESAMP_ANIM_FREEZE) != 0, time);
    }

    bool ClearTasks(int32_t ped) override
    {
        CPed* pPed = GetPed(ped);
        if (pPed)
            pPed->ClearTasksImmediately();
        return pPed != NULL;
    }

    bool GetBonePosition(int32_t ped, int32_t bone, float* position) override
    {
        CPed* pPed = GetPed(ped);
        rw::HAnimHierarchy* pHierarchy = pPed && pPed->m_pRwObject ? GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject) : NULL;
        if (!pHierarchy || bone < 0 || pHierarchy->getIndex(bone) == -1)
            return false;
        rw::V3d pos = {0.0f, 0.0f, 0.0f};
        pPed->GetTransformedBonePosition(pos, bone, false);
        position[0] = pos.x;
        position[1] = pos.y;
        position[2] = pos.z;
        return true;
    }
};

IPeds* PluginApiGetPeds()
{
    static CPluginPeds s_peds;
    return &s_peds;
}
