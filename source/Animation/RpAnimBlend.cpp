#include "RpAnimBlend.h"

#include "../Renderer/RwStuff/NodeNamePlugin.h"
#include "AnimBlendClumpData.h"

#define rwID_ANIMBLENDPLUGIN 0x253f2fb

int32 ClumpOffset;

static void* AnimBlendClumpDestroy(void* object, int32 offset, int32 size)
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(object);

    if (pAnimBlendClump)
    {
        RpAnimBlendClumpRemoveAllAssociations((rw::Clump*)object);
        delete pAnimBlendClump;
        RPANIMBLENDCLUMPDATAPTR(object) = NULL;
    }

    return object;
}

static void* AnimBlendClumpCreate(void* object, int32 offset, int32 size)
{
    *PLUGINOFFSET(CAnimBlendClumpData*, object, offset) = NULL;
    return object;
}

void RpAnimBlendAllocateData(rw::Clump* pClump)
{
    RPANIMBLENDCLUMPDATAPTR(pClump) = new CAnimBlendClumpData;
}

static void* AnimBlendClumpCopy(void* dst, void* src, int32 offset, int32 size)
{
    return NULL;
}

void RtAnimBlendKeyFrameApply(void* result, void* voidIFrame)
{
    RpHAnimBlendInterpFrame* iFrame = (RpHAnimBlendInterpFrame*)voidIFrame;
    rw::Matrix* pMatrix = (rw::Matrix*)result;

    rw::Matrix::makeRotation(pMatrix, iFrame->q);

    pMatrix->pos.x = iFrame->t.x;
    pMatrix->pos.y = iFrame->t.y;
    pMatrix->pos.z = iFrame->t.z;
}

void RpAnimBlendKeyFrameInterpolate(void* pVoidOut, void* pVoidIn1, void* pVoidIn2, float time, void* customData)
{
    RpHAnimBlendInterpFrame* pOut = (RpHAnimBlendInterpFrame*)pVoidOut;

    pOut->q.w = 1.0f;
    pOut->q.x = 0.0f;
    pOut->q.y = 0.0f;
    pOut->q.z = 0.0f;
    pOut->t.x = 0.0f;
    pOut->t.y = 0.0f;
    pOut->t.z = 0.0f;
}

rw::bool32 RpAnimBlendPluginAttach()
{
    ClumpOffset = rw::Clump::registerPlugin(sizeof(CAnimBlendClumpData*), rwID_ANIMBLENDPLUGIN, AnimBlendClumpCreate, AnimBlendClumpDestroy, AnimBlendClumpCopy);

    if (ClumpOffset < 0)
        return FALSE;

    // the scheme stays registered, so it can't live on the stack. librw's hanim scheme exports no blend, add, mul recip
    // or stream callbacks: the game blends its frames itself and never streams these animations
    static rw::AnimInterpolatorInfo interpInfo;

    interpInfo.id = rwID_ANIMBLENDPLUGIN;
    interpInfo.interpKeyFrameSize = sizeof(RpHAnimBlendInterpFrame);
    interpInfo.animKeyFrameSize = sizeof(rw::HAnimKeyFrame);
    interpInfo.customDataSize = 0;
    interpInfo.applyCB = RtAnimBlendKeyFrameApply;
    interpInfo.blendCB = NULL;
    interpInfo.interpCB = RpAnimBlendKeyFrameInterpolate;
    interpInfo.addCB = NULL;
    interpInfo.mulRecipCB = NULL;
    interpInfo.streamRead = NULL;
    interpInfo.streamWrite = NULL;
    interpInfo.streamGetSize = NULL;

    rw::AnimInterpolatorInfo::registerInterp(&interpInfo);

    return TRUE;
}

rw::Animation* RpAnimBlendCreateAnimationForHierarchy(rw::HAnimHierarchy* pHierarchy)
{
    rw::Animation* pAnimation;

    if (pHierarchy == NULL)
        return NULL;

    const int32 numNodes = pHierarchy->numNodes;

    pAnimation = rw::Animation::create(rw::AnimInterpolatorInfo::find(rwID_ANIMBLENDPLUGIN), 0, 0, 0.0f);

    if (pAnimation == NULL)
        return NULL;

    pAnimation->numFrames = numNodes * 2;

    return pAnimation;
}
