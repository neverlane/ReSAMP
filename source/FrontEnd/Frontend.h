#pragma once

#include "../Core/Timer.h"
#include "../Core/_types.h"
#include "../Renderer/Color.h"

inline uint32 GETTIMEINMILLISECONDS()
{
    return CTimer::GetCurrentTimeInPauseMode();
}

#include "../Peds/Input/ControllerConfig.h"
#include "../Renderer/Sprite2d.h"

class CRect;

enum LANGUAGE
{
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH,
};

enum
{
    FRAME_LIMITER_OFF,
    FRAME_LIMITER_FPSLIMIT,
    NUM_FRAME_LIMITERS,
};

enum
{
    AE_PLAY_MODE_RADIO,
    AE_PLAY_MODE_RANDOM,
    AE_PLAY_MODE_SEQUENTIAL,
    AE_NUM_PLAY_MODES,
};

enum
{
    HELPER_NONE,
    HELPER_APPLY,
    HELPER_DEFAULTS,
    HELPER_ORIGINAL,
    HELPER_SCAN_FAILED,
    HELPER_SCAN_SUCCESS,
    HELPER_SAVED_STATS,
};

enum
{
    REDEFINE_FOOT,
    REDEFINE_CAR,
};

enum
{
    STANDARD_MENU_ITEM = 2,
    BACK_MENU_ITEM,
    GAME_SELECTION,
    GAME_CLICK_SELECTION,
    BRIGHTNESS_UP_MENU_ITEM,
    BRIGHTNESS_DN_MENU_ITEM,
    LOD_UP_MENU_ITEM,
    LOD_DN_MENU_ITEM,
    MUSVOL_UP_MENU_ITEM,
    MUSVOL_DN_MENU_ITEM,
    SFXVOL_UP_MENU_ITEM,
    SFXVOL_DN_MENU_ITEM,
    MS_SPD_UP_MENU_ITEM,
    MS_SPD_DN_MENU_ITEM,
    NO_SELECTION,
};

enum eAudioOutputModes
{
    AE_OUTPUT_MODE_MONO,
    AE_OUTPUT_MODE_STEREO,
    AE_OUTPUT_MODE_PRO_LOGIC_II,
    AE_NUM_OUTPUT_MODES,
};

enum
{
    SWIRLS_NONE,
    SWIRLS_LEFT,
    SWIRLS_RIGHT,
    SWIRLS_BOTH,
};

// FrontEndSprites's indices: loaded from four TXDs, frontend1 (to SPRITEI_MENU_BACKGROUND2), frontend2 (to
// SPRITEI_MENU_BACKGROUND8_A), frontend3 (to SPRITEI_MOUSE_POINTER) and frontend_pc
enum
{
    SPRITEI_MENU_ARROW,
    SPRITEI_FE_RADIO_1,
    SPRITEI_FE_RADIO_2,
    SPRITEI_FE_RADIO_3,
    SPRITEI_FE_RADIO_4,
    SPRITEI_FE_RADIO_5,
    SPRITEI_FE_RADIO_6,
    SPRITEI_FE_RADIO_7,
    SPRITEI_FE_RADIO_8,
    SPRITEI_FE_RADIO_9,
    SPRITEI_FE_RADIO_10,
    SPRITEI_FE_RADIO_11,
    SPRITEI_FE_RADIO_MP3,
    SPRITEI_MENU_BACKGROUND2,
    SPRITEI_MENU_BACKGROUND3,
    SPRITEI_MENU_BACKGROUND4,
    SPRITEI_MENU_BACKGROUND5,
    SPRITEI_MENU_BACKGROUND6,
    SPRITEI_MENU_BACKGROUND7,
    SPRITEI_MENU_BACKGROUND8,
    SPRITEI_MAP,
    SPRITEI_MENU_BACKGROUND8_A,
    SPRITEI_MENU_BACKGROUND8_B,
    SPRITEI_MOUSE_POINTER,
    SPRITEI_MOUSE_POINTER_CROSSHAIR,
    SPRITEI_MAX_NUM,
};

