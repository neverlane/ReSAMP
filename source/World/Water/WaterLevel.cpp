#include "WaterLevel.h"

#include "../../App/Skeleton.h"
#include "../../Collision/ColPoint.h"
#include "../../Core/FileMgr.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/Sprite.h"
#include "../../Renderer/World/Effects/SpecialFX.h"
#include "../../Renderer/World/PostEffects.h"
#include "../../Renderer/World/RtShadows.h"
#include "../../Renderer/World/WorldScan.h"
#include "../../Vehicles/Boat.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../Camera/Camera.h"
#include "../Game.h"
#include "../Objects/Object.h"
#include "../Weather/TimeCycle.h"
#include "../Weather/Weather.h"
#include "../World.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

// the water block a world coordinate is in, from -3000 in blocks of 500
#define WATER_BLOCK_COORD(a) (((a) / WATER_BLOCK_SIZE_F) + 6.0f)

extern "C"
{
    int32 DETAILEDWATERDIST = 48;
}

CWaterVertex CWaterLevel::m_aVertices[NUM_WATER_VERTICES];
bool CWaterLevel::m_bWaterFog = true;
bool CWaterLevel::m_bWaterFogScript = true;
int32 CWaterLevel::m_WaterFogDensity = 26;
float CWaterLevel::m_fWaterFogHeight = 12.0f;
rw::RGBA CWaterLevel::m_WaterFogCol = {255, 255, 255, 5};
rw::RGBA CWaterLevel::m_WaterFogInsideCol = {255, 255, 255, 40};
float CWaterLevel::m_fWaterFogInsideFadeSpeed = 0.04f;

extern "C"
{
    bool bSplitBigPolys = true;
}

static int32 AlphaMain = 160;

// second and third layers' alphas (90 and 255)
extern "C"
{
    int32 AlphaSecond = 90;
    int32 HighLightAlpha = 255;
    float CurrentTextureShiftU = 0.5f;
    float CurrentTextureShiftV = 0.5f;
    float CurrentTextureShiftSecondU = 0.5f;
    float CurrentTextureShiftSecondV = 0.5f;
    // the highlight layer's texture scale
    float TEXTURE_SCALE_HIGHLIGHT = 0.1f;
    float aUnusedWaterValues[32] = {0.3f,  0.12f, 0.87f, 0.39f, 0.84f, 0.23f, 0.03f, 0.94f, 0.34f, 0.76f, 0.55f, 0.92f, 0.27f, 0.45f, 0.92f, 0.5f,
                                    0.76f, 0.49f, 0.12f, 0.65f, 0.44f, 0.87f, 0.77f, 0.43f, 0.12f, 0.06f, 0.87f, 0.43f, 0.55f, 0.66f, 0.34f, 0.0f};
}

static float MultX[8] = {1.0f, 0.85f, 0.73f, 0.77f, 0.75f, 0.8f, 0.73f, 0.8f};
static float MultY[8] = {0.75f, 0.9f, 0.95f, 0.82f, 0.7f, 0.75f, 0.9f, 1.0f};

extern "C"
{
    float aAlphaFade[5] = {0.4f, 1.0f, 0.2f, 1.0f, 0.4f};
}

// the highlight's random range, the water's scroll speed, the texture address mode and the detailed sea bed's
// distance
extern "C"
{
    float fHighLightRandomRange = 0.01f;
    float fTextureScrollSpeed = 0.04f;
    int32 nWaterTextureAddress = 1;
    float fDetailedSeaBedDist = 600.0f;
}

bool IsOnScreen(const CVector& In, float Radius, bool ClipFarPlane);

#include "../../ModLoader/DataMerge.h"
#include "../../Renderer/RwStuff/Handy.h"

static float fWaterFogVolumeLeaveFadeWaitTimer;
static float fWaterFogInsideFader;
static bool gbPlayerIsInsideWaterFog;
static int32 gWaterFogIndex;
// debug flag: colours each quad by its index
static bool bViewPolys;
extern "C"
{
    // the wake texture's shifts; nothing writes them
    float TEXTURE_ADDWAKEV;
    float TEXTURE_ADDWAKEU;
}
// each texture's raster
extern "C"
{
    rw::Texture* gpWaterWakeTex;
    rw::Raster* texWaterwakeRaster;
    rw::Texture* gpSeaBedTex;
    rw::Raster* gpSeaBedRaster;
    rw::Texture* gpWaterTex;
    rw::Raster* gpWaterRaster;
}
uint32 CWaterLevel::m_nWaterTimeOffset;
int32 CWaterLevel::m_nWaterConfiguration;
float CWaterLevel::m_CurrentDesiredFlowY;
float CWaterLevel::m_CurrentDesiredFlowX;
float CWaterLevel::m_CurrentFlowY;
float CWaterLevel::m_CurrentFlowX;
int32 CWaterLevel::m_nNumOfWaterVertices;
int32 CWaterLevel::m_nNumOfWaterQuads;
int32 CWaterLevel::m_nNumOfWaterTriangles;
CWaterTriangle CWaterLevel::m_aTriangles[NUM_WATER_TRIANGLES];
CWaterQuad CWaterLevel::m_aQuads[NUM_WATER_QUADS];
uint16 CWaterLevel::m_QuadsAndTrianglesInEachBlock[NUM_WATER_BLOCKS_X][NUM_WATER_BLOCKS_Y];
uint16 CWaterLevel::m_QuadsAndTrianglesList[WATER_QUADSTRIS_LIST_SIZE];
int32 CWaterLevel::m_ElementsOnQuadsAndTrianglesList;
int32 CWaterLevel::m_NumBlocksOutsideWorldToBeRendered;
int16 CWaterLevel::m_BlocksToBeRenderedOutsideWorldX[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
int16 CWaterLevel::m_BlocksToBeRenderedOutsideWorldY[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
CWaterLevel::waterFog CWaterLevel::ms_WaterFog;
extern "C"
{
    float TextureShiftU;
    float TextureShiftV;
    float TextureShiftSecondU;
    float TextureShiftSecondV;
    float TextureShiftHighLightU;
    float TextureShiftHighLightV;
    rw::RGBA WaterColor;
    rw::RGBA WaterColorDebug;
    uint8 TempColourBufferR[TEMPBUFFERVERTSIZE];
    uint8 TempColourBufferG[TEMPBUFFERVERTSIZE];
    uint8 TempColourBufferB[TEMPBUFFERVERTSIZE];
    int32 TempColourBufferIndex;
    int32 CameraRangeMinX;
    int32 CameraRangeMaxX;
    int32 CameraRangeMinY;
    int32 CameraRangeMaxY;
}

const float BigWavesMult = 2.0f;
const float SmallWavesMult1 = 1.0f;
const float SmallWavesMult2 = 0.5f;

extern "C"
{
    CVector VecForWaterNormalCalculation;
}

// keeps each texture's raster
void CWaterLevel::WaterLevelInitialise()
{
    FILE* FileID;
    CVector ScanStart;

    m_nNumOfWaterTriangles = 0;
    m_nNumOfWaterQuads = 0;
    m_nNumOfWaterVertices = 0;
    m_ElementsOnQuadsAndTrianglesList = 0;

    for (int32 C1 = 0; C1 < NUM_WATER_BLOCKS_X; C1++)
    {
        for (int32 C2 = 0; C2 < NUM_WATER_BLOCKS_Y; C2++)
        {
            m_QuadsAndTrianglesInEachBlock[C1][C2] = 0;
        }
    }

    char FileName[32];

    switch (m_nWaterConfiguration)
    {
        case 0:
            StrCopy(FileName, "DATA\\water.dat");
            break;
        case 1:
            StrCopy(FileName, "DATA\\water1.dat");
            break;
    }

    FileID = CFileMgr::OpenFile(CModData::GetPath(FileName), "rb");

    m_nNumOfWaterTriangles = 0;
    m_nNumOfWaterQuads = 0;
    m_nNumOfWaterVertices = 0;

    char* pLine;
    while ((pLine = CFileMgr::LoadLine(FileID)))
    {
        if (*pLine != ';' && *pLine != '\0' && *pLine != '*' && *pLine != 'p')
        {
            float X1, Y1, X2, Y2, X3, Y3, X4, Y4;
            float Z1, Z2, Z3, Z4, Big1, Big2, Big3, Big4, Small1, Small2, Small3, Small4;
            float flowX1, flowX2, flowX3, flowX4, flowY1, flowY2, flowY3, flowY4;
            int32 Flags = 1;

            if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d", &X1, &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2,
                       &Z2, &flowX2, &flowY2, &Big2, &Small2, &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &X4, &Y4, &Z4, &flowX4, &flowY4, &Big4, &Small4, &Flags) == 29 ||
                sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f", &X1, &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2, &Z2,
                       &flowX2, &flowY2, &Big2, &Small2, &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &X4, &Y4, &Z4, &flowX4, &flowY4, &Big4, &Small4) == 28)
            {
                CWaterLevel::AddWaterLevelQuad(X1, Y1, CRenPar(Z1, Big1, Small1, flowX1, flowY1), X2, Y2, CRenPar(Z2, Big2, Small2, flowX2, flowY2), X3, Y3,
                                               CRenPar(Z3, Big3, Small3, flowX3, flowY3), X4, Y4, CRenPar(Z4, Big4, Small4, flowX4, flowY4), Flags);
            }
            else
            {
                sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d", &X1, &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2, &Z2, &flowX2, &flowY2,
                       &Big2, &Small2, &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &Flags);

                CWaterLevel::AddWaterLevelTriangle(X1, Y1, CRenPar(Z1, Big1, Small1, flowX1, flowY1), X2, Y2, CRenPar(Z2, Big2, Small2, flowX2, flowY2), X3, Y3,
                                                   CRenPar(Z3, Big3, Small3, flowX3, flowY3), Flags);
            }
        }
    }
    CFileMgr::CloseFile(FileID);

    FillQuadsAndTrianglesList();

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    if (!gpWaterTex)
    {
        gpWaterTex = rw::Texture::read("waterclear256", NULL);
    }
    gpWaterRaster = gpWaterTex->raster;

    if (!gpSeaBedTex)
    {
        gpSeaBedTex = rw::Texture::read("seabd32", NULL);
    }
    gpSeaBedRaster = gpSeaBedTex->raster;

    if (!gpWaterWakeTex)
    {
        gpWaterWakeTex = rw::Texture::read("waterwake", NULL);
    }
    texWaterwakeRaster = gpWaterWakeTex->raster;

    CTxdStore::PopCurrentTxd();
}

void CWaterLevel::FillQuadsAndTrianglesList()
{
    float CoorsXMin, CoorsXMax, CoorsYMin, CoorsYMax;

    for (int32 BlockX = 0; BlockX < NUM_WATER_BLOCKS_X; BlockX++)
    {
        for (int32 BlockY = 0; BlockY < NUM_WATER_BLOCKS_Y; BlockY++)
        {
            CoorsXMin = BlockX * WATER_BLOCK_SIZE + -WORLD_HALF_SIZE;
            CoorsXMax = CoorsXMin + WATER_BLOCK_SIZE_F;
            CoorsYMin = BlockY * WATER_BLOCK_SIZE + -WORLD_HALF_SIZE;
            CoorsYMax = CoorsYMin + WATER_BLOCK_SIZE_F;

            for (int32 Quad = 0; Quad < m_nNumOfWaterQuads; Quad++)
            {
                if (m_aVertices[m_aQuads[Quad].Index2].m_X > CoorsXMin && m_aVertices[m_aQuads[Quad].Index1].m_X < CoorsXMax &&
                    m_aVertices[m_aQuads[Quad].Index3].m_Y > CoorsYMin && m_aVertices[m_aQuads[Quad].Index1].m_Y < CoorsYMax)
                {
                    AddToQuadsAndTrianglesList(BlockX, BlockY, Quad, QUADSTRIS_QUAD);
                }
            }

            for (int32 Tri = 0; Tri < m_nNumOfWaterTriangles; Tri++)
            {
                float MinX = m_aVertices[m_aTriangles[Tri].Index1].m_X;
                float MaxX = m_aVertices[m_aTriangles[Tri].Index2].m_X;
                float MinY = m_aVertices[m_aTriangles[Tri].Index1].m_Y < m_aVertices[m_aTriangles[Tri].Index3].m_Y ? m_aVertices[m_aTriangles[Tri].Index1].m_Y
                                                                                                                   : m_aVertices[m_aTriangles[Tri].Index3].m_Y;
                float MaxY = m_aVertices[m_aTriangles[Tri].Index1].m_Y > m_aVertices[m_aTriangles[Tri].Index3].m_Y ? m_aVertices[m_aTriangles[Tri].Index1].m_Y
                                                                                                                   : m_aVertices[m_aTriangles[Tri].Index3].m_Y;

                if (MaxX > CoorsXMin && MinX < CoorsXMax && MaxY > CoorsYMin && MinY < CoorsYMax)
                {
                    AddToQuadsAndTrianglesList(BlockX, BlockY, Tri, QUADSTRIS_TRI);
                }
            }
        }
    }
}

void CWaterLevel::AddToQuadsAndTrianglesList(int32 BlockX, int32 BlockY, int32 Element, uint32 Type)
{
    if ((m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_EMPTY)
    {
        m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
    }
    else if ((m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_TRI ||
             (m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_QUAD)
    {
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList] = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList + 1] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList + 2] = 0;
        m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] = m_ElementsOnQuadsAndTrianglesList | (QUADSTRIS_INDEX << QUADSTRIS_TYPE_SHIFT);
        m_ElementsOnQuadsAndTrianglesList += 3;
    }
    else
    {
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList - 1] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList] = 0;
        m_ElementsOnQuadsAndTrianglesList++;
    }
}

