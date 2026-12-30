#include "Frontend.h"
#include "Menus.h"
const int32 SETTINGS_FILE_VERSION = 6;

#include "../App/App.h"
#include "../App/Input/Binds.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Audio/Radio/RadioStations.h"
#include "../Core/Console.h"
#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../GUI/WinTypes.h"
#include "../ModLoader/ModLoaderMenu.h"
#include "../Peds/Input/ControllerConfig.h"
#include "../Peds/Input/Pad.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Font.h"
#include "../Renderer/Gamma.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite2d.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/PostEffects.h"
#include "../World/Scene/Renderer.h"
#include "HudColour.h"
#include "MenuSettings.h"
#include "Text.h"

#include <algorithm>
#include <iterator>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct ControlsRow
{
    const char* pLabel;
    int32 action;
};

static const ControlsRow s_aFootRows[] = {
    {"FEC_FIR", PED_FIREWEAPON},
    {"FEC_NWE", PED_CYCLE_WEAPON_RIGHT},
    {"FEC_PWE", PED_CYCLE_WEAPON_LEFT},
    {"FEC_GPF", GROUP_CONTROL_FWD},
    {"FEC_GPB", GROUP_CONTROL_BWD},
    {"FEC_CON", CONVERSATION_NO},
    {"FEC_COY", CONVERSATION_YES},
    {"FEC_FOR", GO_FORWARD},
    {"FEC_BAC", GO_BACK},
    {"FEC_LEF", GO_LEFT},
    {"FEC_RIG", GO_RIGHT},
    {"FEC_ZIN", PED_SNIPER_ZOOM_IN},
    {"FEC_ZOT", PED_SNIPER_ZOOM_OUT},
    {"FEC_EEX", VEHICLE_ENTER_EXIT},
    {"FEC_CMR", CAMERA_CHANGE_VIEW_ALL_SITUATIONS},
    {"FEC_JMP", PED_JUMPING},
    {"FEC_SPN", PED_SPRINT},
    {"FEC_TAR", PED_LOCK_TARGET},
    {"FEC_CRO", PED_DUCK},
    {"FEC_ANS", PED_ANSWER_PHONE},
    {"FEC_PDW", PED_WALK},
    {"FEC_LBA", PED_LOOKBEHIND},
    {"FEC_LOL", PED_1RST_PERSON_LOOK_LEFT},
    {"FEC_LOR", PED_1RST_PERSON_LOOK_RIGHT},
    {"FEC_LDU", PED_1RST_PERSON_LOOK_UP},
    {"FEC_LUD", PED_1RST_PERSON_LOOK_DOWN},
    {"FEC_CEN", PED_CENTER_CAMERA_BEHIND_PLAYER},
    {"FEC_FIA", PED_FIREWEAPON_ALT},
};

static const ControlsRow s_aCarRows[] = {
    {"FEC_FIR", VEHICLE_FIREWEAPON},       {"FEC_FIA", VEHICLE_FIREWEAPON_ALT}, {"FEC_ACC", VEHICLE_ACCELERATE},       {"FEC_BRA", VEHICLE_BRAKE},
    {"FEC_LEF", VEHICLE_STEER_LEFT},       {"FEC_RIG", VEHICLE_STEER_RIGHT},    {"FEC_PLU", VEHICLE_STEER_UP},         {"FEC_PLD", VEHICLE_STEER_DOWN},
    {"FEC_EEX", VEHICLE_ENTER_EXIT},       {"FEC_TSK", CONVERSATION_YES},       {"FEC_RSC", VEHICLE_RADIO_STATION_UP}, {"FEC_RSP", VEHICLE_RADIO_STATION_DOWN},
    {"FEC_RTS", VEHICLE_RADIO_TRACK_SKIP}, {"FEC_HRN", VEHICLE_HORN},           {"FEC_SUB", TOGGLE_SUBMISSIONS},       {"FEC_CMR", CAMERA_CHANGE_VIEW_ALL_SITUATIONS},
    {"FEC_HND", VEHICLE_HANDBRAKE},        {"FEC_LBA", VEHICLE_LOOKBEHIND},     {"FEC_VML", VEHICLE_MOUSELOOK},        {"FEC_LOL", VEHICLE_LOOKLEFT},
    {"FEC_LOR", VEHICLE_LOOKRIGHT},        {"FEC_TFL", VEHICLE_TURRETLEFT},     {"FEC_TFR", VEHICLE_TURRETRIGHT},      {"FEC_TFU", VEHICLE_TURRETDOWN},
    {"FEC_TFD", VEHICLE_TURRETUP},
};

struct ControlsList
{
    const ControlsRow* pRows;
    int32 numRows;
    int32 lineSize;
};

