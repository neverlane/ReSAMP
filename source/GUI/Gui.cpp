#include "Gui.h"

#include "../App/Input/Keyboard.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioStream.h"
#include "../Core/Charset.h"
#include "../Core/Console.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../Network/CustomModels/CustomModels.h"
#include "../Network/LocalPlayer.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/LabelPool.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Network/Pools/TextDrawPool.h"
#include "../Network/SyncRecord.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Font.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/ScreenScale.h"
#include "ClientConfig.h"
#include "DXUT/DXUTGui.h"
#include "DXUT/FontFace.h"
#include "Menu/ImGuiMenu.h"
#include "Screenshot.h"
#include "TextDraw/ModelPreview.h"
#include "Windows/CmdProcs.h"

#include <tracy/Tracy.hpp>

static bool s_initialised;
static int s_fontScreenWidth;
static int s_layoutWidth, s_layoutHeight;

CDXUTDialogResourceManager* g_pDialogResources;
CDXUTDialog* g_pGameUiDialog;
CDXUTDialog* g_pSpawnDialog;
CDXUTDialog* g_pScoreboardDialog;
CDXUTDialog* g_pServerDialog;
CDXUTDialog* g_pDownloadDialog;

// samp's dialog callbacks (gui.cpp ClientGui*Event)

static void CALLBACK GuiScoreboardEvent(UINT event, int id, CDXUTControl* control, void* context)
{
    if (event == EVENT_LISTBOX_ITEM_DBLCLK && pScoreBoard)
        pScoreBoard->SendNotification();
}

static void CALLBACK GuiInputEvent(UINT event, int id, CDXUTControl* control, void* context)
{
    if (id == 1 && event == EVENT_EDITBOX_STRING && pCmdWindow && !pCmdWindow->IsImeActive())
        pCmdWindow->ProcessInput();
}

static void CALLBACK GuiSpawnEvent(UINT event, int id, CDXUTControl* control, void* context)
{
    if (event == EVENT_BUTTON_CLICKED && pSpawnScreen)
        pSpawnScreen->OnButton(id);
}

static void CALLBACK GuiDialogEvent(UINT event, int id, CDXUTControl* control, void* context)
{
    if (!pDialog)
        return;
    switch (id)
    {
        case 19:
            if (event == EVENT_EDITBOX_STRING)
            {
                if (!(pCmdWindow && pCmdWindow->IsImeActive()))
                    pDialog->Close(1);
                return;
            }
            break;
        case 20:
            if (event == EVENT_BUTTON_CLICKED)
            {
                pDialog->Close(1);
                return;
            }
            break;
        case 21:
            if (event == EVENT_BUTTON_CLICKED)
            {
                pDialog->Close(0);
                return;
            }
            break;
    }
    if (event == EVENT_LISTBOX_ITEM_DBLCLK)
        pDialog->Close(1);
}

static CDXUTDialog* GuiCreateDialog(PCALLBACKDXUTGUIEVENT callback, int width, int height, D3DCOLOR background, bool keyboard, bool visible)
{
    CDXUTDialog* dialog = new CDXUTDialog;
    dialog->Init(g_pDialogResources);
    dialog->SetCallback(callback, nullptr);
    dialog->SetLocation(0, 0);
    dialog->SetSize(width, height);
    if (background)
        dialog->SetBackgroundColors(background);
    dialog->EnableMouseInput(true);
    dialog->EnableKeyboardInput(keyboard);
    dialog->SetVisible(visible);
    return dialog;
}

static void GuiRefreshDialogFonts()
{
    CDXUTDialog* dialogs[] = {g_pScoreboardDialog, g_pGameUiDialog, g_pSpawnDialog, g_pServerDialog, g_pDownloadDialog};
    for (CDXUTDialog* dialog : dialogs)
        if (dialog)
            dialog->InitFont();
}

bool GuiIsMenuVisible()
{
    return FrontEndMenuManager.m_bMenuActive != 0;
}