void CWaterLevel::MarkQuadsAndPolysToBeRendered(int32 BlockX, int32 BlockY, bool bInInterior)
{
    uint16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
    int32 Index;
    bool bWaterInInterior;

    // anything else than the four kinds walks the list from wherever Index is, as in the original
    switch (Value >> QUADSTRIS_TYPE_SHIFT)
    {
        case QUADSTRIS_EMPTY:
            return;
        case QUADSTRIS_QUAD:
            if (!m_aQuads[Value & QUADSTRIS_INDEX_MASK].bInvisible)
            {
                bWaterInInterior = m_aVertices[m_aQuads[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                if (bInInterior == bWaterInInterior)
                {
                    m_aQuads[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                }
            }
            return;
        case QUADSTRIS_TRI:
            if (!m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bInvisible)
            {
                bWaterInInterior = m_aVertices[m_aTriangles[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                if (bInInterior == bWaterInInterior)
                {
                    m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                }
            }
            return;
        case QUADSTRIS_INDEX:
            Index = Value & QUADSTRIS_INDEX_MASK;
            break;
    }

    while (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
    {
        Value = m_QuadsAndTrianglesList[Index];
        switch (Value >> QUADSTRIS_TYPE_SHIFT)
        {
            case QUADSTRIS_QUAD:
                if (!m_aQuads[Value & QUADSTRIS_INDEX_MASK].bInvisible)
                {
                    bWaterInInterior = m_aVertices[m_aQuads[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                    if (bInInterior == bWaterInInterior)
                    {
                        m_aQuads[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                    }
                }
                break;
            case QUADSTRIS_TRI:
                if (!m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bInvisible)
                {
                    bWaterInInterior = m_aVertices[m_aTriangles[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                    if (bInInterior == bWaterInInterior)
                    {
                        m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                    }
                }
                break;
        }
        Index++;
    }
}

void CWaterLevel::Shutdown()
{
    if (gpWaterTex)
    {
        gpWaterTex->destroy();
        gpWaterTex = NULL;
    }

    if (gpSeaBedTex)
    {
        gpSeaBedTex->destroy();
        gpSeaBedTex = NULL;
    }

    if (gpWaterWakeTex)
    {
        gpWaterWakeTex->destroy();
        gpWaterWakeTex = NULL;
    }
}

void CWaterLevel::AddWaterLevelTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, uint32 Flags)
{
    if (X1 == X2 && X1 == X3)
        return;
    if (Y1 == Y2 && Y1 == Y3)
        return;

    int32 Vtx1 = AddWaterLevelVertex(X1, Y1, P1);
    int32 Vtx2 = AddWaterLevelVertex(X2, Y2, P2);
    int32 Vtx3 = AddWaterLevelVertex(X3, Y3, P3);

    int32 FirstIndex, SecondIndex, ThirdIndex;

    if (m_aVertices[Vtx1].m_Y == m_aVertices[Vtx2].m_Y)
    {
        if (m_aVertices[Vtx1].m_X < m_aVertices[Vtx2].m_X)
        {
            FirstIndex = Vtx1;
            SecondIndex = Vtx2;
            ThirdIndex = Vtx3;
        }
        else
        {
            FirstIndex = Vtx2;
            SecondIndex = Vtx1;
            ThirdIndex = Vtx3;
        }
    }
    else if (m_aVertices[Vtx1].m_Y == m_aVertices[Vtx3].m_Y)
    {
        if (m_aVertices[Vtx1].m_X < m_aVertices[Vtx3].m_X)
        {
            FirstIndex = Vtx1;
            SecondIndex = Vtx3;
            ThirdIndex = Vtx2;
        }
        else
        {
            FirstIndex = Vtx3;
            SecondIndex = Vtx1;
            ThirdIndex = Vtx2;
        }
    }
    else
    {
        if (m_aVertices[Vtx2].m_X < m_aVertices[Vtx3].m_X)
        {
            FirstIndex = Vtx2;
            SecondIndex = Vtx3;
            ThirdIndex = Vtx1;
        }
        else
        {
            FirstIndex = Vtx3;
            SecondIndex = Vtx2;
            ThirdIndex = Vtx1;
        }
    }

    m_aTriangles[m_nNumOfWaterTriangles].Index1 = FirstIndex;
    m_aTriangles[m_nNumOfWaterTriangles].Index2 = SecondIndex;
    m_aTriangles[m_nNumOfWaterTriangles].Index3 = ThirdIndex;
    m_aTriangles[m_nNumOfWaterTriangles].bToBeRendered = false;
    if (Flags & 1)
    {
        m_aTriangles[m_nNumOfWaterTriangles].bInvisible = false;
    }
    else
    {
        m_aTriangles[m_nNumOfWaterTriangles].bInvisible = true;
    }
    if (Flags & 2)
    {
        m_aTriangles[m_nNumOfWaterTriangles].bLimitedDepth = true;
    }
    else
    {
        m_aTriangles[m_nNumOfWaterTriangles].bLimitedDepth = false;
    }
    m_nNumOfWaterTriangles++;
}

void CWaterLevel::AddWaterLevelQuad(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 X4, int32 Y4, CRenPar P4, uint32 Flags)
{
    if (X1 == X2 && X1 == X3 && X1 == X4)
        return;
    if (Y1 == Y2 && Y1 == Y3 && Y1 == Y4)
        return;

    int32 Vtces[4];
    Vtces[0] = AddWaterLevelVertex(X1, Y1, P1);
    Vtces[1] = AddWaterLevelVertex(X2, Y2, P2);
    Vtces[2] = AddWaterLevelVertex(X3, Y3, P3);
    Vtces[3] = AddWaterLevelVertex(X4, Y4, P4);

    int32 Indices[4], OfMin = 0, OfMax = 0;

#define VY(n) m_aVertices[Vtces[n]].m_Y
    int16 MinY = (VY(0) < VY(1) ? VY(0) : VY(1)) < (VY(2) < VY(3) ? VY(2) : VY(3)) ? (VY(0) < VY(1) ? VY(0) : VY(1)) : (VY(2) < VY(3) ? VY(2) : VY(3));

    for (int32 C = 0; C < 4; C++)
    {
        if (m_aVertices[Vtces[C]].m_Y == MinY)
        {
            Indices[OfMin] = Vtces[C];
            OfMin++;
        }
        else
        {
            Indices[OfMax + 2] = Vtces[C];
            OfMax++;
        }
    }

    if (m_aVertices[Indices[0]].m_X > m_aVertices[Indices[1]].m_X)
    {
        int16 Temp = Indices[0];
        Indices[0] = Indices[1];
        Indices[1] = Temp;
    }
    if (m_aVertices[Indices[2]].m_X > m_aVertices[Indices[3]].m_X)
    {
        int16 Temp = Indices[2];
        Indices[2] = Indices[3];
        Indices[3] = Temp;
    }

    m_aQuads[m_nNumOfWaterQuads].Index1 = Indices[0];
    m_aQuads[m_nNumOfWaterQuads].Index2 = Indices[1];
    m_aQuads[m_nNumOfWaterQuads].Index3 = Indices[2];
    m_aQuads[m_nNumOfWaterQuads].Index4 = Indices[3];
    m_aQuads[m_nNumOfWaterQuads].bToBeRendered = false;
    if (Flags & 1)
    {
        m_aQuads[m_nNumOfWaterQuads].bInvisible = false;
    }
    else
    {
        m_aQuads[m_nNumOfWaterQuads].bInvisible = true;
    }
    if (Flags & 2)
    {
        m_aQuads[m_nNumOfWaterQuads].bLimitedDepth = true;
    }
    else
    {
        m_aQuads[m_nNumOfWaterQuads].bLimitedDepth = false;
    }
    m_nNumOfWaterQuads++;
}

int32 CWaterLevel::AddWaterLevelVertex(int32 X, int32 Y, CRenPar P)
{
    if (X <= -WORLD_HALF_SIZE)
    {
        X = -WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (X >= WORLD_HALF_SIZE)
    {
        X = WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (Y <= -WORLD_HALF_SIZE)
    {
        Y = -WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (Y >= WORLD_HALF_SIZE)
    {
        Y = WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }

    for (int32 C = 0; C < m_nNumOfWaterVertices; C++)
    {
        if (m_aVertices[C].m_X == X && m_aVertices[C].m_Y == Y && m_aVertices[C].m_P.m_Z == P.m_Z)
        {
            return C;
        }
    }

    m_aVertices[m_nNumOfWaterVertices].m_X = X;
    m_aVertices[m_nNumOfWaterVertices].m_Y = Y;
    m_aVertices[m_nNumOfWaterVertices].m_P = P;
    m_nNumOfWaterVertices++;

    return m_nNumOfWaterVertices - 1;
}

void CWaterLevel::AddWaveToResult(float x, float y, float* pWaterZ, float BigWavesAmpl, float SmallWavesAmpl, CVector* pNormal)
{
    float Val1 = 0.0f, Val2 = 0.0f, Val3 = 0.0f;

    float AlongX = x * 0.5f - CMaths::Floor(x * 0.5f);
    float AlongY = y * 0.5f - CMaths::Floor(y * 0.5f);

    int32 BaseX = CMaths::Floor(x * 0.5f) * 2.0f;
    int32 BaseY = CMaths::Floor(y * 0.5f) * 2.0f;

    if (pNormal)
    {
        if (AlongX + AlongY < 1.0f)
        {
            CalculateWavesOnlyForCoordinate(BaseX, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * AlongX + (Val3 - Val1) * AlongY;
            *pNormal = CrossProduct(CVector(2.0f, 0.0f, Val2 - Val1), CVector(0.0f, 2.0f, Val3 - Val1));
            pNormal->Normalise();
        }
        else
        {
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * (1.0f - AlongX) + (Val3 - Val1) * (1.0f - AlongY);
            *pNormal = CrossProduct(CVector(-2.0f, 0.0f, Val2 - Val1), CVector(0.0f, -2.0f, Val3 - Val1));
            pNormal->Normalise();
        }
    }
    else
    {
        if (AlongX + AlongY < 1.0f)
        {
            CalculateWavesOnlyForCoordinate(BaseX, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * AlongX + (Val3 - Val1) * AlongY;
        }
        else
        {
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * (1.0f - AlongX) + (Val3 - Val1) * (1.0f - AlongY);
        }
    }
}

void CWaterLevel::AddWaveToResult(int32 x, int32 y, float* pWaterZ, float BigWavesAmpl, float SmallWavesAmpl)
{
    CalculateWavesOnlyForCoordinate(x, y, BigWavesAmpl, SmallWavesAmpl, pWaterZ);
}

bool CWaterLevel::GetWaterLevel(float x, float y, float z, float* pWaterZ, bool bForceResult, CVector* pNormal)
{
    float BigWavesAmpl, SmallWavesAmpl;

    if (!GetWaterLevelNoWaves(x, y, z, pWaterZ, &BigWavesAmpl, &SmallWavesAmpl))
    {
        return false;
    }

    if (!bForceResult && *pWaterZ - z > 3.0f)
    {
        *pWaterZ = 0.0f;
        return false;
    }

    AddWaveToResult(x, y, pWaterZ, BigWavesAmpl, SmallWavesAmpl, pNormal);
    return true;
}

bool CWaterLevel::GetWaterLevelNoWaves(float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves)
{
    int32 BlockX = CMaths::Floor(WATER_BLOCK_COORD(x));
    int32 BlockY = CMaths::Floor(WATER_BLOCK_COORD(y));

    if (BlockX < 0 || BlockX >= NUM_WATER_BLOCKS_X || BlockY < 0 || BlockY >= NUM_WATER_BLOCKS_Y)
    {
        *pWaterZ = 0.0f;
        if (pBigWaves)
            *pBigWaves = 1.0f;
        if (pSmallWaves)
            *pSmallWaves = 0.0f;
        return true;
    }

    uint16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
    int32 Index;

    // as in MarkQuadsAndPolysToBeRendered, anything else than the four kinds would walk the list from wherever Index is
    switch (Value >> QUADSTRIS_TYPE_SHIFT)
    {
        case QUADSTRIS_EMPTY:
            return false;
        case QUADSTRIS_QUAD:
            if (TestQuadToGetWaterLevel(&m_aQuads[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                return true;
            return false;
        case QUADSTRIS_TRI:
            if (TestTriangleToGetWaterLevel(&m_aTriangles[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                return true;
            return false;
        case QUADSTRIS_INDEX:
            Index = Value & QUADSTRIS_INDEX_MASK;
            break;
    }

    while (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
    {
        Value = m_QuadsAndTrianglesList[Index];
        switch (Value >> QUADSTRIS_TYPE_SHIFT)
        {
            case QUADSTRIS_QUAD:
                if (TestQuadToGetWaterLevel(&m_aQuads[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                    return true;
                break;
            case QUADSTRIS_TRI:
                if (TestTriangleToGetWaterLevel(&m_aTriangles[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                    return true;
                break;
        }
        Index++;
    }

    return false;
}

bool CWaterLevel::TestQuadToGetWaterLevel(CWaterQuad* pQuad, float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves)
{
    if (x >= m_aVertices[pQuad->Index1].m_X && x <= m_aVertices[pQuad->Index2].m_X)
    {
        if (y >= m_aVertices[pQuad->Index1].m_Y && y <= m_aVertices[pQuad->Index3].m_Y)
        {
            float AlongX = (x - m_aVertices[pQuad->Index1].m_X) / (m_aVertices[pQuad->Index2].m_X - m_aVertices[pQuad->Index1].m_X);
            float AlongY = (y - m_aVertices[pQuad->Index1].m_Y) / (m_aVertices[pQuad->Index3].m_Y - m_aVertices[pQuad->Index1].m_Y);

            if (AlongX + AlongY <= 1.0f)
            {
                *pWaterZ = m_aVertices[pQuad->Index1].m_P.m_Z + (m_aVertices[pQuad->Index2].m_P.m_Z - m_aVertices[pQuad->Index1].m_P.m_Z) * AlongX +
                           (m_aVertices[pQuad->Index3].m_P.m_Z - m_aVertices[pQuad->Index1].m_P.m_Z) * AlongY;

                if (pBigWaves)
                {
                    *pBigWaves = m_aVertices[pQuad->Index1].m_P.GetBigWaves() +
                                 (m_aVertices[pQuad->Index2].m_P.GetBigWaves() - m_aVertices[pQuad->Index1].m_P.GetBigWaves()) * AlongX +
                                 (m_aVertices[pQuad->Index3].m_P.GetBigWaves() - m_aVertices[pQuad->Index1].m_P.GetBigWaves()) * AlongY;
                    *pSmallWaves = m_aVertices[pQuad->Index1].m_P.GetSmallWaves() +
                                   (m_aVertices[pQuad->Index2].m_P.GetSmallWaves() - m_aVertices[pQuad->Index1].m_P.GetSmallWaves()) * AlongX +
                                   (m_aVertices[pQuad->Index3].m_P.GetSmallWaves() - m_aVertices[pQuad->Index1].m_P.GetSmallWaves()) * AlongY;
                    if (*pWaterZ - 6.0f > z && pQuad->bLimitedDepth)
                        return false;
                    if (*pWaterZ + 20.0f < z)
                        return false;
                }
            }
            else
            {
                *pWaterZ = m_aVertices[pQuad->Index4].m_P.m_Z + (m_aVertices[pQuad->Index3].m_P.m_Z - m_aVertices[pQuad->Index4].m_P.m_Z) * (1.0f - AlongX) +
                           (m_aVertices[pQuad->Index2].m_P.m_Z - m_aVertices[pQuad->Index4].m_P.m_Z) * (1.0f - AlongY);

                if (pBigWaves)
                {
                    *pBigWaves = m_aVertices[pQuad->Index4].m_P.GetBigWaves() +
                                 (m_aVertices[pQuad->Index3].m_P.GetBigWaves() - m_aVertices[pQuad->Index4].m_P.GetBigWaves()) * (1.0f - AlongX) +
                                 (m_aVertices[pQuad->Index2].m_P.GetBigWaves() - m_aVertices[pQuad->Index4].m_P.GetBigWaves()) * (1.0f - AlongY);
                    *pSmallWaves = m_aVertices[pQuad->Index4].m_P.GetSmallWaves() +
                                   (m_aVertices[pQuad->Index3].m_P.GetSmallWaves() - m_aVertices[pQuad->Index4].m_P.GetSmallWaves()) * (1.0f - AlongX) +
                                   (m_aVertices[pQuad->Index2].m_P.GetSmallWaves() - m_aVertices[pQuad->Index4].m_P.GetSmallWaves()) * (1.0f - AlongY);
                    if (*pWaterZ - 6.0f > z && pQuad->bLimitedDepth)
                        return false;
                    if (*pWaterZ + 20.0f < z)
                        return false;
                }
            }
            return true;
        }
    }

    return false;
}

bool CWaterLevel::TestTriangleToGetWaterLevel(CWaterTriangle* pTriangle, float x, float y, float z, float* pWaterZ, float* pBigWaves, float* pSmallWaves)
{
    float MinY, MaxY;

    if (x >= m_aVertices[pTriangle->Index1].m_X && x <= m_aVertices[pTriangle->Index2].m_X)
    {
        if (m_aVertices[pTriangle->Index1].m_Y < m_aVertices[pTriangle->Index3].m_Y)
        {
            MinY = m_aVertices[pTriangle->Index1].m_Y;
            MaxY = m_aVertices[pTriangle->Index3].m_Y;
        }
        else
        {
            MinY = m_aVertices[pTriangle->Index3].m_Y;
            MaxY = m_aVertices[pTriangle->Index1].m_Y;
        }

        if (y >= MinY && y <= MaxY)
        {
            float AlongX = (x - m_aVertices[pTriangle->Index1].m_X) / (m_aVertices[pTriangle->Index2].m_X - m_aVertices[pTriangle->Index1].m_X);
            float AlongY = (y - m_aVertices[pTriangle->Index1].m_Y) / (m_aVertices[pTriangle->Index3].m_Y - m_aVertices[pTriangle->Index1].m_Y);

            if (m_aVertices[pTriangle->Index1].m_X == m_aVertices[pTriangle->Index3].m_X)
            {
                if (AlongX + AlongY <= 1.0f)
                {
                    *pWaterZ = m_aVertices[pTriangle->Index1].m_P.m_Z + (m_aVertices[pTriangle->Index2].m_P.m_Z - m_aVertices[pTriangle->Index1].m_P.m_Z) * AlongX +
                               (m_aVertices[pTriangle->Index3].m_P.m_Z - m_aVertices[pTriangle->Index1].m_P.m_Z) * AlongY;

                    if (pBigWaves)
                    {
                        *pBigWaves = m_aVertices[pTriangle->Index1].m_P.GetBigWaves() +
                                     (m_aVertices[pTriangle->Index2].m_P.GetBigWaves() - m_aVertices[pTriangle->Index1].m_P.GetBigWaves()) * AlongX +
                                     (m_aVertices[pTriangle->Index3].m_P.GetBigWaves() - m_aVertices[pTriangle->Index1].m_P.GetBigWaves()) * AlongY;
                        *pSmallWaves = m_aVertices[pTriangle->Index1].m_P.GetSmallWaves() +
                                       (m_aVertices[pTriangle->Index2].m_P.GetSmallWaves() - m_aVertices[pTriangle->Index1].m_P.GetSmallWaves()) * AlongX +
                                       (m_aVertices[pTriangle->Index3].m_P.GetSmallWaves() - m_aVertices[pTriangle->Index1].m_P.GetSmallWaves()) * AlongY;
                    }
                }
                else
                {
                    return false;
                }
            }
            else
            {
                if (AlongX >= AlongY)
                {
                    float OneMinusAlongX = 1.0f - AlongX;
                    *pWaterZ = m_aVertices[pTriangle->Index2].m_P.m_Z + (m_aVertices[pTriangle->Index1].m_P.m_Z - m_aVertices[pTriangle->Index2].m_P.m_Z) * OneMinusAlongX +
                               (m_aVertices[pTriangle->Index3].m_P.m_Z - m_aVertices[pTriangle->Index2].m_P.m_Z) * AlongY;

                    if (pBigWaves)
                    {
                        *pBigWaves = m_aVertices[pTriangle->Index2].m_P.GetBigWaves() +
                                     (m_aVertices[pTriangle->Index1].m_P.GetBigWaves() - m_aVertices[pTriangle->Index2].m_P.GetBigWaves()) * (1.0f - AlongX) +
                                     (m_aVertices[pTriangle->Index3].m_P.GetBigWaves() - m_aVertices[pTriangle->Index2].m_P.GetBigWaves()) * AlongY;
                        *pSmallWaves = m_aVertices[pTriangle->Index2].m_P.GetSmallWaves() +
                                       (m_aVertices[pTriangle->Index1].m_P.GetSmallWaves() - m_aVertices[pTriangle->Index2].m_P.GetSmallWaves()) * (1.0f - AlongX) +
                                       (m_aVertices[pTriangle->Index3].m_P.GetSmallWaves() - m_aVertices[pTriangle->Index2].m_P.GetSmallWaves()) * AlongY;
                    }
                }
                else
                {
                    return false;
                }
            }

            if (*pWaterZ - 6.0f > z && pTriangle->bLimitedDepth)
                return false;
            if (*pWaterZ + 20.0f < z)
                return false;
            return true;
        }
    }

    return false;
}

bool CWaterLevel::TestLineAgainstWater(CVector StartCoors, CVector EndCoors, CVector* pPenetrationPoint)
{
    CVector MinCoors(CMaths::Min(StartCoors.x, EndCoors.x), CMaths::Min(StartCoors.y, EndCoors.y), CMaths::Min(StartCoors.z, EndCoors.z));
    CVector MaxCoors(CMaths::Max(StartCoors.x, EndCoors.x), CMaths::Max(StartCoors.y, EndCoors.y), CMaths::Max(StartCoors.z, EndCoors.z));

    int32 BlockMinX = WATER_BLOCK_COORD(MinCoors.x);
    int32 BlockMinY = WATER_BLOCK_COORD(MinCoors.y);
    int32 BlockMaxX = WATER_BLOCK_COORD(MaxCoors.x);
    int32 BlockMaxY = WATER_BLOCK_COORD(MaxCoors.y);

    for (int32 BlockX = BlockMinX; BlockX <= BlockMaxX; BlockX++)
    {
        for (int32 BlockY = BlockMinY; BlockY <= BlockMaxY; BlockY++)
        {
            if (BlockX < 0 || BlockX >= NUM_WATER_BLOCKS_X || BlockY < 0 || BlockY >= NUM_WATER_BLOCKS_Y)
            {
                if (MinCoors.z < 0.0f && MaxCoors.z > 0.0f)
                {
                    *pPenetrationPoint = StartCoors + fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z) * (EndCoors - StartCoors);
                    if (BlockX == (int32)WATER_BLOCK_COORD(pPenetrationPoint->x) && BlockY == (int32)WATER_BLOCK_COORD(pPenetrationPoint->y))
                    {
                        return true;
                    }
                }
            }
            else
            {
                uint16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
                int32 Index = -1;

                switch (Value >> QUADSTRIS_TYPE_SHIFT)
                {
                    case QUADSTRIS_EMPTY:
                        break;
                    case QUADSTRIS_QUAD:
                    {
                        CWaterQuad* pQ = &m_aQuads[Value & QUADSTRIS_INDEX_MASK];
                        if (StartCoors.z * EndCoors.z < 0.0f)
                        {
                            *pPenetrationPoint = StartCoors + fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z) * (EndCoors - StartCoors);
                            if (pPenetrationPoint->x >= m_aVertices[pQ->Index1].m_X && pPenetrationPoint->x <= m_aVertices[pQ->Index2].m_X &&
                                pPenetrationPoint->y >= m_aVertices[pQ->Index1].m_Y && pPenetrationPoint->y <= m_aVertices[pQ->Index3].m_Y)
                            {
                                return true;
                            }
                        }
                        break;
                    }
                    case QUADSTRIS_INDEX:
                        Index = Value & QUADSTRIS_INDEX_MASK;
                        break;
                }

                if (Index >= 0)
                {
                    while ((m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT) != QUADSTRIS_EMPTY)
                    {
                        switch (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
                        {
                            case QUADSTRIS_QUAD:
                            {
                                CWaterQuad* pQ = &m_aQuads[m_QuadsAndTrianglesList[Index] & QUADSTRIS_INDEX_MASK];
                                if (StartCoors.z * EndCoors.z < 0.0f)
                                {
                                    *pPenetrationPoint = StartCoors + (EndCoors - StartCoors) * (fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z));
                                    if (pPenetrationPoint->x >= m_aVertices[pQ->Index1].m_X && pPenetrationPoint->x <= m_aVertices[pQ->Index2].m_X &&
                                        pPenetrationPoint->y >= m_aVertices[pQ->Index1].m_Y && pPenetrationPoint->y <= m_aVertices[pQ->Index3].m_Y)
                                    {
                                        return true;
                                    }
                                }
                                break;
                            }
                        }
                        Index++;
                    }
                }
            }
        }
    }

    return false;
}

bool IsOnScreen(const CVector& In, float Radius, bool ClipFarPlane)
{
    float nearClip = Scene.camera->nearPlane;
    float farClip = Scene.camera->farPlane;
    rw::Matrix* camMatrix = &Scene.camera->viewMatrix;

    CVector vecResult;

    vecResult = camMatrix * In;

    if (vecResult.z > nearClip - Radius && (vecResult.z < farClip || !ClipFarPlane))
        return true;

    return false;
}

void CWaterLevel::PreRenderWater()
{
    ZoneScopedN("CWaterLevel::PreRenderWater");
    if (!CGame::CanSeeWaterFromCurrArea())
        return;

    ScanThroughBlocks();

    if ((CTimer::m_FrameCounter & 31) == 29)
    {
        FindNearestWaterAndItsFlow();
    }

    float MaxChange = CTimer::GetTimeStep() * 0.001f;
    float Diff = m_CurrentDesiredFlowX - m_CurrentFlowX;
    if (ABS(Diff) < MaxChange)
    {
        m_CurrentFlowX = m_CurrentDesiredFlowX;
    }
    else if (Diff < 0.0f)
    {
        m_CurrentFlowX -= MaxChange;
    }
    else
    {
        m_CurrentFlowX += MaxChange;
    }

    Diff = m_CurrentDesiredFlowY - m_CurrentFlowY;
    if (ABS(Diff) < MaxChange)
    {
        m_CurrentFlowY = m_CurrentDesiredFlowY;
    }
    else if (Diff < 0.0f)
    {
        m_CurrentFlowY -= MaxChange;
    }
    else
    {
        m_CurrentFlowY += MaxChange;
    }

    HandleBeachToysStuff();
}

void CWaterLevel::RenderSeaBedSegment(int32 BlockX, int32 BlockY, float MinX, float MaxX, float MinY, float MaxY)
{
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(MinX * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(MinY * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX((BlockX + MinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY((BlockY + MinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(-WATER_SEABED_DEPTH);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(80, 80, 80, 255);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(MinX * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(MaxY * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX((BlockX + MinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY((BlockY + MaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(-WATER_SEABED_DEPTH);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(80, 80, 80, 255);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(MaxX * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(MinY * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX((BlockX + MaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY((BlockY + MinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(-WATER_SEABED_DEPTH);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(80, 80, 80, 255);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(MaxX * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(MaxY * 8.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX((BlockX + MaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY((BlockY + MaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(-WATER_SEABED_DEPTH);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(80, 80, 80, 255);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += 4;
    TempBufferIndicesStored += 6;
}

void CWaterLevel::RenderDetailedSeaBedSegment(int32 BlockX, int32 BlockY, float MinX, float MaxX, float MinY, float MaxY)
{
    const int32 DivideX = MAX(1, (int32)((MaxX - MinX) * 4.0f));
    const int32 DivideY = MAX(1, (int32)((MaxY - MinY) * 4.0f));

    for (int32 X = 0; X < DivideX; X++)
    {
        for (int32 Y = 0; Y < DivideY; Y++)
        {
            const float LMinX = MinX + (MaxX - MinX) * X / DivideX;
            const float LMaxX = MinX + (MaxX - MinX) * (X + 1) / DivideX;
            const float LMinY = MinY + (MaxY - MinY) * Y / DivideY;
            const float LMaxY = MinY + (MaxY - MinY) * (Y + 1) / DivideY;

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(LMinX * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(LMinY * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX((BlockX + LMinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY((BlockY + LMinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(-WATER_SEABED_DEPTH);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(80, 80, 80, 255);

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(LMinX * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(LMaxY * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX((BlockX + LMinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY((BlockY + LMaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(-WATER_SEABED_DEPTH);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(80, 80, 80, 255);

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(LMaxX * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(LMinY * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX((BlockX + LMaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY((BlockY + LMinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(-WATER_SEABED_DEPTH);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(80, 80, 80, 255);

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(LMaxX * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(LMaxY * 8.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX((BlockX + LMaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY((BlockY + LMaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(-WATER_SEABED_DEPTH);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(80, 80, 80, 255);

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

            TempBufferVerticesStored += 4;
            TempBufferIndicesStored += 6;
        }
    }
}

// texture shifts and water colour

// the water is drawn with skygfx extended's stochastic sampling, so its texture doesn't tile in squares
#if defined(RW_GL3) || defined(RW_VULKAN)
#ifdef RW_VULKAN
// built from librw's im3d.vert and ../Renderer/shaders/vk/water.frag by ../Renderer/shaders/gen.py
#include "../../Renderer/shaders/vk/spv/im3d_vert.spv.inc"
#include "../../Renderer/shaders/vk/spv/water_frag.spv.inc"
namespace rwwater = rw::vk;
#else
namespace rwwater = rw::gl3;
// built from ../Renderer/shaders/gl/im3d.vert, water.frag and ../Renderer/shaders/stochastic.glsl by ../Renderer/shaders/gen.py
#include "../../Renderer/shaders/gl/inc/im3d_vert.inc"
#include "../../Renderer/shaders/gl/inc/stochastic_glsl.inc"
#include "../../Renderer/shaders/gl/inc/water_frag.inc"
#endif

static rwwater::Shader* GetWaterShader()
{
    static rwwater::Shader* s_pWaterShader;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
#ifdef RW_VULKAN
        s_pWaterShader = rwwater::Shader::create(im3d_vert_spv, sizeof(im3d_vert_spv), water_frag_spv, sizeof(water_frag_spv));
#else
        const char* vs[] = {rwwater::shaderDecl, rwwater::header_vert_src, im3d_vert_src, NULL};
        const char* fs[] = {rwwater::shaderDecl, rwwater::header_frag_src, stochastic_glsl_src, water_frag_src, NULL};
        s_pWaterShader = rwwater::Shader::create(vs, fs);
#endif
    }
    return s_pWaterShader;
}

#ifdef RW_VULKAN
// built from ../Renderer/shaders/vk/water.vert and water.frag with RT by ../Renderer/shaders/gen.py
#include "../../Renderer/shaders/vk/spv/water_rt_frag.spv.inc"
#include "../../Renderer/shaders/vk/spv/water_rt_vert.spv.inc"
#endif

// the water's shader with the ray traced reflections on its second layer, NULL where the device has no ray queries
static rwwater::Shader* GetWaterRtShader()
{
#ifdef RW_VULKAN
    static rwwater::Shader* s_pWaterRtShader;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
        if (rw::vk::rtSupported())
            s_pWaterRtShader = rwwater::Shader::create(water_rt_vert_spv, sizeof(water_rt_vert_spv), water_rt_frag_spv, sizeof(water_rt_frag_spv));
    }
    return s_pWaterRtShader;
#else
    return NULL;
#endif
}

// the surface is drawn with GetWaterRtShader this frame, its layers are marked
static bool s_bWaterRtReflections;

// the ray traced reflections (Reflections, Ray Traced) go on the water for the scene's camera, not in a mirror's pass
// nor from under the surface
static bool CanTraceWaterReflections()
{
    return CustomPipeCanTraceReflections() && !CMirrors::bRenderingReflection && CWeather::UnderWaterness <= 0.0f && GetWaterRtShader();
}
#endif

// the vertices from nFirst on are of WaterLayer: water.vert takes it from their normals' x, 1 for the second layer, which
// the reflections go on as it's drawn over the main one
static void MarkWaterLayer(int32 nFirst, int32 WaterLayer)
{
#ifdef RW_VULKAN
    if (!s_bWaterRtReflections)
        return;
    float fLayer = WaterLayer == WATERLAYER_SECOND ? 1.0f : 0.0f;
    for (int32 i = nFirst; i < TempBufferVerticesStored; i++)
        TempVertexBuffer.m_3d[i].setNormalX(fLayer);
#endif
}

// the uvs aren't wrapped per poly, and the stochastic sampling's pattern jumps when the shift wraps, so it wraps by
// whole tiles rarely, both ways
static void WrapTextureShift(float& Shift)
{
    const float WrapSize = 256.0f;
    if (Shift > WrapSize)
        Shift -= WrapSize;
    else if (Shift < -WrapSize)
        Shift += WrapSize;
}

void CWaterLevel::RenderWater()
{
    if (!CGame::CanSeeWaterFromCurrArea())
        return;
    CRenderZone zone("RenderWater");

    SetCameraRange();

    DefinedState();

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpSeaBedRaster);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);

    for (int32 Block = 0; Block < m_NumBlocksOutsideWorldToBeRendered; Block++)
    {
        int32 BlockX = m_BlocksToBeRenderedOutsideWorldX[Block];
        int32 BlockY = m_BlocksToBeRenderedOutsideWorldY[Block];
        // unused
        static float TweakDist;
        bool bDetailed = (TheCamera.GetPosition() - CVector((BlockX + 0.5f) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, (BlockY + 0.5f) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, 0.0f))
                             .Magnitude2D() < fDetailedSeaBedDist;
        bool bBlockOne = true;
        bool bBlockTwo = false;
        float BlockOneXMin = 0.0f, BlockOneXMax = 1.0f;
        float BlockOneYMin = 0.0f, BlockOneYMax = 1.0f;
        float BlockTwoXMin = 0.0f, BlockTwoXMax = 1.0f;
        float BlockTwoYMin = 0.0f, BlockTwoYMax = 1.0f;

        if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_WATER_BLOCKS_X && BlockY < NUM_WATER_BLOCKS_Y)
        {
            bBlockOne = false;
            bBlockTwo = false;
            if (BlockX == 0)
            {
                bBlockOne = true;
                BlockOneXMax = 0.04f;
            }
            else if (BlockX == NUM_WATER_BLOCKS_X - 1)
            {
                bBlockOne = true;
                BlockOneXMin = 0.96f;
                BlockOneXMax = 1.0f;
            }
            if (BlockY == 0)
            {
                bBlockTwo = true;
                BlockTwoYMax = 0.04f;
            }
            else if (BlockY == NUM_WATER_BLOCKS_Y - 1)
            {
                bBlockTwo = true;
                BlockTwoYMin = 0.96f;
                BlockTwoYMax = 1.0f;
            }
        }

        if (bBlockOne)
        {
            if (bDetailed)
                RenderDetailedSeaBedSegment(BlockX, BlockY, BlockOneXMin, BlockOneXMax, BlockOneYMin, BlockOneYMax);
            else
                RenderSeaBedSegment(BlockX, BlockY, BlockOneXMin, BlockOneXMax, BlockOneYMin, BlockOneYMax);
        }

        if (bBlockTwo)
        {
            if (bDetailed)
                RenderDetailedSeaBedSegment(BlockX, BlockY, BlockTwoXMin, BlockTwoXMax, BlockTwoYMin, BlockTwoYMax);
            else
                RenderSeaBedSegment(BlockX, BlockY, BlockTwoXMin, BlockTwoXMax, BlockTwoYMin, BlockTwoYMax);
        }
    }

    RenderAndEmptyRenderBuffer();

    // the ray traced shadows fall on the surface, it writes the depth their pass reads.
    // optimisation: only when there's any, the depth is copied aside for it
    bool bAnyWater = false;
    for (int32 Poly = 0; Poly < m_nNumOfWaterTriangles && !bAnyWater; Poly++)
        bAnyWater = m_aTriangles[Poly].bToBeRendered;
    for (int32 Quad = 0; Quad < m_nNumOfWaterQuads && !bAnyWater; Quad++)
        bAnyWater = m_aQuads[Quad].bToBeRendered;
    for (int32 Block = 0; Block < m_NumBlocksOutsideWorldToBeRendered && !bAnyWater; Block++)
    {
        bAnyWater = m_BlocksToBeRenderedOutsideWorldX[Block] < 0 || m_BlocksToBeRenderedOutsideWorldX[Block] >= NUM_WATER_BLOCKS_X ||
                    m_BlocksToBeRenderedOutsideWorldY[Block] < 0 || m_BlocksToBeRenderedOutsideWorldY[Block] >= NUM_WATER_BLOCKS_Y;
    }
    bool bRtShadows = bAnyWater && RtShadowsBeginWater();
    rw::SetRenderState(rw::ZWRITEENABLE, bRtShadows);

    static int32 Mode;

    rw::SetRenderState(rw::TEXTUREADDRESS, nWaterTextureAddress);

    static float Sh1;

    CurrentTextureShiftU += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowX * 0.08f;
    CurrentTextureShiftV += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowY * 0.08f;
    WrapTextureShift(CurrentTextureShiftU);
    WrapTextureShift(CurrentTextureShiftV);

    CurrentTextureShiftSecondU += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowX * 0.04f;
    CurrentTextureShiftSecondV += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowY * 0.04f;
    WrapTextureShift(CurrentTextureShiftSecondU);
    WrapTextureShift(CurrentTextureShiftSecondV);

    float Arg = (CTimer::GetTimeInMilliseconds() & 4095) * (TWOPI / 4096.0f);
    TextureShiftU = CurrentTextureShiftU + CMaths::Sin(Arg) * CWeather::Wavyness * 0.08f;
    TextureShiftV = CurrentTextureShiftV + CMaths::Cos(Arg) * CWeather::Wavyness * 0.08f;
    Arg = (CTimer::GetTimeInMilliseconds() & 8191) * (TWOPI / 8192.0f);
    TextureShiftSecondU = CurrentTextureShiftSecondU;
    TextureShiftSecondV = CurrentTextureShiftSecondV + CMaths::Cos(Arg) * 0.04f * 0.6f;

    static float R;

    TextureShiftHighLightU = CGeneral::GetRandomNumberInRange(0.0f, fHighLightRandomRange);
    TextureShiftHighLightV = CGeneral::GetRandomNumberInRange(0.0f, fHighLightRandomRange);
    TextureShiftHighLightU += CMaths::Sin(Arg) * TEXTURE_SCALE_HIGHLIGHT;
    TextureShiftHighLightV += CMaths::Cos(Arg) * TEXTURE_SCALE_HIGHLIGHT;

    WaterColor.red = CTimeCycle::GetWaterRed();
    WaterColor.green = CTimeCycle::GetWaterGreen();
    WaterColor.blue = CTimeCycle::GetWaterBlue();

    WaterColorDebug = WaterColor;

    AlphaSecond = CTimeCycle::GetWaterAlpha() * 0.5f;
    int32 Alpha = (AlphaSecond << 8) / (256 - AlphaSecond);
    AlphaMain = 255;
    if (Alpha <= 255)
        AlphaMain = Alpha;

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpWaterRaster);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
#if defined(RW_GL3) || defined(RW_VULKAN)
    s_bWaterRtReflections = bAnyWater && CanTraceWaterReflections();
    rwwater::im3dOverrideShader = s_bWaterRtReflections ? GetWaterRtShader() : GetWaterShader();
#endif

    for (int32 Poly = 0; Poly < m_nNumOfWaterTriangles; Poly++)
    {
        if (m_aTriangles[Poly].bToBeRendered)
        {
            RenderWaterTriangle(m_aVertices[m_aTriangles[Poly].Index1].m_X, m_aVertices[m_aTriangles[Poly].Index1].m_Y, m_aVertices[m_aTriangles[Poly].Index1].m_P,
                                m_aVertices[m_aTriangles[Poly].Index2].m_X, m_aVertices[m_aTriangles[Poly].Index2].m_Y, m_aVertices[m_aTriangles[Poly].Index2].m_P,
                                m_aVertices[m_aTriangles[Poly].Index3].m_X, m_aVertices[m_aTriangles[Poly].Index3].m_Y, m_aVertices[m_aTriangles[Poly].Index3].m_P);
            m_aTriangles[Poly].bToBeRendered = false;
        }
    }

    for (int32 Quad = 0; Quad < m_nNumOfWaterQuads; Quad++)
    {
        if (m_aQuads[Quad].bToBeRendered)
        {
            if (bViewPolys)
            {
                WaterColor.red = 255.0f * ((Quad & 15) / 16.0f);
                WaterColor.green = 255.0f * (((Quad / 16) & 15) / 16.0f);
                WaterColor.blue = 255.0f * (((Quad / 256) & 15) / 16.0f);
                WaterColor.alpha = CTimeCycle::GetWaterAlpha();
                WaterColorDebug = WaterColor;
            }
            RenderWaterRectangle(m_aVertices[m_aQuads[Quad].Index1].m_X, m_aVertices[m_aQuads[Quad].Index2].m_X, m_aVertices[m_aQuads[Quad].Index1].m_Y,
                                 m_aVertices[m_aQuads[Quad].Index3].m_Y, m_aVertices[m_aQuads[Quad].Index1].m_P, m_aVertices[m_aQuads[Quad].Index2].m_P,
                                 m_aVertices[m_aQuads[Quad].Index3].m_P, m_aVertices[m_aQuads[Quad].Index4].m_P);
            m_aQuads[Quad].bToBeRendered = false;
        }
    }

    for (int32 Block = 0; Block < m_NumBlocksOutsideWorldToBeRendered; Block++)
    {
        if (m_BlocksToBeRenderedOutsideWorldX[Block] < 0 || m_BlocksToBeRenderedOutsideWorldX[Block] >= NUM_WATER_BLOCKS_X || m_BlocksToBeRenderedOutsideWorldY[Block] < 0 ||
            m_BlocksToBeRenderedOutsideWorldY[Block] >= NUM_WATER_BLOCKS_Y)
        {
            RenderWaterRectangle(
                m_BlocksToBeRenderedOutsideWorldX[Block] * WATER_BLOCK_SIZE - WORLD_HALF_SIZE, (m_BlocksToBeRenderedOutsideWorldX[Block] + 1) * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                m_BlocksToBeRenderedOutsideWorldY[Block] * WATER_BLOCK_SIZE - WORLD_HALF_SIZE, (m_BlocksToBeRenderedOutsideWorldY[Block] + 1) * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f), CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f), CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f), CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f));
        }
    }

    RenderAndEmptyRenderBuffer();
#if defined(RW_GL3) || defined(RW_VULKAN)
    rwwater::im3dOverrideShader = NULL;
    s_bWaterRtReflections = false;
#endif

    if (bRtShadows)
    {
        RtShadowsEndWater();
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    }

    RenderBoatWakes();

    DefinedState();
}

void CWaterLevel::BlockHit(int32 BlockX, int32 BlockY)
{
    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_WATER_BLOCKS_X && BlockY < NUM_WATER_BLOCKS_Y)
    {
        MarkQuadsAndPolysToBeRendered(BlockX, BlockY, CGame::currArea != AREA_MAIN_MAP);
    }

    if (BlockX <= 0 || BlockY <= 0 || BlockX >= NUM_WATER_BLOCKS_X - 1 || BlockY >= NUM_WATER_BLOCKS_Y - 1)
    {
        if (m_NumBlocksOutsideWorldToBeRendered < MAX_WATER_BLOCKS_OUTSIDE_WORLD)
        {
            m_BlocksToBeRenderedOutsideWorldX[m_NumBlocksOutsideWorldToBeRendered] = BlockX;
            m_BlocksToBeRenderedOutsideWorldY[m_NumBlocksOutsideWorldToBeRendered] = BlockY;
            m_NumBlocksOutsideWorldToBeRendered++;
        }
    }
}

void CWaterLevel::ScanThroughBlocks()
{
    int32 C;

    m_NumBlocksOutsideWorldToBeRendered = 0;

    const rw::V2d* pVw = &TheCamera.m_pRwCamera->viewWindow;
    float farPlane = TheCamera.m_pRwCamera->farPlane;
    rw::V3d frustumPoints[5] = {{-pVw->x * farPlane, pVw->y * farPlane, farPlane},
                                {pVw->x * farPlane, pVw->y * farPlane, farPlane},
                                {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
                                {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
                                {0.0f, 0.0f, 0.0f}};

    rw::V2d FrustumPoints[5];
    rw::Frame* pFrame = TheCamera.m_pRwCamera->getFrame();
    rw::Matrix* pMatrix = (&pFrame->matrix);

    rw::V3d::transformPoints(frustumPoints, frustumPoints, 5, pMatrix);

    for (C = 0; C < 5; C++)
    {
        FrustumPoints[C].x = WATER_BLOCK_COORD(frustumPoints[C].x);
        FrustumPoints[C].y = WATER_BLOCK_COORD(frustumPoints[C].y);
    }

    CWorldScan::ScanWorld(FrustumPoints, 5, BlockHit);
}

inline float FindWaveMultiplierFromDistToCam(float DistToCam)
{
    float Result = 1.0f; // full waves close to the camera, fading out over the last quarter of DETAILEDWATERDIST

    DistToCam /= DETAILEDWATERDIST;

    if (DistToCam > 1.0f)
    {
        Result = 0.0f;
    }
    else if (DistToCam > 0.75f)
    {
        Result = (1.0f - DistToCam) * 4.0f;
    }

    return Result;
}

void CWaterLevel::CalculateWavesForCoordinate(int32 X, int32 Y, float BigWavesAmpl, float SmallWavesAmpl, float* pResultHeight, float* pResultShading, float* pResultHighLight,
                                              CVector* pNormal)
{
    float Mult, ArgToSinus, CalculatedCos;

    if (X < 0)
        X = -X;
    if (Y < 0)
        Y = -Y;

    Mult = MultX[(X / 2) & 7] * MultY[(Y / 2) & 7];

    Mult *= CWeather::Wavyness;

    // the cosines are the table read a quarter turn on
    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 5000) * (TWOPI / 5000.0f) + X * (TWOPI / 64.0f) + Y * (TWOPI / 64.0f);
    *pResultHeight += Mult * BigWavesMult * BigWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * BigWavesMult * BigWavesAmpl * (TWOPI / 64.0f) * (CMaths::ms_SinTable[(int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal = CVector(-CalculatedCos, -CalculatedCos, 1.0f);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 3500) * (TWOPI / 3500.0f) + X * (TWOPI / 26.0f) + Y * (TWOPI / 52.0f);
    *pResultHeight += Mult * SmallWavesMult1 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * SmallWavesMult1 * SmallWavesAmpl * (TWOPI / 26.0f) * (CMaths::ms_SinTable[(int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal += CVector(CalculatedCos, CalculatedCos, 0.0f);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 3000) * (TWOPI / 3000.0f) + Y * (TWOPI / 20.0f);
    *pResultHeight += Mult * SmallWavesMult2 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * SmallWavesMult2 * SmallWavesAmpl * (TWOPI / 20.0f) * (CMaths::ms_SinTable[(int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal += CVector(CalculatedCos, 0.0f, 0.0f);

    pNormal->Normalise();

    float& Shading = *pResultShading;

    // skygfx: without the original's * 0.65 + 0.27, which lit the detailed water round the camera brighter than the flat
    // water's 0.577 and showed it as a square
    Shading = MAX(0.0f, DotProduct(CVector(0.577f, 0.577f, 0.577f), *pNormal));
    *pResultHighLight = DotProduct(CVector(0.577f, 0.577f, 0.577f), *pNormal);
    const float Val1 = 8.0f;
    const float Val2 = 5.0f;
    *pResultHighLight = CWeather::SunGlare * CLAMP(*pResultHighLight * Val1 - Val2, 0.0f, 0.99f);
}

void CWaterLevel::CalculateWavesOnlyForCoordinate(int32 X, int32 Y, float BigWavesAmpl, float SmallWavesAmpl, float* pResultHeight)
{
    float Mult, ArgToSinus;

    if (X < 0)
        X = -X;
    if (Y < 0)
        Y = -Y;

    Mult = MultX[(X / 2) & 7] * MultY[(Y / 2) & 7];

    Mult *= CWeather::Wavyness;

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 5000) * (TWOPI / 5000.0f) + X * (TWOPI / 64.0f) + Y * (TWOPI / 64.0f);
    *pResultHeight += Mult * BigWavesMult * BigWavesAmpl * CMaths::SinTabel(ArgToSinus);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 3500) * (TWOPI / 3500.0f) + X * (TWOPI / 26.0f) + Y * (TWOPI / 52.0f);
    *pResultHeight += Mult * SmallWavesMult1 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % 3000) * (TWOPI / 3000.0f) + Y * (TWOPI / 20.0f);
    *pResultHeight += Mult * SmallWavesMult2 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
}

// draws the second layer too, and counts the vertices from 1
void CWaterLevel::RenderHighDetailWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3)
{
    CVector CenterPos = CVector((X1 + X2 + X3) * 0.3333333f, (Y1 + Y2 + Y3) * 0.3333333f, P1.m_Z);
    if (!TheCamera.IsSphereVisible(CenterPos, (X2 - X1) * 0.71f))
        return;

    int32 SizeInPolys = (X2 - X1) / 2;

    int32 PolysNeeded = SizeInPolys * SizeInPolys;
    int32 VerticesNeeded = 0;
    for (int32 C = 1; C <= SizeInPolys + 1; C++)
    {
        VerticesNeeded += C;
    }

    if (PolysNeeded * 3 >= TEMPBUFFERINDEXSIZE || VerticesNeeded >= TEMPBUFFERVERTSIZE)
    {
        SplitWaterTriangleAlongXLine(X1 + 2 * (SizeInPolys / 2), X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderHighDetailWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_MAIN, PolysNeeded, VerticesNeeded, SizeInPolys);
    RenderHighDetailWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_SECOND, PolysNeeded, VerticesNeeded, SizeInPolys);
}
void CWaterLevel::RenderHighDetailWaterTriangle_OneLayer(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 WaterLayer,
                                                         int32 PolysNeeded, int32 VerticesNeeded, int32 SizeInPolys)
{
    TempColourBufferIndex = 0;

    RenderAndEmptyRenderBuffer();
    const int32 FirstVertex = TempBufferVerticesStored;

    const float invSizeInPolys = 1.0f / SizeInPolys;

    int32 StartCoorsX, StartCoorsY;
    float StartCoorsZ;
    float StartBigWaves, StartSmallWaves;
    int32 DeltaCoorsXDirX, DeltaCoorsYDirY;
    float DeltaCoorsXDirZ, DeltaCoorsYDirZ;
    float DeltaBigWavesXDir, DeltaBigWavesYDir, DeltaSmallWavesXDir, DeltaSmallWavesYDir;

    if (X1 == X3)
    {
        StartCoorsX = X1;
        StartCoorsY = Y1;
        StartCoorsZ = P1.m_Z;
        DeltaCoorsXDirX = (X2 - X1) / SizeInPolys;
        DeltaCoorsYDirY = (Y3 - Y1) / SizeInPolys;
        DeltaCoorsXDirZ = (P2.m_Z - P1.m_Z) * invSizeInPolys;
        DeltaCoorsYDirZ = (P3.m_Z - P1.m_Z) * invSizeInPolys;
        StartBigWaves = P1.GetBigWaves();
        StartSmallWaves = P1.GetSmallWaves();
        DeltaBigWavesXDir = (P2.GetBigWaves() - P1.GetBigWaves()) * invSizeInPolys;
        DeltaBigWavesYDir = (P3.GetBigWaves() - P1.GetBigWaves()) * invSizeInPolys;
        DeltaSmallWavesXDir = (P2.GetSmallWaves() - P1.GetSmallWaves()) * invSizeInPolys;
        DeltaSmallWavesYDir = (P3.GetSmallWaves() - P1.GetSmallWaves()) * invSizeInPolys;
    }
    else
    {
        StartCoorsX = X2;
        StartCoorsY = Y2;
        StartCoorsZ = P2.m_Z;
        DeltaCoorsXDirX = (X1 - X2) / SizeInPolys;
        DeltaCoorsYDirY = (Y3 - Y2) / SizeInPolys;
        DeltaCoorsXDirZ = (P1.m_Z - P2.m_Z) * invSizeInPolys;
        DeltaCoorsYDirZ = (P3.m_Z - P2.m_Z) * invSizeInPolys;
        StartBigWaves = P2.GetBigWaves();
        StartSmallWaves = P2.GetSmallWaves();
        DeltaBigWavesXDir = (P1.GetBigWaves() - P2.GetBigWaves()) * invSizeInPolys;
        DeltaBigWavesYDir = (P3.GetBigWaves() - P2.GetBigWaves()) * invSizeInPolys;
        DeltaSmallWavesXDir = (P1.GetSmallWaves() - P2.GetSmallWaves()) * invSizeInPolys;
        DeltaSmallWavesYDir = (P3.GetSmallWaves() - P2.GetSmallWaves()) * invSizeInPolys;
    }

    // the uv follows the world coords, unwrapped, so the stochastic sampling runs on across the polys
    float BaseTextureU, BaseTextureV;

    switch (WaterLayer)
    {
        case WATERLAYER_MAIN:
            BaseTextureU = StartCoorsX * 0.08f + TextureShiftU;
            BaseTextureV = StartCoorsY * 0.08f + TextureShiftV;
            break;
        case WATERLAYER_SECOND:
            BaseTextureU = StartCoorsX * 0.04f + TextureShiftSecondU;
            BaseTextureV = StartCoorsY * 0.04f + TextureShiftSecondV;
            break;
    }

    CVector CamPos = TheCamera.GetPosition();

    for (int32 YLoop = 0; YLoop <= SizeInPolys; YLoop++)
    {
        for (int32 XLoop = 0; XLoop <= SizeInPolys - YLoop; XLoop++)
        {
            const int32 CalculatedCoorsX = StartCoorsX + XLoop * DeltaCoorsXDirX;
            const int32 CalculatedCoorsY = StartCoorsY + YLoop * DeltaCoorsYDirY;
            float CalculatedCoorsZ = StartCoorsZ + XLoop * DeltaCoorsXDirZ + YLoop * DeltaCoorsYDirZ;
            const float BigWaves = StartBigWaves + XLoop * DeltaBigWavesXDir + YLoop * DeltaBigWavesYDir;
            const float SmallWaves = StartSmallWaves + XLoop * DeltaSmallWavesXDir + YLoop * DeltaSmallWavesYDir;

            const float DistToCam = (CamPos - CVector(CalculatedCoorsX, CalculatedCoorsY, 0.0f)).Magnitude2D();
            const float Amplitude = FindWaveMultiplierFromDistToCam(DistToCam);

            float Shading, HighLight;

            switch (WaterLayer)
            {
                case WATERLAYER_MAIN:
                    CalculateWavesForCoordinate(CalculatedCoorsX, CalculatedCoorsY, BigWaves * Amplitude, SmallWaves * Amplitude, &CalculatedCoorsZ, &Shading, &HighLight,
                                                &VecForWaterNormalCalculation);
                    Shading = 0.577f;
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setU(BaseTextureU + XLoop * DeltaCoorsXDirX * 0.08f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setV(BaseTextureV + YLoop * DeltaCoorsYDirY * 0.08f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(CalculatedCoorsX);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(CalculatedCoorsY);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(CalculatedCoorsZ);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor((uint8)(Shading * WaterColor.red), (uint8)(Shading * WaterColor.green),
                                                                             (uint8)(Shading * WaterColor.blue), AlphaMain);
                    TempColourBufferR[TempColourBufferIndex] = Shading * WaterColor.red;
                    TempColourBufferG[TempColourBufferIndex] = Shading * WaterColor.green;
                    TempColourBufferB[TempColourBufferIndex] = Shading * WaterColor.blue;
                    TempColourBufferIndex++;
                    break;
                case WATERLAYER_SECOND:
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setU(BaseTextureU + XLoop * DeltaCoorsXDirX * 0.04f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setV(BaseTextureV + YLoop * DeltaCoorsYDirY * 0.04f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor(TempColourBufferR[TempColourBufferIndex], TempColourBufferG[TempColourBufferIndex],
                                                                             TempColourBufferB[TempColourBufferIndex], AlphaSecond);
                    TempColourBufferIndex++;
                    break;
                case WATERLAYER_HIGHLIGHT:
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setU(XLoop * DeltaCoorsXDirX * TEXTURE_SCALE_HIGHLIGHT + TextureShiftHighLightU);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setV(YLoop * DeltaCoorsYDirY * TEXTURE_SCALE_HIGHLIGHT + TextureShiftHighLightV);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(CalculatedCoorsX);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(CalculatedCoorsY);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(CalculatedCoorsZ + 0.1f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor((uint8)(HighLight * HighLightAlpha), (uint8)(HighLight * HighLightAlpha),
                                                                             (uint8)(HighLight * HighLightAlpha), 255);
                    break;
            }

            if (YLoop != 0 && XLoop != 0)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - (SizeInPolys - YLoop + 3);
                TempBufferIndicesStored += 3;
                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - (SizeInPolys - YLoop) - 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - (SizeInPolys - YLoop + 3);
                TempBufferIndicesStored += 3;
            }

            TempBufferVerticesStored++;
        }

        if (YLoop != 0)
        {
            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored - 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - (SizeInPolys - YLoop) - 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - (SizeInPolys - YLoop) - 3;
            TempBufferIndicesStored += 3;
        }
    }
    MarkWaterLayer(FirstVertex, WaterLayer);
}

// draws the second layer too, and tests bSplitBigPolys first
void CWaterLevel::RenderFlatWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3)
{
    if (bSplitBigPolys && X2 - X1 > 168)
    {
        int32 SplitX = (X1 + X2) / 2;
        SplitWaterTriangleAlongXLine(SplitX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderFlatWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_MAIN);
    RenderFlatWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_SECOND);
}

void CWaterLevel::RenderFlatWaterTriangle_OneLayer(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3, int32 WaterLayer)
{
    if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - 3 || TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - 3)
    {
        RenderAndEmptyRenderBuffer();
    }
    const int32 FirstVertex = TempBufferVerticesStored;

    // the uv follows the world coords, unwrapped, so the stochastic sampling runs on across the polys
    float BaseTextureU, BaseTextureV;
    float DiffTexture, HeightOffset;
    uint8 Alpha;

    switch (WaterLayer)
    {
        case WATERLAYER_MAIN:
            BaseTextureU = X1 * 0.08f + TextureShiftU;
            BaseTextureV = Y1 * 0.08f + TextureShiftV;
            DiffTexture = 0.08f;
            Alpha = AlphaMain;
            HeightOffset = 0.0f;
            break;
        case WATERLAYER_SECOND:
            BaseTextureU = X1 * 0.04f + TextureShiftSecondU;
            BaseTextureV = Y1 * 0.04f + TextureShiftSecondV;
            DiffTexture = 0.04f;
            Alpha = AlphaSecond;
            HeightOffset = 0.0f;
            break;
    }

    const float Shading = 0.577f;

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(BaseTextureU);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(BaseTextureV);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(X1);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(Y1);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(P1.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor((uint8)(WaterColorDebug.red * Shading), (uint8)(WaterColorDebug.green * Shading),
                                                                 (uint8)(WaterColorDebug.blue * Shading), Alpha);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(BaseTextureU + (X2 - X1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(BaseTextureV + (Y2 - Y1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(X2);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(Y2);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(P2.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor((uint8)(WaterColorDebug.red * Shading), (uint8)(WaterColorDebug.green * Shading),
                                                                 (uint8)(WaterColorDebug.blue * Shading), Alpha);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(BaseTextureU + (X3 - X1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(BaseTextureV + (Y3 - Y1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(X3);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(Y3);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(P3.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor((uint8)(WaterColorDebug.red * Shading), (uint8)(WaterColorDebug.green * Shading),
                                                                 (uint8)(WaterColorDebug.blue * Shading), Alpha);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += 3;
    TempBufferIndicesStored += 3;
    MarkWaterLayer(FirstVertex, WaterLayer);
}

// draws the second layer too, counts the polys as triangles and splits at a whole number of polys
void CWaterLevel::RenderHighDetailWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4)
{
    CVector CenterPos((MinX + MaxX) * 0.5f, (Y1 + Y2) * 0.5f, P1.m_Z);
    float dX = (MaxX - MinX) * 0.5f;
    float dY = (Y1 - Y2) * 0.5f;
    float Radius = CMaths::Sqrt(dX * dX + dY * dY);
    if (!TheCamera.IsSphereVisible(CenterPos, Radius))
        return;

    int32 MinY, MaxY;

    if (Y1 < Y2)
    {
        MinY = Y1;
        MaxY = Y2;
    }
    else
    {
        MinY = Y2;
        MaxY = Y1;
    }

    int32 XSizeInPolys = (MaxX - MinX) / 2;
    int32 YSizeInPolys = (MaxY - MinY) / 2;

    int32 PolysNeeded = XSizeInPolys * YSizeInPolys * 2;
    int32 VerticesNeeded = (XSizeInPolys + 1) * (YSizeInPolys + 1);

    if (PolysNeeded * 3 >= TEMPBUFFERINDEXSIZE || VerticesNeeded >= TEMPBUFFERVERTSIZE)
    {
        if (XSizeInPolys > YSizeInPolys)
        {
            SplitWaterRectangleAlongXLine(MinX + (XSizeInPolys / 2) * 2, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        }
        else
        {
            SplitWaterRectangleAlongYLine(MinY + (YSizeInPolys / 2) * 2, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        }
    }
    else
    {
        SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        RenderHighDetailWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_MAIN, PolysNeeded, VerticesNeeded, XSizeInPolys, YSizeInPolys);
        RenderHighDetailWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_SECOND, PolysNeeded, VerticesNeeded, XSizeInPolys, YSizeInPolys);
    }
}

void CWaterLevel::RenderHighDetailWaterRectangle_OneLayer(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4, int32 WaterLayer,
                                                          int32 PolysNeeded, int32 VerticesNeeded, int32 XSizeInPolys, int32 YSizeInPolys)
{
    TempColourBufferIndex = 0;

    RenderAndEmptyRenderBuffer();
    const int32 FirstVertex = TempBufferVerticesStored;

    const int32 Corner1CoorsX = MinX;
    const int32 Corner1CoorsY = Y1;
    const float Corner1CoorsZ = P1.m_Z;

    const float invXSizeInPolys = 1.0f / XSizeInPolys;
    const float invYSizeInPolys = 1.0f / YSizeInPolys;

    const int32 DeltaCoorsXDir1X = (MaxX - MinX) / XSizeInPolys;
    const int32 DeltaCoorsYDir1Y = (Y2 - Y1) / YSizeInPolys;
    const float DeltaCoorsXDir1Z = (P2.m_Z - P1.m_Z) * invXSizeInPolys;
    const float DeltaCoorsYDir1Z = (P3.m_Z - P1.m_Z) * invYSizeInPolys;

    const float StartBigWaves_1 = P1.GetBigWaves();
    const float DeltaBigWavesXDir_1 = (P2.GetBigWaves() - P1.GetBigWaves()) * invXSizeInPolys;
    const float DeltaBigWavesYDir_1 = (P3.GetBigWaves() - P1.GetBigWaves()) * invYSizeInPolys;

    const float StartSmallWaves_1 = P1.GetSmallWaves();
    const float DeltaSmallWavesXDir_1 = (P2.GetSmallWaves() - P1.GetSmallWaves()) * invXSizeInPolys;
    const float DeltaSmallWavesYDir_1 = (P3.GetSmallWaves() - P1.GetSmallWaves()) * invYSizeInPolys;

    const int32 Corner2CoorsX = MaxX;
    const int32 Corner2CoorsY = Y2;
    const float Corner2CoorsZ = P4.m_Z;

    const int32 DeltaCoorsXDir2X = (MinX - MaxX) / XSizeInPolys;
    const int32 DeltaCoorsYDir2Y = (Y1 - Y2) / YSizeInPolys;
    const float DeltaCoorsXDir2Z = (P3.m_Z - P4.m_Z) * invXSizeInPolys;
    const float DeltaCoorsYDir2Z = (P2.m_Z - P4.m_Z) * invYSizeInPolys;

    const float StartBigWaves_2 = P4.GetBigWaves();
    const float DeltaBigWavesXDir_2 = (P3.GetBigWaves() - P4.GetBigWaves()) * invXSizeInPolys;
    const float DeltaBigWavesYDir_2 = (P2.GetBigWaves() - P4.GetBigWaves()) * invYSizeInPolys;

    const float StartSmallWaves_2 = P4.GetSmallWaves();
    const float DeltaSmallWavesXDir_2 = (P3.GetSmallWaves() - P4.GetSmallWaves()) * invXSizeInPolys;
    const float DeltaSmallWavesYDir_2 = (P2.GetSmallWaves() - P4.GetSmallWaves()) * invYSizeInPolys;

    // the uv follows the world coords, unwrapped, so the stochastic sampling runs on across the polys
    float BaseTextureU, BaseTextureV;

    switch (WaterLayer)
    {
        case WATERLAYER_MAIN:
            BaseTextureU = MinX * 0.08f + TextureShiftU;
            BaseTextureV = Y1 * 0.08f + TextureShiftV;
            break;
        case WATERLAYER_SECOND:
            BaseTextureU = MinX * 0.04f + TextureShiftSecondU;
            BaseTextureV = Y1 * 0.04f + TextureShiftSecondV;
            break;
    }

    const CVector CamPos = TheCamera.GetPosition();
    int32 CalculatedCoorsX, CalculatedCoorsY;
    float CalculatedCoorsZ, BigWaves, SmallWaves;

    for (int32 YLoop = 0; YLoop <= YSizeInPolys; YLoop++)
    {
        for (int32 XLoop = 0; XLoop <= XSizeInPolys; XLoop++)
        {
            if (XLoop * invXSizeInPolys + YLoop * invYSizeInPolys < 1.0f)
            {
                CalculatedCoorsX = Corner1CoorsX + XLoop * DeltaCoorsXDir1X;
                CalculatedCoorsY = Corner1CoorsY + YLoop * DeltaCoorsYDir1Y;
                CalculatedCoorsZ = Corner1CoorsZ + XLoop * DeltaCoorsXDir1Z + YLoop * DeltaCoorsYDir1Z;
                BigWaves = StartBigWaves_1 + XLoop * DeltaBigWavesXDir_1 + YLoop * DeltaBigWavesYDir_1;
                SmallWaves = StartSmallWaves_1 + XLoop * DeltaSmallWavesXDir_1 + YLoop * DeltaSmallWavesYDir_1;
            }
            else
            {
                CalculatedCoorsX = Corner2CoorsX + (XSizeInPolys - XLoop) * DeltaCoorsXDir2X;
                CalculatedCoorsY = Corner2CoorsY + (YSizeInPolys - YLoop) * DeltaCoorsYDir2Y;
                CalculatedCoorsZ = Corner2CoorsZ + (XSizeInPolys - XLoop) * DeltaCoorsXDir2Z + (YSizeInPolys - YLoop) * DeltaCoorsYDir2Z;
                BigWaves = StartBigWaves_2 + (XSizeInPolys - XLoop) * DeltaBigWavesXDir_2 + (YSizeInPolys - YLoop) * DeltaBigWavesYDir_2;
                SmallWaves = StartSmallWaves_2 + (XSizeInPolys - XLoop) * DeltaSmallWavesXDir_2 + (YSizeInPolys - YLoop) * DeltaSmallWavesYDir_2;
            }

            const float DistToCam = (CamPos - CVector(CalculatedCoorsX, CalculatedCoorsY, 0.0f)).Magnitude2D();
            const float Amplitude = FindWaveMultiplierFromDistToCam(DistToCam);

            float Shading, HighLight;

            switch (WaterLayer)
            {
                case WATERLAYER_MAIN:
                    CalculateWavesForCoordinate(CalculatedCoorsX, CalculatedCoorsY, BigWaves * Amplitude, SmallWaves * Amplitude, &CalculatedCoorsZ, &Shading, &HighLight,
                                                &VecForWaterNormalCalculation);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setU(BaseTextureU + XLoop * DeltaCoorsXDir1X * 0.08f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setV(BaseTextureV + YLoop * DeltaCoorsYDir1Y * 0.08f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(CalculatedCoorsX);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(CalculatedCoorsY);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(CalculatedCoorsZ);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor((uint8)(Shading * WaterColor.red), (uint8)(Shading * WaterColor.green),
                                                                             (uint8)(Shading * WaterColor.blue), AlphaMain);
                    TempColourBufferR[TempColourBufferIndex] = Shading * WaterColor.red;
                    TempColourBufferG[TempColourBufferIndex] = Shading * WaterColor.green;
                    TempColourBufferB[TempColourBufferIndex] = Shading * WaterColor.blue;
                    TempColourBufferIndex++;
                    break;
                case WATERLAYER_SECOND:
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setU(BaseTextureU + XLoop * DeltaCoorsXDir1X * 0.04f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setV(BaseTextureV + YLoop * DeltaCoorsYDir1Y * 0.04f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor(TempColourBufferR[TempColourBufferIndex], TempColourBufferG[TempColourBufferIndex],
                                                                             TempColourBufferB[TempColourBufferIndex], AlphaSecond);
                    TempColourBufferIndex++;
                    break;
            }

            // nothing writes it
            static bool bSkipThis;

            if (!bSkipThis)
            {
                if (YLoop != 0 && XLoop != 0)
                {
                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored - XSizeInPolys - 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - XSizeInPolys - 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 1;
                    TempBufferIndicesStored += 3;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - XSizeInPolys - 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 1;
                    TempBufferIndicesStored += 3;
                }

                TempBufferVerticesStored++;
            }
        }
    }
    MarkWaterLayer(FirstVertex, WaterLayer);
}

void CWaterLevel::RenderFlatWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4)
{
    if (bSplitBigPolys)
    {
        if (MaxX - MinX > 168)
        {
            int32 SplitX = (MinX + MaxX) / 2;
            RenderFlatWaterRectangle(MinX, SplitX, Y1, Y2, P1, CRenPar::Interpolate(P1, P2, 0.5f), P3, CRenPar::Interpolate(P3, P4, 0.5f));
            RenderFlatWaterRectangle(SplitX, MaxX, Y1, Y2, CRenPar::Interpolate(P1, P2, 0.5f), P2, CRenPar::Interpolate(P3, P4, 0.5f), P4);
            return;
        }

        if (Y2 - Y1 > 168)
        {
            int32 SplitY = (Y1 + Y2) / 2;
            RenderFlatWaterRectangle(MinX, MaxX, Y1, SplitY, P1, P2, CRenPar::Interpolate(P1, P3, 0.5f), CRenPar::Interpolate(P2, P4, 0.5f));
            // The original passes P2 as the third corner (not P3): its tail-call loop carries the old P2 there.
            RenderFlatWaterRectangle(MinX, MaxX, SplitY, Y2, CRenPar::Interpolate(P1, P3, 0.5f), CRenPar::Interpolate(P2, P4, 0.5f), P2, P4);
            return;
        }
    }

    RenderFlatWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_MAIN);
    RenderFlatWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_SECOND);
}

void CWaterLevel::RenderFlatWaterRectangle_OneLayer(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4, int32 WaterLayer)
{
    // the uv follows the world coords, unwrapped, so the stochastic sampling runs on across the polys
    float BaseTextureU, BaseTextureV;
    float HeightOffset, DiffTexture;
    uint8 Alpha;

    if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - 6 || TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - 4)
    {
        RenderAndEmptyRenderBuffer();
    }
    const int32 FirstVertex = TempBufferVerticesStored;

    switch (WaterLayer)
    {
        case WATERLAYER_MAIN:
            BaseTextureU = MinX * 0.08f + TextureShiftU;
            BaseTextureV = Y1 * 0.08f + TextureShiftV;
            DiffTexture = 0.08f;
            Alpha = AlphaMain;
            HeightOffset = 0.0f;
            break;
        case WATERLAYER_SECOND:
            BaseTextureU = MinX * 0.04f + TextureShiftSecondU;
            BaseTextureV = Y1 * 0.04f + TextureShiftSecondV;
            DiffTexture = 0.04f;
            Alpha = AlphaSecond;
            HeightOffset = 0.0f;
            break;
    }

    const float Shading = 0.577f;

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(BaseTextureU);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(BaseTextureV);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(MinX);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(Y1);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(P1.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor((uint8)(WaterColor.red * Shading), (uint8)(WaterColor.green * Shading), (uint8)(WaterColor.blue * Shading), Alpha);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(BaseTextureU + (MaxX - MinX) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(BaseTextureV);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(MaxX);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(Y1);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(P2.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor((uint8)(WaterColor.red * Shading), (uint8)(WaterColor.green * Shading), (uint8)(WaterColor.blue * Shading), Alpha);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(BaseTextureU);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(BaseTextureV + (Y2 - Y1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(MinX);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(Y2);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(P3.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor((uint8)(WaterColor.red * Shading), (uint8)(WaterColor.green * Shading), (uint8)(WaterColor.blue * Shading), Alpha);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(BaseTextureU + (MaxX - MinX) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(BaseTextureV + (Y2 - Y1) * DiffTexture);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(MaxX);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(Y2);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(P4.m_Z + HeightOffset);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor((uint8)(WaterColor.red * Shading), (uint8)(WaterColor.green * Shading), (uint8)(WaterColor.blue * Shading), Alpha);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += 4;
    TempBufferIndicesStored += 6;
    MarkWaterLayer(FirstVertex, WaterLayer);
}

void CWaterLevel::SetCameraRange()
{
    CameraRangeMinX = 2 * (int32)CMaths::Floor((TheCamera.GetPosition().x - DETAILEDWATERDIST) * 0.5f);
    CameraRangeMaxX = 2 * (int32)CMaths::Ceil((TheCamera.GetPosition().x + DETAILEDWATERDIST) * 0.5f);
    CameraRangeMinY = 2 * (int32)CMaths::Floor((TheCamera.GetPosition().y - DETAILEDWATERDIST) * 0.5f);
    CameraRangeMaxY = 2 * (int32)CMaths::Ceil((TheCamera.GetPosition().y + DETAILEDWATERDIST) * 0.5f);
}

void CWaterLevel::RenderWaterTriangle(int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3)
{
    if (X1 >= CameraRangeMaxX || X2 <= CameraRangeMinX)
    {
        RenderFlatWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    int32 MinY, MaxY;

    if (Y1 < Y3)
    {
        MinY = Y1;
        MaxY = Y3;
    }
    else
    {
        MinY = Y3;
        MaxY = Y1;
    }

    if (MinY >= CameraRangeMaxY || MaxY <= CameraRangeMinY)
    {
        RenderFlatWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (X2 > CameraRangeMaxX && X1 < CameraRangeMaxX)
    {
        SplitWaterTriangleAlongXLine(CameraRangeMaxX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (X1 < CameraRangeMinX && X2 > CameraRangeMinX)
    {
        SplitWaterTriangleAlongXLine(CameraRangeMinX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (MaxY > CameraRangeMaxY && MinY < CameraRangeMaxY)
    {
        SplitWaterTriangleAlongYLine(CameraRangeMaxY, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (MinY < CameraRangeMinY && MaxY > CameraRangeMinY)
    {
        SplitWaterTriangleAlongYLine(CameraRangeMinY, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderHighDetailWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
}

void CWaterLevel::RenderWaterRectangle(int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4)
{
    int32 MinY, MaxY;

    if (Y1 < Y2)
    {
        MinY = Y1;
        MaxY = Y2;
    }
    else
    {
        MinY = Y2;
        MaxY = Y1;
    }

    if (MinX >= CameraRangeMaxX || MaxX <= CameraRangeMinX)
    {
        RenderFlatWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        return;
    }

    if (MinY >= CameraRangeMaxY || MaxY <= CameraRangeMinY)
    {
        RenderFlatWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        return;
    }

    if (MaxX > CameraRangeMaxX && MinX < CameraRangeMaxX)
    {
        SplitWaterRectangleAlongXLine(CameraRangeMaxX, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MinX < CameraRangeMinX && MaxX > CameraRangeMinX)
    {
        SplitWaterRectangleAlongXLine(CameraRangeMinX, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MinY < CameraRangeMinY && MaxY > CameraRangeMinY)
    {
        SplitWaterRectangleAlongYLine(CameraRangeMinY, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MaxY > CameraRangeMaxY && MinY < CameraRangeMaxY)
    {
        SplitWaterRectangleAlongYLine(CameraRangeMaxY, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    RenderHighDetailWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
}

void CWaterLevel::SplitWaterTriangleAlongXLine(int32 SplitX, int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3)
{
    int32 SplitPointY;
    float I;

    if (X1 == X3)
    {
        SplitPointY = (Y1 - Y3) * (SplitX - X1) / (X2 - X1) + Y3;
        I = ((float)(SplitX - X1)) / (X2 - X1);
        RenderWaterTriangle(X1, SplitPointY, CRenPar::Interpolate(P3, P1, I), SplitX, SplitPointY, CRenPar::Interpolate(P3, P2, I), X3, Y3, P3);
        RenderWaterRectangle(X1, SplitX, Y1, SplitPointY, P1, CRenPar::Interpolate(P1, P2, I), CRenPar::Interpolate(P3, P1, I), CRenPar::Interpolate(P3, P2, I));
        RenderWaterTriangle(SplitX, Y1, CRenPar::Interpolate(P1, P2, I), X2, Y1, P2, SplitX, SplitPointY, CRenPar::Interpolate(P3, P2, I));
    }
    else
    {
        SplitPointY = (Y3 - Y1) * (SplitX - X1) / (X2 - X1) + Y1;
        I = ((float)(SplitX - X1)) / (X2 - X1);
        RenderWaterTriangle(SplitX, SplitPointY, CRenPar::Interpolate(P1, P3, I), X2, SplitPointY, CRenPar::Interpolate(P2, P3, I), X2, Y3, P3);
        RenderWaterRectangle(SplitX, X2, Y1, SplitPointY, CRenPar::Interpolate(P1, P2, I), P2, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
        RenderWaterTriangle(X1, Y1, P1, SplitX, Y1, CRenPar::Interpolate(P1, P2, I), SplitX, SplitPointY, CRenPar::Interpolate(P1, P3, I));
    }
}

void CWaterLevel::SplitWaterTriangleAlongYLine(int32 SplitY, int32 X1, int32 Y1, CRenPar P1, int32 X2, int32 Y2, CRenPar P2, int32 X3, int32 Y3, CRenPar P3)
{
    int32 SplitPointX;
    float I;

    if (Y1 < Y3)
    {
        if (X1 == X3)
        {
            SplitPointX = X2 + ((X1 - X2) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(SplitPointX, Y1, CRenPar::Interpolate(P2, P1, I), X2, Y2, P2, SplitPointX, SplitY, CRenPar::Interpolate(P2, P3, I));
            RenderWaterRectangle(X1, SplitPointX, Y1, SplitY, P1, CRenPar::Interpolate(P2, P1, I), CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
            RenderWaterTriangle(X1, SplitY, CRenPar::Interpolate(P1, P3, I), SplitPointX, SplitY, CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
        else
        {
            SplitPointX = X1 + ((X2 - X1) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(X1, Y1, P1, SplitPointX, Y1, CRenPar::Interpolate(P1, P2, I), SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I));
            RenderWaterRectangle(SplitPointX, X2, Y1, SplitY, CRenPar::Interpolate(P1, P2, I), P2, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
            RenderWaterTriangle(SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I), X2, SplitY, CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
    }
    else
    {
        if (X1 == X3)
        {
            SplitPointX = X2 + ((X1 - X2) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(SplitPointX, Y1, CRenPar::Interpolate(P2, P1, I), X2, Y2, P2, SplitPointX, SplitY, CRenPar::Interpolate(P2, P3, I));
            RenderWaterRectangle(X1, SplitPointX, SplitY, Y1, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I), P1, CRenPar::Interpolate(P2, P1, I));
            RenderWaterTriangle(X1, SplitY, CRenPar::Interpolate(P1, P3, I), SplitPointX, SplitY, CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
        else
        {
            SplitPointX = X1 + ((X2 - X1) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(X1, Y1, P1, SplitPointX, Y1, CRenPar::Interpolate(P1, P2, I), SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I));
            RenderWaterRectangle(SplitPointX, X2, SplitY, Y1, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P1, P2, I), P2);
            RenderWaterTriangle(SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I), X2, SplitY, CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
    }
}

void CWaterLevel::SplitWaterRectangleAlongXLine(int32 SplitX, int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4)
{
    float I = (float)(SplitX - MinX) / (float)(MaxX - MinX);

    RenderWaterRectangle(MinX, SplitX, Y1, Y2, P1, CRenPar::Interpolate(P1, P2, I), P3, CRenPar::Interpolate(P3, P4, I));
    RenderWaterRectangle(SplitX, MaxX, Y1, Y2, CRenPar::Interpolate(P1, P2, I), P2, CRenPar::Interpolate(P3, P4, I), P4);
}

// nothing calls this
void CWaterLevel::SplitWaterRectangleAlongYLine(int32 SplitY, int32 MinX, int32 MaxX, int32 Y1, int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3, CRenPar P4)
{
    float I = (float)(SplitY - Y1) / (float)(Y2 - Y1);

    RenderWaterRectangle(MinX, MaxX, Y1, SplitY, P1, P2, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P4, I));
    RenderWaterRectangle(MinX, MaxX, SplitY, Y2, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P4, I), P3, P4);
}

void CWaterLevel::FindNearestWaterAndItsFlow()
{
    float TestX = TheCamera.GetPosition().x;
    float TestY = TheCamera.GetPosition().y;
    float NearestDistFound = 10000000.0f;
    float NearestDistFoundIgnoringFlatWater = 10000000.0f;
    float HeightOfNearestWaterIgnoringFlatWater = 0.0f;
    float XDist, YDist, Distance;

    if (TestX <= -WORLD_HALF_SIZE || TestX >= WORLD_HALF_SIZE || TestY <= -WORLD_HALF_SIZE || TestY >= WORLD_HALF_SIZE)
    {
        TheCamera.DistanceToWater = 0.0f;
        TheCamera.HeightOfNearestWater = TheCamera.DistanceToWater;

        m_CurrentDesiredFlowX = m_CurrentDesiredFlowY = 0.0f;
        return;
    }

    for (int32 Quads = 0; Quads < m_nNumOfWaterQuads; Quads++)
    {
        if (TestX < m_aVertices[m_aQuads[Quads].Index1].m_X)
        {
            XDist = m_aVertices[m_aQuads[Quads].Index1].m_X - TestX;
        }
        else if (TestX > m_aVertices[m_aQuads[Quads].Index2].m_X)
        {
            XDist = TestX - m_aVertices[m_aQuads[Quads].Index2].m_X;
        }
        else
        {
            XDist = 0.0f;
        }

        if (TestY < m_aVertices[m_aQuads[Quads].Index1].m_Y)
        {
            YDist = m_aVertices[m_aQuads[Quads].Index1].m_Y - TestY;
        }
        else if (TestY > m_aVertices[m_aQuads[Quads].Index3].m_Y)
        {
            YDist = TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y;
        }
        else
        {
            YDist = 0.0f;
        }

        Distance = CMaths::Sqrt(XDist * XDist + YDist * YDist);

        if (Distance < NearestDistFoundIgnoringFlatWater)
        {
            if (m_aVertices[m_aQuads[Quads].Index1].m_P.m_BigWaves != 0.0f || m_aVertices[m_aQuads[Quads].Index1].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index2].m_P.m_BigWaves != 0.0f || m_aVertices[m_aQuads[Quads].Index2].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index3].m_P.m_BigWaves != 0.0f || m_aVertices[m_aQuads[Quads].Index3].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index4].m_P.m_BigWaves != 0.0f || m_aVertices[m_aQuads[Quads].Index4].m_P.m_SmallWaves != 0.0f)
            {
                NearestDistFoundIgnoringFlatWater = Distance;
                HeightOfNearestWaterIgnoringFlatWater = m_aVertices[m_aQuads[Quads].Index1].m_P.m_Z;
            }
        }

        if (Distance < NearestDistFound)
        {
            NearestDistFound = Distance;
            float Dist1 = (TestX - m_aVertices[m_aQuads[Quads].Index1].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index1].m_X) +
                          (TestY - m_aVertices[m_aQuads[Quads].Index1].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index1].m_Y);
            float Dist2 = (TestX - m_aVertices[m_aQuads[Quads].Index2].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index2].m_X) +
                          (TestY - m_aVertices[m_aQuads[Quads].Index2].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index2].m_Y);
            float Dist3 = (TestX - m_aVertices[m_aQuads[Quads].Index3].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index3].m_X) +
                          (TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y);
            float Dist4 = (TestX - m_aVertices[m_aQuads[Quads].Index4].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index4].m_X) +
                          (TestY - m_aVertices[m_aQuads[Quads].Index4].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index4].m_Y);

            if (Dist1 < Dist2 && Dist1 < Dist3 && Dist1 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index1].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index1].m_P.GetFlowY();
            }
            else if (Dist2 < Dist3 && Dist2 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index2].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index2].m_P.GetFlowY();
            }
            else if (Dist3 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index3].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index3].m_P.GetFlowY();
            }
            else
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index4].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index4].m_P.GetFlowY();
            }
        }
    }

    TheCamera.DistanceToWater = NearestDistFoundIgnoringFlatWater;
    TheCamera.HeightOfNearestWater = HeightOfNearestWaterIgnoringFlatWater;
}

void CWaterLevel::RenderBoatWakes()
{
    rw::SetRenderStatePtr(rw::TEXTURERASTER, texWaterwakeRaster);

    CVector2D vec2dDirA, vec2dDirB;
    CVector2D vec2dA, vec2dB, vec2dC, vec2dD;

    CBoat::FillBoatList();

    CBoat* pBoat;
    float fWakeWidthA, fWakeWidthB;
    float fWakeAlphaA, fWakeAlphaB;
    float fBoatWidth;
    float fTimeWidthMult;
    float fWaveZ = -0.03f;
    float fDirnLengthTemp;
    bool bRenderSegment;

    int16 LoopBoats = 0;
    while (LoopBoats < 4 && (pBoat = CBoat::apFrameWakeGeneratingBoats[LoopBoats]) != NULL)
    {
        {
            vec2dDirA = CVector2D(pBoat->GetMatrix().GetForward());

            fBoatWidth = pBoat->GetColModel().GetBoundBoxMax().x * 0.65f;
            // 460 is the Skimmer's model index
            if (pBoat->GetModelIndex() == MODEL_SKIMMER)
            {
                fBoatWidth *= 0.4f;
            }

            float widthMult = pBoat->m_fWakeBoatSpeed[0] * 0.04f + 0.5f;
            fWakeWidthA = (CBoat::WAKE_LIFETIME - pBoat->m_fWakePtCounters[0]) * (widthMult / CBoat::WAKE_LIFETIME) * fBoatWidth;
            fWakeWidthA += fBoatWidth;
            fWakeAlphaA = pBoat->m_fWakeBoatSpeed[0] * 0.01f;
            fWakeAlphaA *= 0.0f;

            CVector camToBoat = pBoat->GetPosition() - TheCamera.GetPosition();
            camToBoat.z = 0.0f;
            float distToBoat = camToBoat.Magnitude();
            if (distToBoat > 50.0f)
            {
                float fade = (80.0f - distToBoat) / 30.0f;
                fWakeAlphaA *= fade;
            }

            for (int16 nWakePoint = 1; nWakePoint < pBoat->m_nNumWakeCoords; nWakePoint++)
            {
                bRenderSegment = true;
                vec2dDirB.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x - pBoat->m_vecWakeCoords[nWakePoint].x;
                vec2dDirB.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y - pBoat->m_vecWakeCoords[nWakePoint].y;

                if ((fDirnLengthTemp = vec2dDirB.x * vec2dDirB.x + vec2dDirB.y * vec2dDirB.y) > 9.0f)
                {
                    fDirnLengthTemp = CMaths::Sqrt(fDirnLengthTemp);
                    vec2dDirB = vec2dDirB / fDirnLengthTemp;
                    if (fDirnLengthTemp > 13.0f)
                        bRenderSegment = false;
                }

                widthMult = pBoat->m_fWakeBoatSpeed[nWakePoint] * 0.04f + 0.5f;
                fWakeWidthB = (CBoat::WAKE_LIFETIME - pBoat->m_fWakePtCounters[nWakePoint]) * (widthMult / CBoat::WAKE_LIFETIME) * fBoatWidth;
                fWakeWidthB += fBoatWidth;

                vec2dA.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x - fWakeWidthA * vec2dDirA.y;
                vec2dA.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y + fWakeWidthA * vec2dDirA.x;

                vec2dB.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x + fWakeWidthA * vec2dDirA.y;
                vec2dB.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y - fWakeWidthA * vec2dDirA.x;

                vec2dC.x = pBoat->m_vecWakeCoords[nWakePoint].x + fWakeWidthB * vec2dDirB.y;
                vec2dC.y = pBoat->m_vecWakeCoords[nWakePoint].y - fWakeWidthB * vec2dDirB.x;

                vec2dD.x = pBoat->m_vecWakeCoords[nWakePoint].x - fWakeWidthB * vec2dDirB.y;
                vec2dD.y = pBoat->m_vecWakeCoords[nWakePoint].y + fWakeWidthB * vec2dDirB.x;

                fWakeAlphaB = (1.0f - (float)nWakePoint / pBoat->m_nNumWakeCoords) * 160.0f;

                if (nWakePoint < 3)
                {
                    fWakeAlphaB = fWakeAlphaB * nWakePoint / 3.0f;
                }

                fWakeAlphaB *= pBoat->m_fWakeBoatSpeed[nWakePoint] * 0.01f + 0.15f;

                if (distToBoat > 50.0f)
                {
                    float fade = (80.0f - distToBoat) / 30.0f;
                    fWakeAlphaB *= fade;
                }

                if (bRenderSegment)
                {
                    RenderWakeSegment(vec2dA, vec2dB, vec2dC, vec2dD, fTimeWidthMult, fWakeWidthB, fWakeAlphaA, fWakeAlphaB, fWaveZ);
                }

                vec2dDirA = vec2dDirB;
                fWakeWidthA = fWakeWidthB;
                fWakeAlphaA = fWakeAlphaB;
            }
        }
        LoopBoats++;
    }

    RenderAndEmptyRenderBuffer();
}

void CWaterLevel::RenderWakeSegment(CVector2D& vecA, CVector2D& vecB, CVector2D& vecC, CVector2D& vecD, float& fWidthA, float& fWidthB, float& fAlphaA, float& fAlphaB,
                                    float& fWakeZ)
{
    float fLocalY, fLocalX, fArg1;
    float TimeAngle = (CTimer::GetTimeInMilliseconds() & 4095) * (6.283f / 4096.0f);
    float fCurrentWakeFractionA, fCurrentWakeFractionB, fCurrentWakeZ;
    CVector2D vecSegA, vecSegB, vecSegC, vecSegD;

    const float fLocalXAdd = 3072.0f;
    const float fLocalYAdd = 3072.0f;

    for (int32 nCurrentSlice = 0; nCurrentSlice < 4; nCurrentSlice++)
    {
        if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - 6 || TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - 4)
        {
            RenderAndEmptyRenderBuffer();
        }

        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(255, 255, 255, (uint8)(fAlphaA * aAlphaFade[nCurrentSlice]));
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(255, 255, 255, (uint8)(fAlphaA * aAlphaFade[nCurrentSlice + 1]));
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(255, 255, 255, (uint8)(fAlphaB * aAlphaFade[nCurrentSlice + 1]));
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(255, 255, 255, (uint8)(fAlphaB * aAlphaFade[nCurrentSlice]));

        fCurrentWakeFractionA = nCurrentSlice * 0.25f;
        fCurrentWakeFractionB = (nCurrentSlice + 1) * 0.25f;

        vecSegA.x = (1.0f - fCurrentWakeFractionA) * vecA.x + fCurrentWakeFractionA * vecB.x;
        vecSegA.y = (1.0f - fCurrentWakeFractionA) * vecA.y + fCurrentWakeFractionA * vecB.y;
        vecSegB.x = (1.0f - fCurrentWakeFractionB) * vecA.x + fCurrentWakeFractionB * vecB.x;
        vecSegB.y = (1.0f - fCurrentWakeFractionB) * vecA.y + fCurrentWakeFractionB * vecB.y;

        vecSegC.x = (1.0f - fCurrentWakeFractionB) * vecD.x + fCurrentWakeFractionB * vecC.x;
        vecSegC.y = (1.0f - fCurrentWakeFractionB) * vecD.y + fCurrentWakeFractionB * vecC.y;
        vecSegD.x = (1.0f - fCurrentWakeFractionA) * vecD.x + fCurrentWakeFractionA * vecC.x;
        vecSegD.y = (1.0f - fCurrentWakeFractionA) * vecD.y + fCurrentWakeFractionA * vecC.y;

        float fTexUA = vecSegA.x * 0.25f + TEXTURE_ADDWAKEU, fTexVA = vecSegA.y * 0.25f + TEXTURE_ADDWAKEV;
        float fTexUB = vecSegB.x * 0.25f + TEXTURE_ADDWAKEU, fTexVB = vecSegB.y * 0.25f + TEXTURE_ADDWAKEV;
        float fTexUC = vecSegC.x * 0.25f + TEXTURE_ADDWAKEU, fTexVC = vecSegC.y * 0.25f + TEXTURE_ADDWAKEV;
        float fTexUD = vecSegD.x * 0.25f + TEXTURE_ADDWAKEU, fTexVD = vecSegD.y * 0.25f + TEXTURE_ADDWAKEV;

        float fMinU = CMaths::Floor(CMaths::Min(fTexUA, CMaths::Min(fTexUB, CMaths::Min(fTexUC, fTexUD))));

        float fMinV = CMaths::Floor(CMaths::Min(fTexVA, CMaths::Min(fTexVB, CMaths::Min(fTexVC, fTexVD))));

        fTexUA -= fMinU;
        fTexVA -= fMinV;
        fTexUB -= fMinU;
        fTexVB -= fMinV;
        fTexUC -= fMinU;
        fTexVC -= fMinV;
        fTexUD -= fMinU;
        fTexVD -= fMinV;

        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(fTexUA);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(fTexVA);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(fTexUB);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(fTexVB);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(fTexUC);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(fTexVC);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(fTexUD);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(fTexVD);

        fLocalX = (vecSegA.x + fLocalXAdd) / 32.0f;
        fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegA.y + fLocalYAdd) / 32.0f;
        fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(vecSegA.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(vecSegA.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(fCurrentWakeZ);

        fLocalX = (vecSegB.x + fLocalXAdd) / 32.0f;
        fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegB.y + fLocalYAdd) / 32.0f;
        fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(vecSegB.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(vecSegB.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(fCurrentWakeZ);

        fLocalX = (vecSegC.x + fLocalXAdd) / 32.0f;
        fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegC.y + fLocalYAdd) / 32.0f;
        fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(vecSegC.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(vecSegC.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(fCurrentWakeZ);

        fLocalX = (vecSegD.x + fLocalXAdd) / 32.0f;
        fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegD.y + fLocalYAdd) / 32.0f;
        fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(vecSegD.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(vecSegD.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(fCurrentWakeZ);

        TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
        TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;

        TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 0;
        TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
        TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

        TempBufferVerticesStored += 4;
        TempBufferIndicesStored += 6;
    }
}

void CWaterLevel::RenderAndEmptyRenderBuffer()
{
    if (TempBufferVerticesStored)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }
    }

    TempBufferVerticesStored = 0;
    TempBufferIndicesStored = 0;
}

bool CWaterLevel::GetGroundLevel(const CVector& pos, float* groundZ, ColData* pColData, float H)
{
    CColPoint TestColPoint;
    CEntity* TestEntity;

    if (CWorld::ProcessVerticalLine(pos + CVector(0.0f, 0.0f, H), -H, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
    {
        *groundZ = TestColPoint.GetPosition().z;

        if (pColData)
        {
            pColData->m_nSurfaceType = TestColPoint.GetSurfaceTypeB();
            pColData->m_nPieceType = TestColPoint.GetPieceTypeB();
        }

        return true;
    }

    return false;
}

bool CWaterLevel::GetWaterDepth(const CVector& pos, float* pWaterDepth, float* pWaterZ, float* pGroundZ)
{
    float waterZ, groundZ;

    if (GetWaterLevelNoWaves(pos.x, pos.y, pos.z, &waterZ, NULL, NULL))
    {
        if (!GetGroundLevel(pos, &groundZ, NULL, 30.0f))
        {
            groundZ = -100.0f;
        }

        if (pWaterDepth)
        {
            *pWaterDepth = waterZ - groundZ;
        }

        if (pWaterZ)
        {
            *pWaterZ = waterZ;
        }

        if (pGroundZ)
        {
            *pGroundZ = groundZ;
        }

        return true;
    }

    return false;
}

void CWaterLevel::SetUpWaterFog(int32 minX, int32 minY, int32 maxX, int32 maxY)
{
    if (!m_bWaterFog)
        return;

    if (gWaterFogIndex >= MAX_WATER_FOG)
        return;

    CVector posPlayer = FindPlayerCoors();

    float z;
    float bigWaves, smallWaves;
    bool ok = GetWaterLevelNoWaves(minX, minY, 0.0f, &z, &bigWaves, &smallWaves);

    if (!ok)
    {
        z = 0.0f;
    }
    else if (bigWaves == 0.0f && smallWaves == 0.0f)
    {
        return;
    }

    int32 case3 = 0;
    int32 case1 = 0;
    int32 case2 = 0;
    if (posPlayer.z < (z + m_fWaterFogHeight))
        case3 = 1;
    if (posPlayer.x >= minX && posPlayer.x <= maxX)
        case1 = 1;
    if (posPlayer.y >= minY && posPlayer.y <= maxY)
        case2 = 1;

    if (case2 + case1 + case3 == 3)
    {
        gbPlayerIsInsideWaterFog = true;
    }

    ms_WaterFog.minX[gWaterFogIndex] = minX;
    ms_WaterFog.minY[gWaterFogIndex] = minY;
    ms_WaterFog.maxX[gWaterFogIndex] = maxX;
    ms_WaterFog.maxY[gWaterFogIndex] = maxY;
    ms_WaterFog.z[gWaterFogIndex] = z;
    gWaterFogIndex++;
}

void CWaterLevel::RenderWaterFog()
{
    CRenderZone zone("CWaterLevel::RenderWaterFog");
    if (!m_bWaterFog || !m_bWaterFogScript)
        return;

    if (CWeather::UnderWaterness >= CPostEffects::GetWaterFXStartUnderWaterness())
    {
        gWaterFogIndex = 0;
        return;
    }

    int32 volumeDensity;

    volumeDensity = CWeather::WaterFogFXControl * m_WaterFogDensity;

    if (volumeDensity == 0)
    {
        gWaterFogIndex = 0;
        return;
    }

    float fNextLayerHeightStep = m_fWaterFogHeight / volumeDensity;

    int32 numWaterFogVolumes = gWaterFogIndex;

    gWaterFogIndex = 0;

    if (gbPlayerIsInsideWaterFog)
    {
        fWaterFogInsideFader += m_fWaterFogInsideFadeSpeed * CTimer::GetTimeStep();
        if (fWaterFogInsideFader > 1.0f)
        {
            fWaterFogInsideFader = 1.0f;
        }
        fWaterFogVolumeLeaveFadeWaitTimer = 40.0f;
    }
    else
    {
        fWaterFogVolumeLeaveFadeWaitTimer -= CTimer::GetTimeStep();
        if (fWaterFogVolumeLeaveFadeWaitTimer <= 0.0f)
        {
            fWaterFogVolumeLeaveFadeWaitTimer = 0.0f;
            fWaterFogInsideFader -= m_fWaterFogInsideFadeSpeed * CTimer::GetTimeStep();
            if (fWaterFogInsideFader < 0.0f)
            {
                fWaterFogInsideFader = 0.0f;
            }
        }
    }

    gbPlayerIsInsideWaterFog = false;

    if (fWaterFogInsideFader > 0.0f)
    {
        int32 waterFogInsideAlpha = m_WaterFogInsideCol.alpha * fWaterFogInsideFader;

        waterFogInsideAlpha = waterFogInsideAlpha * CWeather::WaterFogFXControl;

        CPostEffects::ImmediateModeRenderStatesStore();
        CPostEffects::ImmediateModeRenderStatesSet();

        CPostEffects::DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, m_WaterFogInsideCol.red, m_WaterFogInsideCol.green, m_WaterFogInsideCol.blue,
                               waterFogInsideAlpha, NULL);

        CPostEffects::ImmediateModeRenderStatesReStore();

        if (fWaterFogInsideFader == 1.0f)
            return;
    }

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

    int32 n = 0;
    uint32 transformFlags = rw::im3d::VERTEXXYZ;
    int32 maxVertices = 2046;

    const int32 alpha = m_WaterFogCol.alpha;
    volumeDensity = (1.0f - fWaterFogInsideFader) * volumeDensity;

    for (int32 i = 0; i < numWaterFogVolumes; i++)
    {
        int32 minX = ms_WaterFog.minX[i];
        int32 minY = ms_WaterFog.minY[i];
        int32 maxX = ms_WaterFog.maxX[i];
        int32 maxY = ms_WaterFog.maxY[i];
        float z = ms_WaterFog.z[i];

        float fx[6];
        float fy[6];

        fx[0] = minX;
        fy[0] = minY;

        fx[1] = maxX;
        fy[1] = minY;

        fx[2] = maxX;
        fy[2] = maxY;

        fx[3] = minX;
        fy[3] = minY;

        fx[4] = maxX;
        fy[4] = maxY;

        fx[5] = minX;
        fy[5] = maxY;

        for (int32 d = 0; d < volumeDensity; d++)
        {
            for (int32 i = 0; i < 6; i++)
            {
                TempVertexBuffer.m_3d[n].setX(fx[i]);
                TempVertexBuffer.m_3d[n].setY(fy[i]);
                TempVertexBuffer.m_3d[n].setZ(z);
                TempVertexBuffer.m_3d[n].setColor(m_WaterFogCol.red, m_WaterFogCol.green, m_WaterFogCol.blue, alpha);
                n++;

                if (n == maxVertices)
                {
                    rw::im3d::Transform(TempVertexBuffer.m_3d, maxVertices, NULL, transformFlags);
                    {
                        rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
                        rw::im3d::End();
                    }
                    n = 0;
                }
            }

            z += fNextLayerHeightStep;
        }
    }

    if (n > 0)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, n, NULL, transformFlags);
        {
            rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
            rw::im3d::End();
        }
    }

    CPostEffects::ImmediateModeRenderStatesReStore();
}

void CWaterLevel::HandleBeachToysStuff()
{
    CVector PlayerPos = FindPlayerPed()->GetPosition();

    // unused
    static CVector prevBeachBallCreatedPos = PlayerPos;
}
