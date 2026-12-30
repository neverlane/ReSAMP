#include "IKChain.h"

#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Scene/Effects/FxManager.h"
#include "../../World/World.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Tasks/TaskBasic.h"
#include "BoneNode.h"

#include <new>

// a debug check, compiled out
#define TestMatrix(m)

IKChain_c::IKChain_c() {}

IKChain_c::~IKChain_c() {}

bool IKChain_c::Init(const char* idString, int32 slotId, CPed* pPed, int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, CEntity* pEntity, int32 offsetBoneTag,
                     rw::V3d offsetPos, float speed, int32 priority)
{
    m_pPed = pPed;

    CAnimBlendClumpData* pAnimBlendClump = *PLUGINOFFSET(CAnimBlendClumpData*, m_pPed->GetRwObject(), ClumpOffset);
    AnimBlendFrameData* frameData = pAnimBlendClump->GetFrameDataArray();

    if ((frameData->Flags & ANIMFRAME_UPDATED_OFFSCREEN) || !(frameData->Flags & ANIMFRAME_UPDATED) || !m_pPed->m_nPedFlags.bHasBeenRendered)
        return false;

    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->GetRwObject());
    // a modded skin may lack a bone of the chain
    for (int32 boneTag = effectorBoneTag;; boneTag = BoneNodeManager_c::ms_boneInfos[BoneNode_c::GetIdFromBoneTag(boneTag)].parentBoneTag)
    {
        if (pHierarchy->getIndex(boneTag) < 0 || BoneNode_c::GetIdFromBoneTag(boneTag) < 0)
            return false;
        if (boneTag == pivotBoneTag)
            break;
    }

    int32 boneId = pHierarchy->getIndex(effectorBoneTag);
    if (frameData[boneId].pStdKeyFrame->t.x == 0.0f && frameData[boneId].pStdKeyFrame->t.y == 0.0f && frameData[boneId].pStdKeyFrame->t.z == 0.0f)
        return false;

    REGISTER_REFERENCE(m_pPed, (CEntity**)&m_pPed);

    m_ppBoneNodes = NULL;
    SetupBones(effectorBoneTag, effectorVec, pivotBoneTag, frameData);

    m_blend = 0.0f;

    m_effectorBoneTag = effectorBoneTag;
    m_effectorVec = effectorVec;

    m_pEntity = pEntity;
    if (m_pEntity)
        REGISTER_REFERENCE(m_pEntity, &m_pEntity);

    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_updateTarget = true;
    m_slotId = slotId;
    m_priority = priority;

    return true;
}

void IKChain_c::Exit()
{
    for (int32 i = 0; i < m_numBoneNodes; i++)
        g_boneNodeMan.ReturnBoneNode(m_ppBoneNodes[i]);

    delete[] m_ppBoneNodes;
    m_ppBoneNodes = NULL;
}

void IKChain_c::Update(float deltaTime)
{
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)GetParentPed()->m_pRwObject);
    m_pPivotWldMat = &pHierarchy->matrices[pHierarchy->getIndex(m_pivotBoneTag)];

    m_ppBoneNodes[m_numBoneNodes - 1]->CalcWldMat(m_pPivotWldMat);

    MoveBonesToTarget();

    for (int32 i = 0; i < m_numBoneNodes; i++)
        m_ppBoneNodes[i]->BlendKeyframe(m_blend);
}

