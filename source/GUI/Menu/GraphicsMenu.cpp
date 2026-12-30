#include "GraphicsMenu.h"

#include "../../Core/Console.h"
#include "ExtraSettings.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <stdio.h>

static const int32 GRAPHICS_MENU_MAX_VALUES = 5;
// the window's width in the font's heights, and its tallest as a share of the screen: it's as tall as its rows
static const float GRAPHICS_MENU_WIDTH = 24.0f;
static const float GRAPHICS_MENU_MAX_HEIGHT = 0.9f;
static const float GRAPHICS_MENU_OFFSET = 2.0f;
static const float GRAPHICS_MENU_VALUE_WIDTH = 0.4f;

static const char* const GRAPHICS_MENU_NO_RAY_QUERIES = "Not available: needs a GPU with Vulkan ray queries.";
static const char* const GRAPHICS_MENU_NO_DEVICE = "Not available on this GPU or renderer.";

// a setting's row: its name, what it does, why it can't be on, and its values' names and what each does. no names for
// an off and on checkbox. a list the device makes has its names from pGetValueName instead, and no row while it can't
// be picked
struct sGraphicsSetting
{
    int32 setting;
    const char* pName;
    const char* pTooltip;
    const char* pUnavailable;
    const char* apValues[GRAPHICS_MENU_MAX_VALUES];
    const char* apValueTooltips[GRAPHICS_MENU_MAX_VALUES];
    const char* (*pGetValueName)(int32 value);
};

static const sGraphicsSetting aRayTracing[] = {
    {EXTRA_SETTING_RAY_TRACING, "Ray Tracing", "Ray traced shadows from the sun and the moon.", GRAPHICS_MENU_NO_RAY_QUERIES},
    {EXTRA_SETTING_RT_LIGHTS, "Ray Traced Lights", "Street lamps, headlights and explosions light what they reach.", GRAPHICS_MENU_NO_RAY_QUERIES},
    {EXTRA_SETTING_VOLUMETRIC_LIGHTS, "Volumetric Lights", "Street lamps and headlights glow in the fog and the rain.", GRAPHICS_MENU_NO_RAY_QUERIES},
    {EXTRA_SETTING_AO,
     "Ambient Occlusion",
     "Darkens corners, gaps and what's under things.",
     GRAPHICS_MENU_NO_DEVICE,
     {"Off", "SSAO", "GTAO", "RTAO"},
     {"No ambient occlusion.", "Screen space, from what's on the screen. The lightest on the GPU.",
      "Screen space ground truth ambient occlusion: more accurate, with fewer dark halos, about as light as SSAO.",
      "Ray traced: sees what's off the screen and hidden behind things. Needs Ray Tracing on, GTAO without it."}},
};

static const sGraphicsSetting aReflections[] = {
    {EXTRA_SETTING_REFLECTIONS,
     "Reflections",
     "Cars reflect what's around them, the cleaner the more.",
     GRAPHICS_MENU_NO_DEVICE,
     {"Off", "Screen Space", "Ray Traced"},
     {"The cars' environment maps.", "The cars reflect what's on the screen.", "The cars, glass, water and wet ground reflect the world around them. Needs Vulkan ray queries."}},
};

