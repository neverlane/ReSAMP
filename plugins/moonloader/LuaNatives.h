// moonloader's natives, each group registered on a script's state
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
// downloadUrlToFile
void RegisterDownloadNatives(lua_State* L);
// the finished downloads' callbacks, each frame
void ProcessDownloads();
void ShutdownDownloads();
// a script's address: in the scripts' range their memory (null if nothing's mapped), past it a host pointer
uint8* MemoryPointer(lua_State* L, int index, size_t size, bool bWrite);
// the memory library, in package.preload
int luaopen_memory(lua_State* L);
// inicfg, in package.preload too
int luaopen_inicfg(lua_State* L);
// the built-in libraries in package.preload
void RegisterLibraries(lua_State* L);

class CLuaScript;
// a LuaScript userdata of the script on L
void PushLuaScript(lua_State* L, CLuaScript* pScript);
// the script's command thread goes with it
void ReleaseOpcodeThread(CLuaScript* pScript);
// its searches' places go
void ReleaseGameNatives(CLuaScript* pScript);
// and its chat and console commands
void ReleaseSampNatives(CLuaScript* pScript);
// and its dictionary and sprites
void ReleaseSpriteNatives(CLuaScript* pScript);
// and its downloads' callbacks
void ReleaseDownloads(CLuaScript* pScript);
// the frame's presses and wheel the scripts read are gone
void InputEndFrame();
// lockPlayerControl holds the pad
void InputProcess();
