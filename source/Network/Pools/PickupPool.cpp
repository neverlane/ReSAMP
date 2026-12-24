#include "PickupPool.h"

#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../World/Pickups.h"
#include "../NetGame.h"

#include <tracy/Tracy.hpp>

#define PICKUP_WEAPON_TYPE 4      // PICKUP_ONCE_TIMEOUT, what sa-mp gives dropped weapons
#define PICKUP_NOTIFY_COOLDOWN 15 // sa-mp: Process calls (each 7th frame) before a pickup the player's on is reported again
#define PICKUP_VEHICLE_TYPE 14    // PICKUP_FLOATINGPACKAGE_FLOATING, sa-mp's vehicle only pickup

CPickupPool::CPickupPool()
{
    m_iPickupCount = 0;
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        m_dwHnd[i] = 0;
        m_iCooldown[i] = 0;
        m_droppedWeapon[i].bDroppedWeapon = false;
        m_droppedWeapon[i].fromPlayer = INVALID_PLAYER_ID;
    }
    memset(m_Pickups, 0, sizeof(m_Pickups));
}

CPickupPool::~CPickupPool()
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        Destroy(i);
}

void CPickupPool::New(PICKUP* pPickup, int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !pPickup)
        return;
    if (m_dwHnd[iPickup])
        Destroy(iPickup);
    // sa-mp creates a question mark (18631) for models without model info
    int iModel = pPickup->iModel;
    if (iModel < 0 || iModel >= 20000 || !CModelInfo::GetModelInfo(iModel))
        iModel = 18631;
    if (!LoadModel(iModel))
        return;

    // COMMAND_CREATE_PICKUP
    memcpy(&m_Pickups[iPickup], pPickup, sizeof(PICKUP));
    m_dwHnd[iPickup] = CPickups::GenerateNewOne(CVector(pPickup->fX, pPickup->fY, pPickup->fZ), iModel, (uint8)pPickup->iType, 0, 0, false, NULL);
    m_iCooldown[iPickup] = 0;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
    m_iPickupCount++;
}

void CPickupPool::Destroy(int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !m_dwHnd[iPickup])
        return;
    // COMMAND_REMOVE_PICKUP
    CPickups::RemovePickUp(m_dwHnd[iPickup]);
    m_dwHnd[iPickup] = 0;
    m_iCooldown[iPickup] = 0;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
    m_iPickupCount--;
}

void CPickupPool::DestroyDropped(uint16 wFromPlayer)
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        if (m_dwHnd[i] && m_droppedWeapon[i].bDroppedWeapon && m_droppedWeapon[i].fromPlayer == wFromPlayer)
            Destroy(i);
}

int CPickupPool::GetNumberFromEnginePickupIndex(int iEnginePickupIndex)
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        if (m_dwHnd[i] && CPickups::GetActualPickupIndex(m_dwHnd[i]) == iEnginePickupIndex)
            return i;
    return -1;
}

void CPickupPool::SendWeaponNotification(int iPickup)
{
    RakNet::BitStream bs;
    bs.Write(m_droppedWeapon[iPickup].fromPlayer);
    pNetGame->GetRakClient()->RPC(&RPC_PickedUpWeapon, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
}

void CPickupPool::PickedUp(int iEnginePickupIndex)
{
    int iPickup = GetNumberFromEnginePickupIndex(iEnginePickupIndex);
    if (iPickup < 0)
        return;
    // weapon drops are reported by Process once the engine removes them. A pickup the player stays on is seen again
    // each 6th frame: the cooldown, counted down by Process, keeps it to one report a while
    if (m_droppedWeapon[iPickup].bDroppedWeapon || m_iCooldown[iPickup])
        return;
    RakNet::BitStream bs;
    bs.Write(iPickup);
    // sa-mp's on foot path is ordered, only Process's vehicle pickup path is sequenced
    pNetGame->GetRakClient()->RPC(&RPC_PickedUpPickup, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
    m_iCooldown[iPickup] = PICKUP_NOTIFY_COOLDOWN;
}

void CPickupPool::Process()
{
    ZoneScopedN("CPickupPool::Process");
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        if (!m_dwHnd[i])
            continue;
        if (!m_droppedWeapon[i].bDroppedWeapon && m_Pickups[i].iType != PICKUP_VEHICLE_TYPE)
        {
            if (m_iCooldown[i] > 0)
                m_iCooldown[i]--;
            continue;
        }
        // type 14 is collected from vehicles, which never reaches the on foot hook
        if (!m_droppedWeapon[i].bDroppedWeapon)
        {
            // COMMAND_HAS_PICKUP_BEEN_COLLECTED, no cooldown on this path
            if (CPickups::IsPickUpPickedUp(m_dwHnd[i]))
            {
                RakNet::BitStream bs;
                bs.Write(i);
                pNetGame->GetRakClient()->RPC(&RPC_PickedUpPickup, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
            }
            continue;
        }
        // COMMAND_HAS_PICKUP_BEEN_COLLECTED
        if (m_droppedWeapon[i].bDroppedWeapon && CPickups::IsPickUpPickedUp(m_dwHnd[i]))
        {
            SendWeaponNotification(i);
            m_dwHnd[i] = 0;
            m_droppedWeapon[i].bDroppedWeapon = false;
            m_iPickupCount--;
        }
    }
}
