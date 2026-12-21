// the game's start, its main loop and what renderware's skeleton asks of the platform (ps*)
// windows' types and messages, which the gui takes (windows.h itself on windows)
#include "../platform/wintypes.h"
#ifdef RW_METAL
#include <src/metal/overlay.h>
#endif

#include <SDL3/SDL.h>
// WinMain is the game's own, sdl only registers the window class
#define SDL_MAIN_HANDLED
#include "../Archive/ArchiveFiles.h"
#include "../Audio/AEAudioHardware.h"
#include "../Audio/AEAudioMixer.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/ExtraSettings.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/Main.h"
#include "../Core/Pad.h"
#include "../Core/controllerconfig.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/loadingscreen.h"
#include "../GUI/DXUT/dxutgui.h"
#include "../GUI/ImGuiMenu.h"
#include "../GUI/console.h"
#include "../GUI/screenshot.h"
#include "../ModLoader/ModLoader.h"
#include "../Scripts/MoonLoader/MoonLoader.h"
#include "../Network/netgame.h"
#include "../Peds/Ped.h"
#include "../Renderer/PostEffects.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/setup.h"
#include "../Text/text.h"
#include "../platform/platform.h"
#include "../skeleton/platform.h"
#include "../skeleton/skeleton.h"
#include "app.h"
#include "internal.h"
#include "startuplog.h"

#include <SDL3/SDL_main.h>

#include <string.h>
#include <string>

extern bool anisotropySupported;

rw::MemoryFunctions memFuncs = {CMemoryMgr::Malloc, CMemoryMgr::Realloc, CMemoryMgr::Free, NULL, NULL};

rw::bool32 gbSaveDialogMode; // the device dialog chose a new mode
static const char* AppClassName = "Grand theft auto San Andreas";

rw::bool32 ForegroundApp = TRUE;

psGlobalType PsGlobal;

uint32 gGameState;

// 16384 bytes, the size of MemoryMgr's scratch heap over it
int32 PC_Scratch[4096];

rw::bool32 bRWInitialised;

rw::bool32 bWindowActive;

char* InitUserDirectories()
{
    static char gUserTracksDir[256];
    static char gGalleryDir[256];
    static char gUserFilesDir[256];
    // built once, other threads read it while the main thread keeps calling this
    if (gUserFilesDir[0])
        return gUserFilesDir;

    // the documents folder from sdl, the original read the shell folders' registry key; off windows the
    // user's data folder (~/.local/share)
    if (GetUserDataDirectory(gUserFilesDir, sizeof(gUserFilesDir) - 32))
    {
        StrCat(gUserFilesDir, PATH_SEPARATOR_STRING "GTA San Andreas User Files");

        if (!PathExists(gUserFilesDir))
            MakeDirectory(gUserFilesDir);

        StrCopy(gGalleryDir, gUserFilesDir);
        StrCat(gGalleryDir, PATH_SEPARATOR_STRING "Gallery");

        if (!PathExists(gGalleryDir))
            MakeDirectory(gGalleryDir);

        StrCopy(gUserTracksDir, gUserFilesDir);
        StrCat(gUserTracksDir, PATH_SEPARATOR_STRING "User Tracks");

        if (!PathExists(gUserTracksDir))
            MakeDirectory(gUserTracksDir);

        return gUserFilesDir;
    }

    StrCopy(gUserFilesDir, "data");

    return gUserFilesDir;
}

void psErrorMessage(const char* message)
{
    ShowMessageBox(RsGlobal.appName, message, MESSAGEBOX_ERROR);
}

void psWarningMessage(const char* message)
{
    ShowMessageBox(RsGlobal.appName, message, MESSAGEBOX_WARNING);
}

rw::bool32 psCameraBeginUpdate(rw::Camera* pCamera)
{
    // librw's begin update can't fail, so the original's deactivation on a lost device never happens
    Scene.camera->beginUpdate();

    return TRUE;
}

