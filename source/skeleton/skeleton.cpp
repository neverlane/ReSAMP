#include "skeleton.h"

#include "../Archive/ArchiveFiles.h"
#include "../RwStuff/setup.h"
#include "../app/app.h"
#include "../app/startuplog.h"
#include "../platform/platform.h"
#include "platform.h"

#include <SDL3/SDL.h>
#include <tracy/Tracy.hpp>

#include <string.h>

// the original's tables are bytes, each key code cut to its low byte: kept whole here and cut where read
static const int32 KeysNormal[256] = {
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, 13,       rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, ' ',    '!',    '"',    '#',    '$',    '%',    '&',    '\'',
    '(',     ')',       '*',    '+',    ',',    '-',    '.',    '/',    '0',    '1',    '2',      '3',    '4',    '5',    '6',    '7',    '8',    '9',    ':',    ';',
    '<',     '=',       '>',    '?',    '@',    'A',    'B',    'C',    'D',    'E',    'F',      'G',    'H',    'I',    'J',    'K',    'L',    'M',    'N',    'O',
    'P',     'Q',       'R',    'S',    'T',    'U',    'V',    'W',    'X',    'Y',    'Z',      '[',    '\\',   ']',    '^',    '_',    '`',    'a',    'b',    'c',
    'd',     'e',       'f',    'g',    'h',    'i',    'j',    'k',    'l',    'm',    'n',      'o',    'p',    'q',    'r',    's',    't',    'u',    'v',    'w',
    'x',     'y',       'z',    '{',    '|',    '}',    '~',    127,    27,     rsF1,   rsF2,     rsF3,   rsF4,   rsF5,   rsF6,   rsF7,   rsF8,   rsF9,   rsF10,  rsF11,
    rsF12,   rsINS,     127,    rsHOME, rsEND,  rsPGUP, rsPGDN, rsUP,   rsDOWN, rsLEFT, rsRIGHT,  rsINS,  127,    rsHOME, rsEND,  rsPGUP, rsPGDN, rsUP,   rsDOWN, rsLEFT,
    rsRIGHT, rsNUMLOCK, '/',    '*',    '-',    '+',    13,     ' ',    8,      9,      rsCAPSLK, 13,     rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
};

static const int32 KeysShifted[256] = {
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, 13,       rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, ' ',    '!',    '"',    '#',    '$',    '%',    '&',    '"',
    '(',     ')',       '*',    '+',    '<',    '_',    '>',    '?',    ')',    '!',    '@',      '#',    '$',    '%',    '^',    '&',    '*',    '(',    ':',    ':',
    '<',     '+',       '>',    '?',    '@',    'A',    'B',    'C',    'D',    'E',    'F',      'G',    'H',    'I',    'J',    'K',    'L',    'M',    'N',    'O',
    'P',     'Q',       'R',    'S',    'T',    'U',    'V',    'W',    'X',    'Y',    'Z',      '{',    '|',    '}',    '^',    '_',    '~',    'A',    'B',    'C',
    'D',     'E',       'F',    'G',    'H',    'I',    'J',    'K',    'L',    'M',    'N',      'O',    'P',    'Q',    'R',    'S',    'T',    'U',    'V',    'W',
    'X',     'Y',       'Z',    '{',    '|',    '}',    '~',    127,    27,     rsF1,   rsF2,     rsF3,   rsF4,   rsF5,   rsF6,   rsF7,   rsF8,   rsF9,   rsF10,  rsF11,
    rsF12,   rsINS,     127,    rsHOME, rsEND,  rsPGUP, rsPGDN, rsUP,   rsDOWN, rsLEFT, rsRIGHT,  rsINS,  127,    rsHOME, rsEND,  rsPGUP, rsPGDN, rsUP,   rsDOWN, rsLEFT,
    rsRIGHT, rsNUMLOCK, '/',    '*',    '-',    '+',    13,     ' ',    8,      9,      rsCAPSLK, 13,     rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL,  rsNULL,    rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
};

// RsInitialize's window size and frame limit, before psInitialize and the video mode change them
#define RS_DEFAULT_SCREEN_WIDTH 640
#define RS_DEFAULT_SCREEN_HEIGHT 480
#define RS_DEFAULT_MAX_FPS 30

// "-vms" on the command line clears it
rw::bool32 DefaultVideoMode = TRUE;

