// Mod Loader built into the game: the folder, its settings, the profile and the mods (the original's loader.cpp,
// config.cpp, folder.cpp, profiles.cpp and logging.cpp). Mods aren't loaded from here
#include "ModLoader.h"

#include "../App/Input/Keyboard.h"
#include "../Core/Platform/platform.h"
#include "../Core/_stl_extensions.h"
#include "DataMerge.h"
#include "ModAudio.h"
#include "ModFiles.h"
#include "ModLoaderIni.h"
#include "ModLoaderMenu.h"

#include <mutex>
#include <unordered_map>

#include <algorithm>
#include <ctype.h>
#include <map>
#include <memory>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// mod loader: the original's defaults (loader.hpp, loader.cpp)
#define MODLOADER_DEFAULT_PRIORITY 50
#define MODLOADER_DEFAULT_PRIORITY_LIMIT 100
#define MODLOADER_DEFAULT_PROFILE "Default"
#define MODLOADER_DEFAULT_MAX_LOG_SIZE 5242880 // 5 MiB
#define MODLOADER_DEFAULT_REFRESH_KEY 0x73     // VK_F4
// profiles inherit from each other, this many levels at most (a loop in Parents stops there)
#define MODLOADER_MAX_PROFILE_DEPTH 16
// modloader folders in mods, this many levels deep at most
#define MODLOADER_MAX_FOLDER_DEPTH 8

bool CModLoader::ms_bEnableMenu = true;
bool CModLoader::ms_bEnablePlugins = true;
bool CModLoader::ms_bEnableLog = true;
bool CModLoader::ms_bImmediateFlushLog = false;
uint32 CModLoader::ms_nMaxLogSize = MODLOADER_DEFAULT_MAX_LOG_SIZE;
int32 CModLoader::ms_nRefreshKey = MODLOADER_DEFAULT_REFRESH_KEY;
bool CModLoader::ms_bAutoRefresh = true;

struct CModLoaderFolder;

// a profile of a folder, its [Profiles.Name.*] sections in modloader.ini or in an ini in .profiles. Mod names and
// wildcards are lowered, the files' wildcards with '/'
struct CModLoaderProfile
{
    CModLoaderFolder* pFolder = NULL;
    std::string name;
    std::string iniPath; // the file it came from, where its changes go (modloader.ini for one made)
    bool bIgnoreAllSet = false;
    bool bIgnoreAll = false;
    bool bExcludeAllSet = false;
    bool bExcludeAll = false;
    std::vector<std::string> parentNames; // Parents', lowered ("$current", "$none")
    std::map<std::string, int32> priorities;
    std::vector<std::string> ignoreMods;
    std::vector<std::string> ignoreFiles;
    std::vector<std::string> includeMods;
    std::vector<std::string> exclusiveMods;
    std::vector<CModLoaderProfile*> parents;
};

// a modloader folder: the game's, or one in a mod (the original's FolderInformation), with its own modloader.ini and
// .profiles
struct CModLoaderFolder
{
    std::string path;
    std::vector<std::unique_ptr<CModLoaderProfile>> profiles;
    CModLoaderProfile* pProfile = NULL;
    int32 priorityLimit = MODLOADER_DEFAULT_PRIORITY_LIMIT;
};

static bool s_bPresent;
static std::string s_rootPath;
// the game's folder first, then those in mods
static std::vector<std::unique_ptr<CModLoaderFolder>> s_folders;
static std::vector<std::unique_ptr<CMod>> s_mods;
static std::unordered_map<const CMod*, CModLoaderFolder*> s_modFolders;
static std::vector<CMod*> s_modsByName; // the game's folder's
static std::vector<CMod*> s_activeMods;

static std::mutex s_logMutex;
static FILE* s_pLogFile;
static uint32 s_logBytes;
static bool s_bLogOpened; // this run has written the log, so opening it again appends

// the original's to_bool: one character is false only as '0', anything longer only as "false"
static bool ToBool(const std::string& text)
{
    if (text.size() == 1)
        return text[0] != '0';
    return !EqualNoCase(text, "false");
}

