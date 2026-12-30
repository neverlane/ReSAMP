#pragma once

#include "../Core/_types.h"

#include <stddef.h>

// gGxtString, the string the game builds its text in
#define GXT_STRING_LENGTH 550
#define GXT_ASCII_STRING_LENGTH 256

// a gxt file's key as it's stored, the TKEY chunk is an array of them sorted by the hash
struct CKeyEntry
{
    uint32 Offset;
    uint32 TextHashKey;
};

class CText
{
    CKeyEntry* m_pKeys = NULL;
    int32 m_NumKeys = 0;
    char* m_pData = NULL;

    bool LoadKeys(FILE* FileId, uint32 Size);
    bool LoadData(FILE* FileId, uint32 Size);
    char* Search(const char* pKey);

public:
    ~CText();
    void Load();
    void Unload();
    char* Get(const char* Ident);            // an empty string when there's no such text

    void SetCustom(const char* pKey, const char* pText);            // the plugins' own, ahead of the gxt. Keys are cut to 7 characters, in any case
    void RemoveCustom(const char* pKey);
    void ClearCustom();
};

extern CText TheText;
extern char gGxtString[GXT_STRING_LENGTH];
char* GxtCharToAscii(const char* pInString);
void InitialiseLanguage();
int32 GetSystemLanguage();            // the user's in the system, a LANGUAGE