void psCameraShowRaster(rw::Camera* camera)
{
    // sa-mp takes the f8 screenshot at the start of Present
    ClientProcessScreenshot();
    // the imgui menu's frame, the show draws it over this one
    CImGuiMenu::Frame();
    // no vsync, the frame limiter caps by time
    camera->showRaster(0);
}

uint32 psTimer()
{
    // sdl's millisecond clock in place of timeGetTime (sdl holds the 1ms timer period itself)
    return (uint32)SDL_GetTicks();
}

// the frame being drawn, read back through librw's camera raster (gl's back buffer, bottom up rgb), in
// place of d3d9's front buffer; windowed, the original grabs the window's frame too
rw::Image* psGrabScreen(rw::Camera* camera)
{
    rw::Raster* raster = camera ? camera->frameBuffer : NULL;
    if (raster == NULL)
        return NULL;

    uint8* pixels = raster->lock(0, rw::Raster::LOCKREAD);
    if (pixels == NULL)
        return NULL;

    const int32 width = raster->width;
    const int32 height = raster->height;
    const int32 stride = raster->stride;
    rw::Image* image = rw::Image::create(width, height, 32);

    if (image)
    {
        image->allocate();

        for (int32 y = 0; y < height; y++)
        {
            const uint8* src = pixels + (height - 1 - y) * stride;
            uint8* dst = image->pixels + y * image->stride;

            for (int32 x = 0; x < width; x++)
            {
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = 255;
                dst += 4;
                src += 3;
            }
        }
    }

    raster->unlock(0);
    return image;
}

char* psPathnameCreate(const char* srcBuffer)
{
    char* dstBuffer;
    char* charToConvert;

    dstBuffer = (char*)CMemoryMgr::Malloc(strlen(srcBuffer) + 1, 0);

    if (dstBuffer)
    {
        strcpy(dstBuffer, srcBuffer);

        while (PATH_SEPARATOR != '/' && (charToConvert = strchr(dstBuffer, '/')))
        {
            *charToConvert = PATH_SEPARATOR;
        }
    }

    return dstBuffer;
}

void psPathnameDestroy(char* buffer)
{
    if (buffer)
    {
        rwFree(buffer);
    }
}

char psPathGetSeparator()
{
    return PATH_SEPARATOR;
}

rw::MemoryFunctions* psGetMemoryFunctions()
{
    return &memFuncs;
}

rw::bool32 psInstallFileSystem()
{
    return TRUE;
}

rw::bool32 psNativeTextureSupport()
{
    // librw's gl3 device decompresses dxt itself where the driver lacks it
    return TRUE;
}

void psTerminate() {}

void InitialiseLanguage()
{
    uint16_t systemId, userId, layoutId;
    // GetSystemDefaultLCID's, GetUserDefaultLCID's and GetKeyboardLayout's
    GetLanguageIds(&systemId, &userId, &layoutId);
    int systemLanguage = PRIMARYLANGID(systemId);
    int userLanguage = PRIMARYLANGID(userId);
    int layoutLanguage = PRIMARYLANGID(layoutId);
    int userSubLanguage = SUBLANGID(userId);
    int language;

    if (userLanguage == LANG_GERMAN)
    {
        language = userLanguage;
    }
    else if (userLanguage == LANG_FRENCH)
    {
        language = userLanguage;
    }
    else if (userLanguage == LANG_SPANISH)
    {
        language = userLanguage;
    }
    else if (userLanguage == LANG_ITALIAN)
    {
        language = userLanguage;
    }
    else
    {
        language = userSubLanguage == SUBLANG_ENGLISH_AUS ? -99 : LANG_ENGLISH;
    }

    FrontEndMenuManager.OS_Language = systemLanguage;

    switch (layoutLanguage)
    {
        case LANG_FRENCH:
            FrontEndMenuManager.m_PrefsKeyboardLanguage = LANGUAGE_FRENCH;
            break;

        case LANG_GERMAN:
            FrontEndMenuManager.m_PrefsKeyboardLanguage = LANGUAGE_GERMAN;
            break;

        case LANG_ITALIAN:
            FrontEndMenuManager.m_PrefsKeyboardLanguage = LANGUAGE_ITALIAN;
            break;

        case LANG_SPANISH:
            FrontEndMenuManager.m_PrefsKeyboardLanguage = LANGUAGE_SPANISH;
            break;

        default:
            FrontEndMenuManager.m_PrefsKeyboardLanguage = LANGUAGE_ENGLISH;
            break;
    }

    FrontEndMenuManager.m_PrefsLanguage = language == LANG_SPANISH ? LANGUAGE_SPANISH : LANGUAGE_ENGLISH;

    TheText.Unload();
    TheText.Load();
}

