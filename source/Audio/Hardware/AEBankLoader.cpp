#include "../../Core/CdStream.h"
#include "../../Core/Exceptions.h"
#include "../../Core/FileMgr.h"
#include "../../Core/Log.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Platform/platform.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AEMP3BankLoader.h"
#include "AEModFiles.h"

#include <tracy/Tracy.hpp>

#include <algorithm>
#include <string.h>
#include <vector>

// mod loader: how long ReloadModBanks waits for the bank reads on their way, in ms
static constexpr int32 MOD_BANK_FLUSH_TIMEOUT = 5000;

CAEBankLoader::CAEBankLoader()
{
    m_bInitialised = false;
    m_nStreamChannel = CDSTREAM_AUDIO_CHANNEL;
}

CAEBankLoader::~CAEBankLoader()
{
    if (g_pAEModFiles->HasBankFiles())
        g_pAEModFiles->ShutdownBanks();

    if (m_bInitialised)
    {
        delete[] m_pBankSlotData;
        CMemoryMgr::Free(m_pBankBuffer);
        delete[] m_pBankLookupData;
        delete[] m_pPakFileHandles;
        delete[] m_pSfxPakSizes;
    }
}

void CAEBankLoader::InitialiseBankRequests()
{
    for (int i = 0; i < 50; i++)
    {
        m_aRequests[i].Bank = -1;
        m_aRequests[i].BankSlot = -1;
        m_aRequests[i].Sound = -1;
        m_aRequests[i].pBankSlot = NULL;
        m_aRequests[i].pBuffer = NULL;
        m_aRequests[i].Status = 0;
    }

    m_nOldestRequest = 0;
    m_nNextRequest = 0;
}

void CAEBankLoader::CalculateBankSlotAddresses()
{
    uint32 Address = 0;

    for (int i = 0; i < m_nBankSlotCount; i++)
    {
        m_pBankSlotData[i].SRAMAddress = Address;
        Address += m_pBankSlotData[i].NumBytes;
    }
}

