#include "Hud.h"

#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Core/KeyGen.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../GUI/Gui.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Wanted.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Font.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/Sprite2d.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Game.h"
#include "../World/Garages.h"
#include "../World/Scene/Frame.h"
#include "../World/Scene/FrameView.h"
#include "../World/Weather/Clock.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Frontend.h"
#include "HudColour.h"
#include "MenuSystem.h"
#include "Messages.h"
#include "OnscreenTimer.h"
#include "Radar.h"
#include "Text.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CSprite2d CHud::Sprites[HUD_END];
int16 OddJob2On;
int16 CHud::m_ItemToFlash;
char* CHud::m_pZoneName;
char* CHud::m_pLastZoneName;
char* CHud::m_ZoneToPrint;
char CHud::m_Message[400];
char CHud::m_BigMessage[NUM_BIG_MESSAGE_ROWS][128];
char LastBigMessage[NUM_BIG_MESSAGE_ROWS][128];
int32 CHud::m_ZoneNameTimer;
int32 CHud::m_ZoneFadeTimer;
int32 CHud::m_ZoneState;
bool CHud::m_Wants_To_Draw_Hud;
bool CHud::m_Wants_To_Draw_3dMarkers;
int32 CHud::m_LastTimeEnergyLost;
int32 CHud::m_EnergyLostTimer;
int32 CHud::m_EnergyLostFadeTimer;
int32 CHud::m_EnergyLostState;
int32 CHud::m_LastDisplayScore;
int32 CHud::m_DisplayScoreTimer;
int32 CHud::m_DisplayScoreFadeTimer;
int32 CHud::m_DisplayScoreState;
int32 CHud::m_LastWanted;
int32 CHud::m_WantedTimer;
int32 CHud::m_WantedFadeTimer;
int32 CHud::m_WantedState;
int32 CHud::m_LastWeapon;
int32 CHud::m_WeaponTimer;
int32 CHud::m_WeaponFadeTimer;
int32 CHud::m_WeaponState;
int32 CHud::m_ClockState;
uint32 CHud::m_LastBreathTime;
bool CHud::bScriptDontDisplayRadar;
bool CHud::bScriptDontDisplayAreaName;
bool CHud::bScriptForceDisplayWithCounters;
char CHud::m_HelpMessage[400];
char CHud::m_LastHelpMessage[400];
char CHud::m_HelpMessageToPrint[400];
int32 CHud::m_HelpMessageState;
int32 CHud::m_HelpMessageTimer;
int32 CHud::m_HelpMessageQuick;
bool CHud::m_HelpMessageSound;
bool CHud::m_HelpMessagePermanence;
float CHud::m_HelpMessageDisplayTime = 1.0f;
float CHud::m_HelpBoxWidth = HUD_HELP_BOX_WIDTH;
float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];
float BigMessageX[NUM_BIG_MESSAGE_ROWS];
float BigMessageAlpha[NUM_BIG_MESSAGE_ROWS];
int16 OddJob2Timer;
float OddJob2XOffset;
float OddJob2OffTimer;

// what the hud shows of the game, taken by BeforeRender
static struct
{
    uint32 nTime;
    uint32 nTimeElapsed;
    uint32 nRealFrameCounter30;
    float fTimeStep;
    float fTimeStepRatio30;
    bool bUserPause;

    bool bTakePhoto;
    bool bWideScreen;
    bool bFading;
    bool bDarkScreen;
    bool bEnterExit;            // on the way through a door
    bool bRadar;

    float fHealth;
    float fMaxHealth;
    float fMaxHealthLimit;
    float fArmour;
    float fMaxArmour;
    float fBreath;
    float fMaxBreath;
    bool bUnderwater;
    int32 nLastTimeEnergyLost;
    int32 nDisplayScore;
    int32 nWantedLevel;
    float fHeight;

    eWeaponType weaponType;
    int32 nAmmo;
    int32 nAmmoInClip;
    int32 nClipSize;

    bool bFirstPersonCrossHair;
    bool bExtraCrossHair;
    float fAimRadius;            // of the third person's crosshair

    bool bInPlane;               // not the Vortex
    bool bInAircraft;            // nor there
    bool bNoAreaName;            // any plane or helicopter
    float fRoll;
} s_drawn;

static sFilename WeaponFilenames[] = {
    {"fist", "fistm"}, {"siteM16", "siteM16m"}, {"siterocket", "siterocketm"}, {"radardisc", "radardiscA"}, {"radarRingPlane", "radarRingPlaneA"}, {"SkipIcon", "SkipIconA"},
};

void CHud::InitialiseFont()
{
    CFontTokenColours Colours;
    Colours.Red = HudColour.GetRGBA(HUD_COLOUR_RED);
    Colours.Green = HudColour.GetRGBA(HUD_COLOUR_GREEN);
    Colours.Blue = HudColour.GetRGBA(HUD_COLOUR_DARKBLUE);
    Colours.White = HudColour.GetRGBA(HUD_COLOUR_WHITE);
    Colours.Yellow = HudColour.GetRGBA(HUD_COLOUR_LIGHTYELLOW);
    Colours.Purple = HudColour.GetRGBA(HUD_COLOUR_PURPLE);
    Colours.Black = HudColour.GetRGBA(HUD_COLOUR_BLACK);

    CFont::Initialise(CModData::GetPath("DATA\\FONTS.DAT"), Colours, CMessages::InsertPlayerControlKeysInString);
}

