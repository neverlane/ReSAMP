#include "Frontend.h"

#include "../App/App.h"
#include "../App/Frame.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Audio/Hardware/AEAudioUtility.h"
#include "../Audio/Radio/AEUserRadioTrackManager.h"
#include "../Audio/Radio/RadioStations.h"
#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Rect.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../GUI/DXUT/GuiBase.h"
#include "../GUI/WinTypes.h"
#include "../ModLoader/ModLoaderMenu.h"
#include "../Network/Pools/GangZonePool.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Font.h"
#include "../Renderer/Gamma.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite2d.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Frame.h"
#include "../Renderer/World/Renderer.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Hud.h"
#include "HudColour.h"
#include "MenuSystem.h"
#include "Menus.h"
#include "Messages.h"
#include "Radar.h"
#include "Text.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

bool gbModelViewer;
CMousePointerStateHelper MousePointerStateHelper;
CMenuManager FrontEndMenuManager;

// the sprites' texture and mask names
const char* FrontEndFilenames[SPRITEI_MAX_NUM][2] = {
    {"arrow", "arrowA"},
    {"radio_playback", ""},
    {"radio_krose", ""},
    {"radio_KDST", ""},
    {"radio_bounce", ""},
    {"radio_SFUR", ""},
    {"radio_RLS", ""},
    {"radio_RADIOX", ""},
    {"radio_csr", ""},
    {"radio_kjah", ""},
    {"radio_mastersounds", ""},
    {"radio_WCTR", ""},
    {"radio_TPLAYER", ""},
    {"back2", ""},
    {"back3", ""},
    {"back4", ""},
    {"back5", ""},
    {"back6", ""},
    {"back7", ""},
    {"back8", ""},
    {"map", ""},
    {"back8_top", ""},
    {"back8_right", ""},
    {"mouse", "mousea"},
    {"crosshair", "crosshaira"},
};

CMenuManager::CMenuManager()
{
    CurrentPadInUse = 0;
    m_field1ade = false;
    m_DeleteAllNextDefine = false;
    m_DeleteAllBoundControls = false;
    m_PrefsSubSystem = 0;
    SetDefaultPreferences(SCR_DISPLAY_ADVANCED);
    SetDefaultPreferences(SCR_CONTROLLER_CONFIG_PC);
    m_fieldec = NULL;
    pControlEdit = NULL;
    m_field1ae8 = false;
    m_PrefsLastUserTrackID = 0;
    m_ControlMethod = 0;
    CCamera::m_bUseMouse3rdPerson = true;
    ListSelection = 0;
    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;
    oldMousePosX = 0;
    oldMousePosY = 0;
    DisplayTheMouse = false;
    MouseInBounds = NO_SELECTION;
    m_field2c = 0;
    bPauseWhenInWidescreen = false;
    SetDefaultPreferences(SCR_AUDIO);
    SetDefaultPreferences(SCR_DISPLAY);
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_field5a = false;
    m_field5b = false;
    bFrontEnd_ReloadObrTxtGxt = false;
    m_PrefsLanguage = LANGUAGE_ENGLISH;
    m_PrefsKeyboardLanguage = LANGUAGE_ENGLISH;
    m_previousLanguage = LANGUAGE_ENGLISH;
    m_DisplayControllerOnFoot = false;
    m_field32 = false;
    m_field33 = false;
    m_field5c = false;
    m_fieldf4 = false;
    m_KeyPressedCode = -1;
    m_PrefsUseVibration = true;
    NEW_MAP_SCALE = MAP_MIN_SCALE;
    MAP_OFFSET_X = MAP_CENTRE_X;
    MAP_OFFSET_Y = MAP_CENTRE_Y;
}

void CMenuManager::Initialise()
{
    CurrentPadInUse = 0;
    TimeToStopPadShaking = 0;
    CurrentOption = 0;
    if (m_field1ade)
    {
        rw::Engine::setMultiSamplingLevels(m_PrefsAntiAliasing);
        m_field1ade = false;
    }
    CentreMousePointer();
    DisplayTheMouse = false;
    NEW_MAP_SCALE = MAP_MAX_SCALE;

    float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
    if (map_limit_left > 0.0f)
        MAP_OFFSET_X -= map_limit_left;
    if (map_limit_right < 640.0f)
        MAP_OFFSET_X += 640.0f - map_limit_right;
    if (map_limit_top > 0.0f)
        MAP_OFFSET_Y -= map_limit_top;
    if (map_limit_bottom < 448.0f)
        MAP_OFFSET_Y += 448.0f - map_limit_bottom;
    CRadar::SetMapCentreToPlayerCoords();

    if (!m_fieldf4)
    {
        CurrentScreen = SCR_MAIN;
        InOptionsMenu = true;
        oldMousePosX = 0;
        oldMousePosY = 0;
        DisplayTheMouse = false;
    }
    m_PrefsRadioStation = AudioEngine.GetCurrentRadioStationID();
    m_field30 = MENU_NONE;
    CTimer::StartUserPause();
}

void CMenuManager::LoadAllTextures()
{
    int32 FrontEndTxdId = -1;

    if (TexturesLoaded)
        return;

    CTimer::Stop();
    CStreaming::MakeSpaceFor(FRONTEND1_TXD_SIZE);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend1");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN1.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rw::Texture::CLAMP);
    }
    CTxdStore::PopCurrentTxd();

    CStreaming::MakeSpaceFor(FRONTEND_PC_TXD_SIZE);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend_pc");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN_pc.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rw::Texture::CLAMP);
    }
    CTxdStore::PopCurrentTxd();

    CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN2.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rw::Texture::CLAMP);
    }
    CTxdStore::PopCurrentTxd();

    TexturesLoaded = true;
    CTimer::Update();
}

void CMenuManager::UnloadTextures()
{
    int32 FrontEndTxdId;

    if (!TexturesLoaded)
        return;

    SwapTexturesRound(false);
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    TexturesLoaded = false;
}

void CMenuManager::SwapTexturesRound(bool loadMap)
{
    static bool TexturesSwapped;
    if (TexturesSwapped == loadMap)
        return;
    TexturesSwapped = loadMap;

    int32 FrontEndTxdId;

    if (!loadMap && CTxdStore::FindTxdSlot("frontend3"))
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN2.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rw::Texture::CLAMP);
        }
        CTxdStore::PopCurrentTxd();
    }
    else
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND3_TXD_SIZE);
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend3");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN3.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rw::Texture::CLAMP);
        }
        CTxdStore::PopCurrentTxd();
    }
}

void CMenuManager::ReloadTexturesForMods()
{
    if (!TexturesLoaded)
        return;
    UnloadTextures();
    LoadAllTextures();
}

void CMenuManager::ReloadTextForMods()
{
    bFrontEnd_ReloadObrTxtGxt = true;
    InitialiseChangedLanguageSettings(false);
}

void CMenuManager::InitialiseChangedLanguageSettings(bool ReInitControls)
{
    if (bFrontEnd_ReloadObrTxtGxt)
    {
        bFrontEnd_ReloadObrTxtGxt = false;
        CTimer::Stop();
        TheText.Load();
        CTimer::Update();

        if (ReInitControls)
            ControlsManager.ReinitControls();
    }
}

