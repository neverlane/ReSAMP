// moonloader: blast.hk's lua script loader as a plugin
#pragma once

#include <stdint.h>

#include <string>

struct ReSAMPNetMessage;
struct lua_State;
class CLuaScript;

// the version scripts see (getMoonloaderVersion, script_moonloader): .026
#define MOONLOADER_VERSION 26

// the log's message types, moonloader.lua's TAG
enum eMoonLogType
{
    MOON_LOG_INFO = 1,
    MOON_LOG_DEBUG,
    MOON_LOG_ERROR,
    MOON_LOG_WARN,
    MOON_LOG_SYSTEM,
    MOON_LOG_FATAL,
    MOON_LOG_EXCEPTION,
    MOON_LOG_SCRIPT, // print's
};

// an event's arguments, pushed onto the handler's state: returns how many
typedef int (*MoonEventArgsProc)(lua_State* L, void* user);
// a handler's results, nresults on top of L: false stops the event for the handlers after it
typedef bool (*MoonEventResultsProc)(lua_State* L, int nresults, void* user);

class CMoonLoader
{
public:
    // at startup, where the original hooks CGamma::Init: the log and the folders, the scripts load on the first Process
    static void Initialise();
    // in CGame::Process after the pads, before the world
    static void Process();
    // DoSettingsBeforeStartingAGame: a restart reloads the scripts, then onStartNewGame
    static void StartGame();
    // the game quits: onExitScript and onQuitGame, then every state closes
    static void Shutdown();
    // a window message, ahead of sa-mp's gui: onWindowMessage, then the keys. True if a script consumed it for the game
    static bool WindowMessage(uint32_t message, uintptr_t wparam, intptr_t lparam);
    // the frame's end after sa-mp's drawing, where d3d9's Present was hooked: onD3DPresent
    static void Present();
    // onSendRpc and the rest, false drops the message
    static bool NetMessage(ReSAMPNetMessage& message);

    static void Log(eMoonLogType type, CLuaScript* pScript, const char* format, ...);

    // the moonloader folder and the game's, without a trailing separator
    static const char* GetDirectory();
    static const char* GetGameDirectory();

    // the pause menu's up, threads without work-in-pause wait
    static bool IsGamePaused();
    // milliseconds: the game clock stops while paused, the real one doesn't
    static uint32_t GetClock(bool bRealTime);

    // a script by script.load's rules (the folder's own first, then as given, each bare then .lua then .luac); an
    // already loaded file gives its script. NULL if there's no such file or it failed
    static CLuaScript* LoadScript(const char* name);
    static bool FindScriptFile(const char* name, std::string& path);
    static CLuaScript* FindScript(const char* name);
    static CLuaScript* GetScriptById(int32_t id);
    static int32_t GetNumScripts();
    static CLuaScript* GetScript(int32_t index);
    // reloadScripts: every script unloads and the folder's load again, once the frame's scripts are done
    static void RequestReload();

    // the global function named so in each script, then the handlers addEventHandler added. False if a handler stopped
    // it
    static bool DispatchEvent(const char* name, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results = nullptr, void* resultsUser = nullptr);
    static bool IsEventName(const char* name);
};
