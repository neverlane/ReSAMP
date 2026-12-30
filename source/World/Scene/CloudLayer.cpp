#include "CloudLayer.h"

#include "../../Core/Maths/Maths.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../Game.h"
#include "FrameView.h"

#include <atomic>
#include <tracy/Tracy.hpp>

#include <math.h>

static const float CLOUD_BOTTOM = 800.0f;
static const float CLOUD_THICKNESS = 700.0f;
static const float CLOUD_COVERAGE_EXTRA_SUNNY = 0.25f;
static const float CLOUD_COVERAGE_SUNNY = 0.45f;
static const float CLOUD_COVERAGE_CLOUDY = 0.75f;
static const float CLOUD_COVERAGE_RAIN = 0.95f;
// units per second
static const float CLOUD_DRIFT_CALM = 6.0f;
static const float CLOUD_DRIFT_WIND = 25.0f;
// the drift wraps where the clouds' noise repeats, a growing float would lose the frame's step and jerk them about.
// keep in sync with CLOUD_TILE in librw's vkrt.cpp
static const float CLOUD_DRIFT_WRAP = 6000.0f;
// how much their shadow darkens the ground in full sun, gone in overcast weather, where the sky lights it evenly
static const float CLOUD_SHADOW = 0.4f;
static const float CLOUD_SUN_LIGHT = 1.6f;
static const float CLOUD_MOON_LIGHT = 0.12f;
// how far below the horizon the sun still lights them
static const float CLOUD_TWILIGHT_END = -0.25f;
static const CVector CLOUD_TO_MOON(0.0f, -0.99f, 0.15f);

static float s_fDriftX;
static float s_fDriftY;
static float s_fSunVisibility = 1.0f;
static std::atomic<float> s_fDrawnSunVisibility = 1.0f;

bool IsCloudLayerEnabled()
{
    int32 sky = CExtraSettings::Get(EXTRA_SETTING_CLOUDS);
    return (sky == SKY_VOLUMETRIC_LOW || sky == SKY_VOLUMETRIC_HIGH) && rw::vk::cloudsSupported();
}

// where the layer's drawn from, the camera's frame: under it before the scene, in or over it after
static bool IsCameraUnderLayer()
{
    return Scene.camera->getFrame()->getLTM()->pos.z < CLOUD_BOTTOM;
}

void CloudLayerRender()
{
    s_fSunVisibility = 1.0f;
    if (!IsCloudLayerEnabled() || g_view.area != AREA_MAIN_MAP)
        return;
    CRenderZone zone("CloudLayerRender");

    float fSeconds = g_view.timeStep / 50.0f * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_SPEED);
    s_fDriftX += (CLOUD_DRIFT_CALM * 0.7f + g_view.weather.WindDir.x * CLOUD_DRIFT_WIND) * fSeconds;
    s_fDriftY += (CLOUD_DRIFT_CALM * 0.7f + g_view.weather.WindDir.y * CLOUD_DRIFT_WIND) * fSeconds;
    s_fDriftX = fmodf(s_fDriftX, CLOUD_DRIFT_WRAP);
    s_fDriftY = fmodf(s_fDriftY, CLOUD_DRIFT_WRAP);

    rw::vk::CloudParams params;
    float fCoverage = CMaths::Lerp(CLOUD_COVERAGE_SUNNY, CLOUD_COVERAGE_EXTRA_SUNNY, g_view.weather.ExtraSunnyness);
    fCoverage = CMaths::Lerp(fCoverage, CLOUD_COVERAGE_CLOUDY, g_view.weather.CloudCoverage > 1.0f ? 1.0f : g_view.weather.CloudCoverage);
    fCoverage = CMaths::Lerp(fCoverage, CLOUD_COVERAGE_RAIN, CMaths::Max(g_view.weather.Rain, g_view.weather.Foggyness));
    fCoverage = CMaths::Min(fCoverage * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_COVERAGE), 1.0f);
    params.coverage = fCoverage;
    params.bottom = CLOUD_BOTTOM;
    params.thickness = CLOUD_THICKNESS;
    params.drift[0] = s_fDriftX;
    params.drift[1] = s_fDriftY;

    // by day the sun, after it sets its glow off the horizon still reaching up to them, at night the moon
    CVector vecToSun = g_view.vecToSun;
    float fSunZ = vecToSun.z;
    float fGlow = CMaths::SmoothStep(-0.05f, 0.1f, fSunZ);
    // over 1 rtshadow.frag's shadow goes negative
    params.shadow = CMaths::Min(CLOUD_SHADOW * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_SHADOWS), 1.0f) * CMaths::SmoothStep(0.0f, 0.15f, fSunZ) *
                    (1.0f - CMaths::SmoothStep(CLOUD_COVERAGE_CLOUDY, CLOUD_COVERAGE_RAIN, fCoverage));
    float fSun = CMaths::SmoothStep(CLOUD_TWILIGHT_END, 0.0f, fSunZ);
    CVector vecToMoon = CLOUD_TO_MOON;
    vecToMoon.Normalise();
    vecToSun.Normalise();
    CVector vecToLight = vecToMoon + (vecToSun - vecToMoon) * fSun;
    vecToLight.Normalise();
    params.toSun.x = vecToLight.x;
    params.toSun.y = vecToLight.y;
    params.toSun.z = vecToLight.z;
    params.sunColor[0] = CMaths::Lerp(g_view.colours.m_nSkyBottomRed, g_view.colours.m_nSunCoreRed, fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    params.sunColor[1] = CMaths::Lerp(g_view.colours.m_nSkyBottomGreen, g_view.colours.m_nSunCoreGreen, fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    params.sunColor[2] = CMaths::Lerp(g_view.colours.m_nSkyBottomBlue, g_view.colours.m_nSunCoreBlue, fGlow) / 255.0f * CLOUD_SUN_LIGHT;
    for (int i = 0; i < 3; i++)
        params.sunColor[i] = CMaths::Lerp(CLOUD_MOON_LIGHT, params.sunColor[i], fSun);
    // the sky's colour, more of the horizon's, its glow lights them from the side
    params.ambient[0] = (g_view.colours.m_nSkyTopRed * 0.4f + g_view.colours.m_nSkyBottomRed * 0.6f) / 255.0f;
    params.ambient[1] = (g_view.colours.m_nSkyTopGreen * 0.4f + g_view.colours.m_nSkyBottomGreen * 0.6f) / 255.0f;
    params.ambient[2] = (g_view.colours.m_nSkyTopBlue * 0.4f + g_view.colours.m_nSkyBottomBlue * 0.6f) / 255.0f;
    const bool bRender = IsCameraUnderLayer();
    const bool bHigh = CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_VOLUMETRIC_HIGH;
    const rw::V3d dir = {g_view.vecToSun.x, g_view.vecToSun.y, g_view.vecToSun.z};
    rw::vk::later([params, bRender, bHigh, dir] {
        rw::vk::cloudsSetLayer(&params);
        if (bRender)
            rw::vk::cloudsRender(bHigh);
        s_fDrawnSunVisibility = rw::vk::cloudsTransmittance(dir);
    });
    s_fSunVisibility = s_fDrawnSunVisibility;
}

void CloudLayerRenderOverScene()
{
    if (!IsCloudLayerEnabled() || g_view.area != AREA_MAIN_MAP || IsCameraUnderLayer())
        return;
    CRenderZone zone("CloudLayerRenderOverScene");
    const bool bHigh = CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_VOLUMETRIC_HIGH;
    rw::vk::later([bHigh] { rw::vk::cloudsRender(bHigh); });
}

float CloudLayerSunVisibility()
{
    return s_fSunVisibility;
}
