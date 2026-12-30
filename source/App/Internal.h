// what the app's files share between them, not for the rest of the game
#pragma once

#include "../GUI/WinTypes.h"
#include "Skeleton.h"

#include <SDL3/SDL.h>

extern rw::bool32 ForegroundApp;
extern rw::bool32 bRWInitialised;
extern rw::bool32 bWindowActive;

extern rw::bool32 bMultipleMonitors;
extern int32 uiAdapter;
extern int32 monitorCount;
extern rw::SubSystemInfo subsystemInfo[16];
#define DEVICE_REMEMBERED_FILE "device_remembered.set"
extern int32 GcurSelVM;
void ApplyVideoMode(int32 Mode);
void* InitInstance(void* instance);
rw::bool32 FreeVideoModeList();
extern rw::bool32 gbStartWindowed;
extern rw::bool32 gToggling;
extern rw::bool32 gSoundsPaused;
bool RunsInBackground();
void ScreenSizeChanged(rw::bool32 fonts);
void SaveWindowedRect();
void ApplyWindowOptions();
bool IsWindowModeOption();
bool ShouldSkipDeviceSelection();
void RememberDeviceSelection(bool bDoNotShowAgain);

#if defined(PLATFORM_WINDOWS)
INT_PTR CALLBACK DialogFunc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
#endif

extern rw::bool32 gAwaitClientClick;
extern SDL_MouseButtonFlags gMouseButtonsHeldOver;
extern float gCursorX;
extern float gCursorY;
#if !defined(PLATFORM_WINDOWS)
extern rw::bool32 gDropNextMotion;
#endif
extern rw::bool32 gMouseClipped;
extern rw::bool32 gMouseCentred;
extern int gFramesNotCentred;
extern float gMouseWheel;
extern float gMouseDeltaY;
extern float gMouseDeltaX;
extern SDL_MouseButtonFlags gMouseButtonsPressed;
SDL_Gamepad** PadSlot(unsigned int padID);
bool WindowHasFocus();
void UpdateRelativeMouse();
bool IsCursorInClientArea();
bool OpenPad(SDL_JoystickID id);
bool gtaTranslateKey(RsKeyCodes* ck, SDL_Scancode scancode, SDL_Keycode key);
void FillPadInfo();
void diPadInit();
void diRelease();

extern rw::bool32 gInSizeMove;
#if defined(PLATFORM_WINDOWS)
bool SDLCALL SizeMoveHook(void* userdata, MSG* msg);
#endif
bool SDLCALL EventWatch(void* userdata, SDL_Event* event);
void ProcessEvents();
