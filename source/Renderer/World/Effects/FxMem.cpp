#include "FxMem.h"

#include "../../../Core/MemoryMgr.h"

#include <string.h>

FxMemoryPool_c::FxMemoryPool_c() {}

FxMemoryPool_c::~FxMemoryPool_c() {}

bool FxMemoryPool_c::Init()
{
    m_size = FX_MEM_POOL_SIZE;
    m_currByte = 0;

    m_pMem = (uint8*)CMemoryMgr::Malloc(m_size, 0);

    if (m_pMem == NULL)
        return false;

    memset(m_pMem, 0, m_size);

    return true;
}

void FxMemoryPool_c::Exit()
{
    if (m_pMem)
        CMemoryMgr::Free(m_pMem);
}

void FxMemoryPool_c::Reset()
{
    m_currByte = 0;
}

uint8* FxMemoryPool_c::GetMem(size_t numBytes, int32 alignment)
{
    int32 rem = m_currByte % alignment;
    if (rem > 0)
        m_currByte += alignment - rem;

    uint8* pMem = &m_pMem[m_currByte];
    m_currByte += (uint32)numBytes;

    return pMem;
}
