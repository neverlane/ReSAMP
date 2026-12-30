#pragma once

#include "../Core/_types.h"

class CSprite2d;

enum
{
    HUD_FIST,
    HUD_STANDARD_CROSSHAIR,
    HUD_ROCKET_CROSSHAIR,
    HUD_RADAR_DISC,
    HUD_AVIATION_RADAR,
    HUD_SKIP_TRIP,
    HUD_END,
};

typedef struct sFilename
{
    const char* pBitmapFileName;
    const char* pMaskFileName;
} sFilename;

typedef enum
{
    DS_WANTED,
    DS_ENERGY_LOST,
    DS_DISPLAY_SCORE,
    DS_WEAPON,
} DRAW_FADE_STATE;

#define HUD_FLASH_ARMOUR 3
#define HUD_FLASH_HEALTH 4
#define HUD_FLASH_RADAR 8
#define HUD_FLASH_BREATH 10

// The HUD items' places and sizes on the 640 x 448 screen that SCREEN_SCALE_X and SCREEN_SCALE_Y scale from, the x's
// measured from the screen's right edge
#define HUD_RIGHT_MARGIN 32.0f            // the clock's, the money's and the weapon icon's right edge
#define HUD_CLOCK_Y 22.0f
#define HUD_MONEY_Y 89.0f
#define HUD_NUMBERS_SCALE_X 0.55f            // the clock's and the money's font scale
#define HUD_NUMBERS_SCALE_Y 1.1f
#define HUD_HEALTH_X 141.0f
#define HUD_HEALTH_Y 77.0f
#define HUD_ARMOUR_X 94.0f
#define HUD_ARMOUR_Y 48.0f
#define HUD_BREATH_X 94.0f
#define HUD_BREATH_Y 62.0f
#define HUD_HEALTH_BAR_WIDTH 109.0f            // at the default maximum health
#define HUD_ARMOUR_BAR_WIDTH 62.0f
#define HUD_BREATH_BAR_WIDTH 62.0f
#define HUD_BAR_HEIGHT 9.0f            // the health, armour and breath bars'
#define HUD_WEAPON_Y 20.0f             // the weapon icon's top
#define HUD_WEAPON_ICON_WIDTH 47.0f
#define HUD_WEAPON_ICON_HEIGHT 58.0f
#define HUD_AMMO_Y_OFFSET 43.0f            // the ammo count, below the weapon icon's top
#define HUD_WANTED_X 29.0f
#define HUD_WANTED_Y 114.0f
#define HUD_WANTED_STAR_SPACING 18.0f
#define HUD_WANTED_SCALE_X 0.605f
#define HUD_WANTED_SCALE_Y 1.21f
#define HUD_NUM_WANTED_STARS 6

// the health bar flashes below this much health, and the breath bar stays this long (ms) after the breath is last used
#define HUD_HEALTH_FLASH_LEVEL 10
#define HUD_BREATH_LINGER_TIME 500
#define HUD_MAX_AMMO_SHOWN 9999            // the ammo counts shown at most; a count at the cap is infinite ammo and isn't shown

// DrawFadeState's timings, in milliseconds: an item fades in over HUD_FADE_TIME, stays HUD_SHOW_TIME, and fades out from
// HUD_FADE_OUT_START (held at full alpha until it's below HUD_FADE_TIME)
#define HUD_FADE_TIME 1000.0f
#define HUD_SHOW_TIME 10000.0f
#define HUD_FADE_OUT_START 3000

// the help box: top left, its default width (scripts change it), fade time (ms, at twice the speed), how long it
// stays (its lines plus HUD_HELP_EXTRA_SECONDS, or HUD_HELP_QUICK_TIME ms for a quick one)
#define HUD_HELP_BOX_X 34.0f
#define HUD_HELP_BOX_Y 28.0f
#define HUD_HELP_BOX_WIDTH 200.0f
#define HUD_HELP_BOX_OFFSET_SCALE 0.6f
#define HUD_HELP_BOX_MARGIN 4.0f
#define HUD_HELP_WIDESCREEN_DROP 56
#define HUD_HELP_ALPHA 200.0f
#define HUD_HELP_FADE_TIME 600
#define HUD_HELP_EXTRA_SECONDS 3
#define HUD_HELP_QUICK_TIME 3000.0f
#define HUD_HELP_SCALE_X 0.52f
#define HUD_HELP_SCALE_Y 1.1f

