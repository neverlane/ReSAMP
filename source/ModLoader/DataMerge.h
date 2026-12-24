// mod loader: the mods' data files, what Mod Loader's std.data gives the original game. A data file that one mod has
// replaces the game's; two or more mods' ones (or data lines a mod's readme has) are merged with the game's, each key's
// data from the mod that changes it, into modloader/.data/cache/data/, kept until the files change. The game's data
// readers open the file GetPath gives. Without mods nothing here is set, and they read the game's files as before
#pragma once

#include <unordered_map>

#include <string>

class CModData
{
    static inline bool ms_bActive = false;

public:
    // merges the mods' data files; CModLoader::InitData calls it, after CModFiles::Init and samp.saa's load and
    // before the game loads its data
    static void Init();
    static void Rescan();
    static void Shutdown();
    // each game data file (normalised game path, "data/handling.cfg") a mod gives, with the path read and what
    // tells it changed (its size and last write); a merged file is written again only when its sources change
    static void GetStamps(std::unordered_map<std::string, std::string>& stamps);

    // the file to read for a game data file (pGamePath from the game's folder, as "DATA\\HANDLING.CFG"): a mod's one
    // or the merged one, pGamePath itself when no mod has it
    static const char* GetPath(const char* pGamePath)
    {
        if (!ms_bActive)
            return pGamePath;
        const char* pPath = FindPath(pGamePath);
        return pPath ? pPath : pGamePath;
    }

private:
    static const char* FindPath(const char* pGamePath);
};
