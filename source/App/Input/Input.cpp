// the mouse and the pads, read from sdl the way directinput was, and the keys' translation to the game's
// windows' types and messages, which the gui takes (windows.h itself on windows)
#include "../../Core/Platform/platform.h"
#include "../../GUI/DXUT/DXUTGui.h"
#include "../../GUI/Menu/ImGuiMenu.h"
#include "../../GUI/WinTypes.h"
#include "../App.h"
#include "../Internal.h"
#include "../Skeleton.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <string.h>

// focus came with the cursor on the frame: the mouse is held only after a click in the client area
rw::bool32 gAwaitClientClick;

// buttons held when the imgui menu closed (its close button), the game sees them only once pressed again
SDL_MouseButtonFlags gMouseButtonsHeldOver;

// the cursor's last known point, which the movement outside the relative mode is taken from, so a warp's own
// motion event moves nothing wherever it lands
float gCursorX;

float gCursorY;

#if !defined(PLATFORM_WINDOWS)
// the relative mode was just taken
rw::bool32 gDropNextMotion;
#endif

// RsMouseSetPos held the cursor, and whether it centred it in this frame
rw::bool32 gMouseClipped;

rw::bool32 gMouseCentred;

// frames in a row that didn't centre the cursor
int gFramesNotCentred;

float gMouseWheel;

float gMouseDeltaY;

// the mouse's movement, wheel (in WHEEL_DELTA units) since the last DInput8_GetMouseState
float gMouseDeltaX;

// the mouse was opened exclusive (directinput's DISCL_EXCLUSIVE in the original): fullscreen play
static rw::bool32 s_mouseExclusive;

// the buttons pressed since the last DInput8_GetMouseState
SDL_MouseButtonFlags gMouseButtonsPressed;

// sdl in place of directinput. PSGLOBAL(m_field1c) is non-null while the mouse is open, m_field20 and
// m_field24 hold the pads' SDL_Gamepad, m_field18 is unused
SDL_Gamepad** PadSlot(unsigned int padID)
{
    return padID == 0 ? (SDL_Gamepad**)&PSGLOBAL(m_field20) : (SDL_Gamepad**)&PSGLOBAL(m_field24);
}

CJoySticks AllValidWinJoys;

void CJoySticks::ClearJoyInfo(int JoyNumber)
{
    JoyStickNum[JoyNumber].wDeviceID = 0;
    JoyStickNum[JoyNumber].bJoyAttachedToPort = false;
    JoyStickNum[JoyNumber].bZAxisPresent = false;
    JoyStickNum[JoyNumber].bZRotPresent = false;
}

