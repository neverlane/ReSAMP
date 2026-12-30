#pragma once

#include "MoonPlugin.h"

#include <lua.hpp>

void RegisterCoreNatives(lua_State* L);
void RegisterJsonNatives(lua_State* L);
void RegisterOpcodeNatives(lua_State* L);
void RegisterInputNatives(lua_State* L);
void RegisterMemoryNatives(lua_State* L);
void RegisterGameNatives(lua_State* L);
void RegisterSampNatives(lua_State* L);
void RegisterAudioNatives(lua_State* L);
void RegisterSpriteNatives(lua_State* L);
void RegisterDownloadNatives(lua_State* L);
void ProcessDownloads();
void ShutdownDownloads();
// a script's address: in the scripts' range their memory (null if nothing's mapped), past it a host pointer
uint8* MemoryPointer(lua_State* L, int index, size_t size, bool bWrite);
int luaopen_memory(lua_State* L);
int luaopen_inicfg(lua_State* L);
void RegisterLibraries(lua_State* L);

class CLuaScript;
void PushLuaScript(lua_State* L, CLuaScript* pScript);
void ReleaseOpcodeThread(CLuaScript* pScript);
void ReleaseGameNatives(CLuaScript* pScript);
void ReleaseSampNatives(CLuaScript* pScript);
void ReleaseSpriteNatives(CLuaScript* pScript);
void ReleaseDownloads(CLuaScript* pScript);
void InputEndFrame();
void InputProcess();            // lockPlayerControl holds the pad
