// moonloader's own natives: the directives, print, the scripts, the threads, the events, import, the files
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <chrono>

#include <ctype.h>
#include <memory>
#include <new>
#include <string.h>
#include <string>
#include <vector>

static const char LUA_SCRIPT_META[] = "LuaScript";
static const char LUA_THREAD_META[] = "LuaThread";
static const char FILE_SEARCH_META[] = "Filesearch";
// the registry's table of the functions exported to other scripts' states, function -> its ref
static const char EXPORT_REFS_KEY[] = ".moonloader.export_refs";
static const char IMPORTS_KEY[] = ".moonloader.imports";

static void PushExports(lua_State* L, CLuaScript* pScript);

// the copy's limit of nested tables
#define MAX_COPY_DEPTH 100

static CLuaScript* GetScript(lua_State* L)
{
    CLuaScript* pScript = CLuaScript::FromState(L);
    if (!pScript)
        luaL_error(L, "no script for this state");
    return pScript;
}

// ---- directives ----

static int script_name(lua_State* L)
{
    GetScript(L)->m_name = luaL_checkstring(L, 1);
    return 0;
}

static int script_description(lua_State* L)
{
    GetScript(L)->m_description = luaL_checkstring(L, 1);
    return 0;
}

static int script_version(lua_State* L)
{
    GetScript(L)->m_version = luaL_checkstring(L, 1);
    return 0;
}

static int script_version_number(lua_State* L)
{
    GetScript(L)->m_versionNum = (int32_t)luaL_checkinteger(L, 1);
    return 0;
}

static int script_url(lua_State* L)
{
    GetScript(L)->m_url = luaL_checkstring(L, 1);
    return 0;
}

static void ReadStrings(lua_State* L, std::vector<std::string>& list)
{
    int top = lua_gettop(L);
    for (int i = 1; i <= top; i++)
        list.push_back(luaL_checkstring(L, i));
}

static int script_author(lua_State* L)
{
    CLuaScript* pScript = GetScript(L);
    pScript->m_authors.clear();
    pScript->m_authors.push_back(luaL_checkstring(L, 1));
    return 0;
}

static int script_authors(lua_State* L)
{
    CLuaScript* pScript = GetScript(L);
    pScript->m_authors.clear();
    ReadStrings(L, pScript->m_authors);
    return 0;
}

static int script_dependencies(lua_State* L)
{
    CLuaScript* pScript = GetScript(L);
    pScript->m_dependencies.clear();
    ReadStrings(L, pScript->m_dependencies);
    return 0;
}

static int script_properties(lua_State* L)
{
    CLuaScript* pScript = GetScript(L);
    pScript->m_properties.clear();
    ReadStrings(L, pScript->m_properties);
    for (const std::string& property : pScript->m_properties)
    {
        if (property == "work-in-pause")
            pScript->m_bWorkInPause = true;
        else if (property == "forced-reloading-only")
            pScript->m_bForcedReloadingOnly = true;
    }
    return 0;
}

static int script_moonloader(lua_State* L)
{
    int32_t version = (int32_t)luaL_checkinteger(L, 1);
    if (version > MOONLOADER_VERSION)
        return luaL_error(L, "Incompatible MoonLoader version .%03d! Minimum required .%03d.", MOONLOADER_VERSION, version);
    return 0;
}

// ---- print ----

static bool ms_bInScriptMessage;

struct SScriptMessage
{
    const char* text;
    CLuaScript* pScript;
};

static int print(lua_State* L)
{
    std::string text;
    int top = lua_gettop(L);
    lua_getglobal(L, "tostring");
    for (int i = 1; i <= top; i++)
    {
        lua_pushvalue(L, -1);
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        const char* value = lua_tostring(L, -1);
        if (!value)
            return luaL_error(L, "'tostring' must return a string to 'print'");
        if (i > 1)
            text += "  ";
        text += value;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);

    CLuaScript* pScript = GetScript(L);
    CMoonLoader::Log(MOON_LOG_SCRIPT, pScript, "%s", text.c_str());
    // a print in onScriptMessage doesn't make another
    if (!ms_bInScriptMessage)
    {
        ms_bInScriptMessage = true;
        SScriptMessage message = {text.c_str(), pScript};
        CMoonLoader::DispatchEvent(
            "onScriptMessage",
            [](lua_State* L, void* user) -> int {
                SScriptMessage* pMessage = (SScriptMessage*)user;
                lua_pushstring(L, pMessage->text);
                PushLuaScript(L, pMessage->pScript);
                return 2;
            },
            &message);
        ms_bInScriptMessage = false;
    }
    return 0;
}