void CHud::Initialise()
{
    int32 hudTxdId;
    hudTxdId = CTxdStore::AddTxdSlot("hud");
    CTxdStore::LoadTxd(hudTxdId, "MODELS\\HUD.TXD");
    CTxdStore::AddRef(hudTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(hudTxdId);

    for (uint8 Counter = 0; Counter < 6; Counter++)
    {
        Sprites[Counter].SetTexture(WeaponFilenames[Counter].pBitmapFileName, WeaponFilenames[Counter].pMaskFileName);
    }

    CTxdStore::PopCurrentTxd();
    ReInitialise();
}

void CHud::Shutdown()
{
    int32 hudTxdId;
    int32 i;

    for (i = 0; i < HUD_END; i++)
        Sprites[i].Delete();

    hudTxdId = CTxdStore::FindTxdSlot("hud");
    CTxdStore::RemoveTxdSlot(hudTxdId);
}

void CHud::ReInitialise()
{
    int32 Counter;

    m_Wants_To_Draw_Hud = true;
    m_Wants_To_Draw_3dMarkers = true;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_pLastZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    memset(m_Message, 0, sizeof(m_Message));
    memset(m_BigMessage, 0, sizeof(m_BigMessage));

    for (Counter = 0; Counter < NUM_BIG_MESSAGE_ROWS; Counter++)
        BigMessageInUse[Counter] = 0.0f;

    memset(m_HelpMessage, 0, sizeof(m_HelpMessage));
    memset(m_LastHelpMessage, 0, sizeof(m_LastHelpMessage));
    memset(m_HelpMessageToPrint, 0, sizeof(m_HelpMessageToPrint));
    m_HelpMessageState = ZONE_OFF;
    m_HelpMessageTimer = 0;
    m_HelpMessageQuick = 0;
    m_HelpMessageSound = false;
    m_HelpMessagePermanence = false;
    m_HelpMessageDisplayTime = 1.0f;
    m_HelpBoxWidth = HUD_HELP_BOX_WIDTH;

    bScriptDontDisplayRadar = false;
    bScriptDontDisplayAreaName = false;
    bScriptForceDisplayWithCounters = false;
    m_ItemToFlash = -1;

    OddJob2On = 0;
    OddJob2Timer = 0;
    OddJob2XOffset = 0.0f;
    OddJob2OffTimer = 0.0f;

    m_LastTimeEnergyLost = CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost;
    m_EnergyLostTimer = 0;
    m_EnergyLostFadeTimer = 0;
    m_EnergyLostState = ZONE_FORCE_ON;
    m_LastDisplayScore = CWorld::Players[CWorld::PlayerInFocus].DisplayScore;
    m_DisplayScoreTimer = 0;
    m_DisplayScoreFadeTimer = 0;
    m_DisplayScoreState = ZONE_FORCE_ON;
    m_LastWanted = 0;
    m_WantedTimer = 0;
    m_WantedFadeTimer = 0;
    m_WantedState = ZONE_FORCE_ON;
    m_LastWeapon = 0;
    m_WeaponTimer = 0;
    m_WeaponFadeTimer = 0;
    m_WeaponState = ZONE_FORCE_ON;
    m_ClockState = 1;
    m_LastBreathTime = 0;
}

void CHud::GetRidOfAllHudMessages(bool bIgnoreMissionTitle)
{
    int32 Counter, Counter2;

    m_ZoneNameTimer = 0;
    m_pZoneName = NULL;
    m_ZoneState = ZONE_OFF;

    for (Counter = 0; Counter < 400; Counter++)
        m_Message[Counter] = 0;

    for (Counter = 0; Counter < NUM_BIG_MESSAGE_ROWS; Counter++)
    {
        if (BigMessageInUse[Counter] == 0.0f && (!bIgnoreMissionTitle || (Counter != BIG_MESSAGE_TITLE && Counter != BIG_MESSAGE_5)))
        {
            for (Counter2 = 0; Counter2 < 128; Counter2++)
                m_BigMessage[Counter][Counter2] = 0;
        }
    }
}

float CHud::GetYPosBasedOnHealth(float initial_pos, int8 adjuster)
{
    float y_position = initial_pos;

    if (s_drawn.fMaxHealth < 101.0f)
        y_position -= adjuster * HUD_SCALE_Y(1.0f);

    return y_position;
}

void CHud::SetZoneName(char* pZoneName)
{
    // the same name shows again once the last one is gone
    if (m_ZoneState == ZONE_OFF)
        m_pLastZoneName = NULL;
    m_pZoneName = pZoneName;
}

bool CHud::HelpMessageShown()
{
    return m_HelpMessageState != ZONE_OFF;
}

void CHud::SetHelpMessage(const char* pString, bool bQuick, bool bPermanent)
{
    if (m_BigMessage[BIG_MESSAGE_5][0])
        return;

    memset(m_HelpMessageToPrint, 0, sizeof(m_HelpMessageToPrint));
    memset(m_LastHelpMessage, 0, sizeof(m_LastHelpMessage));
    memset(m_HelpMessage, 0, sizeof(m_HelpMessage));

    if (pString)
    {
        CMessages::GxtStringCopy(m_HelpMessage, (char*)pString, sizeof(m_HelpMessage));
        CMessages::InsertPlayerControlKeysInString(m_HelpMessage);
    }

    if (bPermanent)
    {
        m_HelpMessageState = ZONE_ON;
        CMessages::GxtStringCopy(m_HelpMessageToPrint, m_HelpMessage, sizeof(m_HelpMessageToPrint));
        CMessages::GxtStringCopy(m_LastHelpMessage, m_HelpMessage, sizeof(m_LastHelpMessage));
    }
    else
        m_HelpMessageState = ZONE_OFF;

    m_HelpMessagePermanence = bPermanent;
    m_HelpMessageSound = bQuick;
}

void CHud::SetHelpMessageWithNumber(char* pText, int32 Number, bool bQuick, bool bPermanent)
{
    char String[800];

    if (m_BigMessage[BIG_MESSAGE_5][0] || !pText)
        return;

    CMessages::InsertNumberInString(pText, Number, -1, -1, -1, -1, -1, String);
    SetHelpMessage(String, bQuick, bPermanent);
}

// a help message began to show, BeforeRender makes its sound
static bool s_bHelpSound;

void CHud::DrawHelpText()
{
    if (!m_HelpMessage[0])
        return;

    if (!CMessages::GxtStringCompare(m_HelpMessage, m_LastHelpMessage, sizeof(m_HelpMessage)))
    {
        if (m_HelpMessageState == ZONE_OFF)
        {
            m_HelpMessageState = ZONE_FADEIN;
            m_HelpMessageQuick = 0;
            m_HelpMessageTimer = 0;
            CMessages::GxtStringCopy(m_HelpMessageToPrint, m_HelpMessage, sizeof(m_HelpMessageToPrint));
            FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(HUD_HELP_SCALE_X), HUD_SCALE_Y(HUD_HELP_SCALE_Y));
            CFont::SetOrientation(FO_LEFT);
            CFont::SetJustify(false);
            CFont::SetWrapx(HUD_SCALE_X(HUD_HELP_BOX_X) + HUD_SCALE_X(m_HelpBoxWidth - HUD_HELP_BOX_MARGIN));
            CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
            CFont::SetBackground(true, true);
            CFont::SetDropShadowPosition(0);
            m_HelpMessageDisplayTime = CFont::GetNumberLines(HUD_SCALE_X(HUD_HELP_BOX_X), HUD_SCALE_Y(HUD_HELP_BOX_Y), m_HelpMessageToPrint) + HUD_HELP_EXTRA_SECONDS;
            CFont::SetWrapx(RsGlobal.screenWidth);
            s_bHelpSound = true;
        }
        else
        {
            m_HelpMessageState = ZONE_FADEOUT_NEW_WAITING;
            m_HelpMessageQuick = 0;
        }

        CMessages::GxtStringCopy(m_LastHelpMessage, m_HelpMessage, sizeof(m_LastHelpMessage));
    }

    float fAlpha = HUD_HELP_ALPHA;

    switch (m_HelpMessageState)
    {
        case ZONE_OFF:
            return;
        case ZONE_FADEIN:
            if (!s_drawn.bWideScreen)
            {
                m_HelpMessageTimer += 2 * s_drawn.nTimeElapsed;
                if (m_HelpMessageTimer > HUD_HELP_FADE_TIME)
                {
                    m_HelpMessageTimer = HUD_HELP_FADE_TIME;
                    m_HelpMessageState = ZONE_ON;
                }
                fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / (float)HUD_HELP_FADE_TIME);
            }
            break;
        case ZONE_FADEOUT:
            m_HelpMessageTimer -= 2 * s_drawn.nTimeElapsed;
            if (m_HelpMessageTimer < 0 || s_drawn.bWideScreen)
            {
                m_HelpMessageTimer = 0;
                m_HelpMessageState = ZONE_OFF;
            }
            fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / (float)HUD_HELP_FADE_TIME);
            break;
        case ZONE_FADEOUT_NEW_WAITING:
            m_HelpMessageTimer -= 2 * s_drawn.nTimeElapsed;
            if (m_HelpMessageTimer < 0)
            {
                m_HelpMessageTimer = 0;
                m_HelpMessageState = ZONE_FADEIN;
                CMessages::GxtStringCopy(m_HelpMessageToPrint, m_LastHelpMessage, sizeof(m_HelpMessageToPrint));
            }
            fAlpha = HUD_HELP_ALPHA * (m_HelpMessageTimer / (float)HUD_HELP_FADE_TIME);
            break;
        case ZONE_ON:
            m_HelpMessageTimer = HUD_HELP_FADE_TIME;
            if (!m_HelpMessagePermanence && (m_HelpMessageQuick > m_HelpMessageDisplayTime * 1000.0f || (m_HelpMessageSound && m_HelpMessageQuick > HUD_HELP_QUICK_TIME)))
                m_HelpMessageState = ZONE_FADEOUT;
            break;
    }

    m_HelpMessageQuick += s_drawn.nTimeElapsed;

    if (m_BigMessage[BIG_MESSAGE_5][0])
        return;

    uint8 nWideScreenOffset = s_drawn.bWideScreen ? HUD_HELP_WIDESCREEN_DROP : 0;

    CFont::SetAlphaFade(fAlpha);
    CFont::SetProportional(true);
    FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(HUD_HELP_SCALE_X), HUD_SCALE_Y(HUD_HELP_SCALE_Y));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetJustify(false);
    CFont::SetWrapx(HUD_SCALE_X(HUD_HELP_BOX_X) + HUD_SCALE_X(m_HelpBoxWidth - HUD_HELP_BOX_MARGIN));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetBackground(true, true);
    CFont::SetDropShadowPosition(0);
    CFont::SetBackgroundColor(CRGBA(0, 0, 0, fAlpha));
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::PrintString(HUD_SCALE_X(HUD_HELP_BOX_X), HUD_SCALE_Y(HUD_HELP_BOX_Y + nWideScreenOffset * HUD_HELP_BOX_OFFSET_SCALE), m_HelpMessageToPrint);
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetAlphaFade(255.0f);
    CFont::SetBackground(false, false);
}

void CHud::SetMessage(char* pMessage)
{
    uint16 loop = 0;

    if (pMessage)
    {
        while (loop < 400 && pMessage[loop] != 0)
        {
            m_Message[loop] = pMessage[loop];
            loop++;
        }
    }
    else
        m_Message[0] = 0;

    m_Message[loop] = 0;
}

void CHud::SetBigMessage(char* pMessage, uint16 Row)
{
    if (BigMessageInUse[Row] == 0.0f)
    {
        uint16 loop = 0;

        // a changed odd-job message restarts its slide-in
        if (Row == BIG_MESSAGE_6)
        {
            while (loop < 128 && pMessage[loop] != 0)
            {
                if (pMessage[loop] != LastBigMessage[Row][loop])
                {
                    OddJob2OffTimer = 0.0f;
                    OddJob2On = 0;
                }

                m_BigMessage[Row][loop] = pMessage[loop];
                LastBigMessage[Row][loop] = pMessage[loop];
                loop++;
            }
        }
        else
        {
            while (loop < 128 && pMessage[loop] != 0)
            {
                m_BigMessage[Row][loop] = pMessage[loop];
                loop++;
            }

            pMessage[0] = 0;
        }

        m_BigMessage[Row][loop] = 0;
        LastBigMessage[Row][loop] = 0;
    }
}

void CHud::ResetWastedText()
{
    BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
    m_BigMessage[BIG_MESSAGE_WASTED][0] = 0;

    BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
}

void CHud::PrintArmour(int32 x, int32 y)
{
    // the flashes here and below count 30 Hz ticks, to blink at any frame rate as at 30 fps
    if (m_ItemToFlash != HUD_FLASH_ARMOUR || s_drawn.nRealFrameCounter30 & 8)
    {
        if (s_drawn.fArmour > 1.0f)
        {
            CSprite2d::DrawBarChart(x, y, HUD_ARMOUR_BAR_WIDTH * HUD_SCALE_X(1.0f), HUD_BAR_HEIGHT * HUD_SCALE_Y(1.0f), s_drawn.fArmour / s_drawn.fMaxArmour * 100.0f, 0, false,
                                    true, HudColour.GetRGBA(HUD_COLOUR_WHITE), CRGBA(0, 0, 0, 0));
        }
    }
}

void CHud::PrintBreath(int32 x, int32 y)
{
    if (m_ItemToFlash != HUD_FLASH_BREATH || s_drawn.nRealFrameCounter30 & 8)
    {
        float breath = s_drawn.fBreath / s_drawn.fMaxBreath;

        CSprite2d::DrawBarChart(x, y, HUD_BREATH_BAR_WIDTH * HUD_SCALE_X(1.0f), HUD_BAR_HEIGHT * HUD_SCALE_Y(1.0f), breath * 100.0f, 0, false, true,
                                HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE), CRGBA(0, 0, 0, 0));
    }
}

