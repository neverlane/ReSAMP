#include "ClumpModelInfo.h"

#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../World/2dEffect.h"

#include <string.h>

void CClumpModelInfo::Init()
{
    CBaseModelInfo::Init();

    m_animFileIndex = -1;
}

void CClumpModelInfo::Shutdown()
{
    CBaseModelInfo::Shutdown();
}

void CClumpModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        rw::Atomic* pAtomic = Get2DEffectAtomic((rw::Clump*)m_pRwObject);
        if (pAtomic)
        {
            rw::Geometry* pGeom = pAtomic->geometry;

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }

        ((rw::Clump*)m_pRwObject)->destroy();
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());

        if (GetWasCollisionStreamedWithModel())
            DeleteCollisionModel();
    }
}

static rw::Atomic* SetHierarchyForSkinAtomic(rw::Atomic* pAtomic, void* data)
{
    if (data)
    {
        rw::Skin::setHierarchy(pAtomic, (rw::HAnimHierarchy*)data);
        return NULL;
    }

    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromFrame(pAtomic->getFrame());

    rw::Skin::setHierarchy(pAtomic, pHierarchy);

    return pAtomic;
}

static rw::Atomic* SetAtomicPipeCB(rw::Atomic* pAtomic, void* data)
{
    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
    }

    return pAtomic;
}

void CClumpModelInfo::SetClump(rw::Clump* pClump)
{
    rw::Geometry* pGeom;

    if (m_pRwObject)
    {
        rw::Atomic* pAtomic = Get2DEffectAtomic((rw::Clump*)m_pRwObject);
        if (pAtomic)
        {
            pGeom = pAtomic->geometry;

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }
    }

    m_pRwObject = (rw::Object*)pClump;

    if (pClump)
    {
        rw::Atomic* pAtomic = Get2DEffectAtomic(pClump);
        if (pAtomic)
        {
            pGeom = pAtomic->geometry;

            m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);
        }
    }

    CVisibilityPlugins::SetClumpModelInfo((rw::Clump*)m_pRwObject, this);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    FORLIST(lnk, pClump->atomics) if (!SetAtomicPipeCB(rw::Atomic::fromClump(lnk), this)) break;

    if (IsClumpSkinned(pClump))
    {
        if (GetHasComplexHierarchy())
        {
            FORLIST(lnk, pClump->atomics) if (!SetHierarchyForSkinAtomic(rw::Atomic::fromClump(lnk), NULL)) break;
            return;
        }

        rw::Atomic* pAtomic = GetFirstAtomic(pClump);
        rw::Geometry* pGeom = pAtomic->geometry;
        pGeom->morphTargets[0].boundingSphere.radius *= MI_SKINNED_BOUND_SPHERE_SCALE;

        rw::HAnimHierarchy* pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        FORLIST(lnk, pClump->atomics) if (!SetHierarchyForSkinAtomic(rw::Atomic::fromClump(lnk), pHierarchy)) break;

        pAtomic = GETATOMICFROMCLUMP(pClump);
        rw::Skin* pSkin = rw::Skin::get(pAtomic->geometry);
        pGeom = pAtomic->geometry;
        for (int32 i = 0; i < pGeom->numVertices; i++)
        {
            // librw keeps four weights a vertex
            float* pW = &pSkin->weights[i * 4];
            const float w = (pW[0] + pW[1] + pW[2]) + pW[3];
            if (w <= 0.0f)
                continue;
            pW[0] /= w;
            pW[1] /= w;
            pW[2] /= w;
            pW[3] /= w;
        }

        pHierarchy->flags = rw::HAnimHierarchy::UPDATEMODELLINGMATRICES | rw::HAnimHierarchy::UPDATELTMS;
    }
}

rw::Object* CClumpModelInfo::CreateInstance(rw::Matrix* pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    rw::Clump* pClump = (rw::Clump*)CreateInstance();
    rw::Frame* pFrame = pClump->getFrame();
    *(&pFrame->matrix) = *pMatrix;

    return (rw::Object*)pClump;
}

rw::Object* CClumpModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    rw::Clump* pClump = ((rw::Clump*)m_pRwObject)->clone();

    if (IsClumpSkinned(pClump) && !GetHasComplexHierarchy())
    {
        rw::HAnimHierarchy* pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        FORLIST(lnk, pClump->atomics) if (!SetHierarchyForSkinAtomic(rw::Atomic::fromClump(lnk), pHierarchy)) break;

        rw::Animation* pAnim = RpAnimBlendCreateAnimationForHierarchy(pHierarchy);

        pHierarchy->interpolator->setCurrentAnim(pAnim);

        pHierarchy->flags = rw::HAnimHierarchy::UPDATEMODELLINGMATRICES | rw::HAnimHierarchy::UPDATELTMS;
    }

    if (GetIsAnimated())
    {
        RpAnimBlendClumpInit(pClump);

        CAnimBlock* pAnimBlock = CAnimManager::GetAnimationBlock((int32)m_animFileIndex);

        CAnimBlendHierarchy* pHier = CAnimManager::GetAnimation(GetHashKey(), pAnimBlock);

        if (pHier)
            CAnimManager::BlendAnimation(pClump, pHier, ABA_FLAG_ISLOOPED, 1.0f);
    }

    RemoveRef();

    return (rw::Object*)pClump;
}

