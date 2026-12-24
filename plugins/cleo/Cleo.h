// cleo 4 as a plugin: the custom scripts of the game's cleo folder, their texts, and the opcodes of cleo and its own
// plugins. Pointers are addresses in the scripts' memory, native library opcodes aren't supported
#pragma once

#include "../shared/ScriptArgs.h"

#define NUM_CLEO_VARIABLES 0x400

// what cleo keeps of a script it started
struct tCleoScript
{
    CScript* pScript;
    // find_*_near_point's next slot
    int32 LastSearchPed;
    int32 LastSearchVehicle;
    int32 LastSearchObject;
};

extern int32 g_aVariables[NUM_CLEO_VARIABLES];

// pFileName is under the cleo folder, NULL if it doesn't load (or a custom mission already runs)
CScript* StartScript(const char* pFileName, bool bMission);
// NULL if cleo didn't start it
tCleoScript* FindScript(CScript* pScript);
CScript* FindNamedScript(const char* pName);

// whether the last keys typed spell it, which then starts over
bool TestCheat(const char* pCheat);

// the file opcodes' folder (cleo's working directory): the game's at first. A relative path is under it
const char* ResolvePath(const char* pPath, char* pBuffer, size_t size);
void SetDirectory(const char* pPath);
void SetDirectoryToGame();
void SetDirectoryToUser();

void RegisterCleoCommands();
void RegisterIniFilesCommands();
void RegisterFileSystemOperationsCommands();
void RegisterIntOperationsCommands();
// a script's cleo_call frames go
void CommandsScriptEnded(CScript* pScript);
// closes what the scripts left open
void CommandsShutdown();
