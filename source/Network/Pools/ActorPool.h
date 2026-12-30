#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

class CPed;

struct NetActor
{
    CPed* pPed;
    int iSkin;
    float fHealth;
    bool bInvulnerable;
};

class CActorPool : public CNetPool<NetActor, MAX_ACTORS>
{
public:
    ~CActorPool();

    bool New(const NEW_ACTOR* pNewActor);
    bool Delete(uint16 wActorID);

    CPed* GetAt(uint16 wActorID)
    {
        return GetSlotState(wActorID) ? m_aSlots[wActorID].pPed : nullptr;
    }
    uint16 FindIDFromGtaPtr(CPed* pGtaPed);

    void ApplyAnimation(uint16 wActorID, const char* szAnimLib, const char* szAnimName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime);
    void ClearAnimations(uint16 wActorID);
    void SetFacingAngle(uint16 wActorID, float fAngle);
    void SetPos(uint16 wActorID, CVector vecPos);
    void SetHealth(uint16 wActorID, float fHealth);
};
