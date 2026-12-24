// what a mod loader puts in place of the game's audio files. As it is, nothing: the loaders read the game's own. The
// one in use is set before the audio starts
#pragma once

#include "../../Core/_types.h"
#include "AEBankLoader.h"

#include <vector>

class CAEModFiles
{
public:
    // a config file's path (AUDIO\CONFIG\*.DAT): a mod's copy when one has it, else pGamePath
    virtual const char* GetConfigPath(const char* pGamePath)
    {
        return pGamePath;
    }
    // a mod's stream pack of that name (AUDIO\STREAMS\*), NULL when none has it; any thread
    virtual const char* GetStreamPackPath(const char* pBaseFilename)
    {
        return NULL;
    }

    // the banks are read through here, in place of the cd stream; the rest is only called then
    virtual bool HasBankFiles()
    {
        return false;
    }
    // the packs in PakFiles.dat's order, each resolved to a mod's copy or the game's
    virtual void SetSfxPaks(const tSfxPackFile* pPaks, int16 NumPaks) {}
    // builds the banks with the mods' waves in, setting their lookups' sizes, and starts the bank reader
    virtual void BuildBanks(tBankLookup* pLookup, int16 NumBanks, int16 NumBankSlots) {}
    virtual void ShutdownBanks() {}
    // the bank loader's, with no read on its way: the banks whose waves changed since they were built are built
    // again from BankLkup.dat's lookups, changed[bank] set for them
    virtual void RebuildBanks(tBankLookup* pLookup, int16 NumBanks, std::vector<bool>& changed) {}
    // reads NumBytes of a bank as the game lays it out (header, then the sounds) from Offset, in the background: one
    // read at a time, done when GetBankReadStatus is 0 again
    virtual void ReadBank(int16 BankID, uint32 Offset, void* pDest, uint32 NumBytes) {}
    // CdStream::GetStatus's codes: 0 or CDSTREAM_STATUS_READING
    virtual int GetBankReadStatus()
    {
        return 0;
    }
    // a bank slot's memory for NumBytes: the slot's own (pSlot, SlotBytes) until a bank outgrows it, then a larger
    // block of its own. The old one is kept until shutdown, as a looping sound can still read it
    virtual char* GetBankSlotMemory(int16 BankSlotID, uint32 NumBytes, char* pSlot, uint32 SlotBytes)
    {
        return pSlot;
    }
};

inline CAEModFiles g_AENoModFiles;
inline CAEModFiles* g_pAEModFiles = &g_AENoModFiles;
