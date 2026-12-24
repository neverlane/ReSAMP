#pragma once

#include "../Core/Maths/CompressedFloat.h"
#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "../Renderer/Pipes/CustomBuildingDNPipeline.h"

// the day level in the low nibble and the night level in the high one, each 0-15
#define COL_LIGHTING_DAY_MASK 0xf
#define COL_LIGHTING_NIGHT_SHIFT 4
#define COL_LIGHTING_MAX_LEVEL 15.0f
#define COL_LIGHTING_FULL 0xff
#define COL_LIGHTING_DEFAULT 0x48

class CColTriangle
{
public:
    uint16 m_nIndex1;
    uint16 m_nIndex2;
    uint16 m_nIndex3;
    uint8 m_nSurfaceType;
    uint8 m_nLighting;
    void Set(int32 index1, int32 index2, int32 index3, uint8 nSurfaceType, uint8 nLighting)
    {
        m_nIndex1 = index1;
        m_nIndex2 = index2;
        m_nIndex3 = index3;
        m_nSurfaceType = nSurfaceType;
        m_nLighting = nLighting;
    }
    static float CalculateLighting(uint8 light, float Scale);
};

// the day and night nibbles, scaled and blended by the day/night balance
inline float CColTriangle::CalculateLighting(uint8 light, float Scale)
{
    int32 day = light & COL_LIGHTING_DAY_MASK;
    int32 night = light >> COL_LIGHTING_NIGHT_SHIFT;
    float fDay = day * Scale / COL_LIGHTING_MAX_LEVEL;
    float fNight = night * Scale / COL_LIGHTING_MAX_LEVEL;
    float dnBalance = CCustomBuildingDNPipeline::GetDNBalanceParam();
    return fDay * (1.0f - dnBalance) + fNight * dnBalance;
}

enum ePrincipalAxis
{
    COLTRIANGLE_AXIS_POSX,
    COLTRIANGLE_AXIS_NEGX,
    COLTRIANGLE_AXIS_POSY,
    COLTRIANGLE_AXIS_NEGY,
    COLTRIANGLE_AXIS_POSZ,
    COLTRIANGLE_AXIS_NEGZ,
};

class CColTrianglePlane
{
public:
    CollisionVector m_compressedNormal;
    CompressedFloat m_compressedNormalOffset;
    uint8 m_nPrincipalAxis; // ePrincipalAxis
    void Set(const CollisionVector* aVectors, CColTriangle& tri);
    void GetNormal(CVector& normal) const
    {
        normal.x = DecompressNormalFloat(m_compressedNormal.x);
        normal.y = DecompressNormalFloat(m_compressedNormal.y);
        normal.z = DecompressNormalFloat(m_compressedNormal.z);
    }
    float GetNormalX() const
    {
        return DecompressNormalFloat(m_compressedNormal.x);
    }
    float GetNormalY() const
    {
        return DecompressNormalFloat(m_compressedNormal.y);
    }
    float GetNormalZ() const
    {
        return DecompressNormalFloat(m_compressedNormal.z);
    }
    float GetNormalOffset() const
    {
        return (m_compressedNormalOffset / COMPRESSED_TRANSLATION_SCALE);
    }
};
