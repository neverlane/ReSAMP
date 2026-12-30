#pragma once

#include "../../Core/_types.h"

#include <mutex>

#include <vector>

struct tVirtualChannelSettings;

#define SFX_BANK_MAX_SOUNDS 400

typedef struct
{
    int BankOffset;
    int LoopStartOffset;
    unsigned short Frequency;
    short Headroom;
} tSound;

typedef struct
{
    unsigned int SRAMAddress;
    unsigned int NumBytes;
    int LoadSemaID;
    int PlaySemaID;
    short Bank;
    short NumSounds;
    tSound Sounds[SFX_BANK_MAX_SOUNDS];
} tBankSlot;

typedef struct
{
    unsigned char PackFile;
    unsigned int FileOffset;
    unsigned int NumBytes;
} tBankLookup;

typedef struct
{
    char BaseFilename[9];
    unsigned int FileCopyLSNs[10];
} tSfxPackFile;

typedef struct
{
    tBankSlot* pBankSlot;
    uint32 Offset;
    uint32 NumBytes;
    char* pData;
    void* pBuffer;
    int32 Status;
    int16 Bank;
    int16 BankSlot;
    int16 Sound;
    uint8 PackFile;
} tBankRequest;

typedef struct
{
    int16 NumSounds;
    tSound Sounds[SFX_BANK_MAX_SOUNDS];
} tBankHeader;

class CAEBankLoader
{
protected:
    tBankSlot* m_pBankSlotData;
    tBankLookup* m_pBankLookupData;
    tSfxPackFile* m_pSfxPakLookupData;
    int16 m_nBankSlotCount;
    int16 m_nBankCount;
    int16 m_nSfxPakCount;
    bool m_bInitialised;
    uint32 m_nBankBufferSize;
    char* m_pBankBuffer;
    std::vector<std::vector<char>> m_largeSlots;            // by slot, empty while its banks fit in m_pBankBuffer
    int32* m_pPakFileHandles;
    int64* m_pSfxPakSizes;            // 0 for a pack that isn't there
    tBankRequest m_aRequests[50];
    int16 m_nOldestRequest;
    int16 m_nNextRequest;
    int16 m_nStreamChannel;
    int16 m_aBankSlotSounds[60];            // a bank slot's: 60 from the 0x6e4 bytes CAEAudioHardware::Initialise allocates
    // the requests and what the slots hold: the game asks and looks, the sound thread reads the banks in. It alone changes the
    // slots, so it doesn't lock to look at them, and copies a bank without it
    std::recursive_mutex m_lock;

public:
    CAEBankLoader();
    ~CAEBankLoader();
    bool Initialise();
    void readAudioStreams();
    float GetSoundHeadroom(uint16 SoundID, int16 BankSlotID);
    void UpdateVirtualChannels(tVirtualChannelSettings* pSettings, int16* pSoundLengths, int16* pLoopTimes);

protected:
    tBankLookup* GetBankLookup(uint16 BankID);
    char* GetBankSlotMemory(int16 BankSlotID, uint32 NumBytes);            // a bank slot's memory, NumBytes of it: its part of m_pBankBuffer, or a larger block of its own
    bool IsBankInPack(const tBankRequest* pRequest);                       // false when the request's pack is missing or cut short
    void FinishEmptyRequest(tBankRequest* pRequest);                       // ends a request whose bank or sound can't be read: loaded, but without sounds
    bool LoadBankSlotFile();
    bool LoadBankLookupFile();
    bool LoadSFXPakLookupFile();
    void InitialiseBankRequests();
    void CalculateBankSlotAddresses();
};
