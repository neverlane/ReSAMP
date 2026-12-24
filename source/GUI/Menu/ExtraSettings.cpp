// The extra settings and extrasettings.ini
#include "ExtraSettings.h"

#include "../../Core/Charset.h"
#include "../../Core/FileMgr.h"
#include "../../Core/Platform/platform.h"
#include "../../ModLoader/ModLoaderIni.h"
#include "../../Renderer/RwStuff/TexDb.h"
#include "../../Renderer/World/RealSkybox.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define EXTRA_SETTINGS_FILE "extrasettings.ini"

// EXTRA_SETTING_CHARSET's: iconv's name, the file's too, NULL for the system's, and the list's
static const struct
{
    const char* pCharset;
    const char* pName;
} aCharsets[] = {
    {NULL, "System default"},
    {"CP1251", "Cyrillic (1251)"},
    {"CP1252", "Western European (1252)"},
    {"CP1250", "Central European (1250)"},
    {"CP1253", "Greek (1253)"},
    {"CP1254", "Turkish (1254)"},
    {"CP1255", "Hebrew (1255)"},
    {"CP1256", "Arabic (1256)"},
    {"CP1257", "Baltic (1257)"},
    {"CP1258", "Vietnamese (1258)"},
    {"CP874", "Thai (874)"},
    {"CP932", "Japanese (932)"},
    {"CP936", "Chinese Simplified (936)"},
    {"CP949", "Korean (949)"},
    {"CP950", "Chinese Traditional (950)"},
    {"UTF-8", "Unicode (UTF-8)"},
};

// where each is in the file, how many values it has and its default
static const struct
{
    const char* pSection;
    const char* pKey;
    int32 numValues;
    int32 defaultValue;
} aSettingInfo[NUM_EXTRA_SETTINGS] = {
    {"graphics", "reflex", 3, 0},
    {"graphics", "raytracing", 2, 0},
    {"graphics", "ambientocclusion", 4, AO_MODE_OFF},
    {"graphics", "rtlights", 2, 0},
    {"graphics", "clouds", 4, SKY_DEFAULT},
    {"graphics", "reflections", 3, 0},
    {"graphics", "grass", 2, 0},
    {"graphics", "volumetriclights", 2, 0},
    {"graphics", "raineffects", 2, 0},
    {"graphics", "tessellation", 2, 0},
    {"graphics", "texturevariation", 2, 1},
    {"graphics", "vegetationwind", 2, 1},
    {"graphics", "speedblur", 2, 1},
    {"graphics", "nitroblur", 2, 1},
    {"audio", "reverb", 2, 0},
    {"audio", "echo", 2, 0},
    {"audio", "occlusion", 2, 0},
    {"audio", "hrtf", 2, 0},
    {"graphics", "swapchainformat", 2, 0},
    {"graphics", "occlusionculling", 2, 0},
    {"graphics", "batchdraws", 2, 1},
    {"graphics", "gpuculling", 2, 1},
    {"misc", "charset", (int32)(sizeof(aCharsets) / sizeof(aCharsets[0])), 0},
};

static int32 s_aValues[NUM_EXTRA_SETTINGS];

static const char* const EXTRA_MULT_SECTION = "tuning";

static const struct
{
    const char* pKey;
    float fMin;
    float fMax;
} aMultiplierInfo[NUM_EXTRA_MULTIPLIERS] = {
    {"cloudspeed", 0.0f, 5.0f},
    {"cloudcoverage", 0.0f, 2.0f},
    {"cloudshadows", 0.0f, 2.0f},
    {"starsspeed", 0.0f, 5.0f},
    {"skybrightness", 0.5f, 2.0f},
    {"skysunset", 0.0f, 2.0f},
    {"sunhalo", 0.0f, 2.0f},
    {"horizonglow", 0.0f, 2.0f},
    {"shadowdarkness", 0.0f, 2.0f},
    {"shadowsoftness", 0.0f, 3.0f},
    {"sunshafts", 0.0f, 3.0f},
    {"aostrength", 0.0f, 1.5f},
    {"aoradius", 0.5f, 2.0f},
    {"skyocclusion", 0.0f, 2.0f},
    // capped: brighter lamps and headlights at night show players more
    {"lightbrightness", 0.0f, 1.5f},
    {"lightglow", 0.0f, 3.0f},
    {"wetreflections", 0.0f, 2.0f},
    {"glassreflections", 0.0f, 2.0f},
    {"rainripples", 0.0f, 2.0f},
    {"rainsplashes", 0.0f, 3.0f},
    {"vegetationsway", 0.0f, 3.0f},
};

