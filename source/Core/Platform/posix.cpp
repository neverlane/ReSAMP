#include "../Charset.h"
#include "../_crt_extensions.h"
#include "platform.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <mutex>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <unordered_map>

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>

// the locale's name (language_territory.charset@modifier) for a category, NULL if it isn't set
static const char* GetLocaleName(const char* category)
{
    const char* locale = getenv("LC_ALL");
    if (!locale || !*locale)
        locale = getenv(category);
    if (!locale || !*locale)
        locale = getenv("LANG");
#if defined(PLATFORM_MACOS)
    // started from the finder there's no environment, only the user's languages
    if (!locale || !*locale)
    {
        static char name[32];
        if (!name[0])
        {
            int count = 0;
            SDL_Locale** locales = SDL_GetPreferredLocales(&count);
            if (locales && count > 0)
                snprintf(name, sizeof(name), "%s%s%s", locales[0]->language, locales[0]->country ? "_" : "", locales[0]->country ? locales[0]->country : "");
            SDL_free(locales);
        }
        locale = name;
    }
#endif
    return locale;
}

uint32_t GetWheelScrollLines()
{
    return 3;
}

const char* GetSystemCharset()
{
    static char charset[64];

    if (charset[0])
        return charset;
    const char* locale = GetLocaleName("LC_CTYPE");
    const char* dot = locale ? strchr(locale, '.') : NULL;
    if (dot)
    {
        size_t length = strcspn(dot + 1, "@");
        if (length < sizeof(charset))
        {
            memcpy(charset, dot + 1, length);
            charset[length] = '\0';
        }
        // a utf-8 locale says nothing about the servers' legacy charset
        if (SDL_strcasecmp(charset, "UTF-8") == 0 || SDL_strcasecmp(charset, "utf8") == 0)
            charset[0] = '\0';
    }
    // else the ansi codepage windows (GetACP) has for the locale's language
    if (!charset[0] && locale && strcspn(locale, "_.@") == 2)
    {
        static const struct
        {
            const char* language;
            const char* codepage;
        } codepages[] = {
            {"uk", "CP1251"}, {"ru", "CP1251"}, {"be", "CP1251"}, {"bg", "CP1251"}, {"sr", "CP1251"}, {"mk", "CP1251"}, {"pl", "CP1250"},
            {"cs", "CP1250"}, {"sk", "CP1250"}, {"hu", "CP1250"}, {"ro", "CP1250"}, {"hr", "CP1250"}, {"sl", "CP1250"}, {"el", "CP1253"},
            {"tr", "CP1254"}, {"he", "CP1255"}, {"ar", "CP1256"}, {"lt", "CP1257"}, {"lv", "CP1257"}, {"et", "CP1257"}, {"vi", "CP1258"},
        };
        for (size_t i = 0; i < SDL_arraysize(codepages); i++)
        {
            if (SDL_strncasecmp(locale, codepages[i].language, 2) == 0)
            {
                StrCopy(charset, codepages[i].codepage);
                break;
            }
        }
    }
    if (!charset[0] || !CharsetExists(charset))
        StrCopy(charset, "WINDOWS-1252");
    return charset;
}

void DebugOutput(const char* text)
{
    fputs(text, stderr);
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
    SDL_ShowSimpleMessageBox(flags, utf8Title, utf8Text, NULL);
}

bool GetWorkingDirectory(char* buffer, size_t size)
{
    return getcwd(buffer, size) != NULL;
}

bool MakeDirectory(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    return SDL_CreateDirectory(ResolveGamePath(path, resolved, sizeof(resolved)));
}

bool SetWorkingDirectory(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    return chdir(ResolveGamePath(path, resolved, sizeof(resolved))) == 0;
}

// a file to lock in the runtime folder, kept open: the system lets the lock go as the process ends
static int OpenLockFile(const char* name)
{
    const char* folder = getenv("XDG_RUNTIME_DIR");
    if (!folder || folder[0] != '/')
        folder = "/tmp";
    char path[GAME_MAX_PATH];
    snprintf(path, sizeof(path), "%s/%s.lock", folder, name);
    return open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
}

bool AcquireSingleInstance(const char* name)
{
    int file = OpenLockFile(name);
    if (file < 0)
        return true;
    // every copy keeps a shared one, the exclusive one is only to be had while there are none
    bool bFirst = flock(file, LOCK_EX | LOCK_NB) == 0;
    flock(file, LOCK_SH | LOCK_NB);
    return bFirst;
}

bool AcquireName(const char* name)
{
    int file = OpenLockFile(name);
    if (file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0)
        return true;
    close(file);
    return false;
}

