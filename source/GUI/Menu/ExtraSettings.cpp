#include "ExtraSettings.h"

#include "../../Core/Charset.h"
#include "../../Core/Console.h"
#include "../../Core/Log.h"
#include "../../Renderer/RwStuff/TexDb.h"
#include "../../World/Scene/RealSkybox.h"

#include <math.h>

// EXTRA_SETTING_CHARSET's: iconv's names but the first, and the list's
static const char* const aCharsets[] = {"system", "CP1251", "CP1252", "CP1250", "CP1253", "CP1254", "CP1255", "CP1256",
                                        "CP1257", "CP1258", "CP874",  "CP932",  "CP936",  "CP949",  "CP950",  "UTF-8"};
static const char* const aCharsetNames[] = {"System default",
                                            "Cyrillic (1251)",
                                            "Western European (1252)",
                                            "Central European (1250)",
                                            "Greek (1253)",
                                            "Turkish (1254)",
                                            "Hebrew (1255)",
                                            "Arabic (1256)",
                                            "Baltic (1257)",
                                            "Vietnamese (1258)",
                                            "Thai (874)",
                                            "Japanese (932)",
                                            "Chinese Simplified (936)",
                                            "Korean (949)",
                                            "Chinese Traditional (950)",
                                            "Unicode (UTF-8)"};
static_assert(SDL_arraysize(aCharsets) == SDL_arraysize(aCharsetNames), "charsets");

static const char* const aReflexModes[] = {"off", "on", "boost"};
static const char* const aAoModes[] = {"off", "ssao", "gtao", "rtao"};
static const char* const aSkyModes[] = {"default", "low", "high", "skybox", "noclouds"};
static const char* const aReflectionModes[] = {"off", "screen", "raytraced"};
static const char* const aSwapchainFormats[] = {"bgra8", "rgba8"};

static void OnSettingChanged(CConVarBase& variable);

static CConVarList s_aSettings[] = {
    {"cl_reflex", 0, aReflexModes, "NVIDIA Reflex, lower input latency", CVAR_SAVE, OnSettingChanged},
    {"r_raytracing", false, "Ray traced shadows from the sun and the moon", CVAR_SAVE, OnSettingChanged},
    {"r_ao", AO_MODE_OFF, aAoModes, "Darker corners and gaps, rtao with r_raytracing only", CVAR_SAVE, OnSettingChanged},
    {"r_rt_lights", false, "Ray traced lights, with r_raytracing", CVAR_SAVE, OnSettingChanged},
    {"r_sky", SKY_DEFAULT, aSkyModes, "The sky: the game's, volumetric clouds, RealSkybox or no clouds", CVAR_SAVE, OnSettingChanged},
    {"r_reflections", 0, aReflectionModes, "Reflections, of the screen or ray traced", CVAR_SAVE, OnSettingChanged},
    {"r_grass", false, "Grass on the ground", CVAR_SAVE, OnSettingChanged},
    {"r_rt_volumetric_lights", false, "Lights glow in the fog and the rain, with r_rt_lights", CVAR_SAVE, OnSettingChanged},
    {"r_rain_effects", false, "The rain's splashes and rings", CVAR_SAVE, OnSettingChanged},
    {"r_tessellation", false, "Rounder cars and people up close", CVAR_SAVE, OnSettingChanged},
    {"r_texture_variation", true, "Ground textures without visible repeats", CVAR_SAVE, OnSettingChanged},
    {"r_vegetation_wind", true, "Trees and plants sway in the wind", CVAR_SAVE, OnSettingChanged},
    {"r_soft_shadows", true, "Soft shadows under people, lamp posts and cars, where there's no volumetric one", CVAR_SAVE, OnSettingChanged},
    {"r_volumetric_shadows", true, "Volumetric shadows of cars, trees and lamp posts, with medium effects quality or higher", CVAR_SAVE, OnSettingChanged},
    {"r_heat_haze", true, "The air shimmers in the heat, over fire and under water", CVAR_SAVE, OnSettingChanged},
    {"r_speed_blur", true, "The view blurs when driving fast", CVAR_SAVE, OnSettingChanged},
    {"r_nitro_blur", true, "The view blurs when the nitro fires", CVAR_SAVE, OnSettingChanged},
    {"snd_reverb", false, "Rooms, tunnels and streets reverberate", CVAR_SAVE, OnSettingChanged},
    {"snd_echo", false, "Far walls send gunshots and explosions back", CVAR_SAVE, OnSettingChanged},
    {"snd_occlusion", false, "Sounds behind walls and under water are muffled", CVAR_SAVE, OnSettingChanged},
    {"snd_hrtf", false, "3D sound for headphones", CVAR_SAVE, OnSettingChanged},
    {"vid_swapchain_format", 0, aSwapchainFormats, "The format of the images the game shows", CVAR_SAVE | CVAR_RESTART, OnSettingChanged},
    {"cl_charset", 0, aCharsets, "What the servers' text is in", CVAR_SAVE, OnSettingChanged},
    {"cl_focus_menu", false, "The pause menu opens when you come back to the game's window", CVAR_SAVE, OnSettingChanged},
};
static_assert(SDL_arraysize(s_aSettings) == NUM_EXTRA_SETTINGS, "settings");

