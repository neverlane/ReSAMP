#include "Frontend.h"
#include "Menus.h"
// the settings file's version, the first thing CMenuManager::SaveSettings writes
const int32 SETTINGS_FILE_VERSION = 6;

#include "../App/App.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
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
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/PostEffects.h"
#include "../Renderer/World/Renderer.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "HudColour.h"
#include "Text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// the actions the redefine screens list, in order (CONT_*: rows of the controls list)
static const int ControllerActionsAvailableOnFoot[NUM_REDEFINE_FOOT_ACTIONS] = {CONT_FIRE,
                                                                                CONT_NEXT_WEP,
                                                                                CONT_PREV_WEP,
                                                                                CONT_GROUP_CONTROL_FWD,
                                                                                CONT_GROUP_CONTROL_BWD,
                                                                                CONT_CONVERSATION_NO,
                                                                                CONT_CONVERSATION_YES,
                                                                                CONT_FORWARD,
                                                                                CONT_BACKWARD,
                                                                                CONT_LEFT,
                                                                                CONT_RIGHT,
                                                                                CONT_ZOOM_IN,
                                                                                CONT_ZOOM_OUT,
                                                                                CONT_VEHICLE_ENTER_EXIT,
                                                                                CONT_CAMERA,
                                                                                CONT_JUMPING,
                                                                                CONT_SPRINT,
                                                                                CONT_TARGET,
                                                                                CONT_DUCK,
                                                                                CONT_ANSWER_PHONE,
                                                                                CONT_WALK,
                                                                                CONT_LOOKBEHIND,
                                                                                CONT_LOOKLEFT,
                                                                                CONT_LOOKRIGHT,
                                                                                CONT_1RST_PERSON_LOOK_UP,
                                                                                CONT_1RST_PERSON_LOOK_DN,
                                                                                CONT_CAM_CENTRE,
                                                                                CONT_FIRE_ALT};

static const int ControllerActionsAvailableInCar[NUM_REDEFINE_CAR_ACTIONS] = {CONT_FIRE,
                                                                              CONT_FIRE_ALT,
                                                                              CONT_FORWARD,
                                                                              CONT_BACKWARD,
                                                                              CONT_LEFT,
                                                                              CONT_RIGHT,
                                                                              CONT_UP,
                                                                              CONT_DOWN,
                                                                              CONT_VEHICLE_ENTER_EXIT,
                                                                              CONT_CONVERSATION_YES,
                                                                              CONT_CHANGE_RADIO_STATION_UP,
                                                                              CONT_CHANGE_RADIO_STATION_DN,
                                                                              CONT_RADIO_TRACK_SKIP,
                                                                              CONT_HORN,
                                                                              CONT_SUBMISSIONS,
                                                                              CONT_CAMERA,
                                                                              CONT_HANDBRAKE,
                                                                              CONT_LOOKBEHIND,
                                                                              CONT_MOUSELOOK,
                                                                              CONT_LOOKLEFT,
                                                                              CONT_LOOKRIGHT,
                                                                              CONT_TURRETLEFT,
                                                                              CONT_TURRETRIGHT,
                                                                              CONT_TURRETUP,
                                                                              CONT_TURRETDOWN};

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

// gta_sa.set is these fields written raw one after another: their sizes are the file format
static_assert(sizeof(SETTINGS_FILE_VERSION) == 4, "gta_sa.set");
static_assert(NUM_OF_CONTROLLER_ACTIONS == 59 && MAX_WAYS_OF_CONTROL == 4, "gta_sa.set");
static_assert(sizeof(CControllerConfig) == 8, "gta_sa.set");
static_assert(sizeof(CCamera::m_fMouseAccelHorzntl) == 4, "gta_sa.set");
static_assert(sizeof(MousePointerStateHelper.m_bUpAndDownInverted) == 1, "gta_sa.set");
static_assert(sizeof(CVehicle::m_bEnableMouseSteering) == 1, "gta_sa.set");
static_assert(sizeof(CVehicle::m_bEnableMouseFlying) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsSfxVolume) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsMusicVolume) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsRadioStation) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsAutoRetune) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsUseBass) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_field3c) == 4, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsMipMap) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsAutoMediaScan) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsAntiAliasing) == 4, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsLOD) == 4, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsShowSubtitles) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsUseWideScreen) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsFrameLimiter) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsResolution) == 4, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_ControlMethod) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsLanguage) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsDisplayHud) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_field24) == 4, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsPlayMode) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsSavePhotosToGallery) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyLeftXInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyLeftYInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyRightXInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyRightYInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyLeftAxisInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsJoyRightAxisInvert) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsShowLegend) == 1, "gta_sa.set");
static_assert(sizeof(CMenuManager::m_PrefsLastUserTrackID) == 4, "gta_sa.set");

