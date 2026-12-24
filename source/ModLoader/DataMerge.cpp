#include "DataMerge.h"

#include "../Core/Archive/ArchiveFiles.h"
#include "../Core/Platform/platform.h"
#include "DataTraits.h"
#include "ModFiles.h"
#include "ModLoader.h"

#include <filesystem>
#include <unordered_map>

#include <algorithm>
#include <map>
#include <set>
#include <stdio.h>
#include <string.h>

namespace fs = std::filesystem;

// the cache's format: a change makes the caches be made again
static constexpr int32 DATA_CACHE_VERSION = 1;
// std.data's limit, a readme past it isn't read
static constexpr uint64 MAX_README_SIZE = 60000;

// a mod's file, in the mods' load order
struct SModInput
{
    std::string absPath;
    std::string relPath; // lowercase, '/' separated
    uint64 size;
    int64 time;
};

struct SReadmeLine
{
    eReadmeKind kind;
    std::string text;
};

struct SReadme
{
    uint64 size;
    int64 time;
    std::vector<SReadmeLine> lines;
};

// a data file the game reads that mods have
struct STarget
{
    std::string fileName;
    CDataTraits* pTraits;
    std::vector<const SModInput*> files;
    std::vector<const SReadmeLine*> readme;
};

struct SScan
{
    std::vector<SModInput> inputs;
    std::map<std::string, STarget> targets; // by game path
    std::vector<std::pair<size_t, const CDataFileInfo*>> tables;
    std::vector<size_t> ides;
    std::vector<size_t> ipls;
    std::vector<size_t> readmes;
};

// the files to read, by normalised game path
static std::unordered_map<std::string, std::string> s_paths;
// the game folder and the cache's, with a trailing slash
static std::string s_gameDir;
static std::string s_cacheDir;

//
// files
//

static std::string NormaliseGamePath(const char* pPath)
{
    std::string path;
    for (const char* p = pPath; *p; p++)
    {
        char c = *p == '\\' ? '/' : *p;
        if (c >= 'A' && c <= 'Z')
            c = c - 'A' + 'a';
        if (c == '/' && (path.empty() || path.back() == '/'))
            continue;
        path += c;
    }
    if (path.compare(0, 2, "./") == 0)
        path.erase(0, 2);
    // the trailing spaces windows drops: gta.dat's lines end in one after LoadLine
    while (!path.empty() && (path.back() == ' ' || path.back() == '.'))
        path.pop_back();
    return path;
}

static const char* GetFileNamePart(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}

static bool StatFile(const std::string& path, uint64& size, int64& time)
{
    std::error_code error;
    fs::path filePath(path);
    size = fs::file_size(filePath, error);
    if (error)
        return false;
    time = (int64)fs::last_write_time(filePath, error).time_since_epoch().count();
    return !error;
}

static bool ReadFileText(const char* pPath, std::string& text)
{
    FILE* pFile = GameFOpen(pPath, "rb");
    if (!pFile)
        return false;
    text.clear();
    char buffer[16384];
    size_t numRead;
    while ((numRead = fread(buffer, 1, sizeof(buffer), pFile)) != 0)
        text.append(buffer, numRead);
    fclose(pFile);
    return true;
}

static bool WriteFileText(const std::string& path, const std::string& text)
{
    FILE* pFile = GameFOpen(path.c_str(), "wb");
    if (!pFile)
        return false;
    bool bWritten = fwrite(text.data(), 1, text.size(), pFile) == text.size();
    return fclose(pFile) == 0 && bWritten;
}

// the game's own file, as the game opens it: samp.saa's first, the disk's after
static bool ReadGameFile(const std::string& gamePath, std::string& text)
{
    uint32 size;
    if (const uint8* pData = ArchiveGetFile(gamePath.c_str(), &size))
    {
        text.assign((const char*)pData, size);
        return true;
    }
    return ReadFileText((s_gameDir + gamePath).c_str(), text);
}

