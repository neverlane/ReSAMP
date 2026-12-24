#include "Gui.h"

#include "../App/Input/Keyboard.h"
#include "../App/Skeleton.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../Network/LocalPlayer.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/LabelPool.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Network/Pools/TextDrawPool.h"
#include "../Peds/PedSpecialActions.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Font.h"
#include "../Renderer/Im2dCache.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/ScreenScale.h"
#include "ClientConfig.h"
#include "DXUT/DXUTGui.h"
#include "DXUT/FontFace.h"
#include "Screenshot.h"
#include "TextDraw/ModelPreview.h"
#include "Windows/CmdProcs.h"

#include <tracy/Tracy.hpp>

static bool s_initialised;
static int s_fontScreenWidth;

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

static void CALLBACK GuiDownloadEvent(UINT event, int id, CDXUTControl* control, void* context) {}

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

// samp's ClientRefreshGuiFonts
static void GuiRefreshDialogFonts()
{
    CDXUTDialog* dialogs[] = {g_pScoreboardDialog, g_pGameUiDialog, g_pSpawnDialog, g_pServerDialog, g_pDownloadDialog};
    for (CDXUTDialog* dialog : dialogs)
        if (dialog)
            dialog->InitFont();
    if (pDownloadWindow)
        pDownloadWindow->ResetFonts();
}

bool GuiIsMenuVisible()
{
    return FrontEndMenuManager.m_field5c != 0;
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
    pDownloadWindow = new CDownloadWindow;
    pHelpDialog = new CHelpDialog;
    // samp makes it once for the process and never frees it
    if (!g_modelPreview)
        g_modelPreview = new CModelPreview;
    // samp's ClientInitializeDialogResources and ClientInitializeGui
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
    g_pDownloadDialog = GuiCreateDialog(GuiDownloadEvent, 500, 160, 0xdc050505, false, false);
    pDownloadWindow->ResetDialogControls(g_pDownloadDialog);
    SetupCommands();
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
    delete pHelpDialog;
    delete pDownloadWindow;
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
    pHelpDialog = nullptr;
    pDownloadWindow = nullptr;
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
    // the open input keeps its own size: the screen's would take the clicks that close it
    if (pCmdWindow->IsActive())
        pCmdWindow->ResetLayout();
    else if (g_pGameUiDialog)
        g_pGameUiDialog->SetSize(GuiScreenWidth(), GuiScreenHeight());
    pScoreBoard->Recalc();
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
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (pLocal->m_bClassSelectionActive || pLocal->IsSpectating())
        return true;
    CPed* pPed = pLocal->GetPed();
    return pPed && pPed->IsDancing();
}

// optimisation: the textdraws are laid out and drawn once, then their triangles are replayed until one of them changes
static CIm2dCache s_textDrawCache;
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
    GuiInitialise();
    if (GuiScreenWidth() != s_fontScreenWidth)
        GuiRecreateFonts();

    // samp calls it where the game called Render2dStuff, ahead of the present
    GuiProcessInputEnabling();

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
        if (key && key == s_textDrawKey && s_textDrawCache.IsValid())
        {
            s_textDrawCache.Replay();
            return;
        }
        s_textDrawKey = key;
        if (key)
            s_textDrawCache.BeginRecord();
        textDraws->Draw();
        CFont::RenderFontBuffer();
        if (key)
            s_textDrawCache.EndRecord();
        else
            s_textDrawCache.Invalidate();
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
        }

        // the scoreboard, or the stats while F5 or F10 is held, is all that gets drawn
        const bool bScoreBoard = pScoreBoard->m_bToggle;
        pNetStats->m_bVisible = !bScoreBoard && AsyncKeyState(VK_F5) && pNetGame->GetGameState() == GAMESTATE_CONNECTED;
        pSvrNetStats->SetVisible(!bScoreBoard && !pNetStats->m_bVisible && AsyncKeyState(VK_F10));
        if (bScoreBoard)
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
        if (AsyncKeyState(VK_F1))
            pHelpDialog->Show();

        ZoneScopedN("gui bubbles and labels");
        pChatBubble->Draw();
        CLabelPool* labels = pNetGame->GetLabelPool();
        if (labels)
            labels->Draw();
    }

    {
        ZoneScopedN("gui chat and death window");
        pChatWindow->Draw();
        pCmdWindow->EnableCursor();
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

void GuiRender()
{
    CRenderZone zone("GuiRender");
    if (!s_initialised)
        return;

    GuiUpdateMouse();
    if (GuiIsMenuVisible())
    {
        if (s_scriptRender)
            s_scriptRender(false);
        return;
    }

    // the fade and the menu run between Render2dStuff and here, their states are set again
    uint32 alphaFunc = rw::GetRenderState(rw::ALPHATESTFUNC);
    uint32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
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

    GuiDrawOverlay();
    if (s_scriptRender)
        s_scriptRender(true);
    GuiDrawCursor();

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ALPHATESTFUNC, alphaFunc);
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
}

// a press outside the chat input or the scoreboard closes it on the release
static bool s_inputOutsideClick, s_scoreboardOutsideClick;

// samp's ClientHandleCharacter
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
    else if ((character == 'T' || character == 't' || character == '`') && !GuiIsMenuVisible())
        pCmdWindow->Open();
}

// samp's ClientHandleKeyRelease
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
        case VK_PRIOR:
            if (pNetGame && !pCmdWindow->IsImeActive())
                pChatWindow->PageUp();
            break;
        case VK_NEXT:
            if (pNetGame && !pCmdWindow->IsImeActive())
                pChatWindow->PageDown();
            break;
        case VK_UP:
            if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
                pCmdWindow->RecallUp();
            break;
        case VK_DOWN:
            if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
                pCmdWindow->RecallDown();
            break;
        case VK_F6:
            if (!pCmdWindow->IsActive())
                pCmdWindow->Open();
            else
                pCmdWindow->Close();
            break;
        case VK_F7:
            pChatWindow->SwitchMode();
            break;
        case VK_F8:
            ClientRequestScreenshot();
            break;
        case VK_F9:
            pDeathWindow->ToggleEnabled();
            break;
    }
}

// samp's ClientWindowProcedure, true where it returns 0 instead of calling the game's procedure
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!s_initialised)
        return false;
    bool menu = GuiIsMenuVisible();

    // the gui builds its frame mouse from the window's mouse messages
    GuiMouseMessage(message, wparam, lparam);
    // the dxut dialogs lay out in gui coordinates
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

    // the chat input while open, else the scoreboard's tab and list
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
        if (!menu && message == WM_KEYUP && wparam == VK_TAB)
        {
            if (!pScoreBoard->m_bToggle)
            {
                // samp's scoreboard is drawn only with a netgame
                if (pNetGame)
                    pScoreBoard->Enable();
            }
            else
                pScoreBoard->Close(true);
        }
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
            if (wparam == VK_ESCAPE && (pCmdWindow->IsActive() || pScoreBoard->m_bToggle || pDialog->IsActive() || pSpawnScreen->IsVisible() || pObjectEdit->IsActive() ||
                                        pObjectSelection->IsActive() || pTextDrawSelection->IsActive()))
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
