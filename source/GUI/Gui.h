#pragma once

// samp client gui: entry points the engine calls and the global gui objects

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

// samp's shared dxut dialogs, made in GuiInitialise like ClientInitializeGui
extern CDXUTDialogResourceManager* g_pDialogResources;
extern CDXUTDialog* g_pGameUiDialog; // chat input box and chat scroll bar
extern CDXUTDialog* g_pSpawnDialog;  // class selection buttons
extern CDXUTDialog* g_pScoreboardDialog;
extern CDXUTDialog* g_pServerDialog; // ShowPlayerDialog
extern CDXUTDialog* g_pDownloadDialog;

// engine hooks
void GuiPreRender(); // before the main camera update, render-to-texture work
void GuiRender2d();  // end of Render2dStuff: input enabling and the textdraws
void GuiRender();    // samp's present hook: the frame's last draws, before the camera's end update
// MainWndProc, true when the message was consumed by the gui
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void GuiShutdown();
// the scripts' drawing (false while the menu is up: the frame's draws are dropped) and their dialogs' messages
void GuiSetScriptHooks(void (*render)(bool draw), bool (*msgProc)(UINT message, WPARAM wparam, LPARAM lparam));

void GuiInitialise();
void GuiRecreateFonts();
bool GuiIsMenuVisible();

// the hud and the radar are off while sa-mp's EnableHUD(FALSE) state holds
bool GuiHudHidden();
