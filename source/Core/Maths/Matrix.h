#pragma once

#include "../_types.h"
#include "Vector.h"

class CQuaternion;

class CMatrix
{
public:
    float xx, yx, zx, pad1;            // right
    float xy, yy, zy, pad2;            // forward
    float xz, yz, zz, pad3;            // up
    float tx, ty, tz, pad4;            // translation
    rw::Matrix* m_pRwMat;
    uint32 m_owner;

    CMatrix()
    {
        m_pRwMat = NULL;
        m_owner = false;
    }
    CMatrix(const CMatrix&);
    CMatrix(rw::Matrix*, bool = false);            // the default lets ProcessCommands1900To1999 pass an RwMatrix * to SetMatrix
    explicit CMatrix(float s)
    {
        m_pRwMat = NULL;
        m_owner = false;
        SetScale(s);
    }
    ~CMatrix();

    void Attach(rw::Matrix* pRwMat, bool owner);
    void Detach();
    void UpdateRW() const;
    void Update();
    void UpdateRwMatrix(rw::Matrix* pRwMatrix) const;
    void UpdateMatrix(rw::Matrix* pMatrix);

    const CVector& GetRight() const
    {
        return *(const CVector*)&xx;
    }
    const CVector& GetForward() const
    {
        return *(const CVector*)&xy;
    }
    const CVector& GetUp() const
    {
        return *(const CVector*)&xz;
    }
    CVector& GetRight()
    {
        return *(CVector*)&xx;
    }
    CVector& GetForward()
    {
        return *(CVector*)&xy;
    }
    CVector& GetUp()
    {
        return *(CVector*)&xz;
    }
    const CVector& GetTranslate() const
    {
        return *(const CVector*)&tx;
    }
    CVector& GetTranslate()
    {
        return *(CVector*)&tx;
    }
    void SetUnity();
    void ResetOrientation();
    void SetScale(float s);
    void SetScale(float sx, float sy, float sz);
    void SetTranslate(float x, float y, float z);
    void SetTranslate(const CVector& v)
    {
        SetTranslate(v.x, v.y, v.z);
    }
    void SetTranslateOnly(float x, float y, float z);
    void SetTranslateOnly(const CVector& v)
    {
        SetTranslateOnly(v.x, v.y, v.z);
    }
    void SetRotateXOnly(float a);
    void SetRotateYOnly(float a);
    void SetRotateZOnly(float a);
    void SetRotateX(float a);
    void SetRotateY(float a);
    void SetRotateZ(float a);
    void SetRotate(float ax, float ay, float az);
    void SetRotate(const CQuaternion& q);

    void Scale(float s)
    {
        for (int32 i = 0; i < 12; i += 4)
        {
            (&xx)[i + 0] *= s;
            (&xx)[i + 1] *= s;
            (&xx)[i + 2] *= s;
        }
    }
    // Scale(float)'s loop, one factor per column
    void Scale(float sx, float sy, float sz)
    {
        for (int32 i = 0; i < 12; i += 4)
        {
            (&xx)[i + 0] *= sx;
            (&xx)[i + 1] *= sy;
            (&xx)[i + 2] *= sz;
        }
    }

    void Translate(float x, float y, float z);
    void Translate(const CVector& v)
    {
        Translate(v.x, v.y, v.z);
    }
    void RotateX(float a);
    void RotateY(float a);
    void RotateZ(float a);
    void Rotate(float ax, float ay, float az);
    void Rotate(const CVector& v)
    {
        Rotate(v.x, v.y, v.z);
    }

    void Reorthogonalise();
    void ForceUpVector(CVector NewUp);
    void ConvertToEulerAngles(float& x, float& y, float& z, int32 order);
    void ConvertFromEulerAngles(float x, float y, float z, int32 order);

    rw::Matrix* GetRwMatrix() const
    {
        return m_pRwMat;
    }
    rw::Matrix* CopyToRwMatrix(rw::Matrix* pMatrix) const;

    CMatrix& operator=(const CMatrix& m);
    CMatrix& operator+=(const CMatrix& m);
    CMatrix& operator*=(const CMatrix& m);
};

CMatrix Invert(const CMatrix& m);
CMatrix& Invert(const CMatrix& m, CMatrix& output);
CMatrix operator*(const CMatrix& m1, const CMatrix& m2);
CMatrix operator+(const CMatrix& m1, const CMatrix& m2);
CVector operator*(const CMatrix& m, const CVector& v);
void TransformPoints(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource);
void TransformVectors(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource);

inline CMatrix& CMatrix::operator*=(const CMatrix& m)
{
    *this = *this * m;
    return *this;
}

inline void CMatrix::Translate(float x, float y, float z)
{
    tx += x;
    ty += y;
    tz += z;
}

class CCompressedMatrixNotAligned
{
public:
    float CoorX;
    float CoorY;
    float CoorZ;
    int8 Matrix_xx;
    int8 Matrix_yx;
    int8 Matrix_zx;
    int8 Matrix_xy;
    int8 Matrix_yy;
    int8 Matrix_zy;
};
