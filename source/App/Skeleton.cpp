#include "Skeleton.h"

#include "../Core/Archive/ArchiveFiles.h"
#include "../Core/Log.h"
#include "../Core/MemoryMgr.h"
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

rw::bool32 RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler)
{
    switch (inputDevice)
    {
        case rsKEYBOARD:
            RsGlobal.keyboard.inputEventHandler = inputEventHandler;
            RsGlobal.keyboard.used = TRUE;
            break;
        case rsPAD:
            RsGlobal.pad.inputEventHandler = inputEventHandler;
            RsGlobal.pad.used = TRUE;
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

RsEventStatus RsPadEventHandler(RsEvent event, void* param)
{
    if (RsGlobal.pad.used)
        return RsGlobal.pad.inputEventHandler(event, param);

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

// renderware's fopen
static void* RwFileOpen(const char* path, const char* mode)
{
    // sa-mp: samp.saa's file first (vehicle.txd, loadscs.txd), as its hooked CreateFileA served rw's fopen
    return ArchiveFOpen(path, mode);
}

rw::bool32 RsRwInitialize(void* /*displayID*/)
{
    rw::EngineOpenParams openParams{};

    // librw has no resource arena, the original asked for 4 mb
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

    // the platform's sdl window in place of the win32 handle (displayID), librw's gl3 device makes its
    // context in it and leaves its size and fullscreen to the platform
    static SDL_Window* window;
    window = gWindow;
    openParams.window = &window;
    openParams.fullscreen = FALSE;
    openParams.width = RsGlobal.screenWidth;
    openParams.height = RsGlobal.screenHeight;
    openParams.windowtitle = RsGlobal.appName;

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

    rw::Texture::setMipmapping(TRUE);
    rw::Texture::setAutoMipmapping(FALSE);

    return TRUE;
}

void RsRwTerminate()
{
    rw::Engine::stop();
    rw::Engine::close();
    rw::Engine::term();
}
