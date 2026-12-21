// the window: its creation, the video modes, alt+enter's windowed mode, focus and gamma
// windows' types and messages, which the gui takes (windows.h itself on windows)
#include "../Core/Pad.h"
#include "../Core/controllerconfig.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/DXUT/dxutgui.h"
#include "../GUI/console.h"
#include "../GUI/gui.h"
#include "../Peds/Ped.h"
#include "../Renderer/PostEffects.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/setup.h"
#include "../Text/charset.h"
#include "../platform/platform.h"
#include "../platform/wintypes.h"
#include "../skeleton/platform.h"
#include "../skeleton/skeleton.h"
#include "app.h"
#include "internal.h"

#include <SDL3/SDL.h>

#include <stdio.h>

int32 nVideoModeListSubSystem = -1;

int32 GcurSelVM = -1;

rw::SubSystemInfo subsystemInfo[16];

extern "C"
{
    char** arrayOfVideomode;
}

int32 monitorCount;

int32 uiAdapter;

static rw::bool32 multiMonitor;

rw::bool32 bMultipleMonitors;

// the sdl window librw's device draws into; PSGLOBAL(m_field0) keeps its win32 handle
SDL_Window* gWindow;

CGamma GammaTable;

void psWindowSetText(const char* text)
{
    char title[256];

    ConvertCharset(GetSystemCharset(), "UTF-8", text, title, sizeof(title));
    SDL_SetWindowTitle(gWindow, title);
}

