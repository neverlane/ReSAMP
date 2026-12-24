#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CEntity;

struct CFlareDefinition
{
    float Position;
    float Size;
    int16 RedMult;
    int16 GreenMult;
    int16 BlueMult;
    int16 IntensityMult;
    int16 Sprite;
};

class CRegisteredCorona
{
public:
    CVector Coordinates;
    uintptr_t Identifier;
    rw::Texture* pTex;
    float Size;
    float NormalAngle;
    float Range;
    float PullTowardsCam;
    float HeightAboveGround;
    float FadeSpeed;
    uint8 Red;
    uint8 Green;
    uint8 Blue;
    uint8 Intensity;
    uint8 FadedIntensity;
    uint8 RegisteredThisFrame;
    uint8 FlareType;
    uint8 ReflectionType;
    uint8 LOSCheck : 1;
    uint8 OffScreen : 1;
    uint8 JustCreated;
    uint8 NeonFade : 1;
    uint8 OnlyFromBelow : 1;
    uint8 bHasValidHeightAboveGround : 1;
    uint8 WhiteCore : 1;
    uint8 bIsAttachedToEntity : 1;
    CEntity* pEntityAttachedTo;
    void Update();
};

// a define, as an enum constant would cost every including unit a symbol
#define MAX_NUM_CORONAS 64
// the coronas' IDs are usually their owner's address; these two small ones are the sun's
#define SPECIALCORONA_SUNCORE 1
#define SPECIALCORONA_SUNCORONA 2

// gpCoronaTexture's slots, one per CORONATYPE_ up to CORONATYPE_NONE, and the length of the sprite names Init reads
// them by
#define NUM_CORONA_TEXTURES 10
#define CORONA_SPRITE_NAME_LEN 26
// SunFlareDef's and HeadLightsFlareDef's size (an entry with Sprite 0 ends each list)
#define MAX_NUM_FLARE_DEFINITIONS 27

// CCoronas::Update's camera look bits: when they change, the coronas take their new brightness at once for this many
// frames
#define CORONA_CAMLOOK_LEFT 1
#define CORONA_CAMLOOK_RIGHT 2
#define CORONA_CAMLOOK_BEHIND 4
#define CORONA_CAMLOOK_BEHIND_DIRECTION 8
#define CORONA_BRIGHTNESS_CHANGE_FRAMES 3
// LightsMult: the visible sun's corona dims it to the least, at this rate per time step, and it comes back to 1 at the
// slower rate
#define CORONA_LIGHTSMULT_MIN 0.6f
#define CORONA_LIGHTSMULT_DIM_RATE 0.06f
#define CORONA_LIGHTSMULT_RECOVER_RATE 0.03f

// GetDayNightBalance's minutes since midnight: full night until 6:00, day from 7:00 to 20:00, full night again from
// 21:00, fading in between
#define DAYNIGHT_NIGHT_END_MINUTES 360.0f
#define DAYNIGHT_DAY_START_MINUTES 420.0f
#define DAYNIGHT_DAY_END_MINUTES 1200.0f
#define DAYNIGHT_NIGHT_START_MINUTES 1260.0f
// 0 by day, 1 at night
float GetDayNightBalance();

// RenderReflections: how far down a corona's ground is looked for, the greatest height above it that is still
// reflected, the reflections' greatest range and their brightness at ground level
#define CORONA_GROUND_TEST_DEPTH (-1000.0f)
#define CORONA_REFLECTION_MAX_HEIGHT 20.0f
#define CORONA_REFLECTION_MAX_RANGE 55.0f
#define CORONA_REFLECTION_BRIGHTNESS 230.0f

// RenderSunReflection: FadeVectorLocation's fade distance past a place's range, how far out the sun's reflection on the
// sea starts, and its segments
#define SUN_REFLECTION_FADE_DIST 100.0f
#define SUN_REFLECTION_DIST 40.0f
#define NUM_SUN_REFLECTION_SEGMENTS 20

// RegisterCorona's neon fade: a neon corona isn't drawn nearer than this, and fades in up to the far distance
#define CORONA_NEON_FADE_NEAR_DIST 35.0f
#define CORONA_NEON_FADE_FAR_DIST 50.0f

// DoSunAndMoon: the sun's distance as a share of the far clip plane, its core's and corona's size per CTimeCycle sun
// size, their range, and the screen position that marks the sun as off screen
#define SUN_DIST_FARCLIP_MULT 0.95f
#define SUN_CORE_SIZE_MULT 27.335f
#define SUN_CORONA_SIZE_MULT 60.0f
#define SUN_CORONA_RANGE 999999.88f
#define SUN_SCREEN_OFFSCREEN 1000000.0f
// the far clip the sun is placed by is capped, so a long draw distance doesn't shrink it
#define SUN_MAX_FARCLIP 600.0f

// RegisterCorona's usual arguments: the pull towards the camera and the fade speed
#define CORONA_DEFAULT_PULL_TOWARDS_CAM 1.5f
#define CORONA_DEFAULT_FADE_SPEED 15.0f

class CCoronas
{
public:
    enum
    {
        CORONATYPE_SHINYSTAR,
        CORONATYPE_HEADLIGHT,
        CORONATYPE_MOON,
        CORONATYPE_REFLECTION,
        CORONATYPE_HEADLIGHTLINE,
        CORONATYPE_HEX,
        CORONATYPE_CIRCLE,
        CORONATYPE_RING,
        CORONATYPE_STREAK,
        CORONATYPE_TORUS,
        CORONATYPE_NONE,
    };
    enum
    {
        FLARETYPE_NONE,
        FLARETYPE_SUN,
        FLARETYPE_HEADLIGHTS,
    };
    enum
    {
        LOSCHECK_OFF,
        LOSCHECK_ON,
    };
    enum
    {
        CORREFL_NONE,
        CORREFL_SIMPLE,
    };
    enum
    {
        TRAIL_OFF,
        TRAIL_ON,
    };

    static float LightsMult;
    static float SunScreenX;
    static float SunScreenY;
    static bool SunBlockedByClouds;
    static int32 bChangeBrightnessImmediately;
    static uint32 MoonSize;
    static int32 NumCoronas;
    static CRegisteredCorona aCoronas[MAX_NUM_CORONAS];
    static void Update();
    static void Render();
    static void RenderReflections();
    static void RenderSunReflection();
    static void Init();
    static void Shutdown();
    static void RegisterCorona(uintptr_t ID, CEntity* pAttachedToEntity, uint8 R, uint8 G, uint8 B, uint8 Intensity, const CVector& Coors, float Size, float Range,
                               uint8 CoronaType, uint8 FlareType, uint8 ReflType, uint8 LOSCheck, uint8 UsesTrails, float fNormalAngle, bool bNeonFade, float ArgPullTowardsCam,
                               bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow, bool bWhiteCore);
    static void RegisterCorona(uintptr_t ID, CEntity* pAttachedToEntity, uint8 R, uint8 G, uint8 B, uint8 Intensity, const CVector& Coors, float Size, float Range,
                               rw::Texture* pCoronaTex, uint8 FlareType, uint8 ReflType, uint8 LOSCheck, uint8 UsesTrails, float fNormalAngle, bool bNeonFade,
                               float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow, bool bWhiteCore);
    static void UpdateCoronaCoors(uintptr_t ID, const CVector& Coors, float Range, float fNormalAngle);
    static void DoSunAndMoon();
};

// defined in Coronas.cpp
extern rw::Texture* gpCoronaTexture[NUM_CORONA_TEXTURES];
