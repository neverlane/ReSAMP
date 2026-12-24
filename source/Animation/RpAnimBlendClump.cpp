#include "../Core/General.h"
#include "../Core/KeyGen.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "RpAnimBlend.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// defined in AnimManagerData.cpp
const char* ConvertBoneTag2BoneName(int32 boneTag);
int32 ConvertPedNode2BoneTag(int32 nPedNode);

static AnimBlendFrameData* pFrameDataFound;

static void FrameFindByNameCBskin(AnimBlendFrameData* pFrameData, void* pData)
{
    const char* animName = ConvertBoneTag2BoneName(pFrameData->boneTag);

    if (animName)
    {
        if (!CGeneral::faststricmp((const char*)pData, animName))
            pFrameDataFound = pFrameData;
    }
}

static void FrameFindByNameCBnonskin(AnimBlendFrameData* pFrameData, void* pData)
{
    if (!CGeneral::faststricmp((const char*)pData, GetFrameNodeName(pFrameData->pFrame)))
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData* RpAnimBlendClumpFindFrame(rw::Clump* pClump, const char* pName)
{
    ZoneScopedN("RpAnimBlendClumpFindFrame");

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    if (IsClumpSkinned(pClump))
        pAnimBlendClump->ForAllFrames(FrameFindByNameCBskin, (void*)pName);
    else
        pAnimBlendClump->ForAllFrames(FrameFindByNameCBnonskin, (void*)pName);

    return pFrameDataFound;
}

static void FrameFindByHashKeyCBskin(AnimBlendFrameData* pFrameData, void* pData)
{
    const char* animName = ConvertBoneTag2BoneName(pFrameData->boneTag);

    if (animName)
    {
        if (CKeyGen::GetUppercaseKey(animName) == (uint32)(uintptr_t)pData)
            pFrameDataFound = pFrameData;
    }
}

static void FrameFindByHashKeyCBnonskin(AnimBlendFrameData* pFrameData, void* pData)
{
    if (CKeyGen::GetUppercaseKey(GetFrameNodeName(pFrameData->pFrame)) == (uint32)(uintptr_t)pData)
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData* RpAnimBlendClumpFindFrameFromHashKey(rw::Clump* pClump, uint32 key)
{
    ZoneScopedN("RpAnimBlendClumpFindFrameFromHashKey");

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    if (IsClumpSkinned(pClump))
        pAnimBlendClump->ForAllFrames(FrameFindByHashKeyCBskin, (void*)(uintptr_t)key);
    else
        pAnimBlendClump->ForAllFrames(FrameFindByHashKeyCBnonskin, (void*)(uintptr_t)key);

    return pFrameDataFound;
}

static void FrameFindByBoneCB(AnimBlendFrameData* pFrameData, void* pData)
{
    if ((int32)(uintptr_t)pData == pFrameData->boneTag)
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData* RpAnimBlendClumpFindBone(rw::Clump* pClump, uint32 boneTag)
{
    ZoneScopedN("RpAnimBlendClumpFindBone");

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    pAnimBlendClump->ForAllFrames(FrameFindByBoneCB, (void*)(uintptr_t)boneTag);

    return pFrameDataFound;
}

static void FillFrameArrayCBnonskin(AnimBlendFrameData* pFrameData, void* pData)
{
    intptr_t id = CVisibilityPlugins::GetFrameHierarchyId(pFrameData->pFrame);
    ((AnimBlendFrameData**)pData)[id] = pFrameData;
}

static void FillFrameArrayIndiciesSkinned(rw::Clump* pClump, AnimBlendFrameData** ppFrameArray)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    rw::HAnimHierarchy* pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    for (int32 i = 1; i < MAX_PED_NODES; i++)
    {
        int32 bone = ConvertPedNode2BoneTag(i);
        int32 boneIndex = pHierarchy->getIndex(bone);
        // a custom skin missing the bone falls back to the root
        if (boneIndex < 0)
            boneIndex = 0;

        ppFrameArray[i] = &pAnimBlendClump->GetFrameDataArray()[boneIndex];
    }
}

void RpAnimBlendClumpFillFrameArray(rw::Clump* pClump, AnimBlendFrameData** ppFrameArray)
{
    ZoneScopedN("RpAnimBlendClumpFillFrameArray");

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (IsClumpSkinned(pClump))
        FillFrameArrayIndiciesSkinned(pClump, ppFrameArray);
    else
        pAnimBlendClump->ForAllFrames(FillFrameArrayCBnonskin, ppFrameArray);
}

static void FrameInitCBskin(AnimBlendFrameData* pFrameData, void* pData)
{
    pFrameData->Flags = 0;
}

static void RpAnimBlendClumpInitSkinned(rw::Clump* pClump)
{
    RpAnimBlendAllocateData(pClump);

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    rw::Atomic* pAtomic = GETATOMICFROMCLUMP(pClump);
    rw::Skin* pSkin = GETSKINFROMATOMIC(pAtomic);

    const int32 numBones = pSkin->numBones;

    pAnimBlendClump->SetNumberOfBones(numBones);

    rw::HAnimHierarchy* pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    rw::V3d BonePositions[MAX_SKIN_BONE_POSITIONS] = {0};
    SkinGetBonePositionsToTable(pClump, BonePositions);

    AnimBlendFrameData* pFrameDataArray = pAnimBlendClump->GetFrameDataArray();
    for (int32 i = 0; i < numBones; i++)
    {
        const int32 boneTag = pHierarchy->nodeInfo[i].id;
        {
            RpHAnimBlendInterpFrame* pStdKeyFrame = (RpHAnimBlendInterpFrame*)pHierarchy->interpolator->getInterpFrame(i);
            pFrameDataArray[i].pStdKeyFrame = pStdKeyFrame;
            pFrameDataArray[i].boneTag = boneTag;
        }
        pFrameDataArray[i].bonePosition = BonePositions[i];
    }

    pAnimBlendClump->ForAllFrames(FrameInitCBskin, NULL);

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION;
}

static rw::Frame* FrameForAllChildrenCountCBnonskin(rw::Frame* pFrame, void* pData)
{
    (*(int32*)pData)++;
    pFrame->forAllChildren(FrameForAllChildrenCountCBnonskin, pData);
    return pFrame;
}

static void FrameInitCBnonskin(AnimBlendFrameData* pFrameData, void* pData)
{
    pFrameData->Flags = 0;
    pFrameData->posn = pFrameData->pFrame->matrix.pos;
    pFrameData->boneTag = -1;
}

static rw::Frame* FrameForAllChildrenFillFrameArrayCBnonskin(rw::Frame* pFrame, void* pData)
{
    (*(AnimBlendFrameData**)pData)->pFrame = pFrame;
    (*(AnimBlendFrameData**)pData)++;
    pFrame->forAllChildren(FrameForAllChildrenFillFrameArrayCBnonskin, pData);

    return pFrame;
}

static void RpAnimBlendClumpInitNonSkinned(rw::Clump* pClump)
{
    int32 count = 0;

    RpAnimBlendAllocateData(pClump);

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    rw::Frame* pFrame = pClump->getFrame();

    pFrame->forAllChildren(FrameForAllChildrenCountCBnonskin, &count);

    pAnimBlendClump->SetNumberOfFrames(count);

    AnimBlendFrameData* pFrameDataArray = pAnimBlendClump->GetFrameDataArray();
    pFrame->forAllChildren(FrameForAllChildrenFillFrameArrayCBnonskin, &pFrameDataArray);

    pAnimBlendClump->ForAllFrames(FrameInitCBnonskin, NULL);

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION;
}

void RpAnimBlendClumpInit(rw::Clump* pClump)
{
    ZoneScopedN("RpAnimBlendClumpInit");

    if (IsClumpSkinned(pClump))
        RpAnimBlendClumpInitSkinned(pClump);
    else
        RpAnimBlendClumpInitNonSkinned(pClump);
}

bool RpAnimBlendClumpIsInitialized(rw::Clump* pClump)
{
    return RPANIMBLENDCLUMPDATAPTR(pClump) && RPANIMBLENDCLUMPDATAPTR(pClump)->GetNumberOfBones() != 0;
}

CAnimBlendAssociation* RpAnimBlendClumpAddAssociation(rw::Clump* pClump, CAnimBlendAssociation* pAssociation, uint32 PlayFlags, float fStartTime, float fBlendAmount)
{
    CAnimBlendClumpData* pAnimBlendClump;

    pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    AddListLink(&pAnimBlendClump->m_list, pAssociation->GetList());

    pAssociation->Start(fStartTime);
    pAssociation->SetBlendAmount(fBlendAmount);
    pAssociation->SetFlag(PlayFlags);

    return pAssociation;
}

void RpAnimBlendClumpSetBlendDeltas(rw::Clump* pClump, uint32 flag, float delta)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink* pList = pAnimBlendClump->m_list.pNext;
    ListLink* pListNext;

    while (pList)
    {
        pListNext = pList->pNext;
        CAnimBlendAssociation* pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (flag == 0 || pAnim->IsFlagSet(flag))
            pAnim->SetBlendDelta(delta);

        pList = pListNext;
    }
}

void RpAnimBlendClumpRemoveAllAssociations(rw::Clump* pClump)
{
    ZoneScopedN("RpAnimBlendClumpRemoveAllAssociations");

    RpAnimBlendClumpRemoveAssociations(pClump, 0);
}

void RpAnimBlendClumpRemoveAssociations(rw::Clump* pClump, uint32 flag)
{
    ZoneScopedN("RpAnimBlendClumpRemoveAssociations");

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink* pList = pAnimBlendClump->m_list.pNext;
    ListLink* pListNext;

    while (pList)
    {
        pListNext = pList->pNext;
        CAnimBlendAssociation* pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (flag == 0 || pAnim->IsFlagSet(flag))
            delete pAnim;

        pList = pListNext;
    }
}

CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, const char* pName)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimHashKey() == hashKey)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, uint32 id)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimId() == id)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, bool bStopFunctionConfusion, CAnimBlendHierarchy* pHierarchy)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimHierarchy() == pHierarchy)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendClumpGetMainAssociation(rw::Clump* pClump, CAnimBlendAssociation** pp2ndAnim, float* pBlendVal2nd)
{
    ZoneScopedN("RpAnimBlendClumpGetMainAssociation");

    float HighestVal = 0.0f, HighestVal2nd = 0.0f;
    CAnimBlendAssociation *pHighestAnim = NULL, *pHighestAnim2nd = NULL;

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal)
            {
                pHighestAnim2nd = pHighestAnim;
                HighestVal2nd = HighestVal;
                HighestVal = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
                pHighestAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            }
            else if (ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal2nd)
            {
                pHighestAnim2nd = ANIMBLENDASSOC_FROM_LINK(pList);
                HighestVal2nd = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
            }
        }
    }

    if (pp2ndAnim)
        *pp2ndAnim = pHighestAnim2nd;

    if (pBlendVal2nd)
        *pBlendVal2nd = HighestVal2nd;

    return pHighestAnim;
}