void IKChain_c::MoveBonesToTarget()
{
    BoneNode_c* pEffectorNode = m_ppBoneNodes[0];

    if (m_updateTarget)
    {
        if (m_pEntity)
        {
            rw::Matrix* pEntityMatrix = m_pEntity->GetRwMatrix();
            TestMatrix(pEntityMatrix);

            if (m_offsetBoneTag != -1)
            {
                ((CPed*)m_pEntity)->GetBonePosition(m_targetPos, m_offsetBoneTag, false);
                if (pEntityMatrix)
                {
                    TestMatrix(pEntityMatrix);
                    rw::V3d vecOffset;
                    rw::V3d::transformVectors(&vecOffset, &m_offsetPos, 1, pEntityMatrix);
                    m_targetPos = rw::add(m_targetPos, vecOffset);
                }
            }
            else
            {
                if (pEntityMatrix)
                    rw::V3d::transformPoints(&m_targetPos, &m_offsetPos, 1, pEntityMatrix);
            }
        }
        else
        {
            m_targetPos = m_offsetPos;
        }
    }

    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        BoneNode_c* pCurrNode = m_ppBoneNodes[i];

        rw::V3d bonePos = pCurrNode->m_wldMat.pos;

        rw::V3d boneToEffector;
        rw::V3d effectorPos = pEffectorNode->m_wldMat.pos;
        rw::V3d effectorVec;
        rw::V3d::transformVectors(&effectorVec, &m_effectorVec, 1, &pEffectorNode->m_wldMat);
        effectorPos = rw::add(effectorPos, effectorVec);
        boneToEffector = rw::sub(effectorPos, bonePos);
        float len = rw::length(boneToEffector);
        if (len > 0.00001f)
            V3dNormalize(&boneToEffector, &boneToEffector);
        else
            continue;

        rw::V3d boneToTarget;
        boneToTarget = rw::sub(m_targetPos, bonePos);
        len = rw::length(boneToTarget);
        if (len > 0.00001f)
            V3dNormalize(&boneToTarget, &boneToTarget);
        else
            continue;

        float dot = rw::dot(boneToTarget, boneToEffector);
        if (dot < 0.997f)
        {
            float angle = CMaths::ACos(dot) * (180.0f / PI) * m_speed * pCurrNode->GetSpeed();

            rw::V3d rotAxis;
            rotAxis = rw::cross(boneToEffector, boneToTarget);

            rw::Quat parentQuat, invParentQuat;
            if (pCurrNode->m_parent)
                parentQuat = pCurrNode->m_parent->m_wldMat.getRotation();
            else
                parentQuat = m_pPivotWldMat->getRotation();

            invParentQuat = rw::inv(parentQuat);

            rw::V3d relativeAxis;
            relativeAxis = rw::rotate(rotAxis, invParentQuat);

            QuatRotate(&pCurrNode->m_keyFrameQuat, &relativeAxis, angle, rw::COMBINEPOSTCONCAT);

            static const bool testClampStuff = true;
            if (testClampStuff)
                pCurrNode->Limit(m_blend);

            if (pCurrNode->m_parent)
                pCurrNode->CalcWldMat(&pCurrNode->m_parent->m_wldMat);
            else
                pCurrNode->CalcWldMat(m_pPivotWldMat);
        }
    }
}

void IKChain_c::SetBlend(float blend)
{
    m_blend = blend;
}

void IKChain_c::SetOffsetPos(rw::V3d offsetPos)
{
    m_offsetPos = offsetPos;
}

void IKChain_c::ClampLimits(int32 boneTag, bool xAxis, bool yAxis, bool zAxis, int32 current)
{
    BoneNode_c* pBoneNode = GetBoneNodeFromTag(boneTag);

    if (current)
        pBoneNode->ClampLimitsCurrent(xAxis, yAxis, zAxis);
    else
        pBoneNode->ClampLimitsDefault(xAxis, yAxis, zAxis);
}

void IKChain_c::GetLimits(int32 boneTag, int32 axis, float* min, float* max)
{
    BoneNode_c* pBoneNode = GetBoneNodeFromTag(boneTag);
    pBoneNode->GetLimits(axis, min, max);
}

void IKChain_c::SetLimits(int32 boneTag, int32 axis, float min, float max)
{
    BoneNode_c* pBoneNode = GetBoneNodeFromTag(boneTag);
    pBoneNode->SetLimits(axis, min, max);
}

BoneNode_c* IKChain_c::GetBoneNodeFromTag(int32 boneTag)
{
    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        if (m_ppBoneNodes[i]->m_boneTag == boneTag)
            return m_ppBoneNodes[i];
    }

    return NULL;
}

