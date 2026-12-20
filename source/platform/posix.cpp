// the platform layer on unix-likes, what linux and the others share
#include "../Text/charset.h"
#include "internal.h"
#include "platform.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <fcntl.h>
#include <mutex>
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

static uint64_t StatWriteTime(const struct stat& info)
{
#ifdef __APPLE__
    return (uint64_t)info.st_mtimespec.tv_sec * 1000000000 + (uint64_t)info.st_mtimespec.tv_nsec;
#else
    return (uint64_t)info.st_mtim.tv_sec * 1000000000 + (uint64_t)info.st_mtim.tv_nsec;
#endif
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
    // LC_ALL, LC_CTYPE or LANG as language_territory.charset@modifier
    const char* locale = getenv("LC_ALL");
    if (!locale || !*locale)
        locale = getenv("LC_CTYPE");
    if (!locale || !*locale)
        locale = getenv("LANG");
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

bool SystemToUtf8(const char* ansi, char* out, int outSize)
{
    return SDL_strlcpy(out, ansi, (size_t)outSize) < (size_t)outSize;
}

bool Utf8ToSystem(const char* utf8, char* out, int outSize)
{
    return SDL_strlcpy(out, utf8, (size_t)outSize) < (size_t)outSize;
}

bool SetWorkingDirectory(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    return chdir(ResolveGamePath(path, resolved, sizeof(resolved))) == 0;
}

bool AcquireSingleInstance(const char* name)
{
    // a lock on a file in the runtime folder, kept open: the system lets it go as the process ends
    const char* folder = getenv("XDG_RUNTIME_DIR");
    if (!folder || folder[0] != '/')
        folder = "/tmp";
    char path[GAME_MAX_PATH];
    snprintf(path, sizeof(path), "%s/%s.lock", folder, name);
    int file = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (file < 0)
        return true;
    if (flock(file, LOCK_EX | LOCK_NB) != 0)
    {
        close(file);
        return false;
    }
    return true;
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
        written = snprintf(buffer, size, "%s/.local/share", home);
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
                matching = false; // the rest is made, or isn't there: as written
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
    const char* locale = getenv("LC_ALL");

    if (!locale || !*locale)
        locale = getenv("LC_MESSAGES");
    if (!locale || !*locale)
        locale = getenv("LANG");
    if (!locale)
        locale = "";

    for (size_t i = 0; i < SDL_arraysize(languages); i++)
    {
        if (SDL_strncasecmp(locale, languages[i].code, 2) == 0 && !SDL_isalpha((unsigned char)locale[2]))
        {
            // SUBLANG_DEFAULT, but australia's english (SUBLANG_ENGLISH_AUS), which the game tests
            uint16_t sub = 0x01;
            if (languages[i].primary == 0x09 && SDL_strncasecmp(locale + 2, "_AU", 3) == 0)
                sub = 0x03;
            return (uint16_t)(languages[i].primary | sub << 10);
        }
    }
    return 0x0409;
}

void GetLanguageIds(uint16_t* system, uint16_t* user, uint16_t* keyboard)
{
    // the keyboard's layout is the locale's language too
    *system = *user = *keyboard = LocaleLanguageId();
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
    entry->writeTime = bFound ? StatWriteTime(info) : 0;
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
    *writeTime = StatWriteTime(info);
    return true;
}

// one code point of utf-8, U+FFFD and a byte for an invalid sequence
static uint32_t DecodeUtf8(const unsigned char*& p)
{
    unsigned char c = *p++;
    if (c < 0x80)
        return c;
    int extra;
    uint32_t cp, min;
    if ((c & 0xe0) == 0xc0)
        extra = 1, cp = c & 0x1f, min = 0x80;
    else if ((c & 0xf0) == 0xe0)
        extra = 2, cp = c & 0x0f, min = 0x800;
    else if ((c & 0xf8) == 0xf0)
        extra = 3, cp = c & 0x07, min = 0x10000;
    else
        return 0xfffd;
    for (int i = 0; i < extra; i++)
    {
        if ((p[i] & 0xc0) != 0x80)
            return 0xfffd;
    }
    for (int i = 0; i < extra; i++)
        cp = (cp << 6) | (*p++ & 0x3f);
    if (cp < min || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
        return 0xfffd;
    return cp;
}

size_t Utf8ToWide(const char* text, wchar_t* out, size_t outSize)
{
    if (outSize == 0)
        return 0;
    const unsigned char* p = (const unsigned char*)text;
    size_t length = 0;
    while (*p && length + 1 < outSize)
        out[length++] = (wchar_t)DecodeUtf8(p);
    out[length] = L'\0';
    return length;
}

size_t WideToUtf8(const wchar_t* text, char* out, size_t outSize)
{
    if (outSize == 0)
        return 0;
    size_t length = 0;
    for (; *text; text++)
    {
        uint32_t cp = (uint32_t)*text;
        if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
            cp = 0xfffd;
        char bytes[4];
        size_t count;
        if (cp < 0x80)
            bytes[0] = (char)cp, count = 1;
        else if (cp < 0x800)
            bytes[0] = (char)(0xc0 | (cp >> 6)), bytes[1] = (char)(0x80 | (cp & 0x3f)), count = 2;
        else if (cp < 0x10000)
            bytes[0] = (char)(0xe0 | (cp >> 12)), bytes[1] = (char)(0x80 | ((cp >> 6) & 0x3f)), bytes[2] = (char)(0x80 | (cp & 0x3f)), count = 3;
        else
            bytes[0] = (char)(0xf0 | (cp >> 18)), bytes[1] = (char)(0x80 | ((cp >> 12) & 0x3f)), bytes[2] = (char)(0x80 | ((cp >> 6) & 0x3f)),
            bytes[3] = (char)(0x80 | (cp & 0x3f)), count = 4;
        // never a cut character
        if (length + count >= outSize)
            break;
        memcpy(out + length, bytes, count);
        length += count;
    }
    out[length] = '\0';
    return length;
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
    void* p = mmap((void*)address, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return false;
    if (p == (void*)address)
        return true;
    munmap(p, size);
    return false;
}
