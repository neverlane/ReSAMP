#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CAEExplosionAudioEntity;
class CEntity;

#define MAX_EXPLOSIONS 16
#define NUM_EXPLOSION_FUEL_JETS 3
// AddExplosion's tuning per type: the radius, the force and how long (milliseconds) it lasts. The types with no time of
// their own last EXPLOSION_TIME, and all of them spread at EXPLOSION_PROPAGATION_RATE
#define EXPLOSION_TIME 750
#define EXPLOSION_PROPAGATION_RATE 0.5f
#define EXPLOSION_GRENADE_RADIUS 9.0f
#define EXPLOSION_GRENADE_FORCE 300.0f
#define EXPLOSION_MOLOTOV_RADIUS 6.0f
#define EXPLOSION_MOLOTOV_TIME 3000
// the rocket's; a weak rocket's has a lower force and does a fifth of the damage
#define EXPLOSION_ROCKET_RADIUS 10.0f
#define EXPLOSION_ROCKET_FORCE 300.0f
#define EXPLOSION_ROCKET_WEAK_FORCE 200.0f
#define EXPLOSION_ROCKET_WEAK_DAMAGE 0.2f
// a car's, quick or not
#define EXPLOSION_CAR_RADIUS 9.0f
#define EXPLOSION_CAR_FORCE 300.0f
#define EXPLOSION_CAR_TIME 4250
// a boat's and a heli's
#define EXPLOSION_HELI_RADIUS 25.0f
#define EXPLOSION_HELI_FORCE 600.0f
#define EXPLOSION_HELI_TIME 3000
// a mine's, an object's and the tank's grenade's
#define EXPLOSION_MINE_RADIUS 10.0f
#define EXPLOSION_MINE_FORCE 150.0f
// the small and the tiny ones'
#define EXPLOSION_SMALL_RADIUS 3.0f
#define EXPLOSION_SMALL_FORCE 90.0f

enum eExplosionType
{
    EXP_TYPE_GRENADE,
    EXP_TYPE_MOLOTOV,
    EXP_TYPE_ROCKET,
    EXP_TYPE_ROCKET_WEAK,
    EXP_TYPE_CAR,
    EXP_TYPE_CAR_QUICK,
    EXP_TYPE_BOAT,
    EXP_TYPE_HELI,
    EXP_TYPE_MINE,
    EXP_TYPE_OBJECT,
    EXP_TYPE_TANK_GRENADE,
    EXP_TYPE_SMALL,
    EXP_TYPE_TINY,
    EXP_LAST_EXPLOSIONTYPE,
};

class CExplosion
{
public:
    eExplosionType m_eExplosionType;
    CVector m_vecExplosionPosition;
    float m_fExplosionRadius;
    float m_fExplosionPropagationRate;
    CEntity* m_pEntExplosionOwner;
    CEntity* m_pExplodingEntity;
    float m_TimeExpires;
    float m_DamagePercentage;
    uint8 m_cExplosionActive;
    bool m_bMakeSound;
    uint32 m_ActivationTime;
    float m_fExplosionForce;
    uint32 m_fuelTime;
    CVector m_fuelDir[NUM_EXPLOSION_FUEL_JETS];
    float m_fuelOffsetDist[NUM_EXPLOSION_FUEL_JETS];
    float m_fuelSpeed[NUM_EXPLOSION_FUEL_JETS];
    static CAEExplosionAudioEntity m_ExplosionAudioEntity;
    static void Initialise();
    static void ClearAllExplosions();
    static bool AddExplosion(CEntity* pExplodingEntity, CEntity* pEntExplosionOwner, eExplosionType ExplosionType, CVector vecExplosionPosition, uint32 ActivationDelay,
                             bool bMakeSound, float fCamShake, bool noDamage);
    static void Update();
    static bool TestForExplosionInArea(int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    static void RemoveAllExplosionsInArea(CVector Centre, float Radius);
};
