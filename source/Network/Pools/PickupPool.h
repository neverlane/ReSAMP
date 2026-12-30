#pragma once

#include "../NetGame.h"

struct DROPPED_WEAPON
{
    bool bDroppedWeapon;
    uint16 fromPlayer;
};

class CPickupPool
{
public:
    CPickupPool();
    ~CPickupPool();

    void Process();

    void New(const PICKUP* pPickup, int iPickup);
    void Destroy(int iPickup);
    void RefreshCustomModels();            // the ones that were made before their models came
    void DestroyDropped(uint16 wFromPlayer);

    void PickedUp(int iEnginePickupIndex);            // engine notification, CPickups slot index that the local player collected

    int GetHandle(int iPickup)
    {
        return m_dwHnd[iPickup];
    }

private:
    int GetNumberFromEnginePickupIndex(int iEnginePickupIndex);
    void SendWeaponNotification(int iPickup);

    int m_dwHnd[MAX_PICKUPS];                     // engine pickup handles, 0 when unused
    uint32 m_nNextReport[MAX_PICKUPS];            // when the pickup may be reported again
    DROPPED_WEAPON m_droppedWeapon[MAX_PICKUPS];
    PICKUP m_Pickups[MAX_PICKUPS];
    int m_iModels[MAX_PICKUPS];            // what they're shown as
};