// ---- LuaScript ----

void PushLuaScript(lua_State* L, CLuaScript* pScript)
{
    if (!pScript)
    {
        lua_pushnil(L);
        return;
    }
    int32_t* pId = (int32_t*)lua_newuserdata(L, sizeof(int32_t));
    *pId = pScript->m_id;
    luaL_getmetatable(L, LUA_SCRIPT_META);
    lua_setmetatable(L, -2);
}

static int32_t* ToLuaScriptId(lua_State* L, int index)
{
    void* p = lua_touserdata(L, index);
    if (!p || !lua_getmetatable(L, index))
        return nullptr;
    luaL_getmetatable(L, LUA_SCRIPT_META);
    bool bIs = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return bIs ? (int32_t*)p : nullptr;
}

static CLuaScript* CheckLuaScript(lua_State* L, int index)
{
    int32_t* pId = (int32_t*)luaL_checkudata(L, index, LUA_SCRIPT_META);
    return CMoonLoader::GetScriptById(*pId);
}

static void PushStrings(lua_State* L, const std::vector<std::string>& list)
{
    lua_createtable(L, (int)list.size(), 0);
    for (size_t i = 0; i < list.size(); i++)
    {
        lua_pushstring(L, list[i].c_str());
        lua_rawseti(L, -2, (int)i + 1);
    }
}

static void CopyValue(lua_State* from, int index, lua_State* to, int32_t fromScriptId, int depth);

static int LuaScript_pause(lua_State* L)
{
    if (CLuaScript* pScript = CheckLuaScript(L, 1))
        pScript->m_bPaused = true;
    return 0;
}

static int LuaScript_resume(lua_State* L)
{
    if (CLuaScript* pScript = CheckLuaScript(L, 1))
        pScript->m_bPaused = false;
    return 0;
}

static int LuaScript_unload(lua_State* L)
{
    if (CLuaScript* pScript = CheckLuaScript(L, 1))
        pScript->Terminate();
    return 0;
}

static int LuaScript_reload(lua_State* L)
{
    if (CLuaScript* pScript = CheckLuaScript(L, 1))
        pScript->m_bReload = true;
    return 0;
}

static int LuaScript_index(lua_State* L)
{
    int32_t id = *(int32_t*)luaL_checkudata(L, 1, LUA_SCRIPT_META);
    const char* key = luaL_checkstring(L, 2);
    CLuaScript* pScript = CMoonLoader::GetScriptById(id);

    static const luaL_Reg methods[] = {
        {"pause", LuaScript_pause},
        {"resume", LuaScript_resume},
        {"unload", LuaScript_unload},
        {"reload", LuaScript_reload},
    };
    for (const luaL_Reg& method : methods)
    {
        if (strcmp(method.name, key) == 0)
        {
            lua_pushcfunction(L, method.func);
            return 1;
        }
    }

    if (strcmp(key, "id") == 0)
        lua_pushinteger(L, id);
    else if (strcmp(key, "dead") == 0)
        lua_pushboolean(L, !pScript || !pScript->IsAlive());
    else if (!pScript)
        lua_pushnil(L);
    else if (strcmp(key, "name") == 0)
        lua_pushstring(L, pScript->m_name.c_str());
    else if (strcmp(key, "description") == 0)
        lua_pushstring(L, pScript->m_description.c_str());
    else if (strcmp(key, "version") == 0)
        lua_pushstring(L, pScript->m_version.c_str());
    else if (strcmp(key, "version_num") == 0)
        lua_pushinteger(L, pScript->m_versionNum);
    else if (strcmp(key, "url") == 0)
        lua_pushstring(L, pScript->m_url.c_str());
    else if (strcmp(key, "authors") == 0)
        PushStrings(L, pScript->m_authors);
    else if (strcmp(key, "dependencies") == 0)
        PushStrings(L, pScript->m_dependencies);
    else if (strcmp(key, "properties") == 0)
        PushStrings(L, pScript->m_properties);
    else if (strcmp(key, "path") == 0)
        lua_pushstring(L, pScript->m_path.c_str());
    else if (strcmp(key, "filename") == 0)
        lua_pushstring(L, pScript->m_filename.c_str());
    else if (strcmp(key, "directory") == 0)
        lua_pushstring(L, pScript->m_directory.c_str());
    else if (strcmp(key, "frozen") == 0)
        lua_pushboolean(L, pScript->m_state == CLuaScript::STATE_FROZEN);
    else if (strcmp(key, "exports") == 0)
    {
        if (!pScript->IsAlive() || pScript->GetState() == nullptr)
            lua_pushnil(L);
        else
            PushExports(L, pScript);
    }
    else
        lua_pushnil(L);
    return 1;
}