static const char* BoolText(bool value)
{
    return value ? "true" : "false";
}

static std::string JoinPath(const std::string& a, const char* b)
{
    return a + PATH_SEPARATOR + b;
}

static bool IsSlash(char c)
{
    return c == '/' || c == '\\';
}

// the original's wildcards (wildcard.cpp), in any case: '?' is a character but a slash, '*' a run of them that goes
// into folders only while the pattern has had no folder, or as "**"; either side can end in a slash. The original's
// '*' handed itself the string and the rest of the pattern the wrong way round, here they're the right way
static bool MatchWildcard(const char* pPattern, const char* pString, bool bHadFolder = false)
{
    while (true)
    {
        char p = *pPattern++;
        switch (p)
        {
            case '\0':
                return *pString == '\0' || (IsSlash(*pString) && pString[1] == '\0');
            case '/':
            case '\\':
                if (!IsSlash(*pString))
                    return *pString == '\0' && *pPattern == '\0';
                pString++;
                bHadFolder = true;
                break;
            case '*':
            {
                bool bIntoFolders = !bHadFolder || *pPattern == '*';
                while (*pPattern == '*')
                    pPattern++;
                if (*pPattern == '\0')
                    return true;
                for (; *pString; pString++)
                {
                    if (MatchWildcard(pPattern, pString, bHadFolder))
                        return true;
                    if (IsSlash(*pString) && !bIntoFolders)
                        return false;
                }
                return false;
            }
            case '?':
                if (*pString == '\0' || IsSlash(*pString))
                    return false;
                pString++;
                break;
            default:
                if (tolower((unsigned char)*pString) != tolower((unsigned char)p))
                    return false;
                pString++;
                break;
        }
    }
}

static bool MatchWildcards(const std::string& name, const std::vector<std::string>& patterns)
{
    for (const std::string& pattern : patterns)
    {
        if (MatchWildcard(pattern.c_str(), name.c_str()))
            return true;
    }
    return false;
}

static std::string GetBasicConfigPath()
{
    return JoinPath(JoinPath(s_rootPath, ".data"), "config.ini");
}

// the original copies the .0 templates to a missing config
static void CopyTemplate(const std::string& templatePath, const std::string& path)
{
    if (GetPathType(path.c_str()) != PATH_NONE)
        return;
    CModLoaderIni ini;
    if (ini.Load(templatePath.c_str()) && !ini.Save(path.c_str()))
        CModLoader::Log("Warning: Failed to create \"%s\" from its template.", path.c_str());
}

// profiles

// the profile's own list and its parents' (not theirs), as the original's CallHierarchy
static bool IsOnList(const CModLoaderProfile& profile, const std::string& name, std::vector<std::string> CModLoaderProfile::* pList)
{
    if (MatchWildcards(name, profile.*pList))
        return true;
    for (const CModLoaderProfile* pParent : profile.parents)
    {
        if (MatchWildcards(name, pParent->*pList))
            return true;
    }
    return false;
}

static int32 GetPriority(const CModLoaderProfile& profile, const std::string& name)
{
    auto it = profile.priorities.find(name);
    if (it != profile.priorities.end())
        return it->second;
    for (const CModLoaderProfile* pParent : profile.parents)
    {
        it = pParent->priorities.find(name);
        if (it != pParent->priorities.end())
            return it->second;
    }
    return MODLOADER_DEFAULT_PRIORITY;
}

static bool IsIgnoringAll(const CModLoaderProfile& profile, int32 depth = 0)
{
    if (profile.bIgnoreAllSet)
        return profile.bIgnoreAll;
    if (depth < MODLOADER_MAX_PROFILE_DEPTH)
    {
        for (const CModLoaderProfile* pParent : profile.parents)
        {
            if (IsIgnoringAll(*pParent, depth + 1))
                return true;
        }
    }
    return false;
}

static bool IsExcludingAll(const CModLoaderProfile& profile, int32 depth = 0)
{
    if (profile.bExcludeAllSet)
        return profile.bExcludeAll;
    if (depth < MODLOADER_MAX_PROFILE_DEPTH)
    {
        for (const CModLoaderProfile* pParent : profile.parents)
        {
            if (IsExcludingAll(*pParent, depth + 1))
                return true;
        }
    }
    return false;
}

