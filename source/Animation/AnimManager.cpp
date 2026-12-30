#include "AnimManager.h"

#include "../Core/FileMgr.h"
#include "../Core/KeyGen.h"
#include "../Core/MemoryMgr.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../World/Streaming/Streaming.h"
#include "AnimBlendAssocGroup.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "PedAnims.h"
#include "RpAnimBlend.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

CAnimBlendHierarchy CAnimManager::ms_aAnimations[NUM_ANIMATIONS];
CAnimBlock CAnimManager::ms_aAnimBlocks[NUM_ANIM_BLOCKS];
CAnimBlendAssocGroup* CAnimManager::ms_aAnimAssocGroups;
int32 CAnimManager::ms_numAnimBlocks;
int32 CAnimManager::ms_numAnimations;
CLinkList<CAnimBlendHierarchy*> CAnimManager::ms_animCache;
int32 CAnimManager::ms_numAnimAssocDefinitions;

void CAnimManager::Initialise()
{
    ms_numAnimations = 0;
    ms_numAnimBlocks = 0;
    ms_numAnimAssocDefinitions = 118;
    ms_animCache.Init(50);
    ReadAnimAssociationDefinitions();
    RegisterAnimBlock("ped");
}

void CAnimManager::ReadAnimAssociationDefinitions()
{
    bool loadingAnims = false;
    char* pLine;
    FILE* fid;
    char name[32];
    char file[32];
    char type[32];
    int32 numAnims;
    CAnimManager::AnimAssocDefinition* pDef = NULL;

    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\ANIMGRP.DAT"), "rb");

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!loadingAnims)
        {
            sscanf(pLine, "%31s %31s %31s %d", name, file, type, &numAnims);
            const int32 maxAnims = sizeof(aStdAnimDescs) / sizeof(aStdAnimDescs[0]);
            if (numAnims < 0 || numAnims > maxAnims)
            {
                CFileMgr::LogError("animation group %s says it has %d animations, there can be %d", name, numAnims, maxAnims);
                numAnims = numAnims < 0 ? 0 : maxAnims;
            }
            pDef = AddAnimAssocDefinition(name, file, 7, numAnims, aStdAnimDescs);
            loadingAnims = true;
        }
        else
        {
            if (sscanf(pLine, "%31s", name) == 1)
            {
                if (!strcmp(name, "end"))
                    loadingAnims = false;
                else if (pDef)
                    AddAnimToAssocDefinition(pDef, name);
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void CAnimManager::Shutdown()
{
    int32 i;
    for (i = 0; i < NUM_ANIM_BLOCKS; i++)
        CStreaming::RemoveAnimations(i);

    for (i = 0; i < ms_numAnimations; i++)
    {
        ms_aAnimations[i].Shutdown();
    }

    ms_animCache.Shutdown();

    delete[] ms_aAnimAssocGroups;
}

void CAnimManager::UncompressAnimation(CAnimBlendHierarchy* pAnim)
{
    ZoneScopedN("CAnimManager::UncompressAnimation");

    CLink<CAnimBlendHierarchy*>* pLink;

    if (pAnim->IsRunningCompressed())
    {
        if (pAnim->GetTotalTime() == 0.0f)
            pAnim->CalcTotalTimeCompressed();
        return;
    }

    if (pAnim->IsUncompressed())
    {
        pLink = pAnim->GetLinkPtr();
        if (pLink)
        {
            pLink->Remove();
            ms_animCache.GetFirst()->Insert(pLink);
        }
    }
    else
    {
        pLink = ms_animCache.Insert(pAnim);
        if (pLink == NULL)
        {
            CLink<CAnimBlendHierarchy*>* pOldLink = ms_animCache.GetLast()->GetPrevious();
            pOldLink->item->RemoveUncompressedData();
            ms_animCache.Remove(pOldLink);
            pOldLink->item->SetLinkPtr(NULL);
            pLink = ms_animCache.Insert(pAnim);
        }
        pAnim->SetLinkPtr(pLink);
        pAnim->Uncompress();
    }
}

void CAnimManager::RemoveFromUncompressedCache(CAnimBlendHierarchy* pAnim)
{
    CLink<CAnimBlendHierarchy*>* pLink = pAnim->GetLinkPtr();
    if (pLink)
    {
        ms_animCache.Remove(pLink);
        pAnim->SetLinkPtr(NULL);
    }
}

CAnimBlock* CAnimManager::GetAnimationBlock(const char* pName)
{
    for (int32 i = 0; i < ms_numAnimBlocks; i++)
    {
        if (!StrICmp(ms_aAnimBlocks[i].m_name, pName))
            return &ms_aAnimBlocks[i];
    }
    return NULL;
}

int32 CAnimManager::GetAnimationBlockIndex(const char* pName)
{
    CAnimBlock* pAnimBlock = GetAnimationBlock(pName);
    if (pAnimBlock == NULL)
        return -1;

    return (int32)(pAnimBlock - ms_aAnimBlocks);
}

AssocGroupId CAnimManager::GetFirstAssocGroup(const char* pName)
{
    for (int32 i = 0; i < ANIM_NUM_ASSOCGROUPS; i++)
    {
        if (!StrICmp(ms_aAnimAssocDefinitions[i].pBlockName, pName))
            return (AssocGroupId)i;
    }
    return ANIM_NUM_ASSOCGROUPS;
}

CAnimBlendHierarchy* CAnimManager::GetAnimation(const char* pName, const CAnimBlock* pAnimBlock)
{
    return GetAnimation(CKeyGen::GetUppercaseKey(pName), pAnimBlock);
}

CAnimBlendHierarchy* CAnimManager::GetAnimation(uint32 hashKey, const CAnimBlock* pAnimBlock)
{
    CAnimBlendHierarchy* pAnim = &ms_aAnimations[pAnimBlock->m_animIndex];
    for (int32 i = 0; i < pAnimBlock->m_numAnims; i++)
    {
        if (pAnim->GetHashKey() == hashKey)
            return pAnim;
        pAnim++;
    }
    return NULL;
}

const char* CAnimManager::GetAnimGroupName(AssocGroupId groupId)
{
    return ms_aAnimAssocDefinitions[groupId].pName;
}

const char* CAnimManager::GetAnimBlockName(AssocGroupId groupId)
{
    return ms_aAnimAssocDefinitions[groupId].pBlockName;
}

CAnimBlendAssociation* CAnimManager::CreateAnimAssociation(AssocGroupId groupId, AnimationId animId)
{
    return ms_aAnimAssocGroups[groupId].CopyAnimation(animId);
}

CAnimBlendStaticAssociation* CAnimManager::GetAnimAssociation(AssocGroupId groupId, AnimationId animId)
{
    return ms_aAnimAssocGroups[groupId].GetAnimation(animId);
}

CAnimBlendStaticAssociation* CAnimManager::GetAnimAssociation(AssocGroupId groupId, const char* pName)
{
    return ms_aAnimAssocGroups[groupId].GetAnimation(pName);
}

CAnimBlendAssociation* CAnimManager::AddAnimation(rw::Clump* pClump, AssocGroupId groupId, AnimationId animId)
{
    ZoneScopedN("CAnimManager::AddAnimation");

    PedAnimationQueued(pClump, groupId, animId, -1.0f);
    CAnimBlendAssociation* pAssociation = CreateAnimAssociation(groupId, animId);
    CAnimBlendAssociation* pSyncAnim = NULL;

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
    {
        ListLink* pList = pAnimBlendClump->GetList();
        while ((pList = pList->pNext) != NULL)
        {
            pSyncAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            if (pSyncAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                break;
        }

        if (pList)
        {
            pAssociation->SyncAnimation(pSyncAnim);
            pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            pAssociation->Start(0.0f);
        }
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation* CAnimManager::AddAnimation(rw::Clump* pClump, CAnimBlendHierarchy* pHier, int32 flags)
{
    ZoneScopedN("CAnimManager::AddAnimation");

    CAnimBlendAssociation* pAssociation = new CAnimBlendAssociation(pClump, pHier);
    CAnimBlendAssociation* pSyncAnim = NULL;

    pAssociation->SetFlags(flags);
    pAssociation->ReferenceAnimBlock();
    UncompressAnimation(pHier);

    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
    {
        ListLink* pList = pAnimBlendClump->GetList();
        while ((pList = pList->pNext) != NULL)
        {
            pSyncAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            if (pSyncAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                break;
        }

        if (pList)
        {
            pAssociation->SyncAnimation(pSyncAnim);
            pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            pAssociation->Start(0.0f);
        }
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation* CAnimManager::AddAnimationAndSync(rw::Clump* pClump, CAnimBlendAssociation* pSyncAnim, AssocGroupId groupId, AnimationId animId)
{
    ZoneScopedN("CAnimManager::AddAnimationAndSync");

    CAnimBlendAssociation* pAssociation = CreateAnimAssociation(groupId, animId);
    CAnimBlendClumpData* pAnimBlendClump;

    pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED) && pSyncAnim)
    {
        pAssociation->SyncAnimation(pSyncAnim);
        pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation* CAnimManager::BlendAnimation(rw::Clump* pClump, CAnimBlendHierarchy* pHier, int32 flags, float delta)
{
    ZoneScopedN("CAnimManager::BlendAnimation");

    int32 numAnims = 0;
    CAnimBlendAssociation* pAnim;
    CAnimBlendAssociation* pNewAnim = NULL;
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    bool isPartial = (flags & ABA_FLAG_ISPARTIAL) != 0;

    ListLink* pList = pAnimBlendClump->GetList();
    while ((pList = pList->pNext) != NULL)
    {
        pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (pAnim->GetAnimHierarchy() && pAnim->GetAnimHierarchy() == pHier)
        {
            pNewAnim = pAnim;
        }
        else if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) == isPartial)
        {
            if (pAnim->GetBlendAmount() > 0.0f)
            {
                if (-delta * pAnim->GetBlendAmount() < pAnim->GetBlendDelta() || !isPartial ||
                    (pAnim->GetAnimHierarchy()->GetAnimBlock() == pHier->GetAnimBlock() && pAnim->GetAnimHierarchy()->GetAnimBlock()))
                {
                    pAnim->SetBlendDelta(CMaths::Min(-ANIM_BLEND_OUT_MIN_DELTA, -delta * pAnim->GetBlendAmount()));
                }
            }
            else
            {
                pAnim->SetBlendDelta(-1.0f);
            }
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            numAnims = 1;
        }
    }

    if (pNewAnim == NULL)
    {
        pNewAnim = new CAnimBlendAssociation(pClump, pHier);
        pNewAnim->SetFlags(flags);
        pNewAnim->ReferenceAnimBlock();
        UncompressAnimation(pHier);
        AddListLink(pAnimBlendClump->GetList(), pNewAnim->GetList());
        pNewAnim->Start(0.0f);

        if (numAnims == 0 && !isPartial)
        {
            pNewAnim->SetBlendAmount(1.0f);
            return pNewAnim;
        }
        pNewAnim->SetBlendAmount(0.0f);
        pNewAnim->SetBlendDelta(delta);
    }
    else
    {
        pNewAnim->SetBlendDelta((1.0f - pNewAnim->GetBlendAmount()) * delta);
        if (pNewAnim->GetCurrentTime() == pNewAnim->GetTotalTime())
            pNewAnim->Start(0.0f);
    }

    UncompressAnimation(pNewAnim->GetAnimHierarchy());
    return pNewAnim;
}

CAnimBlendAssociation* CAnimManager::BlendAnimation(rw::Clump* pClump, AssocGroupId groupId, AnimationId animId, float delta)
{
    ZoneScopedN("CAnimManager::BlendAnimation");

    PedAnimationQueued(pClump, groupId, animId, delta);
    int32 numAnims = 0;
    CAnimBlendAssociation* pAnim;
    CAnimBlendAssociation* pNewAnim = NULL;
    CAnimBlendAssociation* pSyncAnim = NULL;
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    bool isSync = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_ISSYNCRONISED);
    bool isPartial = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_ISPARTIAL);
    bool isFacial = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_FACIAL);

    ListLink* pList;
    for (pList = pAnimBlendClump->GetList()->pNext; pList != NULL; pList = pList->pNext)
    {
        pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (isSync && pAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
            pSyncAnim = pAnim;

        if (pAnim->GetAnimId() == animId && pAnim->GetAnimGrp() == groupId)
        {
            pNewAnim = pAnim;
        }
        else if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) == isPartial)
        {
            bool blendOut = TRUE;
            if (isFacial)
            {
                if (!pAnim->IsFlagSet(ABA_FLAG_FACIAL))
                    blendOut = FALSE;
            }
            else
            {
                if (pAnim->IsFlagSet(ABA_FLAG_FACIAL))
                    blendOut = FALSE;
            }
            if (blendOut)
            {
                if (pAnim->GetBlendAmount() > 0.0f)
                {
                    if (-delta * pAnim->GetBlendAmount() < pAnim->GetBlendDelta() || !isPartial)
                        pAnim->SetBlendDelta(CMaths::Min(-ANIM_BLEND_OUT_MIN_DELTA, -delta * pAnim->GetBlendAmount()));
                }
                else
                {
                    pAnim->SetBlendDelta(-1.0f);
                }
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                numAnims = 1;
            }
        }
    }

    if (pNewAnim == NULL)
    {
        pNewAnim = AddAnimationAndSync(pClump, pSyncAnim, groupId, animId);

        if (numAnims == 0 && !isPartial)
        {
            pNewAnim->SetBlendAmount(1.0f);
            return pNewAnim;
        }
        pNewAnim->SetBlendAmount(0.0f);
        pNewAnim->SetBlendDelta(delta);
    }
    else
    {
        pNewAnim->SetBlendDelta((1.0f - pNewAnim->GetBlendAmount()) * delta);
        if (pNewAnim->GetCurrentTime() == pNewAnim->GetTotalTime())
            pNewAnim->Start(0.0f);
    }

    UncompressAnimation(pNewAnim->GetAnimHierarchy());
    return pNewAnim;
}

void CAnimManager::LoadAnimFiles()
{
    ZoneScopedN("CAnimManager::LoadAnimFiles");

    LoadAnimFile("ANIM\\PED.IFP");

    ms_aAnimAssocGroups = new CAnimBlendAssocGroup[(uint32)ms_numAnimAssocDefinitions];

    CreateAnimAssocGroups();
}

CAnimManager::AnimAssocDefinition* CAnimManager::AddAnimAssocDefinition(const char* pName, const char* pFile, uint32 modelId, uint32 numAnims,
                                                                        CAnimManager::AnimDescriptor* pAnimDescs)
{
    while (ms_numAnimAssocDefinitions < NUM_ANIM_ASSOC_DEFINITIONS && ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions].pName[0] != '\0')
        ms_numAnimAssocDefinitions++;

    if (ms_numAnimAssocDefinitions >= NUM_ANIM_ASSOC_DEFINITIONS)
    {
        CFileMgr::LogError("animation group %s isn't added: there's room for %d of them", pName, NUM_ANIM_ASSOC_DEFINITIONS);
        return NULL;
    }

    AnimAssocDefinition* pDef = &ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions];

    StrCopy(pDef->pName, pName);
    StrCopy(pDef->pBlockName, pFile);
    pDef->associatedClumpId = modelId;
    pDef->numReqAnims = numAnims;
    pDef->aAnimDesc = pAnimDescs;

    pDef->aReqAnims = new const char*[numAnims];
    char* pAnimNames = new char[numAnims * ANIM_NAME_LENGTH];
    for (int32 i = 0; (uint32)i < numAnims; i++)
    {
        pDef->aReqAnims[i] = &pAnimNames[i * ANIM_NAME_LENGTH];
        ((char*)pDef->aReqAnims[i])[0] = '\0';
    }

    ms_numAnimAssocDefinitions++;
    if (ms_numAnimAssocDefinitions < NUM_ANIM_ASSOC_DEFINITIONS)
        ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions].pName[0] = '\0';

    return pDef;
}