static uint64 HashData(uint64 hash, const void* pData, size_t size)
{
    const uint8* p = (const uint8*)pData;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ p[i]) * 0x100000001b3ull;
    return hash;
}

static uint64 HashString(uint64 hash, const std::string& string)
{
    return HashData(hash, string.c_str(), string.size() + 1);
}

// a game path's merged file: the path's folders in its name, so samp.saa's files (found by name) aren't it
static std::string GetCacheFileName(const std::string& gamePath)
{
    std::string name = gamePath;
    std::replace(name.begin(), name.end(), '/', '_');
    return name;
}

//
// readme files
//

// a readme's text as the original reads it: utf-16 down to its single bytes, the utf-8 byte order mark off, and
// weapon.dat's pound sign as its single byte
static void DecodeReadme(std::string& text)
{
    if (text.size() >= 2 && ((uint8)text[0] == 0xff && (uint8)text[1] == 0xfe || (uint8)text[0] == 0xfe && (uint8)text[1] == 0xff))
    {
        bool bLittle = (uint8)text[0] == 0xff;
        std::string bytes;
        for (size_t i = 2; i + 1 < text.size(); i += 2)
        {
            uint8 low = text[bLittle ? i : i + 1];
            uint8 high = text[bLittle ? i + 1 : i];
            bytes += high == 0 ? (char)low : '?';
        }
        text = std::move(bytes);
    }
    else if (text.size() >= 3 && (uint8)text[0] == 0xef && (uint8)text[1] == 0xbb && (uint8)text[2] == 0xbf)
        text.erase(0, 3);

    size_t pos = 0;
    while ((pos = text.find("\xc2\xa3", pos)) != std::string::npos)
        text.erase(pos, 1);
}

static void ParseReadme(const std::string& path, SReadme& readme)
{
    readme.lines.clear();
    std::string text;
    if (!ReadFileText(path.c_str(), text))
        return;
    DecodeReadme(text);

    size_t pos = 0;
    std::string line;
    while (pos < text.size())
    {
        size_t end = text.find_first_of(std::string("\n\0", 2), pos);
        if (end == std::string::npos)
            end = text.size();
        line.assign(text, pos, end - pos);
        pos = end + 1;

        if (TrimDataLine(line).empty())
            continue;
        eReadmeKind kind = ClassifyReadmeLine(line);
        if (kind != README_NONE)
            readme.lines.push_back({kind, line});
    }
}

// the readmes' data lines, from the cache for those that didn't change (std.data's readme.ld)
static void LoadReadmes(SScan& scan, std::map<std::string, SReadme>& readmes)
{
    std::string cachePath = s_cacheDir + "readme.cache";
    std::map<std::string, SReadme> cached;
    std::string text;
    if (ReadFileText(cachePath.c_str(), text))
    {
        SReadme* pReadme = NULL;
        size_t pos = 0;
        bool bVersion = false;
        while (pos < text.size())
        {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos)
                end = text.size();
            std::string line(text, pos, end - pos);
            pos = end + 1;

            if (!bVersion)
            {
                bVersion = line == "version " + std::to_string(DATA_CACHE_VERSION);
                if (!bVersion)
                    break;
                continue;
            }

            size_t tab1 = line.find('\t');
            size_t tab2 = tab1 == std::string::npos ? tab1 : line.find('\t', tab1 + 1);
            size_t tab3 = tab2 == std::string::npos ? tab2 : line.find('\t', tab2 + 1);
            if (tab3 == std::string::npos)
                continue;
            if (line.compare(0, tab1, "file") == 0)
            {
                pReadme = &cached[line.substr(tab1 + 1, tab2 - tab1 - 1)];
                pReadme->size = strtoull(line.c_str() + tab2 + 1, NULL, 10);
                pReadme->time = strtoll(line.c_str() + tab3 + 1, NULL, 10);
            }
            else if (line.compare(0, tab1, "line") == 0 && pReadme)
            {
                int32 kind = atoi(line.c_str() + tab1 + 1);
                if (kind > README_NONE && kind < NUM_README_KINDS)
                    pReadme->lines.push_back({(eReadmeKind)kind, line.substr(tab3 + 1)});
            }
        }
    }

    bool bChanged = cached.size() != scan.readmes.size();
    for (size_t index : scan.readmes)
    {
        const SModInput& input = scan.inputs[index];
        SReadme& readme = readmes[input.absPath];
        auto it = cached.find(input.absPath);
        if (it != cached.end() && it->second.size == input.size && it->second.time == input.time)
        {
            readme = std::move(it->second);
            continue;
        }
        readme.size = input.size;
        readme.time = input.time;
        ParseReadme(input.absPath, readme);
        bChanged = true;
    }

    if (!bChanged)
        return;
    std::string cache = "version " + std::to_string(DATA_CACHE_VERSION) + "\n";
    for (const auto& readme : readmes)
    {
        cache += "file\t" + readme.first + "\t" + std::to_string(readme.second.size) + "\t" + std::to_string(readme.second.time) + "\n";
        for (const SReadmeLine& line : readme.second.lines)
            cache += "line\t" + std::to_string((int32)line.kind) + "\t0\t" + line.text + "\n";
    }
    if (!WriteFileText(cachePath, cache))
        CModLoader::Log("Warning: Failed to write the readme cache \"%s\".", cachePath.c_str());
}

