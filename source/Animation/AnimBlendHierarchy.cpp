#include "AnimBlendHierarchy.h"

#include "../Core/KeyGen.h"
#include "../Core/MemoryMgr.h"
#include "AnimManager.h"

#include <tracy/Tracy.hpp>

CAnimBlendHierarchy::CAnimBlendHierarchy() :
    m_NumSequences(0), m_pSequences(NULL), m_bIsCompressed(false), m_animBlock(-1), m_bRunCompressed(false), m_fTotalTime(0.0f), m_pLink(NULL)
{}

CAnimBlendHierarchy::~CAnimBlendHierarchy()
{
    RemoveAnimSequences();
}

void CAnimBlendHierarchy::Shutdown()
{
    RemoveAnimSequences();
    m_bIsCompressed = false;
}

void CAnimBlendHierarchy::SetName(const char* pName)
{
    m_hashKey = CKeyGen::GetUppercaseKey(pName);
}

void CAnimBlendHierarchy::CalcTotalTime()
{
    int32 i, j;

    m_fTotalTime = 0.0f;

    for (j = 0; j < m_NumSequences; j++)
    {
        CAnimBlendSequence* pAnimSeq = &m_pSequences[j];
        if (pAnimSeq->GetNumKeyFrames() < 1)
            continue;

        float time = pAnimSeq->GetKeyFrame(pAnimSeq->GetNumKeyFrames() - 1).m_fDeltaTime;
        if (time > m_fTotalTime)
            m_fTotalTime = time;

        for (i = pAnimSeq->GetNumKeyFrames() - 1; i >= 1; i--)
            pAnimSeq->GetKeyFrame(i).m_fDeltaTime = pAnimSeq->GetKeyFrame(i).m_fDeltaTime - pAnimSeq->GetKeyFrame(i - 1).m_fDeltaTime;
    }
}

void CAnimBlendHierarchy::CalcTotalTimeCompressed()
{
    int32 i, j;

    m_fTotalTime = 0.0f;

    for (j = 0; j < m_NumSequences; j++)
    {
        CAnimBlendSequence* pAnimSeq = &m_pSequences[j];
        if (pAnimSeq->GetNumKeyFrames() < 1)
            continue;

        float time = DecompressKeyframeTimeFloat(pAnimSeq->GetCompressedKeyFrame(pAnimSeq->GetNumKeyFrames() - 1).m_fDeltaTime);
        if (time > m_fTotalTime)
            m_fTotalTime = time;

        for (i = pAnimSeq->GetNumKeyFrames() - 1; i >= 1; i--)
            pAnimSeq->GetCompressedKeyFrame(i).m_fDeltaTime = pAnimSeq->GetCompressedKeyFrame(i).m_fDeltaTime - pAnimSeq->GetCompressedKeyFrame(i - 1).m_fDeltaTime;
    }
}

void CAnimBlendHierarchy::RemoveQuaternionFlips()
{
    for (int32 i = 0; i < m_NumSequences; i++)
        m_pSequences[i].RemoveQuaternionFlips();
}

uint8* CAnimBlendHierarchy::AllocSequenceBlock(bool bAsCompressed)
{
    uint32 uiSize = 0;

    for (int32 i = 0; i < m_NumSequences; i++)
        uiSize += m_pSequences[i].GetDataSize(bAsCompressed);

    uint8* pData = (uint8*)CMemoryMgr::Malloc(uiSize, 0);
    return pData;
}

uint8* CAnimBlendHierarchy::GetSequenceBlock()
{
    if (m_pSequences[0].IsFlagSet(ABS_FLAG_DOESNT_OWN_KEYMEM))
    {
        if (m_pSequences[0].IsFlagSet(ABS_FLAG_ISCOMPRESSED))
            return (uint8*)&m_pSequences[0].GetCompressedKeyFrame(0);
        else
            return (uint8*)&m_pSequences[0].GetKeyFrame(0);
    }

    return NULL;
}

void CAnimBlendHierarchy::RemoveAnimSequences()
{
    uint8* pHeader = NULL;
    if (m_pSequences)
        pHeader = GetSequenceBlock();

    CAnimManager::RemoveFromUncompressedCache(this);

    if (m_pSequences)
        delete[] m_pSequences;

    m_pSequences = NULL;
    m_NumSequences = 0;
    m_fTotalTime = 0.0f;

    if (pHeader)
        CMemoryMgr::Free(pHeader);
}

void CAnimBlendHierarchy::Uncompress()
{
    ZoneScopedN("CAnimBlendHierarchy::Uncompress");

    uint8* pNewBlock = AllocSequenceBlock(false);
    uint8* pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].Uncompress(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(false);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);

    m_bIsCompressed = false;

    if (m_fTotalTime == 0.0f)
    {
        RemoveQuaternionFlips();
        CalcTotalTime();
    }
}

void CAnimBlendHierarchy::CompressKeyframes()
{
    ZoneScopedN("CAnimBlendHierarchy::CompressKeyframes");

    uint8* pNewBlock = AllocSequenceBlock(true);
    uint8* pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].CompressKeyframes(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(true);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);
}

void CAnimBlendHierarchy::RemoveUncompressedData()
{
    ZoneScopedN("CAnimBlendHierarchy::RemoveUncompressedData");

    uint8* pNewBlock = AllocSequenceBlock(true);
    uint8* pHeader = GetSequenceBlock();

    for (int32 i = 0; i < m_NumSequences; i++)
    {
        m_pSequences[i].RemoveUncompressedData(pNewBlock);
        pNewBlock += m_pSequences[i].GetDataSize(true);
    }

    if (pHeader)
        CMemoryMgr::Free(pHeader);

    m_bIsCompressed = true;
}