static bool IsInheritedFrom(const CModLoaderProfile& profile, const CModLoaderProfile& other, int32 depth = 0)
{
    if (depth >= MODLOADER_MAX_PROFILE_DEPTH)
        return false;
    for (const CModLoaderProfile* pParent : profile.parents)
    {
        if (pParent == &other || IsInheritedFrom(*pParent, other, depth + 1))
            return true;
    }
    return false;
}

// another profile of the folder has the mod in its ExclusiveMods, and this one doesn't inherit from it
static bool IsExcluded(const CModLoaderProfile& profile, const std::string& name)
{
    if (MatchWildcards(name, profile.exclusiveMods))
        return false;
    bool bFound = false;
    for (const auto& pOther : profile.pFolder->profiles)
    {
        if (pOther.get() != &profile && MatchWildcards(name, pOther->exclusiveMods))
        {
            bFound = true;
            if (IsInheritedFrom(profile, *pOther))
                return false;
        }
    }
    return bFound;
}

static bool IsIgnored(const CModLoaderProfile& profile, const std::string& name)
{
    if (IsIgnoringAll(profile) || IsExcluded(profile, name))
        return true;
    if (IsExcludingAll(profile))
        return !IsOnList(profile, name, &CModLoaderProfile::includeMods);
    return IsOnList(profile, name, &CModLoaderProfile::ignoreMods) || GetPriority(profile, name) == 0;
}

static std::string GetProfileSection(const CModLoaderProfile& profile, const char* pType)
{
    return "Profiles." + profile.name + "." + pType;
}

static CModLoaderProfile* FindProfile(CModLoaderFolder& folder, const std::string& name)
{
    for (const auto& pProfile : folder.profiles)
    {
        if (EqualNoCase(pProfile->name, name))
            return pProfile.get();
    }
    return NULL;
}

static CModLoaderProfile* AddProfile(CModLoaderFolder& folder, const std::string& name, const std::string& iniPath)
{
    if (CModLoaderProfile* pProfile = FindProfile(folder, name))
        return pProfile;
    folder.profiles.emplace_back(new CModLoaderProfile);
    folder.profiles.back()->pFolder = &folder;
    folder.profiles.back()->name = name;
    folder.profiles.back()->iniPath = iniPath;
    return folder.profiles.back().get();
}

static int32 ClampPriority(const CModLoaderFolder& folder, int32 priority)
{
    return std::max(0, std::min(priority, folder.priorityLimit));
}

static void ReadList(const CModLoaderIni& ini, const CModLoaderProfile& profile, const char* pType, std::vector<std::string>& list)
{
    CModLoaderIni::KeyList keys;
    ini.GetKeys(GetProfileSection(profile, pType).c_str(), keys);
    for (const auto& key : keys)
        list.push_back(ToLower(key.first));
}

static void ReadProfile(CModLoaderProfile& profile, const CModLoaderIni& ini)
{
    CModLoaderIni::KeyList keys;

    ini.GetKeys(GetProfileSection(profile, "Config").c_str(), keys);
    for (const auto& key : keys)
    {
        if (EqualNoCase(key.first, "IgnoreAllFiles") || EqualNoCase(key.first, "IgnoreAllMods"))
        {
            profile.bIgnoreAllSet = true;
            profile.bIgnoreAll = ToBool(key.second);
        }
        else if (EqualNoCase(key.first, "ExcludeAllMods"))
        {
            profile.bExcludeAllSet = true;
            profile.bExcludeAll = ToBool(key.second);
        }
        else if (EqualNoCase(key.first, "Parents"))
        {
            size_t start = 0;
            while (start <= key.second.size())
            {
                size_t end = key.second.find(',', start);
                if (end == std::string::npos)
                    end = key.second.size();
                std::string parent = key.second.substr(start, end - start);
                parent.erase(0, parent.find_first_not_of(" \t"));
                parent.erase(parent.find_last_not_of(" \t") + 1);
                if (!parent.empty())
                    profile.parentNames.push_back(ToLower(parent));
                start = end + 1;
            }
        }
        // UseIfModule isn't read: sa-mp is built into the exe, there's no module to look for
    }

    ini.GetKeys(GetProfileSection(profile, "Priority").c_str(), keys);
    for (const auto& key : keys)
    {
        int32 priority = ClampPriority(*profile.pFolder, (int32)strtol(key.second.c_str(), NULL, 0));
        if (priority != MODLOADER_DEFAULT_PRIORITY)
            profile.priorities[ToLower(key.first)] = priority;
    }

    ReadList(ini, profile, "IgnoreMods", profile.ignoreMods);
    ReadList(ini, profile, "IgnoreFiles", profile.ignoreFiles);
    ReadList(ini, profile, "IncludeMods", profile.includeMods);
    ReadList(ini, profile, "ExclusiveMods", profile.exclusiveMods);
    // the file paths come with '/'
    for (std::string& file : profile.ignoreFiles)
        std::replace(file.begin(), file.end(), '\\', '/');
}

