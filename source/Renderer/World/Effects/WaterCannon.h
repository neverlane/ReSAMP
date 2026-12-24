#pragma once

#include "../../../Audio/Entities/AEWaterCannonAudioEntity.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../Core/_types.h"

#define NUM_WATERCANNON_POINTS 32 // a cannon's jet: a ring buffer of drops
#define NUM_WATERCANNONS 3
// a jet is drawn as this many crossed quads between each pair of drops
#define NUM_WATERCANNON_QUADS 3
// Update_OncePerFrame: a new drop slot every WATERCANNON_POINT_INTERVAL ms, the drops' fall per time step, the fires
// they put out (ExtinguishPointWithWater's radius and strength) and PushPeds every WATERCANNON_PUSH_FRAME_MASK + 1
// frames
#define WATERCANNON_POINT_INTERVAL 150
#define WATERCANNON_GRAVITY 0.004f
#define WATERCANNON_EXTINGUISH_RADIUS 2.0f
#define WATERCANNON_EXTINGUISH_STRENGTH 0.5f
#define WATERCANNON_PUSH_FRAME_MASK 3
// Render joins two drops only when they're closer than this (squared)
#define WATERCANNON_MAX_SEGMENT_LENGTH_SQR 25.0f
// PushPeds hits a ped this near a drop (squared)
#define WATERCANNON_PUSH_DIST_SQR 5.0f

class CWaterCannon
{
public:
    uint32 ID;
    int16 PointClosestToOrigin;
    uint32 LastTimeElementStored;
    CVector aPoints[NUM_WATERCANNON_POINTS];
    CVector aSpeed[NUM_WATERCANNON_POINTS];
    bool aPointsUsed[NUM_WATERCANNON_POINTS];
    CAEWaterCannonAudioEntity m_AEWaterCannonAudioEntity;
    void Init();
    void Update_OncePerFrame(int16 StreamNumber);
    void Update_NewInput(CVector* pCoors, CVector* pSpeed);
    void Render();
    void PushPeds();
};

class CWaterCannons
{
public:
    static CWaterCannon aCannons[NUM_WATERCANNONS];
    static void Init();
    static void UpdateOne(uint32 ID, CVector* pCoors, CVector* pSpeed);
    static void Update();
    static void Render();
};