void CMenuManager::DrawFrontEnd()
{
    if (m_field32)
        return;

    CFont::SetAlphaFade(255.0f);
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    SetFrontEndRenderStates();
    MenuIsAbleToQuit = true;
    if (AudioEngine.IsRadioRetuneInProgress())
        MenuIsAbleToQuit = false;
    if (CurrentScreen == SCR_MAIN)
    {
        CurrentScreen = SCR_PAUSEMENU;
    }
    if (CurrentOption == 0 && aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        CurrentOption = 1;
    DrawBackground();
}

void CMenuManager::DrawBackground()
{
    if (!TexturesLoaded)
        return;

    static uint8 backgroundToDraw;

    switch (CurrentScreen)
    {
        case SCR_MAP:
        case SCR_CONTROLLER_REDEFINE:
            backgroundToDraw = 0;
            break;
        case SCR_AUDIO_MP3:
        case SCR_OPTIONS:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND3;
            break;
        case SCR_LANGUAGE:
        case SCR_QUIT:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND4;
            break;
        case SCR_CONTROLLER_CONFIG_PC:
        case SCR_CONTROLLER_MOUSESETTINGS:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND6;
            break;
        case SCR_AUDIO:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND5;
            break;
        case SCR_DISPLAY:
        case SCR_DISPLAY_ADVANCED:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND7;
            break;
        default:
            backgroundToDraw = SPRITEI_MENU_BACKGROUND8;
            break;
    }

    CRect BackGroundBox;
    if (backgroundToDraw)
    {
        // one case per background, in the enum's order
        switch (backgroundToDraw)
        {
            case SPRITEI_MENU_BACKGROUND2:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(256.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND3:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(256.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND4:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(256.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND5:
                BackGroundBox = CRect(RsGlobal.screenWidth / 2 - ScreenSizeX(128.0f), 0.0f, RsGlobal.screenWidth / 2 + ScreenSizeX(128.0f), ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND6:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(256.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND7:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(256.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(256.0f));
                break;
            case SPRITEI_MENU_BACKGROUND8:
                BackGroundBox = CRect(RsGlobal.screenWidth - ScreenSizeX(300.0f), 0.0f, RsGlobal.screenWidth, ScreenSizeY(200.0f));
                break;
        }
    }

    CSprite2d::DrawRect(CRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5), CRGBA(0, 0, 0, 255));
    if (backgroundToDraw)
        FrontEndSprites[backgroundToDraw].Draw(BackGroundBox, CRGBA(255, 255, 255, 255));

    if (CurrentScreen == SCR_MAP)
    {
        // PrintMap moves the map: the menu keeps where it was
        float OldMapScale = NEW_MAP_SCALE;
        float OldMapOffsetX = MAP_OFFSET_X;
        float OldMapOffsetY = MAP_OFFSET_Y;
        PrintMap();
        NEW_MAP_SCALE = OldMapScale;
        MAP_OFFSET_X = OldMapOffsetX;
        MAP_OFFSET_Y = OldMapOffsetY;
    }

    switch (CurrentScreen)
    {
        case SCR_CONTROLLER_REDEFINE:
            DrawControllerSetupScreen();
            break;
        case SCR_QUITTING_TO_OS:
            DrawQuitGameScreen();
            break;
        default:
            DrawStandardMenus(true);
            break;
    }

    if (DisplayWarningScreenForUnboundControls)
    {
        static uint32 LastFrame = GETTIMEINMILLISECONDS();
        static bool GetNewTime;
        if (GetNewTime)
        {
            LastFrame = GETTIMEINMILLISECONDS();
            GetNewTime = false;
        }

        switch (DisplayWarningScreenForUnboundControls)
        {
            case REDEFINE_ERROR_UNBOUND_FOOT:
                MessageScreen("FEC_ER3", false, false);
                break;
            case REDEFINE_ERROR_UNBOUND_VEHICLE:
                MessageScreen("FEC_ER2", false, false);
                break;
            default:
                MessageScreen("FEC_ERI", false, false);
                break;
        }

        RenderFontBuffer();
        if (GETTIMEINMILLISECONDS() - LastFrame > UNBOUND_WARNING_TIME ||
            (CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown() && GETTIMEINMILLISECONDS() - LastFrame > UNBOUND_WARNING_MIN_TIME))
        {
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
            GetNewTime = true;
        }
    }
    else if (DisplayWarningScreenForUserTrackScanning)
    {
        static uint32 LastFrame = GETTIMEINMILLISECONDS();
        static bool GetNewTime = true;
        MessageScreen("FEA_SMP", false, false);

        static int anim_x = 320;
        static int dir = -1;
        // a step per 30 Hz tick of real time, to move at any frame rate as at 30 fps
        for (uint32 tick = 0; tick < CTimer::ms_nRealTicks30; tick++)
        {
            if (!((CTimer::m_RealFrameCounter30 - tick) & 4))
                continue;
            anim_x -= dir;
            if (anim_x >= 370)
                dir = 1;
            if (anim_x <= 270)
                dir = -1;
        }
        CSprite2d::DrawRect(CRect(ScreenCentreX(270.0f), ScreenCentreY(245.0f), ScreenCentreX(375.0f), ScreenCentreY(250.0f)), CRGBA(50, 50, 50, 255));
        CSprite2d::DrawRect(CRect(ScreenCentreX(anim_x), ScreenCentreY(245.0f), ScreenCentreX(anim_x + 5), ScreenCentreY(250.0f)), CRGBA(225, 225, 225, 255));
        RenderFontBuffer();
        ResetHelperText();
        if (GetNewTime)
        {
            LastFrame = GETTIMEINMILLISECONDS();
            GetNewTime = false;
        }

        if (userTracksStuff.startUtraxThread() || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
        {
            if (GETTIMEINMILLISECONDS() - LastFrame > USER_TRACK_SCAN_MIN_TIME || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
            {
                // the scan's result is read and cleared twice, as by an inline of the user track player's
                int32 ScanResult = userTracksStuff.m_nScanState;
                if (ScanResult >= USER_TRACKS_SCAN_DONE && ScanResult <= USER_TRACKS_SCAN_FAILED)
                    userTracksStuff.m_nScanState = USER_TRACKS_SCAN_IDLE;
                if (ScanResult == USER_TRACKS_SCAN_DONE && !CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
                {
                    userTracksStuff.InitializeUtrax();
                    DisplayWarningScreenForUserTrackScanning = false;
                    GetNewTime = true;
                    SetHelperText(HELPER_SCAN_SUCCESS);
                }
                else
                {
                    ScanResult = userTracksStuff.m_nScanState;
                    if (ScanResult >= USER_TRACKS_SCAN_DONE && ScanResult <= USER_TRACKS_SCAN_FAILED)
                        userTracksStuff.m_nScanState = USER_TRACKS_SCAN_IDLE;
                    if (ScanResult == USER_TRACKS_SCAN_FAILED || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
                    {
                        DisplayWarningScreenForUserTrackScanning = false;
                        GetNewTime = true;
                        SetHelperText(HELPER_SCAN_FAILED);
                    }
                }
                DisplayHelperText(NULL);
            }
        }
    }
    else if (DisplayTheMouse)
    {
        CFont::RenderFontBuffer();
        int32 MouseTop = SCREEN_SCALE_Y(MAP_WINDOW_TOP);
        int32 MouseBottom = RsGlobal.screenHeight - SCREEN_SCALE_Y(MAP_WINDOW_TOP);
        int32 MouseLeft = SCREEN_SCALE_X(MAP_WINDOW_LEFT);
        int32 MouseRight = RsGlobal.screenWidth - SCREEN_SCALE_X(MAP_WINDOW_LEFT);
        // the map's crosshair, while it's being dragged
        if (CurrentScreen == SCR_MAP && CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn() && MousePosY > MouseTop && MousePosY < MouseBottom && MousePosX > MouseLeft &&
            MousePosX < MouseRight)
        {
            FrontEndSprites[SPRITEI_MOUSE_POINTER_CROSSHAIR].Draw(
                CRect(MousePosX + ScreenSizeX(6.0f), MousePosY + ScreenSizeY(3.0f), MousePosX + ScreenSizeX(24.0f), MousePosY + ScreenSizeY(21.0f)), CRGBA(100, 100, 100, 50));
            FrontEndSprites[SPRITEI_MOUSE_POINTER_CROSSHAIR].Draw(CRect(MousePosX, MousePosY, MousePosX + ScreenSizeX(18.0f), MousePosY + ScreenSizeY(18.0f)),
                                                                  CRGBA(255, 255, 255, 255));
        }
        else
        {
            FrontEndSprites[SPRITEI_MOUSE_POINTER].Draw(
                CRect(MousePosX + ScreenSizeX(6.0f), MousePosY + ScreenSizeY(3.0f), MousePosX + ScreenSizeX(24.0f), MousePosY + ScreenSizeY(21.0f)), CRGBA(100, 100, 100, 50));
            FrontEndSprites[SPRITEI_MOUSE_POINTER].Draw(CRect(MousePosX, MousePosY, MousePosX + ScreenSizeX(18.0f), MousePosY + ScreenSizeY(18.0f)), CRGBA(255, 255, 255, 255));
        }
    }
}

bool CMenuManager::IsOnMapScreen()
{
    return CurrentScreen == SCR_MAP;
}

void CMenuManager::DrawStandardMenus(bool DrawingCurrentScreen)
{
    float Y;
    int32 OptionLoop;
    char *pMainString, *pExtraString;
    char PrintString[64];
    bool OptionHighlighted;
    uint32 PIXELSPERLINE = 29;

    Y = 0.0f;
    OptionHighlighted = true;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 10.0f));
    CFont::SetRightJustifyWrap(ScreenCentreX(10.0f));
    CFont::SetCentreSize(ScreenSizeX(DEFAULT_SCREEN_WIDTH));

    switch (CurrentScreen)
    {
        case SCR_AUDIO:
            if (DrawingCurrentScreen)
                PrintRadioStationList();
            break;
    }

    if (DrawingCurrentScreen && aScreens[CurrentScreen].m_szTitle[0] != '\0')
    {
        if (CurrentScreen != SCR_MAP || !InOptionsMenu)
        {
            CFont::SetOrientation(FO_LEFT);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetScale(ScreenSizeX(MENU_TITLE_SCALE_X), ScreenSizeY(MENU_TITLE_SCALE_Y));
            CFont::SetEdge(1);
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::SetDropColor(HudColour.GetRGBA(HUD_COLOUR_BLACK));
            CFont::PrintString(ScreenCentreX(MENU_TITLE_X), ScreenCentreY(MENU_TITLE_Y), TheText.Get(aScreens[CurrentScreen].m_szTitle));
        }
    }

    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
    {
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 40.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        SetFontScaleLang(ScreenSizeX(0.7f * 0.7f), ScreenSizeY(1.2f));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(CRGBA(74, 90, 107, 255));
        switch (CurrentScreen)
        {
            case SCR_QUIT:
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
                break;
            default:
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
                break;
        }
        CFont::PrintString(ScreenCentreX(MENU_SUBTITLE_X), ScreenCentreY(MENU_SUBTITLE_Y), pMainString);
        CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 10.0f));
        CFont::SetRightJustifyWrap(ScreenCentreX(10.0f));
    }

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (m_EditingControlOptions)
            OptionHighlighted = false;
        DrawContollerScreenExtraText(-8);
    }

    int32 MenuOptionStartingX = MENU_OPTION_START_X;
    int32 MenuOptionStartingY = MENU_OPTION_START_Y;
    int32 MenuOptionTextSpace;
    int16 ArrowPosition = 0;
    int32 starting_count;
    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        starting_count = 1;
    else
        starting_count = 0;
    for (OptionLoop = 0; OptionLoop < NUM_MENU_ENTRIES; OptionLoop++)
    {
        MenuOptionTextSpace = MENU_OPTION_SPACING;
        pMainString = NULL;
        pExtraString = NULL;

        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        if (OptionLoop == CurrentOption && InOptionsMenu)
            CFont::SetColor(CRGBA(172, 203, 241, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        // m_Unknown10[0] is the entry's alignment: MENU_ALIGN_LEFT, MENU_ALIGN_RIGHT, anything else centred
        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
        {
            case MENU_ALIGN_LEFT:
                CFont::SetOrientation(FO_LEFT);
                break;
            case MENU_ALIGN_RIGHT:
                CFont::SetOrientation(FO_RIGHT);
                break;
            default:
                CFont::SetOrientation(FO_CENTRE);
                break;
        }

        // an entry with no position goes below the one before it (the first one at the top of the list)
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX == 0 && aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY == 0)
        {
            if (OptionLoop == 0 || (OptionLoop == 1 && starting_count == 1))
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MenuOptionStartingX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY = MenuOptionStartingY;
            }
            else
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY = aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY + MenuOptionTextSpace;
            }
        }

        // mod loader: a skipped entry isn't drawn
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_SUBTITLE && aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName[0] != '\0' &&
            !IsOptionSkipped(OptionLoop))
        {
            ArrowPosition = 0;
            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MOUSEJOYPAD)
            {
                if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                    pMainString = TheText.Get("FEC_MOU");
                else
                    pMainString = TheText.Get("FEJ_TIT");
            }
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName);

            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
                case MENUOPT_AUTO_RETUNE:
                    if (m_PrefsAutoRetune)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_BASS:
                    if (m_PrefsUseBass)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_CHANNEL:
                    pExtraString = (char*)AudioEngine.GetRadioStationName(m_PrefsRadioStation);
                    break;
                case MENUOPT_ONOFF_LEGEND:
                    if (m_PrefsShowLegend)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_SUBTITLES:
                    if (m_PrefsShowSubtitles)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_WIDESCREEN:
                    AsciiToGxtChar(CDraw::GetAspectRatioSettingName(m_PrefsUseWideScreen), PrintString);
                    pExtraString = PrintString;
                    break;
                case MENUOPT_LANGUAGE:
                    switch (m_PrefsLanguage)
                    {
                        case LANGUAGE_ENGLISH:
                            pExtraString = TheText.Get("FEL_ENG");
                            break;
                        case LANGUAGE_FRENCH:
                            pExtraString = TheText.Get("FEL_FRE");
                            break;
                        case LANGUAGE_GERMAN:
                            pExtraString = TheText.Get("FEL_GER");
                            break;
                        case LANGUAGE_ITALIAN:
                            pExtraString = TheText.Get("FEL_ITA");
                            break;
                        case LANGUAGE_SPANISH:
                            pExtraString = TheText.Get("FEL_SPA");
                            break;
                    }
                    break;
                case MENUOPT_RADAR_MODE:
                    switch (m_field24)
                    {
                        case RADAR_MODE_MAP_AND_BLIPS:
                            pExtraString = TheText.Get("FED_RDM");
                            break;
                        case RADAR_MODE_BLIPS_ONLY:
                            pExtraString = TheText.Get("FED_RDB");
                            break;
                        case RADAR_MODE_OFF:
                            pExtraString = TheText.Get("FEM_OFF");
                            break;
                    }
                    break;
                case MENUOPT_HUD_MODE:
                    if (m_PrefsDisplayHud)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_GALLERY:
                    if (m_PrefsSavePhotosToGallery)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_PLAY_MODE:
                    switch (m_PrefsPlayMode)
                    {
                        case AE_PLAY_MODE_RADIO:
                            pExtraString = TheText.Get("FEA_PR1");
                            break;
                        case AE_PLAY_MODE_RANDOM:
                            pExtraString = TheText.Get("FEA_PR2");
                            break;
                        case AE_PLAY_MODE_SEQUENTIAL:
                            pExtraString = TheText.Get("FEA_PR3");
                            break;
                    }
                    break;
                case MENUOPT_FX_QUALITY:
                    switch (g_fx.GetFxQuality())
                    {
                        case FX_QUALITY_LOW:
                            pExtraString = TheText.Get("FED_FXL");
                            break;
                        case FX_QUALITY_MEDIUM:
                            pExtraString = TheText.Get("FED_FXM");
                            break;
                        case FX_QUALITY_HIGH:
                            pExtraString = TheText.Get("FED_FXH");
                            break;
                        case FX_QUALITY_VERY_HIGH:
                            pExtraString = TheText.Get("FED_FXV");
                            break;
                    }
                    break;
                case MENUOPT_ONOFF_FRAME:
                    if (m_PrefsFrameLimiter)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_MIPMAP:
                    if (m_PrefsMipMap)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
                    if (m_PrefsAutoMediaScan)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_MS_Y_INVERSION:
                    if (MousePointerStateHelper.m_bUpAndDownInverted)
                        pExtraString = TheText.Get("FEM_OFF");
                    else
                        pExtraString = TheText.Get("FEM_ON");
                    break;
                case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
                    if (m_PrefsJoyLeftXInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
                    if (m_PrefsJoyLeftYInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
                    if (m_PrefsJoyRightXInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
                    if (m_PrefsJoyRightYInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
                    if (m_PrefsJoyLeftAxisInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
                    if (m_PrefsJoyRightAxisInvert)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                case MENUOPT_MOUSE_STEERING:
                    if (CVehicle::m_bEnableMouseSteering)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
                        CFont::SetColor(CRGBA(14, 30, 47, 255));
                    break;
                case MENUOPT_MOUSE_FLYING:
                    if (CVehicle::m_bEnableMouseFlying)
                        pExtraString = TheText.Get("FEM_ON");
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
                        CFont::SetColor(CRGBA(14, 30, 47, 255));
                    break;
                case MENUOPT_RESOLUTION:
                {
                    // windowed shows the window's size, greyed: changing the mode there breaks the video
                    if (IsWindowedMode())
                    {
                        StrPrintf(PrintString, "%d X %d", RsGlobal.screenWidth, RsGlobal.screenHeight);
                        pExtraString = PrintString;
                        CFont::SetColor(CRGBA(14, 30, 47, 255));
                        break;
                    }

                    // the mode's name, less what's in brackets and the spaces before it
                    char** VideoModes = GetVideoModeStringArray_();
                    int32 mode = m_PrefsResolutionDisp;
                    int32 modeCount = rw::Engine::getNumVideoModes();
                    if (mode < 0 || mode >= modeCount || !VideoModes[mode])
                        mode = rw::Engine::getCurrentVideoMode();

                    if (mode >= 0 && mode < modeCount && VideoModes[mode])
                    {
                        AsciiToGxtChar(VideoModes[mode], PrintString);
                    }
                    else if (mode >= 0 && mode < modeCount)
                    {
                        rw::VideoMode videoMode;
                        rw::Engine::getVideoModeInfo(&videoMode, mode);
                        StrPrintf(PrintString, "%dx%d", videoMode.width, videoMode.height); // the modes are all 32 bit
                    }
                    else
                    {
                        StrCopy(PrintString, "Unavailable");
                    }
                    for (int32 i = 0; PrintString[i] != '\0'; i++)
                    {
                        if (PrintString[i] == '(')
                        {
                            while (i > 0 && PrintString[i - 1] == ' ')
                                i--;
                            PrintString[i] = '\0';
                            break;
                        }
                    }
                    pExtraString = PrintString;
                    break;
                }
                case MENUOPT_ANTIALIASING:
                {
                    char aStr[16];
                    if (m_PrefsAntiAliasingDisp > 1)
                    {
                        StrPrintf(aStr, "%d", m_PrefsAntiAliasingDisp - 1);
                        AsciiToGxtChar(aStr, PrintString);
                        pExtraString = PrintString;
                    }
                    else
                        pExtraString = TheText.Get("FEM_OFF");
                    break;
                }
                case MENUOPT_CONTROLMETHOD:
                    switch (m_ControlMethod)
                    {
                        case CONTROL_METHOD_MOUSE_KEYBOARD:
                            pExtraString = TheText.Get("FET_SCN");
                            break;
                        case CONTROL_METHOD_JOYPAD:
                            pExtraString = TheText.Get("FET_CCN");
                            break;
                    }
                    break;
                // mod loader: its settings and the selected mod's
                case MENUOPT_ML_ENABLE_LOG:
                case MENUOPT_ML_LOG_FLUSH:
                case MENUOPT_ML_LOG_SIZE:
                case MENUOPT_ML_AUTO_REFRESH:
                case MENUOPT_ML_MOD_ENABLED:
                case MENUOPT_ML_MOD_PRIORITY:
                    pExtraString = CModLoaderMenu::GetOptionValue(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction);
                    break;
            }

            if (pMainString)
                CFont::PrintString(ScreenCentreX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX), ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY),
                                   pMainString);

            if (pExtraString)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(1);
                CFont::SetOrientation(FO_RIGHT);
                if (CurrentScreen == SCR_AUDIO && OptionLoop == 5)
                    CFont::SetScale(ScreenSizeX(0.56f), ScreenSizeY(1.0f));
                else
                    CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));
                CFont::PrintString(ScreenCentreX(DEFAULT_SCREEN_WIDTH - MENU_VALUE_RIGHT_MARGIN), ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pExtraString);
            }

            if (pMainString && OptionLoop == CurrentOption)
            {
                if (CurrentScreen != SCR_MAP)
                {
                    if (ArrowPosition == 0)
                    {
                        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
                        {
                            case MENU_ALIGN_LEFT:
                                ArrowPosition = ScreenCentreX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX) - ScreenSizeX(MENU_ARROW_GAP);
                                break;
                            case MENU_ALIGN_RIGHT:
                                ArrowPosition = ScreenCentreX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX) + ScreenSizeX(MENU_ARROW_GAP);
                                break;
                            default:
                                ArrowPosition =
                                    ScreenCentreX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX) - ScreenSizeX(MENU_ARROW_GAP) - CFont::GetStringWidth(pMainString, true) / 2;
                                break;
                        }
                    }
                    if (InOptionsMenu)
                        FrontEndSprites[SPRITEI_MENU_ARROW].Draw(CRect(ArrowPosition, ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY) - ScreenSizeY(5.0f),
                                                                       ScreenSizeX(32.0f) + ArrowPosition,
                                                                       ScreenCentreY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY) + ScreenSizeY(47.0f)),
                                                                 CRGBA(255, 255, 255, 255));
                }
            }

            if (m_PrefsResolutionDisp == m_PrefsResolution && !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsAntiAliasingDisp == m_PrefsAntiAliasing && !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution && !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing && !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing && strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentScreen == SCR_DISPLAY || CurrentScreen == SCR_DISPLAY_ADVANCED)
                {
                    m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution && strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentScreen == SCR_DISPLAY || CurrentScreen == SCR_DISPLAY_ADVANCED)
                {
                    m_PrefsResolutionDisp = m_PrefsResolution;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }

            // the sliders take 0 to 1: the brightness runs to 384, volumes to 64, the draw distance from 0.925 to 1.8
            int32 xbound = 0;
            int8 y_pos = 0;
            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
                case MENUOPT_SLIDER_BRIGHTNESS:
                    y_pos = SLIDER_Y;
                    xbound = DisplaySlider(ScreenCentreX(SLIDER_X), ScreenCentreY(y_pos), ScreenSizeY(SLIDER_START_HEIGHT), ScreenSizeY(SLIDER_END_HEIGHT),
                                           ScreenSizeX(SLIDER_LENGTH), m_field3c / BRIGHTNESS_MAX, ScreenSizeX(SLIDER_SEGMENT_WIDTH));
                    if (OptionLoop == CurrentOption && OptionHighlighted)
                    {
                        if (CheckHover(0, xbound - ScreenSizeX(SLIDER_SEGMENT_WIDTH), ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                            MouseInBounds = BRIGHTNESS_DN_MENU_ITEM;
                        else if (CheckHover(xbound + ScreenSizeX(SLIDER_SEGMENT_WIDTH), RsGlobal.screenWidth, ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                        {
                            MouseInBounds = BRIGHTNESS_UP_MENU_ITEM;
                            if (MousePosX < ScreenCentreX(SLIDER_X) || MousePosY < ScreenCentreY(y_pos) || MousePosY > ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT))
                                MouseInBounds = NO_SELECTION;
                        }
                        else
                            MouseInBounds = NO_SELECTION;
                    }
                    break;
                case MENUOPT_SLIDER_MUSICVOLUME:
                    y_pos = SLIDER_MUSIC_Y;
                    xbound = DisplaySlider(ScreenCentreX(SLIDER_X), ScreenCentreY(y_pos), ScreenSizeY(SLIDER_START_HEIGHT), ScreenSizeY(SLIDER_END_HEIGHT),
                                           ScreenSizeX(SLIDER_LENGTH), m_PrefsMusicVolume / (float)VOLUME_MAX, ScreenSizeX(SLIDER_SEGMENT_WIDTH));
                    if (OptionLoop == CurrentOption && OptionHighlighted)
                    {
                        if (CheckHover(0, xbound - ScreenSizeX(SLIDER_SEGMENT_WIDTH), ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                            MouseInBounds = MUSVOL_DN_MENU_ITEM;
                        else if (CheckHover(xbound + ScreenSizeX(SLIDER_SEGMENT_WIDTH), RsGlobal.screenWidth, ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                        {
                            MouseInBounds = MUSVOL_UP_MENU_ITEM;
                            if (MousePosX < ScreenCentreX(SLIDER_X) || MousePosY < ScreenCentreY(y_pos) || MousePosY > ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT))
                                MouseInBounds = NO_SELECTION;
                        }
                        else
                            MouseInBounds = NO_SELECTION;
                    }
                    break;
                case MENUOPT_SLIDER_SFXVOLUME:
                    y_pos = SLIDER_Y;
                    xbound = DisplaySlider(ScreenCentreX(SLIDER_X), ScreenCentreY(y_pos), ScreenSizeY(SLIDER_START_HEIGHT), ScreenSizeY(SLIDER_END_HEIGHT),
                                           ScreenSizeX(SLIDER_LENGTH), m_PrefsSfxVolume / (float)VOLUME_MAX, ScreenSizeX(SLIDER_SEGMENT_WIDTH));
                    if (OptionLoop == CurrentOption && OptionHighlighted)
                    {
                        if (CheckHover(0, xbound - ScreenSizeX(SLIDER_SEGMENT_WIDTH), ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                            MouseInBounds = SFXVOL_DN_MENU_ITEM;
                        else if (CheckHover(xbound + ScreenSizeX(SLIDER_SEGMENT_WIDTH), RsGlobal.screenWidth, ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                        {
                            MouseInBounds = SFXVOL_UP_MENU_ITEM;
                            if (MousePosX < ScreenCentreX(SLIDER_X) || MousePosY < ScreenCentreY(y_pos) || MousePosY > ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT))
                                MouseInBounds = NO_SELECTION;
                        }
                        else
                            MouseInBounds = NO_SELECTION;
                    }
                    break;
                case MENUOPT_SLIDER_LOD:
                    y_pos = SLIDER_Y;
                    xbound = DisplaySlider(ScreenCentreX(SLIDER_X), ScreenCentreY(y_pos), ScreenSizeY(SLIDER_START_HEIGHT), ScreenSizeY(SLIDER_END_HEIGHT),
                                           ScreenSizeX(SLIDER_LENGTH), (m_PrefsLOD - LOD_MIN) / LOD_RANGE, ScreenSizeX(SLIDER_SEGMENT_WIDTH));
                    if (OptionLoop == CurrentOption && OptionHighlighted)
                    {
                        if (CheckHover(0, xbound - ScreenSizeX(SLIDER_SEGMENT_WIDTH), ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                            MouseInBounds = LOD_DN_MENU_ITEM;
                        else if (CheckHover(xbound + ScreenSizeX(SLIDER_SEGMENT_WIDTH), RsGlobal.screenWidth, ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                        {
                            MouseInBounds = LOD_UP_MENU_ITEM;
                            if (MousePosX < ScreenCentreX(SLIDER_X) || MousePosY < ScreenCentreY(y_pos) || MousePosY > ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT))
                                MouseInBounds = NO_SELECTION;
                        }
                        else
                            MouseInBounds = NO_SELECTION;
                    }
                    break;
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    y_pos = SLIDER_Y;
                    xbound = DisplaySlider(ScreenCentreX(SLIDER_X), ScreenCentreY(y_pos), ScreenSizeY(SLIDER_START_HEIGHT), ScreenSizeY(SLIDER_END_HEIGHT),
                                           ScreenSizeX(SLIDER_LENGTH), CCamera::m_fMouseAccelHorzntl / MAX_HORIZ_MOUSE_ACCEL, ScreenSizeX(SLIDER_SEGMENT_WIDTH));
                    if (OptionLoop == CurrentOption && OptionHighlighted)
                    {
                        if (CheckHover(0, xbound - ScreenSizeX(SLIDER_SEGMENT_WIDTH), ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                            MouseInBounds = MS_SPD_DN_MENU_ITEM;
                        else if (CheckHover(xbound + ScreenSizeX(SLIDER_SEGMENT_WIDTH), RsGlobal.screenWidth, ScreenCentreY(y_pos), ScreenCentreY(y_pos + SLIDER_HOVER_HEIGHT)))
                        {
                            MouseInBounds = MS_SPD_UP_MENU_ITEM;
                            if (MousePosX < ScreenCentreX(SLIDER_X))
                                MouseInBounds = NO_SELECTION;
                        }
                        else
                            MouseInBounds = NO_SELECTION;
                    }
                    break;
            }

            if (pMainString)
                Y += CFont::GetNumberLines(60.0f, Y, pMainString) * PIXELSPERLINE;

            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction == MENUOPT_CHANNEL)
                Y += 70.0f;
        }
    }

    switch (CurrentScreen)
    {
        case SCR_AUDIO:
        case SCR_DISPLAY:
        case SCR_AUDIO_MP3:
        case SCR_DISPLAY_ADVANCED:
        case SCR_CONTROLLER_CONFIG_PC:
        case SCR_CONTROLLER_MOUSESETTINGS:
        case SCR_CONTROLLER_JOYPADSETTINGS:
            DisplayHelperText(NULL);
            break;
        // mod loader: its screens' helpers are its own
        case SCR_ML_MAIN:
        case SCR_ML_MODS:
        case SCR_ML_MOD:
            if (char* pHelperKey = CModLoaderMenu::GetHelperKey(CurrentScreen, CurrentOption))
                DisplayHelperText(pHelperKey);
            break;
    }
}

void CMenuManager::PrintRadioStationList()
{
    for (uint8 c = RS_CLASSIC_HIP_HOP; c < RS_OFF; c++)
    {
        if (m_PrefsRadioStation != c)
            FrontEndSprites[c].Draw(ScreenCentreX(47 * c - 3), ScreenCentreY(300.0f), ScreenSizeX(35.0f), ScreenSizeY(35.0f), CRGBA(255, 255, 255, 30));
    }
    if (m_PrefsRadioStation > 0 && m_PrefsRadioStation < RS_OFF)
        FrontEndSprites[m_PrefsRadioStation].Draw(ScreenCentreX(47 * m_PrefsRadioStation - 15), ScreenCentreY(290.0f), ScreenSizeX(60.0f), ScreenSizeY(60.0f),
                                                  CRGBA(255, 255, 255, 255));
}

// until the menu is open (InOptionsMenu) the map is a small frame round the player; then the whole map, with the
// zones not yet visited shaded, the blips, the place under the cursor and the legend. Z hides the menu
// the zone at a point of the map, at the player's height
static char* GetZoneNameForMap(float x, float y)
{
    CPed* pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
    CVector PlayerPos;
    if (pPlayerPed->m_nPedFlags.bInVehicle)
        PlayerPos = pPlayerPed->m_pMyVehicle->GetPosition();
    else
    {
        PlayerPos = pPlayerPed->GetPosition();
        CEntryExitManager::GetPositionRelativeToOutsideWorld(PlayerPos);
    }

    CVector CursorPos(x, y, PlayerPos.z);
    return (char*)CTheZones::FindSmallestZoneForPosition(&CursorPos, false)->GetTranslatedName();
}

void CMenuManager::PrintMap()
{
    static bool status;
    static uint32 MapTimeUpdater;

    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['Z'] || CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['z'])
    {
        InOptionsMenu = false;
        DisplayTheMouse = false;
    }

    DisplayingMap = true;
    CRadar::InitFrontEndMap();

    if (!InOptionsMenu)
    {
        if (m_field30 >= 0)
        {
            CMenuSystem::SwitchOffMenu(m_field30);
            m_field30 = MENU_NONE;
        }
        MAP_OFFSET_X = MAP_CENTRE_X;
        MAP_OFFSET_Y = MAP_SMALL_CENTRE_Y;
        NEW_MAP_SCALE = MAP_LIMIT_HALF_SIZE;

        // the map zooms out until the player is on it
        CVector PlayerCoors = FindPlayerCentreOfWorld_NoSniperShift(0);
        CVector2D PlayerPos(PlayerCoors);
        CVector2D RadarPos;
        CRadar::TransformRealWorldPointToRadarSpace(RadarPos, PlayerPos);
        CRadar::LimitRadarPoint(RadarPos);
        CVector2D ScreenPos;
        CRadar::TransformRadarPointToScreenSpace(ScreenPos, RadarPos);
        if (ScreenPos.x > MAP_OFFSET_X + MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= ScreenPos.x - (MAP_OFFSET_X + MAP_LIMIT_HALF_SIZE);
        else if (ScreenPos.y > MAP_OFFSET_Y + MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= ScreenPos.y - (MAP_OFFSET_Y + MAP_LIMIT_HALF_SIZE);
        else if (ScreenPos.x < MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= (MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE) - ScreenPos.x;
        else if (ScreenPos.y < MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= (MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE) - ScreenPos.y;
        if (NEW_MAP_SCALE < MAP_SMALL_MIN_SCALE)
            NEW_MAP_SCALE = MAP_SMALL_MIN_SCALE;
    }

    float SECTION_SCALE = (NEW_MAP_SCALE / (RADAR_NUM_TILES / 2));

    int32 max_n = StretchY(MAP_WINDOW_TOP);
    int32 max_s = StretchY(MAP_WINDOW_BOTTOM);
    int32 max_w = StretchX(MAP_WINDOW_LEFT);
    int32 max_e = StretchX(MAP_WINDOW_RIGHT);
    int32 i, j;

    float xxx = StretchX((MAP_OFFSET_X - NEW_MAP_SCALE));
    float yyy = StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE);

    // the full map waits 400ms after the menu opens, with a message
    if (InOptionsMenu)
    {
        if (m_field5a && !m_field5b)
        {
            MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
            status = false;
        }
        if (CTimer::m_snTimeInMillisecondsPauseMode - MapTimeUpdater > MAP_SHOW_DELAY)
            status = true;
    }
    else
    {
        MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
        status = false;
    }

    if (InOptionsMenu)
    {
        if (m_field5b)
            m_field5a = false;
        if (!status)
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
            SmallMessageScreen("FEM_PWT");
            m_field5b = true;
        }
        else
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(111, 137, 170, 255));
            for (i = 0; i < RADAR_NUM_TILES; i++)
            {
                for (j = 0; j < RADAR_NUM_TILES; j++)
                {
                    if (xxx + StretchX(SECTION_SCALE) * i > max_w - StretchX(SECTION_SCALE) && yyy + StretchY(SECTION_SCALE) * j > max_n - StretchY(SECTION_SCALE) &&
                        xxx + StretchX(SECTION_SCALE) * (i + 1) < max_e + StretchX(SECTION_SCALE) && yyy + StretchY(SECTION_SCALE) * (j + 1) < max_s + StretchY(SECTION_SCALE))
                    {
                        // no-op, a leftover matching probe
                        CModelInfo::GetModelInfo(i);
                        CRadar::DrawRadarSectionMap(i, j,
                                                    CRect(xxx + StretchX(SECTION_SCALE) * i, yyy + StretchY(SECTION_SCALE) * j, xxx + StretchX(SECTION_SCALE) * (i + 1),
                                                          yyy + StretchY(SECTION_SCALE) * (j + 1)));
                    }
                }
            }
        }
    }
    else
    {
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 145.0f), StretchY(MAP_OFFSET_Y - 145.0f), StretchX(MAP_OFFSET_X + 145.0f), StretchY(MAP_OFFSET_Y + 145.0f)),
                            CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 141.0f), StretchY(MAP_OFFSET_Y - 141.0f), StretchX(MAP_OFFSET_X + 141.0f), StretchY(MAP_OFFSET_Y + 141.0f)),
                            CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 140.0f), StretchY(MAP_OFFSET_Y - 140.0f), StretchX(MAP_OFFSET_X + 140.0f), StretchY(MAP_OFFSET_Y + 140.0f)),
                            CRGBA(111, 137, 170, 255));
        FrontEndSprites[SPRITEI_MAP].Draw(
            CRect(StretchX(MAP_OFFSET_X - NEW_MAP_SCALE), StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE), StretchX(MAP_OFFSET_X + NEW_MAP_SCALE), StretchY(MAP_OFFSET_Y + NEW_MAP_SCALE)),
            CRGBA(255, 255, 255, 255));
    }

    if (status || !InOptionsMenu)
    {
        NetDrawGangZones(true); // sa-mp: gang zones on the full map
        if (!CTheScripts::HideAllFrontEndMapBlips && !CRadar::ms_bPlayerIsOffTheMap)
            CRadar::DrawBlips();
    }

    if (InOptionsMenu)
    {
        char* AreaName = GetZoneNameForMap(m_field70, m_field74);
        uint8 BorderX = StretchX(MAP_BORDER_SIZE);
        uint8 BorderY = StretchY(MAP_BORDER_SIZE);

        // grey round the map, then black borders inside it
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, max_n), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, max_s, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, max_w, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(max_e, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, max_n - BorderY), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, max_s + BorderY, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, max_w - BorderX, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(max_e + BorderX, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));

        if (status)
        {
            if (!CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn())
            {
                CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
                CFont::SetWrapx(640.0f);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetScale(ScreenSizeX(0.8f), ScreenSizeY(0.8f));
                CFont::SetColor(CRGBA(225, 225, 225, 255));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::PrintString(max_e - StretchX(30.0f), max_s - StretchY(30.0f), AreaName);
            }

            if (m_PrefsShowLegend)
            {
                int32 halfy = (CRadar::MapLegendCounter - 1) / 2;
                int32 y_bottom = ScreenCentreY(100.0f);
                for (i = 0; i < halfy + 3; i++)
                    y_bottom += ScreenSizeY(19.0f);
                DrawWindow(CRect(ScreenCentreX(95.0f), ScreenCentreY(100.0f), ScreenCentreX(555.0f), y_bottom), "FE_MLG", 0, CRGBA(0, 0, 0, 190), SWIRLS_BOTH, true);

                CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 40.0f));
                CFont::SetRightJustifyWrap(ScreenCentreX(84.0f));
                CFont::SetDropShadowPosition(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetOrientation(FO_LEFT);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetScale(ScreenSizeX(0.3f), ScreenSizeY(0.55f));
                CFont::SetColor(CRGBA(172, 203, 241, 255));

                int32 y_position = ScreenCentreY(127.0f);
                int32 x_position = ScreenCentreX(160.0f);
                i = 0;
                if (CRadar::MapLegendCounter > 0)
                {
                    do
                    {
                        CRadar::DrawLegend(x_position, y_position, CRadar::MapLegendList[i]);
                        // two columns
                        if (i == halfy)
                        {
                            x_position = ScreenCentreX(350.0f);
                            y_position = ScreenCentreY(127.0f);
                        }
                        else
                            y_position += ScreenSizeY(19.0f);
                        i++;
                    }
                    while (i < CRadar::MapLegendCounter);
                }
            }
        }
    }

    if (status && m_field30 >= 0)
        CMenuSystem::Process(m_field30);
    DisplayingMap = false;
    CFont::SetWrapx(ScreenCentreX(DEFAULT_SCREEN_WIDTH - 10.0f));
    CFont::SetRightJustifyWrap(ScreenCentreX(10.0f));
    if (InOptionsMenu)
    {
        if (m_field30 >= 0)
            DisplayHelperText("FEH_MPB");
        else
            DisplayHelperText("FEH_MPH");
    }
    InOptionsMenu = true;
}