static const sGraphicsSetting aWeather[] = {
    {EXTRA_SETTING_CLOUDS,
     "Sky",
     "What the sky and its clouds look like.",
     GRAPHICS_MENU_NO_DEVICE,
     {"Default", "Volumetric Low", "Volumetric High", "Real Skybox", "No Clouds"},
     {"The game's flat clouds.", "Volumetric clouds that drift with the wind, lighter on the GPU.", "Volumetric clouds, lit through more, with softer edges.",
      "Junior_Djjr's RealSkybox: a photo sky for each weather, with stars at night.", "The game's sky without its clouds."}},
    {EXTRA_SETTING_HEAT_HAZE, "Heat Haze", "The air shimmers in the heat, over fire and under water.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_RAIN_EFFECTS, "Rain Effects", "Splashes, rings in the puddles and rain glinting in the lamps and headlights.", GRAPHICS_MENU_NO_DEVICE},
};

static const sGraphicsSetting aDetail[] = {
    {EXTRA_SETTING_GRASS, "Grass", "Grass on the ground, swaying in the wind.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_TESSELLATION, "Tessellation", "Rounder cars, wheels and people up close.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_TEXTURE_VARIATION, "Texture Variation", "Ground, grass and rock textures without visible repeats.", "Not available: needs models\\texdb.txt."},
    {EXTRA_SETTING_VEGETATION_WIND, "Vegetation Wind", "Trees and plants sway in the wind.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_SOFT_SHADOWS, "Soft Shadows", "Soft shadows under people, and under cars and lamp posts without a volumetric one.\nRay Tracing has its own instead.",
     GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_STENCIL_SHADOWS, "Volumetric Shadows",
     "Cars, trees and lamp posts cast a shadow of their own shape. Ray Tracing has its own instead.\nNeeds Visual FX Quality at medium or higher.", GRAPHICS_MENU_NO_DEVICE},
};

static const sGraphicsSetting aCamera[] = {
    {EXTRA_SETTING_SPEED_BLUR, "Speed Blur", "The view blurs at the edges when driving fast.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_NITRO_BLUR, "Nitro Blur", "The view blurs when the nitro fires.", GRAPHICS_MENU_NO_DEVICE},
};

static const sGraphicsSetting aPerformance[] = {
    {EXTRA_SETTING_REFLEX,
     "NVIDIA Reflex",
     "Lowers input latency.",
     "Not available: needs an NVIDIA GPU and driver with Vulkan Reflex.",
     {"Off", "On", "On + Boost"},
     {"No Reflex.", "Lower latency.", "Lower latency, the GPU's clocks kept up."}},
    {EXTRA_SETTING_SWAPCHAIN_FORMAT,
     "Swapchain Format",
     "The format of the images the game shows. RGBA8 may fix low FPS on some laptops. Applies after a restart.",
     GRAPHICS_MENU_NO_DEVICE,
     {"BGRA8", "RGBA8"},
     {"The usual one on Windows.", "May fix low FPS on some laptops. BGRA8 if the GPU can't."}},
};

static const sGraphicsSetting aAudio[] = {
    {EXTRA_SETTING_REVERB, "Reverb", "Rooms, tunnels and streets reverberate, from how far the walls around are.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_ECHO, "Echo", "Far walls and hillsides send gunshots and explosions back.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_OCCLUSION, "Occlusion", "Sounds behind walls and under water are muffled.", GRAPHICS_MENU_NO_DEVICE},
    {EXTRA_SETTING_HRTF, "HRTF", "3D sound for headphones: what's above, below and behind can be told apart.", GRAPHICS_MENU_NO_DEVICE},
};

static const sGraphicsSetting aMisc[] = {
    {EXTRA_SETTING_CHARSET,
     "Charset",
     "What the servers' text is in: chat, dialogs, names, text draws and scripts. System default is Windows' language for "
     "non-Unicode programs, most Russian and Ukrainian servers use Cyrillic.",
     GRAPHICS_MENU_NO_DEVICE,
     {},
     {},
     CExtraSettings::GetCharsetName},
    {EXTRA_SETTING_FOCUS_MENU, "Menu on Return", "The pause menu opens when you come back to the game's window.", GRAPHICS_MENU_NO_DEVICE},
};

static const struct
{
    const char* pName;
    const sGraphicsSetting* pSettings;
    int32 numSettings;
} aGroups[] = {
    {"Ray Tracing", aRayTracing, (int32)IM_ARRAYSIZE(aRayTracing)},
    {"Reflections", aReflections, (int32)IM_ARRAYSIZE(aReflections)},
    {"Weather", aWeather, (int32)IM_ARRAYSIZE(aWeather)},
    {"Detail", aDetail, (int32)IM_ARRAYSIZE(aDetail)},
    {"Camera", aCamera, (int32)IM_ARRAYSIZE(aCamera)},
    {"Performance", aPerformance, (int32)IM_ARRAYSIZE(aPerformance)},
    {"Audio", aAudio, (int32)IM_ARRAYSIZE(aAudio)},
    {"Misc", aMisc, (int32)IM_ARRAYSIZE(aMisc)},
};

// the setting another has no effect without, -1 for none
static int32 GetRequirement(int32 setting)
{
    switch (setting)
    {
        case EXTRA_SETTING_RT_LIGHTS:
            return EXTRA_SETTING_RAY_TRACING;
        case EXTRA_SETTING_VOLUMETRIC_LIGHTS:
            return EXTRA_SETTING_RT_LIGHTS;
    }
    return -1;
}

static const char* GetName(int32 setting)
{
    for (const auto& group : aGroups)
    {
        for (int32 i = 0; i < group.numSettings; i++)
        {
            if (group.pSettings[i].setting == setting)
                return group.pSettings[i].pName;
        }
    }
    return "";
}

// what it needs is on, all the way up; the setting that's off otherwise, -1 if none
static int32 GetMissingRequirement(int32 setting)
{
    for (int32 required = GetRequirement(setting); required >= 0; required = GetRequirement(required))
    {
        if (CExtraSettings::Get(required) == 0)
            return required;
    }
    return -1;
}

// NULL if it can be picked
static const char* GetValueUnavailable(int32 setting, int32 value)
{
    if (CExtraSettings::IsValueAvailable(setting, value))
        return NULL;
    if (setting == EXTRA_SETTING_CLOUDS)
    {
        if (value == SKY_REAL_SKYBOX)
            return "Not available: needs RealSkybox's realskybox/skybox.dff, skyboxes.txd and skyboxes.dat in the game's folder or a mod.";
        return GRAPHICS_MENU_NO_DEVICE;
    }
    if (!CExtraSettings::IsAvailable(EXTRA_SETTING_RAY_TRACING))
        return GRAPHICS_MENU_NO_RAY_QUERIES;
    return "Not available: needs Ray Tracing on.";
}

static void RowTooltip(const sGraphicsSetting& setting, bool bAvailable, int32 missing)
{
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        return;
    if (!bAvailable)
        ImGui::SetTooltip("%s", setting.pUnavailable);
    else if (missing >= 0)
        ImGui::SetTooltip("%s\nNo effect with %s off.", setting.pTooltip, GetName(missing));
    else
        ImGui::SetTooltip("%s", setting.pTooltip);
}

static const char* GetValueName(const sGraphicsSetting& setting, int32 value)
{
    if (setting.pGetValueName)
        return setting.pGetValueName(value);
    return value < GRAPHICS_MENU_MAX_VALUES && setting.apValues[value] ? setting.apValues[value] : "";
}

static void DrawSetting(const sGraphicsSetting& setting)
{
    bool bAvailable = CExtraSettings::IsAvailable(setting.setting);
    int32 missing = GetMissingRequirement(setting.setting);
    int32 value = CExtraSettings::Get(setting.setting);

    ImGui::TableNextRow();
    ImGui::PushID(setting.setting);
    ImGui::BeginDisabled(!bAvailable);

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    if (missing >= 0)
        ImGui::TextDisabled("%s", setting.pName);
    else
        ImGui::TextUnformatted(setting.pName);
    RowTooltip(setting, bAvailable, missing);

    ImGui::TableNextColumn();
    if (!setting.apValues[0] && !setting.pGetValueName)
    {
        bool bOn = value != 0;
        if (ImGui::Checkbox("##value", &bOn))
            CExtraSettings::Set(setting.setting, bOn ? 1 : 0);
        RowTooltip(setting, bAvailable, missing);
    }
    else
    {
        ImGui::SetNextItemWidth(-FLT_MIN);
        bool bListOpen = ImGui::BeginCombo("##value", GetValueName(setting, value));
        RowTooltip(setting, bAvailable, missing);
        if (bListOpen)
        {
            int32 numValues = CExtraSettings::GetNumValues(setting.setting);
            if (!setting.pGetValueName)
                numValues = SDL_min(numValues, GRAPHICS_MENU_MAX_VALUES);
            for (int32 i = 0; i < numValues; i++)
            {
                const char* pValueUnavailable = GetValueUnavailable(setting.setting, i);
                ImGui::BeginDisabled(pValueUnavailable != NULL);
                ImGui::PushID(i);
                if (ImGui::Selectable(GetValueName(setting, i), i == value))
                    CExtraSettings::Set(setting.setting, i);
                ImGui::PopID();
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && i < GRAPHICS_MENU_MAX_VALUES && setting.apValueTooltips[i])
                {
                    if (pValueUnavailable)
                        ImGui::SetTooltip("%s\n%s", setting.apValueTooltips[i], pValueUnavailable);
                    else
                        ImGui::SetTooltip("%s", setting.apValueTooltips[i]);
                }
                if (i == value)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
    }

    ImGui::EndDisabled();
    ImGui::PopID();
}

struct sGraphicsMultiplier
{
    int32 multiplier;
    const char* pName;
    const char* pTooltip;
    bool (*pIsActive)();
    const char* pInactive;
};

static bool IsSkyMoving()
{
    int32 sky = CExtraSettings::Get(EXTRA_SETTING_CLOUDS);
    return sky != SKY_DEFAULT && sky != SKY_NO_CLOUDS;
}

static bool IsVolumetricSky()
{
    int32 sky = CExtraSettings::Get(EXTRA_SETTING_CLOUDS);
    return sky == SKY_VOLUMETRIC_LOW || sky == SKY_VOLUMETRIC_HIGH;
}

static bool IsCloudShadowOn()
{
    return IsVolumetricSky() && CExtraSettings::Get(EXTRA_SETTING_RAY_TRACING) != 0;
}

static bool IsSkyboxOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_REAL_SKYBOX;
}

static bool IsAlwaysOn()
{
    return true;
}

static bool IsRayTracingOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_RAY_TRACING) != 0;
}