static int LuaScript_eq(lua_State* L)
{
    int32_t* a = ToLuaScriptId(L, 1);
    int32_t* b = ToLuaScriptId(L, 2);
    lua_pushboolean(L, a && b && *a == *b);
    return 1;
}

static int LuaScript_tostring(lua_State* L)
{
    int32_t id = *(int32_t*)luaL_checkudata(L, 1, LUA_SCRIPT_META);
    CLuaScript* pScript = CMoonLoader::GetScriptById(id);
    lua_pushfstring(L, "LuaScript: %s (%d)", pScript ? pScript->m_name.c_str() : "unloaded", id);
    return 1;
}

static int thisScript(lua_State* L)
{
    PushLuaScript(L, GetScript(L));
    return 1;
}

static int script_load(lua_State* L)
{
    PushLuaScript(L, CMoonLoader::LoadScript(luaL_checkstring(L, 1)));
    return 1;
}

static int script_find(lua_State* L)
{
    PushLuaScript(L, CMoonLoader::FindScript(luaL_checkstring(L, 1)));
    return 1;
}

static int script_list(lua_State* L)
{
    lua_newtable(L);
    int n = 0;
    for (int32_t i = 0; i < CMoonLoader::GetNumScripts(); i++)
    {
        CLuaScript* pScript = CMoonLoader::GetScript(i);
        if (!pScript->IsAlive())
            continue;
        PushLuaScript(L, pScript);
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}

static int script_get(lua_State* L)
{
    CLuaScript* pScript = CMoonLoader::GetScriptById((int32_t)luaL_checkinteger(L, 1));
    PushLuaScript(L, pScript && pScript->IsAlive() ? pScript : nullptr);
    return 1;
}

// ---- exports: values copied between scripts' states, functions called through ----

// a function of another script's state, called on that state with the args and results copied over
static int ExportedFunctionProxy(lua_State* L)
{
    int32_t scriptId = (int32_t)lua_tointeger(L, lua_upvalueindex(1));
    int ref = (int)lua_tointeger(L, lua_upvalueindex(2));
    CLuaScript* pScript = CMoonLoader::GetScriptById(scriptId);
    if (!pScript || !pScript->IsAlive())
        return luaL_error(L, "attempt to call a function of an unloaded script");
    CLuaScript* pCaller = CLuaScript::FromState(L);

    lua_State* to = pScript->GetCallState();
    int numArgs = lua_gettop(L);
    if (!lua_checkstack(to, numArgs + 4))
        return luaL_error(L, "stack overflow");
    int base = lua_gettop(to);
    lua_rawgeti(to, LUA_REGISTRYINDEX, ref);
    for (int i = 1; i <= numArgs; i++)
        CopyValue(L, i, to, pCaller ? pCaller->m_id : 0, 0);
    if (lua_pcall(to, numArgs, LUA_MULTRET, 0) != 0)
    {
        std::string message = lua_tostring(to, -1) ? lua_tostring(to, -1) : "error in the exported function";
        lua_settop(to, base);
        return luaL_error(L, "%s", message.c_str());
    }
    int numResults = lua_gettop(to) - base;
    if (!lua_checkstack(L, numResults + 4))
    {
        lua_settop(to, base);
        return luaL_error(L, "stack overflow");
    }
    for (int i = 1; i <= numResults; i++)
        CopyValue(to, base + i, L, scriptId, 0);
    lua_settop(to, base);
    return numResults;
}

// the value at index of from pushed onto to: tables deep, functions as proxies, the scripts by id. The tables copied
// so far are in the table at to's top-1 (made by the first call)
static void CopyValueRec(lua_State* from, int index, lua_State* to, int32_t fromScriptId, int depth, int cache)
{
    if (index < 0)
        index = lua_gettop(from) + index + 1;
    switch (lua_type(from, index))
    {
        case LUA_TBOOLEAN:
            lua_pushboolean(to, lua_toboolean(from, index));
            break;
        case LUA_TNUMBER:
            lua_pushnumber(to, lua_tonumber(from, index));
            break;
        case LUA_TSTRING:
        {
            size_t length;
            const char* s = lua_tolstring(from, index, &length);
            lua_pushlstring(to, s, length);
            break;
        }
        case LUA_TLIGHTUSERDATA:
            lua_pushlightuserdata(to, lua_touserdata(from, index));
            break;
        case LUA_TUSERDATA:
            if (int32_t* pId = ToLuaScriptId(from, index))
                PushLuaScript(to, CMoonLoader::GetScriptById(*pId));
            else
                lua_pushnil(to);
            break;
        case LUA_TFUNCTION:
        {
            // the same function's ref is reused
            lua_getfield(from, LUA_REGISTRYINDEX, EXPORT_REFS_KEY);
            if (!lua_istable(from, -1))
            {
                lua_pop(from, 1);
                lua_newtable(from);
                lua_pushvalue(from, -1);
                lua_setfield(from, LUA_REGISTRYINDEX, EXPORT_REFS_KEY);
            }
            lua_pushvalue(from, index);
            lua_rawget(from, -2);
            int ref;
            if (lua_isnumber(from, -1))
                ref = (int)lua_tointeger(from, -1);
            else
            {
                lua_pushvalue(from, index);
                ref = luaL_ref(from, LUA_REGISTRYINDEX);
                lua_pushvalue(from, index);
                lua_pushinteger(from, ref);
                lua_rawset(from, -4);
            }
            lua_pop(from, 2);
            lua_pushinteger(to, fromScriptId);
            lua_pushinteger(to, ref);
            lua_pushcclosure(to, ExportedFunctionProxy, 2);
            break;
        }
        case LUA_TTABLE:
        {
            if (depth >= MAX_COPY_DEPTH || !lua_checkstack(to, 6) || !lua_checkstack(from, 6))
            {
                lua_pushnil(to);
                break;
            }
            lua_pushlightuserdata(to, (void*)lua_topointer(from, index));
            lua_rawget(to, cache);
            if (lua_istable(to, -1))
                break;
            lua_pop(to, 1);

            lua_newtable(to);
            lua_pushlightuserdata(to, (void*)lua_topointer(from, index));
            lua_pushvalue(to, -2);
            lua_rawset(to, cache);
            int table = lua_gettop(from) + 1;
            lua_pushvalue(from, index);
            lua_pushnil(from);
            while (lua_next(from, table))
            {
                CopyValueRec(from, -2, to, fromScriptId, depth + 1, cache);
                CopyValueRec(from, -1, to, fromScriptId, depth + 1, cache);
                if (lua_isnil(to, -2) || lua_isnil(to, -1))
                    lua_pop(to, 2);
                else
                    lua_rawset(to, -3);
                lua_pop(from, 1);
            }
            if (lua_getmetatable(from, table))
            {
                CopyValueRec(from, -1, to, fromScriptId, depth + 1, cache);
                if (lua_istable(to, -1))
                    lua_setmetatable(to, -2);
                else
                    lua_pop(to, 1);
                lua_pop(from, 1);
            }
            lua_pop(from, 1);
            break;
        }
        default:
            lua_pushnil(to);
            break;
    }
}

static void CopyValue(lua_State* from, int index, lua_State* to, int32_t fromScriptId, int depth)
{
    if (index < 0)
        index = lua_gettop(from) + index + 1;
    lua_newtable(to);
    int cache = lua_gettop(to);
    CopyValueRec(from, index, to, fromScriptId, depth, cache);
    lua_remove(to, cache);
}

// copied once per importer, the copy's kept by the exporter's id
static void PushExports(lua_State* L, CLuaScript* pScript)
{
    if (CLuaScript::FromState(L) == pScript)
    {
        lua_getglobal(L, "EXPORTS");
        return;
    }
    lua_getfield(L, LUA_REGISTRYINDEX, IMPORTS_KEY);
    if (!lua_istable(L, -1))
    {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, IMPORTS_KEY);
    }
    lua_rawgeti(L, -1, pScript->m_id);
    if (!lua_isnil(L, -1))
    {
        lua_remove(L, -2);
        return;
    }
    lua_pop(L, 1);
    lua_State* from = pScript->GetCallState();
    lua_getglobal(from, "EXPORTS");
    if (!lua_istable(from, -1) && !lua_isuserdata(from, -1))
    {
        lua_pop(from, 1);
        lua_pop(L, 1);
        lua_pushnil(L);
        return;
    }
    CopyValue(from, lua_gettop(from), L, pScript->m_id, 0);
    lua_pop(from, 1);
    lua_pushvalue(L, -1);
    lua_rawseti(L, -3, pScript->m_id);
    lua_remove(L, -2);
}

