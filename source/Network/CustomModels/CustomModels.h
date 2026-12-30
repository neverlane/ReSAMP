// 0.3.DL's custom models: the server's records of them, and their files on the way from it to the cache,
// <user files>\SAMP\cache\<host>.<port>\0x<crc>.dff and .txd. CCustomModelSlots has the ones that are here in the game
#pragma once

#include "../Transport/NetMessages.h"

#include <memory>
#include <stdio.h>
#include <string>
#include <vector>

#define CUSTOM_MODEL_WORKERS 6            // files taken from urls at once

struct SCustomModelDownload
{
    FILE* pFile = nullptr;
    uint8 nType = 0;            // SModelFile's FILE_DFF or FILE_TXD
    uint32 nDownloaded = 0;
    uint32 nTotal = 0;
    uint32 nCrc = 0;             // of what's downloaded
    uint32 nHash = 0;            // what it's to be
    uint32 nIndex = 0;
    int32 nError = 0;            // it's of no use any more, the rest is thrown away
    std::string temporaryPath;
};

struct SCustomModelRecord
{
    SModelInfo info;
    bool bDffCached = false, bTxdCached = false;
    bool bDffRequested = false, bTxdRequested = false;
    bool bFailed = false;
    bool bInGame = false;            // it was given to the game, whatever became of it
};

class CCustomModels
{
public:
    CCustomModels(const char* szHost, int32 nPort, int32 nVirtualWorld);
    ~CCustomModels();
    CCustomModels(const CCustomModels&) = delete;
    CCustomModels& operator=(const CCustomModels&) = delete;

    void Process();
    int32 GetActiveVirtualWorld() const
    {
        return m_nVirtualWorld;
    }
    void SetActiveVirtualWorld(int32 nWorld);            // its objects are to be there too
    // the server knows that everything's here, there's nothing to process till the next world
    bool GetStopFlag() const
    {
        return m_bStopRequested;
    }
    void RequestStop();
    int32 CountMissingFiles() const;            // of the active world, -1 before all the records are here

    void AddRecord(const SModelInfo& info);
    void DeleteRecord(uint32 nIndex);
    void SetExpectedRecordCount(uint32 nCount);
    void GetObjectHours(int32 nModel, uint8& nHourOn, uint8& nHourOff) const;            // when it's shown, left as they are for one without any

    // the server's answers to a request, its file comes in chunks or is somewhere else
    void OnRequestRefused();
    void BeginDirectDownload(uint8 nType, uint32 nHash);
    void ProcessCompressedChunk(const SModelFile& chunk);
    void FinishDirectDownload();
    void BeginUrlDownload(uint8 nType, uint32 nHash, const char* szUrl);

private:
    struct SWorker
    {
        CCustomModels* pManager = nullptr;
        void* pEasy = nullptr;            // curl's, none while it's free
        SCustomModelDownload download;
    };

    static size_t OnDownloadWrite(void* pData, size_t size, size_t count, void* pWorker);

    bool IsNeeded(const SCustomModelRecord* pRecord) const;
    bool IsFileCached(uint8 nType, uint32 nHash, uint32 nSize) const;
    bool IsFileRequested(uint8 nType, uint32 nHash) const;
    void MarkFailed(uint8 nType, uint32 nHash);
    void MarkNotRequested(uint8 nType, uint32 nHash);
    void RefreshCachedFiles();
    void AddToGame();
    void PurgeUnusedCache();
    std::string FindFile(uint8 nType, uint32 nHash, uint32 nSize) const;            // the cached one, empty for none
    std::string GetFilePath(const std::string& directory, uint8 nType, uint32 nHash) const;

    bool RequestFile(uint8 nType, uint32 nHash);
    void OnAnswer();
    void CheckAnswer();
    void GiveUp(const char* szReason);
    bool IsAwaited(uint8 nType, uint32 nHash) const;
    bool FillDownloadInfo(uint8 nType, uint32 nHash, SCustomModelDownload& download) const;
    bool OpenDownload(SCustomModelDownload& download);
    bool WriteDownload(SCustomModelDownload& download, const void* pData, uint32 nLength);
    void AbortDownload(SCustomModelDownload& download, int32 nError, const char* szDetail);
    void FinishDownload(SCustomModelDownload& download);
    bool VerifyDff(const char* szFile, uint32 nHash);
    bool VerifyTxd(const char* szFile, uint32 nHash);

    bool QueueUrl(SCustomModelDownload& download, const char* szUrl);
    void ProcessWorkers();
    void StopWorkers();
    bool HasReadyWorker() const;
    void CloseWorker(SWorker& worker);

    std::vector<std::unique_ptr<SCustomModelRecord>> m_Records;
    std::string m_CacheDirectory, m_LocalDirectory;
    int32 m_nVirtualWorld;
    bool m_bRecordsComplete = false;
    bool m_bRequestsFinished = false;
    bool m_bStopRequested = false;
    bool m_bAddedToGame = false;            // since the last RefreshCustomModels

    bool m_bWaitingForServer = false;            // it has a request to answer, or sends its file
    bool m_bTransferring = false;                // it sends the file
    uint32 m_nAnswerTick = 0;
    int32 m_nSilences = 0;                 // requests in a row without an answer
    int32 m_nDeadDownloads = 0;            // urls in a row that got nothing
    SCustomModelDownload m_DirectDownload;
    std::vector<uint8> m_Compressed;

    void* m_pMulti = nullptr;            // curl's
    SWorker m_aWorkers[CUSTOM_MODEL_WORKERS];
};
