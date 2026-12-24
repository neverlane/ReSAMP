#include "PluginManager.h"

#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Scripts/CustomScript.h"
#include "PluginApi.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <string>
#include <vector>

// names of their own: a mod's other libraries in the folder are never opened
#if defined(PLATFORM_WINDOWS)
#define PLUGIN_EXTENSION ".dll2"
#else
#define PLUGIN_EXTENSION ".so2"
#endif

static std::vector<IPlugin*> s_plugins;
static bool s_bInitialised;

static SDL_EnumerationResult SDLCALL AddPlugin(void* userdata, const char*, const char* file)
{
    const char* extension = SDL_strrchr(file, '.');
    if (extension && SDL_strcasecmp(extension, PLUGIN_EXTENSION) == 0)
        ((std::vector<std::string>*)userdata)->push_back(file);
    return SDL_ENUM_CONTINUE;
}

// not SDL_GlobDirectory, it walks the subfolders: all of the game's
static std::vector<std::string> FindPlugins(const std::string& directory)
{
    std::vector<std::string> names;
    SDL_EnumerateDirectory(directory.c_str(), AddPlugin, &names);
    std::sort(names.begin(), names.end());
    return names;
}

static void LoadPlugin(const std::string& directory, const std::string& file)
{
    SDL_SharedObject* pLibrary = SDL_LoadObject((directory + file).c_str());
    if (!pLibrary)
    {
        CLog::Print("! plugin: %s didn't load: %s", file.c_str(), SDL_GetError());
        return;
    }

    auto getApiVersion = (ReSAMPPluginGetApiVersionProc)SDL_LoadFunction(pLibrary, "ReSAMPPluginGetApiVersion");
    auto create = (ReSAMPPluginCreateProc)SDL_LoadFunction(pLibrary, "ReSAMPPluginCreate");
    if (!getApiVersion || !create)
    {
        CLog::Print("! plugin: %s isn't a ReSAMP plugin", file.c_str());
        SDL_UnloadObject(pLibrary);
        return;
    }

    uint32 version = getApiVersion();
    // 0 is the api in the making: only the same one, and none of its plugins later
    bool bFits = version == RESAMP_API_VERSION || (version != 0 && version < RESAMP_API_VERSION);
    if (!bFits)
    {
        CLog::Print("! plugin: %s is for api %u, the game has %u", file.c_str(), version, (uint32)RESAMP_API_VERSION);
        SDL_UnloadObject(pLibrary);
        return;
    }

    // stays loaded from here on, even if it refuses: it may have left commands or threads
    IPlugin* pPlugin = create();
    if (!pPlugin || !pPlugin->OnLoad(GetPluginApi()))
    {
        CLog::Print("! plugin: %s refused to load", file.c_str());
        return;
    }
    s_plugins.push_back(pPlugin);
    CLog::Print("* plugin: %s loaded (%s)", pPlugin->GetName(), file.c_str());
}

void CPluginManager::Initialise()
{
    if (s_bInitialised)
        return;
    s_bInitialised = true;

    PluginApiInitialise();
    // sdl's paths are utf-8, its folder ends in a separator
    char* current = SDL_GetCurrentDirectory();
    std::string root = current ? current : "";
    SDL_free(current);

    // the build's own, for a game started from its folder with an executable that's elsewhere
    const char* base = SDL_GetBasePath();
    std::string built = std::string(base ? base : root) + "plugins" + PATH_SEPARATOR_STRING;

    std::vector<std::string> loaded;
    for (const std::string& directory : {root, root + "plugins" + PATH_SEPARATOR_STRING, built})
    {
        for (const std::string& name : FindPlugins(directory))
        {
            // a second copy of a plugin would run everything twice
            auto isSame = [&](const std::string& other) { return SDL_strcasecmp(other.c_str(), name.c_str()) == 0; };
            if (std::any_of(loaded.begin(), loaded.end(), isSame))
            {
                if (directory != built)
                    CLog::Print("! plugin: plugins/%s skipped, the game's folder has one too", name.c_str());
                continue;
            }
            loaded.push_back(name);
            LoadPlugin(directory, name);
        }
    }
}

void CPluginManager::Shutdown()
{
    for (auto it = s_plugins.rbegin(); it != s_plugins.rend(); ++it)
        (*it)->OnShutdown();
    // while they still get its events
    CCustomScripts::Shutdown();
    s_plugins.clear();
}

void CPluginManager::NewGame()
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnNewGame();
}

void CPluginManager::Process()
{
    PluginApiBeginFrame();
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnFrame();
    PluginApiEndFrame();
}

void CPluginManager::SubmitDraws()
{
    PluginApiSubmitDraws();
}

void CPluginManager::Present()
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnPresent();
}

void CPluginManager::ScriptsStart()
{
    if (!s_plugins.empty())
    {
        PluginApiHookNet(true);
        PluginApiHookGui(true);
    }
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnScriptsStart();
}

void CPluginManager::ScriptsStop()
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnScriptsStop();
    PluginApiHookNet(false);
    PluginApiHookGui(false);
    PluginApiFreeBitStreams();
    PluginApiForgetEntities();
}

void CPluginManager::ScriptsProcessed()
{
    if (s_plugins.empty())
        return;
    PluginApiProcessSamp();
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnScriptsProcessed();
}

void CPluginManager::ScriptEnded(CRunningScript* pScript)
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnScriptEnded((ReSAMPScript*)pScript);
}

bool CPluginManager::NetMessage(ReSAMPNetMessage& message)
{
    for (IPlugin* pPlugin : s_plugins)
    {
        if (!pPlugin->OnNetMessage(message))
            return false;
    }
    return true;
}

void CPluginManager::GuiDraw()
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnGuiDraw();
}

void CPluginManager::DialogResponse(int32_t id, int32_t button, int32_t item, const char* input)
{
    for (IPlugin* pPlugin : s_plugins)
        pPlugin->OnDialogResponse(id, button, item, input);
}

bool CPluginManager::WindowMessage(uint32_t message, uintptr_t wparam, intptr_t lparam)
{
    for (IPlugin* pPlugin : s_plugins)
    {
        if (pPlugin->OnMessage(message, wparam, lparam))
            return true;
    }
    return false;
}
