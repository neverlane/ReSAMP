#include "LuaScript.h"

#include "LuaNatives.h"

#include <string.h>

// the registry's key of the script's lightuserdata
static const char THIS_SCRIPT_KEY[] = ".moonloader.this_script";
// the registry's table of addEventHandler's lists, by event name
static const char EVENT_HANDLERS_KEY[] = ".moonloader.event_handlers";

static int32_t GetPlayerPedHandle()
{
    return g_resamp->GetEntities()->GetPlayerPed();
}

// the clock passed the wake time, the wrap-around's taken into account
static bool IsTimeReached(uint32_t clock, uint32_t wakeTime)
{
    return (int32_t)(clock - wakeTime) >= 0;
}

// an error's message with the stack's traceback, the error on top of L
static int TracebackHandler(lua_State* L)
{
    const char* message = lua_tostring(L, 1);
    if (!message)
    {
        if (luaL_callmeta(L, 1, "__tostring") && lua_type(L, -1) == LUA_TSTRING)
            return 1;
        message = lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
    }
    luaL_traceback(L, L, message, 1);
    return 1;
}

CLuaScript::CLuaScript(int32_t id, const std::string& path) : m_id(id), m_path(path)
{
    size_t separator = path.find_last_of("\\/");
    m_filename = separator == std::string::npos ? path : path.substr(separator + 1);
    m_directory = separator == std::string::npos ? std::string(".") : path.substr(0, separator);
    m_name = m_filename;
}

CLuaScript::~CLuaScript()
{
    if (m_L)
    {
        m_bClosing = true;
        lua_close(m_L);
    }
}

CLuaScript* CLuaScript::FromState(lua_State* L)
{
    lua_getfield(L, LUA_REGISTRYINDEX, THIS_SCRIPT_KEY);
    CLuaScript* pScript = (CLuaScript*)lua_touserdata(L, -1);
    lua_pop(L, 1);
    return pScript;
}

void CLuaScript::SetGlobals()
{
    lua_State* L = m_L;

    lua_pushlightuserdata(L, this);
    lua_setfield(L, LUA_REGISTRYINDEX, THIS_SCRIPT_KEY);
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, EVENT_HANDLERS_KEY);

    // the moonloader folder's lib first, libstd's standard modules, then the folder, then the game's
    std::string ml = CMoonLoader::GetDirectory();
    std::string path;
    std::string cpath;
    for (const char* ext : {".lua", ".luac"})
    {
        for (const char* lib : {"lib", "libstd"})
        {
            path += ml + PATH_SEPARATOR_STRING + lib + PATH_SEPARATOR_STRING "?" + ext + ";";
            path += ml + PATH_SEPARATOR_STRING + lib + PATH_SEPARATOR_STRING "?" PATH_SEPARATOR_STRING "init" + ext + ";";
        }
        path += ml + PATH_SEPARATOR_STRING "?" + ext + ";";
        path += ml + PATH_SEPARATOR_STRING "?" PATH_SEPARATOR_STRING "init" + ext + ";";
        path += std::string("." PATH_SEPARATOR_STRING "?") + ext + ";";
    }
    path.pop_back();
#ifdef PLATFORM_WINDOWS
    cpath = ml + "\\lib\\?.dll;" + ml + "\\libstd\\?.dll";
#else
    cpath = ml + "/lib/?.so;" + ml + "/libstd/?.so";
#endif
    lua_getglobal(L, "package");
    lua_pushstring(L, path.c_str());
    lua_setfield(L, -2, "path");
    lua_pushstring(L, cpath.c_str());
    lua_setfield(L, -2, "cpath");
    lua_pop(L, 1);
    CMoonLoader::Log(MOON_LOG_DEBUG, this, "package.path = %s", path.c_str());

    lua_pushinteger(L, 0);
    lua_setglobal(L, "PLAYER_HANDLE");
    lua_pushinteger(L, 0);
    lua_setglobal(L, "playerHandle");
    m_lastPlayerPed = GetPlayerPedHandle();
    lua_pushinteger(L, m_lastPlayerPed);
    lua_setglobal(L, "PLAYER_PED");
    lua_pushinteger(L, m_lastPlayerPed);
    lua_setglobal(L, "playerPed");

    lua_getglobal(L, "coroutine");
    lua_getfield(L, -1, "yield");
    lua_setglobal(L, "wait");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_setglobal(L, "EXPORTS");
}

