#include "PC_PlantsMgr.h"

#include "../../Collision/ColBox.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/ColTriangle.h"
#include "../../Collision/Collision.h"
#include "../../Collision/SurfaceTable.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Renderer/Pipes/CustomBuildingDNPipeline.h"
#include "../../Renderer/Pipes/PC_GrassRenderer.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/World/Effects/Fx.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Entity/Placeable.h"
#include "../Sector.h"
#include "../Weather/TimeCycle.h"
#include "../Weather/Weather.h"
#include "../World.h"
#include "PlantSurfPropMgr.h"

#include <tracy/Tracy.hpp>

uint16 CPlantMgr::m_scanCode = 0;
CRGBA CPlantMgr::m_AmbientColor(255, 255, 255, 255);
CPlantLocTri* CPlantMgr::m_UnusedLocTriListHead = NULL;
CPlantLocTri* CPlantMgr::m_CloseLocTriListHead[NUM_PLANT_SLOTS] = {NULL};
CPlantLocTri CPlantMgr::m_LocTrisTab[MAX_NUM_PLANT_LOCTRIS];
CPlantColEntEntry* CPlantMgr::m_UnusedColEntListHead = NULL;
CPlantColEntEntry* CPlantMgr::m_CloseColEntListHead = NULL;
CPlantColEntEntry CPlantMgr::m_ColEntCacheTab[MAX_NUM_PLANT_COLENTRIES];
rw::Texture* CPlantMgr::PC_PlantTextureTab0[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
rw::Texture* CPlantMgr::PC_PlantTextureTab1[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
rw::Texture* CPlantMgr::PC_PlantTextureTab2[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
rw::Texture* CPlantMgr::PC_PlantTextureTab3[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
rw::Texture** CPlantMgr::PC_PlantSlotTextureTab[NUM_PLANT_SLOTS] = {NULL};
rw::Atomic* CPlantMgr::PC_PlantModelsTab0[NUM_PLANT_MODELS_PER_SET] = {NULL};
rw::Atomic* CPlantMgr::PC_PlantModelsTab1[NUM_PLANT_MODELS_PER_SET] = {NULL};
rw::Atomic* CPlantMgr::PC_PlantModelsTab2[NUM_PLANT_MODELS_PER_SET] = {NULL};
rw::Atomic* CPlantMgr::PC_PlantModelsTab3[NUM_PLANT_MODELS_PER_SET] = {NULL};
rw::Atomic** CPlantMgr::PC_PlantModelSlotTab[NUM_PLANT_SLOTS] = {NULL};

// SAFE_DESTROY_ATOMIC and SAFE_DESTROY_TEXTURE
static void SafeDestroyAtomic(rw::Atomic*& pAtomic)
{
    if (pAtomic)
    {
        rw::Frame* pFrame = pAtomic->getFrame();
        if (pFrame)
        {
            pAtomic->setFrame(NULL);
            pFrame->destroy();
        }
        pAtomic->destroy();
        pAtomic = NULL;
    }
}

static void SafeDestroyTexture(rw::Texture*& pTexture)
{
    if (pTexture)
    {
        pTexture->destroy();
        pTexture = NULL;
    }
}

CPlantMgr::CPlantMgr() {}

CPlantMgr::~CPlantMgr() {}

void CPlantMgr::Shutdown()
{
    {
        CPlantColEntEntry* pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry* pNextEntry = pEntry->m_pNextEntry;
            pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }

    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; i++)
    {
        SafeDestroyAtomic(PC_PlantModelsTab0[i]);
        SafeDestroyAtomic(PC_PlantModelsTab1[i]);
        SafeDestroyAtomic(PC_PlantModelsTab2[i]);
        SafeDestroyAtomic(PC_PlantModelsTab3[i]);
    }

    for (int32 i = 0; i < NUM_PLANT_TEXTURES_PER_SET; i++)
    {
        SafeDestroyTexture(PC_PlantTextureTab0[i]);
        SafeDestroyTexture(PC_PlantTextureTab1[i]);
        SafeDestroyTexture(PC_PlantTextureTab2[i]);
        SafeDestroyTexture(PC_PlantTextureTab3[i]);
    }

    int32 grassTxdId = CTxdStore::FindTxdSlot("grass_pc");
    if (grassTxdId != -1)
        CTxdStore::RemoveTxdSlot(grassTxdId);
}

bool CPlantMgr::Update(const CVector& cameraPos)
{
    // the grass is an extra setting, off by default
    if (!CExtraSettings::Get(EXTRA_SETTING_GRASS))
        return true;
    ZoneScopedN("PlantMgrUpdate");

    static uint8 nUpdateEntCache = 0;
    static uint8 nLocTriSkipCounter = 0;
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    CGrassRenderer::SetGlobalCameraPos(cameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    CGrassRenderer::SetGlobalWindBending(bending);

    nUpdateEntCache++;
    if ((nUpdateEntCache & 31) == 0)
        _ColEntityCache_Update(cameraPos, false);
    else
        _ColEntityCache_Update(cameraPos, true);
    const int32 iTriProcessSkipMask = nLocTriSkipCounter++ & PLANTMGR_TRI_SKIP_MASK;
    _UpdateLocTris(cameraPos, iTriProcessSkipMask);

    return true;
}

void CPlantMgr::UpdateAmbientColor()
{
    CVector vecAmbientColor;

    vecAmbientColor.x = CTimeCycle::GetAmbientRed();
    vecAmbientColor.y = CTimeCycle::GetAmbientGreen();
    vecAmbientColor.z = CTimeCycle::GetAmbientBlue();
    vecAmbientColor *= 2.5f;

    uint16 ambientColorRed = (uint16)(vecAmbientColor.x * 255.0f) + 64;
    uint16 ambientColorGreen = (uint16)(vecAmbientColor.y * 255.0f) + 64;
    uint16 ambientColorBlue = (uint16)(vecAmbientColor.z * 255.0f) + 64;

    if (ambientColorRed > 255)
        ambientColorRed = 255;
    if (ambientColorGreen > 255)
        ambientColorGreen = 255;
    if (ambientColorBlue > 255)
        ambientColorBlue = 255;

    m_AmbientColor.red = ambientColorRed;
    m_AmbientColor.green = ambientColorGreen;
    m_AmbientColor.blue = ambientColorBlue;
}

float CPlantMgr::CalculateWindBending()
{
    static uint32 RandomSeed = CGeneral::GetRandomNumber();
    float bending = 0.0f;

    if (CWeather::Wind < 0.5f)
    {
        if (CWeather::Wind < 0.2f)
            bending = 0.005f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
        else
            bending = 0.008f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
    }
    else
    {
        uint32 TabelEntry65536 = ((CTimer::GetTimeInMilliseconds() * 8 + RandomSeed) & 0xFFFF);
        uint32 TabelEntry16 = (TabelEntry65536 >> 12) & 15;
        float Inter = (TabelEntry65536 & 4095) / 4096.0f;
        float WindValue = 1.0f + (1.0f - Inter) * WindTabel[TabelEntry16] + Inter * WindTabel[(TabelEntry16 + 1) & 15];
        bending = WindValue * 0.015f * CWeather::Wind;
    }

    return bending;
}

static bool _IsLocTriVisible(CPlantLocTri* pLocTri)
{
    // the camera's test, then the mirror's when one is active
    return TheCamera.IsSphereVisible(pLocTri->m_Center, pLocTri->m_SphereRadius);
}

void CPlantMgr::Render()
{
    if (g_fx.GetFxQuality() == FX_QUALITY_LOW || !CExtraSettings::Get(EXTRA_SETTING_GRASS))
        return;
    CRenderZone zone("PlantMgrRender");

    // the alpha test is put back as it was, not left at greater-equal 0
    const uint32 alphaFunc = rw::GetRenderState(rw::ALPHATESTFUNC);
    const uint32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);

    // the dual pass splits only with the depth write on
    rw::SetRenderState(rw::ZWRITEENABLE, rw::GetRenderState(rw::GSALPHATEST));
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAALWAYS);

    const float balance = CCustomBuildingDNPipeline::GetDNBalanceParam();

    for (int32 slot = 0; slot < NUM_PLANT_SLOTS; slot++)
    {
        rw::Texture** ppTextures = PC_PlantSlotTextureTab[slot];
        CPlantLocTri* pLocTri = m_CloseLocTriListHead[slot];
        int32 ePlantModelSet = PPPLANTBUF_MODEL_SET0;

        switch (slot)
        {
            case 0:
                ePlantModelSet = PPPLANTBUF_MODEL_SET0;
                break;
            case 1:
                ePlantModelSet = PPPLANTBUF_MODEL_SET1;
                break;
            case 2:
                ePlantModelSet = PPPLANTBUF_MODEL_SET2;
                break;
            case 3:
                ePlantModelSet = PPPLANTBUF_MODEL_SET3;
                break;
        }

        while (pLocTri)
        {
            // optimisation: the visibility test once a triangle, not once a plant type
            if (_IsLocTriVisible(pLocTri))
            {
                CPlantSurfProp* pSurfProp = CPlantSurfPropMgr::GetSurfProperties(pLocTri->m_nSurfaceType);

                for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
                {
                    CPlantSurfPropPlantData* pPlantData = &pSurfProp->m_PlantData[n];

                    if (pPlantData->m_nModelID != 0xFFFF)
                    {
                        PPTriPlant plant;

                        plant.V1 = pLocTri->m_V1;
                        plant.V2 = pLocTri->m_V2;
                        plant.V3 = pLocTri->m_V3;
                        plant.center = pLocTri->m_Center;
                        plant.model_id = pPlantData->m_nModelID;
                        plant.num_plants = (pLocTri->m_nMaxNumPlants[n] + 8) & 0xFFF8;
                        plant.scale.x = pPlantData->m_fScaleXY;
                        plant.scale.y = pPlantData->m_fScaleZ;
                        plant.texture_ptr = ppTextures[pPlantData->m_nTextureID];
                        plant.color = pPlantData->m_rgbaColor;

                        float lightDay = (pLocTri->m_nLighting & 0xF) / 30.0f;
                        float lightNight = (pLocTri->m_nLighting >> 4) / 30.0f;
                        uint8 light = lightDay * (1.0f - balance) * 255.0f + lightNight * balance * 255.0f;
                        plant.color.red = (uint32)plant.color.red * light >> 8;
                        plant.color.green = (uint32)plant.color.green * light >> 8;
                        plant.color.blue = (uint32)plant.color.blue * light >> 8;

                        plant.intensity = pPlantData->m_nIntensity;
                        plant.intensity_var = pPlantData->m_nIntensityVar;
                        plant.seed = pLocTri->m_Seed[n];
                        plant.scale_var_xy = pPlantData->m_fScaleVarXY;
                        plant.scale_var_z = pPlantData->m_fScaleVarZ;
                        plant.wind_bend_scale = pPlantData->m_fWindBendScale;
                        plant.wind_bend_var = pPlantData->m_fWindBendVar;

                        CGrassRenderer::AddTriPlant(&plant, ePlantModelSet);
                    }
                }
            }

            pLocTri = pLocTri->m_pNextTri;
        }

        CGrassRenderer::FlushTriPlantBuffer();
    }

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ALPHATESTFUNC, alphaFunc);
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
}

static float _CalcDistanceSqrToEntity(CEntity* pEntity, const CVector& pos)
{
    CColModel* pColModel = &pEntity->GetColModel();
    CVector vecSphereCenter;

    pEntity->TransformIntoWorldSpace(vecSphereCenter, pColModel->GetBoundOffset());

    CVector distVec = pos - vecSphereCenter;

    const float colRadius = pColModel->GetBoundRadius();
    float colDist = distVec.Magnitude();

    if (colDist > colRadius)
        colDist -= colRadius;

    const float colDistSqr = colDist * colDist;

    return colDistSqr;
}

bool CPlantMgr::_ColEntityCache_Update(const CVector& camPos, bool bQuickUpdate)
{
    if (bQuickUpdate)
    {
        CPlantColEntEntry* pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry* pNextEntry = pEntry->m_pNextEntry;
            if (!pEntry->m_pEntity)
                pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }
    else
    {
        {
            CPlantColEntEntry* pEntry = m_CloseColEntListHead;
            while (pEntry)
            {
                CPlantColEntEntry* pNextEntry = pEntry->m_pNextEntry;
                if (pEntry->m_pEntity)
                {
                    const float distSqr = _CalcDistanceSqrToEntity(pEntry->m_pEntity, camPos);
                    if (distSqr > PLANTMGR_COLENTITY_RANGE_SQR || !pEntry->m_pEntity->IsInCurrentArea())
                        pEntry->ReleaseEntry();
                }
                else
                {
                    pEntry->ReleaseEntry();
                }
                pEntry = pNextEntry;
            }
        }

        if (!m_UnusedColEntListHead)
            return true;

        {
            const CVector vecCentre = camPos;
            const float Left = vecCentre.x - PLANTMGR_COLENTITY_RANGE;
            const float Bottom = vecCentre.y - PLANTMGR_COLENTITY_RANGE;
            const float Right = vecCentre.x + PLANTMGR_COLENTITY_RANGE;
            const float Top = vecCentre.y + PLANTMGR_COLENTITY_RANGE;

            const int32 nLeft = MAX((int32)SECTOR_FROM_COORD(Left), 0);
            const int32 nBottom = MAX((int32)SECTOR_FROM_COORD(Bottom), 0);
            const int32 nRight = MIN((int32)SECTOR_FROM_COORD(Right), NUM_SECTORS_X - 1);
            const int32 nTop = MIN((int32)SECTOR_FROM_COORD(Top), NUM_SECTORS_Y - 1);

            CWorld::AdvanceCurrentScanCode();

            for (int32 Y = nBottom; Y <= nTop; Y++)
            {
                for (int32 X = nLeft; X <= nRight; X++)
                {
                    CSector& Sector = CWorld::GetSector(X, Y);
                    CPtrNode* pNode = Sector.GetOverlapBuildingPtrList().GetHeadPtr();

                    while (pNode)
                    {
                        CEntity* pEntity = (CEntity*)pNode->GetPtr();
                        pNode = pNode->GetNextPtr();

                        if (pEntity->m_nFlags.bIsProcObject)
                            continue;

                        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                        {
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                            if (!pEntity->IsInCurrentArea())
                                continue;

                            CBaseModelInfo* pBaseModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());

                            CAtomicModelInfo* pAtomicModelInfo;
                            if (pBaseModelInfo->GetModelType() == MI_TYPE_ATOMIC)
                                pAtomicModelInfo = (CAtomicModelInfo*)pBaseModelInfo;
                            else
                                pAtomicModelInfo = NULL;

                            if (pAtomicModelInfo && pAtomicModelInfo->GetIsPlantFriendly())
                            {
                                CPlantColEntEntry* pEntry = _ColEntityCache_FindInCache(pEntity);
                                if (!pEntry)
                                {
                                    const float distSqr = _CalcDistanceSqrToEntity(pEntity, camPos);
                                    if (distSqr <= PLANTMGR_COLENTITY_RANGE_SQR)
                                    {
                                        _ColEntityCache_Add(pEntity, false);
                                        if (!m_UnusedColEntListHead)
                                            return false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

CPlantColEntEntry* CPlantMgr::_ColEntityCache_FindInCache(CEntity* pEntity)
{
    for (CPlantColEntEntry* pEntry = m_CloseColEntListHead; pEntry; pEntry = pEntry->m_pNextEntry)
    {
        if (pEntry->m_pEntity == pEntity)
            return pEntry;
    }

    return NULL;
}

CPlantColEntEntry* CPlantMgr::_ColEntityCache_Add(CEntity* pEntity, bool bCheckCacheFirst)
{
    CPlantColEntEntry* pEntry;

    if (bCheckCacheFirst)
    {
        pEntry = _ColEntityCache_FindInCache(pEntity);
        if (pEntry)
            return pEntry;
    }

    if (m_UnusedColEntListHead)
    {
        pEntry = m_UnusedColEntListHead;
        if (pEntry->AddEntry(pEntity))
            return pEntry;
    }

    return NULL;
}

bool CPlantMgr::_ProcessEntryCollisionDataSections(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask)
{
    CEntity* pEntity = pEntry->m_pEntity;
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();

    if (!pColData)
        return false;

    const int32 numEntryColTris = pEntry->m_nNumTris;
    if (pColData->m_nNoOfTriangles != numEntryColTris)
        return false;

    _ProcessEntryCollisionDataSections_RemoveLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);

    if (pColData->m_useColModelSections)
    {
        const int32 numSections = pColData->GetNoOfColModelSections();
        for (int32 i = 0; i < numSections; i++)
        {
            const CColModelSection& section = pColData->GetColModelSection(i);
            CVector bb[2] = {section.bb.m_vecMin, section.bb.m_vecMax};
            CVector tBB[2];

            TransformPoints(tBB, 2, pEntity->GetMatrix(), bb);

            CSphere rangeCamSphere;
            CBox sectionBBox;
            sectionBBox.Set(tBB[0], tBB[1]);
            sectionBBox.Recalc();
            rangeCamSphere.Set(PLANTMGR_LOCTRI_RANGE, camPos);

            if (CCollision::TestSphereBox(rangeCamSphere, sectionBBox))
                _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, section.startIndex, section.endIndex);
        }
    }
    else
    {
        _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);
    }

    return true;
}

void CPlantMgr::_ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex)
{
    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
                continue;
        }

        CPlantLocTri* pLocTri = pEntry->m_LocTriArray[i];
        if (pLocTri)
        {
            const CVector colDistV1 = camPos - pLocTri->m_V1;
            const CVector colDistV2 = camPos - pLocTri->m_V2;
            const CVector colDistV3 = camPos - pLocTri->m_V3;
            const CVector colDistV4 = camPos - pLocTri->m_Center;

            const float colDistSqr1 = colDistV1.MagnitudeSqr();
            const float colDistSqr2 = colDistV2.MagnitudeSqr();
            const float colDistSqr3 = colDistV3.MagnitudeSqr();
            const float colDistSqr4 = colDistV4.MagnitudeSqr();

            const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
            const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
            const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

            const float colDistSqr5 = colDistMV12.MagnitudeSqr();
            const float colDistSqr6 = colDistMV23.MagnitudeSqr();
            const float colDistSqr7 = colDistMV31.MagnitudeSqr();

            if (colDistSqr1 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr2 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr3 >= PLANTMGR_LOCTRI_RANGE_SQR &&
                colDistSqr4 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr5 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr6 >= PLANTMGR_LOCTRI_RANGE_SQR &&
                colDistSqr7 >= PLANTMGR_LOCTRI_RANGE_SQR)
            {
                pLocTri->Release();
                pEntry->m_LocTriArray[i] = NULL;
            }
        }
    }
}

void CPlantMgr::_ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry* pEntry, const CVector& camPos, int32 iTriProcessSkipMask, int32 colStartIndex, int32 colEndIndex)
{
    CEntity* pEntity = pEntry->m_pEntity;
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
                continue;
        }

        if (pEntry->m_LocTriArray[i])
            continue;

        if (!m_UnusedLocTriListHead)
            continue;

        CColTriangle* pColTri = &pColData->m_pTriangleArray[i];

        // sa-mp: only the plant surfaces, the procedural objects' ones are cut
        if (!g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType))
            continue;

        CVector v[3];
        CVector tv[3];

        pColData->GetTrianglePoint(v[0], pColTri->m_nIndex1);
        pColData->GetTrianglePoint(v[1], pColTri->m_nIndex2);
        pColData->GetTrianglePoint(v[2], pColTri->m_nIndex3);

        TransformPoints(tv, 3, pEntity->GetMatrix(), v);

        CVector colCenter = (tv[0] + tv[1] + tv[2]) * (1.0f / 3.0f);

        CVector colDistV1 = camPos - tv[0];
        CVector colDistV2 = camPos - tv[1];
        CVector colDistV3 = camPos - tv[2];
        CVector colDistV4 = camPos - colCenter;

        const float colDistSqr1 = colDistV1.MagnitudeSqr();
        const float colDistSqr2 = colDistV2.MagnitudeSqr();
        const float colDistSqr3 = colDistV3.MagnitudeSqr();
        const float colDistSqr4 = colDistV4.MagnitudeSqr();

        const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
        const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
        const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

        const float colDistSqr5 = colDistMV12.MagnitudeSqr();
        const float colDistSqr6 = colDistMV23.MagnitudeSqr();
        const float colDistSqr7 = colDistMV31.MagnitudeSqr();

        if (colDistSqr1 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr2 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr3 < PLANTMGR_LOCTRI_RANGE_SQR ||
            colDistSqr4 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr5 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr6 < PLANTMGR_LOCTRI_RANGE_SQR ||
            colDistSqr7 < PLANTMGR_LOCTRI_RANGE_SQR)
        {
            CPlantLocTri* pLocTri = m_UnusedLocTriListHead;
            if (pLocTri->Add(tv[0], tv[1], tv[2], pColTri->m_nSurfaceType, pColTri->m_nLighting))
                pEntry->m_LocTriArray[i] = pLocTri;
        }
    }
}

