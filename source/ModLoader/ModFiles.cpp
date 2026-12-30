#include "ModFiles.h"

#include "../Core/CdStream.h"
#include "../Core/Charset.h"
#include "../Core/Directory.h"
#include "../Core/FileMgr.h"
#include "../Core/Platform/platform.h"
#include "../Core/ZstdStream.h"
#include "ModLoader.h"

#include <SDL3/SDL.h>
#include <unordered_map>
#include <unordered_set>

#include <algorithm>
#include <memory>
#include <stdio.h>
#include <string.h>

bool CModFiles::ms_bActive;
bool CModFiles::ms_bHasTexts;

static std::vector<std::unique_ptr<CModFile>> s_files;
static std::vector<const CModFile*> s_streamFiles;
// file name -> the replacing file's path, the last mod's
static std::unordered_map<std::string, const char*> s_byName;
// models/txd's dictionaries by file name (std.sprites)
static std::unordered_map<std::string, const char*> s_sprites;
// RegisterOverride's, by the whole game path and by the file name
static std::unordered_map<std::string, const char*> s_overrides;
static std::unordered_map<std::string, const char*> s_overrideNames;
// fxt keys, uppercase and at most 7 characters as gxt keys are
static std::unordered_map<std::string, const char*> s_texts;
// the strings handed out, kept for good: pointers from Resolve and GetText outlive a rescan
static std::unordered_set<std::string> s_strings;
// the game folder, normalised, with a trailing slash
static std::string s_rootPath;
// Resolve runs on any thread (audio's, the loading thread), a rescan rebuilds the maps
static SDL_RWLock* s_pLock;

// the gxt key length fxt keys are cut to (the original's hash took the first 7 characters)
#define FXT_KEY_LENGTH 7

// an .img's directory: "VER2", the entry count, then the entries
static const char s_archiveTag[4] = {'V', 'E', 'R', '2'};
static const size_t ARCHIVE_HEADER_SIZE = 8;
// a packed archive's, after its .img
#define PACKED_EXTENSION ".zst"