class CHud
{
public:
    CHud();
    enum
    {
        ZONE_OFF,
        ZONE_ON,
        ZONE_FADEIN,
        ZONE_FADEOUT,
        ZONE_FADEOUT_NEW_WAITING,
        ZONE_FORCE_ON,
    };

    static void Shutdown();
    static void ReInitialise();
    static void GetRidOfAllHudMessages(bool bIgnoreMissionTitle);
    static float GetYPosBasedOnHealth(float initial_pos, int8 adjuster);
    static void SetZoneName(char* pZoneName);
    static void SetHelpMessage(const char* pString, bool bQuick, bool bPermanent);
    static void SetHelpMessageWithNumber(char* pText, int32 Number, bool bQuick, bool bPermanent);
    static bool HelpMessageShown();
    static void SetMessage(char* pMessage);
    static void SetBigMessage(char* pMessage, uint16 Row);
    static void ResetWastedText();
    static void PrintArmour(int32 x, int32 y);
    static void PrintBreath(int32 x, int32 y);
    static void PrintHealth(int32 x, int32 y);
    static void DrawWeaponAmmo(int32 x, int32 y, float fAlpha);
    static void Initialise();
    static void InitialiseFont();
    static void BeforeRender();            // once a frame, before anything is drawn: copies what it shows of the player, his vehicle and the camera
    static void Draw();
    static float DrawFadeState(DRAW_FADE_STATE flag, rw::bool32 change);
    static void DrawAfterFade();
    static void DrawCrossHairs();
    static void DrawAreaName();
    static void DrawMissionTimers();
    static void DrawRadar();            // after CRadar::BeforeRender, with the states Draw begins with. leaves those of SetStatesAfterRadar
    static bool IsRadarDrawn();
    static void SetStatesBefore();
    static void SetStatesAfterRadar();
    static void DrawHelpText();
    static void DrawScriptText(bool bBeforeFade);
    static void DrawSubtitles();
    static void DrawSuccessFailedMessage();
    static void DrawBustedWastedMessage();
    static void DrawOddJobMessage(bool bBeforeFade);
    static void DrawMissionTitle();
    static void DrawPlayerInfo();
    static void DrawWanted();
    static void DrawWeaponIcon(int32 x, int32 y, float fAlpha);

    static char* m_pZoneName;
    static char* m_pLastZoneName;
    static char* m_ZoneToPrint;
    static char m_Message[400];
    static char m_BigMessage[7][128];
    static int32 m_ZoneNameTimer;
    static int32 m_ZoneFadeTimer;
    static int32 m_ZoneState;
    static bool m_Wants_To_Draw_Hud;
    static bool m_Wants_To_Draw_3dMarkers;
    static int16 m_ItemToFlash;
    static int32 m_LastTimeEnergyLost;
    static int32 m_EnergyLostTimer;
    static int32 m_EnergyLostFadeTimer;
    static int32 m_EnergyLostState;
    static int32 m_LastDisplayScore;
    static int32 m_DisplayScoreTimer;
    static int32 m_DisplayScoreFadeTimer;
    static int32 m_DisplayScoreState;
    static int32 m_LastWanted;
    static int32 m_WantedTimer;
    static int32 m_WantedFadeTimer;
    static int32 m_WantedState;
    static int32 m_LastWeapon;
    static int32 m_WeaponTimer;
    static int32 m_WeaponFadeTimer;
    static int32 m_WeaponState;
    static int32 m_ClockState;
    static uint32 m_LastBreathTime;
    static CSprite2d Sprites[HUD_END];
    static bool bScriptDontDisplayRadar;
    static bool bScriptForceDisplayWithCounters;
    static bool bScriptDontDisplayAreaName;

    static char m_HelpMessage[400];
    static char m_LastHelpMessage[400];
    static char m_HelpMessageToPrint[400];
    static int32 m_HelpMessageState;
    static int32 m_HelpMessageTimer;
    static int32 m_HelpMessageQuick;
    static bool m_HelpMessageSound;
    static bool m_HelpMessagePermanence;
    static float m_HelpMessageDisplayTime;
    static float m_HelpBoxWidth;
};
