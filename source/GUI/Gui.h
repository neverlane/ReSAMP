#pragma once

#include "../World/Objects/ObjectMaterialText.h"
#include "DXUT/FontRender.h"
#include "DXUT/GuiBase.h"
#include "Labels/ChatBubble.h"
#include "Labels/Label.h"
#include "Labels/PlayerTags.h"
#include "ObjectEdit.h"
#include "TextDraw/TextDraw.h"
#include "TextDraw/TextDrawSelection.h"
#include "WinTypes.h"
#include "Windows/ChatWindow.h"
#include "Windows/CmdWindow.h"
#include "Windows/DeathWindow.h"
#include "Windows/Dialog.h"
#include "Windows/DownloadWindow.h"
#include "Windows/HelpDialog.h"
#include "Windows/NetStats.h"
#include "Windows/ScoreBoard.h"
#include "Windows/SpawnScreen.h"

class CDXUTDialog;
class CDXUTDialogResourceManager;

extern CDXUTDialogResourceManager* g_pDialogResources;
extern CDXUTDialog* g_pGameUiDialog;            // chat input box and chat scroll bar
extern CDXUTDialog* g_pSpawnDialog;             // class selection buttons
extern CDXUTDialog* g_pScoreboardDialog;
extern CDXUTDialog* g_pServerDialog;            // ShowPlayerDialog
extern CDXUTDialog* g_pDownloadDialog;

void GuiInitCommands();
// engine hooks
// once a frame, before it's built: the mouse, the keys and the cursor, with bSceneSeen the fonts and the layout too
void GuiProcess(bool bSceneSeen);
void GuiBeforeRender();            // once a frame, before anything is drawn: finds the players' tags, the bubbles and the 3d labels GuiRender draws
void GuiPreRender();               // before the main camera update, render-to-texture work
void GuiRender2d();                // end of Render2dStuff: input enabling and the textdraws
void GuiRender();                  // samp's present hook: the frame's last draws, before the camera's end update
void GuiRenderCursor();            // samp's cursor, over the plugins' OnPresent. For a frame GuiRender drew
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);            // MainWndProc, true when the message was consumed by the gui
void GuiShutdown();
// the scripts' drawing (false while the menu is up: the frame's draws are dropped) and their dialogs' messages
void GuiSetScriptHooks(void (*render)(bool draw), bool (*msgProc)(UINT message, WPARAM wparam, LPARAM lparam));

void GuiInitialise();
void GuiRecreateFonts();
bool GuiIsMenuVisible();
// whether something of the gui is up that escape closes, the pause menu doesn't open over it
bool GuiTakesEscape();

bool GuiHudHidden();            // the hud and the radar are off while sa-mp's EnableHUD(FALSE) state holds