bool WindowHasFocus()
{
    return gWindow && (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

// the cursor to a point of the client area
void WarpMouse(float x, float y)
{
    gCursorX = x;
    gCursorY = y;
    SDL_WarpMouseInWindow(gWindow, x, y);
}

// what directinput's exclusive mouse and the windowed ClipCursor did is sdl's relative mouse mode, the
// cursor hidden and held in the window with the movement from raw input
void UpdateRelativeMouse()
{
    // the imgui menu has the cursor while it's open
    bool relative = (s_mouseExclusive || gMouseClipped) && WindowHasFocus() && !gInSizeMove && !gAwaitClientClick && !CImGuiMenu::IsOpen();

    if (!gWindow || SDL_GetWindowRelativeMouseMode(gWindow) == relative)
        return;
    // a refused grab is tried again on the next call (each frame's RsMouseSetPos, focus)
    if (!SDL_SetWindowRelativeMouseMode(gWindow, relative))
        return;
#if !defined(PLATFORM_WINDOWS)
    gDropNextMotion = relative;
    gMouseDeltaX = 0.0f;
    gMouseDeltaY = 0.0f;
#endif
    // the cursor comes back where the game last put it, as it was after SetCursorPos
    if (!relative)
        WarpMouse(PSGLOBAL(lastMousePos).x, PSGLOBAL(lastMousePos).y);
}

bool gbMouseSetPosDisabled;

void RsMouseSetPos(rw::V2d* pos)
{
    POINT lastPos;

    if (gbMouseSetPosDisabled)
        return;

    // sa-mp: the game centres the cursor every frame, which mustn't take it from another window, nor from the imgui menu
    if (WindowHasFocus() && !CImGuiMenu::IsOpen())
    {
        if (!gInSizeMove)
        {
            gMouseClipped = TRUE;
            gMouseCentred = TRUE;
            UpdateRelativeMouse();
        }
        // in a drag put where the game wants it, else held by the relative mode
#if defined(PLATFORM_WINDOWS)
        if (gInSizeMove || !SDL_GetWindowRelativeMouseMode(gWindow))
#else
        // no warp while the relative mode is refused or waits, as async warps (x11) undo the movement
        if (gInSizeMove)
#endif
            WarpMouse(pos->x, pos->y);
    }

    lastPos.x = (LONG)pos->x;
    lastPos.y = (LONG)pos->y;

    PSGLOBAL(lastMousePos).x = (float)lastPos.x;
    PSGLOBAL(lastMousePos).y = (float)lastPos.y;
}

void ReleaseMouse()
{
    gMouseClipped = FALSE;
    UpdateRelativeMouse();
    SDL_CaptureMouse(false);
}

// the cursor over the client area, in the window's own coordinates as wayland has no global ones
bool IsCursorInClientArea()
{
    float cursorX, cursorY;
    int width, height;
    if (SDL_GetMouseFocus() != gWindow)
        return false;
    SDL_GetMouseState(&cursorX, &cursorY);
    if (!SDL_GetWindowSize(gWindow, &width, &height))
        return true;
    return cursorX >= 0 && cursorY >= 0 && cursorX < width && cursorY < height;
}

// windowed: the mouse is on the frame, or the window is being moved or sized, so the game gets no mouse input
rw::bool32 IsMouseOutsideGameWindow()
{
    if (!IsWindowedMode())
        return FALSE;
    if (gInSizeMove)
        return TRUE;
    if (SDL_GetWindowRelativeMouseMode(gWindow))
        return FALSE;

    // the free cursor before the click that takes the mouse moves nothing
    if (gAwaitClientClick)
        return TRUE;
    return !IsCursorInClientArea();
}

// the mouse is sdl's. Exclusive (directinput's DISCL_EXCLUSIVE, fullscreen play) is sdl's relative mode,
// which hides the cursor and gives raw movement as the exclusive device did
long DInput_InitMouseDevice(bool exclusive)
{
    if (!gWindow)
        return -1;

    PSGLOBAL(m_field1c) = gWindow;
    s_mouseExclusive = exclusive;
    gMouseDeltaX = 0.0f;
    gMouseDeltaY = 0.0f;
    gMouseWheel = 0.0f;
    UpdateRelativeMouse();

    return 0;
}

// a joystick axis in directinput's range, as diPadSetRanges set it
static LONG PadAxis(SDL_Gamepad* pad, SDL_GamepadAxis axis)
{
    return (LONG)SDL_GetGamepadAxis(pad, axis) * 2000 / 32767;
}

// the pad's state from sdl's gamepad in place of directinput's, laid out as a generic usb pad of the
// original's days: the buttons in the order InitDefaultControlConfigJoyPad's generic defaults expect (ps2 names), the
// right stick on z and z rotation, the d-pad on the pov hat. Bindings saved from a directinput pad may differ
static void ReadPadState(SDL_Gamepad* pad, JoyState* state)
{
    static const SDL_GamepadButton buttons[] = {
        SDL_GAMEPAD_BUTTON_EAST,           // 1: circle, fire
        SDL_GAMEPAD_BUTTON_SOUTH,          // 2: cross, sprint and accelerate
        SDL_GAMEPAD_BUTTON_WEST,           // 3: square, jump and brake
        SDL_GAMEPAD_BUTTON_NORTH,          // 4: triangle, enter and exit
        SDL_GAMEPAD_BUTTON_INVALID,        // 5: l2, the left trigger
        SDL_GAMEPAD_BUTTON_INVALID,        // 6: r2, the right trigger
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  // 7: l1
        SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, // 8: r1
        SDL_GAMEPAD_BUTTON_BACK,           // 9: select
        SDL_GAMEPAD_BUTTON_LEFT_STICK,     // 10: l3
        SDL_GAMEPAD_BUTTON_RIGHT_STICK,    // 11: r3
        SDL_GAMEPAD_BUTTON_START,          // 12: start
        SDL_GAMEPAD_BUTTON_GUIDE,          // 13
        SDL_GAMEPAD_BUTTON_MISC1,          // 14
    };

    memset(state, 0, sizeof(*state));

    state->lX = PadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    state->lY = PadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    state->lZ = PadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
    state->lRz = PadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);

    for (int i = 0; i < (int)(sizeof(buttons) / sizeof(buttons[0])); i++)
    {
        if (buttons[i] != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(pad, buttons[i]))
            state->rgbButtons[i] = PAD_DI_BUTTON_DOWN;
    }
    // the triggers as buttons, past half way
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16384)
        state->rgbButtons[4] = PAD_DI_BUTTON_DOWN;
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16384)
        state->rgbButtons[5] = PAD_DI_BUTTON_DOWN;

    // the hat: hundredths of a degree clockwise from up, 0xffff centred
    int x = (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? 1 : 0) - (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? 1 : 0);
    int y = (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? 1 : 0) - (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? 1 : 0);
    static const uint32 hat[3][3] = {
        {31500, 0, 4500},      // up-left, up, up-right
        {27000, 0xffff, 9000}, // left, centre, right
        {22500, 18000, 13500}, // down-left, down, down-right
    };
    for (int i = 0; i < 4; i++)
        state->rgdwPOV[i] = 0xffff;
    state->rgdwPOV[0] = hat[y + 1][x + 1];
}

