#pragma once

#include "../../Collision/ColPoint.h"
#include "../../Core/_types.h"

class CVector;
class CVector2D;
class CObject;
struct CWaterQuad;
struct CWaterTriangle;
struct CWaterVertex;

enum eBeachToy
{
    BEACHTOY_BEACHBALL = 1,
    BEACHTOY_LOUNGE_WOOD_UP,
    BEACHTOY_LOUNGE_TOWEL_UP,
    BEACHTOY_LOUNGE_WOOD_DN,
    BEACHTOY_LOUNGE_ANY,
    BEACHTOY_LOTION,
    BEACHTOY_BEACHTOWEL01,
    BEACHTOY_BEACHTOWEL02,
    BEACHTOY_BEACHTOWEL03,
    BEACHTOY_BEACHTOWEL04,
    BEACHTOY_BEACHTOWEL_ANY,
};

// the water's texture layers (the _OneLayer renderers' WaterLayer)
enum
{
    WATERLAYER_MAIN,
    WATERLAYER_SECOND,
    WATERLAYER_HIGHLIGHT,
};

struct CWaterTriangle
{
    int16 Index1;
    int16 Index2;
    int16 Index3;
    int16 bToBeRendered : 1;
    int16 bInvisible : 1;
    int16 bLimitedDepth : 1;
};

struct CWaterQuad
{
    int16 Index1;
    int16 Index2;
    int16 Index3;
    int16 Index4;
    int16 bToBeRendered : 1;
    int16 bInvisible : 1;
    int16 bLimitedDepth : 1;
};

class CRenPar
{
public:
    CRenPar() {}
    CRenPar(float Z, float Big, float Small, float FlowX, float FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        m_FlowX = FlowX * 64.0f;
        m_FlowY = FlowY * 64.0f;
    }
    CRenPar(float Z, float Big, float Small, int8 FlowX, int8 FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        m_FlowX = FlowX;
        m_FlowY = FlowY;
    }

    static CRenPar Interpolate(CRenPar Par1, CRenPar Par2, float I)
    {
        return CRenPar(Par1.m_Z * (1.0f - I) + Par2.m_Z * I, Par1.m_BigWaves * (1.0f - I) + Par2.m_BigWaves * I, Par1.m_SmallWaves * (1.0f - I) + Par2.m_SmallWaves * I, (int8)0,
                       (int8)0);
    }

    static CRenPar InterpolateAll(CRenPar Par1, CRenPar Par2, float I)
    {
        return CRenPar((Par1.m_Z * (1.0f - I) + Par2.m_Z * I), (Par1.m_BigWaves * (1.0f - I) + Par2.m_BigWaves * I), (Par1.m_SmallWaves * (1.0f - I) + Par2.m_SmallWaves * I),
                       (int8)(Par1.m_FlowX * (1.0f - I) + Par2.m_FlowX * I), (int8)(Par1.m_FlowY * (1.0f - I) + Par2.m_FlowY * I));
    }

    void SetOutSideWorldValues()
    {
        m_Z = 0.0f;
        m_BigWaves = 1.0f;
        m_SmallWaves = 0.0f;
        m_FlowX = m_FlowY = 0;
    }

    float GetBigWaves()
    {
        return m_BigWaves;
    }
    float GetSmallWaves()
    {
        return m_SmallWaves;
    }
    float GetFlowX()
    {
        return m_FlowX * (1.0f / 64.0f);
    }
    float GetFlowY()
    {
        return m_FlowY * (1.0f / 64.0f);
    }

    float m_Z;
    float m_BigWaves, m_SmallWaves;
    int8 m_FlowX, m_FlowY;
};

struct CWaterVertex
{
    int16 m_X;
    int16 m_Y;
    CRenPar m_P;
};

