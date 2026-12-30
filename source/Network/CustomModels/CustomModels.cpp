#include "CustomModels.h"

#include "../../Core/CRC32.h"
#include "../../Core/Log.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/_crt_extensions.h"
#include "../../GUI/ClientConfig.h"
#include "../../GUI/Gui.h"
#include "../../GUI/Windows/DownloadWindow.h"
#include "../../ModelInfo/CustomModelSlots.h"
#include "../NetGame.h"
#include "../Transport/NetSend.h"
#include "ModelFile.h"

#ifdef PLATFORM_WINDOWS
// curl.h skips winsock2 under the project's _WINSOCKAPI_ (which keeps windows.h off winsock.h)
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <7zip/C/LzmaDec.h>
#include <curl/curl.h>
#include <tracy/Tracy.hpp>
#include <unordered_set>

#include <algorithm>
#include <stdlib.h>
#include <string.h>

#define CUSTOM_MODEL_USER_AGENT "SAMP/0.3"
#define CUSTOM_MODEL_MAX_REDIRECTS 10
#define CUSTOM_MODEL_CONNECT_TIMEOUT 10            // seconds, and how long a file may stand still
#define CUSTOM_MODEL_IDLE_TIMEOUT 30
#define CUSTOM_MODEL_MAX_RECORDS 0x10000
#define CUSTOM_MODEL_MAX_TEXTURES 1024
#define CUSTOM_MODEL_ANSWER_TIMEOUT 15000            // ms. open.mp says nothing of a file it doesn't know, sa-mp waited for good
#define CUSTOM_MODEL_SILENT_TIMEOUT 3000             // after one that wasn't answered
#define CUSTOM_MODEL_MAX_SILENCES 3                  // in a row, no more are asked for then

// what the download window shows by a file that failed, sa-mp's numbers
enum
{
    ERROR_LENGTH = 100,
    ERROR_CHECKSUM = 101,
    ERROR_DFF = 102,
    ERROR_TXD = 103,
    ERROR_FILE = 105,            // ours: it can't be written
    ERROR_LZMA = 5001,
    ERROR_REFUSED = 6001,
    ERROR_SILENT = 6002,            // ours: no answer came
};

static bool RemoveFile(const std::string& path)
{
    char szPath[MAX_RESOLVED_PATH];
    return remove(ResolveGamePath(path.c_str(), szPath, sizeof(szPath))) == 0;
}

static bool RenameFile(const std::string& from, const std::string& to)
{
    char szFrom[MAX_RESOLVED_PATH], szTo[MAX_RESOLVED_PATH];
    return rename(ResolveGamePath(from.c_str(), szFrom, sizeof(szFrom)), ResolveGamePath(to.c_str(), szTo, sizeof(szTo))) == 0;
}