int32 CMenuManager::DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length, float Value, int seg_size)
{
    int32 SEGMENTS_IN_SLIDER = 16;
    int32 SLIDER_BAR_WIDTH = seg_size;

    int32 Segment;
    float BarX;
    float BarHeight;
    CRGBA Colour;

    int32 xpos_value = 0;
    for (Segment = 0; Segment < SEGMENTS_IN_SLIDER; Segment++)
    {
        BarX = Segment * Length / SEGMENTS_IN_SLIDER + ScreenX;
        BarHeight = (Segment * EndHeight + (SEGMENTS_IN_SLIDER - Segment) * StartHeight) / SEGMENTS_IN_SLIDER;
        if (Segment / (float)SEGMENTS_IN_SLIDER + 1.0f / (SEGMENTS_IN_SLIDER * 2) < Value)
        {
            Colour = CRGBA(172, 203, 241, 255);
            xpos_value = BarX;
        }
        else
            Colour = CRGBA(74, 90, 107, 255);
        CSprite2d::DrawRect(CRect(BarX + ScreenSizeX(2.0f), MAX(StartHeight, EndHeight) + ScreenY - BarHeight + ScreenSizeY(2.0f), BarX + SLIDER_BAR_WIDTH + ScreenSizeX(2.0f),
                                  MAX(StartHeight, EndHeight) + ScreenY + ScreenSizeY(2.0f)),
                            CRGBA(0, 0, 0, 200));
        CSprite2d::DrawRect(CRect(BarX, MAX(StartHeight, EndHeight) + ScreenY - BarHeight, BarX + SLIDER_BAR_WIDTH, MAX(StartHeight, EndHeight) + ScreenY), Colour);
    }
    return xpos_value;
}