//
// merging
//

// a data file's text into the store, as the game reads it: up to its end line, comments out
static void ParseDataText(CDataTraits* pTraits, const std::string& text, CDataStore& store)
{
    pTraits->Reset();
    std::vector<std::string> tokens;
    std::string line;
    size_t endLength = pTraits->m_pEndLine ? strlen(pTraits->m_pEndLine) : 0;
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t end = text.find_first_of(std::string("\n\0", 2), pos);
        if (end == std::string::npos)
            end = text.size();
        line.assign(text, pos, end - pos);
        pos = end + 1;

        if (endLength)
        {
            size_t start = line.find_first_not_of(" \t\r");
            if (start != std::string::npos && line.compare(start, endLength, pTraits->m_pEndLine) == 0)
                break;
        }

        if (TrimDataLine(line).empty())
            continue;
        CDataEntry entry;
        entry.text = line;
        SplitDataTokens(line, tokens);
        entry.value = NormaliseDataTokens(tokens);
        if (pTraits->ParseLine(line, entry))
            store.Add(std::move(entry));
    }
}

static void AddReadmeLines(CDataTraits* pTraits, const std::vector<const SReadmeLine*>& lines, CDataStore& store)
{
    std::vector<std::string> tokens;
    for (const SReadmeLine* pLine : lines)
    {
        CDataEntry entry;
        entry.text = pLine->text;
        SplitDataTokens(pLine->text, tokens);
        entry.value = NormaliseDataTokens(tokens);
        if (pTraits->ParseReadmeLine(pLine->kind, pLine->text, entry))
            store.Set(std::move(entry));
    }
}