static void ResolveParents(CModLoaderProfile& profile)
{
    profile.parents.clear();
    for (const std::string& parentName : profile.parentNames)
    {
        CModLoaderProfile* pParent = NULL;
        if (parentName == "$none")
        {
            profile.parents.clear();
            break;
        }
        else if (parentName == "$current")
            pParent = profile.pFolder->pProfile;
        else if (parentName[0] == '$')
            CModLoader::Log("Warning: Invalid special parent ('$')");
        else
            pParent = FindProfile(*profile.pFolder, parentName);

        if (!pParent)
            continue;
        if (pParent == &profile)
            CModLoader::Log("Warning: Profile \"%s\" references itself in inheritance.", profile.name.c_str());
        else if (std::find(profile.parents.begin(), profile.parents.end(), pParent) == profile.parents.end())
            profile.parents.push_back(pParent);
    }
}

// the profiles of an ini, the [Profiles.Name.Type] sections' names. A name the folder has already is the first one's,
// the one in modloader.ini or in the .profiles ini first by name
static void ReadProfiles(CModLoaderFolder& folder, const CModLoaderIni& ini, const std::string& path)
{
    std::vector<std::string> sections;
    ini.GetSections(sections);
    for (const std::string& section : sections)
    {
        size_t first = section.find('.');
        size_t second = first == std::string::npos ? std::string::npos : section.find('.', first + 1);
        if (second == std::string::npos || section.find('.', second + 1) != std::string::npos)
            continue;
        if (section.compare(0, first, "Profiles") != 0 || second == first + 1 || section[first + 1] == '$')
            continue;
        std::string name = section.substr(first + 1, second - first - 1);
        if (CModLoaderProfile* pProfile = FindProfile(folder, name))
        {
            // the same ini's sections in another case are the same profile
            if (pProfile->iniPath != path)
                CModLoader::Log("Warning: Failed to read profile named \"%s\" at \"%s\". Profile already exists elsewhere.", name.c_str(), path.c_str());
            continue;
        }
        ReadProfile(*AddProfile(folder, name, path), ini);
        CModLoader::Log("Reading profile named \"%s\" at \"%s\".", name.c_str(), path.c_str());
    }
}

// the folder's .profiles, any case off windows
static std::string GetProfilesPath(const CModLoaderFolder& folder)
{
    char resolved[MAX_RESOLVED_PATH];
    std::string path = JoinPath(folder.path, ".profiles");
    return ResolveGamePath(path.c_str(), resolved, sizeof(resolved));
}

// the .ini files in the folder's .profiles, any name, sorted by it
static void GetProfileFiles(const CModLoaderFolder& folder, std::vector<std::string>& files)
{
    std::string profilesPath = GetProfilesPath(folder);

    files.clear();
    Directory* pDirectory = OpenDirectory(profilesPath.c_str());
    if (!pDirectory)
        return;
    std::vector<std::string> names;
    DirectoryEntry entry;
    while (ReadDirectory(pDirectory, &entry))
    {
        // the original's walk leaves out the names starting with '.'
        size_t length = strlen(entry.name);
        if (entry.isDirectory || entry.name[0] == '.' || length < 4 || !EqualNoCase(entry.name + length - 4, ".ini"))
            continue;
        names.push_back(entry.name);
    }
    CloseDirectory(pDirectory);

    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return ToLower(a) < ToLower(b); });
    for (const std::string& name : names)
        files.push_back(JoinPath(profilesPath, name.c_str()));
}

