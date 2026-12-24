// downloads, on threads of their own
#include "SampFuncs.h"

#ifdef PLATFORM_WINDOWS
// curl.h skips winsock2 under the project's _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <atomic>
#include <curl/curl.h>
#include <thread>

#include <map>
#include <memory>

#define DOWNLOAD_ACTIVE -1

struct tDownload
{
    std::atomic<int32> state;
    std::atomic<bool> bAbort;
};

static std::map<int32, std::shared_ptr<tDownload>> s_Downloads;
static int32 s_nLastDownload;

static size_t WriteDownload(char* pData, size_t size, size_t count, void* pFile)
{
    return fwrite(pData, size, count, (FILE*)pFile);
}

static int DownloadProgress(void* pDownload, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return ((tDownload*)pDownload)->bAbort ? 1 : 0;
}

static void Download(std::shared_ptr<tDownload> pDownload, std::string url, std::string path)
{
    FILE* fp = fopen(path.c_str(), "wb");
    if (!fp)
    {
        pDownload->state = CURLE_WRITE_ERROR;
        return;
    }
    CURL* pCurl = curl_easy_init();
    int32 state = CURLE_FAILED_INIT;
    if (pCurl)
    {
        curl_easy_setopt(pCurl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(pCurl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(pCurl, CURLOPT_WRITEFUNCTION, WriteDownload);
        curl_easy_setopt(pCurl, CURLOPT_WRITEDATA, fp);
        curl_easy_setopt(pCurl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(pCurl, CURLOPT_XFERINFOFUNCTION, DownloadProgress);
        curl_easy_setopt(pCurl, CURLOPT_XFERINFODATA, pDownload.get());
        curl_easy_setopt(pCurl, CURLOPT_FAILONERROR, 1L);
        state = curl_easy_perform(pCurl);
        curl_easy_cleanup(pCurl);
    }
    fclose(fp);
    pDownload->state = state;
}

// 0C65=3,%3d% = download_url %1d% to_file %2d%
static int8 CmdDownloadFile(CScript* pScript)
{
    std::string url = ReadString(pScript);
    std::string path = ReadString(pScript);
    // the file's folder made first, as sampfuncs did
    for (size_t i = path.find_first_of("/\\"); i != std::string::npos; i = path.find_first_of("/\\", i + 1))
    {
        std::string folder = path.substr(0, i);
        if (!folder.empty() && folder.back() != ':')
            g_resamp->GetFiles()->MakeDirectory(folder.c_str());
    }
    char resolved[MAX_RESOLVED_PATH];
    if (!g_resamp->GetFiles()->ResolvePath(path.c_str(), resolved, sizeof(resolved)))
        resolved[0] = '\0';
    std::shared_ptr<tDownload> pDownload = std::make_shared<tDownload>();
    pDownload->state = DOWNLOAD_ACTIVE;
    pDownload->bAbort = false;
    int32 id = ++s_nLastDownload;
    s_Downloads[id] = pDownload;
    std::thread(Download, pDownload, url, std::string(resolved)).detach();
    WriteInt(pScript, id);
    return 0;
}

// 0C66=2,%2d% = get_download %1d% state
static int8 CmdGetDownloadState(CScript* pScript)
{
    auto it = s_Downloads.find(ReadInt(pScript));
    bool bResult = it != s_Downloads.end();
    WriteInt(pScript, bResult ? it->second->state.load() : 0);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C7D=1,release_download %1d%
static int8 CmdReleaseDownload(CScript* pScript)
{
    auto it = s_Downloads.find(ReadInt(pScript));
    bool bResult = it != s_Downloads.end();
    if (bResult)
    {
        it->second->bAbort = true;
        s_Downloads.erase(it);
    }
    SetCondition(pScript, bResult);
    return 0;
}

void RegisterDownloadCommands()
{
    // not safe once there are threads
    curl_global_init(CURL_GLOBAL_DEFAULT);
    static const tCommand s_aCommands[] = {
        {0x0C65, CmdDownloadFile},
        {0x0C66, CmdGetDownloadState},
        {0x0C7D, CmdReleaseDownload},
    };
    RegisterCommands(s_aCommands);
}

void DownloadStop()
{
    for (auto& it : s_Downloads)
        it.second->bAbort = true;
    s_Downloads.clear();
}
