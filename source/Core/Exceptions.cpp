#include "Exceptions.h"

#include "Charset.h"
#include "Platform/platform.h"

#include <SDL3/SDL.h>
#include <signal.h>

#include <exception>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(PLATFORM_WINDOWS)
#include <crtdbg.h>
#endif

static char s_logPath[GAME_MAX_PATH];
static char s_title[64];
static SDL_Window* s_pWindow;
// what the code said before it raised the error, empty for a fault
static char s_reason[512];
static char s_reasonUtf8[1024];

static void SDLCALL MinimizeWindow(void*)
{
    SDL_SetWindowRelativeMouseMode(s_pWindow, false);
    SDL_ShowCursor();
    SDL_MinimizeWindow(s_pWindow);
}

void ExceptionsMinimizeWindow()
{
    if (!s_pWindow)
        return;
    // another thread doesn't wait for the main one, it may be stuck waiting for that thread
    if (SDL_IsMainThread())
        MinimizeWindow(NULL);
    else
        SDL_RunOnMainThread(MinimizeWindow, NULL, false);
}

static void OnCrashReported(const char* cause, const char* location)
{
    // straight to the file: the console's lock may be held by the thread that crashed
    if (FILE* file = fopen(s_logPath, "a"))
    {
        if (s_reason[0])
            fprintf(file, "! the game crashed: %s (%s) at %s\n", s_reasonUtf8, cause, location);
        else
            fprintf(file, "! the game crashed: %s at %s\n", cause, location);
        fclose(file);
    }

    ExceptionsMinimizeWindow();
    if (ShowCrashReport(s_title, s_reason))
        return;

    char message[2048];
    snprintf(message, sizeof(message), "The game crashed.\n\n%s%sCause: %s\nWhere: %s\n\nThe report is at the end of %s", s_reason, s_reason[0] ? "\n" : "", cause, location,
             s_logPath);
    ShowMessageBox(s_title, message, MESSAGEBOX_ERROR);
}

void FatalError(const char* format, ...)
{
    // the first one's text stays, a second error on the way out doesn't replace it
    if (!s_reason[0])
    {
        va_list args;
        va_start(args, format);
        vsnprintf(s_reason, sizeof(s_reason), format, args);
        va_end(args);
        SystemToUtf8(s_reason, s_reasonUtf8, sizeof(s_reasonUtf8));
    }
    RaiseFatalError();
}

void CheckFailed(const char* expression, const char* file, int line, const char* format, ...)
{
    // from the source folder on, what's before it is the building computer's
    for (const char* p = file; (p = strstr(p, "source")) != NULL; p++)
    {
        if (p[6] == '\\' || p[6] == '/')
            file = p;
    }

    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    FatalError("check failed: %s, %s:%d%s%s", expression, file, line, text[0] ? ": " : "", text);
}

static void OnTerminate()
{
    if (std::exception_ptr pending = std::current_exception())
    {
        try
        {
            std::rethrow_exception(pending);
        }
        catch (const std::exception& e)
        {
            FatalError("unhandled c++ exception: %s", e.what());
        }
        catch (...)
        {
            FatalError("unhandled c++ exception");
        }
    }
    FatalError("std::terminate was called");
}

#if defined(PLATFORM_WINDOWS)
static void OnAbort(int)
{
    FatalError("abort was called");
}

static void OnPureCall()
{
    FatalError("pure virtual function call");
}

static void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
{
    FatalError("invalid argument to a c runtime function");
}

#if defined(DEBUG_BUILD)
// the debug crt's own window (abort, retry, ignore) comes up ahead of the handlers above
static int OnCrtReport(int type, char*, int*)
{
    if (type != _CRT_WARN)
        ExceptionsMinimizeWindow();
    return 0;
}

// assert's, in place of the crt's: its window goes through the report hook too
static void __cdecl OnAssert(const wchar_t* message, const wchar_t* file, unsigned line)
{
    if (_CrtDbgReportW(_CRT_ASSERT, file, (int)line, NULL, L"%ls", message) == 1)
        __debugbreak();
}
#elif defined(MIXED_BUILD)
// librw's assert, a report as ASSERT's in place of the crt's window
static void __cdecl OnAssert(const wchar_t* message, const wchar_t* file, unsigned line)
{
    FatalError("assert failed: %ls, %ls:%u", message, file, line);
}
#endif

#if defined(DEBUG_BUILD) || defined(MIXED_BUILD)
#if defined(_DLL)
// the runtime is a dll with its own: it's called through this pointer, which the linker would drop as unused
#pragma comment(linker, "/include:__imp__wassert")
extern "C" void(__cdecl* __imp__wassert)(const wchar_t*, const wchar_t*, unsigned) = OnAssert;
#else
extern "C" void __cdecl _wassert(const wchar_t* message, const wchar_t* file, unsigned line)
{
    OnAssert(message, file, line);
}
#endif
#endif
#endif

void ExceptionsSetWindow(SDL_Window* window)
{
    s_pWindow = window;
}

void ExceptionsInstall(const char* path, const char* title)
{
    snprintf(s_logPath, sizeof(s_logPath), "%s", path);
    snprintf(s_title, sizeof(s_title), "%s", title);
    InstallCrashHandler(s_logPath, OnCrashReported);
    std::set_terminate(OnTerminate);
#if defined(PLATFORM_WINDOWS)
    // the crt's own abort message and error reporting give way to the report
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    signal(SIGABRT, OnAbort);
    _set_purecall_handler(OnPureCall);
    _set_invalid_parameter_handler(OnInvalidParameter);
#if defined(DEBUG_BUILD)
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, OnCrtReport);
#endif
#endif
}