void CHud::PrintHealth(int32 x, int32 y)
{
    if (m_ItemToFlash != HUD_FLASH_HEALTH || s_drawn.nRealFrameCounter30 & 8)
    {
        if ((int16)s_drawn.fHealth >= HUD_HEALTH_FLASH_LEVEL || s_drawn.nRealFrameCounter30 & 8)
        {
            uint16 width = s_drawn.fMaxHealth * HUD_SCALE_X(1.0f) * HUD_HEALTH_BAR_WIDTH / s_drawn.fMaxHealthLimit;
            float health = s_drawn.fHealth * 100.0f / s_drawn.fMaxHealth;

            CSprite2d::DrawBarChart(HUD_HEALTH_BAR_WIDTH * HUD_SCALE_X(1.0f) - width + x, y, width, HUD_BAR_HEIGHT * HUD_SCALE_Y(1.0f), health, 0, false, true,
                                    HudColour.GetRGBA(HUD_COLOUR_RED), CRGBA(0, 0, 0, 0));
        }
    }
}

void CHud::DrawWeaponAmmo(int32 x, int32 y, float fAlpha)
{
    const eWeaponType weaponType = s_drawn.weaponType;
    const int32 nAmmo = s_drawn.nAmmo;
    const int32 nAmmoInClip = s_drawn.nAmmoInClip;
    const int32 nClipSize = s_drawn.nClipSize;

    char ammo[32];
    // "spare-clip" for weapons with a real clip (the flamethrower's in tenths), else the total
    if (nClipSize > 1 && nClipSize < 1000)
    {
        if (weaponType == WEAPONTYPE_FLAMETHROWER)
            StrPrintf(ammo, "%d-%d", MIN(HUD_MAX_AMMO_SHOWN, (nAmmo - nAmmoInClip) / 10), nAmmoInClip / 10);
        else
            StrPrintf(ammo, "%d-%d", MIN(HUD_MAX_AMMO_SHOWN, nAmmo - nAmmoInClip), nAmmoInClip);
    }
    else
    {
        StrPrintf(ammo, "%d", nAmmo);
    }

    AsciiToGxtChar(ammo, gGxtString);

    CFont::SetBackground(false, false);
    CFont::SetScale(0.3f * HUD_SCALE_X(1.0f), 0.7f * HUD_SCALE_Y(1.0f));
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetCentreSize(DEFAULT_SCREEN_WIDTH * HUD_SCALE_X(1.0f));
    CFont::SetProportional(true);
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

    // no count for infinite ammo (9999 or more), or for weapons without ammo
    if (CMaths::Min((float)HUD_MAX_AMMO_SHOWN, nAmmo - nAmmoInClip) != (float)HUD_MAX_AMMO_SHOWN && weaponType != WEAPONTYPE_UNARMED && weaponType != WEAPONTYPE_DETONATOR &&
        (weaponType < WEAPONTYPE_DILDO1 || weaponType >= WEAPONTYPE_GRENADE) && weaponType != WEAPONTYPE_PARACHUTE &&
        CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->GetWeaponFireType() != FIRETYPE_USE && CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot > 1)
    {
        CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, fAlpha));
        CFont::PrintString(x, y, gGxtString);
    }

    CFont::SetEdge(0);
}

static bool IsRadarShown()
{
    if (s_drawn.bTakePhoto || FrontEndMenuManager.m_bWantsToOpenMenu || CHud::bScriptDontDisplayRadar || s_drawn.bWideScreen || GuiHudHidden())
        return false;

    if (s_drawn.bEnterExit)
        return false;

    // the menu's radar mode: 2 is off, 1 the blips only
    if (FrontEndMenuManager.m_PrefsRadarMode == 2)
        return false;

    // flashing
    // 30 Hz ticks, to blink at any frame rate as at 30 fps
    return CHud::m_ItemToFlash != HUD_FLASH_RADAR || (s_drawn.nRealFrameCounter30 & 8);
}

bool CHud::IsRadarDrawn()
{
    return s_drawn.bRadar;
}

static void TakeCrossHair(CPlayerPed* pPlayerPed)
{
    const int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
    const eWeaponType weaponType = pPlayerPed->GetWeapon()->m_eWeaponType;

    if (mode == CCam::MODE_1STPERSON)
    {
        CVehicle* pVehicle = FindPlayerVehicle();
        s_drawn.bFirstPersonCrossHair = pVehicle && (pVehicle->GetModelIndex() == MODEL_HYDRA || pVehicle->GetModelIndex() == MODEL_HUNTER);
    }
    else if (mode == CCam::MODE_SNIPER || mode == CCam::MODE_ROCKETLAUNCHER || mode == CCam::MODE_ROCKETLAUNCHER_HS || mode == CCam::MODE_M16_1STPERSON ||
             mode == CCam::MODE_HELICANNON_1STPERSON || mode == CCam::MODE_CAMERA)
        s_drawn.bFirstPersonCrossHair = !pPlayerPed->GetWeapon()->IsTypeMelee();

    s_drawn.bExtraCrossHair = mode == CCam::MODE_M16_1STPERSON_RUNABOUT || mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
                              mode == CCam::MODE_SNIPER_RUNABOUT;

    if ((mode == CCam::MODE_AIMWEAPON || mode == CCam::MODE_AIMWEAPON_FROMCAR || mode == CCam::MODE_AIMWEAPON_ATTACHED) && !pPlayerPed->GetWeaponLockOnTarget() &&
        pPlayerPed->GetPlayerData()->m_bFreeAiming && (!pPlayerPed->GetPedIntelligence()->GetTaskUseGun() || !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetSkipAim()) &&
        pPlayerPed->GetPedState() != PED_ENTER_CAR && pPlayerPed->GetPedState() != PED_CARJACK &&
        ((weaponType >= WEAPONTYPE_PISTOL && weaponType <= WEAPONTYPE_M4) || weaponType == WEAPONTYPE_TEC9 || weaponType == WEAPONTYPE_COUNTRYRIFLE ||
         weaponType == WEAPONTYPE_MINIGUN || weaponType == WEAPONTYPE_FLAMETHROWER) &&
        (mode != CCam::MODE_AIMWEAPON || TheCamera.m_uiTransitionState == CCamera::TRANS_NONE))
    {
        s_drawn.bExtraCrossHair = true;
        s_drawn.fAimRadius = pPlayerPed->GetWeaponRadiusOnScreen();
    }
}

static void TakePlayer(CPlayerPed* pPlayerPed)
{
    const CPlayerInfo& info = CWorld::Players[CWorld::PlayerInFocus];
    s_drawn.fHealth = pPlayerPed->m_nHealth;
    s_drawn.fMaxHealth = info.MaxHealth;
    s_drawn.fMaxHealthLimit = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH_LIMIT);
    s_drawn.fArmour = pPlayerPed->m_nArmour;
    s_drawn.fMaxArmour = info.MaxArmour;
    s_drawn.fBreath = pPlayerPed->GetPlayerData()->m_fBreath;
    s_drawn.fMaxBreath = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
    s_drawn.bUnderwater =
        pPlayerPed->GetPedIntelligence()->GetTaskSwim() || (pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle &&
                                                            pPlayerPed->m_pMyVehicle->m_nPhysicalFlags.bIsInWater && pPlayerPed->m_pMyVehicle->m_nVehicleFlags.bIsDrowning);
    s_drawn.nLastTimeEnergyLost = info.LastTimeEnergyLost;
    s_drawn.nDisplayScore = info.DisplayScore;
    s_drawn.nWantedLevel = FindPlayerWanted()->GetWantedLevel();
    s_drawn.fHeight = pPlayerPed->GetPosition().z;

    CWeapon* pWeapon = pPlayerPed->GetWeapon();
    s_drawn.weaponType = pWeapon->GetWeaponType();
    s_drawn.nAmmo = pWeapon->m_nAmmoTotal;
    s_drawn.nAmmoInClip = pWeapon->GetWeaponAmmoInClip();
    s_drawn.nClipSize = CWeaponInfo::GetWeaponInfo(pWeapon->GetWeaponType(), pPlayerPed->GetWeaponSkill())->m_nAmmo;

    if (CVehicle* pVehicle = FindPlayerVehicle())
    {
        const bool bVortex = pVehicle->GetModelIndex() == MODEL_VORTEX;
        s_drawn.bNoAreaName = pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI;
        s_drawn.bInAircraft = s_drawn.bNoAreaName && !bVortex;
        s_drawn.bInPlane = pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE && !bVortex;
        s_drawn.fRoll = CMaths::ATan2(-pVehicle->GetMatrix().GetRight().z, pVehicle->GetMatrix().GetUp().z);
        s_drawn.fHeight = pVehicle->GetPosition().z;
    }

    TakeCrossHair(pPlayerPed);
}

void CHud::BeforeRender()
{
    ZoneScopedN("CHud::BeforeRender");
    if (s_bHelpSound)
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_DISPLAY_INFO, 0.0f, 1.0f);
    s_bHelpSound = false;

    s_drawn = {};
    s_drawn.nTime = CTimer::GetTimeInMilliseconds();
    s_drawn.nTimeElapsed = CTimer::GetTimeElapsedInMilliseconds();
    s_drawn.nRealFrameCounter30 = CTimer::m_RealFrameCounter30;
    s_drawn.fTimeStep = CTimer::ms_fTimeStep;
    s_drawn.fTimeStepRatio30 = CTimer::GetTimeStepRatio30();
    s_drawn.bUserPause = CTimer::m_UserPause;

    s_drawn.bTakePhoto = CWeapon::ms_bTakePhoto;
    s_drawn.bWideScreen = TheCamera.m_WideScreenOn;
    s_drawn.bFading = TheCamera.GetFading();
    s_drawn.bDarkScreen = TheCamera.GetScreenFadeStatus() == DARK_SCREEN;
    s_drawn.bEnterExit = CEntryExitManager::GetEnterState() == EE_ENTERING || CEntryExitManager::GetEnterState() == EE_CAMERA_FADE;
    s_drawn.bRadar = !FrontEndMenuManager.m_bMenuActive && !s_drawn.bDarkScreen && IsRadarShown();

    if (CPlayerPed* pPlayerPed = FindPlayerPed())
        TakePlayer(pPlayerPed);
}

