#include "CloudLayer.h"

#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../World/Game.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/Weather/Weather.h"
#include "../RenderZone.h"
#include "../RwStuff/Setup.h"

#include <tracy/Tracy.hpp>

#include <math.h>

// the layer's height and thickness
static const float CLOUD_BOTTOM = 800.0f;
static const float CLOUD_THICKNESS = 700.0f;
// how much of the sky they cover: in extra sunny, sunny, cloudy and rainy or foggy weather
static const float CLOUD_COVERAGE_EXTRA_SUNNY = 0.25f;
static const float CLOUD_COVERAGE_SUNNY = 0.45f;
static const float CLOUD_COVERAGE_CLOUDY = 0.75f;
static const float CLOUD_COVERAGE_RAIN = 0.95f;
// their drift, units per second: still air's, and per unit of the wind's
static const float CLOUD_DRIFT_CALM = 6.0f;
static const float CLOUD_DRIFT_WIND = 25.0f;
// the drift wraps where the clouds' noise repeats, a growing float would lose the frame's step and jerk them about.
// keep in sync with CLOUD_TILE in librw's vkrt.cpp
static const float CLOUD_DRIFT_WRAP = 6000.0f;
// how much their shadow darkens the ground in full sun, gone in overcast weather, where the sky lights it evenly
static const float CLOUD_SHADOW = 0.4f;
// the sun's light on them, and the moon's
static const float CLOUD_SUN_LIGHT = 1.6f;
static const float CLOUD_MOON_LIGHT = 0.12f;
// how far below the horizon the sun still lights them
static const float CLOUD_TWILIGHT_END = -0.25f;
static const CVector CLOUD_TO_MOON(0.0f, -0.99f, 0.15f);

#ifdef RW_VULKAN
static float s_fDriftX;
static float s_fDriftY;
#endif
static float s_fSunVisibility = 1.0f;

bool IsCloudLayerEnabled()
{
#ifdef RW_VULKAN
    int32 sky = CExtraSettings::Get(EXTRA_SETTING_CLOUDS);
    return (sky == SKY_VOLUMETRIC_LOW || sky == SKY_VOLUMETRIC_HIGH) && rw::vk::cloudsSupported();
#else
    return false;
#endif
}

#ifdef RW_VULKAN
static float SmoothStep(float fEdge0, float fEdge1, float fValue)
{
    float t = (fValue - fEdge0) / (fEdge1 - fEdge0);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

static float Mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

// where the layer's drawn from, the camera's frame: under it before the scene, in or over it after
static bool IsCameraUnderLayer()
{
    return Scene.camera->getFrame()->getLTM()->pos.z < CLOUD_BOTTOM;
}
#endif

void CloudLayerRender()
{
    s_fSunVisibility = 1.0f;
#ifdef RW_VULKAN
    if (!IsCloudLayerEnabled() || !CGame::CanSeeOutSideFromCurrArea())
        return;
    CRenderZone zone("CloudLayerRender");

    float fSeconds = CTimer::GetTimeStep() / 50.0f * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_SPEED);
    // the still air's drift north east, the wind's along it
    s_fDriftX += (CLOUD_DRIFT_CALM * 0.7f + CWeather::WindDir.x * CLOUD_DRIFT_WIND) * fSeconds;
    s_fDriftY += (CLOUD_DRIFT_CALM * 0.7f + CWeather::WindDir.y * CLOUD_DRIFT_WIND) * fSeconds;
    s_fDriftX = fmodf(s_fDriftX, CLOUD_DRIFT_WRAP);
    s_fDriftY = fmodf(s_fDriftY, CLOUD_DRIFT_WRAP);

    rw::vk::CloudParams params;
    float fCoverage = Mix(CLOUD_COVERAGE_SUNNY, CLOUD_COVERAGE_EXTRA_SUNNY, CWeather::ExtraSunnyness);
    fCoverage = Mix(fCoverage, CLOUD_COVERAGE_CLOUDY, CWeather::CloudCoverage > 1.0f ? 1.0f : CWeather::CloudCoverage);
    fCoverage = Mix(fCoverage, CLOUD_COVERAGE_RAIN, CMaths::Max(CWeather::Rain, CWeather::Foggyness));
    fCoverage = CMaths::Min(fCoverage * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_COVERAGE), 1.0f);
    params.coverage = fCoverage;
    params.bottom = CLOUD_BOTTOM;
    params.thickness = CLOUD_THICKNESS;
    params.drift[0] = s_fDriftX;
    params.drift[1] = s_fDriftY;

    // by day the sun, after it sets its glow off the horizon still reaching up to them, at night the moon
    CVector vecToSun = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    float fSunZ = vecToSun.z;
    float fGlow = SmoothStep(-0.05f, 0.1f, fSunZ);
    // over 1 rtshadow.frag's shadow goes negative
    params.shadow = CMaths::Min(CLOUD_SHADOW * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_SHADOWS), 1.0f) * SmoothStep(0.0f, 0.15f, fSunZ) *
                    (1.0f - SmoothStep(CLOUD_COVERAGE_CLOUDY, CLOUD_COVERAGE_RAIN, fCoverage));
    float fSun = SmoothStep(CLOUD_TWILIGHT_END, 0.0f, fSunZ);
    CVector vecToMoon = CLOUD_TO_MOON;
    vecToMoon.Normalise();
    vecToSun.Normalise();
    CVector vecToLight = vecToMoon + (vecToSun - vecToMoon) * fSun;
    vecToLight.Normalise();
    params.toSun.x = vecToLight.x;
    params.toSun.y = vecToLight.y;
    params.toSun.z = vecToLight.z;
    params.sunColor[0] = Mix(CTimeCycle::GetSkyBottomRed(), CTimeCycle::GetSunCoreRed(), fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    params.sunColor[1] = Mix(CTimeCycle::GetSkyBottomGreen(), CTimeCycle::GetSunCoreGreen(), fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    params.sunColor[2] = Mix(CTimeCycle::GetSkyBottomBlue(), CTimeCycle::GetSunCoreBlue(), fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    for (int i = 0; i < 3; i++)
        params.sunColor[i] = Mix(CLOUD_MOON_LIGHT, params.sunColor[i], fSun);
    // the sky's colour, more of the horizon's, its glow lights them from the side
    params.ambient[0] = (CTimeCycle::GetSkyTopRed() * 0.4f + CTimeCycle::GetSkyBottomRed() * 0.6f) / 255.0f;
    params.ambient[1] = (CTimeCycle::GetSkyTopGreen() * 0.4f + CTimeCycle::GetSkyBottomGreen() * 0.6f) / 255.0f;
    params.ambient[2] = (CTimeCycle::GetSkyTopBlue() * 0.4f + CTimeCycle::GetSkyBottomBlue() * 0.6f) / 255.0f;
    rw::vk::cloudsSetLayer(&params);
    if (IsCameraUnderLayer())
        rw::vk::cloudsRender(CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_VOLUMETRIC_HIGH);

    const CVector& vecSun = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    rw::V3d dir = {vecSun.x, vecSun.y, vecSun.z};
    s_fSunVisibility = rw::vk::cloudsTransmittance(dir);
#endif
}

void CloudLayerRenderOverScene()
{
#ifdef RW_VULKAN
    if (!IsCloudLayerEnabled() || !CGame::CanSeeOutSideFromCurrArea() || IsCameraUnderLayer())
        return;
    CRenderZone zone("CloudLayerRenderOverScene");
    rw::vk::cloudsRender(CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_VOLUMETRIC_HIGH);
#endif
}

float CloudLayerSunVisibility()
{
    return s_fSunVisibility;
}
