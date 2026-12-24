#pragma once

#include "../Core/_types.h"

#include <stddef.h>

class CAnimBlendAssociation;
class CAnimBlendStaticAssociation;
class CAnimBlock;

class CAnimBlendAssocGroup
{
    CAnimBlock* m_pAnimBlock;
    CAnimBlendStaticAssociation* m_aAssociationArray;
    int32 m_numAssociations;
    int32 m_idOffset;
    int32 m_grpId;

public:
    CAnimBlendAssocGroup();
    ~CAnimBlendAssocGroup();
    void CreateAssociations(const char* pAnimBlockName);
    void CreateAssociations(const char* pAnimBlockName, const char* pAnimNames, const char* pModelNames, int32 iElementSize);
    void CreateAssociations(const char* pAnimBlockName, rw::Clump* pClump);
    void CreateAssociations(const char* pAnimBlockName, rw::Clump* pClump, const char** ppRequiredAnims, int32 num);
    void DestroyAssociations();
    CAnimBlendStaticAssociation* GetAnimation(const char* pName);
    CAnimBlendAssociation* CopyAnimation(const char* pName);
    CAnimBlendStaticAssociation* GetAnimation(uint32 id);
    CAnimBlendAssociation* CopyAnimation(uint32 id);
    void SetGroupId(int32 grpId)
    {
        m_grpId = grpId;
    }
    void SetIdOffset(int32 offset)
    {
        m_idOffset = offset;
    }
    bool IsCreated()
    {
        return m_aAssociationArray != NULL;
    }
    int32 GetNumAnimations()
    {
        return m_numAssociations;
    }
    CAnimBlock* GetAnimBlock()
    {
        return m_pAnimBlock;
    }
};
