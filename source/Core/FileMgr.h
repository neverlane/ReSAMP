#pragma once

#include "_types.h"

#include <stdio.h>
#include <string>

// the longest line LoadLine gives
#define FILE_LINE_LEN 512

// a line LoadLine gave that's to be skipped: empty or a comment
#define LINE_IS_EMPTY_OR_COMMENT(pLine) (*(pLine) == '\0' || *(pLine) == '#')

class CFileMgr
{
public:
    static void Initialise();
    // names are relative to the game's folder, which stays the working directory, or absolute
    static int32 LoadFile(const char* pFilename, uint8* pBuffer, int32 bufferSize, const char* pReadString);
    // a file that doesn't open is logged, unless the game does without it (bOptional)
    static FILE* OpenFile(const char* pFilename, const char* pReadString, bool bOptional = false);
    static int32 Read(FILE* file, char* pData, int32 size);
    static int32 Write(FILE* file, char* pData, int32 size);
    static bool Seek(FILE* file, int32 offset, int32 origin);
    static bool ReadLine(FILE* file, char* pLine, int32 maxLen);
    // a data file's next line, control characters and commas as spaces, without the leading ones. valid until the next
    // call, NULL at the end
    static char* LoadLine(FILE* file);
    // the same from a file in memory, moves pData and size past the line
    static char* LoadLine(uint8** ppData, int32& size);
    static int32 CloseFile(FILE* file);
    static int32 GetTotalSize(FILE* file);
    // a "! " line in the console, each text once as some files are tried again and again
    static void LogError(const char* pFormat, ...);
    // that a file didn't open, and whether it's there
    static void LogOpenError(const char* pFilename);

    // the game's folder, with a trailing separator
    static const char* GetRootDirectory()
    {
        return ms_rootDirName;
    }

    // the user's files (settings, gallery, user tracks), its folders are made at the first call
    static const char* GetUserDirectory();
    // the full path of a file in it
    static std::string GetUserPath(const char* pFilename);

private:
    static char ms_rootDirName[];
};