static bool IsAoOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_AO) != AO_MODE_OFF;
}

static bool IsRtaoOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_AO) == AO_MODE_RTAO;
}

static bool IsRtLightsOn()
{
    return IsRayTracingOn() && CExtraSettings::Get(EXTRA_SETTING_RT_LIGHTS) != 0;
}

static bool IsLightGlowOn()
{
    return IsRtLightsOn() && CExtraSettings::Get(EXTRA_SETTING_VOLUMETRIC_LIGHTS) != 0;
}

static bool IsRtReflectionsOn()
{
    return IsRayTracingOn() && CExtraSettings::Get(EXTRA_SETTING_REFLECTIONS) == 2;
}

static bool IsRippleOn()
{
    return IsRtReflectionsOn() && CExtraSettings::Get(EXTRA_SETTING_RAIN_EFFECTS) != 0;
}

static bool IsRainEffectsOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_RAIN_EFFECTS) != 0;
}

static bool IsVegetationWindOn()
{
    return CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) != 0;
}

static const char* const NEEDS_SKY = "Needs Sky set to Volumetric or Real Skybox.";
static const char* const NEEDS_VOLUMETRIC = "Needs Sky set to Volumetric.";
static const char* const NEEDS_SKYBOX = "Needs Sky set to Real Skybox.";
static const char* const NEEDS_RT = "Needs Ray Tracing on.";