static std::string SanitizeCacheHost(const char* szHost)
{
    std::string host;
    for (; *szHost && host.size() < 25; szHost++)
    {
        const char c = *szHost;
        if (c == '.' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            host += c;
    }
    return host;
}

// sa-mp's, for these files alone. elsewhere curl has its own environment variables
static std::string GetProxy()
{
#ifdef PLATFORM_WINDOWS
    char szProxy[261] = {};
    DWORD length = sizeof(szProxy) - 1;
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\SAMP", "artwork_proxy", RRF_RT_REG_SZ, nullptr, szProxy, &length) == ERROR_SUCCESS)
        return szProxy;
#endif
    return "";
}

CCustomModels::CCustomModels(const char* szHost, int32 nPort, int32 nVirtualWorld) : m_nVirtualWorld(nVirtualWorld)
{
    const std::string cache = std::string(ClientGetDataDirectory()) + "\\cache";
    m_LocalDirectory = cache + "\\local";
    m_CacheDirectory = cache + "\\" + SanitizeCacheHost(szHost) + "." + std::to_string(nPort);
    MakeDirectory(m_LocalDirectory.c_str());
    MakeDirectory(m_CacheDirectory.c_str());
    for (SWorker& worker : m_aWorkers)
        worker.pManager = this;
}

CCustomModels::~CCustomModels()
{
    CCustomModelSlots::RemoveAll();
    StopWorkers();
    if (m_pMulti)
        curl_multi_cleanup(m_pMulti);
    if (m_DirectDownload.pFile)
    {
        fclose(m_DirectDownload.pFile);
        RemoveFile(m_DirectDownload.temporaryPath);
    }
    if (pDownloadWindow)
        pDownloadWindow->Hide();
}

void CCustomModels::SetActiveVirtualWorld(int32 nWorld)
{
    if (m_nVirtualWorld == nWorld)
        return;
    m_nVirtualWorld = nWorld;
    m_bStopRequested = false;
    m_bRequestsFinished = false;
    // the cache was looked through for the other world's files alone
    if (m_bRecordsComplete)
        RefreshCachedFiles();
}

void CCustomModels::RequestStop()
{
    // the world has changed since the server was told of it, it will be again
    if (!m_bRequestsFinished)
        return;
    m_bStopRequested = true;
    StopWorkers();
}

// the records

void CCustomModels::AddRecord(const SModelInfo& info)
{
    uint32 nIndex = info.nIndex;
    // open.mp sends one added while it runs under the last one's index, the very first under -1. sa-mp's server under the next
    if (nIndex >= info.nCount ||
        (m_bRecordsComplete && nIndex == info.nCount - 1 && nIndex < m_Records.size() && m_Records[nIndex] && m_Records[nIndex]->info.nModel != info.nModel))
        nIndex = (uint32)m_Records.size();
    if (nIndex >= CUSTOM_MODEL_MAX_RECORDS)
        return;
    if (nIndex >= m_Records.size())
        m_Records.resize(nIndex + 1);
    else if (m_Records[nIndex] && m_Records[nIndex]->bInGame)
        CCustomModelSlots::Remove(m_Records[nIndex]->info.nModel);
    m_Records[nIndex] = std::make_unique<SCustomModelRecord>();
    m_Records[nIndex]->info = info;
    if (info.nBaseModel < 0 || info.nBaseModel > 20000)
        m_Records[nIndex]->bFailed = true;
}

void CCustomModels::DeleteRecord(uint32 nIndex)
{
    if (nIndex >= m_Records.size())
        return;
    if (m_Records[nIndex] && m_Records[nIndex]->bInGame)
        CCustomModelSlots::Remove(m_Records[nIndex]->info.nModel);
    m_Records[nIndex].reset();
    while (!m_Records.empty() && !m_Records.back())
        m_Records.pop_back();
}

void CCustomModels::SetExpectedRecordCount(uint32 nCount)
{
    if (m_Records.size() < nCount)
        return;
    m_bRecordsComplete = true;
    // one added later is to be here as well
    m_nSilences = 0;
    m_nDeadDownloads = 0;
    m_bRequestsFinished = false;
    m_bStopRequested = false;
    RefreshCachedFiles();
}

bool CCustomModels::IsNeeded(const SCustomModelRecord* pRecord) const
{
    if (!pRecord || pRecord->bFailed)
        return false;
    const SModelInfo& info = pRecord->info;
    return info.nType == SModelInfo::MODEL_SKIN || (info.nType == SModelInfo::MODEL_OBJECT && (info.nWorld == m_nVirtualWorld || info.nWorld == -1));
}

int32 CCustomModels::CountMissingFiles() const
{
    if (!m_bRecordsComplete)
        return -1;
    std::unordered_set<uint32> hashes;
    for (const auto& pRecord : m_Records)
    {
        if (!IsNeeded(pRecord.get()))
            continue;
        if (!pRecord->bDffCached)
            hashes.insert(pRecord->info.nDffCrc);
        if (!pRecord->bTxdCached)
            hashes.insert(pRecord->info.nTxdCrc);
    }
    return (int32)hashes.size();
}

bool CCustomModels::IsFileRequested(uint8 nType, uint32 nHash) const
{
    for (const auto& pRecord : m_Records)
    {
        if (!pRecord)
            continue;
        if (nType == SModelFile::FILE_DFF ? (pRecord->bDffRequested && pRecord->info.nDffCrc == nHash) : (pRecord->bTxdRequested && pRecord->info.nTxdCrc == nHash))
            return true;
    }
    return false;
}

// every model with this file, sa-mp waits forever for the others'
void CCustomModels::MarkFailed(uint8 nType, uint32 nHash)
{
    for (const auto& pRecord : m_Records)
        if (pRecord && (nType == SModelFile::FILE_DFF ? pRecord->info.nDffCrc : pRecord->info.nTxdCrc) == nHash)
            pRecord->bFailed = true;
}

void CCustomModels::MarkNotRequested(uint8 nType, uint32 nHash)
{
    for (const auto& pRecord : m_Records)
    {
        if (!pRecord)
            continue;
        if (nType == SModelFile::FILE_DFF && pRecord->info.nDffCrc == nHash)
            pRecord->bDffRequested = false;
        else if (nType == SModelFile::FILE_TXD && pRecord->info.nTxdCrc == nHash)
            pRecord->bTxdRequested = false;
    }
}

// the cache

std::string CCustomModels::GetFilePath(const std::string& directory, uint8 nType, uint32 nHash) const
{
    char szName[32];
    snprintf(szName, sizeof(szName), "\\0x%X.%s", nHash, nType == SModelFile::FILE_DFF ? "dff" : "txd");
    return directory + szName;
}

// its checksum was right when it came, one cut short since is taken again
std::string CCustomModels::FindFile(uint8 nType, uint32 nHash, uint32 nSize) const
{
    uint64_t nFileSize, nWriteTime;
    for (const std::string* pDirectory : {&m_CacheDirectory, &m_LocalDirectory})
    {
        const std::string path = GetFilePath(*pDirectory, nType, nHash);
        if (GetFileInfo(path.c_str(), &nFileSize, &nWriteTime) && nFileSize == nSize)
            return path;
    }
    return "";
}

bool CCustomModels::IsFileCached(uint8 nType, uint32 nHash, uint32 nSize) const
{
    return !FindFile(nType, nHash, nSize).empty();
}

// the models whose files are both here
void CCustomModels::AddToGame()
{
    for (const auto& pRecord : m_Records)
    {
        if (!IsNeeded(pRecord.get()) || pRecord->bInGame || !pRecord->bDffCached || !pRecord->bTxdCached)
            continue;
        const SModelInfo& info = pRecord->info;
        const std::string dff = FindFile(SModelFile::FILE_DFF, info.nDffCrc, info.nDffSize), txd = FindFile(SModelFile::FILE_TXD, info.nTxdCrc, info.nTxdSize);
        pRecord->bInGame = true;
        m_bAddedToGame = true;
        if (dff.empty() || txd.empty() ||
            CCustomModelSlots::Add(info.nModel, info.nBaseModel, info.nType == SModelInfo::MODEL_SKIN, {dff.c_str(), info.nDffSize, info.nDffCrc},
                                   {txd.c_str(), info.nTxdSize, info.nTxdCrc}) < 0)
            CLog::Print("! custom model %d can't be used: base %d, 0x%X.dff, 0x%X.txd", info.nModel, info.nBaseModel, info.nDffCrc, info.nTxdCrc);
    }
}

void CCustomModels::GetObjectHours(int32 nModel, uint8& nHourOn, uint8& nHourOff) const
{
    for (const auto& pRecord : m_Records)
    {
        if (pRecord && pRecord->info.nType == SModelInfo::MODEL_OBJECT && pRecord->info.nModel == nModel)
        {
            nHourOn = pRecord->info.nHourOn;
            nHourOff = pRecord->info.nHourOff;
            return;
        }
    }
}

void CCustomModels::RefreshCachedFiles()
{
    ZoneScopedN("CCustomModels::RefreshCachedFiles");
    for (const auto& pRecord : m_Records)
    {
        if (!IsNeeded(pRecord.get()))
            continue;
        const SModelInfo& info = pRecord->info;
        if (!pRecord->bDffCached)
            pRecord->bDffCached = IsFileCached(SModelFile::FILE_DFF, info.nDffCrc, info.nDffSize);
        if (!pRecord->bTxdCached)
            pRecord->bTxdCached = IsFileCached(SModelFile::FILE_TXD, info.nTxdCrc, info.nTxdSize);
    }
    PurgeUnusedCache();
    AddToGame();
}

// what the server has no more, and what was left halfway
void CCustomModels::PurgeUnusedCache()
{
    std::unordered_set<uint32> dffs, txds;
    for (const auto& pRecord : m_Records)
    {
        if (!pRecord)
            continue;
        dffs.insert(pRecord->info.nDffCrc);
        txds.insert(pRecord->info.nTxdCrc);
    }
    auto IsActive = [this](const char* szName) {
        auto IsIts = [szName](const SCustomModelDownload& download) {
            const size_t nSeparator = download.temporaryPath.rfind('\\');
            return download.pFile && !StrICmp(download.temporaryPath.c_str() + nSeparator + 1, szName);
        };
        return IsIts(m_DirectDownload) || std::any_of(std::begin(m_aWorkers), std::end(m_aWorkers), [&](const SWorker& worker) { return IsIts(worker.download); });
    };

    std::vector<std::string> names;
    if (Directory* pDirectory = OpenDirectory(m_CacheDirectory.c_str()))
    {
        DirectoryEntry entry;
        while (ReadDirectory(pDirectory, &entry))
        {
            const char* szExtension = strrchr(entry.name, '.');
            if (entry.isDirectory || !szExtension)
                continue;
            const uint32 nHash = !strncmp(entry.name, "0x", 2) ? (uint32)strtoul(entry.name + 2, nullptr, 16) : 0;
            if (!StrICmp(szExtension, ".temp") ? !IsActive(entry.name)
                                               : nHash && ((!StrICmp(szExtension, ".dff") && !dffs.count(nHash)) || (!StrICmp(szExtension, ".txd") && !txds.count(nHash))))
                names.push_back(entry.name);
        }
        CloseDirectory(pDirectory);
    }
    for (const std::string& name : names)
        RemoveFile(m_CacheDirectory + "\\" + name);
}

// the requests

void CCustomModels::Process()
{
    ZoneScopedN("CCustomModels::Process");
    ProcessWorkers();
    CheckAnswer();
    if (m_bRequestsFinished || !m_bRecordsComplete)
        return;
    const bool bReady = !m_bWaitingForServer && HasReadyWorker();
    for (const auto& pRecord : m_Records)
    {
        if (!bReady)
            break;
        if (!IsNeeded(pRecord.get()))
            continue;
        const SModelInfo& info = pRecord->info;
        if (!pRecord->bDffCached && !IsFileRequested(SModelFile::FILE_DFF, info.nDffCrc))
        {
            pRecord->bDffRequested = RequestFile(SModelFile::FILE_DFF, info.nDffCrc);
            return;
        }
        if (!pRecord->bTxdCached && !IsFileRequested(SModelFile::FILE_TXD, info.nTxdCrc))
        {
            pRecord->bTxdRequested = RequestFile(SModelFile::FILE_TXD, info.nTxdCrc);
            return;
        }
    }
    if (CountMissingFiles() <= 0)
        m_bRequestsFinished = CNetSend::ModelsFinished();
    if (m_bRequestsFinished && m_bAddedToGame)
    {
        m_bAddedToGame = false;
        pNetGame->RefreshCustomModels();
    }
}

bool CCustomModels::RequestFile(uint8 nType, uint32 nHash)
{
    if (pDownloadWindow && !pDownloadWindow->IsShown())
        pDownloadWindow->Show(CountMissingFiles());
    if (!FillDownloadInfo(nType, nHash, m_DirectDownload) || !CNetSend::RequestModelFile(nType == SModelFile::FILE_TXD, nHash))
        return false;
    m_bWaitingForServer = true;
    m_bTransferring = false;
    m_nAnswerTick = TickCount();
    return true;
}

void CCustomModels::OnAnswer()
{
    m_nSilences = 0;
    m_nAnswerTick = TickCount();
}

void CCustomModels::CheckAnswer()
{
    if (!m_bWaitingForServer || TickCount() - m_nAnswerTick <= (uint32)(m_nSilences ? CUSTOM_MODEL_SILENT_TIMEOUT : CUSTOM_MODEL_ANSWER_TIMEOUT))
        return;
    m_bWaitingForServer = false;
    m_bTransferring = false;
    AbortDownload(m_DirectDownload, ERROR_SILENT, nullptr);
    if (++m_nSilences >= CUSTOM_MODEL_MAX_SILENCES)
        GiveUp("The server doesn't send its models.");
}

// what isn't here yet won't be, each file would only take as long to fail
void CCustomModels::GiveUp(const char* szReason)
{
    if (CountMissingFiles() <= 0)
        return;
    StopWorkers();
    for (const auto& pRecord : m_Records)
        if (IsNeeded(pRecord.get()) && (!pRecord->bDffCached || !pRecord->bTxdCached))
            pRecord->bFailed = true;
    if (pChatWindow)
        pChatWindow->AddInfoMessage("[warning] %s Some of them won't be seen.", szReason);
}

// nothing's taken that wasn't asked for
bool CCustomModels::IsAwaited(uint8 nType, uint32 nHash) const
{
    return m_bWaitingForServer && !m_DirectDownload.pFile && m_DirectDownload.nType == nType && m_DirectDownload.nHash == nHash;
}

void CCustomModels::OnRequestRefused()
{
    if (!m_bWaitingForServer)
        return;
    OnAnswer();
    m_bWaitingForServer = false;
    m_bTransferring = false;
    AbortDownload(m_DirectDownload, ERROR_REFUSED, nullptr);
}

// a file

bool CCustomModels::FillDownloadInfo(uint8 nType, uint32 nHash, SCustomModelDownload& download) const
{
    for (uint32 i = 0; i < m_Records.size(); i++)
    {
        if (!m_Records[i])
            continue;
        const SModelInfo& info = m_Records[i]->info;
        if ((nType == SModelFile::FILE_DFF ? info.nDffCrc : info.nTxdCrc) != nHash)
            continue;
        download = SCustomModelDownload();
        download.nType = nType;
        download.nHash = nHash;
        download.nTotal = nType == SModelFile::FILE_DFF ? info.nDffSize : info.nTxdSize;
        download.nIndex = i;
        char szName[32];
        snprintf(szName, sizeof(szName), "\\%05u_%X.temp", i, nHash);
        download.temporaryPath = m_CacheDirectory + szName;
        return true;
    }
    return false;
}

bool CCustomModels::OpenDownload(SCustomModelDownload& download)
{
    download.pFile = GameFOpen(download.temporaryPath.c_str(), "wb");
    if (!download.pFile)
    {
        AbortDownload(download, ERROR_FILE, nullptr);
        return false;
    }
    if (pDownloadWindow)
        pDownloadWindow->UpdateRecord(download.nType, download.nHash, CDownloadWindow::STATUS_BEGIN, 0, download.nTotal, 0, nullptr);
    return true;
}

bool CCustomModels::WriteDownload(SCustomModelDownload& download, const void* pData, uint32 nLength)
{
    if (!download.pFile || download.nError)
        return false;
    if (nLength > download.nTotal - download.nDownloaded)
        download.nError = ERROR_LENGTH;
    else if (fwrite(pData, 1, nLength, download.pFile) != nLength)
        download.nError = ERROR_FILE;
    if (download.nError)
        return false;
    download.nCrc = CRC32::Get(pData, nLength, download.nCrc);
    download.nDownloaded += nLength;
    if (pDownloadWindow)
        pDownloadWindow->UpdateRecord(download.nType, download.nHash, CDownloadWindow::STATUS_PROGRESS, download.nDownloaded, download.nTotal, 0, nullptr);
    return true;
}

void CCustomModels::AbortDownload(SCustomModelDownload& download, int32 nError, const char* szDetail)
{
    if (download.pFile)
    {
        fclose(download.pFile);
        download.pFile = nullptr;
        RemoveFile(download.temporaryPath);
    }
    MarkFailed(download.nType, download.nHash);
    if (pDownloadWindow)
        pDownloadWindow->UpdateRecord(download.nType, download.nHash, CDownloadWindow::STATUS_ERROR, download.nDownloaded, download.nTotal, nError, szDetail);
}

bool CCustomModels::VerifyDff(const char* szFile, uint32 nHash)
{
    CDffFile file;
    if (file.LoadFile(szFile) && file.ReadFrames() && file.ReadGeometries())
        return true;
    if (pChatWindow)
        pChatWindow->AddInfoMessage("[warning] Could not validate 0x%X.dff. Error(%u:0x%X) Deleting..", nHash, file.GetError(), file.GetDetail());
    return false;
}

bool CCustomModels::VerifyTxd(const char* szFile, uint32 nHash)
{
    CTxdFile file;
    if (!file.LoadFile(szFile))
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("[warning] Could not verify 0x%X.txd. Error(%u) Deleting..", nHash, file.GetError());
        return false;
    }
    if (file.GetTextureCount() > CUSTOM_MODEL_MAX_TEXTURES)
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("[warning] Too many textures in 0x%X.txd. (%u) Deleting..", nHash, file.GetTextureCount());
        return false;
    }
    return true;
}

