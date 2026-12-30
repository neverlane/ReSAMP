#pragma once

#include "Skeleton.h"

bool isForegroundWindow();

extern uint32 gGameState;

int32 j__RwEngineGetNumVideoModes();
extern "C" char** GetVideoModeStringArray_();
extern "C" void CSettings__SetCurrentVideoMode(int32 Mode);
void SetWantedVideoMode(int32 mode);
void RequestVideoModeReset();            // the mode again with the menu's antialiasing, out of the frame
uint8 isCurrentModeFullscreen();
bool IsForeground();
rw::bool32 IsWindowedMode();
float GetDisplayRefreshRate();            // the refresh rate of the display the window is on, 0 if unknown
void ToggleWindowedMode();
rw::bool32 IsMouseOutsideGameWindow();
bool IsAudioForeground();            // audio keeps playing: focused, or windowed in the background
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
#define PAD_DI_BUTTON_DOWN 0x80
long DInput_InitMouseDevice(bool exclusive);            // 0 on success
bool ReadPad(unsigned int padID, JoyState* state);
long DInput8_GetMouseState(MouseState* state);            // 0 on success
void DIReleaseMouse();
constexpr int PAD_BUTTON_COUNT = 14;            // the pads' button count, ReadPadState's layout as directinput's capabilities gave it
extern struct SDL_Window* gWindow;
void WarpMouse(float x, float y);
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

typedef struct
{
    void* window;            // HWND
    void* instance;
    rw::bool32 fullScreen;
    rw::V2d lastMousePos;
    void* mouse;            // non-null while the mouse is open
    void* joy1;             // the first pad's SDL_Gamepad
    void* joy2;             // the second pad's SDL_Gamepad
} psGlobalType;

#define PSGLOBAL(var) (((psGlobalType*)(RsGlobal.ps))->var)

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
