#include "Text.h"

#include "../Core/FileMgr.h"
#include "../Core/KeyGen.h"
#include "../Core/Platform/platform.h"
#include "../ModLoader/ModFiles.h"
#include "../ModLoader/ModLoader.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/MenuPool.h"
#include "Frontend.h"
#include "Messages.h"

#include <unordered_map>

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <string>

// the version and the character size, two uint16s
#define GXT_HEADER_SIZE 4
#define CUSTOM_TEXT_KEY_LENGTH 7
#define GXT_TABL_ENTRY_SIZE 12            // a table's 8 byte name and 32-bit offset

struct ChunkHeader
{
    char Type[4];
    uint32 Size;
};

CText TheText;
char gGxtString[GXT_STRING_LENGTH];

char* GxtCharToAscii(const char* pInString)
{
    const char* pU = pInString;
    static char aStr[GXT_ASCII_STRING_LENGTH];
    int32 I = 0;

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
                aStr[I] = '\xd1';
            else if (*pU == 0xce)
                aStr[I] = '\xf1';
            else if (*pU == 0xcf)
                aStr[I] = '\xbf';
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

// the callers get a char*, so it's emptied each time
static char* EmptyText()
{
    static char aText[25];
    aText[0] = 0;
    return aText;
}

CText::~CText()
{
    delete[] m_pKeys;
    delete[] m_pData;
}

bool CText::LoadKeys(FILE* FileId, uint32 Size)
{
    delete[] m_pKeys;
    m_NumKeys = Size / sizeof(CKeyEntry);
    m_pKeys = new CKeyEntry[m_NumKeys];
    int32 BytesToRead = m_NumKeys * (int32)sizeof(CKeyEntry);
    return CFileMgr::Read(FileId, (char*)m_pKeys, BytesToRead) == BytesToRead;
}

bool CText::LoadData(FILE* FileId, uint32 Size)
{
    delete[] m_pData;
    m_pData = new char[Size + 1];
    int32 BytesRead = CFileMgr::Read(FileId, m_pData, Size);
    // a file that's cut keeps the texts it has
    memset(m_pData + BytesRead, 0, Size + 1 - BytesRead);
    return BytesRead > 0;
}

char* CText::Search(const char* pKey)
{
    uint32 HashKey = CKeyGen::GetUppercaseKey(pKey);
    int32 Start = 0, End = m_NumKeys - 1;

    while (Start <= End)
    {
        int32 Middle = (Start + End) / 2;
        if (m_pKeys[Middle].TextHashKey == HashKey)
            return m_pData + m_pKeys[Middle].Offset;
        if (HashKey < m_pKeys[Middle].TextHashKey)
            End = Middle - 1;
        else
            Start = Middle + 1;
    }
    return NULL;
}

static const char* GetLanguageFile()
{
    switch (FrontEndMenuManager.m_PrefsLanguage)
    {
        case LANGUAGE_FRENCH:
            return "TEXT\\FRENCH.GXT";
        case LANGUAGE_GERMAN:
            return "TEXT\\GERMAN.GXT";
        case LANGUAGE_ITALIAN:
            return "TEXT\\ITALIAN.GXT";
        case LANGUAGE_SPANISH:
            return "TEXT\\SPANISH.GXT";
        default:
            return "TEXT\\AMERICAN.GXT";
    }
}

void CText::Load()
{
    Unload();

    const char* pFilename = GetLanguageFile();
    FILE* FileId = CFileMgr::OpenFile(pFilename, "rb");
    // an install without this language's file has english at least
    if (!FileId && FrontEndMenuManager.m_PrefsLanguage != LANGUAGE_ENGLISH)
    {
        pFilename = "TEXT\\AMERICAN.GXT";
        FileId = CFileMgr::OpenFile(pFilename, "rb");
    }

    if (FileId)
    {
        ChunkHeader Head;
        bool bKeysLoaded = false, bDataLoaded = false;

        CFileMgr::Seek(FileId, GXT_HEADER_SIZE, SEEK_SET);

        while (!bKeysLoaded || !bDataLoaded)
        {
            if (CFileMgr::Read(FileId, (char*)&Head, sizeof(Head)) != sizeof(Head))
                break;

            if (strncmp(Head.Type, "TKEY", sizeof(Head.Type)) == 0)
            {
                if (!LoadKeys(FileId, Head.Size))
                    break;
                bKeysLoaded = true;
            }
            else if (strncmp(Head.Type, "TDAT", sizeof(Head.Type)) == 0)
            {
                if (!LoadData(FileId, Head.Size))
                    break;
                bDataLoaded = true;
            }
            else
            {
                // sa-mp: no mission text. the original read the TABL chunk's whole entries only, some edited files give
                // it a size that isn't a multiple of them, and the main table follows the last whole entry
                if (strncmp(Head.Type, "TABL", sizeof(Head.Type)) == 0)
                    Head.Size = Head.Size / GXT_TABL_ENTRY_SIZE * GXT_TABL_ENTRY_SIZE;
                CFileMgr::Seek(FileId, Head.Size, SEEK_CUR);
            }
        }

        if (!bKeysLoaded || !bDataLoaded)
        {
            // no texts at all, keys without their texts point nowhere
            CFileMgr::LogError("text file is broken: %s", pFilename);
            Unload();
        }

        CFileMgr::CloseFile(FileId);
    }
}

void CText::Unload()
{
    // the messages point into the texts
    CMessages::ClearAllMessagesDisplayedByGame(false);

    delete[] m_pKeys;
    m_pKeys = NULL;
    m_NumKeys = 0;
    delete[] m_pData;
    m_pData = NULL;
}

static std::unordered_map<std::string, std::string> s_CustomTexts;

static std::string CustomKey(const char* pKey)
{
    std::string key;
    for (const char* p = pKey; *p && key.size() < CUSTOM_TEXT_KEY_LENGTH; p++)
        key.push_back((char)toupper((uint8)*p));
    return key;
}

void CText::SetCustom(const char* pKey, const char* pText)
{
    s_CustomTexts[CustomKey(pKey)] = pText;
}

void CText::RemoveCustom(const char* pKey)
{
    s_CustomTexts.erase(CustomKey(pKey));
}

void CText::ClearCustom()
{
    s_CustomTexts.clear();
}

char* CText::Get(const char* Ident)
{
    // mod loader: its menu's ML_ texts, no gxt has them
    if (char* pModLoaderText = CModLoader::GetText(Ident))
        return pModLoaderText;

    if (Ident[0] == ' ' || Ident[0] == 0)
        return EmptyText();

    // the plugins': cleo's hook went ahead of the rest
    if (!s_CustomTexts.empty())
    {
        auto it = s_CustomTexts.find(CustomKey(Ident));
        if (it != s_CustomTexts.end())
            return &it->second[0];
    }

    // mod loader: the mods' fxt texts, ahead of sa-mp's as the original's text hook went in after sa-mp's
    if (const char* pFxtText = CModFiles::GetText(Ident))
        return (char*)pFxtText;

    // sa-mp: SAMPxxx keys are the shown server menu's raw text
    if (pNetGame && pNetGame->GetMenuPool() && !strncmp(Ident, "SAMP", 4))
    {
        if (char* pMenuText = pNetGame->GetMenuPool()->GetTextPointer(Ident + 4))
            return pMenuText;
    }

    if (char* pText = Search(Ident))
        return pText;
    return EmptyText();
}

// the primary languages of the ids GetLanguageIds gives, windows' own
#define LANGID_GERMAN 0x07
#define LANGID_SPANISH 0x0a
#define LANGID_FRENCH 0x0c
#define LANGID_ITALIAN 0x10

static int8 LanguageFromId(uint16_t id)
{
    switch (id & 0x3ff)
    {
        case LANGID_FRENCH:
            return LANGUAGE_FRENCH;
        case LANGID_GERMAN:
            return LANGUAGE_GERMAN;
        case LANGID_ITALIAN:
            return LANGUAGE_ITALIAN;
        case LANGID_SPANISH:
            return LANGUAGE_SPANISH;
        default:
            return LANGUAGE_ENGLISH;
    }
}

int32 GetSystemLanguage()
{
    uint16_t systemId, userId, layoutId;
    GetLanguageIds(&systemId, &userId, &layoutId);
    return LanguageFromId(userId);
}

void InitialiseLanguage()
{
    uint16_t systemId, userId, layoutId;
    GetLanguageIds(&systemId, &userId, &layoutId);

    FrontEndMenuManager.m_PrefsLanguage = LanguageFromId(userId);
    FrontEndMenuManager.m_PrefsKeyboardLanguage = LanguageFromId(layoutId);

    TheText.Unload();
    TheText.Load();
}