// What an entry of m_QuadsAndTrianglesInEachBlock or m_QuadsAndTrianglesList holds (its top two bits; the other 14
// are the index): nothing, a quad, a triangle, or (only in m_QuadsAndTrianglesInEachBlock) the index of the block's
// zero-terminated run in m_QuadsAndTrianglesList
enum
{
    QUADSTRIS_EMPTY,
    QUADSTRIS_QUAD,
    QUADSTRIS_TRI,
    QUADSTRIS_INDEX,
};
// an entry's type above this bit, and its index below it
#define QUADSTRIS_TYPE_SHIFT 14
#define QUADSTRIS_INDEX_MASK 0x3fff

// the water's grid: NUM_WATER_BLOCKS_X x NUM_WATER_BLOCKS_Y blocks of WATER_BLOCK_SIZE units each way, from
// -WATER_WORLD_EDGE to WATER_WORLD_EDGE (the vertices are clamped to it; the float form the code writes is World.h's
// WORLD_HALF_SIZE)
#define NUM_WATER_BLOCKS_X 12
#define NUM_WATER_BLOCKS_Y 12
#define WATER_BLOCK_SIZE 500
#define WATER_BLOCK_SIZE_F 500.0f
#define WATER_WORLD_EDGE 3000 // WORLD_HALF_SIZE (World.h) as an integer
// CWaterLevel's arrays: the water.dat triangles, quads and their vertices, the blocks' shared list of quads and
// triangles, the blocks outside the world drawn this frame, and the water fog's patches
#define NUM_WATER_TRIANGLES 6
#define NUM_WATER_QUADS 301
#define NUM_WATER_VERTICES 1021
#define WATER_QUADSTRIS_LIST_SIZE 700
#define MAX_WATER_BLOCKS_OUTSIDE_WORLD 70
#define MAX_WATER_FOG 70
// the sea bed is drawn this far below 0 (water above World.h's WORLD_INTERIOR_MIN_Z is an interior's)
#define WATER_SEABED_DEPTH 70.0f