// sdl makes the window (hidden until librw has its context, as the original's had no WS_VISIBLE), and librw
// gets it through EngineOpenParams
void* InitInstance(void* instance)
{
#ifdef RW_VULKAN
    // librw's vulkan device makes its own d24s8 attachment
    SDL_WindowFlags api = SDL_WINDOW_VULKAN;
#elif defined(RW_METAL)
    SDL_WindowFlags api = SDL_WINDOW_METAL;
#else
    // the d3d9 device's d24s8 depth and stencil, sdl's default has no stencil and may be 16-bit depth
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_WindowFlags api = SDL_WINDOW_OPENGL;
#endif

    // sa-mp's window title (subclass.cpp ClientInstallWindowProcedure)
    gWindow = SDL_CreateWindow("GTA:SA:MP", RsGlobal.screenWidth, RsGlobal.screenHeight, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | api);
    if (!gWindow)
        return NULL;

    // WM_GETMINMAXINFO's minimum
    SDL_SetWindowMinimumSize(gWindow, 320, 240);

#if defined(_WIN32)
    // the win32 handle, which the gui takes
    return SDL_GetPointerProperty(SDL_GetWindowProperties(gWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
#else
    return gWindow;
#endif
}

rw::bool32 psAlwaysOnTop(rw::bool32 alwaysOnTop)
{
    return (rw::bool32)SDL_SetWindowAlwaysOnTop(gWindow, alwaysOnTop != FALSE);
}

int32 j__RwEngineGetNumVideoModes()
{
    return rw::Engine::getNumVideoModes();
}

rw::bool32 FreeVideoModeList()
{
    int32 numModes = rw::Engine::getNumVideoModes();

    if (arrayOfVideomode)
    {
        for (int32 i = 0; i < numModes; i++)
        {
            rwFree(arrayOfVideomode[i]);
        }

        rwFree(arrayOfVideomode);
        arrayOfVideomode = NULL;
    }

    return TRUE;
}

extern "C" char** GetVideoModeStringArray_()
{
    rw::VideoMode vm;

    if (arrayOfVideomode)
    {
        if (nVideoModeListSubSystem == rw::Engine::getCurrentSubSystem())
        {
            return arrayOfVideomode;
        }

        FreeVideoModeList();
    }

    nVideoModeListSubSystem = rw::Engine::getCurrentSubSystem();

    int32 numModes = rw::Engine::getNumVideoModes();

    arrayOfVideomode = (char**)CMemoryMgr::Calloc(numModes, sizeof(char*), 0);

    for (int32 i = 0; i < numModes; i++)
    {
        rw::Engine::getVideoModeInfo(&vm, i);

        if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
        {
            char* text = (char*)CMemoryMgr::Calloc(100, 1, 0);

            arrayOfVideomode[i] = text;
            sprintf(text, "%dx%d", vm.width, vm.height);
        }
        else
        {
            arrayOfVideomode[i] = NULL;
        }
    }

    return arrayOfVideomode;
}

// the camera raster at the window's client size
static void ResizeCameraToClient()
{
    int width = 0;
    int height = 0;
    rw::Rect rect;

    SDL_GetWindowSizeInPixels(gWindow, &width, &height);
    rect.x = 0;
    rect.y = 0;
    rect.w = width > 0 ? width : 1;
    rect.h = height > 0 ? height : 1;
    RsEventHandler(rsCAMERASIZE, &rect);
}

// RwD3D9ChangeVideoMode's part: librw's gl3 device leaves an external window's size and fullscreen to the app, so the
// window takes the mode here and the camera follows it
void ApplyVideoMode(int32 Mode)
{
    rw::VideoMode vm;

    rw::Engine::getVideoModeInfo(&vm, Mode);
    rw::Engine::setVideoMode(Mode);

    if (vm.flags & rw::VIDEOMODEEXCLUSIVE)
    {
#if defined(_WIN32)
        SDL_DisplayMode mode;
        const SDL_DisplayID display = SDL_GetDisplayForWindow(gWindow);

        // the desktop's refresh rate, as the closest mode to rate 0 may be a lower one, which flickered half the screen
        const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(display);

        if (SDL_GetClosestFullscreenDisplayMode(display, vm.width, vm.height, desktop ? desktop->refresh_rate : 0.0f, false, &mode))
        {
            // the desktop's own mode goes fullscreen without a mode set, which blanked the screen for half
            // a second to set the mode it already had
            if (desktop && mode.w == desktop->w && mode.h == desktop->h && mode.refresh_rate == desktop->refresh_rate)
                SDL_SetWindowFullscreenMode(gWindow, NULL);
            else
                SDL_SetWindowFullscreenMode(gWindow, &mode);
        }
#else
        // the desktop's mode, as x11 and wayland fake a mode change with a window of the desktop's size
        SDL_SetWindowFullscreenMode(gWindow, NULL);
#endif
        SDL_SetWindowFullscreen(gWindow, true);
    }
    else
    {
        SDL_SetWindowFullscreen(gWindow, false);
        SDL_SetWindowFullscreenMode(gWindow, NULL);
    }
    SDL_SyncWindow(gWindow);
    ResizeCameraToClient();
}

extern "C" void CSettings__SetCurrentVideoMode(int32 Mode)
{
    if (Mode < 0 || Mode >= rw::Engine::getNumVideoModes())
        return;

    rw::VideoMode vm;
    rw::Engine::getVideoModeInfo(&vm, Mode);
    ApplyVideoMode(Mode);
    GcurSelVM = Mode;
    PSGLOBAL(fullScreen) = (vm.flags & rw::VIDEOMODEEXCLUSIVE) != 0;
    CPostEffects::SetupBackBufferVertex();
    RsGlobal.screenWidth = Scene.camera->frameBuffer->width;
    RsGlobal.screenHeight = Scene.camera->frameBuffer->height;
}

uint8 isCurrentModeFullscreen()
{
    rw::VideoMode vm;

    rw::Engine::getVideoModeInfo(&vm, GcurSelVM);

    return (vm.flags & rw::VIDEOMODEEXCLUSIVE) != 0;
}

// sa-mp: windowed mode, toggled with alt+enter

// the fullscreen mode alt+enter goes back to
static int32 s_fullscreenMode = -1;
// -w: starts windowed, with no device dialog
rw::bool32 gbStartWindowed;
// the windowed mode's client rect in screen coordinates, kept between toggles (w 0 until there is one)
static SDL_Rect s_windowedRect;
// inside ToggleWindowedMode, which sizes everything itself
rw::bool32 gToggling;
// the sounds WM_ACTIVATE paused
rw::bool32 gSoundsPaused;

// the driver's windowed mode (rw's mode 0 on d3d9), or -1
static int32 FindWindowedMode()
{
    rw::VideoMode vm;

    for (int32 i = 0; i < rw::Engine::getNumVideoModes(); i++)
    {
        rw::Engine::getVideoModeInfo(&vm, i);
        if (!(vm.flags & rw::VIDEOMODEEXCLUSIVE))
            return i;
    }
    return -1;
}

// preferred if it's a usable fullscreen mode, else 800x600x32, else the first fullscreen one, or -1
static int32 FindFullscreenMode(int32 preferred)
{
    rw::VideoMode vm;
    int32 first = -1;

    if (preferred > 0 && preferred < rw::Engine::getNumVideoModes())
    {
        rw::Engine::getVideoModeInfo(&vm, preferred);
        if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
            return preferred;
    }

    for (int32 i = 0; i < rw::Engine::getNumVideoModes(); i++)
    {
        rw::Engine::getVideoModeInfo(&vm, i);
        if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
        {
            if (first < 0)
                first = i;
            if (vm.width == 800 && vm.height == 600 && vm.depth == 32)
                return i;
        }
    }
    return first;
}

rw::bool32 IsWindowedMode()
{
    return !PSGLOBAL(fullScreen);
}

float GetDisplayRefreshRate()
{
    if (!gWindow)
        return 0.0f;
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(gWindow));
    return mode ? mode->refresh_rate : 0.0f;
}

// sa-mp: windowed keeps the game running in the background, fullscreen stops
bool RunsInBackground()
{
    return IsWindowedMode() && gGameState == GS_PLAYING_GAME;
}

// the stream thread services the radio while the game runs: in the background the mixer is muted
bool IsAudioForeground()
{
    return ForegroundApp || RunsInBackground();
}

// everything sized by the backbuffer after the camera raster changed size
void ScreenSizeChanged(rw::bool32 fonts)
{
    if (!Scene.camera)
        return;
    // the second takes the raster the first may have recreated
    CPostEffects::SetupBackBufferVertex();
    CPostEffects::DoScreenModeDependentInitializations();
    if (fonts)
        GuiRecreateFonts();
}

void SaveWindowedRect()
{
    SDL_Rect rect;

    if (!IsWindowedMode() || !gWindow)
        return;

    // sdl has no restored rect of a maximized window (GetWindowPlacement's), so a maximized or minimized
    // window keeps the last normal one
    if (SDL_GetWindowFlags(gWindow) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED))
        return;
    if (!SDL_GetWindowPosition(gWindow, &rect.x, &rect.y) || !SDL_GetWindowSize(gWindow, &rect.w, &rect.h))
        return;
    if (rect.w < 100 || rect.h < 100)
        return;

    // session only, never written to the registry
    s_windowedRect = rect;
}