rw::bool32 isAlreadyRunning()
{
    if (AcquireSingleInstance(AppClassName))
        return FALSE;

#if defined(_WIN32)
    // the other copy's window to the front (sdl's window class is registered under AppClassName)
    if (HWND window = FindWindowA(AppClassName, "GTA:SA:MP"))
        SetForegroundWindow(window);
#endif

    return TRUE;
}

void isAnisotropySupported()
{
    // gl3 filters anisotropically where the driver has the extension
    anisotropySupported = TRUE;
}

#if defined(_WIN32)
// optimisation: sdl lists a display's modes the first time they're asked for, close to a second on windows (a dxgi
// lookup per mode), the engine's open asks for the first display's. this thread asks for them as soon as sdl's video is
// up and the engine waits on it, nothing else reads the display's modes meanwhile
static SDL_Thread* s_displayModesThread;

static int SDLCALL ListDisplayModes(void*)
{
    int count;
    SDL_DisplayID* displays = SDL_GetDisplays(&count);

    if (displays && count > 0)
        SDL_free(SDL_GetFullscreenDisplayModes(displays[0], NULL));

    SDL_free(displays);
    return 0;
}
#endif

rw::bool32 psInitialize()
{
    PsGlobal.lastMousePos.y = 0.0f;
    PsGlobal.lastMousePos.x = 0.0f;
    PsGlobal.fullScreen = FALSE;
    PsGlobal.m_field1c = NULL;
    PsGlobal.m_field20 = NULL;
    PsGlobal.m_field24 = NULL;
    RsGlobal.ps = &PsGlobal;

    // the window, input and timers are sdl's (the original's were win32 and directinput)
    SDL_SetMainReady();
#if defined(_WIN32)
    // the window class keeps the original's name (isAlreadyRunning finds the other copy by it) and its icon
    SDL_RegisterApp(AppClassName, 0, NULL); // sdl takes the exe's module for NULL
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "100");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "100");
#endif
    // letters keep their latin keycodes on other layouts (MapVirtualKey's), the french number row keeps its own
    SDL_SetHint(SDL_HINT_KEYCODE_OPTIONS, "latin_letters");
#if defined(_WIN32)
    // fullscreen goes away on focus loss as d3d9's exclusive mode did, sdl gives the desktop its mode back meanwhile
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "1");
#else
    // fullscreen is the game's own, sdl mustn't minimize the window on focus loss for it
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
#endif
#if defined(__APPLE__) && defined(RW_GL3)
    char gameDir[GAME_MAX_PATH];
    const bool haveDir = GetWorkingDirectory(gameDir, sizeof(gameDir));
    const std::string angleDir = haveDir ? std::string(gameDir) + "/angle/" : "";
    const std::string egl = angleDir + "libEGL.dylib";
    const std::string gles = angleDir + "libGLESv2.dylib";
    const bool haveAngle = haveDir && PathExists(egl.c_str()) && PathExists(gles.c_str());
    const bool angleMetal = SDL_GetHintBoolean("RESAMP_ANGLE_METAL", haveAngle);
    if (angleMetal)
    {
        if (!haveAngle)
        {
            ShowMessageBox(RsGlobal.appName, "Missing ANGLE libraries in angle/", MESSAGEBOX_ERROR);
            return FALSE;
        }
        SDL_SetHint("LIBRW_ANGLE_METAL", "1");
        SDL_SetHint(SDL_HINT_OPENGL_LIBRARY, gles.c_str());
        SDL_SetHint(SDL_HINT_EGL_LIBRARY, egl.c_str());
        SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "1");
        SDL_SetHint(SDL_HINT_VIDEO_EGL_ALLOW_GETDISPLAY_FALLBACK, "0");
    }
