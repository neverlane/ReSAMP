#include "BoneNode.h"

#include "../../Animation/AnimManagerData.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Core/Maths/Maths.h"

#include <math.h>

BoneNode_c::BoneNode_c() {}

BoneNode_c::~BoneNode_c() {}

bool BoneNode_c::Init(int32 boneTag, RpHAnimBlendInterpFrame* pAnimKeyFrame)
{
    m_boneTag = boneTag;
    m_pAnimKeyFrame = pAnimKeyFrame;
    m_keyFrameQuat = pAnimKeyFrame->q;
    m_keyFrameTrans = pAnimKeyFrame->t;
    m_parent = NULL;
    m_childList.RemoveAll();

    InitLimits();

    m_speed = 1.0f;

    return true;
}

void BoneNode_c::AddChild(BoneNode_c* pChildBoneNode)
{
    pChildBoneNode->m_parent = this;
    m_childList.AddItem(pChildBoneNode);
}

void BoneNode_c::InitLimits()
{
    BoneInfo_t boneInfo = BoneNodeManager_c::ms_boneInfos[GetIdFromBoneTag(m_boneTag)];

    m_minLimit.x = boneInfo.poseRots[0] - boneInfo.xLimits[0];
    m_minLimit.y = boneInfo.poseRots[1] - boneInfo.yLimits[0];
    m_minLimit.z = boneInfo.poseRots[2] - boneInfo.zLimits[0];
    m_maxLimit.x = boneInfo.poseRots[0] + boneInfo.xLimits[1];
    m_maxLimit.y = boneInfo.poseRots[1] + boneInfo.yLimits[1];
    m_maxLimit.z = boneInfo.poseRots[2] + boneInfo.zLimits[1];
}

void BoneNode_c::ClampLimitsDefault(bool xAxis, bool yAxis, bool zAxis)
{
    static const bool bTestSkipClampDefault = true;

    if (!bTestSkipClampDefault)
    {
        BoneInfo_t boneInfo = BoneNodeManager_c::ms_boneInfos[GetIdFromBoneTag(m_boneTag)];

        if (xAxis)
            m_minLimit.x = m_maxLimit.x = boneInfo.poseRots[0];
        if (yAxis)
            m_minLimit.y = m_maxLimit.y = boneInfo.poseRots[1];
        if (zAxis)
            m_minLimit.z = m_maxLimit.z = boneInfo.poseRots[2];
    }
}

void BoneNode_c::ClampLimitsCurrent(bool xAxis, bool yAxis, bool zAxis)
{
    static const bool bTestSkipClampCurrent = true;

    if (!bTestSkipClampCurrent)
    {
        rw::V3d angles;
        QuatToEuler(&m_keyFrameQuat, &angles);

        if (xAxis)
            m_minLimit.x = m_maxLimit.x = angles.x;
        if (yAxis)
            m_minLimit.y = m_maxLimit.y = angles.y;
        if (zAxis)
            m_minLimit.z = m_maxLimit.z = angles.z;
    }
}

void BoneNode_c::GetLimits(int32 axis, float* min, float* max)
{
    if (axis == 0)
    {
        *min = m_minLimit.x;
        *max = m_maxLimit.x;
    }
    else if (axis == 1)
    {
        *min = m_minLimit.y;
        *max = m_maxLimit.y;
    }
    else if (axis == 2)
    {
        *min = m_minLimit.z;
        *max = m_maxLimit.z;
    }
}

void BoneNode_c::SetLimits(int32 axis, float min, float max)
{
    if (axis == 0)
    {
        m_minLimit.x = min;
        m_maxLimit.x = max;
    }
    else if (axis == 1)
    {
        m_minLimit.y = min;
        m_maxLimit.y = max;
    }
    else if (axis == 2)
    {
        m_minLimit.z = min;
        m_maxLimit.z = max;
    }
}

void BoneNode_c::Limit(float blend)
{
    rw::V3d angles;

    QuatToEuler(&m_keyFrameQuat, &angles);

    if (angles.x < m_minLimit.x)
        angles.x = m_minLimit.x;
    if (angles.x > m_maxLimit.x)
        angles.x = m_maxLimit.x;

    float fTempMinY = m_minLimit.y;
    float fTempMaxY = m_maxLimit.y;

    if (angles.y < fTempMinY)
        angles.y = fTempMinY;
    if (angles.y > fTempMaxY)
        angles.y = fTempMaxY;

    float fTempMinZ = m_minLimit.z;
    float fTempMaxZ = m_maxLimit.z;

    if (m_boneTag == BONETAG_HEAD)
    {
        BoneInfo_t boneInfo = BoneNodeManager_c::ms_boneInfos[GetIdFromBoneTag(m_boneTag)];
        float fLimitRange = CMaths::Max(0.0f, 1.0f - CMaths::Abs(angles.x) / 45.0f);
        fTempMinZ = boneInfo.poseRots[2] + (fTempMinZ - boneInfo.poseRots[2]) * fLimitRange;
        fTempMaxZ = boneInfo.poseRots[2] + (fTempMaxZ - boneInfo.poseRots[2]) * fLimitRange;
    }

    if (angles.z < fTempMinZ)
        angles.z = fTempMinZ;
    if (angles.z > fTempMaxZ)
        angles.z = fTempMaxZ;

    EulerToQuat(&angles, &m_keyFrameQuat);
}

