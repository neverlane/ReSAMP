#pragma once

#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"

class BoneNode_c;
struct RpHAnimBlendInterpFrame;

typedef struct
{
    int16 boneTag;
    int16 parentBoneTag;
    float poseRots[3];
    float xLimits[2];
    float yLimits[2];
    float zLimits[2];
} BoneInfo_t;

class BoneNode_c : public ListItem_c
{
    int32 m_boneTag;
    RpHAnimBlendInterpFrame* m_pAnimKeyFrame;
    rw::Quat m_keyFrameQuat;
    rw::V3d m_keyFrameTrans;
    BoneNode_c* m_parent;
    List_c m_childList;
    rw::Matrix m_wldMat;
    rw::V3d m_minLimit;
    rw::V3d m_maxLimit;
    float m_speed;

public:
    BoneNode_c();
    ~BoneNode_c();
    bool Init(int32 boneTag, RpHAnimBlendInterpFrame* pAnimKeyFrame);
    void AddChild(BoneNode_c* pChildBoneNode);
    void InitLimits();
    void ClampLimitsCurrent(bool xAxis, bool yAxis, bool zAxis);
    void ClampLimitsDefault(bool xAxis, bool yAxis, bool zAxis);
    void GetLimits(int32 axis, float* min, float* max);
    void SetLimits(int32 axis, float min, float max);
    void Limit(float blend);
    float GetSpeed();
    void SetSpeed(float speed);
    void CalcWldMat(rw::Matrix* pParentMat);
    void BlendKeyframe(float blend);

private:
    static void QuatToEuler(rw::Quat* quat, rw::V3d* euler);
    static void EulerToQuat(rw::V3d* euler, rw::Quat* quat);
    static int32 GetIdFromBoneTag(int32 boneTag);

    friend class IKChain_c;
};

class BoneNodeManager_c
{
    BoneNode_c m_boneNodes[128];
    List_c m_boneNodePool;
    static BoneInfo_t ms_boneInfos[32];

public:
    BoneNodeManager_c();
    ~BoneNodeManager_c();
    bool Init();
    void Exit();
    void Reset();
    BoneNode_c* GetBoneNode();
    void ReturnBoneNode(BoneNode_c* pBoneNode);

    friend class BoneNode_c;
    friend class IKChain_c;
};

extern BoneNodeManager_c g_boneNodeMan;