void GuiInitialise()
{
    if (s_initialised)
        return;
    s_initialised = true;

    // fonts samp installs next to the game for the death window and tag badges
    FontAddPrivateFile("gtaweap3.ttf");
    FontAddPrivateFile("sampaux3.ttf");

    ClientConfigInitialise();
    char chatLog[GAME_MAX_PATH];
    snprintf(chatLog, sizeof(chatLog), "%s\\chatlog.txt", ClientGetDataDirectory());

    s_fontScreenWidth = GuiScreenWidth();
    pDefaultFont = new CFonts;
    pChatWindow = new CChatWindow(pDefaultFont, chatLog);
    pCmdWindow = new CCmdWindow;
    pDialog = new CDialog;
    pScoreBoard = new CScoreBoard;
    pSpawnScreen = new CSpawnScreen;
    pDeathWindow = new CDeathWindow;
    pPlayerTags = new CPlayerTags;
    pLabel = new CLabel;
    pChatBubble = new CChatBubble;
    pTextDrawSelection = new CTextDrawSelection;
    pObjectSelection = new CObjectSelection;
    pObjectEdit = new CObjectEdit;
    pObjectMaterialText = new CObjectMaterialText;
    pNetStats = new CNetStats;
    pSvrNetStats = new CSvrNetStats;
    pHelpDialog = new CHelpDialog;
    // samp makes it once for the process and never frees it
    if (!g_modelPreview)
        g_modelPreview = new CModelPreview;
    g_pDialogResources = new CDXUTDialogResourceManager;
    g_pDialogResources->OnCreateDevice();
    g_pScoreboardDialog = GuiCreateDialog(GuiScoreboardEvent, 640, 480, 0x960a0a0a, true, false);
    pScoreBoard->ResetDialogControls(g_pScoreboardDialog);
    g_pGameUiDialog = GuiCreateDialog(GuiInputEvent, GuiScreenWidth(), GuiScreenHeight(), 0, true, true);
    g_pSpawnDialog = GuiCreateDialog(GuiSpawnEvent, 310, 40, 0x960a0a0a, false, false);
    pSpawnScreen->ResetDialogControls(g_pSpawnDialog);
    pChatWindow->ResetDialogControls(g_pGameUiDialog);
    pCmdWindow->ResetDialogControls(g_pGameUiDialog);
    g_pServerDialog = GuiCreateDialog(GuiDialogEvent, 600, 300, 0xdc050505, true, false);
    pDialog->ResetDialogControls(g_pServerDialog);
    pDownloadWindow = new CDownloadWindow;
    g_pDownloadDialog = GuiCreateDialog(nullptr, 500, 160, 0xdc050505, false, false);
    pDownloadWindow->ResetDialogControls(g_pDownloadDialog);
    SetupCommands();
    CSyncRecord::Init();
    // samp's ClientInstallWindowProcedure gave the window class double clicks, sdl's clicks count makes them (App/Events.cpp)
}

void GuiShutdown()
{
    if (!s_initialised)
        return;
    CDXUTDialog::ClearFocus();
    delete g_pScoreboardDialog;
    delete g_pGameUiDialog;
    delete g_pSpawnDialog;
    delete g_pServerDialog;
    delete g_pDownloadDialog;
    delete g_pDialogResources;
    g_pScoreboardDialog = g_pGameUiDialog = g_pSpawnDialog = g_pServerDialog = g_pDownloadDialog = nullptr;
    g_pDialogResources = nullptr;
    CDXUTIMEEditBox::Uninitialize();
    GuiReleaseCursor();
    delete pDownloadWindow;
    delete pHelpDialog;
    delete pSvrNetStats;
    delete pNetStats;
    delete pObjectMaterialText;
    delete pObjectEdit;
    delete pObjectSelection;
    delete pTextDrawSelection;
    delete pChatBubble;
    delete pLabel;
    delete pPlayerTags;
    delete pDeathWindow;
    delete pSpawnScreen;
    delete pScoreBoard;
    delete pDialog;
    delete pCmdWindow;
    delete pChatWindow;
    delete pDefaultFont;
    pDownloadWindow = nullptr;
    pHelpDialog = nullptr;
    pSvrNetStats = nullptr;
    pNetStats = nullptr;
    pObjectMaterialText = nullptr;
    pObjectEdit = nullptr;
    pObjectSelection = nullptr;
    pTextDrawSelection = nullptr;
    pChatBubble = nullptr;
    pLabel = nullptr;
    pPlayerTags = nullptr;
    pDeathWindow = nullptr;
    pSpawnScreen = nullptr;
    pScoreBoard = nullptr;
    pDialog = nullptr;
    pCmdWindow = nullptr;
    pChatWindow = nullptr;
    pDefaultFont = nullptr;
    FontRemovePrivateFile("gtaweap3.ttf");
    FontRemovePrivateFile("sampaux3.ttf");
    s_initialised = false;
}