void CMenuManager::SaveSettings()
{
    FILE* fid = CFileMgr::OpenFile(CFileMgr::GetUserPath("gta_sa.set").c_str(), "w+b");

    // three bytes spread through the file, which LoadSettings checks
    uint8 Check1 = SETTINGS_CHECK1;
    uint8 Check2 = SETTINGS_CHECK2;
    uint8 Check3 = SETTINGS_CHECK3;

    if (fid)
    {
        CFileMgr::Write(fid, (char*)&SETTINGS_FILE_VERSION, sizeof(SETTINGS_FILE_VERSION));
        ControlsManager.SaveSettings(fid);
        CFileMgr::Write(fid, (char*)&CCamera::m_fMouseAccelHorzntl, sizeof(CCamera::m_fMouseAccelHorzntl));
        CFileMgr::Write(fid, (char*)&MousePointerStateHelper.m_bUpAndDownInverted, sizeof(MousePointerStateHelper.m_bUpAndDownInverted));
        CFileMgr::Write(fid, (char*)&CVehicle::m_bEnableMouseSteering, sizeof(CVehicle::m_bEnableMouseSteering));
        CFileMgr::Write(fid, (char*)&CVehicle::m_bEnableMouseFlying, sizeof(CVehicle::m_bEnableMouseFlying));
        CFileMgr::Write(fid, (char*)&m_PrefsSfxVolume, sizeof(m_PrefsSfxVolume));
        CFileMgr::Write(fid, (char*)&m_PrefsMusicVolume, sizeof(m_PrefsMusicVolume));
        CFileMgr::Write(fid, (char*)&m_PrefsRadioStation, sizeof(m_PrefsRadioStation));
        CFileMgr::Write(fid, (char*)&m_PrefsAutoRetune, sizeof(m_PrefsAutoRetune));
        CFileMgr::Write(fid, (char*)&m_PrefsUseBass, sizeof(m_PrefsUseBass));
        CFileMgr::Write(fid, (char*)&m_field3c, sizeof(m_field3c));
        CFileMgr::Write(fid, (char*)&m_PrefsMipMap, sizeof(m_PrefsMipMap));
        CFileMgr::Write(fid, (char*)&m_PrefsAutoMediaScan, sizeof(m_PrefsAutoMediaScan));
        CFileMgr::Write(fid, (char*)&m_PrefsAntiAliasing, sizeof(m_PrefsAntiAliasing));

        int32 FxQuality = g_fx.GetFxQuality();

        CFileMgr::Write(fid, (char*)&FxQuality, sizeof(FxQuality));
        CFileMgr::Write(fid, (char*)&Check1, sizeof(Check1));
        CFileMgr::Write(fid, (char*)&m_PrefsLOD, sizeof(m_PrefsLOD));
        CFileMgr::Write(fid, (char*)&m_PrefsShowSubtitles, sizeof(m_PrefsShowSubtitles));
        CFileMgr::Write(fid, (char*)&m_PrefsUseWideScreen, sizeof(m_PrefsUseWideScreen));
        CFileMgr::Write(fid, (char*)&m_PrefsFrameLimiter, sizeof(m_PrefsFrameLimiter));
        CFileMgr::Write(fid, (char*)&m_PrefsResolution, sizeof(m_PrefsResolution));
        CFileMgr::Write(fid, (char*)&m_ControlMethod, sizeof(m_ControlMethod));
        CFileMgr::Write(fid, (char*)&m_PrefsLanguage, sizeof(m_PrefsLanguage));
        CFileMgr::Write(fid, (char*)&m_PrefsDisplayHud, sizeof(m_PrefsDisplayHud));
        CFileMgr::Write(fid, (char*)&m_field24, sizeof(m_field24));
        CFileMgr::Write(fid, (char*)&m_PrefsPlayMode, sizeof(m_PrefsPlayMode));
        CFileMgr::Write(fid, (char*)&m_PrefsSavePhotosToGallery, sizeof(m_PrefsSavePhotosToGallery));
        CFileMgr::Write(fid, (char*)&Check2, sizeof(Check2));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyLeftXInvert, sizeof(m_PrefsJoyLeftXInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyLeftYInvert, sizeof(m_PrefsJoyLeftYInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyRightXInvert, sizeof(m_PrefsJoyRightXInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyRightYInvert, sizeof(m_PrefsJoyRightYInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyLeftAxisInvert, sizeof(m_PrefsJoyLeftAxisInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsJoyRightAxisInvert, sizeof(m_PrefsJoyRightAxisInvert));
        CFileMgr::Write(fid, (char*)&m_PrefsShowLegend, sizeof(m_PrefsShowLegend));
        CFileMgr::Write(fid, (char*)&m_PrefsLastUserTrackID, sizeof(m_PrefsLastUserTrackID));

        int32 SubSystem = rw::Engine::getCurrentSubSystem();

        CFileMgr::Write(fid, (char*)&SubSystem, sizeof(SubSystem));
        CFileMgr::Write(fid, (char*)&Check3, sizeof(Check3));
        CFileMgr::CloseFile(fid);
    }
}

void CMenuManager::LoadSettings()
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
        int32 PreviousLanguage = m_PrefsLanguage;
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
                CFileMgr::Read(fid, (char*)&m_field3c, sizeof(m_field3c));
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
                CFileMgr::Read(fid, (char*)&m_PrefsLanguage, sizeof(m_PrefsLanguage));
                CFileMgr::Read(fid, (char*)&m_PrefsDisplayHud, sizeof(m_PrefsDisplayHud));
                CFileMgr::Read(fid, (char*)&m_field24, sizeof(m_field24));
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
                    CCamera::m_bUseMouse3rdPerson = m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD;
                    CRenderer::SetLodDistanceScale(m_PrefsLOD);
                    g_fx.SetFxQuality((FxQuality_e)FxQuality);
                    GammaTable.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                    m_PrefsAntiAliasing = m_PrefsAntiAliasingDisp;
                    m_field1ade = true;
                    AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
                    AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
                    AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
                    AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
                    AudioEngine.RetuneRadio(m_PrefsRadioStation);

                    if (m_PrefsLanguage != PreviousLanguage)
                    {
                        LoadedLanguage = true;
                        TheText.Load();
                        bFrontEnd_ReloadObrTxtGxt = true;
                        InitialiseChangedLanguageSettings(false);
                        DebugOutput("The previously saved language is now in use");
                    }
                    else
                        LoadedLanguage = false;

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
            m_PrefsLanguage = PreviousLanguage;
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
            // locked in windowed mode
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
                if (LeftRight > 0)
                {
                    m_PrefsAntiAliasingDisp++;

                    if (m_PrefsAntiAliasingDisp > ANTIALIASING_MAX_LEVEL || m_PrefsAntiAliasingDisp > (int32)rw::Engine::getMaxMultiSamplingLevels())
                        m_PrefsAntiAliasingDisp = 1;
                }
                else
                {
                    m_PrefsAntiAliasingDisp--;

                    if (m_PrefsAntiAliasingDisp < 1)
                    {
                        if ((int32)rw::Engine::getMaxMultiSamplingLevels() > ANTIALIASING_MAX_LEVEL)
                            m_PrefsAntiAliasingDisp = ANTIALIASING_MAX_LEVEL;
                        else
                            m_PrefsAntiAliasingDisp = (int32)rw::Engine::getMaxMultiSamplingLevels();
                    }
                }
            }
            else if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing)
            {
                m_PrefsAntiAliasing = m_PrefsAntiAliasingDisp;
                rw::Engine::setMultiSamplingLevels(m_PrefsAntiAliasing);
                CSettings__SetCurrentVideoMode(m_PrefsResolution);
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
            m_field32 = true;
            break;
        case MENUOPT_DEFAULT:
            SetDefaultPreferences(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);

            switch (aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu)
            {
                case SCR_DISPLAY_ADVANCED:
                    rw::Engine::setMultiSamplingLevels(m_PrefsAntiAliasing);
                    CSettings__SetCurrentVideoMode(m_PrefsResolution);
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
            m_field24++;
            if (m_field24 > RADAR_MODE_OFF)
                m_field24 = RADAR_MODE_MAP_AND_BLIPS;
            SaveSettings();
            break;
        case MENUOPT_LANGUAGE_FRENCH:
            if (m_PrefsLanguage != LANGUAGE_FRENCH)
            {
                m_PrefsLanguage = LANGUAGE_FRENCH;
                bFrontEnd_ReloadObrTxtGxt = true;
                InitialiseChangedLanguageSettings(false);
                SaveSettings();
            }
            break;
        case MENUOPT_LANGUAGE_GERMAN:
            if (m_PrefsLanguage != LANGUAGE_GERMAN)
            {
                m_PrefsLanguage = LANGUAGE_GERMAN;
                bFrontEnd_ReloadObrTxtGxt = true;
                InitialiseChangedLanguageSettings(false);
                SaveSettings();
            }
            break;
        case MENUOPT_LANGUAGE_ITALIAN:
            if (m_PrefsLanguage != LANGUAGE_ITALIAN)
            {
                m_PrefsLanguage = LANGUAGE_ITALIAN;
                bFrontEnd_ReloadObrTxtGxt = true;
                InitialiseChangedLanguageSettings(false);
                SaveSettings();
            }
            break;
        case MENUOPT_LANGUAGE_SPANISH:
            if (m_PrefsLanguage != LANGUAGE_SPANISH)
            {
                m_PrefsLanguage = LANGUAGE_SPANISH;
                bFrontEnd_ReloadObrTxtGxt = true;
                InitialiseChangedLanguageSettings(false);
                SaveSettings();
            }
            break;
        case MENUOPT_LANGUAGE_ENGLISH:
            if (m_PrefsLanguage != LANGUAGE_ENGLISH)
            {
                m_PrefsLanguage = LANGUAGE_ENGLISH;
                bFrontEnd_ReloadObrTxtGxt = true;
                InitialiseChangedLanguageSettings(false);
                SaveSettings();
            }
            break;
        // mod loader: its menu's entries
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

void CMenuManager::DrawContollerScreenExtraText(int StartingYPos)
{
    int x_pos;
    uint32 NumOptions = 0;
    int OptionToDisplay;
    int CurrentYPos = StartingYPos;
    char* ControllerActionText;

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                NewLineSize = REDEFINE_LINE_SIZE_FOOT;
            else
                NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
            break;
        case REDEFINE_CAR:
            NewLineSize = REDEFINE_LINE_SIZE_CAR;
            break;
    }

    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                NumOptions = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
            else
                NumOptions = NUM_REDEFINE_FOOT_ACTIONS;
            break;
        case REDEFINE_CAR:
            NumOptions = NUM_REDEFINE_CAR_ACTIONS;
            break;
    }

    for (OptionToDisplay = 0; (uint32)OptionToDisplay < NumOptions; OptionToDisplay++)
    {
        x_pos = ScreenCentreX(240.0f);
        int8 OptionOrderToDisplay;

        for (OptionOrderToDisplay = FIRST; OptionOrderToDisplay < NUM_OR_ORDER_STATES; OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber((e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
            {
                CFont::PrintString(x_pos, ScreenCentreY(CurrentYPos), ControllerActionText);
                x_pos += ScreenSizeX(REDEFINE_COLUMN_WIDTH);
            }
        }

        if (OptionToDisplay == CurrentOption)
        {
            if (m_EditingControlOptions)
            {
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
                    ControllerActionText = TheText.Get("FEC_QUE");
                    CFont::PrintString(x_pos, CurrentYPos, ControllerActionText);
                    CFont::SetColor(CRGBA(74, 90, 107, 255));
                }
            }
        }

        CurrentYPos += NewLineSize;
    }

    char* ErrText;

    if (m_field1ae8)
    {
        ErrText = ControlsManager.GetButtonComboText((e_ControllerAction)CurrentOption);

        if (ErrText)
        {
            CRGBA ComboColour(200, 50, 50, 255);

            CFont::SetColor(ComboColour);
            CFont::PrintString(x_pos, ScreenCentreY(CurrentYPos + 10), ErrText);
        }
    }
}

void CMenuManager::CheckCodesForControls(int WhereInputHasCameFrom)
{
    bool EscapeKeyPressed = false;
    bool RestrictedKeyPressed = false;

    int Action = OptionToChange;

    eControllerType ArrayToEnter;

    m_field1ae8 = false;

    if (WhereInputHasCameFrom == KEYBOARD)
    {
        if (*pControlEdit == rsESC)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            EscapeKeyPressed = true;
        }
        else if (*pControlEdit == 0 || *pControlEdit == rsF1 || *pControlEdit == rsF2 || *pControlEdit == rsF3 || *pControlEdit == rsF9 || *pControlEdit == rsLEFT_WINDOW_KEY ||
                 *pControlEdit == rsNUMPAD_FIVE || *pControlEdit == rsRIGHT_WINDOW_KEY || *pControlEdit == rsRALT)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            RestrictedKeyPressed = true;
        }
        else
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            ArrayToEnter = KEYBOARD;

            if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) != rsNULL)
            {
                if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) != *pControlEdit)
                    ArrayToEnter = OPTIONAL_EXTRA_KEY;
            }
        }
    }
    else if (WhereInputHasCameFrom == MOUSE)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        ArrayToEnter = MOUSE;
    }
    else if (WhereInputHasCameFrom == JOY_STICK)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        ArrayToEnter = JOY_STICK;

        if (ControlsManager.GetIsActionAButtonCombo((e_ControllerAction)Action))
            m_field1ae8 = true;
    }

    if (!m_field1ae8 && !EscapeKeyPressed && !RestrictedKeyPressed)
    {
        if (m_DeleteAllNextDefine)
        {
            for (int ArraytoClear = 0; ArraytoClear < MAX_WAYS_OF_CONTROL; ArraytoClear++)
                ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)OptionToChange, (eControllerType)ArraytoClear);

            m_DeleteAllNextDefine = false;
        }

        ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)Action, ArrayToEnter);

        if (WhereInputHasCameFrom == KEYBOARD)
        {
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit, KEYBOARD);
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit, OPTIONAL_EXTRA_KEY);
        }
        else if (WhereInputHasCameFrom == MOUSE)
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, MouseButtonJustClicked, MOUSE);
        else if (WhereInputHasCameFrom == JOY_STICK)
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, JoyButtonJustClicked, JOY_STICK);

        if (WhereInputHasCameFrom == KEYBOARD)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, *pControlEdit, ArrayToEnter);
        else if (WhereInputHasCameFrom == MOUSE)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, MouseButtonJustClicked, ArrayToEnter);
        else if (WhereInputHasCameFrom == JOY_STICK)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, JoyButtonJustClicked, ArrayToEnter);

        pControlEdit = NULL;
        m_EditingControlOptions = false;
        m_KeyPressedCode = -1;
        m_bJustEnteredOption = false;

        SaveSettings();
    }
    else if (EscapeKeyPressed)
    {
        m_DeleteAllNextDefine = false;
        pControlEdit = NULL;
        m_EditingControlOptions = false;
        m_KeyPressedCode = -1;
        m_bJustEnteredOption = false;
    }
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

            eControllerType ControllerTypeJustUsed;

            if (JoyButtonJustClicked)
                ControllerTypeJustUsed = JOY_STICK;

            if (MouseButtonJustClicked)
                ControllerTypeJustUsed = MOUSE;

            if ((*pControlEdit) != rsNULL)
                ControllerTypeJustUsed = KEYBOARD;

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
                    if (*pControlEdit != rsNULL || MouseButtonJustClicked || JoyButtonJustClicked)
                        CheckCodesForControls(ControllerTypeJustUsed);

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

    if (m_fieldec || pControlEdit)
        return true;
    return false;
}

