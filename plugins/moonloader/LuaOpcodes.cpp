// the natives over script commands: each runs its command through the interpreter, as the original does
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <unordered_map>

#include <algorithm>
#include <string.h>
#include <vector>

// its thread takes the locals' values
#define COMMAND_START_NEW_STREAMED_SCRIPT 0x0913

struct SScriptNative
{
    const char* name;
    uint16 command;
    const char* slots;
    const char* order;
    bool bCondition;
};

static const SScriptNative s_aNatives[] = {
#include "ScriptNatives.inc"
};

// each lua script's own thread for the commands
static std::unordered_map<int32_t, IScriptThread*> ms_threads;

static IScriptThread* GetThread(CLuaScript* pScript)
{
    IScriptThread*& pThread = ms_threads[pScript->m_id];
    if (!pThread)
        pThread = g_resamp->GetScripts()->CreateThread(pScript->m_name.c_str());
    return pThread;
}

void ReleaseOpcodeThread(CLuaScript* pScript)
{
    auto it = ms_threads.find(pScript->m_id);
    if (it == ms_threads.end())
        return;
    if (it->second)
        it->second->Release();
    ms_threads.erase(it);
}

// past 2^31 too: colours come as 0xAARRGGBB
static int32 ToInt(lua_State* L, int index)
{
    if (lua_isboolean(L, index))
        return lua_toboolean(L, index);
    return (int32)(int64)lua_tonumber(L, index);
}

// a call's own: its event handlers may make another meanwhile
struct SNativeCall
{
    ~SNativeCall()
    {
        for (uint32 address : allocations)
            g_resamp->GetScriptMemory()->Free(address);
    }

    uint32 Allocate(size_t size)
    {
        uint32 address = size <= UINT32_MAX ? g_resamp->GetScriptMemory()->Allocate((uint32)size) : 0;
        if (address)
            allocations.push_back(address);
        return address;
    }

    std::vector<ReSAMPArg> args;
    // the copies and buffers it hands out by address
    std::vector<uint32> allocations;
};

static ReSAMPArg StringArg(const char* text, size_t length)
{
    ReSAMPArg arg = {RESAMP_ARG_STRING, (uint32)length, {0}};
    arg.s = text;
    return arg;
}

static void WriteInput(lua_State* L, SNativeCall& call, char type, int index)
{
    switch (type)
    {
        case 'i':
            call.args.push_back(ReSAMPArg::Int(ToInt(L, index)));
            break;
        case 'b':
            call.args.push_back(ReSAMPArg::Int(ToInt(L, index) != 0));
            break;
        case 'f':
            call.args.push_back(ReSAMPArg::Float((float)lua_tonumber(L, index)));
            break;
        case 's':
        {
            const char* text = lua_tostring(L, index);
            ReSAMPArg arg = ReSAMPArg::Label(text ? text : "");
            // up to 15 characters, the rest is cut
            arg.size = std::min(arg.size, 15u);
            call.args.push_back(arg);
            break;
        }
        case 'S':
        {
            size_t length = 0;
            const char* text = lua_tolstring(L, index, &length);
            call.args.push_back(StringArg(text ? text : "", length));
            break;
        }
        // by address, as the original passes its pointer
        case 'p':
        {
            size_t length = 0;
            const char* text = lua_tolstring(L, index, &length);
            uint32 address = call.Allocate(length + 1);
            void* p = address ? g_resamp->GetScriptMemory()->GetPointer(address, (uint32)length + 1, true) : nullptr;
            if (p && text)
                memcpy(p, text, length);
            call.args.push_back(ReSAMPArg::Int((int32)address));
            break;
        }
        case 'g':
        {
            ReSAMPArg arg = ReSAMPArg::Global(0);
            arg.i = (uint16)ToInt(L, index);
            call.args.push_back(arg);
            break;
        }
    }
}

// a value of any type: whole numbers as ints, the rest as floats
static void WriteAny(lua_State* L, SNativeCall& call, int index)
{
    switch (lua_type(L, index))
    {
        case LUA_TNUMBER:
        {
            lua_Number value = lua_tonumber(L, index);
            WriteInput(L, call, value == (lua_Number)(int64)value ? 'i' : 'f', index);
            break;
        }
        case LUA_TBOOLEAN:
            WriteInput(L, call, 'b', index);
            break;
        case LUA_TSTRING:
            WriteInput(L, call, 'S', index);
            break;
        default:
            call.args.push_back(ReSAMPArg::Int(0));
            break;
    }
}

// a string in the scripts' memory, "" if nothing's there
static void PushString(lua_State* L, uint32 address)
{
    uint32 available = g_resamp->GetScriptMemory()->GetSize(address);
    const char* p = available ? (const char*)g_resamp->GetScriptMemory()->GetPointer(address, 1, false) : nullptr;
    lua_pushlstring(L, p ? p : "", p ? strnlen(p, available) : 0);
}