void CMenuManager::Process()
{
    ZoneScopedN("CMenuManager::Process");
    if (m_field5c)
    {
        ProcessStreaming(m_field5b);
        UserInput();
    }
    SwitchMenuOnAndOff();
}

void CMenuManager::ProcessUserInput(bool GoDownMenu, bool GoUpMenu, bool EnterMenuOption, bool GoBackOneMenu, int8 LeftRight)
{
    if (CurrentScreen == SCR_QUITTING_TO_OS)
        return;
    if (CheckRedefineControlInput())
        return;

    // mod loader: the mods screen's typed search and its pages on left and right
    if (CModLoaderMenu::ProcessScreenInput(CurrentScreen, LeftRight))
        LeftRight = 0;
    // mod loader: a search can hide the current entry, the cursor goes on to the next one shown
    while (CurrentOption < NUM_MENU_ENTRIES - 1 && IsOptionSkipped(CurrentOption))
        CurrentOption++;

    // mod loader: skipped entries can come first or last, so each step wraps round past them
    if (GetNumberOfMenuOptions() > 1 && GoDownMenu)
    {
        if (CurrentScreen != SCR_MAP)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        do
        {
            CurrentOption++;
            if (CurrentOption >= NUM_MENU_ENTRIES || aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_NONE)
                CurrentOption = aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE ? 1 : 0;
        }
        while (IsOptionSkipped(CurrentOption));
    }

    if (GetNumberOfMenuOptions() > 1 && GoUpMenu)
    {
        if (CurrentScreen != SCR_MAP)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        int32 starting_option;
        if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
            starting_option = 1;
        else
            starting_option = 0;
        do
        {
            if (CurrentOption > starting_option)
                CurrentOption--;
            else
            {
                while (CurrentOption < NUM_MENU_ENTRIES - 1 && aScreens[CurrentScreen].m_aEntries[CurrentOption + 1].m_nAction != MENUOPT_NONE)
                    CurrentOption++;
            }
        }
        while (IsOptionSkipped(CurrentOption));
    }

    if (EnterMenuOption)
    {
        if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
        {
            m_EditingControlOptions = true;
            m_bJustEnteredOption = true;
            pControlEdit = &m_KeyPressedCode;
            MouseInBounds = NO_SELECTION;
        }
        ProcessMenuOptions(0, &GoBackOneMenu, EnterMenuOption);
        if (!GoBackOneMenu)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        }
    }

    if (LeftRight)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType == TI_OPTION)
        {
            ProcessMenuOptions(LeftRight, &GoBackOneMenu, false);
            CheckSliderMovement(LeftRight);
        }
    }

    if (GoBackOneMenu)
    {
        if (MenuIsAbleToQuit)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
            SwitchToNewScreen(SCREEN_GO_BACK);
        }
        else
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
    }
}