bool CLuaScript::Load()
{
    m_L = luaL_newstate();
    if (!m_L)
    {
        CMoonLoader::Log(MOON_LOG_ERROR, this, "not enough memory for the script's state");
        return false;
    }
    lua_State* L = m_L;
    luaL_openlibs(L);
    SetGlobals();
    RegisterCoreNatives(L);
    RegisterJsonNatives(L);
    RegisterOpcodeNatives(L);
    RegisterInputNatives(L);
    RegisterMemoryNatives(L);
    RegisterGameNatives(L);
    RegisterSampNatives(L);
    RegisterAudioNatives(L);
    RegisterSpriteNatives(L);
    RegisterDownloadNatives(L);
    RegisterLibraries(L);

    lua_pushcfunction(L, TracebackHandler);
    if (luaL_loadfile(L, m_path.c_str()) != 0)
    {
        CMoonLoader::Log(MOON_LOG_ERROR, this, "%s", lua_tostring(L, -1));
        lua_settop(L, 0);
        m_state = STATE_DEAD;
        return false;
    }
    // the chunk's code: the directives, the requires
    m_running.push_back(L);
    int status = lua_pcall(L, 0, 0, -2);
    m_running.pop_back();
    if (status != 0)
    {
        Die(lua_tostring(L, -1));
        lua_settop(L, 0);
        return false;
    }
    lua_settop(L, 0);
    m_bLoaded = true;
    if (!IsAlive())
        return true;

    // main runs from the next frame on
    lua_getglobal(L, "main");
    if (lua_isfunction(L, -1))
    {
        auto main = std::make_shared<CLuaThread>();
        main->m_pCoroutine = lua_newthread(L);
        main->m_coroutineRef = luaL_ref(L, LUA_REGISTRYINDEX);
        lua_xmove(L, main->m_pCoroutine, 1);
        main->m_status = CLuaThread::RUNNING;
        main->m_bWorkInPause = m_bWorkInPause;
        m_main = main;
    }
    else
        lua_pop(L, 1);
    return true;
}

lua_State* CLuaScript::GetCallState() const
{
    return m_running.empty() ? m_L : m_running.back();
}

void CLuaScript::Die(const char* message)
{
    CMoonLoader::Log(MOON_LOG_ERROR, this, "%s", message ? message : "unknown error");
    if (IsAlive())
    {
        CMoonLoader::Log(MOON_LOG_ERROR, this, "Script died due to an error. (%p)", (void*)this);
        m_state = STATE_DEAD;
    }
}

void CLuaScript::ReleaseThread(CLuaThread& thread)
{
    if (thread.m_coroutineRef != LUA_NOREF)
        luaL_unref(m_L, LUA_REGISTRYINDEX, thread.m_coroutineRef);
    thread.m_coroutineRef = LUA_NOREF;
    thread.m_pCoroutine = nullptr;
    thread.m_numStartArgs = 0;
    thread.m_bKilled = false;
    thread.m_status = CLuaThread::DEAD;
}

bool CLuaScript::IsThreadRunningNow(const CLuaThread& thread) const
{
    for (lua_State* co : m_running)
        if (co == thread.m_pCoroutine)
            return true;
    return false;
}

CLuaThread::eStatus CLuaScript::Resume(CLuaThread& thread)
{
    lua_State* co = thread.m_pCoroutine;
    int numArgs = thread.m_bStarted ? 0 : thread.m_numStartArgs;
    thread.m_bStarted = true;
    thread.m_numStartArgs = 0;

    m_running.push_back(co);
    int status = lua_resume(co, numArgs);
    m_running.pop_back();

    // terminated by its own code meanwhile
    if (thread.m_bKilled)
    {
        ReleaseThread(thread);
        return thread.m_status;
    }

    if (status == LUA_YIELD)
    {
        int32_t ms = 0;
        if (lua_gettop(co) > 0)
        {
            if (!lua_isnumber(co, -1))
            {
                Die("bad argument #1 to 'wait' (number expected)");
                ReleaseThread(thread);
                return thread.m_status;
            }
            ms = (int32_t)lua_tointeger(co, -1);
        }
        lua_settop(co, 0);
        if (ms == -1)
        {
            if (&thread != m_main.get())
            {
                Die("non-main thread cannot be frozen");
                ReleaseThread(thread);
                return thread.m_status;
            }
            thread.m_status = CLuaThread::FROZEN;
            return thread.m_status;
        }
        // 0 is "no wait", a 0 clock mustn't make it so
        thread.m_wakeTime = CMoonLoader::GetClock(thread.m_bWorkInPause) + ms;
        if (thread.m_wakeTime == 0)
            thread.m_wakeTime = 1;
        thread.m_status = CLuaThread::RUNNING;
        return thread.m_status;
    }

    if (status != 0)
    {
        if (lua_type(co, -1) == LUA_TSTRING)
            luaL_traceback(co, co, lua_tostring(co, -1), 0);
        else
            luaL_traceback(co, co, "(error object is not a string)", 0);
        Die(lua_tostring(co, -1));
    }
    ReleaseThread(thread);
    return thread.m_status;
}

