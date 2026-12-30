#include "Skeleton.h"

#include "../Core/Archive/ArchiveFiles.h"
#include "../Core/Charset.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/Frontend.h"
#include "../Renderer/Draw.h"
#include "../Renderer/RwStuff/Setup.h"
#include "App.h"
#include "StartupLog.h"

#include <SDL3/SDL.h>

RsGlobalType RsGlobal;
GlobalScene Scene;

static rw::MemoryFunctions memFuncs = {CMemoryMgr::Malloc, CMemoryMgr::Realloc, CMemoryMgr::Free, NULL, NULL};

void RsSetScreenSize(int32 width, int32 height)
{
    RsGlobal.screenWidth = width;
    RsGlobal.screenHeight = height;
    CDraw::SetScreenSize(width, height);
}

void CameraSize(rw::Camera* camera, rw::Rect* rect, float viewWindow, float aspectRatio)
{
    if (camera)
    {
        rw::Rect origSize;
        rw::V2d vw;
        rw::VideoMode videoMode;
        rw::Rect r;

        rw::Engine::getVideoModeInfo(&videoMode, rw::Engine::getCurrentVideoMode());

        origSize.w = camera->frameBuffer->width;
        origSize.h = camera->frameBuffer->height;

        if (!rect)
        {
            // off windows fullscreen has no mode change (x11, wayland), the camera keeps the window's size
#if defined(PLATFORM_WINDOWS)
            if (videoMode.flags & rw::VIDEOMODEEXCLUSIVE)
            {
                r.w = videoMode.width;
                r.h = videoMode.height;
            }
            else
#endif
            {
                r.w = origSize.w;
                r.h = origSize.h;
            }

            r.x = r.y = 0;
            rect = &r;
        }

        if (origSize.w != rect->w || origSize.h != rect->h)
        {
            rw::Raster* raster;
            rw::Raster* zRaster;

            raster = camera->frameBuffer;
            zRaster = camera->zBuffer;

            raster->width = zRaster->width = rect->w;
            raster->height = zRaster->height = rect->h;
        }

        // a fixed widescreen setting applies in a window too, where the original took the window's shape
        if ((videoMode.flags & rw::VIDEOMODEEXCLUSIVE) || FrontEndMenuManager.m_PrefsUseWideScreen != ASPECT_RATIO_DEFAULT)
        {
            vw.x = viewWindow;
            vw.y = viewWindow / aspectRatio;
        }
        else if (rect->w > rect->h)
        {
            vw.x = viewWindow;
            vw.y = viewWindow * rect->h / rect->w;
        }
        else
        {
            vw.x = viewWindow * rect->w / rect->h;
            vw.y = viewWindow;
        }

        camera->setViewWindow(&vw);

        RsSetScreenSize(rect->w, rect->h);
    }
}

rw::bool32 RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler)
{
    switch (inputDevice)
    {
        case rsKEYBOARD:
            RsGlobal.keyboard.inputEventHandler = inputEventHandler;
            RsGlobal.keyboard.used = TRUE;
            break;
        default:
            return FALSE;
    }

    return TRUE;
}

RsEventStatus RsKeyboardEventHandler(RsEvent event, void* param)
{
    if (RsGlobal.keyboard.used)
        return RsGlobal.keyboard.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsEventHandler(RsEvent event, void* param)
{
    if (event == rsQUITAPP)
    {
        RsGlobal.quit = TRUE;
        return rsEVENTPROCESSED;
    }

    return AppEventHandler(event, param);
}

static void* RwFileOpen(const char* path, const char* mode)
{
    // sa-mp: samp.saa's file first (vehicle.txd, loadscs.txd), as its hooked CreateFileA served rw's fopen
    return ArchiveFOpen(path, mode);
}

rw::bool32 RsRwInitialize(void* /*displayID*/)
{
    rw::EngineOpenParams openParams;

    if (!rw::Engine::init(&memFuncs))
    {
        CLog::Print("! renderware: engine init failed: %s", rw::getErrorText());
        return FALSE;
    }

    if (RsEventHandler(rsPLUGINATTACH, NULL) == rsEVENTERROR)
    {
        CLog::Print("! renderware: plugins didn't attach");
        return FALSE;
    }

    if (RsEventHandler(rsINPUTDEVICEATTACH, NULL) == rsEVENTERROR)
    {
        CLog::Print("! renderware: input devices didn't attach");
        return FALSE;
    }

    // the platform's sdl window in place of the win32 handle (displayID), librw's device makes its
    // surface in it and leaves its size and fullscreen to the platform
    static SDL_Window* window;
    window = gWindow;
    openParams.window = &window;
    openParams.fullscreen = FALSE;
    openParams.width = RsGlobal.screenWidth;
    openParams.height = RsGlobal.screenHeight;
    openParams.windowtitle = RsGlobal.appName;

    const std::string cacheDir = CFileMgr::GetUserPath("cache");
    char utf8CacheDir[GAME_MAX_PATH * UTF8_MAX_CHAR + 1];
    SystemToUtf8(cacheDir.c_str(), utf8CacheDir, sizeof(utf8CacheDir));
    if (MakeDirectory(cacheDir.c_str()))
        rw::vk::setCacheDir(utf8CacheDir);
    if (!rw::Engine::open(&openParams))
    {
        CLog::Print("! renderware: engine open failed: %s", rw::getErrorText());
        rw::Engine::term();
        return FALSE;
    }

    // renderware's files open by the game's paths: looked up off windows (GameFOpen), fopen's on windows
    rw::engine->filefuncs.rwfopen = RwFileOpen;

    if (!RsSelectDevice())
    {
        CLog::Print("! renderware: no video mode could be selected");
        rw::Engine::close();
        rw::Engine::term();
        return FALSE;
    }

    if (!rw::Engine::start())
    {
        CLog::Print("! renderware: device start failed: %s", rw::getErrorText());
        rw::Engine::close();
        rw::Engine::term();
        return FALSE;
    }
    LogRenderDevice();

    rw::Texture::setMipmapping(FrontEndMenuManager.m_PrefsMipMap);
    rw::Texture::setAutoMipmapping(FALSE);

    return TRUE;
}

void RsRwTerminate()
{
    rw::Engine::stop();
    rw::Engine::close();
    rw::Engine::term();
}