void CMenuManager::DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen)
{
    uint8 NewLineSize;

    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                NewLineSize = REDEFINE_LINE_SIZE_FOOT;
            else
                NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
            break;
        case REDEFINE_CAR:
            NewLineSize = REDEFINE_LINE_SIZE_CAR;
            break;
    }

    int x_pos;
    int OptionToDisplay = 0;
    int OptionProcessing = 0;
    int CurrentYPos = ScreenCentreY(StartingYPos);
    char* ControllerActionText;
    uint8 NumOptions;

    // rows of ControllerActionsAvailableOnFoot/InCar to list: with mouse and keyboard (m_ControlMethod 0) the
    // on-foot screen stops before the last six (the look actions, CONT_CAM_CENTRE and CONT_FIRE_ALT: the mouse does those)
    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                NumOptions = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
            else
                NumOptions = NUM_REDEFINE_FOOT_ACTIONS;
            break;
        case REDEFINE_CAR:
            NumOptions = NUM_REDEFINE_CAR_ACTIONS;
            break;
    }

    OptionProcessing = 0;

    ScreenCentreY(StartingYPos);

    while (OptionProcessing < NumOptions)
    {
        x_pos = ScreenCentreX(270.0f);
        char* NoOptionSetText;
        int OptionOrderToDisplay = FIRST;
        int NumOfOptionsFoundWithOrder = 0;

        CFont::SetColor(CRGBA(255, 255, 255, 255));

        switch (RedefiningControls)
        {
            case REDEFINE_FOOT:
                switch (ControllerActionsAvailableOnFoot[OptionProcessing])
                {
                    case CONT_FIRE:
                        OptionToDisplay = PED_FIREWEAPON;
                        break;
                    case CONT_FIRE_ALT:
                        OptionToDisplay = PED_FIREWEAPON_ALT;
                        break;
                    case CONT_NEXT_WEP:
                        OptionToDisplay = PED_CYCLE_WEAPON_RIGHT;
                        break;
                    case CONT_PREV_WEP:
                        OptionToDisplay = PED_CYCLE_WEAPON_LEFT;
                        break;
                    case CONT_CONVERSATION_YES:
                        OptionToDisplay = CONVERSATION_YES;
                        break;
                    case CONT_GROUP_CONTROL_FWD:
                        OptionToDisplay = GROUP_CONTROL_FWD;
                        break;
                    case CONT_GROUP_CONTROL_BWD:
                        OptionToDisplay = GROUP_CONTROL_BWD;
                        break;
                    case CONT_CONVERSATION_NO:
                        OptionToDisplay = CONVERSATION_NO;
                        break;
                    case CONT_FORWARD:
                        OptionToDisplay = GO_FORWARD;
                        break;
                    case CONT_BACKWARD:
                        OptionToDisplay = GO_BACK;
                        break;
                    case CONT_LEFT:
                        OptionToDisplay = GO_LEFT;
                        break;
                    case CONT_RIGHT:
                        OptionToDisplay = GO_RIGHT;
                        break;
                    case CONT_ZOOM_IN:
                        OptionToDisplay = PED_SNIPER_ZOOM_IN;
                        break;
                    case CONT_ZOOM_OUT:
                        OptionToDisplay = PED_SNIPER_ZOOM_OUT;
                        break;
                    case CONT_VEHICLE_ENTER_EXIT:
                        OptionToDisplay = VEHICLE_ENTER_EXIT;
                        break;
                    case CONT_CHANGE_RADIO_STATION_UP:
                        OptionToDisplay = -1;
                        break;
                    case CONT_CHANGE_RADIO_STATION_DN:
                        OptionToDisplay = -1;
                        break;
                    case CONT_RADIO_TRACK_SKIP:
                        OptionToDisplay = -1;
                        break;
                    case CONT_HORN:
                        OptionToDisplay = -1;
                        break;
                    case CONT_SUBMISSIONS:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_CAMERA:
                        OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                        break;
                    case CONT_JUMPING:
                        OptionToDisplay = PED_JUMPING;
                        break;
                    case CONT_SPRINT:
                        OptionToDisplay = PED_SPRINT;
                        break;
                    case CONT_HANDBRAKE:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_TARGET:
                        OptionToDisplay = PED_LOCK_TARGET;
                        break;
                    case CONT_DUCK:
                        OptionToDisplay = PED_DUCK;
                        break;
                    case CONT_ANSWER_PHONE:
                        OptionToDisplay = PED_ANSWER_PHONE;
                        break;
                    case CONT_WALK:
                        OptionToDisplay = PED_WALK;
                        break;
                    case CONT_LOOKBEHIND:
                        OptionToDisplay = PED_LOOKBEHIND;
                        break;
                    case CONT_MOUSELOOK:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_LOOKLEFT:
                        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                            OptionToDisplay = REDEFINE_NO_ACTION;
                        else
                            OptionToDisplay = PED_1RST_PERSON_LOOK_LEFT;
                        break;
                    case CONT_LOOKRIGHT:
                        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                            OptionToDisplay = REDEFINE_NO_ACTION;
                        else
                            OptionToDisplay = PED_1RST_PERSON_LOOK_RIGHT;
                        break;
                    case CONT_TURRETLEFT:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_TURRETRIGHT:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_TURRETUP:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_TURRETDOWN:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_1RST_PERSON_LOOK_UP:
                        OptionToDisplay = PED_1RST_PERSON_LOOK_UP;
                        break;
                    case CONT_1RST_PERSON_LOOK_DN:
                        OptionToDisplay = PED_1RST_PERSON_LOOK_DOWN;
                        break;
                    case CONT_CAM_CENTRE:
                        OptionToDisplay = PED_CENTER_CAMERA_BEHIND_PLAYER;
                        break;
                }
                break;
            case REDEFINE_CAR:
                switch (ControllerActionsAvailableInCar[OptionProcessing])
                {
                    case CONT_FIRE:
                        OptionToDisplay = VEHICLE_FIREWEAPON;
                        break;
                    case CONT_FIRE_ALT:
                        OptionToDisplay = VEHICLE_FIREWEAPON_ALT;
                        break;
                    case CONT_NEXT_WEP:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_PREV_WEP:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_CONVERSATION_YES:
                        OptionToDisplay = CONVERSATION_YES;
                        break;
                    case CONT_GROUP_CONTROL_FWD:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_GROUP_CONTROL_BWD:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_CONVERSATION_NO:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_FORWARD:
                        OptionToDisplay = VEHICLE_ACCELERATE;
                        break;
                    case CONT_BACKWARD:
                        OptionToDisplay = VEHICLE_BRAKE;
                        break;
                    case CONT_LEFT:
                        OptionToDisplay = VEHICLE_STEER_LEFT;
                        break;
                    case CONT_RIGHT:
                        OptionToDisplay = VEHICLE_STEER_RIGHT;
                        break;
                    case CONT_UP:
                        OptionToDisplay = VEHICLE_STEER_UP;
                        break;
                    case CONT_DOWN:
                        OptionToDisplay = VEHICLE_STEER_DOWN;
                        break;
                    case CONT_ZOOM_IN:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_ZOOM_OUT:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_VEHICLE_ENTER_EXIT:
                        OptionToDisplay = VEHICLE_ENTER_EXIT;
                        break;
                    case CONT_CHANGE_RADIO_STATION_UP:
                        OptionToDisplay = VEHICLE_RADIO_STATION_UP;
                        break;
                    case CONT_CHANGE_RADIO_STATION_DN:
                        OptionToDisplay = VEHICLE_RADIO_STATION_DOWN;
                        break;
                    case CONT_RADIO_TRACK_SKIP:
                        OptionToDisplay = VEHICLE_RADIO_TRACK_SKIP;
                        break;
                    case CONT_HORN:
                        OptionToDisplay = VEHICLE_HORN;
                        break;
                    case CONT_SUBMISSIONS:
                        OptionToDisplay = TOGGLE_SUBMISSIONS;
                        break;
                    case CONT_CAMERA:
                        OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                        break;
                    case CONT_JUMPING:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_SPRINT:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_HANDBRAKE:
                        OptionToDisplay = VEHICLE_HANDBRAKE;
                        break;
                    case CONT_TARGET:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_DUCK:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_ANSWER_PHONE:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_WALK:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_LOOKBEHIND:
                        OptionToDisplay = VEHICLE_LOOKBEHIND;
                        break;
                    case CONT_MOUSELOOK:
                        OptionToDisplay = VEHICLE_MOUSELOOK;
                        break;
                    case CONT_LOOKLEFT:
                        OptionToDisplay = VEHICLE_LOOKLEFT;
                        break;
                    case CONT_LOOKRIGHT:
                        OptionToDisplay = VEHICLE_LOOKRIGHT;
                        break;
                    case CONT_TURRETLEFT:
                        OptionToDisplay = VEHICLE_TURRETLEFT;
                        break;
                    case CONT_TURRETRIGHT:
                        OptionToDisplay = VEHICLE_TURRETRIGHT;
                        break;
                    case CONT_TURRETUP:
                        OptionToDisplay = VEHICLE_TURRETDOWN;
                        break;
                    case CONT_TURRETDOWN:
                        OptionToDisplay = VEHICLE_TURRETUP;
                        break;
                    case CONT_1RST_PERSON_LOOK_UP:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_1RST_PERSON_LOOK_DN:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                    case CONT_CAM_CENTRE:
                        OptionToDisplay = REDEFINE_NO_ACTION;
                        break;
                }
                break;
        }

        if (ListSelection == OptionProcessing && !bOppositeScreen)
        {
            int16 TopBox = StartingYPos + ListSelection * NewLineSize + 1;

            CSprite2d::DrawRect(CRect(ScreenCentreX(260.0f), ScreenCentreY(TopBox), ScreenCentreX(DEFAULT_SCREEN_WIDTH - 20.0f), ScreenCentreY(TopBox + 10)),
                                CRGBA(172, 203, 241, 255));
            CFont::SetColor(CRGBA(255, 255, 255, 255));
        }

        CFont::SetOrientation(FO_LEFT);
        CFont::SetScale(ScreenSizeX(0.3f), ScreenSizeY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH + 100.0f));

        for (; OptionOrderToDisplay < NUM_OR_ORDER_STATES && OptionToDisplay != REDEFINE_NO_ACTION && !(m_DeleteAllNextDefine && ListSelection == OptionProcessing);
             OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber((e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
                NumOfOptionsFoundWithOrder++;

            if (ControllerActionText)
            {
                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, ControllerActionText);

                x_pos += ScreenSizeX(REDEFINE_COLUMN_WIDTH);
            }
        }

        // OptionToDisplay REDEFINE_NO_ACTION: an action this screen lists without bindings; REDEFINE_COMBO is never
        // set here, so FEC_CMP's branch is dead
        if (OptionToDisplay != REDEFINE_NO_ACTION)
        {
            if (OptionToDisplay == REDEFINE_COMBO)
            {
                CFont::SetColor(CRGBA(0, 0, 0, 255));

                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_CMP"));
            }
            else if (NumOfOptionsFoundWithOrder == 0)
            {
                MenuIsAbleToQuit = false;

                if (ListSelection != OptionProcessing)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
                else if (!m_EditingControlOptions)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
            }
        }

        if (OptionProcessing == ListSelection && OptionToDisplay != REDEFINE_NO_ACTION && OptionToDisplay != REDEFINE_COMBO)
        {
            OptionToChange = OptionToDisplay;

            if (m_EditingControlOptions)
            {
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
                    NoOptionSetText = TheText.Get("FEC_QUE");

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, NoOptionSetText);
                }

                if (!m_DeleteAllBoundControls)
                    DisplayHelperText("FET_RIG");
                else
                    DisplayHelperText("FET_CIG");

                CanBeDefined = true;
            }
            else
            {
                DisplayHelperText("FET_CIG");
                CanBeDefined = false;
                m_DeleteAllBoundControls = false;
            }
        }
        else if (OptionProcessing == ListSelection)
            DisplayHelperText("FET_EIG");

        OptionProcessing++;

        CurrentYPos = ScreenCentreY(StartingYPos + OptionProcessing * NewLineSize);
    }
}