CLuaThread::eStatus CLuaScript::Step(CLuaThread& thread)
{
    if (thread.m_status != CLuaThread::RUNNING)
        return thread.m_status;
    if (!thread.m_bWorkInPause && CMoonLoader::IsGamePaused())
        return thread.m_status;
    if (thread.m_wakeTime != 0 && !IsTimeReached(CMoonLoader::GetClock(thread.m_bWorkInPause), thread.m_wakeTime))
        return thread.m_status;
    if (IsThreadRunningNow(thread))
        return thread.m_status;
    return Resume(thread);
}

std::shared_ptr<CLuaThread> CLuaScript::CreateThread(lua_State* L, int funcIndex, int numArgs, bool bSuspended)
{
    auto thread = std::make_shared<CLuaThread>();
    lua_pushvalue(L, funcIndex);
    thread->m_functionRef = luaL_ref(L, LUA_REGISTRYINDEX);
    thread->m_bWorkInPause = m_bWorkInPause;
    if (bSuspended)
        lua_pop(L, numArgs);
    else
        RunThread(thread, L, numArgs);
    return thread;
}

void CLuaScript::RunThread(const std::shared_ptr<CLuaThread>& thread, lua_State* L, int numArgs)
{
    if (IsThreadRunningNow(*thread))
        luaL_error(L, "cannot run a running thread");
    if (thread->m_pCoroutine)
        TerminateThread(*thread);
    if (thread->m_functionRef == LUA_NOREF || !IsAlive())
    {
        lua_pop(L, numArgs);
        return;
    }

    // the coroutine's made on the main state, the args move over from L
    lua_State* co = lua_newthread(m_L);
    thread->m_coroutineRef = luaL_ref(m_L, LUA_REGISTRYINDEX);
    thread->m_pCoroutine = co;
    lua_rawgeti(co, LUA_REGISTRYINDEX, thread->m_functionRef);
    lua_xmove(L, co, numArgs);
    thread->m_numStartArgs = numArgs;
    thread->m_bStarted = false;
    thread->m_wakeTime = 0;
    thread->m_status = CLuaThread::RUNNING;

    bool bListed = false;
    for (auto& listed : m_threads)
        bListed |= listed == thread;
    if (!bListed)
        m_threads.push_back(thread);

    // it starts right away, up to its first wait
    Resume(*thread);
}

void CLuaScript::TerminateThread(CLuaThread& thread)
{
    if (&thread == m_main.get())
        return;
    // a running coroutine's kept referenced till it yields back
    if (IsThreadRunningNow(thread))
    {
        thread.m_bKilled = true;
        thread.m_status = CLuaThread::DEAD;
        return;
    }
    ReleaseThread(thread);
}

bool CLuaScript::HasEventHandlers()
{
    if (!m_L)
        return false;
    lua_State* L = m_L;
    bool bHas = false;
    lua_getfield(L, LUA_REGISTRYINDEX, EVENT_HANDLERS_KEY);
    lua_pushnil(L);
    while (!bHas && lua_next(L, -2))
    {
        bHas = lua_objlen(L, -1) > 0;
        lua_pop(L, 1);
    }
    if (bHas)
        lua_pop(L, 2);
    else
        lua_pop(L, 1);
    if (bHas)
        return true;

    lua_pushvalue(L, LUA_GLOBALSINDEX);
    lua_pushnil(L);
    while (!bHas && lua_next(L, -2))
    {
        bHas = lua_type(L, -2) == LUA_TSTRING && lua_isfunction(L, -1) && CMoonLoader::IsEventName(lua_tostring(L, -2));
        lua_pop(L, 1);
    }
    if (bHas)
        lua_pop(L, 2);
    else
        lua_pop(L, 1);
    return bHas;
}

void CLuaScript::AddEventHandler(lua_State* L, const char* name, int funcIndex)
{
    lua_getfield(L, LUA_REGISTRYINDEX, EVENT_HANDLERS_KEY);
    lua_getfield(L, -1, name);
    if (!lua_istable(L, -1))
    {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, name);
    }
    lua_pushvalue(L, funcIndex);
    lua_rawseti(L, -2, (int)lua_objlen(L, -2) + 1);
    lua_pop(L, 2);
}

