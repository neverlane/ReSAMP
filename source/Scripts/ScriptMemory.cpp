// the scripts' memory (ScriptMemory.h): blocks of host memory under made up 32-bit addresses
#include "ScriptMemory.h"

#include "../Core/Platform/platform.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "Script.h"

#include <unordered_map>

#include <map>
#include <new>
#include <string.h>
#include <vector>

// the addresses handed out, away from 0 and below the sign bit (scripts test pointers against 0 and > 0)
#define ADDRESS_FIRST 0x01000000u
#define ADDRESS_END 0x11000000u
// reserved in the process from the first page up to ADDRESS_END: gta's own addresses and the handed out ones are
// never a host pointer then (luajit's are all under 2 gb)
#define RESERVE_FIRST 0x00010000u
#define RESERVE_CHUNK 0x00010000u
#define ADDRESS_ALIGN 16
// gta's CRunningScript as cleo's scripts read it
#define SCRIPT_STRUCT_SIZE 0xE0
#define SCRIPT_LOCALS_OFFSET 0x3C
#define SCRIPT_LOCALS_END (SCRIPT_LOCALS_OFFSET + NUM_LOCAL_VARIABLES * 4)

// the entities' structs
#define PED_STRUCT_BASE 0x7F100000
#define VEHICLE_STRUCT_BASE 0x7F200000
#define OBJECT_STRUCT_BASE 0x7F300000
#define ENTITY_STRUCT_RANGE 0x00100000

enum eBlockType
{
    BLOCK_MAPPED,
    BLOCK_ALLOCATED,
    // a script struct's fields but its locals, read and written through the script
    BLOCK_SCRIPT_FIELDS,
};

struct tBlock
{
    uint32 size;
    eBlockType type;
    bool bWritable;
    uint8* pHost;
    // BLOCK_SCRIPT_FIELDS: the script, and the block's offset into the struct
    CRunningScript* pScript;
    uint32 structOffset;
};

struct tScriptRecord
{
    uint32 structAddress;
    uint32 codeAddress;
    uint8* pCode;
    size_t codeSize;
};

// by start address
static std::map<uint32, tBlock> s_Blocks;
static std::unordered_map<CRunningScript*, tScriptRecord> s_Scripts;
// freed ranges, start and size, taken again first fit
static std::vector<std::pair<uint32, uint32>> s_FreeRanges;
static uint32 s_nNextAddress = ADDRESS_FIRST;

static uint32 Align(size_t size)
{
    return (uint32)((size + ADDRESS_ALIGN - 1) & ~(size_t)(ADDRESS_ALIGN - 1));
}

// a range for size bytes, with a gap after it so an overrun doesn't land in the next block
static uint32 TakeRange(size_t size)
{
    if (size == 0 || size > ADDRESS_END - ADDRESS_FIRST)
        return 0;
    uint32 need = Align(size) + ADDRESS_ALIGN;
    for (size_t i = 0; i < s_FreeRanges.size(); i++)
    {
        if (s_FreeRanges[i].second < need)
            continue;
        uint32 address = s_FreeRanges[i].first;
        s_FreeRanges[i].first += need;
        s_FreeRanges[i].second -= need;
        if (s_FreeRanges[i].second == 0)
            s_FreeRanges.erase(s_FreeRanges.begin() + i);
        return address;
    }
    if (ADDRESS_END - s_nNextAddress < need)
        return 0;
    uint32 address = s_nNextAddress;
    s_nNextAddress += need;
    return address;
}

static void GiveBackRange(uint32 address, uint32 size)
{
    s_FreeRanges.push_back({address, Align(size) + ADDRESS_ALIGN});
}

static uint32 AddBlock(uint32 address, const tBlock& block)
{
    if (address)
        s_Blocks[address] = block;
    return address;
}

static tBlock* FindBlock(uint32 address, uint32* pStart)
{
    auto it = s_Blocks.upper_bound(address);
    if (it == s_Blocks.begin())
        return NULL;
    --it;
    if (address - it->first >= it->second.size)
        return NULL;
    *pStart = it->first;
    return &it->second;
}