void CCustomModels::FinishDownload(SCustomModelDownload& download)
{
    ZoneScopedN("CCustomModels::FinishDownload");
    if (download.pFile)
    {
        if (fclose(download.pFile) != 0 && !download.nError)
            download.nError = ERROR_FILE;
        download.pFile = nullptr;
    }
    int32 nError = download.nError;
    if (!nError && download.nDownloaded != download.nTotal)
    {
        nError = ERROR_LENGTH;
        if (pChatWindow)
            pChatWindow->AddDebugMessage("[error] file 0x%X bad length got:%u expected:%u. Deleting..", download.nHash, download.nDownloaded, download.nTotal);
    }
    if (!nError && download.nCrc != download.nHash)
    {
        nError = ERROR_CHECKSUM;
        if (pChatWindow)
            pChatWindow->AddDebugMessage("[error] file 0x%X bad checksum (0x%X). Deleting..", download.nHash, download.nCrc);
    }
    const bool bDff = download.nType == SModelFile::FILE_DFF;
    if (!nError && !(bDff ? VerifyDff(download.temporaryPath.c_str(), download.nHash) : VerifyTxd(download.temporaryPath.c_str(), download.nHash)))
        nError = bDff ? ERROR_DFF : ERROR_TXD;
    if (!nError)
    {
        const std::string path = GetFilePath(m_CacheDirectory, download.nType, download.nHash);
        RemoveFile(path);
        if (!RenameFile(download.temporaryPath, path))
            nError = ERROR_FILE;
    }
    if (nError)
    {
        RemoveFile(download.temporaryPath);
        AbortDownload(download, nError, nullptr);
        return;
    }
    for (const auto& pRecord : m_Records)
    {
        if (pRecord && bDff && pRecord->info.nDffCrc == download.nHash)
            pRecord->bDffCached = true;
        else if (pRecord && !bDff && pRecord->info.nTxdCrc == download.nHash)
            pRecord->bTxdCached = true;
    }
    AddToGame();
    if (pDownloadWindow)
        pDownloadWindow->UpdateRecord(download.nType, download.nHash, CDownloadWindow::STATUS_DONE, download.nDownloaded, download.nTotal, 0, nullptr);
}