static const sGraphicsMultiplier aSkyMultipliers[] = {
    {EXTRA_MULT_CLOUD_SPEED, "Cloud Speed", "How fast the clouds move.", IsSkyMoving, NEEDS_SKY},
    {EXTRA_MULT_CLOUD_COVERAGE, "Cloud Coverage", "How much of the sky the clouds cover, in every weather.", IsVolumetricSky, NEEDS_VOLUMETRIC},
    {EXTRA_MULT_CLOUD_SHADOWS, "Cloud Shadows", "How dark the clouds' shadows on the ground are.", IsCloudShadowOn, "Needs Sky set to Volumetric and Ray Tracing on."},
    {EXTRA_MULT_STARS_SPEED, "Star Speed", "How fast the stars turn.", IsSkyboxOn, NEEDS_SKYBOX},
    {EXTRA_MULT_SKY_BRIGHTNESS, "Skybox Brightness", "How bright the skybox's clouds are.", IsSkyboxOn, NEEDS_SKYBOX},
    {EXTRA_MULT_SKY_SUNSET, "Sunset Colour", "How orange the skybox's clouds get at sunrise and sunset.", IsSkyboxOn, NEEDS_SKYBOX},
    {EXTRA_MULT_SUN_HALO, "Sun Halo", "The hazy glow around the sun.", IsAlwaysOn, NULL},
    {EXTRA_MULT_HORIZON_GLOW, "Horizon Glow", "The low sun's glow along the horizon at sunrise and sunset.", IsAlwaysOn, NULL},
};

