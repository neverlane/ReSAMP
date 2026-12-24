#include "../../Collision/SurfaceTable.h"
#include "../../Core/FileMgr.h"
#include "../../ModLoader/DataMerge.h"
#include "../../Renderer/Color.h"
#include "../../Renderer/Pipes/PC_GrassRenderer.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../Streaming/Streaming.h"
#include "PC_PlantsMgr.h"
#include "PlantSurfPropMgr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// the grass models and textures, which CPlantMgr::Initialise loads
static rw::Texture* tex_gras07Si;

static rw::Clump* ReadGrassClump(const char* pPath)
{
    rw::Clump* pClump = NULL;
    rw::Stream* pStream = StreamOpenFileRead(pPath);

    if (pStream && rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
        pClump = rw::Clump::streamRead(pStream);
    if (pStream && !pClump)
        CFileMgr::LogError("dff couldn't be read: %s", pPath);

    StreamClose(pStream);

    return pClump;
}

static rw::Texture* ReadGrassTexture(const char* pName, const char* pMask)
{
    rw::Texture* pTexture = rw::Texture::read(pName, pMask);
    if (pTexture)
    {
        pTexture->setFilter(rw::Texture::LINEAR);
        pTexture->setAddressU(rw::Texture::WRAP);
        pTexture->setAddressV(rw::Texture::WRAP);
    }
    return pTexture;
}

// rw's SetFilterModeOnAtomicsTextures
static void SetFilterModeOnAtomicsTextures(rw::Atomic* pAtomic, rw::Texture::FilterMode filter)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (int32 i = 0; i < pGeometry->matList.numMaterials; i++)
    {
        rw::Texture* pTexture = pGeometry->matList.materials[i]->texture;
        if (pTexture)
            pTexture->setFilter(filter);
    }
}

static void setGrassMaterials(rw::Atomic* pAtomic, rw::RGBA color)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (int32 i = 0; i < pGeometry->matList.numMaterials; i++)
    {
        rw::Material* pMaterial = pGeometry->matList.materials[i];
        pMaterial->color = color;
        pMaterial->setTexture(tex_gras07Si);
    }
}

static rw::Atomic* copyAtomicGeometry(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    if (pGeometry->flags & rw::Geometry::PRELIT)
        return pAtomic;

    int32 numVertices = pGeometry->numVertices;
    int32 numTriangles = pGeometry->numTriangles;
    rw::MorphTarget* pMorphTarget = &pGeometry->morphTargets[0];

    rw::Geometry* pNewGeometry = rw::Geometry::create(numVertices, numTriangles, rw::Geometry::TRISTRIP | rw::Geometry::TEXTURED | rw::Geometry::PRELIT);
    rw::MorphTarget* pNewMorphTarget = &pNewGeometry->morphTargets[0];

    memcpy(pNewMorphTarget->vertices, pMorphTarget->vertices, numVertices * sizeof(rw::V3d));
    memcpy(pNewGeometry->texCoords[0], pGeometry->texCoords[0], numVertices * sizeof(rw::TexCoords));
    memcpy(pNewGeometry->triangles, pGeometry->triangles, numTriangles * sizeof(rw::Triangle));

    for (int32 i = 0; i < numTriangles; i++)
    {
        rw::Material* pMaterial = pGeometry->matList.materials[pGeometry->triangles[i].matId];
        pNewGeometry->triangles[i].matId = GeometryMaterialIndex(pNewGeometry, pMaterial);
    }

    pNewMorphTarget->boundingSphere = pNewMorphTarget->calculateBoundingSphere();

    pNewGeometry->unlock();
    pNewGeometry->flags |= rw::Geometry::POSITIONS;
    pAtomic->setGeometry(pNewGeometry, rw::Atomic::SAMEBOUNDINGSPHERE);
    // the atomic holds its own reference now
    pNewGeometry->destroy();

    return pAtomic;
}

static bool setGeometryPreLitLum(rw::Geometry* pGeometry, rw::RGBA color)
{
    if (!(pGeometry->flags & rw::Geometry::PRELIT))
        return false;

    pGeometry->lock(rw::Geometry::LOCKALL);

    rw::RGBA* pPreLit = pGeometry->colors;
    if (pPreLit)
    {
        int32 numVertices = pGeometry->numVertices;
        for (int32 i = 0; i < numVertices; i++)
            pPreLit[i] = color;
    }

    pGeometry->unlock();

    return true;
}