static int import(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    std::string path;
    if (!CMoonLoader::FindScriptFile(name, path))
        return luaL_error(L, "import '%s' not found.", name);
    CLuaScript* pScript = CMoonLoader::LoadScript(name);
    if (!pScript)
        return luaL_error(L, "import '%s' cannot be loaded.", name);
    PushExports(L, pScript);
    return 1;
}

// ---- lua_thread ----

struct SLuaThreadHandle
{
    std::shared_ptr<CLuaThread> thread;
};

static SLuaThreadHandle* CheckThread(lua_State* L, int index)
{
    return (SLuaThreadHandle*)luaL_checkudata(L, index, LUA_THREAD_META);
}

static void PushThread(lua_State* L, const std::shared_ptr<CLuaThread>& thread)
{
    void* p = lua_newuserdata(L, sizeof(SLuaThreadHandle));
    new (p) SLuaThreadHandle{thread};
    luaL_getmetatable(L, LUA_THREAD_META);
    lua_setmetatable(L, -2);
}

static int lua_thread_create(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    CLuaScript* pScript = GetScript(L);
    // the handle's pushed before the thread runs: the args stay on top
    std::shared_ptr<CLuaThread> thread = pScript->CreateThread(L, 1, 0, true);
    PushThread(L, thread);
    lua_insert(L, 2);
    pScript->RunThread(thread, L, lua_gettop(L) - 2);
    lua_settop(L, 2);
    return 1;
}

