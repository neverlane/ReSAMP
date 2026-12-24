#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEWeaponAudioEntity.h"

#include <stddef.h>

class CEntity;
class CPed;

class CAEPedWeaponAudioEntity : public CAEWeaponAudioEntity
{
    bool m_bInitialised;
    CPed* m_pParentPed;

public:
    CAEPedWeaponAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
    }
    ~CAEPedWeaponAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent);
    void Initialise(CEntity* pPed);
    void Terminate();
    void Service();
};