float BoneNode_c::GetSpeed()
{
    return m_speed;
}

void BoneNode_c::SetSpeed(float speed)
{
    m_speed = speed;
}

BoneInfo_t BoneNodeManager_c::ms_boneInfos[32] = {
    {BONETAG_ROOT, -1, {-0.2f, 0.4f, 87.3f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_PELVIS, BONETAG_ROOT, {-1.8e+02f, -88.5f, 9e+01f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_SPINE, BONETAG_PELVIS, {2.1f, 0.0f, -0.8f}, {3e+01f, 3e+01f}, {2e+01f, 2e+01f}, {5.0f, 6e+01f}},
    {BONETAG_SPINE1, BONETAG_SPINE, {2.6f, 0.4f, 6.1f}, {1e+01f, 1e+01f}, {1e+01f, 1e+01f}, {15.0f, 1e+01f}},
    {BONETAG_NECK, BONETAG_SPINE1, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_HEAD, BONETAG_NECK, {-1.8f, -0.5f, -7.3f}, {65.0f, 65.0f}, {15.0f, 15.0f}, {45.0f, 45.0f}},
    {BONETAG_L_BROW, BONETAG_HEAD, {-1.4f, -9.0f, 81.5f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_BROW, BONETAG_HEAD, {3.2f, 6.7f, 81.7f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_JAW, BONETAG_HEAD, {0.0f, 0.0f, 111.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_CLAVICLE, BONETAG_NECK, {22.0f, 80.6f, -166.7f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_UPPERARM, BONETAG_R_CLAVICLE, {-5.4f, -45.0f, -13.0f}, {0.0f, 0.0f}, {0.0f, 115.0f}, {9e+01f, 45.0f}},
    {BONETAG_R_FOREARM, BONETAG_R_UPPERARM, {0.0f, 0.0f, -13.6f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {135.0f, 13.0f}},
    {BONETAG_R_HAND, BONETAG_R_FOREARM, {113.4f, -4.0f, 6.5f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_FINGERS, BONETAG_R_HAND, {0.0f, 0.0f, 19.5f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_FINGER01, BONETAG_R_FINGERS, {0.0f, 0.0f, 13.3f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_CLAVICLE, BONETAG_NECK, {-22.0f, -80.6f, -166.7f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_UPPERARM, BONETAG_L_CLAVICLE, {5.4f, 45.6f, -13.0f}, {0.0f, 0.0f}, {115.0f, 0.0f}, {9e+01f, 45.0f}},
    {BONETAG_L_FOREARM, BONETAG_L_UPPERARM, {0.0f, 0.0f, -13.6f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {135.0f, 13.0f}},
    {BONETAG_L_HAND, BONETAG_L_FOREARM, {-113.4f, 4.0f, 6.5f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_FINGERS, BONETAG_L_HAND, {0.0f, 0.0f, 19.5f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_FINGER01, BONETAG_L_FINGERS, {0.0f, 0.0f, 13.3f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_THIGH, BONETAG_PELVIS, {176.0f, -7.7f, 165.9f}, {0.0f, 0.0f}, {2e+01f, 5.0f}, {3e+01f, 0.0f}},
    {BONETAG_L_CALF, BONETAG_L_THIGH, {0.0f, 0.0f, -24.4f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {1.1e+02f, 0.0f}},
    {BONETAG_L_FOOT, BONETAG_L_CALF, {-1.4f, -5.0f, 1e+01f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_TOE, BONETAG_L_FOOT, {0.0f, 0.0f, 9e+01f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_THIGH, BONETAG_PELVIS, {-176.0f, 7.7f, 165.9f}, {0.0f, 0.0f}, {5.0f, 2e+01f}, {3e+01f, 0.0f}},
    {BONETAG_R_CALF, BONETAG_R_THIGH, {0.0f, 0.0f, -24.4f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {1.1e+02f, 0.0f}},
    {BONETAG_R_FOOT, BONETAG_R_CALF, {1.4f, 5.0f, 1e+01f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_TOE, BONETAG_R_FOOT, {0.0f, 0.0f, 9e+01f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_L_BREAST, BONETAG_SPINE1, {15.1f, -1.9f, 81.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_R_BREAST, BONETAG_SPINE1, {-6.0f, 2.0f, 84.3f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
    {BONETAG_BELLY, BONETAG_SPINE, {0.0f, 0.0f, 88.1f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
};

BoneNodeManager_c g_boneNodeMan;

void BoneNode_c::CalcWldMat(rw::Matrix* pParentMat)
{
    rw::Matrix thisMat;

    QuatConvertToMatrix(&m_keyFrameQuat, &thisMat);
    thisMat.pos = m_keyFrameTrans;
    rw::Matrix::mult(&m_wldMat, &thisMat, pParentMat);

    BoneNode_c* pChildNode = (BoneNode_c*)m_childList.GetHead();
    while (pChildNode)
    {
        pChildNode->CalcWldMat(&m_wldMat);
        pChildNode = (BoneNode_c*)m_childList.GetNext(pChildNode);
    }
}

void BoneNode_c::BlendKeyframe(float blend)
{
    if (blend >= 1.0)
    {
        m_pAnimKeyFrame->q = m_keyFrameQuat;
    }
    else if (blend > 0.0f)
    {
        rw::Quat q1 = m_pAnimKeyFrame->q;
        rw::Quat q2 = m_keyFrameQuat;

        m_pAnimKeyFrame->q = QuatSlerp(q1, q2, blend);
    }
}

int32 BoneNode_c::GetIdFromBoneTag(int32 boneTag)
{
    for (int32 i = 0; i < 32; i++)
    {
        if (boneTag == BoneNodeManager_c::ms_boneInfos[i].boneTag)
            return i;
    }

    return -1;
}

void BoneNode_c::QuatToEuler(rw::Quat* quat, rw::V3d* euler)
{
    float matrix[3][3];
    float cx, sx;
    float sy, cy, yr;
    float xr, zr;
    float cz, sz;

    matrix[0][0] = 1.0f - (2.0f * quat->y * quat->y) - (2.0f * quat->z * quat->z);
    matrix[1][0] = (2.0f * quat->x * quat->y) + (2.0f * quat->w * quat->z);
    matrix[2][0] = (2.0f * quat->x * quat->z) - (2.0f * quat->w * quat->y);
    matrix[2][1] = (2.0f * quat->y * quat->z) + (2.0f * quat->w * quat->x);
    matrix[2][2] = 1.0f - (2.0f * quat->x * quat->x) - (2.0f * quat->y * quat->y);

    sy = -matrix[2][0];
    cy = sqrt(1 - (sy * sy));
    yr = atan2(sy, cy);
    euler->y = (yr * 180.0f) / PI;

    if (sy != 1.0f && sy != -1.0f)
    {
        cx = matrix[2][2] / cy;
        sx = matrix[2][1] / cy;
        xr = atan2(sx, cx);
        euler->x = (xr * 180.0f) / PI;

        cz = matrix[0][0] / cy;
        sz = matrix[1][0] / cy;
        zr = atan2(sz, cz);
        euler->z = (zr * 180.0f) / PI;
    }
    else
    {
        matrix[1][1] = 1.0f - (2.0f * quat->x * quat->x) - (2.0f * quat->z * quat->z);
        matrix[1][2] = (2.0f * quat->y * quat->z) - (2.0f * quat->w * quat->x);
        cx = matrix[1][1];
        sx = -matrix[1][2];
        xr = atan2(sx, cx);
        euler->x = (xr * 180.0f) / PI;

        cz = 1.0f;
        sz = 0.0f;
        zr = atan2(sz, cz);
        euler->z = (zr * 180.0f) / PI;
    }
}

void BoneNode_c::EulerToQuat(rw::V3d* euler, rw::Quat* quat)
{
    float rx, ry, rz;
    float tx, ty, tz;
    float cx, cy, cz;
    float sx, sy, sz;
    float cc, cs, sc, ss;
    float magnitude;

    rx = (euler->x * PI) / 180.0f;
    ry = (euler->y * PI) / 180.0f;
    rz = (euler->z * PI) / 180.0f;

    tx = rx * 0.5f;
    ty = ry * 0.5f;
    tz = rz * 0.5f;

    cx = CMaths::Cos(tx);
    cy = CMaths::Cos(ty);
    cz = CMaths::Cos(tz);
    sx = CMaths::Sin(tx);
    sy = CMaths::Sin(ty);
    sz = CMaths::Sin(tz);

    cc = cx * cz;
    cs = cx * sz;
    sc = cz * sx;
    ss = sx * sz;

    quat->x = (cy * sc) - (sy * cs);
    quat->y = (cc * sy) + (cy * ss);
    quat->z = (cy * cs) - (sy * sc);
    quat->w = (cy * cc) + (sy * ss);

    magnitude = quat->x * quat->x + quat->y * quat->y + quat->z * quat->z + quat->w * quat->w;

    quat->x /= magnitude;
    quat->y /= magnitude;
    quat->z /= magnitude;
    quat->w /= magnitude;
}

BoneNodeManager_c::BoneNodeManager_c() {}

BoneNodeManager_c::~BoneNodeManager_c() {}

bool BoneNodeManager_c::Init()
{
    for (int32 i = 0; i < 128; i++)
        m_boneNodePool.AddItem(&m_boneNodes[i]);

    return true;
}

void BoneNodeManager_c::Exit()
{
    m_boneNodePool.RemoveAll();
}

void BoneNodeManager_c::Reset()
{
    Exit();
    Init();
}

BoneNode_c* BoneNodeManager_c::GetBoneNode()
{
    return (BoneNode_c*)m_boneNodePool.RemoveHead();
}

void BoneNodeManager_c::ReturnBoneNode(BoneNode_c* pBoneNode)
{
    m_boneNodePool.AddItem(pBoneNode);
}
