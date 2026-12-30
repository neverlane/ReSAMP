#include "ArchiveFiles.h"

#include "../Log.h"
#include "../Platform/platform.h"
#include "ArchiveFS.h"

#include <SDL3/SDL.h>

#include <string.h>

static CArchiveFS* s_pArchive;

// lookups are serialised, any thread can open a file
static SDL_Mutex* s_pArchiveMutex;

static FileReplaceFunc s_pReplaceFile;

bool ArchiveLoad()
{
    if (s_pArchive)
        return true;

    DebugOutput("Loading Archive\n");

    CArchiveFS* pArchive = new CArchiveFS;
    if (!pArchive->Load("samp.saa"))
    {
        delete pArchive;
        return false;
    }

    s_pArchiveMutex = SDL_CreateMutex();
    s_pArchive = pArchive;
    CLog::Print("* archive: samp.saa, %u files, rsa signature %s", (unsigned)s_pArchive->GetNumFiles(), s_pArchive->IsVerified() ? "valid" : "invalid");
    return true;
}

// the part after the last slash or backslash, without the path's trailing space, in buffer
static const char* ArchiveFileNameOnly(const char* path, char* buffer, size_t size)
{
    const char* name = path;
    for (const char* search = path; *search; search++)
    {
        if (*search == '/' || *search == '\\')
            name = search + 1;
    }
    snprintf(buffer, size, "%s", name);
    size_t length = strlen(buffer);
    if (length != 0 && buffer[length - 1] == ' ')
        buffer[length - 1] = '\0';
    return buffer;
}

const uint8* ArchiveGetFile(uint32 dwFileHash, uint32* pdwSize)
{
    if (!s_pArchive)
        return NULL;

    const uint8* pbData = NULL;
    SDL_LockMutex(s_pArchiveMutex);
    int32 nIndex = s_pArchive->GetFileIndex(dwFileHash);
    if (nIndex != FS_INVALID_FILE)
    {
        pbData = s_pArchive->GetFileData(nIndex);
        if (pdwSize)
            *pdwSize = s_pArchive->GetFileSize(nIndex);
    }
    SDL_UnlockMutex(s_pArchiveMutex);
    return pbData;
}

const uint8* ArchiveGetFile(const char* path, uint32* pdwSize)
{
    if (!s_pArchive || !path || !path[0])
        return NULL;

    char buffer[GAME_MAX_PATH];
    const char* name = ArchiveFileNameOnly(path, buffer, sizeof(buffer));
    const uint8* pbData = ArchiveGetFile(CArchiveFS::HashFileName(name), pdwSize);

#ifdef DEBUG_BUILD
    if (pbData)
    {
        char szDebugMsg[1024];
        snprintf(szDebugMsg, sizeof(szDebugMsg), "ArchiveFS: Requested file: %s...\n", name);
        DebugOutput(szDebugMsg);
    }
#endif

    return pbData;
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
    // a mod's file wins over the archive's and the disk's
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
