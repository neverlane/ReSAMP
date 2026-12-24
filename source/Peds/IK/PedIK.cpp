#include "PedIK.h"

#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimManagerData.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Weapons/WeaponInfo.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskTypes.h"

LimbMovementInfo CPedIK::ms_torsoInfo = {DEGTORAD(50.0f), DEGTORAD(-50.0f), DEGTORAD(3.0f), DEGTORAD(60.0f), DEGTORAD(-55.0f), DEGTORAD(5.0f)};

rw::V3d CPedIK::XaxisIK = {1.0f, 0.0f, 0.0f};
rw::V3d CPedIK::YaxisIK = {0.0f, 1.0f, 0.0f};
rw::V3d CPedIK::ZaxisIK = {0.0f, 0.0f, 1.0f};

CPedIK::CPedIK(CPed* pPed) : m_pPed(pPed)
{
    m_flags = 0;
    m_torsoOrien.yaw = 0.0f;
    m_torsoOrien.pitch = 0.0f;
    m_fSlopePitch = 0.0f;
    m_fSlopePitchLimitMult = 0.0f;
    m_fSlopeRoll = 0.0f;
    m_fBodyRoll = 0.0f;
}

MoveLimbResult CPedIK::MoveLimb(LimbOrientation& limb, float yaw, float pitch, LimbMovementInfo& limbInfo)
{
    MoveLimbResult rt = HAVENT_REACHED_TARGET;

    if (CMaths::Abs(limb.yaw - yaw) < limbInfo.yawD)
    {
        limb.yaw = yaw;
        rt = REACHED_TARGET;
    }
    else if (limb.yaw < yaw)
        limb.yaw += limbInfo.yawD;
    else if (limb.yaw > yaw)
        limb.yaw -= limbInfo.yawD;

    if (limb.yaw > limbInfo.maxYaw)
    {
        limb.yaw = limbInfo.maxYaw;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.yaw < limbInfo.minYaw)
    {
        limb.yaw = limbInfo.minYaw;
        rt = CANT_REACH_TARGET;
    }

    if (CMaths::Abs(limb.pitch - pitch) < limbInfo.pitchD)
        limb.pitch = pitch;
    else if (limb.pitch < pitch)
    {
        limb.pitch += limbInfo.pitchD;
        rt = HAVENT_REACHED_TARGET;
    }
    else if (limb.pitch > pitch)
    {
        limb.pitch -= limbInfo.pitchD;
        rt = HAVENT_REACHED_TARGET;
    }

    if (limb.pitch > limbInfo.maxPitch)
    {
        limb.pitch = limbInfo.maxPitch;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.pitch < limbInfo.minPitch)
    {
        limb.pitch = limbInfo.minPitch;
        rt = CANT_REACH_TARGET;
    }

    return rt;
}

MoveLimbResult CPedIK::MoveLimb(LimbOrientation& limb, float yaw, float pitch, LimbMovementInfo& limbInfo, float fBlendAmount)
{
    MoveLimbResult rt = HAVENT_REACHED_TARGET;

    limb.yaw = yaw * fBlendAmount;
    limb.pitch = pitch * fBlendAmount;

    if (limb.yaw > limbInfo.maxYaw)
    {
        limb.yaw = limbInfo.maxYaw;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.yaw < limbInfo.minYaw)
    {
        limb.yaw = limbInfo.minYaw;
        rt = CANT_REACH_TARGET;
    }

    if (limb.pitch > limbInfo.maxPitch)
    {
        limb.pitch = limbInfo.maxPitch;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.pitch < limbInfo.minPitch)
    {
        limb.pitch = limbInfo.minPitch;
        rt = CANT_REACH_TARGET;
    }

    if (rt != CANT_REACH_TARGET && fBlendAmount > 0.9f)
        rt = REACHED_TARGET;

    return rt;
}