void CHud::DrawRadar()
{
    ZoneScopedN("CHud::DrawRadar");
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    CRadar::DrawMap();

    if (FrontEndMenuManager.m_PrefsRadarMode != 1)
    {
        // a square round the radar, turned with the plane's roll (not the Vortex, 539)
        if (s_drawn.bInPlane)
        {
            float angle = -s_drawn.fRoll;
            CVector2D verts[4];
            angle -= PI / 4.0f;

            for (int32 i = 0; i < 4; i++)
            {
                float fSin = CMaths::Sin(angle + i * HALFPI);
                float fCos = CMaths::Cos(angle + i * HALFPI);

                verts[i].x = (0.0f * fCos + fSin) * (HUD_SCALE_X(RADAR_WIDTH) - HUD_SCALE_SQUARE(18.0f)) + HUD_SCALE_X(RADAR_LEFT) + HUD_SCALE_X(RADAR_WIDTH) * 0.5f;
                verts[i].y = (fCos - 0.0f * fSin) * (HUD_SCALE_Y(RADAR_HEIGHT) - HUD_SCALE_Y(18.0f)) + HUD_SCALE_Y(RADAR_HEIGHT) * 0.5f +
                             (RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM));
            }

            Sprites[HUD_AVIATION_RADAR].Draw(verts[1].x, verts[1].y, verts[0].x, verts[0].y, verts[2].x, verts[2].y, verts[3].x, verts[3].y, CRGBA(255, 255, 255, 255));
        }

        // the altimeter beside the radar, in an aircraft other than the Vortex or with the parachute: the scale runs
        // to 200, or 950 above 200
        if (s_drawn.bInAircraft || s_drawn.weaponType == WEAPONTYPE_PARACHUTE)
        {
            CSprite2d::DrawRect(CRect(HUD_SCALE_X(RADAR_LEFT) - HUD_SCALE_X(20.0f), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM),
                                      HUD_SCALE_X(RADAR_LEFT) - HUD_SCALE_X(10.0f), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT)),
                                CRGBA(10, 10, 10, 100));

            const float fCurrentHeight = s_drawn.fHeight;
            float fBar;
            if (fCurrentHeight > 200.0f)
                fBar = HUD_SCALE_Y(RADAR_HEIGHT) * (fCurrentHeight / 950.0f);
            else
                fBar = HUD_SCALE_Y(RADAR_HEIGHT) * (fCurrentHeight / 200.0f);

            rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

            CSprite2d::DrawRect(CRect(HUD_SCALE_X(RADAR_LEFT) - HUD_SCALE_X(25.0f),
                                      RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT) - CMaths::Min(HUD_SCALE_Y(RADAR_HEIGHT), fBar),
                                      HUD_SCALE_X(RADAR_LEFT) - 5.0f,
                                      RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT) - CMaths::Min(HUD_SCALE_Y(RADAR_HEIGHT), fBar) + 2.0f),
                                CRGBA(200, 200, 200, 200));
        }

        Sprites[HUD_RADAR_DISC].Draw(CRect((HUD_SCALE_X(RADAR_LEFT) - HUD_SCALE_SQUARE(4.0f)), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) - HUD_SCALE_Y(4.0f),
                                           HUD_SCALE_X(RADAR_LEFT) + (HUD_SCALE_X(RADAR_WIDTH) * 0.5f),
                                           RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + (HUD_SCALE_Y(RADAR_HEIGHT) * 0.5f)),
                                     CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(
            CRect(HUD_SCALE_X(RADAR_LEFT) + HUD_SCALE_X(RADAR_WIDTH) + HUD_SCALE_SQUARE(4.0f), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) - HUD_SCALE_Y(4.0f),
                  HUD_SCALE_X(RADAR_LEFT) + (HUD_SCALE_X(RADAR_WIDTH) * 0.5f), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + (HUD_SCALE_Y(RADAR_HEIGHT) * 0.5f)),
            CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(
            CRect((HUD_SCALE_X(RADAR_LEFT) - HUD_SCALE_SQUARE(4.0f)), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT) + HUD_SCALE_Y(4.0f),
                  HUD_SCALE_X(RADAR_LEFT) + (HUD_SCALE_X(RADAR_WIDTH) * 0.5f), RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + (HUD_SCALE_Y(RADAR_HEIGHT) * 0.5f)),
            CRGBA(0, 0, 0, 255));
        Sprites[HUD_RADAR_DISC].Draw(CRect(HUD_SCALE_X(RADAR_LEFT) + HUD_SCALE_X(RADAR_WIDTH) + HUD_SCALE_SQUARE(4.0f),
                                           RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT) + HUD_SCALE_Y(4.0f),
                                           HUD_SCALE_X(RADAR_LEFT) + HUD_SCALE_X(RADAR_WIDTH) * 0.5f,
                                           RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM) + HUD_SCALE_Y(RADAR_HEIGHT) * 0.5f),
                                     CRGBA(0, 0, 0, 255));
    }

    CRadar::DrawBlips();
}

void CHud::DrawAreaName()
{
    if (m_pZoneName)
    {
        // A new name: fade it in, or first fade out the one on screen (ZONE_FADEOUT_NEW_WAITING, which then shows
        // m_pLastZoneName, the new one).
        if (m_pZoneName != m_pLastZoneName)
        {
            switch (m_ZoneState)
            {
                case ZONE_OFF:
                    if ((!CRadar::ms_bPlayerIsOffTheMap && CTheScripts::bDisplayHud && !GuiHudHidden()) || s_drawn.bEnterExit)
                    {
                        m_ZoneState = ZONE_FADEIN;
                        m_ZoneNameTimer = 0;
                        m_ZoneFadeTimer = 0;
                        m_ZoneToPrint = m_pZoneName;
                    }
                    break;
                case ZONE_ON:
                    m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                    m_ZoneNameTimer = 0;
                    break;
                case ZONE_FADEIN:
                    m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                    m_ZoneNameTimer = 0;
                    break;
                case ZONE_FADEOUT:
                    m_ZoneState = ZONE_FADEOUT_NEW_WAITING;
                    m_ZoneNameTimer = 0;
                    break;
                case ZONE_FADEOUT_NEW_WAITING:
                    m_ZoneNameTimer = 0;
                    break;
            }

            m_pLastZoneName = m_pZoneName;
        }

        float ZoneTextAlpha = 255.0f;

        // One second to fade in, three seconds shown (m_ZoneNameTimer only runs while the name is drawn), one second to
        // fade out. The fades wait while the camera fades, a black screen hides the name, and a message or a big
        // title or wasted message on screen fades it out.
        if (m_ZoneState != ZONE_OFF)
        {
            switch (m_ZoneState)
            {
                case ZONE_FADEIN:
                    if (!s_drawn.bFading && !s_drawn.bDarkScreen)
                        m_ZoneFadeTimer += s_drawn.nTimeElapsed;

                    if (m_ZoneFadeTimer > 1000.0f)
                    {
                        m_ZoneFadeTimer = 1000;
                        m_ZoneState = ZONE_ON;
                    }

                    if (s_drawn.bDarkScreen)
                    {
                        ZoneTextAlpha = 255.0f;
                        m_ZoneState = ZONE_FADEOUT;
                        m_ZoneFadeTimer = 1000;
                    }
                    else
                        ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / 1000.0f);
                    break;
                case ZONE_FADEOUT:
                    if (!s_drawn.bFading && !s_drawn.bDarkScreen)
                        m_ZoneFadeTimer -= s_drawn.nTimeElapsed;

                    if (m_ZoneFadeTimer < 0.0f)
                    {
                        m_ZoneFadeTimer = 0;
                        m_ZoneState = ZONE_OFF;
                    }

                    if (s_drawn.bDarkScreen)
                    {
                        m_ZoneFadeTimer = 1000;
                        ZoneTextAlpha = 255.0f;
                    }
                    else
                        ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / 1000.0f);
                    break;
                case ZONE_FADEOUT_NEW_WAITING:
                    m_ZoneFadeTimer -= s_drawn.nTimeElapsed;

                    if (m_ZoneFadeTimer < 0.0f)
                    {
                        m_ZoneFadeTimer = 0;
                        m_ZoneState = ZONE_FADEIN;
                        m_ZoneToPrint = m_pLastZoneName;
                    }

                    ZoneTextAlpha = 255.0f * (m_ZoneFadeTimer / 1000.0f);
                    break;
                case ZONE_ON:
                    ZoneTextAlpha = 255.0f;
                    m_ZoneFadeTimer = 1000;

                    if (m_ZoneNameTimer > 3000.0f)
                    {
                        m_ZoneState = ZONE_FADEOUT;
                        m_ZoneFadeTimer = 1000;
                    }
                    break;
            }

            if (!m_Message[0] && BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f && BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
            {
                m_ZoneNameTimer += s_drawn.nTimeElapsed;

                CFont::SetProportional(true);
                CFont::SetBackground(false, false);
                FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(1.2f), HUD_SCALE_Y(1.9f));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::SetRightJustifyWrap(HUD_SCALE_X(180.0f));
                CFont::SetDropColor(CRGBA(0, 0, 0, ZoneTextAlpha));
                CFont::SetFontStyle(FO_FONT_STYLE_BANK);

                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_LIGHTBLUE, ZoneTextAlpha));

                CFont::PrintStringFromBottom(RsGlobal.screenWidth - HUD_SCALE_X(32.0f), RsGlobal.screenHeight - HUD_SCALE_Y(104.0f) + HUD_SCALE_Y(76.0f), m_ZoneToPrint);
                CFont::SetSlant(0.0f);
            }
            else
                m_ZoneState = ZONE_FADEOUT;
        }
    }
}

// a new clock or counter flashes this long
#define HUD_COUNTER_FLASH_MS 2000