static int lua_thread_create_suspended(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    CLuaScript* pScript = GetScript(L);
    PushThread(L, pScript->CreateThread(L, 1, 0, true));
    return 1;
}

static int LuaThread_run(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    GetScript(L)->RunThread(pHandle->thread, L, lua_gettop(L) - 1);
    return 0;
}

static int LuaThread_terminate(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    CLuaThread& thread = *pHandle->thread;
    GetScript(L)->TerminateThread(thread);
    // its own code: it stops right here
    if (thread.m_bKilled && thread.m_pCoroutine == L)
        return lua_yield(L, 0);
    return 0;
}

static int LuaThread_status(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    CLuaThread& thread = *pHandle->thread;
    if (thread.m_status == CLuaThread::DEAD || !thread.m_pCoroutine)
        lua_pushliteral(L, "dead");
    else if (GetScript(L)->IsThreadRunningNow(thread))
        lua_pushliteral(L, "running");
    else if (!thread.m_bStarted)
        lua_pushliteral(L, "suspended");
    else
        lua_pushliteral(L, "yielded");
    return 1;
}

static int LuaThread_index(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "dead") == 0)
        lua_pushboolean(L, pHandle->thread->m_status == CLuaThread::DEAD || !pHandle->thread->m_pCoroutine);
    else if (strcmp(key, "work_in_pause") == 0)
        lua_pushboolean(L, pHandle->thread->m_bWorkInPause);
    else if (strcmp(key, "run") == 0)
        lua_pushcfunction(L, LuaThread_run);
    else if (strcmp(key, "terminate") == 0)
        lua_pushcfunction(L, LuaThread_terminate);
    else if (strcmp(key, "status") == 0)
        lua_pushcfunction(L, LuaThread_status);
    else
        lua_pushnil(L);
    return 1;
}

