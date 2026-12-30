// Mod Loader (thelink2012/modloader) built into the game: the "modloader" folder in the game's directory, its
// mods (its folders), the profile in modloader.ini or .profiles/*.ini that enables them and sets their priority, the
// basic settings in .data/config.ini and the log, modloader.log. A mod can have a modloader folder of its own, with
// its own modloader.ini and .profiles, whose mods count only while that mod is enabled. Without the folder all of it
// stays off
#pragma once

#include "../Core/_types.h"

#include <string>
#include <vector>

struct CMod
{
    std::string name;            // folder name
    std::string path;            // absolute path of the mod folder, no trailing slash
    int32 priority;              // from profile, default 50
    bool enabled;
};

class CModLoader
{
public:
    static bool IsActive();                                      // modloader folder exists and mods are enabled (the profile doesn't ignore all of them)
    static const std::string& GetRootPath();                     // absolute path of the modloader folder, without a trailing separator (as CMod's path)
    static const std::vector<CMod*>& GetActiveMods();            // enabled mods only, sorted ascending by priority (then name), so later entries win
    static void Log(const char* fmt, ...);                       // to modloader.log, respecting the logging settings; safe from any thread
    static void Init();                                          // called early from the game's init, before it loads its data
    static void InitData();                                      // the data files' merge, once samp.saa is loaded: the game's versions of the files it has are its
    static void Shutdown();

    static bool IsPresent();            // the folder is there (IsActive may still be off)
    // scans the mods again (the menu's "Refresh Modifications") at the next frame's start, and refreshes what
    // changed; the CMod pointers from before go then
    static void Rescan();
    static void Process();                     // the frame's start (Idle): the refresh the watcher or the menu asked for runs here
    static void UpdateWatcher();               // the watcher runs while the folder's there and ms_bAutoRefresh is on: started or stopped to follow them
    static void IgnoreOwnChanges();            // the mod loader wrote its own files (the menu's profile changes): the watcher drops their events while they're as written
    // the game's folder's mods, enabled or not, sorted by name (a mod's own modloader folder's mods are only in
    // GetActiveMods)
    static const std::vector<CMod*>& GetModsByName();
    // the file at relPathLowered in the mod (lowered, '/' separated: "models/gta3.img/infernus.dff") is in its
    // folder's profile's IgnoreFiles, by its name or its path
    static bool IsFileIgnored(const CMod& mod, const char* pRelPathLowered);

    static char* GetText(const char* pKey);            // the menu's texts, NULL for a key that isn't one of them (CText::Get asks first)

    // the basic settings (.data/config.ini's [Config])
    static bool ms_bEnableMenu;
    static bool ms_bEnablePlugins;
    static bool ms_bEnableLog;
    static bool ms_bImmediateFlushLog;
    static uint32 ms_nMaxLogSize;            // bytes
    static int32 ms_nRefreshKey;             // a virtual-key code, unused: the original's is off too, and F4 is sa-mp's class selection
    static bool ms_bAutoRefresh;
    static void SaveBasicConfig();
    static void UpdateLogState();

    static bool IsModOnIgnoreList(const std::string& name);            // the current profile's view of a mod, by its folder name
    static int32 GetModPriority(const std::string& name);
    static int32 GetPriorityLimit();
    // change the current profile and write the file it came from; the mods take it at the next refresh (Rescan)
    static void SetModIgnored(const std::string& name, bool bIgnored);
    static void SetModPriority(const std::string& name, int32 priority);

private:
    static void LoadBasicConfig();
    static void LoadProfiles();
    static void Scan();
    static void Refresh(bool bConfig);            // what changed in the folder, taken: bConfig reads the game's folder's profiles again first
    static void StopWatcher();
    static void OpenLog();
    static void CloseLog();
};
