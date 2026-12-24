#include "ColSphere.h"

#include "../Core/General.h"
#include "../Core/Maths/Maths.h"

void CSphere::Set(float fRadius, const CVector& vecCentre)
{
    m_fRadius = fRadius;
    m_vecCentre = vecCentre;
}

void CColSphere::Set(float fRadius, const CVector& vecCentre, uint8 nSurfaceType, uint8 nPieceType, uint8 nLighting)
{
    m_fRadius = fRadius;
    m_vecCentre = vecCentre;

    m_data.m_nSurfaceType = nSurfaceType;
    m_data.m_nPieceType = nPieceType;
    m_data.m_lighting = nLighting;
}

void CColDisk::Set(float fRadius, const CVector& vecCentre, const CVector& vecThickness, float fThickness, uint8 nSurfaceType, uint8 nPieceType, uint8 nLighting)
{
    m_fRadius = fRadius;
    m_vecCentre = vecCentre;
    m_vecThickness = vecThickness;
    m_fThickness = fThickness;

    m_data.m_nSurfaceType = nSurfaceType;
    m_data.m_nPieceType = nPieceType;
    m_data.m_lighting = nLighting;
}

bool CColSphere::IntersectRay(const CVector& v, const CVector& w, CVector& v1, CVector& v2) const
{
    const CVector& p = m_vecCentre;
    const float r = m_fRadius;

    const CVector vp = v - p;

    const float a = 1.0f;
    const float b = 2.0f * DotProduct(vp, w);
    const float c = vp.MagnitudeSqr() - r * r;

    float tMinus;
    float tPlus;

    if (!CGeneral::SolveQuadratic(a, b, c, tMinus, tPlus))
        return false;

    v1 = v + w * tMinus;
    v2 = v + w * tPlus;

    return true;
}