static int LuaThread_newindex(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "work_in_pause") == 0)
        pHandle->thread->m_bWorkInPause = lua_toboolean(L, 3) != 0;
    else
        return luaL_error(L, "cannot set '%s' of LuaThread", key);
    return 0;
}

static int LuaThread_gc(lua_State* L)
{
    SLuaThreadHandle* pHandle = CheckThread(L, 1);
    CLuaScript* pScript = CLuaScript::FromState(L);
    // a running thread doesn't need its function any more, only run() does
    if (pScript && !pScript->m_bClosing && pHandle->thread->m_functionRef != LUA_NOREF)
        luaL_unref(L, LUA_REGISTRYINDEX, pHandle->thread->m_functionRef);
    pHandle->thread->m_functionRef = LUA_NOREF;
    pHandle->~SLuaThreadHandle();
    return 0;
}

static int LuaThread_eq(lua_State* L)
{
    SLuaThreadHandle* a = (SLuaThreadHandle*)lua_touserdata(L, 1);
    SLuaThreadHandle* b = (SLuaThreadHandle*)lua_touserdata(L, 2);
    lua_pushboolean(L, a && b && a->thread == b->thread);
    return 1;
}

// ---- events ----

static int addEventHandler(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    if (!CMoonLoader::IsEventName(name) || strcmp(name, "main") == 0)
        return luaL_error(L, "bad argument #1 to 'addEventHandler' (invalid event name)");
    if (!lua_isfunction(L, 2))
        return luaL_error(L, "bad argument #2 to 'addEventHandler' (function expected)");
    GetScript(L)->AddEventHandler(L, name, 2);
    return 0;
}

// ---- the loader, the game ----

static int getMoonloaderVersion(lua_State* L)
{
    lua_pushinteger(L, MOONLOADER_VERSION);
    return 1;
}

static int reloadScripts(lua_State* L)
{
    CMoonLoader::RequestReload();
    return 0;
}

