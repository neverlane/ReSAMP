#include "RtShadows.h"

#include "../../World/Weather/Weather.h"

#ifdef RW_VULKAN
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/TimeModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/Tasks/TaskJumpFall.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Game.h"
#include "../../World/Sector.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/World.h"
#include "../Draw.h"
#include "../Pipes/CustomBuildingDNPipeline.h"
#include "../Pipes/CustomPipelinesCommon.h"
#include "../RenderZone.h"
#include "../RwStuff/Lights.h"
#include "Effects/SpecialFX.h"
#include "PointLights.h"
#include "VisibilityPlugins.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// entities further than this from the camera cast no shadow
static const float RT_SHADOW_CASTER_RANGE = 200.0f;
// optimisation: casters nearer than this sway with the wind as they're drawn, each with a blas of its own refitted
// every frame. further ones keep their still shape
static const float RT_SHADOW_WIND_RANGE = 60.0f;
// the stencil shadows' darkness (sa-mp's alpha), scaled by the timecycle's shadow strength
static const float RT_SHADOW_ALPHA = 80.0f;
// the moon's shadows are this much of the sun's
static const float RT_SHADOW_MOON_STRENGTH = 0.45f;
// the sun's shadows fade out as its height (the z of the vector to it) goes down to the horizon, the moon's come
// in after it has gone below. in between neither casts any, so the direction switches unseen
static const float RT_SHADOW_SUN_FADE_LOW = 0.02f;
static const float RT_SHADOW_SUN_FADE_HIGH = 0.15f;
static const float RT_SHADOW_MOON_FADE_LOW = -0.15f;
static const float RT_SHADOW_MOON_FADE_HIGH = -0.02f;
// the ambient occlusion: how dark the fully occluded is, how far its rays go and how far from the camera it fades
// out to
static const float RT_AO_STRENGTH = 0.85f;
static const float RT_AO_RADIUS = 2.5f;
// the sky's occlusion with it: how dark where the sky's hidden, how far its rays look for what hides it
static const float RT_SKY_STRENGTH = 0.5f;
static const float RT_SKY_LENGTH = 30.0f;
// how far from the camera it fades out to, its rays' casters within the sun's
static const float RT_SKY_RANGE = RT_SHADOW_CASTER_RANGE - RT_SKY_LENGTH;
// how much the sun's shadows take the sky's colour, it's what lights them
static const float RT_SKY_TINT = 0.35f;
// how big the sun is, its radius as a tangent, and the lights in units: their shadows soften further from what
// casts them
static const float RT_SUN_SOFTNESS = 0.02f;
static const float RT_LIGHT_SIZE = 0.15f;
// the sun's light the air scatters: how bright, how dense the air is and how far along the view it's looked for
static const float RT_SCATTER_BRIGHTNESS = 0.6f;
static const float RT_SCATTER_DENSITY = 0.004f;
static const float RT_SCATTER_LENGTH = 250.0f;
// the low sun's rays are longer and stronger: up to this much more, below this height of the direction to it
static const float RT_SCATTER_LOW_SUN = 1.0f;
static const float RT_SCATTER_LOW_SUN_HEIGHT = 0.35f;
static const float RT_AO_RANGE = 80.0f;
// the screen space one's, without ray tracing
static const float SSAO_STRENGTH = 0.7f;
static const float SSAO_RADIUS = 1.0f;
static const float SSAO_RANGE = 80.0f;

// the ray traced reflections: how far round the camera what they show is added, the ones out of the view too, and how
// far their rays look. past them the sky and the fog
static const float RT_REFLECT_RANGE = 200.0f;
static const float RT_REFLECT_RAY_RANGE = 300.0f;
// the rain's ripples on the wet ground (the extra settings' Rain Effects): their time wraps at this many ms, a whole
// number of rtwetblend.frag's ripple periods (1.2 s)
static const uint32 RT_RIPPLE_TIME_WRAP = 600000;

