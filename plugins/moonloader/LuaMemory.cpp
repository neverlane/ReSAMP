// the memory natives: the scripts' memory as cleo maps it (its globals, allocations, the entities' stand-in
// pointers). The game's own memory isn't there
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <type_traits>
#include <unordered_set>

#include <algorithm>
#include <string.h>
#include <string>

static int32* GlobalVariable(lua_State* L)
{
    static int32 s_past;
    int32* pVariable = g_resamp->GetScripts()->GetGlobal((uint32)(luaL_checkinteger(L, 1) & 0xffff));
    if (pVariable)
        return pVariable;
    s_past = 0;
    return &s_past;
}

static int getGameGlobal(lua_State* L)
{
    lua_pushinteger(L, *GlobalVariable(L));
    return 1;
}

static int setGameGlobal(lua_State* L)
{
    *GlobalVariable(L) = (int32)(int64)luaL_checknumber(L, 2);
    return 0;
}

static int getGameGlobalFloat(lua_State* L)
{
    lua_pushnumber(L, *(float*)GlobalVariable(L));
    return 1;
}

static int setGameGlobalFloat(lua_State* L)
{
    *(float*)GlobalVariable(L) = (float)luaL_checknumber(L, 2);
    return 0;
}

static int getGameGlobalPtr(lua_State* L)
{
    lua_pushnumber(L, g_resamp->GetScriptMemory()->GetAddress(GlobalVariable(L)));
    return 1;
}

static uint32 StructAddress(lua_State* L)
{
    return (uint32)(int64)luaL_checknumber(L, 1) + (uint32)(int64)luaL_checknumber(L, 2);
}

// up to 4 bytes, the unprotect argument means nothing here
static int getStructElement(lua_State* L)
{
    int32 size = (int32)luaL_checkinteger(L, 3);
    lua_pushinteger(L, size > 0 ? (int32)g_resamp->GetScriptMemory()->Read(StructAddress(L), std::min(size, 4)) : 0);
    return 1;
}

static int setStructElement(lua_State* L)
{
    int32 size = (int32)luaL_checkinteger(L, 3);
    uint32 value = (uint32)(int64)luaL_checknumber(L, 4);
    if (size > 0 && size <= 4)
        g_resamp->GetScriptMemory()->Write(StructAddress(L), size, value);
    // past 4 bytes the low one fills them, as cleo's write_memory
    else if (size > 4)
        if (void* p = g_resamp->GetScriptMemory()->GetPointer(StructAddress(L), size, true))
            memset(p, (uint8)value, size);
    return 0;
}

static int getStructFloatElement(lua_State* L)
{
    uint32 value = g_resamp->GetScriptMemory()->Read(StructAddress(L), 4);
    float result;
    memcpy(&result, &value, 4);
    lua_pushnumber(L, result);
    return 1;
}

static int setStructFloatElement(lua_State* L)
{
    float value = (float)luaL_checknumber(L, 3);
    uint32 bits;
    memcpy(&bits, &value, 4);
    g_resamp->GetScriptMemory()->Write(StructAddress(L), 4, bits);
    return 0;
}

// the game's and the system's code and modules aren't there: 0, told once
static int NotSupported(lua_State* L)
{
    static std::unordered_set<std::string> s_told;
    const char* name = lua_tostring(L, lua_upvalueindex(1));
    if (s_told.insert(name).second)
        CMoonLoader::Log(MOON_LOG_WARN, CLuaScript::FromState(L), "%s is not supported", name);
    lua_pushinteger(L, 0);
    return 1;
}

// ---- the memory library ----

// the scripts' memory at their addresses, past them a host pointer (ffi's, strptr's)
static uint8* PointerAt(uint64 address, size_t size, bool bWrite, size_t* pAvailable)
{
    IScriptMemory* pMemory = g_resamp->GetScriptMemory();
    if (pMemory->IsHostPointer(address))
    {
        if (pAvailable)
            *pAvailable = SIZE_MAX;
        return (uint8*)(uintptr_t)address;
    }
    // past 4 gb there are no blocks
    if (size > UINT32_MAX)
        return nullptr;
    if (pAvailable)
        *pAvailable = pMemory->GetSize((uint32)address);
    return (uint8*)pMemory->GetPointer((uint32)address, (uint32)size, bWrite);
}