// the geometry keeps its prelit colours (set to white here) and drops its normals and lighting (flags 0x30)
static bool loadGrassModelSet(rw::Atomic** ppAtomics, const char** ppNames)
{
    char path[128];
    rw::RGBA color = {0, 0, 0, 50};

    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; i++)
    {
        StrPrintf(path, "models\\grass\\%s", ppNames[i]);

        rw::Clump* pClump = ReadGrassClump(path);
        // a missing model fails the load, the original read through the null
        if (!pClump)
            return false;

        rw::Atomic* pAtomic = GetFirstAtomic(pClump);
        if (!pAtomic)
        {
            pClump->destroy();
            return false;
        }

        SetFilterModeOnAtomicsTextures(pAtomic, rw::Texture::MIPLINEAR);
        copyAtomicGeometry(pAtomic);

        rw::Geometry* pGeometry = pAtomic->geometry;
        pGeometry->lock(rw::Geometry::LOCKALL);
        pGeometry->flags = (pGeometry->flags & ~(rw::Geometry::NORMALS | rw::Geometry::LIGHT)) | rw::Geometry::MODULATE;
        pGeometry->unlock();

        setGeometryPreLitLum(pGeometry, CRGBA(255, 255, 255, 255));

        setGrassMaterials(pAtomic, color);

        rw::Atomic* pClone = pAtomic->clone();
        pClump->destroy();

        SetFilterModeOnAtomicsTextures(pClone, rw::Texture::LINEAR);
        pClone->setFrame(rw::Frame::create());

        ppAtomics[i] = pClone;
    }

    return true;
}

CPlantSurfProp* CPlantSurfPropMgr::AllocSurfProperties(uint16 nSurfaceType, bool restartAlloc)
{
    if (restartAlloc)
    {
        m_countSurfPropsAllocated = 0;
        return NULL;
    }

    if (m_countSurfPropsAllocated >= PLANTSURFPROP_MAX_PROPS)
    {
        return NULL;
    }

    CPlantSurfProp* pSurfProp = &m_SurfPropTab[m_countSurfPropsAllocated];
    m_countSurfPropsAllocated++;

    m_SurfPropPtrTab[nSurfaceType] = pSurfProp;

    return pSurfProp;
}