static const sGraphicsMultiplier aShadowMultipliers[] = {
    {EXTRA_MULT_SHADOW_DARKNESS, "Shadow Darkness", "How dark the sun's and the moon's shadows are.", IsRayTracingOn, NEEDS_RT},
    {EXTRA_MULT_SHADOW_SOFTNESS, "Shadow Softness", "How soft shadow edges get away from what casts them.", IsRayTracingOn, NEEDS_RT},
    {EXTRA_MULT_SUN_SHAFTS, "Sun Shafts", "How bright the sunlight scattered in the air between shadows is.", IsRayTracingOn, NEEDS_RT},
};

static const sGraphicsMultiplier aAoMultipliers[] = {
    {EXTRA_MULT_AO_STRENGTH, "AO Strength", "How dark corners, gaps and what's under things get.", IsAoOn, "Needs Ambient Occlusion on."},
    {EXTRA_MULT_AO_RADIUS, "AO Radius", "How far around things the occlusion reaches. Bigger costs more.", IsAoOn, "Needs Ambient Occlusion on."},
    {EXTRA_MULT_SKY_OCCLUSION, "Sky Occlusion", "How dark it gets where the sky is hidden: under bridges, in tunnels and alleys.", IsRtaoOn,
     "Needs Ambient Occlusion set to RTAO."},
};

static const sGraphicsMultiplier aLightMultipliers[] = {
    {EXTRA_MULT_LIGHT_BRIGHTNESS, "Light Brightness", "How brightly street lamps, headlights and flashes light what they reach.", IsRtLightsOn, "Needs Ray Traced Lights on."},
    {EXTRA_MULT_LIGHT_GLOW, "Light Glow", "How much the lights glow in fog, rain and night air.", IsLightGlowOn, "Needs Volumetric Lights on."},
};

static const sGraphicsMultiplier aWaterMultipliers[] = {
    {EXTRA_MULT_WET_REFLECTIONS, "Wet Reflections", "How strongly wet ground reflects, and how soon it gets wet.", IsRtReflectionsOn, "Needs Reflections set to Ray Traced."},
    {EXTRA_MULT_GLASS_REFLECTIONS, "Glass Reflections", "How strongly building glass reflects the world.", IsRtReflectionsOn, "Needs Reflections set to Ray Traced."},
    {EXTRA_MULT_RAIN_RIPPLES, "Rain Ripples", "How strong the rain's rings on puddles are.", IsRippleOn, "Needs Rain Effects on and Reflections set to Ray Traced."},
    {EXTRA_MULT_RAIN_SPLASHES, "Rain Splashes", "How many splashes the rain makes near you. More costs more.", IsRainEffectsOn, "Needs Rain Effects on."},
};

static const sGraphicsMultiplier aDetailMultipliers[] = {
    {EXTRA_MULT_VEGETATION_SWAY, "Vegetation Sway", "How much trees and plants sway in the wind.", IsVegetationWindOn, "Needs Vegetation Wind on."},
};

static const struct
{
    const char* pName;
    const sGraphicsMultiplier* pMultipliers;
    int32 numMultipliers;
} aMultiplierGroups[] = {
    {"Sky", aSkyMultipliers, (int32)IM_ARRAYSIZE(aSkyMultipliers)},
    {"Shadows", aShadowMultipliers, (int32)IM_ARRAYSIZE(aShadowMultipliers)},
    {"Ambient Occlusion", aAoMultipliers, (int32)IM_ARRAYSIZE(aAoMultipliers)},
    {"Lights", aLightMultipliers, (int32)IM_ARRAYSIZE(aLightMultipliers)},
    {"Rain and Water", aWaterMultipliers, (int32)IM_ARRAYSIZE(aWaterMultipliers)},
    {"Detail", aDetailMultipliers, (int32)IM_ARRAYSIZE(aDetailMultipliers)},
};