void CMenuManager::SwitchMenuOnAndOff()
{
    static uint16 SavedDisablePlayerControls;

    if (((!m_field5c || CurrentScreen == SCR_PAUSEMENU) && CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown() && (!TheCamera.m_WideScreenOn || bPauseWhenInWidescreen)) ||
        m_field32 || m_field33)
    {
        if (!AudioEngine.IsRadioRetuneInProgress())
        {
            m_field5c = !m_field5c;
            if (m_field32)
                m_field5c = false;
            if (m_field33)
                m_field5c = true;

            if (!m_field5c)
            {
                AudioEngine.StopRadio(NULL, false);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
                if (m_field30 >= 0)
                {
                    CMenuSystem::SwitchOffMenu(m_field30);
                    m_field30 = MENU_NONE;
                }
                CPad::GetPad(CurrentPadInUse)->Clear(false, true);
                CPad::GetPad(CurrentPadInUse)->ClearKeyBoardHistory();
                CPad::GetPad(CurrentPadInUse)->ClearMouseHistory();
                if (isCurrentModeFullscreen())
                {
                    DIReleaseMouse();
                    DInput_InitMouseDevice(!GuiCursorVisible()); // sa-mp: not under the gui cursor
                }
                SaveSettings();
                pControlEdit = NULL;
                m_fieldec = NULL;
                m_field1ae8 = false;
                m_field32 = false;
                m_field33 = false;
                m_EditingControlOptions = false;
                UnloadTextures();
                CTimer::EndUserPause();
                CTimer::Update();
                CPad::GetPad(CurrentPadInUse)->JustOutOfFrontEnd = true;
                CPad::GetPad(CurrentPadInUse)->LastTimeTouched = 0;
                CPad::GetPad(1)->LastTimeTouched = 0;
                GammaTable.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                if (m_fieldf4)
                {
                    CPlayerPed* pPlayer = FindPlayerPed();
                    if (pPlayer->GetWeapon()->m_eWeaponType != WEAPONTYPE_CAMERA || CTimer::m_snTimeInMilliseconds >= pPlayer->GetWeapon()->m_nTimer)
                    {
                        TheCamera.SetFadeColour(0, 0, 0);
                        TheCamera.Fade(0.0f, CCamera::FADE_OUT);
                        TheCamera.ProcessFade();
                        TheCamera.Fade(0.2f, CCamera::FADE_IN);
                    }
                }
                m_fieldf4 = false;
                CPad::GetPad(CurrentPadInUse)->DisablePlayerControls = SavedDisablePlayerControls;
            }
            else if (!m_fieldf4)
            {
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                SavedDisablePlayerControls = CPad::GetPad(CurrentPadInUse)->DisablePlayerControls;
                CPad::GetPad(CurrentPadInUse)->DisablePlayerControls = 1;
                CPad::GetPad(CurrentPadInUse)->Clear(false, true);
                CPad::GetPad(CurrentPadInUse)->ClearKeyBoardHistory();
                CPad::GetPad(CurrentPadInUse)->ClearMouseHistory();
                if (isCurrentModeFullscreen())
                {
                    DIReleaseMouse();
                    DInput_InitMouseDevice(false);
                }
                Initialise();
                LoadAllTextures();
                GammaTable.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
            }
        }
    }

    m_field33 = false;
    m_field32 = false;
}

void CMenuManager::DoSettingsBeforeStartingAGame()
{
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_field32 = true;
    if (m_field2c)
    {
        CRadar::ClearBlip(m_field2c);
        m_field2c = 0;
    }
    CHud::SetZoneName(NULL);
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    TheCamera.ProcessFade();
    TheCamera.Fade(2.0f, CCamera::FADE_IN);
}

// only the full-screen map keeps these stretched scales, the menu's own layout uses Skeleton.h's
// ScreenCentreX / ScreenCentreY / ScreenSizeX / ScreenSizeY (drawing and mouse tests alike)
float CMenuManager::StretchX(float x)
{
    if (RsGlobal.screenWidth == 640)
        return x;
    else
    {
        float new_size = RsGlobal.screenWidth * x / 640.0f;
        return new_size;
    }
}

float CMenuManager::StretchY(float y)
{
    if (RsGlobal.screenHeight == 448)
        return y;
    else
    {
        float new_size = RsGlobal.screenHeight * y / 448.0f;
        return new_size;
    }
}

