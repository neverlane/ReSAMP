#pragma once

#include "_types.h"

#include <stddef.h>

class CMemoryMgr
{
public:
    static void* Malloc(size_t size, uint32);
    static void* Calloc(size_t numObj, size_t sizeObj, uint32);
    static void* Realloc(void* pMem, size_t size, uint32);
    static void* MallocAlign(size_t size, size_t align, uint32);
    static void Free(void* pMem);
    static void FreeAlign(void* pMem);
};
