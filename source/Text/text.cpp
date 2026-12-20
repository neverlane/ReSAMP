#include "text.h"

#include "../Core/Camera.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../ModLoader/ModFiles.h"
#include "../ModLoader/ModLoader.h"
#include "../Network/menupool.h"
#include "../Network/netgame.h"
#include "../Scripts/CustomScript.h"
#include "../Vehicles/handlingMgr.h"
#include "messages.h"

#include <new>
#include <stdio.h>
#include <string.h>

CText TheText;
char gGxtString[GXT_STRING_LENGTH];
char gGxtString2[GXT_STRING_LENGTH];
char GxtErrorString[GXT_ERROR_STRING_LENGTH];

static unsigned char UpperCaseTable[128] = {
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 128, 129, 130, 131, 132, 133, 134, 135, 136,
    137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 173, 173, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
    192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

static unsigned char FrenchUpperCaseTable[128] = {
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 65,  65,  65,  65,  132, 133, 69,  69,  69,
    69,  73,  73,  73,  73,  79,  79,  79,  79,  85,  85,  85,  85,  173, 173, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
    192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

bool CKeyArray::Load(const uint32 Bytes, s_native FileId, uint32* pNumCharsRead, bool LoadFromMemoryCard)
{
    int32 C;

    // the file's entries are 8 bytes, a 32-bit offset and the key, where CKeyEntry is wider: widened entry by entry
    uint32 Entry[2];

    Count = Bytes / sizeof(Entry);

    pBuffer = new CKeyEntry[Count];

    for (C = 0; (uint32)C < Count; C++)
    {
        if (CFileMgr::Read(FileId, (char*)Entry, sizeof(Entry)) != sizeof(Entry))
            return false;

        pBuffer[C].pData = (char*)(u_native)Entry[0];
        pBuffer[C].TextHashKey = Entry[1];
        *pNumCharsRead += sizeof(Entry);
    }

    return true;
}

void CKeyArray::Unload()
{
    if (pBuffer)
    {
        delete[] pBuffer;
        pBuffer = NULL;
    }

    Count = 0;
}

void CKeyArray::Update(char* pDataBuffer)
{
    uint32 I = 0;

    CKeyEntry* p;
    for (p = pBuffer; I < Count; I++, p++)
    {
        p->pData = (char*)((u_native)p->pData + (u_native)pDataBuffer);
    }
}

char* CKeyArray::Search(const char* pSearchKey, bool* bFoundTheText)
{
    uint32 hash_key = CKeyGen::GetUppercaseKey(pSearchKey);
    CKeyEntry* pFound = BinarySearch(hash_key, pBuffer, 0, Count - 1);

    if (pFound == NULL)
    {
        *bFoundTheText = false;
        return NULL;
    }

    *bFoundTheText = true;
    return pFound->pData;
}

CKeyEntry* CKeyArray::BinarySearch(const uint32 hash_key, CKeyEntry* pBuffer, int16 StartIndex, int16 EndIndex)
{
    uint16 MiddleIndex;

    while (StartIndex <= EndIndex)
    {
        MiddleIndex = (StartIndex + EndIndex) / 2;

        if (pBuffer[MiddleIndex].TextHashKey == hash_key)
        {
            return &pBuffer[MiddleIndex];
        }
        else if (hash_key <= pBuffer[MiddleIndex].TextHashKey)
        {
            EndIndex = MiddleIndex - 1;
        }
        else
        {
            StartIndex = MiddleIndex + 1;
        }
    }

    return NULL;
}

bool CData::Load(const uint32 Bytes, s_native FileId, uint32* pNumCharsRead, bool LoadFromMemoryCard)
{
    int32 C;
    int32 SizeRead;
    char CharacterFromFile;

    Count = Bytes;

    pBuffer = new char[Bytes];

    for (C = 0; (uint32)C < Bytes; C++)
    {
        if (!LoadFromMemoryCard)
            SizeRead = CFileMgr::Read(FileId, &CharacterFromFile, 1);

        if (SizeRead != 1)
            return false;

        pBuffer[C] = CharacterFromFile;
        (*pNumCharsRead)++;
    }

    return true;
}

void CData::Unload()
{
    if (pBuffer)
    {
        delete[] pBuffer;
        pBuffer = NULL;
    }

    Count = 0;
}

char* GxtCharToAscii(char* pInString, uint8 amount_to_shift)
{
    char* pU = pInString;
    static char aStr[GXT_ASCII_STRING_LENGTH];
    int32 I = 0;

    if (amount_to_shift > 0)
        pU += amount_to_shift;

    while (pU && I < GXT_ASCII_STRING_LENGTH - 1 && *pU != 0)
    {
        // the GXT font's accented letters (0x80-0xcf) back to their Latin-1 codes, a run at a time; '#' for the rest
        if (*pU >= 0x80)
        {
            if (*pU <= 0x83)
                aStr[I] = *pU + 0x40;
            else if (*pU >= 0x84 && *pU <= 0x8d)
                aStr[I] = *pU + 0x42;
            else if (*pU >= 0x8e && *pU <= 0x91)
                aStr[I] = *pU + 0x44;
            else if (*pU >= 0x92 && *pU <= 0x95)
                aStr[I] = *pU + 0x47;
            else if (*pU >= 0x96 && *pU <= 0x9a)
                aStr[I] = *pU + 0x49;
            else if (*pU >= 0x9b && *pU <= 0xa4)
                aStr[I] = *pU + 0x4b;
            else if (*pU >= 0xa5 && *pU <= 0xa8)
                aStr[I] = *pU + 0x4d;
            else if (*pU >= 0xa9 && *pU <= 0xcc)
                aStr[I] = *pU + 0x50;
            else if (*pU == 0xcd)
                aStr[I] = (char)0xd1;
            else if (*pU == 0xce)
                aStr[I] = (char)0xf1;
            else if (*pU == 0xcf)
                aStr[I] = (char)0xbf;
            else
                aStr[I] = '#';
        }
        else
            aStr[I] = *pU;

        pU++;
        I++;
    }

    aStr[I] = 0;
    return aStr;
}

char* GxtCharToAsciiForSaveLoad(char* pInString)
{
    char* pU = pInString;
    static char aStr[GXT_ASCII_STRING_LENGTH];
    int32 I = 0;

    while (pU && I <= GXT_ASCII_STRING_LENGTH - 1 && *pU != 0)
    {
        if (*pU >= 127 || *pU == '/' || *pU == '*' || *pU == '?')
            aStr[I] = ' ';
        else
            aStr[I] = *pU;

        pU++;
        I++;
    }

    aStr[I] = 0;
    return aStr;
}

void TextCopy(char* pOutStr, const char* pInStr)
{
    while (*pInStr)
    {
        *pOutStr = *pInStr;
        pInStr++;
        pOutStr++;
    }

    *pOutStr = 0;
}

bool CText::ReadChunkHeader(ChunkHeader* pHead, s_native FileId, uint32* pNumCharsRead, bool LoadFromMemoryCard)
{
    char CharacterFromFile;
    uint16 loop;
    int32 SizeRead;

    for (loop = 0; loop < sizeof(ChunkHeader); loop++)
    {
        if (!LoadFromMemoryCard)
            SizeRead = CFileMgr::Read(FileId, &CharacterFromFile, 1);

        if (SizeRead != 1)
            return false;

        ((char*)pHead)[loop] = CharacterFromFile;
        (*pNumCharsRead)++;
    }

    return true;
}

void CText::Load()
{
    ChunkHeader Head;
    char Filename[18];
    bool bReadKeyChunk, bReadTextChunk;
    uint16 IgnoreLoop;
    uint32 NumOfCharactersRead;
    char CharacterFromFile;
    uint16 TempUInt16;

    bReadKeyChunk = false;
    bReadTextChunk = false;

    Unload();

    CFileMgr::SetDir("TEXT");

    switch (FrontEndMenuManager.m_PrefsLanguage)
    {
        case LANGUAGE_ENGLISH:
            StrPrintf(Filename, "AMERICAN.GXT");
            break;
        case LANGUAGE_FRENCH:
            StrPrintf(Filename, "FRENCH.GXT");
            break;
        case LANGUAGE_GERMAN:
            StrPrintf(Filename, "GERMAN.GXT");
            break;
        case LANGUAGE_ITALIAN:
            StrPrintf(Filename, "ITALIAN.GXT");
            break;
        case LANGUAGE_SPANISH:
            StrPrintf(Filename, "SPANISH.GXT");
            break;
    }

    s_native FileId = CFileMgr::OpenFile(Filename, "rb");
    if (!FileId)
    {
        CFileMgr::SetDir("");
        return;
    }

    CFileMgr::Read(FileId, (char*)&TempUInt16, sizeof(uint16));
    CFileMgr::Read(FileId, (char*)&TempUInt16, sizeof(uint16));

    NumOfCharactersRead = GXT_HEADER_SIZE;

    while (!bReadKeyChunk || !bReadTextChunk)
    {
        // a file that ends before its key and text chunks stops the load, the original read on forever
        if (!ReadChunkHeader(&Head, FileId, &NumOfCharactersRead, false))
            break;

        if (Head.Size != 0)
        {
            // sa-mp: no mission text. the original read the TABL chunk's whole entries only, some edited files give it
            // a size that isn't a multiple of them, and the main table follows the last whole entry
            if (strncmp(Head.Type, "TABL", sizeof(Head.Type)) == 0)
                Head.Size = Head.Size / GXT_TABL_ENTRY_SIZE * GXT_TABL_ENTRY_SIZE;

            if (strncmp(Head.Type, "TKEY", sizeof(Head.Type)) == 0)
            {
                KeyArray.Load(Head.Size, FileId, &NumOfCharactersRead, false);
                bReadKeyChunk = true;
            }
            else if (strncmp(Head.Type, "TDAT", sizeof(Head.Type)) == 0)
            {
                Data.Load(Head.Size, FileId, &NumOfCharactersRead, false);
                bReadTextChunk = true;
            }
            else
            {
                for (IgnoreLoop = 0; IgnoreLoop < Head.Size; IgnoreLoop++)
                {
                    CFileMgr::Read(FileId, &CharacterFromFile, 1);
                    NumOfCharactersRead++;
                }
            }
        }
    }

    KeyArray.Update(Data.pBuffer);

    CFileMgr::CloseFile(FileId);

    StrCopy(LoadedCDErrorText, GxtCharToAscii(TheText.Get("CDERROR"), 0));
    bTextIsLoaded = true;

    CFileMgr::SetDir("");
}

void CText::Unload()
{
    CMessages::ClearAllMessagesDisplayedByGame(false);

    KeyArray.Unload();
    Data.Unload();

    bTextIsLoaded = false;
}

char* CText::Get(const char* Ident)
{
    char* pReturnText;
    bool Found = false;
    char ErrorString[GXT_ERROR_STRING_LENGTH];

    // mod loader: its menu's ML_ texts, no gxt has them
    if (char* pModLoaderText = CModLoader::GetText(Ident))
        return pModLoaderText;

    if (Ident[0] == ' ' || Ident[0] == 0)
    {
        ErrorString[0] = '\0';
        memcpy(GxtErrorString, ErrorString, sizeof(GxtErrorString));
        return GxtErrorString;
    }

    // cleo's texts: cleo_text's fxt and the scripts' own, its hook went ahead of the rest
    if (const char* pCleoText = CCustomScripts::GetText(Ident))
        return (char*)pCleoText;

    // mod loader: the mods' fxt texts, ahead of sa-mp's as the original's text hook went in after sa-mp's
    if (const char* pFxtText = CModFiles::GetText(Ident))
        return (char*)pFxtText;

    // sa-mp: SAMPxxx keys are the shown server menu's raw text
    if (pNetGame && pNetGame->GetMenuPool() && !strncmp(Ident, "SAMP", 4))
    {
        if (char* pMenuText = pNetGame->GetMenuPool()->GetTextPointer(Ident + 4))
            return pMenuText;
    }

    pReturnText = KeyArray.Search(Ident, &Found);

    if (Found)
        return pReturnText;

    ErrorString[0] = '\0';
    memcpy(GxtErrorString, ErrorString, sizeof(GxtErrorString));
    return GxtErrorString;
}

CText::CText()
{
    LanguageCode = 'e';

    for (int32 i = 0; i < GXT_ERROR_STRING_LENGTH; i++)
        GxtErrorString[i] = 0;
}

CText::~CText() {}