union UResult
{
    int32 i;
    float f;
    char label[12];
};

// -1 if the command failed, its error's raised once the call's own is gone
static int RunNative(lua_State* L, const SScriptNative* pNative, IScriptThread* pThread)
{
    const char* slots = pNative->slots;
    SNativeCall call;
    // the outputs' places, a slot has one at most
    std::vector<UResult> results(strlen(slots));
    uint32 aBuffers[8] = {};
    int numBuffers = 0;
    int input = 0;
    for (int i = 0; slots[i]; i++)
    {
        switch (slots[i])
        {
            case 'i':
            case 'b':
            case 'f':
            case 's':
            case 'S':
            case 'p':
            case 'g':
            {
                int index = pNative->order[0] ? pNative->order[input] - '0' : input + 1;
                input++;
                WriteInput(L, call, slots[i], index);
                break;
            }
            case 'a':
            case 't':
            {
                int index = pNative->order[0] ? pNative->order[input] - '0' : input + 1;
                input++;
                if (slots[i] == 'a')
                {
                    WriteAny(L, call, index);
                    break;
                }
                // a table's values as the new thread's locals
                if (lua_istable(L, index))
                {
                    lua_pushnil(L);
                    while (lua_next(L, index))
                    {
                        WriteAny(L, call, lua_gettop(L));
                        lua_pop(L, 1);
                    }
                }
                call.args.push_back(ReSAMPArg::End());
                break;
            }
            case 'l':
                call.args.push_back(ReSAMPArg::Int((int32)lua_objlen(L, input)));
                break;
            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9':
                call.args.push_back(ReSAMPArg::Int(slots[i] - '0'));
                break;
            case 'm':
                call.args.push_back(ReSAMPArg::Int(-1));
                break;
            case 'e':
                call.args.push_back(ReSAMPArg::End());
                break;
            case 'z':
            {
                // a size after it is the buffer's
                size_t size = 4096;
                if (slots[i + 1] == 'i')
                    size = std::max(size, (size_t)std::max(ToInt(L, input + 1), 0) + 1);
                aBuffers[numBuffers] = call.Allocate(size);
                call.args.push_back(ReSAMPArg::Int((int32)aBuffers[numBuffers++]));
                break;
            }
            case 'L':
                call.args.push_back(ReSAMPArg::OutLabel(results[i].label, sizeof(results[i].label)));
                break;
            default:
                call.args.push_back(ReSAMPArg::Out(&results[i].i));
                break;
        }
    }
    if (pNative->command == COMMAND_START_NEW_STREAMED_SCRIPT)
        call.args.push_back(ReSAMPArg::End());
    eReSAMPCall result = pThread->Call(pNative->command, call.args.data(), (uint32)call.args.size());
    if (result == RESAMP_CALL_FAILED)
        return -1;

    int numResults = 0;
    if (pNative->bCondition)
    {
        lua_pushboolean(L, result == RESAMP_CALL_TRUE);
        numResults++;
    }
    numBuffers = 0;
    for (int i = 0; slots[i]; i++)
    {
        switch (slots[i])
        {
            case 'I':
                lua_pushinteger(L, results[i].i);
                break;
            case 'U':
                lua_pushnumber(L, (uint32)results[i].i);
                break;
            case 'F':
                lua_pushnumber(L, results[i].f);
                break;
            case 'B':
                lua_pushboolean(L, results[i].i != 0);
                break;
            case 'Z':
                PushString(L, (uint32)results[i].i);
                break;
            case 'z':
                PushString(L, aBuffers[numBuffers++]);
                break;
            case 'L':
                lua_pushstring(L, results[i].label);
                break;
            default:
                continue;
        }
        numResults++;
    }
    return numResults;
}

static int CallNative(lua_State* L)
{
    const SScriptNative* pNative = (const SScriptNative*)lua_touserdata(L, lua_upvalueindex(1));
    CLuaScript* pScript = CLuaScript::FromState(L);
    IScriptThread* pThread = pScript ? GetThread(pScript) : nullptr;
    if (!pThread)
        return 0;
    int numResults = RunNative(L, pNative, pThread);
    if (numResults < 0)
        return luaL_error(L, "opcode %04X failed (a bad handle?)", pNative->command);
    return numResults;
}

void RegisterOpcodeNatives(lua_State* L)
{
    for (const SScriptNative& native : s_aNatives)
    {
        lua_pushlightuserdata(L, (void*)&native);
        lua_pushcclosure(L, CallNative, 1);
        lua_setglobal(L, native.name);
    }
}
