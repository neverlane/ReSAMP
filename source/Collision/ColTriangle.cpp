#include "ColTriangle.h"

#include "../Core/Maths/Maths.h"

void CColTrianglePlane::Set(const CollisionVector* aVectors, CColTriangle& tri)
{
    CVector normal;
    float normalOffset;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[tri.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[tri.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[tri.m_nIndex3]);

    normal = CrossProduct(vec3 - vec1, vec2 - vec1);
    normal.Normalise();

    // compressed, and the plane's offset worked out from the compressed normal, not from normal itself
    m_compressedNormal.x = CompressNormalFloat(normal.x);
    m_compressedNormal.y = CompressNormalFloat(normal.y);
    m_compressedNormal.z = CompressNormalFloat(normal.z);
    GetNormal(normal);
    normalOffset = DotProduct(vec1, normal);
    m_compressedNormalOffset = CompressTranslationFloat(normalOffset);

    if (ABS(normal.x) > ABS(normal.y) && ABS(normal.x) > ABS(normal.z))
    {
        if (normal.x > 0.0f)
            m_nPrincipalAxis = COLTRIANGLE_AXIS_POSX;
        else
            m_nPrincipalAxis = COLTRIANGLE_AXIS_NEGX;
    }
    else if (ABS(normal.y) > ABS(normal.z))
    {
        if (normal.y > 0.0f)
            m_nPrincipalAxis = COLTRIANGLE_AXIS_POSY;
        else
            m_nPrincipalAxis = COLTRIANGLE_AXIS_NEGY;
    }
    else
    {
        if (normal.z > 0.0f)
            m_nPrincipalAxis = COLTRIANGLE_AXIS_POSZ;
        else
            m_nPrincipalAxis = COLTRIANGLE_AXIS_NEGZ;
    }
}