bool ReadPad(unsigned int padID, JoyState* state)
{
    SDL_Gamepad* pad = padID < 2 ? *PadSlot(padID) : NULL;
    if (!pad)
        return false;

    // sdl updates the pads in its event pump
    ReadPadState(pad, state);
    return true;
}

// the mouse's movement since the last call, the wheel in WHEEL_DELTA units and the buttons (left, right, middle, x1,
// x2), as directinput's DIMOUSESTATE2 had them
long DInput8_GetMouseState(MouseState* state)
{
    if (!PSGLOBAL(m_field1c))
    {
        return 1;
    }

    memset(state, 0, sizeof(*state));

    // the imgui menu takes the mouse while it's open
    if (CImGuiMenu::IsOpen())
    {
        gMouseDeltaX = 0.0f;
        gMouseDeltaY = 0.0f;
        gMouseWheel = 0.0f;
        gMouseButtonsPressed = 0;
        return 0;
    }

    state->lX = (LONG)gMouseDeltaX;
    state->lY = (LONG)gMouseDeltaY;
    state->lZ = (LONG)gMouseWheel;
    // the fractions stay for the next frame
    gMouseDeltaX -= (float)state->lX;
    gMouseDeltaY -= (float)state->lY;
    gMouseWheel -= (float)state->lZ;

    // a press released within one pump still counts for a frame
    // sdl keeps a button down that was let go in another window, unfocused none are
    SDL_MouseButtonFlags buttons = WindowHasFocus() ? SDL_GetMouseState(NULL, NULL) | gMouseButtonsPressed : 0;
    gMouseButtonsPressed = 0;
    buttons &= ~gMouseButtonsHeldOver;
    state->rgbButtons[0] = (buttons & SDL_BUTTON_LMASK) ? PAD_DI_BUTTON_DOWN : 0;
    state->rgbButtons[1] = (buttons & SDL_BUTTON_RMASK) ? PAD_DI_BUTTON_DOWN : 0;
    state->rgbButtons[2] = (buttons & SDL_BUTTON_MMASK) ? PAD_DI_BUTTON_DOWN : 0;
    state->rgbButtons[3] = (buttons & SDL_BUTTON_X1MASK) ? PAD_DI_BUTTON_DOWN : 0;
    state->rgbButtons[4] = (buttons & SDL_BUTTON_X2MASK) ? PAD_DI_BUTTON_DOWN : 0;

    return 0;
}

