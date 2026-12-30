#include "../Core/Maths/Quaternion.h"
#include "../Core/Maths/Vector.h"
#include "../Peds/Tasks/TaskAnims.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/HandlingMgr.h"
#include "../World/Camera/Camera.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendNode.h"
#include "AnimBlendSequence.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"

#include <tracy/Tracy.hpp>

#include <string.h>

void CAnimBlendAssociation::UpdateTimeStep(float fTimeStep, float oneOverTotalTime)
{
    if (IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        float timeScale;
        if (!IsFlagSet(ABA_FLAG_ISSYNCRONISED))
            timeScale = m_fSpeed;
        else
            timeScale = m_pAnimBlendHierarchy->GetTotalTime() * oneOverTotalTime;

        m_fTimeStep = timeScale * fTimeStep;
    }
}

bool CAnimBlendAssociation::UpdateTime(float fTimeStep, float oneOverTotalTime)
{
    if (IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        if (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
        {
            ClearFlag(ABA_FLAG_ISPLAYING);
            return true;
        }

        m_fCurrentTime += m_fTimeStep;
        if (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
        {
            if (IsFlagSet(ABA_FLAG_ISLOOPED))
                m_fCurrentTime -= m_pAnimBlendHierarchy->GetTotalTime();
            else
            {
                m_fCurrentTime = m_pAnimBlendHierarchy->GetTotalTime();
                if (IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE))
                {
                    SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                    m_fBlendDelta = -ANIM_FINISHED_BLEND_OUT_DELTA;
                }
                if (m_cbType == ABCB_FINISH)
                {
                    m_cbType = ABCB_NONE;
                    m_cb(this, m_pCBData);
                    SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                }
            }
        }
    }
    return true;
}

bool CAnimBlendAssociation::UpdateBlend(float fTimeStep)
{
    {
        float fBlendStep = m_fBlendDelta * fTimeStep;
        m_fBlendAmount += fBlendStep;

        if (m_fBlendAmount <= 0.0f && m_fBlendDelta < 0.0f)
        {
            m_fBlendAmount = 0.0f;
            if (m_fBlendDelta < 0.0f)
                m_fBlendDelta = 0.0f;
            if (IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE))
            {
                if (m_cbType == ABCB_DELETE || m_cbType == ABCB_FINISH)
                {
                    m_cb(this, m_pCBData);
                    if (m_cbType == ABCB_DELETE)
                        SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    else
                        SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                }
                delete this;
                return false;
            }
        }

        if (m_fBlendAmount > 1.0f)
        {
            m_fBlendAmount = 1.0f;
            if (m_fBlendDelta > 0.0f)
                m_fBlendDelta = 0.0f;
        }
    }
    return true;
}

// the most associations RpAnimBlendClumpUpdateAnimations blends at once, its node arrays' list ending in a NULL
#define MAX_BLENDED_ANIMATIONS 12

struct AnimBlendUpdateData
{
    int32 includePartial;
    CAnimBlendNode* apAnimBlendNodeArrays[MAX_BLENDED_ANIMATIONS];
};

static CAnimBlendClumpData* gpAnimBlendClump;

template <bool bCompressed, bool bSkinned>
static void FrameUpdateCallBack(AnimBlendFrameData* pFrameData, void* pData);
static void FrameUpdateCallBackOffscreenSkinned(AnimBlendFrameData* pFrameData, void* pData);
static void FrameUpdateCallBackOffscreenNonSkinned(AnimBlendFrameData* pFrameData, void* pData);
static void RpAnimBlendNodeUpdateKeyframes(AnimBlendFrameData* pFrameData, AnimBlendUpdateData* pAnimBlendUpdateData, int32 numBones);