static void GuiUpdateLayout()
{
    s_layoutWidth = GuiScreenWidth();
    s_layoutHeight = GuiScreenHeight();
    // the open input keeps its own size: the screen's would take the clicks that close it
    if (pCmdWindow->IsActive())
        pCmdWindow->ResetLayout();
    else if (g_pGameUiDialog)
        g_pGameUiDialog->SetSize(GuiScreenWidth(), GuiScreenHeight());
    pScoreBoard->Recalc();
    pSpawnScreen->Recalc();
    pDownloadWindow->Recalc();
    if (pDialog->IsActive())
        pDialog->Recalc();
}

void GuiRecreateFonts()
{
    if (!s_initialised)
        return;
    s_fontScreenWidth = GuiScreenWidth();
    pDefaultFont->Reset();
    pDeathWindow->ResetFonts();
    pChatWindow->RecalcFontSize();
    pChatWindow->UpdateScrollbar();
    GuiRefreshDialogFonts();
    pDialog->ResetFonts();
    GuiUpdateLayout();
}

// the windows' commands. There are no windows before the first scene, and most are sa-mp's

static bool s_bNetStats, s_bServerNetStats;

static void CmdChatOpen(const char* params)
{
    if (s_initialised && !GuiIsMenuVisible() && !pCmdWindow->IsActive() && !pScoreBoard->m_bToggle && !pDialog->IsActive())
        pCmdWindow->Open();
}

static void CmdChatToggle(const char* params)
{
    if (!s_initialised || GuiIsMenuVisible())
        return;
    if (pCmdWindow->IsActive())
        pCmdWindow->Close();
    else
        pCmdWindow->Open();
}

static void CmdChatPageUp(const char* params)
{
    if (s_initialised && pNetGame && !pCmdWindow->IsImeActive())
        pChatWindow->PageUp();
}

static void CmdChatPageDown(const char* params)
{
    if (s_initialised && pNetGame && !pCmdWindow->IsImeActive())
        pChatWindow->PageDown();
}

static void CmdChatMode(const char* params)
{
    if (s_initialised)
        pChatWindow->SwitchMode();
}

static void CmdScoreboard(const char* params)
{
    if (!s_initialised || GuiIsMenuVisible())
        return;
    if (pScoreBoard->m_bToggle)
        pScoreBoard->Close(true);
    else if (pNetGame && !pSpawnScreen->IsVisible())
        pScoreBoard->Enable();
}

static void CmdDeathWindow(const char* params)
{
    if (s_initialised)
        pDeathWindow->ToggleEnabled();
}

static void CmdScreenshot(const char* params)
{
    if (s_initialised)
        ClientRequestScreenshot();
}

static void CmdShowHelp(const char* params)
{
    if (s_initialised && pNetGame && !GuiIsMenuVisible() && !pScoreBoard->m_bToggle)
        pHelpDialog->Show();
}

static void CmdChangeClass(const char* params)
{
    if (s_initialised && pNetGame && !GuiIsMenuVisible())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->WantAnotherClass();
}

// as if typed in the chat, a line of it at most
static void CmdSay(const char* params)
{
    std::string text = CConsole::Unquote(params);
    if (text.empty())
    {
        CLog::Print("! say what? say <text>, or say /<command>");
        return;
    }
    // the client's own commands need no server
    bool bConnected = pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED;
    if (!s_initialised || (text[0] != '/' && !bConnected))
    {
        CLog::Print("! not connected to a server");
        return;
    }
    char szLine[MAX_CMD_INPUT_BYTES + 1];
    Utf8Copy(szLine, sizeof(szLine), text.c_str(), MAX_CMD_INPUT);
    pCmdWindow->ProcessText(szLine);
}

