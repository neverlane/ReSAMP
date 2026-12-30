#pragma once

#include "../Core/_types.h"
#include "ClumpModelInfo.h"

#define WEAPON_FLASH_AMBIENT 16.0f            // SetClump's ambient light on the gun flash's material

class CWeaponModelInfo : public CClumpModelInfo
{
    int32 m_weaponInfo;

public:
    CWeaponModelInfo() {}
    virtual void Init();
    virtual uint8 GetModelType()
    {
        return MI_TYPE_WEAPON;
    }
    virtual void SetClump(rw::Clump* pClump);
    void SetWeaponInfo(int weapon)
    {
        m_weaponInfo = weapon;
    }
    int GetWeaponInfo() const
    {
        return m_weaponInfo;
    }
};
