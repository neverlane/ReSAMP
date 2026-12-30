#include <windows.h>

#include "../Charset.h"
#include "../_crt_extensions.h"
#include "CrashWindow.h"
#include "platform.h"

#include <SDL3/SDL.h>
// psapi.h and shellapi.h need windows.h first
#include <fcntl.h>
#include <io.h>
#include <malloc.h>
#include <shellapi.h>

#include <psapi.h>
#include <stdio.h>
#include <string.h>
#include <tlhelp32.h>
#include <vector>
// after windows.h
#include <dbghelp.h>

#pragma comment(lib, "psapi.lib")

uint32_t GetWheelScrollLines()
{
    UINT lines = 3;
    SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    return lines;
}

const char* GetSystemCharset()
{
    static char charset[64];

    if (charset[0])
        return charset;
    UINT codepage = GetACP();
    if (codepage == CP_UTF8)
        StrCopy(charset, "UTF-8");
    else
        snprintf(charset, sizeof(charset), "CP%u", codepage);
    if (!charset[0] || !CharsetExists(charset))
        StrCopy(charset, "WINDOWS-1252");
    return charset;
}

int32_t GetNumPhysicalCores()
{
    DWORD size = 0;
    GetLogicalProcessorInformation(NULL, &size);
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> infos(size / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if (infos.empty() || !GetLogicalProcessorInformation(infos.data(), &size))
        return SDL_GetNumLogicalCPUCores();

    DWORD_PTR processMask, systemMask;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask) || !processMask)
        processMask = ~(DWORD_PTR)0;
    int32_t cores = 0;
    for (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION& info : infos)
    {
        if (info.Relationship == RelationProcessorCore && (info.ProcessorMask & processMask))
            cores++;
    }
    return cores > 0 ? cores : 1;
}

void SetCurrentThreadName(const char* name)
{
    typedef HRESULT(WINAPI * SetThreadDescriptionProc)(HANDLE, PCWSTR);
    static SetThreadDescriptionProc proc = (SetThreadDescriptionProc)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription");
    WCHAR wide[64];
    if (proc && MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64))
        proc(GetCurrentThread(), wide);
}

void DebugOutput(const char* text)
{
    OutputDebugStringA(text);
}

void ShowMessageBox(const char* title, const char* text, eMessageBox type)
{
    UINT icon = MB_ICONINFORMATION;
    if (type == MESSAGEBOX_ERROR)
        icon = MB_ICONERROR;
    else if (type == MESSAGEBOX_WARNING)
        icon = MB_ICONWARNING;
    // the game may still hold the cursor in its window
    ClipCursor(NULL);
    MessageBoxA(NULL, text, title, MB_OK | icon | MB_TOPMOST | MB_TASKMODAL | MB_SETFOREGROUND);
}

// a path to the ansi codepage, false if it doesn't fit or has characters it lacks: the ansi apis couldn't open it
static bool WideToAnsiPath(const WCHAR* wide, char* out, size_t size)
{
    BOOL lossy = FALSE;
    return WideCharToMultiByte(CP_ACP, 0, wide, -1, out, (int)size, NULL, &lossy) != 0 && !lossy;
}

bool GetWorkingDirectory(char* buffer, size_t size)
{
    WCHAR wide[GAME_MAX_PATH * 2];
    DWORD length = GetCurrentDirectoryW(GAME_MAX_PATH * 2, wide);
    return length != 0 && length < GAME_MAX_PATH * 2 && WideToAnsiPath(wide, buffer, size);
}

bool MakeDirectory(const char* path)
{
    if (CreateDirectoryA(path, NULL))
        return true;
    if (GetLastError() == ERROR_PATH_NOT_FOUND)
    {
        char parent[GAME_MAX_PATH];
        size_t length = StrCopy(parent, path);
        while (length > 0 && (parent[length - 1] == '\\' || parent[length - 1] == '/'))
            length--;
        while (length > 0 && parent[length - 1] != '\\' && parent[length - 1] != '/')
            length--;
        // a lone name or a drive has none
        if (length <= 1)
            return false;
        parent[length - 1] = '\0';
        return MakeDirectory(parent) && CreateDirectoryA(path, NULL);
    }
    return GetPathType(path) == PATH_DIRECTORY;
}

