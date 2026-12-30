#pragma once

#include "_types.h"

#include <stddef.h>

class CMemoryMgr
{
public:
    // what went through here, a pool is one block. without the gpu's memory and what the c libraries take themselves
    struct Stats
    {
        int64 used;            // bytes
        int64 blocks;
        uint64 allocated;            // blocks since the start
    };

    static void* Malloc(size_t size, uint32);
    static void* Calloc(size_t numObj, size_t sizeObj, uint32);
    static void* Realloc(void* pMem, size_t size, uint32);
    static void* MallocAlign(size_t size, size_t align, uint32);
    static void Free(void* pMem);
    static void FreeAlign(void* pMem);

    static Stats GetStats();
};
