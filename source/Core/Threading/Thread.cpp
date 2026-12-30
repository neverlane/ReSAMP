#include "Thread.h"

#include "../Platform/platform.h"

#include <SDL3/SDL.h>

void CThread::Begin(const char* szName, eThreadPriority priority)
{
    SetCurrentThreadName(szName);
    if (priority == THREADPRIORITY_LOW)
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
}
