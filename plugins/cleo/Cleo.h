// cleo 4 as a plugin: the custom scripts of the game's cleo folder, their texts, and the opcodes of cleo and its own
// plugins. Pointers are addresses in the scripts' memory, native library opcodes aren't supported
#pragma once

#include "../shared/ScriptArgs.h"

#define NUM_CLEO_VARIABLES 0x400

struct tCleoScript
{
    CScript* pScript;
    // find_*_near_point's next slot
    int32 LastSearchPed;
    int32 LastSearchVehicle;
    int32 LastSearchObject;
};

extern int32 g_aVariables[NUM_CLEO_VARIABLES];

CScript* StartScript(const char* pFileName, bool bMission);            // pFileName is under the cleo folder, NULL if it doesn't load (or a custom mission already runs)
tCleoScript* FindScript(CScript* pScript);                             // NULL if cleo didn't start it
CScript* FindNamedScript(const char* pName);

bool TestCheat(const char* pCheat);            // whether the last keys typed spell it, which then starts over

// the file opcodes' folder (cleo's working directory): the game's at first. A relative path is under it
const char* ResolvePath(const char* pPath, char* pBuffer, size_t size);
void SetDirectory(const char* pPath);
void SetDirectoryToGame();
void SetDirectoryToUser();

void RegisterCleoCommands();
void RegisterIniFilesCommands();
void RegisterFileSystemOperationsCommands();
void RegisterIntOperationsCommands();
void CommandsScriptEnded(CScript* pScript);
void CommandsShutdown();