// from the server, through raknet

void CCustomModels::BeginDirectDownload(uint8 nType, uint32 nHash)
{
    if (!IsAwaited(nType, nHash))
        return;
    OnAnswer();
    m_bTransferring = true;
    m_Compressed.clear();
    // the chunks come even if there's nowhere to put them, it waits for the last one
    OpenDownload(m_DirectDownload);
}

void CCustomModels::ProcessCompressedChunk(const SModelFile& chunk)
{
    static const uint8 aProperties[LZMA_PROPS_SIZE] = {0x5D, 0, 0, 1, 0};
    static const ISzAlloc allocator = {[](ISzAllocPtr, size_t size) { return malloc(size); }, [](ISzAllocPtr, void* pMemory) { free(pMemory); }};

    if (!m_bTransferring)
        return;
    OnAnswer();
    if (!m_DirectDownload.pFile || m_DirectDownload.nError)
        return;
    if (m_Compressed.size() + chunk.aChunk.size() > SModelFile::MAX_CHUNK)
    {
        m_DirectDownload.nError = ERROR_LZMA;
        return;
    }
    m_Compressed.insert(m_Compressed.end(), chunk.aChunk.begin(), chunk.aChunk.end());
    if (!chunk.bLastPiece)
        return;
    // the last block of a file whose size is a multiple of theirs is empty
    if (chunk.nUnpackedSize)
    {
        uint8 aOutput[SModelFile::MAX_CHUNK];
        SizeT nOutput = chunk.nUnpackedSize, nInput = m_Compressed.size();
        ELzmaStatus status;
        const SRes result = LzmaDecode(aOutput, &nOutput, m_Compressed.data(), &nInput, aProperties, LZMA_PROPS_SIZE, LZMA_FINISH_ANY, &status, &allocator);
        if (result != SZ_OK || nOutput != chunk.nUnpackedSize)
            m_DirectDownload.nError = ERROR_LZMA;
        else
            WriteDownload(m_DirectDownload, aOutput, chunk.nUnpackedSize);
    }
    m_Compressed.clear();
}

