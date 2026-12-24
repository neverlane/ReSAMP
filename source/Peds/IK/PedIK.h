#pragma once

#include "../../Core/_types.h"

struct AnimBlendFrameData;
class CPed;
class CVector;

enum MoveLimbResult
{
    CANT_REACH_TARGET,
    HAVENT_REACHED_TARGET,
    REACHED_TARGET,
};

typedef struct
{
    float maxYaw;
    float minYaw;
    float yawD;
    float maxPitch;
    float minPitch;
    float pitchD;
} LimbMovementInfo;

typedef struct
{
    float yaw;
    float pitch;
} LimbOrientation;

// CPedIK::m_flags
enum
{
    PEDIK_GUN_REACHED_TARGET = 1,
    PEDIK_TORSO_USED,
    PEDIK_USE_ARM = 4,
    PEDIK_SLOPE_PITCH = 8,
    PEDIK_EVERYTHING_USED = 16,
};

class CPedIK
{
    CPed* m_pPed;
    LimbOrientation m_torsoOrien;
    float m_fSlopePitch;
    float m_fSlopePitchLimitMult;
    float m_fSlopeRoll;
    float m_fBodyRoll;
    uint32 m_flags;
    static LimbMovementInfo ms_torsoInfo;

public:
    static rw::V3d XaxisIK;
    static rw::V3d YaxisIK;
    static rw::V3d ZaxisIK;

private:
    MoveLimbResult MoveLimb(LimbOrientation& limb, float yaw, float pitch, LimbMovementInfo& limbInfo);
    MoveLimbResult MoveLimb(LimbOrientation& limb, float yaw, float pitch, LimbMovementInfo& limbInfo, float fBlendAmount);

public:
    CPedIK(CPed*);
    void SetFlag(uint32 flag)
    {
        m_flags |= flag;
    }
    void ClearFlag(uint32 flag)
    {
        m_flags &= ~flag;
    }
    bool IsFlagSet(uint32 flag)
    {
        return (m_flags & flag) ? true : false;
    }
    bool PointGunAtPosition(const CVector& pos, float fBlendAmount);
    bool PointGunInDirection(float yaw, float pitch, bool bRollPitch, float fBlendAmount);
    void RotateTorso(AnimBlendFrameData* pFrameData, LimbOrientation& torso, bool bCancelRoll);
    void RotateTorsoForArm(const CVector& vecTarget);
    void PitchForSlope();
    float GetSlopeAngle()
    {
        return m_fSlopePitch;
    }
    void SetSlopeAngle(float fPitch)
    {
        m_fSlopePitch = fPitch;
    }
    float GetSlopeRollAngle()
    {
        return m_fSlopeRoll;
    }
    void SetSlopeRollAngle(float fRoll)
    {
        m_fSlopeRoll = fRoll;
    }
    void SetBodyRollAngle(float fRoll)
    {
        m_fBodyRoll = fRoll;
    }
};
