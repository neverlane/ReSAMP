#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

// the size of the CColPoint arrays that CCollision::ProcessColModels fills: it adds a point only while it has fewer
// than MAX_COLLISION_POINTS - 1
#define MAX_COLLISION_POINTS 32

// up to the last one used
enum
{
    COLPOINT_PIECETYPE_DEFAULT,
    COLPOINT_PIECETYPE_BONNET,
    COLPOINT_PIECETYPE_TRUNK,
    COLPOINT_PIECETYPE_FRONTBUMPER,
    COLPOINT_PIECETYPE_REARBUMPER,
    COLPOINT_PIECETYPE_FRONTLEFTDOOR,
    COLPOINT_PIECETYPE_FRONTRIGHTDOOR,
    COLPOINT_PIECETYPE_REARLEFTDOOR,
    COLPOINT_PIECETYPE_REARRIGHTDOOR,
    COLPOINT_PIECETYPE_FRONTLEFTWING,
    COLPOINT_PIECETYPE_FRONTRIGHTWING,
    COLPOINT_PIECETYPE_REARLEFTWING,
    COLPOINT_PIECETYPE_REARRIGHTWING,
    COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
    COLPOINT_PIECETYPE_FRONTRIGHTWHEEL,
    COLPOINT_PIECETYPE_REARLEFTWHEEL,
    COLPOINT_PIECETYPE_REARRIGHTWHEEL,
    COLPOINT_PIECETYPE_FRONTBIKEWHEEL,
    COLPOINT_PIECETYPE_REARBIKEWHEEL,
    COLPOINT_PIECETYPE_WINDSCREEN,
};

typedef struct
{
    uint8 m_nSurfaceType;
    uint8 m_nPieceType;
    uint8 m_lighting;
} ColData;

class CStoredCollPoly
{
public:
    CVector V1;
    CVector V2;
    CVector V3;
    bool bValidPolyStored;
    uint32 lighting;
};

class CColPoint
{
public:
    // public: CPed::ProcessEntityCollision reads it directly
    CVector m_vecPosition;

private:
    float pad;
    CVector m_vecNormal;
    float pad2;
    ColData m_dataA;
    ColData m_dataB;
    float m_fDepth;

public:
    void SetPosition(float x, float y, float z)
    {
        m_vecPosition = CVector(x, y, z);
    }
    void SetPosition(const CVector& vec)
    {
        m_vecPosition = vec;
    }
    CVector& GetPosition()
    {
        return m_vecPosition;
    }
    void SetNormal(float x, float y, float z)
    {
        m_vecNormal = CVector(x, y, z);
    }
    void SetNormal(const CVector& vec)
    {
        m_vecNormal = vec;
    }
    CVector& GetNormal()
    {
        return m_vecNormal;
    }
    void SetDataA(const ColData& data)
    {
        m_dataA = data;
    }
    ColData GetDataA()
    {
        return m_dataA;
    }
    void SetSurfaceTypeA(uint8 nSurfaceType)
    {
        m_dataA.m_nSurfaceType = nSurfaceType;
    }
    uint8 GetSurfaceTypeA()
    {
        return m_dataA.m_nSurfaceType;
    }
    void SetPieceTypeA(uint8 nPieceType)
    {
        m_dataA.m_nPieceType = nPieceType;
    }
    uint8 GetPieceTypeA()
    {
        return m_dataA.m_nPieceType;
    }
    void SetLightingA(uint8 light)
    {
        m_dataA.m_lighting = light;
    }
    void SetDataB(const ColData& data)
    {
        m_dataB = data;
    }
    ColData GetDataB()
    {
        return m_dataB;
    }
    void SetSurfaceTypeB(uint8 nSurfaceType)
    {
        m_dataB.m_nSurfaceType = nSurfaceType;
    }
    uint8 GetSurfaceTypeB()
    {
        return m_dataB.m_nSurfaceType;
    }
    void SetPieceTypeB(uint8 nPieceType)
    {
        m_dataB.m_nPieceType = nPieceType;
    }
    uint8 GetPieceTypeB()
    {
        return m_dataB.m_nPieceType;
    }
    void SetLightingB(uint8 light)
    {
        m_dataB.m_lighting = light;
    }
    uint8 GetLightingB()
    {
        return m_dataB.m_lighting;
    }
    void SetDepth(float fDepth)
    {
        m_fDepth = fDepth;
    }
    float GetDepth()
    {
        return m_fDepth;
    }
    CColPoint& operator=(const CColPoint& p);
};
