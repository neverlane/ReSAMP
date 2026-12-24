#pragma once

// the scripts' memory as cleo and sampfuncs hand it out: 32-bit addresses (what a script variable holds) of a
// script's code, its struct (laid out as gta's CRunningScript), the variables, the memory the scripts allocate and
// what the commands map for them (strings, buffers). Anything else reads as 0 and isn't written: the game's and
// sa-mp's memory isn't there

#include "../Core/_types.h"

#include <stddef.h>

class CEntity;
class CRunningScript;

// the addresses' part of the process' address space kept free, before any lua state is made
void ScriptMemoryReserve();
// past the scripts' addresses (and gta's own): a real pointer, ffi's and luajit's
bool ScriptMemoryIsHostPointer(uint64 address);
// the globals and the mission locals mapped, everything else gone
void ScriptMemoryInit();
void ScriptMemoryShutdown();

// host memory under an address, 0 if out of room
uint32 ScriptMemoryMap(void* p, size_t size, bool bWritable);
void ScriptMemoryUnmap(uint32 address);
// zeroed, 0 if it can't be had
uint32 ScriptMemoryAllocate(size_t size);
// false if it isn't an allocation
bool ScriptMemoryFree(uint32 address);

// the host memory at an address with at least size bytes up to its block's end (pAvailable gets them), NULL if
// there's no such block or it's read only and bWrite is asked. A script struct's fields aren't plain memory, only
// its locals come out this way
uint8* ScriptMemoryGet(uint32 address, size_t size, size_t* pAvailable = NULL, bool bWrite = false);
// up to 4 bytes, little endian; anything unmapped reads 0
uint32 ScriptMemoryRead(uint32 address, int32 size);
// up to 4 bytes, past that the low byte fills size bytes (cleo's write_memory)
void ScriptMemoryWrite(uint32 address, int32 size, uint32 value);
bool ScriptMemoryCopy(uint32 dest, uint32 src, size_t size);
// a string at an address into pBuffer (cut to size - 1), false if nothing's mapped there
bool ScriptMemoryReadString(uint32 address, char* pBuffer, size_t size);
// a mapped host pointer's address, 0 if it isn't in a block
uint32 ScriptMemoryAddressOf(const void* p);

// a script's code and struct; its struct's address, made on first use for a script that isn't added
void ScriptMemoryAddScript(CRunningScript* pScript, uint8* pCode, size_t codeSize);
void ScriptMemoryRemoveScript(CRunningScript* pScript);
uint32 ScriptMemoryScriptAddress(CRunningScript* pScript);
// the script whose struct is at an address
CRunningScript* ScriptMemoryScriptAt(uint32 address);
// a label (a negative, base relative offset) or a pointer into the script's code as an address, and back
uint32 ScriptMemoryCodeAddress(CRunningScript* pScript, const uint8* pCode);
uint8* ScriptMemoryCodePointer(CRunningScript* pScript, uint32 address);

// a ped's, vehicle's or object's struct as cleo hands it out: past the scripts' memory, it only leads back to the handle.
// 0 for anything else
uint32 ScriptMemoryEntityAddress(CEntity* pEntity);
// -1 if it isn't one of that type's (eEntityType)
int32 ScriptMemoryEntityHandle(int32 type, uint32 address);
