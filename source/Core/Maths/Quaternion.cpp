#include "Quaternion.h"

void CQuaternion::Get(rw::Matrix* pmat) const
{
    float x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, xy = x * y2, xz = x * z2;
    float yy = y * y2, yz = y * z2, zz = z * z2;
    float wx = w * x2, wy = w * y2, wz = w * z2;
    pmat->right.x = 1.0f - (yy + zz);
    pmat->up.x = xy - wz;
    pmat->at.x = xz + wy;
    pmat->right.y = xy + wz;
    pmat->up.y = 1.0f - (xx + zz);
    pmat->at.y = yz - wx;
    pmat->right.z = xz - wy;
    pmat->up.z = yz + wx;
    pmat->at.z = 1.0f - (xx + yy);
}

void CQuaternion::Get(float* pax, float* pay, float* paz) const
{
    rw::Matrix mat;
    Get(&mat);

    *paz = CMaths::ATan2(mat.right.y, mat.up.y);
    if (*paz < 0.0f)
        *paz += TWOPI;
    float saz = CMaths::Sin(*paz);
    float caz = CMaths::Cos(*paz);

    *pax = CMaths::ATan2(-mat.at.y, mat.up.y * caz + mat.right.y * saz);
    if (*pax < 0.0f)
        *pax += TWOPI;

    *pay = CMaths::ATan2(-(mat.right.z * caz - mat.up.z * saz), mat.right.x * caz - mat.up.x * saz);
    if (*pay < 0.0f)
        *pay += TWOPI;
}

void CQuaternion::Get(rw::V3d* pVec, float* fRotation) const
{
    *fRotation = CMaths::ACos(2.0f * w);
    float fOOSinRotation = 1.0f / CMaths::Sin(*fRotation);
    pVec->x = x * fOOSinRotation;
    pVec->y = y * fOOSinRotation;
    pVec->z = z * fOOSinRotation;
}

void CQuaternion::Slerp(const CQuaternion& quatStart, const CQuaternion& quatEnd, float fTheta, float fOOSinTheta, float fInterpValue)
{
    // fBeta weighs quatStart and fAlpha quatEnd
    float fAlpha, fBeta;

    if (fTheta == 0.0f)
        Copy(quatEnd);
    else
    {
        if (fTheta > PI / 2.0f)
        {
            fTheta = PI - fTheta;
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = -CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
        else
        {
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
        x = fBeta * quatStart.x + fAlpha * quatEnd.x;
        y = fBeta * quatStart.y + fAlpha * quatEnd.y;
        z = fBeta * quatStart.z + fAlpha * quatEnd.z;
        w = fBeta * quatStart.w + fAlpha * quatEnd.w;
    }
}

void CQuaternion::Set(const rw::Matrix& mat)
{
    float t;
    float rs;

    if ((t = mat.right.x + mat.up.y + mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        w = rs * 0.5f;
        rs = 0.5f / rs;
        x = (mat.up.z - mat.at.y) * rs;
        y = (mat.at.x - mat.right.z) * rs;
        z = rs * (mat.right.y - mat.up.x);
    }
    else if ((t = mat.right.x - mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        x = rs * 0.5f;
        rs = 0.5f / rs;
        y = (mat.up.x + mat.right.y) * rs;
        z = (mat.at.x + mat.right.z) * rs;
        w = (mat.up.z - mat.at.y) * rs;
    }
    else if ((t = -mat.right.x + mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        y = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.at.x - mat.right.z) * rs;
        x = (mat.up.x - mat.right.y) * rs;
        z = rs * (mat.at.y + mat.up.z);
    }
    else
    {
        rs = CMaths::Sqrt(-mat.right.x - mat.up.y + mat.at.z + 1.0f);
        z = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.right.y - mat.up.x) * rs;
        x = (mat.at.x + mat.right.z) * rs;
        y = (mat.at.y + mat.up.z) * rs;
    }
}

void CQuaternion::Set(float ax, float ay, float az)
{
    float cx = CMaths::Cos(ax * 0.5f);
    float cy = CMaths::Cos(ay * 0.5f);
    float cz = CMaths::Cos(az * 0.5f);

    float sx = CMaths::Sin(ax * 0.5f);
    float sy = CMaths::Sin(ay * 0.5f);
    float sz = CMaths::Sin(az * 0.5f);

    float cxcy = cx * cy;
    float sxsy = sx * sy;
    float sxcy = sx * cy;
    float cxsy = cx * sy;

    w = cz * cxcy + sz * sxsy;
    x = sz * cxcy - cz * sxsy;
    y = cz * sxcy + sz * cxsy;
    z = cz * cxsy - sz * sxcy;
}

void CQuaternion::Set(rw::V3d* pVec, float fRotation)
{
    float fCosRotation = CMaths::Cos(fRotation * 0.5f);
    float fSinRotation = CMaths::Sin(fRotation * 0.5f);

    x = pVec->x * fSinRotation;
    y = pVec->y * fSinRotation;
    z = pVec->z * fSinRotation;
    w = fCosRotation;
}

void CQuaternion::Slerp(const CQuaternion& quatStart, const CQuaternion& quatEnd, float fInterpValue)
{
    float fTheta, fOOSinTheta;
    InitSlerp(quatStart, quatEnd, &fTheta, &fOOSinTheta);
    Slerp(quatStart, quatEnd, fTheta, fOOSinTheta, fInterpValue);
}