// std.data's merge (datalib's find_dominant_data): a key the game's file has and a mod's file doesn't goes; else of
// the key's values the ones that aren't the game's win, the one the fewest files have, and of those the later mod's.
// stores[0] is the game's, then the mods' in load order, the readmes' last (the game's file with their lines in)
static std::string MergeStores(CDataTraits* pTraits, const std::vector<const CDataStore*>& stores, bool bReadmeStore)
{
    const CDataStore& base = *stores[0];
    size_t numStores = stores.size();

    // the order everything is first seen in, the game's first
    std::unordered_map<std::string, int32> keyOrder;
    std::unordered_map<std::string, int32> groupOrder;
    std::vector<const std::string*> keys;
    for (const CDataStore* pStore : stores)
    {
        for (const CDataEntry& entry : pStore->GetEntries())
        {
            if (keyOrder.emplace(entry.key, (int32)keys.size()).second)
                keys.push_back(&entry.key);
            groupOrder.emplace(entry.group, (int32)groupOrder.size());
            groupOrder.emplace(entry.group + '\x1f' + entry.subGroup, (int32)groupOrder.size());
        }
    }

    struct SValue
    {
        const std::string* pValue;
        int32 count;
        bool bGame;
        int32 priority;
        const CDataEntry* pEntry;
    };

    std::vector<const CDataEntry*> merged;
    std::vector<SValue> values;
    for (const std::string* pKey : keys)
    {
        const CDataEntry* pGameEntry = base.Find(*pKey);
        bool bMissing = false;
        values.clear();
        for (size_t i = 0; i < numStores; i++)
        {
            const CDataEntry* pEntry = stores[i]->Find(*pKey);
            if (!pEntry)
            {
                if (i != 0)
                    bMissing = true;
                continue;
            }

            // the game's lowest, the readmes' under the mods' files
            int32 priority = i == 0 ? -1 : (bReadmeStore && i == numStores - 1 ? 0 : (int32)i);
            SValue* pValue = NULL;
            for (SValue& value : values)
            {
                if (*value.pValue == pEntry->value)
                    pValue = &value;
            }
            if (!pValue)
            {
                values.push_back({&pEntry->value, 0, false, -2, NULL});
                pValue = &values.back();
            }
            pValue->count++;
            pValue->bGame |= i == 0;
            if (priority > pValue->priority)
            {
                pValue->priority = priority;
                pValue->pEntry = pEntry;
            }
        }

        if (pGameEntry && bMissing)
            continue;

        const SValue* pBest = NULL;
        for (const SValue& value : values)
        {
            if (!pBest || (pBest->bGame && !value.bGame) ||
                (pBest->bGame == value.bGame && (value.count < pBest->count || (value.count == pBest->count && value.priority > pBest->priority))))
                pBest = &value;
        }
        if (pBest)
            merged.push_back(pBest->pEntry);
    }

    auto getGroupRank = [&](const CDataEntry* pEntry) { return pEntry->groupRank >= 0 ? pEntry->groupRank : groupOrder[pEntry->group]; };
    auto getRank = [&](const CDataEntry* pEntry) { return pEntry->rank >= 0 ? pEntry->rank : keyOrder[pEntry->key]; };
    std::stable_sort(merged.begin(), merged.end(), [&](const CDataEntry* pA, const CDataEntry* pB) {
        int32 a[] = {getGroupRank(pA), pA->groupPart, groupOrder[pA->group + '\x1f' + pA->subGroup], pA->subPart, getRank(pA), keyOrder[pA->key]};
        int32 b[] = {getGroupRank(pB), pB->groupPart, groupOrder[pB->group + '\x1f' + pB->subGroup], pB->subPart, getRank(pB), keyOrder[pB->key]};
        return std::lexicographical_compare(std::begin(a), std::end(a), std::begin(b), std::end(b));
    });

    std::string text;
    const std::string* pSection = NULL;
    for (const CDataEntry* pEntry : merged)
    {
        if (pTraits->m_bSectionLines && (!pSection || *pSection != pEntry->group))
        {
            if (pSection)
                text += "end\n";
            text += pEntry->group + "\n";
            pSection = &pEntry->group;
        }
        text += pEntry->text + "\n";
    }
    if (pSection)
        text += "end\n";
    if (pTraits->m_pEndLine)
        text += std::string(pTraits->m_pEndLine) + "\n";
    return text;
}

//
// the scan
//

static void AddModFile(const CMod& mod, const char* pRelPath, const char* pAbsPath, void* pUser)
{
    SScan& scan = *(SScan*)pUser;

    SModInput input;
    input.absPath = pAbsPath;
    input.relPath = NormaliseGamePath(pRelPath);
    if (!StatFile(input.absPath, input.size, input.time))
        return;

    std::string name = GetFileNamePart(input.relPath);
    size_t dot = name.rfind('.');
    std::string extension = dot == std::string::npos ? "" : name.substr(dot + 1);

    size_t index = scan.inputs.size();
    if (extension == "txt")
    {
        if (input.size <= MAX_README_SIZE)
            scan.readmes.push_back(index);
    }
    else if (const CDataFileInfo* pInfo = FindDataFileInfo(name.c_str()))
        scan.tables.push_back({index, pInfo});
    else if (extension == "ide")
        scan.ides.push_back(index);
    else if (extension == "ipl")
        scan.ipls.push_back(index);
    else
        return;
    scan.inputs.push_back(std::move(input));
}