// the last rows on foot are the camera's, which the mouse turns with its controls
static ControlsList GetControlsList(int32 redefining, int32 controlMethod)
{
    if (redefining == REDEFINE_CAR)
        return {s_aCarRows, NUM_REDEFINE_CAR_ACTIONS, REDEFINE_LINE_SIZE_CAR};
    if (controlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
        return {s_aFootRows, NUM_REDEFINE_FOOT_ACTIONS_MOUSE, REDEFINE_LINE_SIZE_FOOT};
    return {s_aFootRows, NUM_REDEFINE_FOOT_ACTIONS, REDEFINE_LINE_SIZE_FOOT_JOYPAD};
}

bool CMenuManager::CheckHover(int32 bleft, int32 bright, int32 btop, int32 bbottom)
{
    if (MousePosX > bleft && MousePosX < bright && MousePosY > btop && MousePosY < bbottom)
        return true;

    return false;
}

void CMenuManager::CentreMousePointer()
{
    rw::V2d CenterOfScreen;

    CenterOfScreen.x = RsGlobal.screenWidth * 0.5f;
    CenterOfScreen.y = RsGlobal.screenHeight * 0.5f;

    if (CenterOfScreen.x != 0.0f && CenterOfScreen.y != 0.0f)
    {
        WarpMouse((float)(RsGlobal.screenWidth / 2), (float)(RsGlobal.screenHeight / 2));

        POINT HalfScreen;
        HalfScreen.x = RsGlobal.screenWidth / 2;
        HalfScreen.y = RsGlobal.screenHeight / 2;
        PSGLOBAL(lastMousePos).x = HalfScreen.x;
        PSGLOBAL(lastMousePos).y = HalfScreen.y;
    }
}

// gta_sa.set, the original's settings, is these fields written raw one after another: their sizes are the file format
VALIDATE_SIZE(SETTINGS_FILE_VERSION, 4);
VALIDATE_SIZE(CCamera::m_fMouseAccelHorzntl, 4);
VALIDATE_SIZE(MousePointerStateHelper.m_bUpAndDownInverted, 1);
VALIDATE_SIZE(CVehicle::m_bEnableMouseSteering, 1);
VALIDATE_SIZE(CVehicle::m_bEnableMouseFlying, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsSfxVolume, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsMusicVolume, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsRadioStation, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsAutoRetune, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsUseBass, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsBrightness, 4);
VALIDATE_SIZE(CMenuManager::m_PrefsMipMap, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsAutoMediaScan, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsAntiAliasingLevel, 4);
VALIDATE_SIZE(CMenuManager::m_PrefsLOD, 4);
VALIDATE_SIZE(CMenuManager::m_PrefsShowSubtitles, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsUseWideScreen, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsFrameLimiter, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsResolution, 4);
VALIDATE_SIZE(CMenuManager::m_ControlMethod, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsLanguage, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsDisplayHud, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsRadarMode, 4);
VALIDATE_SIZE(CMenuManager::m_PrefsPlayMode, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsSavePhotosToGallery, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyLeftXInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyLeftYInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyRightXInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyRightYInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyLeftAxisInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsJoyRightAxisInvert, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsShowLegend, 1);
VALIDATE_SIZE(CMenuManager::m_PrefsLastUserTrackID, 4);

void CMenuManager::SaveSettings()
{
    CConsole::SaveConfig();
}

void CMenuManager::LoadSettings()
{
    // the original's gta_sa.set isn't read, what console.cfg doesn't have is at its default
    // if (!CMenuSettings::HasLoaded())
    //     ImportSettings();
    CMenuSettings::Apply();
}

bool IsAntialiasingChoiceSupported(int32 choice)
{
    if (choice == 0)
        return true;
    const int32 mode = (choice - 1) / ANTIALIASING_MAX_LEVEL;
    if (mode == ANTIALIASING_CMAA2)
        return rw::vk::cmaaSupported() != 0;
    if (mode == ANTIALIASING_TAA)
        return rw::vk::taaSupported() != 0;
    return (int32)rw::Engine::getMaxMultiSamplingLevels() >= 1 << choice;
}

int32 CMenuManager::GetMultiSamplingLevels() const
{
    return m_PrefsAntiAliasingMode == ANTIALIASING_MSAA ? 1 << m_PrefsAntiAliasingLevel : 1;
}

int32 CMenuManager::GetAntialiasingChoice() const
{
    return m_PrefsAntiAliasingLevel ? m_PrefsAntiAliasingMode * ANTIALIASING_MAX_LEVEL + m_PrefsAntiAliasingLevel : 0;
}

void CMenuManager::SetAntialiasingChoice(int32 choice)
{
    m_PrefsAntiAliasingDisp = choice;
    m_PrefsAntiAliasingLevel = choice ? (choice - 1) % ANTIALIASING_MAX_LEVEL + 1 : 0;
    // off leaves the mode as it was
    if (choice)
        m_PrefsAntiAliasingMode = (choice - 1) / ANTIALIASING_MAX_LEVEL;
}

void CMenuManager::ImportSettings()
{
    char FileHeader[50];
    int32 Version;
    int32 FxQuality;
    uint8 Check1;
    uint8 Check2;
    uint8 Check3;

    FILE* fid = CFileMgr::OpenFile(CFileMgr::GetUserPath("gta_sa.set").c_str(), "rb", true);

    if (fid)
    {
        int8 language;
        bool bLoaded = false;

        MousePointerStateHelper.m_bUpAndDownInverted = true;
        Version = 0;

        CFileMgr::Read(fid, FileHeader, 29);

        if (strncmp(FileHeader, "THIS FILE IS NOT VALID YET", sizeof("THIS FILE IS NOT VALID YET") - 1) != 0)
        {
            CFileMgr::Seek(fid, 0, 0);
            CFileMgr::Read(fid, (char*)&Version, sizeof(Version));

            if (Version >= SETTINGS_FILE_VERSION && ControlsManager.LoadSettings(fid))
            {
                CFileMgr::Read(fid, (char*)&CCamera::m_fMouseAccelHorzntl, sizeof(CCamera::m_fMouseAccelHorzntl));
                CFileMgr::Read(fid, (char*)&MousePointerStateHelper.m_bUpAndDownInverted, sizeof(MousePointerStateHelper.m_bUpAndDownInverted));
                CFileMgr::Read(fid, (char*)&CVehicle::m_bEnableMouseSteering, sizeof(CVehicle::m_bEnableMouseSteering));
                CFileMgr::Read(fid, (char*)&CVehicle::m_bEnableMouseFlying, sizeof(CVehicle::m_bEnableMouseFlying));
                CFileMgr::Read(fid, (char*)&m_PrefsSfxVolume, sizeof(m_PrefsSfxVolume));
                CFileMgr::Read(fid, (char*)&m_PrefsMusicVolume, sizeof(m_PrefsMusicVolume));
                CFileMgr::Read(fid, (char*)&m_PrefsRadioStation, sizeof(m_PrefsRadioStation));
                CFileMgr::Read(fid, (char*)&m_PrefsAutoRetune, sizeof(m_PrefsAutoRetune));
                CFileMgr::Read(fid, (char*)&m_PrefsUseBass, sizeof(m_PrefsUseBass));
                CFileMgr::Read(fid, (char*)&m_PrefsBrightness, sizeof(m_PrefsBrightness));
                CFileMgr::Read(fid, (char*)&m_PrefsMipMap, sizeof(m_PrefsMipMap));
                CFileMgr::Read(fid, (char*)&m_PrefsAutoMediaScan, sizeof(m_PrefsAutoMediaScan));
                CFileMgr::Read(fid, (char*)&m_PrefsAntiAliasingDisp, sizeof(m_PrefsAntiAliasingDisp));
                CFileMgr::Read(fid, (char*)&FxQuality, sizeof(FxQuality));
                CFileMgr::Read(fid, (char*)&Check1, sizeof(Check1));
                CFileMgr::Read(fid, (char*)&m_PrefsLOD, sizeof(m_PrefsLOD));
                CFileMgr::Read(fid, (char*)&m_PrefsShowSubtitles, sizeof(m_PrefsShowSubtitles));
                CFileMgr::Read(fid, (char*)&m_PrefsUseWideScreen, sizeof(m_PrefsUseWideScreen));
                m_PrefsUseWideScreen = CDraw::ValidateAspectRatioSetting(m_PrefsUseWideScreen);
                CFileMgr::Read(fid, (char*)&m_PrefsFrameLimiter, sizeof(m_PrefsFrameLimiter));
                if (m_PrefsFrameLimiter >= NUM_FRAME_LIMITERS)
                    m_PrefsFrameLimiter = FRAME_LIMITER_FPSLIMIT;
                CFileMgr::Read(fid, (char*)&m_PrefsResolutionDisp, sizeof(m_PrefsResolutionDisp));
                CFileMgr::Read(fid, (char*)&m_ControlMethod, sizeof(m_ControlMethod));
                CFileMgr::Read(fid, (char*)&language, sizeof(language));
                CFileMgr::Read(fid, (char*)&m_PrefsDisplayHud, sizeof(m_PrefsDisplayHud));
                CFileMgr::Read(fid, (char*)&m_PrefsRadarMode, sizeof(m_PrefsRadarMode));
                CFileMgr::Read(fid, (char*)&m_PrefsPlayMode, sizeof(m_PrefsPlayMode));
                CFileMgr::Read(fid, (char*)&m_PrefsSavePhotosToGallery, sizeof(m_PrefsSavePhotosToGallery));
                CFileMgr::Read(fid, (char*)&Check2, sizeof(Check2));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyLeftXInvert, sizeof(m_PrefsJoyLeftXInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyLeftYInvert, sizeof(m_PrefsJoyLeftYInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyRightXInvert, sizeof(m_PrefsJoyRightXInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyRightYInvert, sizeof(m_PrefsJoyRightYInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyLeftAxisInvert, sizeof(m_PrefsJoyLeftAxisInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsJoyRightAxisInvert, sizeof(m_PrefsJoyRightAxisInvert));
                CFileMgr::Read(fid, (char*)&m_PrefsShowLegend, sizeof(m_PrefsShowLegend));
                CFileMgr::Read(fid, (char*)&m_PrefsLastUserTrackID, sizeof(m_PrefsLastUserTrackID));
                CFileMgr::Read(fid, (char*)&m_PrefsSubSystem, sizeof(m_PrefsSubSystem));
                CFileMgr::Read(fid, (char*)&Check3, sizeof(Check3));

                if (Check1 == SETTINGS_CHECK1 && Check2 == SETTINGS_CHECK2 && Check3 == SETTINGS_CHECK3)
                {
                    g_fx.SetFxQuality((FxQuality_e)std::clamp<int32>(FxQuality, FX_QUALITY_LOW, FX_QUALITY_VERY_HIGH));
                    SetAntialiasingChoice(m_PrefsAntiAliasingDisp >= 4 ? 2 : m_PrefsAntiAliasingDisp >= 2 ? 1 : 0);
                    m_PrefsRadioStation = std::clamp<int8>(m_PrefsRadioStation, RS_POLICE_BAND, RS_OFF);
                    m_PrefsPlayMode = std::clamp<int8>(m_PrefsPlayMode, AE_PLAY_MODE_RADIO, AE_PLAY_MODE_SEQUENTIAL);
                    m_PrefsRadarMode = std::clamp<int32>(m_PrefsRadarMode, RADAR_MODE_MAP_AND_BLIPS, RADAR_MODE_OFF);
                    // the system's stays auto
                    if (language != m_PrefsLanguage && language >= LANGUAGE_ENGLISH && language <= LANGUAGE_SPANISH)
                        CMenuSettings::SetLanguage(language);

                    bLoaded = true;
                }
            }
        }

        if (!bLoaded)
        {
            SetDefaultPreferences(SCR_AUDIO);
            SetDefaultPreferences(SCR_DISPLAY);
            SetDefaultPreferences(SCR_DISPLAY_ADVANCED);
            SetDefaultPreferences(SCR_CONTROLLER_CONFIG_PC);
            m_PrefsSubSystem = 0;
            m_PrefsRadioStation = 1;
        }

        CFileMgr::CloseFile(fid);
    }
}

void CMenuManager::SetHelperText(int helper_type)
{
    CurrentHelperMessage = helper_type;
    DefaultsFadeCounter = HELPER_FADE_START;
}

void CMenuManager::ResetHelperText()
{
    CurrentHelperMessage = HELPER_NONE;
    DefaultsFadeCounter = HELPER_FADE_START;
}

bool CMenuManager::ProcessPCMenuOptions(int8 LeftRight, bool EnterMenuOption)
{
    bool action_done = true;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
        case MENUOPT_ONOFF_MS_Y_INVERSION:
            MousePointerStateHelper.SetUpAndDownInverted(!MousePointerStateHelper.m_bUpAndDownInverted);
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
            m_PrefsJoyLeftXInvert = !m_PrefsJoyLeftXInvert;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
            m_PrefsJoyLeftYInvert = !m_PrefsJoyLeftYInvert;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
            m_PrefsJoyRightXInvert = !m_PrefsJoyRightXInvert;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
            m_PrefsJoyRightYInvert = !m_PrefsJoyRightYInvert;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
            m_PrefsJoyLeftAxisInvert = !m_PrefsJoyLeftAxisInvert;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
            m_PrefsJoyRightAxisInvert = !m_PrefsJoyRightAxisInvert;
            SaveSettings();
            break;
        case MENUOPT_MOUSE_STEERING:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            {
                CVehicle::m_bEnableMouseSteering = !CVehicle::m_bEnableMouseSteering;
                SaveSettings();
            }
            break;
        case MENUOPT_MOUSE_FLYING:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            {
                CVehicle::m_bEnableMouseFlying = !CVehicle::m_bEnableMouseFlying;
                SaveSettings();
            }
            break;
        case MENUOPT_ONOFF_FRAME:
            // off, sa-mp's /fpslimit
            m_PrefsFrameLimiter = (m_PrefsFrameLimiter + 1) % NUM_FRAME_LIMITERS;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_MIPMAP:
            m_PrefsMipMap = !m_PrefsMipMap;
            rw::Texture::setMipmapping(m_PrefsMipMap);
            SaveSettings();
            break;
        case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
            m_PrefsAutoMediaScan = !m_PrefsAutoMediaScan;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_GALLERY:
            m_PrefsSavePhotosToGallery = !m_PrefsSavePhotosToGallery;
            SaveSettings();
            break;
        case MENUOPT_CONTROLMETHOD:
            if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
            {
                m_ControlMethod = CONTROL_METHOD_MOUSE_KEYBOARD;
                CCamera::m_bUseMouse3rdPerson = true;
            }
            else
            {
                m_ControlMethod = CONTROL_METHOD_JOYPAD;
                CCamera::m_bUseMouse3rdPerson = false;
            }
            SaveSettings();
            break;
        case MENUOPT_RESOLUTION:
            if (IsWindowedMode())
                break;
            if (!EnterMenuOption)
            {
                char** VideoModes = GetVideoModeStringArray_();
                int32 modeCount = j__RwEngineGetNumVideoModes();

                if (modeCount > 0)
                {
                    int32 candidate = m_PrefsResolutionDisp;
                    for (int32 checked = 0; checked < modeCount; checked++)
                    {
                        candidate = (candidate + (LeftRight > 0 ? 1 : modeCount - 1)) % modeCount;
                        if (VideoModes[candidate])
                        {
                            m_PrefsResolutionDisp = candidate;
                            break;
                        }
                    }
                }
            }
            else if (m_PrefsResolutionDisp != m_PrefsResolution)
            {
                m_PrefsResolution = m_PrefsResolutionDisp;
                SetWantedVideoMode(m_PrefsResolution);
                CSettings__SetCurrentVideoMode(m_PrefsResolution);
                CentreMousePointer();
                DisplayTheMouse = true;
                CurrentOption = 5;
                SaveSettings();
                CPostEffects::DoScreenModeDependentInitializations();
            }
            break;
        case MENUOPT_ANTIALIASING:
            if (!EnterMenuOption)
            {
                do
                    m_PrefsAntiAliasingDisp = (m_PrefsAntiAliasingDisp + (LeftRight > 0 ? 1 : NUM_ANTIALIASING_CHOICES - 1)) % NUM_ANTIALIASING_CHOICES;
                while (!IsAntialiasingChoiceSupported(m_PrefsAntiAliasingDisp));
            }
            else if (m_PrefsAntiAliasingDisp != GetAntialiasingChoice())
            {
                SetAntialiasingChoice(m_PrefsAntiAliasingDisp);
                RequestVideoModeReset();
                SaveSettings();
            }
            break;
        case MENUOPT_FX_QUALITY:
            if (g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH)
                g_fx.SetFxQuality(FX_QUALITY_LOW);
            else if (g_fx.GetFxQuality() == FX_QUALITY_HIGH)
                g_fx.SetFxQuality(FX_QUALITY_VERY_HIGH);
            else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
                g_fx.SetFxQuality(FX_QUALITY_HIGH);
            else if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
                g_fx.SetFxQuality(FX_QUALITY_MEDIUM);
            SaveSettings();
            break;
        case MENUOPT_PLAY_MODE:
            m_PrefsPlayMode += LeftRight;
            if (m_PrefsPlayMode < 0)
                m_PrefsPlayMode = AE_PLAY_MODE_SEQUENTIAL;
            if (m_PrefsPlayMode > AE_PLAY_MODE_SEQUENTIAL)
                m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
            SaveSettings();
            break;
        case MENUOPT_RESUME:
            m_bWantsToCloseMenu = true;
            break;
        case MENUOPT_DEFAULT:
            SetDefaultPreferences(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);

            switch (aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu)
            {
                case SCR_DISPLAY_ADVANCED:
                    rw::Texture::setMipmapping(m_PrefsMipMap);
                    RequestVideoModeReset();
                    break;
                case SCR_CONTROLLER_CONFIG_PC:
                    ControlsManager.ReinitControls();
                    break;
            }

            SaveSettings();
            SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);
            SetHelperText(HELPER_DEFAULTS);
            break;
        case MENUOPT_JUMP_MOUSEJOYPAD:
            if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
                SwitchToNewScreen(SCR_CONTROLLER_JOYPADSETTINGS);
            else
                SwitchToNewScreen(SCR_CONTROLLER_MOUSESETTINGS);
            break;
        case MENUOPT_JUMP_CONTROLS_FOOT:
            RedefiningControls = REDEFINE_FOOT;
            SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
            ListSelection = 0;
            break;
        case MENUOPT_JUMP_CONTROLS_CAR:
            RedefiningControls = REDEFINE_CAR;
            SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
            ListSelection = 0;
            break;
        case MENUOPT_CONTROL_CONFIGURATOR:
            OptionToChange = CurrentOption;
            CanBeDefined = true;
            m_EditingControlOptions = true;
            m_bJustEnteredOption = true;
            pControlEdit = &m_KeyPressedCode;
            break;
        case MENUOPT_QUITGAME:
            SwitchToNewScreen(SCR_QUITTING_TO_OS);
            break;
        case MENUOPT_NOSELECTED:
            SwitchToNewScreen(SCREEN_GO_BACK);
            break;
        case MENUOPT_SCAN:
            DisplayWarningScreenForUserTrackScanning = true;
            break;
        case MENUOPT_RADAR_MODE:
            m_PrefsRadarMode++;
            if (m_PrefsRadarMode > RADAR_MODE_OFF)
                m_PrefsRadarMode = RADAR_MODE_MAP_AND_BLIPS;
            SaveSettings();
            break;
        case MENUOPT_LANGUAGE_FRENCH:
            CMenuSettings::SetLanguage(LANGUAGE_FRENCH);
            break;
        case MENUOPT_LANGUAGE_GERMAN:
            CMenuSettings::SetLanguage(LANGUAGE_GERMAN);
            break;
        case MENUOPT_LANGUAGE_ITALIAN:
            CMenuSettings::SetLanguage(LANGUAGE_ITALIAN);
            break;
        case MENUOPT_LANGUAGE_SPANISH:
            CMenuSettings::SetLanguage(LANGUAGE_SPANISH);
            break;
        case MENUOPT_LANGUAGE_ENGLISH:
            CMenuSettings::SetLanguage(LANGUAGE_ENGLISH);
            break;
        case MENUOPT_ML_MODS:
            if (CModLoaderMenu::OpenModsPage())
                SwitchToNewScreen(SCR_ML_MODS);
            break;
        case MENUOPT_ML_MOD:
            if (CModLoaderMenu::OpenModPage(CurrentOption))
                SwitchToNewScreen(SCR_ML_MOD);
            break;
        case MENUOPT_ML_ENABLE_LOG:
        case MENUOPT_ML_LOG_FLUSH:
        case MENUOPT_ML_LOG_SIZE:
        case MENUOPT_ML_REFRESH:
        case MENUOPT_ML_AUTO_REFRESH:
        case MENUOPT_ML_PREV:
        case MENUOPT_ML_NEXT:
        case MENUOPT_ML_MOD_ENABLED:
        case MENUOPT_ML_MOD_PRIORITY:
            CModLoaderMenu::ProcessOption(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction, LeftRight);
            break;
        default:
            action_done = false;
            break;
    }

    return action_done;
}

void CMenuManager::DrawQuitGameScreen()
{
    DisplayTheMouse = false;

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));

    SaveSettings();

    RsEventHandler(rsQUITAPP, NULL);
}

// escape leaves the action as it was, a key the binds can't have waits for another
void CMenuManager::CheckCodesForControls(int32 key)
{
    static const int32 aRestricted[] = {0, rsF1, rsF2, rsF3, rsF9, rsF11, rsLEFT_WINDOW_KEY, rsRIGHT_WINDOW_KEY, rsNUMPAD_FIVE, rsRALT};
    const bool bRestricted = CBinds::IsConsoleKey(key) || std::find(std::begin(aRestricted), std::end(aRestricted), key) != std::end(aRestricted);

    AudioEngine.ReportFrontendAudioEvent(bRestricted || key == rsESC ? AUDIO_EVENT_FRONTEND_ERROR : AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
    if (bRestricted)
        return;

    if (key != rsESC)
    {
        if (m_DeleteAllNextDefine)
            ControlsManager.ClearSettings(OptionToChange);
        ControlsManager.AddSetting(OptionToChange, key);
        SaveSettings();
    }
    m_DeleteAllNextDefine = false;
    pControlEdit = NULL;
    m_EditingControlOptions = false;
    m_KeyPressedCode = -1;
    m_bJustEnteredOption = false;
}

void CMenuManager::DisplayHelperText(const char* passedHelper)
{
    char* pHelperString;
    static uint32 LastFlash = 0;
    int fade_value = 255;

    if (CurrentScreen != SCR_MAP)
        CFont::SetScale(ScreenSizeX(0.4f), ScreenSizeY(0.6f));
    else
        CFont::SetScale(ScreenSizeX(0.4f), ScreenSizeY(0.5f));

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetEdge(0);

    if (passedHelper)
    {
        pHelperString = TheText.Get(passedHelper);
        CFont::SetColor(CRGBA(255, 255, 255, 255));
        CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
    }
    else
    {
        // helper messages 0 and 1 stay; the others fade out from DefaultsFadeCounter (HELPER_FADE_START, set with the message), HELPER_FADE_STEP
        // every HELPER_FADE_TIME ms, and reset to 0 when it runs out
        if (CurrentHelperMessage != HELPER_NONE && CurrentHelperMessage != HELPER_APPLY)
        {
            if (GETTIMEINMILLISECONDS() - LastFlash > HELPER_FADE_TIME)
            {
                LastFlash = GETTIMEINMILLISECONDS();
                DefaultsFadeCounter -= HELPER_FADE_STEP;
            }

            if (DefaultsFadeCounter < 1)
                ResetHelperText();

            fade_value = DefaultsFadeCounter;

            if (fade_value > 255)
                fade_value = 255;
        }

        CFont::SetColor(CRGBA(255, 255, 255, fade_value));

        switch (CurrentHelperMessage)
        {
            case HELPER_SCAN_SUCCESS:
                pHelperString = TheText.Get("FEA_SCS");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case HELPER_SCAN_FAILED:
                pHelperString = TheText.Get("FEA_SCF");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case HELPER_DEFAULTS:
                pHelperString = TheText.Get("FET_HRD");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case HELPER_ORIGINAL:
                pHelperString = TheText.Get("FET_RSO");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case HELPER_SAVED_STATS:
                pHelperString = TheText.Get("FET_STS");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case HELPER_APPLY:
                pHelperString = TheText.Get("FET_APP");
                CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                break;
            default:
                switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
                {
                    case MENUOPT_SCAN:
                        pHelperString = TheText.Get("FEH_SNC");
                        CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                        break;
                    case MENUOPT_JUMP:
                    case MENUOPT_JUMP_MOUSEJOYPAD:
                    case MENUOPT_JUMP_CONTROLS_FOOT:
                    case MENUOPT_JUMP_CONTROLS_CAR:
                        pHelperString = TheText.Get("FEH_JMP");
                        CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                        break;
                    case MENUOPT_BACK:
                        pHelperString = TheText.Get("FEH_BPO");
                        CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                        break;
                    case MENUOPT_RESOLUTION:
                        pHelperString = TheText.Get("FET_MIG");
                        CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                        break;
                    default:
                        pHelperString = TheText.Get("FET_MIG");

                        if (CurrentScreen == SCR_MAP)
                            CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 2.0f), pHelperString);
                        else
                            CFont::PrintStringFromBottom(ScreenCentreX(HELPER_TEXT_X), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - HELPER_TEXT_BOTTOM), pHelperString);
                        break;
                }
                break;
        }
    }
}