RsGlobalType RsGlobal;
float gfHudScaleX = 1.0f / DEFAULT_SCREEN_WIDTH;
float gfHudScaleY = 1.0f / DEFAULT_SCREEN_HEIGHT;
GlobalScene Scene;

void nullsub_415() {}

uint8 RsKeyFromScanCode(uint8 scan, rw::bool32 shiftKeyDown)
{
    return (uint8)(shiftKeyDown ? KeysShifted[scan] : KeysNormal[scan]);
}

uint32 RsTimer()
{
    return psTimer();
}

void RsWindowSetText(const char* text)
{
    psWindowSetText(text);
}

char RsPathGetSeparator()
{
    return psPathGetSeparator();
}

void RsCameraShowRaster(rw::Camera* camera)
{
    ZoneScopedN("RsCameraShowRaster");
    psCameraShowRaster(camera);
}

rw::bool32 RsCameraBeginUpdate(rw::Camera* camera)
{
    return psCameraBeginUpdate(camera);
}

rw::bool32 RsAlwaysOnTop(rw::bool32 alwaysOnTop)
{
    return psAlwaysOnTop(alwaysOnTop);
}

rw::bool32 RsRegisterImageLoader()
{
    return TRUE;
}

static rw::bool32 RsSetDebug()
{
    return TRUE;
}

void RsMouseSetVisibility(rw::bool32 visible)
{
    psMouseSetVisibility(visible);
}

bool gbMouseSetPosDisabled;

void RsMouseSetPos(rw::V2d* pos)
{
    if (!gbMouseSetPosDisabled)
        psMouseSetPos(pos);
}

rw::bool32 RsSelectDevice()
{
    return psSelectDevice();
}