// a handler on top of L called with the event's args: false stops the event
bool CLuaScript::CallHandler(lua_State* L, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results, void* resultsUser)
{
    int base = lua_gettop(L);
    lua_pushcfunction(L, TracebackHandler);
    lua_insert(L, base);
    int numArgs = args ? args(L, argsUser) : 0;
    if (lua_pcall(L, numArgs, LUA_MULTRET, base) != 0)
    {
        Die(lua_tostring(L, -1));
        lua_settop(L, base - 1);
        return true;
    }
    bool bGoOn = true;
    if (results)
        bGoOn = results(L, lua_gettop(L) - base, resultsUser);
    lua_settop(L, base - 1);
    return bGoOn;
}

bool CLuaScript::CallEvent(const char* name, MoonEventArgsProc args, void* argsUser, MoonEventResultsProc results, void* resultsUser)
{
    if (!IsAlive() || !m_bLoaded || m_bPaused)
        return true;
    lua_State* L = GetCallState();
    if (!lua_checkstack(L, 8))
        return true;

    lua_getglobal(L, name);
    if (lua_isfunction(L, -1))
    {
        if (!CallHandler(L, args, argsUser, results, resultsUser))
            return false;
        if (!IsAlive())
            return true;
    }
    else
        lua_pop(L, 1);

    // the handlers' list's copied: a handler can add others
    lua_getfield(L, LUA_REGISTRYINDEX, EVENT_HANDLERS_KEY);
    lua_getfield(L, -1, name);
    lua_remove(L, -2);
    if (!lua_istable(L, -1))
    {
        lua_pop(L, 1);
        return true;
    }
    int numHandlers = (int)lua_objlen(L, -1);
    int list = lua_gettop(L);
    for (int i = 1; i <= numHandlers; i++)
    {
        lua_rawgeti(L, list, i);
        if (!lua_isfunction(L, -1))
        {
            lua_pop(L, 1);
            continue;
        }
        bool bGoOn = CallHandler(L, args, argsUser, results, resultsUser);
        if (!bGoOn || !IsAlive())
        {
            lua_settop(L, list - 1);
            return bGoOn;
        }
    }
    lua_settop(L, list - 1);
    return true;
}

void CLuaScript::Process()
{
    if (!IsAlive() || !m_bLoaded || m_bPaused)
        return;

    int32_t playerPed = GetPlayerPedHandle();
    if (playerPed != m_lastPlayerPed)
    {
        m_lastPlayerPed = playerPed;
        lua_pushinteger(m_L, playerPed);
        lua_setglobal(m_L, "PLAYER_PED");
        lua_pushinteger(m_L, playerPed);
        lua_setglobal(m_L, "playerPed");
    }

    // the lua_threads first, the ones made meanwhile wait for the next frame
    size_t numThreads = m_threads.size();
    for (size_t i = 0; i < numThreads && IsAlive(); i++)
    {
        std::shared_ptr<CLuaThread> thread = m_threads[i];
        Step(*thread);
    }
    for (size_t i = 0; i < m_threads.size();)
    {
        if (m_threads[i]->m_status == CLuaThread::DEAD && !IsThreadRunningNow(*m_threads[i]))
            m_threads.erase(m_threads.begin() + i);
        else
            i++;
    }
    if (m_state != STATE_RUNNING)
        return;

    if (m_main)
    {
        CLuaThread::eStatus status = Step(*m_main);
        if (m_state != STATE_RUNNING)
            return;
        if (status == CLuaThread::FROZEN)
        {
            m_state = STATE_FROZEN;
            return;
        }
        if (status != CLuaThread::DEAD)
            return;
        m_main.reset();
    }
    // main's done: the script lives on while it has events to handle or threads to run
    if (HasEventHandlers())
        m_state = STATE_FROZEN;
    else if (m_threads.empty())
        m_state = STATE_TERMINATED;
}

void CLuaScript::Close(bool bQuitGame)
{
    if (!m_L)
        return;
    if (m_bLoaded && (IsAlive() || m_state == STATE_TERMINATED))
    {
        // onExitScript runs even for a script that ended itself
        eState state = m_state;
        m_state = STATE_RUNNING;
        CallEvent(
            "onExitScript",
            [](lua_State* L, void* user) -> int {
                lua_pushboolean(L, *(bool*)user);
                return 1;
            },
            &bQuitGame);
        if (m_state == STATE_RUNNING)
            m_state = state;
    }
}