static void RemoveBlock(uint32 address)
{
    auto it = s_Blocks.find(address);
    if (it == s_Blocks.end())
        return;
    if (it->second.type == BLOCK_ALLOCATED)
        delete[] it->second.pHost;
    s_Blocks.erase(it);
}

// script structs

static uint32 CodeAddress(const tScriptRecord& record, const uint8* p)
{
    if (!record.codeAddress || p < record.pCode || p > record.pCode + record.codeSize)
        return 0;
    return record.codeAddress + (uint32)(p - record.pCode);
}

static uint8* CodePointer(const tScriptRecord& record, uint32 address)
{
    if (!record.codeAddress || address < record.codeAddress || address - record.codeAddress > record.codeSize)
        return NULL;
    return record.pCode + (address - record.codeAddress);
}

static tScriptRecord& GetRecord(CRunningScript* pScript)
{
    auto it = s_Scripts.find(pScript);
    if (it != s_Scripts.end())
        return it->second;
    tScriptRecord& record = s_Scripts[pScript];
    record = {};
    uint32 address = TakeRange(SCRIPT_STRUCT_SIZE);
    if (address)
    {
        tBlock fields = {SCRIPT_LOCALS_OFFSET, BLOCK_SCRIPT_FIELDS, true, NULL, pScript, 0};
        AddBlock(address, fields);
        tBlock locals = {SCRIPT_LOCALS_END - SCRIPT_LOCALS_OFFSET, BLOCK_MAPPED, true, (uint8*)pScript->Locals, NULL, 0};
        AddBlock(address + SCRIPT_LOCALS_OFFSET, locals);
        tBlock tail = {SCRIPT_STRUCT_SIZE - SCRIPT_LOCALS_END, BLOCK_SCRIPT_FIELDS, true, NULL, pScript, SCRIPT_LOCALS_END};
        AddBlock(address + SCRIPT_LOCALS_END, tail);
    }
    record.structAddress = address;
    return record;
}

// the struct as gta lays it out, but its locals
static void ReadScriptFields(CRunningScript* pScript, uint8* pStruct)
{
    memset(pStruct, 0, SCRIPT_STRUCT_SIZE);
    tScriptRecord& record = GetRecord(pScript);
    uint32 next = pScript->pNext ? GetRecord(pScript->pNext).structAddress : 0;
    uint32 previous = pScript->pPrevious ? GetRecord(pScript->pPrevious).structAddress : 0;
    memcpy(pStruct + 0x00, &next, 4);
    memcpy(pStruct + 0x04, &previous, 4);
    memcpy(pStruct + 0x08, pScript->ScriptName, SCRIPT_TEXT_LABEL_LENGTH);
    uint32 base = CodeAddress(record, pScript->BaseAddressOfThisScript);
    uint32 pc = CodeAddress(record, pScript->PCPointer);
    memcpy(pStruct + 0x10, &base, 4);
    memcpy(pStruct + 0x14, &pc, 4);
    for (int i = 0; i < MAX_STACK_DEPTH; i++)
    {
        uint32 address = CodeAddress(record, pScript->PCStack[i]);
        memcpy(pStruct + 0x18 + i * 4, &address, 4);
    }
    memcpy(pStruct + 0x38, &pScript->StackDepth, 2);
    pStruct[0xC4] = pScript->bActive;
    pStruct[0xC5] = pScript->CmpFlag;
    pStruct[0xC6] = pScript->IsThisAMissionScript;
    pStruct[0xC7] = pScript->IsCustomScript;
    memcpy(pStruct + 0xCC, &pScript->ActivateTime, 4);
    memcpy(pStruct + 0xD0, &pScript->AndOrState, 2);
    pStruct[0xD2] = pScript->NotForLatestExpression;
    pStruct[0xD3] = pScript->DeatharrestCheckEnabled;
    pStruct[0xD4] = pScript->DoneDeatharrest;
    memcpy(pStruct + 0xD8, &pScript->EndOfScriptedCutscenePC, 4);
    pStruct[0xDC] = pScript->ThisMustBeTheOnlyMissionRunning;
}

