#pragma once

#include "../../../Audio/Entities/AEWaterCannonAudioEntity.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../Core/_types.h"

#define NUM_WATERCANNON_POINTS 32            // a cannon's jet: a ring buffer of drops
#define NUM_WATERCANNONS 3
#define NUM_WATERCANNON_QUADS 3                   // a jet is drawn as this many crossed quads between each pair of drops
#define WATERCANNON_POINT_INTERVAL 150            // a new drop every WATERCANNON_POINT_INTERVAL ms
#define WATERCANNON_GRAVITY 0.004f
#define WATERCANNON_EXTINGUISH_RADIUS 2.0f
#define WATERCANNON_EXTINGUISH_STRENGTH 0.5f
#define WATERCANNON_PUSH_FRAME_MASK 3
#define WATERCANNON_MAX_SEGMENT_LENGTH_SQR 25.0f            // two drops are joined only when closer than this
#define WATERCANNON_PUSH_DIST_SQR 5.0f                      // a ped this near a drop is hit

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
    void BeforeRender();
    void PushPeds();
};

class CWaterCannons
{
public:
    static CWaterCannon aCannons[NUM_WATERCANNONS];
    static void Init();
    static void UpdateOne(uint32 ID, CVector* pCoors, CVector* pSpeed);
    static void Update();
    static void BeforeRender();
    static void Render();
};