static float s_afMultipliers[NUM_EXTRA_MULTIPLIERS];

#define CHARSET_SYSTEM_KEY "system"

static const char* GetCharsetKey(int32 value)
{
    return aCharsets[value].pCharset ? aCharsets[value].pCharset : CHARSET_SYSTEM_KEY;
}

static void ApplyCharset()
{
    SetServerCharset(aCharsets[s_aValues[EXTRA_SETTING_CHARSET]].pCharset);
}

const char* CExtraSettings::GetCharsetName(int32 value)
{
    return value >= 0 && value < aSettingInfo[EXTRA_SETTING_CHARSET].numValues ? aCharsets[value].pName : "";
}

static void GetPath(char* pPath, size_t size)
{
    snprintf(pPath, size, "%s" PATH_SEPARATOR_STRING EXTRA_SETTINGS_FILE, CFileMgr::GetUserDirectory());
}

void CExtraSettings::Load()
{
    for (int32 i = 0; i < NUM_EXTRA_MULTIPLIERS; i++)
        s_afMultipliers[i] = 1.0f;
    char path[GAME_MAX_PATH * 2];
    GetPath(path, sizeof(path));

    CModLoaderIni ini;
    ini.Load(path);
    for (int32 i = 0; i < NUM_EXTRA_SETTINGS; i++)
    {
        s_aValues[i] = aSettingInfo[i].defaultValue;
        const std::string* pValue = ini.Get(aSettingInfo[i].pSection, aSettingInfo[i].pKey);
        if (!pValue)
            continue;
        if (i == EXTRA_SETTING_CHARSET)
        {
            for (int32 j = 0; j < aSettingInfo[i].numValues; j++)
            {
                if (SDL_strcasecmp(pValue->c_str(), GetCharsetKey(j)) == 0)
                    s_aValues[i] = j;
            }
            continue;
        }
        char* pEnd;
        long value = strtol(pValue->c_str(), &pEnd, 10);
        if (pEnd != pValue->c_str() && *pEnd == '\0' && value >= 0 && value < aSettingInfo[i].numValues)
            s_aValues[i] = (int32)value;
    }
    // the old on/off ao key, on was rtao with ray tracing, else ssao
    if (!ini.Get(aSettingInfo[EXTRA_SETTING_AO].pSection, aSettingInfo[EXTRA_SETTING_AO].pKey))
    {
        const std::string* pOld = ini.Get("graphics", "ao");
        if (pOld && *pOld == "1")
            s_aValues[EXTRA_SETTING_AO] = s_aValues[EXTRA_SETTING_RAY_TRACING] != 0 ? AO_MODE_RTAO : AO_MODE_SSAO;
    }
    // the old swapchain format key, rgba8 or anything else for bgra8
    if (!ini.Get(aSettingInfo[EXTRA_SETTING_SWAPCHAIN_FORMAT].pSection, aSettingInfo[EXTRA_SETTING_SWAPCHAIN_FORMAT].pKey))
    {
        const std::string* pOld = ini.Get("vulkan", "swapchain-format");
        if (pOld && SDL_strcasecmp(pOld->c_str(), "rgba8") == 0)
            s_aValues[EXTRA_SETTING_SWAPCHAIN_FORMAT] = 1;
    }
#ifdef RW_VULKAN
    // only at startup, the pipelines are made for it
    rw::vk::preferRgba8Swapchain(s_aValues[EXTRA_SETTING_SWAPCHAIN_FORMAT] == 1);
#endif
    for (int32 i = 0; i < NUM_EXTRA_MULTIPLIERS; i++)
    {
        s_afMultipliers[i] = 1.0f;
        const std::string* pValue = ini.Get(EXTRA_MULT_SECTION, aMultiplierInfo[i].pKey);
        if (!pValue)
            continue;
        char* pEnd;
        float value = strtof(pValue->c_str(), &pEnd);
        if (pEnd != pValue->c_str() && *pEnd == '\0' && isfinite(value) && value >= aMultiplierInfo[i].fMin && value <= aMultiplierInfo[i].fMax)
            s_afMultipliers[i] = value;
    }
    ApplyCharset();
}

