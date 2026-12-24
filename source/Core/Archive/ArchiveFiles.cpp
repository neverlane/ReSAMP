#include "ArchiveFiles.h"

#include "../Log.h"
#include "../Platform/platform.h"

#include <SDL3/SDL.h>

#include <string.h>

CArchiveFS* g_pArchive;

// lookups are serialised, the hooks ran on whichever thread opened a file with nothing to keep two from
// reading the archive's stream at once
static SDL_Mutex* s_pArchiveMutex;

static FileReplaceFunc s_pReplaceFile;

bool ArchiveLoad()
{
    if (g_pArchive)
        return true;

    DebugOutput("Loading Archive\n");

    // from the working directory, the game's folder, as the original's load (it worked out samp.dll's
    // folder and then didn't use it)
    g_pArchive = new CArchiveFS;
    if (!g_pArchive->Load("samp.saa"))
    {
        delete g_pArchive;
        g_pArchive = NULL;
        return false;
    }

    s_pArchiveMutex = SDL_CreateMutex();
    CLog::Print("* archive: samp.saa, %u files, rsa signature %s", (unsigned)g_pArchive->GetNumFiles(), g_pArchive->IsVerified() ? "valid" : "invalid");
    return true;
}

void ArchiveUnload()
{
    if (!g_pArchive)
        return;

    delete g_pArchive;
    g_pArchive = NULL;

    SDL_DestroyMutex(s_pArchiveMutex);
    s_pArchiveMutex = NULL;
}

// ArchiveFileNameOnly: the part after the last slash or backslash, the path's trailing space dropped. into
// a buffer, the original cut the space off the caller's string
static const char* ArchiveFileNameOnly(const char* path, char* buffer, size_t size)
{
    snprintf(buffer, size, "%s", path);
    size_t length = strlen(buffer);
    if (length != 0 && buffer[length - 1] == ' ')
        buffer[length - 1] = '\0';
    const char* name = buffer;
    for (const char* search = buffer; *search; search++)
    {
        if (*search == '/' || *search == '\\')
            name = search + 1;
    }
    return name;
}

AFS_FILE_INDEX ArchiveFindFile(const char* path)
{
    if (!g_pArchive || !path || !path[0])
        return FS_INVALID_FILE;

    char buffer[GAME_MAX_PATH];
    const char* name = ArchiveFileNameOnly(path, buffer, sizeof(buffer));

    SDL_LockMutex(s_pArchiveMutex);
    AFS_FILE_INDEX index = g_pArchive->GetFileIndex(name);
    SDL_UnlockMutex(s_pArchiveMutex);
    return index;
}

static const uint8* ArchiveGetIndexData(AFS_FILE_INDEX index, uint32* pdwSize)
{
    if (index == FS_INVALID_FILE)
        return NULL;

    SDL_LockMutex(s_pArchiveMutex);
    uint32 dwSize = g_pArchive->GetFileSize(index);
    const uint8* pbData = g_pArchive->GetFileData(index);
    SDL_UnlockMutex(s_pArchiveMutex);

    if (pdwSize)
        *pdwSize = dwSize;
    return pbData;
}

const uint8* ArchiveGetFile(const char* path, uint32* pdwSize)
{
    return ArchiveGetIndexData(ArchiveFindFile(path), pdwSize);
}

const uint8* ArchiveGetFile(uint32 dwFileHash, uint32* pdwSize)
{
    if (!g_pArchive)
        return NULL;

    SDL_LockMutex(s_pArchiveMutex);
    AFS_FILE_INDEX index = g_pArchive->GetFileIndex(dwFileHash);
    SDL_UnlockMutex(s_pArchiveMutex);
    return ArchiveGetIndexData(index, pdwSize);
}

static bool ArchiveIsReadMode(const char* mode)
{
    return mode && mode[0] == 'r' && !strchr(mode, '+');
}

void ArchiveSetFileReplace(FileReplaceFunc pFunc)
{
    s_pReplaceFile = pFunc;
}

static const char* GetReplacement(const char* path, const char* mode)
{
    return s_pReplaceFile ? s_pReplaceFile(path, mode) : NULL;
}

FILE* ArchiveFOpen(const char* path, const char* mode)
{
    // mod loader: priority is disk, then the archive, then mods, so a mod's file wins over both
    if (const char* modPath = GetReplacement(path, mode))
        return GameFOpen(modPath, mode);
    if (ArchiveIsReadMode(mode))
    {
        uint32 dwSize;
        const uint8* pbData = ArchiveGetFile(path, &dwSize);
        if (pbData)
            return MemFOpen(pbData, dwSize, !strchr(mode, 'b'));
    }
    return GameFOpen(path, mode);
}

SDL_IOStream* ArchiveIOFromFile(const char* path, const char* mode)
{
    // mod loader: a mod's file wins over the archive's and the disk's
    if (const char* modPath = GetReplacement(path, mode))
        path = modPath;
    else if (ArchiveIsReadMode(mode))
    {
        uint32 dwSize;
        const uint8* pbData = ArchiveGetFile(path, &dwSize);
        if (pbData)
            return SDL_IOFromConstMem(pbData, dwSize);
    }
    char resolved[MAX_RESOLVED_PATH];
    return SDL_IOFromFile(ResolveGamePath(path, resolved, sizeof(resolved)), mode);
}
