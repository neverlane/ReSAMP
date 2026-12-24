#include "AnimBlendAssocGroup.h"

#include "../Core/KeyGen.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/RwStuff/Handy.h"
#include "AnimBlendAssociation.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"

#include <tracy/Tracy.hpp>

#include <ctype.h>

CAnimBlendAssocGroup::CAnimBlendAssocGroup()
{
    m_pAnimBlock = NULL;
    m_aAssociationArray = NULL;
    m_numAssociations = 0;
    m_idOffset = 0;
    m_grpId = -1;
}

CAnimBlendAssocGroup::~CAnimBlendAssocGroup()
{
    DestroyAssociations();
}

void CAnimBlendAssocGroup::CreateAssociations(const char* pAnimBlockName)
{
    ZoneScopedN("CAnimBlendAssocGroup::CreateAssociations");

    int32 i;

    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    for (i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy* pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);

        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfoFromHashKey(pHierarchy->GetHashKey(), NULL);
        if (!pModelInfo)
        {
            m_numAssociations++;
            continue;
        }

        rw::Clump* pClump = (rw::Clump*)pModelInfo->CreateInstance();
        RpAnimBlendClumpInit(pClump);

        m_aAssociationArray[i].Init(pClump, pHierarchy);

        if (IsClumpSkinned(pClump))
            FORLIST(lnk, pClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;
        pClump->destroy();

        m_aAssociationArray[i].SetAnimId(i + m_idOffset);
        m_aAssociationArray[i].SetAnimGrp(m_grpId);
        m_numAssociations++;
    }

    m_numAssociations = m_pAnimBlock->m_numAnims;
}

void CAnimBlendAssocGroup::CreateAssociations(const char* pAnimBlockName, const char* pAnimNames, const char* pModelNames, int32 iElementSize)
{
    ZoneScopedN("CAnimBlendAssocGroup::CreateAssociations");

    int32 i, j;

    if (pModelNames == NULL)
    {
        CreateAssociations(pAnimBlockName);
        return;
    }

    // tested here as well
    if (m_aAssociationArray)
        DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    const char* pCurrModelName;
    const char* pCurrAnimName;
    int32 iCrossRefIndex;

    for (i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy* pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);

        pCurrAnimName = pAnimNames;
        iCrossRefIndex = -1;

        for (j = 0; j < m_pAnimBlock->m_numAnims; j++)
        {
            if (CKeyGen::GetUppercaseKey(pCurrAnimName) == pHierarchy->GetHashKey())
                iCrossRefIndex = j;
            pCurrAnimName += iElementSize;
        }

        if (iCrossRefIndex == -1)
            continue;

        pCurrModelName = pModelNames + iCrossRefIndex * iElementSize;

        CModelInfo::ResetModelInfoSearch();
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(pCurrModelName, NULL);
        if (pModelInfo == NULL)
            continue;

        rw::Clump* pClump = (rw::Clump*)pModelInfo->CreateInstance();
        RpAnimBlendClumpInit(pClump);

        m_aAssociationArray[m_numAssociations].Init(pClump, pHierarchy);

        if (IsClumpSkinned(pClump))
            FORLIST(lnk, pClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;
        pClump->destroy();

        m_aAssociationArray[m_numAssociations].SetAnimId(i + m_idOffset);
        m_aAssociationArray[m_numAssociations].SetAnimGrp(m_grpId);

        m_numAssociations++;
    }
}

void CAnimBlendAssocGroup::CreateAssociations(const char* pAnimBlockName, rw::Clump* pClump)
{
    ZoneScopedN("CAnimBlendAssocGroup::CreateAssociations");

    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    for (int32 i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy* pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);
        m_aAssociationArray[i].Init(pClump, pHierarchy);
        m_aAssociationArray[i].SetAnimId(i + m_idOffset);
        m_aAssociationArray[i].SetAnimGrp(m_grpId);

        m_numAssociations++;
    }

    m_numAssociations = m_pAnimBlock->m_numAnims;
}

void CAnimBlendAssocGroup::CreateAssociations(const char* pAnimBlockName, rw::Clump* pClump, const char** ppRequiredAnims, int32 num)
{
    ZoneScopedN("CAnimBlendAssocGroup::CreateAssociations");

    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[(uint32)num];
    m_numAssociations = 0;

    for (int32 i = 0; i < num; i++)
    {
        if (ppRequiredAnims[i][0] != '\0')
        {
            CAnimBlendHierarchy* pHierarchy = CAnimManager::GetAnimation(ppRequiredAnims[i], m_pAnimBlock);

            m_aAssociationArray[i].Init(pClump, pHierarchy);
            m_aAssociationArray[i].SetAnimId(i + m_idOffset);
            m_aAssociationArray[i].SetAnimGrp(m_grpId);
        }
        else
        {
            m_aAssociationArray[i].SetAnimId(-1);
            // the group set in each branch
            m_aAssociationArray[i].SetAnimGrp(m_grpId);
        }

        m_numAssociations++;
    }

    m_numAssociations = num;
}

void CAnimBlendAssocGroup::DestroyAssociations()
{
    ZoneScopedN("CAnimBlendAssocGroup::DestroyAssociations");

    if (m_aAssociationArray)
    {
        delete[] m_aAssociationArray;
        m_aAssociationArray = NULL;
        m_numAssociations = 0;
    }
}

CAnimBlendStaticAssociation* CAnimBlendAssocGroup::GetAnimation(const char* pName)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = 0; i < m_numAssociations; i++)
    {
        if (m_aAssociationArray[i].GetAnimHashKey() == hashKey)
            return &m_aAssociationArray[i];
    }

    return NULL;
}

CAnimBlendStaticAssociation* CAnimBlendAssocGroup::GetAnimation(uint32 id)
{
    id -= m_idOffset;

    return &m_aAssociationArray[id];
}

CAnimBlendAssociation* CAnimBlendAssocGroup::CopyAnimation(const char* pName)
{
    ZoneScopedN("CAnimBlendAssocGroup::CopyAnimation");

    CAnimBlendStaticAssociation* pAssoc = GetAnimation(pName);

    if (pAssoc == NULL)
        return NULL;

    CAnimManager::UncompressAnimation(pAssoc->GetAnimHierarchy());
    return new CAnimBlendAssociation(*pAssoc);
}

CAnimBlendAssociation* CAnimBlendAssocGroup::CopyAnimation(uint32 id)
{
    ZoneScopedN("CAnimBlendAssocGroup::CopyAnimation");

    CAnimBlendStaticAssociation* pAssoc = GetAnimation(id);

    if (pAssoc == NULL)
        return NULL;

    CAnimManager::UncompressAnimation(pAssoc->GetAnimHierarchy());
    return new CAnimBlendAssociation(*pAssoc);
}
