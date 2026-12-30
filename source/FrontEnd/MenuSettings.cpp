#include "MenuSettings.h"

#include "../App/App.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/Radio/RadioStations.h"
#include "../Core/Console.h"
#include "../GUI/ClientConfig.h"
#include "../Peds/Input/Pad.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Gamma.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Renderer.h"
#include "Frontend.h"
#include "Text.h"

#include <math.h>

static bool s_bLoaded;
static bool s_bFpsLimitLoaded;

template <typename V, typename T>
class CMenuVar : public V
{
public:
    typedef T (*GetProc)();
    typedef void (*SetProc)(T value);

    template <typename... Args>
    CMenuVar(GetProc pGet, SetProc pSet, Args&&... args) : V(static_cast<Args&&>(args)...), m_pGet(pGet), m_pSet(pSet)
    {}

protected:
    T GetValue() const override
    {
        return m_pGet();
    }
    void SetValue(T value) override
    {
        m_pSet(value);
        if (CConsole::IsLoadingConfig())
            s_bLoaded = true;
    }

private:
    GetProc m_pGet;
    SetProc m_pSet;
};

typedef CMenuVar<CConVar<bool>, bool> MenuBool;
typedef CMenuVar<CConVar<int32>, int32> MenuInt;
typedef CMenuVar<CConVar<float>, float> MenuFloat;
typedef CMenuVar<CConVarList, int32> MenuList;

#define FIELD(T, field) []() -> T { return (T)(field); }, [](T value) { field = static_cast<decltype(field)>(value); }

static CMenuManager& s_menu = FrontEndMenuManager;

// two digits, what's typed is what's shown
static float Round(float value)
{
    return roundf(value * 100.0f) / 100.0f;
}

static void ApplyVolumes(CConVarBase&)
{
    AudioEngine.SetMusicMasterVolume(s_menu.m_PrefsMusicVolume);
    AudioEngine.SetEffectsMasterVolume(s_menu.m_PrefsSfxVolume);
}

static void ApplyBass(CConVarBase&)
{
    AudioEngine.SetBassEnhanceOnOff(s_menu.m_PrefsUseBass);
}

static void ApplyRetune(CConVarBase&)
{
    AudioEngine.SetRadioAutoRetuneOnOff(s_menu.m_PrefsAutoRetune);
}

static void ApplyStation(CConVarBase&)
{
    AudioEngine.RetuneRadio(s_menu.m_PrefsRadioStation);
}

// eRadioStations' order
static const char* const aStations[] = {"none", "playback", "krose", "kdst", "bounce", "sfur", "rls", "radiox", "csr", "kjah", "mastersounds", "wctr", "user", "off"};
static_assert(SDL_arraysize(aStations) == NUM_RADIO_STATIONS, "stations");
static const char* const aPlayModes[] = {"radio", "random", "sequential"};

static MenuFloat s_volume([] { return Round(s_menu.m_PrefsSfxVolume / (float)VOLUME_MAX); }, [](float value) { s_menu.m_PrefsSfxVolume = (int8)roundf(value * VOLUME_MAX); },
                          "snd_volume", 1.0f, 0.0f, 1.0f, "The effects' volume", CVAR_SAVE, ApplyVolumes);
static MenuFloat s_musicVolume([] { return Round(s_menu.m_PrefsMusicVolume / (float)VOLUME_MAX); },
                               [](float value) { s_menu.m_PrefsMusicVolume = (int8)roundf(value * VOLUME_MAX); }, "snd_music_volume", 1.0f, 0.0f, 1.0f,
                               "The radio's and the music's volume", CVAR_SAVE, ApplyVolumes);
static MenuBool s_bass(FIELD(bool, s_menu.m_PrefsUseBass), "snd_bass", true, "More bass on the radio", CVAR_SAVE, ApplyBass);
static MenuBool s_retune(FIELD(bool, s_menu.m_PrefsAutoRetune), "snd_radio_retune", true, "The cars' radios tune in by themselves", CVAR_SAVE, ApplyRetune);
static MenuList s_station(FIELD(int32, s_menu.m_PrefsRadioStation), "snd_radio_station", (int32)RS_CLASSIC_HIP_HOP, aStations, "The radio station", CVAR_SAVE, ApplyStation);
static MenuList s_tracksMode(FIELD(int32, s_menu.m_PrefsPlayMode), "snd_tracks_mode", 0, aPlayModes, "How your own tracks play", CVAR_SAVE);
static MenuBool s_tracksAutoscan(FIELD(bool, s_menu.m_PrefsAutoMediaScan), "snd_tracks_autoscan", false, "Looks for your own tracks at the start", CVAR_SAVE);
static MenuInt s_tracksLast(FIELD(int32, s_menu.m_PrefsLastUserTrackID), "snd_tracks_last", 0, 0, INT32_MAX, "Your own track that played last", CVAR_SAVE);

static void ApplyBrightness(CConVarBase&)
{
    GammaTable.setGamma(s_menu.m_PrefsBrightness / BRIGHTNESS_GAMMA_SCALE, false);
}