bool CMenuManager::CheckRedefineControlInput()
{
    if (m_EditingControlOptions)
    {
        if (m_bJustEnteredOption)
            m_bJustEnteredOption = false;
        else
        {
            pControlEdit = CPad::EditCodesForControls(pControlEdit, 1);
            MouseButtonJustClicked = NO_BUTTON;
            JoyButtonJustClicked = NO_JOYBUTTONS;

            if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
                MouseButtonJustClicked = LEFT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetRightMouseButtonJustDown())
                MouseButtonJustClicked = RIGHT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMiddleMouseButtonJustDown())
                MouseButtonJustClicked = MIDDLE_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_UP;
            else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_DOWN;
            else if (CPad::GetPad(0)->GetFirstXButtonMouseButtonJustDown())
                MouseButtonJustClicked = FIRST_MS_X_BUTTON;
            else if (CPad::GetPad(0)->GetSecondXButtonMouseButtonJustDown())
                MouseButtonJustClicked = SECOND_MS_X_BUTTON;

            JoyButtonJustClicked = ControlsManager.GetJoyButtonJustDown();

            int32 key = BIND_KEY_NONE;
            if (*pControlEdit != rsNULL)
                key = *pControlEdit;
            else if (MouseButtonJustClicked)
                key = BIND_KEY_MOUSE + MouseButtonJustClicked;
            else if (JoyButtonJustClicked)
                key = BIND_KEY_JOY + JoyButtonJustClicked;

            if (CanBeDefined)
            {
                if (m_DeleteAllBoundControls)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

                    CanBeDefined = false;
                    m_DeleteAllNextDefine = true;
                    m_DeleteAllBoundControls = false;
                }
                else
                {
                    if (*pControlEdit != rsNULL || key != BIND_KEY_NONE)
                        CheckCodesForControls(key);

                    JustExitedRedefine = true;
                }
            }
            else
            {
                pControlEdit = NULL;
                m_EditingControlOptions = false;
                m_KeyPressedCode = -1;
                m_bJustEnteredOption = false;
            }
        }
    }

    if (m_pEditTarget || pControlEdit)
        return true;
    return false;
}

