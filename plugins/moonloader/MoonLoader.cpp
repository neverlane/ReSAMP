#include "MoonLoader.h"

#include "LuaNatives.h"
#include "LuaScript.h"

#include <Core/_crt_extensions.h>

#ifdef PLATFORM_WINDOWS
// curl.h skips winsock2 under the project's _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <chrono>
#include <curl/curl.h>

#include <algorithm>
#include <memory>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <time.h>
#include <vector>

#define MAX_RESOLVED_PATH 1024

IReSAMP* g_resamp;

uint64_t ClockNanoseconds()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

uint32_t TickCount()
{
    return (uint32_t)(ClockNanoseconds() / 1000000);
}

FILE* GameFOpen(const char* path, const char* mode)
{
    char resolved[MAX_RESOLVED_PATH];
    return fopen(g_resamp->GetFiles()->ResolvePath(path, resolved, sizeof(resolved)) ? resolved : path, mode);
}

static const char* const EVENT_NAMES[] = {
    "main",
    "onExitScript",
    "onQuitGame",
    "onScriptLoad",
    "onScriptTerminate",
    "onSystemInitialized",
    "onScriptMessage",
    "onSystemMessage",
    "onReceiveRpc",
    "onReceivePacket",
    "onSendRpc",
    "onSendPacket",
    "onWindowMessage",
    "onStartNewGame",
    "onLoadGame",
    "onSaveGame",
    "onD3DDeviceLost",
    "onD3DDeviceReset",
    "onD3DPresent",
};

static std::vector<std::unique_ptr<CLuaScript>> ms_scripts;
static int32_t ms_nextScriptId = 1;
static bool ms_bInitialised;
static bool ms_bReloadRequested;
static bool ms_bGameStarted;
// the scripts load on the first frame: CTheScripts::Init resets cleo's and sampfuncs' things and the script memory
static bool ms_bScriptsLoaded;
static FILE* ms_logFile;
static std::string ms_directory;
static std::string ms_gameDirectory;
static uint32_t ms_lastTick;
static uint32_t ms_realClock;
static uint32_t ms_gameClock;

static const char* GetLogTag(eMoonLogType type)
{
    switch (type)
    {
        case MOON_LOG_INFO:
            return "info";
        case MOON_LOG_DEBUG:
            return "debug";
        case MOON_LOG_ERROR:
            return "error";
        case MOON_LOG_WARN:
            return "warn";
        case MOON_LOG_SYSTEM:
            return "system";
        case MOON_LOG_FATAL:
            return "fatal error";
        case MOON_LOG_EXCEPTION:
            return "exception";
        default:
            return "script";
    }
}

static void InitDirectories()
{
    if (!ms_gameDirectory.empty())
        return;
    ms_gameDirectory = g_resamp->GetGameDirectory();
    while (ms_gameDirectory.size() > 1 && (ms_gameDirectory.back() == '\\' || ms_gameDirectory.back() == '/'))
        ms_gameDirectory.pop_back();
    ms_directory = ms_gameDirectory + PATH_SEPARATOR_STRING "moonloader";
}

void CMoonLoader::Log(eMoonLogType type, CLuaScript* pScript, const char* format, ...)
{
    char message[4096];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    const char* tag = GetLogTag(type);
    const char* name = pScript ? pScript->m_name.c_str() : nullptr;

    // the debug lines are the log's only
    if (type != MOON_LOG_DEBUG)
    {
        std::string line = std::string("[ml] (") + tag + ") ";
        if (name)
            line += std::string(name) + ": ";
        g_resamp->GetConsole()->Print((line + message).c_str());
    }

    if (!ms_logFile)
        return;
    auto now = std::chrono::system_clock::now();
    time_t seconds = std::chrono::system_clock::to_time_t(now);
    int32_t micro = (int32_t)(std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count() % 1000000);
    struct tm local;
    LocalTime(seconds, &local);
    fprintf(ms_logFile, "[%02d:%02d:%02d.%06d] (%s)\t", local.tm_hour, local.tm_min, local.tm_sec, micro, tag);
    if (name)
        fprintf(ms_logFile, "%s: ", name);
    fprintf(ms_logFile, "%s\n", message);
    fflush(ms_logFile);
}

const char* CMoonLoader::GetDirectory()
{
    InitDirectories();
    return ms_directory.c_str();
}

const char* CMoonLoader::GetGameDirectory()
{
    InitDirectories();
    return ms_gameDirectory.c_str();
}

bool CMoonLoader::IsGamePaused()
{
    return g_resamp->IsPaused();
}

uint32_t CMoonLoader::GetClock(bool bRealTime)
{
    return bRealTime ? ms_realClock : ms_gameClock;
}

static void UpdateClocks()
{
    uint32_t tick = TickCount();
    uint32_t delta = tick - ms_lastTick;
    ms_lastTick = tick;
    ms_realClock += delta;
    if (!CMoonLoader::IsGamePaused())
        ms_gameClock += delta;
}