class CWaterLevel
{
public:
    static int32 m_nNumOfWaterTriangles;
    static int32 m_nNumOfWaterQuads;
    static int32 m_nNumOfWaterVertices;
    static CWaterTriangle m_aTriangles[NUM_WATER_TRIANGLES];
    static CWaterQuad m_aQuads[NUM_WATER_QUADS];
    static CWaterVertex m_aVertices[NUM_WATER_VERTICES];
    static uint16 m_QuadsAndTrianglesInEachBlock[NUM_WATER_BLOCKS_X][NUM_WATER_BLOCKS_Y];
    static uint16 m_QuadsAndTrianglesList[WATER_QUADSTRIS_LIST_SIZE];
    static int32 m_ElementsOnQuadsAndTrianglesList;
    static int32 m_NumBlocksOutsideWorldToBeRendered;
    static int16 m_BlocksToBeRenderedOutsideWorldX[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
    static int16 m_BlocksToBeRenderedOutsideWorldY[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
    static float m_CurrentFlowX;
    static float m_CurrentFlowY;
    static float m_CurrentDesiredFlowX;
    static float m_CurrentDesiredFlowY;
    static int32 m_nWaterConfiguration;
    static uint32 m_nWaterTimeOffset;
    static bool m_bWaterFog;
    static bool m_bWaterFogScript;
    static int32 m_WaterFogDensity;
    static float m_fWaterFogHeight;
    // rw::RGBA rather than CRGBA, so the colours are static data with no constructor call
    static rw::RGBA m_WaterFogCol;
    static rw::RGBA m_WaterFogInsideCol;
    static float m_fWaterFogInsideFadeSpeed;
    struct waterFog
    {
        int16 minX[MAX_WATER_FOG];
        int16 minY[MAX_WATER_FOG];
        int16 maxX[MAX_WATER_FOG];
        int16 maxY[MAX_WATER_FOG];
        float z[MAX_WATER_FOG];
    };
    static CWaterLevel::waterFog ms_WaterFog;
    static void WaterLevelInitialise();
    static void FillQuadsAndTrianglesList();
    static void AddToQuadsAndTrianglesList(int32 BlockX, int32 BlockY, int32 Element, uint32 Type);
    static void MarkQuadsAndPolysToBeRendered(int32 BlockX, int32 BlockY, bool bInInterior);
    static void Shutdown();
    static void AddWaterLevelTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, uint32 Flags);
    static void AddWaterLevelQuad(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 X4, int32 Y4, CRenPar P4, uint32 Flags);
    static int32 AddWaterLevelVertex(int32 X, int32 Y, CRenPar P);
    static void AddWaveToResult(float x, float y, float* pWaterZ, float BigWavesAmpl, float SmallWavesAmpl, CVector* pNormal);
    static void AddWaveToResult(int32 x, int32 y, float* pWaterZ, float BigWavesAmpl, float SmallWavesAmpl);
    static bool GetWaterLevel(float x, float y, float z, float* pWaterZ, bool bForceResult, CVector* pNormal);
    static bool GetWaterLevelNoWaves(float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves);
    static bool TestQuadToGetWaterLevel(CWaterQuad* pQuad, float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves);
    static bool TestTriangleToGetWaterLevel(CWaterTriangle* pTriangle, float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves);
    static bool TestLineAgainstWater(CVector StartCoors, CVector EndCoors, CVector* pPenetrationPoint);
    static void PreRenderWater();
    static void RenderSeaBedSegment(int32 BlockX, int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderDetailedSeaBedSegment(int32 BlockX, int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderWater();
    static void BlockHit(int32 BlockX, int32 BlockY);
    static void ScanThroughBlocks();
    static void CalculateWavesForCoordinate(int32 X, int32 Y, float BigWavesAmpl, float SmallWavesAmpl, float* pResultHeight, float* pResultShading, float* pResultHighLight,
                                            CVector* pNormal);
    static void CalculateWavesOnlyForCoordinate(int32 X, int32 Y, float BigWavesAmpl, float SmallWavesAmpl, float* pResultHeight);
    static void RenderHighDetailWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3);
    static void RenderHighDetailWaterTriangle_OneLayer(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 WaterLayer,
                                                       int32 PolysNeeded, int32 VerticesNeeded, int32 SizeInPolys);
    static void RenderFlatWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3);
    static void RenderFlatWaterTriangle_OneLayer(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 WaterLayer);
    static void RenderHighDetailWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4);
    static void RenderHighDetailWaterRectangle_OneLayer(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4, int32 WaterLayer,
                                                        int32 PolysNeeded, int32 VerticesNeeded, int32 XSizeInPolys, int32 YSizeInPolys);
    static void RenderFlatWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4);
    static void RenderFlatWaterRectangle_OneLayer(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4, int32 WaterLayer);
    static void SetCameraRange();
    static void RenderWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3);
    static void RenderWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4);
    static void SplitWaterTriangleAlongXLine(int32 SplitX, int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3);
    static void SplitWaterTriangleAlongYLine(int32 SplitY, int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3);
    static void SplitWaterRectangleAlongXLine(int32 SplitX, int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4);
    static void SplitWaterRectangleAlongYLine(int32 SplitY, int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4);
    static void FindNearestWaterAndItsFlow();
    static void RenderBoatWakes();
    static void RenderWakeSegment(CVector2D& vecA, CVector2D& vecB, CVector2D& vecC, CVector2D& vecD, float& fWidthA, float& fWidthB, float& fAlphaA, float& fAlphaB,
                                  float& fWakeZ);
    static void RenderAndEmptyRenderBuffer();
    static void HandleBeachToysStuff();
    static bool GetGroundLevel(const CVector& pos, float* groundZ, ColData* pColData, float H);
    static bool GetWaterDepth(const CVector& pos, float* pWaterDepth, float* pWaterZ, float* pGroundZ);
    static void SetUpWaterFog(int32 minX, int32 minY, int32 maxX, int32 maxY);
    static void RenderWaterFog();
    static void ScriptWaterFogToggle(bool n)
    {
        m_bWaterFogScript = n;
    }
};

// defined in WaterLevel.cpp (C linkage): gpWaterTex's raster, which the boats draw with
extern "C" rw::Raster* gpWaterRaster;