// what a script can change of its struct: its name, where it runs, its stack, its wait and its condition
static void WriteScriptFields(CRunningScript* pScript, const uint8* pStruct)
{
    tScriptRecord& record = GetRecord(pScript);
    memcpy(pScript->ScriptName, pStruct + 0x08, SCRIPT_TEXT_LABEL_LENGTH);
    uint32 pc;
    memcpy(&pc, pStruct + 0x14, 4);
    if (uint8* p = CodePointer(record, pc))
        pScript->PCPointer = p;
    for (int i = 0; i < MAX_STACK_DEPTH; i++)
    {
        uint32 address;
        memcpy(&address, pStruct + 0x18 + i * 4, 4);
        if (uint8* p = CodePointer(record, address))
            pScript->PCStack[i] = p;
    }
    uint16 depth;
    memcpy(&depth, pStruct + 0x38, 2);
    if (depth <= MAX_STACK_DEPTH)
        pScript->StackDepth = depth;
    pScript->CmpFlag = pStruct[0xC5] != 0;
    memcpy(&pScript->ActivateTime, pStruct + 0xCC, 4);
    memcpy(&pScript->AndOrState, pStruct + 0xD0, 2);
    pScript->NotForLatestExpression = pStruct[0xD2] != 0;
}

// bytes

static bool ReadByte(uint32 address, uint8* pValue)
{
    uint32 start;
    tBlock* pBlock = FindBlock(address, &start);
    if (!pBlock)
        return false;
    if (pBlock->type == BLOCK_SCRIPT_FIELDS)
    {
        uint8 fields[SCRIPT_STRUCT_SIZE];
        ReadScriptFields(pBlock->pScript, fields);
        *pValue = fields[pBlock->structOffset + (address - start)];
        return true;
    }
    *pValue = pBlock->pHost[address - start];
    return true;
}

static bool WriteByte(uint32 address, uint8 value)
{
    uint32 start;
    tBlock* pBlock = FindBlock(address, &start);
    if (!pBlock || !pBlock->bWritable)
        return false;
    if (pBlock->type == BLOCK_SCRIPT_FIELDS)
    {
        uint8 fields[SCRIPT_STRUCT_SIZE];
        ReadScriptFields(pBlock->pScript, fields);
        fields[pBlock->structOffset + (address - start)] = value;
        WriteScriptFields(pBlock->pScript, fields);
        return true;
    }
    pBlock->pHost[address - start] = value;
    return true;
}

// interface

void ScriptMemoryReserve()
{
    static bool s_bReserved = false;
    if (s_bReserved)
        return;
    s_bReserved = true;
    // in chunks: what the process mapped there before stays, none of it is a script's pointer
    if (!ReserveAddressSpace(RESERVE_FIRST, ADDRESS_END - RESERVE_FIRST))
    {
        for (uintptr_t address = RESERVE_FIRST; address < ADDRESS_END; address += RESERVE_CHUNK)
            ReserveAddressSpace(address, RESERVE_CHUNK);
    }
}

bool ScriptMemoryIsHostPointer(uint64 address)
{
    return address >= ADDRESS_END;
}

void ScriptMemoryInit()
{
    ScriptMemoryReserve();
    ScriptMemoryShutdown();
    ScriptMemoryMap(CTheScripts::ScriptSpace, SIZE_SCRIPT_SPACE, true);
    ScriptMemoryMap(CTheScripts::LocalVariablesForCurrentMission, sizeof(CTheScripts::LocalVariablesForCurrentMission), true);
}