rw::bool32 RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler)
{
    switch (inputDevice)
    {
        case rsKEYBOARD:
            RsGlobal.keyboard.inputEventHandler = inputEventHandler;
            RsGlobal.keyboard.used = TRUE;
            break;
        case rsMOUSE:
            RsGlobal.mouse.inputEventHandler = inputEventHandler;
            RsGlobal.mouse.used = TRUE;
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

static rw::bool32 rsCommandLine(char* arg)
{
    RsEventHandler(rsFILELOAD, arg);

    return TRUE;
}

static rw::bool32 rsPreInitCommandLine(char* arg)
{
    if (!strcmp(arg, "-vms"))
    {
        DefaultVideoMode = FALSE;
        return TRUE;
    }

    return FALSE;
}

RsEventStatus RsKeyboardEventHandler(RsEvent event, void* param)
{
    if (RsGlobal.keyboard.used)
        return RsGlobal.keyboard.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsMouseEventHandler(RsEvent event, void* param)
{
    if (RsGlobal.mouse.used)
        return RsGlobal.mouse.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsPadEventHandler(RsEvent event, void* param)
{
    if (RsGlobal.pad.used)
        return RsGlobal.pad.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

void RsPathnameDestroy(char* buffer)
{
    psPathnameDestroy(buffer);
}

char* RsPathnameCreate(const char* srcBuffer)
{
    return psPathnameCreate(srcBuffer);
}

void RsRwTerminate()
{
    rw::Engine::stop();
    rw::Engine::close();
    rw::Engine::term();
}

void RsTerminate()
{
    psTerminate();
}

rw::bool32 RsInitialize()
{
    rw::bool32 result;

    RsGlobal.appName = "GTA: San Andreas";
    RsGlobal.screenWidth = RS_DEFAULT_SCREEN_WIDTH;
    RsGlobal.screenHeight = RS_DEFAULT_SCREEN_HEIGHT;
    RsGlobal.maxFPS = RS_DEFAULT_MAX_FPS;

    RsGlobal.quit = FALSE;

    RsGlobal.keyboard.inputEventHandler = NULL;
    RsGlobal.keyboard.used = FALSE;

    RsGlobal.mouse.inputEventHandler = NULL;
    RsGlobal.mouse.used = FALSE;

    RsGlobal.pad.inputEventHandler = NULL;
    RsGlobal.pad.used = FALSE;

    result = psInitialize();

    return result;
}

rw::bool32 RsSetModelTexturePath(const char* objectPathName)
{
    char separator;
    char imagePath[1024];
    char texturesPath[1024];
    char temp[16];
    int32 i;

    separator = RsPathGetSeparator();
    StrCopy(imagePath, objectPathName);

    i = (int32)strlen(imagePath) - 1;

    for (; i >= 0; i--)
    {
        if (imagePath[i] == '.')
        {
            imagePath[i] = separator;
            imagePath[i + 1] = ';';
            imagePath[i + 2] = '\0';
            break;
        }
    }

    StrCopy(texturesPath, objectPathName);

    i = (int32)strlen(texturesPath) - 1;

    for (; i >= 0; i--)
    {
        if (texturesPath[i] == separator)
        {
            texturesPath[i + 1] = '\0';
            break;
        }
    }

    StrPrintf(temp, "textures%c", separator);

    StrCat(imagePath, texturesPath);
    StrCat(imagePath, temp);

    rw::Image::setSearchPath(imagePath);

    return TRUE;
}

rw::Image* RsGrabScreen(rw::Camera* camera)
{
    return psGrabScreen(camera);
}

void RsErrorMessage(const char* text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psErrorMessage(text);
}

void RsWarningMessage(const char* text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psWarningMessage(text);
}

RsEventStatus RsEventHandler(RsEvent event, void* param)
{
    RsEventStatus result;
    RsEventStatus es;

    es = AppEventHandler(event, param);

    if (event == rsQUITAPP)
        RsGlobal.quit = TRUE;

    if (es == rsEVENTNOTPROCESSED)
    {
        switch (event)
        {
            case rsSELECTDEVICE:
                result = (RsSelectDevice() ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsCOMMANDLINE:
                result = (rsCommandLine((char*)param) ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsPREINITCOMMANDLINE:
                result = (rsPreInitCommandLine((char*)param) ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsINITDEBUG:
                result = (RsSetDebug() ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsREGISTERIMAGELOADER:
                result = (RsRegisterImageLoader() ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsRWTERMINATE:
                RsRwTerminate();
                result = rsEVENTPROCESSED;
                break;
            case rsRWINITIALIZE:
                result = (RsRwInitialize(param) ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            case rsTERMINATE:
                RsTerminate();
                result = rsEVENTPROCESSED;
                break;
            case rsINITIALIZE:
                result = (RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR);
                break;
            default:
                result = es;
                break;
        }
    }
    else
        result = es;

    return result;
}

// renderware's fopen
static void* RwFileOpen(const char* path, const char* mode)
{
    // sa-mp: samp.saa's file first (vehicle.txd, loadscs.txd), as its hooked CreateFileA served rw's fopen
    return ArchiveFOpen(path, mode);
}

rw::bool32 RsRwInitialize(void* displayID)
{
    rw::EngineOpenParams openParams{};

    // librw has no resource arena, the original asked for 4 mb
    if (!rw::Engine::init(psGetMemoryFunctions()))
        return FALSE;

    RsEventHandler(rsINITDEBUG, NULL);

    psInstallFileSystem();

    if (RsEventHandler(rsPLUGINATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    if (RsEventHandler(rsINPUTDEVICEATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    // The platform owns the SDL window, its size and fullscreen state.
    static SDL_Window* window;
    window = gWindow;
    openParams.window = &window;
    openParams.fullscreen = FALSE;
    openParams.width = RsGlobal.screenWidth;
    openParams.height = RsGlobal.screenHeight;
    openParams.windowtitle = RsGlobal.appName;

    if (!rw::Engine::open(&openParams))
    {
        rw::Engine::term();
        return FALSE;
    }

    // renderware's files open by the game's paths: looked up off windows (GameFOpen), fopen's on windows
    rw::engine->filefuncs.rwfopen = RwFileOpen;

    if (RsEventHandler(rsSELECTDEVICE, displayID) == rsEVENTERROR)
    {
        rw::Engine::close();
        rw::Engine::term();
        return FALSE;
    }

    if (!rw::Engine::start())
    {
        rw::Engine::close();
        rw::Engine::term();
        return FALSE;
    }
    LogRenderDevice();

    RsEventHandler(rsREGISTERIMAGELOADER, NULL);

    psNativeTextureSupport();

    rw::Texture::setMipmapping(TRUE);
    rw::Texture::setAutoMipmapping(FALSE);

    return TRUE;
}
