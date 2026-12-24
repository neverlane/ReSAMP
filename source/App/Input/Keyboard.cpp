// the keyboard's and the mouse buttons' state by windows virtual-key code, kept from sdl's events
#include "Keyboard.h"

#include <SDL3/SDL.h>

struct VirtualKeyScancode
{
    uint8_t vk;
    SDL_Scancode scancode;
};

// one row per key; the first row of a virtual-key code is its scancode
static const VirtualKeyScancode s_keys[] = {
    {VK_BACK, SDL_SCANCODE_BACKSPACE},
    {VK_TAB, SDL_SCANCODE_TAB},
    {VK_RETURN, SDL_SCANCODE_RETURN},
    {VK_RETURN, SDL_SCANCODE_KP_ENTER},
    {VK_SHIFT, SDL_SCANCODE_LSHIFT},
    {VK_SHIFT, SDL_SCANCODE_RSHIFT},
    {VK_CONTROL, SDL_SCANCODE_LCTRL},
    {VK_CONTROL, SDL_SCANCODE_RCTRL},
    {VK_MENU, SDL_SCANCODE_LALT},
    {VK_MENU, SDL_SCANCODE_RALT},
    {VK_PAUSE, SDL_SCANCODE_PAUSE},
    {VK_CAPITAL, SDL_SCANCODE_CAPSLOCK},
    {VK_ESCAPE, SDL_SCANCODE_ESCAPE},
    {VK_SPACE, SDL_SCANCODE_SPACE},
    {VK_PRIOR, SDL_SCANCODE_PAGEUP},
    {VK_NEXT, SDL_SCANCODE_PAGEDOWN},
    {VK_END, SDL_SCANCODE_END},
    {VK_HOME, SDL_SCANCODE_HOME},
    {VK_LEFT, SDL_SCANCODE_LEFT},
    {VK_UP, SDL_SCANCODE_UP},
    {VK_RIGHT, SDL_SCANCODE_RIGHT},
    {VK_DOWN, SDL_SCANCODE_DOWN},
    {VK_SNAPSHOT, SDL_SCANCODE_PRINTSCREEN},
    {VK_INSERT, SDL_SCANCODE_INSERT},
    {VK_DELETE, SDL_SCANCODE_DELETE},
    {'0', SDL_SCANCODE_0},
    {'1', SDL_SCANCODE_1},
    {'2', SDL_SCANCODE_2},
    {'3', SDL_SCANCODE_3},
    {'4', SDL_SCANCODE_4},
    {'5', SDL_SCANCODE_5},
    {'6', SDL_SCANCODE_6},
    {'7', SDL_SCANCODE_7},
    {'8', SDL_SCANCODE_8},
    {'9', SDL_SCANCODE_9},
    {'A', SDL_SCANCODE_A},
    {'B', SDL_SCANCODE_B},
    {'C', SDL_SCANCODE_C},
    {'D', SDL_SCANCODE_D},
    {'E', SDL_SCANCODE_E},
    {'F', SDL_SCANCODE_F},
    {'G', SDL_SCANCODE_G},
    {'H', SDL_SCANCODE_H},
    {'I', SDL_SCANCODE_I},
    {'J', SDL_SCANCODE_J},
    {'K', SDL_SCANCODE_K},
    {'L', SDL_SCANCODE_L},
    {'M', SDL_SCANCODE_M},
    {'N', SDL_SCANCODE_N},
    {'O', SDL_SCANCODE_O},
    {'P', SDL_SCANCODE_P},
    {'Q', SDL_SCANCODE_Q},
    {'R', SDL_SCANCODE_R},
    {'S', SDL_SCANCODE_S},
    {'T', SDL_SCANCODE_T},
    {'U', SDL_SCANCODE_U},
    {'V', SDL_SCANCODE_V},
    {'W', SDL_SCANCODE_W},
    {'X', SDL_SCANCODE_X},
    {'Y', SDL_SCANCODE_Y},
    {'Z', SDL_SCANCODE_Z},
    {VK_LWIN, SDL_SCANCODE_LGUI},
    {VK_RWIN, SDL_SCANCODE_RGUI},
    {VK_APPS, SDL_SCANCODE_APPLICATION},
    {VK_NUMPAD0, SDL_SCANCODE_KP_0},
    {VK_NUMPAD1, SDL_SCANCODE_KP_1},
    {VK_NUMPAD2, SDL_SCANCODE_KP_2},
    {VK_NUMPAD3, SDL_SCANCODE_KP_3},
    {VK_NUMPAD4, SDL_SCANCODE_KP_4},
    {VK_NUMPAD5, SDL_SCANCODE_KP_5},
    {VK_NUMPAD6, SDL_SCANCODE_KP_6},
    {VK_NUMPAD7, SDL_SCANCODE_KP_7},
    {VK_NUMPAD8, SDL_SCANCODE_KP_8},
    {VK_NUMPAD9, SDL_SCANCODE_KP_9},
    {VK_MULTIPLY, SDL_SCANCODE_KP_MULTIPLY},
    {VK_ADD, SDL_SCANCODE_KP_PLUS},
    {VK_SUBTRACT, SDL_SCANCODE_KP_MINUS},
    {VK_DECIMAL, SDL_SCANCODE_KP_PERIOD},
    {VK_DIVIDE, SDL_SCANCODE_KP_DIVIDE},
    {VK_F1, SDL_SCANCODE_F1},
    {VK_F2, SDL_SCANCODE_F2},
    {VK_F3, SDL_SCANCODE_F3},
    {VK_F4, SDL_SCANCODE_F4},
    {VK_F5, SDL_SCANCODE_F5},
    {VK_F6, SDL_SCANCODE_F6},
    {VK_F7, SDL_SCANCODE_F7},
    {VK_F8, SDL_SCANCODE_F8},
    {VK_F9, SDL_SCANCODE_F9},
    {VK_F10, SDL_SCANCODE_F10},
    {VK_F11, SDL_SCANCODE_F11},
    {VK_F12, SDL_SCANCODE_F12},
    {VK_NUMLOCK, SDL_SCANCODE_NUMLOCKCLEAR},
    {VK_SCROLL, SDL_SCANCODE_SCROLLLOCK},
    {VK_LSHIFT, SDL_SCANCODE_LSHIFT},
    {VK_RSHIFT, SDL_SCANCODE_RSHIFT},
    {VK_LCONTROL, SDL_SCANCODE_LCTRL},
    {VK_RCONTROL, SDL_SCANCODE_RCTRL},
    {VK_LMENU, SDL_SCANCODE_LALT},
    {VK_RMENU, SDL_SCANCODE_RALT},
    {VK_OEM_1, SDL_SCANCODE_SEMICOLON},
    {VK_OEM_PLUS, SDL_SCANCODE_EQUALS},
    {VK_OEM_COMMA, SDL_SCANCODE_COMMA},
    {VK_OEM_MINUS, SDL_SCANCODE_MINUS},
    {VK_OEM_PERIOD, SDL_SCANCODE_PERIOD},
    {VK_OEM_2, SDL_SCANCODE_SLASH},
    {VK_OEM_3, SDL_SCANCODE_GRAVE},
    {VK_OEM_4, SDL_SCANCODE_LEFTBRACKET},
    {VK_OEM_5, SDL_SCANCODE_BACKSLASH},
    {VK_OEM_6, SDL_SCANCODE_RIGHTBRACKET},
    {VK_OEM_7, SDL_SCANCODE_APOSTROPHE},
    {VK_OEM_102, SDL_SCANCODE_NONUSBACKSLASH},
};