void CAnimManager::AddAnimToAssocDefinition(CAnimManager::AnimAssocDefinition* pDef, const char* pName)
{
    uint32 i = 0;
    while (i < pDef->numReqAnims && pDef->aReqAnims[i][0] != '\0')
        i++;

    // more names than the group's line says it has
    if (i >= pDef->numReqAnims)
        return;

    StrCopy((char*)pDef->aReqAnims[i], ANIM_NAME_LENGTH, pName);
}

void CAnimManager::CreateAnimAssocGroups()
{
    ZoneScopedN("CAnimManager::CreateAnimAssocGroups");

    for (int32 i = 0; i < ms_numAnimAssocDefinitions; i++)
    {
        CAnimBlock* pAnimBlock = GetAnimationBlock(ms_aAnimAssocDefinitions[i].pBlockName);
        if (pAnimBlock == NULL || !pAnimBlock->m_loaded)
            continue;

        if (ms_aAnimAssocGroups[i].IsCreated())
            continue;

        CBaseModelInfo* pModelInfo;
        rw::Clump* pClump = NULL;
        int32 modelId = ms_aAnimAssocDefinitions[i].associatedClumpId;
        if (modelId != -1)
        {
            pModelInfo = CModelInfo::GetModelInfo(modelId);
            pClump = (rw::Clump*)pModelInfo->CreateInstance();
            RpAnimBlendClumpInit(pClump);
        }

        ms_aAnimAssocGroups[i].SetGroupId(i);
        ms_aAnimAssocGroups[i].SetIdOffset(ms_aAnimAssocDefinitions[i].aAnimDesc[0].id);
        ms_aAnimAssocGroups[i].CreateAssociations(ms_aAnimAssocDefinitions[i].pBlockName, pClump, ms_aAnimAssocDefinitions[i].aReqAnims, ms_aAnimAssocDefinitions[i].numReqAnims);

        for (uint32 j = 0; j < (uint32)ms_aAnimAssocGroups[i].GetNumAnimations(); j++)
        {
            CAnimManager::AnimDescriptor& animDesc = ms_aAnimAssocDefinitions[i].aAnimDesc[j];
            CAnimBlendStaticAssociation* pAssoc = ms_aAnimAssocGroups[i].GetAnimation(animDesc.id);
            pAssoc->SetFlag(animDesc.defaultFlags);
        }

        if (pClump)
        {
            if (IsClumpSkinned(pClump))
                FORLIST(lnk, pClump->atomics) if (!AtomicRemoveAnimFromSkinCB(rw::Atomic::fromClump(lnk), NULL)) break;
            pClump->destroy();
        }
    }
}

