#pragma once

#include "Maths.h"

class CMatrix;

class CVector : public rw::V3d
{
public:
    CVector() {}
    CVector(float x, float y, float z)
    {
        this->x = x;
        this->y = y;
        this->z = z;
    }
    CVector(const rw::V3d& v) : rw::V3d(v) {}

    void Normalise();
    float NormaliseAndMag();

    float Magnitude() const
    {
        return CMaths::Sqrt(MagnitudeSqr());
    }
    float Magnitude2D() const
    {
        return CMaths::Sqrt(x * x + y * y);
    }
    float MagnitudeSqr() const;
    float Magnitude2DSqr() const
    {
        return x * x + y * y;
    }

    // the returned sum is in parentheses, as RenderWare's RwV3dDotProductMacro has it
    friend float DotProduct(const CVector& v1, const CVector& v2)
    {
        return (v1.x * v2.x + v1.y * v2.y + v1.z * v2.z);
    }

    CVector& operator+=(const CVector& v);
    CVector& operator-=(const CVector& v);
    CVector& operator*=(const CVector& v);
    CVector& operator*=(float f);
    CVector& operator/=(float f);

    void FromAdd(const CVector& a, const CVector& b)
    {
        x = a.x + b.x;
        y = a.y + b.y;
        z = a.z + b.z;
    }
    void FromSubtract(const CVector& a, const CVector& b)
    {
        x = a.x - b.x;
        y = a.y - b.y;
        z = a.z - b.z;
    }
    void FromMultiply(const CVector& a, const float f)
    {
        x = a.x * f;
        y = a.y * f;
        z = a.z * f;
    }
    void FromCross(const CVector& a, const CVector& b)
    {
        x = a.y * b.z - a.z * b.y;
        y = a.z * b.x - a.x * b.z;
        z = a.x * b.y - a.y * b.x;
    }
    void FromMultiply(const CMatrix& m, const CVector& v);

    void Set(const float xx, const float yy, const float zz)
    {
        x = xx;
        y = yy;
        z = zz;
    }
};

inline CVector operator-(const CVector& v)
{
    return CVector(-v.x, -v.y, -v.z);
}
inline CVector operator+(const CVector& v1, const CVector& v2)
{
    return CVector(v1.x + v2.x, v1.y + v2.y, v1.z + v2.z);
}
inline CVector operator-(const CVector& v1, const CVector& v2)
{
    return CVector(v1.x - v2.x, v1.y - v2.y, v1.z - v2.z);
}
inline CVector operator*(float f, const CVector& v)
{
    return CVector(f * v.x, f * v.y, f * v.z);
}
inline CVector operator*(const CVector& v, float f)
{
    return f * v;
}
inline CVector operator*(const CVector& v1, const CVector& v2)
{
    return CVector(v1.x * v2.x, v1.y * v2.y, v1.z * v2.z);
}
inline CVector operator/(const CVector& v, float f)
{
    return v * (1.0f / f);
}

inline bool operator==(const CVector& v1, const CVector& v2)
{
    return v1.x == v2.x && v1.y == v2.y && v1.z == v2.z;
}

inline bool operator!=(const CVector& v1, const CVector& v2)
{
    return !(v1 == v2);
}

inline CVector& CVector::operator+=(const CVector& v)
{
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}

inline CVector& CVector::operator-=(const CVector& v)
{
    x -= v.x;
    y -= v.y;
    z -= v.z;
    return *this;
}

inline CVector& CVector::operator*=(float f)
{
    x *= f;
    y *= f;
    z *= f;
    return *this;
}

inline CVector& CVector::operator*=(const CVector& v)
{
    x *= v.x;
    y *= v.y;
    z *= v.z;
    return *this;
}

inline CVector& CVector::operator/=(float f)
{
    float oof = 1.0f / f;
    x *= oof;
    y *= oof;
    z *= oof;
    return *this;
}

inline float CVector::MagnitudeSqr() const
{
    return (x * x + y * y + z * z);
}

CVector CrossProduct(const CVector& v1, const CVector& v2);

CVector Multiply3x3(const CMatrix& m, const CVector& v);
CVector Multiply3x3(const CVector& v, const CMatrix& m);

void RotateVecAboutVec(rw::V3d* vecRes, rw::V3d* vec, rw::V3d* axis, float angle);            // by an angle in radians, through the sine table
