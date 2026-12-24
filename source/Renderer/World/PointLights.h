#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CEntity;

struct CRegisteredPointLight
{
    CVector Coors;
    CVector Dir;
    float Range;
    float Red;
    float Green;
    float Blue;
    CEntity* pCastingEntity;
    uint8 Type;
    uint8 FogEffect;
    bool bCastsShadowFromPlayerCarAndPed;
};

#define NUM_POINTLIGHTS 32
// with ray traced lights: the street lamps of a dense area fill the original's, the nearest of all go to the build
#define NUM_POINTLIGHTS_RT 256
#define NUM_CACHED_MAP_READS 32 // ProcessVerticalLineUsingCache's ring of ground heights

// AddLight: a light is kept only within its range plus this of the camera
#define POINTLIGHT_CAMERA_MARGIN 15.0f
// RenderFogEffect: the fog's radius around a FOGEFF_ON and a FOGEFF_ALWAYS light (whose foggyness is fixed), how far a
// directional light's fog reaches, the grids the fog's sprites are placed on (a directional light's and the others'),
// and the camera distances the sprites are drawn within (full up to the nearer)
#define POINTLIGHT_FOG_RADIUS 9.0f
#define POINTLIGHT_FOG_ALWAYS_RADIUS 3.0f
#define POINTLIGHT_FOG_ALWAYS_FOGGYNESS 0.4f
#define POINTLIGHT_DIRECTIONAL_FOG_LENGTH 12.0f
#define POINTLIGHT_DIRECTIONAL_FOG_GRID 4
#define POINTLIGHT_FOG_GRID 2
#define POINTLIGHT_FOG_CAMERA_DIST 15.0f
#define POINTLIGHT_FOG_FULL_CAMERA_DIST 7.5f
// ProcessVerticalLineUsingCache: how far below the point the ground is looked for
#define POINTLIGHT_GROUND_TEST_DEPTH 20.0f

class CPointLights
{
public:
    // light types and fog effects (CRegisteredPointLight's Type and FogEffect)
    enum
    {
        PLTYPE_POINTLIGHT,
        PLTYPE_DIRECTIONAL,
        PLTYPE_ANTILIGHT,
        PLTYPE_ONLYFOGEFFECT_ALWAYS,
        PLTYPE_ONLYFOGEFFECT,
        PLTYPE_SMOG,
    };
    enum
    {
        FOGEFF_OFF,
        FOGEFF_ON,
        FOGEFF_ALWAYS,
    };
    static CRegisteredPointLight aLights[NUM_POINTLIGHTS_RT];
    static int32 NumLights;
    static CVector aCachedMapReads[NUM_CACHED_MAP_READS];
    static float aCachedMapReadResults[NUM_CACHED_MAP_READS];
    static int32 NextCachedValue;
    static void Init();
    static void InitForFrame()
    {
        NumLights = 0;
    }
    static void AddLight(uint8 Type, CVector Coors, CVector Dir, float Range, float Red, float Green, float Blue, uint8 FogEffect, bool bCastsShadowFromPlayerCarAndPed,
                         CEntity* pArgCastingEntity);
    static float GenerateLightsAffectingObject(const CVector* pCoors, float* pPointLightsTotal, CEntity* pEntity);
    static void RemoveLightsAffectingObject();
    static void RenderFogEffect();
    static bool ProcessVerticalLineUsingCache(CVector Coors, float* pResult);
};