// the folder's modloader.ini, then its .profiles inis: the profiles and the one in use
// (FolderInformation::LoadConfigFromINI)
static void LoadFolderConfig(CModLoaderFolder& folder)
{
    std::string path = JoinPath(folder.path, "modloader.ini");

    folder.pProfile = NULL;
    folder.profiles.clear();
    folder.priorityLimit = MODLOADER_DEFAULT_PRIORITY_LIMIT;

    CModLoaderIni ini;
    std::string profileName = MODLOADER_DEFAULT_PROFILE;
    if (ini.Load(path.c_str()))
    {
        if (const std::string* pLimit = ini.Get("Folder.Config", "PriorityLimit"))
            folder.priorityLimit = std::max(1, (int32)strtol(pLimit->c_str(), NULL, 0));
        if (const std::string* pProfile = ini.Get("Folder.Config", "Profile"))
            profileName = *pProfile;
        ReadProfiles(folder, ini, path);
    }
    else
        CModLoader::Log("Warning: Failed to load folder config file \"%s\"", path.c_str());

    // [Folder.Config] is modloader.ini's alone
    std::vector<std::string> files;
    GetProfileFiles(folder, files);
    for (const std::string& file : files)
    {
        CModLoaderIni profileIni;
        if (profileIni.Load(file.c_str()))
            ReadProfiles(folder, profileIni, file);
        else
            CModLoader::Log("Warning: Failed to load profile file \"%s\"", file.c_str());
    }

    // the named profile, else the default one, made in modloader.ini if it isn't there
    folder.pProfile = FindProfile(folder, profileName);
    if (!folder.pProfile)
        folder.pProfile = AddProfile(folder, MODLOADER_DEFAULT_PROFILE, path);
    CModLoader::Log("Using profile named \"%s\"", folder.pProfile->name.c_str());

    for (const auto& pProfile : folder.profiles)
        ResolveParents(*pProfile);
}

static CModLoaderFolder& GetRootFolder()
{
    return *s_folders.front();
}

// the folder's mods, and the modloader folders in them (FolderInformation::Scan). A mod in an ignored mod is ignored
static void ScanFolder(CModLoaderFolder& folder, bool bParentEnabled, int32 depth)
{
    CModLoader::Log("\n\nScanning mods at \"%s\"...", folder.path.c_str());

    Directory* pDirectory = OpenDirectory(folder.path.c_str());
    if (!pDirectory)
    {
        CModLoader::Log("Warning: Failed to read the mods folder.");
        return;
    }

    std::vector<CMod*> found;
    DirectoryEntry entry;
    while (ReadDirectory(pDirectory, &entry))
    {
        // ".data", ".profiles" and the like, "." and ".." too
        if (!entry.isDirectory || entry.name[0] == '.')
            continue;

        std::unique_ptr<CMod> pMod(new CMod);
        std::string lowered = ToLower(entry.name);
        pMod->name = entry.name;
        pMod->path = JoinPath(folder.path, entry.name);
        pMod->priority = GetPriority(*folder.pProfile, lowered);
        pMod->enabled = bParentEnabled && !IsIgnored(*folder.pProfile, lowered);
        found.push_back(pMod.get());
        s_modFolders[pMod.get()] = &folder;
        s_mods.push_back(std::move(pMod));
    }
    CloseDirectory(pDirectory);

    std::sort(found.begin(), found.end(), [](const CMod* a, const CMod* b) { return ToLower(a->name) < ToLower(b->name); });
    for (CMod* pMod : found)
    {
        CModLoader::Log("Found mod \"%s\" with priority %d%s", pMod->name.c_str(), pMod->priority, pMod->enabled ? "" : " (ignored)");
        if (pMod->enabled)
            s_activeMods.push_back(pMod);
    }
    if (depth == 0)
        s_modsByName = found;

    // a mod's own modloader folder, any case off windows
    if (depth >= MODLOADER_MAX_FOLDER_DEPTH)
        return;
    for (CMod* pMod : found)
    {
        char resolved[MAX_RESOLVED_PATH];
        std::string nested = JoinPath(pMod->path, "modloader");
        nested = ResolveGamePath(nested.c_str(), resolved, sizeof(resolved));
        if (GetPathType(nested.c_str()) != PATH_DIRECTORY)
            continue;

        s_folders.emplace_back(new CModLoaderFolder);
        CModLoaderFolder& child = *s_folders.back();
        child.path = nested;
        LoadFolderConfig(child);
        ScanFolder(child, pMod->enabled, depth + 1);
    }
}

