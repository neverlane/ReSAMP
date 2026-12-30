#pragma once

#include <Core/Platform/common.h>
#include <resamp_plugin.h>
#include <stdint.h>

#include <stddef.h>
#include <stdio.h>

typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

typedef ReSAMPScript CScript;

#define MAX_STRING_ARG 255            // cleo's MAX_STR_LEN, a string argument's longest
#define SCRIPT_LABEL_LENGTH 8
#define SCRIPT_LABEL16_LENGTH 16
#define SCRIPT_NAME_LENGTH 8
#define NUM_SCRIPT_PARAMS 32
#define NUM_SCRIPT_LOCALS 34
#define SCRIPT_TIMERA 32
#define SCRIPT_STACK_DEPTH 8
#define MAX_RESOLVED_PATH 1024
#ifdef PLATFORM_WINDOWS
#define PATH_SEPARATOR_STRING "\\"
#else
#define PATH_SEPARATOR_STRING "/"
#endif

extern IReSAMP* g_resamp;
extern IScripts* g_scripts;
extern IScriptMemory* g_memory;
extern int32* ScriptParams;

void InitScriptArgs(IReSAMP* resamp);
void Print(const char* format, ...);

void CollectParams(CScript* pScript, int32 count);
void StoreParams(CScript* pScript, int32 count);

uint8 GetArgType(CScript* pScript);
bool IsVariableType(uint8 type);
bool IsNumberType(uint8 type);            // cleo's test for a number (a pointer, where a string goes)
int32 ReadInt(CScript* pScript);
float ReadFloat(CScript* pScript);
void WriteInt(CScript* pScript, int32 value);
void WriteFloat(CScript* pScript, float value);
// a string literal or variable into pBuffer (a static one when NULL), NULL at the end of the arguments. An integer
// argument is the string's address in the scripts' memory
const char* ReadStringArg(CScript* pScript, char* pBuffer = NULL, size_t size = 0);
// a variable's storage and the bytes up to its array's end, NULL (the argument skipped) if it isn't a variable
char* GetVariable(CScript* pScript, size_t* pSize);
// a destination for a whole string: a variable (up to its array's end) or an address; NULL if neither
char* GetStringDestination(CScript* pScript, size_t* pSize);
void WriteStringArg(CScript* pScript, const char* pString);            // into a text label variable, cut to its length (8 or 16), or to an address in the scripts' memory
void SkipArgs(CScript* pScript, int32 count);
void SkipUnusedArgs(CScript* pScript);
void SetCondition(CScript* pScript, bool bResult);
void TellNotSupported(CScript* pScript);
// 0AD3's format over the script's arguments into pOut (cut to size), -1 if it was cut
int FormatArgs(CScript* pScript, char* pOut, size_t size, const char* pFormat);

// the scripts' memory. With at least size bytes there, pAvailable gets those up to the block's end
uint8* GetMemory(uint32 address, size_t size, size_t* pAvailable = NULL, bool bWrite = false);
void WriteMemory(uint32 address, int32 size, uint32 value);            // up to 4 bytes, past that the low byte fills size bytes (cleo's write_memory)
uint32 ReadMemory(uint32 address, int32 size);
bool ReadMemoryString(uint32 address, char* pBuffer, size_t size);