void IKChain_c::SetupBones(int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, AnimBlendFrameData* frameData)
{
    BoneNode_c* tempBoneNodes[32];

    m_numBoneNodes = 0;

    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->GetRwObject());
    int32 currNodeTag = effectorBoneTag;

    int32 boneId = pHierarchy->getIndex(pivotBoneTag);
    m_pPivotWldMat = &pHierarchy->matrices[boneId];
    m_pivotBoneTag = pivotBoneTag;

    while (currNodeTag != pivotBoneTag)
    {
        BoneNode_c* pBoneNode = g_boneNodeMan.GetBoneNode();

        boneId = pHierarchy->getIndex(currNodeTag);
        RpHAnimBlendInterpFrame* pAnimKeyFrame = frameData[boneId].pStdKeyFrame;
        pBoneNode->Init(currNodeTag, pAnimKeyFrame);

        tempBoneNodes[m_numBoneNodes++] = pBoneNode;

        currNodeTag = BoneNodeManager_c::ms_boneInfos[BoneNode_c::GetIdFromBoneTag(currNodeTag)].parentBoneTag;
    }

    m_ppBoneNodes = new BoneNode_c*[m_numBoneNodes];

    for (int32 i = 0; i < m_numBoneNodes; i++)
        m_ppBoneNodes[i] = tempBoneNodes[i];

    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        int32 parentBoneTag = BoneNodeManager_c::ms_boneInfos[BoneNode_c::GetIdFromBoneTag(m_ppBoneNodes[i]->m_boneTag)].parentBoneTag;
        if (parentBoneTag > -1)
        {
            BoneNode_c* parentBoneNode = GetBoneNodeFromTag(parentBoneTag);
            if (parentBoneNode)
                parentBoneNode->AddChild(m_ppBoneNodes[i]);
        }
    }
}

void IKChain_c::UpdateEntity(CEntity* pEntity)
{
    m_pEntity = pEntity;
    if (pEntity)
        REGISTER_REFERENCE(pEntity, &m_pEntity);
}

void IKChain_c::UpdateOffset(int32 offsetBoneTag, rw::V3d offsetPos)
{
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
}

void IKChain_c::UpdateTarget(bool update)
{
    m_updateTarget = update;
}

bool IKChain_c::IsFacingTarget()
{
    rw::V3d bonePos = m_ppBoneNodes[0]->m_wldMat.pos;
    rw::V3d effectorVec;
    rw::V3d::transformVectors(&effectorVec, &m_effectorVec, 1, &m_ppBoneNodes[0]->m_wldMat);
    V3dNormalize(&effectorVec, &effectorVec);

    rw::V3d boneToTarget;
    boneToTarget = rw::sub(m_targetPos, bonePos);
    V3dNormalize(&boneToTarget, &boneToTarget);

    float dot = rw::dot(boneToTarget, effectorVec);

    if (dot >= 0.95f && m_blend > 0.98f)
        return true;

    return false;
}

IKChainManager_c g_ikChainMan;

IKChainManager_c::IKChainManager_c() {}

IKChainManager_c::~IKChainManager_c() {}

bool IKChainManager_c::Init()
{
    for (int32 i = 0; i < 32; i++)
        m_ikChainPool.AddItem(&m_ikChains[i]);

    return true;
}

void IKChainManager_c::Exit()
{
    IKChain_c* pIKChain = (IKChain_c*)m_ikChainList.GetHead();

    while (pIKChain)
    {
        pIKChain->Exit();
        pIKChain = (IKChain_c*)m_ikChainList.GetNext(pIKChain);
    }

    m_ikChainList.RemoveAll();
    m_ikChainPool.RemoveAll();
}

void IKChainManager_c::Reset()
{
    Exit();
    Init();
}