// places and sizes are on the 640 x 448 screen that StretchX and StretchY scale from

// the menus' layout: the screen's title, the subtitle (a MENU_SUBTITLE entry's text), where an entry with no position
// of its own goes (the first at MENU_OPTION_START_X, MENU_OPTION_START_Y, the next MENU_OPTION_SPACING below), the gap between an entry and its arrow, and the right
// margin of an entry's value
#define MENU_TITLE_X 40.0f
#define MENU_TITLE_Y 28.0f
#define MENU_TITLE_SCALE_X 1.3f
#define MENU_TITLE_SCALE_Y 2.1f
#define MENU_SUBTITLE_X 60.0f
#define MENU_SUBTITLE_Y 97.0f
#define MENU_OPTION_START_X 320            // the screen's centre
#define MENU_OPTION_START_Y 130
#define MENU_OPTION_SPACING 30
#define MENU_ARROW_GAP 40.0f
#define MENU_VALUE_RIGHT_MARGIN 40.0f

// the sliders (DisplaySlider, from DrawStandardMenus): their place and size, the width of each of their segments, and
// the height over which the mouse picks one; the music volume's slider is higher up its screen than the others
#define SLIDER_X 500.0f
#define SLIDER_Y 125
#define SLIDER_MUSIC_Y 95
#define SLIDER_LENGTH 100.0f
#define SLIDER_START_HEIGHT 4.0f
#define SLIDER_END_HEIGHT 20.0f
#define SLIDER_SEGMENT_WIDTH 3.0f
#define SLIDER_HOVER_HEIGHT 25

#define USER_TRACK_SCAN_MIN_TIME 3000            // the user track scan's warning screen shows for at least this many ms

// the front end's "none" (as MenuSystem.h's MENU_NONE, which m_nLegendMenu holds with no CMenuSystem menu open): no language
// yet (m_previousLanguage, so that HasLanguageChanged reports a change), and no screen or option seen yet (the statics
// that remember the last one)
#define FRONTEND_NONE (-99)

#define SCREEN_GO_BACK (-2)            // SwitchToNewScreen's screen for going back: the current screen's parent (aScreens's m_nParentScreen)

// m_ControlMethod's values; the menu shows the default (anything else) as the mouse
#define CONTROL_METHOD_MOUSE_KEYBOARD 0
#define CONTROL_METHOD_JOYPAD 1

// m_PrefsRadarMode's values, the radar's mode (MENUOPT_RADAR_MODE cycles through them): the map and blips, the blips only, off
#define RADAR_MODE_MAP_AND_BLIPS 0
#define RADAR_MODE_BLIPS_ONLY 1
#define RADAR_MODE_OFF 2

// the settings' ranges. The brightness (m_PrefsBrightness) runs from 0 to BRIGHTNESS_MAX in steps of BRIGHTNESS_STEP, and the
// gamma is it / BRIGHTNESS_GAMMA_SCALE; the volumes from 0 to VOLUME_MAX in steps of VOLUME_STEP; the draw distance
// (m_PrefsLOD) from LOD_MIN to LOD_MAX in LOD_NUM_STEPS steps; the mouse's speed in MOUSE_ACCEL_NUM_STEPS steps of
// MAX_HORIZ_MOUSE_ACCEL
#define BRIGHTNESS_MAX 384.0f
#define BRIGHTNESS_STEP 24.19f
#define BRIGHTNESS_GAMMA_SCALE 512.0f
#define VOLUME_MAX 64
#define VOLUME_STEP 4
#define LOD_MIN 0.925f
#define LOD_MAX 1.8f
#define LOD_NUM_STEPS 16.0f
#define LOD_RANGE 0.875f            // LOD_MAX - LOD_MIN, which the slider divides by
#define MOUSE_ACCEL_NUM_STEPS 15.0f

