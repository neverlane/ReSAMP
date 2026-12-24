// downloadUrlToFile: urlmon's URLDownloadToFile on a worker in the original, curl on one here. The callback gets
// urlmon's BINDSTATUS codes (moonloader.lua's download_status) on the main thread, the file's written once it's all
// there and ENDDOWNLOADDATA comes only then
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#ifdef PLATFORM_WINDOWS
// curl.h skips winsock2 under the project's _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <condition_variable>
#include <curl/curl.h>
#include <deque>
#include <mutex>
#include <thread>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

enum eDownloadStatus
{
    DOWNLOAD_STATUS_FINDINGRESOURCE = 1,
    DOWNLOAD_STATUS_CONNECTING = 2,
    DOWNLOAD_STATUS_REDIRECTING = 3,
    DOWNLOAD_STATUS_BEGINDOWNLOADDATA = 4,
    DOWNLOAD_STATUS_DOWNLOADINGDATA = 5,
    DOWNLOAD_STATUS_ENDDOWNLOADDATA = 6,
    DOWNLOAD_STATUS_SENDINGREQUEST = 11,
};

struct SDownloadJob
{
    int32_t id;
    std::string url;
    std::string path;
};

struct SDownloadStatus
{
    int32_t id;
    int32_t status;
    double progress;
    double total;
    bool bLast;
};

// a download's script and callback, main thread only
struct SDownloadOwner
{
    int32_t id;
    CLuaScript* pScript;
    int callbackRef;
};

static std::mutex ms_mutex;
static std::condition_variable ms_wake;
static std::deque<SDownloadJob> ms_jobs;
static std::vector<SDownloadStatus> ms_statuses;
static bool ms_bQuit = false;
static std::thread ms_worker;
static std::vector<SDownloadOwner> ms_owners;
static int32_t ms_lastId = 0;

static void PostStatus(int32_t id, int32_t status, double progress, double total, bool bLast = false)
{
    std::lock_guard<std::mutex> lock(ms_mutex);
    ms_statuses.push_back({id, status, progress, total, bLast});
}

struct STransfer
{
    int32_t id;
    std::string data;
    bool bBegun = false;
    curl_off_t lastNow = -1;
};

static size_t OnData(char* p, size_t size, size_t count, void* user)
{
    STransfer* pTransfer = (STransfer*)user;
    pTransfer->data.append(p, size * count);
    return size * count;
}

static int OnProgress(void* user, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t)
{
    STransfer* pTransfer = (STransfer*)user;
    if (now > 0 && !pTransfer->bBegun)
    {
        pTransfer->bBegun = true;
        PostStatus(pTransfer->id, DOWNLOAD_STATUS_BEGINDOWNLOADDATA, (double)now, (double)total);
    }
    if (pTransfer->bBegun && now != pTransfer->lastNow)
    {
        pTransfer->lastNow = now;
        PostStatus(pTransfer->id, DOWNLOAD_STATUS_DOWNLOADINGDATA, (double)now, (double)total);
    }
    std::lock_guard<std::mutex> lock(ms_mutex);
    return ms_bQuit ? 1 : 0;
}