bool CPlantMgr::_UpdateLocTris(const CVector& camPos, int32 iTriProcessSkipMask)
{
    CPlantColEntEntry* pEntry = m_CloseColEntListHead;

    while (pEntry)
    {
        _ProcessEntryCollisionDataSections(pEntry, camPos, iTriProcessSkipMask);
        pEntry = pEntry->m_pNextEntry;
    }

    return true;
}

CPlantLocTri* CPlantMgr::MoveLocTriToList(CPlantLocTri** ppCurrentList, CPlantLocTri** ppNewList, CPlantLocTri* pTri)
{
    if (!pTri->m_pPrevTri)
    {
        *ppCurrentList = pTri->m_pNextTri;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevTri = NULL;
    }
    else if (!pTri->m_pNextTri)
    {
        pTri->m_pPrevTri->m_pNextTri = NULL;
    }
    else
    {
        pTri->m_pNextTri->m_pPrevTri = pTri->m_pPrevTri;
        pTri->m_pPrevTri->m_pNextTri = pTri->m_pNextTri;
    }

    pTri->m_pNextTri = *ppNewList;
    pTri->m_pPrevTri = NULL;
    *ppNewList = pTri;

    if (pTri->m_pNextTri)
        pTri->m_pNextTri->m_pPrevTri = pTri;

    return pTri;
}

