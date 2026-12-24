#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "WeaponInfo.h"

class CEntity;

// gaBulletInfo's bullets in flight at once and how long one flies (milliseconds); past WORLD_HALF_SIZE in x or y it's
// dropped
#define MAX_BULLETS 8
#define BULLET_LIFETIME 1000

class CBulletInfo
{
public:
    eWeaponType m_eBulletType;
    CEntity* m_pEntBulletOwner;
    uint32 m_fTimeExpires;
    bool m_bBulletActive;
    CVector m_vecPosition;
    CVector m_vecVelocity;
    int16 m_nBulletDamage;
    static void Initialise();
    static void Update();
    static bool AddBullet(CEntity* pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition, CVector vecInitialVelocity);
};