#endif
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        ShowMessageBox(RsGlobal.appName, SDL_GetError(), MESSAGEBOX_ERROR);
        return FALSE;
    }

#if defined(__APPLE__) && defined(RW_GL3)
    if (angleMetal)
    {
        constexpr int platformAngle = 0x3202;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_EGL_PLATFORM, platformAngle);
        SDL_EGL_SetAttributeCallbacks([](void*) -> SDL_EGLAttrib* {
            constexpr SDL_EGLAttrib angleType = 0x3203, metal = 0x3489, end = 0x3038;
            const SDL_EGLAttrib values[] = {angleType, metal, end};
            auto* attrs = static_cast<SDL_EGLAttrib*>(SDL_malloc(sizeof(values)));
            if (attrs)
                SDL_memcpy(attrs, values, sizeof(values));
            return attrs;
        }, nullptr, nullptr, nullptr);
    }
#endif
#if defined(_WIN32)
    s_displayModesThread = SDL_CreateThread(ListDisplayModes, "ListDisplayModes", NULL);
#endif

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        ShowMessageBox(RsGlobal.appName, SDL_GetError(), MESSAGEBOX_ERROR);
        return FALSE;
    }

    CFileMgr::Initialise();
    // mod loader: before the game loads anything, its files can come from the mods
    CModLoader::Init();
    InitUserDirectories();
    InitialiseLanguage();

    gGameState = GS_START_UP;

    FrontEndMenuManager.LoadSettings();
    // extra graphics settings: extrasettings.ini, before the device needs them
    CExtraSettings::Load();

    // no directsound check for a sound card (WIN_NSC), the audio's own start reports its failure

    TheText.Unload();

    return TRUE;
}

#if defined(_WIN32)
static STICKYKEYS s_savedStickyKeys;

// the screen saver, the monitor's power saving and the sticky keys hotkey off while the game runs
static void DisableSystemSettings()
{
    STICKYKEYS stickyKeys;

    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, 0, 0, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETPOWEROFFACTIVE, 0, 0, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETLOWPOWERACTIVE, 0, 0, SPIF_SENDCHANGE);

    s_savedStickyKeys.cbSize = sizeof(STICKYKEYS);
    stickyKeys.cbSize = sizeof(STICKYKEYS);

    SystemParametersInfoA(SPI_GETSTICKYKEYS, sizeof(STICKYKEYS), &s_savedStickyKeys, SPIF_SENDCHANGE);

    // SKF_HOTKEYACTIVE off, and sticky keys with it
    stickyKeys.dwFlags = 0x100;

    SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &stickyKeys, SPIF_SENDCHANGE);
}

static void RestoreSystemSettings()
{
    SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &s_savedStickyKeys, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETPOWEROFFACTIVE, 1, 0, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETLOWPOWERACTIVE, 1, 0, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, 1, 0, SPIF_SENDCHANGE);
}
#endif

// the frame limiter's cap in fps, 0 for none: the menu's sa-mp /fpslimit (RsGlobal.maxFPS), off is uncapped. the menu
// runs at the refresh rate at most, windowed in the background at 60, except when profiled
static float GetFrameLimit()
{
    float fps = 0.0f;
    if (FrontEndMenuManager.m_PrefsFrameLimiter == FRAME_LIMITER_FPSLIMIT)
        fps = (float)RsGlobal.maxFPS;
    if (FrontEndMenuManager.IsField5cSet())
    {
        float refresh = GetDisplayRefreshRate();
        if (refresh > 0.0f && (fps <= 0.0f || fps > refresh))
            fps = refresh;
    }
#ifndef TRACY_ENABLE
    if (IsWindowedMode() && !WindowHasFocus() && (fps <= 0.0f || fps > 60.0f))
        fps = 60.0f;
#endif
    return fps;
}

