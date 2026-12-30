#pragma once

#include "../../../Core/_types.h"

#define FX_MEM_ALIGN 4
#define FX_MEM_POOL_SIZE (1024 * 1024)

class FxMemoryPool_c
{
    uint8* m_pMem;
    uint32 m_size;
    uint32 m_currByte;

public:
    FxMemoryPool_c();
    ~FxMemoryPool_c();
    bool Init();
    void Exit();
    uint8* GetMem(size_t numBytes, int32 alignment);
    void Reset();
};