bool CMoonLoader::IsEventName(const char* name)
{
    for (const char* eventName : EVENT_NAMES)
        if (strcmp(eventName, name) == 0)
            return true;
    return false;
}

bool CMoonLoader::DispatchEvent(const char* name, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results, void* resultsUser)
{
    // the scripts loaded meanwhile don't get it
    size_t numScripts = ms_scripts.size();
    for (size_t i = 0; i < numScripts; i++)
        if (!ms_scripts[i]->CallEvent(name, args, argsUser, results, resultsUser))
            return false;
    return true;
}

CLuaScript* CMoonLoader::FindScript(const char* name)
{
    for (auto& script : ms_scripts)
        if (script->IsAlive() && script->m_name == name)
            return script.get();
    for (auto& script : ms_scripts)
        if (script->IsAlive() && script->m_filename == name)
            return script.get();
    return nullptr;
}

CLuaScript* CMoonLoader::GetScriptById(int32_t id)
{
    for (auto& script : ms_scripts)
        if (script->m_id == id)
            return script.get();
    return nullptr;
}

int32_t CMoonLoader::GetNumScripts()
{
    return (int32_t)ms_scripts.size();
}

CLuaScript* CMoonLoader::GetScript(int32_t index)
{
    return index >= 0 && index < (int32_t)ms_scripts.size() ? ms_scripts[index].get() : nullptr;
}

void CMoonLoader::RequestReload()
{
    ms_bReloadRequested = true;
}

static int PushScriptArg(lua_State* L, void* user)
{
    PushLuaScript(L, (CLuaScript*)user);
    return 1;
}

static CLuaScript* LoadScriptFile(const std::string& path)
{
    for (auto& script : ms_scripts)
        if (script->m_path == path)
            return script->IsAlive() ? script.get() : nullptr;

    ms_scripts.push_back(std::make_unique<CLuaScript>(ms_nextScriptId++, path));
    CLuaScript* pScript = ms_scripts.back().get();
    CMoonLoader::Log(MOON_LOG_SYSTEM, nullptr, "Loading script '%s'...", path.c_str());
    CMoonLoader::Log(MOON_LOG_DEBUG, nullptr, "New script: %p", (void*)pScript);
    if (!pScript->Load())
    {
        // nothing knew of it yet
        if (!pScript->m_bLoaded)
        {
            auto it = std::find_if(ms_scripts.begin(), ms_scripts.end(), [&](auto& script) { return script.get() == pScript; });
            ms_scripts.erase(it);
        }
        return nullptr;
    }
    CMoonLoader::DispatchEvent("onScriptLoad", PushScriptArg, pScript);
    return pScript->IsAlive() ? pScript : nullptr;
}

bool CMoonLoader::FindScriptFile(const char* name, std::string& path)
{
    std::string ml = GetDirectory();
    for (const std::string& base : {ml + PATH_SEPARATOR_STRING + name, std::string(name)})
    {
        for (const char* ext : {"", ".lua", ".luac"})
        {
            path = base + ext;
            if (g_resamp->GetFiles()->GetPathType(path.c_str()) == RESAMP_PATH_FILE)
                return true;
        }
    }
    return false;
}

CLuaScript* CMoonLoader::LoadScript(const char* name)
{
    std::string path;
    return FindScriptFile(name, path) ? LoadScriptFile(path) : nullptr;
}

// the folder's scripts, by their names' order
static void LoadAllScripts()
{
    std::vector<std::string> names;
    IFiles* files = g_resamp->GetFiles();
    if (void* directory = files->OpenDirectory(ms_directory.c_str()))
    {
        char entry[GAME_MAX_PATH];
        bool bDirectory = false;
        while (files->ReadDirectory(directory, entry, sizeof(entry), &bDirectory))
        {
            if (bDirectory)
                continue;
            const char* ext = strrchr(entry, '.');
            if (ext && (strcmp(ext, ".lua") == 0 || strcmp(ext, ".luac") == 0))
                names.push_back(entry);
        }
        files->CloseDirectory(directory);
    }
    std::sort(names.begin(), names.end());
    for (const std::string& name : names)
        LoadScriptFile(ms_directory + PATH_SEPARATOR_STRING + name);
}

struct STerminateArgs
{
    CLuaScript* pScript;
    bool bQuitGame;
};

static void UnloadScript(size_t index, bool bQuitGame)
{
    CLuaScript* pScript = ms_scripts[index].get();
    pScript->Close(bQuitGame);
    if (pScript->m_bLoaded)
    {
        STerminateArgs args = {pScript, bQuitGame};
        CMoonLoader::DispatchEvent(
            "onScriptTerminate",
            [](lua_State* L, void* user) -> int {
                STerminateArgs* pArgs = (STerminateArgs*)user;
                PushLuaScript(L, pArgs->pScript);
                lua_pushboolean(L, pArgs->bQuitGame);
                return 2;
            },
            &args);
    }
    CMoonLoader::Log(MOON_LOG_SYSTEM, pScript, "Script terminated. (%p)", (void*)pScript);
    ReleaseOpcodeThread(pScript);
    ReleaseGameNatives(pScript);
    ReleaseSampNatives(pScript);
    ReleaseSpriteNatives(pScript);
    ReleaseDownloads(pScript);
    // the scripts unloaded meanwhile shifted it
    auto it = std::find_if(ms_scripts.begin(), ms_scripts.end(), [&](auto& script) { return script.get() == pScript; });
    ms_scripts.erase(it);
}