bool CPedIK::PointGunInDirection(float yaw, float pitch, bool bRollPitch, float fBlendAmount)
{
    bool rt = true;
    MoveLimbResult bodyRt;

    yaw = yaw - m_pPed->GetCurrentHeading();
    yaw = CGeneral::LimitRadianAngle(yaw);

    ClearFlag(PEDIK_GUN_REACHED_TARGET);
    SetFlag(PEDIK_TORSO_USED);

    {
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->m_pRwObject);
        int32 bone = pHierarchy->getIndex(m_pPed->m_aPedFrames[PED_UPPERCLAVICLER]->boneTag);
        rw::Matrix* pNeckLTM = rw::Matrix::create();
        *pNeckLTM = pHierarchy->matrices[bone];

        pNeckLTM->destroy();

        if (fBlendAmount >= 0.0f)
            bodyRt = MoveLimb(m_torsoOrien, yaw, pitch, ms_torsoInfo, fBlendAmount);
        else
            bodyRt = MoveLimb(m_torsoOrien, yaw, pitch, ms_torsoInfo);

        if (bodyRt == CANT_REACH_TARGET)
            rt = false;
        else if (bodyRt == REACHED_TARGET)
            SetFlag(PEDIK_GUN_REACHED_TARGET);
    }

    rw::HAnimHierarchy* pHierarchy2 = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->m_pRwObject);
    int32 nTestBone = 2;
    rw::Matrix* pMatrix = &pHierarchy2->matrices[nTestBone];

    float fHipYaw;

    float fHipY = -pMatrix->at.y;
    float fHipX = -pMatrix->at.x;
    fHipYaw = CMaths::ATan2(fHipY, fHipX);
    fHipYaw = fHipYaw - m_pPed->GetCurrentHeading();
    fHipYaw = CGeneral::LimitRadianAngle(fHipYaw);
    fHipYaw = -fHipYaw;

    rw::V3d PitchAxis;
    PitchAxis.x = 0.0f;
    if (bRollPitch)
    {
        PitchAxis.y = CMaths::Cos(fHipYaw);
        PitchAxis.z = CMaths::Sin(fHipYaw);
    }
    else
    {
        PitchAxis.y = -CMaths::Sin(fHipYaw);
        PitchAxis.z = CMaths::Cos(fHipYaw);
    }

    RpHAnimBlendInterpFrame* iFrame = m_pPed->m_aPedFrames[PED_TORSO]->pStdKeyFrame;
    QuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_torsoOrien.pitch), rw::COMBINEPOSTCONCAT);
    QuatRotate(&iFrame->q, &XaxisIK, RADTODEG(m_torsoOrien.yaw), rw::COMBINEPOSTCONCAT);
    m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;

    return rt;
}

void CPedIK::RotateTorso(AnimBlendFrameData* pFrameData, LimbOrientation& torso, bool bCancelRoll)
{
    RpHAnimBlendInterpFrame* iFrame = pFrameData->pStdKeyFrame;

    if (bCancelRoll)
        QuatRotate(&iFrame->q, &XaxisIK, RADTODEG(torso.yaw), rw::COMBINEPRECONCAT);
    else
        QuatRotate(&iFrame->q, &XaxisIK, RADTODEG(torso.yaw), rw::COMBINEREPLACE);
    QuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(torso.pitch), rw::COMBINEPRECONCAT);
    m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
}

bool CPedIK::PointGunAtPosition(const CVector& pos, float fBlendAmount)
{
    float desiredYaw, desiredPitch;
    float xyMag, xD, yD;
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_pPed->GetWeapon()->GetWeaponType(), m_pPed->GetWeaponSkill());

    CVector vecAimFrom = m_pPed->GetPosition();
    vecAimFrom += pWeaponInfo->GetAimOffsetX(m_pPed->m_nPedFlags.bIsDucking) * m_pPed->GetMatrix().GetRight();
    vecAimFrom += pWeaponInfo->GetAimOffsetZ(m_pPed->m_nPedFlags.bIsDucking) * m_pPed->GetMatrix().GetUp();

    desiredYaw = CGeneral::GetRadianAngleBetweenPoints(pos.x, pos.y, vecAimFrom.x, vecAimFrom.y);

    xD = vecAimFrom.x - pos.x;
    yD = vecAimFrom.y - pos.y;
    xyMag = CMaths::Sqrt(xD * xD + yD * yD);
    desiredPitch = CGeneral::GetRadianAngleBetweenPoints(pos.z, xyMag, vecAimFrom.z, 0.0f);

    return PointGunInDirection(desiredYaw, desiredPitch, false, fBlendAmount);
}