void RpAnimBlendClumpUpdateAnimations(rw::Clump* pClump, float fTimeStep, bool bOnScreen)
{
    ZoneScopedN("RpAnimBlendClumpUpdateAnimations");

    AnimBlendUpdateData animBlendUpdateData;
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    CAnimBlendAssociation* pAssociation;
    int32 index;
    float averageTime = 0.0f;
    float blendSum = 0.0f;

    gpAnimBlendClump = pAnimBlendClump;

    ListLink* pList = pAnimBlendClump->GetList()->pNext;
    if (pList == NULL)
        return;

    animBlendUpdateData.includePartial = FALSE;
    index = 0;

    do
    {
        pAssociation = ANIMBLENDASSOC_FROM_LINK(pList);
        pList = pList->pNext;

        if (pAssociation->UpdateBlend(fTimeStep))
        {
            if (pAssociation->GetAnimHierarchy()->GetAnimSequences())
            {
                CAnimManager::UncompressAnimation(pAssociation->GetAnimHierarchy());
                if (index < MAX_BLENDED_ANIMATIONS - 1)
                    animBlendUpdateData.apAnimBlendNodeArrays[index++] = pAssociation->GetNode(0);
                if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                {
                    averageTime += pAssociation->GetTotalTime() / pAssociation->GetSpeed() * pAssociation->GetBlendAmount();
                    blendSum += pAssociation->GetBlendAmount();
                }
                else
                    animBlendUpdateData.includePartial = TRUE;
            }
        }
    }
    while (pList);

    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        pAssociation = ANIMBLENDASSOC_FROM_LINK(pList);
        if (averageTime == 0.0f)
            pAssociation->UpdateTimeStep(fTimeStep, 1.0f);
        else
            pAssociation->UpdateTimeStep(fTimeStep, blendSum / averageTime);
    }

    animBlendUpdateData.apAnimBlendNodeArrays[index] = NULL;

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_UPDATED;
    bool bWasntOnScreen = (pAnimBlendClump->GetFrameDataArray()[0].Flags & ANIMFRAME_UPDATED_OFFSCREEN) != 0;
    const int32 count = pAnimBlendClump->GetNumberOfBones();
    const bool bSkinned = IsClumpSkinned(pClump);

    if (pAnimBlendClump->GetFrameDataArray()[0].Flags & ANIMFRAME_COMPRESSED)
    {
        if (bSkinned)
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<true, true>, &animBlendUpdateData);
        else
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<true, false>, &animBlendUpdateData);
    }
    else if (bOnScreen)
    {
        if (bWasntOnScreen)
            RpAnimBlendNodeUpdateKeyframes(pAnimBlendClump->GetFrameDataArray(), &animBlendUpdateData, count);

        if (bSkinned)
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<false, true>, &animBlendUpdateData);
        else
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<false, false>, &animBlendUpdateData);
        pAnimBlendClump->GetFrameDataArray()[0].Flags &= ~ANIMFRAME_UPDATED_OFFSCREEN;
    }
    else
    {
        if (bSkinned)
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBackOffscreenSkinned, &animBlendUpdateData);
        else
            pAnimBlendClump->ForAllFrames(FrameUpdateCallBackOffscreenNonSkinned, &animBlendUpdateData);
        pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_UPDATED_OFFSCREEN;
    }

    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (averageTime == 0.0f)
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTime(fTimeStep, 1.0f);
        else
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTime(fTimeStep, blendSum / averageTime);
    }

    pClump->getFrame()->updateObjects();
}

