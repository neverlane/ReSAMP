// what the game needs from the system. windows.cpp has it for windows, posix.cpp with linux.cpp or macos.cpp for the
// others: only the built system's files are compiled
#pragma once

#include "common.h"

#include <stdint.h>

#include <stddef.h>
#include <stdio.h>

// lines the mouse wheel scrolls a notch (the system setting where there is one)
uint32_t GetWheelScrollLines();

// message boxes

enum eMessageBox
{
    MESSAGEBOX_ERROR,
    MESSAGEBOX_WARNING,
    MESSAGEBOX_INFORMATION,
};

// the system's ansi charset (an iconv name), what the game's own texts (message boxes, the window title) are in
const char* GetSystemCharset();

// text is in the system's charset (see GetSystemCharset)
void ShowMessageBox(const char* title, const char* text, eMessageBox type);

// files and paths

// the game's path buffers, windows' MAX_PATH
#define GAME_MAX_PATH 260
// with its parents; true if it exists afterwards
bool MakeDirectory(const char* path);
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

// a buffer for a path ResolveGamePath makes
#define MAX_RESOLVED_PATH 1024
// the path to open for a game path: path itself on windows, else buffer (path again if it doesn't fit)
const char* ResolveGamePath(const char* path, char* buffer, size_t size);
// fopen of a game path
FILE* GameFOpen(const char* path, const char* mode);
// a read only stdio file over size bytes of data, which has to outlive it: fmemopen's off windows, a temporary file
// deleted on close on windows (its c library has no fmemopen). text reads as fopen's "r" does, translating crlf on
// windows. NULL on failure
FILE* MemFOpen(const void* data, size_t size, bool text);

// the system

// windows' language ids (primary | sub << 10) of the system, the user and the keyboard layout. Off windows all three are
// the locale's, in windows' numbers for the languages the game knows, else english
void GetLanguageIds(uint16_t* system, uint16_t* user, uint16_t* keyboard);

// folders

// a folder's entries as FindFirstFileA gives them, names in the system's charset
struct Directory;
struct DirectoryEntry
{
    char name[GAME_MAX_PATH];
    bool isDirectory;
    uint64_t size;      // bytes, 0 for a folder
    uint64_t writeTime; // last write, in the system's units (only to compare)
};
// NULL if the folder can't be read
Directory* OpenDirectory(const char* path);
// false when there are no more entries
bool ReadDirectory(Directory* directory, DirectoryEntry* entry);
void CloseDirectory(Directory* directory);

enum ePathType
{
    PATH_NONE,
    PATH_FILE,
    PATH_DIRECTORY,
};
// what a path names, links followed (GetFileAttributesA's directory bit)
ePathType GetPathType(const char* path);
inline bool PathExists(const char* path)
{
    return GetPathType(path) != PATH_NONE;
}
// a file's size and last write as ReadDirectory gives them, false if it isn't there
bool GetFileInfo(const char* path, uint64_t* size, uint64_t* writeTime);

// a folder's changes, its subfolders' included: ReadDirectoryChangesW on windows, inotify on linux, fsevents on
// macos. Files and folders coming, going, renamed or written are reported; a folder's own times aren't
struct DirectoryWatcher;
enum eWatchResult
{
    WATCH_TIMEOUT, // nothing came in time (or the wait was interrupted)
    WATCH_CHANGES, // the callback had them
    WATCH_STOPPED, // StopDirectoryWatcher was called
    WATCH_FAILED,  // the folder can't be watched any more (it went)
};
// relPath is in the system's charset with '/' separators; NULL when there were too many changes to tell (anything
// may have changed)
typedef void (*DirectoryChangeCallback)(void* userdata, const char* relPath);
// NULL if the folder can't be watched
DirectoryWatcher* OpenDirectoryWatcher(const char* path);
// waits up to timeoutMs (-1 without a limit) for changes, passing each to callback; one thread waits
eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata);
// from any thread: the wait returns WATCH_STOPPED, now and from then on
void StopDirectoryWatcher(DirectoryWatcher* watcher);
// once nothing waits any more
void CloseDirectoryWatcher(DirectoryWatcher* watcher);

// the process

// main's arguments, off windows (windows takes them from its wide command line)
void SetCommandLineArgs(int argc, char** argv);
// the command line's arguments in utf-8, argv[0] included, kept for the process's life; NULL if there are none
char** GetCommandLineArgs(int* argc);
// single instance: false if another copy of the game holds name
bool AcquireSingleInstance(const char* name);
#if defined(PLATFORM_MACOS)
// before sdl starts: no accents menu on held keys, no app nap
void SetAppDefaults();
#endif

// memory

// the process's memory in bytes: its committed private memory and its resident set (what is in ram); false if unknown
bool GetProcessMemory(uint64_t* committed, uint64_t* resident);
// address space at exactly address that nothing else gets, never backed. False if any of it is taken
bool ReserveAddressSpace(uintptr_t address, size_t size);
// whether size bytes at memory can be read without a fault
bool IsMemoryReadable(const void* memory, size_t size);

// crashes and debugging

// sampfuncs' exception handler: a crash appends its cause, the registers, the stack and the modules to path, calls
// proc with the cause and the faulting address (function and line where the symbols are), then goes on as it would
// have (windows' error reporting, the signal's default). Not on every platform
typedef void (*CrashReportProc)(const char* cause, const char* location);
void InstallCrashHandler(const char* path, CrashReportProc proc);
// a fatal error the code found itself (abort, std::terminate, a pure virtual call), reported as a crash
[[noreturn]] void RaiseFatalError();
// runs proc, false if it faulted on a bad pointer (it's left where it was, the crash handler isn't called)
bool RunGuarded(void (*proc)(void*), void* data);
bool DebuggerAttached();
// debug output: the debugger's on windows (OutputDebugStringA), stderr elsewhere. Text in the system's charset
void DebugOutput(const char* text);
// windows' OutputDebugString: proc gets each string, then the debugger does as it would have. NULL stops it, not on
// every platform
typedef void (*DebugOutputProc)(const char* text, size_t length);
void SetDebugOutputHandler(DebugOutputProc proc);

#if defined(PLATFORM_POSIX)
// what posix.cpp's crash report takes from linux.cpp or macos.cpp, userContext is the signal handler's
const char* CrashProcessName();
// where it crashed, NULL if unknown
const void* CrashInstruction(const void* userContext);
void CrashWriteRegisters(FILE* file, const void* userContext);
void CrashWriteModules(FILE* file);
#endif
