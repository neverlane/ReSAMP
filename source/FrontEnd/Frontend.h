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

// m_PrefsLanguage: the languages
enum LANGUAGE
{
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH,
};

// m_PrefsFrameLimiter: what the frame limiter caps the fps at
enum
{
    FRAME_LIMITER_OFF,
    FRAME_LIMITER_FPSLIMIT, // sa-mp's /fpslimit
    NUM_FRAME_LIMITERS,
};

// m_PrefsPlayMode: the user tracks' play modes
enum
{
    AE_PLAY_MODE_RADIO,
    AE_PLAY_MODE_RANDOM,
    AE_PLAY_MODE_SEQUENTIAL,
    AE_NUM_PLAY_MODES,
};

// CurrentHelperMessage: the helper texts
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

// RedefiningControls: which controls the redefine screen edits
enum
{
    REDEFINE_FOOT,
    REDEFINE_CAR,
};

// MouseInBounds: what the mouse is over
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

// DisplayWarningScreenForUnboundControls
enum
{
    REDEFINE_ERROR_UNBOUND_OK,
    REDEFINE_ERROR_UNBOUND_FOOT,
    REDEFINE_ERROR_UNBOUND_VEHICLE,
    REDEFINE_ERROR_UNBOUND_GENERAL,
};

// DrawWindow's swirls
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
#define MENU_OPTION_START_X 320 // the screen's centre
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

// the warning screens' times, in ms: the one for unbound controls stays UNBOUND_WARNING_TIME, or until escape after
// UNBOUND_WARNING_MIN_TIME; the user track scan's shows for at least USER_TRACK_SCAN_MIN_TIME
#define UNBOUND_WARNING_TIME 7000
#define UNBOUND_WARNING_MIN_TIME 1000
#define USER_TRACK_SCAN_MIN_TIME 3000

// the front end's "none" (as MenuSystem.h's MENU_NONE, which m_field30 holds with no CMenuSystem menu open): no language
// yet (m_previousLanguage, so that HasLanguageChanged reports a change), and no screen or option seen yet (the statics
// that remember the last one)
#define FRONTEND_NONE (-99)

// SwitchToNewScreen's screen for going back: the current screen's parent (aScreens's m_nParentScreen)
#define SCREEN_GO_BACK (-2)

// m_ControlMethod's values; the menu shows the default (anything else) as the mouse
#define CONTROL_METHOD_MOUSE_KEYBOARD 0
#define CONTROL_METHOD_JOYPAD 1

// m_field24's values, the radar's mode (MENUOPT_RADAR_MODE cycles through them): the map and blips, the blips only, off
#define RADAR_MODE_MAP_AND_BLIPS 0
#define RADAR_MODE_BLIPS_ONLY 1
#define RADAR_MODE_OFF 2

// the settings' ranges. The brightness (m_field3c) runs from 0 to BRIGHTNESS_MAX in steps of BRIGHTNESS_STEP, and the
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
#define LOD_RANGE 0.875f // LOD_MAX - LOD_MIN, which the slider divides by
#define MOUSE_ACCEL_NUM_STEPS 15.0f

// the settings' defaults (SetDefaultPreferences): the brightness and its gamma (BRIGHTNESS_DEFAULT /
// BRIGHTNESS_GAMMA_SCALE), the draw distance and the mouse's speed
#define BRIGHTNESS_DEFAULT 256
#define GAMMA_DEFAULT 0.5f
#define LOD_DEFAULT 1.2f
#define MOUSE_ACCEL_DEFAULT 0.0025f

// the map's legend groups (m_field45), which the legend's menu on the map switches on and off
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
// ProcessStreaming streams the map's sections (RADAR_NUM_TILES each way) in the window or within this many of it
#define MAP_STREAM_MARGIN 3.0f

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

// the full map waits this long after the menu opens, with a message
#define MAP_SHOW_DELAY 400

// the settings file (gta_sa.set, SaveSettings and LoadSettings): three check bytes spread through it, which
// LoadSettings tests before taking the settings
#define SETTINGS_CHECK1 0x54
#define SETTINGS_CHECK2 0x1d
#define SETTINGS_CHECK3 0x5f

// the anti-aliasing setting's highest level (m_PrefsAntiAliasingDisp, 1 for none), if the card has that many
#define ANTIALIASING_MAX_LEVEL 4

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
#define REDEFINE_NO_ACTION (-1)
#define REDEFINE_COMBO (-2)

// the redefine screen's up and down keys and the menus' left and right keys repeat at most every this many ms
#define MENU_KEY_REPEAT_TIME 200

// the height below an entry's y over which the mouse picks it
#define MENU_OPTION_HOVER_HEIGHT 26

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