void CMenuManager::DrawControllerBound(uint16 StartingYPos)
{
    const ControlsList list = GetControlsList(RedefiningControls, m_ControlMethod);

    for (int32 row = 0; row < list.numRows; row++)
    {
        const int32 action = list.pRows[row].action;
        const bool bSelected = row == ListSelection;
        const float fY = ScreenCentreY(StartingYPos + row * list.lineSize);
        float fX = ScreenCentreX(270.0f);
        int32 numKeys = 0;

        if (bSelected)
        {
            int16 TopBox = StartingYPos + row * list.lineSize + 1;
            CSprite2d::DrawRect(CRect(ScreenCentreX(260.0f), ScreenCentreY(TopBox), ScreenCentreX(DEFAULT_SCREEN_WIDTH - 20.0f), ScreenCentreY(TopBox + 10)),
                                CRGBA(172, 203, 241, 255));
        }

        CFont::SetColor(CRGBA(255, 255, 255, 255));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetScale(ScreenSizeX(0.3f), ScreenSizeY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH + 100.0f));

        // the console can give an action more keys than there's room for
        while (numKeys < MAX_REDEFINE_COLUMNS && !(m_DeleteAllNextDefine && bSelected))
        {
            char* pText = ControlsManager.GetSettingText(action, numKeys);
            if (!pText)
                break;
            CFont::PrintString(fX, fY, pText);
            fX += ScreenSizeX(REDEFINE_COLUMN_WIDTH);
            numKeys++;
        }

        if (numKeys == 0 && !(bSelected && m_EditingControlOptions))
        {
            CFont::SetColor(CRGBA(200, 50, 50, 255));
            CFont::PrintString(fX, fY, TheText.Get("FEC_UNB"));
        }

        if (!bSelected)
            continue;
        OptionToChange = action;
        CanBeDefined = m_EditingControlOptions;
        if (!m_EditingControlOptions)
        {
            DisplayHelperText("FET_CIG");
            m_DeleteAllBoundControls = false;
            continue;
        }

        static bool ColourSwitch = false;
        static uint32 LastFlash = 0;
        if (GETTIMEINMILLISECONDS() - LastFlash > REDEFINE_FLASH_TIME)
        {
            ColourSwitch = !ColourSwitch;
            LastFlash = GETTIMEINMILLISECONDS();
        }
        if (ColourSwitch)
        {
            CFont::SetColor(CRGBA(0, 0, 0, 255));
            CFont::PrintString(fX, fY, TheText.Get("FEC_QUE"));
        }
        DisplayHelperText(m_DeleteAllBoundControls ? "FET_CIG" : "FET_RIG");
    }
}