void GuiInitCommands()
{
    CConsole::AddCommand("say", "send to the chat, or run a chat command: say <text>, say /<command>", CmdSay, true);
    CConsole::AddCommand("chat_open", "open the chat input", CmdChatOpen, true);
    CConsole::AddCommand("chat_toggle", "open or close the chat input", CmdChatToggle, true);
    CConsole::AddCommand("chat_pageup", "scroll the chat up", CmdChatPageUp, true);
    CConsole::AddCommand("chat_pagedown", "scroll the chat down", CmdChatPageDown, true);
    CConsole::AddCommand("chat_mode", "hide the chat, then the hud too, then show both", CmdChatMode, true);
    CConsole::AddCommand("scoreboard", "open or close the list of players", CmdScoreboard, true);
    CConsole::AddCommand("deathwindow", "show or hide the list of kills", CmdDeathWindow, true);
    CConsole::AddCommand("screenshot", "take a screenshot", CmdScreenshot, true);
    CConsole::AddCommand("change_class", "choose the class again after the next death", CmdChangeClass, true);
    CConsole::AddCommand("toggleconsole", "open or close the console", [](const char*) { CImGuiMenu::ToggleConsole(); }, true);
    CConsole::AddCommand("showhelp", "show sa-mp's keys", CmdShowHelp, true);
    CConsole::AddHoldCommand("netstats", "show the connection's statistics", [](const char*, bool bDown) { s_bNetStats = bDown; });
    CConsole::AddHoldCommand("netstats_server", "show the server's network statistics", [](const char*, bool bDown) { s_bServerNetStats = bDown; });
}

void GuiProcess(bool bSceneSeen)
{
    ZoneScopedN("GuiProcess");
    if (bSceneSeen)
    {
        GuiInitialise();
        if (GuiScreenWidth() != s_fontScreenWidth)
            GuiRecreateFonts();
        else if (GuiScreenWidth() != s_layoutWidth || GuiScreenHeight() != s_layoutHeight)
            GuiUpdateLayout();
        GuiProcessInputEnabling();
    }
    if (!s_initialised)
        return;

    GuiUpdateMouse();
    if (GuiIsMenuVisible())
        return;
    if (pNetGame)
    {
        const bool bScoreBoard = pScoreBoard->m_bToggle;
        pNetStats->m_bVisible = !bScoreBoard && s_bNetStats && pNetGame->GetGameState() == GAMESTATE_CONNECTED;
        pSvrNetStats->SetVisible(!bScoreBoard && !pNetStats->m_bVisible && s_bServerNetStats);
        if (bScoreBoard || pNetStats->m_bVisible || pSvrNetStats->m_bVisible)
            return;
    }
    pCmdWindow->EnableCursor();
}

void GuiBeforeRender()
{
    ZoneScopedN("GuiBeforeRender");
    if (!s_initialised || !pNetGame)
        return;
    PlayerTagsBeforeRender();
    pLabel->ClearStored();
    pChatBubble->BeforeRender();
    if (CLabelPool* labels = pNetGame->GetLabelPool())
        labels->BeforeRender();
}

void GuiPreRender()
{
    CRenderZone zone("GuiPreRender");
    if (!s_initialised || !pNetGame)
        return;
    CTextDrawPool* textDraws = pNetGame->GetTextDrawPool();
    if (!textDraws)
        return;
    textDraws->PrepareModelPreviews();
}

// samp's present hook (IDirect3DDevice9Hook::Present) in its order, the order decides the cursor mode
// sa-mp's CGame::EnableHUD calls (present hook, spawn screen, class selection, spectating, dancing, textdraw
// selection) rewrite the hud and radar flags every frame, here the hud asks for the same state instead
bool GuiHudHidden()
{
    if (!pNetGame)
        return false;
    if (pScoreBoard->m_bToggle || pNetStats->m_bVisible || pSvrNetStats->m_bVisible)
        return true;
    if (pChatWindow->IsHudHidden() || GetDrunkLevel() > 5000)
        return true;
    if (pNetGame->GetGameState() != GAMESTATE_CONNECTED || pTextDrawSelection->IsActive())
        return true;
    CCustomModels* pModels = pNetGame->GetCustomModels();
    if (pModels && !pModels->GetStopFlag())
        return true;
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (pLocal->m_bClassSelectionActive || pLocal->IsSpectating())
        return true;
    CPed* pPed = pLocal->GetPed();
    return pPed && pPed->IsDancing();
}

