#include "Matrix.h"

#include "Maths.h"
#include "Quaternion.h"
#include "SIMD.h"

#include <string.h>

CMatrix::CMatrix(const CMatrix& m) : m_pRwMat(NULL), m_owner(false)
{
    *this = m;
}

CMatrix::CMatrix(rw::Matrix* pRwMat, bool owner)
{
    m_pRwMat = NULL;
    Attach(pRwMat, owner);
}

CMatrix::~CMatrix()
{
    if (m_owner && m_pRwMat)
        m_pRwMat->destroy();
}

void CMatrix::Attach(rw::Matrix* pRwMat, bool owner)
{
    if (m_pRwMat && m_owner)
        m_pRwMat->destroy();
    m_pRwMat = pRwMat;
    m_owner = owner;
    Update();
}

void CMatrix::Detach()
{
    if (m_pRwMat && m_owner)
        m_pRwMat->destroy();
    m_pRwMat = NULL;
}

void CMatrix::UpdateMatrix(rw::Matrix* pMatrix)
{
    xx = pMatrix->right.x;
    yx = pMatrix->right.y;
    zx = pMatrix->right.z;
    xy = pMatrix->up.x;
    yy = pMatrix->up.y;
    zy = pMatrix->up.z;
    xz = pMatrix->at.x;
    yz = pMatrix->at.y;
    zz = pMatrix->at.z;
    tx = pMatrix->pos.x;
    ty = pMatrix->pos.y;
    tz = pMatrix->pos.z;
}

void CMatrix::UpdateRwMatrix(rw::Matrix* pRwMatrix) const
{
    pRwMatrix->right.x = xx;
    pRwMatrix->right.y = yx;
    pRwMatrix->right.z = zx;
    pRwMatrix->up.x = xy;
    pRwMatrix->up.y = yy;
    pRwMatrix->up.z = zy;
    pRwMatrix->at.x = xz;
    pRwMatrix->at.y = yz;
    pRwMatrix->at.z = zz;
    pRwMatrix->pos.x = tx;
    pRwMatrix->pos.y = ty;
    pRwMatrix->pos.z = tz;
    pRwMatrix->update();
}

CMatrix& CMatrix::operator+=(const CMatrix& m)
{
    xx += m.xx;
    xy += m.xy;
    xz += m.xz;
    yx += m.yx;
    yy += m.yy;
    yz += m.yz;
    zx += m.zx;
    zy += m.zy;
    zz += m.zz;
    tx += m.tx;
    ty += m.ty;
    tz += m.tz;
    return *this;
}

void CMatrix::SetUnity()
{
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::ResetOrientation()
{
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
}

void CMatrix::SetScale(float s)
{
    xx = s;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = s;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = s;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetScale(float sx, float sy, float sz)
{
    xx = sx;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = sy;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = sz;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetTranslate(float x, float y, float z)
{
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
    tx = x;
    ty = y;
    tz = z;
}

void CMatrix::SetTranslateOnly(float x, float y, float z)
{
    tx = x;
    ty = y;
    tz = z;
}

void CMatrix::SetRotateXOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = ca;
    zy = sa;
    xz = 0.0f;
    yz = -sa;
    zz = ca;
}

void CMatrix::SetRotateYOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = ca;
    yx = 0.0f;
    zx = -sa;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = sa;
    yz = 0.0f;
    zz = ca;
}

void CMatrix::SetRotateZOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = ca;
    yx = sa;
    zx = 0.0f;
    xy = -sa;
    yy = ca;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
}

