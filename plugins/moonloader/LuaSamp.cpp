// the samp natives that need lua: the scripts' chat and console commands, the raknet events
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <Core/_stl_extensions.h>

#include <string.h>
#include <string>
#include <vector>

struct SLuaCommand
{
    std::string name; // the chat's lowercase in the server's charset, the console's utf-8
    CLuaScript* pScript;
    int functionRef;
};

static std::vector<SLuaCommand> ms_chatCommands;
static std::vector<SLuaCommand> ms_consoleCommands;

static std::string ToUtf8(const char* text)
{
    std::string utf8(strlen(text) * 4 + 1, '\0');
    g_resamp->GetText()->ToUtf8(text, &utf8[0], (uint32)utf8.size());
    return utf8.c_str();
}

static std::string FromUtf8(const char* text)
{
    std::string server(strlen(text) + 1, '\0');
    g_resamp->GetText()->FromUtf8(text, &server[0], (uint32)server.size());
    return server.c_str();
}

// the command's function in a lua_thread of its own, so it can wait, with the params
static void RunCommand(const SLuaCommand& command, const char* params)
{
    if (!command.pScript->IsAlive())
        return;
    lua_State* L = command.pScript->GetCallState();
    lua_rawgeti(L, LUA_REGISTRYINDEX, command.functionRef);
    lua_pushstring(L, params);
    command.pScript->CreateThread(L, lua_gettop(L) - 1, 1, false);
    lua_pop(L, 1);
}

static void RESAMP_CALL OnChatCommand(void* pOwner, const char* name, const char* params)
{
    for (const SLuaCommand& command : ms_chatCommands)
    {
        if (command.pScript == pOwner && command.name == name)
        {
            RunCommand(command, params);
            return;
        }
    }
}

static void RESAMP_CALL OnConsoleCommand(void*, const char* name, const char* params)
{
    for (const SLuaCommand& command : ms_consoleCommands)
    {
        if (command.name == name)
        {
            RunCommand(command, FromUtf8(params).c_str());
            return;
        }
    }
}

static int Register(lua_State* L, std::vector<SLuaCommand>& commands, const std::string& name, bool bChat)
{
    luaL_checktype(L, 2, LUA_TFUNCTION);
    CLuaScript* pScript = CLuaScript::FromState(L);
    bool bResult = pScript && !name.empty();
    if (bResult)
    {
        if (bChat)
            bResult = g_resamp->GetSamp()->AddChatCommand(name.c_str(), pScript, OnChatCommand);
        else
            bResult = name.find(' ') == std::string::npos && g_resamp->GetConsole()->AddCommand(name.c_str(), "", OnConsoleCommand, nullptr);
    }
    if (bResult)
    {
        lua_pushvalue(L, 2);
        commands.push_back({name, pScript, luaL_ref(L, LUA_REGISTRYINDEX)});
    }
    lua_pushboolean(L, bResult);
    return 1;
}

static int Unregister(lua_State* L, std::vector<SLuaCommand>& commands, const std::string& name, bool bChat)
{
    CLuaScript* pScript = CLuaScript::FromState(L);
    for (size_t i = 0; i < commands.size(); i++)
    {
        if (commands[i].pScript == pScript && commands[i].name == name)
        {
            if (bChat)
                g_resamp->GetSamp()->RemoveChatCommand(name.c_str(), pScript);
            else
                g_resamp->GetConsole()->RemoveCommand(name.c_str());
            luaL_unref(L, LUA_REGISTRYINDEX, commands[i].functionRef);
            commands.erase(commands.begin() + i);
            lua_pushboolean(L, true);
            return 1;
        }
    }
    lua_pushboolean(L, false);
    return 1;
}

static int sampRegisterChatCommand(lua_State* L)
{
    return Register(L, ms_chatCommands, ToLower(luaL_checkstring(L, 1)), true);
}

static int sampUnregisterChatCommand(lua_State* L)
{
    return Unregister(L, ms_chatCommands, ToLower(luaL_checkstring(L, 1)), true);
}

static int sampfuncsRegisterConsoleCommand(lua_State* L)
{
    return Register(L, ms_consoleCommands, ToUtf8(luaL_checkstring(L, 1)), false);
}

static int sampfuncsUnregisterConsoleCommand(lua_State* L)
{
    return Unregister(L, ms_consoleCommands, ToUtf8(luaL_checkstring(L, 1)), false);
}

