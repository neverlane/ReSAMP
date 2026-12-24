#include "GameQuaternion.h"

#include "Matrix.h"

#include <math.h>

static float QuatTerm(float fTerm, float fSign)
{
    float f = sqrtf(fTerm < 0.0f ? 0.0f : fTerm) * 0.5f;
    return fSign < 0.0f ? -f : f;
}

// sa-mp's GameMatrixComponentsToQuaternion: the wire quaternion is the conjugate of the standard one (w >= 0),
// normalised as sa-mp does after every conversion
void CGameQuaternion::Set(const CMatrix& mat)
{
    const CVector& r = mat.GetRight();
    const CVector& u = mat.GetForward();
    const CVector& a = mat.GetUp();
    w = QuatTerm(r.x + u.y + a.z + 1.0f, 1.0f);
    x = QuatTerm(r.x + 1.0f - u.y - a.z, a.y - u.z);
    y = QuatTerm(1.0f - r.x + u.y - a.z, r.z - a.x);
    z = QuatTerm(1.0f - r.x - u.y + a.z, u.x - r.y);
    Normalise();
}

// sa-mp's GameQuaternionComponentsToMatrix
void CGameQuaternion::Get(CMatrix* mat) const
{
    float ww = w * w, xx = x * x, yy = y * y, zz = z * z;
    mat->GetRight() = CVector(xx - yy - zz + ww, 2.0f * (x * y - w * z), 2.0f * (w * y + x * z));
    mat->GetForward() = CVector(2.0f * (w * z + x * y), yy - xx - zz + ww, 2.0f * (y * z - w * x));
    mat->GetUp() = CVector(2.0f * (x * z - w * y), 2.0f * (w * x + y * z), zz - (xx + yy) + ww);
}

void CGameQuaternion::Normalise()
{
    float fLen = sqrtf(w * w + x * x + y * y + z * z);
    if (fLen < 0.000001f)
    {
        w = 1.0f;
        x = y = z = 0.0f;
        return;
    }
    w /= fLen;
    x /= fLen;
    y /= fLen;
    z /= fLen;
}

void CGameQuaternion::Slerp(const CGameQuaternion& a, const CGameQuaternion& b, float t)
{
    CGameQuaternion bb = b;
    float fCos = a.w * bb.w + a.x * bb.x + a.y * bb.y + a.z * bb.z;
    // shortest path
    if (fCos < 0.0f)
    {
        fCos = -fCos;
        bb.w = -bb.w;
        bb.x = -bb.x;
        bb.y = -bb.y;
        bb.z = -bb.z;
    }
    float fA, fB;
    if (fCos > 0.9999f)
    {
        fA = 1.0f - t;
        fB = t;
    }
    else
    {
        float fTheta = acosf(fCos);
        float fInvSin = 1.0f / sinf(fTheta);
        fA = sinf((1.0f - t) * fTheta) * fInvSin;
        fB = sinf(t * fTheta) * fInvSin;
    }
    w = a.w * fA + bb.w * fB;
    x = a.x * fA + bb.x * fB;
    y = a.y * fA + bb.y * fB;
    z = a.z * fA + bb.z * fB;
}