static bool TimerOnLastFrame;
static uint32 TimerFlashStart;
static bool CounterOnLastFrame[NUM_ONSCREEN_COUNTERS];
static uint32 CounterFlashStart[NUM_ONSCREEN_COUNTERS];

static bool IsFlashedOut(uint32 FlashStart)
{
    return s_drawn.nTime - FlashStart < HUD_COUNTER_FLASH_MS && !(s_drawn.nRealFrameCounter30 & 4);
}

void CHud::DrawMissionTimers()
{
    char string[200];
    COnscreenTimer& timers = OnscreenTimer;

    if (m_BigMessage[BIG_MESSAGE_5][0] && !bScriptForceDisplayWithCounters)
        return;

    if (CGarages::MessageIDString[0])
        return;

    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        if (!timers.CounterEntry[i].Counter)
            CounterOnLastFrame[i] = false;
    }
    if (!timers.TimerEntry[0].Clock)
        TimerOnLastFrame = false;

    if (!timers.ClockOrCountersToDisplay)
        return;

    float x = RsGlobal.screenWidth - HUD_SCALE_X(HUD_RIGHT_MARGIN);
    float TimerY = GetYPosBasedOnHealth(HUD_SCALE_Y(148.0f), 12);
    float CounterY = TimerY;

    CFont::SetProportional(true);
    CFont::SetBackground(false, false);
    CFont::SetScale(HUD_SCALE_X(0.5f), HUD_SCALE_Y(1.0f));
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetWrapx(RsGlobal.screenWidth);
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));

    if (timers.TimerEntry[0].Clock)
    {
        if (!TimerOnLastFrame)
            TimerFlashStart = s_drawn.nTime;
        TimerOnLastFrame = true;

        if (!IsFlashedOut(TimerFlashStart))
        {
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
            AsciiToGxtChar(timers.TimerEntry[0].ClockString, string);
            CFont::PrintString(x, TimerY, string);
            if (timers.TimerEntry[0].ClockTextKey[0])
            {
                char* pString = TheText.Get(timers.TimerEntry[0].ClockTextKey);
                CFont::PrintString(x - HUD_SCALE_X(90.0f), TimerY, pString);
            }
        }
        CounterY += HUD_SCALE_Y(20.0f);
    }

    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        COnscreenCounterEntry& entry = timers.CounterEntry[i];
        if (!entry.Counter)
            continue;

        if (!CounterOnLastFrame[i])
            CounterFlashStart[i] = entry.bFlashWhenFirstDisplayed ? s_drawn.nTime : s_drawn.nTime - HUD_COUNTER_FLASH_MS;
        CounterOnLastFrame[i] = true;

        if (IsFlashedOut(CounterFlashStart[i]))
            continue;

        float y = CounterY + HUD_SCALE_Y(20.0f) * i;
        CFont::SetColor(HudColour.GetRGBA(entry.ColourID));

        if (entry.CounterDisplayMethod != COUNTER_DISPLAY_BAR)
        {
            AsciiToGxtChar(entry.CounterString, string);
            CFont::PrintString(x, y, string);
        }
        else
        {
            int16 value = atoi(entry.CounterString);
            CSprite2d::DrawBarChart(x - HUD_SCALE_X(61.0f), y + HUD_SCALE_Y(6.0f), HUD_SCALE_X(61.0f), HUD_SCALE_Y(9.0f), value, 0, false, true, HudColour.GetRGBA(entry.ColourID),
                                    CRGBA(0, 0, 0, 0));
        }

        if (entry.CounterTextKey[0])
        {
            char* pString = TheText.Get(entry.CounterTextKey);
            CFont::PrintString(x - HUD_SCALE_X(90.0f), y, pString);
        }
    }
}

void CHud::DrawScriptText(bool bBeforeFade)
{
    char TempString[400];

    CTheScripts::DrawScriptSpritesAndRectangles(bBeforeFade);

    for (uint16 loop = 0; loop < NUM_INTRO_TEXT_LINES; loop++)
    {
        intro_text_line& line = CTheScripts::IntroTextLines[loop];
        if (line.ScriptTextLabel[0] && line.ScriptTextBeforeFade == bBeforeFade)
        {
            CFont::SetScale(line.ScriptTextXScale * HUD_SCALE_X(1.0f), line.ScriptTextYScale * HUD_SCALE_Y(1.0f) * 0.5f);
            CFont::SetColor(line.ScriptTextColor);

            CFont::SetJustify(line.ScriptTextJustify);

            if (line.ScriptTextRightJustify)
                CFont::SetOrientation(FO_RIGHT);
            else if (line.ScriptTextCentre)
                CFont::SetOrientation(FO_CENTRE);
            else
                CFont::SetOrientation(FO_LEFT);

            // the scripts' text keeps its aspect, centred on the screen
            CFont::SetWrapx(ScreenCentreX(line.ScriptTextWrapX));
            CFont::SetCentreSize(line.ScriptTextCentreSize * HUD_SCALE_X(1.0f));
            CFont::SetBackground(line.ScriptTextBackgrnd, false);
            CFont::SetBackgroundColor(line.ScriptTextBackgrndColor);
            CFont::SetProportional(line.ScriptTextProportional);
            CFont::SetDropColor(line.ScriptTextDropShadowColour);

            if (line.ScriptTextEdge)
                CFont::SetEdge(line.ScriptTextEdge);
            else
                CFont::SetDropShadowPosition(line.ScriptTextDropShadow);

            CFont::SetFontStyle(line.ScriptTextFontStyle);

            char* pString = TheText.Get(line.ScriptTextLabel);

            CMessages::InsertNumberInString(pString, line.NumberToInsert1, line.NumberToInsert2, -1, -1, -1, -1, TempString);
            CMessages::InsertPlayerControlKeysInString(TempString);

            CFont::PrintString(ScreenCentreX(line.ScriptTextAtX), ScreenCentreY(line.ScriptTextAtY), TempString);

            CFont::SetEdge(0);
        }
    }
}

void CHud::DrawSubtitles()
{
    ZoneScopedN("CHud::DrawSubtitles");
    if (m_Message[0] && !m_BigMessage[BIG_MESSAGE_WASTED][0])
    {
        if (m_ZoneState != ZONE_OFF)
            m_ZoneState = ZONE_FADEOUT;

        CFont::SetBackground(false, false);
        CFont::SetBackgroundColor(CRGBA(0, 0, 0, 128));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetDropShadowPosition(0);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetColor(CRGBA(225, 225, 225, 255));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        static bool AreWeInCutScene = false;

        if (s_drawn.bWideScreen)
        {
            AreWeInCutScene = true;

            CFont::SetCentreSize(HUD_SCALE_X(DEFAULT_SCREEN_WIDTH - 60.0f));
            CFont::SetScale(0.58f * HUD_SCALE_X(1.0f), 1.2f * HUD_SCALE_Y(1.0f));
            CFont::PrintString(RsGlobal.screenWidth / 2, RsGlobal.screenHeight - HUD_SCALE_Y(80.0f), m_Message);
        }
        else
        {
            if (AreWeInCutScene)
                m_Message[0] = 0;

            AreWeInCutScene = false;

            FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(0.58f), HUD_SCALE_Y(1.22f));

            if (CTheScripts::bUseMessageFormatting)
            {
                CFont::SetCentreSize(CTheScripts::MessageWidth * HUD_SCALE_X(1.0f));
                CFont::PrintString(CTheScripts::MessageCentre * HUD_SCALE_X(1.0f), RsGlobal.screenHeight - HUD_SCALE_Y(105.0f) - HUD_SCALE_Y(2.0f), m_Message);
            }
            else
            {
                CFont::SetCentreSize(RsGlobal.screenWidth - HUD_SCALE_X(20.0f) - HUD_SCALE_X(8.0f) - (HUD_SCALE_X(140.0f) + HUD_SCALE_X(8.0f)));
                CFont::PrintString((RsGlobal.screenWidth - HUD_SCALE_X(20.0f) - HUD_SCALE_X(8.0f) - (HUD_SCALE_X(140.0f) + HUD_SCALE_X(8.0f))) * 0.5f +
                                       (HUD_SCALE_X(140.0f) + HUD_SCALE_X(8.0f)),
                                   RsGlobal.screenHeight - HUD_SCALE_Y(105.0f) - HUD_SCALE_Y(2.0f), m_Message);
            }
        }

        CFont::SetDropShadowPosition(0);
    }
}

void CHud::DrawSuccessFailedMessage()
{
    static float complete_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(10.0f);

    // BigMessageInUse is 0 until the message starts, then counts frames: the message fades in while BigMessageX
    // runs to the right edge, stays 120 frames, then fades out and clears itself
    if (m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        if (BigMessageInUse[BIG_MESSAGE_COMPLETE] == 0.0f)
        {
            BigMessageX[BIG_MESSAGE_COMPLETE] = -60.0f;
            BigMessageInUse[BIG_MESSAGE_COMPLETE] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;

            if (m_BigMessage[BIG_MESSAGE_4][0] || m_BigMessage[BIG_MESSAGE_6][0])
                complete_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(10.0f) + HUD_SCALE_Y(25.0f);
            else if (!m_BigMessage[BIG_MESSAGE_WASTED][0] &&
                     CFont::GetNumberLines(RsGlobal.screenWidth / 2, RsGlobal.screenHeight / 2 - HUD_SCALE_Y(10.0f), m_BigMessage[BIG_MESSAGE_COMPLETE]) > 1)
                complete_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(10.0f) - HUD_SCALE_Y(15.0f);
            else
                complete_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(10.0f);
        }
        else
        {
            CFont::SetBackground(false, false);
            CFont::SetScale(HUD_SCALE_X(1.3f), HUD_SCALE_Y(1.8f));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(HUD_SCALE_X(590.0f));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_COMPLETE]));
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_COMPLETE]));

            if (RsGlobal.screenWidth - 20 > BigMessageX[BIG_MESSAGE_COMPLETE])
            {
                BigMessageX[BIG_MESSAGE_COMPLETE] += s_drawn.nTimeElapsed * 0.3f;
                BigMessageAlpha[BIG_MESSAGE_COMPLETE] += s_drawn.nTimeElapsed * 0.3f;

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] > 255.0f)
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_COMPLETE] += s_drawn.fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_COMPLETE] >= 120.0f)
                {
                    BigMessageInUse[BIG_MESSAGE_COMPLETE] = 120.0f;
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] -= s_drawn.nTimeElapsed * 0.3f;
                }

                if (BigMessageAlpha[BIG_MESSAGE_COMPLETE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_COMPLETE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_COMPLETE][0] = 0;
                }
            }

            CFont::PrintString(RsGlobal.screenWidth / 2, complete_y_position, m_BigMessage[BIG_MESSAGE_COMPLETE]);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_COMPLETE] = 0.0f;
}