void IKChainManager_c::Update(float deltaTime)
{
    for (int32 i = 0; i < 4; i++)
    {
        CWorld::AdvanceCurrentScanCode();

        IKChain_c* pIKChain = (IKChain_c*)m_ikChainList.GetHead();
        while (pIKChain)
        {
            if (i == pIKChain->m_slotId)
            {
                if (pIKChain->GetParentPed() && pIKChain->GetParentPed()->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pIKChain->GetParentPed()->UpdateRpHAnim();
                    pIKChain->GetParentPed()->SetScanCode(CWorld::GetCurrentScanCode());
                }

                pIKChain->Update(deltaTime);
            }

            pIKChain = (IKChain_c*)m_ikChainList.GetNext(pIKChain);
        }
    }
}

IKChain_c* IKChainManager_c::AddIKChain(const char* idString, int32 slotId, CPed* pPed, int32 effectorBoneTag, rw::V3d effectorVec, int32 pivotBoneTag, CEntity* pEntity,
                                        int32 offsetBoneTag, rw::V3d offsetPos, float speed, int32 priority)
{
    IKChain_c* pIKChain = (IKChain_c*)m_ikChainPool.RemoveHead();

    if (pIKChain)
    {
        if (pIKChain->Init(idString, slotId, pPed, effectorBoneTag, effectorVec, pivotBoneTag, pEntity, offsetBoneTag, offsetPos, speed, priority))
        {
            m_ikChainList.AddItem(pIKChain);
            return pIKChain;
        }

        m_ikChainPool.AddItem(pIKChain);
    }

    return NULL;
}

void IKChainManager_c::RemoveIKChain(IKChain_c* pIKChain)
{
    pIKChain->Exit();
    m_ikChainList.RemoveItem(pIKChain);
    m_ikChainPool.AddItem(pIKChain);
}

bool IKChainManager_c::CanAccept(CPed* pPed, float range)
{
    if (!pPed->GetRwMatrix())
        return false;
    if (!pPed->IsAlive())
        return false;
    if (!pPed->GetIsOnScreen())
        return false;

    if (TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER && range < 999.0f)
    {
        float distSqr = (pPed->GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
        if (distSqr > range * range)
            return false;
    }

    return true;
}

bool IKChainManager_c::CanAcceptLookAt(CPed* pPed)
{
    if (!CanAccept(pPed, 20.0f))
        return false;

    if (pPed->m_nPedFlags.bDontAcceptIKLookAts)
    {
        if (IsLooking(pPed))
            AbortLookAt(pPed);
        return false;
    }

    if (pPed->m_ik.IsFlagSet(0x10))
        return false;

    if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_GANG_DRINK))
        return false;

    if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_GANG_SMOKE))
        return false;

    if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT))
        return false;

    if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT))
        return false;

    return true;
}

void IKChainManager_c::LookAt(const char* idString, CPed* pPed, CEntity* pEntity, int32 time, int32 offsetBoneTag, rw::V3d* pOffsetPos, bool useTorso, float speed, int32 blendTime,
                              int32 priority, bool fromScript)
{
    static const bool bTestReturnFromLookAt = false;
    if (!fromScript)
    {
        if (!CanAcceptLookAt(pPed))
            return;
        if (bTestReturnFromLookAt)
            return;
    }

    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    if (!pIKManagerTask)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryIK(new CTaskSimpleIKManager());
        pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    }

    rw::V3d offsetPos;
    offsetPos.x = 0.0f;
    offsetPos.y = 0.0f;
    offsetPos.z = 0.0f;
    if (pOffsetPos)
        offsetPos = *pOffsetPos;

    CTaskSimpleIKLookAt* pTaskIKLookAt = (CTaskSimpleIKLookAt*)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
    {
        if (priority < pTaskIKLookAt->m_priority)
            return;

        if (useTorso && !pTaskIKLookAt->m_useTorso)
        {
            useTorso = false;
        }
        else if (!useTorso && pTaskIKLookAt->m_useTorso)
        {
            AbortLookAt(pPed);
            return;
        }
        pTaskIKLookAt->UpdateLookAtInfo(idString, pPed, pEntity, time, offsetBoneTag, offsetPos, useTorso, speed, blendTime, priority);
    }
    else
    {
        pTaskIKLookAt = new CTaskSimpleIKLookAt(idString, pEntity, time, offsetBoneTag, offsetPos, useTorso, speed, blendTime, priority);
        pIKManagerTask->AddIKChainTask(pTaskIKLookAt, IK_SLOT_LOOK_AT);
    }
}

