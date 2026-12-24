// the window's events, which were MainWndProc's messages
// windows' types and messages, which the gui takes (windows.h itself on windows)
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioStream.h"
#include "../Audio/Hardware/AEAudioHardware.h"
#include "../Audio/Hardware/AEAudioMixer.h"
#include "../Core/Charset.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/DXUT/DXUTGui.h"
#include "../GUI/Gui.h"
#include "../GUI/Menu/ImGuiMenu.h"
#include "../GUI/WinTypes.h"
#include "../GUI/Windows/Console.h"
#include "../Peds/Input/ControllerConfig.h"
#include "../Peds/Input/Pad.h"
#include "../Plugins/PluginManager.h"
#include "App.h"
#include "Input/Keyboard.h"
#include "Internal.h"
#include "Skeleton.h"

#include <SDL3/SDL.h>

#include <string.h>

// inside a drag of the window's border or title bar
rw::bool32 gInSizeMove;

// pumps the window's events
void MessageLoop()
{
    ProcessEvents();
}

// the window's events, which were MainWndProc's messages. sa-mp's gui still takes windows' messages, so the
// events it wants are handed to it as those (from sdl's events)

// the window was resized inside a drag of its frame
static rw::bool32 s_resizedInSizeMove;
// inside ProcessEvents' pump
static rw::bool32 s_inPump;

static bool GuiMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    return GuiWndProc((HWND)PSGLOBAL(m_field0), message, wParam, lParam);
}

// the plugins see it first, what they keep reaches neither the gui nor the game
static bool SendGuiMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (CPluginManager::WindowMessage(message, wParam, lParam))
        return true;
    return GuiWndProc((HWND)PSGLOBAL(m_field0), message, wParam, lParam);
}

// the MK_ flags of a mouse message
static WPARAM MouseMessageFlags()
{
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(NULL, NULL);
    SDL_Keymod mod = SDL_GetModState();
    WPARAM flags = 0;

    if (buttons & SDL_BUTTON_LMASK)
        flags |= MK_LBUTTON;
    if (buttons & SDL_BUTTON_RMASK)
        flags |= MK_RBUTTON;
    if (buttons & SDL_BUTTON_MMASK)
        flags |= MK_MBUTTON;
    if (buttons & SDL_BUTTON_X1MASK)
        flags |= MK_XBUTTON1;
    if (buttons & SDL_BUTTON_X2MASK)
        flags |= MK_XBUTTON2;
    if (mod & SDL_KMOD_SHIFT)
        flags |= MK_SHIFT;
    if (mod & SDL_KMOD_CTRL)
        flags |= MK_CONTROL;
    return flags;
}

static LPARAM PointParam(float x, float y)
{
    return MAKELPARAM((short)x, (short)y);
}

// the client size into the camera, as WM_SIZE did
static void WindowSized(int width, int height)
{
    rw::Rect rect;

    rect.x = 0;
    rect.y = 0;
    rect.w = width;
    rect.h = height;

    if (bRWInitialised && rect.h > 0 && rect.w > 0 && !(SDL_GetWindowFlags(gWindow) & SDL_WINDOW_MINIMIZED))
    {
        RsEventHandler(rsCAMERASIZE, &rect);

        // sa-mp: windowed, the post effects' buffers follow the client size (the fonts once the drag ends)
        // and fullscreen too, where a compositor can size the window after the mode change returned
        if (!gToggling)
        {
            ScreenSizeChanged(!gInSizeMove);
            if (gInSizeMove)
                s_resizedInSizeMove = TRUE;
        }
    }
}

static bool s_keysDownInPump[SDL_SCANCODE_COUNT];
static RsKeyCodes s_deferredKeyUps[16];
static unsigned int s_deferredKeyUpCount;

// the game was told of the focus loss, and when the window lost it if not yet told (0 none)
static bool s_appInactive = true;
static Uint64 s_focusLostTicks;