bool CAEBankLoader::LoadBankLookupFile()
{
    uint32 dwBytesRead, dwFileSize;
    FILE* hFile = CFileMgr::OpenFile(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\BANKLKUP.DAT"), "rb");

    if (hFile == NULL)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize <= 0)
    {
        CFileMgr::LogError("file is empty: AUDIO\\CONFIG\\BANKLKUP.DAT");
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nBankCount = (int16)(dwFileSize / sizeof(tBankLookup));
    m_pBankLookupData = new tBankLookup[m_nBankCount];

    dwBytesRead = CFileMgr::Read(hFile, (char*)m_pBankLookupData, dwFileSize);

    if (dwFileSize != dwBytesRead)
    {
        CFileMgr::LogError("file couldn't be read: AUDIO\\CONFIG\\BANKLKUP.DAT");
        delete[] m_pBankLookupData;
        m_pBankLookupData = NULL;
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::CloseFile(hFile);

    return true;
}

bool CAEBankLoader::LoadSFXPakLookupFile()
{
    uint32 dwBytesRead, dwFileSize;
    char Filename[128];

    FILE* hFile = CFileMgr::OpenFile(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\PAKFILES.DAT"), "rb");

    if (hFile == NULL)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);
    if (dwFileSize <= 0)
    {
        CFileMgr::LogError("file is empty: AUDIO\\CONFIG\\PAKFILES.DAT");
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nSfxPakCount = (int16)(dwFileSize / sizeof(tSfxPackFile));
    m_pSfxPakLookupData = new tSfxPackFile[m_nSfxPakCount];

    dwBytesRead = CFileMgr::Read(hFile, (char*)m_pSfxPakLookupData, dwFileSize);

    CFileMgr::CloseFile(hFile);

    if (dwFileSize != dwBytesRead)
    {
        CFileMgr::LogError("file couldn't be read: AUDIO\\CONFIG\\PAKFILES.DAT");
        delete[] m_pSfxPakLookupData;
        m_pSfxPakLookupData = NULL;
        return false;
    }

    m_pPakFileHandles = new int32[m_nSfxPakCount];
    m_pSfxPakSizes = new int64[m_nSfxPakCount]();

    if (g_pAEModFiles->HasBankFiles())
    {
        // mod loader: the mods' packs and waves are read by the mods' reader, not the cd stream
        g_pAEModFiles->SetSfxPaks(m_pSfxPakLookupData, m_nSfxPakCount);
        memset(m_pPakFileHandles, 0, sizeof(int32) * m_nSfxPakCount);
    }
    else
    {
        for (int i = 0; i < m_nSfxPakCount; i++)
        {
            StrCopy(Filename, "AUDIO\\SFX\\");
            StrCat(Filename, m_pSfxPakLookupData[i].BaseFilename);
            // fix: the original read a pack that can't be opened from the first image, gta3.img
            int32 lsn = CdStream::Open(Filename);
            if (lsn < 0)
                CFileMgr::LogError("sound pack couldn't be opened: %s", Filename);
            m_pPakFileHandles[i] = lsn < 0 ? 0 : lsn;
            m_pSfxPakSizes[i] = lsn < 0 ? 0 : CdStream::GetImageSize(lsn);
        }
    }

    delete[] m_pSfxPakLookupData;
    m_pSfxPakLookupData = NULL;

    return true;
}

bool CAEBankLoader::IsBankInPack(const tBankRequest* pRequest)
{
    if (pRequest->PackFile >= m_nSfxPakCount)
        return false;
    int64 end = (int64)pRequest->Offset + sizeof(tBankHeader) + m_pBankLookupData[pRequest->Bank].NumBytes;
    return end <= m_pSfxPakSizes[pRequest->PackFile];
}

void CAEBankLoader::FinishEmptyRequest(tBankRequest* pRequest)
{
    // a missing pack is in the log already
    if (g_pAEModFiles->HasBankFiles() || (pRequest->PackFile < m_nSfxPakCount && m_pSfxPakSizes[pRequest->PackFile]))
    {
        if (pRequest->Sound == -1)
            CFileMgr::LogError("audio: bank %d couldn't be read, it's silent", pRequest->Bank);
        else
            CFileMgr::LogError("audio: sound %d of bank %d couldn't be read, it's silent", pRequest->Sound, pRequest->Bank);
    }

    tBankSlot* pSlot = &m_pBankSlotData[pRequest->BankSlot];
    memset(pSlot->Sounds, 0, sizeof(pSlot->Sounds));
    pSlot->Bank = pRequest->Bank;
    pSlot->NumSounds = 0;
    m_aBankSlotSounds[pRequest->BankSlot] = pRequest->Sound;

    CMemoryMgr::Free(pRequest->pBuffer);
    pRequest->Bank = -1;
    pRequest->BankSlot = -1;
    pRequest->Sound = -1;
    pRequest->pBuffer = NULL;
    pRequest->Status = 0;
}

void CAEBankLoader::readAudioStreams()
{
    ZoneScopedN("CAEBankLoader::readAudioStreams");

    std::unique_lock<std::recursive_mutex> lock(m_lock);
    // always on, the sdl cd stream's timing hits the race on every start
    // fix: the requests share one CD stream channel, so two for one bank slot could end out of order (the original's
    // race, hanging InitialisePostLoading). The status is read once per pass and requests are served oldest first
    // mod loader: with the mods' banks, the mods' reader stands in for the channel, one read at a time as well
    bool bModBanks = g_pAEModFiles->HasBankFiles();
    int ChannelStatus = bModBanks ? g_pAEModFiles->GetBankReadStatus() : CdStream::GetStatus(m_nStreamChannel);

    for (int Age = 0; Age < 50; Age++)
    {
        int i = (m_nNextRequest + Age) % 50;
        tBankRequest* pRequest = &m_aRequests[i];

        switch (pRequest->Status)
        {
            case 3:
                if (ChannelStatus == 0 && pRequest->Sound != -1)
                {
                    lock.unlock();
                    memcpy(GetBankSlotMemory(pRequest->BankSlot, pRequest->NumBytes), pRequest->pData, pRequest->NumBytes);
                    lock.lock();
                    m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                    m_pBankSlotData[pRequest->BankSlot].Sounds[pRequest->Sound].BankOffset = 0;
                    m_pBankSlotData[pRequest->BankSlot].Sounds[(pRequest->Sound + 1) % SFX_BANK_MAX_SOUNDS].BankOffset = pRequest->NumBytes;
                    m_aBankSlotSounds[pRequest->BankSlot] = pRequest->Sound;
                    CMemoryMgr::Free(pRequest->pBuffer);
                    pRequest->Bank = -1;
                    pRequest->BankSlot = -1;
                    pRequest->Sound = -1;
                    pRequest->pBuffer = NULL;
                    pRequest->Status = 0;
                    if (m_nOldestRequest == i)
                        m_nOldestRequest = (m_nOldestRequest + 1) % 50;
                }
                break;
            case 2:
                if (ChannelStatus == 0)
                {
                    int16 NumSounds = ((tBankHeader*)pRequest->pData)->NumSounds;
                    if (NumSounds <= 0 || NumSounds > SFX_BANK_MAX_SOUNDS || pRequest->Sound >= NumSounds)
                        FinishEmptyRequest(pRequest);
                    else if (pRequest->Sound == -1)
                    {
                        lock.unlock();
                        memcpy(GetBankSlotMemory(pRequest->BankSlot, pRequest->NumBytes), pRequest->pData + sizeof(tBankHeader), pRequest->NumBytes);
                        lock.lock();
                        memcpy(m_pBankSlotData[pRequest->BankSlot].Sounds, ((tBankHeader*)pRequest->pData)->Sounds, sizeof(tSound) * SFX_BANK_MAX_SOUNDS);
                        m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                        m_pBankSlotData[pRequest->BankSlot].NumSounds = ((tBankHeader*)pRequest->pData)->NumSounds;
                        m_aBankSlotSounds[pRequest->BankSlot] = -1;
                        CMemoryMgr::Free(pRequest->pBuffer);
                        pRequest->Bank = -1;
                        pRequest->BankSlot = -1;
                        pRequest->Sound = -1;
                        pRequest->pBuffer = NULL;
                        pRequest->Status = 0;
                    }
                    else
                    {
                        memcpy(m_pBankSlotData[pRequest->BankSlot].Sounds, ((tBankHeader*)pRequest->pData)->Sounds, sizeof(tSound) * SFX_BANK_MAX_SOUNDS);
                        m_pBankSlotData[pRequest->BankSlot].Bank = -1;
                        m_pBankSlotData[pRequest->BankSlot].NumSounds = -1;
                        m_aBankSlotSounds[pRequest->BankSlot] = -1;

                        tBankHeader* pHeader = (tBankHeader*)pRequest->pData;
                        tSound* pSound;

                        if (pRequest->Sound < pHeader->NumSounds - 1)
                        {
                            pSound = &pHeader->Sounds[pRequest->Sound];
                            pRequest->NumBytes = pHeader->Sounds[pRequest->Sound + 1].BankOffset - pSound->BankOffset;
                        }
                        else
                        {
                            pSound = &pHeader->Sounds[pRequest->Sound];
                            pRequest->NumBytes = m_pBankLookupData[pRequest->Bank].NumBytes - pSound->BankOffset;
                        }

                        uint32 NumSectors = (pRequest->NumBytes >> 11) + 2;
                        pRequest->Offset += pSound->BankOffset + sizeof(tBankHeader);
                        uint32 Sector = pRequest->Offset >> 11;

                        CMemoryMgr::Free(pRequest->pBuffer);
                        pRequest->pBuffer = CMemoryMgr::Malloc(NumSectors << 11, 0);
                        pRequest->pData = (char*)pRequest->pBuffer + (pRequest->Offset - (Sector << 11));
                        if (bModBanks)
                            g_pAEModFiles->ReadBank(pRequest->Bank, pRequest->Offset - m_pBankLookupData[pRequest->Bank].FileOffset, pRequest->pData, pRequest->NumBytes);
                        else
                            CdStream::Read(m_nStreamChannel, pRequest->pBuffer, m_pPakFileHandles[pRequest->PackFile] | (Sector & 0xffffff), NumSectors);
                        pRequest->Status = 3;
                        ChannelStatus = CDSTREAM_STATUS_READING;
                    }
                }
                break;
            case 1:
                if (ChannelStatus == 0)
                {
                    if (!bModBanks && !IsBankInPack(pRequest))
                    {
                        FinishEmptyRequest(pRequest);
                        break;
                    }
                    uint32 NumSectors;

                    if (pRequest->Sound == -1)
                        NumSectors = ((pRequest->NumBytes + sizeof(tBankHeader)) >> 11) + 2;
                    else
                        NumSectors = 4;

                    uint32 Sector = pRequest->Offset >> 11;

                    pRequest->pBuffer = CMemoryMgr::Malloc(NumSectors << 11, 0);
                    pRequest->pData = (char*)pRequest->pBuffer + (pRequest->Offset - (Sector << 11));
                    memset(pRequest->pData, 0, sizeof(tBankHeader));
                    if (bModBanks)
                        g_pAEModFiles->ReadBank(pRequest->Bank, pRequest->Offset - m_pBankLookupData[pRequest->Bank].FileOffset, pRequest->pData,
                                                pRequest->Sound == -1 ? pRequest->NumBytes + sizeof(tBankHeader) : sizeof(tBankHeader));
                    else
                        CdStream::Read(m_nStreamChannel, pRequest->pBuffer, m_pPakFileHandles[pRequest->PackFile] | (Sector & 0xffffff), NumSectors);
                    pRequest->Status = 2;
                    ChannelStatus = CDSTREAM_STATUS_READING;
                }
                break;
        }
    }
}

char* CAEBankLoader::GetBankSlotMemory(int16 BankSlotID, uint32 NumBytes)
{
    const tBankSlot& slot = m_pBankSlotData[BankSlotID];
    std::vector<char>& large = m_largeSlots[BankSlotID];

    // fix: the original wrote a bank larger than its slot over the next ones: repacked sounds muted the menu's
    if (NumBytes > std::max<size_t>(slot.NumBytes, large.size()))
        large.resize(NumBytes);

    return large.empty() ? m_pBankBuffer + slot.SRAMAddress : large.data();
}

tBankLookup* CAEBankLoader::GetBankLookup(uint16 BankID)
{
    if (!m_bInitialised)
        return NULL;

    if (BankID >= m_nBankCount)
        return NULL;

    return &m_pBankLookupData[BankID];
}

float CAEBankLoader::GetSoundHeadroom(uint16 SoundID, int16 BankSlotID)
{
    if (!m_bInitialised)
        return 0.0f;

    std::lock_guard<std::recursive_mutex> lock(m_lock);
    return m_pBankSlotData[BankSlotID].Sounds[SoundID].Headroom / 100.0f;
}

bool CAEMP3BankLoader::IsSoundBankLoaded(uint16 BankID, int16 BankSlotID)
{
    if (!m_bInitialised)
        return false;

    std::lock_guard<std::recursive_mutex> lock(m_lock);
    return m_pBankSlotData[BankSlotID].Bank == BankID;
}

bool CAEMP3BankLoader::GetSoundBankLoadingStatus(uint16 BankID, int16 BankSlotID)
{
    if (!m_bInitialised)
        return false;

    return IsSoundBankLoaded(BankID, BankSlotID);
}

void* CAEMP3BankLoader::GetSoundBuffer(uint16 SoundID, int16 BankSlotID, uint32* pNumBytes, uint16* pFrequency)
{
    if (!m_bInitialised)
        return NULL;

    short Bank = m_pBankSlotData[BankSlotID].Bank;

    if (Bank == -1 || (m_pBankSlotData[BankSlotID].NumSounds != -1 && m_pBankSlotData[BankSlotID].NumSounds <= SoundID) ||
        (m_pBankSlotData[BankSlotID].NumSounds == -1 && m_aBankSlotSounds[BankSlotID] != SoundID))
        return NULL;

    if ((SoundID < SFX_BANK_MAX_SOUNDS && m_pBankSlotData[BankSlotID].NumSounds == -1) || SoundID < m_pBankSlotData[BankSlotID].NumSounds - 1)
        *pNumBytes = m_pBankSlotData[BankSlotID].Sounds[(SoundID + 1) % SFX_BANK_MAX_SOUNDS].BankOffset - m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset;
    else
        *pNumBytes = m_pBankLookupData[m_pBankSlotData[BankSlotID].Bank].NumBytes - m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset;

    *pFrequency = m_pBankSlotData[BankSlotID].Sounds[SoundID].Frequency;

    return m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset + GetBankSlotMemory(BankSlotID, 0);
}

int CAEMP3BankLoader::GetLoopOffset(uint16 SoundID, int16 BankSlotID)
{
    if (!m_bInitialised)
        return -1;

    return m_pBankSlotData[BankSlotID].Sounds[SoundID].LoopStartOffset;
}

bool CAEMP3BankLoader::IsSoundLoaded(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    std::lock_guard<std::recursive_mutex> lock(m_lock);
    if (m_bInitialised && m_pBankSlotData[BankSlotID].Bank == BankID && m_aBankSlotSounds[BankSlotID] == SoundID)
        return true;

    return false;
}

uint8 CAEMP3BankLoader::GetSoundLoadingStatus(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return 1;

    return 0;
}

void CAEBankLoader::UpdateVirtualChannels(tVirtualChannelSettings* pSettings, int16* pSoundLengths, int16* pLoopTimes)
{
    ZoneScopedN("CAEBankLoader::UpdateVirtualChannels");

    bool bDebug = false;
    if (bDebug)
    {
        pSoundLengths[0] = pLoopTimes[0] * pSoundLengths[0];
        pSoundLengths[1] = pLoopTimes[1] * pSoundLengths[1];
        pSoundLengths[2] = pLoopTimes[2] * pSoundLengths[2];
        pSoundLengths[3] = pLoopTimes[3] * pSoundLengths[3];
        pSoundLengths[4] = pLoopTimes[4] * pSoundLengths[4];
        pSoundLengths[5] = pLoopTimes[5] * pSoundLengths[5];
        pSoundLengths[6] = pLoopTimes[6] * pSoundLengths[6];
        pSoundLengths[7] = pLoopTimes[7] * pSoundLengths[7];
        pSoundLengths[8] = pLoopTimes[8] * pSoundLengths[8];
        pSoundLengths[9] = pLoopTimes[9] * pSoundLengths[9];
        pSoundLengths[10] = pLoopTimes[10] * pSoundLengths[10];
        pSoundLengths[11] = pLoopTimes[11] * pSoundLengths[11];
        pSoundLengths[12] = pLoopTimes[12] * pSoundLengths[12];
        pSoundLengths[13] = pLoopTimes[13] * pSoundLengths[13];
        pSoundLengths[14] = pLoopTimes[14] * pSoundLengths[14];
        pSoundLengths[15] = pLoopTimes[15] * pSoundLengths[15];
        pSoundLengths[16] = pLoopTimes[16] * pSoundLengths[16];
        pSoundLengths[17] = pLoopTimes[17] * pSoundLengths[17];
        pSoundLengths[18] = pLoopTimes[18] * pSoundLengths[18];
        pSoundLengths[19] = pLoopTimes[19] * pSoundLengths[19];
        pSoundLengths[20] = pLoopTimes[20] * pSoundLengths[20];
        pSoundLengths[21] = pLoopTimes[21] * pSoundLengths[21];
        pSoundLengths[22] = pLoopTimes[22] * pSoundLengths[22];
        pSoundLengths[23] = pLoopTimes[23] * pSoundLengths[23];
        pSoundLengths[24] = pLoopTimes[24] * pSoundLengths[24];
        pSoundLengths[25] = pLoopTimes[25] * pSoundLengths[25];
        pSoundLengths[26] = pLoopTimes[26] * pSoundLengths[26];
        pSoundLengths[27] = pLoopTimes[27] * pSoundLengths[27];
        pSoundLengths[28] = pLoopTimes[28] * pSoundLengths[28];
        pSoundLengths[29] = pLoopTimes[29] * pSoundLengths[29];
        pSoundLengths[30] = pLoopTimes[30] * pSoundLengths[30];
        pSoundLengths[31] = pLoopTimes[31] * pSoundLengths[31];
        pSoundLengths[32] = pLoopTimes[32] * pSoundLengths[32];
        pSoundLengths[33] = pLoopTimes[33] * pSoundLengths[33];
        pSoundLengths[34] = pLoopTimes[34] * pSoundLengths[34];
        pSoundLengths[35] = pLoopTimes[35] * pSoundLengths[35];
        pSoundLengths[36] = pLoopTimes[36] * pSoundLengths[36];
        pSoundLengths[37] = pLoopTimes[37] * pSoundLengths[37];
        pSoundLengths[38] = pLoopTimes[38] * pSoundLengths[38];
        pSoundLengths[39] = pLoopTimes[39] * pSoundLengths[39];
        pSoundLengths[40] = pLoopTimes[40] * pSoundLengths[40];
        pSoundLengths[41] = pLoopTimes[41] * pSoundLengths[41];
        pSoundLengths[42] = pLoopTimes[42] * pSoundLengths[42];
        pSoundLengths[43] = pLoopTimes[43] * pSoundLengths[43];
        pSoundLengths[44] = pLoopTimes[44] * pSoundLengths[44];
        pSoundLengths[45] = pLoopTimes[45] * pSoundLengths[45];
        pSoundLengths[46] = pLoopTimes[46] * pSoundLengths[46];
        pSoundLengths[47] = pLoopTimes[47] * pSoundLengths[47];
        pSoundLengths[100] = 1;
    }

    for (int VirtualChannel = 0; VirtualChannel < 300; VirtualChannel++)
    {
        short curBankSlot = pSettings->BankSlotIDs[VirtualChannel];

        if (curBankSlot >= 0)
        {
            short curSound = pSettings->SoundIDs[VirtualChannel];

            if (curSound >= 0)
            {
                short Bank = m_pBankSlotData[curBankSlot].Bank;

                if (Bank != -1)
                {
                    short NumSounds = m_pBankSlotData[curBankSlot].NumSounds;

                    if (curSound < NumSounds || NumSounds < 0)
                    {
                        int SoundBytes;
                        if (curSound == NumSounds - 1)
                            SoundBytes = m_pBankLookupData[Bank].NumBytes - m_pBankSlotData[curBankSlot].Sounds[curSound].BankOffset;
                        else
                            SoundBytes = m_pBankSlotData[curBankSlot].Sounds[curSound + 1].BankOffset - m_pBankSlotData[curBankSlot].Sounds[curSound].BankOffset;
                        int16 SoundLength = CAEAudioUtility::ConvertFromBytesToMS(SoundBytes, m_pBankSlotData[curBankSlot].Sounds[curSound].Frequency, 1);
                        int16 LoopStartTime;

                        int LoopStartOffset = m_pBankSlotData[pSettings->BankSlotIDs[VirtualChannel]].Sounds[pSettings->SoundIDs[VirtualChannel]].LoopStartOffset;

                        if (LoopStartOffset == -1)
                            LoopStartTime = -1;
                        else
                        {
                            LoopStartOffset *= 2;
                            LoopStartTime = CAEAudioUtility::ConvertFromBytesToMS(
                                LoopStartOffset, m_pBankSlotData[pSettings->BankSlotIDs[VirtualChannel]].Sounds[pSettings->SoundIDs[VirtualChannel]].Frequency, 1);
                        }

                        pLoopTimes[VirtualChannel] = LoopStartOffset;
                        pSoundLengths[VirtualChannel] = SoundLength;
                        pLoopTimes[VirtualChannel] = LoopStartTime;
                        continue;
                    }
                }
            }
        }

        pSoundLengths[VirtualChannel] = -1;
        pLoopTimes[VirtualChannel] = -1;
    }
}

bool CAEBankLoader::LoadBankSlotFile()
{
    uint32 dwBytesRead, dwFileSize;

    FILE* hFile = CFileMgr::OpenFile(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\BANKSLOT.DAT"), "rb");

    if (hFile == NULL)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize <= 2)
    {
        CFileMgr::LogError("file is empty: AUDIO\\CONFIG\\BANKSLOT.DAT");
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::Read(hFile, (char*)&m_nBankSlotCount, sizeof(m_nBankSlotCount));

    m_pBankSlotData = new tBankSlot[m_nBankSlotCount];

    if (m_pBankSlotData == NULL)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    dwBytesRead = CFileMgr::Read(hFile, (char*)m_pBankSlotData, dwFileSize - 2);

    if (dwFileSize - 2 != dwBytesRead)
    {
        CFileMgr::CloseFile(hFile);
        delete[] m_pBankSlotData;
        m_pBankSlotData = NULL;
        return false;
    }

    CFileMgr::CloseFile(hFile);

    CalculateBankSlotAddresses();

    m_nBankBufferSize = m_pBankSlotData[m_nBankSlotCount - 1].SRAMAddress + m_pBankSlotData[m_nBankSlotCount - 1].NumBytes;
    m_pBankBuffer = (char*)CMemoryMgr::Malloc(m_nBankBufferSize, 0);
    m_largeSlots.resize(m_nBankSlotCount);

    return true;
}

void CAEMP3BankLoader::LoadSoundBank(uint16 BankID, int16 BankSlotID)
{
    ZoneScopedN("CAEMP3BankLoader::LoadSoundBank");

    if (!m_bInitialised)
        return;

    if (BankID >= m_nBankCount || BankSlotID < 0 || BankSlotID >= m_nBankSlotCount)
        return;

    std::lock_guard<std::recursive_mutex> lock(m_lock);
    if (IsSoundBankLoaded(BankID, BankSlotID))
        return;

    int i = 0;
    while (i < 50)
    {
        if (m_aRequests[i].Bank == BankID && m_aRequests[i].BankSlot == BankSlotID)
            return;
        i++;
    }

    // fix: with all of them waiting the original wrote over the oldest, being read maybe. Who needs it asks again
    if (m_aRequests[m_nNextRequest].Status)
        return;

    tBankLookup* pLookup = GetBankLookup(BankID);

    m_aRequests[m_nNextRequest].Bank = BankID;
    m_aRequests[m_nNextRequest].BankSlot = BankSlotID;
    m_aRequests[m_nNextRequest].Sound = -1;
    m_aRequests[m_nNextRequest].pBankSlot = &m_pBankSlotData[BankSlotID];
    m_aRequests[m_nNextRequest].PackFile = pLookup->PackFile;
    m_aRequests[m_nNextRequest].Offset = pLookup->FileOffset;
    m_aRequests[m_nNextRequest].NumBytes = pLookup->NumBytes;
    m_aRequests[m_nNextRequest].Status = 1;
    m_nNextRequest = (m_nNextRequest + 1) % 50;
}

void CAEMP3BankLoader::LoadSound(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    ZoneScopedN("CAEMP3BankLoader::LoadSound");

    if (!m_bInitialised)
        return;

    if (SoundID >= SFX_BANK_MAX_SOUNDS || BankID >= m_nBankCount || BankSlotID < 0 || BankSlotID >= m_nBankSlotCount)
        return;

    std::lock_guard<std::recursive_mutex> lock(m_lock);
    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return;

    int i = 0;
    while (i < 50)
    {
        if (m_aRequests[i].Sound == SoundID && m_aRequests[i].Bank == BankID && m_aRequests[i].BankSlot == BankSlotID)
            return;
        i++;
    }

    if (m_aRequests[m_nNextRequest].Status)
        return;

    tBankLookup* pLookup = GetBankLookup(BankID);

    m_aRequests[m_nNextRequest].Bank = BankID;
    m_aRequests[m_nNextRequest].BankSlot = BankSlotID;
    m_aRequests[m_nNextRequest].Sound = SoundID;
    m_aRequests[m_nNextRequest].pBankSlot = &m_pBankSlotData[BankSlotID];
    m_aRequests[m_nNextRequest].PackFile = pLookup->PackFile;
    m_aRequests[m_nNextRequest].Offset = pLookup->FileOffset;
    m_aRequests[m_nNextRequest].Status = 1;
    m_nNextRequest = (m_nNextRequest + 1) % 50;
}

void CAEMP3BankLoader::ReloadModBanks(void (*pStopSounds)(int16 BankSlotID))
{
    if (!m_bInitialised || !g_pAEModFiles->HasBankFiles())
        return;

    // the requests end first, the mods' reader reads them without the frame's service
    for (int32 waited = 0;; waited++)
    {
        readAudioStreams();
        bool bBusy = g_pAEModFiles->GetBankReadStatus() != 0;
        for (int32 i = 0; i < 50 && !bBusy; i++)
            bBusy = m_aRequests[i].Status != 0;
        if (!bBusy)
            break;
        if (waited >= MOD_BANK_FLUSH_TIMEOUT)
        {
            CLog::Print("! audio: the bank reads didn't end, the waves take a restart");
            return;
        }
        SDL_Delay(1);
    }

    std::vector<bool> changed;
    g_pAEModFiles->RebuildBanks(m_pBankLookupData, m_nBankCount, changed);

    for (int16 slot = 0; slot < m_nBankSlotCount; slot++)
    {
        int16 bank = m_pBankSlotData[slot].Bank;
        if (bank < 0 || bank >= m_nBankCount || !changed[bank])
            continue;

        // a looping sound reads the slot's memory as it plays
        pStopSounds(slot);
        int16 sound = m_aBankSlotSounds[slot];
        m_pBankSlotData[slot].Bank = -1;
        m_aBankSlotSounds[slot] = -1;
        if (sound == -1)
            LoadSoundBank(bank, slot);
        else
            LoadSound(bank, sound, slot);
    }
}

bool CAEBankLoader::Initialise()
{
    InitialiseBankRequests();

    // fix: the original went on without them and waited for the banks for good
    if (!LoadBankSlotFile())
        FatalError("AUDIO\\CONFIG\\BANKSLOT.DAT is missing or wrong");

    if (!LoadBankLookupFile())
        FatalError("AUDIO\\CONFIG\\BANKLKUP.DAT is missing or wrong");

    if (!LoadSFXPakLookupFile())
        FatalError("AUDIO\\CONFIG\\PAKFILES.DAT is missing or wrong");

    m_bInitialised = true;

    // mod loader: the banks with the mods' waves in, and their reader
    if (g_pAEModFiles->HasBankFiles())
        g_pAEModFiles->BuildBanks(m_pBankLookupData, m_nBankCount);

    return true;
}