bool IKChainManager_c::IsLooking(CPed* pPed)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKLookAt* pTaskIKLookAt;

    if (!pIKManagerTask)
        return false;

    pTaskIKLookAt = (CTaskSimpleIKLookAt*)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
        return true;
    return false;
}

CEntity* IKChainManager_c::GetLookAtEntity(CPed* pPed)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (pIKManagerTask == NULL)
        return NULL;

    CTaskSimpleIKLookAt* pTaskIKLookAt = (CTaskSimpleIKLookAt*)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
    {
        return pTaskIKLookAt->GetLookAtEntity();
    }

    return NULL;
}

void IKChainManager_c::GetLookAtOffset(CPed* pPed, CVector* pOffset)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (!pIKManagerTask)
    {
        pOffset->x = pOffset->y = pOffset->z = 0.0f;
    }
    else
    {
        CTaskSimpleIKLookAt* pTaskIKLookAt = (CTaskSimpleIKLookAt*)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
        if (pTaskIKLookAt)
        {
            *pOffset = pTaskIKLookAt->GetLookAtOffset();
        }
        else
        {
            pOffset->x = pOffset->y = pOffset->z = 0.0f;
        }
    }
}

void IKChainManager_c::AbortLookAt(CPed* pPed, int32 blendTime)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKLookAt* pTaskIKLookAt = (CTaskSimpleIKLookAt*)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);

    if (pTaskIKLookAt)
        pTaskIKLookAt->BlendOut(blendTime);
}

void IKChainManager_c::PointArm(const char* idString, int32 armId, CPed* pPed, CEntity* pEntity, int32 offsetBoneTag, rw::V3d* pOffsetPos, float speed, int32 blendTime,
                                float cullDist)
{
    if (!CanAccept(pPed, cullDist))
        return;

    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    if (!pIKManagerTask)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryIK(new CTaskSimpleIKManager());
        pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    }

    rw::V3d offsetPos;
    offsetPos.x = 0.0f;
    offsetPos.y = 0.0f;
    offsetPos.z = 0.0f;
    if (pOffsetPos)
        offsetPos = *pOffsetPos;

    CTaskSimpleIKPointArm* pTaskIKArm = (CTaskSimpleIKPointArm*)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);
    if (pTaskIKArm)
    {
        pTaskIKArm->UpdatePointArmInfo(idString, pEntity, offsetBoneTag, offsetPos, speed, blendTime);
    }
    else
    {
        pTaskIKArm = new CTaskSimpleIKPointArm(idString, armId, pEntity, offsetBoneTag, offsetPos, speed, blendTime);
        pIKManagerTask->AddIKChainTask(pTaskIKArm, armId + IK_SLOT_POINT_ARM);
    }
}

bool IKChainManager_c::IsArmPointing(int32 armId, CPed* pPed)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (!pIKManagerTask)
        return false;

    CTaskSimpleIKPointArm* pTaskIKArm = (CTaskSimpleIKPointArm*)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);
    return pTaskIKArm != NULL;
}

void IKChainManager_c::AbortPointArm(int32 armId, CPed* pPed, int32 blendTime)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKPointArm* pTaskIKArm = (CTaskSimpleIKPointArm*)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);

    if (pTaskIKArm)
        pTaskIKArm->BlendOut(blendTime);
}

bool IKChainManager_c::IsFacingTarget(CPed* pPed, int32 slotId)
{
    CTaskSimpleIKManager* pIKManagerTask = (CTaskSimpleIKManager*)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (pIKManagerTask == NULL)
        return false;

    CTaskSimpleIKChain* pTaskIKChain = pIKManagerTask->GetTaskAtSlot(slotId);
    if (pTaskIKChain)
    {
        return pTaskIKChain->GetIKChain()->IsFacingTarget();
    }

    return false;
}