bool SetWorkingDirectory(const char* path)
{
    return SetCurrentDirectoryA(path) != 0;
}

bool AcquireSingleInstance(const char* name)
{
    // a named event, as the original: it lives as long as the process
    CreateEventA(NULL, FALSE, TRUE, name);
    return GetLastError() != ERROR_ALREADY_EXISTS;
}

bool AcquireName(const char* name)
{
    HANDLE event = CreateEventA(NULL, FALSE, TRUE, name);
    if (GetLastError() != ERROR_ALREADY_EXISTS)
        return true;
    CloseHandle(event);
    return false;
}

bool GetUserDataDirectory(char* buffer, size_t size)
{
    const char* folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    WCHAR wide[GAME_MAX_PATH * 2];
    if (!folder || size == 0 || !MultiByteToWideChar(CP_UTF8, 0, folder, -1, wide, GAME_MAX_PATH * 2) || !WideToAnsiPath(wide, buffer, size))
        return false;
    size_t length = strlen(buffer);
    while (length > 0 && (buffer[length - 1] == '\\' || buffer[length - 1] == '/'))
        buffer[--length] = '\0';
    return length > 0;
}

const char* ResolveGamePath(const char* path, char* buffer, size_t size)
{
    (void)buffer;
    (void)size;
    return path;
}

FILE* GameFOpen(const char* path, const char* mode)
{
    return fopen(path, mode);
}

FILE* MemFOpen(const void* data, size_t size, bool text)
{
    // tmpfile's file is deleted when it's closed
    FILE* file = tmpfile();
    if (file == NULL)
        return NULL;
    if ((size != 0 && fwrite(data, 1, size, file) != size) || fflush(file) != 0)
    {
        fclose(file);
        return NULL;
    }
    rewind(file);
    if (text)
        _setmode(_fileno(file), _O_TEXT);
    return file;
}

bool DebuggerAttached()
{
    return IsDebuggerPresent() != FALSE;
}

void GetLanguageIds(uint16_t* system, uint16_t* user, uint16_t* keyboard)
{
    *system = LANGIDFROMLCID(GetSystemDefaultLCID());
    *user = LANGIDFROMLCID(GetUserDefaultLCID());
    *keyboard = LOWORD((DWORD_PTR)GetKeyboardLayout(0));
}

struct Directory
{
    HANDLE find;
    WIN32_FIND_DATAA data;
    bool first;
};

Directory* OpenDirectory(const char* path)
{
    char search[GAME_MAX_PATH * 2];
    snprintf(search, sizeof(search), "%s\\*.*", path);
    Directory* directory = new Directory;
    directory->find = FindFirstFileA(search, &directory->data);
    if (directory->find == INVALID_HANDLE_VALUE)
    {
        delete directory;
        return NULL;
    }
    directory->first = true;
    return directory;
}