bool RpAnimBlendClumpUpdateAnimations(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    AnimBlendFrameData* pFrames = pAnimBlendClump->GetFrameDataArray();
    if (!pFrames || !(pFrames[0].Flags & ANIMFRAME_UPDATED_OFFSCREEN))
        return false;

    // as the update's, but nothing advances: a node of an animation that isn't playing keeps its time
    AnimBlendUpdateData animBlendUpdateData;
    CAnimBlendAssociation* apPlaying[MAX_BLENDED_ANIMATIONS];
    int32 numPlaying = 0;
    int32 index = 0;
    animBlendUpdateData.includePartial = FALSE;
    for (ListLink* pList = pAnimBlendClump->GetList()->pNext; pList && index < MAX_BLENDED_ANIMATIONS - 1; pList = pList->pNext)
    {
        CAnimBlendAssociation* pAssociation = ANIMBLENDASSOC_FROM_LINK(pList);
        if (!pAssociation->GetAnimHierarchy()->GetAnimSequences())
            continue;
        CAnimManager::UncompressAnimation(pAssociation->GetAnimHierarchy());
        animBlendUpdateData.apAnimBlendNodeArrays[index++] = pAssociation->GetNode(0);
        if (!pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
            animBlendUpdateData.includePartial = TRUE;
        if (pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
        {
            pAssociation->ClearFlag(ABA_FLAG_ISPLAYING);
            apPlaying[numPlaying++] = pAssociation;
        }
    }
    animBlendUpdateData.apAnimBlendNodeArrays[index] = NULL;

    float* pVelocity = pAnimBlendClump->GetVelocityPtr();
    float velocity[2] = {0.0f, 0.0f};
    if (pVelocity)
        memcpy(velocity, pVelocity, sizeof(velocity));
    gpAnimBlendClump = pAnimBlendClump;
    RpAnimBlendNodeUpdateKeyframes(pFrames, &animBlendUpdateData, pAnimBlendClump->GetNumberOfBones());
    if (IsClumpSkinned(pClump))
        pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<false, true>, &animBlendUpdateData);
    else
        pAnimBlendClump->ForAllFrames(FrameUpdateCallBack<false, false>, &animBlendUpdateData);
    if (pVelocity)
        memcpy(pVelocity, velocity, sizeof(velocity));
    pFrames[0].Flags &= ~ANIMFRAME_UPDATED_OFFSCREEN;

    for (int32 i = 0; i < numPlaying; i++)
        apPlaying[i]->SetFlag(ABA_FLAG_ISPLAYING);
    return true;
}

static void RpAnimBlendNodeUpdateKeyframes(AnimBlendFrameData* pFrameData, AnimBlendUpdateData* pAnimBlendUpdateData, int32 numBones)
{
    CAnimBlendNode** ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;

    while (*ppAnimBlendNode)
    {
        CAnimBlendAssociation* pAssoc = (*ppAnimBlendNode)->GetAssociation();
        for (int32 i = 0; i < numBones; i++)
        {
            if (!(pFrameData[i].Flags & ANIMFRAME_VELOCITY_EXTRACTION) || !gpAnimBlendClump->GetVelocityPtr())
            {
                CAnimBlendNode* pNode = *ppAnimBlendNode + i;
                if (pNode->GetSequence())
                    pNode->FindKeyFrame(pAssoc->GetCurrentTime());
            }
        }
        ppAnimBlendNode++;
    }
}

template <bool bCompressed>
static bool NodeUpdate(CAnimBlendNode* pNode, CVector& translation, CQuaternion& rotation, float partialScale)
{
    if (bCompressed)
        return pNode->UpdateCompressed(translation, rotation, partialScale);
    return pNode->Update(translation, rotation, partialScale);
}

template <bool bCompressed>
static void NodeGetCurrentTranslation(CAnimBlendNode* pNode, CVector& translation, float partialScale)
{
    if (bCompressed)
        pNode->GetCurrentTranslationCompressed(translation, partialScale);
    else
        pNode->GetCurrentTranslation(translation, partialScale);
}

template <bool bCompressed>
static void NodeGetEndTranslation(CAnimBlendNode* pNode, CVector& translation, float partialScale)
{
    if (bCompressed)
        pNode->GetEndTranslationCompressed(translation, partialScale);
    else
        pNode->GetEndTranslation(translation, partialScale);
}

// blends this frame's node of every playing animation into its local rotation and translation, then advances the
// node arrays to the next frame. the velocity extracting root also writes the clump's velocity
template <bool bCompressed>
static void BlendFrame(AnimBlendFrameData* pFrameData, AnimBlendUpdateData* pAnimBlendUpdateData, CQuaternion& rotation, CVector& translation)
{
    const bool bVelocity = (pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr();
    // cutscene clumps extract all three axes
    const bool b3d = bCompressed || (pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION_3D);
    CAnimBlendNode** ppAnimBlendNode;
    CVector vec;
    CQuaternion quat;
    float partialBlend = 0.0f;

    rotation = CQuaternion(0.0f, 0.0f, 0.0f, 0.0f);
    translation = CVector(0.0f, 0.0f, 0.0f);

    if (pAnimBlendUpdateData->includePartial)
    {
        for (ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays; *ppAnimBlendNode; ppAnimBlendNode++)
        {
            CAnimBlendAssociation* pAssoc = (*ppAnimBlendNode)->GetAssociation();
            if ((*ppAnimBlendNode)->GetSequence() && pAssoc->IsFlagSet(ABA_FLAG_ISPARTIAL) && !(bVelocity && pAssoc->IsFlagSet(ABA_FLAG_USER3)))
                partialBlend += pAssoc->GetBlendAmount();
        }
    }

    if (!bVelocity)
    {
        float blendWithTrans = 0.0f;

        for (ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays; *ppAnimBlendNode; ppAnimBlendNode++)
        {
            if ((*ppAnimBlendNode)->GetSequence())
            {
                NodeUpdate<bCompressed>(*ppAnimBlendNode, vec, quat, 1.0f - partialBlend);
                if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
                {
                    translation += vec;
                    blendWithTrans += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
                }
                if (DotProduct(rotation, quat) < 0.0f)
                    rotation -= quat;
                else
                    rotation += quat;
            }
            ++*ppAnimBlendNode;
        }

        translation += pFrameData->posn * (1.0f - blendWithTrans);
        return;
    }

    CVector translationBefore(0.0f, 0.0f, 0.0f), translationAfter(0.0f, 0.0f, 0.0f), endTrans(0.0f, 0.0f, 0.0f);
    bool hasLooped = false;

    // 2d extraction moves only along y, and along x if the animation allows it
    auto addExtracted = [b3d](CVector& dst, const CVector& src, CAnimBlendAssociation* pAssoc) {
        if (b3d)
            dst += src;
        else
        {
            dst.y += src.y;
            if (pAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                dst.x += src.x;
        }
    };

    for (ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays; *ppAnimBlendNode; ppAnimBlendNode++)
    {
        CAnimBlendAssociation* pAssoc = (*ppAnimBlendNode)->GetAssociation();
        if ((*ppAnimBlendNode)->GetSequence() && (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) && !pAssoc->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION) &&
            pAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            NodeGetCurrentTranslation<bCompressed>(*ppAnimBlendNode, vec, 1.0f - partialBlend);
            addExtracted(translationBefore, vec, pAssoc);
        }
    }

    for (ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays; *ppAnimBlendNode; ppAnimBlendNode++)
    {
        if ((*ppAnimBlendNode)->GetSequence())
        {
            CAnimBlendAssociation* pAssoc = (*ppAnimBlendNode)->GetAssociation();
            bool animHasLooped = NodeUpdate<bCompressed>(*ppAnimBlendNode, vec, quat, 1.0f - partialBlend);
            if (DotProduct(rotation, quat) < 0.0f)
                rotation -= quat;
            else
                rotation += quat;

            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) && !pAssoc->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION))
            {
                translation += vec;
                if (pAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    addExtracted(translationAfter, vec, pAssoc);
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        NodeGetEndTranslation<bCompressed>(*ppAnimBlendNode, vec, 1.0f - partialBlend);
                        addExtracted(endTrans, vec, pAssoc);
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    }

    if (pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION)
        return;

    CVector velocity = translationAfter - translationBefore;
    if (hasLooped)
        velocity += endTrans;

    float* pVelocity = gpAnimBlendClump->GetVelocityPtr();
    pVelocity[0] = velocity.x;
    pVelocity[1] = velocity.y;
    if (b3d)
        pVelocity[2] = velocity.z;

    translation -= translationAfter;
    translation.x += pFrameData->posn.x;
    translation.y += pFrameData->posn.y;
    if (b3d)
        translation.z += pFrameData->posn.z;
    // lowers the root's rest height along with a crouching or lying animation
    else if (translation.z < -0.4f)
    {
        if (translation.z >= -0.8f)
            translation.z += (translation.z * 2.5f + 2.0f) * pFrameData->posn.z;
    }
    else
        translation.z += pFrameData->posn.z;
}

static void WriteFrame(AnimBlendFrameData* pFrameData, CQuaternion& rotation, const CVector& translation, bool bSkinned)
{
    if (bSkinned)
    {
        RpHAnimBlendInterpFrame* pStdKeyFrame = pFrameData->pStdKeyFrame;

        if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
        {
            rotation.Normalise();
            pStdKeyFrame->q.x = rotation.x;
            pStdKeyFrame->q.y = rotation.y;
            pStdKeyFrame->q.z = rotation.z;
            pStdKeyFrame->q.w = rotation.w;
        }

        if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
            pStdKeyFrame->t = translation;
    }
    else
    {
        rw::Matrix* pMatrix = &pFrameData->pFrame->matrix;

        if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
        {
            pMatrix->setIdentity();
            rotation.Normalise();
            rotation.Get(pMatrix);
        }

        if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
            pMatrix->pos = translation;

        pMatrix->update();
    }
}

template <bool bCompressed, bool bSkinned>
static void FrameUpdateCallBack(AnimBlendFrameData* pFrameData, void* pData)
{
    CQuaternion rotation;
    CVector translation;

    BlendFrame<bCompressed>(pFrameData, (AnimBlendUpdateData*)pData, rotation, translation);
    WriteFrame(pFrameData, rotation, translation, bSkinned);
}

// offscreen only the velocity extracting root is animated, so the ped still moves
static void FrameUpdateCallBackOffscreenSkinned(AnimBlendFrameData* pFrameData, void* pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
        FrameUpdateCallBack<false, true>(pFrameData, pData);
}

static void FrameUpdateCallBackOffscreenNonSkinned(AnimBlendFrameData* pFrameData, void* pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
        FrameUpdateCallBack<false, false>(pFrameData, pData);
}

CAnimBlendAssociation* RpAnimBlendClumpGetFirstAssociation(rw::Clump* pClump)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (RpAnimBlendClumpIsInitialized(pClump))
    {
        if (pAnimBlendClump->m_list.pNext)
            return ANIMBLENDASSOC_FROM_LINK(pAnimBlendClump->m_list.pNext);
    }
    return NULL;
}