static int localClock(lua_State* L)
{
    static const auto start = std::chrono::steady_clock::now();
    lua_pushnumber(L, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    return 1;
}

static int gameClock(lua_State* L)
{
    lua_pushnumber(L, CMoonLoader::GetClock(false) / 1000.0);
    return 1;
}

static int isGamePaused(lua_State* L)
{
    lua_pushboolean(L, CMoonLoader::IsGamePaused());
    return 1;
}

static int isPauseMenuActive(lua_State* L)
{
    lua_pushboolean(L, g_resamp->IsMenuOpen());
    return 1;
}

static int isSampLoaded(lua_State* L)
{
    lua_pushboolean(L, true);
    return 1;
}

// sampfuncs' natives are the plugin's opcodes, built in
static int isSampfuncsLoaded(lua_State* L)
{
    lua_pushboolean(L, true);
    return 1;
}

// cleo's opcodes are built in too
static int isCleoLoaded(lua_State* L)
{
    lua_pushboolean(L, true);
    return 1;
}

static int isOpcodesAvailable(lua_State* L)
{
    lua_pushboolean(L, true);
    return 1;
}

static int representFloatAsInt(lua_State* L)
{
    float f = (float)luaL_checknumber(L, 1);
    int32_t i;
    memcpy(&i, &f, sizeof(i));
    lua_pushinteger(L, i);
    return 1;
}

static int representIntAsFloat(lua_State* L)
{
    int32_t i = (int32_t)(int64_t)luaL_checknumber(L, 1);
    float f;
    memcpy(&f, &i, sizeof(f));
    lua_pushnumber(L, f);
    return 1;
}

// ---- files ----

static int getWorkingDirectory(lua_State* L)
{
    lua_pushstring(L, CMoonLoader::GetDirectory());
    return 1;
}

static int getGameDirectory(lua_State* L)
{
    lua_pushstring(L, CMoonLoader::GetGameDirectory());
    return 1;
}

static int doesFileExist(lua_State* L)
{
    lua_pushboolean(L, g_resamp->GetFiles()->GetPathType(luaL_checkstring(L, 1)) == RESAMP_PATH_FILE);
    return 1;
}

static int doesDirectoryExist(lua_State* L)
{
    lua_pushboolean(L, g_resamp->GetFiles()->GetPathType(luaL_checkstring(L, 1)) == RESAMP_PATH_DIRECTORY);
    return 1;
}

// every folder of the path made, like SHCreateDirectoryEx
static int createDirectory(lua_State* L)
{
    std::string path = luaL_checkstring(L, 1);
    for (size_t i = 1; i <= path.size(); i++)
    {
        if (i < path.size() && path[i] != '\\' && path[i] != '/')
            continue;
        std::string part = path.substr(0, i);
        if (g_resamp->GetFiles()->GetPathType(part.c_str()) == RESAMP_PATH_NONE)
            g_resamp->GetFiles()->MakeDirectory(part.c_str());
    }
    lua_pushboolean(L, g_resamp->GetFiles()->GetPathType(path.c_str()) == RESAMP_PATH_DIRECTORY);
    return 1;
}

struct SFileSearch
{
    void* directory;
    char pattern[GAME_MAX_PATH];
};

// FindFirstFile's mask: * and ?, the case ignored
static bool MatchMask(const char* mask, const char* name)
{
    for (;;)
    {
        if (*mask == '*')
        {
            while (*mask == '*')
                mask++;
            if (!*mask)
                return true;
            for (; *name; name++)
                if (MatchMask(mask, name))
                    return true;
            return false;
        }
        if (!*name)
            return !*mask;
        if (*mask != '?' && tolower((unsigned char)*mask) != tolower((unsigned char)*name))
            return false;
        mask++;
        name++;
    }
}

static bool NextMatch(SFileSearch* pSearch, std::string& name)
{
    char entry[GAME_MAX_PATH];
    while (pSearch->directory && g_resamp->GetFiles()->ReadDirectory(pSearch->directory, entry, sizeof(entry), nullptr))
    {
        if (MatchMask(pSearch->pattern, entry))
        {
            name = entry;
            return true;
        }
    }
    return false;
}

static void CloseSearch(SFileSearch* pSearch)
{
    if (pSearch->directory)
        g_resamp->GetFiles()->CloseDirectory(pSearch->directory);
    pSearch->directory = nullptr;
}

static int findFirstFile(lua_State* L)
{
    std::string mask = luaL_checkstring(L, 1);
    size_t separator = mask.find_last_of("\\/");
    std::string folder = separator == std::string::npos ? std::string(".") : mask.substr(0, separator);
    std::string pattern = separator == std::string::npos ? mask : mask.substr(separator + 1);
    if (folder.empty())
        folder = PATH_SEPARATOR_STRING;

    SFileSearch* pSearch = (SFileSearch*)lua_newuserdata(L, sizeof(SFileSearch));
    pSearch->directory = g_resamp->GetFiles()->OpenDirectory(folder.c_str());
    snprintf(pSearch->pattern, sizeof(pSearch->pattern), "%s", pattern.c_str());
    luaL_getmetatable(L, FILE_SEARCH_META);
    lua_setmetatable(L, -2);

    std::string name;
    if (!NextMatch(pSearch, name))
    {
        CloseSearch(pSearch);
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, name.c_str());
    return 2;
}

static int findNextFile(lua_State* L)
{
    SFileSearch* pSearch = (SFileSearch*)luaL_checkudata(L, 1, FILE_SEARCH_META);
    std::string name;
    if (!NextMatch(pSearch, name))
        return 0;
    lua_pushstring(L, name.c_str());
    return 1;
}

static int findClose(lua_State* L)
{
    CloseSearch((SFileSearch*)luaL_checkudata(L, 1, FILE_SEARCH_META));
    return 0;
}

// ---- registration ----

void RegisterCoreNatives(lua_State* L)
{
    static const luaL_Reg globals[] = {
        {"script_name", script_name},
        {"script_description", script_description},
        {"script_version", script_version},
        {"script_version_number", script_version_number},
        {"script_author", script_author},
        {"script_authors", script_authors},
        {"script_dependencies", script_dependencies},
        {"script_properties", script_properties},
        {"script_url", script_url},
        {"script_moonloader", script_moonloader},
        {"print", print},
        {"thisScript", thisScript},
        {"import", import},
        {"addEventHandler", addEventHandler},
        {"getMoonloaderVersion", getMoonloaderVersion},
        {"reloadScripts", reloadScripts},
        {"localClock", localClock},
        {"gameClock", gameClock},
        {"isGamePaused", isGamePaused},
        {"isPauseMenuActive", isPauseMenuActive},
        {"isSampLoaded", isSampLoaded},
        {"isSampfuncsLoaded", isSampfuncsLoaded},
        {"isCleoLoaded", isCleoLoaded},
        {"isOpcodesAvailable", isOpcodesAvailable},
        {"representFloatAsInt", representFloatAsInt},
        {"representIntAsFloat", representIntAsFloat},
        {"getWorkingDirectory", getWorkingDirectory},
        {"getGameDirectory", getGameDirectory},
        {"doesFileExist", doesFileExist},
        {"doesDirectoryExist", doesDirectoryExist},
        {"createDirectory", createDirectory},
        {"findFirstFile", findFirstFile},
        {"findNextFile", findNextFile},
        {"findClose", findClose},
    };
    for (const luaL_Reg& reg : globals)
    {
        lua_pushcfunction(L, reg.func);
        lua_setglobal(L, reg.name);
    }

    luaL_newmetatable(L, LUA_SCRIPT_META);
    lua_pushcfunction(L, LuaScript_index);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, LuaScript_eq);
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, LuaScript_tostring);
    lua_setfield(L, -2, "__tostring");
    lua_pop(L, 1);

    luaL_newmetatable(L, LUA_THREAD_META);
    lua_pushcfunction(L, LuaThread_index);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, LuaThread_newindex);
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, LuaThread_gc);
    lua_setfield(L, -2, "__gc");
    lua_pushcfunction(L, LuaThread_eq);
    lua_setfield(L, -2, "__eq");
    lua_pop(L, 1);

    luaL_newmetatable(L, FILE_SEARCH_META);
    lua_pushcfunction(L, findClose);
    lua_setfield(L, -2, "__gc");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, script_load);
    lua_setfield(L, -2, "load");
    lua_pushcfunction(L, script_find);
    lua_setfield(L, -2, "find");
    lua_pushcfunction(L, script_list);
    lua_setfield(L, -2, "list");
    lua_pushcfunction(L, script_get);
    lua_setfield(L, -2, "get");
    PushLuaScript(L, CLuaScript::FromState(L));
    lua_setfield(L, -2, "this");
    lua_setglobal(L, "script");

    lua_newtable(L);
    lua_pushcfunction(L, lua_thread_create);
    lua_setfield(L, -2, "create");
    lua_pushcfunction(L, lua_thread_create_suspended);
    lua_setfield(L, -2, "create_suspended");
    lua_setglobal(L, "lua_thread");
}