CPlantColEntEntry* CPlantMgr::MoveColEntToList(CPlantColEntEntry** ppCurrentList, CPlantColEntEntry** ppNewList, CPlantColEntEntry* pEntry)
{
    if (!pEntry->m_pPrevEntry)
    {
        *ppCurrentList = pEntry->m_pNextEntry;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevEntry = NULL;
    }
    else if (!pEntry->m_pNextEntry)
    {
        pEntry->m_pPrevEntry->m_pNextEntry = NULL;
    }
    else
    {
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry->m_pPrevEntry;
        pEntry->m_pPrevEntry->m_pNextEntry = pEntry->m_pNextEntry;
    }

    pEntry->m_pNextEntry = *ppNewList;
    pEntry->m_pPrevEntry = NULL;
    *ppNewList = pEntry;

    if (pEntry->m_pNextEntry)
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry;

    return pEntry;
}

bool CPlantMgr::SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo* pModelInfo)
{
    CColModel* pColModel = &pModelInfo->GetColModel();

    pModelInfo->SetIsPlantFriendly(false);

    CCollisionData* pColData = pColModel->GetCollisionData();
    if (!pColData)
        return false;

    const int32 count = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < count; i++)
    {
        CColTriangle* pColTri = &pColData->m_pTriangleArray[i];

        // sa-mp: only the plant surfaces, the procedural objects' ones are cut
        if (g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }
    }

    return false;
}