bool ReadDirectory(Directory* directory, DirectoryEntry* entry)
{
    if (!directory->first && !FindNextFileA(directory->find, &directory->data))
        return false;
    directory->first = false;
    StrCopy(entry->name, directory->data.cFileName);
    entry->isDirectory = (directory->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    entry->size = entry->isDirectory ? 0 : ((uint64_t)directory->data.nFileSizeHigh << 32) | directory->data.nFileSizeLow;
    entry->writeTime = ((uint64_t)directory->data.ftLastWriteTime.dwHighDateTime << 32) | directory->data.ftLastWriteTime.dwLowDateTime;
    return true;
}

void CloseDirectory(Directory* directory)
{
    FindClose(directory->find);
    delete directory;
}

ePathType GetPathType(const char* path)
{
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return PATH_NONE;
    return (attributes & FILE_ATTRIBUTE_DIRECTORY) ? PATH_DIRECTORY : PATH_FILE;
}

bool GetFileInfo(const char* path, uint64_t* size, uint64_t* writeTime)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data))
        return false;
    *size = ((uint64_t)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    *writeTime = ((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
    return true;
}

struct DirectoryWatcher
{
    HANDLE directory;
    HANDLE stop;            // manual reset: once set, every wait stops
    OVERLAPPED overlapped;
    bool reading;
    wchar_t path[GAME_MAX_PATH * 2];
    size_t pathLength;
    // FILE_NOTIFY_INFORMATION records, dword aligned; 64 kb at most for a folder on the network
    DWORD changes[16384];
};

static const DWORD WATCH_FILTER =
    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION;

DirectoryWatcher* OpenDirectoryWatcher(const char* path)
{
    DirectoryWatcher* watcher = new DirectoryWatcher;
    memset(&watcher->overlapped, 0, sizeof(watcher->overlapped));
    watcher->reading = false;
    int length = MultiByteToWideChar(CP_ACP, 0, path, -1, watcher->path, GAME_MAX_PATH * 2);
    watcher->pathLength = length > 0 ? (size_t)length - 1 : 0;
    watcher->directory = CreateFileA(path, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                     FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
    watcher->stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    watcher->overlapped.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (length <= 0 || watcher->directory == INVALID_HANDLE_VALUE || !watcher->stop || !watcher->overlapped.hEvent)
    {
        CloseDirectoryWatcher(watcher);
        return NULL;
    }
    return watcher;
}

// a folder's FILE_ACTION_MODIFIED is its times changing with its entries, which come themselves
static bool IsFolderModified(const DirectoryWatcher* watcher, const FILE_NOTIFY_INFORMATION* info)
{
    if (info->Action != FILE_ACTION_MODIFIED)
        return false;
    wchar_t full[GAME_MAX_PATH * 4];
    size_t nameLength = info->FileNameLength / sizeof(WCHAR);
    if (watcher->pathLength + 1 + nameLength >= sizeof(full) / sizeof(full[0]))
        return false;
    memcpy(full, watcher->path, watcher->pathLength * sizeof(wchar_t));
    full[watcher->pathLength] = L'\\';
    memcpy(full + watcher->pathLength + 1, info->FileName, nameLength * sizeof(wchar_t));
    full[watcher->pathLength + 1 + nameLength] = L'\0';
    DWORD attributes = GetFileAttributesW(full);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata)
{
    if (WaitForSingleObject(watcher->stop, 0) == WAIT_OBJECT_0)
        return WATCH_STOPPED;
    // the system keeps what changes between two reads
    if (!watcher->reading)
    {
        DWORD unused = 0;
        ResetEvent(watcher->overlapped.hEvent);
        if (!ReadDirectoryChangesW(watcher->directory, watcher->changes, sizeof(watcher->changes), TRUE, WATCH_FILTER, &unused, &watcher->overlapped, NULL))
            return WATCH_FAILED;
        watcher->reading = true;
    }

    // the stop first, it wins over changes
    HANDLE handles[2] = {watcher->stop, watcher->overlapped.hEvent};
    DWORD waited = WaitForMultipleObjects(2, handles, FALSE, timeoutMs < 0 ? INFINITE : (DWORD)timeoutMs);
    if (waited == WAIT_TIMEOUT)
        return WATCH_TIMEOUT;
    if (waited == WAIT_OBJECT_0)
        return WATCH_STOPPED;
    if (waited != WAIT_OBJECT_0 + 1)
        return WATCH_FAILED;

    DWORD bytes = 0;
    BOOL completed = GetOverlappedResult(watcher->directory, &watcher->overlapped, &bytes, FALSE);
    watcher->reading = false;
    if (!completed)
    {
        if (GetLastError() != ERROR_NOTIFY_ENUM_DIR)
            return WATCH_FAILED;
        bytes = 0;
    }
    // more than the buffer holds
    if (bytes == 0)
    {
        callback(userdata, NULL);
        return WATCH_CHANGES;
    }

    const BYTE* record = (const BYTE*)watcher->changes;
    for (;;)
    {
        const FILE_NOTIFY_INFORMATION* info = (const FILE_NOTIFY_INFORMATION*)record;
        if (!IsFolderModified(watcher, info))
        {
            char name[GAME_MAX_PATH * 4];
            int length = WideCharToMultiByte(CP_ACP, 0, info->FileName, (int)(info->FileNameLength / sizeof(WCHAR)), name, (int)sizeof(name) - 1, NULL, NULL);
            if (length > 0)
            {
                name[length] = '\0';
                for (char* c = name; *c; c++)
                {
                    if (*c == '\\')
                        *c = '/';
                }
                callback(userdata, name);
            }
            else
                callback(userdata, NULL);
        }
        if (!info->NextEntryOffset)
            break;
        record += info->NextEntryOffset;
    }
    return WATCH_CHANGES;
}

void StopDirectoryWatcher(DirectoryWatcher* watcher)
{
    SetEvent(watcher->stop);
}

void CloseDirectoryWatcher(DirectoryWatcher* watcher)
{
    if (watcher->reading)
    {
        // the read writes into the watcher until it's cancelled
        DWORD bytes = 0;
        CancelIoEx(watcher->directory, &watcher->overlapped);
        GetOverlappedResult(watcher->directory, &watcher->overlapped, &bytes, TRUE);
    }
    if (watcher->directory != INVALID_HANDLE_VALUE)
        CloseHandle(watcher->directory);
    if (watcher->overlapped.hEvent)
        CloseHandle(watcher->overlapped.hEvent);
    if (watcher->stop)
        CloseHandle(watcher->stop);
    delete watcher;
}

static int s_argc;
static char** s_argv;

char** GetCommandLineArgs(int* argc)
{
    if (!s_argv)
    {
        int count = 0;
        LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!wide)
        {
            *argc = 0;
            return NULL;
        }
        size_t bytes = (count + 1) * sizeof(char*);
        for (int i = 0; i < count; i++)
        {
            int length = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
            bytes += length > 0 ? length : 1;
        }
        char** argv = (char**)SDL_malloc(bytes);
        if (argv)
        {
            char* text = (char*)(argv + count + 1);
            char* end = (char*)argv + bytes;
            for (int i = 0; i < count; i++)
            {
                argv[i] = text;
                int length = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, text, (int)(end - text), NULL, NULL);
                if (length <= 0)
                {
                    *text = '\0';
                    length = 1;
                }
                text += length;
            }
            argv[count] = NULL;
            s_argc = count;
            s_argv = argv;
        }
        LocalFree(wide);
    }
    *argc = s_argc;
    return s_argv;
}

bool GetProcessMemory(uint64_t* committed, uint64_t* resident)
{
    PROCESS_MEMORY_COUNTERS counters;
    memset(&counters, 0, sizeof(counters));
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return false;
    *committed = counters.PagefileUsage;
    *resident = counters.WorkingSetSize;
    return true;
}

size_t GetMemoryBlockSize(void* memory)
{
    return _msize(memory);
}

bool IsMemoryReadable(const void* memory, size_t size)
{
    if (size == 0)
        return true;
    return !IsBadReadPtr(memory, size);
}

static char s_crashPath[GAME_MAX_PATH];
static LPTOP_LEVEL_EXCEPTION_FILTER s_previousFilter;
static CrashReportProc s_crashProc;
static EXCEPTION_POINTERS* s_crashPointers;
static bool s_bSymbols;

// RaiseFatalError's, an application code (bit 29) no system exception has
#define EXCEPTION_FATAL_ERROR 0xE0464154
#define EXCEPTION_CPP 0xE06D7363

static const struct
{
    DWORD code;
    const char* name;
} s_exceptionNames[] = {
    {EXCEPTION_ACCESS_VIOLATION, "EXCEPTION_ACCESS_VIOLATION"},
    {EXCEPTION_DATATYPE_MISALIGNMENT, "EXCEPTION_DATATYPE_MISALIGNMENT"},
    {EXCEPTION_BREAKPOINT, "EXCEPTION_BREAKPOINT"},
    {EXCEPTION_SINGLE_STEP, "EXCEPTION_SINGLE_STEP"},
    {EXCEPTION_ARRAY_BOUNDS_EXCEEDED, "EXCEPTION_ARRAY_BOUNDS_EXCEEDED"},
    {EXCEPTION_FLT_DENORMAL_OPERAND, "EXCEPTION_FLT_DENORMAL_OPERAND"},
    {EXCEPTION_FLT_DIVIDE_BY_ZERO, "EXCEPTION_FLT_DIVIDE_BY_ZERO"},
    {EXCEPTION_FLT_INEXACT_RESULT, "EXCEPTION_FLT_INEXACT_RESULT"},
    {EXCEPTION_FLT_INVALID_OPERATION, "EXCEPTION_FLT_INVALID_OPERATION"},
    {EXCEPTION_FLT_OVERFLOW, "EXCEPTION_FLT_OVERFLOW"},
    {EXCEPTION_FLT_STACK_CHECK, "EXCEPTION_FLT_STACK_CHECK"},
    {EXCEPTION_FLT_UNDERFLOW, "EXCEPTION_FLT_UNDERFLOW"},
    {EXCEPTION_INT_DIVIDE_BY_ZERO, "EXCEPTION_INT_DIVIDE_BY_ZERO"},
    {EXCEPTION_INT_OVERFLOW, "EXCEPTION_INT_OVERFLOW"},
    {EXCEPTION_PRIV_INSTRUCTION, "EXCEPTION_PRIV_INSTRUCTION"},
    {EXCEPTION_IN_PAGE_ERROR, "EXCEPTION_IN_PAGE_ERROR"},
    {EXCEPTION_ILLEGAL_INSTRUCTION, "EXCEPTION_ILLEGAL_INSTRUCTION"},
    {EXCEPTION_NONCONTINUABLE_EXCEPTION, "EXCEPTION_NONCONTINUABLE_EXCEPTION"},
    {EXCEPTION_STACK_OVERFLOW, "EXCEPTION_STACK_OVERFLOW"},
    {EXCEPTION_INVALID_DISPOSITION, "EXCEPTION_INVALID_DISPOSITION"},
    {EXCEPTION_GUARD_PAGE, "EXCEPTION_GUARD_PAGE"},
    {EXCEPTION_INVALID_HANDLE, "EXCEPTION_INVALID_HANDLE"},
    {EXCEPTION_FATAL_ERROR, "FATAL_ERROR"},
    {EXCEPTION_CPP, "UNHANDLED_CPP_EXCEPTION"},
};

// "module+offset" of an address, its address alone outside the modules
static void CrashFormatAddress(char* buffer, size_t size, DWORD64 address)
{
    HMODULE module = NULL;
    char path[MAX_PATH];

    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &module) &&
        GetModuleFileNameA(module, path, sizeof(path)))
    {
        const char* name = strrchr(path, '\\');
        int length = snprintf(buffer, size, "%s+%llx", name ? name + 1 : path, (unsigned long long)(address - (DWORD64)module));
        // the function and line from the pdb, where there is one
        if (s_bSymbols && length > 0 && (size_t)length < size)
        {
            alignas(SYMBOL_INFO) char symbolBuffer[sizeof(SYMBOL_INFO) + 256];
            SYMBOL_INFO* symbol = (SYMBOL_INFO*)symbolBuffer;
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 256;
            DWORD64 displacement = 0;
            if (SymFromAddr(GetCurrentProcess(), address, &displacement, symbol))
            {
                IMAGEHLP_LINE64 line = {sizeof(IMAGEHLP_LINE64)};
                DWORD lineDisplacement = 0;
                if (SymGetLineFromAddr64(GetCurrentProcess(), address, &lineDisplacement, &line))
                {
                    const char* file = strrchr(line.FileName, '\\');
                    snprintf(buffer + length, size - length, " (%s+%llx, %s:%lu)", symbol->Name, (unsigned long long)displacement, file ? file + 1 : line.FileName,
                             line.LineNumber);
                }
                else
                    snprintf(buffer + length, size - length, " (%s+%llx)", symbol->Name, (unsigned long long)displacement);
            }
        }
    }
    else
        snprintf(buffer, size, "%016llx", (unsigned long long)address);
}