void CMenuManager::ProcessMenuOptions(int8 LeftRight, bool* GoBackOneMenu, bool EnterMenuOption)
{
    if (ProcessPCMenuOptions(LeftRight, EnterMenuOption))
        return;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
        case MENUOPT_BACK:
            *GoBackOneMenu = true;
            break;
        case MENUOPT_ONOFF_SUBTITLES:
            m_PrefsShowSubtitles = !m_PrefsShowSubtitles;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_LEGEND:
            m_PrefsShowLegend = !m_PrefsShowLegend;
            break;
        case MENUOPT_ONOFF_WIDESCREEN:
            m_PrefsUseWideScreen = CDraw::CycleAspectRatioSetting(m_PrefsUseWideScreen, LeftRight);
            SaveSettings();
            break;
        case MENUOPT_HUD_MODE:
            m_PrefsDisplayHud = !m_PrefsDisplayHud;
            SaveSettings();
            break;
        case MENUOPT_ONOFF_INVERT_CONTROLS:
            CPad::bInvertLook4Pad = !CPad::bInvertLook4Pad;
            break;
        case MENUOPT_ONOFF_CONTDISPLAY:
            m_DisplayControllerOnFoot = !m_DisplayControllerOnFoot;
            break;
        case MENUOPT_AUTO_RETUNE:
            m_PrefsAutoRetune = !m_PrefsAutoRetune;
            AudioEngine.SetRadioAutoRetuneOnOff(m_PrefsAutoRetune);
            SaveSettings();
            break;
        case MENUOPT_ONOFF_BASS:
            m_PrefsUseBass = !m_PrefsUseBass;
            AudioEngine.SetBassEnhanceOnOff(m_PrefsUseBass);
            SaveSettings();
            break;
        case MENUOPT_CHANNEL:
            ScrollRadioStations(LeftRight);
            break;
        case MENUOPT_LANGUAGE:
            // cycles through the five languages; -99 is no language, so HasLanguageChanged reports a change
            if (LeftRight > 0)
            {
                if (m_PrefsLanguage == LANGUAGE_SPANISH)
                    m_PrefsLanguage = LANGUAGE_ENGLISH;
                else
                    m_PrefsLanguage++;
            }
            else
            {
                if (m_PrefsLanguage == LANGUAGE_ENGLISH)
                    m_PrefsLanguage = LANGUAGE_SPANISH;
                else
                    m_PrefsLanguage--;
            }
            m_previousLanguage = FRONTEND_NONE;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
            break;
        case MENUOPT_RADAR_MODE:
            m_field24 += LeftRight;
            if (m_field24 < 0)
                m_field24 = RADAR_MODE_OFF;
            if (m_field24 > RADAR_MODE_OFF)
                m_field24 = RADAR_MODE_MAP_AND_BLIPS;
            SaveSettings();
            break;
        case MENUOPT_YES:
        case MENUOPT_NO:
        case MENUOPT_JUMP:
            SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu);
            break;
    }
}

void CMenuManager::CheckSliderMovement(int8 LeftRight)
{
    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
        case MENUOPT_SLIDER_BRIGHTNESS:
            m_field3c += LeftRight * BRIGHTNESS_STEP;
            m_field3c = MAX(0, m_field3c);
            m_field3c = MIN(m_field3c, BRIGHTNESS_MAX);
            GammaTable.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, false);
            SaveSettings();
            break;
        case MENUOPT_SLIDER_MUSICVOLUME:
            m_PrefsMusicVolume += LeftRight * VOLUME_STEP;
            m_PrefsMusicVolume = MAX(0, m_PrefsMusicVolume);
            m_PrefsMusicVolume = MIN(m_PrefsMusicVolume, VOLUME_MAX);
            AudioEngine.SetMusicMasterVolume(m_PrefsMusicVolume);
            SaveSettings();
            break;
        case MENUOPT_SLIDER_SFXVOLUME:
            m_PrefsSfxVolume += LeftRight * VOLUME_STEP;
            m_PrefsSfxVolume = MAX(0, m_PrefsSfxVolume);
            m_PrefsSfxVolume = MIN(m_PrefsSfxVolume, VOLUME_MAX);
            AudioEngine.SetEffectsMasterVolume(m_PrefsSfxVolume);
            SaveSettings();
            break;
        case MENUOPT_SLIDER_LOD:
            if (LeftRight > 0)
                m_PrefsLOD += (LOD_MAX - LOD_MIN) / LOD_NUM_STEPS;
            else
                m_PrefsLOD -= (LOD_MAX - LOD_MIN) / LOD_NUM_STEPS;
            if (m_PrefsLOD > LOD_MAX)
                m_PrefsLOD = LOD_MAX;
            if (m_PrefsLOD < LOD_MIN)
                m_PrefsLOD = LOD_MIN;
            CRenderer::SetLodDistanceScale(m_PrefsLOD);
            SaveSettings();
            break;
        case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
            CCamera::m_fMouseAccelHorzntl += LeftRight * MAX_HORIZ_MOUSE_ACCEL / MOUSE_ACCEL_NUM_STEPS;
            CCamera::m_fMouseAccelHorzntl = MAX(MIN_HORIZONTAL_ACCEL, CCamera::m_fMouseAccelHorzntl);
            CCamera::m_fMouseAccelHorzntl = MIN(CCamera::m_fMouseAccelHorzntl, MAX_HORIZ_MOUSE_ACCEL);
            SaveSettings();
            break;
    }
}

void CMenuManager::SwitchToNewScreen(int8 newCurrentScreen)
{
    PreviousScreen = CurrentScreen;
    DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
    ResetHelperText();
    if (CurrentScreen == SCR_DISPLAY)
    {
        m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
        m_PrefsResolutionDisp = m_PrefsResolution;
    }

    if (newCurrentScreen && newCurrentScreen != SCREEN_GO_BACK)
    {
        CurrentOption = 0;
        CurrentScreen = newCurrentScreen;
    }

    if (newCurrentScreen == SCREEN_GO_BACK)
    {
        CurrentOption = aScreens[CurrentScreen].m_nParentOption;
        CurrentScreen = aScreens[CurrentScreen].m_nParentScreen;
    }
    else if (!newCurrentScreen)
    {
        CurrentScreen = aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu;
        CurrentOption = 0;
    }

    if (PreviousScreen == SCR_AUDIO)
    {
        AudioEngine.StopRadio(NULL, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    }
    if (CurrentScreen == SCR_AUDIO)
        AudioEngine.StartRadio(m_PrefsRadioStation, 0);

    // mod loader: leaving its menu applies the mods' changes
    CModLoaderMenu::OnScreenChange(PreviousScreen, CurrentScreen);
}

bool CMenuManager::CheckFrontEndUpInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetUpArrowJustDown() || CPad::GetPad(CurrentPadInUse)->GetAnaloguePadUp() || CPad::GetPad(CurrentPadInUse)->DPadUpJustDown();
}

bool CMenuManager::CheckFrontEndDownInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetDownArrowJustDown() || CPad::GetPad(CurrentPadInUse)->GetAnaloguePadDown() || CPad::GetPad(CurrentPadInUse)->DPadDownJustDown();
}

bool CMenuManager::CheckFrontEndLeftInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetLeftArrowJustDown() || CPad::GetPad(CurrentPadInUse)->GetAnaloguePadLeft() || CPad::GetPad(CurrentPadInUse)->DPadLeftJustDown();
}

bool CMenuManager::CheckFrontEndRightInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetRightArrowJustDown() || CPad::GetPad(CurrentPadInUse)->GetAnaloguePadRight() || CPad::GetPad(CurrentPadInUse)->DPadRightJustDown();
}

void CMenuManager::ScrollRadioStations(int8 direction)
{
    if (m_PrefsRadioStation)
    {
        m_PrefsRadioStation += direction;
        if (m_PrefsRadioStation <= 0)
            m_PrefsRadioStation = RS_OFF;
        if (m_PrefsRadioStation >= NUM_RADIO_STATIONS)
            m_PrefsRadioStation = RS_CLASSIC_HIP_HOP;
        AudioEngine.RetuneRadio(m_PrefsRadioStation);
        SaveSettings();
    }
}

