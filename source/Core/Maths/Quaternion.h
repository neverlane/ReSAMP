#pragma once

#include "Maths.h"

typedef struct
{
    float v[4];
} QuaternionData;

class CQuaternion
{
public:
    float x;
    float y;
    float z;
    float w;

    CQuaternion() {}
    CQuaternion(const rw::Quat&);
    CQuaternion(const rw::Matrix&);
    CQuaternion(float, float, float);
    CQuaternion(float ax, float ay, float az, float aw)
    {
        Set(ax, ay, az, aw);
    }
    explicit CQuaternion(const rw::V3d&);
    CQuaternion(const CQuaternion&);
    CQuaternion(const QuaternionData& q)
    {
        Set(q.v[0], q.v[1], q.v[2], q.v[3]);
    }
    ~CQuaternion() {}

    void Set(const rw::Matrix& mat);
    void Set(float ax, float ay, float az);
    void Set(float ax, float ay, float az, float aw)
    {
        x = ax;
        y = ay;
        z = az;
        w = aw;
    }
    void Set(const rw::V3d&);
    void Set(rw::V3d* pVec, float fRotation);
    void Get(rw::Matrix* pmat) const;
    void Get(float* pax, float* pay, float* paz) const;
    void Get(rw::V3d*) const;
    void Get(rw::V3d* pVec, float* fRotation) const;

    float GetLengthSquared()
    {
        return x * x + y * y + z * z + w * w;
    }
    void Invert()
    {
        x = -x;
        y = -y;
        z = -z;
    }
    void Copy(const CQuaternion& quat)
    {
        x = quat.x;
        y = quat.y;
        z = quat.z;
        w = quat.w;
    }
    void Scale(float f)
    {
        x *= f;
        y *= f;
        z *= f;
        w *= f;
    }
    void Normalise()
    {
        float lenSqr = GetLengthSquared();
        if (lenSqr == 0.0f)
        {
            w = 1.0f;
            return;
        }
        float det = CMaths::RecipSqrt(lenSqr);
        x *= det;
        y *= det;
        z *= det;
        w *= det;
    }
    void Slerp(const CQuaternion& quatStart, const CQuaternion& quatEnd, float fInterpValue);
    void Slerp(const CQuaternion& quatStart, const CQuaternion& quatEnd, float fTheta, float fOOSinTheta, float fInterpValue);

    CQuaternion& operator=(const CQuaternion& q)
    {
        Copy(q);
        return *this;
    }
    CQuaternion& operator+=(const CQuaternion& q)
    {
        x += q.x;
        y += q.y;
        z += q.z;
        w += q.w;
        return *this;
    }
    CQuaternion& operator-=(const CQuaternion& q)
    {
        x -= q.x;
        y -= q.y;
        z -= q.z;
        w -= q.w;
        return *this;
    }
    CQuaternion& operator*=(const float);
    CQuaternion& operator/=(const float);
};

inline float DotProduct(const CQuaternion& quat1, const CQuaternion& quat2)
{
    return quat1.x * quat2.x + quat1.y * quat2.y + quat1.z * quat2.z + quat1.w * quat2.w;
}

inline void InitSlerp(const CQuaternion& quatStart, const CQuaternion& quatEnd, float* pTheta, float* pOOSinTheta)
{
    float fCosT = DotProduct(quatStart, quatEnd);
    if (fCosT > 1.0f)
        fCosT = 1.0f;
    *pTheta = CMaths::ACos(fCosT);
    if (*pTheta != 0.0f)
        *pOOSinTheta = 1.0f / CMaths::Sin(*pTheta);
    else
        *pOOSinTheta = 0.0f;
}