// the keypad's keys without num lock are the navigation keys, as windows sends them
static const VirtualKeyScancode s_keypadNoNumLock[] = {
    {VK_INSERT, SDL_SCANCODE_KP_0}, {VK_END, SDL_SCANCODE_KP_1},   {VK_DOWN, SDL_SCANCODE_KP_2},        {VK_NEXT, SDL_SCANCODE_KP_3},
    {VK_LEFT, SDL_SCANCODE_KP_4},   {VK_CLEAR, SDL_SCANCODE_KP_5}, {VK_RIGHT, SDL_SCANCODE_KP_6},       {VK_HOME, SDL_SCANCODE_KP_7},
    {VK_UP, SDL_SCANCODE_KP_8},     {VK_PRIOR, SDL_SCANCODE_KP_9}, {VK_DELETE, SDL_SCANCODE_KP_PERIOD},
};

// bit 0 of AsyncKeyState
static bool s_pressed[256];
// EmulateVirtualKey's
static bool s_emulated[256];
// SetInputBlocked's
static bool s_keysBlocked;
static bool s_mouseButtonsBlocked;

void NoteKeyPressed(int vk)
{
    if (vk > 0 && vk < 256)
        s_pressed[vk] = true;
}

int ScancodeToVirtualKey(int scancode)
{
    if (!(SDL_GetModState() & SDL_KMOD_NUM))
    {
        for (size_t i = 0; i < SDL_arraysize(s_keypadNoNumLock); i++)
        {
            if (s_keypadNoNumLock[i].scancode == scancode)
                return s_keypadNoNumLock[i].vk;
        }
    }
    for (size_t i = 0; i < SDL_arraysize(s_keys); i++)
    {
        if (s_keys[i].scancode == scancode)
            return s_keys[i].vk;
    }
    return 0;
}

