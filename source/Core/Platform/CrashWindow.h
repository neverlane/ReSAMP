#pragma once

#include "common.h"

// bugtrap's crash window, windows only: what crashed, the registers and the stack, a zip with the minidump, the report
// and the log, which is saved into crashes next to the log too

#if !defined(COMPILER_MINGW)
void InitCrashWindow();            // before the game's own handler is installed
// from the exception filter, waits until it's closed. reason is what the code said before it raised the error, texts in the
// system's charset. False if it can't be shown
bool ShowCrashWindow(struct _EXCEPTION_POINTERS* pointers, const char* title, const char* reason, const char* logPath);
#else
// a mingw build has no bugtrap: the log is written, and the plain message box is shown
inline void InitCrashWindow() {}
inline bool ShowCrashWindow(struct _EXCEPTION_POINTERS*, const char*, const char*, const char*)
{
    return false;
}
#endif
