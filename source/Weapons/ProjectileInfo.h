#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "WeaponInfo.h"

class CEntity;
class CObject;
class CProjectile;
class FxSystem_c;

// gaProjectileInfo's and ms_apProjectile's projectiles at once
#define MAX_PROJECTILES 32
// AddProjectile's lifetimes, in milliseconds: the teargas canister's, a grenade's (a satchel charge's and a molotov's
// too), the rocket's, the heat seeker's, the freefall bomb's and the flare's
#define PROJECTILE_TEARGAS_LIFETIME 20000
#define PROJECTILE_GRENADE_LIFETIME 2000
#define PROJECTILE_ROCKET_LIFETIME 3000
#define PROJECTILE_ROCKET_HS_LIFETIME 10000
#define PROJECTILE_FREEFALL_BOMB_LIFETIME 2000000
#define PROJECTILE_FLARE_LIFETIME 10000
// a thrown projectile's speed: the throw force times the multiplier, plus the base
#define PROJECTILE_THROW_SPEED_MULT 0.22f
#define PROJECTILE_THROW_SPEED_BASE 0.15f
// the rockets' launch speeds, their accelerations per time step, and their top speed
#define PROJECTILE_ROCKET_SPEED 0.4f
#define PROJECTILE_ROCKET_HS_SPEED 0.2f
#define PROJECTILE_ROCKET_ACCEL 0.008f
#define PROJECTILE_ROCKET_HS_ACCEL 0.009f
#define PROJECTILE_ROCKET_MAX_SPEED 9.9f
// the teargas chokes peds within its radius from when this much of its lifetime is left (2.5 s after it's thrown)

class CProjectileInfo
{
public:
    eWeaponType m_eProjectileType;
    CEntity* m_pEntProjectileOwner;
    CEntity* m_pTargetEntity;
    uint32 m_fTimeExpires;
    bool m_bProjectileActive;
    CVector OldCoors;
    FxSystem_c* m_fxSystem;
    static CProjectile* ms_apProjectile[MAX_PROJECTILES];
    static void Initialise();
    static void Shutdown();
    void RemoveFXSystem(bool instantly);
    static bool AddProjectile(CEntity* pEntProjOwner, eWeaponType ProjType, CVector vecInitialPosition, float ThrowForce, CVector* pFireDirn, CEntity* pTargetEntity);
    static void RemoveProjectile(CProjectileInfo* pProjInfo, CProjectile* pProj);
    static void RemoveNotAdd(CEntity* pProjOwner, eWeaponType ProjType, CVector vecPosn);
    static void Update();
    static bool IsProjectileInRange(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ, bool bRemoveThem);
    static void RemoveDetonatorProjectiles(CEntity* pOwner);
    static void RemoveAllProjectiles();
    static bool RemoveIfThisIsAProjectile(CObject* pObject);
};

extern CProjectileInfo gaProjectileInfo[MAX_PROJECTILES];