typedef struct
{
    char tag[4];
    int32 size;
} IFFBlockHeader;

// the old format's INFO block: the animation count (an int32), then the block's name
#define IFF_INFO_BLOCK_MAX_SIZE 256

#define ROUNDSIZE(size)                                                                                                                                                            \
    if ((size) & 3)                                                                                                                                                                \
    (size) += 4 - ((size) & 3)

CAnimBlock* CAnimManager::AddAnimBlock(const char* pName)
{
    CAnimBlock* pAnimBlock = GetAnimationBlock(pName);
    if (pAnimBlock == NULL)
    {
        if (ms_numAnimBlocks >= NUM_ANIM_BLOCKS)
            return NULL;

        pAnimBlock = &ms_aAnimBlocks[ms_numAnimBlocks++];
        pAnimBlock->SetName(pName);
        pAnimBlock->m_numAnims = 0;
        pAnimBlock->m_firstAssocGroup = GetFirstAssocGroup(pAnimBlock->m_name);
    }
    return pAnimBlock;
}

// a block keeps its range of ms_aAnimations across reloads, a file that grew since (a mod swapped in) gets a new one
bool CAnimManager::ReserveAnimations(CAnimBlock* pAnimBlock, int32 numAnims)
{
    if (numAnims < 0)
        return false;

    if (pAnimBlock->m_numAnims == 0 || numAnims > pAnimBlock->m_numAnims)
    {
        if (numAnims > NUM_ANIMATIONS - ms_numAnimations)
            return false;
        pAnimBlock->m_animIndex = ms_numAnimations;
        ms_numAnimations += numAnims;
    }
    pAnimBlock->m_numAnims = numAnims;
    return true;
}