static float _CalcLocTriArea(CPlantLocTri* pLocTri)
{
    const CVector V1 = pLocTri->m_V2 - pLocTri->m_V1;
    const CVector V2 = pLocTri->m_V3 - pLocTri->m_V1;
    const CVector c = CrossProduct(V1, V2);
    const float area2 = c.Magnitude();
    return area2 * 0.5f;
}

CPlantLocTri* CPlantLocTri::Add(const rw::V3d& v1, const rw::V3d& v2, const rw::V3d& v3, uint8 nSurfaceType, uint8 nLighting)
{
    CPlantSurfProp* pSurfProp = CPlantSurfPropMgr::GetSurfProperties(nSurfaceType);

    // a plant surface plants.dat has no line for gets no plants (the original read through the null)
    if (!pSurfProp)
        return NULL;

    m_V1 = v1;
    m_V2 = v2;
    m_V3 = v3;
    m_nSurfaceType = nSurfaceType;
    m_nLighting = nLighting;

    const float _1_3 = 1.0f / 3.0f;
    m_Center = CVector(v1) + CVector(v2) + CVector(v3);
    m_Center *= _1_3;

    CVector vecSphRadius = m_Center - m_V1;
    m_SphereRadius = vecSphRadius.Magnitude() * 1.75f;

    const float triArea = _CalcLocTriArea(this);

    const uint16 maxNumPlants0 = triArea * pSurfProp->m_PlantData[0].m_fDensity;
    const uint16 maxNumPlants1 = triArea * pSurfProp->m_PlantData[1].m_fDensity;
    const uint16 maxNumPlants2 = triArea * pSurfProp->m_PlantData[2].m_fDensity;

    if (maxNumPlants0 + maxNumPlants1 + maxNumPlants2 > 0)
    {
        m_Seed[0] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        m_Seed[1] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        m_Seed[2] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

        m_nMaxNumPlants[0] = maxNumPlants0;
        m_nMaxNumPlants[1] = maxNumPlants1;
        m_nMaxNumPlants[2] = maxNumPlants2;

        const uint32 slotID = pSurfProp->m_nPlantSlotID;
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[slotID], this);
        return this;
    }

    return NULL;
}