static uint64 CheckAddress(lua_State* L, int index)
{
    return (uint64)(int64)luaL_checknumber(L, index);
}

uint8* MemoryPointer(lua_State* L, int index, size_t size, bool bWrite)
{
    return PointerAt(CheckAddress(L, index), size, bWrite, nullptr);
}

// the game's memory isn't there: reads give 0 and writes go nowhere
static int memoryRead(lua_State* L)
{
    lua_Integer size = luaL_checkinteger(L, 2);
    uint64 value = 0;
    if (size > 0 && size <= 8)
        if (uint8* p = MemoryPointer(L, 1, (size_t)size, false))
            memcpy(&value, p, (size_t)size);
    lua_pushnumber(L, (lua_Number)value);
    return 1;
}

static int memoryWrite(lua_State* L)
{
    uint64 value = (uint64)(int64)luaL_checknumber(L, 2);
    lua_Integer size = luaL_checkinteger(L, 3);
    if (size > 0 && size <= 8)
        if (uint8* p = MemoryPointer(L, 1, (size_t)size, true))
            memcpy(p, &value, (size_t)size);
    return 0;
}

template <typename T>
static int memoryGet(lua_State* L)
{
    T value = 0;
    if (uint8* p = MemoryPointer(L, 1, sizeof(T), false))
        memcpy(&value, p, sizeof(T));
    lua_pushnumber(L, (lua_Number)value);
    return 1;
}

template <typename T>
static int memorySet(lua_State* L)
{
    lua_Number number = luaL_checknumber(L, 2);
    T value;
    if constexpr (std::is_floating_point_v<T>)
        value = (T)number;
    else
        value = (T)(int64)number;
    if (uint8* p = MemoryPointer(L, 1, sizeof(T), true))
        memcpy(p, &value, sizeof(T));
    return 0;
}

// nothing's protected here, what's given back stands for read, write and execute
static int memoryProtect(lua_State* L)
{
    CheckAddress(L, 1);
    lua_pushinteger(L, 0x40);
    return 1;
}

static int memoryCopy(lua_State* L)
{
    size_t size = (size_t)luaL_checkinteger(L, 3);
    uint8* pDest = MemoryPointer(L, 1, size, true);
    uint8* pSrc = MemoryPointer(L, 2, size, false);
    if (size && pDest && pSrc)
        memmove(pDest, pSrc, size);
    return 0;
}

static int memoryFill(lua_State* L)
{
    int value = (int)luaL_checkinteger(L, 2);
    size_t size = (size_t)luaL_checkinteger(L, 3);
    if (uint8* p = size ? MemoryPointer(L, 1, size, true) : nullptr)
        memset(p, value, size);
    return 0;
}

static int memoryCompare(lua_State* L)
{
    size_t size = (size_t)luaL_checkinteger(L, 3);
    uint8* p1 = MemoryPointer(L, 1, size, false);
    uint8* p2 = MemoryPointer(L, 2, size, false);
    lua_pushboolean(L, p1 && p2 && memcmp(p1, p2, size) == 0);
    return 1;
}

// size bytes, or up to the terminator without one
static int memoryToString(lua_State* L)
{
    size_t size = (size_t)luaL_optinteger(L, 2, 0);
    size_t available = 0;
    uint8* p = PointerAt(CheckAddress(L, 1), size ? size : 1, false, &available);
    if (!p)
        lua_pushliteral(L, "");
    else if (size)
        lua_pushlstring(L, (const char*)p, size);
    else
        lua_pushlstring(L, (const char*)p, available == SIZE_MAX ? strlen((const char*)p) : strnlen((const char*)p, available));
    return 1;
}

static int memoryToHex(lua_State* L)
{
    size_t size = (size_t)luaL_checkinteger(L, 2);
    uint8* p = size ? MemoryPointer(L, 1, size, false) : nullptr;
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    for (size_t i = 0; p && i < size; i++)
    {
        static const char digits[] = "0123456789ABCDEF";
        luaL_addchar(&b, digits[p[i] >> 4]);
        luaL_addchar(&b, digits[p[i] & 15]);
    }
    luaL_pushresult(&b);
    return 1;
}

static int HexDigit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