void CExtraSettings::Save()
{
    char path[GAME_MAX_PATH * 2];
    GetPath(path, sizeof(path));

    CModLoaderIni ini;
    ini.Load(path);
    for (int32 i = 0; i < NUM_EXTRA_SETTINGS; i++)
    {
        char value[16];
        snprintf(value, sizeof(value), "%d", s_aValues[i]);
        ini.Set(aSettingInfo[i].pSection, aSettingInfo[i].pKey, i == EXTRA_SETTING_CHARSET ? GetCharsetKey(s_aValues[i]) : value);
    }
    for (int32 i = 0; i < NUM_EXTRA_MULTIPLIERS; i++)
    {
        char value[16];
        snprintf(value, sizeof(value), "%.2f", s_afMultipliers[i]);
        ini.Set(EXTRA_MULT_SECTION, aMultiplierInfo[i].pKey, value);
    }
    ini.Save(path);
}

int32 CExtraSettings::GetNumValues(int32 setting)
{
#ifdef RW_VULKAN
    // the ray traced reflections only with ray tracing
    if (setting == EXTRA_SETTING_REFLECTIONS && !rw::vk::rtSupported())
        return aSettingInfo[setting].numValues - 1;
#endif
    return aSettingInfo[setting].numValues;
}

bool CExtraSettings::IsAvailable(int32 setting)
{
    switch (setting)
    {
        case EXTRA_SETTING_REFLEX:
#ifdef RW_VULKAN
            return rw::vk::reflexSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_RAY_TRACING:
        case EXTRA_SETTING_RT_LIGHTS:
        case EXTRA_SETTING_VOLUMETRIC_LIGHTS:
#ifdef RW_VULKAN
            return rw::vk::rtSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_AO:
#ifdef RW_VULKAN
            return rw::vk::ssaoSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_REFLECTIONS:
#ifdef RW_VULKAN
            return rw::vk::sceneCopySupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_TESSELLATION:
#ifdef RW_VULKAN
            return rw::vk::tessellationSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_OCCLUSION_CULLING:
#ifdef RW_VULKAN
            return rw::vk::occlusionSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_BATCH_DRAWS:
#ifdef RW_VULKAN
            return rw::vk::batchSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_GPU_CULLING:
#ifdef RW_VULKAN
            return rw::vk::sceneSupported() != 0;
#else
            return false;
#endif
        case EXTRA_SETTING_RAIN_EFFECTS:
        case EXTRA_SETTING_SWAPCHAIN_FORMAT:
#ifdef RW_VULKAN
            return true;
#else
            return false;
#endif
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
#ifdef RW_VULKAN
            return rw::vk::cloudsSupported() != 0;
#else
            return false;
#endif
        }
    }
    return true;
}

int32 CExtraSettings::Get(int32 setting)
{
    if (!IsAvailable(setting))
        return 0;
    // rtao without ray tracing falls back to gtao, the rest to off
    if (!IsValueAvailable(setting, s_aValues[setting]))
        return setting == EXTRA_SETTING_AO ? AO_MODE_GTAO : 0;
    // a value the device can't do is the highest one it can, the screen space reflections for the ray traced ones
    int32 numValues = GetNumValues(setting);
    return s_aValues[setting] < numValues ? s_aValues[setting] : numValues - 1;
}

void CExtraSettings::Set(int32 setting, int32 value)
{
    if (!IsAvailable(setting) || value < 0 || value >= GetNumValues(setting) || !IsValueAvailable(setting, value) || value == s_aValues[setting])
        return;
    s_aValues[setting] = value;
    if (setting == EXTRA_SETTING_CHARSET)
        ApplyCharset();
    Save();
}

void CExtraSettings::Reset()
{
    for (int32 i = 0; i < NUM_EXTRA_SETTINGS; i++)
        s_aValues[i] = aSettingInfo[i].defaultValue;
    for (int32 i = 0; i < NUM_EXTRA_MULTIPLIERS; i++)
        s_afMultipliers[i] = 1.0f;
    ApplyCharset();
    Save();
}

float CExtraSettings::GetMultiplier(int32 multiplier)
{
    return s_afMultipliers[multiplier];
}

void CExtraSettings::GetMultiplierRange(int32 multiplier, float* pMin, float* pMax)
{
    *pMin = aMultiplierInfo[multiplier].fMin;
    *pMax = aMultiplierInfo[multiplier].fMax;
}

void CExtraSettings::SetMultiplier(int32 multiplier, float value, bool bSave)
{
    if (!isfinite(value))
        return;
    value = roundf(value * 100.0f) / 100.0f;
    value = value < aMultiplierInfo[multiplier].fMin ? aMultiplierInfo[multiplier].fMin : value > aMultiplierInfo[multiplier].fMax ? aMultiplierInfo[multiplier].fMax : value;
    s_afMultipliers[multiplier] = value;
    if (bSave)
        Save();
}
