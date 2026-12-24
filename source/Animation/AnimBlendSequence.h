#pragma once

#include "../Core/_types.h"
#include "AnimBlendKeyFrame.h"

// m_bitsFlag bits; defines, as an enum constant costs each including unit a symbol
#define ABS_FLAG_HASROTATION 1
#define ABS_FLAG_HASTRANSLATION 2
#define ABS_FLAG_ISCOMPRESSED 4
#define ABS_FLAG_DOESNT_OWN_KEYMEM 8 // the keyframes are in the animation block's memory
#define ABS_FLAG_USE_BONE_TAG 0x10

// a compressed keyframe's fixed-point scales
#define COMPRESSED_KEYFRAME_TIME_SCALE 60.0f      // a keyframe's time, in 60ths of a second
#define COMPRESSED_ANIM_TRANSLATION_SCALE 1024.0f // a keyframe's translation, in 1024ths

class CAnimBlendSequence
{
    friend class CAnimBlendHierarchy;
    friend class CAnimBlendNode;
    friend class CAnimManager;

protected:
    union
    {
        uint32 m_nameHashKey;
        int16 m_boneTag;
    };
    union
    {
        uint16 m_bitsFlag;
        struct
        {
            uint16 : 1;
            uint16 : 1;
            uint16 : 1;
            uint16 m_bKeyFramesInBlock : 1;
            uint16 : 1;
        };
    };
    int16 m_iNumKeyFrames;
    uint8* m_pKeyFrames;

public:
    CAnimBlendSequence();
    ~CAnimBlendSequence();
    uint32 GetDataSize(bool bAsCompressed);
    void SetFlag(uint32 flag)
    {
        m_bitsFlag |= flag;
    }
    void ClearFlag(uint32 flag)
    {
        m_bitsFlag &= ~flag;
    }
    bool IsFlagSet(uint32 flag)
    {
        return (m_bitsFlag & flag) ? true : false;
    }
    void SetName(const char* pName);
    void SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8* pKeyMem);
    uint32 GetNameHashKey()
    {
        return m_nameHashKey;
    }
    bool HasBoneTag()
    {
        return IsFlagSet(ABS_FLAG_USE_BONE_TAG);
    }
    int32 GetBoneTag()
    {
        return m_boneTag;
    }
    void SetBoneTag(int32 tag);
    int32 GetNumKeyFrames() const
    {
        return m_iNumKeyFrames;
    }
    CAnimBlendKeyFrame& GetKeyFrame(int32 i);
    CCompressedAnimBlendKeyFrame& GetCompressedKeyFrame(int32 i);
    void RemoveQuaternionFlips();
    void Uncompress(uint8* pDataBlock);
    void RemoveUncompressedData(uint8* pDataBlock);
    void CompressKeyframes(uint8* pDataBlock);
};

inline CAnimBlendKeyFrame& CAnimBlendSequence::GetKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CAnimBlendKeyFrame*)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrame));
    else
        return *(CAnimBlendKeyFrame*)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrameNoTrans));
}

inline CCompressedAnimBlendKeyFrame& CAnimBlendSequence::GetCompressedKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CCompressedAnimBlendKeyFrame*)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrame));
    else
        return *(CCompressedAnimBlendKeyFrame*)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
}

inline CompressedFloat CompressKeyframeTimeFloat(const float f)
{
    return f * COMPRESSED_KEYFRAME_TIME_SCALE + 0.5f;
}

inline float DecompressKeyframeTimeFloat(const CompressedFloat i)
{
    return i * (1.0f / COMPRESSED_KEYFRAME_TIME_SCALE);
}

inline CompressedFloat CompressAnimTranslationFloat(const float f)
{
    return f * COMPRESSED_ANIM_TRANSLATION_SCALE;
}

inline float DecompressAnimTranslationFloat(const CompressedFloat i)
{
    return i / COMPRESSED_ANIM_TRANSLATION_SCALE;
}

inline void CompressAnimTranslationVector(CompressedVector& cv, const CVector& v)
{
    cv.x = CompressAnimTranslationFloat(v.x);
    cv.y = CompressAnimTranslationFloat(v.y);
    cv.z = CompressAnimTranslationFloat(v.z);
}

inline void DecompressAnimTranslationVector(CVector& v, const CompressedVector& cv)
{
    v.x = DecompressAnimTranslationFloat(cv.x);
    v.y = DecompressAnimTranslationFloat(cv.y);
    v.z = DecompressAnimTranslationFloat(cv.z);
}