static TweakFloat ROTATE_TORSO_FOR_ARM_START_LEFT = DEGTORAD(45.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_MAX_LEFT = DEGTORAD(45.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_START_RIGHT = DEGTORAD(-60.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_MAX_RIGHT = DEGTORAD(-20.0f);

void CPedIK::RotateTorsoForArm(const CVector& vecTarget)
{
    float fTargetHeading = CMaths::ATan2(-(vecTarget.x - m_pPed->GetPosition().x), vecTarget.y - m_pPed->GetPosition().y);
    if (fTargetHeading > m_pPed->GetCurrentHeading() + PI)
        fTargetHeading -= TWOPI;
    else if (fTargetHeading < m_pPed->GetCurrentHeading() - PI)
        fTargetHeading += TWOPI;

    fTargetHeading -= m_pPed->GetCurrentHeading();

    if (fTargetHeading > ROTATE_TORSO_FOR_ARM_START_LEFT)
    {
        fTargetHeading -= ROTATE_TORSO_FOR_ARM_START_LEFT;
        if (fTargetHeading > ROTATE_TORSO_FOR_ARM_MAX_LEFT)
            fTargetHeading = ROTATE_TORSO_FOR_ARM_MAX_LEFT;
    }
    else if (fTargetHeading < ROTATE_TORSO_FOR_ARM_START_RIGHT)
    {
        fTargetHeading -= ROTATE_TORSO_FOR_ARM_START_RIGHT;
        if (fTargetHeading < ROTATE_TORSO_FOR_ARM_MAX_RIGHT)
            fTargetHeading = ROTATE_TORSO_FOR_ARM_MAX_RIGHT;
    }
    else
        fTargetHeading = 0.0f;

    if (fTargetHeading != 0.0f)
    {
        static const bool bTestMoveNeck = true;
        if (bTestMoveNeck)
        {
            fTargetHeading *= 0.5f;
            RpHAnimBlendInterpFrame* iFrame2 = m_pPed->m_aPedFrames[PED_NECK]->pStdKeyFrame;
            QuatRotate(&iFrame2->q, &XaxisIK, RADTODEG(fTargetHeading), rw::COMBINEPOSTCONCAT);
        }

        RpHAnimBlendInterpFrame* iFrame = m_pPed->m_aPedFrames[PED_TORSO]->pStdKeyFrame;
        QuatRotate(&iFrame->q, &XaxisIK, RADTODEG(fTargetHeading), rw::COMBINEPOSTCONCAT);
    }
}

static TweakFloat IK_APPLY_SLOPE_MAX_ANGLE = DEGTORAD(30.0f);
static TweakFloat IK_APPLY_SLOPE_MIN_ANGLE = DEGTORAD(-35.0f);
static TweakFloat IK_APPLY_SLOPE_STD_LIMIT = 1.0f;
static TweakFloat IK_APPLY_SLOPE_WALK_LIMIT = 0.85f;
static TweakFloat IK_APPLY_SLOPE_LIMIT_RATE = 0.9f;
static TweakFloat IK_APPLY_SLOPE_ROLL_LIMIT = DEGTORAD(45.0f);
static TweakFloat IK_APPLY_BODY_ROLL_LIMIT = DEGTORAD(30.0f);
static TweakFloat IK_WAIST_HEIGHT = 0.75f;
static TweakFloat IK_ANKLE_HEIGHT = 0.3f;
static TweakFloat IK_APPLY_ROT_WHOLEBODY_MULT = 0.5f;
static TweakFloat IK_APPLY_ROT_UPPERBODY_MULT = 0.75f;
static TweakFloat IK_APPLY_ROT_KNEES_MULT = -30.0f;
static TweakFloat IK_APPLY_ROT_HIPS_MULT = 30.0f;
static TweakFloat IK_APPLY_ROT_ANKLE_MULT = -30.0f;

void CPedIK::PitchForSlope()
{
    CAnimBlendClumpData* pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR((rw::Clump*)m_pPed->m_pRwObject);
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->m_pRwObject);
    bool bOnTheGround = false;

    if (m_pPed->GetPedState() == PED_DIE || m_pPed->GetPedState() == PED_DEAD || m_pPed->m_nPedFlags.bFallenDown)
        bOnTheGround = true;

    if ((m_fSlopePitch > 0.01f || m_fSlopePitch < -0.01f) && m_pPed->GetPedState() != PED_DIE && m_pPed->GetPedState() != PED_DEAD)
    {
        float fDesiredLimit = IK_APPLY_SLOPE_STD_LIMIT;
        if (m_pPed->GetMoveState() == PEDMOVE_WALK)
            fDesiredLimit = IK_APPLY_SLOPE_WALK_LIMIT;

        m_fSlopePitchLimitMult = IK_APPLY_SLOPE_LIMIT_RATE * m_fSlopePitchLimitMult + (1.0f - IK_APPLY_SLOPE_LIMIT_RATE) * fDesiredLimit;

        if (m_fSlopePitch > m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MAX_ANGLE)
            m_fSlopePitch = m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MAX_ANGLE;
        else if (m_fSlopePitch < m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MIN_ANGLE)
            m_fSlopePitch = m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MIN_ANGLE;
    }

    if ((m_fSlopeRoll > 0.01f || m_fSlopeRoll < -0.01f) && m_pPed->GetPedState() != PED_DIE && m_pPed->GetPedState() != PED_DEAD)
    {
        if (m_fSlopeRoll > IK_APPLY_SLOPE_ROLL_LIMIT)
            m_fSlopeRoll = IK_APPLY_SLOPE_ROLL_LIMIT;
        if (m_fSlopeRoll < -IK_APPLY_SLOPE_ROLL_LIMIT)
            m_fSlopeRoll = -IK_APPLY_SLOPE_ROLL_LIMIT;
    }

    if (m_fBodyRoll > 0.01f || m_fBodyRoll < -0.01f)
    {
        if (m_fBodyRoll > IK_APPLY_BODY_ROLL_LIMIT)
            m_fBodyRoll = IK_APPLY_BODY_ROLL_LIMIT;
        if (m_fBodyRoll < -IK_APPLY_BODY_ROLL_LIMIT)
            m_fBodyRoll = -IK_APPLY_BODY_ROLL_LIMIT;
    }

    if (bOnTheGround)
    {
        CMatrix bodyMat(m_pPed->GetRwMatrix(), false);
        CMatrix rotMat;

        rotMat.SetTranslate(0.0f, 0.0f, 1.0f);
        rotMat.RotateX(-m_fSlopePitch);
        rotMat.RotateY(m_fSlopeRoll);
        bodyMat *= rotMat;
        bodyMat.Translate(0.0f, 0.0f, -1.0f);

        bodyMat.UpdateRW();
        m_pPed->UpdateRwFrame();
    }
    else
    {
        if (m_fSlopePitch > 0.01f || m_fSlopePitch < -0.01f)
        {
            int32 boneIndex = pHierarchy->getIndex(BONETAG_SPINE);
            RpHAnimBlendInterpFrame* iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;

            if (m_pPed->GetPedIntelligence()->GetTaskActive() && m_pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
            {
                QuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(m_fSlopePitch), rw::COMBINEPRECONCAT);
                m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
            }
            else
            {
                QuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(-m_fSlopePitch) * IK_APPLY_ROT_UPPERBODY_MULT, rw::COMBINEPRECONCAT);
                m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;

                float fHipAngle = 0.0f;
                float fApplyAngle = 0.0f;
                static bool TEST_ABS_FOR_HIPS;

                rw::Matrix* pMatrix = &pHierarchy->matrices[pHierarchy->getIndex(BONETAG_R_THIGH)];
                fHipAngle = CMaths::ASin(pMatrix->up.z);

                if (TEST_ABS_FOR_HIPS)
                    fApplyAngle = CMaths::Abs(fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_HIPS_MULT;
                else
                    fApplyAngle = IK_APPLY_ROT_HIPS_MULT * m_fSlopePitch * fHipAngle;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_R_THIGH)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, -(fHipAngle * m_fSlopePitch)) * IK_APPLY_ROT_KNEES_MULT;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_R_CALF)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_ANKLE_MULT;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_R_FOOT)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                pMatrix = &pHierarchy->matrices[pHierarchy->getIndex(BONETAG_L_THIGH)];
                fHipAngle = CMaths::ASin(pMatrix->up.z);

                if (TEST_ABS_FOR_HIPS)
                    fApplyAngle = CMaths::Abs(fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_HIPS_MULT;
                else
                    fApplyAngle = IK_APPLY_ROT_HIPS_MULT * m_fSlopePitch * fHipAngle;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_L_THIGH)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, -(fHipAngle * m_fSlopePitch)) * IK_APPLY_ROT_KNEES_MULT;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_L_CALF)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_ANKLE_MULT;
                iFrame = pAnimBlendClump->GetFrameDataArray()[pHierarchy->getIndex(BONETAG_L_FOOT)].pStdKeyFrame;
                QuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rw::COMBINEPOSTCONCAT);

                CMatrix bodyMat(m_pPed->GetRwMatrix(), false);
                CMatrix rotMat;

                rotMat.SetTranslate(0.0f, 0.0f, 0.0f);
                rotMat.RotateX(-(IK_APPLY_ROT_WHOLEBODY_MULT * m_fSlopePitch));
                bodyMat *= rotMat;

                bodyMat.Translate(IK_WAIST_HEIGHT * CMaths::Sin(m_fSlopePitch) * m_pPed->GetMatrix().GetForward());
                bodyMat.Translate(0.0f, 0.0f, IK_ANKLE_HEIGHT / CMaths::Cos(m_fSlopeRoll) - IK_ANKLE_HEIGHT);
                bodyMat.UpdateRW();
                m_pPed->UpdateRwFrame();
            }
        }
        else
        {
            m_fSlopePitch = 0.0f;
        }

        if (m_fSlopeRoll > 0.01f || m_fSlopeRoll < -0.01f)
        {
            int32 boneIndex = pHierarchy->getIndex(BONETAG_L_FOOT);
            RpHAnimBlendInterpFrame* iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;
            rw::Matrix* pMatrix = &pHierarchy->matrices[boneIndex];
            float fFootY = pMatrix->at.y;
            float fFootX = pMatrix->at.x;
            float fFootYaw = CMaths::ATan2(fFootY, fFootX);
            fFootYaw = fFootYaw - m_pPed->GetCurrentHeading();
            fFootYaw = CGeneral::LimitRadianAngle(fFootYaw);

            rw::V3d PitchAxis = {0.0f, CMaths::Cos(fFootYaw), CMaths::Sin(fFootYaw)};
            QuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_fSlopeRoll), rw::COMBINEPRECONCAT);

            boneIndex = pHierarchy->getIndex(BONETAG_R_FOOT);
            iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;
            pMatrix = &pHierarchy->matrices[boneIndex];
            fFootY = pMatrix->at.y;
            fFootX = pMatrix->at.x;
            fFootYaw = CMaths::ATan2(fFootY, fFootX);
            fFootYaw = fFootYaw - m_pPed->GetCurrentHeading();
            fFootYaw = CGeneral::LimitRadianAngle(fFootYaw);

            PitchAxis.y = CMaths::Cos(fFootYaw);
            PitchAxis.z = CMaths::Sin(fFootYaw);
            QuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_fSlopeRoll), rw::COMBINEPRECONCAT);

            m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
        }
        else
        {
            m_fSlopeRoll = 0.0f;
        }
    }

    ClearFlag(PEDIK_SLOPE_PITCH);
}