// the settings' defaults (SetDefaultPreferences): the brightness and its gamma (BRIGHTNESS_DEFAULT /
// BRIGHTNESS_GAMMA_SCALE), the draw distance and the mouse's speed
#define BRIGHTNESS_DEFAULT 256
#define GAMMA_DEFAULT 0.5f
#define LOD_DEFAULT 1.2f
#define MOUSE_ACCEL_DEFAULT 0.0025f

#define NUM_MAP_LEGEND_GROUPS 5

// the frontend map (NEW_MAP_SCALE is half its size, MAP_OFFSET_X and MAP_OFFSET_Y its centre). Its default centre is
// the screen's; zooming takes the scale from MAP_MIN_SCALE to MAP_MAX_SCALE in steps of MAP_ZOOM_STEP (MAP_ZOOM_STEP
// + MAP_ZOOM_STEP_WHEEL with the mouse wheel). Outside the options menu the map is drawn MAP_LIMIT_HALF_SIZE
// (Radar.h) about MAP_SMALL_CENTRE_Y, shrinking to MAP_SMALL_MIN_SCALE to show the player
#define MAP_CENTRE_X 320.0f
#define MAP_CENTRE_Y 224.0f
#define MAP_MIN_SCALE 300.0f
#define MAP_MAX_SCALE 1100.0f
#define MAP_ZOOM_STEP 7.0f
#define MAP_ZOOM_STEP_WHEEL 21.0f
#define MAP_SMALL_CENTRE_Y 206.0f
#define MAP_SMALL_MIN_SCALE 70.0f

// the map's window, inside the grey border: the map is clipped to it, the cursor kept MAP_CURSOR_MARGIN inside it,
// and the border is MAP_BORDER_SIZE wide
#define MAP_WINDOW_LEFT 60.0f
#define MAP_WINDOW_TOP 60.0f
#define MAP_WINDOW_RIGHT 580.0f
#define MAP_WINDOW_BOTTOM 388.0f
#define MAP_BORDER_SIZE 4.0f
#define MAP_CURSOR_MARGIN 4
#define MAP_STREAM_MARGIN 3.0f            // ProcessStreaming streams the map's sections (RADAR_NUM_TILES each way) in the window or within this many of it

// moving the map's cursor: a key or a stick moves it MAP_AXIS_MAX (a full axis) / MAP_AXIS_MAX * MAP_SCROLL_STEP *
// the scroll speed (MAP_SCROLL_SPEED_KEYS, or MAP_SCROLL_SPEED_MOUSE with the mouse), at most every MAP_PRESS_TIME ms;
// the d-pad's axis is MAP_DPAD_SCALE of its value. Dragging the map with the mouse moves the cursor
// MAP_MOUSE_DRAG_STEP world units a step
#define MAP_AXIS_MAX 128.0f
#define MAP_SCROLL_STEP 7
#define MAP_SCROLL_SPEED_KEYS 2
#define MAP_SCROLL_SPEED_MOUSE 50
#define MAP_PRESS_TIME 20
#define MAP_DPAD_SCALE 0.6f
#define MAP_MOUSE_DRAG_STEP 14.0f

#define MAP_SHOW_DELAY 400            // the full map waits this long after the menu opens, with a message

// the original's settings file (gta_sa.set, ImportSettings): three check bytes spread through it, which are tested
// before taking the settings
#define SETTINGS_CHECK1 0x54
#define SETTINGS_CHECK2 0x1d
#define SETTINGS_CHECK3 0x5f

// how the edges are smoothed: by several samples a pixel, by CMAA2 over the finished scene or by the frames before
enum eAntialiasingMode
{
    ANTIALIASING_MSAA,
    ANTIALIASING_CMAA2,
    ANTIALIASING_TAA,
    NUM_ANTIALIASING_MODES
};
#define ANTIALIASING_MAX_LEVEL 3                                                                  // from 0, off: 2, 4 and 8 samples or the others' low, medium and high
#define NUM_ANTIALIASING_CHOICES (1 + NUM_ANTIALIASING_MODES * ANTIALIASING_MAX_LEVEL)            // the menu's list: off, then each mode's levels
bool IsAntialiasingChoiceSupported(int32 choice);

