#include "../Core/Charset.h"
#include "../Core/Console.h"
#include "../Core/Exceptions.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/DXUT/DXUTGui.h"
#include "../GUI/Gui.h"
#include "../GUI/WinTypes.h"
#include "../Peds/Input/ControllerConfig.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../World/Scene/PostEffects.h"
#include "App.h"
#include "Internal.h"
#include "Skeleton.h"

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

SDL_Window* gWindow;

// sdl makes the window (hidden until librw has its device, as the original's had no WS_VISIBLE), and librw
// gets it through EngineOpenParams
void* InitInstance(void* instance)
{
    SDL_WindowFlags api = SDL_WINDOW_VULKAN;

    gWindow = SDL_CreateWindow("GTA:SA:MP", RsGlobal.screenWidth, RsGlobal.screenHeight, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | api);
    if (!gWindow)
        return NULL;
    ExceptionsSetWindow(gWindow);

    SDL_SetWindowMinimumSize(gWindow, 320, 240);

#if defined(PLATFORM_WINDOWS)
    HWND hWnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(gWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    return hWnd;
#else
    return gWindow;
#endif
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

// RwD3D9ChangeVideoMode's part: librw's device leaves an external window's size and fullscreen to the app, so the
// window takes the mode here and the camera follows it
void ApplyVideoMode(int32 Mode)
{
    rw::VideoMode vm;

    rw::Engine::getVideoModeInfo(&vm, Mode);
    rw::Engine::setVideoMode(Mode);

    if (vm.flags & rw::VIDEOMODEEXCLUSIVE)
    {
#if defined(PLATFORM_WINDOWS)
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
    RsSetScreenSize(Scene.camera->frameBuffer->width, Scene.camera->frameBuffer->height);
}

uint8 isCurrentModeFullscreen()
{
    rw::VideoMode vm;

    rw::Engine::getVideoModeInfo(&vm, GcurSelVM);

    return (vm.flags & rw::VIDEOMODEEXCLUSIVE) != 0;
}

static int32 s_fullscreenMode = -1;
// -w: starts windowed, with no device dialog
rw::bool32 gbStartWindowed;
static SDL_Rect s_windowedRect;
rw::bool32 gToggling;
rw::bool32 gSoundsPaused;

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

bool RunsInBackground()
{
    return IsWindowedMode() && gGameState == GS_PLAYING_GAME;
}

bool IsAudioForeground()
{
    return ForegroundApp || RunsInBackground();
}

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

    s_windowedRect = rect;
}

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

static bool s_bOptionsChanged;

static void OnOptionChanged(CConVarBase&)
{
    s_bOptionsChanged = true;
}

static CConVar s_windowMode("vid_windowed", false, "Window mode", CVAR_SAVE | CVAR_OPTION, OnOptionChanged);
static CConVar s_windowTopmost("vid_topmost", false, "Window topmost", CVAR_SAVE | CVAR_OPTION, OnOptionChanged);
static CConVar s_windowNoBorder("vid_borderless", false, "Window mode without titlebar", CVAR_SAVE | CVAR_OPTION, OnOptionChanged);

class CVideoModeVar : public CConVarBase
{
public:
    CVideoModeVar(const char* pName, const char* pDescription) : CConVarBase(pName, pDescription, CVAR_SAVE, OnOptionChanged) {}

    int32 FindMode() const
    {
        return m_width ? FindModeOfSize(m_width, m_height) : -1;
    }
    bool IsAuto() const
    {
        return !m_width;
    }
    void SetMode(int32 mode)
    {
        rw::VideoMode vm;
        rw::Engine::getVideoModeInfo(&vm, mode);
        m_width = vm.width;
        m_height = vm.height;
    }

    std::string GetText() const override
    {
        return IsAuto() ? GetDefaultText() : std::to_string(m_width) + "x" + std::to_string(m_height);
    }
    std::string GetDefaultText() const override
    {
        return "auto";
    }
    std::string GetLimitsText() const override
    {
        std::string text = GetDefaultText();
        char** modes = bRWInitialised ? GetVideoModeStringArray_() : NULL;
        for (int32 i = 0; modes && i < rw::Engine::getNumVideoModes(); i++)
        {
            if (modes[i])
                text += std::string(", ") + modes[i];
        }
        return text;
    }
    bool SetText(const char* pText) override
    {
        int32 width, height;
        if (!Read(pText, width, height) || (width && FindModeOfSize(width, height) < 0))
            return false;
        if (width != m_width || height != m_height)
        {
            m_width = width;
            m_height = height;
            m_bChanged = true;
            Changed();
        }
        return true;
    }
    void LoadText(const char* pText) override
    {
        int32 width, height;
        if (Read(pText, width, height))
        {
            m_width = width;
            m_height = height;
        }
    }
    void Reset() override
    {
        SetText("auto");
    }
    void Toggle() override {}
    bool IsSwitch() const override
    {
        return false;
    }

    bool TakeChanged()
    {
        bool bChanged = m_bChanged;
        m_bChanged = false;
        return bChanged;
    }

private:
    static bool Read(const char* pText, int32& width, int32& height)
    {
        width = height = 0;
        char end;
        return strcmp(pText, "auto") == 0 || (sscanf(pText, "%dx%d%c", &width, &height, &end) == 2 && width >= 640 && height >= 480);
    }

    static int32 FindModeOfSize(int32 width, int32 height)
    {
        rw::VideoMode vm;
        for (int32 i = 0; i < rw::Engine::getNumVideoModes(); i++)
        {
            rw::Engine::getVideoModeInfo(&vm, i);
            if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width == width && vm.height == height)
                return i;
        }
        return -1;
    }

    // 0 is auto
    int32 m_width = 0;
    int32 m_height = 0;
    bool m_bChanged = false;
};

static CVideoModeVar s_videoMode("vid_mode", "The fullscreen resolution, auto is the desktop's");
static bool s_bResetVideoMode;

// vid_mode's, the desktop's for auto or for one this display doesn't have
static int32 GetWantedVideoMode()
{
    int32 mode = s_videoMode.FindMode();
    if (mode >= 0)
        return mode;
    if (!s_videoMode.IsAuto())
        CLog::Print("! vid_mode: the display has no %s, the desktop's is used", s_videoMode.GetText().c_str());

    rw::VideoMode desktop, vm;
    int32 desktopMode = FindWindowedMode();
    if (desktopMode >= 0)
    {
        rw::Engine::getVideoModeInfo(&desktop, desktopMode);
        for (int32 i = 0; i < rw::Engine::getNumVideoModes(); i++)
        {
            rw::Engine::getVideoModeInfo(&vm, i);
            if ((vm.flags & rw::VIDEOMODEEXCLUSIVE) && vm.width == desktop.width && vm.height == desktop.height)
                return FindFullscreenMode(i);
        }
    }
    return FindFullscreenMode(-1);
}

void SetWantedVideoMode(int32 mode)
{
    s_videoMode.SetMode(mode);
}

void RequestVideoModeReset()
{
    s_bResetVideoMode = true;
    s_bOptionsChanged = true;
}

bool IsWindowModeOption()
{
    return s_windowMode.Get();
}

static void UpdateWindowedStyle()
{
    bool bBordered = !s_windowNoBorder.Get();
    SDL_SetWindowBordered(gWindow, bBordered);
    SDL_SetWindowResizable(gWindow, bBordered);
    SDL_SetWindowAlwaysOnTop(gWindow, s_windowTopmost.Get());
}

void ApplyWindowOptions()
{
    if (!s_bOptionsChanged)
        return;
    s_bOptionsChanged = false;
    if (!bRWInitialised || !Scene.camera || !gWindow)
        return;

    int32 mode = GcurSelVM;
    if (s_videoMode.TakeChanged())
    {
        int32 wanted = GetWantedVideoMode();
        if (wanted >= 0)
        {
            FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = wanted;
            if (IsWindowedMode())
                s_fullscreenMode = wanted;
            else
                mode = wanted;
        }
    }
    if (mode != GcurSelVM || s_bResetVideoMode)
    {
        s_bResetVideoMode = false;
        rw::Engine::setMultiSamplingLevels(FrontEndMenuManager.GetMultiSamplingLevels());
        CSettings__SetCurrentVideoMode(mode);
        CPostEffects::DoScreenModeDependentInitializations();
        FrontEndMenuManager.CentreMousePointer();
    }

    if (s_windowMode.Get() != (IsWindowedMode() != FALSE))
        ToggleWindowedMode();
    else if (IsWindowedMode())
        UpdateWindowedStyle();
}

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

#if defined(PLATFORM_WINDOWS)
        // d3d9's exclusive mode left the window topmost, which sdl doesn't know about
        SetWindowPos((HWND)PSGLOBAL(window), HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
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

#if defined(PLATFORM_WINDOWS)
    if (IsWindowedMode())
#endif
        ResizeCameraToClient();
#if defined(PLATFORM_WINDOWS)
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

    DIReleaseMouse();

    gToggling = FALSE;
    ScreenSizeChanged(TRUE);
    FrontEndMenuManager.CentreMousePointer();
    CPad::GetPad(0)->Clear(false, true);
}

bool ShouldSkipDeviceSelection()
{
    char path[512];
    snprintf(path, sizeof(path), "%s" PATH_SEPARATOR_STRING DEVICE_REMEMBERED_FILE, CFileMgr::GetUserDirectory());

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
    snprintf(path, sizeof(path), "%s" PATH_SEPARATOR_STRING DEVICE_REMEMBERED_FILE, CFileMgr::GetUserDirectory());

    FILE* file = fopen(path, "w");
    if (file)
    {
        fprintf(file, "%u", bDoNotShowAgain ? 1 : 0);
        fclose(file);
    }
}

static rw::bool32 ShowDeviceDialog(void* instance, void* window)
{
#if defined(PLATFORM_WINDOWS)
    // silentpatch: dpi unaware, so windows scales the dialog up
    DPI_AWARENESS_CONTEXT oldDpiContext = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
    rw::bool32 result = DialogBoxParamA((HINSTANCE)instance, MAKEINTRESOURCE(1104), (HWND)window, DialogFunc, 0) != 0;
    SetThreadDpiAwarenessContext(oldDpiContext);
    return result;
#else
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

rw::bool32 RsSelectDevice()
{
    rw::VideoMode vm;
    int32 subSysNum;
    void* hWnd = NULL;
    void* hInstance = NULL;

    if (!multiMonitor)
    {
        hWnd = PSGLOBAL(window);
        hInstance = PSGLOBAL(instance);

        monitorCount = rw::Engine::getNumSubSystems();
        if (!monitorCount)
            return FALSE;

        if (monitorCount > 16)
            monitorCount = 16;

        for (subSysNum = 0; subSysNum < monitorCount; subSysNum++)
            rw::Engine::getSubSystemInfo(&subsystemInfo[subSysNum], subSysNum);

        uiAdapter = rw::Engine::getCurrentSubSystem();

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

        // gta_sa.set has the mode's number, it goes with ImportSettings
        // int32 savedMode = FrontEndMenuManager.m_PrefsResolutionDisp;
        // if (s_videoMode.IsAuto() && savedMode > 0 && FindFullscreenMode(savedMode) == savedMode)
        //     s_videoMode.SetMode(savedMode);
        FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = GetWantedVideoMode();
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
                GcurSelVM = FrontEndMenuManager.m_PrefsResolutionDisp;
            else if (!ShowDeviceDialog(hInstance, hWnd))
                return FALSE;
        }

        if (!rw::Engine::setSubSystem(uiAdapter))
            return FALSE;

        // pc leaves the dialog's mode unsaved, so the next start offers the default again
        if (!multiMonitor && GcurSelVM >= 0 && (FrontEndMenuManager.m_PrefsResolution != GcurSelVM || FrontEndMenuManager.m_PrefsResolutionDisp != GcurSelVM))
        {
            FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
            s_videoMode.SetMode(GcurSelVM);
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
            GcurSelVM = FrontEndMenuManager.m_PrefsResolutionDisp;
            if (GcurSelVM < 0)
                GcurSelVM = rw::Engine::getCurrentVideoMode();
            if (GcurSelVM < 0 || GcurSelVM >= rw::Engine::getNumVideoModes())
                return FALSE;
        }

        rw::Engine::getVideoModeInfo(&vm, GcurSelVM);
    }

    FrontEndMenuManager.CurrentOption = 0;

    // sa-mp: a start is always fullscreen (alt+enter goes windowed): never rw's windowed mode, whatever the dialog,
    // a restart or vid_mode left in GcurSelVM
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
        RsSetScreenSize(vm.width, vm.height);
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

    rw::Engine::setMultiSamplingLevels(FrontEndMenuManager.GetMultiSamplingLevels());

    FrontEndMenuManager.m_PrefsSubSystem = uiAdapter;
    CConsole::SaveConfig();

    return TRUE;
}