// CModLoader

bool CModLoader::IsActive()
{
    return s_bPresent && !IsIgnoringAll(*GetRootFolder().pProfile);
}

bool CModLoader::IsPresent()
{
    return s_bPresent;
}

const std::string& CModLoader::GetRootPath()
{
    return s_rootPath;
}

const std::vector<CMod*>& CModLoader::GetActiveMods()
{
    return s_activeMods;
}

const std::vector<CMod*>& CModLoader::GetModsByName()
{
    return s_modsByName;
}

bool CModLoader::IsFileIgnored(const CMod& mod, const char* pRelPathLowered)
{
    auto it = s_modFolders.find(&mod);
    if (it == s_modFolders.end())
        return false;

    // its name or its path in the mod, by the profile's IgnoreFiles or its parents' (Profile::IsFilePathIgnored)
    std::string path = pRelPathLowered;
    const char* pName = strrchr(pRelPathLowered, '/');
    std::string name = pName ? pName + 1 : pRelPathLowered;
    const CModLoaderProfile& profile = *it->second->pProfile;
    return IsOnList(profile, name, &CModLoaderProfile::ignoreFiles) || IsOnList(profile, path, &CModLoaderProfile::ignoreFiles);
}

char* CModLoader::GetText(const char* pKey)
{
    return CModLoaderMenu::GetText(pKey);
}

void CModLoader::Init()
{
    char currentDir[GAME_MAX_PATH];
    char resolved[MAX_RESOLVED_PATH];

    if (s_bPresent || !GetWorkingDirectory(currentDir, sizeof(currentDir)))
        return;

    // the folder in any case off windows, as the game's own files
    std::string root = JoinPath(currentDir, "modloader");
    root = ResolveGamePath(root.c_str(), resolved, sizeof(resolved));
    if (GetPathType(root.c_str()) != PATH_DIRECTORY)
        return;

    s_bPresent = true;
    s_rootPath = root;

    // the settings first, they say whether there's a log
    LoadBasicConfig();
    UpdateLogState();
    Log("Using Mod Loader folder \"%s\"", s_rootPath.c_str());

    LoadProfiles();
    Scan();

    // mod loader: subsystems, the data files' merge waits for samp.saa (InitData)
    CModFiles::Init();
    ModAudio.Init();
    UpdateWatcher();

    Log("\nMod Loader has started up!\n");
}

void CModLoader::InitData()
{
    if (!s_bPresent)
        return;
    CModData::Init();
}

void CModLoader::Shutdown()
{
    if (!s_bPresent)
        return;

    Log("\nShutting down Mod Loader...");
    StopWatcher();
    // mod loader: subsystems, in reverse init order
    CModData::Shutdown();
    CModFiles::Shutdown();
    Log("Mod Loader has been shutdown.");
    CloseLog();

    s_activeMods.clear();
    s_modsByName.clear();
    s_modFolders.clear();
    s_mods.clear();
    s_folders.clear();
    s_bPresent = false;
}