// optimisation: the textdraws are laid out once, then they're drawn from the list until one of them changes
static rw::vk::DrawList* s_pTextDrawList;
static uint64 s_textDrawKey;

static uint64 HashBytes(uint64 h, const void* data, size_t size)
{
    const uint8* p = (const uint8*)data;
    for (; size >= 8; size -= 8, p += 8)
    {
        uint64 w;
        memcpy(&w, p, 8);
        h = (h ^ w) * 0x100000001b3ull;
        h ^= h >> 29;
    }
    for (; size; size--, p++)
        h = (h ^ *p) * 0x100000001b3ull;
    return h;
}

// what the textdraws show, 0 when one can't be kept (key names in the text follow the controls)
static uint64 TextDrawKey(CTextDrawPool* textDraws)
{
    uint64 h = 0xcbf29ce484222325ull;
    int32 screen[2] = {RsGlobal.screenWidth, RsGlobal.screenHeight};
    float hud[2] = {gfHudScaleX, gfHudScaleY};
    bool scoreBoard = pScoreBoard && pScoreBoard->m_bToggle;
    h = HashBytes(h, screen, sizeof(screen));
    h = HashBytes(h, hud, sizeof(hud));
    h = HashBytes(h, &scoreBoard, sizeof(scoreBoard));
    for (int i = 0; i <= textDraws->GetLastId(); i++)
    {
        CTextDraw* draw = textDraws->GetAt((uint16)i);
        if (!draw)
            continue;
        const TextDrawState& data = draw->data;
        if (data.hasKeyCodes)
            return 0;
        h = HashBytes(h, &i, sizeof(i));
        h = HashBytes(h, data.text, strlen(data.text) + 1);
        h = HashBytes(h, &data.format, sizeof(data.format));
        h = HashBytes(h, &data.hovered, sizeof(data.hovered));
        h = HashBytes(h, &data.hoverColor, sizeof(data.hoverColor));
        if (data.format.textureSlot >= 0 && data.format.textureSlot < MAX_TEXT_DRAW_TEXTURES)
        {
            rw::Texture* texture = g_textDrawTextures[data.format.textureSlot];
            void* ptrs[2] = {texture, texture ? texture->raster : nullptr};
            h = HashBytes(h, ptrs, sizeof(ptrs));
        }
    }
    return h ? h : 1;
}

void GuiRender2d()
{
    CRenderZone zone("GuiRender2d");
    if (GuiIsMenuVisible() || !pNetGame)
        return;
    // samp draws the textdraws after Render2dStuff, under the fade and the menu
    CTextDrawPool* textDraws = pNetGame->GetTextDrawPool();
    if (textDraws)
    {
        ZoneScopedN("gui textdraws");
        // what earlier text left in the font buffer isn't theirs
        CFont::RenderFontBuffer();
        uint64 key = TextDrawKey(textDraws);
        if (!key)
        {
            s_textDrawKey = 0;
            textDraws->Draw();
            CFont::RenderFontBuffer();
            return;
        }
        if (key != s_textDrawKey)
        {
            s_textDrawKey = key;
            if (!s_pTextDrawList)
                s_pTextDrawList = rw::vk::createDrawList();
            rw::vk::openList(s_pTextDrawList);
            rw::vk::beginList(s_pTextDrawList);
            textDraws->Draw();
            CFont::RenderFontBuffer();
            rw::vk::endList(s_pTextDrawList);
        }
        rw::vk::drawList(s_pTextDrawList, 0, rw::vk::listLength(s_pTextDrawList));
    }
}