// the lights: how far round the view their casters are added, a headlight's range, cone and colour, and what scales
// the lights' colours
static const float RT_LIGHT_CASTER_RANGE = 80.0f;
static const float RT_LIGHT_CASTER_MARGIN = 12.0f;
static const float RT_HEADLIGHT_RANGE = 30.0f;
static const float RT_HEADLIGHT_SPOT_COS = 0.8f;
static const float RT_HEADLIGHT_BRIGHTNESS = 3.0f;
static const float RT_HEADLIGHT_OUT = 0.5f;
// a tail light's, wider and shorter, and its colour as a brake light and as a tail light
static const float RT_TAILLIGHT_RANGE = 7.0f;
static const float RT_TAILLIGHT_SPOT_COS = 0.2f;
static const float RT_TAILLIGHT_OUT = 0.3f;
static const float RT_BRAKELIGHT_COLOUR[3] = {1.2f, 0.04f, 0.02f};
static const float RT_TAILLIGHT_COLOUR[3] = {0.35f, 0.01f, 0.005f};
// a searchlight's: how much past its target it reaches, its brightness and how much off its source it starts, the
// heli's body is round it
static const float RT_SEARCHLIGHT_REACH = 1.5f;
static const float RT_SEARCHLIGHT_BRIGHTNESS = 4.0f;
static const float RT_SEARCHLIGHT_OUT = 1.5f;
// the vehicles' lights and the searchlights stored for a build, the nearest of them go to it
static const int32 RT_MAX_SPOT_LIGHTS = 128;
// the flashes kept until they've faded
static const int32 RT_MAX_FLASHES = 64;
#endif
// how much more the air scatters in each weather, the hazier the more (stalker's sun_shafts_intensity). past the
// table, sa-mp's own ones, as in the clear ones
static const float RT_SCATTER_WEATHER[] = {
    1.0f, 1.0f, 1.8f, 1.8f, 0.6f, // la: extra sunny, sunny, extra sunny smog, sunny smog, cloudy
    1.0f, 1.0f, 0.6f, 0.4f, 2.0f, // sf: sunny, extra sunny, cloudy, rainy, foggy
    0.9f, 0.9f, 0.6f,             // vegas: sunny, extra sunny, cloudy
    1.0f, 1.0f, 0.6f, 0.4f,       // countryside: extra sunny, sunny, cloudy, rainy
    1.2f, 1.2f, 2.0f,             // desert: extra sunny, sunny, sandstorm
    0.0f,                         // underwater
};
// a muzzle's flash: its range, colour and how long it fades over, a big gun's
static const float RT_MUZZLE_FLASH_RANGE = 7.0f;
static const float RT_MUZZLE_FLASH_COLOUR[3] = {1.0f, 0.77f, 0.33f};
static const uint32 RT_MUZZLE_FLASH_TIME = 60;
// how far from a muzzle flash what's round it doesn't shadow it: the shooter's arms and gun, a drive by's vehicle,
// flashing with every shot threw big shadows that jerked about
static const float RT_MUZZLE_FLASH_CLEAR = 1.5f;
static const float RT_BIG_MUZZLE_FLASH_RANGE = 16.0f;
static const float RT_BIG_MUZZLE_FLASH_COLOUR[3] = {2.13f, 1.4f, 0.53f};
static const uint32 RT_BIG_MUZZLE_FLASH_TIME = 150;
// an explosion's first flash: its range, a big and a small one's, its colour, a small one's dimmer, and how long it
// fades over
static const float RT_EXPLOSION_FLASH_RANGE = 60.0f;
static const float RT_SMALL_EXPLOSION_FLASH_RANGE = 35.0f;
static const float RT_EXPLOSION_FLASH_COLOUR[3] = {5.33f, 4.27f, 3.0f};
static const float RT_SMALL_EXPLOSION_FLASH_DIM = 0.6f;
static const uint32 RT_EXPLOSION_FLASH_TIME = 250;
// a flame's flicker: its lowest, and its waves' speeds in radians per second
static const float RT_FLICKER_LOW = 0.7f;
static const float RT_FLICKER_SPEED[3] = {11.0f, 17.0f, 29.0f};
#ifdef RW_VULKAN
// a spark's flash: how far out from where it's struck, its range, colour and how long it fades over, the shortest
// time between a source's, and the sources timed at once (the longest unheard of gives way)
static const float RT_SPARK_OUT = 0.3f;
static const float RT_SPARK_RANGE = 3.0f;
static const float RT_SPARK_COLOUR[3] = {1.4f, 0.9f, 0.3f};
static const uint32 RT_SPARK_TIME = 70;
static const uint32 RT_SPARK_INTERVAL = 50;
static const int32 RT_SPARK_SOURCES = 16;
// what the lights add is a share of the pixel's lit colour, at night darker, so they're brighter by it
static const float RT_LIGHT_GAIN_DAY = 1.5f;
static const float RT_LIGHT_GAIN_NIGHT = 5.0f;
// the volumetric lights, the air round the lights glowing: how bright by a light's colour as it lights, a point
// light's and a spot light's, at a density of 1
static const float RT_LIGHT_HAZE_POINT = 0.03f;
static const float RT_LIGHT_HAZE_SPOT = 0.06f;
// a dim light glows as one this bright at least, in its colour: the street lamps' are dimmed by their pools' alpha
static const float RT_LIGHT_HAZE_MIN_LEVEL = 1.0f;
// the glow's core, a point light's and a spot light's radius: nearer than it to the light it's no brighter
static const float RT_LIGHT_HAZE_CORE_POINT = 0.25f;
static const float RT_LIGHT_HAZE_CORE_SPOT = 0.6f;
// the air's density: in the clear, scaled by RT_SCATTER_WEATHER, and what the rain and the fog add
static const float RT_LIGHT_HAZE_CLEAR = 0.3f;
static const float RT_LIGHT_HAZE_RAIN = 0.7f;
static const float RT_LIGHT_HAZE_FOG = 1.0f;
// it comes in with the night's lighting, between these day and night balances
static const float RT_LIGHT_HAZE_DARK_LOW = 0.1f;
static const float RT_LIGHT_HAZE_DARK_HIGH = 0.7f;
// the most lights that glow, the nearest, and how far from the camera their range may be, they fade out over its
// last quarter
static const int32 RT_LIGHT_HAZE_MAX = 12;
static const float RT_LIGHT_HAZE_RANGE = 80.0f;

// this frame has a sun that casts shadows, ambient occlusion, lights
static bool s_bSun;
static bool s_bAo;
static bool s_bLights;
// and reflections
static bool s_bReflections;
// the vehicles' lights and the searchlights stored for the next build
static rw::vk::RtLight s_aSpotLights[RT_MAX_SPOT_LIGHTS];
static int32 s_nSpotLights;
struct RtFlash
{
    rw::vk::RtLight light;
    uint32 nStart;
    uint32 nTime;
};
static RtFlash s_aFlashes[RT_MAX_FLASHES];
static int32 s_nFlashes;
// how far from the camera the casters are added
static float s_fCasterRange;
// where the casters are added from
static rw::V3d s_camPos;
// optimisation: casters whose shadows can't reach the view aren't added. how far they go, in the camera's space
static CVector s_vecShadowView;
// the entities' bounds aren't exact, ped weapons and such stick out of them
static const float RT_SHADOW_CULL_MARGIN = 1.0f;
// the water has drawn them
static bool s_bRenderedOnWater;

#endif

static float GetScatterWeather(int16 nWeather)
{
    return nWeather >= 0 && nWeather < (int16)(sizeof(RT_SCATTER_WEATHER) / sizeof(RT_SCATTER_WEATHER[0])) ? RT_SCATTER_WEATHER[nWeather] : 1.0f;
}

float GetRtScatterWeather()
{
    return GetScatterWeather(CWeather::OldWeatherType) * (1.0f - CWeather::InterpolationValue) + GetScatterWeather(CWeather::NewWeatherType) * CWeather::InterpolationValue;
}

bool AreRtShadowsEnabled()
{
#ifdef RW_VULKAN
    // the extra graphics settings' ray tracing, off where the device can't
    return CExtraSettings::Get(EXTRA_SETTING_RAY_TRACING) != 0;
#else
    return false;
#endif
}

bool AreRtReflectionsEnabled()
{
#ifdef RW_VULKAN
    return CustomPipeGetReflectionMode() == 2 && rw::vk::rtSupported();
#else
    return false;
#endif
}

