#pragma once

#include "../../Core/_types.h"
#include "AEBankLoader.h"

class CAEMP3BankLoader : public CAEBankLoader
{
public:
    CAEMP3BankLoader() {}
    ~CAEMP3BankLoader() {}
    bool IsSoundBankLoaded(uint16 BankID, int16 BankSlotID);
    bool GetSoundBankLoadingStatus(uint16 BankID, int16 BankSlotID);
    void* GetSoundBuffer(uint16 SoundID, int16 BankSlotID, uint32* pNumBytes, uint16* pFrequency);
    int GetLoopOffset(uint16 SoundID, int16 BankSlotID);
    bool IsSoundLoaded(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    uint8 GetSoundLoadingStatus(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    void LoadSoundBank(uint16 BankID, int16 BankSlotID);
    void LoadSound(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    // mod loader: CAEModFiles's waves changed. The reads on their way end, the banks are built again, and the slots
    // holding a changed bank have their sounds stopped and load it again (std.bank's ReloadBankSlot)
    void ReloadModBanks(void (*pStopSounds)(int16 BankSlotID));
};