static void WindowFocused(bool focused)
{
    s_appInactive = !focused;
    if (!focused)
    {
        // sa-mp: windowed lets go of the mouse
        if (IsWindowedMode())
        {
            ReleaseMouse();
            // the normal arrow over an unfocused window (WM_SETCURSOR's)
            SDL_ShowCursor();
        }
#if !defined(PLATFORM_WINDOWS)
        else
        {
            // the super key's launcher or another window takes a fullscreen game to the taskbar, as d3d9's
            // exclusive mode did on windows, rather than leaving it fullscreen under what came over it (sdl's own
            // minimize on focus loss is off, the game keeps its fullscreen)
            SDL_MinimizeWindow(gWindow);
        }
#endif
        // every sound goes silent while unfocused
        AEAudioMixer.SetMuted(true);
        // fullscreen stops the loop, so its sounds pause where they are. windowed runs on, and the next frame's
        // RescaleChannelVolumes would resume them, so it is only muted
        if (!gSoundsPaused && !RunsInBackground())
        {
            AudioEngine.PauseAllSounds();
            gSoundsPaused = TRUE;
        }
        ForegroundApp = FALSE;
        // fullscreen stops the loop, so the stream is silenced here (sa-mp's mutes it on its next foreground check)
        AudioStreamProcess();
    }
    else
    {
        if (gSoundsPaused)
        {
            AudioEngine.ResumeAllSounds();
            gSoundsPaused = FALSE;
        }
        AEAudioMixer.SetMuted(false);
        // the imgui menu keeps its cursor
        if (!CImGuiMenu::IsOpen())
            SDL_HideCursor();
        ForegroundApp = TRUE;
    }

    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(1)->Clear(false, true);
    // what was held or moved when the focus went is dropped, so nothing stays pressed or keeps turning
    gMouseDeltaX = 0.0f;
    gMouseDeltaY = 0.0f;
    gMouseWheel = 0.0f;
    gMouseButtonsPressed = 0;
    gMouseButtonsHeldOver = 0;
    s_deferredKeyUpCount = 0;

    UpdateRelativeMouse();
}