void CHud::DrawBustedWastedMessage()
{
    if (m_BigMessage[BIG_MESSAGE_WASTED][0])
    {
        static float wasted_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(30.0f);

        if (BigMessageInUse[BIG_MESSAGE_WASTED] == 0.0f)
        {
            BigMessageInUse[BIG_MESSAGE_WASTED] = 1.0f;
            BigMessageAlpha[BIG_MESSAGE_WASTED] = 0.0f;

            if (m_ZoneState != ZONE_OFF)
                m_ZoneState = ZONE_OFF;

            if (m_BigMessage[BIG_MESSAGE_COMPLETE][0])
                wasted_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(30.0f);
            else
                wasted_y_position = RsGlobal.screenHeight / 2 - HUD_SCALE_Y(30.0f);
        }
        else
        {
            BigMessageAlpha[BIG_MESSAGE_WASTED] += s_drawn.nTimeElapsed * 0.4f;
            if (BigMessageAlpha[BIG_MESSAGE_WASTED] > 255.0f)
                BigMessageAlpha[BIG_MESSAGE_WASTED] = 255.0f;

            CFont::SetBackground(false, false);
            CFont::SetScale(HUD_SCALE_X(2.1f), HUD_SCALE_Y(2.1f));
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetEdge(3);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_WASTED]));
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_WHITE, BigMessageAlpha[BIG_MESSAGE_WASTED]));

            CFont::PrintStringFromBottom(RsGlobal.screenWidth / 2, wasted_y_position, m_BigMessage[BIG_MESSAGE_WASTED]);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_WASTED] = 0.0f;
}

void CHud::SetStatesBefore()
{
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
}

void CHud::SetStatesAfterRadar()
{
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
}

void CHud::Draw()
{
    CRenderZone zone("CHud::Draw");
    if (s_drawn.bTakePhoto || FrontEndMenuManager.m_bWantsToOpenMenu)
        return;

    SetStatesBefore();

    if (!s_drawn.bWideScreen)
    {
        DrawCrossHairs();

        if (FrontEndMenuManager.m_PrefsDisplayHud && CTheScripts::bDisplayHud && !GuiHudHidden())
        {
            DrawPlayerInfo();
            DrawWanted();
        }

        DrawMissionTimers();
    }

    // The multiplayer HUD does not expose the single-player vital-stats overlay on the stats key.
    if (IsRadarDrawn() && !DrawRadarList())
        DrawRadar();

    if (s_drawn.bUserPause)
        return;

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
    {
        if (CMenuSystem::NumMenusInUse())
            CMenuSystem::Process(-99);

        DrawScriptText(true);
    }

    if (CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawHelpText();
    DrawOddJobMessage(true);
    DrawSuccessFailedMessage();
    DrawBustedWastedMessage();
}

void CHud::DrawOddJobMessage(bool bBeforeFade)
{
    if (bBeforeFade != CTheScripts::bDrawOddJobTitleBeforeFade)
        return;

    if (!m_BigMessage[BIG_MESSAGE_TITLE][0] && m_BigMessage[BIG_MESSAGE_5][0])
    {
        CFont::SetBackground(false, false);
        CFont::SetJustify(false);
        FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(0.6f), HUD_SCALE_Y(1.35f));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetCentreSize(HUD_SCALE_X(350.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
        CFont::PrintStringFromBottom(RsGlobal.screenWidth / 2, HUD_SCALE_Y(140.0f), m_BigMessage[BIG_MESSAGE_5]);
    }

    if (m_BigMessage[BIG_MESSAGE_7][0])
    {
        CFont::SetBackground(false, false);
        CFont::SetJustify(false);
        FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(1.0f), HUD_SCALE_Y(1.8f));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetCentreSize(HUD_SCALE_X(500.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::PrintString(RsGlobal.screenWidth / 2, HUD_SCALE_Y(60.0f), m_BigMessage[BIG_MESSAGE_7]);
    }

    if (m_BigMessage[BIG_MESSAGE_4][0])
    {
        CFont::SetBackground(false, false);
        CFont::SetJustify(false);
        FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(0.6f), HUD_SCALE_Y(1.35f));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetProportional(true);
        CFont::SetCentreSize(HUD_SCALE_X(500.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
        CFont::PrintString(RsGlobal.screenWidth / 2, HUD_SCALE_Y(155.0f), m_BigMessage[BIG_MESSAGE_4]);
    }

    if (OddJob2OffTimer > 0.0f)
        OddJob2OffTimer -= s_drawn.nTimeElapsed;

    if (m_BigMessage[BIG_MESSAGE_6][0] && OddJob2OffTimer <= 0.0f)
    {
        // the message slides in from the right, stays 1.5 s, slides out to the left and then rests 5 s
        switch (OddJob2On)
        {
            case 0:
                OddJob2XOffset = 380.0f;
                OddJob2On = 1;
                break;
            case 1:
                if (OddJob2XOffset > 2.0f)
                {
                    // the slide at any frame rate as at 30 fps
                    float MoveAmount = OddJob2XOffset * (1.0f - CMaths::Pow(5.0f / 6.0f, s_drawn.fTimeStepRatio30));
                    if (MoveAmount > 40.0f * s_drawn.fTimeStepRatio30)
                        MoveAmount = 40.0f * s_drawn.fTimeStepRatio30;
                    OddJob2XOffset -= MoveAmount;
                }
                else
                {
                    OddJob2On = 2;
                    OddJob2Timer = 0;
                }
                break;
            case 2:
                OddJob2Timer += s_drawn.nTimeElapsed;

                if (OddJob2Timer > 1500)
                    OddJob2On = 3;
                break;
            case 3:
            {
                float MoveAmount = OddJob2XOffset * (1.0f - CMaths::Pow(0.8f, s_drawn.fTimeStepRatio30));
                if (MoveAmount < 30.0f * s_drawn.fTimeStepRatio30)
                    MoveAmount = 30.0f * s_drawn.fTimeStepRatio30;
                OddJob2XOffset -= MoveAmount;

                if (OddJob2XOffset < -380.0f)
                {
                    OddJob2On = 0;
                    OddJob2OffTimer = 5000.0f;
                }
                break;
            }
        }

        if (!m_BigMessage[BIG_MESSAGE_TITLE][0])
        {
            CFont::SetBackground(false, false);
            FrontEndMenuManager.SetFontScaleLang(HUD_SCALE_X(0.6f), HUD_SCALE_Y(1.35f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetProportional(true);
            CFont::SetCentreSize(HUD_SCALE_X(500.0f));

            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));

            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
            CFont::PrintString(RsGlobal.screenWidth / 2, HUD_SCALE_Y(217.0f), m_BigMessage[BIG_MESSAGE_6]);
        }
    }
}

void CHud::DrawMissionTitle()
{
    if (m_BigMessage[BIG_MESSAGE_TITLE][0])
    {
        if (BigMessageInUse[BIG_MESSAGE_TITLE] == 0.0f)
        {
            BigMessageX[BIG_MESSAGE_TITLE] = -60.0f;
            BigMessageInUse[BIG_MESSAGE_TITLE] = 1.0f;

            m_ZoneState = ZONE_OFF;
            m_ZoneFadeTimer = 0;
        }
        else
        {
            CFont::SetBackground(false, false);

            CFont::SetProportional(true);

            CFont::SetRightJustifyWrap(0.0f);
            CFont::SetOrientation(FO_RIGHT);
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);

            CFont::SetScale(HUD_SCALE_X(1.0f), HUD_SCALE_Y(1.3f));

            if (RsGlobal.screenWidth - 20 > BigMessageX[BIG_MESSAGE_TITLE])
            {
                BigMessageX[BIG_MESSAGE_TITLE] += 0.3f * s_drawn.nTimeElapsed;
                BigMessageAlpha[BIG_MESSAGE_TITLE] = 255.0f;
            }
            else
            {
                BigMessageInUse[BIG_MESSAGE_TITLE] += s_drawn.fTimeStep;

                if (BigMessageInUse[BIG_MESSAGE_TITLE] >= 120.0f)
                {
                    BigMessageInUse[BIG_MESSAGE_TITLE] = 120.0f;
                    BigMessageAlpha[BIG_MESSAGE_TITLE] -= s_drawn.nTimeElapsed;
                }

                if (BigMessageAlpha[BIG_MESSAGE_TITLE] <= 0.0f)
                {
                    BigMessageAlpha[BIG_MESSAGE_TITLE] = 0.0f;
                    m_BigMessage[BIG_MESSAGE_TITLE][0] = 0;
                    BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
                }
            }

            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, BigMessageAlpha[BIG_MESSAGE_TITLE]));

            CFont::PrintStringFromBottom(RsGlobal.screenWidth - HUD_SCALE_X(20.0f), RsGlobal.screenHeight - HUD_SCALE_Y(115.0f), m_BigMessage[BIG_MESSAGE_TITLE]);
            CFont::SetEdge(0);
        }
    }
    else
        BigMessageInUse[BIG_MESSAGE_TITLE] = 0.0f;
}

void CHud::DrawAfterFade()
{
    CRenderZone zone("CHud::DrawAfterFade");
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::NEAREST);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);

    if (s_drawn.bUserPause || s_drawn.bTakePhoto)
        return;

    if (!s_drawn.bNoAreaName && !FrontEndMenuManager.m_bMenuActive && !s_drawn.bWideScreen && !bScriptDontDisplayAreaName)
        DrawAreaName();

    if (!m_BigMessage[BIG_MESSAGE_COMPLETE][0])
        DrawScriptText(false);

    if (!CTheScripts::bDrawSubtitlesBeforeFade)
        DrawSubtitles();

    DrawMissionTitle();

    DrawOddJobMessage(false);
}

