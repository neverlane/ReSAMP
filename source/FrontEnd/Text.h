#pragma once

#include "../Core/_types.h"

#include <stddef.h>

// gGxtString, the string the game builds its text in
#define GXT_STRING_LENGTH 550
#define GXT_ASCII_STRING_LENGTH 256

// a gxt file's key as it's stored, the TKEY chunk is an array of them sorted by the hash
struct CKeyEntry
{
    uint32 Offset; // in the TDAT chunk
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
    // an empty string when there's no such text
    char* Get(const char* Ident);

    // the plugins' own, ahead of the gxt. Keys are cut to 7 characters, in any case
    void SetCustom(const char* pKey, const char* pText);
    void RemoveCustom(const char* pKey);
    void ClearCustom();
};

extern CText TheText;
extern char gGxtString[GXT_STRING_LENGTH];
char* GxtCharToAscii(const char* pInString);
// the menu's and the keyboard's from the system's, then the texts again
void InitialiseLanguage();
