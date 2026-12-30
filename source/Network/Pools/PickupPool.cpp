#include "PickupPool.h"

#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../World/Pickups.h"
#include "../NetGame.h"
#include "../Transport/NetSend.h"

#include <tracy/Tracy.hpp>

#define PICKUP_WEAPON_TYPE 4                                   // PICKUP_ONCE_TIMEOUT, what sa-mp gives dropped weapons
#define PICKUP_NOTIFY_COOLDOWN (15 * 7 * 1000 / 90)            // ms before a pickup the player's on is reported again, sa-mp's 15 calls each 7th frame at its 90 fps
#define PICKUP_VEHICLE_TYPE 14                                 // PICKUP_FLOATINGPACKAGE_FLOATING, sa-mp's vehicle only pickup

CPickupPool::CPickupPool()
{
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        m_dwHnd[i] = 0;
        m_nNextReport[i] = 0;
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

void CPickupPool::New(const PICKUP* pPickup, int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !pPickup)
        return;
    // one sent again over itself keeps its cooldown
    const uint32 nNextReport = m_nNextReport[iPickup];
    if (m_dwHnd[iPickup])
        Destroy(iPickup);
    const int iModel = LoadObjectModel(pPickup->iModel);
    if (iModel < 0)
        return;

    memcpy(&m_Pickups[iPickup], pPickup, sizeof(PICKUP));
    m_iModels[iPickup] = iModel;
    m_dwHnd[iPickup] = CPickups::GenerateNewOne(CVector(pPickup->fX, pPickup->fY, pPickup->fZ), iModel, (uint8)pPickup->iType, 0, 0, false, NULL);
    m_nNextReport[iPickup] = nNextReport;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
}

void CPickupPool::RefreshCustomModels()
{
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        if (!m_dwHnd[i] || LoadLateObjectModel(m_Pickups[i].iModel, m_iModels[i]) < 0)
            continue;
        const PICKUP pickup = m_Pickups[i];
        New(&pickup, i);
    }
}

void CPickupPool::Destroy(int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !m_dwHnd[iPickup])
        return;
    CPickups::RemovePickUp(m_dwHnd[iPickup]);
    m_dwHnd[iPickup] = 0;
    m_nNextReport[iPickup] = 0;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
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
    CNetSend::PickedUpWeapon(m_droppedWeapon[iPickup].fromPlayer);
}

void CPickupPool::PickedUp(int iEnginePickupIndex)
{
    int iPickup = GetNumberFromEnginePickupIndex(iEnginePickupIndex);
    if (iPickup < 0)
        return;
    // weapon drops are reported by Process once the engine removes them. A pickup the player stays on is seen again each 6th frame
    const uint32 nNow = CTimer::GetTimeInMilliseconds();
    if (m_droppedWeapon[iPickup].bDroppedWeapon || nNow < m_nNextReport[iPickup])
        return;
    CNetSend::PickedUpPickup(iPickup, false);
    m_nNextReport[iPickup] = nNow + PICKUP_NOTIFY_COOLDOWN;
}

void CPickupPool::Process()
{
    ZoneScopedN("CPickupPool::Process");
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        if (!m_dwHnd[i])
            continue;
        if (!m_droppedWeapon[i].bDroppedWeapon && m_Pickups[i].iType != PICKUP_VEHICLE_TYPE)
            continue;
        // type 14 is collected from vehicles, which never reaches the on foot hook
        if (!m_droppedWeapon[i].bDroppedWeapon)
        {
            // COMMAND_HAS_PICKUP_BEEN_COLLECTED, no cooldown on this path
            if (CPickups::IsPickUpPickedUp(m_dwHnd[i]))
                CNetSend::PickedUpPickup(i, true);
            continue;
        }
        if (m_droppedWeapon[i].bDroppedWeapon && CPickups::IsPickUpPickedUp(m_dwHnd[i]))
        {
            SendWeaponNotification(i);
            m_dwHnd[i] = 0;
            m_droppedWeapon[i].bDroppedWeapon = false;
        }
    }
}