void DIReleaseMouse()
{
    if (PSGLOBAL(m_field1c))
    {
        PSGLOBAL(m_field1c) = NULL;
        s_mouseExclusive = FALSE;
        UpdateRelativeMouse();
    }
}

// closes the pads
void diRelease()
{
    for (unsigned int i = 0; i < 2; i++)
    {
        SDL_Gamepad** pad = PadSlot(i);
        if (*pad)
        {
            SDL_CloseGamepad(*pad);
            *pad = NULL;
        }
    }
}

// a pad into the first free of the two slots
bool OpenPad(SDL_JoystickID id)
{
    for (unsigned int i = 0; i < 2; i++)
    {
        SDL_Gamepad** pad = PadSlot(i);
        if (*pad && SDL_GetGamepadID(*pad) == id)
            return false;
    }
    for (unsigned int i = 0; i < 2; i++)
    {
        SDL_Gamepad** pad = PadSlot(i);
        if (!*pad)
        {
            *pad = SDL_OpenGamepad(id);
            return *pad != NULL;
        }
    }
    return false;
}

CJoySticks::CJoySticks()
{
    for (int JoyNumber = 0; JoyNumber < 2; JoyNumber++)
    {
        ClearJoyInfo(JoyNumber);
    }
}

// the pads sdl has, into the two slots; 0 when the first is there, as the original's
long initPads()
{
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);

    for (int i = 0; pads && i < count; i++)
    {
        OpenPad(pads[i]);
    }
    SDL_free(pads);

    return PSGLOBAL(m_field20) ? 0 : 1;
}