static char ToLowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static char ToUpperAscii(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

// lowercase, '/' separated, no doubled separators or "./", no trailing spaces or dots (windows drops them and the
// data's lists have names with them)
static std::string NormalisePath(const char* path)
{
    std::string out;
    out.reserve(strlen(path));
    for (const char* p = path; *p; p++)
    {
        char c = *p == '\\' ? '/' : ToLowerAscii(*p);
        if (c == '/')
        {
            if (!out.empty() && out.back() == '/')
                continue;
            if (out.size() == 1 && out[0] == '.')
            {
                out.clear();
                continue;
            }
            if (out.size() >= 2 && out[out.size() - 1] == '.' && out[out.size() - 2] == '/')
            {
                out.pop_back();
                continue;
            }
        }
        out.push_back(c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
        out.pop_back();
    return out;
}

static bool IsAbsolutePath(const char* path)
{
    return path[0] == '/' || path[0] == '\\' || (path[0] != '\0' && path[1] == ':');
}

static const char* GetFileName(const std::string& path)
{
    size_t slash = path.rfind('/');
    return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}

static const char* GetExtension(const char* name)
{
    const char* dot = strrchr(name, '.');
    return dot ? dot + 1 : "";
}

static bool StartsWith(const std::string& text, const char* prefix)
{
    return text.compare(0, strlen(prefix), prefix) == 0;
}

const char* CModFiles::KeepString(const std::string& text)
{
    return s_strings.insert(text).first->c_str();
}

bool CModFiles::IsPacked(const std::string& absPath)
{
    static const char extension[] = ".img" PACKED_EXTENSION;
    size_t length = sizeof(extension) - 1;
    return absPath.size() > length && SDL_strcasecmp(absPath.c_str() + absPath.size() - length, extension) == 0;
}

SDL_IOStream* CModFiles::OpenStream(const std::string& absPath)
{
    if (IsPacked(absPath))
        return ZstdIOFromFile(absPath.c_str());
#ifdef PLATFORM_WINDOWS
    // fix: sdl takes utf-8, the paths are in the system's charset. A user or game folder with other letters wasn't opened
    std::string utf8(absPath.size() * UTF8_MAX_CHAR + 1, '\0');
    SystemToUtf8(absPath.c_str(), utf8.data(), utf8.size());
    return SDL_IOFromFile(utf8.c_str(), "rb");
#else
    return SDL_IOFromFile(absPath.c_str(), "rb");
#endif
}

// the files std.fx loads by name, wherever they are
static const char* const s_fxFiles[] = {
    "loadscs.txd", "hud.txd",    "fonts.txd",    "pcbtns.txd",   "fronten1.txd", "fronten2.txd", "fronten_pc.txd", "vehicle.txd",  "particle.txd", "effectspc.txd",
    "effects.fxp", "plant1.txd", "grass0_1.dff", "grass0_2.dff", "grass0_3.dff", "grass0_4.dff", "grass1_1.dff",   "grass1_2.dff", "grass1_3.dff", "grass1_4.dff",
};

// the generic files the game never loads, which std.fx keeps from the streaming so they take no ids
static const char* const s_unusedFiles[] = {
    "fronten3.txd", "misc.txd",     "wheels.txd",   "wheels.dff",   "zonecylb.dff", "hoop.dff",     "arrow.dff",    "air_vlo.dff", "plant1.dff",   "grass2_1.dff",
    "grass2_2.dff", "grass2_3.dff", "grass2_4.dff", "grass3_1.dff", "grass3_2.dff", "grass3_3.dff", "grass3_4.dff", "peds.col",    "vehicles.col",
};

// the audio configuration files, CModAudio's
static const char* const s_audioFiles[] = {
    "strmpaks.dat", "traklkup.dat", "bankslot.dat", "banklkup.dat", "pakfiles.dat", "eventvol.dat",
};

static bool IsInList(const char* name, const char* const* list, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(name, list[i]) == 0)
            return true;
    }
    return false;
}

// a binary ipl starts with "bnry", a text one is std.data's
static bool IsBinaryIpl(const std::string& absPath)
{
    FILE* file = GameFOpen(absPath.c_str(), "rb");
    if (!file)
        return false;
    char magic[4];
    bool bBinary = fread(magic, sizeof(magic), 1, file) == 1 && memcmp(magic, "bnry", 4) == 0;
    fclose(file);
    return bBinary;
}

static eModFileType ClassifyFile(const CModFile& file)
{
    const char* name = file.GetName();
    const char* ext = GetExtension(name);
    const std::string& key = file.key;

    if (strcmp(ext, "img") == 0)
        return MODFILE_ARCHIVE;

    std::string folder;
    if (file.nameOffset != 0)
    {
        size_t start = key.rfind('/', file.nameOffset - 2);
        start = start == std::string::npos ? 0 : start + 1;
        folder = key.substr(start, file.nameOffset - 1 - start);
    }
    const char* folderExt = GetExtension(folder.c_str());

    // audio: the banks' wavs, the paks and streams (no extension), their configuration and anything in an audio folder
    if (ext[0] == '\0' || strcmp(ext, "wav") == 0 || StartsWith(key, "audio/") || key.find("/audio/") != std::string::npos || StartsWith(folder, "bank_") ||
        IsInList(name, s_audioFiles, SDL_arraysize(s_audioFiles)))
        return MODFILE_AUDIO;

    // cutscenes' archive: its dat and ifp files aren't the streaming's
    if (folder == "cuts.img")
        return MODFILE_IGNORED;

    // std.fx (the first of the plugins to see these)
    if (IsInList(name, s_fxFiles, SDL_arraysize(s_fxFiles)))
        return MODFILE_GENERIC;
    if (IsInList(name, s_unusedFiles, SDL_arraysize(s_unusedFiles)))
        return MODFILE_IGNORED;

    // std.sprites. any dictionary in a txd folder is a script's, the original took only those under
    // models/txd with a short name and left the rest for iii and vc's splash screens
    if (strcmp(ext, "txd") == 0 && folder == "txd")
        return MODFILE_SPRITE;

    if (strcmp(ext, "fxt") == 0)
        return MODFILE_FXT;

    // std.stream. ped.ifp is loaded from anim, not streamed
    if (strcmp(name, "ped.ifp") == 0)
        return MODFILE_GENERIC;

    bool bDff = strcmp(ext, "dff") == 0;
    bool bTxd = strcmp(ext, "txd") == 0;
    bool bCol = strcmp(ext, "col") == 0;
    bool bIpl = strcmp(ext, "ipl") == 0;
    bool bDat = strcmp(ext, "dat") == 0;
    bool bIfp = strcmp(ext, "ifp") == 0;
    bool bRrr = strcmp(ext, "rrr") == 0;
    bool bScm = strcmp(ext, "scm") == 0;
    if (!(bDff || bTxd || bCol || bIpl || bDat || bIfp || bRrr || bScm))
        return MODFILE_GENERIC;

    bool bPlayer = folder == "player.img" || folder == "player_img";
    bool bInImg = strcmp(folderExt, "img") == 0;

    // scripts (main.scm and the streamed ones) and vehicle recordings aren't loaded from mods
    if (bScm || bRrr)
        return MODFILE_IGNORED;

    if (bDat)
    {
        // nodes only from an img folder, a nodes*.dat elsewhere could be data/paths' (std.data's)
        int32 region;
        char tail;
        if (!bInImg)
            return MODFILE_GENERIC;
        if (sscanf(name, "nodes%d.da%c", &region, &tail) != 2 || region < 0 || region >= 64)
            return MODFILE_IGNORED;
        return MODFILE_STREAM;
    }

    if (bIpl && !bInImg && !bPlayer && !IsBinaryIpl(file.absPath))
        return MODFILE_GENERIC;

    if (bPlayer && (bDff || bTxd))
        return MODFILE_CLOTHES;
    return MODFILE_STREAM;
}

static eModFileType Classify(const CModFile& file)
{
    eModFileType type = ClassifyFile(file);
    // an archive's entries are only read through the streaming, the rest can't be opened by a path
    if (file.bInArchive && type != MODFILE_STREAM && type != MODFILE_CLOTHES)
        return MODFILE_IGNORED;
    return type;
}

static void AddFile(const CMod& mod, const std::string& relPath, const std::string& absPath, const DirectoryEntry& entry)
{
    std::unique_ptr<CModFile> pFile(new CModFile);
    pFile->pMod = &mod;
    pFile->relPath = relPath;
    pFile->absPath = absPath;
    pFile->key = NormalisePath(relPath.c_str());
    pFile->nameOffset = GetFileName(pFile->key) - pFile->key.c_str();
    pFile->type = MODFILE_IGNORED;
    pFile->size = entry.size;
    pFile->writeTime = entry.writeTime;
    pFile->offset = 0;
    pFile->bInArchive = false;
    s_files.push_back(std::move(pFile));
}

// an .img's entries, as files in a folder of its name (std.stream's img folders), each its sectors in the archive
static void AddArchiveEntries(const CModFile& archive, std::vector<std::unique_ptr<CModFile>>& files)
{
    SDL_IOStream* pStream = CModFiles::OpenStream(archive.absPath);
    if (!pStream)
    {
        CModLoader::Log("Warning: Failed to open \"%s\"", archive.absPath.c_str());
        return;
    }

    // a packed one's is the unpacked size
    uint64 size = (uint64)std::max<Sint64>(SDL_GetIOSize(pStream), 0);
    char tag[4];
    uint32 numEntries = 0;
    if (SDL_ReadIO(pStream, tag, sizeof(tag)) != sizeof(tag) || memcmp(tag, s_archiveTag, sizeof(tag)) != 0 ||
        SDL_ReadIO(pStream, &numEntries, sizeof(numEntries)) != sizeof(numEntries) || ARCHIVE_HEADER_SIZE + (uint64)numEntries * sizeof(CDirectory::DirectoryInfo) > size)
    {
        CModLoader::Log("Warning: \"%s\" isn't an archive the game reads (VER2), it's left out", archive.absPath.c_str());
        SDL_CloseIO(pStream);
        return;
    }

    std::vector<CDirectory::DirectoryInfo> entries(numEntries);
    size_t numRead = numEntries != 0 ? SDL_ReadIO(pStream, entries.data(), numEntries * sizeof(CDirectory::DirectoryInfo)) / sizeof(CDirectory::DirectoryInfo) : 0;
    SDL_CloseIO(pStream);
    if (numRead != numEntries)
    {
        CModLoader::Log("Warning: Failed to read the directory of \"%s\"", archive.absPath.c_str());
        return;
    }

    int32 numBad = 0;
    for (CDirectory::DirectoryInfo& entry : entries)
    {
        entry.name[sizeof(entry.name) - 1] = '\0';
        // the size the game takes (CStreaming::LoadCdDirectory)
        uint32 sectors = entry.realSize != 0 ? entry.realSize : entry.size;
        uint64 offset = (uint64)entry.posn * CDSTREAM_SECTOR_SIZE;
        uint64 bytes = (uint64)sectors * CDSTREAM_SECTOR_SIZE;
        if (entry.name[0] == '\0' || sectors == 0 || offset + bytes > size)
        {
            numBad++;
            continue;
        }

        std::unique_ptr<CModFile> pFile(new CModFile);
        pFile->pMod = archive.pMod;
        pFile->relPath = archive.relPath + "/" + entry.name;
        pFile->absPath = archive.absPath;
        pFile->key = NormalisePath(pFile->relPath.c_str());
        pFile->nameOffset = GetFileName(pFile->key) - pFile->key.c_str();
        pFile->type = MODFILE_IGNORED;
        pFile->size = bytes;
        pFile->writeTime = archive.writeTime;
        pFile->offset = offset;
        pFile->bInArchive = true;
        if (!CModLoader::IsFileIgnored(*pFile->pMod, pFile->key.c_str()))
            files.push_back(std::move(pFile));
    }
    if (numBad != 0)
        CModLoader::Log("Warning: %d entries of \"%s\" are empty or past its end", numBad, archive.absPath.c_str());
}

static void WalkFolder(const CMod& mod, const std::string& absDir, const std::string& relDir)
{
    Directory* pDirectory = OpenDirectory(absDir.c_str());
    if (!pDirectory)
        return;

    std::vector<DirectoryEntry> entries;
    DirectoryEntry entry;
    while (ReadDirectory(pDirectory, &entry))
    {
        // ".", "..", hidden folders; a nested modloader folder's mods are CModLoader's own
        if (entry.name[0] == '.' || (entry.isDirectory && NormalisePath(entry.name) == "modloader"))
            continue;
        entries.push_back(entry);
    }
    CloseDirectory(pDirectory);

    // the same order on every system
    std::sort(entries.begin(), entries.end(), [](const DirectoryEntry& a, const DirectoryEntry& b) { return NormalisePath(a.name) < NormalisePath(b.name); });

    for (const DirectoryEntry& found : entries)
    {
        std::string absPath = absDir + PATH_SEPARATOR_STRING + found.name;
        std::string relPath = relDir.empty() ? std::string(found.name) : relDir + "/" + found.name;
        if (!found.isDirectory && CModFiles::IsPacked(found.name))
        {
            // the .img itself wins, as in the game's own folders
            relPath.resize(relPath.size() - strlen(PACKED_EXTENSION));
            std::string name = NormalisePath(GetFileName(relPath));
            if (std::any_of(entries.begin(), entries.end(), [&](const DirectoryEntry& other) { return !other.isDirectory && NormalisePath(other.name) == name; }))
                continue;
        }
        if (found.isDirectory)
            WalkFolder(mod, absPath, relPath);
        else
            AddFile(mod, relPath, absPath, found);
    }
}

// fxt: "KEY text" lines, '#' starts a comment
static void LoadFxt(const CModFile& file)
{
    FILE* fp = GameFOpen(file.absPath.c_str(), "r");
    if (!fp)
        return;

    char line[1024];
    while (fgets(line, sizeof(line), fp))
    {
        char* key = NULL;
        char* value = NULL;
        for (char* p = line; *p; p++)
        {
            if (*p == '#' || *p == '\r' || *p == '\n')
            {
                *p = '\0';
                break;
            }
            if (!key)
            {
                if (*p == ' ' || (*p >= '\t' && *p <= '\r'))
                {
                    *p = '\0';
                    key = line;
                }
            }
            else if (!value)
                value = p;
        }
        if (!key || !value)
            continue;

        // trailing whitespace off, as cleo
        char* end = value + strlen(value);
        while (end > value && (end[-1] == ' ' || (end[-1] >= '\t' && end[-1] <= '\r')))
            end--;
        *end = '\0';

        std::string upper;
        for (const char* k = key; *k && upper.size() < FXT_KEY_LENGTH; k++)
            upper.push_back(ToUpperAscii(*k));
        s_texts[upper] = CModFiles::KeepString(value);
    }
    fclose(fp);
}

static void BuildIndex()
{
    s_files.clear();
    s_streamFiles.clear();
    s_byName.clear();
    s_sprites.clear();
    s_texts.clear();

    char root[GAME_MAX_PATH];
    snprintf(root, sizeof(root), "%s", CFileMgr::GetRootDirectory());
    // the root ends in a backslash, which comes out as the slash
    s_rootPath = NormalisePath(root);
    if (!s_rootPath.empty() && s_rootPath.back() != '/')
        s_rootPath.push_back('/');

    if (!CModLoader::IsActive())
        return;

    for (const CMod* pMod : CModLoader::GetActiveMods())
        WalkFolder(*pMod, pMod->path, "");

    // the profile's IgnoreFiles
    s_files.erase(
        std::remove_if(s_files.begin(), s_files.end(), [](const std::unique_ptr<CModFile>& pFile) { return CModLoader::IsFileIgnored(*pFile->pMod, pFile->key.c_str()); }),
        s_files.end());

    // the archives' entries follow them, in their place in the load order
    std::vector<std::unique_ptr<CModFile>> files;
    files.reserve(s_files.size());
    int32 numArchives = 0;
    for (auto& pFile : s_files)
    {
        bool bArchive = strcmp(GetExtension(pFile->GetName()), "img") == 0;
        files.push_back(std::move(pFile));
        if (bArchive)
        {
            AddArchiveEntries(*files.back(), files);
            numArchives++;
        }
    }
    s_files.swap(files);

    for (const auto& pFile : s_files)
    {
        CModFile& file = *pFile;
        file.type = Classify(file);
        switch (file.type)
        {
            case MODFILE_GENERIC:
                s_byName[file.GetName()] = CModFiles::KeepString(file.absPath);
                break;
            case MODFILE_SPRITE:
                s_sprites[file.GetName()] = CModFiles::KeepString(file.absPath);
                break;
            case MODFILE_STREAM:
            case MODFILE_CLOTHES:
                s_streamFiles.push_back(&file);
                break;
            case MODFILE_FXT:
                LoadFxt(file);
                break;
            default:
                break;
        }
    }

    CModLoader::Log("Mod files: %d (%d archives' entries among them), %d replace game files, %d streamed, %d script textures, %d texts", (int32)s_files.size(), numArchives,
                    (int32)s_byName.size(), (int32)s_streamFiles.size(), (int32)s_sprites.size(), (int32)s_texts.size());
}

void CModFiles::UpdateState()
{
    CModFiles::ms_bActive = !s_byName.empty() || !s_sprites.empty() || !s_overrides.empty() || !s_streamFiles.empty();
    CModFiles::ms_bHasTexts = !s_texts.empty();
}

void CModFiles::Init()
{
    if (!s_pLock)
        s_pLock = SDL_CreateRWLock();

    SDL_LockRWLockForWriting(s_pLock);
    BuildIndex();
    UpdateState();
    SDL_UnlockRWLock(s_pLock);
}

void CModFiles::Rescan()
{
    if (!s_pLock)
        return;

    SDL_LockRWLockForWriting(s_pLock);
    BuildIndex();
    UpdateState();
    SDL_UnlockRWLock(s_pLock);
    // mod loader: the streaming's entries follow the new files in CModLoader's refresh
}

void CModFiles::Shutdown()
{
    if (!s_pLock)
        return;

    SDL_LockRWLockForWriting(s_pLock);
    ms_bActive = false;
    ms_bHasTexts = false;
    s_files.clear();
    s_streamFiles.clear();
    s_byName.clear();
    s_sprites.clear();
    s_texts.clear();
    s_overrides.clear();
    s_overrideNames.clear();
    SDL_UnlockRWLock(s_pLock);
    // s_strings stays: the game may still hold its pointers
}

void CModFiles::ForEachFile(void (*cb)(const CMod& mod, const char* relPath, const char* absPath, void* user), void* user)
{
    for (const auto& pFile : s_files)
    {
        if (!pFile->bInArchive)
            cb(*pFile->pMod, pFile->relPath.c_str(), pFile->absPath.c_str(), user);
    }
}

void CModFiles::GetStamps(std::unordered_map<std::string, std::string>& stamps)
{
    stamps.clear();
    std::string& texts = stamps["t:"];
    for (const auto& pFile : s_files)
    {
        const CModFile& file = *pFile;
        std::string stamp = file.absPath + "|" + std::to_string(file.size) + "|" + std::to_string(file.writeTime);
        // later mods' files win, as in the maps
        if (file.type == MODFILE_GENERIC)
            stamps[std::string("g:") + file.GetName()] = stamp;
        else if (file.type == MODFILE_SPRITE)
            stamps[std::string("s:") + file.GetName()] = stamp;
        else if (file.type == MODFILE_FXT)
            texts += stamp + "\n";
    }
}

const std::vector<const CModFile*>& CModFiles::GetStreamFiles()
{
    return s_streamFiles;
}

void CModFiles::RegisterOverride(const char* gamePath, const char* realPath)
{
    if (!s_pLock)
        s_pLock = SDL_CreateRWLock();

    std::string key = NormalisePath(gamePath);

    SDL_LockRWLockForWriting(s_pLock);
    const char* real = KeepString(realPath);
    s_overrides[key] = real;
    s_overrideNames[GetFileName(key)] = real;
    UpdateState();
    SDL_UnlockRWLock(s_pLock);
}

template <class T>
static const char* FindIn(const T& map, const char* key)
{
    auto it = map.find(key);
    return it != map.end() ? it->second : NULL;
}

// key: a normalised path relative to the game folder
static const char* ResolveKey(const std::string& key)
{
    // the mods' own files are opened by their real paths
    if (key.empty() || StartsWith(key, "modloader/"))
        return NULL;

    const char* name = GetFileName(key);

    SDL_LockRWLockForReading(s_pLock);
    const char* result = FindIn(s_overrides, key.c_str());
    if (!result)
        result = FindIn(s_overrideNames, name);
    if (!result && !s_sprites.empty() && key.compare(0, name - key.c_str(), "models/txd/") == 0)
        result = FindIn(s_sprites, name);
    if (!result)
        result = FindIn(s_byName, name);
    SDL_UnlockRWLock(s_pLock);
    return result;
}

// a normalised absolute path to one relative to the game folder, false if it's outside it
static bool MakeRelative(std::string& path)
{
    if (s_rootPath.empty() || path.compare(0, s_rootPath.size(), s_rootPath) != 0)
        return false;
    path.erase(0, s_rootPath.size());
    return true;
}

const char* CModFiles::Resolve(const char* gamePath)
{
    if (!ms_bActive || !gamePath || !gamePath[0])
        return NULL;

    std::string key = NormalisePath(gamePath);
    if (IsAbsolutePath(gamePath) && !MakeRelative(key))
        return NULL;
    return ResolveKey(key);
}

const char* CModFiles::ResolveOpenPath(const char* path, const char* mode)
{
    // only reads: what the game writes (settings, saves) stays the game's
    if (!path || !path[0] || !mode || mode[0] != 'r' || strchr(mode, '+'))
        return NULL;

    // the user's folder and anything else outside the game's isn't the mods'
    std::string key = NormalisePath(path);
    if (IsAbsolutePath(path) && !MakeRelative(key))
        return NULL;
    // the mods' own files (and the merged ones in the cache) are opened as they are, samp.saa doesn't come first
    if (StartsWith(key, "modloader/"))
        return path;
    return ResolveKey(key);
}

const char* CModFiles::FindText(const char* key)
{
    char upper[FXT_KEY_LENGTH + 1];
    int32 i;
    for (i = 0; i < FXT_KEY_LENGTH && key[i]; i++)
        upper[i] = ToUpperAscii(key[i]);
    upper[i] = '\0';
    return FindIn(s_texts, upper);
}
