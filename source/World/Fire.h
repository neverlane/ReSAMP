#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;
class FxSystem_c;

#define MAX_NUM_FIRES 60

// StartFire's arguments as most of its callers pass them
#define FIRE_DEFAULT_SIZE 0.8f
#define FIRE_ENTITY_BURN_TIME 7000
#define FIRE_DEFAULT_GENERATIONS 100
#define FIRE_NO_GENERATIONS_LIMIT 999999
#define FIRE_REMOVAL_DIST 60            // from this far from the camera (2D) a fire burns down

#define FIRE_MAX_STRENGTH 3.0f            // 1 to 3, when its burn time runs out a fire drops a level
#define FIRE_STRENGTH_GROWTH 0.002f
#define FIRE_LEVEL_BURN_TIME 7000
#define FIRE_FADE_TIME 3500.0f

// in ms, plus up to FIRE_BURN_TIME_RANDOM
#define FIRE_PLAYER_BURN_TIME 2333
#define FIRE_VEHICLE_BURN_TIME 3000
#define FIRE_BURN_TIME_RANDOM 1000
#define FIRE_BURN_TIME_MAX_SCALE 1.3f
#define FIRE_PLENTY_FREE_FIRES 6
#define FIRE_WATER_EXTINGUISH_STEPS 50.0f            // water of strength 1 takes away 1 of a fire's strength in this many time steps

// what a fire does to what's near it, the damages are per time step
#define FIRE_PLAYER_CATCH_DIST_SQR 1.2f
#define FIRE_VEHICLE_CATCH_DIST 2.0f
#define FIRE_OBJECT_DAMAGE_DIST 3.0f
#define FIRE_OBJECT_DAMAGE 8.0f
#define FIRE_VEHICLE_DAMAGE 1.2f
#define FIRE_PED_VEHICLE_HEALTH 75.0f
#define FIRE_ON_VEHICLE_HEIGHT 0.15f
#define FIRE_MAX_FIRES_TO_SPREAD 25
#define FIRE_SPREAD_MIN_DIST 2.0f
#define FIRE_SPREAD_MAX_DIST 3.0f
#define FIRE_SPREAD_HEIGHT 2.0f
#define FIRE_SPREAD_MAX_DOWN_DIST 10.0f
#define FIRE_MERGE_DIST 3.5f
#define FIRE_LIGHT_RADIUS 8.0f

#define FIRE_GROUP_RADIUS 6.0f            // the fires within FIRE_GROUP_RADIUS (2D) of the strongest one are a group
#define FIRE_GROUP_GLOW_STRENGTH 4.0f
#define FIRE_GROUP_CORONA_STRENGTH 6.0f

#define CRFIRE_GRIDSIZE_SHIFT 5            // CRFIRE_GRIDSIZE is 1 << it
#define CREEPING_FIRE_BURN_TIME 20000

class CFire
{
public:
    uint8 m_bActive : 1;
    uint8 m_bCreatedByScript : 1;
    uint8 m_bMakesNoise : 1;
    uint8 m_bBeingExtinguished : 1;
    uint8 m_bFirstGeneration : 1;
    uint16 ScriptReferenceIndex;
    CVector m_vLocation;
    CEntity* m_pEntityOnFire;
    CEntity* m_pEntityStartedFire;
    uint32 m_nTimeToBurn;
    float m_Strength;
    int8 m_nNumGenerationsAllowed;
    uint8 m_RemovalDist;
    FxSystem_c* m_fxSysPtr;
    CFire();
    ~CFire();
    void Initialise();
    void ProcessFire();
    void Extinguish();
    void CreateFxSysForStrength(rw::V3d* vecPosition, rw::Matrix* parentMat);
};

class CFireManager
{
public:
    int32 GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    CVector& GetScriptFireCoords(int16 FireNum)
    {
        return m_Fires[FireNum].m_vLocation;
    }
    CFire m_Fires[MAX_NUM_FIRES];
    int32 m_nMaxGenerationsAllowed;
    CFireManager();
    ~CFireManager();
    void Init();
    void Shutdown();
    CFire* GetNextFreeFire(bool bCanOverwriteAnExistingFire);
    CFire* StartFire(CVector vecLocation, float fFireSize, bool bExtinguishEnabled, CEntity* pStartedFireEntity, uint32 ArgBurnTime, int8 NumGenerationsAllowed, bool bReportFire);
    CFire* StartFire(CEntity* pBurningEntity, CEntity* pStartedFireEntity, float fFireSize, bool bExtinguishEnabled, uint32 ArgBurnTime, int8 NumGenerationsAllowed);
    int32 StartScriptFire(const CVector& Coors, CEntity* pEntity, float fFireSize, bool bExtinguishEnabled, int8 NumGenerationsAllowed, int32 Strength);
    void Update();
    void ExtinguishPoint(CVector Coors, float Radius);
    bool ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength);
    bool IsScriptFireExtinguished(int16 FireNum);
    void RemoveScriptFire(int16 FireNum);
    void RemoveAllScriptFires();
    void ClearAllScriptFireFlags();
    int32 GetNumFiresInRange(CVector* pos, float range);
    bool PlentyFiresAvailable();
};

class CCreepingFire
{
public:
    enum
    {
        CRFIRE_GRIDSIZE = 32,
    };

    enum
    {
        CRFRSTAT_READY,
        CRFRSTAT_ALMOSTBURNING1,
        CRFRSTAT_ALMOSTBURNING2,
        CRFRSTAT_ALMOSTBURNING3,
        CRFRSTAT_BURNT1,
        CRFRSTAT_BURNT2,
        CRFRSTAT_BURNT3,
    };

    static uint8 m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];
    static void Update();
    static bool TryToStartFireAtCoors(CVector NewFireCoors, int8 NewNumGenerationsAllowed, bool bIgnoreMaterial, bool bCreatedByScript, float MaxDownDist);
};

extern CFireManager gFireManager;