static void CrashWriteStack(FILE* file, const CONTEXT* faultContext)
{
    char address[MAX_PATH + 32];

    fprintf(file, "> Stack:\n");
#if defined(ARCH_X64)
    // the unwind tables walk it, a frame without one is a leaf with its return address on top
    CONTEXT context = *faultContext;
    for (int i = 0; i < 64 && context.Rip; i++)
    {
        CrashFormatAddress(address, sizeof(address), context.Rip);
        fprintf(file, "%s, %016llx\n", address, (unsigned long long)context.Rsp);

        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &imageBase, NULL);
        if (function)
        {
            void* handlerData = NULL;
            DWORD64 establisherFrame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData, &establisherFrame, NULL);
        }
        else
        {
            if (!IsMemoryReadable((void*)context.Rsp, sizeof(DWORD64)))
                break;
            context.Rip = *(DWORD64*)context.Rsp;
            context.Rsp += sizeof(DWORD64);
        }
    }
#endif
}

static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* pointers)
{
    static LONG s_entered;
    // one report: a fault while writing it, or in another thread meanwhile, goes on unreported
    if (InterlockedExchange(&s_entered, 1))
        return EXCEPTION_CONTINUE_SEARCH;

    FILE* file = fopen(s_crashPath, "a");
    if (!file)
        return s_previousFilter ? s_previousFilter(pointers) : EXCEPTION_CONTINUE_SEARCH;

    const EXCEPTION_RECORD* record = pointers->ExceptionRecord;
    const CONTEXT* context = pointers->ContextRecord;
    char path[MAX_PATH];
    char address[MAX_PATH + 32];

    if (!GetModuleFileNameA(NULL, path, sizeof(path)))
        StrCopy(path, "gta_sa.exe");
    const char* exeName = strrchr(path, '\\');
    fprintf(file, "\n%s caught an exception.\n", exeName ? exeName + 1 : path);
    fprintf(file, "Base address: %p\n", (void*)GetModuleHandleA(NULL));

    fprintf(file, "> Exception record:\n");
    fprintf(file, "Exception at address: %p, Flags: %08lx\n", record->ExceptionAddress, record->ExceptionFlags);
    CrashFormatAddress(address, sizeof(address), (DWORD64)record->ExceptionAddress);
    fprintf(file, "Module: %s\n", address);
    char location[sizeof(address)];
    StrCopy(location, address);
    const char* cause = NULL;
    for (size_t i = 0; i < SDL_arraysize(s_exceptionNames); i++)
    {
        if (s_exceptionNames[i].code == record->ExceptionCode)
            cause = s_exceptionNames[i].name;
    }
    char causeCode[16];
    if (!cause)
    {
        snprintf(causeCode, sizeof(causeCode), "%08lx", record->ExceptionCode);
        cause = causeCode;
    }
    fprintf(file, "Cause: %s\n", cause);
    if ((record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && record->NumberParameters >= 2)
    {
        void* target = (void*)record->ExceptionInformation[1];
        switch (record->ExceptionInformation[0])
        {
            case 0:
                fprintf(file, "Attempted to read from: %p\n", target);
                break;
            case 1:
                fprintf(file, "Attempted to write to: %p\n", target);
                break;
            case 8:
                fprintf(file, "Data Execution Prevention (DEP) at: %p\n", target);
                break;
            default:
                fprintf(file, "Unknown access violation %d at: %p\n", (int)record->ExceptionInformation[0], target);
                break;
        }
        if (record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR && record->NumberParameters >= 3)
            fprintf(file, "NTSTATUS: %08lx\n", (unsigned long)record->ExceptionInformation[2]);
    }

    fprintf(file, "> Exception context:\n");
#if defined(ARCH_X64)
    fprintf(file, "RAX: %016llx    RBX: %016llx    RCX: %016llx\n", context->Rax, context->Rbx, context->Rcx);
    fprintf(file, "RDX: %016llx    RSI: %016llx    RDI: %016llx\n", context->Rdx, context->Rsi, context->Rdi);
    fprintf(file, "RBP: %016llx    RSP: %016llx    RIP: %016llx\n", context->Rbp, context->Rsp, context->Rip);
    fprintf(file, "R8:  %016llx    R9:  %016llx    R10: %016llx\n", context->R8, context->R9, context->R10);
    fprintf(file, "R11: %016llx    R12: %016llx    R13: %016llx\n", context->R11, context->R12, context->R13);
    fprintf(file, "R14: %016llx    R15: %016llx    EFlags: %08lx\n", context->R14, context->R15, context->EFlags);
#endif
    CrashWriteStack(file, context);

    fprintf(file, "> Modules:\n");
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot != INVALID_HANDLE_VALUE)
    {
        MODULEENTRY32W entry;
        entry.dwSize = sizeof(entry);
        for (BOOL more = Module32FirstW(snapshot, &entry); more; more = Module32NextW(snapshot, &entry))
        {
            // the log is utf-8
            char name[SDL_arraysize(entry.szModule) * 3];
            char modulePath[SDL_arraysize(entry.szExePath) * 3];
            if (!WideCharToMultiByte(CP_UTF8, 0, entry.szModule, -1, name, sizeof(name), NULL, NULL))
                name[0] = '\0';
            if (!WideCharToMultiByte(CP_UTF8, 0, entry.szExePath, -1, modulePath, sizeof(modulePath), NULL, NULL))
                modulePath[0] = '\0';
            fprintf(file, "%s    %p    %08lx    %s\n", name, (void*)entry.modBaseAddr, entry.modBaseSize, modulePath);
        }
        CloseHandle(snapshot);
    }
    fclose(file);

    // bugtrap can't have the symbols while anyone holds them, tracy does too in its build
    for (int i = 0; i < 4 && SymCleanup(GetCurrentProcess()); i++)
        ;
    s_crashPointers = pointers;
    if (s_crashProc)
        s_crashProc(cause, location);

    return s_previousFilter ? s_previousFilter(pointers) : EXCEPTION_CONTINUE_SEARCH;
}