// samp.events passes its ffi buffers: an address in the scripts' memory, else the process'
static int raknetBitStreamReadBuffer(lua_State* L)
{
    uint32 bitStream = (uint32)luaL_checknumber(L, 1);
    int size = (int)luaL_checkinteger(L, 3);
    uint8* pBuffer = size > 0 ? MemoryPointer(L, 2, size, true) : nullptr;
    bool bResult = pBuffer && g_resamp->GetSamp()->ReadBitStream(bitStream, pBuffer, size);
    lua_pushboolean(L, bResult);
    return 1;
}

static int raknetBitStreamWriteBuffer(lua_State* L)
{
    uint32 bitStream = (uint32)luaL_checknumber(L, 1);
    int size = (int)luaL_checkinteger(L, 3);
    uint8* pBuffer = size > 0 ? MemoryPointer(L, 2, size, false) : nullptr;
    bool bResult = pBuffer && g_resamp->GetSamp()->WriteBitStream(bitStream, pBuffer, size);
    lua_pushboolean(L, bResult);
    return 1;
}

// samp.events casts it with ffi: the data itself, not a mapping in the scripts' memory
static int raknetBitStreamGetDataPtr(lua_State* L)
{
    uint32 bitStream = (uint32)luaL_checknumber(L, 1);
    lua_pushnumber(L, (lua_Number)(uintptr_t)g_resamp->GetSamp()->GetBitStreamData(bitStream));
    return 1;
}

// ---- the raknet events ----

static int PushRakEventArgs(lua_State* L, void* user)
{
    const ReSAMPNetMessage* pMessage = (const ReSAMPNetMessage*)user;
    // each handler reads it from the start
    g_resamp->GetSamp()->ResetBitStream(pMessage->bitStream);
    lua_pushinteger(L, pMessage->id);
    lua_pushinteger(L, pMessage->bitStream);
    if (pMessage->type == RESAMP_NET_RECEIVE_RPC || pMessage->type == RESAMP_NET_RECEIVE_PACKET)
        return 2;
    lua_pushinteger(L, pMessage->priority);
    lua_pushinteger(L, pMessage->reliability);
    lua_pushinteger(L, pMessage->orderingChannel);
    if (pMessage->type == RESAMP_NET_SEND_PACKET)
        return 5;
    lua_pushboolean(L, pMessage->shiftTimestamp);
    return 6;
}

// false drops it
static bool TakeRakEventResult(lua_State* L, int numResults, void* user)
{
    return numResults < 1 || !lua_isboolean(L, -numResults) || lua_toboolean(L, -numResults);
}

bool CMoonLoader::NetMessage(ReSAMPNetMessage& message)
{
    // in eReSAMPNet's order
    static const char* const names[] = {"onSendRpc", "onSendPacket", "onReceiveRpc", "onReceivePacket"};
    return DispatchEvent(names[message.type], PushRakEventArgs, (void*)&message, TakeRakEventResult, nullptr);
}

void RegisterSampNatives(lua_State* L)
{
    static const luaL_Reg natives[] = {
        {"raknetBitStreamReadBuffer", raknetBitStreamReadBuffer},
        {"raknetBitStreamWriteBuffer", raknetBitStreamWriteBuffer},
        {"raknetBitStreamGetDataPtr", raknetBitStreamGetDataPtr},
        {"sampRegisterChatCommand", sampRegisterChatCommand},
        {"sampUnregisterChatCommand", sampUnregisterChatCommand},
        {"sampfuncsRegisterConsoleCommand", sampfuncsRegisterConsoleCommand},
        {"sampfuncsUnregisterConsoleCommand", sampfuncsUnregisterConsoleCommand},
    };
    for (const luaL_Reg& reg : natives)
        lua_register(L, reg.name, reg.func);
}

// its state's closed, the refs went with it
void ReleaseSampNatives(CLuaScript* pScript)
{
    g_resamp->GetSamp()->RemoveChatCommands(pScript);
    for (size_t i = 0; i < ms_chatCommands.size();)
    {
        if (ms_chatCommands[i].pScript == pScript)
            ms_chatCommands.erase(ms_chatCommands.begin() + i);
        else
            i++;
    }
    for (size_t i = 0; i < ms_consoleCommands.size();)
    {
        if (ms_consoleCommands[i].pScript == pScript)
        {
            g_resamp->GetConsole()->RemoveCommand(ms_consoleCommands[i].name.c_str());
            ms_consoleCommands.erase(ms_consoleCommands.begin() + i);
        }
        else
            i++;
    }
}