void CMoonLoader::Initialise()
{
    if (ms_bInitialised)
        return;
    ms_bInitialised = true;
    InitDirectories();
    curl_global_init(CURL_GLOBAL_DEFAULT);
    g_resamp->GetFiles()->MakeDirectory(ms_directory.c_str());
    std::string logPath = ms_directory + PATH_SEPARATOR_STRING "moonloader.log";
    ms_logFile = fopen(logPath.c_str(), "w");
    CMoonLoader::Log(MOON_LOG_SYSTEM, nullptr, "Session started.");
    CMoonLoader::Log(MOON_LOG_SYSTEM, nullptr, "MoonLoader v.%03d loaded.", MOONLOADER_VERSION);
    ms_lastTick = TickCount();
    ms_realClock = 1;
    ms_gameClock = 1;
}

void CMoonLoader::Process()
{
    if (!ms_bScriptsLoaded)
    {
        ms_bScriptsLoaded = true;
        LoadAllScripts();
        DispatchEvent("onSystemInitialized", nullptr, nullptr);
    }
    UpdateClocks();
    InputProcess();
    ProcessDownloads();

    for (size_t i = 0; i < ms_scripts.size(); i++)
        ms_scripts[i]->Process();

    // the scripts that ended this frame, each one's reload after
    for (size_t i = 0; i < ms_scripts.size();)
    {
        CLuaScript* pScript = ms_scripts[i].get();
        if (pScript->IsAlive() && !pScript->m_bReload)
        {
            i++;
            continue;
        }
        bool bReload = pScript->m_bReload && pScript->m_state != CLuaScript::STATE_DEAD;
        std::string path = pScript->m_path;
        UnloadScript(i, false);
        if (bReload)
            LoadScriptFile(path);
        i = 0;
    }

    if (ms_bReloadRequested)
    {
        ms_bReloadRequested = false;
        Log(MOON_LOG_SYSTEM, nullptr, "Reloading scripts...");
        while (!ms_scripts.empty())
            UnloadScript(ms_scripts.size() - 1, false);
        LoadAllScripts();
    }

    InputEndFrame();
}

void CMoonLoader::StartGame()
{
    if (!ms_bInitialised)
        return;
    // the first start's the one the scripts loaded for
    if (ms_bGameStarted)
    {
        std::vector<std::string> paths;
        for (size_t i = 0; i < ms_scripts.size();)
        {
            if (ms_scripts[i]->m_bForcedReloadingOnly)
            {
                i++;
                continue;
            }
            paths.push_back(ms_scripts[i]->m_path);
            UnloadScript(i, false);
            i = 0;
        }
        for (const std::string& path : paths)
            LoadScriptFile(path);
    }
    ms_bGameStarted = true;
    DispatchEvent("onStartNewGame", nullptr, nullptr);
}

void CMoonLoader::Present()
{
    if (ms_bInitialised)
        DispatchEvent("onD3DPresent", nullptr, nullptr);
}

void CMoonLoader::Shutdown()
{
    if (!ms_bInitialised)
        return;
    DispatchEvent("onQuitGame", nullptr, nullptr);
    while (!ms_scripts.empty())
        UnloadScript(ms_scripts.size() - 1, true);
    ShutdownDownloads();
    Log(MOON_LOG_SYSTEM, nullptr, "Session terminated.");
    if (ms_logFile)
        fclose(ms_logFile);
    ms_logFile = nullptr;
    ms_bInitialised = false;
    ms_bGameStarted = false;
    ms_bScriptsLoaded = false;
}

class CMoonPlugin final : public IPlugin
{
public:
    const char* GetName() override
    {
        return "MoonLoader 0.26.5";
    }

    bool OnLoad(IReSAMP* resamp) override
    {
        g_resamp = resamp;
        CMoonLoader::Initialise();
        return true;
    }

    void OnNewGame() override
    {
        CMoonLoader::StartGame();
    }

    void OnFrame() override
    {
        CMoonLoader::Process();
    }

    void OnPresent() override
    {
        CMoonLoader::Present();
    }

    bool OnMessage(uint32_t message, uintptr_t wparam, intptr_t lparam) override
    {
        return CMoonLoader::WindowMessage(message, wparam, lparam);
    }

    bool OnNetMessage(ReSAMPNetMessage& message) override
    {
        return CMoonLoader::NetMessage(message);
    }

    void OnShutdown() override
    {
        CMoonLoader::Shutdown();
    }
};

RESAMP_PLUGIN(CMoonPlugin)
