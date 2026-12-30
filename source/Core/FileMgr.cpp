#include "FileMgr.h"

#include "Archive/ArchiveFiles.h"
#include "Charset.h"
#include "Log.h"
#include "Platform/platform.h"

#include <mutex>

#include <set>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

char CFileMgr::ms_rootDirName[GAME_MAX_PATH];

void CFileMgr::Initialise()
{
    GetWorkingDirectory(ms_rootDirName, sizeof(ms_rootDirName) - 1);
    StrCat(ms_rootDirName, "\\");
}

static void MakeUserDirectory(const char* pPath)
{
    if (!PathExists(pPath))
        MakeDirectory(pPath);
}

const char* CFileMgr::GetUserDirectory()
{
    // built once, other threads call this too
    static const std::string s_path = []() -> std::string {
        // the documents folder from sdl, the original read the shell folders' registry key; off windows the
        // user's data folder (~/.local/share)
        char documents[224];
        if (!GetUserDataDirectory(documents, sizeof(documents)))
            return "data";

        std::string path = std::string(documents) + PATH_SEPARATOR_STRING "GTA San Andreas User Files";
        MakeUserDirectory(path.c_str());
        MakeUserDirectory((path + PATH_SEPARATOR_STRING "Gallery").c_str());
        MakeUserDirectory((path + PATH_SEPARATOR_STRING "User Tracks").c_str());
        return path;
    }();
    return s_path.c_str();
}

std::string CFileMgr::GetUserPath(const char* pFilename)
{
    return std::string(GetUserDirectory()) + PATH_SEPARATOR_STRING + pFilename;
}

int32 CFileMgr::LoadFile(const char* pFilename, uint8* pBuffer, int32 bufferSize, const char* pReadString)
{
    // sa-mp: samp.saa's file first, as its hooked CreateFileA served the game's fopen
    FILE* fp = ArchiveFOpen(pFilename, pReadString);
    if (fp == NULL)
    {
        LogOpenError(pFilename);
        return -1;
    }

    int32 total = 0;
    int32 numRead;
    do
    {
        numRead = (int32)fread(&pBuffer[total], 1, 0x4000, fp);
        if (numRead < 0)
            return -1;
        total += numRead;
    }
    while (numRead == 0x4000);

    pBuffer[total] = 0;
    fclose(fp);
    return total;
}

FILE* CFileMgr::OpenFile(const char* pFilename, const char* pReadString, bool bOptional)
{
    // off windows the game's backslashed, any-case names are looked up (GameFOpen)
    // sa-mp: samp.saa's file first, as its hooked CreateFileA served the game's fopen
    FILE* fp = ArchiveFOpen(pFilename, pReadString);
    if (!fp && !bOptional)
        LogOpenError(pFilename);
    return fp;
}

int32 CFileMgr::Read(FILE* file, char* pData, int32 size)
{
    // a file that didn't open is an empty one, the crt's calls crash on it
    if (!file)
        return 0;
    return (int32)fread(pData, 1, size, file);
}

int32 CFileMgr::Write(FILE* file, char* pData, int32 size)
{
    if (!file)
        return 0;
    return (int32)fwrite(pData, 1, size, file);
}

bool CFileMgr::Seek(FILE* file, int32 offset, int32 origin)
{
    if (!file)
        return true;
    return fseek(file, offset, origin);
}

bool CFileMgr::ReadLine(FILE* file, char* pLine, int32 maxLen)
{
    if (!file || !fgets(pLine, maxLen, file))
        return false;
    // crlf ends as lf, as windows' text mode reads it; elsewhere the data's crlf lines kept a cr that
    // made blank lines count as lines
    size_t length = strlen(pLine);
    if (length >= 2 && pLine[length - 2] == '\r' && pLine[length - 1] == '\n')
    {
        pLine[length - 2] = '\n';
        pLine[length - 1] = '\0';
    }
    else if (length >= 1 && pLine[length - 1] == '\r')
        pLine[length - 1] = '\0';
    return true;
}

// data files' separators: control characters and commas
static char* CleanLine(char* pLine)
{
    for (char* p = pLine; *p; p++)
    {
        if ((unsigned char)*p < ' ' || *p == ',')
            *p = ' ';
    }
    while (*pLine == ' ')
        pLine++;
    return pLine;
}

char* CFileMgr::LoadLine(FILE* file)
{
    static char s_line[FILE_LINE_LEN];

    if (!ReadLine(file, s_line, sizeof(s_line)))
        return NULL;
    return CleanLine(s_line);
}

char* CFileMgr::LoadLine(uint8** ppData, int32& size)
{
    static char s_line[FILE_LINE_LEN];
    uint8* pData = *ppData;
    size_t length = 0;

    if (size <= 0 || *pData == '\0')
        return NULL;

    for (; size > 0 && *pData != '\n' && *pData != '\0'; pData++, size--)
    {
        if (length < sizeof(s_line) - 1)
            s_line[length++] = *pData;
    }
    s_line[length] = '\0';
    *ppData = pData + 1;
    return CleanLine(s_line);
}

int32 CFileMgr::CloseFile(FILE* file)
{
    if (!file)
        return EOF;
    return fclose(file);
}

int32 CFileMgr::GetTotalSize(FILE* file)
{
    if (!file)
        return 0;
    int32 pos = (int32)ftell(file);
    fseek(file, 0, SEEK_END);
    int32 size = (int32)ftell(file);
    fseek(file, pos, SEEK_SET);
    return size;
}

void CFileMgr::LogError(const char* pFormat, ...)
{
    static std::mutex s_mutex;
    static std::set<std::string> s_logged;

    char text[1024];
    va_list args;
    va_start(args, pFormat);
    vsnprintf(text, sizeof(text), pFormat, args);
    va_end(args);

    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_logged.insert(text).second)
            return;
    }
    // the texts have paths in, the log is utf-8
    char utf8[sizeof(text) * 2];
    SystemToUtf8(text, utf8, sizeof(utf8));
    CLog::Print("! %s", utf8);
}

void CFileMgr::LogOpenError(const char* pFilename)
{
    LogError("file couldn't be opened: %s (%s)", pFilename, PathExists(pFilename) ? "it's there but can't be read" : "not found");
}