// a mod's file's path in the game's folder from its own: from its "data" folder on
static std::string FindDataFolderPath(const std::string& relPath)
{
    if (relPath.compare(0, 5, "data/") == 0)
        return relPath;
    size_t pos = relPath.find("/data/");
    return pos == std::string::npos ? std::string() : relPath.substr(pos + 1);
}

// the ide and ipl files gta.dat and default.dat load, theirs and the mods', by file name
static void FindLevelFiles(SScan& scan, const std::map<std::string, SReadme>& readmes, std::map<std::string, std::set<std::string>>& levelFiles)
{
    const CDataFileInfo* pInfo = FindDataFileInfo("gta.dat");
    CDataStore store;
    std::string text;
    for (const char* pLevel : {"data/default.dat", "data/gta.dat"})
    {
        if (ReadGameFile(pLevel, text))
            ParseDataText(pInfo->pTraits, text, store);
        auto it = scan.targets.find(pLevel);
        if (it == scan.targets.end())
            continue;
        for (const SModInput* pFile : it->second.files)
        {
            if (ReadFileText(pFile->absPath.c_str(), text))
                ParseDataText(pInfo->pTraits, text, store);
        }
    }
    for (const auto& readme : readmes)
    {
        for (const SReadmeLine& line : readme.second.lines)
        {
            CDataEntry entry;
            if (line.kind == README_GTADAT && pInfo->pTraits->ParseReadmeLine(line.kind, line.text, entry))
                store.Set(std::move(entry));
        }
    }

    for (const CDataEntry& entry : store.GetEntries())
    {
        if (entry.group != "IDE" && entry.group != "IPL")
            continue;
        std::string path = NormaliseGamePath(entry.key.c_str() + entry.group.size() + 1);
        levelFiles[GetFileNamePart(path)].insert(path);
    }
}

// where a mod's ide or ipl goes: the one gta.dat file of its name, else its path from its data folder (std.data's
// find_gta_path and lazy_gta's realigning)
static std::string FindLevelFilePath(const std::string& relPath, const std::map<std::string, std::set<std::string>>& levelFiles)
{
    std::string dataPath = FindDataFolderPath(relPath);
    auto it = levelFiles.find(GetFileNamePart(relPath));
    if (it != levelFiles.end())
    {
        if (it->second.size() == 1)
            return *it->second.begin();
        if (it->second.count(dataPath))
            return dataPath;
    }
    return dataPath;
}

static bool IsBinaryIpl(const std::string& path)
{
    char magic[4];
    FILE* pFile = GameFOpen(path.c_str(), "rb");
    if (!pFile)
        return false;
    bool bBinary = fread(magic, 4, 1, pFile) == 1 && !memcmp(magic, "bnry", 4);
    fclose(pFile);
    return bBinary;
}

// the vehicles' model names, for carcols' and carmods' readme lines, which std.data matched to the game's models
static void FindVehicleNames(const STarget* pVehicles, const std::string& gamePath, std::set<std::string>& names)
{
    CDataTraits* pTraits = GetIdeTraits();
    CDataStore store;
    std::string text;
    if (ReadGameFile(gamePath, text))
        ParseDataText(pTraits, text, store);
    if (pVehicles)
    {
        for (const SModInput* pFile : pVehicles->files)
        {
            if (ReadFileText(pFile->absPath.c_str(), text))
                ParseDataText(pTraits, text, store);
        }
        AddReadmeLines(pTraits, pVehicles->readme, store);
    }

    std::vector<std::string> tokens;
    for (const CDataEntry& entry : store.GetEntries())
    {
        SplitDataTokens(entry.text, tokens);
        if (entry.group == "cars" && tokens.size() >= 2)
            names.insert(LowerDataString(tokens[1]));
    }
}