void CModLoader::Scan()
{
    s_activeMods.clear();
    s_modsByName.clear();
    s_modFolders.clear();
    s_mods.clear();
    // the mods' folders are read again, the game's keeps its profile
    s_folders.resize(1);

    ScanFolder(GetRootFolder(), true, 0);

    std::stable_sort(s_activeMods.begin(), s_activeMods.end(), [](const CMod* a, const CMod* b) {
        if (a->priority != b->priority)
            return a->priority < b->priority;
        return ToLower(a->name) < ToLower(b->name);
    });
    Log("%d mods found, %d enabled.", (int)s_mods.size(), (int)s_activeMods.size());
}

// settings

void CModLoader::LoadBasicConfig()
{
    std::string path = GetBasicConfigPath();
    CopyTemplate(path + ".0", path);

    CModLoaderIni ini;
    if (!ini.Load(path.c_str()))
        return;

    CModLoaderIni::KeyList keys;
    ini.GetKeys("Config", keys);
    for (const auto& key : keys)
    {
        if (EqualNoCase(key.first, "EnableMenu"))
            ms_bEnableMenu = ToBool(key.second);
        else if (EqualNoCase(key.first, "EnablePlugins"))
            ms_bEnablePlugins = ToBool(key.second);
        else if (EqualNoCase(key.first, "EnableLog"))
            ms_bEnableLog = ToBool(key.second);
        else if (EqualNoCase(key.first, "ImmediateFlushLog"))
            ms_bImmediateFlushLog = ToBool(key.second);
        else if (EqualNoCase(key.first, "MaxLogSize"))
            ms_nMaxLogSize = (uint32)strtoul(key.second.c_str(), NULL, 0);
        else if (EqualNoCase(key.first, "RefreshKey"))
            ms_nRefreshKey = (int32)strtol(key.second.c_str(), NULL, 0);
        else if (EqualNoCase(key.first, "AutoRefresh"))
            ms_bAutoRefresh = ToBool(key.second);
    }
}

void CModLoader::SaveBasicConfig()
{
    if (!s_bPresent)
        return;

    std::string path = GetBasicConfigPath();
    MakeDirectory(JoinPath(s_rootPath, ".data").c_str());

    // the file as it is, its keys changed
    CModLoaderIni ini;
    ini.Load(path.c_str());
    ini.Set("Config", "EnableMenu", BoolText(ms_bEnableMenu));
    ini.Set("Config", "EnablePlugins", BoolText(ms_bEnablePlugins));
    ini.Set("Config", "EnableLog", BoolText(ms_bEnableLog));
    ini.Set("Config", "ImmediateFlushLog", BoolText(ms_bImmediateFlushLog));
    ini.Set("Config", "MaxLogSize", std::to_string(ms_nMaxLogSize).c_str());
    ini.Set("Config", "RefreshKey", std::to_string(ms_nRefreshKey).c_str());
    ini.Set("Config", "AutoRefresh", BoolText(ms_bAutoRefresh));

    // only a failure is logged, the menu saves on every change
    if (!ini.Save(path.c_str()))
        Log("Failed to save basic config file");
}

void CModLoader::LoadProfiles()
{
    CopyTemplate(JoinPath(JoinPath(s_rootPath, ".data"), "modloader.ini.0"), JoinPath(s_rootPath, "modloader.ini"));

    s_folders.clear();
    s_folders.emplace_back(new CModLoaderFolder);
    GetRootFolder().path = s_rootPath;
    // the original makes the profiles' folder at the start
    std::string profilesPath = GetProfilesPath(GetRootFolder());
    if (GetPathType(profilesPath.c_str()) == PATH_NONE)
        MakeDirectory(profilesPath.c_str());
    LoadFolderConfig(GetRootFolder());
}

// the menu's: the game's folder's profile

bool CModLoader::IsModOnIgnoreList(const std::string& name)
{
    return s_bPresent && IsOnList(*GetRootFolder().pProfile, ToLower(name), &CModLoaderProfile::ignoreMods);
}

int32 CModLoader::GetModPriority(const std::string& name)
{
    return s_bPresent ? GetPriority(*GetRootFolder().pProfile, ToLower(name)) : MODLOADER_DEFAULT_PRIORITY;
}

int32 CModLoader::GetPriorityLimit()
{
    return s_bPresent ? GetRootFolder().priorityLimit : MODLOADER_DEFAULT_PRIORITY_LIMIT;
}