static void DrawMultiplier(const sGraphicsMultiplier& entry)
{
    bool bActive = entry.pIsActive();
    float fMin, fMax;
    CExtraSettings::GetMultiplierRange(entry.multiplier, &fMin, &fMax);
    float fValue = CExtraSettings::GetMultiplier(entry.multiplier);

    ImGui::TableNextRow();
    // apart from the settings' ids in the same table
    ImGui::PushID(NUM_EXTRA_SETTINGS + entry.multiplier);
    ImGui::BeginDisabled(!bActive);

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(entry.pName);
    bool bHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);

    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderFloat("##value", &fValue, fMin, fMax, "%.2fx", ImGuiSliderFlags_AlwaysClamp))
        CExtraSettings::SetMultiplier(entry.multiplier, fValue);
    // not every frame while it's dragged
    if (ImGui::IsItemActivated())
        CConsole::HoldSaving(true);
    if (ImGui::IsItemDeactivated())
        CConsole::HoldSaving(false);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        CExtraSettings::SetMultiplier(entry.multiplier, 1.0f);
    bHovered |= ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);

    ImGui::EndDisabled();
    if (bHovered)
    {
        if (bActive)
            ImGui::SetTooltip("%s\nRight-click: back to 1.0. Ctrl+click: type a value.", entry.pTooltip);
        else
            ImGui::SetTooltip("%s\n%s", entry.pTooltip, entry.pInactive);
    }
    ImGui::PopID();
}

void CGraphicsMenu::Draw(bool* pbOpen)
{
    const ImGuiIO& io = ImGui::GetIO();
    float fFontSize = ImGui::GetFontSize();

    ImGui::SetNextWindowPos(ImVec2(fFontSize * GRAPHICS_MENU_OFFSET, fFontSize * GRAPHICS_MENU_OFFSET), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(fFontSize * GRAPHICS_MENU_WIDTH, 0.0f), ImVec2(fFontSize * GRAPHICS_MENU_WIDTH, io.DisplaySize.y * GRAPHICS_MENU_MAX_HEIGHT));

    // the id after ### stays the same as the frame rate changes
    char title[64];
    snprintf(title, sizeof(title), "Settings - %.0f fps###graphics", io.Framerate);
    if (ImGui::Begin(title, pbOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextDisabled("Changes apply at once and are saved.");

        for (const auto& group : aGroups)
        {
            if (!ImGui::CollapsingHeader(group.pName, ImGuiTreeNodeFlags_DefaultOpen))
                continue;
            if (!ImGui::BeginTable(group.pName, 2, ImGuiTableFlags_RowBg))
                continue;
            ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 1.0f - GRAPHICS_MENU_VALUE_WIDTH);
            ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, GRAPHICS_MENU_VALUE_WIDTH);
            for (int32 i = 0; i < group.numSettings; i++)
                DrawSetting(group.pSettings[i]);
            ImGui::EndTable();
        }

        if (ImGui::CollapsingHeader("Fine Tuning"))
        {
            for (const auto& group : aMultiplierGroups)
            {
                ImGui::SeparatorText(group.pName);
                if (!ImGui::BeginTable(group.pName, 2, ImGuiTableFlags_RowBg))
                    continue;
                ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 1.0f - GRAPHICS_MENU_VALUE_WIDTH);
                ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, GRAPHICS_MENU_VALUE_WIDTH);
                for (int32 i = 0; i < group.numMultipliers; i++)
                    DrawMultiplier(group.pMultipliers[i]);
                ImGui::EndTable();
            }
            if (ImGui::Button("Reset Fine Tuning", ImVec2(-FLT_MIN, 0.0f)))
            {
                CConsole::HoldSaving(true);
                for (int32 i = 0; i < NUM_EXTRA_MULTIPLIERS; i++)
                    CExtraSettings::SetMultiplier(i, 1.0f);
                CConsole::HoldSaving(false);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Every slider back to 1.0, saved.");
        }

        ImGui::Separator();
        if (ImGui::Button("Reset to Defaults", ImVec2(-FLT_MIN, 0.0f)))
            CExtraSettings::Reset();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Every setting back to its default, saved.");
        if (ImGui::Button("Close", ImVec2(-FLT_MIN, 0.0f)))
            *pbOpen = false;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("F11 or Esc close it too.");
    }
    ImGui::End();
}
