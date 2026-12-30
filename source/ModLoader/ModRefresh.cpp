// Mod Loader built into the game: the refresh, what changed in the modloader folder taken while the game runs (the
// original's watcher.cpp, its journal and the plugins' reinstalls). The watcher only tells; the refresh runs at the
// frame's start, from Idle
#include "../Collision/SurfaceTable.h"
#include "../Core/FileMgr.h"
#include "../Core/Platform/platform.h"
#include "../Core/Threading/Thread.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Renderer/Font.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../World/Objects/ObjectData.h"
#include "../World/Plants/PC_PlantsMgr.h"
#include "../World/Shopping.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/TimeCycle.h"
#include "DataMerge.h"
#include "ModAudio.h"
#include "ModFiles.h"
#include "ModLoader.h"
#include "ModStreaming.h"

#include <SDL3/SDL.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <tracy/Tracy.hpp>
#include <unordered_map>

#include <algorithm>
#include <string.h>
#include <string>
#include <vector>

// a burst of changes is taken once nothing came for this long, in ms, as the original waits 1000 ms after the last one
static constexpr uint64 WATCH_QUIET_TIME = 1000;

struct CWatchStamp
{
    uint64_t size;
    uint64_t writeTime;
};

// what came since the last burst was taken
struct CWatchBurst
{
    bool bNew;                // something that counts came in the last wait
    bool bChanged;            // a mod's file or folder, or too many changes to tell
    bool bConfig;             // the profiles are read again
    // the modloader.ini and .profiles ones, which may be the mod loader's own writes
    std::vector<std::string> configPaths;
};

enum eWatchPath
{
    WATCH_PATH_IGNORED,
    WATCH_PATH_MOD,
    WATCH_PATH_CONFIG,
};

static std::thread s_watcher;
static DirectoryWatcher* s_pWatcher;
// the watcher's: a burst of changes ended, and whether it had a modloader.ini or a .profiles one
static std::atomic<bool> s_bChangesReady;
static std::atomic<bool> s_bConfigChanged;
// the main thread's: the game's folder's profile files as the mod loader's own writes left them, by their lowered
// paths in the folder
static std::mutex s_ownWritesMutex;
static std::unordered_map<std::string, CWatchStamp> s_ownWrites;
// the menu's "Refresh Modifications", and the mods it changed once it's left
static bool s_bRefreshRequested;

static bool EqualNoCase(const char* a, const char* b)
{
    return SDL_strcasecmp(a, b) == 0;
}

static bool HasIniExtension(const char* pName)
{
    size_t length = strlen(pName);
    return length >= 4 && EqualNoCase(pName + length - 4, ".ini");
}

static std::string ToLowerPath(const char* pPath)
{
    std::string lowered = pPath;
    for (char& c : lowered)
        c = (char)SDL_tolower((unsigned char)c);
    return lowered;
}

// the files the refresh takes: the mods' (no hidden ones, as CModFiles), every modloader.ini, and the .profiles
// folders with their top level .ini files. The log and .data (the settings, the merged files) stay out, the mod
// loader writes them itself
static eWatchPath GetWatchPathType(const char* pRelPath)
{
    if (EqualNoCase(pRelPath, "modloader.log"))
        return WATCH_PATH_IGNORED;

    const char* pName = pRelPath;
    for (;;)
    {
        const char* pSlash = strchr(pName, '/');
        size_t length = pSlash ? (size_t)(pSlash - pName) : strlen(pName);
        if (pName[0] == '.')
        {
            // .profiles: its making, removal or renaming, and its top level .ini files
            if (length != 9 || SDL_strncasecmp(pName, ".profiles", 9) != 0)
                return WATCH_PATH_IGNORED;
            if (!pSlash)
                return WATCH_PATH_CONFIG;
            const char* pFile = pSlash + 1;
            return pFile[0] != '.' && !strchr(pFile, '/') && HasIniExtension(pFile) ? WATCH_PATH_CONFIG : WATCH_PATH_IGNORED;
        }
        if (!pSlash)
            return EqualNoCase(pName, "modloader.ini") ? WATCH_PATH_CONFIG : WATCH_PATH_MOD;
        pName = pSlash + 1;
    }
}