// the _padNN members are bytes nothing declares yet
class CMenuManager
{
public:
    bool m_field0;  // reserved legacy frontend state
    float m_field4; // reserved legacy frontend state; stats scrolling removed
    bool m_PrefsUseVibration;
    // MENUOPT_HUD_MODE toggles it and CHud::Draw tests it
    uint8 m_PrefsDisplayHud; // saved with the settings
    int32 m_field24;         // saved with the settings; MENUOPT_RADAR_MODE cycles it through 0-2
    uint8 _pad28[0x2c - 0x28];
    int32 m_field2c; // a blip, which DoSettingsBeforeStartingAGame clears (waypoint blip)
    int8 m_field30;  // a CMenuSystem menu, MENU_NONE for none (SwitchMenuOnAndOff)
    // MENUOPT_ONOFF_CONTDISPLAY toggles it and the constructor clears it
    bool m_DisplayControllerOnFoot;
    bool m_field32;              // MENUOPT_RESUME sets it
    bool m_field33;              // CGame::InitAfterLostFocus sets it
    bool bPauseWhenInWidescreen; // lets the pause menu open while the camera is in widescreen (SwitchMenuOnAndOff)
    int32 m_KeyPressedCode;
    int32 m_field3c; // the brightness, as CTimeCycle::CalcColoursForPoint reads it; LoadSettings sets
                     // the gamma to it / 512
    float m_PrefsLOD;
    uint8 m_PrefsShowSubtitles;
    bool m_field45[NUM_MAP_LEGEND_GROUPS]; // the legend's groups, which SetDefaultPreferences sets in a loop:
                                           // CRadar::DisplayThisBlip reads 0, 1 and 3, CRadar::DrawCoordBlip 2 (normal
                                           // blips on the frontend map) and CRadar::DrawRadarGangOverlay 4
    // MENUOPT_ONOFF_LEGEND toggles it, SetDefaultPreferences clears it after m_PrefsUseWideScreen
    uint8 m_PrefsShowLegend;    // saved with the settings
    uint8 m_PrefsUseWideScreen; // an eAspectRatioSetting
    uint8 m_PrefsFrameLimiter;  // a FRAME_LIMITER_*
    uint8 m_PrefsAutoRetune;
    int8 m_PrefsSfxVolume;
    int8 m_PrefsMusicVolume;
    uint8 m_PrefsUseBass;
    int8 m_PrefsRadioStation;
    int32 CurrentOption;
    bool ExitToOS;
    bool DisplayingMap;
    bool m_field5a;
    bool m_field5b; // what Process passes ProcessStreaming
    bool m_field5c; // CGame::InitAfterLostFocus reads it
    bool m_field5d; // was the restart request, unused (SA-MP still writes it)
    int8 m_field5e; // was WinMain's state after a restart, unused (SA-MP still writes it)
    bool m_field5f; // was the script save-menu request, unused
    float NEW_MAP_SCALE;
    float MAP_OFFSET_X;
    float MAP_OFFSET_Y;
    float m_field70; // the player's position, set with MAP_OFFSET_X by CRadar::SetMapCentreToPlayerCoords
    float m_field74;
    // InOptionsMenu: DrawStandardMenus tests it with SCR_MAP, the current option and the warning screens.
    bool InOptionsMenu;            // CRadar::LimitToMap reads it
    int32 m_PrefsKeyboardLanguage; // a LANGUAGE
    int8 m_PrefsLanguage;          // SetFontScaleLang reads it
    int8 m_previousLanguage;
    bool LoadedLanguage;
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
    int32 m_PrefsAntiAliasing;
    int32 m_PrefsAntiAliasingDisp;
    int8 m_ControlMethod; // 0 mouse and keyboard, 1 joypad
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
    void* m_fieldec; // CheckRedefineControlInput tests it with pControlEdit
private:
    int32* pControlEdit;

public:
    bool m_fieldf4; // Initialise only goes back to the first screen when it's clear
private:
    CSprite2d FrontEndSprites[SPRITEI_MAX_NUM];
    bool TexturesLoaded;
    int8 CurrentScreen;
    int8 PreviousScreen;

public:
    bool m_field1ade; // LoadSettings sets it
private:
    eMouseButtons MouseButtonJustClicked;
    eJOY_BUTTONS JoyButtonJustClicked;

public:
    bool m_field1ae8; // set when the action being defined is a button combination
private:
    bool MenuIsAbleToQuit;
    int8 DisplayWarningScreenForUnboundControls;
    bool DisplayWarningScreenForUserTrackScanning;
    int32 DefaultsFadeCounter;
    bool key_pressed[5];
    int32 oldMousePosX;
    int32 oldMousePosY;
    int32 MouseInBounds;
    int32 CurrentMouseOption;
    bool m_bJustEnteredOption;
    bool m_EditingControlOptions;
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
    // mod loader: an entry the cursor passes over, not drawn: MENUOPT_SKIP or one the mod loader hides
    bool IsOptionSkipped(int32 option);
    void SaveSettings();
    void LoadSettings();
    void SetDefaultPreferences(int8 ScreenToDefault);
    bool CheckFrontEndUpInput();
    bool CheckFrontEndDownInput();
    bool CheckFrontEndLeftInput();
    bool CheckFrontEndRightInput();
    bool CheckRedefineControlInput();
    bool ProcessPCMenuOptions(int8 LeftRight, bool EnterMenuOption);
    void DrawControllerSetupScreen();
    void DrawContollerScreenExtraText(int StartingYPos);
    void DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen);
    void CheckCodesForControls(int WhereInputHasCameFrom);
    void RedefineScreenUserInput(bool* EnterMenuOption, bool* GoBackOneMenu);
    void CentreMousePointer();
    void SetHelperText(int helper_type);
    void ResetHelperText();
    void DisplayHelperText(const char* passedHelper);
    bool CheckHover(int32 bleft, int32 bright, int32 btop, int32 bbottom);
    void DrawQuitGameScreen();
    bool IsField5cSet()
    {
        return m_field5c ? true : false;
    }
    bool IsOnMapScreen();
};

extern CMenuManager FrontEndMenuManager;
// Frontend.cpp's
extern bool gbModelViewer;