CAnimBlendAssociation* RpAnimBlendClumpGetMainPartialAssociation(rw::Clump* pClump)
{
    float HighestVal = 0.0f;
    CAnimBlendAssociation* pHighestAnim = NULL;

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL) && ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal)
        {
            pHighestAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            HighestVal = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
        }
    }

    return pHighestAnim;
}

CAnimBlendAssociation* RpAnimBlendClumpGetMainAssociation_N(rw::Clump* pClump, int32 N)
{
    int32 Counter = 0;

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (Counter == N)
                return ANIMBLENDASSOC_FROM_LINK(pList);
            Counter++;
        }
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendClumpGetMainPartialAssociation_N(rw::Clump* pClump, int32 N)
{
    int32 Counter = 0;

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (Counter == N)
                return ANIMBLENDASSOC_FROM_LINK(pList);
            Counter++;
        }
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendClumpGetFirstAssociation(rw::Clump* pClump, uint32 flag)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList = pAnimBlendClump->m_list.pNext;
    while (pList)
    {
        CAnimBlendAssociation* pAnim = ANIMBLENDASSOC_FROM_LINK(pList);
        if (pAnim->IsFlagSet(flag))
            return pAnim;
        pList = pList->pNext;
    }

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendGetNextAssociation(CAnimBlendAssociation* pAssociation)
{
    ListLink* pNextLink = pAssociation->GetList()->pNext;

    if (pNextLink)
        return ANIMBLENDASSOC_FROM_LINK(pNextLink);

    return NULL;
}