// whether a rect is on one of the displays
static bool IsRectOnDisplay(const SDL_Rect* rect)
{
    int count = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&count);
    bool result = false;

    for (int i = 0; displays && i < count && !result; i++)
    {
        SDL_Rect bounds;
        if (SDL_GetDisplayBounds(displays[i], &bounds) && SDL_HasRectIntersection(rect, &bounds))
            result = true;
    }
    SDL_free(displays);
    return result;
}

// the windowed client rect to use: the saved one if it's still on a display, else centred at half the fullscreen size
static SDL_Rect GetWindowedRect(int32 clientWidth, int32 clientHeight)
{
    SDL_Rect rect;
    SDL_Rect work;
    int top = 0, left = 0, bottom = 0, right = 0;

    if (s_windowedRect.w > 0 && IsRectOnDisplay(&s_windowedRect))
        return s_windowedRect;

    // the first window is half the fullscreen size, not all of it
    clientWidth /= 2;
    clientHeight /= 2;

    SDL_DisplayID display = SDL_GetDisplayForWindow(gWindow);
    if (!display)
        display = SDL_GetPrimaryDisplay();
    if (!SDL_GetDisplayUsableBounds(display, &work))
    {
        work.x = 0;
        work.y = 0;
        work.w = clientWidth;
        work.h = clientHeight;
    }

    // the frame of a bordered window, which has to fit in the work area too; a borderless window doesn't know its
    // frame yet, windows' default one stands in for it
    if (!SDL_GetWindowBordersSize(gWindow, &top, &left, &bottom, &right) || top == 0)
    {
        top = 31;
        left = right = bottom = 8;
    }

    int width = clientWidth + left + right;
    int height = clientHeight + top + bottom;
    if (width > work.w)
        width = work.w;
    if (height > work.h)
        height = work.h;

    rect.x = work.x + (work.w - width) / 2 + left;
    rect.y = work.y + (work.h - height) / 2 + top;
    rect.w = width - left - right;
    rect.h = height - top - bottom;
    return rect;
}