void CModLoader::SetModIgnored(const std::string& name, bool bIgnored)
{
    if (!s_bPresent)
        return;

    // the original's IgnoreMod and UnignoreMod: only the name itself, not a wildcard, comes off the list
    CModLoaderProfile& profile = *GetRootFolder().pProfile;
    std::string lowered = ToLower(name);
    std::vector<std::string>& list = profile.ignoreMods;
    std::string section = GetProfileSection(profile, "IgnoreMods");
    // the file the profile came from, as it is
    const std::string& path = profile.iniPath;
    CModLoaderIni ini;
    ini.Load(path.c_str());

    if (bIgnored)
    {
        if (std::find(list.begin(), list.end(), lowered) == list.end())
            list.push_back(lowered);
        ini.AddKey(section.c_str(), lowered.c_str());
    }
    else
    {
        list.erase(std::remove(list.begin(), list.end(), lowered), list.end());
        ini.Remove(section.c_str(), lowered.c_str());
    }

    if (!ini.Save(path.c_str()))
        Log("Warning: Failed to save profile into file \"%s\"", path.c_str());
    // the menu takes it when it's left
    IgnoreOwnChanges();
}

void CModLoader::SetModPriority(const std::string& name, int32 priority)
{
    if (!s_bPresent)
        return;

    CModLoaderProfile& profile = *GetRootFolder().pProfile;
    std::string lowered = ToLower(name);
    std::string section = GetProfileSection(profile, "Priority");
    // the file the profile came from, as it is
    const std::string& path = profile.iniPath;
    CModLoaderIni ini;
    ini.Load(path.c_str());

    // the default priority isn't written
    priority = ClampPriority(GetRootFolder(), priority);
    if (priority == MODLOADER_DEFAULT_PRIORITY)
    {
        profile.priorities.erase(lowered);
        ini.Remove(section.c_str(), lowered.c_str());
    }
    else
    {
        profile.priorities[lowered] = priority;
        ini.Set(section.c_str(), lowered.c_str(), std::to_string(priority).c_str());
    }

    if (!ini.Save(path.c_str()))
        Log("Warning: Failed to save profile into file \"%s\"", path.c_str());
    // the menu takes it when it's left
    IgnoreOwnChanges();
}

// the log

void CModLoader::OpenLog()
{
    std::lock_guard<std::mutex> lock(s_logMutex);
    if (s_pLogFile)
        return;
    // a new log each run, one opened again in the same run goes on
    s_pLogFile = GameFOpen(JoinPath(s_rootPath, "modloader.log").c_str(), s_bLogOpened ? "a" : "w");
    s_bLogOpened = s_bLogOpened || s_pLogFile != NULL;
    s_logBytes = 0;
}

void CModLoader::CloseLog()
{
    std::lock_guard<std::mutex> lock(s_logMutex);
    if (s_pLogFile)
    {
        fclose(s_pLogFile);
        s_pLogFile = NULL;
    }
}

void CModLoader::UpdateLogState()
{
    if (!s_bPresent)
        return;
    if (ms_bEnableLog)
    {
        bool bFirst = !s_bLogOpened;
        OpenLog();
        if (bFirst)
            Log("========================== Mod Loader ==========================\n");
    }
    else
        CloseLog();
}

void CModLoader::Log(const char* fmt, ...)
{
    std::lock_guard<std::mutex> lock(s_logMutex);
    if (!s_pLogFile)
        return;

    va_list args;
    va_start(args, fmt);
    int written = vfprintf(s_pLogFile, fmt, args);
    va_end(args);
    fputc('\n', s_pLogFile);
    if (written > 0)
        s_logBytes += (uint32)written + 1;
    if (ms_bImmediateFlushLog)
        fflush(s_pLogFile);

    // too big: it starts again
    if (s_logBytes >= ms_nMaxLogSize)
    {
        fclose(s_pLogFile);
        s_pLogFile = GameFOpen(JoinPath(s_rootPath, "modloader.log").c_str(), "w");
        s_logBytes = 0;
    }
}