bool IsExtendedScancode(int scancode)
{
    switch (scancode)
    {
        case SDL_SCANCODE_RCTRL:
        case SDL_SCANCODE_RALT:
        case SDL_SCANCODE_INSERT:
        case SDL_SCANCODE_DELETE:
        case SDL_SCANCODE_HOME:
        case SDL_SCANCODE_END:
        case SDL_SCANCODE_PAGEUP:
        case SDL_SCANCODE_PAGEDOWN:
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_KP_DIVIDE:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_NUMLOCKCLEAR:
        case SDL_SCANCODE_LGUI:
        case SDL_SCANCODE_RGUI:
        case SDL_SCANCODE_APPLICATION:
        case SDL_SCANCODE_PRINTSCREEN:
            return true;
    }
    return false;
}

static bool IsVirtualKeyDown(int vk)
{
    const bool* keys = SDL_GetKeyboardState(NULL);
    SDL_MouseButtonFlags buttons;

    if (vk > 0 && vk < 256 && s_emulated[vk])
        return true;

    switch (vk)
    {
        case VK_LBUTTON:
            buttons = SDL_GetMouseState(NULL, NULL);
            return (buttons & SDL_BUTTON_LMASK) != 0;
        case VK_RBUTTON:
            buttons = SDL_GetMouseState(NULL, NULL);
            return (buttons & SDL_BUTTON_RMASK) != 0;
        case VK_MBUTTON:
            buttons = SDL_GetMouseState(NULL, NULL);
            return (buttons & SDL_BUTTON_MMASK) != 0;
        case VK_XBUTTON1:
            buttons = SDL_GetMouseState(NULL, NULL);
            return (buttons & SDL_BUTTON_X1MASK) != 0;
        case VK_XBUTTON2:
            buttons = SDL_GetMouseState(NULL, NULL);
            return (buttons & SDL_BUTTON_X2MASK) != 0;
        case VK_SHIFT:
            return keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
        case VK_CONTROL:
#if defined(PLATFORM_MACOS)
            // cmd+c and cmd+v
            if (keys[SDL_SCANCODE_LGUI] || keys[SDL_SCANCODE_RGUI])
                return true;
#endif
            return keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL];
        case VK_MENU:
            return keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT];
    }

    for (size_t i = 0; i < SDL_arraysize(s_keys); i++)
    {
        if (s_keys[i].vk == vk && keys[s_keys[i].scancode])
            return true;
    }
    return false;
}