// into memory (true if it was hex) or, with no address, as a string (nil if it wasn't)
static int memoryHex2Bin(lua_State* L)
{
    size_t length;
    const char* hex = luaL_checklstring(L, 1, &length);
    bool bToMemory = !lua_isnoneornil(L, 2);
    std::string bytes;
    bool bValid = length % 2 == 0;
    for (size_t i = 0; bValid && i < length; i += 2)
    {
        int high = HexDigit(hex[i]), low = HexDigit(hex[i + 1]);
        bValid = high >= 0 && low >= 0;
        bytes += (char)(high << 4 | low);
    }
    if (!bToMemory)
    {
        if (bValid)
            lua_pushlstring(L, bytes.data(), bytes.size());
        else
            lua_pushnil(L);
        return 1;
    }
    size_t size = std::min(bytes.size(), (size_t)luaL_checkinteger(L, 3));
    uint8* p = bValid && size ? MemoryPointer(L, 2, size, true) : nullptr;
    if (p)
        memcpy(p, bytes.data(), size);
    lua_pushboolean(L, bValid && (p || !size));
    return 1;
}

// the string's own bytes, a host pointer
static int memoryStrPtr(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)(uintptr_t)luaL_checkstring(L, 1));
    return 1;
}

int luaopen_memory(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"read", memoryRead},
        {"write", memoryWrite},
        {"getint8", memoryGet<int8>},
        {"setint8", memorySet<int8>},
        {"getint16", memoryGet<int16>},
        {"setint16", memorySet<int16>},
        {"getint32", memoryGet<int32>},
        {"setint32", memorySet<int32>},
        {"getint64", memoryGet<int64>},
        {"setint64", memorySet<int64>},
        {"getuint8", memoryGet<uint8>},
        {"setuint8", memorySet<uint8>},
        {"getuint16", memoryGet<uint16>},
        {"setuint16", memorySet<uint16>},
        {"getuint32", memoryGet<uint32>},
        {"setuint32", memorySet<uint32>},
        {"getuint64", memoryGet<uint64>},
        {"setuint64", memorySet<uint64>},
        {"getfloat", memoryGet<float>},
        {"setfloat", memorySet<float>},
        {"getdouble", memoryGet<double>},
        {"setdouble", memorySet<double>},
        {"unprotect", memoryProtect},
        {"protect", memoryProtect},
        {"copy", memoryCopy},
        {"fill", memoryFill},
        {"compare", memoryCompare},
        {"tostring", memoryToString},
        {"tohex", memoryToHex},
        {"hex2bin", memoryHex2Bin},
        {"strptr", memoryStrPtr},
    };
    lua_createtable(L, 0, sizeof(functions) / sizeof(functions[0]));
    for (const luaL_Reg& reg : functions)
    {
        lua_pushcfunction(L, reg.func);
        lua_setfield(L, -2, reg.name);
    }
    return 1;
}

// there's no d3d9 device: mimgui's renderer takes the 0 and doesn't look at it
static int getD3DDevicePtr(lua_State* L)
{
    lua_pushinteger(L, 0);
    return 1;
}

void RegisterMemoryNatives(lua_State* L)
{
    static const luaL_Reg natives[] = {
        {"getD3DDevicePtr", getD3DDevicePtr},
        {"getGameGlobal", getGameGlobal},
        {"setGameGlobal", setGameGlobal},
        {"getGameGlobalFloat", getGameGlobalFloat},
        {"setGameGlobalFloat", setGameGlobalFloat},
        {"getGameGlobalPtr", getGameGlobalPtr},
        {"getStructElement", getStructElement},
        {"setStructElement", setStructElement},
        {"getStructFloatElement", getStructFloatElement},
        {"setStructFloatElement", setStructFloatElement},
    };
    for (const luaL_Reg& reg : natives)
    {
        lua_pushcfunction(L, reg.func);
        lua_setglobal(L, reg.name);
    }

#pragma todo("moonloader: callFunction, callMethod, getModuleHandle, getModuleProcAddress through a shim")
    static const char* const notSupported[] = {"callFunction", "callMethod", "getModuleHandle", "getModuleProcAddress"};
    for (const char* name : notSupported)
    {
        lua_pushstring(L, name);
        lua_pushcclosure(L, NotSupported, 1);
        lua_setglobal(L, name);
    }
}