bool AreRtLightsEnabled()
{
#ifdef RW_VULKAN
    return AreRtShadowsEnabled() && CExtraSettings::Get(EXTRA_SETTING_RT_LIGHTS) != 0;
#else
    return false;
#endif
}

#ifdef RW_VULKAN
// out of the body round the lamp by fOut, it would shadow its own light
static void AddSpotLight(const CVector& vecPos, const CVector& vecDir, float fOut, float fRange, float fSpotCos, const float* pColour)
{
    if (s_nSpotLights >= RT_MAX_SPOT_LIGHTS)
        return;
    rw::vk::RtLight& light = s_aSpotLights[s_nSpotLights++];
    CVector vecLight = vecPos + vecDir * fOut;
    light.pos = *(rw::V3d*)&vecLight;
    light.range = fRange;
    light.dir = *(rw::V3d*)&vecDir;
    light.spotCos = fSpotCos;
    light.color[0] = pColour[0];
    light.color[1] = pColour[1];
    light.color[2] = pColour[2];
    light.clear = 0.0f;
}
#endif

void RtShadowsAddHeadLight(const CVector& vecPos, const CVector& vecDir)
{
#ifdef RW_VULKAN
    static const float aColour[3] = {RT_HEADLIGHT_BRIGHTNESS, RT_HEADLIGHT_BRIGHTNESS, RT_HEADLIGHT_BRIGHTNESS};
    AddSpotLight(vecPos, vecDir, RT_HEADLIGHT_OUT, RT_HEADLIGHT_RANGE, RT_HEADLIGHT_SPOT_COS, aColour);
#endif
}

void RtShadowsAddTailLight(const CVector& vecPos, const CVector& vecDir, bool bBrake)
{
#ifdef RW_VULKAN
    AddSpotLight(vecPos, vecDir, RT_TAILLIGHT_OUT, RT_TAILLIGHT_RANGE, RT_TAILLIGHT_SPOT_COS, bBrake ? RT_BRAKELIGHT_COLOUR : RT_TAILLIGHT_COLOUR);
#endif
}

void RtShadowsAddFlash(const CVector& vecPos, float fRange, float fRed, float fGreen, float fBlue, uint32 nTime, float fClear)
{
#ifdef RW_VULKAN
    if (!AreRtLightsEnabled() || nTime == 0)
        return;
    // a full list drops its oldest
    if (s_nFlashes >= RT_MAX_FLASHES)
    {
        memmove(&s_aFlashes[0], &s_aFlashes[1], (RT_MAX_FLASHES - 1) * sizeof(RtFlash));
        s_nFlashes--;
    }
    RtFlash& flash = s_aFlashes[s_nFlashes++];
    flash.light.pos = *(rw::V3d*)&vecPos;
    flash.light.range = fRange;
    flash.light.dir.x = flash.light.dir.y = flash.light.dir.z = 0.0f;
    flash.light.spotCos = 0.0f;
    flash.light.color[0] = fRed;
    flash.light.color[1] = fGreen;
    flash.light.color[2] = fBlue;
    flash.light.clear = fClear;
    flash.nStart = CTimer::GetTimeInMilliseconds();
    flash.nTime = nTime;
#endif
}

void RtShadowsAddLight(const CVector& vecPos, float fRange, float fRed, float fGreen, float fBlue, float fClear, const CVector& vecHaze)
{
#ifdef RW_VULKAN
    if (!AreRtLightsEnabled() || s_nSpotLights >= RT_MAX_SPOT_LIGHTS)
        return;
    rw::vk::RtLight& light = s_aSpotLights[s_nSpotLights++];
    light.pos = *(rw::V3d*)&vecPos;
    light.range = fRange;
    // a point light's dir is where its haze is, from it
    light.dir = *(rw::V3d*)&vecHaze;
    light.spotCos = 0.0f;
    light.color[0] = fRed;
    light.color[1] = fGreen;
    light.color[2] = fBlue;
    light.clear = fClear;
#endif
}

void RtShadowsAddMuzzleFlash(const CVector& vecPos)
{
    RtShadowsAddFlash(vecPos, RT_MUZZLE_FLASH_RANGE, RT_MUZZLE_FLASH_COLOUR[0], RT_MUZZLE_FLASH_COLOUR[1], RT_MUZZLE_FLASH_COLOUR[2], RT_MUZZLE_FLASH_TIME, RT_MUZZLE_FLASH_CLEAR);
}

void RtShadowsAddBigMuzzleFlash(const CVector& vecPos)
{
    RtShadowsAddFlash(vecPos, RT_BIG_MUZZLE_FLASH_RANGE, RT_BIG_MUZZLE_FLASH_COLOUR[0], RT_BIG_MUZZLE_FLASH_COLOUR[1], RT_BIG_MUZZLE_FLASH_COLOUR[2], RT_BIG_MUZZLE_FLASH_TIME,
                      RT_MUZZLE_FLASH_CLEAR);
}

void RtShadowsAddExplosionFlash(const CVector& vecPos, bool bBig)
{
    float fDim = bBig ? 1.0f : RT_SMALL_EXPLOSION_FLASH_DIM;
    RtShadowsAddFlash(vecPos, bBig ? RT_EXPLOSION_FLASH_RANGE : RT_SMALL_EXPLOSION_FLASH_RANGE, RT_EXPLOSION_FLASH_COLOUR[0] * fDim, RT_EXPLOSION_FLASH_COLOUR[1] * fDim,
                      RT_EXPLOSION_FLASH_COLOUR[2] * fDim, RT_EXPLOSION_FLASH_TIME);
}

float RtShadowsFlicker(uint32 nSeed)
{
    // the seconds wrap where the waves' phases are still smooth enough, and stay precise
    float fSeconds = (CTimer::GetTimeInMilliseconds() % 1000000) / 1000.0f;
    float fPhase = nSeed * 1.7f;
    float fWave = CMaths::Sin(fSeconds * RT_FLICKER_SPEED[0] + fPhase) * 0.5f + CMaths::Sin(fSeconds * RT_FLICKER_SPEED[1] + fPhase * 2.3f) * 0.3f +
                  CMaths::Sin(fSeconds * RT_FLICKER_SPEED[2] + fPhase * 0.7f) * 0.2f;
    return RT_FLICKER_LOW + (1.0f - RT_FLICKER_LOW) * (fWave * 0.5f + 0.5f);
}