bool GetUserDataDirectory(char* buffer, size_t size)
{
    // the xdg spec ignores a relative XDG_DATA_HOME
    const char* data = getenv("XDG_DATA_HOME");
    const char* home = getenv("HOME");
    int written;

    if (size == 0)
        return false;
    if (data && data[0] == '/')
        written = snprintf(buffer, size, "%s", data);
    else if (home && home[0])
#if defined(PLATFORM_MACOS)
        written = snprintf(buffer, size, "%s/Library/Application Support", home);
#else
        written = snprintf(buffer, size, "%s/.local/share", home);
#endif
    else
        return false;
    if (written < 0 || (size_t)written >= size)
        return false;
    size_t length = strlen(buffer);
    while (length > 1 && buffer[length - 1] == '/')
        buffer[--length] = '\0';
    return length > 0;
}

// an entry's name as found, by its directory's absolute path and its lowered name ("dir\0name")
static std::unordered_map<std::string, std::string> s_pathCache;
static std::mutex s_pathMutex;

static bool EntryExists(const std::string& path)
{
    struct stat info;
    return lstat(path.c_str(), &info) == 0;
}

// the entry of dir (absolute as absoluteDir) named name in any case, "" if there is none
static std::string FindEntry(const std::string& dir, const std::string& absoluteDir, const std::string& name)
{
    std::string key = absoluteDir;
    key += '\0';
    for (char c : name)
        key += (char)SDL_tolower((unsigned char)c);

    auto cached = s_pathCache.find(key);
    if (cached != s_pathCache.end())
    {
        // gone, or made again in another case, since it was looked up
        if (EntryExists(dir + "/" + cached->second))
            return cached->second;
        s_pathCache.erase(cached);
    }

    std::string result;
    DIR* directory = opendir(dir.c_str());
    if (!directory)
        return result;
    while (struct dirent* entry = readdir(directory))
    {
        if (SDL_strcasecmp(entry->d_name, name.c_str()) == 0)
        {
            result = entry->d_name;
            break;
        }
    }
    closedir(directory);
    if (!result.empty())
        s_pathCache[key] = result;
    return result;
}

// each part of a slashed path that isn't there as written, in the case its directory has it
static std::string ResolveCase(const std::string& path)
{
    std::lock_guard<std::mutex> lock(s_pathMutex);
    bool absolute = path[0] == '/';
    std::string base;
    std::string result;
    bool matching = true;
    size_t start = 0;

    // a relative path's directories are keyed under the current one
    if (!absolute)
    {
        char* current = getcwd(NULL, 0);
        base = current ? current : ".";
        free(current);
    }

    while (start <= path.size())
    {
        size_t end = path.find('/', start);
        if (end == std::string::npos)
            end = path.size();
        std::string part = path.substr(start, end - start);

        if (matching && !part.empty() && part != "." && part != ".." && !EntryExists(result + part))
        {
            std::string dir = result.empty() ? "." : result;
            std::string absoluteDir = absolute ? dir : base + "/" + dir;
            std::string found = FindEntry(dir, absoluteDir, part);
            if (found.empty())
                matching = false;            // the rest is made, or isn't there: as written
            else
                part = found;
        }
        result += part;
        if (end < path.size())
            result += '/';
        start = end + 1;
    }
    return result;
}

const char* ResolveGamePath(const char* path, char* buffer, size_t size)
{
    if (!path || !path[0])
        return path;
    std::string slashed(path);
    for (char& c : slashed)
    {
        if (c == '\\')
            c = '/';
    }
    // windows drops a name's trailing spaces and dots, the data's lists have names with them (gta.dat)
    while (slashed.size() > 1 && (slashed.back() == ' ' || slashed.back() == '.'))
        slashed.pop_back();
    std::string result = EntryExists(slashed) ? slashed : ResolveCase(slashed);
    if (result.size() + 1 > size)
        return path;
    memcpy(buffer, result.c_str(), result.size() + 1);
    return buffer;
}

FILE* GameFOpen(const char* path, const char* mode)
{
    char resolved[MAX_RESOLVED_PATH];
    return fopen(ResolveGamePath(path, resolved, sizeof(resolved)), mode);
}

FILE* MemFOpen(const void* data, size_t size, bool text)
{
    (void)text;
    // older glibc's fmemopen fails on an empty buffer, an empty temporary file reads the same
    if (size == 0)
        return tmpfile();
    return fmemopen(const_cast<void*>(data), size, "r");
}

