#include "Vector.h"

#include "Matrix.h"

CVector CrossProduct(const CVector& v1, const CVector& v2)
{
    CVector vec;
    vec.x = v1.y * v2.z - v1.z * v2.y;
    vec.y = v1.z * v2.x - v1.x * v2.z;
    vec.z = v1.x * v2.y - v1.y * v2.x;
    return vec;
}

CVector Multiply3x3(const CMatrix& m, const CVector& v)
{
    CVector vec;
    vec.x = m.xx * v.x + m.xy * v.y + m.xz * v.z;
    vec.y = m.yx * v.x + m.yy * v.y + m.yz * v.z;
    vec.z = m.zx * v.x + m.zy * v.y + m.zz * v.z;
    return vec;
}

CVector Multiply3x3(const CVector& v, const CMatrix& m)
{
    CVector vec;
    vec.x = m.xx * v.x + m.yx * v.y + m.zx * v.z;
    vec.y = m.xy * v.x + m.yy * v.y + m.zy * v.z;
    vec.z = m.xz * v.x + m.yz * v.y + m.zz * v.z;
    return vec;
}

void CVector::FromMultiply(const CMatrix& m, const CVector& v)
{
    x = m.tx + m.xx * v.x + m.xy * v.y + m.xz * v.z;
    y = m.ty + m.yx * v.x + m.yy * v.y + m.yz * v.z;
    z = m.tz + m.zx * v.x + m.zy * v.y + m.zz * v.z;
}

CVector operator*(const CMatrix& m, const CVector& v)
{
    CVector vec;
    vec.x = m.xx * v.x + m.xy * v.y + m.xz * v.z + m.tx;
    vec.y = m.yx * v.x + m.yy * v.y + m.yz * v.z + m.ty;
    vec.z = m.zx * v.x + m.zy * v.y + m.zz * v.z + m.tz;
    return vec;
}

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