// the present hook's body, a return is samp's goto present
static void GuiDrawOverlay()
{
    if (pNetGame)
    {
        {
            ZoneScopedN("gui player tags");
            ClientDrawPlayerTags();
            ClientDrawDebugLabels();
            AudioStreamDraw();
        }

        // the scoreboard, or the stats while F5 or F10 is held, is all that gets drawn
        if (pScoreBoard->m_bToggle)
        {
            pScoreBoard->Draw();
            return;
        }
        if (pNetStats->m_bVisible)
        {
            pNetStats->Draw();
            return;
        }
        if (pSvrNetStats->m_bVisible)
        {
            pSvrNetStats->Draw();
            return;
        }
        ZoneScopedN("gui bubbles and labels");
        pLabel->DrawStored();
    }

    {
        ZoneScopedN("gui chat and death window");
        pChatWindow->Draw();
        pDeathWindow->Draw();
    }
    if (pNetGame)
    {
        pDialog->Draw();
        pDownloadWindow->Draw();
    }
    if (g_pGameUiDialog)
        g_pGameUiDialog->OnRender(10.0f);
    if (g_pSpawnDialog && g_pSpawnDialog->GetVisible())
        g_pSpawnDialog->OnRender(10.0f);
    pObjectEdit->Process();
    pObjectSelection->Process();
    pTextDrawSelection->Process();
}

static void (*s_scriptRender)(bool draw);
static bool (*s_scriptMsgProc)(UINT message, WPARAM wparam, LPARAM lparam);

void GuiSetScriptHooks(void (*render)(bool draw), bool (*msgProc)(UINT message, WPARAM wparam, LPARAM lparam))
{
    s_scriptRender = render;
    s_scriptMsgProc = msgProc;
}

static void GuiSetRenderStates()
{
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    // d3d9's alpha test is off for samp's sprites, the game's would drop faint gui pixels
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAALWAYS);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
}

// GuiRender drew this frame and its cursor is still to come
static bool s_cursorPending;

void GuiRender()
{
    CRenderZone zone("GuiRender");
    if (!s_initialised)
        return;

    if (GuiIsMenuVisible())
    {
        if (s_scriptRender)
            s_scriptRender(false);
        return;
    }

    // the fade and the menu run between Render2dStuff and here, their states are set again
    uint32 alphaFunc = rw::GetRenderState(rw::ALPHATESTFUNC);
    uint32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
    GuiSetRenderStates();

    GuiDrawOverlay();
    if (s_scriptRender)
        s_scriptRender(true);
    s_cursorPending = true;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ALPHATESTFUNC, alphaFunc);
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
}

void GuiRenderCursor()
{
    if (!s_cursorPending)
        return;
    s_cursorPending = false;
    if (!s_initialised)
        return;

    uint32 alphaFunc = rw::GetRenderState(rw::ALPHATESTFUNC);
    uint32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
    GuiSetRenderStates();
    GuiDrawCursor();

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ALPHATESTFUNC, alphaFunc);
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
}

// a press outside the chat input or the scoreboard closes it on the release
static bool s_inputOutsideClick, s_scoreboardOutsideClick;

static void GuiHandleCharacter(WPARAM character)
{
    if (pCmdWindow->IsActive())
    {
        if (character == VK_ESCAPE)
            pCmdWindow->Close();
    }
    else if (pScoreBoard->m_bToggle)
    {
        if (character == VK_ESCAPE)
            pScoreBoard->Close(true);
    }
    else if (pDialog->IsActive())
    {
        if (character == VK_ESCAPE)
            pDialog->Close(0);
    }
}

static void GuiHandleKeyRelease(WPARAM key)
{
    switch (key)
    {
        case VK_RETURN:
            if (pDialog->IsActive())
                pDialog->Close(1);
            break;
        case VK_ESCAPE:
            if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
                pCmdWindow->Close();
            break;
        case VK_UP:
            if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
                pCmdWindow->RecallUp();
            break;
        case VK_DOWN:
            if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
                pCmdWindow->RecallDown();
            break;
    }
}

bool GuiTakesEscape()
{
    return pCmdWindow->IsActive() || pScoreBoard->m_bToggle || pDialog->IsActive() || pSpawnScreen->IsVisible() || pObjectEdit->IsActive() || pObjectSelection->IsActive() ||
           pTextDrawSelection->IsActive();
}