static void ApplyDrawDistance(CConVarBase&)
{
    CRenderer::SetLodDistanceScale(s_menu.m_PrefsLOD);
}

static void ApplyMipmaps(CConVarBase&)
{
    rw::Texture::setMipmapping(s_menu.m_PrefsMipMap);
}

static void ApplyAntialiasing(CConVarBase&)
{
    s_menu.m_PrefsAntiAliasingDisp = s_menu.GetAntialiasingChoice();
    if (s_menu.GetMultiSamplingLevels() != (int32)rw::Engine::getMultiSamplingLevels())
        RequestVideoModeReset();
}

// eAspectRatioSetting's order
static const char* const aAspects[] = {"auto", "16:9", "16:10", "21:9", "32:9", "4:3", "5:4"};
static_assert(SDL_arraysize(aAspects) == NUM_ASPECT_RATIO_SETTINGS, "aspects");
static const char* const aAntialiasingModes[] = {"msaa", "cmaa2", "taa"};
static_assert(SDL_arraysize(aAntialiasingModes) == NUM_ANTIALIASING_MODES, "antialiasing");
static const char* const aFxQualities[] = {"low", "medium", "high", "very_high"};

static MenuInt s_adapter(FIELD(int32, s_menu.m_PrefsSubSystem), "vid_adapter", 0, 0, 15, "The display the game is on", CVAR_SAVE | CVAR_RESTART);
static MenuList s_aspect(FIELD(int32, s_menu.m_PrefsUseWideScreen), "vid_aspect", (int32)ASPECT_RATIO_DEFAULT, aAspects, "The picture's shape", CVAR_SAVE);
static MenuFloat s_brightness([] { return Round(s_menu.m_PrefsBrightness / (float)BRIGHTNESS_DEFAULT); },
                              [](float value) { s_menu.m_PrefsBrightness = static_cast<decltype(s_menu.m_PrefsBrightness)>(roundf(value * BRIGHTNESS_DEFAULT)); }, "vid_brightness",
                              1.0f, 0.0f, BRIGHTNESS_MAX / BRIGHTNESS_DEFAULT, "The picture's brightness", CVAR_SAVE, ApplyBrightness);
static MenuFloat s_drawDistance(FIELD(float, s_menu.m_PrefsLOD), "r_draw_distance", LOD_DEFAULT, LOD_MIN, LOD_MAX, "How far things are drawn", CVAR_SAVE, ApplyDrawDistance);
static MenuList s_fxQuality([] { return (int32)g_fx.GetFxQuality(); }, [](int32 value) { g_fx.SetFxQuality((FxQuality_e)value); }, "r_fx_quality", (int32)FX_QUALITY_HIGH,
                            aFxQualities, "The effects' and the shadows' quality", CVAR_SAVE);
static MenuBool s_mipmaps(FIELD(bool, s_menu.m_PrefsMipMap), "r_mipmaps", true, "Smaller textures for what's far", CVAR_SAVE, ApplyMipmaps);
static MenuList s_antialiasingMode(FIELD(int32, s_menu.m_PrefsAntiAliasingMode), "r_antialiasing_mode", (int32)ANTIALIASING_MSAA, aAntialiasingModes, "What smooths the edges",
                                   CVAR_SAVE, ApplyAntialiasing);
static MenuInt s_antialiasingLevel(FIELD(int32, s_menu.m_PrefsAntiAliasingLevel), "r_antialiasing_level", 0, 0, ANTIALIASING_MAX_LEVEL, "How much the edges are smoothed, 0 is off",
                                   CVAR_SAVE, ApplyAntialiasing);

// 0 is the menu's limiter off. The menu switches it back on to the last limit
static int32 GetFpsMax()
{
    return s_menu.m_PrefsFrameLimiter == FRAME_LIMITER_OFF ? 0 : RsGlobal.maxFPS;
}

static void SetFpsMax(int32 value)
{
    if (value > 0 && value < MIN_FPS_LIMIT)
        value = MIN_FPS_LIMIT;
    s_menu.m_PrefsFrameLimiter = value > 0 ? FRAME_LIMITER_FPSLIMIT : FRAME_LIMITER_OFF;
    if (value <= 0)
        return;
    ClientSetFrameLimiter(value);
    s_bFpsLimitLoaded = true;
}

static MenuInt s_fpsMax(GetFpsMax, SetFpsMax, "cl_fps_max", 0, 0, 1000, "The most frames a second, from 20, 0 for no limit", CVAR_SAVE);

static const char* const aRadarModes[] = {"full", "blips", "off"};
// LANGUAGE's order after auto, the system's
static const char* const aLanguages[] = {"auto", "english", "french", "german", "italian", "spanish"};

static void ApplyLanguage(CConVarBase&);