static CConVar<float> s_aMultipliers[] = {
    {"r_cloud_speed", 1.0f, 0.0f, 5.0f, "How fast the clouds move", CVAR_SAVE},
    {"r_cloud_coverage", 1.0f, 0.0f, 2.0f, "How much of the sky the volumetric clouds cover", CVAR_SAVE},
    {"r_cloud_shadows", 1.0f, 0.0f, 2.0f, "How dark the clouds' shadows are", CVAR_SAVE},
    {"r_stars_speed", 1.0f, 0.0f, 5.0f, "How fast the skybox's stars turn", CVAR_SAVE},
    {"r_skybox_brightness", 1.0f, 0.5f, 2.0f, "How bright the skybox's clouds are", CVAR_SAVE},
    {"r_skybox_sunset", 1.0f, 0.0f, 2.0f, "How orange the skybox's clouds get at sunset", CVAR_SAVE},
    {"r_sun_halo", 1.0f, 0.0f, 2.0f, "The hazy glow around the sun", CVAR_SAVE},
    {"r_horizon_glow", 1.0f, 0.0f, 2.0f, "The low sun's glow along the horizon", CVAR_SAVE},
    {"r_rt_shadow_darkness", 1.0f, 0.0f, 2.0f, "How dark the ray traced shadows are", CVAR_SAVE},
    {"r_rt_shadow_softness", 1.0f, 0.0f, 3.0f, "How soft the ray traced shadows' edges get", CVAR_SAVE},
    {"r_rt_sun_shafts", 1.0f, 0.0f, 3.0f, "How bright the sunlight in the air between shadows is", CVAR_SAVE},
    {"r_ao_strength", 1.0f, 0.0f, 1.5f, "How dark the ambient occlusion is", CVAR_SAVE},
    {"r_ao_radius", 1.0f, 0.5f, 2.0f, "How far the ambient occlusion reaches", CVAR_SAVE},
    {"r_rt_sky_occlusion", 1.0f, 0.0f, 2.0f, "How dark it gets where the sky is hidden, with rtao", CVAR_SAVE},
    {"r_rt_light_brightness", 1.0f, 0.0f, 3.0f, "How brightly the ray traced lights light things", CVAR_SAVE},
    {"r_rt_light_glow", 1.0f, 0.0f, 3.0f, "How much the volumetric lights glow", CVAR_SAVE},
    {"r_wet_reflections", 1.0f, 0.0f, 2.0f, "How strongly wet ground reflects", CVAR_SAVE},
    {"r_glass_reflections", 1.0f, 0.0f, 2.0f, "How strongly building glass reflects", CVAR_SAVE},
    {"r_rain_ripples", 1.0f, 0.0f, 2.0f, "How strong the rain's rings on puddles are", CVAR_SAVE},
    {"r_rain_splashes", 1.0f, 0.0f, 3.0f, "How many splashes the rain makes", CVAR_SAVE},
    {"r_vegetation_sway", 1.0f, 0.0f, 3.0f, "How much trees and plants sway", CVAR_SAVE},
};
static_assert(SDL_arraysize(s_aMultipliers) == NUM_EXTRA_MULTIPLIERS, "multipliers");

static void ApplyCharset()
{
    int32 value = s_aSettings[EXTRA_SETTING_CHARSET].Get();
    SetServerCharset(value ? aCharsets[value] : NULL);
}