// nvidia reflex: its sleep starts the frame, before the frame's input is pumped, and keeps to the frame limiter's cap
// in place of the limiter. false if it didn't sleep, the limiter goes on as without it
static bool ReflexSleep()
{
#ifdef RW_VULKAN
    int32 mode = CExtraSettings::Get(EXTRA_SETTING_REFLEX);
    float fps = GetFrameLimit();
    rw::vk::setReflexMode(mode, fps > 0.0f ? (uint32)(1000000.0f / fps) : 0);
    return mode != rw::vk::REFLEX_OFF && rw::vk::reflexSleep();
#else
    return false;
#endif
}

#if defined(_WIN32)
int WINAPI WinMain(HINSTANCE instance, HINSTANCE prevInstance, LPSTR cmdLine, int cmdShow)
#else
// WinMain off windows (main is below): no instance, the command line is main's arguments
static int GameMain(void* instance)
#endif
{
    int argc;
    char** argv;
    rw::V2d pos;
    int i;

#if defined(_WIN32)
    SystemParametersInfoA(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, 0, SPIF_SENDCHANGE);
#endif
    // 1ms sleeps for the frame limiter: sdl holds the 1ms timer period from its start

    // console.ini, before the single instance check its multiprocess option skips and the log its start opens
    CConsole::Init();
    // sampfuncs' multiprocess lets another copy run
    if (!CConsole::GetOption(CONSOLE_MULTIPROCESS) && isAlreadyRunning())
    {
        return FALSE;
    }
    CConsole::Start();

    if (RsEventHandler(rsINITIALIZE, NULL) == rsEVENTERROR)
    {
        return FALSE;
    }

    argv = GetCommandLineArgs(&argc);
    LogStartup(argc, argv);

    for (i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "-w") == 0)
            gbStartWindowed = TRUE;
    }
    // sampfuncs' window mode
    if (CConsole::GetOption(CONSOLE_WINDOW_MODE))
        gbStartWindowed = TRUE;

    for (i = 1; i < argc; i++)
    {
        RsEventHandler(rsPREINITCOMMANDLINE, argv[i]);
    }

    if (NetIsNetworkLaunch() && !NetCheckClientFiles())
        return FALSE;

    // sa-mp's dllmain loads samp.saa before the game starts, its files come ahead of the disk's from then on.
    // a message and out where the original stopped at a breakpoint (int 3)
    if (NetIsNetworkLaunch() && !ArchiveLoad())
    {
        ShowMessageBox("SA-MP", "samp.saa couldn't be loaded.", MESSAGEBOX_ERROR);
        return FALSE;
    }

    // mod loader: a merged data file starts from samp.saa's version (its gta.dat has sa-mp's images, ides and ipl)
    CModLoader::InitData();

    PSGLOBAL(m_field0) = InitInstance(instance);

    if (!PSGLOBAL(m_field0))
    {
        return FALSE;
    }

    PSGLOBAL(m_field4) = instance;

    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();

    DInput_InitMouseDevice(false);
    diPadInit();
#if defined(_WIN32)
    SDL_SetWindowsMessageHook(SizeMoveHook, NULL);
#endif
    SDL_AddEventWatch(EventWatch, NULL);
    // the gui's typing: sdl's text input, on for as long as the game runs as TranslateMessage's WM_CHARs were
    SDL_StartTextInput(gWindow);

    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(), FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD);

#if defined(_WIN32)
    SDL_WaitThread(s_displayModesThread, NULL);
    s_displayModesThread = NULL;