// the keyboard is read through CPad's key states, the analogue stick moves the selection too, max_list_items comes
// from a switch on RedefiningControls, and Return only counts when m_field30 is negative (no CMenuSystem menu)
void CMenuManager::RedefineScreenUserInput(bool* EnterMenuOption, bool* GoBackOneMenu)
{
    if (m_EditingControlOptions)
        return;

    uint8 max_list_items;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        switch (RedefiningControls)
        {
            case REDEFINE_FOOT:
                if (!m_ControlMethod)
                    max_list_items = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
                else
                    max_list_items = NUM_REDEFINE_FOOT_ACTIONS;
                break;
            case REDEFINE_CAR:
                max_list_items = NUM_REDEFINE_CAR_ACTIONS;
                break;
        }
    }

    if ((CPad::GetPad(0)->GetReturnJustDown() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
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

    if (CursorMovement)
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

    if (CursorMovement)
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

    if (*GoBackOneMenu)
    {
        if (MenuIsAbleToQuit)
        {
            // check the other screen's controls too: bOppositeScreen counts its unbound actions without drawing
            RedefiningControls = !RedefiningControls;

            DrawControllerBound(REDEFINE_LIST_Y, true);

            if (!MenuIsAbleToQuit)
                DisplayWarningScreenForUnboundControls = !RedefiningControls ? REDEFINE_ERROR_UNBOUND_FOOT : REDEFINE_ERROR_UNBOUND_VEHICLE;
        }
        else
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_GENERAL;
    }
}

void CMenuManager::DrawControllerSetupScreen()
{
    char* ControllerList[44];

    ControllerList[CONT_FIRE] = TheText.Get("FEC_FIR");
    ControllerList[CONT_FIRE_ALT] = TheText.Get("FEC_FIA");
    ControllerList[CONT_NEXT_WEP] = TheText.Get("FEC_NWE");
    ControllerList[CONT_PREV_WEP] = TheText.Get("FEC_PWE");

    if (RedefiningControls == REDEFINE_FOOT)
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_FOR");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BAC");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_COY");
    }
    else
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_ACC");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BRA");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_TSK");
    }

    ControllerList[CONT_LEFT] = TheText.Get("FEC_LEF");
    ControllerList[CONT_RIGHT] = TheText.Get("FEC_RIG");
    ControllerList[CONT_UP] = TheText.Get("FEC_PLU");
    ControllerList[CONT_DOWN] = TheText.Get("FEC_PLD");
    ControllerList[CONT_CONVERSATION_NO] = TheText.Get("FEC_CON");
    ControllerList[CONT_GROUP_CONTROL_FWD] = TheText.Get("FEC_GPF");
    ControllerList[CONT_GROUP_CONTROL_BWD] = TheText.Get("FEC_GPB");
    ControllerList[CONT_ZOOM_IN] = TheText.Get("FEC_ZIN");
    ControllerList[CONT_ZOOM_OUT] = TheText.Get("FEC_ZOT");
    ControllerList[CONT_VEHICLE_ENTER_EXIT] = TheText.Get("FEC_EEX");
    ControllerList[CONT_CHANGE_RADIO_STATION_UP] = TheText.Get("FEC_RSC");
    ControllerList[CONT_CHANGE_RADIO_STATION_DN] = TheText.Get("FEC_RSP");
    ControllerList[CONT_RADIO_TRACK_SKIP] = TheText.Get("FEC_RTS");
    ControllerList[CONT_HORN] = TheText.Get("FEC_HRN");
    ControllerList[CONT_SUBMISSIONS] = TheText.Get("FEC_SUB");
    ControllerList[CONT_CAMERA] = TheText.Get("FEC_CMR");
    ControllerList[CONT_JUMPING] = TheText.Get("FEC_JMP");
    ControllerList[CONT_SPRINT] = TheText.Get("FEC_SPN");
    ControllerList[CONT_HANDBRAKE] = TheText.Get("FEC_HND");
    ControllerList[CONT_TARGET] = TheText.Get("FEC_TAR");
    ControllerList[CONT_DUCK] = TheText.Get("FEC_CRO");
    ControllerList[CONT_ANSWER_PHONE] = TheText.Get("FEC_ANS");
    ControllerList[CONT_WALK] = TheText.Get("FEC_PDW");
    ControllerList[CONT_TURRETLEFT] = TheText.Get("FEC_TFL");
    ControllerList[CONT_TURRETRIGHT] = TheText.Get("FEC_TFR");
    ControllerList[CONT_TURRETUP] = TheText.Get("FEC_TFU");
    ControllerList[CONT_TURRETDOWN] = TheText.Get("FEC_TFD");
    ControllerList[CONT_LOOKBEHIND] = TheText.Get("FEC_LBA");
    ControllerList[CONT_MOUSELOOK] = TheText.Get("FEC_VML");
    ControllerList[CONT_LOOKLEFT] = TheText.Get("FEC_LOL");
    ControllerList[CONT_LOOKRIGHT] = TheText.Get("FEC_LOR");
    ControllerList[CONT_1RST_PERSON_LOOK_DN] = TheText.Get("FEC_LUD");
    ControllerList[CONT_1RST_PERSON_LOOK_UP] = TheText.Get("FEC_LDU");
    ControllerList[CONT_CAM_CENTRE] = TheText.Get("FEC_CEN");
    ControllerList[NUM_OF_CLASSIC_ACTIONS] = NULL;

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

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            CFont::PrintString(ScreenCentreX(48.0f), ScreenCentreY(11.0f), TheText.Get("FET_CFT"));

            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                NewLineSize = REDEFINE_LINE_SIZE_FOOT;
            else
                NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
            break;
        case REDEFINE_CAR:
            CFont::PrintString(ScreenCentreX(48.0f), ScreenCentreY(11.0f), TheText.Get("FET_CCR"));
            NewLineSize = REDEFINE_LINE_SIZE_CAR;
            break;
    }

    CSprite2d::DrawRect(CRect(ScreenCentreX(20.0f), ScreenCentreY(50.0f), ScreenCentreX(DEFAULT_SCREEN_WIDTH - 20.0f), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 50.0f)),
                        CRGBA(49, 101, 148, 100));

    uint8 ypos = 0;

    int max_action;

    switch (RedefiningControls)
    {
        case REDEFINE_FOOT:
            if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                max_action = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
            else
                max_action = NUM_REDEFINE_FOOT_ACTIONS;
            break;
        case REDEFINE_CAR:
            max_action = NUM_REDEFINE_CAR_ACTIONS;
            break;
    }

    for (uint8 i = 0; i < max_action; i++)
    {
        if (!m_EditingControlOptions && MousePosX > ScreenCentreX(20.0f) && MousePosX < ScreenCentreX(600.0f) && MousePosY > ScreenCentreY(ypos * NewLineSize + REDEFINE_LIST_Y) &&
            MousePosY < ScreenCentreY(ypos * NewLineSize + NewLineSize + REDEFINE_LIST_Y))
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

        if (ypos != ListSelection)
            CFont::SetColor(CRGBA(74, 90, 107, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        CFont::SetScale(ScreenSizeX(0.4f), ScreenSizeY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH + 100.0f));

        switch (RedefiningControls)
        {
            case REDEFINE_FOOT:
                CFont::PrintString(ScreenCentreX(40.0f), ScreenCentreY(ypos * NewLineSize + REDEFINE_LIST_Y), ControllerList[ControllerActionsAvailableOnFoot[i]]);
                break;
            case REDEFINE_CAR:
                CFont::PrintString(ScreenCentreX(40.0f), ScreenCentreY(ypos * NewLineSize + REDEFINE_LIST_Y), ControllerList[ControllerActionsAvailableInCar[i]]);
                break;
        }

        ypos++;
    }

    DrawControllerBound(REDEFINE_LIST_Y, false);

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
    if (DisplayWarningScreenForUserTrackScanning || DisplayWarningScreenForUnboundControls)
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
        if (!DisplayWarningScreenForUnboundControls)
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
            if ((CPad::GetPad(0)->GetReturnJustUp() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustUp())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }
        else
        {
            if ((CPad::GetPad(0)->GetReturnJustDown() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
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
            CurrentScreen == SCR_CONTROLLER_CONFIG_PC || CurrentScreen == SCR_CONTROLLER_MOUSESETTINGS || CurrentScreen == SCR_ML_MAIN || CurrentScreen == SCR_ML_MOD) // mod loader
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
                case MENUOPT_ML_REFRESH: // mod loader: its buttons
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