static MenuList s_radar(FIELD(int32, s_menu.m_PrefsRadarMode), "cl_radar", RADAR_MODE_MAP_AND_BLIPS, aRadarModes, "The radar: with the map, its marks only or none", CVAR_SAVE);
static MenuBool s_drawHud(FIELD(bool, s_menu.m_PrefsDisplayHud), "cl_drawhud", true, "The hud", CVAR_SAVE);
static MenuBool s_subtitles(FIELD(bool, s_menu.m_PrefsShowSubtitles), "cl_subtitles", false, "Subtitles", CVAR_SAVE);
static MenuBool s_savePhotos(FIELD(bool, s_menu.m_PrefsSavePhotosToGallery), "cl_save_photos", true, "Keeps the camera's photos", CVAR_SAVE);
static MenuBool s_mapLegend(FIELD(bool, s_menu.m_PrefsShowLegend), "cl_map_legend", false, "The legend on the menu's map", CVAR_SAVE);
static CConVarList s_language("cl_language", 0, aLanguages, "The game's language, auto is the system's", CVAR_SAVE, ApplyLanguage);

static void ApplyLanguage(CConVarBase&)
{
    int32 language = s_language.Get() ? s_language.Get() - 1 : GetSystemLanguage();
    if (language == s_menu.m_PrefsLanguage)
        return;
    s_menu.m_PrefsLanguage = (int8)language;
    s_menu.ReloadTextForMods();
}

void CMenuSettings::SetLanguage(int32 language)
{
    s_language.Set(language + 1);
}

static void ApplyControlMethod(CConVarBase&)
{
    CCamera::m_bUseMouse3rdPerson = s_menu.m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD;
}

static MenuFloat s_sensitivity([] { return CCamera::m_fMouseAccelHorzntl / MOUSE_ACCEL_DEFAULT; }, [](float value) { CCamera::m_fMouseAccelHorzntl = value * MOUSE_ACCEL_DEFAULT; },
                               "m_sensitivity", 1.0f, MIN_HORIZONTAL_ACCEL / MOUSE_ACCEL_DEFAULT, MAX_HORIZ_MOUSE_ACCEL / MOUSE_ACCEL_DEFAULT, "The mouse's speed", CVAR_SAVE);
// the game's bool is the other way round, the menu shows on when it's false
static MenuBool s_invertY([] { return !MousePointerStateHelper.m_bUpAndDownInverted; }, [](bool value) { MousePointerStateHelper.SetUpAndDownInverted(!value); }, "m_invert_y",
                          false, "The mouse looks up when moved down", CVAR_SAVE);
static MenuBool s_steering(FIELD(bool, CVehicle::m_bEnableMouseSteering), "m_steering", false, "The mouse steers cars", CVAR_SAVE);
static MenuBool s_flying(FIELD(bool, CVehicle::m_bEnableMouseFlying), "m_flying", true, "The mouse steers aircraft", CVAR_SAVE);
static MenuBool s_joyEnable(FIELD(bool, s_menu.m_ControlMethod), "joy_enable", false, "Play with a joypad, the mouse doesn't look around then", CVAR_SAVE, ApplyControlMethod);
static MenuBool s_joyLeftInvertX(FIELD(bool, s_menu.m_PrefsJoyLeftXInvert), "joy_left_invert_x", false, "The left stick's left is right", CVAR_SAVE);
static MenuBool s_joyLeftInvertY(FIELD(bool, s_menu.m_PrefsJoyLeftYInvert), "joy_left_invert_y", false, "The left stick's up is down", CVAR_SAVE);
static MenuBool s_joyLeftSwap(FIELD(bool, s_menu.m_PrefsJoyLeftAxisInvert), "joy_left_swap", false, "The left stick's axes are swapped", CVAR_SAVE);
static MenuBool s_joyRightInvertX(FIELD(bool, s_menu.m_PrefsJoyRightXInvert), "joy_right_invert_x", false, "The right stick's left is right", CVAR_SAVE);
static MenuBool s_joyRightInvertY(FIELD(bool, s_menu.m_PrefsJoyRightYInvert), "joy_right_invert_y", false, "The right stick's up is down", CVAR_SAVE);
static MenuBool s_joyRightSwap(FIELD(bool, s_menu.m_PrefsJoyRightAxisInvert), "joy_right_swap", false, "The right stick's axes are swapped", CVAR_SAVE);

bool CMenuSettings::HasLoaded()
{
    return s_bLoaded;
}

bool CMenuSettings::HasFpsLimit()
{
    return s_bFpsLimitLoaded;
}

void CMenuSettings::Apply()
{
    ApplyVolumes(s_volume);
    ApplyBass(s_bass);
    ApplyRetune(s_retune);
    ApplyStation(s_station);
    ApplyDrawDistance(s_drawDistance);
    GammaTable.setGamma(s_menu.m_PrefsBrightness / BRIGHTNESS_GAMMA_SCALE, true);
    s_menu.m_PrefsAntiAliasingDisp = s_menu.GetAntialiasingChoice();
    s_menu.m_bApplyVideoSettings = true;
    ApplyControlMethod(s_joyEnable);
    ApplyLanguage(s_language);
}