void CHud::DrawWeaponIcon(int32 x, int32 y, float fAlpha)
{
    // silentpatch: mipmapped, the icons are downscaled a lot
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::MIPLINEAR);

    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(s_drawn.weaponType, WEAPONSKILL_STD);

    if (pWeaponInfo->m_modelId > 0)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pWeaponInfo->m_modelId);
        rw::TexDictionary* pTxd = CTxdStore::GetTxd(pModelInfo->GetTexDictionary());

        if (pTxd)
        {
            rw::Texture* pTexture = RwTexDictionaryFindHashNamedTexture(pTxd, CKeyGen::AppendStringToKey(pModelInfo->GetHashKey(), "ICON"));

            if (pTexture)
            {
                rw::SetRenderState(rw::ZTESTENABLE, FALSE);
                rw::SetRenderStatePtr(rw::TEXTURERASTER, pTexture->raster);

                // on the near plane, flying vehicle cams push it past 1.0 and the icon got depth clipped
                CSprite::RenderOneXLUSprite(x + HUD_SCALE_X(HUD_WEAPON_ICON_WIDTH) * 0.5f, y + HUD_SCALE_Y(HUD_WEAPON_ICON_HEIGHT) * 0.5f, CDraw::GetNearClipZ(),
                                            HUD_SCALE_X(HUD_WEAPON_ICON_WIDTH) * 0.5f, HUD_SCALE_Y(HUD_WEAPON_ICON_HEIGHT) * 0.5f, 255, 255, 255, 255, 1.0f, 255, 0, 0);

                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
            }
        }
    }
    else
    {
        Sprites[HUD_FIST].Draw(CRect(x, y, x + HUD_SCALE_X(HUD_WEAPON_ICON_WIDTH), y + HUD_SCALE_Y(HUD_WEAPON_ICON_HEIGHT)), CRGBA(255, 255, 255, fAlpha));
    }
}

void CHud::DrawWanted()
{
    ZoneScopedN("CHud::DrawWanted");
    // the stars are hidden for the frame the wanted level changes in
    static bool wait_frame;
    float alpha;

    int32 nWantedLevel = s_drawn.nWantedLevel;

    if (m_LastWanted != nWantedLevel)
    {
        alpha = DrawFadeState(DS_WANTED, true);
        m_LastWanted = nWantedLevel;
        wait_frame = false;
    }
    else
    {
        alpha = DrawFadeState(DS_WANTED, false);
        wait_frame = true;
    }

    if (m_WantedState == ZONE_OFF)
        return;

    CFont::SetBackground(false, false);
    CFont::SetScale(HUD_SCALE_X(HUD_WANTED_SCALE_X), HUD_SCALE_Y(HUD_WANTED_SCALE_Y));
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);

    char TempString[20];
    char GxtTempString[20];

    TempString[0] = ']';            // the font's star
    TempString[1] = '\0';
    AsciiToGxtChar(TempString, GxtTempString);

    float fTextX = RsGlobal.screenWidth - HUD_SCALE_X(HUD_WANTED_X);

    if (nWantedLevel > 0 && wait_frame)
    {
        // right to left: the wanted level's stars in yellow and the rest as black outlines
        for (int32 ndxStar = 0; ndxStar < HUD_NUM_WANTED_STARS; ndxStar++)
        {
            CFont::SetEdge(1);
            CFont::SetDropColor(CRGBA(0, 0, 0, alpha));
            CFont::SetScale(HUD_SCALE_X(HUD_WANTED_SCALE_X), HUD_SCALE_Y(HUD_WANTED_SCALE_Y));

            if (nWantedLevel > ndxStar)
            {
                CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_YELLOW, alpha));
                CFont::PrintString(fTextX, GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_WANTED_Y), 12), GxtTempString);
            }
            else
            {
                CFont::SetEdge(0);
                CFont::SetColor(CRGBA(0, 0, 0, alpha * 0.7f));
                CFont::SetScale(HUD_SCALE_X(HUD_WANTED_SCALE_X) * 1.2f, HUD_SCALE_Y(HUD_WANTED_SCALE_Y) * 1.2f);
                CFont::PrintString(fTextX, GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_WANTED_Y), 12) - HUD_SCALE_Y(2.0f), GxtTempString);
            }

            fTextX -= HUD_SCALE_X(HUD_WANTED_STAR_SPACING);
        }

        CFont::SetEdge(0);
    }
}

// The HUD items that fade (the wanted level, health lost, the money, the weapon), each with its own state and timers
// (ZONE_* states): a change fades the item in over a second, it stays ten seconds, then fades out. ZONE_FORCE_ON keeps
// the item on, untimed.
float CHud::DrawFadeState(DRAW_FADE_STATE flag, rw::bool32 change)
{
    int32 state = ZONE_OFF;
    int32 timer = 0, fadeTimer = 0;
    float alpha = 255.0f;

    switch (flag)
    {
        case DS_WANTED:
            state = m_WantedState;
            timer = m_WantedTimer;
            fadeTimer = m_WantedFadeTimer;
            break;
        case DS_ENERGY_LOST:
            state = m_EnergyLostState;
            timer = m_EnergyLostTimer;
            fadeTimer = m_EnergyLostFadeTimer;
            break;
        case DS_DISPLAY_SCORE:
            state = m_DisplayScoreState;
            timer = m_DisplayScoreTimer;
            fadeTimer = m_DisplayScoreFadeTimer;
            break;
        case DS_WEAPON:
            state = m_WeaponState;
            timer = m_WeaponTimer;
            fadeTimer = m_WeaponFadeTimer;
            break;
    }

    if (change)
    {
        switch (state)
        {
            case ZONE_OFF:
                fadeTimer = 0;
                // fall through
            case ZONE_ON:
            case ZONE_FADEOUT:
                state = ZONE_FADEIN;
                timer = 5;
                break;
        }
    }

    switch (state)
    {
        case ZONE_OFF:
        case ZONE_FORCE_ON:
            break;
        default:
            switch (state)
            {
                case ZONE_FADEIN:
                    fadeTimer += s_drawn.nTimeElapsed;
                    if (fadeTimer > HUD_FADE_TIME)
                    {
                        fadeTimer = HUD_FADE_TIME;
                        state = ZONE_ON;
                    }
                    alpha = 255.0f * (fadeTimer / HUD_FADE_TIME);
                    break;
                case ZONE_FADEOUT:
                    fadeTimer -= s_drawn.nTimeElapsed;
                    if (fadeTimer < 0.0f)
                    {
                        fadeTimer = 0;
                        state = ZONE_OFF;
                    }
                    alpha = 255.0f * (fadeTimer / HUD_FADE_TIME);
                    break;
                case ZONE_ON:
                    fadeTimer = HUD_FADE_TIME;
                    alpha = 255.0f;
                    if (timer > HUD_SHOW_TIME)
                    {
                        state = ZONE_FADEOUT;
                        fadeTimer = HUD_FADE_OUT_START;
                    }
                    break;
            }
            timer += s_drawn.nTimeElapsed;
            break;
    }

    switch (flag)
    {
        case DS_WANTED:
            m_WantedState = state;
            m_WantedTimer = timer;
            m_WantedFadeTimer = fadeTimer;
            break;
        case DS_ENERGY_LOST:
            m_EnergyLostState = state;
            m_EnergyLostTimer = timer;
            m_EnergyLostFadeTimer = fadeTimer;
            break;
        case DS_DISPLAY_SCORE:
            m_DisplayScoreState = state;
            m_DisplayScoreTimer = timer;
            m_DisplayScoreFadeTimer = fadeTimer;
            break;
        case DS_WEAPON:
            m_WeaponState = state;
            m_WeaponTimer = timer;
            m_WeaponFadeTimer = fadeTimer;
            break;
    }

    if (alpha < 0.0f)
        alpha = 0.0f;
    if (alpha > 255.0f)
        alpha = 255.0f;
    return alpha;
}