void RtShadowsAddSpark(const CVector& vecPos, const CVector& vecOut, const void* pSource)
{
#ifdef RW_VULKAN
    struct SparkSource
    {
        const void* pSource;
        uint32 nLastTime;
    };
    static SparkSource aSources[RT_SPARK_SOURCES];
    if (!AreRtLightsEnabled())
        return;
    uint32 nNow = CTimer::GetTimeInMilliseconds();
    SparkSource* pFound = NULL;
    SparkSource* pOldest = &aSources[0];
    for (int32 i = 0; i < RT_SPARK_SOURCES; i++)
    {
        if (aSources[i].pSource == pSource)
        {
            pFound = &aSources[i];
            break;
        }
        if (nNow - aSources[i].nLastTime > nNow - pOldest->nLastTime)
            pOldest = &aSources[i];
    }
    if (pFound && nNow - pFound->nLastTime < RT_SPARK_INTERVAL)
        return;
    if (!pFound)
    {
        pFound = pOldest;
        pFound->pSource = pSource;
    }
    pFound->nLastTime = nNow;
    RtShadowsAddFlash(vecPos + vecOut * RT_SPARK_OUT, RT_SPARK_RANGE, RT_SPARK_COLOUR[0], RT_SPARK_COLOUR[1], RT_SPARK_COLOUR[2], RT_SPARK_TIME);
#endif
}

void RtShadowsAddSearchLight(const CVector& vecSource, const CVector& vecTarget, float fTanCone, float fBrightness)
{
#ifdef RW_VULKAN
    CVector vecDir = vecTarget - vecSource;
    float fDist = vecDir.Magnitude();
    if (fDist < 0.01f)
        return;
    vecDir /= fDist;
    float fSpotCos = 1.0f / CMaths::Sqrt(1.0f + fTanCone * fTanCone);
    float fColour = RT_SEARCHLIGHT_BRIGHTNESS * fBrightness;
    float aColour[3] = {fColour * 200.0f / 255.0f, fColour * 200.0f / 255.0f, fColour};
    AddSpotLight(vecSource, vecDir, RT_SEARCHLIGHT_OUT, fDist * RT_SEARCHLIGHT_REACH, fSpotCos, aColour);
#endif
}

#ifdef RW_VULKAN
#ifdef TRACY_ENABLE
// the atomics added this frame, and the ones of them swaying with the wind
static int32 s_nCasters;
static int32 s_nWindCasters;
static int32 s_nCulledCasters;
#endif

// the caster's sphere swept along vecSweep in the camera's space, against the view's planes as
// CCamera::IsSphereVisible tests them, up to fRange
static bool CanReachView(const CVector& vecCentre, float fRadius, const CVector& vecSweep, float fRange)
{
    CVector vecA = TheCamera.GetInverseMatrix() * vecCentre;
    CVector vecB = vecA + vecSweep;
    float fR = fRadius + RT_SHADOW_CULL_MARGIN;
    float fFar = CMaths::Min(CDraw::GetFarClipZ(), fRange);
    if (CMaths::Max(vecA.y, vecB.y) + fR < CDraw::GetNearClipZ())
        return false;
    if (CMaths::Min(vecA.y, vecB.y) - fR > fFar)
        return false;
    const CVector& vecLeft = TheCamera.GetLeftFrustumNormal();
    if (vecA.x * vecLeft.x + vecA.y * vecLeft.y > fR && vecB.x * vecLeft.x + vecB.y * vecLeft.y > fR)
        return false;
    const CVector& vecRight = TheCamera.GetRightFrustumNormal();
    if (vecA.x * vecRight.x + vecA.y * vecRight.y > fR && vecB.x * vecRight.x + vecB.y * vecRight.y > fR)
        return false;
    const CVector& vecBottom = TheCamera.GetBottomFrustumNormal();
    if (vecA.y * vecBottom.y + vecA.z * vecBottom.z > fR && vecB.y * vecBottom.y + vecB.z * vecBottom.z > fR)
        return false;
    const CVector& vecTop = TheCamera.GetTopFrustumNormal();
    if (vecA.y * vecTop.y + vecA.z * vecTop.z > fR && vecB.y * vecTop.y + vecB.z * vecTop.z > fR)
        return false;
    return true;
}

static float GetAoRadius()
{
    return RT_AO_RADIUS * CExtraSettings::GetMultiplier(EXTRA_MULT_AO_RADIUS);
}

// the traced shadows fall only on what's drawn within the casters' range, the occlusion only near the caster
static bool CanShadowView(const CVector& vecCentre, float fRadius)
{
    if (s_bSun && CanReachView(vecCentre, fRadius, s_vecShadowView, RT_SHADOW_CASTER_RANGE))
        return true;
    if (s_bLights && CanReachView(vecCentre, fRadius + RT_LIGHT_CASTER_MARGIN, CVector(0.0f, 0.0f, 0.0f), RT_LIGHT_CASTER_RANGE))
        return true;
    // the sky's rays reach further than the occlusion's
    return s_bAo && CanReachView(vecCentre, fRadius + RT_SKY_LENGTH, CVector(0.0f, 0.0f, 0.0f), RT_SKY_RANGE);
}

static void AddAtomic(rw::Atomic* pAtomic)
{
#ifdef TRACY_ENABLE
    s_nCasters++;
#endif
    // hidden parts (damaged, not fitted) aren't drawn, nor the far low detail models of the vehicles, which would
    // shadow their own high detail ones
    if (!(pAtomic->getFlags() & rw::Atomic::RENDER))
        return;
    if (pAtomic->renderCB == CVisibilityPlugins::RenderVehicleReallyLowDetailCB || pAtomic->renderCB == CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle ||
        pAtomic->renderCB == CVisibilityPlugins::RenderVehicleLoDetailCB_Boat)
        return;

    // the building pipes' vertex shader sways it
    float wind[4];
    if (CustomPipeGetWindParams(pAtomic, s_camPos, wind))
    {
        const rw::Sphere* pSphere = pAtomic->getWorldBoundingSphere();
        CVector vecDist(pSphere->center.x - s_camPos.x, pSphere->center.y - s_camPos.y, pSphere->center.z - s_camPos.z);
        if (vecDist.Magnitude() - pSphere->radius < RT_SHADOW_WIND_RANGE)
        {
#ifdef TRACY_ENABLE
            s_nWindCasters++;
#endif
            rw::vk::rtAddWindAtomic(pAtomic, wind);
            return;
        }
    }
    rw::vk::rtAddAtomic(pAtomic);
}

