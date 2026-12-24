// a moonloader script: its own lua state, its main and its lua_threads, its directives' properties
#pragma once

#include "MoonLoader.h"

#include <lua.hpp>

#include <memory>
#include <string>
#include <vector>

// a coroutine run by the script's frames: main or a lua_thread
struct CLuaThread
{
    enum eStatus
    {
        RUNNING, // runs when its wait is over
        FROZEN,  // wait(-1), main only
        DEAD,
    };

    lua_State* m_pCoroutine = nullptr;
    int m_coroutineRef = LUA_NOREF;
    int m_functionRef = LUA_NOREF;
    int m_numStartArgs = 0; // the arguments waiting on the coroutine's stack for its first resume
    uint32_t m_wakeTime = 0;
    eStatus m_status = DEAD;
    bool m_bWorkInPause = false;
    bool m_bStarted = false;
    bool m_bKilled = false; // terminated while it ran: released once it yields back
};

class CLuaScript
{
public:
    enum eState
    {
        STATE_RUNNING,
        STATE_TERMINATED, // unloads at the frame's end
        STATE_DEAD,       // died of an error, unloads at the frame's end
        STATE_FROZEN,     // main waits forever or ended with events left: the threads and events go on
    };

    CLuaScript(int32_t id, const std::string& path);
    ~CLuaScript();

    // runs the file's chunk (the directives), then main waits for the first frame. False if it failed (logged)
    bool Load();
    // a frame: the lua_threads, then main
    void Process();
    // unload's: onExitScript in the script, onScriptTerminate in all, then the state closes
    void Close(bool bQuitGame);

    // the state to call into: the running coroutine's, else the main state
    lua_State* GetCallState() const;
    lua_State* GetState() const
    {
        return m_L;
    }
    bool IsAlive() const
    {
        return m_state == STATE_RUNNING || m_state == STATE_FROZEN;
    }
    bool IsRunningCode() const
    {
        return !m_running.empty();
    }
    // an error in the script's code: logged, then the script unloads
    void Die(const char* message);
    void Terminate()
    {
        if (IsAlive())
            m_state = STATE_TERMINATED;
    }
    bool HasEventHandlers();
    // addEventHandler's: the function at funcIndex of L joins the event's list
    void AddEventHandler(lua_State* L, const char* name, int funcIndex);
    // the event in this script: its global function, then its handlers. False if one stopped it
    bool CallEvent(const char* name, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results = nullptr, void* resultsUser = nullptr);

    // lua_thread: a new thread on the function at funcIndex of L, started with the numArgs values above it unless
    // suspended
    std::shared_ptr<CLuaThread> CreateThread(lua_State* L, int funcIndex, int numArgs, bool bSuspended);
    // (re)starts a thread with the numArgs values on top of L
    void RunThread(const std::shared_ptr<CLuaThread>& thread, lua_State* L, int numArgs);
    void TerminateThread(CLuaThread& thread);
    bool IsThreadRunningNow(const CLuaThread& thread) const;

    // the function on top of L called with args' values, an error dies the script. False if results says to stop
    bool CallHandler(lua_State* L, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results, void* resultsUser);

    // the script whose state L is (or one of its coroutines)
    static CLuaScript* FromState(lua_State* L);

    int32_t m_id;
    std::string m_path;      // as loaded
    std::string m_filename;  // the file's name with its extension
    std::string m_directory; // the folder it's in

    // the directives'
    std::string m_name;
    std::string m_description;
    std::string m_version;
    std::string m_url;
    int32_t m_versionNum = 0;
    std::vector<std::string> m_authors;
    std::vector<std::string> m_dependencies;
    std::vector<std::string> m_properties;
    bool m_bWorkInPause = false;
    bool m_bForcedReloadingOnly = false;

    eState m_state = STATE_RUNNING;
    bool m_bPaused = false; // script:pause()
    bool m_bReload = false; // script:reload(), at the frame's end
    bool m_bLoaded = false; // the chunk ran
    int32_t m_lastPlayerPed = -1;
    bool m_bClosing = false; // lua_close runs, the __gc metamethods mustn't touch the registry

private:
    // a resume of the thread: its status after it, an error dies the script
    CLuaThread::eStatus Resume(CLuaThread& thread);
    // the thread's turn: resumed if its wait's over
    CLuaThread::eStatus Step(CLuaThread& thread);
    void ReleaseThread(CLuaThread& thread);
    void SetGlobals();

    lua_State* m_L = nullptr;
    std::shared_ptr<CLuaThread> m_main;
    std::vector<std::shared_ptr<CLuaThread>> m_threads;
    std::vector<lua_State*> m_running; // the coroutines being resumed, the innermost last
};