#endif
    if (!RsEventHandler(rsRWINITIALIZE, PSGLOBAL(m_field0)))
    {
        // the render backend's threads and its surface go before the window they use, a thread
        // left joinable terminates the process in its destructor at exit
        RsRwTerminate();
        SDL_DestroyWindow(gWindow);
        gWindow = NULL;
        RsEventHandler(rsTERMINATE, NULL);
        return FALSE;
    }

    CImGuiMenu::Init(gWindow);

    // WS_POPUP's
    if (!bMultipleMonitors || PSGLOBAL(fullScreen))
    {
        SDL_SetWindowBordered(gWindow, false);
        SDL_SetWindowResizable(gWindow, false);
    }
    // the exclusive mode RwD3D9's device creation took, which the gl3 device leaves to the window
    // with -w or under a debugger the game goes windowed right away, the latter so a crash leaves the debugger reachable
    rw::bool32 bStartWindowed = DebuggerAttached() || gbStartWindowed;

    // optimisation: a windowed start leaves the window hidden and out of fullscreen until the toggle below shows it
    // windowed, the display's mode change there and back took near a second
    if (PSGLOBAL(fullScreen) && !bStartWindowed)
        ApplyVideoMode(GcurSelVM);

    for (i = 1; i < argc; i++)
    {
        RsEventHandler(rsCOMMANDLINE, argv[i]);
    }

    {
        rw::Rect rect;

        rect.x = 0;
        rect.y = 0;
        rect.w = RsGlobal.screenWidth;
        rect.h = RsGlobal.screenHeight;

        RsEventHandler(rsCAMERASIZE, &rect);
    }

#if defined(_WIN32)
    DisableSystemSettings();
