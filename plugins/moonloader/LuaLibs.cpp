// the libraries scripts load as x86 dlls, built in: package.preload's, so they come before the lib folder's
#include "LuaNatives.h"
#include "libraries/Libraries.h"

// requests wants it loaded, nothing in moonloader's set has it
static int xmlLoad(lua_State* L)
{
    return luaL_error(L, "xml is not supported");
}

static int luaopen_xml(lua_State* L)
{
    lua_newtable(L);
    lua_pushcfunction(L, xmlLoad);
    lua_setfield(L, -2, "load");
    return 1;
}

void RegisterLibraries(lua_State* L)
{
    static const luaL_Reg libraries[] = {
        {"iconv", luaopen_iconv},         {"socket.core", luaopen_socket_core},
        {"mime.core", luaopen_mime_core}, {"ssl.https", luaopen_ssl_https},
        {"cjson", luaopen_cjson},         {"cjson.safe", luaopen_cjson_safe},
        {"md5.core", luaopen_md5_core},   {"des56", luaopen_des56},
        {"base64", luaopen_base64},       {"lfs", luaopen_lfs},
        {"lpeg", luaopen_lpeg},           {"MoonMonet", luaopen_moonmonet},
        {"effil", luaopen_effil},         {"lanes.core", luaopen_lanes_core},
        {"MoonImGui", luaopen_MoonImGui}, {"memory", luaopen_memory},
        {"inicfg", luaopen_inicfg},       {"xml", luaopen_xml},
    };
    lua_getglobal(L, "package");
    lua_getfield(L, -1, "preload");
    for (const luaL_Reg& lib : libraries)
    {
        lua_pushcfunction(L, lib.func);
        lua_setfield(L, -2, lib.name);
    }
    lua_pop(L, 2);
}

void moonloader_register_libraries(lua_State* L)
{
    RegisterLibraries(L);
}