// the watcher's callback, on its thread; NULL is anything having changed
static void OnWatchedChange(void* pUserdata, const char* pRelPath)
{
    CWatchBurst& burst = *(CWatchBurst*)pUserdata;
    if (!pRelPath)
    {
        burst.bNew = true;
        burst.bChanged = true;
        burst.bConfig = true;
        return;
    }

    eWatchPath type = GetWatchPathType(pRelPath);
    if (type == WATCH_PATH_IGNORED)
        return;
    burst.bNew = true;
    if (type == WATCH_PATH_MOD)
        burst.bChanged = true;
    else if (std::find(burst.configPaths.begin(), burst.configPaths.end(), pRelPath) == burst.configPaths.end())
        burst.configPaths.push_back(pRelPath);
}

// the file is as the mod loader's own write left it
static bool IsOwnWrite(const std::string& root, const std::string& relPath)
{
    CWatchStamp own;
    {
        std::lock_guard<std::mutex> lock(s_ownWritesMutex);
        auto it = s_ownWrites.find(ToLowerPath(relPath.c_str()));
        if (it == s_ownWrites.end())
            return false;
        own = it->second;
    }

    std::string path = root + PATH_SEPARATOR_STRING + relPath;
    std::replace(path.begin(), path.end(), '/', PATH_SEPARATOR);
    CWatchStamp now;
    return GetFileInfo(path.c_str(), &now.size, &now.writeTime) && now.size == own.size && now.writeTime == own.writeTime;
}

// the burst ended: the refresh is asked for, unless all of it was the mod loader's own writes. They're looked at now,
// a second after the last change, as the main thread has long taken their stamps by then
static void TakeBurst(const std::string& root, CWatchBurst& burst)
{
    bool bConfig = burst.bConfig;
    for (const std::string& relPath : burst.configPaths)
        bConfig = bConfig || !IsOwnWrite(root, relPath);

    if (bConfig)
        s_bConfigChanged = true;
    if (bConfig || burst.bChanged)
        s_bChangesReady = true;
    burst = CWatchBurst();
}

static void WatcherThread(DirectoryWatcher* pWatcher, std::string root)
{
    CWatchBurst burst = CWatchBurst();
    bool bPending = false;
    uint64 lastChange = 0;
    for (;;)
    {
        // optimisation: blocked until something changes, with a limit only while a burst goes on
        int32 timeout = -1;
        if (bPending)
        {
            uint64 quiet = SDL_GetTicks() - lastChange;
            if (quiet >= WATCH_QUIET_TIME)
            {
                TakeBurst(root, burst);
                bPending = false;
                continue;
            }
            timeout = (int32)(WATCH_QUIET_TIME - quiet);
        }

        eWatchResult result = WaitDirectoryWatcher(pWatcher, timeout, OnWatchedChange, &burst);
        if (result == WATCH_STOPPED)
            break;
        if (result == WATCH_FAILED)
        {
            // the folder went or can't be watched: what came is taken now
            if (bPending || burst.bNew)
                TakeBurst(root, burst);
            CModLoader::Log("Warning: The mods' folder can't be watched any more, use the menu's Refresh Modifications.");
            break;
        }
        if (burst.bNew)
        {
            burst.bNew = false;
            bPending = true;
            lastChange = SDL_GetTicks();
        }
    }
}

void CModLoader::UpdateWatcher()
{
    bool bWanted = IsPresent() && ms_bAutoRefresh;
    if (bWanted == (s_pWatcher != NULL))
        return;

    if (!bWanted)
    {
        StopWatcher();
        return;
    }

    s_pWatcher = OpenDirectoryWatcher(GetRootPath().c_str());
    if (!s_pWatcher)
    {
        Log("Warning: The mods' folder can't be watched for changes.");
        return;
    }
    s_watcher = CThread::Start("Mod watcher", THREADPRIORITY_LOW, WatcherThread, s_pWatcher, GetRootPath());
    // a return out of GameMain before CModLoader::Shutdown leaves the thread running: std::thread's destructor
    // would call std::terminate. registered after s_watcher was made, atexit's runs before its destructor
    static bool s_bStopAtExit = (atexit([] { CModLoader::StopWatcher(); }), true);
    (void)s_bStopAtExit;
    Log("Watching the mods' folder for changes.");
}

