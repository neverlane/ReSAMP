#pragma once

#include "../../World/Entity/Physical.h"
#include "AEWeaponAudioEntity.h"

class CAEGlobalWeaponAudioEntity : public CAEWeaponAudioEntity
{
    CPhysical* m_pGunFirePhysical;
    int8 m_nLastMissileFrequencyIndex;

public:
    CAEGlobalWeaponAudioEntity()
    {
        m_nLastMissileFrequencyIndex = 0;
        m_pGunFirePhysical = new CPhysical();
    }
    ~CAEGlobalWeaponAudioEntity()
    {
        if (m_pGunFirePhysical)
            delete m_pGunFirePhysical;
    }
    void AddAudioEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical* pParentPhysical);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void ServiceAmbientGunFire();

private:
    void ProjectileFire(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent);
    void PickAmbientGunFire(int32& GunShots, eWeaponType& Weapon, int32& Delay);
};
