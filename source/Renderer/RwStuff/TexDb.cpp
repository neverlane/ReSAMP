#include "TexDb.h"

#include "../../Core/FileMgr.h"
#include "../../Core/KeyGen.h"
#include "../../Core/_stl_extensions.h"
#include "TxdStore.h"

#include <unordered_map>

#include <map>
#include <string>
#include <utility>

#define rwID_TEXDBPLUGIN 0xBADEAFFE

struct TexDbEntry
{
    bool stochastic;
    bool hasSibling;
    std::string affiliate;
    const TexDbEntry* pAffiliate;
};

static int32 gPluginOffset = -1;
// by the lowercase name
static std::unordered_map<std::string, TexDbEntry> gEntries;
// "name_txd" entries by the name and the dictionary's key
static std::map<std::pair<std::string, uint32>, const TexDbEntry*> gSiblings;

static const TexDbEntry* FindEntry(const std::string& name)
{
    auto it = gEntries.find(name);
    return it != gEntries.end() ? &it->second : NULL;
}

// a line: the texture's name (quoted if it has spaces) and its key=value fields; "cat=" lines are the categories
static void ReadLine(char* pLine)
{
    const char* pName = NULL;
    TexDbEntry entry = {};
    char* pStart = pLine;
    while (*pStart)
    {
        while (*pStart == ' ' || *pStart == '\t' || *pStart == '\n')
            pStart++;
        if (*pStart == '\0')
            break;

        char* pEnd;
        if (*pStart == '"')
        {
            pStart++;
            pEnd = strchr(pStart, '"');
        }
        else
            pEnd = strpbrk(pStart, " \t\n");
        const bool last = pEnd == NULL || *pEnd == '\0';
        if (pEnd)
            *pEnd = '\0';

        if (strchr(pStart, '=') == NULL)
            pName = pStart;
        else if (strncmp(pStart, "cat=", 4) == 0)
            return;
        else if (strncmp(pStart, "stochastic=", 11) == 0)
            entry.stochastic = atoi(pStart + 11) != 0;
        else if (strncmp(pStart, "hassibling=", 11) == 0)
            entry.hasSibling = atoi(pStart + 11) != 0;
        else if (strncmp(pStart, "affiliate=", 10) == 0)
            entry.affiliate = ToLower(pStart + 10);

        if (last)
            break;
        pStart = pEnd + 1;
    }

    if (pName && (entry.stochastic || entry.hasSibling || !entry.affiliate.empty()))
        gEntries[ToLower(pName)] = entry;
}

static bool ReadTexDb()
{
    FILE* fid = CFileMgr::OpenFile("models\\texdb.txt", "r", true);
    if (!fid)
        return false;

    char line[256];
    while (CFileMgr::ReadLine(fid, line, sizeof(line)))
        ReadLine(line);
    CFileMgr::CloseFile(fid);

    for (auto& it : gEntries)
    {
        TexDbEntry& entry = it.second;
        if (!entry.affiliate.empty())
            entry.pAffiliate = FindEntry(entry.affiliate);

        // a sibling's name is its texture's and its dictionary's, and either can have underscores
        const std::string& name = it.first;
        for (size_t i = name.find('_'); i != std::string::npos; i = name.find('_', i + 1))
        {
            std::string texture = name.substr(0, i);
            if (FindEntry(texture))
                gSiblings[std::make_pair(texture, CKeyGen::GetUppercaseKey(name.c_str() + i + 1))] = &entry;
        }
    }
    return true;
}

static void* TexDbConstructor(void* pTexture, int32 offset, int32 size)
{
    *((uint8*)pTexture + offset) = 0;
    return pTexture;
}

static void* TexDbCopy(void* pDst, void* pSrc, int32 offset, int32 size)
{
    *((uint8*)pDst + offset) = *((const uint8*)pSrc + offset);
    return pDst;
}

rw::bool32 TexDbPluginAttach()
{
    if (!ReadTexDb())
        return TRUE;

    gPluginOffset = rw::Texture::registerPlugin(sizeof(uint8), rwID_TEXDBPLUGIN, TexDbConstructor, NULL, TexDbCopy);
    return gPluginOffset != -1;
}

void TexDbTextureFound(rw::Texture* pTexture, const char* pName)
{
    if (gPluginOffset == -1)
        return;

    std::string name = ToLower(pName);
    const TexDbEntry* pEntry = FindEntry(name);
    if (pEntry == NULL)
        return;

    const bool stochastic = pEntry->stochastic;
    if (pEntry->pAffiliate)
        pEntry = pEntry->pAffiliate;
    uint32 txdKey;
    if (pEntry->hasSibling && CTxdStore::GetTxdKey(rw::TexDictionary::getCurrent(), &txdKey))
    {
        auto it = gSiblings.find(std::make_pair(name, txdKey));
        if (it != gSiblings.end())
            pEntry = it->second;
    }
    if (pEntry->pAffiliate)
        pEntry = pEntry->pAffiliate;

    *((uint8*)pTexture + gPluginOffset) = stochastic || pEntry->stochastic;
}

bool IsTexDbLoaded()
{
    return gPluginOffset != -1;
}

bool IsTextureStochastic(rw::Texture* pTexture)
{
    return gPluginOffset != -1 && pTexture && *((uint8*)pTexture + gPluginOffset) != 0;
}
