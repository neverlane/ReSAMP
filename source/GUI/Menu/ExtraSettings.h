// The graphics, sound and other settings the game didn't have: the console's variables, kept in console.cfg, that the
// imgui menu shows too (GUI/Menu/GraphicsMenu.cpp)
#pragma once

#include "../../Core/_types.h"

enum eExtraSetting
{
    EXTRA_SETTING_REFLEX,                       // nvidia reflex: off, on, on with boost (rw::vk::ReflexMode)
    EXTRA_SETTING_RAY_TRACING,                  // ray traced shadows: off, on
    EXTRA_SETTING_AO,                           // ambient occlusion: eAoMode
    EXTRA_SETTING_RT_LIGHTS,                    // lights with ray traced shadows, with ray tracing: off, on
    EXTRA_SETTING_CLOUDS,                       // the sky: eSkyMode
    EXTRA_SETTING_REFLECTIONS,                  // reflections: off (the env maps), screen space (the cars'), ray traced (the cars', the
                                                // buildings' glass and the wet ground's), with ray tracing, else as screen space
    EXTRA_SETTING_GRASS,                        // the grass the plant manager scatters over the ground: off, on
    EXTRA_SETTING_VOLUMETRIC_LIGHTS,            // the lights' glow in the air, with ray tracing: off, on
    EXTRA_SETTING_RAIN_EFFECTS,                 // the rain's splashes, ripples and lit streaks: off, on
    EXTRA_SETTING_TESSELLATION,                 // the cars' and the peds' pn triangles near the camera, with tessellation: off, on
    EXTRA_SETTING_TEXTURE_VARIATION,            // stochastic sampling of models\texdb.txt's textures, with the file: off, on
    EXTRA_SETTING_VEGETATION_WIND,              // the wind plugin's swaying of the models: off, on
    EXTRA_SETTING_SOFT_SHADOWS,                 // the peds', vehicles' and poles' shadow textures and the peds' real time shadows: off, on
    EXTRA_SETTING_STENCIL_SHADOWS,              // the vehicles', trees' and poles' stencil shadows, from medium effects quality on: off, on
    EXTRA_SETTING_HEAT_HAZE,                    // the air's shimmer in the heat, over fire and under water: off, on
    EXTRA_SETTING_SPEED_BLUR,                   // SpeedFX at the player vehicle's speed: off, on
    EXTRA_SETTING_NITRO_BLUR,                   // SpeedFX with the nos boost: off, on
    EXTRA_SETTING_REVERB,                       // the reverb from the rays around the listener, and under water: off, on
    EXTRA_SETTING_ECHO,                         // the far walls' echo: off, on
    EXTRA_SETTING_OCCLUSION,                    // sounds behind walls and under water muffled: off, on
    EXTRA_SETTING_HRTF,                         // openal's hrtf: off, on
    EXTRA_SETTING_SWAPCHAIN_FORMAT,             // the vulkan swapchain's, at startup: bgra8, rgba8, the other one if it can't
    EXTRA_SETTING_CHARSET,                      // the servers' strings: CExtraSettings::GetCharsetName's
    EXTRA_SETTING_FOCUS_MENU,                   // the pause menu opens when the window gets the focus back, as in single player: off, on
    NUM_EXTRA_SETTINGS,
};

// EXTRA_SETTING_AO's values, rtao needs ray tracing, gtao replaces it without
enum eAoMode
{
    AO_MODE_OFF,
    AO_MODE_SSAO,            // screen space, rw::vk::SSAO_SIMPLE
    AO_MODE_GTAO,            // screen space, rw::vk::SSAO_GTAO
    AO_MODE_RTAO,            // ray traced
};

// EXTRA_SETTING_CLOUDS's values
enum eSkyMode
{
    SKY_DEFAULT,
    SKY_VOLUMETRIC_LOW,            // vulkan only
    SKY_VOLUMETRIC_HIGH,
    SKY_REAL_SKYBOX,            // needs the mod's files
    SKY_NO_CLOUDS,              // the default one without its clouds
};

// fine tuning sliders, 1 is the default look
enum eExtraMultiplier
{
    EXTRA_MULT_CLOUD_SPEED,
    EXTRA_MULT_CLOUD_COVERAGE,
    EXTRA_MULT_CLOUD_SHADOWS,
    EXTRA_MULT_STARS_SPEED,
    EXTRA_MULT_SKY_BRIGHTNESS,
    EXTRA_MULT_SKY_SUNSET,
    EXTRA_MULT_SUN_HALO,
    EXTRA_MULT_HORIZON_GLOW,
    EXTRA_MULT_SHADOW_DARKNESS,
    EXTRA_MULT_SHADOW_SOFTNESS,
    EXTRA_MULT_SUN_SHAFTS,
    EXTRA_MULT_AO_STRENGTH,
    EXTRA_MULT_AO_RADIUS,
    EXTRA_MULT_SKY_OCCLUSION,
    EXTRA_MULT_LIGHT_BRIGHTNESS,
    EXTRA_MULT_LIGHT_GLOW,
    EXTRA_MULT_WET_REFLECTIONS,
    EXTRA_MULT_GLASS_REFLECTIONS,
    EXTRA_MULT_RAIN_RIPPLES,
    EXTRA_MULT_RAIN_SPLASHES,
    EXTRA_MULT_VEGETATION_SWAY,
    NUM_EXTRA_MULTIPLIERS,
};

class CExtraSettings
{
public:
    static void Init();            // after the console's, before the device needs them

    static int32 GetNumValues(int32 setting);
    static bool IsAvailable(int32 setting);                              // what the device can do: one that isn't available is off
    static bool IsValueAvailable(int32 setting, int32 value);            // whether a value can be picked now, rtao only with ray tracing on
    static int32 Get(int32 setting);
    static void Set(int32 setting, int32 value);
    static void Reset();

    static float GetMultiplier(int32 multiplier);
    static void GetMultiplierRange(int32 multiplier, float* pMin, float* pMax);
    static void SetMultiplier(int32 multiplier, float value);

    static const char* GetCharsetName(int32 value);
};