#endif

    if (!bStartWindowed)
        SDL_ShowWindow(gWindow);
    SDL_HideCursor();

    CFileMgr::SetDirMyDocuments();

    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");

    if (file)
    {
        if (!ControlsManager.LoadSettings(file))
        {
            ControlsManager.ReinitControls();
        }

        CFileMgr::CloseFile(file);
    }

    CFileMgr::SetDir("");

    if (gbSaveDialogMode)
        FrontEndMenuManager.SaveSettings();

    pos.x = RsGlobal.screenWidth * 0.5f;
    pos.y = RsGlobal.screenHeight * 0.5f;

    bRWInitialised = TRUE;

    RsMouseSetPos(&pos);

    GammaTable.init();
    CMoonLoader::Initialise();

    // boot goes straight from engine init to the world, no frontend or restart
    auto runFrame = [&]() {
        if (bStartWindowed && bRWInitialised && Scene.camera)
        {
            bStartWindowed = FALSE;
            if (!IsWindowedMode())
                ToggleWindowedMode();
            // no windowed mode to go to: the fullscreen start the toggle skipped
            if (!IsWindowedMode())
            {
                ApplyVideoMode(GcurSelVM);
                SDL_ShowWindow(gWindow);
            }
        }

        // nvidia reflex: the playing game's frame waits before its events are pumped. the menu's and the background's
        // frames are the limiter's: the driver doesn't hold the menu to the cap, nor wake the background in time
        bool bReflexPaced = bRWInitialised && gGameState == GS_PLAYING_GAME && ForegroundApp && !FrontEndMenuManager.IsField5cSet() && ReflexSleep();

        ProcessEvents();
        if (RsGlobal.quit)
        {
            return;
        }
        // sa-mp's window mode patches ForegroundApp's clear out (windowmode.cpp SetKeepRunning), fullscreen still stops
        else if (ForegroundApp || RunsInBackground())
        {
            switch (gGameState)
            {
                case GS_START_UP:
                    // sa-mp: remove startup movies and logo playback
                    gGameState = GS_INIT_ONCE;
                    break;

                case GS_INIT_ONCE:
                    // sa-mp: no loading title during startup
                    if (!CGame::InitialiseEssentialsAfterRW())
                    {
                        RsGlobal.quit = TRUE;
                    }

                    CGame::InitialiseCoreDataAfterRW();

                    isAnisotropySupported();

                    FrontEndMenuManager.m_field33 = false;
                    FrontEndMenuManager.m_field5c = false;
                    FrontEndMenuManager.DoSettingsBeforeStartingAGame();
                    CMoonLoader::StartGame();

                    CTimer::Stop();

                    gGameState = GS_INIT_PLAYING_GAME;
                    break;

                case GS_INIT_PLAYING_GAME:
                    // sa-mp: show title only for game load; disable loading music
                    CLoadingScreen::Init(false, false);
                    CLoadingScreen::DoPCTitleFadeIn();
                    InitialiseGame();
                    gGameState = GS_PLAYING_GAME;
                    AudioEngine.InitialisePostLoading();
                    break;

                case GS_PLAYING_GAME:
                {
                    // since the last frame began, on a clock of its own: the game's stands still in the menu, which
                    // ran it uncapped
                    static uint64 s_frameStartNs;
                    uint64 nowNs = SDL_GetTicksNS();
                    float ms = (float)(nowNs - s_frameStartNs) / 1000000.0f;

                    if (bRWInitialised)
                    {
                        // the menu frame limiter, reflex's sleep caps instead when it paced the frame
                        float fps = bReflexPaced ? 0.0f : GetFrameLimit();
                        float period = fps > 0.0f ? 1000.0f / fps : 0.0f;
                        if (period <= ms)
                        {
                            s_frameStartNs = nowNs;
                            RsEventHandler(rsIDLE, (void*)TRUE);
                            // frames that don't centre the cursor (menu, chat, dialogs) let it go
                            // only after a few, so a single one doesn't drop and retake the grab
                            gFramesNotCentred = gMouseCentred ? 0 : gFramesNotCentred + 1;
#if defined(_WIN32)
                            if (gMouseClipped && gFramesNotCentred >= 1)
#else
                            if (gMouseClipped && gFramesNotCentred >= 3)
#endif
                            {
                                ReleaseMouse();
                                gMouseClipped = FALSE;
                            }
                            gMouseCentred = FALSE;
                        }
                        // wait out the rest of the period instead of spinning the last ms
                        else
                            SDL_DelayPrecise((uint64_t)((period - ms) * 1000000.0f));
                    }

                    break;
                }
            }

            if (!bWindowActive)
            {
                bWindowActive = TRUE;
            }
        }
        else
        {
            if (bWindowActive == TRUE)
            {
                bWindowActive = FALSE;
            }

            SDL_Delay(100);
        }
    };
    while (!RsGlobal.quit)
#ifdef RW_METAL
        rw::metal::withAutoreleasePool(runFrame);
#else
        runFrame();
#endif

    bRWInitialised = FALSE;

    FrontEndMenuManager.UnloadTextures();

    CMoonLoader::Shutdown();

    if (gGameState == GS_PLAYING_GAME)
    {
        CGame::Shutdown();
    }

    AudioEngine.Shutdown();
    FreeVideoModeList();
    CImGuiMenu::Shutdown();
    CConsole::Shutdown();
    RsEventHandler(rsRWTERMINATE, NULL);
    SDL_DestroyWindow(gWindow);
    gWindow = NULL;
    RsEventHandler(rsTERMINATE, NULL);
    SDL_ShowCursor();
#if defined(_WIN32)
    RestoreSystemSettings();
#endif
    CModLoader::Shutdown(); // mod loader
    SDL_Quit();
#if defined(_WIN32)
    SDL_UnregisterApp();
#endif

    return 0;
}

#if !defined(_WIN32)
int main(int argc, char** argv)
{
    SetCommandLineArgs(argc, argv);
#ifdef RW_METAL
    int result;
    rw::metal::withAutoreleasePool([&] { result = GameMain(NULL); });
    return result;
#else
    return GameMain(NULL);
#endif
}
#endif