void ScriptMemoryShutdown()
{
    for (auto& it : s_Blocks)
    {
        if (it.second.type == BLOCK_ALLOCATED)
            delete[] it.second.pHost;
    }
    s_Blocks.clear();
    s_Scripts.clear();
    s_FreeRanges.clear();
    s_nNextAddress = ADDRESS_FIRST;
}

uint32 ScriptMemoryMap(void* p, size_t size, bool bWritable)
{
    if (!p)
        return 0;
    tBlock block = {(uint32)size, BLOCK_MAPPED, bWritable, (uint8*)p, NULL, 0};
    return AddBlock(TakeRange(size), block);
}

void ScriptMemoryUnmap(uint32 address)
{
    auto it = s_Blocks.find(address);
    if (it == s_Blocks.end() || it->second.type != BLOCK_MAPPED)
        return;
    GiveBackRange(address, it->second.size);
    s_Blocks.erase(it);
}

uint32 ScriptMemoryAllocate(size_t size)
{
    uint32 address = TakeRange(size);
    if (!address)
        return 0;
    uint8* p = new (std::nothrow) uint8[size]();
    if (!p)
    {
        GiveBackRange(address, (uint32)size);
        return 0;
    }
    tBlock block = {(uint32)size, BLOCK_ALLOCATED, true, p, NULL, 0};
    return AddBlock(address, block);
}

bool ScriptMemoryFree(uint32 address)
{
    auto it = s_Blocks.find(address);
    if (it == s_Blocks.end() || it->second.type != BLOCK_ALLOCATED)
        return false;
    GiveBackRange(address, it->second.size);
    RemoveBlock(address);
    return true;
}

uint8* ScriptMemoryGet(uint32 address, size_t size, size_t* pAvailable, bool bWrite)
{
    if (pAvailable)
        *pAvailable = 0;
    uint32 start;
    tBlock* pBlock = FindBlock(address, &start);
    if (!pBlock || pBlock->type == BLOCK_SCRIPT_FIELDS || (bWrite && !pBlock->bWritable))
        return NULL;
    size_t available = pBlock->size - (address - start);
    if (available < size)
        return NULL;
    if (pAvailable)
        *pAvailable = available;
    return pBlock->pHost + (address - start);
}

uint32 ScriptMemoryRead(uint32 address, int32 size)
{
    if (size > 4)
        size = 4;
    uint32 value = 0;
    if (size <= 0)
        return 0;
    // optimisation: one lookup when it's all in one plain block, byte by byte across blocks or in a script's fields
    if (const uint8* p = ScriptMemoryGet(address, size))
    {
        memcpy(&value, p, size);
        return value;
    }
    for (int32 i = 0; i < size; i++)
    {
        uint8 byte = 0;
        ReadByte(address + i, &byte);
        value |= (uint32)byte << (8 * i);
    }
    return value;
}

void ScriptMemoryWrite(uint32 address, int32 size, uint32 value)
{
    if (size <= 0)
        return;
    if (size > 4)
    {
        size_t available;
        if (uint8* p = ScriptMemoryGet(address, size, &available, true))
            memset(p, value & 0xFF, size);
        else
        {
            for (int32 i = 0; i < size; i++)
                WriteByte(address + i, (uint8)value);
        }
        return;
    }
    if (uint8* p = ScriptMemoryGet(address, size, NULL, true))
    {
        memcpy(p, &value, size);
        return;
    }
    for (int32 i = 0; i < size; i++)
        WriteByte(address + i, (uint8)(value >> (8 * i)));
}

bool ScriptMemoryCopy(uint32 dest, uint32 src, size_t size)
{
    uint8* pDest = ScriptMemoryGet(dest, size, NULL, true);
    uint8* pSrc = ScriptMemoryGet(src, size);
    if (pDest && pSrc)
    {
        memmove(pDest, pSrc, size);
        return true;
    }
    // across blocks or through a struct, a byte at a time
    std::vector<uint8> bytes(size);
    for (size_t i = 0; i < size; i++)
        ReadByte(src + (uint32)i, &bytes[i]);
    for (size_t i = 0; i < size; i++)
        WriteByte(dest + (uint32)i, bytes[i]);
    return true;
}