// the keyboard is read through CPad's key states, the analogue stick moves the selection too, max_list_items comes
// from a switch on RedefiningControls, and Return only counts when m_nLegendMenu is negative (no CMenuSystem menu)
void CMenuManager::RedefineScreenUserInput(bool* EnterMenuOption, bool* GoBackOneMenu)
{
    // an arrow that was just bound doesn't move the selection until it's released
    static bool bArrowWasBound;
    if (m_EditingControlOptions)
    {
        bArrowWasBound = true;
        return;
    }
    if (!CPad::GetPad(0)->NewKeyState.kUP && !CPad::GetPad(0)->NewKeyState.kDOWN)
        bArrowWasBound = false;

    const int32 max_list_items = GetControlsList(RedefiningControls, m_ControlMethod).numRows;

    if ((CPad::GetPad(0)->GetReturnJustDown() && m_nLegendMenu < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
    {
        DisplayTheMouse = false;
        *EnterMenuOption = true;
    }

    if (CPad::GetPad(0)->GetBackspaceJustDown() && CurrentScreen == SCR_CONTROLLER_REDEFINE && !JustExitedRedefine)
    {
        MouseInBounds = NO_SELECTION;
        m_EditingControlOptions = true;
        m_bJustEnteredOption = true;
        m_DeleteAllBoundControls = true;
        pControlEdit = &m_KeyPressedCode;
    }
    else
        JustExitedRedefine = false;

    static uint32 LastPressed;

    if (GETTIMEINMILLISECONDS() - LastPressed > MENU_KEY_REPEAT_TIME)
    {
        for (int8 counta = 0; counta < 5; counta++)
            key_pressed[counta] = false;

        LastPressed = GETTIMEINMILLISECONDS();
    }

    bool CursorMovement = false;

    if (CPad::GetPad(0)->NewKeyState.kUP || CPad::GetPad(0)->GetAnaloguePadUp() || CPad::GetPad(0)->DPadUpJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement && !bArrowWasBound)
    {
        if (!key_pressed[2])
        {
            key_pressed[2] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == 0)
                ListSelection = max_list_items - 1;
            else if (ListSelection > 0)
                ListSelection--;
        }
    }
    else
        key_pressed[2] = false;

    CursorMovement = false;

    if (CPad::GetPad(0)->NewKeyState.kDOWN || CPad::GetPad(0)->GetAnaloguePadDown() || CPad::GetPad(0)->DPadDownJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement && !bArrowWasBound)
    {
        if (!key_pressed[3])
        {
            key_pressed[3] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == max_list_items - 1)
                ListSelection = 0;
            else if (ListSelection < max_list_items - 1)
                ListSelection++;
        }
    }
    else
        key_pressed[3] = false;

    if (CPad::GetPad(0)->GetEscapeJustDown() || CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        DisplayTheMouse = false;
        *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == BACK_MENU_ITEM)
            *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == GAME_SELECTION)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            MouseInBounds = GAME_CLICK_SELECTION;
        }
    }
}