// reads data\plants.dat: one surface's plant per line, as 18 fields
bool CPlantSurfPropMgr::LoadPlantsDat(const char* pFilename)
{
    char gamePath[64];
    snprintf(gamePath, sizeof(gamePath), "DATA\\%s", pFilename);
    FILE* fd = CFileMgr::OpenFile(CModData::GetPath(gamePath), "r");

    // a missing file fails the load, the original read from it anyway
    if (!fd)
        return false;

    bool bLoaded = true;
    char* pLine;
    while ((pLine = CFileMgr::LoadLine(fd)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        // empty lines are skipped, the original parsed them as a surface name
        if (pLine[0] == ';' || pLine[0] == '\0')
            continue;

        uint32 field = 0;
        char delimiters[] = " \t";
        char* pToken = strtok(pLine, delimiters);
        CPlantSurfProp* pSurfProp = NULL;
        CPlantSurfPropPlantData* pPlantData = NULL;
        do
        {
            switch (field)
            {
                case 0:
                {
                    uint16 nSurfaceType = g_surfaceInfos.GetSurfaceIdFromName(pToken);
                    if (nSurfaceType == 0)
                    {
                        bLoaded = false;
                        break;
                    }

                    pSurfProp = GetSurfProperties(nSurfaceType);
                    if (pSurfProp == NULL)
                    {
                        pSurfProp = AllocSurfProperties(nSurfaceType, false);
                        if (pSurfProp == NULL)
                            bLoaded = false;
                    }
                    break;
                }
                case 1:
                {
                    uint16 nPlant = atoi(pToken);
                    if (nPlant > 2)
                        nPlant = 0;
                    pPlantData = &pSurfProp->m_PlantData[nPlant];
                    break;
                }
                case 2:
                    pSurfProp->m_nPlantSlotID = atoi(pToken);
                    break;
                case 3:
                    pPlantData->m_nModelID = atoi(pToken);
                    break;
                case 4:
                    pPlantData->m_nTextureID = atoi(pToken);
                    break;
                case 5:
                    pPlantData->m_rgbaColor.red = atoi(pToken);
                    break;
                case 6:
                    pPlantData->m_rgbaColor.green = atoi(pToken);
                    break;
                case 7:
                    pPlantData->m_rgbaColor.blue = atoi(pToken);
                    break;
                case 8:
                    pPlantData->m_nIntensity = atoi(pToken);
                    break;
                case 9:
                    pPlantData->m_nIntensityVar = atoi(pToken);
                    break;
                case 10:
                    pPlantData->m_rgbaColor.alpha = atoi(pToken);
                    break;
                case 11:
                    pPlantData->m_fScaleXY = atof(pToken);
                    break;
                case 12:
                    pPlantData->m_fScaleZ = atof(pToken);
                    break;
                case 13:
                    pPlantData->m_fScaleVarXY = atof(pToken);
                    break;
                case 14:
                    pPlantData->m_fScaleVarZ = atof(pToken);
                    break;
                case 15:
                    pPlantData->m_fWindBendScale = atof(pToken);
                    break;
                case 16:
                    pPlantData->m_fWindBendVar = atof(pToken);
                    break;
                case 17:
                    pPlantData->m_fDensity = atof(pToken);
                    break;
            }

            if (!bLoaded)
                break;

            pToken = strtok(NULL, delimiters);
            field++;
        }
        while (pToken);

        if (!bLoaded || field < NUM_PLANT_CONFIG_FIELDS)
        {
            bLoaded = false;
            break;
        }
    }

    // the file is closed on a failed load too
    CFileMgr::CloseFile(fd);
    return bLoaded;
}

bool CPlantSurfPropMgr::Initialise()
{
    AllocSurfProperties(0, true);

    for (int32 i = 0; i < PLANTSURFPROP_NUM_SURFACE_TYPES; i++)
        m_SurfPropPtrTab[i] = NULL;

    for (int32 i = 0; i < PLANTSURFPROP_MAX_PROPS; i++)
    {
        CPlantSurfProp* pSurfProp = &m_SurfPropTab[i];

        pSurfProp->m_nPlantSlotID = 0;

        for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
        {
            pSurfProp->m_PlantData[n].m_nModelID = 0xFFFF;

            pSurfProp->m_PlantData[n].m_nTextureID = 0;
            pSurfProp->m_PlantData[n].m_rgbaColor = CRGBA(255, 255, 255, 255);

            pSurfProp->m_PlantData[n].m_nIntensity = 255;
            pSurfProp->m_PlantData[n].m_nIntensityVar = 0;

            pSurfProp->m_PlantData[n].m_fScaleXY = 1.0f;
            pSurfProp->m_PlantData[n].m_fScaleZ = 1.0f;

            pSurfProp->m_PlantData[n].m_fScaleVarXY = 0.0f;
            pSurfProp->m_PlantData[n].m_fScaleVarZ = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendScale = 0.0f;
            pSurfProp->m_PlantData[n].m_fWindBendVar = 0.0f;
            pSurfProp->m_PlantData[n].m_fDensity = 0.0f;
        }
    }

    return LoadPlantsDat("PLANTS.DAT");
}

bool CPlantMgr::ReloadConfig()
{
    if (!CPlantSurfPropMgr::Initialise())
        return false;

    for (int32 i = 0; i < NUM_PLANT_SLOTS; i++)
        m_CloseLocTriListHead[i] = NULL;

    m_UnusedLocTriListHead = &m_LocTrisTab[0];

    for (int32 i = 0; i < MAX_NUM_PLANT_LOCTRIS; i++)
    {
        CPlantLocTri* pLocTri = &m_LocTrisTab[i];

        pLocTri->m_V1 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_V2 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_V3 = CVector(0.0f, 0.0f, 0.0f);
        pLocTri->m_Center = CVector(0.0f, 0.0f, 0.0f);

        pLocTri->m_nSurfaceType = 0;
        for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
            pLocTri->m_nMaxNumPlants[n] = 0;

        if (i == 0)
            m_LocTrisTab[i].m_pPrevTri = NULL;
        else
            m_LocTrisTab[i].m_pPrevTri = &m_LocTrisTab[i - 1];

        if (i == MAX_NUM_PLANT_LOCTRIS - 1)
            m_LocTrisTab[i].m_pNextTri = NULL;
        else
            m_LocTrisTab[i].m_pNextTri = &m_LocTrisTab[i + 1];
    }

    m_CloseColEntListHead = NULL;
    m_UnusedColEntListHead = &m_ColEntCacheTab[0];

    for (int32 i = 0; i < MAX_NUM_PLANT_COLENTRIES; i++)
    {
        CPlantColEntEntry* pEntry = &m_ColEntCacheTab[i];

        pEntry->m_pEntity = NULL;
        pEntry->m_LocTriArray = NULL;
        pEntry->m_nNumTris = 0;

        if (i == 0)
            m_ColEntCacheTab[i].m_pPrevEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pPrevEntry = &m_ColEntCacheTab[i - 1];

        if (i == MAX_NUM_PLANT_COLENTRIES - 1)
            m_ColEntCacheTab[i].m_pNextEntry = NULL;
        else
            m_ColEntCacheTab[i].m_pNextEntry = &m_ColEntCacheTab[i + 1];
    }

    return true;
}

bool CPlantMgr::Initialise()
{
    if (!ReloadConfig())
        return false;

    CStreaming::MakeSpaceFor(0x8800);
    CTxdStore::PushCurrentTxd();

    int32 txdSlot = CTxdStore::FindTxdSlot("grass_pc");
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot("grass_pc");

    CTxdStore::LoadTxd(txdSlot, "models\\grass\\plant1.txd");
    CTxdStore::AddRef(txdSlot);
    CTxdStore::SetCurrentTxd(txdSlot);

    PC_PlantTextureTab0[0] = ReadGrassTexture("txgrass0_0", NULL);
    PC_PlantTextureTab0[1] = ReadGrassTexture("txgrass0_1", NULL);
    PC_PlantTextureTab0[2] = ReadGrassTexture("txgrass0_2", NULL);
    PC_PlantTextureTab0[3] = ReadGrassTexture("txgrass0_3", NULL);
    PC_PlantTextureTab1[0] = ReadGrassTexture("txgrass1_0", NULL);
    PC_PlantTextureTab1[1] = ReadGrassTexture("txgrass1_1", NULL);
    PC_PlantTextureTab1[2] = ReadGrassTexture("txgrass1_2", NULL);
    PC_PlantTextureTab1[3] = ReadGrassTexture("txgrass1_3", NULL);
    tex_gras07Si = ReadGrassTexture("gras07Si", NULL);

    CTxdStore::PopCurrentTxd();

    PC_PlantSlotTextureTab[0] = PC_PlantTextureTab0;
    PC_PlantSlotTextureTab[1] = PC_PlantTextureTab1;
    PC_PlantSlotTextureTab[2] = PC_PlantTextureTab0;
    PC_PlantSlotTextureTab[3] = PC_PlantTextureTab1;

    const char* grass0[NUM_PLANT_MODELS_PER_SET] = {"grass0_1.dff", "grass0_2.dff", "grass0_3.dff", "grass0_4.dff"};
    if (!loadGrassModelSet(PC_PlantModelsTab0, grass0))
        return false;

    const char* grass1[NUM_PLANT_MODELS_PER_SET] = {"grass1_1.dff", "grass1_2.dff", "grass1_3.dff", "grass1_4.dff"};
    if (!loadGrassModelSet(PC_PlantModelsTab1, grass1))
        return false;

    PC_PlantModelSlotTab[0] = PC_PlantModelsTab0;
    PC_PlantModelSlotTab[1] = PC_PlantModelsTab1;
    PC_PlantModelSlotTab[2] = PC_PlantModelsTab0;
    PC_PlantModelSlotTab[3] = PC_PlantModelsTab1;

    CGrassRenderer::SetPlantModelsTab(0, PC_PlantModelSlotTab[0]);
    CGrassRenderer::SetPlantModelsTab(1, PC_PlantModelSlotTab[0]);
    CGrassRenderer::SetPlantModelsTab(2, PC_PlantModelSlotTab[0]);
    CGrassRenderer::SetPlantModelsTab(3, PC_PlantModelSlotTab[0]);
    CGrassRenderer::SetCloseFarAlphaDist(GRASS_CLOSE_ALPHA_DIST, GRASS_FAR_ALPHA_DIST);

    return true;
}
