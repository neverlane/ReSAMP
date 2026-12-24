#pragma once

#include "../../Core/_types.h"

void DefinedState();
void DefinedState2d();
rw::Atomic* GetFirstAtomic(rw::Clump* pClump);
rw::Object* GetFirstObject(rw::Frame* pFrame);
rw::Frame* GetFirstChild(rw::Frame* pFrame);
rw::Texture* GetFirstTexture(rw::TexDictionary* pTxd);
rw::HAnimHierarchy* GetAnimHierarchyFromSkinClump(rw::Clump* pClump);
rw::HAnimHierarchy* GetAnimHierarchyFromFrame(rw::Frame* pFrame);
rw::HAnimHierarchy* GetAnimHierarchyFromClump(rw::Clump* pClump);
rw::Atomic* AtomicRemoveAnimFromSkinCB(rw::Atomic* pAtomic, void* data);
bool RpGeometryReplaceOldMaterialWithNewMaterial(rw::Geometry* pGeometry, rw::Material* pOldMaterial, rw::Material* pNewMaterial);
rw::Texture* RwTexDictionaryFindHashNamedTexture(rw::TexDictionary* pTxd, uint32 hashKey);
rw::Clump* RpClumpGetBoundingSphere(rw::Clump* pClump, rw::Sphere* pSphere, bool bUseLTM);

void SkinGetBonePositionsToTable(rw::Clump* pClump, rw::V3d* pBoneTable);

inline void DESTROYATOMIC(rw::Atomic* pAtomic)
{
    if (pAtomic)
    {
        rw::Frame* pFrame = pAtomic->getFrame();
        if (pFrame)
        {
            pAtomic->setFrame(NULL);
            pFrame->destroy();
        }
        pAtomic->destroy();
    }
}

inline rw::Atomic* GETATOMICFROMCLUMP(rw::Clump* pClump)
{
    return GetFirstAtomic(pClump);
}

inline rw::HAnimHierarchy* GETANIMHIERARCHYFROMCLUMP(rw::Clump* pClump)
{
    return GetAnimHierarchyFromClump(pClump);
}

inline rw::Skin* GETSKINFROMATOMIC(rw::Atomic* pAtomic)
{
    return rw::Skin::get(pAtomic->geometry);
}

inline rw::HAnimHierarchy* GETANIMHIERARCHYFROMATOMIC(rw::Atomic* pAtomic)
{
    return rw::Skin::getHierarchy(pAtomic);
}

inline rw::HAnimHierarchy* GETANIMHIERARCHYFROMSKINCLUMP(rw::Clump* pClump)
{
    return GetAnimHierarchyFromSkinClump(pClump);
}

inline bool IsClumpSkinned(rw::Clump* pClump)
{
    rw::Atomic* pAtomic = GetFirstAtomic(pClump);
    if (pAtomic)
    {
        rw::Skin* pSkin = rw::Skin::get(pAtomic->geometry);
        return pSkin != NULL;
    }
    return false;
}
