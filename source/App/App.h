#pragma once

// for gtaTranslateShiftKey's RsKeyCodes
#include "Skeleton.h"

bool isForegroundWindow();

// the app's globals that other units read
extern uint32 gGameState; // GS_*, below

// the app's functions that other units call
// it only jumps to RwEngineGetNumVideoModes
int32 j__RwEngineGetNumVideoModes();
extern "C" char** GetVideoModeStringArray_();
extern "C" void CSettings__SetCurrentVideoMode(int32 Mode);
uint8 isCurrentModeFullscreen();
bool IsForeground();
// sa-mp: windowed mode (alt+enter)
rw::bool32 IsWindowedMode();
// the refresh rate of the display the window is on, 0 if unknown
float GetDisplayRefreshRate();
void ToggleWindowedMode();
rw::bool32 IsMouseOutsideGameWindow();
// audio keeps playing: focused, or windowed in the background
bool IsAudioForeground();
// pumps the window's messages
void MessageLoop();
// the mouse and pads are sdl's underneath, the names are the original's
// directinput's DIMOUSESTATE2 layout: movement since the last read, the wheel in WHEEL_DELTA units, buttons' bytes
struct MouseState
{
    long lX;
    long lY;
    long lZ;
    unsigned char rgbButtons[8];
};
// directinput's DIJOYSTATE2, laid out as it was (0x110 bytes), filled from sdl's gamepads (App/Input/Input.cpp)
struct JoyState
{
    int32_t lX;
    int32_t lY;
    int32_t lZ;
    int32_t lRx;
    int32_t lRy;
    int32_t lRz;
    int32_t rglSlider[2];
    uint32_t rgdwPOV[4];
    uint8_t rgbButtons[128];
    int32_t lVX, lVY, lVZ, lVRx, lVRy, lVRz;
    int32_t rglVSlider[2];
    int32_t lAX, lAY, lAZ, lARx, lARy, lARz;
    int32_t rglASlider[2];
    int32_t lFX, lFY, lFZ, lFRx, lFRy, lFRz;
    int32_t rglFSlider[2];
};
// the high bit of rgbButtons
#define PAD_DI_BUTTON_DOWN 0x80
long DInput_InitMouseDevice(bool exclusive); // 0 on success
// false without a pad in the slot
bool ReadPad(unsigned int padID, JoyState* state);
long DInput8_GetMouseState(MouseState* state); // 0 on success
void DIReleaseMouse();
// the pads' button count, ReadPadState's layout as directinput's capabilities gave it
constexpr int PAD_BUTTON_COUNT = 14;
extern struct SDL_Window* gWindow;
// the cursor to a point of the client area (the game's SetCursorPos)
void WarpMouse(float x, float y);
// lets go of the held cursor (ClipCursor(NULL))
void ReleaseMouse();
extern "C" void gtaTranslateShiftKey(RsKeyCodes* ck, int down);

// gGameState's values: original numbers kept (SA-MP and TxdLoad read them), logo/movie/frontend states gone
enum
{
    GS_START_UP = 0,
    GS_INIT_ONCE = 5,
    GS_INIT_PLAYING_GAME = 8,
    GS_PLAYING_GAME = 9,
};

// RsGlobal.ps
typedef struct
{
    void* m_field0; // the window (HWND)
    void* m_field4;
    rw::bool32 fullScreen;
    rw::V2d lastMousePos;
    void* m_field1c; // non-null while the mouse is open
    void* m_field20; // the first pad's SDL_Gamepad
    void* m_field24; // the second pad's SDL_Gamepad
} psGlobalType;

#define PSGLOBAL(var) (((psGlobalType*)(RsGlobal.ps))->var)

// RsInitialize points RsGlobal.ps at it
extern psGlobalType PsGlobal;

struct JoyStruct
{
    uint32 wDeviceID;
    bool bJoyAttachedToPort;
    bool bZAxisPresent;
    bool bZRotPresent;
    uint32 wVendorID;
    uint32 wProductID;
};

class CJoySticks
{
public:
    JoyStruct JoyStickNum[2];
    CJoySticks();
    void ClearJoyInfo(int JoyNumber);
};

extern CJoySticks AllValidWinJoys;
