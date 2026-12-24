#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"

class CObject;

// the index into WaterCreatureManager_c::ms_waterCreatureInfos
enum
{
    WC_FISH1,
    WC_FISH2,
    WC_FISH3,
    WC_JELLYFISH1,
    WC_JELLYFISH2,
    WC_TURTLE,
    WC_DOLPHIN,
    MAX_WATER_CREATURE_MODELS,
};

// 0x2c bytes
typedef struct
{
    uint16 ModelIndex;
    uint8 minNum;
    uint8 maxNum;
    float minDepth;
    float minSpacing;
    float minGrouping;
    float maxGrouping;
    float minSpeed;
    float maxSpeed;
    float maxTurnAngle;
    float turnFreq;
    float collCheckDist;
} WaterCreatureInfo_t;

// 0x34 bytes
class WaterCreature_c : private ListItem_c
{
    friend class WaterCreatureManager_c;

    CObject* m_pObject;         // 0x8
    uint8 m_id;                 // 0xc
    bool m_delete;              // 0xd
    int8 m_speedBurstMult;      // 0xe
    uint16 m_speedBurstTime;    // 0x10
    uint16 m_speedBurstLength;  // 0x12
    float m_speed;              // 0x14
    float m_speedBurst;         // 0x18
    WaterCreature_c* m_pLeader; // 0x1c
    CVector m_offsetPos;        // 0x20
    float m_targetHeading;      // 0x2c
    bool m_processingCollision; // 0x30

public:
    WaterCreature_c();
    ~WaterCreature_c();
    bool Init(int32 id, CVector* pos, WaterCreature_c* pLeader, float waterLevel, float waterDepth);
    void Exit();
    void Update(float deltaTime);
};

// WaterCreatureManager_c's creatures at most, and the most one group (a leader and its followers) TryToExitGroup
// gathers
#define NUM_WATER_CREATURES 128
#define MAX_WATER_CREATURE_GROUP 32
// WaterCreatureManager_c::Update adds a group at most once in this many milliseconds, while the player is more than
// this much (in percent) under water: this far from the camera (in units), off screen, in water deeper than
// WATER_CREATURE_MIN_DEPTH
#define WATER_CREATURE_ADD_TIME 1000
#define WATER_CREATURE_MIN_WATER_COVER 50
#define WATER_CREATURE_ADD_MIN_DIST 25.0f
#define WATER_CREATURE_ADD_MAX_DIST 40.0f
#define WATER_CREATURE_MIN_DEPTH 4.5f
// GetRandomWaterCreatureId's chances, in percent, as running totals: a fish below the first, a jellyfish below the
// second, a turtle below the third, otherwise a dolphin
#define WATER_CREATURE_FISH_CHANCE 80
#define WATER_CREATURE_JELLYFISH_CHANCE 90
#define WATER_CREATURE_TURTLE_CHANCE 97
// a group whose creatures are all farther than this (squared, 60 units) from the camera is removed
#define WATER_CREATURE_REMOVE_DIST_SQR 3600.0f
// a creature this close (in units) to the player bursts away, for this long (in milliseconds); a colliding one bursts
// at random for the shorter times
#define WATER_CREATURE_SCARE_DIST 5.0f
#define WATER_CREATURE_SCARED_BURST_MIN_TIME 2000
#define WATER_CREATURE_SCARED_BURST_MAX_TIME 4500
#define WATER_CREATURE_RANDOM_BURST_MIN_TIME 1000
#define WATER_CREATURE_RANDOM_BURST_MAX_TIME 2500

class WaterCreatureManager_c
{
    friend class WaterCreature_c;

    static WaterCreatureInfo_t ms_waterCreatureInfos[MAX_WATER_CREATURE_MODELS];
    WaterCreature_c m_waterCreatureItems[NUM_WATER_CREATURES];
    List_c m_waterCreaturePool; // 0x1a00
    List_c m_waterCreatureList; // 0x1a0c
    int32 m_lastUpdateTime;     // 0x1a18

public:
    WaterCreatureManager_c();
    ~WaterCreatureManager_c();
    bool Init();
    void Exit();
    void Update(float deltaTime);
    int32 TryToFreeUpWaterCreatures(int32 numToFree);

private:
    int32 GetRandomWaterCreatureId();
    bool CanAddWaterCreatureAtPos(int32 id, CVector pos);
    void TryToExitGroup(WaterCreature_c* pWaterCreature);
};

extern WaterCreatureManager_c g_waterCreatureMan;
