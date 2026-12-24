// The extra settings, the imgui menu's graphics, audio and misc settings (GUI/Menu/GraphicsMenu.cpp): kept in extrasettings.ini
// in the user files, beside gta_sa.set, as "[section]" and "key = value" lines
#pragma once

#include "../../Core/_types.h"

// the settings, CExtraSettings's indices
enum eExtraSetting
{
    EXTRA_SETTING_REFLEX,            // nvidia reflex: off, on, on with boost (rw::vk::ReflexMode)
    EXTRA_SETTING_RAY_TRACING,       // ray traced shadows: off, on
    EXTRA_SETTING_AO,                // ambient occlusion: eAoMode
    EXTRA_SETTING_RT_LIGHTS,         // lights with ray traced shadows, with ray tracing: off, on
    EXTRA_SETTING_CLOUDS,            // the sky: eSkyMode
    EXTRA_SETTING_REFLECTIONS,       // reflections: off (the env maps), screen space (the cars'), ray traced (the cars', the
                                     // buildings' glass and the wet ground's), with ray tracing, else as screen space
    EXTRA_SETTING_GRASS,             // the grass the plant manager scatters over the ground: off, on
    EXTRA_SETTING_VOLUMETRIC_LIGHTS, // the lights' glow in the air, with ray tracing: off, on
    EXTRA_SETTING_RAIN_EFFECTS,      // the rain's splashes, ripples and lit streaks: off, on
    EXTRA_SETTING_TESSELLATION,      // the cars' and the peds' pn triangles near the camera, with tessellation: off, on
    EXTRA_SETTING_TEXTURE_VARIATION, // stochastic sampling of models\texdb.txt's textures, with the file: off, on
    EXTRA_SETTING_VEGETATION_WIND,   // the wind plugin's swaying of the models: off, on
    EXTRA_SETTING_SPEED_BLUR,        // SpeedFX at the player vehicle's speed: off, on
    EXTRA_SETTING_NITRO_BLUR,        // SpeedFX with the nos boost: off, on
    EXTRA_SETTING_REVERB,            // the reverb from the rays around the listener, and under water: off, on
    EXTRA_SETTING_ECHO,              // the far walls' echo: off, on
    EXTRA_SETTING_OCCLUSION,         // sounds behind walls and under water muffled: off, on
    EXTRA_SETTING_HRTF,              // openal's hrtf: off, on
    EXTRA_SETTING_SWAPCHAIN_FORMAT,  // the vulkan swapchain's, at startup: bgra8, rgba8, the other one if it can't
    EXTRA_SETTING_OCCLUSION_CULLING, // what's hidden behind the depth the gpu drew a frame or few ago isn't drawn: off, on
    EXTRA_SETTING_BATCH_DRAWS,       // the plain opaque meshes drawn as records and indirect draws: off, on
    EXTRA_SETTING_GPU_CULLING,       // the batched buildings and objects culled on the gpu, with the batched draws: off, on
    EXTRA_SETTING_CHARSET,           // the servers' strings: CExtraSettings::GetCharsetName's, kept by name in the file
    NUM_EXTRA_SETTINGS,
};

// EXTRA_SETTING_AO's values, rtao needs ray tracing, gtao replaces it without
enum eAoMode
{
    AO_MODE_OFF,
    AO_MODE_SSAO, // screen space, rw::vk::SSAO_SIMPLE
    AO_MODE_GTAO, // screen space, rw::vk::SSAO_GTAO
    AO_MODE_RTAO, // ray traced
};

// EXTRA_SETTING_CLOUDS's values
enum eSkyMode
{
    SKY_DEFAULT,
    SKY_VOLUMETRIC_LOW, // vulkan only
    SKY_VOLUMETRIC_HIGH,
    SKY_REAL_SKYBOX, // needs the mod's files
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
    // the file's values, the defaults for those it hasn't or that aren't valid
    static void Load();
    // the file's other lines stay as they are
    static void Save();

    // a setting's values are 0 to this less one
    static int32 GetNumValues(int32 setting);
    // what the device can do: one that isn't available is off
    static bool IsAvailable(int32 setting);
    // whether a value can be picked now, rtao only with ray tracing on
    static bool IsValueAvailable(int32 setting, int32 value);
    // the value in use
    static int32 Get(int32 setting);
    // changes and saves it, if it's available
    static void Set(int32 setting, int32 value);
    // all of them back to their defaults, saved
    static void Reset();

    static float GetMultiplier(int32 multiplier);
    static void GetMultiplierRange(int32 multiplier, float* pMin, float* pMax);
    // clamped. no save while a slider's dragged, the file would be written every frame
    static void SetMultiplier(int32 multiplier, float value, bool bSave);

    // EXTRA_SETTING_CHARSET's values, as the list shows them
    static const char* GetCharsetName(int32 value);
};