void CClumpModelInfo::SetAnimFile(const char* pName)
{
    if (!StrICmp(pName, "null"))
        return;

    m_animFileIndex = (intptr_t)new char[strlen(pName) + 1];
    strcpy((char*)m_animFileIndex, pName);
}

void CClumpModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == -1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex((char*)m_animFileIndex);

    delete[] (char*)m_animFileIndex;
    m_animFileIndex = index;
}

rw::Atomic* CClumpModelInfo::SetAtomicRendererCB(rw::Atomic* pAtomic, void* pData)
{
    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, (rw::Atomic::RenderCB)pData);

    return pAtomic;
}

rw::Frame* CClumpModelInfo::FindFrameFromNameCB(rw::Frame* pFrame, void* pData)
{
    if (CGeneral::faststricmp(((RwObjectNameAssoc*)pData)->pName, GetFrameNodeName(pFrame)) == 0)
    {
        ((RwObjectNameAssoc*)pData)->pObject = (rw::Object*)pFrame;
        return NULL;
    }

    pFrame->forAllChildren(FindFrameFromNameCB, pData);
    if (((RwObjectNameAssoc*)pData)->pObject)
        return NULL;

    return pFrame;
}

rw::Frame* CClumpModelInfo::FindFrameFromNameWithoutIdCB(rw::Frame* pFrame, void* pData)
{
    if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0 && CGeneral::faststricmp(((RwObjectNameAssoc*)pData)->pName, GetFrameNodeName(pFrame)) == 0)
    {
        ((RwObjectNameAssoc*)pData)->pObject = (rw::Object*)pFrame;
        return NULL;
    }

    pFrame->forAllChildren(FindFrameFromNameWithoutIdCB, pData);
    if (((RwObjectNameAssoc*)pData)->pObject)
        return NULL;

    return pFrame;
}

rw::Frame* CClumpModelInfo::FindFrameFromIdCB(rw::Frame* pFrame, void* pData)
{
    if (((RwObjectIdAssoc*)pData)->id == CVisibilityPlugins::GetFrameHierarchyId(pFrame))
    {
        ((RwObjectIdAssoc*)pData)->pObject = (rw::Object*)pFrame;
        return NULL;
    }

    pFrame->forAllChildren(FindFrameFromIdCB, pData);
    if (((RwObjectIdAssoc*)pData)->pObject)
        return NULL;

    return pFrame;
}

rw::Frame* CClumpModelInfo::FillFrameArrayCB(rw::Frame* pFrame, void* pData)
{
    intptr_t id = CVisibilityPlugins::GetFrameHierarchyId(pFrame);
    if (id > 0)
        ((rw::Frame**)pData)[id] = pFrame;

    pFrame->forAllChildren(FillFrameArrayCB, pData);

    return pFrame;
}

rw::Frame* CClumpModelInfo::GetFrameFromId(rw::Clump* pClump, int32 id)
{
    RwObjectIdAssoc assoc;

    assoc.pObject = NULL;
    assoc.id = id;

    pClump->getFrame()->forAllChildren(FindFrameFromIdCB, &assoc);

    return (rw::Frame*)assoc.pObject;
}

rw::Frame* CClumpModelInfo::GetFrameFromName(rw::Clump* pClump, const char* pName)
{
    RwObjectNameAssoc assoc;

    assoc.pObject = NULL;
    assoc.pName = pName;

    pClump->getFrame()->forAllChildren(FindFrameFromNameCB, &assoc);

    return (rw::Frame*)assoc.pObject;
}

void CClumpModelInfo::FillFrameArray(rw::Clump* pClump, rw::Frame** ppFrame)
{
    pClump->getFrame()->forAllChildren(FillFrameArrayCB, ppFrame);
}

void CClumpModelInfo::SetFrameIds(RwObjectNameIdAssocation* pAssocArray)
{
    int32 i;

    for (i = 0; pAssocArray[i].pName != NULL; i++)
    {
        if (!(pAssocArray[i].flags & VEHCOMP_NO_FRAME_ID))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pAssocArray[i].pName;

            (((rw::Clump*)m_pRwObject)->getFrame())->forAllChildren(FindFrameFromNameWithoutIdCB, &nameAssoc);

            if (nameAssoc.pObject)
                CVisibilityPlugins::SetFrameHierarchyId((rw::Frame*)nameAssoc.pObject, pAssocArray[i].hierId);
        }
    }
}