void CModLoader::StopWatcher()
{
    if (!s_pWatcher)
        return;

    StopDirectoryWatcher(s_pWatcher);
    s_watcher.join();
    CloseDirectoryWatcher(s_pWatcher);
    s_pWatcher = NULL;
    // what it saw and the frame hasn't taken goes with it
    s_bChangesReady = false;
    s_bConfigChanged = false;
}

// mod loader: the menu writes the game's folder's profile, modloader.ini or a .profiles one; their stamps now are
// its own, a change the watcher reports for them counts only if they differ by the time its burst ends
void CModLoader::IgnoreOwnChanges()
{
    const std::string& root = GetRootPath();
    std::unordered_map<std::string, CWatchStamp> stamps;
    CWatchStamp stamp;
    if (GetFileInfo((root + PATH_SEPARATOR_STRING "modloader.ini").c_str(), &stamp.size, &stamp.writeTime))
        stamps["modloader.ini"] = stamp;

    if (Directory* pDirectory = OpenDirectory((root + PATH_SEPARATOR_STRING ".profiles").c_str()))
    {
        DirectoryEntry entry;
        while (ReadDirectory(pDirectory, &entry))
        {
            // the file's own stamp, as the watcher takes it (a folder's listing can lag behind)
            if (!entry.isDirectory && entry.name[0] != '.' && HasIniExtension(entry.name) &&
                GetFileInfo((root + PATH_SEPARATOR_STRING ".profiles" PATH_SEPARATOR_STRING + entry.name).c_str(), &stamp.size, &stamp.writeTime))
                stamps[".profiles/" + ToLowerPath(entry.name)] = stamp;
        }
        CloseDirectory(pDirectory);
    }

    std::lock_guard<std::mutex> lock(s_ownWritesMutex);
    s_ownWrites.swap(stamps);
}

void CModLoader::Rescan()
{
    if (IsPresent())
        s_bRefreshRequested = true;
}

// the frame's start: the world isn't being processed, its render lists aren't built yet, and the audio's service
// comes after, so the models, the banks and the data change between two frames
void CModLoader::Process()
{
    ZoneScopedN("CModLoader::Process");
    if (!IsPresent())
        return;

    bool bRefresh = s_bRefreshRequested;
    bool bConfig = false;
    if (s_bChangesReady.exchange(false))
    {
        bRefresh = true;
        bConfig = s_bConfigChanged.exchange(false);
    }
    if (!bRefresh)
        return;
    s_bRefreshRequested = false;

    // the time it takes goes into the next frame's step, which the timer caps (the language and menu reloads stop and
    // update the timer themselves, so it isn't suspended around them)
    Refresh(bConfig);
}

// std.data's reloads of what the game reads after it's loaded, false for a file that takes a restart
static bool ReloadDataFile(const std::string& gamePath)
{
    if (gamePath == "data/handling.cfg")
        mod_HandlingManager.Initialise();
    else if (gamePath == "data/carcols.dat")
        CVehicleModelInfo::LoadVehicleColours();
    else if (gamePath == "data/carmods.dat")
    {
        // the upgrades go before they're read again, as at the start
        CVehicleModelInfo::ClearVehicleUpgrades();
        CVehicleModelInfo::LoadVehicleUpgrades();
    }
    else if (gamePath == "data/weapon.dat")
        CWeaponInfo::LoadWeaponData();
    else if (gamePath == "data/melee.dat")
        CTaskSimpleFight::LoadMeleeData();
    else if (gamePath == "data/shopping.dat")
    {
        // the shop that's loaded, read again
        std::string shop = CShopping::GetShopLoaded();
        CShopping::RemoveLoadedShop();
        if (!shop.empty())
            CShopping::LoadShop(shop.c_str());
    }
    else if (gamePath == "data/object.dat")
        CObjectData::Initialise("DATA\\OBJECT.DAT", true);
    else if (gamePath == "data/surface.dat" || gamePath == "data/surfinfo.dat" || gamePath == "data/surfaud.dat")
        g_surfaceInfos.Init();
    else if (gamePath == "data/plants.dat")
        CPlantMgr::ReloadConfig();
    else if (gamePath == "data/pedstats.dat")
        CPedStats::LoadPedStats();
    else if (gamePath == "data/water.dat")
        CWaterLevel::WaterLevelInitialise();
    else if (gamePath == "data/timecyc.dat")
        CTimeCycle::Initialise(false);
    else if (gamePath == "data/fonts.dat")
        CFont::LoadFontValues(CModData::GetPath("DATA\\FONTS.DAT"));
    else
        return false;
    return true;
}