// samp's ClientWindowProcedure, true where it returns 0 instead of calling the game's procedure
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!s_initialised)
        return false;
    bool menu = GuiIsMenuVisible();

    GuiMouseMessage(message, wparam, lparam);
    LPARAM dialogLparam = lparam;
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)
    {
        POINT point = GuiMessagePoint(lparam);
        dialogLparam = MAKELPARAM(point.x, point.y);
    }

    if (message == WM_ACTIVATEAPP && wparam == 1 && !menu && !GuiGetCursorMode())
        GuiShowCursor(false);

    // samp's CInput and CDialog MsgProc both run the ime's static MsgProc, here once
    CDXUTIMEEditBox::StaticMsgProc(message, wparam, lparam);

    if (pCmdWindow->IsActive() && !menu)
    {
        if (pCmdWindow->MsgProc(message, wparam, dialogLparam))
            return true;
        if ((message == WM_KEYUP || message == WM_KEYDOWN) && wparam == VK_RETURN)
            return true;
        if (message == WM_CHAR && wparam == 10)
            return true;
    }
    else
    {
        // its result is ignored, the game keeps the keys
        if (pScoreBoard->m_bToggle && !menu)
            pScoreBoard->MsgProc(message, wparam, dialogLparam);
    }
    if (pSpawnScreen->IsVisible() && !menu)
        pSpawnScreen->MsgProc(message, wparam, dialogLparam);
    if (s_scriptMsgProc && !menu && !pCmdWindow->IsActive() && s_scriptMsgProc(message, wparam, dialogLparam))
        return true;
    if (pDialog->IsActive() && !pScoreBoard->m_bToggle && !pCmdWindow->IsActive() && !menu && pDialog->MsgProc(message, wparam, dialogLparam))
    {
        // the input box takes escape's character, the dialog closes on it here
        if (message == WM_CHAR && wparam == VK_ESCAPE && !pDialog->IsInputHidden())
            pDialog->Close(0);
        return true;
    }
    if (pObjectEdit->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectEdit->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pObjectEdit->Disable(FALSE);
        return true;
    }
    if (pObjectSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectSelection->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pObjectSelection->Enable(FALSE);
        return true;
    }
    if (pTextDrawSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pTextDrawSelection->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pTextDrawSelection->Disable();
        return true;
    }

    switch (message)
    {
        case WM_KILLFOCUS:
            pScoreBoard->Close(true);
            pCmdWindow->Close();
            if (pSpawnScreen->IsVisible())
                GuiSetCursorMode(0, true);
            GuiProcessInputEnabling();
            break;
        case WM_KEYDOWN:
            // escape would open the pause menu
            if (wparam == VK_ESCAPE && GuiTakesEscape())
                return true;
            break;
        case WM_KEYUP:
            GuiHandleKeyRelease(wparam);
            break;
        case WM_CHAR:
            GuiHandleCharacter(wparam);
            break;
        case WM_LBUTTONUP:
            if (s_inputOutsideClick)
            {
                pCmdWindow->Close();
                s_inputOutsideClick = false;
                return true;
            }
            if (s_scoreboardOutsideClick)
            {
                pScoreBoard->Close(true);
                s_scoreboardOutsideClick = false;
                return true;
            }
            break;
        case WM_LBUTTONDOWN:
        {
            POINT point = GuiMessagePoint(lparam);
            RECT rect;
            if (pScoreBoard->m_bToggle)
            {
                pScoreBoard->GetRect(&rect);
                if (point.x < rect.left || point.x > rect.right || point.y < rect.top || point.y > rect.bottom)
                {
                    s_scoreboardOutsideClick = true;
                    return true;
                }
            }
            else if (pCmdWindow->IsActive() && !pObjectEdit->IsActive() && !pObjectSelection->IsActive())
            {
                pCmdWindow->GetRect(&rect);
                if (point.x < rect.left || point.x > rect.right || point.y < rect.top || point.y > rect.bottom)
                {
                    s_inputOutsideClick = true;
                    return true;
                }
            }
            break;
        }
        case WM_MOUSEWHEEL:
            if (pCmdWindow->IsActive() && pChatWindow->GetMode())
            {
                pChatWindow->Scroll((short)HIWORD(wparam) / WHEEL_DELTA);
                return true;
            }
            break;
    }
    return false;
}
