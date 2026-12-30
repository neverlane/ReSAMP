#pragma once

#include <stdint.h>

#include <string>

struct ReSAMPNetMessage;
struct lua_State;
class CLuaScript;

#define MOONLOADER_VERSION 26            // the version scripts see (getMoonloaderVersion, script_moonloader): .026

enum eMoonLogType
{
    MOON_LOG_INFO = 1,
    MOON_LOG_DEBUG,
    MOON_LOG_ERROR,
    MOON_LOG_WARN,
    MOON_LOG_SYSTEM,
    MOON_LOG_FATAL,
    MOON_LOG_EXCEPTION,
    MOON_LOG_SCRIPT,
};

typedef int (*MoonEventArgsProc)(lua_State* L, void* user);            // an event's arguments, pushed onto the handler's state: returns how many
// a handler's results, nresults on top of L: false stops the event for the handlers after it
typedef bool (*MoonEventResultsProc)(lua_State* L, int nresults, void* user);

class CMoonLoader
{
public:
    static void Initialise();            // at startup, where the original hooks CGamma::Init: the log and the folders, the scripts load on the first Process
    static void Process();               // in CGame::Process after the pads, before the world
    static void StartGame();             // DoSettingsBeforeStartingAGame: a restart reloads the scripts, then onStartNewGame
    static void Shutdown();
    // a window message, ahead of sa-mp's gui: onWindowMessage, then the keys. True if a script consumed it for the game
    static bool WindowMessage(uint32_t message, uintptr_t wparam, intptr_t lparam);
    static void Present();                                        // the frame's end after sa-mp's drawing, where d3d9's Present was hooked: onD3DPresent
    static bool NetMessage(ReSAMPNetMessage& message);            // onSendRpc and the rest, false drops the message

    static void Log(eMoonLogType type, CLuaScript* pScript, const char* format, ...);

    static const char* GetDirectory();            // the moonloader folder and the game's, without a trailing separator
    static const char* GetGameDirectory();

    static bool IsGamePaused();                          // the pause menu's up, threads without work-in-pause wait
    static uint32_t GetClock(bool bRealTime);            // milliseconds: the game clock stops while paused, the real one doesn't

    // a script by script.load's rules (the folder's own first, then as given, each bare then .lua then .luac); an
    // already loaded file gives its script. NULL if there's no such file or it failed
    static CLuaScript* LoadScript(const char* name);
    static bool FindScriptFile(const char* name, std::string& path);
    static CLuaScript* FindScript(const char* name);
    static CLuaScript* GetScriptById(int32_t id);
    static int32_t GetNumScripts();
    static CLuaScript* GetScript(int32_t index);
    static void RequestReload();            // reloadScripts: every script unloads and the folder's load again, once the frame's scripts are done

    // the global function named so in each script, then the handlers addEventHandler added. False if a handler stopped
    // it
    static bool DispatchEvent(const char* name, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results = nullptr, void* resultsUser = nullptr);
    static bool IsEventName(const char* name);
};