void CPlantLocTri::Release()
{
    for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
        m_nMaxNumPlants[n] = 0;

    CPlantSurfProp* pSurfProp = CPlantSurfPropMgr::GetSurfProperties(m_nSurfaceType);
    const uint32 slotID = pSurfProp->m_nPlantSlotID;
    CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[slotID], &CPlantMgr::m_UnusedLocTriListHead, this);
    m_nSurfaceType = 0xFF;
}

CPlantColEntEntry* CPlantColEntEntry::AddEntry(CEntity* pEntity)
{
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();

    if (pColData)
    {
        if (pColData->m_nNoOfTriangles > 0)
        {
            // the reference is only registered once the entry is used; the original left it registered on
            // an unused entry
            m_pEntity = pEntity;
            REGISTER_REFERENCE(pEntity, &m_pEntity);

            const int32 numTris = pColData->m_nNoOfTriangles;
            m_nNumTris = numTris;
            m_LocTriArray = (CPlantLocTri**)CMemoryMgr::Malloc(numTris * sizeof(CPlantLocTri*), 0);

            for (int32 i = 0; i < numTris; i++)
                m_LocTriArray[i] = NULL;

            CPlantMgr::MoveColEntToList(&CPlantMgr::m_UnusedColEntListHead, &CPlantMgr::m_CloseColEntListHead, this);
            return this;
        }
    }

    return NULL;
}

void CPlantColEntEntry::ReleaseEntry()
{
    if (m_LocTriArray)
    {
        for (int32 i = 0; i < m_nNumTris; i++)
        {
            CPlantLocTri* pTri = m_LocTriArray[i];
            if (pTri)
                pTri->Release();
        }

        CMemoryMgr::Free(m_LocTriArray);
        m_LocTriArray = NULL;
        m_nNumTris = 0;
    }

    if (m_pEntity)
    {
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
        m_pEntity = NULL;
    }

    CPlantMgr::MoveColEntToList(&CPlantMgr::m_CloseColEntListHead, &CPlantMgr::m_UnusedColEntListHead, this);
}
