#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;
class FxSystem_c;

// the fire manager's fires
#define MAX_NUM_FIRES 60

// StartFire's arguments as most of its callers pass them: the fire's size (StartFire doesn't read it), the burn time in
// ms of an entity set alight, and the generations (how many times a fire may spread on)
#define FIRE_DEFAULT_SIZE 0.8f
#define FIRE_ENTITY_BURN_TIME 7000
#define FIRE_DEFAULT_GENERATIONS 100
// CFireManager::Init's m_nMaxGenerationsAllowed: no cap on a fire's generations
#define FIRE_NO_GENERATIONS_LIMIT 999999
// CFire::m_RemovalDist's default: from this far from the camera (2D) a fire burns down
#define FIRE_REMOVAL_DIST 60

// a fire's strength: it grows by FIRE_STRENGTH_GROWTH a time step within its whole level (1, 2 or 3, the effect
// CreateFxSysForStrength picks) up to FIRE_MAX_STRENGTH. When its burn time runs out it drops a level and burns
// FIRE_LEVEL_BURN_TIME ms more, and its effect dies down over its last FIRE_FADE_TIME ms
#define FIRE_MAX_STRENGTH 3.0f
#define FIRE_STRENGTH_GROWTH 0.002f
#define FIRE_LEVEL_BURN_TIME 7000
#define FIRE_FADE_TIME 3500.0f

// StartFire's burn times: an entity set alight burns FIRE_PLAYER_BURN_TIME ms if it's the player, and otherwise
// FIRE_VEHICLE_BURN_TIME (a vehicle) or the caller's time (anything else), plus up to FIRE_BURN_TIME_RANDOM. A fire at
// a place burns the caller's time scaled by up to FIRE_BURN_TIME_MAX_SCALE
#define FIRE_PLAYER_BURN_TIME 2333
#define FIRE_VEHICLE_BURN_TIME 3000
#define FIRE_BURN_TIME_RANDOM 1000
#define FIRE_BURN_TIME_MAX_SCALE 1.3f
// PlentyFiresAvailable: at least this many fires are free
#define FIRE_PLENTY_FREE_FIRES 6
// ExtinguishPointWithWater: water of strength 1 takes away 1 of a fire's strength in this many time steps
#define FIRE_WATER_EXTINGUISH_STEPS 50.0f

// CFire::ProcessFire's tuning
// - what the fire does to what's near it: the player catches fire within the square root of FIRE_PLAYER_CATCH_DIST_SQR,
//   a vehicle within FIRE_VEHICLE_CATCH_DIST; objects within FIRE_OBJECT_DAMAGE_DIST take FIRE_OBJECT_DAMAGE a time
//   step, and a burning vehicle FIRE_VEHICLE_DAMAGE. A burning ped's vehicle (not a fire truck) is kept at
//   FIRE_PED_VEHICLE_HEALTH, and a fire on a car burns FIRE_ON_VEHICLE_HEIGHT above its headlights
#define FIRE_PLAYER_CATCH_DIST_SQR 1.2f
#define FIRE_VEHICLE_CATCH_DIST 2.0f
#define FIRE_OBJECT_DAMAGE_DIST 3.0f
#define FIRE_OBJECT_DAMAGE 8.0f
#define FIRE_VEHICLE_DAMAGE 1.2f
#define FIRE_PED_VEHICLE_HEALTH 75.0f
#define FIRE_ON_VEHICLE_HEIGHT 0.15f
// - spreading: while fewer than FIRE_MAX_FIRES_TO_SPREAD burn, a new creeping fire is tried FIRE_SPREAD_MIN_DIST to
//   FIRE_SPREAD_MAX_DIST away, from FIRE_SPREAD_HEIGHT up and down to FIRE_SPREAD_MAX_DOWN_DIST below; a fire takes in
//   a weak one within FIRE_MERGE_DIST of it
#define FIRE_MAX_FIRES_TO_SPREAD 25
#define FIRE_SPREAD_MIN_DIST 2.0f
#define FIRE_SPREAD_MAX_DIST 3.0f
#define FIRE_SPREAD_HEIGHT 2.0f
#define FIRE_SPREAD_MAX_DOWN_DIST 10.0f
#define FIRE_MERGE_DIST 3.5f
// - the point light a burning fire adds
#define FIRE_LIGHT_RADIUS 8.0f

// CFireManager::Update's tuning
// - fire groups: the fires within FIRE_GROUP_RADIUS (2D) of the strongest one; a group stronger than
//   FIRE_GROUP_GLOW_STRENGTH casts a glow on the ground, and one stronger than FIRE_GROUP_CORONA_STRENGTH adds coronas
#define FIRE_GROUP_RADIUS 6.0f
#define FIRE_GROUP_GLOW_STRENGTH 4.0f
#define FIRE_GROUP_CORONA_STRENGTH 6.0f

// CCreepingFire: a cell's x is the frame counter's low CRFIRE_GRIDSIZE_SHIFT bits (CRFIRE_GRIDSIZE is 1 << it), and
// a creeping fire burns CREEPING_FIRE_BURN_TIME ms
#define CRFIRE_GRIDSIZE_SHIFT 5
#define CREEPING_FIRE_BURN_TIME 20000

class CFire
{
public:
    uint8 m_bActive : 1;
    uint8 m_bCreatedByScript : 1;
    uint8 m_bMakesNoise : 1;
    uint8 m_bBeingExtinguished : 1;
    uint8 m_bFirstGeneration : 1;
    uint16 ScriptReferenceIndex; // 0x02
    CVector m_vLocation;         // 0x04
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