// a key into the gui, as WM_KEYDOWN/WM_KEYUP (WM_SYSKEY* with alt held) and the WM_CHAR TranslateMessage made of the
// control keys; true if the gui took the key
static bool KeyToGui(const SDL_KeyboardEvent& key)
{
    int vk = ScancodeToVirtualKey(key.scancode);
    bool alt = (key.mod & SDL_KMOD_ALT) != 0;
#if defined(PLATFORM_MACOS)
    bool ctrl = (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
#else
    bool ctrl = (key.mod & SDL_KMOD_CTRL) != 0;
#endif

    if (!vk)
        return false;

    LPARAM lParam = 1 | ((LPARAM)(key.raw & 0xff) << 16);
    if (IsExtendedScancode(key.scancode))
        lParam |= 1 << 24;
    if (alt)
        lParam |= 1 << 29;
    if (key.repeat || !key.down)
        lParam |= 1 << 30;
    if (!key.down)
        lParam |= 1u << 31;

    bool system = (alt && !ctrl) || vk == VK_F10;
    UINT message = key.down ? (system ? WM_SYSKEYDOWN : WM_KEYDOWN) : (system ? WM_SYSKEYUP : WM_KEYUP);

    bool taken = SendGuiMessage(message, vk, lParam);

    // the characters text input doesn't give: enter, escape, backspace, tab and ctrl's letters. TranslateMessage made
    // them ahead of the key's message, whether the gui took the key or not
    if (key.down && !system && !(ctrl && alt))
    {
        WPARAM character = 0;

        if (vk == VK_RETURN)
            character = ctrl ? 10 : 13;
        else if (vk == VK_ESCAPE)
            character = 27;
        else if (vk == VK_BACK)
            character = 8;
        else if (vk == VK_TAB)
            character = 9;
        else if (ctrl && vk >= 'A' && vk <= 'Z')
            character = vk - 'A' + 1;

        if (character)
            SendGuiMessage(WM_CHAR, character, lParam);
    }

    return taken;
}

// the keys pressed in this pump, and the releases held for the next

static void HandleKey(const SDL_KeyboardEvent& key)
{
    int vk = ScancodeToVirtualKey(key.scancode);

    if (key.down && vk)
    {
        NoteKeyPressed(vk);
        // the left and right ones as well, for GetAsyncKeyState's tests of them
        if (key.scancode == SDL_SCANCODE_LSHIFT)
            NoteKeyPressed(VK_LSHIFT);
        else if (key.scancode == SDL_SCANCODE_RSHIFT)
            NoteKeyPressed(VK_RSHIFT);
        else if (key.scancode == SDL_SCANCODE_LCTRL)
            NoteKeyPressed(VK_LCONTROL);
        else if (key.scancode == SDL_SCANCODE_RCTRL)
            NoteKeyPressed(VK_RCONTROL);
        else if (key.scancode == SDL_SCANCODE_LALT)
            NoteKeyPressed(VK_LMENU);
        else if (key.scancode == SDL_SCANCODE_RALT)
            NoteKeyPressed(VK_RMENU);
    }

    // sa-mp: alt+enter switches between fullscreen and windowed, ahead of everything else
    if (key.down && !key.repeat && key.scancode == SDL_SCANCODE_RETURN && (key.mod & SDL_KMOD_ALT))
    {
        ToggleWindowedMode();
        return;
    }

    // samp: chat, dialogs and other gui elements take keyboard input first
    if (KeyToGui(key))
        return;

    RsKeyCodes ck;

    if (gtaTranslateKey(&ck, key.scancode, key.key))
    {
        // a release in the pump of its press waits for the next one, so the game sees the press for a frame
        if (!key.down && s_keysDownInPump[key.scancode] && s_deferredKeyUpCount < SDL_arraysize(s_deferredKeyUps))
            s_deferredKeyUps[s_deferredKeyUpCount++] = ck;
        else
        {
            // pressed again in the pump, so the waiting release is dropped and the key stays held
            if (key.down)
            {
                unsigned int kept = 0;
                for (unsigned int i = 0; i < s_deferredKeyUpCount; i++)
                    if (s_deferredKeyUps[i] != ck)
                        s_deferredKeyUps[kept++] = s_deferredKeyUps[i];
                s_deferredKeyUpCount = kept;
            }
            RsKeyboardEventHandler(key.down ? rsKEYDOWN : rsKEYUP, &ck);
        }
        if (key.down)
            s_keysDownInPump[key.scancode] = true;
    }

    if (key.scancode == SDL_SCANCODE_LSHIFT || key.scancode == SDL_SCANCODE_RSHIFT)
    {
        gtaTranslateShiftKey(&ck, key.down);
    }
}

// typed text into the gui as utf-16 WM_CHARs (the gui works in unicode)
static void HandleText(const SDL_TextInputEvent& text)
{
    const char* input = text.text;
    size_t left = input ? strlen(input) : 0;

    while (left > 0)
    {
        Uint32 codepoint = SDL_StepUTF8(&input, &left);
        if (codepoint == 0)
            break;

        // the scripts get the ansi window's WM_CHAR, in the server's charset
        char utf8[UTF8_MAX_CHAR + 1] = {};
        char ansi[8] = {};
        *SDL_UCS4ToUTF8(codepoint, utf8) = '\0';
        if (Utf8ToServer(utf8, ansi, sizeof(ansi)) == 1 && CPluginManager::WindowMessage(WM_CHAR, (unsigned char)ansi[0], 1))
            continue;

        if (codepoint >= 0x10000)
        {
            codepoint -= 0x10000;
            GuiMessage(WM_CHAR, 0xD800 + (codepoint >> 10), 1);
            GuiMessage(WM_CHAR, 0xDC00 + (codepoint & 0x3FF), 1);
        }
        else
            GuiMessage(WM_CHAR, codepoint, 1);
    }
}

static void HandleMouseButton(const SDL_MouseButtonEvent& button)
{
    UINT message = 0;
    WPARAM extra = 0;

    switch (button.button)
    {
        case SDL_BUTTON_LEFT:
            // the second press of a double click, as a window class with CS_DBLCLKS sends it
            message = button.down ? (button.clicks == 2 ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN) : WM_LBUTTONUP;
            if (button.down)
                NoteKeyPressed(VK_LBUTTON);
            break;
        case SDL_BUTTON_RIGHT:
            message = button.down ? WM_RBUTTONDOWN : WM_RBUTTONUP;
            if (button.down)
                NoteKeyPressed(VK_RBUTTON);
            break;
        case SDL_BUTTON_MIDDLE:
            message = button.down ? WM_MBUTTONDOWN : WM_MBUTTONUP;
            if (button.down)
                NoteKeyPressed(VK_MBUTTON);
            break;
        case SDL_BUTTON_X1:
            message = button.down ? WM_XBUTTONDOWN : WM_XBUTTONUP;
            extra = (WPARAM)XBUTTON1 << 16;
            if (button.down)
                NoteKeyPressed(VK_XBUTTON1);
            break;
        case SDL_BUTTON_X2:
            message = button.down ? WM_XBUTTONDOWN : WM_XBUTTONUP;
            extra = (WPARAM)XBUTTON2 << 16;
            if (button.down)
                NoteKeyPressed(VK_XBUTTON2);
            break;
    }

    LPARAM point = PointParam(button.x, button.y);
    if (message && CPluginManager::WindowMessage(message, MouseMessageFlags() | extra, point))
    {
        if (!button.down)
            gMouseButtonsHeldOver &= ~SDL_BUTTON_MASK(button.button);
        return;
    }

    if (button.down)
    {
        gMouseButtonsPressed |= SDL_BUTTON_MASK(button.button);
        // a click in the client area takes the mouse
        if (gAwaitClientClick && IsCursorInClientArea())
        {
            gAwaitClientClick = FALSE;
            UpdateRelativeMouse();
        }
    }
    else
        gMouseButtonsHeldOver &= ~SDL_BUTTON_MASK(button.button);

    // the window keeps the mouse through a drag out of it (SetCapture's): sdl's auto capture does it
    if (message)
        GuiMessage(message, MouseMessageFlags() | extra, point);
}

static void HandleMouseMotion(const SDL_MouseMotionEvent& motion)
{
#if defined(PLATFORM_WINDOWS)
    if (SDL_GetWindowRelativeMouseMode(gWindow))
    {
        gMouseDeltaX += motion.xrel;
        gMouseDeltaY += motion.yrel;
    }
    else
    {
        gMouseDeltaX += motion.x - gCursorX;
        gMouseDeltaY += motion.y - gCursorY;
    }
#else
    // sdl's own movement, which skips warps however late their motion comes; the first one after the
    // relative mode is taken is dropped, as x11 (xwayland) gives it the jump from wherever the pointer last was
    if (gDropNextMotion)
        gDropNextMotion = FALSE;
    else
    {
        gMouseDeltaX += motion.xrel;
        gMouseDeltaY += motion.yrel;
    }
#endif
    gCursorX = motion.x;
    gCursorY = motion.y;

    if (SDL_GetWindowRelativeMouseMode(gWindow))
        return;

    LPARAM point = PointParam(motion.x, motion.y);

    if (SendGuiMessage(WM_MOUSEMOVE, MouseMessageFlags(), point))
        return;

    FrontEndMenuManager.WinMousePosX = (short)LOWORD(point);
    FrontEndMenuManager.WinMousePosY = (short)HIWORD(point);
}

static void HandleMouseWheel(const SDL_MouseWheelEvent& wheel)
{
    float y = wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -wheel.y : wheel.y;
    short delta = (short)(y * WHEEL_DELTA);

    // WM_MOUSEWHEEL's point is on the screen
    float x = 0.0f, cursorY = 0.0f;
    SDL_GetGlobalMouseState(&x, &cursorY);
    WPARAM wParam = MAKEWPARAM(MouseMessageFlags(), delta);
    LPARAM point = PointParam(x, cursorY);
    if (CPluginManager::WindowMessage(WM_MOUSEWHEEL, wParam, point))
        return;

    gMouseWheel += y * WHEEL_DELTA;
    GuiMessage(WM_MOUSEWHEEL, wParam, point);
}

// the imgui menu was open after the last pump
static bool s_menuWasOpen;

// the imgui menu opened or closed: like sa-mp's scoreboard (cursor mode 3) the game keeps the keyboard, not the mouse.
// nothing the mouse did meanwhile carries over
static void MenuToggled()
{
    s_menuWasOpen = CImGuiMenu::IsOpen();

    CPad::GetPad(0)->ClearMouseHistory();
    gMouseDeltaX = 0.0f;
    gMouseDeltaY = 0.0f;
    gMouseWheel = 0.0f;
    gMouseButtonsPressed = 0;
    if (s_menuWasOpen)
        gMouseButtonsHeldOver = 0;
    else
    {
        // non-relative movement continues from where the menu left the cursor
        gMouseButtonsHeldOver = SDL_GetMouseState(&gCursorX, &gCursorY);
    }

    if (WindowHasFocus())
    {
        if (s_menuWasOpen)
            SDL_ShowCursor();
        else
            SDL_HideCursor();
    }
    UpdateRelativeMouse();
}

static void HandleEvent(const SDL_Event& event)
{
    // the imgui menu's key, and while it's open the keyboard and the mouse, go to it ahead of sa-mp's gui and the game
    if (CImGuiMenu::ProcessEvent(event))
        return;

    switch (event.type)
    {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            // WM_CLOSE's
            SaveWindowedRect();
            ReleaseMouse();
            diRelease();
            RsGlobal.quit = TRUE;
            break;

        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            // sized in a drag it was already taken by the watch
            if (!gInSizeMove)
                WindowSized(event.window.data1, event.window.data2);
            break;

        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            SendGuiMessage(WM_ACTIVATE, WA_ACTIVE, 0);
            SendGuiMessage(WM_ACTIVATEAPP, TRUE, 0);
            SendGuiMessage(WM_SETFOCUS, 0, 0);
            s_focusLostTicks = 0;
#if !defined(PLATFORM_WINDOWS)
            // a click on the frame (no size move callback here) mustn't grab the mouse
            gAwaitClientClick = !IsCursorInClientArea();
#endif
            if (s_appInactive)
                WindowFocused(true);
            else
                UpdateRelativeMouse();
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            SendGuiMessage(WM_ACTIVATE, WA_INACTIVE, 0);
            SendGuiMessage(WM_ACTIVATEAPP, FALSE, 0);
            SendGuiMessage(WM_KILLFOCUS, 0, 0);
#if defined(PLATFORM_WINDOWS)
            WindowFocused(false);
#else
            // the game is told only if the focus stays lost, as grabs make it flap on x11 and wayland
            s_focusLostTicks = SDL_GetTicks() | 1;
            gAwaitClientClick = FALSE;
            UpdateRelativeMouse();
#endif
            break;

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            HandleKey(event.key);
            break;

        case SDL_EVENT_TEXT_INPUT:
            HandleText(event.text);
            break;

#if !defined(PLATFORM_WINDOWS)
        case SDL_EVENT_TEXT_EDITING:
            InputImeEditing(event.edit.text, event.edit.start, event.edit.length);
            break;

        case SDL_EVENT_TEXT_EDITING_CANDIDATES:
            InputImeCandidates(event.edit_candidates.candidates, event.edit_candidates.num_candidates, event.edit_candidates.selected_candidate, event.edit_candidates.horizontal);
            break;

#endif

        // the input language changed: sdl takes WM_INPUTLANGCHANGE, so the ime box learns it from here
        case SDL_EVENT_KEYMAP_CHANGED:
#if defined(PLATFORM_WINDOWS)
            SendGuiMessage(WM_INPUTLANGCHANGE, 0, (LPARAM)GetKeyboardLayout(0));
#else
            InputImeKeymapChanged();
#endif
            break;

        case SDL_EVENT_MOUSE_MOTION:
            HandleMouseMotion(event.motion);
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            HandleMouseButton(event.button);
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            HandleMouseWheel(event.wheel);
            break;

        case SDL_EVENT_GAMEPAD_ADDED:
            // a pad plugged in while the game runs is taken too, directinput's were only enumerated at start
            if (OpenPad(event.gdevice.which))
            {
                FillPadInfo();
                ControlsManager.m_bJoyJustInitialised = true;
            }
            break;

        case SDL_EVENT_GAMEPAD_REMOVED:
            for (unsigned int i = 0; i < 2; i++)
            {
                SDL_Gamepad** pad = PadSlot(i);
                if (*pad && SDL_GetGamepadID(*pad) == event.gdevice.which)
                {
                    SDL_CloseGamepad(*pad);
                    *pad = NULL;
                    AllValidWinJoys.ClearJoyInfo(i);
                }
            }
            break;
    }
}

// windows runs a drag of the frame in a modal loop of its own, which the pump doesn't come back from until the drag ends
// (WM_ENTERSIZEMOVE's)
static void SizeMoveStarted()
{
    gInSizeMove = TRUE;
    s_resizedInSizeMove = FALSE;
    UpdateRelativeMouse();
}

#if defined(PLATFORM_WINDOWS)
// windows runs a drag of the window's frame in a modal loop of its own
bool SDLCALL SizeMoveHook(void* userdata, MSG* msg)
{
    if (msg->message == WM_ENTERSIZEMOVE)
        SizeMoveStarted();
    return true;
}
#endif

// inside the drag sdl sends the window's expose on a timer: the game (and the netcode) keeps running on it, as the
// original's WM_TIMER did
bool SDLCALL EventWatch(void* userdata, SDL_Event* event)
{
    if (!s_inPump || !gInSizeMove || !gWindow || event->window.windowID != SDL_GetWindowID(gWindow))
        return true;

    if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
        WindowSized(event->window.data1, event->window.data2);
    else if (event->type == SDL_EVENT_WINDOW_EXPOSED && bRWInitialised && gGameState == GS_PLAYING_GAME)
        RsEventHandler(rsIDLE, (void*)TRUE);
    return true;
}

void ProcessEvents()
{
    SDL_Event event;

    for (unsigned int i = 0; i < s_deferredKeyUpCount; i++)
        RsKeyboardEventHandler(rsKEYUP, &s_deferredKeyUps[i]);
    s_deferredKeyUpCount = 0;
    SDL_zeroa(s_keysDownInPump);

    s_inPump = TRUE;
    while (SDL_PollEvent(&event))
    {
        s_inPump = FALSE;
        HandleEvent(event);
        s_inPump = TRUE;
    }
    s_inPump = FALSE;

#if defined(__APPLE__)
    if (bRWInitialised && gWindow && !gToggling && !gInSizeMove &&
        !(SDL_GetWindowFlags(gWindow) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)))
    {
        int width, height;
        if (SDL_GetWindowSizeInPixels(gWindow, &width, &height) && width > 0 && height > 0 &&
            (width != RsGlobal.screenWidth || height != RsGlobal.screenHeight))
            WindowSized(width, height);
    }
#endif

    // its key, esc or its window's close button
    if (CImGuiMenu::IsOpen() != s_menuWasOpen)
        MenuToggled();
    // sa-mp's key and mouse button tests follow the game's keyboard and mouse
    SetInputBlocked(CImGuiMenu::WantsTextInput(), CImGuiMenu::IsOpen());
    // from the console's options, out of its frame as alt+enter's toggle is
    if (CConsole::TakeWindowOptionsChanged())
        ApplyWindowOptions();

    if (s_focusLostTicks && SDL_GetTicks() - s_focusLostTicks >= 150)
    {
        s_focusLostTicks = 0;
        if (!WindowHasFocus())
            WindowFocused(false);
    }

    // the drag ended (WM_EXITSIZEMOVE's)
    if (gInSizeMove)
    {
        gInSizeMove = FALSE;
        if (IsWindowedMode() && bRWInitialised)
        {
            if (s_resizedInSizeMove)
                ScreenSizeChanged(TRUE);
            SaveWindowedRect();
        }
        s_resizedInSizeMove = FALSE;
        UpdateRelativeMouse();
    }
}
