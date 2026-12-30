#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

enum
{
    CACT_NONE,
    CACT_FLYAWAYATRANDOM,
    CACT_FLYTOWARDSCAM,
};

class CBird
{
public:
    CVector Coors;
    CVector Speed;
    CVector DesiredSpeed;
    float Orientation;
    uint32 StartMovementTime;
    uint32 FlapTime;
    float Scale;
    float Range;
    uint8 Activity;            // CACT_*
    uint8 R;
    uint8 G;
    uint8 B;
    uint8 WingR;
    uint8 WingG;
    uint8 WingB;
    bool bActive;
    bool bCircle;
};

#define MAX_NUM_BIRDS 6
#define MAX_NUM_VULTURES 3

// a flock is created this far from the camera, a bird is removed once it's further away
#define BIRD_RANGE_SEAGULL 45.0f
#define BIRD_RANGE_VULTURE 80.0f
#define BIRD_RANGE_PIGEON 40.0f
// a flock at most once every BIRDS_CREATION_FRAME_MASK + 1 frames at 30 fps
#define BIRDS_CREATION_FRAME_MASK 511
#define BIRDS_CREATION_START_HOUR 5
#define BIRDS_CREATION_END_HOUR 22
#define BIRDS_SEAGULL_WATER_DIST 30.0f
#define BIRD_GLIDE_FLAP_TIME 1000000            // a gliding vulture's FlapTime: one flap every 1000 seconds
#define BIRD_VERTICES_PER_HALF 8
#define BIRD_INDICES_PER_HALF 30
#define BIRD_SHOT_RADIUS 0.5f

class CBirds
{
public:
    enum
    {
        SEAGULL,
        VULTURE,
        PIGEON,
    };
    static int32 NumberOfBirds;
    static bool bHasBirdBeenShot;
    static CVector BirdShotAt;
    static CBird aBirds[MAX_NUM_BIRDS];
    static void Init();
    static void Update();
    static void CreateNumberOfBirds(CVector CreationCoors, CVector TargetCoors, int32 NumBirdsToBeCreated, int32 Type, bool bLineTest);
    static void Render();
    static void Shutdown();
    static void HandleGunShot(const CVector* pShotStart, const CVector* pShotEnd);
};