void CMenuManager::AdditionalOptionInput(bool* pGoUpMenu, bool* pGoDownMenu)
{
    switch (CurrentScreen)
    {
        case SCR_MAP:
            if (!m_field5b)
            {
                // the map scrolls and zooms a step per 30 Hz tick of real time, where the original stepped
                // on frames at least MAP_PRESS_TIME apart, so it moves at any frame rate as at 30 fps. A wheel notch
                // is seen for one frame only, so it always zooms one step
                uint32 MapTicks = CTimer::ms_nRealTicks30;
                CVector2D radarPt;
                CVector2D screenPt;
                int32 max_n = MAP_WINDOW_TOP;
                int32 max_s = MAP_WINDOW_BOTTOM;
                int32 max_w = MAP_WINDOW_LEFT;
                int32 max_e = MAP_WINDOW_RIGHT;

                FrontEndMenuManager.DisplayingMap = true;

                float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
                CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

                float centre_pos_x = MAP_CENTRE_X - MAP_OFFSET_X;
                float centre_pos_y = MAP_CENTRE_Y - MAP_OFFSET_Y;
                float percentage_x = centre_pos_x / NEW_MAP_SCALE;
                float percentage_y = centre_pos_y / NEW_MAP_SCALE;

                if (m_field30 < 0)
                {
                    // the waypoint
                    if (CPad::GetPad(CurrentPadInUse)->ButtonCircleJustDown() ||
                        (CPad::GetPad(CurrentPadInUse)->GetRightMouseButtonJustDown() && !CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn()) ||
                        (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['T'] && !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['T']) ||
                        (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['t'] && !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['t']))
                    {
                        if (!CTheScripts::HideAllFrontEndMapBlips && !CRadar::ms_bPlayerIsOffTheMap)
                        {
                            if (m_field2c)
                            {
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                                CRadar::ClearBlip(m_field2c);
                                m_field2c = 0;
                            }
                            else
                            {
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                                m_field2c = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(m_field70, m_field74, 0.0f), 0, BLIPDISPLAY_BLIPONLY, "CODEWAY");
                                CRadar::SetBlipSprite(m_field2c, RADAR_SPRITE_WAYPOINT);
                            }
                        }
                    }

                    // zooming out
                    if (((CPad::GetPad(CurrentPadInUse)->NewState.LeftShoulder2 && !CPad::GetPad(CurrentPadInUse)->NewState.RightShoulder2) ||
                         CPad::GetPad(CurrentPadInUse)->GetMsWheelForward() || CPad::GetPad(CurrentPadInUse)->NewKeyState.kPGUP) &&
                        (MapTicks || CPad::GetPad(CurrentPadInUse)->GetMsWheelForward()))
                    {
                        if (NEW_MAP_SCALE < MAP_MAX_SCALE)
                        {
                            if (CPad::GetPad(CurrentPadInUse)->GetMsWheelForward())
                                NEW_MAP_SCALE += MAP_ZOOM_STEP + MAP_ZOOM_STEP_WHEEL;
                            else
                                NEW_MAP_SCALE += MAP_ZOOM_STEP * MapTicks;
                            float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                            float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                            MAP_OFFSET_X -= amount_to_adjust_x;
                            MAP_OFFSET_Y -= amount_to_adjust_y;
                        }
                        else
                            NEW_MAP_SCALE = MAP_MAX_SCALE;

                        CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

                        while (screenPt.x > max_e - MAP_CURSOR_MARGIN)
                        {
                            m_field70 -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.x < max_w + MAP_CURSOR_MARGIN)
                        {
                            m_field70 += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.y < max_n + MAP_CURSOR_MARGIN)
                        {
                            m_field74 -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                        while (screenPt.y > max_s - MAP_CURSOR_MARGIN)
                        {
                            m_field74 += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }

                    // zooming in
                    if (((CPad::GetPad(CurrentPadInUse)->NewState.RightShoulder2 && !CPad::GetPad(CurrentPadInUse)->NewState.LeftShoulder2) ||
                         CPad::GetPad(CurrentPadInUse)->GetMsWheelBackward() || CPad::GetPad(CurrentPadInUse)->NewKeyState.kPGDN) &&
                        (MapTicks || CPad::GetPad(CurrentPadInUse)->GetMsWheelBackward()))
                    {
                        if (NEW_MAP_SCALE > MAP_MIN_SCALE)
                        {
                            if (CPad::GetPad(CurrentPadInUse)->GetMsWheelBackward())
                                NEW_MAP_SCALE -= MAP_ZOOM_STEP + MAP_ZOOM_STEP_WHEEL;
                            else
                                NEW_MAP_SCALE -= MAP_ZOOM_STEP * MapTicks;
                            float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                            float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                            MAP_OFFSET_X -= amount_to_adjust_x;
                            MAP_OFFSET_Y -= amount_to_adjust_y;
                        }
                        else
                            NEW_MAP_SCALE = MAP_MIN_SCALE;
                    }

                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                    CRadar::LimitRadarPoint(radarPt);
                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

                    int16 XAxis;
                    int16 YAxis;

                    XAxis = 0;
                    YAxis = 0;
                    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kUP)
                        YAxis = -MAP_AXIS_MAX;
                    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kDOWN)
                        YAxis = MAP_AXIS_MAX;
                    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kLEFT)
                        XAxis = -MAP_AXIS_MAX;
                    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kRIGHT)
                        XAxis = MAP_AXIS_MAX;
                    if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX)
                        XAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX;
                    if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickY)
                        YAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickY;
                    if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX)
                        XAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX;
                    if (CPad::GetPad(CurrentPadInUse)->NewState.DPadUp)
                        YAxis = -(CPad::GetPad(CurrentPadInUse)->NewState.DPadUp * MAP_DPAD_SCALE);
                    if (CPad::GetPad(CurrentPadInUse)->NewState.DPadDown)
                        YAxis = CPad::GetPad(CurrentPadInUse)->NewState.DPadDown * MAP_DPAD_SCALE;
                    if (CPad::GetPad(CurrentPadInUse)->NewState.DPadLeft)
                        XAxis = -(CPad::GetPad(CurrentPadInUse)->NewState.DPadLeft * MAP_DPAD_SCALE);
                    if (CPad::GetPad(CurrentPadInUse)->NewState.DPadRight)
                        XAxis = CPad::GetPad(CurrentPadInUse)->NewState.DPadRight * MAP_DPAD_SCALE;

                    // the mouse: held down on the map it moves the map, else the cursor follows it
                    uint8 ScrollSpeed = MAP_SCROLL_SPEED_KEYS;
                    bool bMoveMap = false;
                    if (DisplayTheMouse)
                    {
                        ScrollSpeed = MAP_SCROLL_SPEED_MOUSE;
                        if (MousePosY > StretchY(MAP_WINDOW_TOP) && MousePosY < StretchY(MAP_WINDOW_BOTTOM) && MousePosX > StretchX(MAP_WINDOW_LEFT) &&
                            MousePosX < StretchX(MAP_WINDOW_RIGHT))
                        {
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            if (CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn())
                            {
                                bMoveMap = true;
                                if (MousePosX < RsGlobal.screenWidth / 2)
                                    XAxis = -(MAP_AXIS_MAX - MousePosX / StretchX(MAP_CENTRE_X) * MAP_AXIS_MAX);
                                else if (MousePosX > RsGlobal.screenWidth / 2)
                                    XAxis = (MousePosX - StretchX(MAP_CENTRE_X)) / StretchX(MAP_CENTRE_X) * MAP_AXIS_MAX;
                                if (MousePosY < RsGlobal.screenHeight / 2)
                                    YAxis = -(MAP_AXIS_MAX - MousePosY / StretchY(MAP_CENTRE_Y) * MAP_AXIS_MAX);
                                else if (MousePosY > RsGlobal.screenHeight / 2)
                                    YAxis = (MousePosY - StretchY(MAP_CENTRE_Y)) / StretchY(MAP_CENTRE_Y) * MAP_AXIS_MAX;
                            }
                            else
                            {
                                XAxis = 0;
                                YAxis = 0;
                                while (MousePosX < StretchX(screenPt.x) && screenPt.x > max_w + MAP_CURSOR_MARGIN)
                                {
                                    m_field70 -= MAP_MOUSE_DRAG_STEP;
                                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                    CRadar::LimitRadarPoint(radarPt);
                                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                                }
                                while (MousePosX > StretchX(screenPt.x) && screenPt.x < max_e - MAP_CURSOR_MARGIN)
                                {
                                    m_field70 -= -MAP_MOUSE_DRAG_STEP;
                                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                    CRadar::LimitRadarPoint(radarPt);
                                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                                }
                                while (MousePosY < StretchY(screenPt.y) && screenPt.y > max_n + MAP_CURSOR_MARGIN)
                                {
                                    m_field74 += MAP_MOUSE_DRAG_STEP;
                                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                    CRadar::LimitRadarPoint(radarPt);
                                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                                }
                                while (MousePosY > StretchY(screenPt.y) && screenPt.y < max_s - MAP_CURSOR_MARGIN)
                                {
                                    m_field74 -= MAP_MOUSE_DRAG_STEP;
                                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                    CRadar::LimitRadarPoint(radarPt);
                                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                                }
                            }
                        }
                    }
                    else
                        bMoveMap = true;

                    // the map moves until it reaches its edge, then the cursor does
                    if (XAxis > 0)
                    {
                        if (map_limit_right <= max_e || screenPt.x < MAP_CENTRE_X || !bMoveMap)
                        {
                            if (MapTicks && screenPt.x < max_e - MAP_CURSOR_MARGIN)
                                m_field70 -= (-XAxis / MAP_AXIS_MAX) * (ScrollSpeed * MAP_SCROLL_STEP) * MapTicks;
                        }
                        else
                        {
                            MAP_OFFSET_X -= (XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP * MapTicks;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_right > max_e && screenPt.x < MAP_CENTRE_X)
                            {
                                m_field70 += 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (XAxis < 0)
                    {
                        if (map_limit_left >= max_w || screenPt.x > MAP_CENTRE_X || !bMoveMap)
                        {
                            if (MapTicks && screenPt.x > max_w + MAP_CURSOR_MARGIN)
                                m_field70 += ScrollSpeed * MAP_SCROLL_STEP * (XAxis / MAP_AXIS_MAX) * MapTicks;
                        }
                        else
                        {
                            MAP_OFFSET_X += (-XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP * MapTicks;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_left < max_w && screenPt.x > MAP_CENTRE_X)
                            {
                                m_field70 -= 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (YAxis > 0)
                    {
                        if (map_limit_bottom <= max_s || screenPt.y < MAP_CENTRE_Y || !bMoveMap)
                        {
                            if (MapTicks && screenPt.y < max_s - MAP_CURSOR_MARGIN)
                                m_field74 -= ScrollSpeed * MAP_SCROLL_STEP * (YAxis / MAP_AXIS_MAX) * MapTicks;
                        }
                        else
                        {
                            MAP_OFFSET_Y -= (YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP * MapTicks;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_bottom > max_s && screenPt.y < MAP_CENTRE_Y)
                            {
                                m_field74 -= 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                    if (YAxis < 0)
                    {
                        if (map_limit_top >= max_n || screenPt.y > MAP_CENTRE_Y || !bMoveMap)
                        {
                            if (MapTicks && screenPt.y > max_n + MAP_CURSOR_MARGIN)
                                m_field74 += (-YAxis / MAP_AXIS_MAX) * (ScrollSpeed * MAP_SCROLL_STEP) * MapTicks;
                        }
                        else
                        {
                            MAP_OFFSET_Y += (-YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP * MapTicks;
                            CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            while (map_limit_top < max_n && screenPt.y > MAP_CENTRE_Y)
                            {
                                m_field74 += 1.0f;
                                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }

                    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
                    if (map_limit_left > max_w)
                        MAP_OFFSET_X -= map_limit_left - max_w;
                    if (map_limit_right < max_e)
                        MAP_OFFSET_X += max_e - map_limit_right;
                    if (map_limit_top > max_n)
                        MAP_OFFSET_Y -= map_limit_top - max_n;
                    if (map_limit_bottom < max_s)
                        MAP_OFFSET_Y += max_s - map_limit_bottom;

                    if (m_field70 > RADAR_MAP_HALF_WIDTH)
                        m_field70 = RADAR_MAP_HALF_WIDTH;
                    if (m_field70 < -RADAR_MAP_HALF_WIDTH)
                        m_field70 = -RADAR_MAP_HALF_WIDTH;
                    if (m_field74 > RADAR_MAP_HALF_WIDTH)
                        m_field74 = RADAR_MAP_HALF_WIDTH;
                    if (m_field74 < -RADAR_MAP_HALF_WIDTH)
                        m_field74 = -RADAR_MAP_HALF_WIDTH;
                }

                // space held shows the legend's groups (m_field45) as a menu of their own, to switch on and off
                char BlipText[NUM_MAP_LEGEND_GROUPS][10];
                if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii[' '] && CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii[' '] && m_field30 == MENU_NONE)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    m_field30 = CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, "FEP_OPT", StretchX(77.0f), StretchY(250.0f), StretchX(100.0f), 2, true, true, true);
                    CMenuSystem::InsertItems(m_field30, 0, NULL, "FED_BL1", "FED_BL2", "FED_BL3", "FED_BL4", "FED_BL5", NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                    if (m_field45[0])
                        StrCopy(BlipText[0], "FEM_ON");
                    else
                        StrCopy(BlipText[0], "FEM_OFF");
                    if (m_field45[1])
                        StrCopy(BlipText[1], "FEM_ON");
                    else
                        StrCopy(BlipText[1], "FEM_OFF");
                    if (m_field45[2])
                        StrCopy(BlipText[2], "FEM_ON");
                    else
                        StrCopy(BlipText[2], "FEM_OFF");
                    if (m_field45[3])
                        StrCopy(BlipText[3], "FEM_ON");
                    else
                        StrCopy(BlipText[3], "FEM_OFF");
                    if (m_field45[4])
                        StrCopy(BlipText[4], "FEM_ON");
                    else
                        StrCopy(BlipText[4], "FEM_OFF");
                    CMenuSystem::InsertItems(m_field30, 1, NULL, BlipText[0], BlipText[1], BlipText[2], BlipText[3], BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                }
                if (m_field30 >= 0)
                {
                    int8 Accepted = CMenuSystem::CheckForAccept(m_field30);
                    if (Accepted >= 0)
                    {
                        m_field45[Accepted] = !m_field45[Accepted];
                        if (m_field45[0])
                            StrCopy(BlipText[0], "FEM_ON");
                        else
                            StrCopy(BlipText[0], "FEM_OFF");
                        if (m_field45[1])
                            StrCopy(BlipText[1], "FEM_ON");
                        else
                            StrCopy(BlipText[1], "FEM_OFF");
                        if (m_field45[2])
                            StrCopy(BlipText[2], "FEM_ON");
                        else
                            StrCopy(BlipText[2], "FEM_OFF");
                        if (m_field45[3])
                            StrCopy(BlipText[3], "FEM_ON");
                        else
                            StrCopy(BlipText[3], "FEM_OFF");
                        if (m_field45[4])
                            StrCopy(BlipText[4], "FEM_ON");
                        else
                            StrCopy(BlipText[4], "FEM_OFF");
                        CMenuSystem::InsertItems(m_field30, 1, NULL, BlipText[0], BlipText[1], BlipText[2], BlipText[3], BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                        if (CMenuSystem::CheckForSelected(m_field30) == NUM_MAP_LEGEND_GROUPS - 1)
                            CMenuSystem::SetActiveMenuItem(m_field30, 0);
                        else
                            CMenuSystem::SetActiveMenuItem(m_field30, CMenuSystem::CheckForSelected(m_field30) + 1);
                    }
                    if (!CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii[' '] && !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii[' '])
                    {
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                        CMenuSystem::SwitchOffMenu(m_field30);
                        m_field30 = MENU_NONE;
                    }
                }

                // L shows and hides the legend
                if ((CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['L'] && !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['L']) ||
                    (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['l'] && !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['l']))
                    m_PrefsShowLegend = !m_PrefsShowLegend;

                FrontEndMenuManager.DisplayingMap = false;
            }
            break;
    }
}

void CMenuManager::SetFrontEndRenderStates()
{
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
}

void CMenuManager::SetDefaultPreferences(int8 ScreenToDefault)
{
    switch (ScreenToDefault)
    {
        case SCR_AUDIO:
            m_PrefsSfxVolume = VOLUME_MAX;
            m_PrefsMusicVolume = VOLUME_MAX;
            m_PrefsUseBass = true;
            m_PrefsAutoRetune = true;
            m_PrefsAutoMediaScan = false;
            m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
            AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
            AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
            AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
            AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
            break;
        case SCR_DISPLAY:
        case SCR_DISPLAY_ADVANCED:
            g_fx.SetFxQuality(FX_QUALITY_HIGH);
            m_field3c = BRIGHTNESS_DEFAULT;
            GammaTable.setGamma(GAMMA_DEFAULT, true);
            m_PrefsLOD = LOD_DEFAULT;
            CRenderer::SetLodDistanceScale(m_PrefsLOD);
            m_PrefsFrameLimiter = FRAME_LIMITER_FPSLIMIT;
            m_PrefsDisplayHud = true;
            m_PrefsSavePhotosToGallery = true;
            m_PrefsMipMap = true;
            m_PrefsAntiAliasing = 1;
            m_PrefsAntiAliasingDisp = 1;
            m_PrefsUseWideScreen = ASPECT_RATIO_DEFAULT;
            m_PrefsShowLegend = false;
            m_field24 = 0;
            m_PrefsResolutionDisp = m_PrefsResolution;
            for (int32 i = 0; i < NUM_MAP_LEGEND_GROUPS; i++)
                m_field45[i] = true;
            m_PrefsShowSubtitles = false;
            break;
        case SCR_CONTROLLER_CONFIG_PC:
            m_ControlMethod = 0;
            MousePointerStateHelper.SetUpAndDownInverted(false);
            CVehicle::m_bEnableMouseSteering = false;
            CCamera::m_fMouseAccelHorzntl = MOUSE_ACCEL_DEFAULT;
            CCamera::m_bUseMouse3rdPerson = true;
            CVehicle::m_bEnableMouseFlying = true;
            m_PrefsJoyLeftXInvert = false;
            m_PrefsJoyLeftYInvert = false;
            m_PrefsJoyRightXInvert = false;
            m_PrefsJoyRightYInvert = false;
            m_PrefsJoyLeftAxisInvert = false;
            m_PrefsJoyRightAxisInvert = false;
            break;
    }
}

void CMenuManager::CalculateMapLimits(float* pTop, float* pBottom, float* pLeft, float* pRight)
{
    *pTop = (MAP_OFFSET_Y - NEW_MAP_SCALE);
    *pBottom = (MAP_OFFSET_Y + NEW_MAP_SCALE);
    *pLeft = (MAP_OFFSET_X - NEW_MAP_SCALE);
    *pRight = (MAP_OFFSET_X + NEW_MAP_SCALE);
}

bool CMenuManager::HasLanguageChanged()
{
    if (m_previousLanguage != m_PrefsLanguage)
    {
        m_previousLanguage = m_PrefsLanguage;
        return true;
    }
    return false;
}

void CMenuManager::ProcessStreaming(bool bLoadAllModels)
{
    if (m_field5c && CurrentScreen == SCR_MAP && InOptionsMenu && !m_field5a)
    {
        float SECTION_SCALE = NEW_MAP_SCALE / (RADAR_NUM_TILES / 2);

        float xxx = MAP_OFFSET_X - NEW_MAP_SCALE;
        float yyy = MAP_OFFSET_Y - NEW_MAP_SCALE;

        // stream in the map's sections (12x12) on screen or within three sections of it, and drop the others
        for (uint8 i = 0; i < RADAR_NUM_TILES; i++)
        {
            for (uint8 j = 0; j < RADAR_NUM_TILES; j++)
            {
                if (xxx + i * SECTION_SCALE > MAP_WINDOW_LEFT - SECTION_SCALE * MAP_STREAM_MARGIN && yyy + j * SECTION_SCALE > MAP_WINDOW_TOP - SECTION_SCALE * MAP_STREAM_MARGIN &&
                    xxx + (i + 1) * SECTION_SCALE < MAP_WINDOW_RIGHT + SECTION_SCALE * MAP_STREAM_MARGIN &&
                    yyy + (j + 1) * SECTION_SCALE < MAP_WINDOW_BOTTOM + SECTION_SCALE * MAP_STREAM_MARGIN)
                    CRadar::RequestMapSection(i, j);
                else
                    CRadar::RemoveMapSection(i, j);
            }
        }

        if (!bLoadAllModels)
            CStreaming::LoadRequestedModels();
        else
        {
            CStreaming::LoadAllRequestedModels(false);
            m_field5b = false;
        }
    }
}

uint8 CMenuManager::GetNumberOfMenuOptions()
{
    static int32 oldCurrentScreen = FRONTEND_NONE;
    static uint8 num_options = 0;

    if (CurrentScreen != SCR_MAP)
    {
        if (oldCurrentScreen != CurrentScreen)
        {
            num_options = 0;
            for (uint8 c = 0; c < NUM_MENU_ENTRIES; c++)
            {
                if (aScreens[CurrentScreen].m_aEntries[c].m_nAction == MENUOPT_NONE)
                    break;
                // mod loader: nor the entries it hides
                if (aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENU_SUBTITLE && !IsOptionSkipped(c))
                    num_options++;
            }
            oldCurrentScreen = CurrentScreen;
        }
        return num_options;
    }
    return 2;
}

// mod loader: what the cursor passes over and isn't drawn or counted
bool CMenuManager::IsOptionSkipped(int32 option)
{
    return aScreens[CurrentScreen].m_aEntries[option].m_nAction == MENUOPT_SKIP || CModLoaderMenu::IsOptionHidden(CurrentScreen, option);
}

// SetFontScaleLang: French, German, Italian and Spanish text is this much narrower
#define FONT_EUROPEAN_SCALE_X 0.8f

void CMenuManager::SetFontScaleLang(float fWidth, float fHeight)
{
    switch ((int32)m_PrefsLanguage)
    {
        case LANGUAGE_FRENCH:
            fWidth *= FONT_EUROPEAN_SCALE_X;
            break;
        case LANGUAGE_GERMAN:
            fWidth *= FONT_EUROPEAN_SCALE_X;
            break;
        case LANGUAGE_ITALIAN:
            fWidth *= FONT_EUROPEAN_SCALE_X;
            break;
        case LANGUAGE_SPANISH:
            fWidth *= FONT_EUROPEAN_SCALE_X;
            break;
    }

    CFont::SetScale(fWidth, fHeight);
}

void CMenuManager::DrawWindow(const CRect& Rectangle, const char* Header, uint8 FadedAmount, CRGBA colour, uint8 swirls, bool background)
{
    float pos;

    if (background)
        CSprite2d::DrawRect(Rectangle, colour);
    if (Header && Header[0])
    {
        CFont::SetWrapx(Rectangle.right);
        CFont::SetColor(CRGBA(225 - FadedAmount, 225 - FadedAmount, 225 - FadedAmount, 255));
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetFontStyle(FO_FONT_STYLE_BANK);
        SetFontScaleLang((RsGlobal.screenWidth / 640.0f), 1.4f * (RsGlobal.screenHeight / 448.0f));
        if (Rectangle.bottom < Rectangle.top)
            pos = Rectangle.bottom;
        else
            pos = Rectangle.top;
        CFont::PrintString(Rectangle.left + 10.0f * (RsGlobal.screenWidth / 640.0f), pos - 16.0f * (RsGlobal.screenHeight / 448.0f), TheText.Get(Header));
    }
}

void CMenuManager::DrawWindowedText(float x, float y, float width, char* Header, char* Body, uint8 align)
{
    CRect TextBox;

    CFont::SetWrapx(x + width - ScreenSizeX(10.0f));
    CFont::SetRightJustifyWrap(x - width + ScreenSizeX(10.0f));
    CFont::SetCentreSize(width - 2.0f * ScreenSizeX(10.0f));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(align);
    CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));
    CFont::GetTextRect(&TextBox, x, y, TheText.Get(Body));
    TextBox.left -= 4.0f;
    TextBox.bottom += ScreenSizeY(22.0f);
    CSprite2d::DrawRect(TextBox, CRGBA(0, 0, 0, 190));

    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(2);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    SetFontScaleLang(ScreenSizeX(1.1f), ScreenSizeY(1.4f));
    CFont::SetWrapx(TextBox.right);
    if (Header && Header[0])
        CFont::PrintString(TextBox.left + ScreenSizeX(20.0f), TextBox.top - ScreenSizeY(16.0f), TheText.Get(Header));

    if (Body && Body[0])
    {
        CFont::SetWrapx(x + width - ScreenSizeX(10.0f));
        CFont::SetRightJustifyWrap(x - width + ScreenSizeX(10.0f));
        CFont::SetCentreSize(width - 2.0f * ScreenSizeX(10.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetOrientation(align);
        CFont::SetScale(ScreenSizeX(0.7f), ScreenSizeY(1.0f));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::PrintString(x, ScreenSizeY(15.0f) + y, TheText.Get(Body));
    }
}

void CMenuManager::MessageScreen(const char* pMsg, bool bClearScreen, bool bLoadingScreen)
{
    if (!bLoadingScreen)
    {
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
        if (bClearScreen)
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    }
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    CRect ScreenRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight);
    CRGBA ScreenColor(255, 255, 255, 255);
    if (bClearScreen)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    SmallMessageScreen(pMsg);
    RenderFontBuffer();
}

CMenuManager::~CMenuManager()
{
    UnloadTextures();
}

void CMenuManager::SmallMessageScreen(const char* pMsg)
{
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetCentreSize(ScreenSizeX(430.0f));
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::SetDropShadowPosition(0);
    CFont::SetScale(ScreenSizeX(0.56f), ScreenSizeY(1.0f));
    DrawWindow(CRect(ScreenCentreX(95.0f), ScreenCentreY(125.0f), ScreenCentreX(DEFAULT_SCREEN_WIDTH - 95.0f), ScreenCentreY(DEFAULT_SCREEN_HEIGHT - 165.0f)), NULL, 0,
               CRGBA(0, 0, 0, 255), SWIRLS_NONE, true);

    int32 num_lines = CFont::GetNumberLines(ScreenCentreX(320.0f), ScreenCentreY(135.0f), TheText.Get(pMsg));
    int32 y_position;
    if (num_lines > 1)
        y_position = ScreenCentreY(200.0f) - num_lines * ScreenSizeY(9.0f);
    else
        y_position = ScreenCentreY(190.0f);

    CFont::PrintString(ScreenCentreX(320.0f), y_position, TheText.Get(pMsg));
}