static void AddRwObject(rw::Object* pObject)
{
    if (pObject->type == rw::Atomic::ID)
        AddAtomic((rw::Atomic*)pObject);
    else if (pObject->type == rw::Clump::ID)
    {
        rw::Clump* pClump = (rw::Clump*)pObject;
        FORLIST(lnk, pClump->atomics)
        AddAtomic(rw::Atomic::fromClump(lnk));
    }
}

static void AddWeaponClump(CPed* pPed)
{
    FORLIST(lnk, pPed->m_pWeaponClump->atomics)
    {
        rw::Atomic* pAtomic = rw::Atomic::fromClump(lnk);
        if (pAtomic->getFrame() != pPed->m_pWeaponFlashFrame)
            AddAtomic(pAtomic);
    }
}

// the weapon in the ped's hand, placed as CVisibilityPlugins::RenderWeaponPedsForPC places it after the scene
static void AddPedWeapon(CPed* pPed)
{
    if (!pPed->m_pWeaponClump || (pPed->GetPlayerData() && !pPed->GetPlayerData()->m_bRenderWeapon))
        return;
    if (pPed->m_nPhysicalFlags.bIsInWater && pPed->GetPedIntelligence()->GetTaskSwim())
        return;
    if (!pPed->PlaceWeapon(false))
        return;
    AddWeaponClump(pPed);

    // the second pistol in the left hand, rtAddAtomic has taken the first one's matrix
    if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && pPed->PlaceWeapon(true))
        AddWeaponClump(pPed);
}

// with its paint, as CVehicle::SetupRender sets it for drawing: the reflections take the materials' colours as it's
// added
static void AddVehicle(CVehicle* pVehicle)
{
    rw::Object* pObject = pVehicle->GetRwObject();
    if (!s_bReflections || pObject->type != rw::Clump::ID)
    {
        AddRwObject(pObject);
        return;
    }
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    pModelInfo->SetVehicleColour(pVehicle->m_colour1, pVehicle->m_colour2, pVehicle->m_colour3, pVehicle->m_colour4);
    CVehicleModelInfo::SetupLightFlags(pVehicle);
    CVehicleModelInfo::SetRemapTexture(pVehicle->GetRemapTexture());
    CVehicleModelInfo::SetEditableMaterials((rw::Clump*)pObject);
    AddRwObject(pObject);
    CVehicleModelInfo::ResetEditableMaterials((rw::Clump*)pObject);
}

static void AddEntity(CEntity* pEntity, const CVector& vecCamPos)
{
    if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
        return;
    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

    if (!pEntity->GetRwObject() || !pEntity->GetIsVisible() || !pEntity->IsInCurrentArea())
        return;
    // the sectors hold the high detail models, the big lod buildings are in the lod lists and aren't scanned. one
    // here would shadow its own high detail model, as would a timed model out of its hours
    if (pEntity->m_nFlags.bIsBIGBuilding)
        return;
    CTimeInfo* pTimeInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetTimeInfo();
    if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        return;
    CVector vecCentre = pEntity->GetBoundCentre();
    if ((vecCentre - vecCamPos).Magnitude() - pEntity->GetBoundRadius() > s_fCasterRange)
        return;
    // what's reflected can be anywhere round the camera
    bool bReflected = s_bReflections && (vecCentre - vecCamPos).Magnitude() - pEntity->GetBoundRadius() < RT_REFLECT_RANGE;
    if (!bReflected && !CanShadowView(vecCentre, pEntity->GetBoundRadius()))
    {
#ifdef TRACY_ENABLE
        s_nCulledCasters++;
#endif
        return;
    }

    if (pEntity->GetIsTypePed())
    {
        CPed* pPed = (CPed*)pEntity;
        if (pPed->m_nPedFlags.bDontRender)
            return;
        AddRwObject(pPed->GetRwObject());
        AddPedWeapon(pPed);
        // the goggles and the jetpack, placed as CPed::Render places them
        if (rw::Clump* pGoggles = pPed->PlaceGoggles())
            AddRwObject(&pGoggles->object);
        if (CTaskSimpleJetPack* pJetPack = pPed->GetPedIntelligence()->GetTaskJetPack())
        {
            if (rw::Clump* pClump = pJetPack->PlaceJetPack(pPed))
                AddRwObject(&pClump->object);
        }
        return;
    }

    if (pEntity->GetIsTypeVehicle())
        AddVehicle((CVehicle*)pEntity);
    else
        AddRwObject(pEntity->GetRwObject());

    // the ones the vehicle draws (CVehicle::RenderDriverAndPassengers)
    if (pEntity->GetIsTypeVehicle())
    {
        CVehicle* pVehicle = (CVehicle*)pEntity;
        if (pVehicle->pDriver && pVehicle->pDriver->DoesRenderAndPreRenderThroughVehicle())
            AddEntity(pVehicle->pDriver, vecCamPos);
        for (int32 i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pVehicle->pPassengers[i] && pVehicle->pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
                AddEntity(pVehicle->pPassengers[i], vecCamPos);
        }
    }
}