void CMenuManager::DrawControllerSetupScreen()
{
    const ControlsList list = GetControlsList(RedefiningControls, m_ControlMethod);

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScale(ScreenSizeX(0.9f), ScreenSizeY(1.7f));
    CFont::SetEdge(0);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
    CFont::SetOrientation(FO_RIGHT);

    if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
        CFont::PrintString(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 48.0f), ScreenCentreY(11.0f), TheText.Get("FET_SCN"));
    else
        CFont::PrintString(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 48.0f), ScreenCentreY(11.0f), TheText.Get("FET_CCN"));

    CFont::SetOrientation(FO_LEFT);

    CFont::PrintString(ScreenCentreX(48.0f), ScreenCentreY(11.0f), TheText.Get(RedefiningControls == REDEFINE_CAR ? "FET_CCR" : "FET_CFT"));

    CSprite2d::DrawRect(CRect(ScreenCentreX(20.0f), ScreenCentreY(50.0f), ScreenCentreX(DEFAULT_SCREEN_WIDTH - 20.0f), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 50.0f)),
                        CRGBA(49, 101, 148, 100));

    for (int32 i = 0; i < list.numRows; i++)
    {
        if (!m_EditingControlOptions && MousePosX > ScreenCentreX(20.0f) && MousePosX < ScreenCentreX(600.0f) && MousePosY > ScreenCentreY(i * list.lineSize + REDEFINE_LIST_Y) &&
            MousePosY < ScreenCentreY(i * list.lineSize + list.lineSize + REDEFINE_LIST_Y))
        {
            CurrentMouseOption = i;

            if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
                ListSelection = i;

            if (MouseInBounds == GAME_CLICK_SELECTION)
            {
                if (i == ListSelection)
                {
                    MouseInBounds = NO_SELECTION;
                    m_EditingControlOptions = true;
                    m_bJustEnteredOption = true;
                    pControlEdit = &m_KeyPressedCode;
                }
            }
            else
                MouseInBounds = NO_SELECTION;
        }

        CFont::SetColor(CRGBA(74, 90, 107, 255));
        CFont::SetScale(ScreenSizeX(0.4f), ScreenSizeY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH + 100.0f));

        CFont::PrintString(ScreenCentreX(40.0f), ScreenCentreY(i * list.lineSize + REDEFINE_LIST_Y), TheText.Get(list.pRows[i].pLabel));
    }

    DrawControllerBound(REDEFINE_LIST_Y);

    if (!m_EditingControlOptions)
    {
        CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));

        if (MousePosX < ScreenCentreX(35.0f) + ScreenSizeX(CFont::GetStringWidth(TheText.Get("FEDS_TB"), true)) && MousePosX > ScreenCentreX(15.0f) &&
            MousePosY > ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 33.0f) && MousePosY < ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 10.0f))
            MouseInBounds = BACK_MENU_ITEM;
        else if (MousePosX > ScreenCentreX(20.0f) && MousePosX < ScreenCentreX(600.0f) && MousePosY > ScreenCentreY(48.0f) &&
                 MousePosY < ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 33.0f))
            MouseInBounds = GAME_SELECTION;
        else
            MouseInBounds = NO_SELECTION;
    }

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(74, 90, 107, 255));
    CFont::PrintString(ScreenCentreX(33.0f), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 38.0f), TheText.Get("FEDS_TB"));
}