void CCustomModels::FinishDirectDownload()
{
    // not the end of one that was given up
    if (!m_bTransferring)
        return;
    m_bTransferring = false;
    m_bWaitingForServer = false;
    // it couldn't be opened, that's told already
    if (m_DirectDownload.pFile)
        FinishDownload(m_DirectDownload);
}

// from an url

void CCustomModels::BeginUrlDownload(uint8 nType, uint32 nHash, const char* szUrl)
{
    if (!IsAwaited(nType, nHash))
        return;
    OnAnswer();
    m_bWaitingForServer = false;
    if (g_pConfig && g_pConfig->GetIntValue("logurls") && pChatWindow)
        pChatWindow->AddInfoMessage("[url 0x%X]: %s", nHash, szUrl);
    SCustomModelDownload download = m_DirectDownload;
    if (OpenDownload(download) && !QueueUrl(download, szUrl))
        AbortDownload(download, CURLE_FAILED_INIT, curl_easy_strerror(CURLE_FAILED_INIT));
}

size_t CCustomModels::OnDownloadWrite(void* pData, size_t size, size_t count, void* pWorker)
{
    SWorker* pThis = (SWorker*)pWorker;
    return pThis->pManager->WriteDownload(pThis->download, pData, (uint32)(size * count)) ? size * count : 0;
}

