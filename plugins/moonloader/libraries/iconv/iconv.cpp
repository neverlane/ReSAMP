// lua-iconv 7
#include "../Libraries.h"

#include <errno.h>
#include <iconv.h>

#define ICONV_HANDLE "iconv_t"

enum
{
    ICONV_ERROR_NO_MEMORY = 1,
    ICONV_ERROR_INVALID,
    ICONV_ERROR_INCOMPLETE,
    ICONV_ERROR_UNKNOWN,
    ICONV_ERROR_FINALIZED,
};

static iconv_t* CheckIconv(lua_State* L)
{
    return (iconv_t*)luaL_checkudata(L, 1, ICONV_HANDLE);
}

static int iconvNew(lua_State* L)
{
    const char* to = luaL_checkstring(L, 1);
    const char* from = luaL_checkstring(L, 2);
    iconv_t cd = iconv_open(to, from);
    if (cd == (iconv_t)-1)
    {
        lua_pushnil(L);
        return 1;
    }
    iconv_t* pHandle = (iconv_t*)lua_newuserdata(L, sizeof(iconv_t));
    *pHandle = cd;
    luaL_getmetatable(L, ICONV_HANDLE);
    lua_setmetatable(L, -2);
    return 1;
}

// the converted string and nil, or what was converted and the error
static int iconvConvert(lua_State* L)
{
    iconv_t* pHandle = CheckIconv(L);
    size_t inLeft;
    const char* in = luaL_checklstring(L, 2, &inLeft);
    if (*pHandle == (iconv_t)-1)
    {
        lua_pushstring(L, "");
        lua_pushinteger(L, ICONV_ERROR_FINALIZED);
        return 2;
    }
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    char out[1024];
    int error = 0;
    char* pIn = (char*)in;
    while (inLeft > 0)
    {
        char* pOut = out;
        size_t outLeft = sizeof(out);
        size_t ret = iconv(*pHandle, &pIn, &inLeft, &pOut, &outLeft);
        luaL_addlstring(&b, out, sizeof(out) - outLeft);
        if (ret != (size_t)-1)
            break;
        if (errno == E2BIG)
            continue;
        error = errno == EILSEQ ? ICONV_ERROR_INVALID : errno == EINVAL ? ICONV_ERROR_INCOMPLETE : ICONV_ERROR_UNKNOWN;
        break;
    }
    // the shift state back to the initial one
    char* pOut = out;
    size_t outLeft = sizeof(out);
    iconv(*pHandle, nullptr, nullptr, &pOut, &outLeft);
    luaL_addlstring(&b, out, sizeof(out) - outLeft);
    luaL_pushresult(&b);
    if (error)
        lua_pushinteger(L, error);
    else
        lua_pushnil(L);
    return 2;
}

static int iconvGc(lua_State* L)
{
    iconv_t* pHandle = CheckIconv(L);
    if (*pHandle != (iconv_t)-1)
        iconv_close(*pHandle);
    *pHandle = (iconv_t)-1;
    return 0;
}

int luaopen_iconv(lua_State* L)
{
    if (luaL_newmetatable(L, ICONV_HANDLE))
    {
        lua_newtable(L);
        lua_pushcfunction(L, iconvConvert);
        lua_setfield(L, -2, "iconv");
        lua_setfield(L, -2, "__index");
        lua_pushcfunction(L, iconvGc);
        lua_setfield(L, -2, "__gc");
    }
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, iconvNew);
    lua_setfield(L, -2, "new");
    lua_pushcfunction(L, iconvNew);
    lua_setfield(L, -2, "open");
    static const struct
    {
        const char* name;
        int value;
    } errors[] = {
        {"ERROR_NO_MEMORY", ICONV_ERROR_NO_MEMORY}, {"ERROR_INVALID", ICONV_ERROR_INVALID}, {"ERROR_INCOMPLETE", ICONV_ERROR_INCOMPLETE},
        {"ERROR_UNKNOWN", ICONV_ERROR_UNKNOWN},     {"ERROR_FINALIZED", ICONV_ERROR_FINALIZED},
    };
    for (const auto& e : errors)
    {
        lua_pushinteger(L, e.value);
        lua_setfield(L, -2, e.name);
    }
    lua_pushstring(L, "lua-iconv r7");
    lua_setfield(L, -2, "VERSION");
    return 1;
}