int32 CAnimManager::RegisterAnimBlock(const char* pName)
{
    CAnimBlock* pAnimBlock = AddAnimBlock(pName);
    return pAnimBlock ? (int32)(pAnimBlock - ms_aAnimBlocks) : -1;
}

// the ANP2/ANP3 path comes first and returns; the old format's KRT0 keys have no clamps here
void CAnimManager::LoadAnimFile(rw::Stream* pStream, bool bLoadCompressed, const char (*pLoadUncompressed)[ANIM_UNCOMPRESSED_NAME_LENGTH])
{
    ZoneScopedN("CAnimManager::LoadAnimFile");

    IFFBlockHeader anpkblock;
    IFFBlockHeader dganblock;
    IFFBlockHeader block;
    char blockData[IFF_INFO_BLOCK_MAX_SIZE];
    // size and animSize only add up RwStreamRead's results and are never read
    int32 size, animSize;
    int32 animIndex;
    bool bLoadThisAnimCompressed;

    pStream->read8(&anpkblock, sizeof(IFFBlockHeader));

    if (!strncmp(anpkblock.tag, "ANP2", 4) || !strncmp(anpkblock.tag, "ANP3", 4))
    {
        bool bBlockAllocInfo = false;

        enum AnimKeyType
        {
            TYPE_UNKNOWN,
            TYPE_ROT,
            TYPE_ROT_TRANS,
            TYPE_ROT_COMPRESSED,
            TYPE_ROT_TRANS_COMPRESSED
        };

        if (!strncmp(anpkblock.tag, "ANP3", 4))
            bBlockAllocInfo = true;

        char cNameBuffer[ANIM_NAME_LENGTH];
        int32 iNumAnims;
        int32 i, j;
        CAnimBlock* pAnimBlock;

        pStream->read8(cNameBuffer, ANIM_NAME_LENGTH);
        pStream->read8(&iNumAnims, sizeof(int32));

        pAnimBlock = AddAnimBlock(cNameBuffer);
        if (!pAnimBlock || !ReserveAnimations(pAnimBlock, iNumAnims))
            return;

        pAnimBlock->m_loaded = true;

        animIndex = pAnimBlock->m_animIndex;

        for (i = 0; i < iNumAnims; i++)
        {
            int32 iNumNodes;
            int32 iAllocSize;
            int32 iFlags;
            uint8* pPreAlloc = NULL;

            enum
            {
                CANIMBLEN_FLAG_NONE,
                CANIMBLEN_FLAG_COMPRESSED
            };

            CAnimBlendHierarchy* pAnim = &ms_aAnimations[animIndex++];

            pStream->read8(cNameBuffer, ANIM_NAME_LENGTH);
            pStream->read8(&iNumNodes, sizeof(int32));

            if (bBlockAllocInfo)
            {
                pStream->read8(&iAllocSize, sizeof(int32));
                pStream->read8(&iFlags, sizeof(int32));

                if (iFlags & CANIMBLEN_FLAG_COMPRESSED)
                    pAnim->SetCompressed(true);
                else
                    pAnim->SetCompressed(false);

                pPreAlloc = (uint8*)CMemoryMgr::Malloc(iAllocSize, 0);
            }

            pAnim->SetName(cNameBuffer);
            pAnim->SetAnimBlock((int32)(pAnimBlock - ms_aAnimBlocks));
            pAnim->SetRunCompressed(false);
            pAnim->SetNumSequences(iNumNodes);
            pAnim->SetAnimSequences(new CAnimBlendSequence[(uint32)iNumNodes]);

            bool bFirstNode = true;

            for (j = 0; j < iNumNodes; j++)
            {
                int32 iNumKeys, iType, iBoneTag;

                pStream->read8(cNameBuffer, ANIM_NAME_LENGTH);
                pStream->read8(&iType, sizeof(int32));
                pStream->read8(&iNumKeys, sizeof(int32));
                pStream->read8(&iBoneTag, sizeof(int32));

                CAnimBlendSequence* pAnimSeq = pAnim->GetAnimSequence(j);

                pAnimSeq->SetName(cNameBuffer);
                pAnimSeq->SetBoneTag(iBoneTag);

                if (bFirstNode)
                {
                    bFirstNode = false;
                    if ((iType == TYPE_ROT) || (iType == TYPE_ROT_TRANS))
                        pAnim->SetCompressed(false);
                    else
                        pAnim->SetCompressed(true);
                }

                switch (iType)
                {
                    case TYPE_ROT:
                        pAnimSeq->SetNumFrames(iNumKeys, false, false, pPreAlloc);
                        pStream->read8(&pAnimSeq->GetKeyFrame(0), iNumKeys * sizeof(CAnimBlendKeyFrameNoTrans));
                        if (bBlockAllocInfo)
                            pPreAlloc += iNumKeys * sizeof(CAnimBlendKeyFrameNoTrans);
                        break;
                    case TYPE_ROT_TRANS:
                        pAnimSeq->SetNumFrames(iNumKeys, true, false, pPreAlloc);
                        pStream->read8(&pAnimSeq->GetKeyFrame(0), iNumKeys * sizeof(CAnimBlendKeyFrame));
                        if (bBlockAllocInfo)
                            pPreAlloc += iNumKeys * sizeof(CAnimBlendKeyFrame);
                        break;
                    case TYPE_ROT_COMPRESSED:
                        pAnimSeq->SetNumFrames(iNumKeys, false, true, pPreAlloc);
                        pStream->read8(&pAnimSeq->GetCompressedKeyFrame(0), iNumKeys * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
                        if (bBlockAllocInfo)
                            pPreAlloc += iNumKeys * sizeof(CCompressedAnimBlendKeyFrameNoTrans);
                        break;
                    case TYPE_ROT_TRANS_COMPRESSED:
                        pAnimSeq->SetNumFrames(iNumKeys, true, true, pPreAlloc);
                        pStream->read8(&pAnimSeq->GetCompressedKeyFrame(0), iNumKeys * sizeof(CCompressedAnimBlendKeyFrame));
                        if (bBlockAllocInfo)
                            pPreAlloc += iNumKeys * sizeof(CCompressedAnimBlendKeyFrame);
                        break;
                }

                if (bBlockAllocInfo)
                    pAnimSeq->SetFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
            }

            if (pAnim->IsUncompressed())
            {
                pAnim->RemoveQuaternionFlips();
                pAnim->CalcTotalTime();
            }
        }

        return;
    }

    ROUNDSIZE(anpkblock.size);

    size = 0;
    size += pStream->read8(&block, sizeof(IFFBlockHeader));

    ROUNDSIZE(block.size);

    size += pStream->read8(blockData, block.size);

    CAnimBlock* pAnimBlock = AddAnimBlock(blockData + sizeof(int32));
    if (!pAnimBlock || !ReserveAnimations(pAnimBlock, *(int32*)blockData))
        return;

    pAnimBlock->m_loaded = true;

    animIndex = pAnimBlock->m_animIndex;

    for (int32 anim = 0; anim < pAnimBlock->m_numAnims; anim++)
    {
        size += pStream->read8(&block, sizeof(IFFBlockHeader));

        ROUNDSIZE(block.size);

        size += pStream->read8(blockData, block.size);

        CAnimBlendHierarchy* pAnim = &ms_aAnimations[animIndex++];

        pAnim->SetName(blockData);
        pAnim->SetAnimBlock((int32)(pAnimBlock - ms_aAnimBlocks));

        bLoadThisAnimCompressed = bLoadCompressed;
        if (pLoadUncompressed)
        {
            int32 i = 0;
            while (pLoadUncompressed[i][0] != '\0')
            {
                if (CKeyGen::GetUppercaseKey(pLoadUncompressed[i]) == pAnim->GetHashKey())
                    bLoadThisAnimCompressed = false;
                i++;
            }
        }

        pAnim->SetCompressed(bLoadThisAnimCompressed);
        pAnim->SetRunCompressed(false);

        animSize = 0;
        size += pStream->read8(&dganblock, sizeof(IFFBlockHeader));

        ROUNDSIZE(dganblock.size);

        animSize += pStream->read8(&block, sizeof(IFFBlockHeader));

        ROUNDSIZE(block.size);

        animSize += pStream->read8(blockData, block.size);

        int32 iNumNodes = *(int32*)blockData;

        pAnim->SetNumSequences(iNumNodes);
        pAnim->SetAnimSequences(new CAnimBlendSequence[(uint32)iNumNodes]);

        for (int32 node = 0; node < iNumNodes; node++)
        {
            animSize += pStream->read8(&block, sizeof(IFFBlockHeader));

            ROUNDSIZE(block.size);

            animSize += pStream->read8(&block, sizeof(IFFBlockHeader));

            ROUNDSIZE(block.size);

            animSize += pStream->read8(blockData, block.size);

            CIFFAnimData* pIFFAnimData = (CIFFAnimData*)blockData;
            CAnimBlendSequence* pAnimSeq = pAnim->GetAnimSequence(node);

            pAnimSeq->SetName(pIFFAnimData->NodeName);

            if (block.size == sizeof(CIFFAnimData))
                pAnimSeq->SetBoneTag(pIFFAnimData->BoneTag);

            if (pIFFAnimData->NFrames)
            {
                bool hasScaleAndTranslation = false, hasTranslation = false;

                animSize += pStream->read8(&block, sizeof(IFFBlockHeader));

                if (!strncmp(block.tag, "KRTS", 4))
                {
                    hasScaleAndTranslation = true;
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, true, bLoadThisAnimCompressed, NULL);
                }
                else if (!strncmp(block.tag, "KRT0", 4))
                {
                    hasTranslation = true;
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, true, bLoadThisAnimCompressed, NULL);
                }
                else if (!strncmp(block.tag, "KR00", 4))
                {
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, false, bLoadThisAnimCompressed, NULL);
                }

                for (int32 keyframe = 0; keyframe < pAnimSeq->GetNumKeyFrames(); keyframe++)
                {
                    if (hasScaleAndTranslation)
                    {
                        CIFFRTSKey key;
                        CQuaternion q;

                        animSize += pStream->read8(&key, sizeof(CIFFRTSKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame& compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData&)q);
                            CompressAnimTranslationVector(compKey.m_vecTranslation, key.vecTranslation);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame& key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData&)q;
                            key2.m_vecTranslation = key.vecTranslation;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                    else if (hasTranslation)
                    {
                        CIFFRTKey key;
                        CQuaternion q;

                        animSize += pStream->read8(&key, sizeof(CIFFRTKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame& compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData&)q);

                            CompressAnimTranslationVector(compKey.m_vecTranslation, key.vecTranslation);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame& key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData&)q;
                            key2.m_vecTranslation = key.vecTranslation;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                    else
                    {
                        CIFFRKey key;
                        CQuaternion q;

                        animSize += pStream->read8(&key, sizeof(CIFFRKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame& compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData&)q);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame& key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData&)q;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                }
            }
        }

        if (!bLoadThisAnimCompressed)
        {
            pAnim->RemoveQuaternionFlips();
            pAnim->CalcTotalTime();
        }
    }
}

