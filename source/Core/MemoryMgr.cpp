#include "MemoryMgr.h"

#include "Platform/platform.h"

#include <atomic>

#include <new>
#include <stdlib.h>

// optimisation: the threads count in different cache lines, they'd wait for each other's otherwise
static const uint32 NUM_COUNTERS = 16;
struct alignas(64) MemoryCounter
{
    std::atomic<int64> used;
    std::atomic<uint64> allocated;
    std::atomic<uint64> freed;
};
// zero before any constructor runs, they allocate already
static MemoryCounter s_aCounters[NUM_COUNTERS];
static std::atomic<uint32> s_nNumThreads;

static MemoryCounter& GetCounter()
{
    static thread_local MemoryCounter* s_pCounter = NULL;
    if (s_pCounter == NULL)
        s_pCounter = &s_aCounters[s_nNumThreads.fetch_add(1, std::memory_order_relaxed) % NUM_COUNTERS];
    return *s_pCounter;
}

static void* CountAllocated(void* pMem)
{
    if (pMem)
    {
        MemoryCounter& counter = GetCounter();
        counter.used.fetch_add((int64)GetMemoryBlockSize(pMem), std::memory_order_relaxed);
        counter.allocated.fetch_add(1, std::memory_order_relaxed);
    }
    return pMem;
}

static void CountFreed(size_t size)
{
    MemoryCounter& counter = GetCounter();
    counter.used.fetch_sub((int64)size, std::memory_order_relaxed);
    counter.freed.fetch_add(1, std::memory_order_relaxed);
}

CMemoryMgr::Stats CMemoryMgr::GetStats()
{
    Stats stats = {};
    for (const MemoryCounter& counter : s_aCounters)
    {
        uint64 allocated = counter.allocated.load(std::memory_order_relaxed);
        stats.used += counter.used.load(std::memory_order_relaxed);
        stats.blocks += (int64)(allocated - counter.freed.load(std::memory_order_relaxed));
        stats.allocated += allocated;
    }
    return stats;
}

void* CMemoryMgr::Malloc(size_t size, uint32)
{
    return CountAllocated(malloc(size));
}

void CMemoryMgr::Free(void* pMem)
{
    if (pMem == NULL)
        return;
    CountFreed(GetMemoryBlockSize(pMem));
    free(pMem);
}

void* CMemoryMgr::Realloc(void* pMem, size_t size, uint32)
{
    size_t oldSize = pMem ? GetMemoryBlockSize(pMem) : 0;
    void* pNew = realloc(pMem, size);
    // the old block's still there when it fails, but a size of 0 frees it
    if (pMem && (pNew || size == 0))
        CountFreed(oldSize);
    return CountAllocated(pNew);
}

void* CMemoryMgr::Calloc(size_t numObj, size_t sizeObj, uint32)
{
    return CountAllocated(calloc(numObj, sizeObj));
}

void* CMemoryMgr::MallocAlign(size_t size, size_t align, uint32)
{
    // the block's own address is kept in front of what's given out, a smaller alignment has no room for it
    if (align < sizeof(void*))
        align = sizeof(void*);

    void* memAddr = Malloc(size + align, 0);
    if (memAddr == NULL)
        return NULL;

    void* pAlignedMem = (void*)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void**)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::FreeAlign(void* pMem)
{
    void* pAddr = *((void**)pMem - 1);

    Free(pAddr);
}

// every new and delete of the game and the libraries linked in it. the array, nothrow and sized ones call these
void* operator new(size_t size)
{
    // new gives a pointer for nothing too
    void* pMem = CMemoryMgr::Malloc(size ? size : 1, 0);
    if (pMem == NULL)
        throw std::bad_alloc();
    return pMem;
}

void operator delete(void* pMem) noexcept
{
    CMemoryMgr::Free(pMem);
}

void* operator new(size_t size, std::align_val_t align)
{
    void* pMem = CMemoryMgr::MallocAlign(size, (size_t)align, 0);
    if (pMem == NULL)
        throw std::bad_alloc();
    return pMem;
}

void operator delete(void* pMem, std::align_val_t) noexcept
{
    if (pMem)
        CMemoryMgr::FreeAlign(pMem);
}