// from sdl's key events in place of WM_KEYDOWN's virtual keys. The keypad's keys are always the keypad's, as
// the original gave them with num lock off too; the shifts go through gtaTranslateShiftKey
bool gtaTranslateKey(RsKeyCodes* ck, SDL_Scancode scancode, SDL_Keycode key)
{
    *ck = rsNULL;

    switch (scancode)
    {
        case SDL_SCANCODE_LSHIFT:
        case SDL_SCANCODE_RSHIFT:
            break;

        case SDL_SCANCODE_RETURN:
            *ck = rsENTER;
            return true;

        case SDL_SCANCODE_KP_ENTER:
            *ck = rsNUMPAD_ENTER;
            return true;

        case SDL_SCANCODE_LCTRL:
            *ck = rsLCTRL;
            return true;

        case SDL_SCANCODE_RCTRL:
            *ck = rsRCTRL;
            return true;

        case SDL_SCANCODE_LALT:
            *ck = rsLALT;
            return true;

        case SDL_SCANCODE_RALT:
            *ck = rsRALT;
            return true;

        case SDL_SCANCODE_APPLICATION:
            *ck = rsRIGHT_CLICK_MENU;
            return true;

        case SDL_SCANCODE_PAUSE:
            *ck = rsPAUSE_BREAK;
            return true;

        case SDL_SCANCODE_CAPSLOCK:
            *ck = rsCAPSLK;
            return true;

        case SDL_SCANCODE_ESCAPE:
            *ck = rsESC;
            return true;

        case SDL_SCANCODE_PAGEUP:
            *ck = rsPGUP;
            return true;

        case SDL_SCANCODE_PAGEDOWN:
            *ck = rsPGDN;
            return true;

        case SDL_SCANCODE_END:
            *ck = rsEND;
            return true;

        case SDL_SCANCODE_HOME:
            *ck = rsHOME;
            return true;

        case SDL_SCANCODE_LEFT:
            *ck = rsLEFT;
            return true;

        case SDL_SCANCODE_UP:
            *ck = rsUP;
            return true;

        case SDL_SCANCODE_RIGHT:
            *ck = rsRIGHT;
            return true;

        case SDL_SCANCODE_DOWN:
            *ck = rsDOWN;
            return true;

        case SDL_SCANCODE_INSERT:
            *ck = rsINS;
            return true;

        case SDL_SCANCODE_DELETE:
            *ck = rsDEL;
            return true;

        case SDL_SCANCODE_LGUI:
            *ck = rsLEFT_WINDOW_KEY;
            return true;

        case SDL_SCANCODE_RGUI:
            *ck = rsRIGHT_WINDOW_KEY;
            return true;

        case SDL_SCANCODE_KP_0:
            *ck = rsNUMPAD_ZERO;
            return true;

        case SDL_SCANCODE_KP_1:
            *ck = rsNUMPAD_ONE;
            return true;

        case SDL_SCANCODE_KP_2:
            *ck = rsNUMPAD_TWO;
            return true;

        case SDL_SCANCODE_KP_3:
            *ck = rsNUMPAD_THREE;
            return true;

        case SDL_SCANCODE_KP_4:
            *ck = rsNUMPAD_FOUR;
            return true;

        case SDL_SCANCODE_KP_5:
            *ck = rsNUMPAD_FIVE;
            return true;

        case SDL_SCANCODE_KP_6:
            *ck = rsNUMPAD_SIX;
            return true;

        case SDL_SCANCODE_KP_7:
            *ck = rsNUMPAD_SEVEN;
            return true;

        case SDL_SCANCODE_KP_8:
            *ck = rsNUMPAD_EIGHT;
            return true;

        case SDL_SCANCODE_KP_9:
            *ck = rsNUMPAD_NINE;
            return true;

        case SDL_SCANCODE_KP_MULTIPLY:
            *ck = rsNUMPAD_STAR;
            return true;

        case SDL_SCANCODE_KP_DIVIDE:
            *ck = rsNUMPAD_FRW_SLASH;
            return true;

        case SDL_SCANCODE_KP_PLUS:
            *ck = rsNUMPAD_PLUS_SIGN;
            return true;

        case SDL_SCANCODE_KP_MINUS:
            *ck = rsNUMPAD_MINUS;
            return true;

        case SDL_SCANCODE_KP_PERIOD:
            *ck = rsNUMPAD_DOT;
            return true;

        case SDL_SCANCODE_F1:
            *ck = rsF1;
            return true;

        case SDL_SCANCODE_F2:
            *ck = rsF2;
            return true;

        case SDL_SCANCODE_F3:
            *ck = rsF3;
            return true;

        case SDL_SCANCODE_F4:
            *ck = rsF4;
            return true;

        case SDL_SCANCODE_F5:
            *ck = rsF5;
            return true;

        case SDL_SCANCODE_F6:
            *ck = rsF6;
            return true;

        case SDL_SCANCODE_F7:
            *ck = rsF7;
            return true;

        case SDL_SCANCODE_F8:
            *ck = rsF8;
            return true;

        case SDL_SCANCODE_F9:
            *ck = rsF9;
            return true;

        case SDL_SCANCODE_F10:
            *ck = rsF10;
            return true;

        case SDL_SCANCODE_F11:
            *ck = rsF11;
            return true;

        case SDL_SCANCODE_F12:
            *ck = rsF12;
            return true;

        case SDL_SCANCODE_NUMLOCKCLEAR:
            *ck = rsNUMLOCK;
            return true;

        case SDL_SCANCODE_SCROLLLOCK:
            *ck = rsSCROLL_LOCK;
            return true;

        case SDL_SCANCODE_BACKSPACE:
            *ck = rsBACKSP;
            return true;

        case SDL_SCANCODE_TAB:
            *ck = rsTAB;
            return true;

        default:
            // MapVirtualKey's character: the layout's unshifted one, letters in capitals
            if (key > 0 && key < 255)
            {
                if (key >= 'a' && key <= 'z')
                {
                    key -= 'a' - 'A';
                }

                *ck = (RsKeyCodes)key;
            }
    }

    if (*ck == rsNULL)
    {
        return false;
    }

    return true;
}

