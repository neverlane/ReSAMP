// the platform layer's code every system shares, on sdl
#include "platform.h"

#include "../Text/charset.h"
#include "internal.h"

#include <SDL3/SDL.h>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <libgen.h>
#endif

#include <stdio.h>
#include <string.h>
#include <string>

// GetTickCount counts from boot, sdl from its start; an hour on top keeps tests like `now - last > n`
// against a zero-initialised last true from the start, as they are with the system's uptime
#define TICK_COUNT_BASE 3600000u

uint32_t TickCount()
{
    return (uint32_t)SDL_GetTicks() + TICK_COUNT_BASE;
}

void ShowMessageBox(const char* title, const char* text, eMessageBox type)
{
    char utf8Title[512];
    char utf8Text[4096];
    SDL_MessageBoxFlags flags = SDL_MESSAGEBOX_INFORMATION;

    if (type == MESSAGEBOX_ERROR)
        flags = SDL_MESSAGEBOX_ERROR;
    else if (type == MESSAGEBOX_WARNING)
        flags = SDL_MESSAGEBOX_WARNING;
    ConvertCharset(GetSystemCharset(), "UTF-8", title, utf8Title, sizeof(utf8Title));
    ConvertCharset(GetSystemCharset(), "UTF-8", text, utf8Text, sizeof(utf8Text));
    // no MB_TOPMOST | MB_TASKMODAL, sdl's boxes are modal to the calling thread
    SDL_ShowSimpleMessageBox(flags, utf8Title, utf8Text, NULL);
}

bool PathExists(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    char utf8[1024];
    path = ResolveGamePath(path, resolved, sizeof(resolved));
    if (!SystemToUtf8(path, utf8, sizeof(utf8)))
        return false;
    return SDL_GetPathInfo(utf8, NULL);
}

bool MakeDirectory(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    char utf8[1024];
    path = ResolveGamePath(path, resolved, sizeof(resolved));
    if (!SystemToUtf8(path, utf8, sizeof(utf8)))
        return false;
    // sdl's creates the parents as well, the game makes each level itself
    return SDL_CreateDirectory(utf8);
}

bool GetWorkingDirectory(char* buffer, size_t size)
{
#ifdef __APPLE__
    uint32_t length = 0;
    _NSGetExecutablePath(NULL, &length);
    std::string executable(length, '\0');
    if (_NSGetExecutablePath(executable.data(), &length) == 0)
    {
        char* directory = dirname(executable.data());
        if (directory && SDL_strlcpy(buffer, directory, size) < size)
            return true;
    }
#endif
    char* current = SDL_GetCurrentDirectory();
    bool result = false;
    if (current)
    {
        result = Utf8ToSystem(current, buffer, (int)size);
        SDL_free(current);
        size_t length = result ? strlen(buffer) : 0;
        // GetCurrentDirectory's has no trailing separator, sdl's has
        while (length > 3 && (buffer[length - 1] == '\\' || buffer[length - 1] == '/'))
            buffer[--length] = '\0';
    }
    return result;
}

FILE* GameFOpen(const char* path, const char* mode)
{
    char resolved[MAX_RESOLVED_PATH];
    return fopen(ResolveGamePath(path, resolved, sizeof(resolved)), mode);
}

wchar_t* GetClipboardTextWide()
{
    if (!SDL_HasClipboardText())
        return NULL;
    char* utf8 = SDL_GetClipboardText();
    if (!utf8)
        return NULL;
    wchar_t* wide = (wchar_t*)SDL_iconv_string("WCHAR_T", "UTF-8", utf8, strlen(utf8) + 1);
    SDL_free(utf8);
    return wide;
}

bool SetClipboardTextWide(const wchar_t* text, size_t length)
{
    char* utf8 = SDL_iconv_string("UTF-8", "WCHAR_T", (const char*)text, length * sizeof(wchar_t));
    if (!utf8)
        return false;
    bool result = SDL_SetClipboardText(utf8);
    SDL_free(utf8);
    return result;
}

void RequestQuit()
{
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&event);
}