static void AddList(CPtrList& list, const CVector& vecCamPos)
{
    for (CPtrNode* pNode = list.GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
        AddEntity((CEntity*)pNode->GetPtr(), vecCamPos);
}

// where CClouds::Render draws the moon, from the camera
static const CVector RT_SHADOW_TO_MOON(0.0f, -100.0f, 15.0f);

static float SmoothStep(float fEdge0, float fEdge1, float fValue)
{
    float t = (fValue - fEdge0) / (fEdge1 - fEdge0);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

// the frame's point lights and the stored headlights, the nearest to the camera
static int32 GatherLights(rw::vk::RtLight* pLights)
{
    ZoneScopedN("RtGatherLights");
    int32 nLights = 0;
    static rw::vk::RtLight aAll[NUM_POINTLIGHTS_RT + RT_MAX_SPOT_LIGHTS + RT_MAX_FLASHES];
    for (int32 i = 0; i < s_nSpotLights; i++)
        aAll[nLights++] = s_aSpotLights[i];
    // the flashes fading out, the faded ones go
    uint32 nNow = CTimer::GetTimeInMilliseconds();
    int32 nKept = 0;
    for (int32 i = 0; i < s_nFlashes; i++)
    {
        const RtFlash& flash = s_aFlashes[i];
        uint32 nAge = nNow - flash.nStart;
        if (nAge >= flash.nTime)
            continue;
        float fFade = 1.0f - (float)nAge / flash.nTime;
        rw::vk::RtLight& light = aAll[nLights++];
        light = flash.light;
        for (int32 c = 0; c < 3; c++)
            light.color[c] *= fFade;
        s_aFlashes[nKept++] = flash;
    }
    s_nFlashes = nKept;
    for (int32 i = 0; i < CPointLights::NumLights; i++)
    {
        const CRegisteredPointLight& pl = CPointLights::aLights[i];
        // the vehicles' head, tail and brake lights and the searchlights are stored by them
        if (pl.Type != CPointLights::PLTYPE_POINTLIGHT)
            continue;
        if (pl.Red + pl.Green + pl.Blue <= 0.01f || pl.Range <= 0.0f)
            continue;
        rw::vk::RtLight& light = aAll[nLights++];
        light.pos = *(rw::V3d*)&pl.Coors;
        light.range = pl.Range;
        light.dir.x = light.dir.y = light.dir.z = 0.0f;
        light.spotCos = 0.0f;
        light.color[0] = pl.Red;
        light.color[1] = pl.Green;
        light.color[2] = pl.Blue;
        light.clear = 0.0f;
    }
    // the nearest, their range taken off
    static float aDist[NUM_POINTLIGHTS_RT + RT_MAX_SPOT_LIGHTS + RT_MAX_FLASHES];
    const CVector& vecCam = TheCamera.GetPosition();
    for (int32 i = 0; i < nLights; i++)
    {
        CVector vecDist(aAll[i].pos.x - vecCam.x, aAll[i].pos.y - vecCam.y, aAll[i].pos.z - vecCam.z);
        aDist[i] = vecDist.Magnitude() - aAll[i].range;
    }
    float gain = RT_LIGHT_GAIN_DAY + (RT_LIGHT_GAIN_NIGHT - RT_LIGHT_GAIN_DAY) * CCustomBuildingDNPipeline::GetDNBalanceParam();
    gain *= CExtraSettings::GetMultiplier(EXTRA_MULT_LIGHT_BRIGHTNESS);
    int32 nOut = 0;
    while (nOut < rw::vk::RT_MAX_LIGHTS && nOut < nLights)
    {
        int32 nBest = nOut;
        for (int32 i = nOut + 1; i < nLights; i++)
        {
            if (aDist[i] < aDist[nBest])
                nBest = i;
        }
        rw::vk::RtLight light = aAll[nBest];
        aAll[nBest] = aAll[nOut];
        aDist[nBest] = aDist[nOut];
        for (int32 c = 0; c < 3; c++)
            light.color[c] *= gain;
        pLights[nOut++] = light;
    }
    return nOut;
}

// the volumetric lights: how bright the air round the nearest lights glows, by the weather's density and how dark
// it is, none for the others
static void SetLightHaze(rw::vk::RtLight* pLights, int32 nLights, float fWeatherScatter)
{
    float fDensity = RT_LIGHT_HAZE_CLEAR * fWeatherScatter + RT_LIGHT_HAZE_RAIN * CWeather::Rain + RT_LIGHT_HAZE_FOG * CWeather::Foggyness;
    fDensity *= CExtraSettings::GetMultiplier(EXTRA_MULT_LIGHT_GLOW) * (1.0f - CWeather::UnderWaterness) *
                SmoothStep(RT_LIGHT_HAZE_DARK_LOW, RT_LIGHT_HAZE_DARK_HIGH, CCustomBuildingDNPipeline::GetDNBalanceParam());
    if (CExtraSettings::Get(EXTRA_SETTING_VOLUMETRIC_LIGHTS) == 0 || CGame::currArea != AREA_MAIN_MAP)
        fDensity = 0.0f;
    const CVector& vecCam = TheCamera.GetPosition();
    int32 nHazy = 0;
    // they're the nearest first, their range taken off
    for (int32 i = 0; i < nLights; i++)
    {
        rw::vk::RtLight& light = pLights[i];
        bool bSpot = light.spotCos != 0.0f;
        CVector vecDist(light.pos.x - vecCam.x, light.pos.y - vecCam.y, light.pos.z - vecCam.z);
        float fFade = 1.0f - SmoothStep(0.75f * RT_LIGHT_HAZE_RANGE, RT_LIGHT_HAZE_RANGE, vecDist.Magnitude() - light.range);
        float fHaze = nHazy < RT_LIGHT_HAZE_MAX ? fDensity * fFade * (bSpot ? RT_LIGHT_HAZE_SPOT : RT_LIGHT_HAZE_POINT) : 0.0f;
        float fLevel = MAX(light.color[0], MAX(light.color[1], light.color[2]));
        float fScale = fLevel > 0.0f ? fHaze * MAX(fLevel, RT_LIGHT_HAZE_MIN_LEVEL) / fLevel : 0.0f;
        for (int32 c = 0; c < 3; c++)
            light.haze[c] = fScale > 0.0f && light.color[c] > 0.0f ? light.color[c] * fScale : 0.0f;
        light.hazeCore = bSpot ? RT_LIGHT_HAZE_CORE_SPOT : RT_LIGHT_HAZE_CORE_POINT;
        if (fHaze > 0.0f)
            nHazy++;
    }
}

void RtShadowsBuild()
{
    CRenderZone zone("RtShadowsBuild");
    rw::vk::RtLight aLights[rw::vk::RT_MAX_LIGHTS];
    int32 nLights = AreRtLightsEnabled() ? GatherLights(aLights) : 0;
    s_nSpotLights = 0;
    bool bShadows = AreRtShadowsEnabled();
    s_bReflections = AreRtReflectionsEnabled();
    if (!bShadows && !s_bReflections)
        return;
    ZoneScopedN("RtShadowsBuild");

    // the same darkness as the stencil shadows', none indoors or when the timecycle has none. by day from the sun,
    // at night weaker from the moon, fading out and in around the horizon
    CVector vecToSun = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    float light;
    if (vecToSun.z > 0.0f)
        light = SmoothStep(RT_SHADOW_SUN_FADE_LOW, RT_SHADOW_SUN_FADE_HIGH, vecToSun.z);
    else
    {
        light = RT_SHADOW_MOON_STRENGTH * (1.0f - SmoothStep(RT_SHADOW_MOON_FADE_LOW, RT_SHADOW_MOON_FADE_HIGH, vecToSun.z));
        vecToSun = RT_SHADOW_TO_MOON;
    }
    if (CGame::currArea != AREA_MAIN_MAP)
        light = 0.0f;
    float strength = RT_SHADOW_ALPHA * CTimeCycle::GetShadowStrength() / 256.0f / 255.0f * light;

#ifdef TRACY_ENABLE
    s_nCasters = 0;
    s_nWindCasters = 0;
    s_nCulledCasters = 0;
#endif
    s_bSun = bShadows && strength > 0.0f;
    // the occlusion indoors too
    s_bAo = bShadows && CExtraSettings::Get(EXTRA_SETTING_AO) == AO_MODE_RTAO;
    s_bLights = bShadows && nLights > 0;
    s_fCasterRange = s_bSun || s_bAo ? RT_SHADOW_CASTER_RANGE : RT_LIGHT_CASTER_RANGE;
    if (s_bReflections)
    {
        s_fCasterRange = MAX(s_fCasterRange, RT_REFLECT_RANGE);
        // what a ray that hits nothing sees, and how what it hits is lit and fogged
        rw::vk::RtReflectParams params;
        params.skyTop.red = CTimeCycle::GetSkyTopRed() / 255.0f;
        params.skyTop.green = CTimeCycle::GetSkyTopGreen() / 255.0f;
        params.skyTop.blue = CTimeCycle::GetSkyTopBlue() / 255.0f;
        params.skyTop.alpha = 1.0f;
        params.skyBottom.red = CTimeCycle::GetSkyBottomRed() / 255.0f;
        params.skyBottom.green = CTimeCycle::GetSkyBottomGreen() / 255.0f;
        params.skyBottom.blue = CTimeCycle::GetSkyBottomBlue() / 255.0f;
        params.skyBottom.alpha = 1.0f;
        params.ambient = AmbientLightColourForFrame_PedsCarsAndObjects;
        params.sunColor = DirectionalLightColourForFrame;
        params.toSun = *(rw::V3d*)&CTimeCycle::m_vecDirnLightToSun;
        params.fogColor = params.skyBottom;
        params.fogStart = CTimeCycle::GetFogStart();
        params.fogEnd = CTimeCycle::GetFarClip();
        params.range = RT_REFLECT_RAY_RANGE;
        rw::vk::rtSetReflections(&params);
    }
    else
        rw::vk::rtSetReflections(NULL);
    rw::vk::rtBeginFrame();
    if (s_bSun || s_bAo || s_bLights || s_bReflections)
    {
        // every caster around the camera, the ones off the screen too: they shadow what's on it
        const CVector& vecCamPos = TheCamera.GetPosition();
        s_camPos.x = vecCamPos.x;
        s_camPos.y = vecCamPos.y;
        s_camPos.z = vecCamPos.z;
        CVector vecShadow = -vecToSun;
        vecShadow.Normalise();
        s_vecShadowView = Multiply3x3(TheCamera.GetInverseMatrix(), vecShadow) * RT_SHADOW_CASTER_RANGE;
        int32 nLeft = (int32)SECTOR_FROM_COORD(vecCamPos.x - s_fCasterRange);
        int32 nTop = (int32)SECTOR_FROM_COORD(vecCamPos.y - s_fCasterRange);
        int32 nRight = (int32)SECTOR_FROM_COORD(vecCamPos.x + s_fCasterRange);
        int32 nBottom = (int32)SECTOR_FROM_COORD(vecCamPos.y + s_fCasterRange);
        nLeft = nLeft > 0 ? nLeft : 0;
        nTop = nTop > 0 ? nTop : 0;
        nRight = nRight < NUM_SECTORS_X - 1 ? nRight : NUM_SECTORS_X - 1;
        nBottom = nBottom < NUM_SECTORS_Y - 1 ? nBottom : NUM_SECTORS_Y - 1;

        ZoneScopedN("rt scan");
        CWorld::AdvanceCurrentScanCode();
        for (int32 y = nTop; y <= nBottom; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CSector& sector = CWorld::GetSector(x, y);
                CRepeatSector& repeatSector = CWorld::GetRepeatSector(x, y);
                AddList(sector.GetOverlapBuildingPtrList(), vecCamPos);
                AddList(sector.GetOverlapDummyPtrList(), vecCamPos);
                AddList(repeatSector.GetOverlapObjectPtrList(), vecCamPos);
                AddList(repeatSector.GetOverlapVehiclePtrList(), vecCamPos);
                AddList(repeatSector.GetOverlapPedPtrList(), vecCamPos);
            }
        }
    }
    TracyPlot("rt casters", (int64_t)s_nCasters);
    TracyPlot("rt wind casters", (int64_t)s_nWindCasters);
    TracyPlot("rt culled casters", (int64_t)s_nCulledCasters);
    // librw clamps these to 1
    rw::vk::rtSetSun((rw::V3d*)&vecToSun, s_bSun ? strength * CExtraSettings::GetMultiplier(EXTRA_MULT_SHADOW_DARKNESS) : 0.0f, RT_SHADOW_CASTER_RANGE);
    rw::vk::rtSetAo(s_bAo ? RT_AO_STRENGTH * CExtraSettings::GetMultiplier(EXTRA_MULT_AO_STRENGTH) : 0.0f, GetAoRadius(), RT_AO_RANGE);
    rw::vk::rtSetSky(s_bAo ? RT_SKY_STRENGTH * CExtraSettings::GetMultiplier(EXTRA_MULT_SKY_OCCLUSION) : 0.0f, RT_SKY_LENGTH, RT_SKY_RANGE);
    // the sky above more than the horizon
    rw::RGBAf skyColour;
    skyColour.red = (CTimeCycle::GetSkyTopRed() * 0.7f + CTimeCycle::GetSkyBottomRed() * 0.3f) / 255.0f;
    skyColour.green = (CTimeCycle::GetSkyTopGreen() * 0.7f + CTimeCycle::GetSkyBottomGreen() * 0.3f) / 255.0f;
    skyColour.blue = (CTimeCycle::GetSkyTopBlue() * 0.7f + CTimeCycle::GetSkyBottomBlue() * 0.3f) / 255.0f;
    skyColour.alpha = 1.0f;
    rw::vk::rtSetSkyTint(&skyColour, s_bSun ? RT_SKY_TINT : 0.0f);
    float fSoftness = CExtraSettings::GetMultiplier(EXTRA_MULT_SHADOW_SOFTNESS);
    rw::vk::rtSetSoftness(RT_SUN_SOFTNESS * fSoftness, RT_LIGHT_SIZE * fSoftness);
    // the sun's core colour, as bright as its shadows are strong, by the weather and the sun's height
    float fWeatherScatter =
        GetScatterWeather(CWeather::OldWeatherType) * (1.0f - CWeather::InterpolationValue) + GetScatterWeather(CWeather::NewWeatherType) * CWeather::InterpolationValue;
    float fLowSun = 1.0f - MIN(vecToSun.z / RT_SCATTER_LOW_SUN_HEIGHT, 1.0f);
    float fScatter = s_bSun && vecToSun.z > 0.0f
                         ? RT_SCATTER_BRIGHTNESS * CExtraSettings::GetMultiplier(EXTRA_MULT_SUN_SHAFTS) * light * fWeatherScatter * (1.0f + RT_SCATTER_LOW_SUN * fLowSun * fLowSun)
                         : 0.0f;
    rw::RGBAf sunColour;
    sunColour.red = CTimeCycle::GetSunCoreRed() / 255.0f * fScatter;
    sunColour.green = CTimeCycle::GetSunCoreGreen() / 255.0f * fScatter;
    sunColour.blue = CTimeCycle::GetSunCoreBlue() / 255.0f * fScatter;
    sunColour.alpha = 1.0f;
    rw::vk::rtSetScatter(&sunColour, fScatter > 0.0f ? RT_SCATTER_DENSITY * fWeatherScatter : 0.0f, RT_SCATTER_LENGTH);
    SetLightHaze(aLights, nLights, fWeatherScatter);
    rw::vk::rtSetLights(aLights, nLights);
    rw::vk::rtBuild();
}
#endif

void RtShadowsRender()
{
#ifdef RW_VULKAN
    CRenderZone zone("RtShadowsRender");
    if (s_bRenderedOnWater)
    {
        s_bRenderedOnWater = false;
        return;
    }
    // screen space occlusion, before the traced shadows, none in a mirror's pass
    int32 nAo = CExtraSettings::Get(EXTRA_SETTING_AO);
    if ((nAo == AO_MODE_SSAO || nAo == AO_MODE_GTAO) && !CMirrors::bRenderingReflection)
        rw::vk::ssaoRender(nAo == AO_MODE_GTAO ? rw::vk::SSAO_GTAO : rw::vk::SSAO_SIMPLE, SSAO_STRENGTH * CExtraSettings::GetMultiplier(EXTRA_MULT_AO_STRENGTH),
                           SSAO_RADIUS * CExtraSettings::GetMultiplier(EXTRA_MULT_AO_RADIUS), SSAO_RANGE);
    if (!AreRtShadowsEnabled())
        return;
    if (!(s_bSun || s_bAo || s_bLights))
        return;
    rw::vk::rtRenderShadows();
#endif
}

bool IsRtWetActive()
{
#ifdef RW_VULKAN
    // the reflections are traced for the scene's camera, a mirror's pass keeps the coronas' ones
    return s_bReflections && CWeather::WetRoads > 0.0f && CGame::currArea == AREA_MAIN_MAP && !CMirrors::bRenderingReflection && rw::vk::rtReflectionsReady();
#else
    return false;
#endif
}

void RtReflectionsRenderWet()
{
#ifdef RW_VULKAN
    if (!IsRtWetActive())
        return;
    CRenderZone zone("RtReflectionsRenderWet");
    float fRipples = CExtraSettings::Get(EXTRA_SETTING_RAIN_EFFECTS) != 0 ? CWeather::Rain * CExtraSettings::GetMultiplier(EXTRA_MULT_RAIN_RIPPLES) : 0.0f;
    // only what's drawn, WetRoads itself drives the handling
    float fWet = CWeather::WetRoads * CExtraSettings::GetMultiplier(EXTRA_MULT_WET_REFLECTIONS);
    rw::vk::rtRenderWet(CMaths::Min(fWet, 1.0f), CMaths::Min(fRipples, 1.0f), (CTimer::GetTimeInMilliseconds() % RT_RIPPLE_TIME_WRAP) / 1000.0f);
#endif
}

bool RtShadowsBeginWater()
{
#ifdef RW_VULKAN
    // from under it they fall on the bed, drawn after the water. optimisation: none in a mirror's pass, the casters
    // are built after it, nor is its depth saved
    if (!AreRtShadowsEnabled() || !(s_bSun || s_bAo || s_bLights) || CWeather::UnderWaterness > 0.0f || CMirrors::bRenderingReflection)
        return false;
    return rw::vk::saveDepth() != 0;
#else
    return false;
#endif
}

void RtShadowsEndWater()
{
#ifdef RW_VULKAN
    CRenderZone zone("RtShadowsRender");
    rw::vk::rtRenderShadows();
    rw::vk::restoreDepth();
    s_bRenderedOnWater = true;
#endif
}
