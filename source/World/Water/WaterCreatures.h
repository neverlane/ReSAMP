#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"

class CObject;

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

class WaterCreature_c : private ListItem_c
{
    friend class WaterCreatureManager_c;

    CObject* m_pObject;
    uint8 m_id;
    bool m_delete;
    int8 m_speedBurstMult;
    uint16 m_speedBurstTime;
    uint16 m_speedBurstLength;
    float m_speed;
    float m_speedBurst;
    WaterCreature_c* m_pLeader;
    CVector m_offsetPos;
    float m_targetHeading;
    bool m_processingCollision;

public:
    WaterCreature_c();
    ~WaterCreature_c();
    bool Init(int32 id, CVector* pos, WaterCreature_c* pLeader, float waterLevel, float waterDepth);
    void Exit();
    void Update(float deltaTime);
};

#define NUM_WATER_CREATURES 128
#define MAX_WATER_CREATURE_GROUP 32
#define WATER_CREATURE_ADD_TIME 1000            // a group is added at most once in this many ms
#define WATER_CREATURE_MIN_WATER_COVER 50
#define WATER_CREATURE_ADD_MIN_DIST 25.0f
#define WATER_CREATURE_ADD_MAX_DIST 40.0f
#define WATER_CREATURE_MIN_DEPTH 4.5f
// in percent, as running totals; the rest are dolphins
#define WATER_CREATURE_FISH_CHANCE 80
#define WATER_CREATURE_JELLYFISH_CHANCE 90
#define WATER_CREATURE_TURTLE_CHANCE 97
#define WATER_CREATURE_REMOVE_DIST_SQR 3600.0f            // squared
#define WATER_CREATURE_SCARE_DIST 5.0f                    // in units
#define WATER_CREATURE_SCARED_BURST_MIN_TIME 2000
#define WATER_CREATURE_SCARED_BURST_MAX_TIME 4500
#define WATER_CREATURE_RANDOM_BURST_MIN_TIME 1000
#define WATER_CREATURE_RANDOM_BURST_MAX_TIME 2500

class WaterCreatureManager_c
{
    friend class WaterCreature_c;

    static WaterCreatureInfo_t ms_waterCreatureInfos[MAX_WATER_CREATURE_MODELS];
    WaterCreature_c m_waterCreatureItems[NUM_WATER_CREATURES];
    List_c m_waterCreaturePool;
    List_c m_waterCreatureList;
    int32 m_lastUpdateTime;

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
