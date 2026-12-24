#include "AnimBlendClumpData.h"

#include "../Core/MemoryMgr.h"

CAnimBlendClumpData::CAnimBlendClumpData() throw()
{
    m_numFrames = 0;
    m_pExtractedVelocity = NULL;
    m_pFrameDataArray = NULL;
    ClearListLink(&m_list);
}

CAnimBlendClumpData::~CAnimBlendClumpData()
{
    RemoveListLink(&m_list);

    if (m_pFrameDataArray)
        CMemoryMgr::FreeAlign(m_pFrameDataArray);
}

void CAnimBlendClumpData::SetNumberOfBones(int32 num)
{
    if (m_pFrameDataArray)
        CMemoryMgr::FreeAlign(m_pFrameDataArray);

    m_pFrameDataArray =
        (AnimBlendFrameData*)CMemoryMgr::MallocAlign((((num * sizeof(AnimBlendFrameData) - 1) / ANIM_BLEND_ALIGNMENT) + 1) * ANIM_BLEND_ALIGNMENT, ANIM_BLEND_ALIGNMENT, 0);
    m_numBones = num;
}

void CAnimBlendClumpData::ForAllFrames(AnimBlendFrameCallback cb, void* pData)
{
    for (int32 i = 0; i < m_numFrames; i++)
        cb(&m_pFrameDataArray[i], pData);
}