CAnimBlendAssociation* RpAnimBlendGetNextAssociation(CAnimBlendAssociation* pAssociation, uint32 flag)
{
    ListLink* pList = pAssociation->GetList()->pNext;

    while (pList)
    {
        CAnimBlendAssociation* pAnim = ANIMBLENDASSOC_FROM_LINK(pList);
        if (pAnim->IsFlagSet(flag))
            return pAnim;
        pList = pList->pNext;
    }

    return NULL;
}

void RpAnimBlendClumpPauseAllAnimations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        ANIMBLENDASSOC_FROM_LINK(pList)->ClearFlag(ABA_FLAG_ISPLAYING);
}

void RpAnimBlendClumpUnPauseAllAnimations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink* pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        ANIMBLENDASSOC_FROM_LINK(pList)->SetFlag(ABA_FLAG_ISPLAYING);
}

int32 RpAnimBlendClumpGetNumAssociations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink* pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        count++;

    return count;
}

int32 RpAnimBlendClumpGetNumPartialAssociations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink* pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
            count++;
    }

    return count;
}

int32 RpAnimBlendClumpGetNumNonPartialAssociations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink* pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
            count++;
    }

    return count;
}

CAnimBlendAssociation* RpAnimBlendClumpExtractAssociations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink* pList = pAnimBlendClump->m_list.pNext;
    CAnimBlendAssociation* pAssoc = ANIMBLENDASSOC_FROM_LINK(pList);

    pAnimBlendClump->m_list.pNext = NULL;
    pList->pPrev = NULL;

    return pAssoc;
}

void RpAnimBlendClumpGiveAssociations(rw::Clump* pClump, CAnimBlendAssociation* pAssociations)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    RpAnimBlendClumpRemoveAllAssociations(pClump);

    pAnimBlendClump->m_list.pNext = pAssociations->GetList();
    pAssociations->GetList()->pPrev = &pAnimBlendClump->m_list;
}