// the locale's language as a windows language id: the languages the game has texts or keyboards for, else english
static uint16_t LocaleLanguageId()
{
    static const struct
    {
        const char* code;
        uint16_t primary;
    } languages[] = {
        {"en", 0x09}, {"de", 0x07}, {"fr", 0x0c}, {"es", 0x0a}, {"it", 0x10},
    };
    const char* locale = GetLocaleName("LC_MESSAGES");
    if (!locale)
        locale = "";

    for (size_t i = 0; i < SDL_arraysize(languages); i++)
    {
        if (SDL_strncasecmp(locale, languages[i].code, 2) == 0 && !SDL_isalpha((unsigned char)locale[2]))
        {
            // SUBLANG_DEFAULT
            return (uint16_t)(languages[i].primary | 0x01 << 10);
        }
    }
    return 0x0409;
}

void GetLanguageIds(uint16_t* system, uint16_t* user, uint16_t* keyboard)
{
    // the keyboard's layout is the locale's language too
    *system = *user = *keyboard = LocaleLanguageId();
}

static uint64_t GetWriteTime(const struct stat& info)
{
#if defined(PLATFORM_MACOS)
    const struct timespec& time = info.st_mtimespec;
#else
    const struct timespec& time = info.st_mtim;
#endif
    return (uint64_t)time.tv_sec * 1000000000 + (uint64_t)time.tv_nsec;
}

struct Directory
{
    DIR* dir;
    char path[GAME_MAX_PATH];
};

Directory* OpenDirectory(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    path = ResolveGamePath(path, resolved, sizeof(resolved));
    DIR* dir = opendir(path);
    if (!dir)
        return NULL;
    Directory* directory = new Directory;
    directory->dir = dir;
    SDL_strlcpy(directory->path, path, sizeof(directory->path));
    return directory;
}

bool ReadDirectory(Directory* directory, DirectoryEntry* entry)
{
    struct dirent* found = readdir(directory->dir);
    if (!found)
        return false;
    SDL_strlcpy(entry->name, found->d_name, sizeof(entry->name));
    // d_type doesn't follow links, FindFirstFileA's attributes are the target's for a folder link
    char full[GAME_MAX_PATH * 2];
    snprintf(full, sizeof(full), "%s/%s", directory->path, found->d_name);
    struct stat info;
    bool bFound = stat(full, &info) == 0;
    entry->isDirectory = bFound && S_ISDIR(info.st_mode);
    entry->size = bFound && !entry->isDirectory ? (uint64_t)info.st_size : 0;
    entry->writeTime = bFound ? GetWriteTime(info) : 0;
    return true;
}

void CloseDirectory(Directory* directory)
{
    closedir(directory->dir);
    delete directory;
}

ePathType GetPathType(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    struct stat info;
    if (stat(ResolveGamePath(path, resolved, sizeof(resolved)), &info) != 0)
        return PATH_NONE;
    return S_ISDIR(info.st_mode) ? PATH_DIRECTORY : PATH_FILE;
}

bool GetFileInfo(const char* path, uint64_t* size, uint64_t* writeTime)
{
    char resolved[MAX_RESOLVED_PATH];
    struct stat info;
    if (stat(ResolveGamePath(path, resolved, sizeof(resolved)), &info) != 0)
        return false;
    *size = S_ISDIR(info.st_mode) ? 0 : (uint64_t)info.st_size;
    *writeTime = GetWriteTime(info);
    return true;
}

static int s_argc;
static char** s_argv;

void SetCommandLineArgs(int argc, char** argv)
{
    s_argc = argc;
    s_argv = argv;
}

char** GetCommandLineArgs(int* argc)
{
    *argc = s_argc;
    return s_argv;
}