// the redefine screen (DrawControllerBound and DrawControllerSetupScreen): its list's top and line heights (on foot
// with the mouse and keyboard or the joypad, in a car), the actions it lists (on foot, fewer with the mouse and
// keyboard, and in a car: ControllerActionsAvailableOnFoot's and InCar's sizes), its bindings' columns, the blink of
// the action being bound, and the list's entries for an action with no binding and for a combination
#define REDEFINE_LIST_Y 69
#define REDEFINE_LINE_SIZE_FOOT 15
#define REDEFINE_LINE_SIZE_FOOT_JOYPAD 11
#define REDEFINE_LINE_SIZE_CAR 13
#define NUM_REDEFINE_FOOT_ACTIONS 28
#define NUM_REDEFINE_FOOT_ACTIONS_MOUSE 22
#define NUM_REDEFINE_CAR_ACTIONS 25
#define REDEFINE_COLUMN_WIDTH 75.0f
#define REDEFINE_FLASH_TIME 150
#define MAX_REDEFINE_COLUMNS 4

#define MENU_KEY_REPEAT_TIME 200            // the redefine screen's up and down keys and the menus' left and right keys repeat at most every this many ms

#define MENU_OPTION_HOVER_HEIGHT 26            // the height below an entry's y over which the mouse picks it

// the helper text at the screen's bottom right (DisplayHelperText): its place, and its fade: it starts at
// HELPER_FADE_START (alpha, held at 255 until it drops below) and loses HELPER_FADE_STEP every HELPER_FADE_TIME ms
#define HELPER_TEXT_X 610.0f
#define HELPER_TEXT_BOTTOM 10.0f
#define HELPER_FADE_START 300
#define HELPER_FADE_STEP 2
#define HELPER_FADE_TIME 10

// the frontend TXDs' sizes, for which LoadAllTextures and SwapTexturesRound make room in the streaming memory
#define FRONTEND1_TXD_SIZE 0x21000
#define FRONTEND_PC_TXD_SIZE 0x3000
#define FRONTEND2_TXD_SIZE 0x4c000
#define FRONTEND3_TXD_SIZE 0x6800