extern "C" void gtaTranslateShiftKey(RsKeyCodes* ck, int down)
{
    const bool* keys = SDL_GetKeyboardState(NULL);

    *ck = rsNULL;

    if (keys[SDL_SCANCODE_LSHIFT])
    {
        *ck = rsLSHIFT;
    }

    if (*ck != rsNULL)
    {
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    }

    *ck = rsNULL;

    if (keys[SDL_SCANCODE_RSHIFT])
    {
        *ck = rsRSHIFT;
    }

    if (*ck != rsNULL)
    {
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    }

    *ck = rsNULL;

    if (!keys[SDL_SCANCODE_LSHIFT])
    {
        *ck = rsLSHIFT;
    }

    if (*ck != rsNULL)
    {
        RsKeyboardEventHandler(rsKEYUP, ck);
    }

    *ck = rsNULL;

    if (!keys[SDL_SCANCODE_RSHIFT])
    {
        *ck = rsRSHIFT;
    }

    if (*ck != rsNULL)
    {
        RsKeyboardEventHandler(rsKEYUP, ck);
    }
}

// the open pads' details into AllValidWinJoys
void FillPadInfo()
{
    for (unsigned int i = 0; i < 2; i++)
    {
        SDL_Gamepad* pad = *PadSlot(i);

        AllValidWinJoys.ClearJoyInfo(i);
        if (!pad)
            continue;
        AllValidWinJoys.JoyStickNum[i].bJoyAttachedToPort = true;
        // diPadSetRanges': sdl's pads have both right stick axes
        AllValidWinJoys.JoyStickNum[i].bZAxisPresent = true;
        AllValidWinJoys.JoyStickNum[i].bZRotPresent = true;
        AllValidWinJoys.JoyStickNum[i].wVendorID = SDL_GetGamepadVendor(pad);
        AllValidWinJoys.JoyStickNum[i].wProductID = SDL_GetGamepadProduct(pad);
    }
}

void diPadInit()
{
    int i = 0;
    while (i < 2)
    {
        AllValidWinJoys.ClearJoyInfo(i);
        i++;
    }

    initPads();

    if (PSGLOBAL(m_field20))
    {
        SDL_Gamepad* pad = (SDL_Gamepad*)PSGLOBAL(m_field20);

        AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort = true;
        // diPadSetRanges': sdl's pads have both right stick axes
        AllValidWinJoys.JoyStickNum[0].bZAxisPresent = true;
        AllValidWinJoys.JoyStickNum[0].bZRotPresent = true;
        AllValidWinJoys.JoyStickNum[0].wVendorID = SDL_GetGamepadVendor(pad);
        AllValidWinJoys.JoyStickNum[0].wProductID = SDL_GetGamepadProduct(pad);
    }

    if (PSGLOBAL(m_field24))
    {
        SDL_Gamepad* pad = (SDL_Gamepad*)PSGLOBAL(m_field24);

        AllValidWinJoys.JoyStickNum[1].bZAxisPresent = true;
        AllValidWinJoys.JoyStickNum[1].bZRotPresent = true;
        AllValidWinJoys.JoyStickNum[1].wVendorID = SDL_GetGamepadVendor(pad);
        AllValidWinJoys.JoyStickNum[1].wProductID = SDL_GetGamepadProduct(pad);
        AllValidWinJoys.JoyStickNum[1].bJoyAttachedToPort = true;
    }
}
