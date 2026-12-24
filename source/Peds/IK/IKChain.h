#pragma once

#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"
#include "BoneNode.h"

// IKChainManager_c::LookAt's usual speed, blend time (ms) and priority, which most of its callers pass
#define LOOK_AT_DEFAULT_SPEED 0.25f
#define LOOK_AT_DEFAULT_BLEND_TIME 500
#define LOOK_AT_DEFAULT_PRIORITY 3

struct AnimBlendFrameData;
class BoneNode_c;
class CEntity;
class CPed;
class CVector;
class IKChain_c;

class IKChain_c : public ListItem_c
{
    CPed* m_pPed;
    int32 m_numBoneNodes;
    BoneNode_c** m_ppBoneNodes;
    rw::Matrix* m_pPivotWldMat;
    float m_blend;
    static BoneInfo_t ms_boneInfos[32];
    int16 m_effectorBoneTag;
    rw::V3d m_effectorVec;
    int16 m_pivotBoneTag;
    CEntity* m_pEntity;
    int32 m_offsetBoneTag;
    rw::V3d m_offsetPos;
    float m_speed;
    rw::V3d m_targetPos;
    bool m_updateTarget;
    uint8 m_slotId;
    int8 m_priority;

public:
    IKChain_c();
    ~IKChain_c();
    bool Init(const char* idString, int32 slotId, CPed* pPed, int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, CEntity* pEntity, int32 offsetBoneTag,
              rw::V3d offsetPos, float speed, int32 priority);
    void Exit();
    void Update(float deltaTime);
    void SetBlend(float blend);
    void SetOffsetPos(rw::V3d offsetPos);
    void ClampLimits(int32 boneTag, bool xAxis, bool yAxis, bool zAxis, int32 current);
    void GetLimits(int32 boneTag, int32 axis, float* min, float* max);
    void SetLimits(int32 boneTag, int32 axis, float min, float max);
    void UpdateEntity(CEntity* pEntity);
    void UpdateOffset(int32 offsetBoneTag, rw::V3d offsetPos);
    void UpdateTarget(bool update);
    bool IsFacingTarget();
    CPed* GetParentPed()
    {
        return m_pPed;
    }

private:
    void SetupBones(int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, AnimBlendFrameData* frameData);
    void MoveBonesToTarget();
    BoneNode_c* GetBoneNodeFromTag(int32 boneTag);

    // IKChainManager_c reads m_slotId
    friend class IKChainManager_c;
};

class IKChainManager_c
{
    IKChain_c m_ikChains[32];
    List_c m_ikChainList;
    List_c m_ikChainPool;

public:
    IKChainManager_c();
    ~IKChainManager_c();
    bool Init();
    void Exit();
    void Reset();
    void Update(float deltaTime);
    IKChain_c* AddIKChain(const char* idString, int32 slotId, CPed* pPed, int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, CEntity* pEntity, int32 offsetBoneTag,
                          rw::V3d offsetPos, float speed, int32 priority);
    void RemoveIKChain(IKChain_c* pIKChain);
    bool CanAccept(CPed* pPed, float range);
    bool CanAcceptLookAt(CPed* pPed);
    void LookAt(const char* idString, CPed* pPed, CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d* pOffsetPos, bool useTorso, float speed, int32 blendTime,
                int32 priority, bool fromScript);
    bool IsLooking(CPed* pPed);
    CEntity* GetLookAtEntity(CPed* pPed);
    void GetLookAtOffset(CPed* pPed, CVector* pOffset);
    // The default blend time is from the calls that leave it out (CanAcceptLookAt, LookAt)
    void AbortLookAt(CPed* pPed, int32 blendTime = 250);
    void PointArm(const char* idString, int32 armId, CPed* pPed, CEntity* pEntity, int32 offsetBoneTag, rw::V3d* pOffsetPos, float speed, int32 blendTime, float cullDist);
    bool IsArmPointing(int32 armId, CPed* pPed);
    void AbortPointArm(int32 armId, CPed* pPed, int32 blendTime);
    bool IsFacingTarget(CPed* pPed, int32 slotId);
};

// Defined in IKChain.cpp.
extern IKChainManager_c g_ikChainMan;
