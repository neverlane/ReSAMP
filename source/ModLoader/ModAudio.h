// mod loader: the mods' audio, what Mod Loader's std.bank and std.tracks give the original game. Sound effects: sfx
// packs, loose mono pcm16 waves as <pack>/Bank_<n>/sound_<n>.wav (the pack defaults to GENRL) and the CONFIG files
// (BankLkup.dat, BankSlot.dat, PakFiles.dat, EventVol.dat); streams: the AUDIO\STREAMS packs, StrmPaks.dat and
// TrakLkUp.dat. Without the modloader folder nothing here is set, and the loaders read the game's files as before
#pragma once

#include "../Audio/Hardware/AEModFiles.h"

class CModAudio : public CAEModFiles
{
    bool m_bBankFiles = false;            // the modloader folder is there, so the bank loader reads through here (the waves a refresh adds too)

public:
    void Init();            // finds the mods' audio files; CModLoader::Init calls it, before the audio starts
    // CModLoader's refresh: the mods' audio files again. The waves' banks are built and loaded again, the rest takes
    // a restart (the stream packs the next track)
    void Rescan();

    const char* GetConfigPath(const char* pGamePath) override;
    const char* GetStreamPackPath(const char* pBaseFilename) override;
    bool HasBankFiles() override
    {
        return m_bBankFiles;
    }
    void SetSfxPaks(const tSfxPackFile* pPaks, int16 NumPaks) override;
    void BuildBanks(tBankLookup* pLookup, int16 NumBanks) override;
    void ShutdownBanks() override;
    void RebuildBanks(tBankLookup* pLookup, int16 NumBanks, std::vector<bool>& changed) override;
    void ReadBank(int16 BankID, uint32 Offset, void* pDest, uint32 NumBytes) override;
    int GetBankReadStatus() override;
};

extern CModAudio ModAudio;