struct SCacheEntry
{
    std::string fileName;
    uint64 signature;
};

static void LoadCacheList(std::unordered_map<std::string, SCacheEntry>& list)
{
    std::string text;
    if (!ReadFileText((s_cacheDir + "data.cache").c_str(), text))
        return;

    size_t pos = 0;
    bool bVersion = false;
    while (pos < text.size())
    {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos)
            end = text.size();
        std::string line(text, pos, end - pos);
        pos = end + 1;

        if (!bVersion)
        {
            bVersion = line == "version " + std::to_string(DATA_CACHE_VERSION);
            if (!bVersion)
                return;
            continue;
        }
        size_t tab1 = line.find('\t');
        size_t tab2 = tab1 == std::string::npos ? tab1 : line.find('\t', tab1 + 1);
        if (tab2 == std::string::npos)
            continue;
        list[line.substr(0, tab1)] = {line.substr(tab1 + 1, tab2 - tab1 - 1), strtoull(line.c_str() + tab2 + 1, NULL, 16)};
    }
}

// the merged file for the target, the cached one if its files didn't change
static bool MakeMergedFile(const std::string& gamePath, const STarget& target, const std::unordered_map<std::string, SCacheEntry>& cacheList,
                           std::unordered_map<std::string, SCacheEntry>& newCacheList)
{
    std::string gameText;
    bool bGameFile = ReadGameFile(gamePath, gameText);

    uint64 signature = HashData(0xcbf29ce484222325ull, gamePath.c_str(), gamePath.size() + 1);
    signature = HashString(signature, gameText);
    for (const SModInput* pFile : target.files)
    {
        signature = HashString(signature, pFile->absPath);
        signature = HashData(signature, &pFile->size, sizeof(pFile->size));
        signature = HashData(signature, &pFile->time, sizeof(pFile->time));
    }
    for (const SReadmeLine* pLine : target.readme)
    {
        signature = HashData(signature, &pLine->kind, sizeof(pLine->kind));
        signature = HashString(signature, pLine->text);
    }

    std::string fileName = GetCacheFileName(gamePath);
    std::string path = s_cacheDir + "data/" + fileName;
    newCacheList[gamePath] = {fileName, signature};

    uint64 size;
    int64 time;
    auto it = cacheList.find(gamePath);
    if (it != cacheList.end() && it->second.signature == signature && it->second.fileName == fileName && StatFile(path, size, time))
        return true;

    std::string text;
    if (!target.pTraits)
    {
        // a mod's file samp.saa has one of the name of, copied so the archive's doesn't come first
        if (!ReadFileText(target.files.back()->absPath.c_str(), text))
            return false;
    }
    else
    {
        CDataTraits* pTraits = target.pTraits;
        CModLoader::Log("Merging data file \"%s\" (%d files, %d readme lines)", gamePath.c_str(), (int32)target.files.size(), (int32)target.readme.size());

        std::vector<CDataStore> stores(1 + target.files.size() + (target.readme.empty() ? 0 : 1));
        if (bGameFile)
            ParseDataText(pTraits, gameText, stores[0]);
        for (size_t i = 0; i < target.files.size(); i++)
        {
            if (!ReadFileText(target.files[i]->absPath.c_str(), text))
            {
                CModLoader::Log("Warning: Failed to read data file \"%s\".", target.files[i]->absPath.c_str());
                return false;
            }
            ParseDataText(pTraits, text, stores[1 + i]);
        }
        if (!target.readme.empty())
        {
            CDataStore& readmeStore = stores.back();
            readmeStore = stores[0];
            AddReadmeLines(pTraits, target.readme, readmeStore);
        }

        std::vector<const CDataStore*> storeList;
        for (CDataStore& store : stores)
        {
            pTraits->Finish(store);
            storeList.push_back(&store);
        }
        text = MergeStores(pTraits, storeList, !target.readme.empty());
    }

    if (!WriteFileText(path, text))
    {
        CModLoader::Log("Warning: Failed to write merged data file \"%s\".", path.c_str());
        newCacheList.erase(gamePath);
        return false;
    }
    return true;
}