void CMenuManager::UserInput()
{
    if (DisplayWarningScreenForUserTrackScanning)
        return;

    int8 LeftRight;
    bool GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu;

    GoDownMenu = GoUpMenu = EnterMenuOption = GoBackOneMenu = false;

    if (!DisplayTheMouse && oldMousePosX && oldMousePosY)
    {
        if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
            DisplayTheMouse = true;
    }

    static int8 oldOption = FRONTEND_NONE;
    static int8 oldMouseOption = FRONTEND_NONE;

    oldOption = CurrentOption;

    for (int8 OptionLoop = 0; OptionLoop < NUM_MENU_ENTRIES; OptionLoop++)
    {
        // an option the mouse can pick: not MENUOPT_NONE or a MENU_SUBTITLE (mod loader: nor a skipped one)
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENUOPT_NONE && aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_SUBTITLE &&
            !IsOptionSkipped(OptionLoop))
        {
            if (MousePosY > ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY) &&
                MousePosY < ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY + MENU_OPTION_HOVER_HEIGHT))
            {
                static int32 oldScreen = CurrentScreen;

                oldMouseOption = CurrentMouseOption;
                CurrentMouseOption = OptionLoop;

                if (oldMousePosX && oldMousePosY && (oldMousePosX != MousePosX || oldMousePosY != MousePosY))
                {
                    CurrentOption = OptionLoop;
                    DisplayTheMouse = true;
                }

                switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
                {
                    case MENUOPT_SLIDER_BRIGHTNESS:
                    case MENUOPT_SLIDER_MUSICVOLUME:
                    case MENUOPT_SLIDER_SFXVOLUME:
                    case MENUOPT_SLIDER_LOD:
                    case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                        break;
                    default:
                        MouseInBounds = STANDARD_MENU_ITEM;
                        break;
                }
                break;
            }
            else
            {
                if (DisplayTheMouse)
                {
                    CurrentMouseOption = oldOption;
                    CurrentOption = oldOption;
                }
            }
        }
    }

    if (DisplayTheMouse && oldOption != CurrentOption)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENU_SUBTITLE)
        {
            CurrentOption++;
            CurrentMouseOption++;
        }

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
    }

    oldMousePosX = MousePosX;
    oldMousePosY = MousePosY;

    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;

    if (MousePosX < 0)
        MousePosX = 0;
    if (MousePosX > RsGlobal.screenWidth)
        MousePosX = RsGlobal.screenWidth;
    if (MousePosY < 0)
        MousePosY = 0;
    if (MousePosY > RsGlobal.screenHeight)
        MousePosY = RsGlobal.screenHeight;

    LeftRight = 0;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        RedefineScreenUserInput(&EnterMenuOption, &GoBackOneMenu);
    }
    else
    {
        if (GetNumberOfMenuOptions() > 1)
        {
            AdditionalOptionInput(&GoUpMenu, &GoDownMenu);

            if (CheckFrontEndDownInput())
            {
                DisplayTheMouse = false;
                GoDownMenu = true;
            }
            else if (CheckFrontEndUpInput())
            {
                DisplayTheMouse = false;
                GoUpMenu = true;
            }
        }

        if (CurrentOption == 0 && CurrentScreen == SCR_PAUSEMENU)
        {
            if ((CPad::GetPad(0)->GetReturnJustUp() && m_nLegendMenu < 0) || CPad::GetPad(0)->ButtonCrossJustUp())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }
        else
        {
            if ((CPad::GetPad(0)->GetReturnJustDown() && m_nLegendMenu < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustUp())
        {
            switch (MouseInBounds)
            {
                case STANDARD_MENU_ITEM:
                    if (CurrentScreen == SCR_MAP)
                    {
                        if (MousePosY > StretchY(MAP_WINDOW_BOTTOM))
                            EnterMenuOption = true;
                    }
                    else if (DisplayTheMouse)
                        EnterMenuOption = true;
                    break;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonOn())
        {
            switch (MouseInBounds)
            {
                case BRIGHTNESS_UP_MENU_ITEM:
                case LOD_UP_MENU_ITEM:
                case MUSVOL_UP_MENU_ITEM:
                case SFXVOL_UP_MENU_ITEM:
                case MS_SPD_UP_MENU_ITEM:
                    CheckSliderMovement(1);
                    break;
                case BRIGHTNESS_DN_MENU_ITEM:
                case LOD_DN_MENU_ITEM:
                case MUSVOL_DN_MENU_ITEM:
                case SFXVOL_DN_MENU_ITEM:
                case MS_SPD_DN_MENU_ITEM:
                    CheckSliderMovement(-1);
                    break;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetLeftArrowJustDown() || CPad::GetPad(0)->GetRightArrowJustDown() ||
            CPad::GetPad(0)->DPadLeftJustDown() || CPad::GetPad(0)->DPadRightJustDown() || CPad::GetPad(0)->GetAnaloguePadLeft() || CPad::GetPad(0)->GetAnaloguePadRight() ||
            CPad::GetPad(0)->GetMouseWheelForwardJustDown() || CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
                case MENUOPT_SLIDER_SFXVOLUME:
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_NOISE_TEST, 0.0f, 1.0f);
                    break;
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    break;
            }
        }

        if (CPad::GetPad(0)->ButtonTriangleJustDown() || CPad::GetPad(0)->GetEscapeJustDown())
        {
            if (CurrentScreen != SCR_PAUSEMENU && CurrentScreen != SCR_QUITTING_TO_OS)
            {
                DisplayTheMouse = false;
                GoBackOneMenu = true;
            }
        }

        if (GoDownMenu || GoUpMenu || EnterMenuOption)
            GoBackOneMenu = false;
    }

    // both arrows are read through GetPad(0)
    if (CPad::GetPad(0)->NewKeyState.kLEFT || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() < 0 || CPad::GetPad(0)->DPadLeftDown())
    {
        static uint32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > MENU_KEY_REPEAT_TIME)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_SFXVOLUME:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    LeftRight = -1;
                    break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }
    else if (CPad::GetPad(0)->NewKeyState.kRIGHT || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() > 0 || CPad::GetPad(0)->DPadRightDown())
    {
        static uint32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > MENU_KEY_REPEAT_TIME)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_SFXVOLUME:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    LeftRight = 1;
                    break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }

    if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = 1;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = -1;
    }

    if (CheckFrontEndRightInput())
    {
        DisplayTheMouse = false;
        LeftRight = 1;
    }
    else if (CheckFrontEndLeftInput())
    {
        DisplayTheMouse = false;
        LeftRight = -1;
    }

    // a click for the options that change with left and right on the settings screens
    if (LeftRight)
    {
        if (CurrentScreen == SCR_AUDIO || CurrentScreen == SCR_AUDIO_MP3 || CurrentScreen == SCR_DISPLAY || CurrentScreen == SCR_DISPLAY_ADVANCED ||
            CurrentScreen == SCR_CONTROLLER_CONFIG_PC || CurrentScreen == SCR_CONTROLLER_MOUSESETTINGS || CurrentScreen == SCR_ML_MAIN || CurrentScreen == SCR_ML_MOD)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
                case MENUOPT_BACK:
                case MENUOPT_JUMP:
                case MENUOPT_JUMP_MOUSEJOYPAD:
                case MENUOPT_JUMP_CONTROLS_FOOT:
                case MENUOPT_JUMP_CONTROLS_CAR:
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_SFXVOLUME:
                case MENUOPT_CHANNEL:
                case MENUOPT_DEFAULT:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                case MENUOPT_ML_REFRESH:            // mod loader: its buttons
                case MENUOPT_ML_MODS:
                    break;
                default:
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    break;
            }
        }
    }

    ProcessUserInput(GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu, LeftRight);
}