void CAnimManager::LoadAnimFile(const char* pShortName)
{
    ZoneScopedN("CAnimManager::LoadAnimFile");

    char pFilename[260];
    rw::Stream* pStream;

    StrPrintf(pFilename, "%s", pShortName);

    pStream = StreamOpenFileRead(pFilename);
    if (pStream == NULL)
        return;

    LoadAnimFile(pStream, true, NULL);

    StreamClose(pStream);
}

void CAnimManager::RemoveAnimBlock(int32 index)
{
    ZoneScopedN("CAnimManager::RemoveAnimBlock");

    CAnimBlock* pAnimBlock = &ms_aAnimBlocks[index];
    int32 i;

    for (i = 0; i < ms_numAnimAssocDefinitions; i++)
    {
        if (ms_aAnimAssocGroups[i].GetAnimBlock() == pAnimBlock)
            ms_aAnimAssocGroups[i].DestroyAssociations();
    }

    for (i = 0; i < pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy* pAnim = &ms_aAnimations[pAnimBlock->m_animIndex + i];
        pAnim->Shutdown();
    }

    pAnimBlock->m_loaded = false;
    pAnimBlock->m_numRefs = 0;
}

void CAnimManager::AddAnimBlockRef(int32 index)
{
    CAnimBlock* pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs++;
}

void CAnimManager::RemoveAnimBlockRef(int32 index)
{
    CAnimBlock* pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs--;
}

void CAnimManager::RemoveAnimBlockRefWithoutDelete(int32 index)
{
    CAnimBlock* pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs--;
}

int32 CAnimManager::GetNumRefsToAnimBlock(int32 index)
{
    CAnimBlock* pAnimBlock = &ms_aAnimBlocks[index];
    return pAnimBlock->m_numRefs;
}