void CModData::Init()
{
    Rescan();
}

void CModData::Rescan()
{
    s_paths.clear();
    ms_bActive = false;
    if (!CModLoader::IsActive())
        return;

    SScan scan;
    CModFiles::ForEachFile(AddModFile, &scan);
    for (const auto& table : scan.tables)
    {
        STarget& target = scan.targets[table.second->pGamePath];
        target.fileName = table.second->pFileName;
        target.pTraits = table.second->pTraits;
        target.files.push_back(&scan.inputs[table.first]);
    }
    if (scan.targets.empty() && scan.ides.empty() && scan.ipls.empty() && scan.readmes.empty())
        return;

    const std::string& root = CModLoader::GetRootPath();
    s_gameDir = fs::path(root).parent_path().string() + "/";
    s_cacheDir = root + "/.data/cache/";
    std::error_code error;
    fs::create_directories(s_cacheDir + "data", error);

    std::map<std::string, SReadme> readmes;
    LoadReadmes(scan, readmes);

    // the ide and ipl files, where gta.dat has them
    bool bReadmeIdes = false;
    for (const auto& readme : readmes)
    {
        for (const SReadmeLine& line : readme.second.lines)
            bReadmeIdes |= line.kind == README_IDE_CARS || line.kind == README_IDE_PEDS || line.kind == README_IDE_VEHMODS;
    }
    std::map<std::string, std::set<std::string>> levelFiles;
    if (!scan.ides.empty() || !scan.ipls.empty() || bReadmeIdes)
        FindLevelFiles(scan, readmes, levelFiles);

    for (size_t index : scan.ides)
    {
        const SModInput& input = scan.inputs[index];
        std::string gamePath = FindLevelFilePath(input.relPath, levelFiles);
        if (gamePath.empty())
        {
            CModLoader::Log("Warning: No level file entry for \"%s\", it isn't loaded.", input.absPath.c_str());
            continue;
        }
        STarget& target = scan.targets[gamePath];
        target.fileName = GetFileNamePart(gamePath);
        target.pTraits = GetIdeTraits();
        target.files.push_back(&input);
    }
    for (size_t index : scan.ipls)
    {
        // binary ipls are streamed, CModFiles has them
        const SModInput& input = scan.inputs[index];
        std::string gamePath = FindLevelFilePath(input.relPath, levelFiles);
        if (gamePath.empty() || IsBinaryIpl(input.absPath))
            continue;
        STarget& target = scan.targets[gamePath];
        target.fileName = GetFileNamePart(gamePath);
        target.pTraits = NULL;
        target.files.push_back(&input);
    }

    // the readmes' lines go to the files that take them
    auto findIde = [&](const char* pName, const char* pDefault) {
        auto it = levelFiles.find(pName);
        return it != levelFiles.end() && it->second.size() == 1 ? *it->second.begin() : std::string(pDefault);
    };
    std::string vehiclesIde = findIde("vehicles.ide", "data/vehicles.ide");
    std::map<int32, std::string> readmeTargets = {
        {README_GTADAT, "data/gta.dat"},
        {README_HANDLING, "data/handling.cfg"},
        {README_IDE_CARS, vehiclesIde},
        {README_IDE_PEDS, findIde("peds.ide", "data/peds.ide")},
        {README_IDE_VEHMODS, findIde("veh_mods.ide", "data/maps/veh_mods/veh_mods.ide")},
        {README_CARCOLS_CAR, "data/carcols.dat"},
        {README_CARCOLS_CAR4, "data/carcols.dat"},
        {README_CARMODS, "data/carmods.dat"},
        {README_WEAPON, "data/weapon.dat"},
    };
    std::vector<const SReadmeLine*> vehicleLines;
    for (size_t index : scan.readmes)
    {
        for (const SReadmeLine& line : readmes[scan.inputs[index].absPath].lines)
        {
            if (line.kind == README_CARCOLS_CAR || line.kind == README_CARCOLS_CAR4 || line.kind == README_CARMODS)
            {
                vehicleLines.push_back(&line);
                continue;
            }
            const std::string& gamePath = readmeTargets[line.kind];
            STarget& target = scan.targets[gamePath];
            if (target.fileName.empty())
            {
                target.fileName = GetFileNamePart(gamePath);
                target.pTraits = line.kind >= README_IDE_CARS && line.kind <= README_IDE_VEHMODS ? GetIdeTraits() : FindDataFileInfo(target.fileName.c_str())->pTraits;
            }
            if (DataFileTakesReadme(target.fileName.c_str(), line.kind))
                target.readme.push_back(&line);
        }
    }
    if (!vehicleLines.empty())
    {
        // a vehicle's colours and upgrades: of a vehicle the game has
        auto it = scan.targets.find(vehiclesIde);
        std::set<std::string> names;
        FindVehicleNames(it != scan.targets.end() ? &it->second : NULL, vehiclesIde, names);
        std::vector<std::string> tokens;
        for (const SReadmeLine* pLine : vehicleLines)
        {
            SplitDataTokens(pLine->text, tokens);
            if (!names.count(LowerDataString(tokens[0])))
                continue;
            const std::string& gamePath = readmeTargets[pLine->kind];
            STarget& target = scan.targets[gamePath];
            target.fileName = GetFileNamePart(gamePath);
            target.pTraits = FindDataFileInfo(target.fileName.c_str())->pTraits;
            target.readme.push_back(pLine);
        }
    }

    std::unordered_map<std::string, SCacheEntry> cacheList;
    std::unordered_map<std::string, SCacheEntry> newCacheList;
    LoadCacheList(cacheList);

    for (auto& pair : scan.targets)
    {
        const std::string& gamePath = pair.first;
        STarget& target = pair.second;
        if (target.files.empty() && target.readme.empty())
            continue;

        // one mod's file replaces the game's: the mod that comes last's. mod loader: so does a file std.data doesn't
        // merge. files in modloader/ open ahead of samp.saa, so it's used as it is
        if (target.readme.empty() && (target.files.size() == 1 || !target.pTraits))
        {
            s_paths[gamePath] = target.files.back()->absPath;
            CModLoader::Log("Data file \"%s\" is \"%s\"", gamePath.c_str(), target.files.back()->absPath.c_str());
            continue;
        }

        if (MakeMergedFile(gamePath, target, cacheList, newCacheList))
            s_paths[gamePath] = s_cacheDir + "data/" + GetCacheFileName(gamePath);
    }

    // the cache's list, and its files that aren't used anymore go
    std::string list = "version " + std::to_string(DATA_CACHE_VERSION) + "\n";
    std::set<std::string> used;
    char signature[32];
    for (const auto& entry : newCacheList)
    {
        snprintf(signature, sizeof(signature), "%llx", (unsigned long long)entry.second.signature);
        list += entry.first + "\t" + entry.second.fileName + "\t" + signature + "\n";
        used.insert(entry.second.fileName);
    }
    WriteFileText(s_cacheDir + "data.cache", list);
    for (const auto& file : fs::directory_iterator(s_cacheDir + "data", error))
    {
        if (!used.count(file.path().filename().string()))
            fs::remove(file.path(), error);
    }

    ms_bActive = !s_paths.empty();
}

void CModData::Shutdown()
{
    s_paths.clear();
    ms_bActive = false;
}

void CModData::GetStamps(std::unordered_map<std::string, std::string>& stamps)
{
    stamps.clear();
    for (const auto& path : s_paths)
    {
        uint64 size = 0;
        int64 time = 0;
        StatFile(path.second, size, time);
        stamps[path.first] = path.second + "|" + std::to_string(size) + "|" + std::to_string(time);
    }
}

const char* CModData::FindPath(const char* pGamePath)
{
    auto it = s_paths.find(NormaliseGamePath(pGamePath));
    return it != s_paths.end() ? it->second.c_str() : NULL;
}
