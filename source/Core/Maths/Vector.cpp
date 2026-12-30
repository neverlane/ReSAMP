#include "Vector.h"

#include "Matrix.h"
#include "SIMD.h"

CVector CrossProduct(const CVector& v1, const CVector& v2)
{
    CVector vec;
    vec.x = v1.y * v2.z - v1.z * v2.y;
    vec.y = v1.z * v2.x - v1.x * v2.z;
    vec.z = v1.x * v2.y - v1.y * v2.x;
    return vec;
}

SIMD_BEGIN

CVector Multiply3x3(const CMatrix& m, const CVector& v)
{
    CVector vec;
    (Vec4::LoadColumn(&m.xx) * Vec4::Splat(v.x) + Vec4::LoadColumn(&m.xy) * Vec4::Splat(v.y) + Vec4::LoadColumn(&m.xz) * Vec4::Splat(v.z)).Store3(&vec.x);
    return vec;
}

CVector Multiply3x3(const CVector& v, const CMatrix& m)
{
    CVector vec;
    Vec4 a = Vec4::LoadColumn(&m.xx);
    Vec4 b = Vec4::LoadColumn(&m.xy);
    Vec4 c = Vec4::LoadColumn(&m.xz);
    Vec4::Transpose3(a, b, c);
    (a * Vec4::Splat(v.x) + b * Vec4::Splat(v.y) + c * Vec4::Splat(v.z)).Store3(&vec.x);
    return vec;
}

void CVector::FromMultiply(const CMatrix& m, const CVector& v)
{
    (Vec4::LoadColumn(&m.tx) + Vec4::LoadColumn(&m.xx) * Vec4::Splat(v.x) + Vec4::LoadColumn(&m.xy) * Vec4::Splat(v.y) + Vec4::LoadColumn(&m.xz) * Vec4::Splat(v.z)).Store3(&x);
}

CVector operator*(const CMatrix& m, const CVector& v)
{
    CVector vec;
    (Vec4::LoadColumn(&m.xx) * Vec4::Splat(v.x) + Vec4::LoadColumn(&m.xy) * Vec4::Splat(v.y) + Vec4::LoadColumn(&m.xz) * Vec4::Splat(v.z) + Vec4::LoadColumn(&m.tx)).Store3(&vec.x);
    return vec;
}

SIMD_END

void CVector::Normalise()
{
    float MagSqr;

    MagSqr = MagnitudeSqr();
    if (MagSqr <= 0.0f)
        x = 1.0f;
    else
        *this *= CMaths::RecipSqrt(MagSqr);
}

float CVector::NormaliseAndMag()
{
    float MagSqr;

    MagSqr = MagnitudeSqr();
    if (MagSqr <= 0.0f)
    {
        x = 1.0f;
        return 1.0f;
    }
    float rsqr = CMaths::RecipSqrt(MagSqr);
    *this *= rsqr;
    return 1.0f / rsqr;
}

void RotateVecAboutVec(rw::V3d* vecRes, rw::V3d* vec, rw::V3d* axis, float angle)
{
    float c = CMaths::CosTabel(angle);
    float s = CMaths::SinTabel(angle);
    float t = 1.0f - c;

    float txx = t * axis->x * axis->x;
    float tyy = t * axis->y * axis->y;
    float tzz = t * axis->z * axis->z;

    float txy = t * axis->x * axis->y;
    float txz = t * axis->x * axis->z;
    float tyz = t * axis->y * axis->z;

    float sx = s * axis->x;
    float sy = s * axis->y;
    float sz = s * axis->z;

    float Ax = txx + c;
    float Ay = txy - sz;
    float Az = txz + sy;

    float Bx = txy + sz;
    float By = tyy + c;
    float Bz = tyz - sx;

    float Cx = txz - sy;
    float Cy = tyz + sx;
    float Cz = tzz + c;

    vecRes->x = vec->x * Ax + vec->y * Ay + vec->z * Az;
    vecRes->y = vec->x * Bx + vec->y * By + vec->z * Bz;
    vecRes->z = vec->x * Cx + vec->y * Cy + vec->z * Cz;
}