class CMenuManager
{
public:
    bool m_PrefsUseVibration;
    uint8 m_PrefsDisplayHud;            // saved with the settings
    int32 m_PrefsRadarMode;             // saved with the settings; MENUOPT_RADAR_MODE cycles it through 0-2
    int32 waypoint_blip;                // DoSettingsBeforeStartingAGame clears it
    int8 m_nLegendMenu;                 // a CMenuSystem menu, MENU_NONE for none (SwitchMenuOnAndOff)
    bool m_DisplayControllerOnFoot;
    bool m_bWantsToCloseMenu;
    bool m_bWantsToOpenMenu;
    bool bPauseWhenInWidescreen;            // lets the pause menu open while the camera is in widescreen (SwitchMenuOnAndOff)
    int32 m_KeyPressedCode;
    int32 m_PrefsBrightness;            // the brightness, as CTimeCycle::CalcColoursForPoint reads it; LoadSettings sets
                                        // the gamma to it / 512
    float m_PrefsLOD;
    uint8 m_PrefsShowSubtitles;
    bool m_bShowLegendGroup[NUM_MAP_LEGEND_GROUPS];            // the legend's groups, which SetDefaultPreferences sets in a loop:
                                                               // CRadar::DisplayThisBlip reads 0, 1 and 3, CRadar::DrawCoordBlip 2 (normal
                                                               // blips on the frontend map) and CRadar::DrawRadarGangOverlay 4
    // MENUOPT_ONOFF_LEGEND toggles it, SetDefaultPreferences clears it after m_PrefsUseWideScreen
    uint8 m_PrefsShowLegend;               // saved with the settings
    uint8 m_PrefsUseWideScreen;            // an eAspectRatioSetting
    uint8 m_PrefsFrameLimiter;             // a FRAME_LIMITER_*
    uint8 m_PrefsAutoRetune;
    int8 m_PrefsSfxVolume;
    int8 m_PrefsMusicVolume;
    uint8 m_PrefsUseBass;
    int8 m_PrefsRadioStation;
    int32 CurrentOption;
    bool ExitToOS;
    bool DisplayingMap;
    bool m_bHoldMapStreaming;
    bool m_bLoadingMap;
    bool m_bMenuActive;
    bool m_bActivateSaveMenu;            // the scripts' request for the save menu, nothing opens it
    float NEW_MAP_SCALE;
    float MAP_OFFSET_X;
    float MAP_OFFSET_Y;
    float MAP_AREA_X;            // the player's position, set with MAP_OFFSET_X by CRadar::SetMapCentreToPlayerCoords
    float MAP_AREA_Y;
    bool InOptionsMenu;
    int32 m_PrefsKeyboardLanguage;            // a LANGUAGE
    int8 m_PrefsLanguage;
    int8 m_previousLanguage;
    int32 ListSelection;
    int32 RenderScreenOnce;
    int32 ScreenXOffset;
    int32 ScreenYOffset;
    uint32 m_PrefsLastUserTrackID;
    int8 m_PrefsPlayMode;
    bool m_PrefsJoyLeftXInvert;
    bool m_PrefsJoyLeftYInvert;
    bool m_PrefsJoyRightXInvert;
    bool m_PrefsJoyRightYInvert;
    bool m_PrefsJoyLeftAxisInvert;
    bool m_PrefsJoyRightAxisInvert;
    uint8 RedefiningControls;
    bool DisplayTheMouse;
    int32 MousePosX;
    int32 MousePosY;
    bool m_PrefsMipMap;
    bool m_PrefsAutoMediaScan;
    int32 m_PrefsAntiAliasingMode;             // eAntialiasingMode
    int32 m_PrefsAntiAliasingLevel;            // to ANTIALIASING_MAX_LEVEL
    int32 m_PrefsAntiAliasingDisp;             // the menu's choice, not applied yet
    int8 m_ControlMethod;                      // 0 mouse and keyboard, 1 joypad
    int32 m_PrefsResolution;
    int32 m_PrefsResolutionDisp;
    int32 m_PrefsSubSystem;
    int32 WinMousePosX;
    int32 WinMousePosY;
    bool m_PrefsSavePhotosToGallery;
    bool m_MainMenu;

private:
    uint8 CurrentPadInUse;
    bool bFrontEnd_ReloadObrTxtGxt;

public:
    void* m_pEditTarget;

private:
    int32* pControlEdit;

public:
    bool m_bSaveMenuFromScript;

private:
    CSprite2d FrontEndSprites[SPRITEI_MAX_NUM];
    bool TexturesLoaded;
    int8 CurrentScreen;
    int8 PreviousScreen;

public:
    bool m_bApplyVideoSettings;

private:
    eMouseButtons MouseButtonJustClicked;
    eJOY_BUTTONS JoyButtonJustClicked;

public:
private:
    bool MenuIsAbleToQuit;
    bool DisplayWarningScreenForUserTrackScanning;
    int32 DefaultsFadeCounter;
    bool key_pressed[5];
    int32 oldMousePosX;
    int32 oldMousePosY;
    int32 MouseInBounds;
    int32 CurrentMouseOption;
    bool m_bJustEnteredOption;

public:
    bool m_EditingControlOptions;

private:
    bool m_DeleteAllBoundControls;
    bool m_DeleteAllNextDefine;
    int32 OptionToChange;
    int32 OptionProcessing;
    bool CanBeDefined;
    bool JustExitedRedefine;
    int CurrentHelperMessage;
    uint32 TimeToStopPadShaking;

public:
    CMenuManager();
    ~CMenuManager();
    void Initialise();
    void LoadAllTextures();
    void SwapTexturesRound(bool loadMap);
    void ScrollRadioStations(int8 direction);
    void SetFrontEndRenderStates();
    bool HasLanguageChanged();
    // the american texts are in feet
    bool IsMetric() const
    {
        return m_PrefsLanguage != LANGUAGE_ENGLISH;
    }
    void ProcessStreaming(bool bLoadAllModels);
    void SmallMessageScreen(const char* pMsg);
    void PrintRadioStationList();
    void PrintMap();
    int32 DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length, float Value, int seg_size);
    void SwitchMenuOnAndOff();
    void ProcessMenuOptions(int8 LeftRight, bool* GoBackOneMenu, bool EnterMenuOption);
    void DrawWindowedText(float x, float y, float width, char* Header, char* Body, uint8 align);
    void DrawStandardMenus(bool DrawingCurrentScreen);
    void DrawBackground();
    void CalculateMapLimits(float* pTop, float* pBottom, float* pLeft, float* pRight);
    void SetFontScaleLang(float fWidth, float fHeight);
    void DrawWindow(const CRect& Rectangle, const char* Header, uint8 FadedAmount, CRGBA colour, uint8 swirls, bool background);
    void DrawFrontEnd();
    void Process();
    void UnloadTextures();
    void MessageScreen(const char* pMsg, bool bClearScreen, bool bLoadingScreen);
    void UserInput();
    void DoSettingsBeforeStartingAGame();
    void AdditionalOptionInput(bool* pGoUpMenu, bool* pGoDownMenu);
    void ProcessUserInput(bool GoDownMenu, bool GoUpMenu, bool EnterMenuOption, bool GoBackOneMenu, int8 LeftRight);
    float StretchX(float x);
    float StretchY(float y);
    void SwitchToNewScreen(int8 newCurrentScreen);
    void CheckSliderMovement(int8 LeftRight);
    void InitialiseChangedLanguageSettings(bool ReInitControls);
    // mod loader: a refresh's, the mods' new files taken: the menu's textures if they're loaded, and the gxt as a
    // language change takes it
    void ReloadTexturesForMods();
    void ReloadTextForMods();
    uint8 GetNumberOfMenuOptions();
    bool IsOptionSkipped(int32 option);            // mod loader: an entry the cursor passes over, not drawn: MENUOPT_SKIP or one the mod loader hides
    void SaveSettings();
    void LoadSettings();
    void ImportSettings();
    int32 GetMultiSamplingLevels() const;
    int32 GetAntialiasingChoice() const;
    void SetAntialiasingChoice(int32 choice);
    void SetDefaultPreferences(int8 ScreenToDefault);
    bool CheckFrontEndUpInput();
    bool CheckFrontEndDownInput();
    bool CheckFrontEndLeftInput();
    bool CheckFrontEndRightInput();
    bool CheckRedefineControlInput();
    bool ProcessPCMenuOptions(int8 LeftRight, bool EnterMenuOption);
    void DrawControllerSetupScreen();
    void DrawControllerBound(uint16 StartingYPos);
    void CheckCodesForControls(int32 key);
    void RedefineScreenUserInput(bool* EnterMenuOption, bool* GoBackOneMenu);
    void CentreMousePointer();
    void SetHelperText(int helper_type);
    void ResetHelperText();
    void DisplayHelperText(const char* passedHelper);
    bool CheckHover(int32 bleft, int32 bright, int32 btop, int32 bbottom);
    void DrawQuitGameScreen();
    bool IsMenuActive()
    {
        return m_bMenuActive ? true : false;
    }
    bool IsOnMapScreen();
};

extern CMenuManager FrontEndMenuManager;
extern bool gbModelViewer;
