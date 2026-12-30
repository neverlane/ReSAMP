// mod loader: std.stream's part. The mods' streamed files (dff, txd, col, binary ipl, nodes, ifp and clothes) are
// one more image of the streaming, laid out sector by sector as an .img would have them, and their entries take the
// place of the other images' entries of the same name
#pragma once

#include "../Core/_types.h"

class CDirectory;

class CModStreaming
{
public:
    static void LoadCdDirectory();            // CStreaming::LoadCdDirectory's, after the images' own directories
    // CModFiles::Rescan's: the entries follow the mods' files again. Loaded resources keep what they have until
    // they're streamed in again; a new slot (a texture, collision or ipl name the game hasn't got) waits for a restart
    static void Refresh();
    static void AddClothes(CDirectory& dir);            // CClothesBuilder::LoadCdDirectory's: the mods' clothes into player.img's directory
    // a level's loose file (gta.dat's TEXDICTION, MODELFILE, HIERFILE and COLFILE): a mod's streamed file of that
    // name, which then stays out of the streaming. pFilename itself when there's none
    static const char* FindLevelFile(const char* pFilename);

private:
    static bool OpenImage();
    static void SetModEntry(int32 index, uint32 sector, uint32 sectors, bool bInit);
    static void AddEntries(bool bInit);
};