bool ReserveAddressSpace(uintptr_t address, size_t size)
{
#if defined(PLATFORM_MACOS)
    // the first 4 gb are the binary's __PAGEZERO: nothing is ever there, and nothing can be mapped
    if (address + size <= 0x100000000)
        return true;
#endif
    void* p = mmap((void*)address, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return false;
    if (p == (void*)address)
        return true;
    munmap(p, size);
    return false;
}

static char s_crashPath[GAME_MAX_PATH];
static CrashReportProc s_crashProc;
// a stack overflow leaves none for the handler
static char s_crashStack[64 * 1024];

static const struct
{
    int signal;
    const char* name;
} s_crashSignals[] = {
    {SIGSEGV, "SIGSEGV"}, {SIGBUS, "SIGBUS"}, {SIGILL, "SIGILL"}, {SIGFPE, "SIGFPE"}, {SIGABRT, "SIGABRT"},
#if defined(PLATFORM_MACOS)
    {SIGTRAP, "SIGTRAP"},            // clang's trap on arm64
#endif
};

// "module+offset" of an address, its address alone outside the modules
static void CrashFormatAddress(char* buffer, size_t size, const void* address)
{
    Dl_info info;
    if (dladdr(address, &info) && info.dli_fname && info.dli_fname[0])
    {
        const char* name = strrchr(info.dli_fname, '/');
        snprintf(buffer, size, "%s+%zx", name ? name + 1 : info.dli_fname, (size_t)((const char*)address - (const char*)info.dli_fbase));
    }
    else
        snprintf(buffer, size, "%p", address);
}

// sent by a process (abort, kill) rather than by a fault
static bool IsSignalSent(const siginfo_t* info)
{
#if defined(PLATFORM_MACOS)
    // SI_USER and the others are positive there
    return info->si_code <= 0 || info->si_code >= SI_USER;
#else
    return info->si_code <= 0;
#endif
}

static void CrashHandler(int signal, siginfo_t* info, void* userContext)
{
    static volatile sig_atomic_t s_entered;
    if (!s_entered)
    {
        s_entered = 1;
        FILE* file = fopen(s_crashPath, "a");
        if (file)
        {
            const char* name = "signal";
            for (size_t i = 0; i < SDL_arraysize(s_crashSignals); i++)
            {
                if (s_crashSignals[i].signal == signal)
                    name = s_crashSignals[i].name;
            }
            char address[GAME_MAX_PATH + 32];

            fprintf(file, "\n%s caught an exception.\n", CrashProcessName());
            fprintf(file, "> Exception record:\n");
            fprintf(file, "Cause: %s, code: %d\n", name, info->si_code);
            fprintf(file, "Address: %p\n", info->si_addr);
            char location[sizeof(address)];
            location[0] = '\0';

            const void* instruction = CrashInstruction(userContext);
            if (instruction)
            {
                CrashFormatAddress(location, sizeof(location), instruction);
                fprintf(file, "Module: %s\n", location);
                fprintf(file, "> Exception context:\n");
                CrashWriteRegisters(file, userContext);
            }

            // the handler's own frames and the signal's trampoline come first
            void* frames[64];
            int count = backtrace(frames, SDL_arraysize(frames));
            fprintf(file, "> Stack:\n");
            for (int i = 0; i < count; i++)
            {
                CrashFormatAddress(address, sizeof(address), frames[i]);
                fprintf(file, "%s\n", address);
            }

            fprintf(file, "> Modules:\n");
            CrashWriteModules(file);
            fclose(file);

            // not async signal safe, the report is written already if it hangs
            if (s_crashProc)
                s_crashProc(name, location[0] ? location : "unknown");
        }
    }

    // SA_RESETHAND put the default back: a fault comes again on the return, a sent signal is sent again
    if (IsSignalSent(info))
        raise(signal);
}

bool ShowCrashReport(const char*, const char*)
{
    return false;
}

void InstallCrashHandler(const char* path, CrashReportProc proc)
{
    if (!path || s_crashPath[0])
        return;
    SDL_strlcpy(s_crashPath, path, sizeof(s_crashPath));
    s_crashProc = proc;

    // the first backtrace loads libgcc, which mustn't happen in the handler
    void* frame;
    backtrace(&frame, 1);

    stack_t stack;
    stack.ss_sp = s_crashStack;
    stack.ss_size = sizeof(s_crashStack);
    stack.ss_flags = 0;
    sigaltstack(&stack, NULL);

    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_sigaction = CrashHandler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&action.sa_mask);
    for (size_t i = 0; i < SDL_arraysize(s_crashSignals); i++)
        sigaction(s_crashSignals[i].signal, &action, NULL);
}

void RaiseFatalError()
{
    abort();
}

void SetPathVariable(const char* name, const char* path)
{
    setenv(name, path, 0);
}

void SetDebugOutputHandler(DebugOutputProc proc) {}

static thread_local sigjmp_buf* s_pGuardJump;

static void GuardHandler(int signal)
{
    siglongjmp(*s_pGuardJump, 1);
}

bool RunGuarded(void (*proc)(void*), void* data)
{
    struct sigaction action, oldSegv, oldBus;
    memset(&action, 0, sizeof(action));
    action.sa_handler = GuardHandler;
    action.sa_flags = SA_ONSTACK | SA_NODEFER;
    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, &oldSegv);
    sigaction(SIGBUS, &action, &oldBus);

    sigjmp_buf jump;
    sigjmp_buf* pOldJump = s_pGuardJump;
    s_pGuardJump = &jump;
    bool bOk = true;
    if (sigsetjmp(jump, 1) == 0)
        proc(data);
    else
        bOk = false;
    s_pGuardJump = pOldJump;

    sigaction(SIGSEGV, &oldSegv, NULL);
    sigaction(SIGBUS, &oldBus, NULL);
    return bOk;
}
