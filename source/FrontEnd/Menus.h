// the menu screens' table (aScreens)
#pragma once

#include "../Core/_types.h"

// the menu screens, aScreens's indices
enum
{
    SCR_AUDIO,
    SCR_DISPLAY,
    SCR_MAP,
    SCR_DEFAULT_DISPLAY,
    SCR_DEFAULT_AUDIO,
    SCR_DEFAULT_CONTROLS,
    SCR_AUDIO_MP3,
    SCR_DISPLAY_ADVANCED,
    SCR_LANGUAGE,
    SCR_OPTIONS,
    SCR_QUIT,
    SCR_CONTROLLER_CONFIG_PC,
    SCR_REDEFINE_CHOICE, // on foot or in a car
    SCR_CONTROLLER_REDEFINE,
    SCR_CONTROLLER_MOUSESETTINGS,
    SCR_CONTROLLER_JOYPADSETTINGS,
    SCR_PAUSEMENU,
    SCR_MAIN,
    SCR_QUITTING_TO_OS,
    // mod loader: its menu (ModLoaderMenu.cpp)
    SCR_ML_MAIN,
    SCR_ML_MODS,
    SCR_ML_MOD,
};

// a menu screen's entries and the length of a screen's title and entry GXT key
#define NUM_MENU_ENTRIES 12
#define MENU_TEXT_KEY_LENGTH 8

// an entry's alignment (sMenuEntry's m_Unknown10[0]): DrawStandardMenus draws it left-aligned, right-aligned or, for
// anything else, centred (the table's centred entries have 3)
#define MENU_ALIGN_LEFT 1
#define MENU_ALIGN_RIGHT 2
#define MENU_ALIGN_CENTRE 3

struct sMenuEntry
{
    uint8 m_nAction;                     // what selecting it does
    char m_szName[MENU_TEXT_KEY_LENGTH]; // GXT key of its text
    int8 m_nTextType;                    // signed on PC: ProcessUserInput's slot test is a signed compare
    int8 m_nTargetMenu;                  // the screen it leads to
    uint8 m_Unknown11;
    int16 m_nX;
    int16 m_nY;
    int8 m_Unknown10[2];
};

typedef struct
{
    char m_szTitle[MENU_TEXT_KEY_LENGTH];
    int8 m_nParentScreen;
    int8 m_nParentOption;
    sMenuEntry m_aEntries[NUM_MENU_ENTRIES];
} sMenuScreen;

// what a menu entry does (sMenuEntry's m_nAction, ProcessPCMenuOptions)
enum
{
    MENUOPT_NONE,
    MENU_SUBTITLE,
    MENUOPT_BACK,
    MENUOPT_YES,
    MENUOPT_NO,
    MENUOPT_JUMP,
    MENUOPT_SCAN,
    MENUOPT_JUMP_MOUSEJOYPAD,
    MENUOPT_JUMP_CONTROLS_FOOT,
    MENUOPT_JUMP_CONTROLS_CAR,
    MENUOPT_SKIP,
    MENUOPT_ONOFF_INVERT_CONTROLS,
    MENUOPT_ONOFF_CONTDISPLAY,
    MENUOPT_ONOFF_FRAME,
    MENUOPT_ONOFF_SUBTITLES,
    MENUOPT_ONOFF_WIDESCREEN,
    MENUOPT_SLIDER_BRIGHTNESS,
    MENUOPT_SLIDER_MUSICVOLUME,
    MENUOPT_SLIDER_SFXVOLUME,
    MENUOPT_ONOFF_BASS,
    MENUOPT_AUTO_RETUNE,
    MENUOPT_CHANNEL,
    MENUOPT_ONOFF_LEGEND,
    MENUOPT_RADAR_MODE,
    MENUOPT_HUD_MODE,
    MENUOPT_LANGUAGE,
    MENUOPT_LANGUAGE_ENGLISH,
    MENUOPT_LANGUAGE_FRENCH,
    MENUOPT_LANGUAGE_GERMAN,
    MENUOPT_LANGUAGE_ITALIAN,
    MENUOPT_LANGUAGE_SPANISH,
    MENUOPT_FX_QUALITY,
    MENUOPT_ONOFF_MIPMAP,
    MENUOPT_ANTIALIASING,
    MENUOPT_CONTROL_CONFIGURATOR,
    MENUOPT_ONOFF_MS_Y_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_X_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION,
    MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION,
    MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION,
    MENUOPT_QUITGAME,
    MENUOPT_RESUME,
    MENUOPT_NOSELECTED,
    MENUOPT_RESOLUTION,
    MENUOPT_DEFAULT,
    MENUOPT_CONTROLMETHOD,
    MENUOPT_MOUSE_STEERING,
    MENUOPT_MOUSE_FLYING,
    MENUOPT_SLIDER_LOD,
    MENUOPT_SLIDER_MS_SPD_HORIZONTAL,
    MENUOPT_PLAY_MODE,
    MENUOPT_ONOFF_MP3_MEDIA_SCAN,
    MENUOPT_ONOFF_GALLERY,
    // mod loader: its menu's entries, CModLoaderMenu does them
    MENUOPT_ML_ENABLE_LOG,
    MENUOPT_ML_LOG_FLUSH,
    MENUOPT_ML_LOG_SIZE,
    MENUOPT_ML_REFRESH,
    MENUOPT_ML_AUTO_REFRESH,
    MENUOPT_ML_MODS,
    MENUOPT_ML_MOD,
    MENUOPT_ML_PREV,
    MENUOPT_ML_NEXT,
    MENUOPT_ML_MOD_ENABLED,
    MENUOPT_ML_MOD_PRIORITY,
};

// what a menu entry shows (sMenuEntry's m_nTextType)
enum
{
    TI_STRING,
    TI_MOUSEJOYPAD,
    TI_ENTER,
    TI_OPTION,
};

extern "C" sMenuScreen aScreens[];
