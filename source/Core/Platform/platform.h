// what the game needs from the system. windows.cpp has it for windows, posix.cpp with linux.cpp or macos.cpp for the
// others: only the built system's files are compiled
#pragma once

#include "common.h"

#include <stdint.h>

#include <stddef.h>
#include <stdio.h>

uint32_t GetWheelScrollLines();            // lines the mouse wheel scrolls a notch (the system setting where there is one)

enum eMessageBox
{
    MESSAGEBOX_ERROR,
    MESSAGEBOX_WARNING,
    MESSAGEBOX_INFORMATION,
};

const char* GetSystemCharset();            // the system's ansi charset (an iconv name), what the game's own texts (message boxes, the window title) are in

void ShowMessageBox(const char* title, const char* text, eMessageBox type);            // text is in the system's charset (see GetSystemCharset)

#define GAME_MAX_PATH 260                        // the game's path buffers, windows' MAX_PATH
bool MakeDirectory(const char* path);            // with its parents; true if it exists afterwards
bool GetWorkingDirectory(char* buffer, size_t size);
bool SetWorkingDirectory(const char* path);
// the separator the game's paths are built with
#if defined(PLATFORM_WINDOWS)
#define PATH_SEPARATOR '\\'
#define PATH_SEPARATOR_STRING "\\"
#else
#define PATH_SEPARATOR '/'
#define PATH_SEPARATOR_STRING "/"
#endif
// where the user's files go: the documents folder on windows (the original's "My Documents"), ~/Library/Application Support
// on macos, $XDG_DATA_HOME or ~/.local/share elsewhere; without a trailing separator, false if there is none
bool GetUserDataDirectory(char* buffer, size_t size);

// the game names its files as windows' file system takes them: with backslashes, in any case. Off windows a game
// path's backslashes become slashes and each part that isn't there as written is looked up case-insensitively in its
// directory (the lookups are cached); a part with no match stays as written, so a file being made keeps its name. On
// windows nothing changes

#define MAX_RESOLVED_PATH 1024
// the path to open for a game path: path itself on windows, else buffer (path again if it doesn't fit)
const char* ResolveGamePath(const char* path, char* buffer, size_t size);
FILE* GameFOpen(const char* path, const char* mode);            // fopen of a game path
// a read only stdio file over size bytes of data, which has to outlive it: fmemopen's off windows, a temporary file
// deleted on close on windows (its c library has no fmemopen). text reads as fopen's "r" does, translating crlf on
// windows. NULL on failure
FILE* MemFOpen(const void* data, size_t size, bool text);

// windows' language ids (primary | sub << 10) of the system, the user and the keyboard layout. Off windows all three are
// the locale's, in windows' numbers for the languages the game knows, else english
void GetLanguageIds(uint16_t* system, uint16_t* user, uint16_t* keyboard);

// a folder's entries as FindFirstFileA gives them, names in the system's charset
struct Directory;
struct DirectoryEntry
{
    char name[GAME_MAX_PATH];
    bool isDirectory;
    uint64_t size;                 // bytes, 0 for a folder
    uint64_t writeTime;            // last write, in the system's units (only to compare)
};
Directory* OpenDirectory(const char* path);                                 // NULL if the folder can't be read
bool ReadDirectory(Directory* directory, DirectoryEntry* entry);            // false when there are no more entries
void CloseDirectory(Directory* directory);

enum ePathType
{
    PATH_NONE,
    PATH_FILE,
    PATH_DIRECTORY,
};
ePathType GetPathType(const char* path);            // what a path names, links followed (GetFileAttributesA's directory bit)
inline bool PathExists(const char* path)
{
    return GetPathType(path) != PATH_NONE;
}
bool GetFileInfo(const char* path, uint64_t* size, uint64_t* writeTime);            // a file's size and last write as ReadDirectory gives them, false if it isn't there

