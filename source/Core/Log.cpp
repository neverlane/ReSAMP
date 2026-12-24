#include "Log.h"

#include <SDL3/SDL_time.h>
#include <atomic>
#include <mutex>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const size_t LOG_MAX_TEXT = 4096;
static const size_t COLOUR_TAG_LENGTH = 8;

static std::mutex s_mutex;
static FILE* s_pFile;
static LogListener s_pListener;
static std::atomic<bool> s_bDebug;

void CLog::Open(const char* path, bool bNew)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_pFile)
        return;
    // emptied, then written in append mode: every line goes to the end, after what the crash report wrote meanwhile
    if (bNew)
    {
        if (FILE* file = fopen(path, "w"))
            fclose(file);
    }
    s_pFile = fopen(path, "a");
}

void CLog::Close()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_pFile)
    {
        fclose(s_pFile);
        s_pFile = NULL;
    }
}

void CLog::SetListener(LogListener listener)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    s_pListener = listener;
}

static inline bool IsColourTag(const char* text)
{
    return text[0] == '{' && strspn(text + 1, "0123456789abcdefABCDEF") == COLOUR_TAG_LENGTH - 2 && text[COLOUR_TAG_LENGTH - 1] == '}';
}

static void WriteLine(const char* line)
{
    char plain[LOG_MAX_TEXT];
    size_t length = 0;
    while (*line)
    {
        if (IsColourTag(line))
            line += COLOUR_TAG_LENGTH;
        else
            plain[length++] = *line++;
    }
    plain[length] = '\0';

    SDL_DateTime date;
    SDL_Time now = 0;
    SDL_GetCurrentTime(&now);
    if (!SDL_TimeToDateTime(now, &date, true))
        memset(&date, 0, sizeof(date));
    fprintf(s_pFile, "[%02d:%02d:%02d] %s\n", date.hour, date.minute, date.second, plain);
    fflush(s_pFile);
}

void CLog::Print(const char* format, ...)
{
    char buffer[LOG_MAX_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    std::lock_guard<std::mutex> lock(s_mutex);
    char* line = buffer;
    while (line)
    {
        char* newLine = strchr(line, '\n');
        if (newLine)
            *newLine++ = '\0';
        if (s_pFile)
            WriteLine(line);
        if (s_pListener)
            s_pListener(line);
        line = newLine;
    }
}

void CLog::SetDebug(bool bDebug)
{
    s_bDebug = bDebug;
}

bool CLog::IsDebug()
{
    return s_bDebug;
}