#if defined(COMPILER_MINGW)
// gcc has no __try: an access violation inside proc goes to this thread's jump. the vectored handler resumes at
// GuardEscape, which jumps back to RunGuarded's frame (no unwinding)
static thread_local void* s_guardJump[5];
static thread_local bool s_bGuardActive;

static void GuardEscape()
{
    __builtin_longjmp(s_guardJump, 1);
}

static LONG CALLBACK GuardHandler(PEXCEPTION_POINTERS pointers)
{
    if (!s_bGuardActive || pointers->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    s_bGuardActive = false;
    pointers->ContextRecord->Rsp = ((pointers->ContextRecord->Rsp - 256) & ~(DWORD64)15) - 8;
    pointers->ContextRecord->Rip = (DWORD64)(uintptr_t)&GuardEscape;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void RunGuardedBody(void (*proc)(void*), void* data, bool* pbOk)
{
    if (__builtin_setjmp(s_guardJump) == 0)
    {
        s_bGuardActive = true;
        proc(data);
        *pbOk = true;
    }
    else
        *pbOk = false;
}

bool RunGuarded(void (*proc)(void*), void* data)
{
    static PVOID s_handler = AddVectoredExceptionHandler(1, GuardHandler);
    (void)s_handler;

    void* oldJump[5];
    memcpy(oldJump, s_guardJump, sizeof(oldJump));
    bool bOldActive = s_bGuardActive;

    bool bOk = false;
    RunGuardedBody(proc, data, &bOk);

    memcpy(s_guardJump, oldJump, sizeof(oldJump));
    s_bGuardActive = bOldActive;
    return bOk;
}
#else
bool RunGuarded(void (*proc)(void*), void* data)
{
    __try
    {
        proc(data);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
    return true;
}
#endif

bool ShowCrashReport(const char* title, const char* reason)
{
    return s_crashPointers && ShowCrashWindow(s_crashPointers, title, reason, s_crashPath);
}

void InstallCrashHandler(const char* path, CrashReportProc proc)
{
    if (!path || s_crashPath[0])
        return;
    SDL_strlcpy(s_crashPath, path, sizeof(s_crashPath));
    s_crashProc = proc;
    InitCrashWindow();
    // now, the symbols can't be loaded in the filter; the pdb next to the exe gives the functions and lines
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS);
    // the exe's folder by name, the search is in the working one otherwise
    wchar_t folder[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, folder, MAX_PATH);
    wchar_t* name = length && length < MAX_PATH ? wcsrchr(folder, L'\\') : NULL;
    if (name)
        *name = L'\0';
    s_bSymbols = SymInitializeW(GetCurrentProcess(), name ? folder : NULL, TRUE) != FALSE;
    s_previousFilter = SetUnhandledExceptionFilter(CrashFilter);
}

void RaiseFatalError()
{
    RaiseException(EXCEPTION_FATAL_ERROR, EXCEPTION_NONCONTINUABLE, 0, NULL);
    TerminateProcess(GetCurrentProcess(), 3);
    for (;;)
        ;
}

// OutputDebugString raises the string as an exception, OutputDebugStringW's comes as this one too once it's converted
static DebugOutputProc s_debugOutputProc;
static PVOID s_debugOutputHandler;

static LONG CALLBACK DebugOutputFilter(EXCEPTION_POINTERS* pointers)
{
    const EXCEPTION_RECORD* record = pointers->ExceptionRecord;
    DebugOutputProc proc = s_debugOutputProc;
    if (record->ExceptionCode == DBG_PRINTEXCEPTION_C && record->NumberParameters >= 2 && proc)
    {
        // the length counts the terminator
        const char* text = (const char*)record->ExceptionInformation[1];
        proc(text, strnlen(text, (size_t)record->ExceptionInformation[0]));
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void SetPathVariable(const char* name, const char* path)
{
    WCHAR wideName[64], widePath[GAME_MAX_PATH * 2];
    // wide: the narrow one goes through the crt's locale, not the system's charset
    if (MultiByteToWideChar(CP_ACP, 0, name, -1, wideName, 64) && MultiByteToWideChar(CP_ACP, 0, path, -1, widePath, GAME_MAX_PATH * 2) && !_wgetenv(wideName))
        _wputenv_s(wideName, widePath);
}

void SetDebugOutputHandler(DebugOutputProc proc)
{
    s_debugOutputProc = proc;
    if (proc && !s_debugOutputHandler)
        s_debugOutputHandler = AddVectoredExceptionHandler(1, DebugOutputFilter);
    else if (!proc && s_debugOutputHandler)
    {
        RemoveVectoredExceptionHandler(s_debugOutputHandler);
        s_debugOutputHandler = NULL;
    }
}

bool ReserveAddressSpace(uintptr_t address, size_t size)
{
    return VirtualAlloc((void*)address, size, MEM_RESERVE, PAGE_NOACCESS) == (void*)address;
}