// a folder's changes, its subfolders' included: ReadDirectoryChangesW on windows, inotify on linux, fsevents on
// macos. Files and folders coming, going, renamed or written are reported; a folder's own times aren't
struct DirectoryWatcher;
enum eWatchResult
{
    WATCH_TIMEOUT,            // nothing came in time (or the wait was interrupted)
    WATCH_CHANGES,            // the callback had them
    WATCH_STOPPED,            // StopDirectoryWatcher was called
    WATCH_FAILED,             // the folder can't be watched any more (it went)
};
// relPath is in the system's charset with '/' separators; NULL when there were too many changes to tell (anything
// may have changed)
typedef void (*DirectoryChangeCallback)(void* userdata, const char* relPath);
DirectoryWatcher* OpenDirectoryWatcher(const char* path);            // NULL if the folder can't be watched
// waits up to timeoutMs (-1 without a limit) for changes, passing each to callback; one thread waits
eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata);
void StopDirectoryWatcher(DirectoryWatcher* watcher);            // from any thread: the wait returns WATCH_STOPPED, now and from then on
void CloseDirectoryWatcher(DirectoryWatcher* watcher);

void SetCommandLineArgs(int argc, char** argv);            // main's arguments, off windows (windows takes them from its wide command line)
char** GetCommandLineArgs(int* argc);                      // the command line's arguments in utf-8, argv[0] included, kept for the process's life; NULL if there are none
bool AcquireSingleInstance(const char* name);              // single instance: false if another copy of the game holds name, this one holds it too from now on
bool AcquireName(const char* name);                        // this process's until it ends: false if another one has name
#if defined(PLATFORM_MACOS)
void SetAppDefaults();            // before sdl starts: no accents menu on held keys, no app nap
#endif

// a path in an environment variable of this process, for the libraries that read one. One the user set stays
void SetPathVariable(const char* name, const char* path);

int32_t GetNumPhysicalCores();                          // the processor's cores this process can run on, not counting a core's second thread; at least 1
void SetCurrentThreadName(const char* name);            // the calling thread's, for the debugger and the profiler

// the process's memory in bytes: its committed private memory and its resident set (what is in ram); false if unknown
bool GetProcessMemory(uint64_t* committed, uint64_t* resident);
size_t GetMemoryBlockSize(void* memory);                             // how much malloc gave for a block of its
bool ReserveAddressSpace(uintptr_t address, size_t size);            // address space at exactly address that nothing else gets, never backed. False if any of it is taken
bool IsMemoryReadable(const void* memory, size_t size);              // whether size bytes at memory can be read without a fault

// sampfuncs' exception handler: a crash appends its cause, the registers, the stack and the modules to path, calls
// proc with the cause and the faulting address (function and line where the symbols are), then goes on as it would
// have (windows' error reporting, the signal's default). Not on every platform
typedef void (*CrashReportProc)(const char* cause, const char* location);
void InstallCrashHandler(const char* path, CrashReportProc proc);
// from a CrashReportProc: a window with the report to look through and save, reason is the code's own words on the error
// or empty. False where there's none, then a message box is to do
bool ShowCrashReport(const char* title, const char* reason);
[[noreturn]] void RaiseFatalError();                         // a fatal error the code found itself (abort, std::terminate, a pure virtual call), reported as a crash
bool RunGuarded(void (*proc)(void*), void* data);            // runs proc, false if it faulted on a bad pointer (it's left where it was, the crash handler isn't called)
bool DebuggerAttached();
void DebugOutput(const char* text);            // debug output: the debugger's on windows (OutputDebugStringA), stderr elsewhere. Text in the system's charset
// windows' OutputDebugString: proc gets each string, then the debugger does as it would have. NULL stops it, not on
// every platform
typedef void (*DebugOutputProc)(const char* text, size_t length);
void SetDebugOutputHandler(DebugOutputProc proc);

#if defined(PLATFORM_POSIX)
const char* CrashProcessName();                                   // what posix.cpp's crash report takes from linux.cpp or macos.cpp, userContext is the signal handler's
const void* CrashInstruction(const void* userContext);            // where it crashed, NULL if unknown
void CrashWriteRegisters(FILE* file, const void* userContext);
void CrashWriteModules(FILE* file);
#endif
