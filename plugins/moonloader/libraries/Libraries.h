// the built-in libraries' openers, what scripts would load as x86 dlls. Upstream's as they are, but ssl.https,
// moonmonet and MoonImGui
#pragma once

#include <lua.hpp>

extern "C"
{
int luaopen_iconv(lua_State* L);
int luaopen_socket_core(lua_State* L);
int luaopen_mime_core(lua_State* L);
int luaopen_ssl_https(lua_State* L);
int luaopen_cjson(lua_State* L);
int luaopen_cjson_safe(lua_State* L);
int luaopen_md5_core(lua_State* L);
int luaopen_des56(lua_State* L);
int luaopen_base64(lua_State* L);
int luaopen_lfs(lua_State* L);
int luaopen_lpeg(lua_State* L);
int luaopen_moonmonet(lua_State* L);
int luaopen_effil(lua_State* L);
int luaopen_lanes_core(lua_State* L);
int luaopen_MoonImGui(lua_State* L);
// effil's and lanes' threads' states get them too
void moonloader_register_libraries(lua_State* L);
}