// the names in a stamp list whose stamp changed, came or went, with their prefix
static void GetChangedStamps(const std::unordered_map<std::string, std::string>& before, const std::unordered_map<std::string, std::string>& after,
                             std::vector<std::string>& changed)
{
    for (const auto& stamp : before)
    {
        auto it = after.find(stamp.first);
        if (it == after.end() || it->second != stamp.second)
            changed.push_back(stamp.first);
    }
    for (const auto& stamp : after)
    {
        if (!before.count(stamp.first))
            changed.push_back(stamp.first);
    }
}

static bool EndsWith(const std::string& text, const char* pEnd)
{
    size_t length = strlen(pEnd);
    return text.size() >= length && text.compare(text.size() - length, length, pEnd) == 0;
}

void CModLoader::Refresh(bool bConfig)
{
    Log("\n\nRefreshing mods...");

    std::unordered_map<std::string, std::string> filesBefore, filesAfter, dataBefore, dataAfter;
    CModFiles::GetStamps(filesBefore);
    CModData::GetStamps(dataBefore);

    // the game's folder's profiles; the mods' modloader folders read theirs at each scan
    if (bConfig)
        LoadProfiles();
    Scan();

    CModFiles::Rescan();
    CModData::Rescan();
    CModStreaming::Refresh();
    ModAudio.Rescan();

    CModFiles::GetStamps(filesAfter);
    CModData::GetStamps(dataAfter);

    // std.text, std.fx and std.sprites: what the game took by name
    std::vector<std::string> changedFiles;
    GetChangedStamps(filesBefore, filesAfter, changedFiles);
    bool bHud = false, bFonts = false, bFrontend = false, bGxt = false;
    for (const std::string& key : changedFiles)
    {
        std::string name = key.substr(2);
        if (key[0] == 't')
            Log("Texts (fxt) changed, they're taken from now on");
        else if (key[0] == 's')
            Log("Script texture \"%s\" changed, it's taken as it's next loaded", name.c_str());
        else if (name == "hud.txd")
            bHud = true;
        else if (name == "fonts.txd" || name == "pcbtns.txd")
            bFonts = true;
        else if (name == "fronten1.txd" || name == "fronten2.txd" || name == "fronten_pc.txd")
            bFrontend = true;
        else if (EndsWith(name, ".gxt"))
            bGxt = true;
        else if (name == "loadscs.txd")
            Log("\"%s\" changed, it's taken as it's next loaded", name.c_str());
        else if (name == "vehicle.txd" || name == "particle.txd" || name == "effectspc.txd" || name == "effects.fxp" || name == "plant1.txd" || name.compare(0, 5, "grass") == 0 ||
                 name == "ped.ifp")
            Log("\"%s\" changed, it takes a restart", name.c_str());
    }

    if (bHud)
    {
        // the radar's blips are hud.txd's too
        CHud::Shutdown();
        CHud::Initialise();
        CRadar::LoadTextures();
        Log("Reloaded hud.txd");
    }
    if (bFonts)
    {
        CFont::Shutdown();
        CHud::InitialiseFont();
        Log("Reloaded the fonts");
    }
    if (bFrontend)
    {
        FrontEndMenuManager.ReloadTexturesForMods();
        Log("Reloaded the menu's textures");
    }
    if (bGxt)
    {
        FrontEndMenuManager.ReloadTextForMods();
        Log("Reloaded the gxt");
    }

    std::vector<std::string> changedData;
    GetChangedStamps(dataBefore, dataAfter, changedData);
    std::sort(changedData.begin(), changedData.end());
    for (const std::string& gamePath : changedData)
    {
        if (ReloadDataFile(gamePath))
            Log("Reloaded data file \"%s\"", gamePath.c_str());
        else
            Log("Data file \"%s\" changed, it takes a restart", gamePath.c_str());
    }

    Log("Mods refreshed.");
}
