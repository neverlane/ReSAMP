// mod loader: the files of the enabled mods, sorted as the original's plugins sort them (std.stream, std.fx,
// std.sprites, std.text and the files no plugin claims), and the lookup the game's opens make in them
#pragma once

#include "../Core/_types.h"

#include <unordered_map>

#include <string>
#include <vector>

struct CMod;

// what the game takes a mod's file as
enum eModFileType : uint8
{
    MODFILE_GENERIC,            // replaces the game's file of the same name, wherever it is (data files, fx, gxt, ped.ifp)
    MODFILE_STREAM,             // goes into the streaming as an image's entry (dff, txd, col, binary ipl, nodes, ifp)
    MODFILE_CLOTHES,            // a player.img entry (in a player.img folder, or named as one of its items)
    MODFILE_SPRITE,             // a script texture dictionary, models/txd (in a txd folder)
    MODFILE_FXT,                // gxt keys, a text file
    MODFILE_AUDIO,              // banks and streams, CModAudio's
    MODFILE_IGNORED,            // files the game doesn't use, or that the port leaves out (scm, rrr, cutscenes)
    MODFILE_ARCHIVE,            // an .img or .img.zst: its entries are files of their own, as if in a folder of its name
};

struct SDL_IOStream;

struct CModFile
{
    const CMod* pMod;
    std::string relPath;            // inside the mod folder as on disk, '/' separated. a .img.zst without its .zst
    std::string absPath;            // an archive entry's is the archive's
    std::string key;                // relPath lowercased
    size_t nameOffset;              // where the file name starts in key
    eModFileType type;
    uint64 size;                 // as the scan found it
    uint64 writeTime;            // the system's, only to compare
    uint64 offset;               // an archive entry's start in absPath
    bool bInArchive;             // an entry of a mod's .img (relPath "models/gta3.img/infernus.dff")

    const char* GetName() const
    {
        return key.c_str() + nameOffset;
    }
};

class CModFiles
{
public:
    static void Init();            // build the index from CModLoader::GetActiveMods()
    static void Rescan();
    static void Shutdown();
    // all files of active mods, in load order (later wins), an .img's entries left out. relPath = path inside the mod
    // folder; absPath = real path
    static void ForEachFile(void (*cb)(const CMod& mod, const char* relPath, const char* absPath, void* user), void* user);
    // map a game-relative path (e.g. "data/handling.cfg", any case/slash style) to a replacement real path, or nullptr
    static const char* Resolve(const char* gamePath);
    // let other subsystems install a replacement (e.g. a merged file written to a cache dir); overrides mod files
    static void RegisterOverride(const char* gamePath, const char* realPath);

    // the game's own opens: path is relative to the game's folder (or absolute). the path to open from disk,
    // ahead of samp.saa (path itself for a file in modloader/), or NULL for a write, a path outside the game's folder
    // or one no mod replaces
    static const char* ResolveOpen(const char* path, const char* mode)
    {
        if (!ms_bActive)
            return NULL;
        return ResolveOpenPath(path, mode);
    }
    // the text a mod's fxt gives a gxt key, NULL if none does. The text stays until the game ends
    static const char* GetText(const char* key)
    {
        if (!ms_bHasTexts)
            return NULL;
        return FindText(key);
    }
    static bool IsActive()
    {
        return ms_bActive;
    }

    static const std::vector<const CModFile*>& GetStreamFiles();            // the streamed files (MODFILE_STREAM and MODFILE_CLOTHES), in load order. Main thread only
    static SDL_IOStream* OpenStream(const std::string& absPath);            // an archive or any other file by its absPath, a .img.zst as the .img it holds
    static bool IsPacked(const std::string& absPath);
    static const char* KeepString(const std::string& text);            // a string kept until the game ends, for the pointers handed out
    // the files the game takes by name, each with what tells it changed (its path, size and last write): "g:" and
    // the name for a replaced game file, "s:" for a script texture dictionary, "t:" for the texts. The refresh
    // compares them before and after a rescan
    static void GetStamps(std::unordered_map<std::string, std::string>& stamps);

private:
    static const char* ResolveOpenPath(const char* path, const char* mode);
    static const char* FindText(const char* key);
    static void UpdateState();

    static bool ms_bActive;
    static bool ms_bHasTexts;
};