void CHud::DrawCrossHairs()
{
    ZoneScopedN("CHud::DrawCrossHairs");
    const int16 mode = g_view.camMode;
    const bool bAimMode = mode == CCam::MODE_AIMWEAPON || mode == CCam::MODE_AIMWEAPON_FROMCAR || mode == CCam::MODE_AIMWEAPON_ATTACHED;
    float fOffsetx = 0.0f, fOffsety = 0.0f;

    if (s_drawn.bFirstPersonCrossHair || s_drawn.bExtraCrossHair || CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_OFF)
    {
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);

        if (s_drawn.bExtraCrossHair && bAimMode)
        {
            float f3rdPersonAimX = RsGlobal.screenWidth * CCamera::m_f3rdPersonCHairMultX;
            float f3rdPersonAimY = RsGlobal.screenHeight * CCamera::m_f3rdPersonCHairMultY;
            float fScopeSizeMult = s_drawn.fAimRadius;

            float ch_size_x = (HUD_SCALE_SQUARE(64.0f))*fScopeSizeMult;
            float ch_size_y = (HUD_SCALE_Y(64.0f))*fScopeSizeMult;

            // the crosshair sprite is one quarter, drawn four times mirrored around the aim point
            float ch_pos_x = f3rdPersonAimX + ch_size_x * 0.5f - (HUD_SCALE_SQUARE(64.0f))*fScopeSizeMult;
            float ch_pos_y = f3rdPersonAimY + ch_size_y * 0.5f - (HUD_SCALE_Y(64.0f))*fScopeSizeMult;

            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                                                 CRGBA(255, 255, 255, 255));
        }
        else if (CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_CAMERA && (mode == CCam::MODE_M16_1STPERSON || mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                                                                            mode == CCam::MODE_1STPERSON_RUNABOUT || mode == CCam::MODE_HELICANNON_1STPERSON))
        {
            float ch_size_x = HUD_SCALE_SQUARE(64.0f);
            float ch_size_y = HUD_SCALE_Y(64.0f);

            float ch_pos_x = (RsGlobal.screenWidth / 2 - (HUD_SCALE_SQUARE(64.0f) * 0.5f));
            float ch_pos_y = (RsGlobal.screenHeight / 2 - (HUD_SCALE_Y(64.0f) * 0.5f));

            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f), CRGBA(255, 255, 255, 255));
            Sprites[HUD_STANDARD_CROSSHAIR].Draw(CRect(ch_pos_x + ch_size_x, ch_pos_y + ch_size_y, ch_pos_x + ch_size_x * 0.5f, ch_pos_y + ch_size_y * 0.5f),
                                                 CRGBA(255, 255, 255, 255));
        }
        else
        {
            float fSizex = 0.0f, fSizey = 0.0f;
            rw::Texture* pTexture = NULL;

            rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

            if (s_drawn.weaponType == WEAPONTYPE_CAMERA || s_drawn.weaponType == WEAPONTYPE_SNIPERRIFLE || CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
            {
                if (s_drawn.weaponType == WEAPONTYPE_CAMERA || CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA)
                {
                    fSizex = HUD_SCALE_X(256.0f);
                    fSizey = HUD_SCALE_Y(192.0f);
                    fOffsetx = fOffsety = 0.0f;
                }
                else
                {
                    fSizex = HUD_SCALE_SQUARE(210.0f);
                    fSizey = HUD_SCALE_Y(210.0f);
                    fOffsetx = fOffsety = 0.0f;
                }

                // silentpatch: the script's camera crosshair takes the camera's scope, not the player's weapon's
                CWeaponInfo* pWeaponInfo =
                    CWeaponInfo::GetWeaponInfo(CTheScripts::bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA ? WEAPONTYPE_CAMERA : s_drawn.weaponType, WEAPONSKILL_STD);

                if (pWeaponInfo->m_modelId > 0)
                {
                    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pWeaponInfo->m_modelId);
                    rw::TexDictionary* pTxd = CTxdStore::GetTxd(pModelInfo->GetTexDictionary());

                    if (pTxd)
                        pTexture = RwTexDictionaryFindHashNamedTexture(pTxd, CKeyGen::AppendStringToKey(pModelInfo->GetHashKey(), "CROSSHAIR"));
                }
            }
            else if (mode == CCam::MODE_ROCKETLAUNCHER || mode == CCam::MODE_1STPERSON || mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT || mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                     mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS)
            {
                fSizex = HUD_SCALE_SQUARE(24.0f);
                fSizey = HUD_SCALE_Y(24.0f);
                fOffsetx = HUD_SCALE_SQUARE(20.0f);
                fOffsety = HUD_SCALE_Y(20.0f);
                pTexture = Sprites[HUD_ROCKET_CROSSHAIR].mpTexture;
            }

            if (pTexture)
            {
                rw::SetRenderState(rw::ZTESTENABLE, FALSE);
                rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
                rw::SetRenderStatePtr(rw::TEXTURERASTER, pTexture->raster);

                CSprite::RenderOneXLUSprite(RsGlobal.screenWidth / 2 - fSizex * 0.5f - fOffsetx, RsGlobal.screenHeight / 2 - fSizey * 0.5f - fOffsety, 1.0f, fSizex * 0.5f,
                                            fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, false, false);
                CSprite::RenderOneXLUSprite(RsGlobal.screenWidth / 2 + fSizex * 0.5f + fOffsetx, RsGlobal.screenHeight / 2 - fSizey * 0.5f - fOffsety, 1.0f, fSizex * 0.5f,
                                            fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, true, false);
                CSprite::RenderOneXLUSprite(RsGlobal.screenWidth / 2 - fSizex * 0.5f - fOffsetx, RsGlobal.screenHeight / 2 + fSizey * 0.5f + fOffsety, 1.0f, fSizex * 0.5f,
                                            fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, false, true);
                CSprite::RenderOneXLUSprite(RsGlobal.screenWidth / 2 + fSizex * 0.5f + fOffsetx, RsGlobal.screenHeight / 2 + fSizey * 0.5f + fOffsety, 1.0f, fSizex * 0.5f,
                                            fSizey * 0.5f, 255, 255, 255, 255, 0.01f, 255, true, true);

                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
            }
        }

        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    }
}

void CHud::DrawPlayerInfo()
{
    ZoneScopedN("CHud::DrawPlayerInfo");
    float alpha;

    char TempString[200];
    char GxtTempString[200];

    if (m_ClockState == 1)
    {
        CFont::SetBackground(false, false);
        CFont::SetScale(HUD_SCALE_X(HUD_NUMBERS_SCALE_X), HUD_SCALE_Y(HUD_NUMBERS_SCALE_Y));
        CFont::SetProportional(false);
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        StrPrintf(TempString, "%02d:%02d", g_view.clockHours, g_view.clockMinutes);
        AsciiToGxtChar(TempString, GxtTempString);

        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
        CFont::PrintString(RsGlobal.screenWidth - HUD_SCALE_X(HUD_RIGHT_MARGIN), HUD_SCALE_Y(HUD_CLOCK_Y), GxtTempString);
        CFont::SetEdge(0);
    }

    // health, armour and breath, shown for a while after the player is hurt
    if (s_drawn.nLastTimeEnergyLost != m_LastTimeEnergyLost)
    {
        DrawFadeState(DS_ENERGY_LOST, true);
        m_LastTimeEnergyLost = s_drawn.nLastTimeEnergyLost;
    }
    else
    {
        DrawFadeState(DS_ENERGY_LOST, false);
    }

    if (m_EnergyLostState != ZONE_OFF)
    {
        PrintHealth(RsGlobal.screenWidth - HUD_SCALE_X(HUD_HEALTH_X), GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_HEALTH_Y), 10));

        PrintArmour(RsGlobal.screenWidth - HUD_SCALE_X(HUD_ARMOUR_X), GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_ARMOUR_Y), 3));

        // breath while swimming, in a sinking vehicle, or for half a second after it was last used
        bool bDrawBreath = false;

        if (s_drawn.bUnderwater || (s_drawn.fBreath < s_drawn.fMaxBreath && m_LastBreathTime + HUD_BREATH_LINGER_TIME > s_drawn.nTime))
        {
            bDrawBreath = true;
            m_LastBreathTime = s_drawn.nTime;
        }

        if (bDrawBreath)
            PrintBreath(RsGlobal.screenWidth - HUD_SCALE_X(HUD_BREATH_X), GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_BREATH_Y), 6));
    }

    if (m_LastDisplayScore != s_drawn.nDisplayScore)
    {
        alpha = DrawFadeState(DS_DISPLAY_SCORE, true);
        m_LastDisplayScore = s_drawn.nDisplayScore;
    }
    else
    {
        alpha = DrawFadeState(DS_DISPLAY_SCORE, false);
    }

    if (m_DisplayScoreState != ZONE_OFF)
    {
        if (s_drawn.nDisplayScore >= 0)
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_GREEN, alpha));
            StrPrintf(TempString, "$%08d", ABS(s_drawn.nDisplayScore));
        }
        else
        {
            CFont::SetColor(HudColour.GetRGB(HUD_COLOUR_RED, alpha));
            StrPrintf(TempString, "-$%07d", ABS(s_drawn.nDisplayScore));
        }

        AsciiToGxtChar(TempString, GxtTempString);

        CFont::SetProportional(false);
        CFont::SetBackground(false, false);
        CFont::SetScale(HUD_SCALE_X(HUD_NUMBERS_SCALE_X), HUD_SCALE_Y(HUD_NUMBERS_SCALE_Y));
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
        CFont::SetDropShadowPosition(0);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, alpha));
        CFont::PrintString(RsGlobal.screenWidth - HUD_SCALE_X(HUD_RIGHT_MARGIN), GetYPosBasedOnHealth(HUD_SCALE_Y(HUD_MONEY_Y), 12), GxtTempString);
        CFont::SetEdge(0);
    }

    if (m_LastWeapon != s_drawn.weaponType)
    {
        alpha = DrawFadeState(DS_WEAPON, true);
        m_LastWeapon = s_drawn.weaponType;
    }
    else
    {
        alpha = DrawFadeState(DS_WEAPON, false);
    }

    if (m_WeaponState != ZONE_OFF)
    {
        DrawWeaponIcon(RsGlobal.screenWidth - (HUD_SCALE_X(HUD_RIGHT_MARGIN) + HUD_SCALE_X(DEFAULT_SCREEN_WIDTH * 0.17343046f)), HUD_SCALE_Y(HUD_WEAPON_Y), alpha);

        DrawWeaponAmmo(RsGlobal.screenWidth - ((HUD_SCALE_X(DEFAULT_SCREEN_WIDTH * 0.17343046f)) + HUD_SCALE_X(HUD_RIGHT_MARGIN)) + (HUD_SCALE_X(HUD_WEAPON_ICON_WIDTH) * 0.5f),
                       HUD_SCALE_Y(HUD_WEAPON_Y) + HUD_SCALE_Y(HUD_AMMO_Y_OFFSET), alpha);
    }
}
