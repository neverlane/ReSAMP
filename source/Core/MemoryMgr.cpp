#include "MemoryMgr.h"

#include <stdlib.h>

void* CMemoryMgr::Malloc(size_t size, uint32)
{
    return malloc(size);
}

void CMemoryMgr::Free(void* pMem)
{
    free(pMem);
}

void* CMemoryMgr::Realloc(void* pMem, size_t size, uint32)
{
    return realloc(pMem, size);
}

void* CMemoryMgr::Calloc(size_t numObj, size_t sizeObj, uint32)
{
    return calloc(numObj, sizeObj);
}

void* CMemoryMgr::MallocAlign(size_t size, size_t align, uint32)
{
    void* memAddr = Malloc(size + align, 0);

    void* pAlignedMem = (void*)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void**)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::FreeAlign(void* pMem)
{
    void* pAddr = *((void**)pMem - 1);

    Free(pAddr);
}