static void OnSettingChanged(CConVarBase& variable)
{
    int32 setting = (int32)(static_cast<CConVarList*>(&variable) - s_aSettings);
    if (setting == EXTRA_SETTING_CHARSET)
        ApplyCharset();
    // the menu doesn't offer those, the console takes any
    int32 used = CExtraSettings::Get(setting);
    if (used != s_aSettings[setting].Get())
        CLog::Print("! %s: can't be %s now, %s is used", variable.GetName(), variable.GetText().c_str(), s_aSettings[setting].GetValueName(used));
}

const char* CExtraSettings::GetCharsetName(int32 value)
{
    return value >= 0 && value < (int32)SDL_arraysize(aCharsetNames) ? aCharsetNames[value] : "";
}

void CExtraSettings::Init()
{
    // only at startup, the pipelines are made for it
    rw::vk::preferRgba8Swapchain(s_aSettings[EXTRA_SETTING_SWAPCHAIN_FORMAT].Get() == 1);
    ApplyCharset();
}

int32 CExtraSettings::GetNumValues(int32 setting)
{
    // the ray traced reflections only with ray tracing
    if (setting == EXTRA_SETTING_REFLECTIONS && !rw::vk::rtSupported())
        return s_aSettings[setting].GetNumNames() - 1;
    return s_aSettings[setting].GetNumNames();
}

bool CExtraSettings::IsAvailable(int32 setting)
{
    switch (setting)
    {
        case EXTRA_SETTING_REFLEX:
            return rw::vk::reflexSupported() != 0;
        case EXTRA_SETTING_RAY_TRACING:
        case EXTRA_SETTING_RT_LIGHTS:
        case EXTRA_SETTING_VOLUMETRIC_LIGHTS:
            return rw::vk::rtSupported() != 0;
        case EXTRA_SETTING_AO:
            return rw::vk::ssaoSupported() != 0;
        case EXTRA_SETTING_REFLECTIONS:
            return rw::vk::sceneCopySupported() != 0;
        case EXTRA_SETTING_TESSELLATION:
            return rw::vk::tessellationSupported() != 0;
        case EXTRA_SETTING_RAIN_EFFECTS:
        case EXTRA_SETTING_SWAPCHAIN_FORMAT:
            return true;
        case EXTRA_SETTING_TEXTURE_VARIATION:
            return IsTexDbLoaded();
    }
    return true;
}

bool CExtraSettings::IsValueAvailable(int32 setting, int32 value)
{
    if (setting == EXTRA_SETTING_AO && value == AO_MODE_RTAO)
        return Get(EXTRA_SETTING_RAY_TRACING) != 0;
    if (setting == EXTRA_SETTING_CLOUDS)
    {
        if (value == SKY_REAL_SKYBOX)
            return IsRealSkyboxAvailable();
        if (value == SKY_VOLUMETRIC_LOW || value == SKY_VOLUMETRIC_HIGH)
        {
            return rw::vk::cloudsSupported() != 0;
        }
    }
    return true;
}

int32 CExtraSettings::Get(int32 setting)
{
    if (!IsAvailable(setting))
        return 0;
    int32 value = s_aSettings[setting].Get();
    // rtao without ray tracing falls back to gtao, the rest to off
    if (!IsValueAvailable(setting, value))
        return setting == EXTRA_SETTING_AO ? AO_MODE_GTAO : 0;
    // a value the device can't do is the highest one it can, the screen space reflections for the ray traced ones
    int32 numValues = GetNumValues(setting);
    return value < numValues ? value : numValues - 1;
}

void CExtraSettings::Set(int32 setting, int32 value)
{
    if (IsAvailable(setting) && value >= 0 && value < GetNumValues(setting) && IsValueAvailable(setting, value))
        s_aSettings[setting].Set(value);
}

void CExtraSettings::Reset()
{
    CConsole::HoldSaving(true);
    for (CConVarList& setting : s_aSettings)
        setting.Reset();
    for (CConVar<float>& multiplier : s_aMultipliers)
        multiplier.Reset();
    CConsole::HoldSaving(false);
}

float CExtraSettings::GetMultiplier(int32 multiplier)
{
    return s_aMultipliers[multiplier].Get();
}

void CExtraSettings::GetMultiplierRange(int32 multiplier, float* pMin, float* pMax)
{
    *pMin = s_aMultipliers[multiplier].GetMin();
    *pMax = s_aMultipliers[multiplier].GetMax();
}

void CExtraSettings::SetMultiplier(int32 multiplier, float value)
{
    if (!isfinite(value))
        return;
    s_aMultipliers[multiplier].Set(roundf(value * 100.0f) / 100.0f);
}
