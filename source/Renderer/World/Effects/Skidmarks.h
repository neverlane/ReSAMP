#pragma once

#include "../../../Core/Maths/Vector.h"
#include "../../../Core/_types.h"

// the skidmark slots (CSkidmarks::aSkidmarks) and a skidmark's points
#define NUM_SKIDMARKS 32
#define NUM_SKIDMARK_POINTS 16

// how long a skidmark that's no longer laid takes to start fading and to go, in ms, by its points: a short one (fewer
// than SKIDMARK_SHORT_POINTS), a medium one (fewer than SKIDMARK_MEDIUM_POINTS) and a long one, also used for a full
// one or one whose blood changed
#define SKIDMARK_SHORT_POINTS 4
#define SKIDMARK_MEDIUM_POINTS 9
#define SKIDMARK_SHORT_FADE_TIME 2500
#define SKIDMARK_SHORT_REMOVE_TIME 5000
#define SKIDMARK_MEDIUM_FADE_TIME 5000
#define SKIDMARK_MEDIUM_REMOVE_TIME 10000
#define SKIDMARK_LONG_FADE_TIME 10000
#define SKIDMARK_LONG_REMOVE_TIME 20000
// RegisterOne adds a point at most this often (ms)
#define SKIDMARK_POINT_INTERVAL 100
// Render draws a skidmark this far above its points, and repeats the texture's V this often per point
#define SKIDMARK_HEIGHT_ABOVE_GROUND 0.1f
#define SKIDMARK_V_PER_POINT 5.01f

enum eSkidmarkType
{
    SKIDMARKTYPE_DEFAULT,
    SKIDMARKTYPE_MUDDY,
    SKIDMARKTYPE_SANDY,
    SKIDMARKTYPE_BLOODY,
};

class CActiveSkidmark
{
public:
    CVector aPoints[NUM_SKIDMARK_POINTS];
    float SidesX[NUM_SKIDMARK_POINTS];
    float SidesY[NUM_SKIDMARK_POINTS];
    uint32 ID;
    uint32 LastPointStoredTime;
    uint32 FadeOutTime;
    uint32 RemoveTime;
    eSkidmarkType Type;
    int16 NumPoints;
    uint8 Status;
    bool bUpdatedThisFrame;

    // Status's values: an active skidmark is still being laid; an inactive one fades out and is removed
    enum
    {
        EMPTY,
        ACTIVE,
        INACTIVE,
    };
};

class CSkidmarks
{
public:
    static CActiveSkidmark aSkidmarks[NUM_SKIDMARKS];
    static void Init();
    static void Shutdown();
    static void Clear();
    static void Update();
    static void Render();
    static void RegisterOne(uint32 ID, const CVector& Coors, float CarFrontX, float CarFrontY, bool* pMuddy, bool* pBloody, float Width);
    static void RegisterOne(uint32 ID, const CVector& Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type, bool* pBloody, float Width);
};