static bool IsMouseButton(int vk)
{
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
}

bool IsKeyDown(int vk)
{
    if (IsMouseButton(vk) ? s_mouseButtonsBlocked : s_keysBlocked)
        return false;
    return IsVirtualKeyDown(vk);
}

void GetKeysDown(bool down[256])
{
    // optimisation: one pass over the table, not one per code
    const bool* keys = SDL_GetKeyboardState(NULL);
    SDL_memset(down, 0, 256 * sizeof(bool));
    for (size_t i = 0; i < SDL_arraysize(s_keys); i++)
    {
        if (keys[s_keys[i].scancode])
            down[s_keys[i].vk] = true;
    }
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(NULL, NULL);
    down[VK_LBUTTON] = (buttons & SDL_BUTTON_LMASK) != 0;
    down[VK_RBUTTON] = (buttons & SDL_BUTTON_RMASK) != 0;
    down[VK_MBUTTON] = (buttons & SDL_BUTTON_MMASK) != 0;
    down[VK_XBUTTON1] = (buttons & SDL_BUTTON_X1MASK) != 0;
    down[VK_XBUTTON2] = (buttons & SDL_BUTTON_X2MASK) != 0;
    for (int vk = 1; vk < 256; vk++)
    {
        if (IsMouseButton(vk) ? s_mouseButtonsBlocked : s_keysBlocked)
            down[vk] = false;
        else if (s_emulated[vk])
            down[vk] = true;
    }
    down[0] = false;
}

void EmulateVirtualKey(int vk, bool down)
{
    if (vk <= 0 || vk >= 256)
        return;
    if (down && !s_emulated[vk])
        s_pressed[vk] = true;
    s_emulated[vk] = down;

    // the generic modifiers as their left keys
    int key = vk == VK_SHIFT ? VK_LSHIFT : vk == VK_CONTROL ? VK_LCONTROL : vk == VK_MENU ? VK_LMENU : vk;
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    for (size_t i = 0; i < SDL_arraysize(s_keys); i++)
    {
        if (s_keys[i].vk == key)
        {
            scancode = s_keys[i].scancode;
            break;
        }
    }
    if (scancode == SDL_SCANCODE_UNKNOWN)
        return;
    SDL_Window* window = SDL_GetKeyboardFocus();
    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.timestamp = SDL_GetTicksNS();
    event.key.windowID = window ? SDL_GetWindowID(window) : 0;
    event.key.scancode = scancode;
    event.key.mod = SDL_GetModState();
    event.key.key = SDL_GetKeyFromScancode(scancode, event.key.mod, false);
    event.key.down = down;
    SDL_PushEvent(&event);
}

void SetInputBlocked(bool keys, bool mouseButtons)
{
    // nothing pressed before a change carries over
    if (keys != s_keysBlocked || mouseButtons != s_mouseButtonsBlocked)
    {
        for (int vk = 0; vk < (int)SDL_arraysize(s_pressed); vk++)
        {
            if (IsMouseButton(vk) ? mouseButtons != s_mouseButtonsBlocked : keys != s_keysBlocked)
                s_pressed[vk] = false;
        }
    }
    s_keysBlocked = keys;
    s_mouseButtonsBlocked = mouseButtons;
}

int16_t AsyncKeyState(int vk)
{
    int16_t state = 0;

    if (IsMouseButton(vk) ? s_mouseButtonsBlocked : s_keysBlocked)
        return 0;

    // sdl's state is the window's, GetAsyncKeyState's was the whole system's
    if (IsVirtualKeyDown(vk))
        state |= (int16_t)0x8000;
    if (vk > 0 && vk < 256 && s_pressed[vk])
    {
        state |= 1;
        s_pressed[vk] = false;
    }
    return state;
}