bool CCustomModels::HasReadyWorker() const
{
    return std::any_of(std::begin(m_aWorkers), std::end(m_aWorkers), [](const SWorker& worker) { return !worker.pEasy; });
}

// sa-mp has a thread for each, here curl does them all from the frame and nothing's shared
bool CCustomModels::QueueUrl(SCustomModelDownload& download, const char* szUrl)
{
    if (!m_pMulti)
        m_pMulti = curl_multi_init();
    SWorker* pWorker = std::find_if(std::begin(m_aWorkers), std::end(m_aWorkers), [](const SWorker& worker) { return !worker.pEasy; });
    if (!m_pMulti || pWorker == std::end(m_aWorkers))
        return false;
    CURL* pEasy = curl_easy_init();
    if (!pEasy)
        return false;
    curl_easy_setopt(pEasy, CURLOPT_URL, szUrl);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(pEasy, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(pEasy, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(pEasy, CURLOPT_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
    curl_easy_setopt(pEasy, CURLOPT_REDIR_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(pEasy, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(pEasy, CURLOPT_MAXREDIRS, (long)CUSTOM_MODEL_MAX_REDIRECTS);
    curl_easy_setopt(pEasy, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(pEasy, CURLOPT_USERAGENT, CUSTOM_MODEL_USER_AGENT);
    curl_easy_setopt(pEasy, CURLOPT_CONNECTTIMEOUT, (long)CUSTOM_MODEL_CONNECT_TIMEOUT);
    curl_easy_setopt(pEasy, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(pEasy, CURLOPT_LOW_SPEED_TIME, (long)CUSTOM_MODEL_IDLE_TIMEOUT);
    curl_easy_setopt(pEasy, CURLOPT_BUFFERSIZE, 256L * 1024);
    curl_easy_setopt(pEasy, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(pEasy, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(pEasy, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_REVOKE_BEST_EFFORT);
    curl_easy_setopt(pEasy, CURLOPT_WRITEFUNCTION, OnDownloadWrite);
    curl_easy_setopt(pEasy, CURLOPT_WRITEDATA, pWorker);
    const std::string proxy = GetProxy();
    if (!proxy.empty())
        curl_easy_setopt(pEasy, CURLOPT_PROXY, proxy.c_str());
#if LIBCURL_VERSION_NUM >= 0x081400
    // the cleanup doesn't wait for a resolver thread stuck in getaddrinfo
    curl_multi_setopt(m_pMulti, CURLMOPT_QUICK_EXIT, 1L);
#endif
    if (curl_multi_add_handle(m_pMulti, pEasy) != CURLM_OK)
    {
        curl_easy_cleanup(pEasy);
        return false;
    }
    pWorker->pEasy = pEasy;
    pWorker->download = download;
    return true;
}

void CCustomModels::CloseWorker(SWorker& worker)
{
    curl_multi_remove_handle(m_pMulti, worker.pEasy);
    curl_easy_cleanup(worker.pEasy);
    worker.pEasy = nullptr;
}

void CCustomModels::ProcessWorkers()
{
    if (!m_pMulti)
        return;
    int nRunning, nLeft;
    curl_multi_perform(m_pMulti, &nRunning);
    while (CURLMsg* pMessage = curl_multi_info_read(m_pMulti, &nLeft))
    {
        if (pMessage->msg != CURLMSG_DONE)
            continue;
        for (SWorker& worker : m_aWorkers)
        {
            if (worker.pEasy != pMessage->easy_handle)
                continue;
            const CURLcode result = pMessage->data.result;
            CloseWorker(worker);
            // one that answers, whatever it says, works
            const bool bDead = result != CURLE_OK && result != CURLE_HTTP_RETURNED_ERROR && result != CURLE_WRITE_ERROR;
            m_nDeadDownloads = bDead ? m_nDeadDownloads + 1 : 0;
            if (result == CURLE_OK || worker.download.nError)
                FinishDownload(worker.download);
            else
                AbortDownload(worker.download, result, curl_easy_strerror(result));
            break;
        }
    }
    // as many as there are at once
    if (m_nDeadDownloads >= CUSTOM_MODEL_WORKERS)
    {
        m_nDeadDownloads = 0;
        GiveUp("The place with the server's models doesn't answer.");
    }
}

// what's left are other worlds' files, they're taken when they're needed again
void CCustomModels::StopWorkers()
{
    for (SWorker& worker : m_aWorkers)
    {
        if (!worker.pEasy)
            continue;
        CloseWorker(worker);
        if (worker.download.pFile)
            fclose(worker.download.pFile);
        RemoveFile(worker.download.temporaryPath);
        MarkNotRequested(worker.download.nType, worker.download.nHash);
        worker.download = SCustomModelDownload();
    }
}