// sampfuncs' options: windowed without the frame (WS_POPUP), or on top
static void UpdateWindowedStyle()
{
    bool bBordered = !CConsole::GetOption(CONSOLE_WINDOW_NO_BORDER);
    SDL_SetWindowBordered(gWindow, bBordered);
    SDL_SetWindowResizable(gWindow, bBordered);
    SDL_SetWindowAlwaysOnTop(gWindow, CConsole::GetOption(CONSOLE_WINDOW_TOPMOST));
}

void ApplyWindowOptions()
{
    if (!bRWInitialised || !Scene.camera || !gWindow)
        return;
    if (CConsole::GetOption(CONSOLE_WINDOW_MODE) != (IsWindowedMode() != FALSE))
        ToggleWindowedMode();
    else if (IsWindowedMode())
        UpdateWindowedStyle();
}

// alt+enter: fullscreen <-> windowed, through the same device reset the menu's resolution change uses
void ToggleWindowedMode()
{
    rw::VideoMode vm;

    if (!bRWInitialised || !Scene.camera || !gWindow)
        return;

    gToggling = TRUE;

    if (!IsWindowedMode())
    {
        int32 windowedMode = FindWindowedMode();
        if (windowedMode < 0)
        {
            gToggling = FALSE;
            return;
        }

        s_fullscreenMode = GcurSelVM;
        rw::Engine::getVideoModeInfo(&vm, s_fullscreenMode);
        SDL_Rect rect = GetWindowedRect(vm.width, vm.height);

        CSettings__SetCurrentVideoMode(windowedMode);
        if (!IsWindowedMode())
        {
            gToggling = FALSE;
            return;
        }

#if defined(_WIN32)
        // d3d9's exclusive mode left the window topmost, which sdl doesn't know about
        SetWindowPos((HWND)PSGLOBAL(m_field0), HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
        // rw may have styled the window itself: ours wins
        UpdateWindowedStyle();
        SDL_SetWindowPosition(gWindow, rect.x, rect.y);
        SDL_SetWindowSize(gWindow, rect.w, rect.h);
        SDL_ShowWindow(gWindow);
        SDL_RestoreWindow(gWindow);
        SDL_SyncWindow(gWindow);
    }
    else
    {
        SaveWindowedRect();

        int32 fullscreenMode = FindFullscreenMode(s_fullscreenMode >= 0 ? s_fullscreenMode : FrontEndMenuManager.m_PrefsResolution);
        if (fullscreenMode < 0)
        {
            gToggling = FALSE;
            return;
        }

        ReleaseMouse();
        SDL_RestoreWindow(gWindow);
        SDL_SetWindowBordered(gWindow, false);
        SDL_SetWindowResizable(gWindow, false);
        rw::Engine::getVideoModeInfo(&vm, fullscreenMode);
        SDL_SetWindowPosition(gWindow, 0, 0);
        SDL_SetWindowSize(gWindow, vm.width, vm.height);
        SDL_ShowWindow(gWindow);
        SDL_SyncWindow(gWindow);

        CSettings__SetCurrentVideoMode(fullscreenMode);
    }

#if defined(_WIN32)
    if (IsWindowedMode())
#endif
        ResizeCameraToClient();
#if defined(_WIN32)
    else
    {
        rw::Rect rect;

        rw::Engine::getVideoModeInfo(&vm, GcurSelVM);
        rect.x = 0;
        rect.y = 0;
        rect.w = vm.width;
        rect.h = vm.height;
        RsEventHandler(rsCAMERASIZE, &rect);
    }
#endif

    // sa-mp: exclusive mouse only in fullscreen, the pad makes it again with the new mode
    DIReleaseMouse();

    gToggling = FALSE;
    ScreenSizeChanged(TRUE);
    FrontEndMenuManager.CentreMousePointer();
    CPad::GetPad(0)->Clear(false, true);
}

bool ShouldSkipDeviceSelection()
{
    char path[512];
    snprintf(path, sizeof(path), "%s" PATH_SEPARATOR_STRING DEVICE_REMEMBERED_FILE, InitUserDirectories());

    bool bSkip = false;
    FILE* file = fopen(path, "r");
    if (file)
    {
        unsigned int value = 0;
        bSkip = fscanf(file, "%u", &value) == 1 && value != 0;
        fclose(file);
    }
    return bSkip;
}

void RememberDeviceSelection(bool bDoNotShowAgain)
{
    char path[512];
    snprintf(path, sizeof(path), "%s" PATH_SEPARATOR_STRING DEVICE_REMEMBERED_FILE, InitUserDirectories());

    FILE* file = fopen(path, "w");
    if (file)
    {
        fprintf(file, "%u", bDoNotShowAgain ? 1 : 0);
        fclose(file);
    }
}

// the device dialog, false if it was cancelled
static rw::bool32 ShowDeviceDialog(void* instance, void* window)
{
#if defined(_WIN32)
    // silentpatch: dpi unaware, so windows scales the dialog up
    DPI_AWARENESS_CONTEXT oldDpiContext = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
    rw::bool32 result = DialogBoxParamA((HINSTANCE)instance, MAKEINTRESOURCE(104), (HWND)window, DialogFunc, 0) != 0;
    SetThreadDpiAwarenessContext(oldDpiContext);
    return result;
#else
    // no dialog off windows, the current display in the saved mode
    GcurSelVM = FindFullscreenMode(FrontEndMenuManager.m_PrefsResolutionDisp);
    return GcurSelVM >= 0;
#endif
}

bool IsForeground()
{
    return ForegroundApp;
}

bool isForegroundWindow()
{
    return bWindowActive;
}

// picks the adapter (with the dialog when there's more than one) and the video mode, falling back to the
// first 800x600x32 exclusive mode when the saved one doesn't exist
rw::bool32 psSelectDevice()
{
    rw::VideoMode vm;
    int32 subSysNum;
    void* hWnd;
    void* hInstance;

    if (!multiMonitor)
    {
        hWnd = PSGLOBAL(m_field0);
        hInstance = PSGLOBAL(m_field4);

        monitorCount = rw::Engine::getNumSubSystems();
        if (!monitorCount)
            return FALSE;

        if (monitorCount > 16)
            monitorCount = 16;

        for (subSysNum = 0; subSysNum < monitorCount; subSysNum++)
            rw::Engine::getSubSystemInfo(&subsystemInfo[subSysNum], subSysNum);

        uiAdapter = rw::Engine::getCurrentSubSystem();

        // silentpatch: the dialog starts on the saved adapter; one that's gone brings the dialog back
        int32 savedAdapter = FrontEndMenuManager.m_PrefsSubSystem;
        if (savedAdapter > 0)
        {
            if (savedAdapter >= monitorCount || !rw::Engine::setSubSystem(savedAdapter))
            {
                RememberDeviceSelection(false);
                savedAdapter = 0;
            }
            uiAdapter = savedAdapter;
        }
    }

    // the windowed starts have no use for the device dialog, they take the default adapter
    if (monitorCount > 1 && !gbStartWindowed && !DebuggerAttached())
    {
        bMultipleMonitors = TRUE;

        if (!multiMonitor)
        {
            // optimisation: a remembered choice picks what the dialog's ok would without building it, the modal
            // loop of a dialog closed in its WM_INITDIALOG alone took seconds behind the game's window
            if (ShouldSkipDeviceSelection())
            {
                char** modes = GetVideoModeStringArray_();
                int32 numModes = rw::Engine::getNumVideoModes();
                if (GcurSelVM == -1 && FrontEndMenuManager.m_PrefsResolutionDisp < numModes && modes[FrontEndMenuManager.m_PrefsResolutionDisp])
                    GcurSelVM = FrontEndMenuManager.m_PrefsResolutionDisp;
                else
                {
                    // the dialog's first entry
                    GcurSelVM = -1;
                    for (int32 i = 0; i < numModes && GcurSelVM < 0; i++)
                    {
                        rw::Engine::getVideoModeInfo(&vm, i);
                        if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
                            GcurSelVM = i;
                    }
                }
            }
            else if (!ShowDeviceDialog(hInstance, hWnd))
                return FALSE;
        }

        if (!rw::Engine::setSubSystem(uiAdapter))
            return FALSE;

        // pc leaves the dialog's mode unsaved, so the next start offers the default again; saved by
        // WinMain once the controls are read back, as saving here would write the default controls
        if (!multiMonitor && GcurSelVM >= 0 && (FrontEndMenuManager.m_PrefsResolution != GcurSelVM || FrontEndMenuManager.m_PrefsResolutionDisp != GcurSelVM))
        {
            FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
            gbSaveDialogMode = TRUE;
        }

        rw::Engine::getVideoModeInfo(&vm, GcurSelVM);
    }
    else
    {
        bMultipleMonitors = FALSE;

        if (!rw::Engine::setSubSystem(uiAdapter))
            return FALSE;

        if (!multiMonitor)
        {
            char** modes = GetVideoModeStringArray_();
            int32 numModes = rw::Engine::getNumVideoModes();
            int32 savedMode = FrontEndMenuManager.m_PrefsResolutionDisp;
            rw::VideoMode savedVideoMode;
            bool savedModeValid = savedMode > 0 && savedMode < numModes && modes[savedMode];
            if (savedModeValid)
            {
                rw::Engine::getVideoModeInfo(&savedVideoMode, savedMode);
                savedModeValid = (savedVideoMode.flags & rw::VIDEOMODEEXCLUSIVE) != 0;
            }

            if (savedModeValid)
            {
                FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp;
                GcurSelVM = savedMode;
            }
            else
            {
                int32 firstFullscreenMode = -1;
                int32 preferredMode = -1;
                for (int32 i = 0; i < numModes; i++)
                {
                    rw::Engine::getVideoModeInfo(&vm, i);
                    if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width >= 640 && vm.height >= 480)
                    {
                        if (firstFullscreenMode < 0)
                            firstFullscreenMode = i;
                        if (vm.width == 800 && vm.height == 600 && vm.depth == 32)
                        {
                            preferredMode = i;
                            break;
                        }
                    }
                }

                GcurSelVM = preferredMode >= 0 ? preferredMode : firstFullscreenMode;
                if (GcurSelVM < 0)
                    GcurSelVM = rw::Engine::getCurrentVideoMode();
                if (GcurSelVM < 0 || GcurSelVM >= numModes)
                    return FALSE;

                FrontEndMenuManager.m_PrefsResolution = GcurSelVM;
                FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
                FrontEndMenuManager.SaveSettings();
            }
        }

        rw::Engine::getVideoModeInfo(&vm, GcurSelVM);
    }

    FrontEndMenuManager.CurrentOption = 0;

    // sa-mp: a start is always fullscreen (alt+enter goes windowed): never rw's windowed mode, whatever the dialog,
    // a restart or gta_sa.set left in GcurSelVM
    if (GcurSelVM < 0 || GcurSelVM >= rw::Engine::getNumVideoModes() || !(vm.flags & rw::VIDEOMODEEXCLUSIVE))
    {
        GcurSelVM = FindFullscreenMode(FrontEndMenuManager.m_PrefsResolutionDisp);
        if (GcurSelVM < 0)
            return FALSE;
        rw::Engine::getVideoModeInfo(&vm, GcurSelVM);
    }

    if (!rw::Engine::setVideoMode(GcurSelVM))
        return FALSE;

    if (vm.flags & rw::VIDEOMODEEXCLUSIVE)
    {
        RsGlobal.screenWidth = vm.width;
        RsGlobal.screenHeight = vm.height;
        PSGLOBAL(fullScreen) = TRUE;
        // optimisation: the hidden window takes the size it will be shown at (fullscreen, or the windowed start's
        // toggle) now, so the engine's start makes its swapchain at that size rather than again on the first frame
        if (!gbStartWindowed && !DebuggerAttached())
            SDL_SetWindowSize(gWindow, vm.width, vm.height);
        else
        {
            SDL_Rect rect = GetWindowedRect(vm.width, vm.height);
            SDL_SetWindowSize(gWindow, rect.w, rect.h);
        }
    }

    rw::Engine::setMultiSamplingLevels(FrontEndMenuManager.m_PrefsAntiAliasing);

    return TRUE;
}

CGamma::CGamma() {}

CGamma::~CGamma() {}

// the ramp is librw's curve over the finished frame, which also takes in a window, where the original's
// ramp only did in fullscreen. the desktop's ramp is never touched. the gl device has no such pass, so there m_field0
// stays 0, the original's own state for a device that can't take a ramp
void CGamma::init()
{
#ifdef RW_VULKAN
    m_field0 = 1;
#else
    m_field0 = 0;
#endif
    m_field4 = 0.5f;
    m_field8 = -1000.0f;
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (!m_field0)
        return;
    if (fGamma != m_field8)
        m_field8 = fGamma;
    else if (!bApply)
        return;

    // each channel's ramp entry i is ((i + 1) / 256) ^ (1 - gamma + 0.2)
#ifdef RW_VULKAN
    rw::vk::setGamma(1.0f - fGamma + 0.2f);
#endif
}