void CMatrix::SetRotateX(float a)
{
    SetRotateXOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotateY(float a)
{
    SetRotateYOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotateZ(float a)
{
    SetRotateZOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotate(float ax, float ay, float az)
{
    float cax = CMaths::Cos(ax);
    float sax = CMaths::Sin(ax);
    float cay = CMaths::Cos(ay);
    float say = CMaths::Sin(ay);
    float caz = CMaths::Cos(az);
    float saz = CMaths::Sin(az);

    float saz_x_sax = saz * sax;
    float caz_x_sax = caz * sax;

    xx = cay * caz - saz_x_sax * say;
    yx = cay * saz + caz_x_sax * say;
    zx = -cax * say;
    xy = -saz * cax;
    yy = cax * caz;
    zy = sax;
    xz = say * caz + saz_x_sax * cay;
    yz = say * saz - caz_x_sax * cay;
    zz = cax * cay;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::RotateX(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    float tmp[8];
    tmp[0] = ca * yx - sa * zx;
    tmp[1] = sa * yx + ca * zx;
    tmp[2] = ca * yy - sa * zy;
    tmp[3] = sa * yy + ca * zy;
    tmp[4] = ca * yz - sa * zz;
    tmp[5] = sa * yz + ca * zz;
    tmp[6] = ca * ty - sa * tz;
    tmp[7] = sa * ty + ca * tz;

    yx = tmp[0];
    zx = tmp[1];
    yy = tmp[2];
    zy = tmp[3];
    yz = tmp[4];
    zz = tmp[5];
    ty = tmp[6];
    tz = tmp[7];
}

void CMatrix::RotateY(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);

    float tmp[8];
    tmp[0] = ca * xx + sa * zx;
    tmp[1] = -sa * xx + ca * zx;
    tmp[2] = ca * xy + sa * zy;
    tmp[3] = -sa * xy + ca * zy;
    tmp[4] = ca * xz + sa * zz;
    tmp[5] = -sa * xz + ca * zz;
    tmp[6] = ca * tx + sa * tz;
    tmp[7] = -sa * tx + ca * tz;

    xx = tmp[0];
    zx = tmp[1];
    xy = tmp[2];
    zy = tmp[3];
    xz = tmp[4];
    zz = tmp[5];
    tx = tmp[6];
    tz = tmp[7];
}

void CMatrix::RotateZ(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    float tmp[8];
    tmp[0] = ca * xx - sa * yx;
    tmp[1] = sa * xx + ca * yx;
    tmp[2] = ca * xy - sa * yy;
    tmp[3] = sa * xy + ca * yy;
    tmp[4] = ca * xz - sa * yz;
    tmp[5] = sa * xz + ca * yz;
    tmp[6] = ca * tx - sa * ty;
    tmp[7] = sa * tx + ca * ty;

    xx = tmp[0];
    yx = tmp[1];
    xy = tmp[2];
    yy = tmp[3];
    xz = tmp[4];
    yz = tmp[5];
    tx = tmp[6];
    ty = tmp[7];
}

void CMatrix::Rotate(float ax, float ay, float az)
{
    float cax = CMaths::Cos(ax);
    float sax = CMaths::Sin(ax);
    float cay = CMaths::Cos(ay);
    float say = CMaths::Sin(ay);
    float caz = CMaths::Cos(az);
    float saz = CMaths::Sin(az);

    float saz_x_sax = saz * sax;
    float caz_x_sax = caz * sax;

    float mat[9];
    mat[0] = cay * caz - saz_x_sax * say;
    mat[1] = cay * saz + caz_x_sax * say;
    mat[2] = -say * cax;
    mat[3] = -saz * cax;
    mat[4] = cax * caz;
    mat[5] = sax;
    mat[6] = say * caz + saz_x_sax * cay;
    mat[7] = say * saz - caz_x_sax * cay;
    mat[8] = cax * cay;

    float tmp[12];
    tmp[0] = mat[0] * xx + mat[3] * yx + mat[6] * zx;
    tmp[1] = mat[1] * xx + mat[4] * yx + mat[7] * zx;
    tmp[2] = mat[2] * xx + mat[5] * yx + mat[8] * zx;
    tmp[3] = mat[0] * xy + mat[3] * yy + mat[6] * zy;
    tmp[4] = mat[1] * xy + mat[4] * yy + mat[7] * zy;
    tmp[5] = mat[2] * xy + mat[5] * yy + mat[8] * zy;
    tmp[6] = mat[0] * xz + mat[3] * yz + mat[6] * zz;
    tmp[7] = mat[1] * xz + mat[4] * yz + mat[7] * zz;
    tmp[8] = mat[2] * xz + mat[5] * yz + mat[8] * zz;
    tmp[9] = mat[0] * tx + mat[3] * ty + mat[6] * tz;
    tmp[10] = mat[1] * tx + mat[4] * ty + mat[7] * tz;
    tmp[11] = mat[2] * tx + mat[5] * ty + mat[8] * tz;

    xx = tmp[0];
    yx = tmp[1];
    zx = tmp[2];
    xy = tmp[3];
    yy = tmp[4];
    zy = tmp[5];
    xz = tmp[6];
    yz = tmp[7];
    zz = tmp[8];
    tx = tmp[9];
    ty = tmp[10];
    tz = tmp[11];
}

void CMatrix::Reorthogonalise()
{
    CVector TempUp, TempRight, TempForward;
    float Length, RLength;

    TempUp.x = yx * zy - zx * yy;
    TempUp.y = zx * xy - xx * zy;
    TempUp.z = xx * yy - yx * xy;

    Length = CMaths::Sqrt(TempUp.x * TempUp.x + TempUp.y * TempUp.y + TempUp.z * TempUp.z);
    RLength = 1.0f / Length;
    TempUp.x *= RLength;
    TempUp.y *= RLength;
    TempUp.z *= RLength;

    TempRight.x = yy * TempUp.z - zy * TempUp.y;
    TempRight.y = zy * TempUp.x - xy * TempUp.z;
    TempRight.z = xy * TempUp.y - yy * TempUp.x;

    Length = CMaths::Sqrt(TempRight.x * TempRight.x + TempRight.y * TempRight.y + TempRight.z * TempRight.z);
    RLength = 1.0f / Length;
    TempRight.x *= RLength;
    TempRight.y *= RLength;
    TempRight.z *= RLength;

    TempForward.x = TempUp.y * TempRight.z - TempUp.z * TempRight.y;
    TempForward.y = TempUp.z * TempRight.x - TempUp.x * TempRight.z;
    TempForward.z = TempUp.x * TempRight.y - TempUp.y * TempRight.x;

    xx = TempRight.x;
    yx = TempRight.y;
    zx = TempRight.z;
    xy = TempForward.x;
    yy = TempForward.y;
    zy = TempForward.z;
    xz = TempUp.x;
    yz = TempUp.y;
    zz = TempUp.z;
}

void CMatrix::ForceUpVector(CVector NewUp)
{
    CVector TempRight, TempForward;

    TempRight.x = -NewUp.y * zy + NewUp.z * yy;
    TempRight.y = NewUp.x * zy - NewUp.z * xy;
    TempRight.z = -NewUp.x * yy + NewUp.y * xy;

    TempForward.x = NewUp.y * TempRight.z - NewUp.z * TempRight.y;
    TempForward.y = -NewUp.x * TempRight.z + NewUp.z * TempRight.x;
    TempForward.z = NewUp.x * TempRight.y - NewUp.y * TempRight.x;

    xx = TempRight.x;
    yx = TempRight.y;
    zx = TempRight.z;
    xy = TempForward.x;
    yy = TempForward.y;
    zy = TempForward.z;
    xz = NewUp.x;
    yz = NewUp.y;
    zz = NewUp.z;
}

CMatrix Invert(const CMatrix& m)
{
    CMatrix mat;
    return Invert(m, mat);
}

rw::Matrix* CMatrix::CopyToRwMatrix(rw::Matrix* pMatrix) const
{
    pMatrix->right = *(const rw::V3d*)&xx;
    pMatrix->up = *(const rw::V3d*)&xy;
    pMatrix->at = *(const rw::V3d*)&xz;
    pMatrix->pos = *(const rw::V3d*)&tx;
    pMatrix->update();
    return pMatrix;
}

SIMD_BEGIN

CMatrix& Invert(const CMatrix& m, CMatrix& output)
{
    Vec4 right = Vec4::LoadColumn(&m.xx);
    Vec4 forward = Vec4::LoadColumn(&m.xy);
    Vec4 up = Vec4::LoadColumn(&m.xz);
    Vec4::Transpose3(right, forward, up);
    const Vec4 pos = Vec4::Splat(0.0f) + right * Vec4::Splat(m.tx) + forward * Vec4::Splat(m.ty) + up * Vec4::Splat(m.tz);
    // the pads too, pad1 is the rw matrix's flags
    right.Store4(&output.xx);
    forward.Store4(&output.xy);
    up.Store4(&output.xz);
    (pos * Vec4::Splat(-1.0f)).Store4(&output.tx);
    return output;
}

CMatrix operator*(const CMatrix& m1, const CMatrix& m2)
{
    CMatrix mat;
    const Vec4 right = Vec4::LoadColumn(&m1.xx);
    const Vec4 forward = Vec4::LoadColumn(&m1.xy);
    const Vec4 up = Vec4::LoadColumn(&m1.xz);
    // silentpatch: pad1 is the rw matrix's flags, left as whatever was on the stack a product passed on as one (the
    // hydra's jets) could read as identity. The pads are stored as 0
    (right * Vec4::Splat(m2.xx) + forward * Vec4::Splat(m2.yx) + up * Vec4::Splat(m2.zx)).Store4(&mat.xx);
    (right * Vec4::Splat(m2.xy) + forward * Vec4::Splat(m2.yy) + up * Vec4::Splat(m2.zy)).Store4(&mat.xy);
    (right * Vec4::Splat(m2.xz) + forward * Vec4::Splat(m2.yz) + up * Vec4::Splat(m2.zz)).Store4(&mat.xz);
    (right * Vec4::Splat(m2.tx) + forward * Vec4::Splat(m2.ty) + up * Vec4::Splat(m2.tz) + Vec4::LoadColumn(&m1.tx)).Store4(&mat.tx);
    return mat;
}

CMatrix operator+(const CMatrix& m1, const CMatrix& m2)
{
    CMatrix mat;
    for (int32 i = 0; i < 16; i += 4)
        (Vec4::LoadColumn(&m1.xx + i) + Vec4::LoadColumn(&m2.xx + i)).Store4(&mat.xx + i);
    return mat;
}

void TransformPoints(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource)
{
    const Vec4 right = Vec4::LoadColumn(&m.xx);
    const Vec4 forward = Vec4::LoadColumn(&m.xy);
    const Vec4 up = Vec4::LoadColumn(&m.xz);
    const Vec4 pos = Vec4::LoadColumn(&m.tx);
    while (num--)
    {
        (right * Vec4::Splat(pSource->x) + forward * Vec4::Splat(pSource->y) + up * Vec4::Splat(pSource->z) + pos).Store3(&pResult->x);
        pSource++;
        pResult++;
    }
}

SIMD_END

void TransformVectors(rw::V3d* pResult, int32 num, const CMatrix& m, const rw::V3d* pSource)
{
    while (num--)
    {
        const rw::V3d v = *pSource++;
        pResult->x = m.xx * v.x + m.xy * v.y + m.xz * v.z;
        pResult->y = m.yx * v.x + m.yy * v.y + m.yz * v.z;
        pResult->z = m.zx * v.x + m.zy * v.y + m.zz * v.z;
        pResult++;
    }
}

void CMatrix::Update()
{
    UpdateMatrix(m_pRwMat);
}

void CMatrix::UpdateRW() const
{
    if (m_pRwMat)
        UpdateRwMatrix(m_pRwMat);
}

CMatrix& CMatrix::operator=(const CMatrix& m)
{
    // the 16 floats, keeping this matrix's own RwMatrix pointer and owner flag
    memcpy(this, &m, sizeof(rw::Matrix));
    UpdateRW();
    return *this;
}

void CMatrix::SetRotate(const CQuaternion& q)
{
    float x = q.x;
    float y = q.y;
    float z = q.z;
    float w = q.w;

    float x2 = x + x;
    float y2 = y + y;
    float z2 = z + z;

    float fXX = x * x2;
    float fXY = x * y2;
    float fXZ = x * z2;

    float fYY = y * y2;
    float fYZ = y * z2;
    float fZZ = z * z2;

    float fWX = w * x2;
    float fWY = w * y2;
    float fWZ = w * z2;

    GetRight().x = 1.0f - (fYY + fZZ);
    GetRight().y = fXY + fWZ;
    GetRight().z = fXZ - fWY;

    GetForward().x = fXY - fWZ;
    GetForward().y = 1.0f - (fXX + fZZ);
    GetForward().z = fYZ + fWX;

    GetUp().x = fXZ + fWY;
    GetUp().y = fYZ - fWX;
    GetUp().z = 1.0f - (fXX + fYY);
}
