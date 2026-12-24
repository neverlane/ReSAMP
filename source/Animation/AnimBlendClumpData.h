#pragma once

#include "../Core/Templates/List.h"
#include "../Core/_types.h"

struct RpHAnimBlendInterpFrame;
struct AnimBlendFrameData;

typedef void (*AnimBlendFrameCallback)(AnimBlendFrameData*, void*);

// AnimBlendFrameData::Flags bits. On frame 0, ANIMFRAME_COMPRESSED says the clump's animations run compressed (a cutscene's)
#define ANIMFRAME_IGNORE_ROTATION 0x2
#define ANIMFRAME_IGNORE_TRANSLATION 0x4
#define ANIMFRAME_VELOCITY_EXTRACTION 0x8
#define ANIMFRAME_VELOCITY_EXTRACTION_3D 0x10
#define ANIMFRAME_UPDATED_OFFSCREEN 0x20
#define ANIMFRAME_COMPRESSED 0x40
#define ANIMFRAME_UPDATED 0x80

// the frame data array and an association's node array are allocated on a 64-byte (cache line) boundary, their sizes
// rounded up to it
#define ANIM_BLEND_ALIGNMENT 64

struct AnimBlendFrameData
{
    int8 Flags;
    union
    {
        rw::V3d posn;
        rw::V3d bonePosition;
    };
    union
    {
        rw::Frame* pFrame;
        RpHAnimBlendInterpFrame* pStdKeyFrame;
    };
    int32 boneTag;
};

class CAnimBlendAssociation;
class CAnimBlendHierarchy;

class CAnimBlendClumpData
{
    // RpAnimBlendClump.cpp walks the association list
    friend CAnimBlendAssociation* RpAnimBlendClumpAddAssociation(rw::Clump* pClump, CAnimBlendAssociation* pAssociation, uint32 PlayFlags, float fStartTime, float fBlendAmount);
    friend void RpAnimBlendClumpSetBlendDeltas(rw::Clump* pClump, uint32 flag, float delta);
    friend void RpAnimBlendClumpRemoveAssociations(rw::Clump* pClump, uint32 flag);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, const char* pName);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, uint32 id);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetAssociation(rw::Clump* pClump, bool bStopFunctionConfusion, CAnimBlendHierarchy* pHierarchy);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetMainAssociation(rw::Clump* pClump, CAnimBlendAssociation** pp2ndAnim, float* pBlendVal2nd);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetMainPartialAssociation(rw::Clump* pClump);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetMainAssociation_N(rw::Clump* pClump, int32 N);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetMainPartialAssociation_N(rw::Clump* pClump, int32 N);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetFirstAssociation(rw::Clump* pClump, uint32 flag);
    friend CAnimBlendAssociation* RpAnimBlendClumpGetFirstAssociation(rw::Clump* pClump);
    friend void RpAnimBlendClumpUpdateAnimations(rw::Clump* pClump, float timeStep, bool bOnScreen);
    friend void RpAnimBlendClumpPauseAllAnimations(rw::Clump* pClump);
    friend void RpAnimBlendClumpUnPauseAllAnimations(rw::Clump* pClump);
    friend int32 RpAnimBlendClumpGetNumAssociations(rw::Clump* pClump);
    friend int32 RpAnimBlendClumpGetNumPartialAssociations(rw::Clump* pClump);
    friend int32 RpAnimBlendClumpGetNumNonPartialAssociations(rw::Clump* pClump);
    friend CAnimBlendAssociation* RpAnimBlendClumpExtractAssociations(rw::Clump* pClump);
    friend void RpAnimBlendClumpGiveAssociations(rw::Clump* pClump, CAnimBlendAssociation* pAssociations);

    ListLink m_list;
    union
    {
        int32 m_numFrames;
        int32 m_numBones;
    };
    float* m_pExtractedVelocity;
    AnimBlendFrameData* m_pFrameDataArray;

public:
    // throw(): the original's `new CAnimBlendClumpData` has no exception handling
    CAnimBlendClumpData() throw();
    ~CAnimBlendClumpData();
    void SetNumberOfBones(int32 num);
    int32 GetNumberOfBones()
    {
        return m_numBones;
    }
    // RpAnimBlendClumpInit's copy calls SetNumberOfBones
    void SetNumberOfFrames(int32 num)
    {
        SetNumberOfBones(num);
    }
    AnimBlendFrameData* GetFrameDataArray()
    {
        return m_pFrameDataArray;
    }
    void ForAllFrames(AnimBlendFrameCallback cb, void* pData);
    void SetVelocityPtr(float* pVelocity)
    {
        m_pExtractedVelocity = pVelocity;
    }
    float* GetVelocityPtr()
    {
        return m_pExtractedVelocity;
    }
    ListLink* GetList()
    {
        return &m_list;
    }
};