bool ScriptMemoryReadString(uint32 address, char* pBuffer, size_t size)
{
    if (size == 0)
        return false;
    pBuffer[0] = 0;
    size_t available;
    const char* p = (const char*)ScriptMemoryGet(address, 1, &available);
    if (!p)
        return false;
    size_t length = 0;
    while (length < available && length < size - 1 && p[length])
        length++;
    memcpy(pBuffer, p, length);
    pBuffer[length] = 0;
    return true;
}

uint32 ScriptMemoryAddressOf(const void* p)
{
    for (auto& it : s_Blocks)
    {
        const tBlock& block = it.second;
        if (block.pHost && (const uint8*)p >= block.pHost && (const uint8*)p < block.pHost + block.size)
            return it.first + (uint32)((const uint8*)p - block.pHost);
    }
    return 0;
}

void ScriptMemoryAddScript(CRunningScript* pScript, uint8* pCode, size_t codeSize)
{
    tScriptRecord& record = GetRecord(pScript);
    record.pCode = pCode;
    record.codeSize = codeSize;
    record.codeAddress = ScriptMemoryMap(pCode, codeSize, true);
}

void ScriptMemoryRemoveScript(CRunningScript* pScript)
{
    auto it = s_Scripts.find(pScript);
    if (it == s_Scripts.end())
        return;
    if (it->second.codeAddress)
        ScriptMemoryUnmap(it->second.codeAddress);
    uint32 address = it->second.structAddress;
    if (address)
    {
        s_Blocks.erase(address);
        s_Blocks.erase(address + SCRIPT_LOCALS_OFFSET);
        s_Blocks.erase(address + SCRIPT_LOCALS_END);
        GiveBackRange(address, SCRIPT_STRUCT_SIZE);
    }
    s_Scripts.erase(it);
}

uint32 ScriptMemoryScriptAddress(CRunningScript* pScript)
{
    return pScript ? GetRecord(pScript).structAddress : 0;
}

CRunningScript* ScriptMemoryScriptAt(uint32 address)
{
    for (auto& it : s_Scripts)
    {
        if (it.second.structAddress == address)
            return it.first;
    }
    return NULL;
}

uint32 ScriptMemoryCodeAddress(CRunningScript* pScript, const uint8* pCode)
{
    return CodeAddress(GetRecord(pScript), pCode);
}

uint8* ScriptMemoryCodePointer(CRunningScript* pScript, uint32 address)
{
    return CodePointer(GetRecord(pScript), address);
}

static uint32 EntityBase(int32 type)
{
    switch (type)
    {
        case ENTITY_TYPE_PED:
            return PED_STRUCT_BASE;
        case ENTITY_TYPE_VEHICLE:
            return VEHICLE_STRUCT_BASE;
        case ENTITY_TYPE_OBJECT:
            return OBJECT_STRUCT_BASE;
        default:
            return 0;
    }
}

uint32 ScriptMemoryEntityAddress(CEntity* pEntity)
{
    int32 handle = -1;
    if (!pEntity)
        return 0;
    if (pEntity->GetIsTypePed())
        handle = CPools::GetPedPool().GetIndex((CPed*)pEntity);
    else if (pEntity->GetIsTypeVehicle())
        handle = CPools::GetVehiclePool().GetIndex((CVehicle*)pEntity);
    else if (pEntity->GetIsTypeObject())
        handle = CPools::GetObjectPool().GetIndex((CObject*)pEntity);
    return handle >= 0 && handle < ENTITY_STRUCT_RANGE ? EntityBase(pEntity->GetType()) + handle : 0;
}

int32 ScriptMemoryEntityHandle(int32 type, uint32 address)
{
    uint32 base = EntityBase(type);
    return base && address >= base && address - base < ENTITY_STRUCT_RANGE ? (int32)(address - base) : -1;
}