static void Download(const SDownloadJob& job)
{
    PostStatus(job.id, DOWNLOAD_STATUS_FINDINGRESOURCE, 0, 0);
    PostStatus(job.id, DOWNLOAD_STATUS_CONNECTING, 0, 0);
    PostStatus(job.id, DOWNLOAD_STATUS_SENDINGREQUEST, 0, 0);
    STransfer transfer;
    transfer.id = job.id;
    CURL* pCurl = curl_easy_init();
    curl_easy_setopt(pCurl, CURLOPT_URL, job.url.c_str());
    curl_easy_setopt(pCurl, CURLOPT_USERAGENT, "Mozilla/4.0 (compatible; MSIE 7.0; Windows NT 10.0)");
    curl_easy_setopt(pCurl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(pCurl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(pCurl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(pCurl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(pCurl, CURLOPT_MAXREDIRS, 20L);
    curl_easy_setopt(pCurl, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(pCurl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(pCurl, CURLOPT_LOW_SPEED_TIME, 60L);
    curl_easy_setopt(pCurl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(pCurl, CURLOPT_WRITEFUNCTION, OnData);
    curl_easy_setopt(pCurl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(pCurl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(pCurl, CURLOPT_XFERINFOFUNCTION, OnProgress);
    curl_easy_setopt(pCurl, CURLOPT_XFERINFODATA, &transfer);
    CURLcode result = curl_easy_perform(pCurl);
    long code = 0;
    curl_easy_getinfo(pCurl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(pCurl);

    bool bDone = result == CURLE_OK && (code == 0 || (code >= 200 && code < 300));
    if (bDone)
    {
        FILE* file = GameFOpen(job.path.c_str(), "wb");
        bDone = file && fwrite(transfer.data.data(), 1, transfer.data.size(), file) == transfer.data.size();
        if (file && fclose(file) != 0)
            bDone = false;
    }
    if (!bDone)
    {
        CMoonLoader::Log(MOON_LOG_DEBUG, nullptr, "download %d of %s failed: %s (%ld)", job.id, job.url.c_str(), curl_easy_strerror(result), code);
        PostStatus(job.id, 0, 0, 0, true);
        return;
    }
    double size = (double)transfer.data.size();
    if (!transfer.bBegun)
        PostStatus(job.id, DOWNLOAD_STATUS_BEGINDOWNLOADDATA, size, size);
    PostStatus(job.id, DOWNLOAD_STATUS_ENDDOWNLOADDATA, size, size, true);
}

static void Worker()
{
    for (;;)
    {
        SDownloadJob job;
        {
            std::unique_lock<std::mutex> lock(ms_mutex);
            ms_wake.wait(lock, [] { return ms_bQuit || !ms_jobs.empty(); });
            if (ms_bQuit)
                return;
            job = std::move(ms_jobs.front());
            ms_jobs.pop_front();
        }
        Download(job);
    }
}

// downloadUrlToFile(url, path, callback): the download's id, callback(id, status, progress, total) as it goes
static int downloadUrlToFile(lua_State* L)
{
    SDownloadJob job;
    job.url = luaL_checkstring(L, 1);
    job.path = luaL_checkstring(L, 2);
    int callbackRef = LUA_NOREF;
    if (!lua_isnoneornil(L, 3))
    {
        luaL_checktype(L, 3, LUA_TFUNCTION);
        lua_pushvalue(L, 3);
        callbackRef = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    job.id = ++ms_lastId;
    ms_owners.push_back({job.id, CLuaScript::FromState(L), callbackRef});
    {
        std::lock_guard<std::mutex> lock(ms_mutex);
        ms_bQuit = false;
        ms_jobs.push_back(std::move(job));
    }
    if (!ms_worker.joinable())
        ms_worker = std::thread(Worker);
    ms_wake.notify_one();
    lua_pushinteger(L, ms_lastId);
    return 1;
}

struct SStatusArgs
{
    const SDownloadStatus* pStatus;
};

static int PushStatusArgs(lua_State* L, void* user)
{
    const SDownloadStatus* pStatus = ((SStatusArgs*)user)->pStatus;
    lua_pushinteger(L, pStatus->id);
    lua_pushinteger(L, pStatus->status);
    lua_pushnumber(L, pStatus->progress);
    lua_pushnumber(L, pStatus->total);
    return 4;
}

void ProcessDownloads()
{
    std::vector<SDownloadStatus> statuses;
    {
        std::lock_guard<std::mutex> lock(ms_mutex);
        statuses.swap(ms_statuses);
    }
    for (const SDownloadStatus& status : statuses)
    {
        auto it = std::find_if(ms_owners.begin(), ms_owners.end(), [&](const SDownloadOwner& owner) { return owner.id == status.id; });
        if (it == ms_owners.end())
            continue;
        SDownloadOwner owner = *it;
        if (status.bLast)
            ms_owners.erase(it);
        // a failure only ends it, urlmon tells nothing more either
        if (owner.callbackRef != LUA_NOREF && status.status != 0 && owner.pScript->IsAlive())
        {
            lua_State* L = owner.pScript->GetCallState();
            lua_rawgeti(L, LUA_REGISTRYINDEX, owner.callbackRef);
            SStatusArgs args = {&status};
            owner.pScript->CallHandler(L, PushStatusArgs, &args, nullptr, nullptr);
        }
        if (status.bLast && owner.callbackRef != LUA_NOREF && owner.pScript->GetState())
            luaL_unref(owner.pScript->GetState(), LUA_REGISTRYINDEX, owner.callbackRef);
    }
}

void ReleaseDownloads(CLuaScript* pScript)
{
    ms_owners.erase(std::remove_if(ms_owners.begin(), ms_owners.end(), [&](const SDownloadOwner& owner) { return owner.pScript == pScript; }), ms_owners.end());
}

void ShutdownDownloads()
{
    {
        std::lock_guard<std::mutex> lock(ms_mutex);
        ms_bQuit = true;
        ms_jobs.clear();
    }
    ms_wake.notify_all();
    if (ms_worker.joinable())
        ms_worker.join();
    ms_statuses.clear();
    ms_owners.clear();
}

void RegisterDownloadNatives(lua_State* L)
{
    lua_register(L, "downloadUrlToFile", downloadUrlToFile);
}
