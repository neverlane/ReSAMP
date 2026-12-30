#include "CustomBuildingDNPipeline.h"

#include "../../Core/CpuInfo.h"
#include "../../Core/Maths/SIMD.h"
#include "../../Core/MemoryMgr.h"
#include "../RwStuff/PipelinePlugin.h"
#include "../RwStuff/WindPlugin.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"

#include <math.h>
#include <string.h>

#define DNGEOMEXTENSION(_geometry) ((CDNGeomExtension*)((uint8*)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))
#define DNGEOMNIGHTCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pNightColTable)
#define DNGEOMDAYCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pDayColTable)

int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
float CCustomBuildingDNPipeline::m_fDNBalanceParam = 1.0f;
rwpipe::ObjPipeline* CCustomBuildingDNPipeline::ObjPipeline;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
rw::bool32 CCustomBuildingDNPipeline::m_bCameraChange;

CCustomBuildingDNPipeline::CCustomBuildingDNPipeline() {}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline() {}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        ObjPipeline->destroy();
        ObjPipeline = NULL;
        CustomPipeClose();
    }
}

// the env map pass: the camera space normal map, times the lit vertex colour, added
static void DNPipeMeshParams(const rwpipe::DrawItem* pItem, rwpipe::InstanceData* pInst, CPipeMeshParams* pParams, rw::RGBA* pColour)
{
    rw::Material* material = pInst->material;
    if (!(CBMATFX_GET_PASS_CFG(material) & CBMATFX_ENVMAP_PASS_BIT))
        return;

    CustomEnvMapPipeMaterialData* pEnvMatData = ENVMAPPIPEDATAPTR(material);

    int32 shininess = pEnvMatData->GetfShininess() * ENVMAP_SHININESS_SCALE;
    if (shininess > 255)
        shininess = 255;

    pParams->envMode = PIPE_ENV_NORMAL;
    pParams->pEnvTexture = pEnvMatData->pEnvTexture;
    pParams->envFactor[0] = pParams->envFactor[1] = pParams->envFactor[2] = (uint8)shininess / 255.0f;
    pParams->envFactor[3] = 1.0f;
    pParams->envFactorDiffuse = true;
    // the glass reflects what's really around it near the camera
    CustomPipeTraceGlass(pItem, pParams, (uint8)shininess / 255.0f);
}

// the day and night colours are blended on the cpu (UpdateAtomicPrelitColours)
void CCustomBuildingDNPipeline::CustomPipeRenderCB(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* header)
{
    CustomPipeRender(pItem, header, DNPipeMeshParams);
}

rwpipe::ObjPipeline* CCustomBuildingDNPipeline::CreateCustomObjPipe()
{
    CustomPipeSetBatchParams(CUSTOM_BUILDING_DN_PIPE_ID, DNPipeMeshParams);
    return CustomPipeCreate(CUSTOM_BUILDING_DN_PIPE_ID, CustomPipeRenderCB);
}

void UpdateDNWorkingIndex(uint32 index)
{
    CCustomBuildingDNPipeline::m_bCameraChange = (CCustomBuildingDNPipeline::m_bCameraChange + 1) & 0xF;
    CCustomBuildingDNPipeline::m_AtmDNWorkingIndex = index;
}

typedef void (*BlendColoursProc)(rw::RGBA* pOut, const rw::RGBA* pDay, const rw::RGBA* pNight, int32 num, float fBalance, bool bKeepDayAlpha);

SIMD_BEGIN

static void BlendColours(rw::RGBA* pOut, const rw::RGBA* pDay, const rw::RGBA* pNight, int32 num, float fBalance, bool bKeepDayAlpha)
{
    const float fInverse = 1.0f - fBalance;
    const Vec4 day = Vec4::Set(fInverse, fInverse, fInverse, bKeepDayAlpha ? 1.0f : fInverse);
    const Vec4 night = Vec4::Set(fBalance, fBalance, fBalance, bKeepDayAlpha ? 0.0f : fBalance);
    for (int32 i = 0; i < num; i++)
        (Vec4::LoadBytes(&pDay[i].red) * day + Vec4::LoadBytes(&pNight[i].red) * night).StoreBytes(&pOut[i].red);
}

#ifdef SIMD_SSE2
// optimisation: two colours at a time
SIMD_AVX2 static void BlendColoursAvx2(rw::RGBA* pOut, const rw::RGBA* pDay, const rw::RGBA* pNight, int32 num, float fBalance, bool bKeepDayAlpha)
{
    const float fInverse = 1.0f - fBalance;
    const Vec8 day = Vec8::Twice(Vec4::Set(fInverse, fInverse, fInverse, bKeepDayAlpha ? 1.0f : fInverse));
    const Vec8 night = Vec8::Twice(Vec4::Set(fBalance, fBalance, fBalance, bKeepDayAlpha ? 0.0f : fBalance));
    int32 i = 0;
    for (; i + 2 <= num; i += 2)
        (Vec8::LoadBytes(&pDay[i].red) * day + Vec8::LoadBytes(&pNight[i].red) * night).StoreBytes(&pOut[i].red);
    Vec8::End();
    BlendColours(pOut + i, pDay + i, pNight + i, num - i, fBalance, bKeepDayAlpha);
}
#endif

SIMD_END

static BlendColoursProc PickBlendColours()
{
#ifdef SIMD_SSE2
    if (CCpuInfo::HasAVX2())
        return BlendColoursAvx2;
#endif
    return BlendColours;
}

// blends the night and day tables into the geometry's prelit colours
void UpdateAtomicPrelitColours(rw::Atomic* pAtomic, float fBalance)
{
    rw::Geometry* pGeom = pAtomic->geometry;
    DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue = fBalance;

    rw::RGBA* pPrelit = pGeom->colors;
    rw::RGBA* pNightTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    rw::RGBA* pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    int32 numVertices = pGeom->numVertices;
    pGeom->lock(rw::Geometry::LOCKPRELIGHT);

    if (fBalance < 0.0f)
        fBalance = 0.0f;
    else if (fBalance > 1.0f)
        fBalance = 1.0f;

    static const BlendColoursProc s_pBlendColours = PickBlendColours();
    // the wind's sway mask is the day alpha, kept as it is
    s_pBlendColours(pPrelit, pDayTable, pNightTable, numVertices, fBalance, IsAtomicWindShaded(pAtomic));

    pGeom->unlock();
}

void* CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void* object, int32 offset, int32 size)
{
    rw::Geometry* pGeom = (rw::Geometry*)object;

    if (ms_extraVertColourPluginOffset > 0)
    {
        memset((uint8*)pGeom + ms_extraVertColourPluginOffset, 0, sizeof(CDNGeomExtension));
    }

    return object;
}

void* CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void* object, int32 offset, int32 size)
{
    rw::Geometry* pGeom = (rw::Geometry*)object;

    rw::RGBA* pTable = DNGEOMNIGHTCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMNIGHTCOLTABLE(pGeom) = NULL;
    }

    pTable = DNGEOMDAYCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMDAYCOLTABLE(pGeom) = NULL;
    }

    return object;
}

// writes the table's first four bytes and then treats them as the pointer to write from
rw::Stream* CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    rw::Geometry* pGeom = (rw::Geometry*)pData;
    uint8** pInfo = (uint8**)DNGEOMNIGHTCOLTABLE(pGeom);

    pStream->write8(pInfo, sizeof(uint32));

    if (!*pInfo)
        return pStream;

    pStream->write8(*pInfo, pGeom->numVertices * sizeof(rw::RGBA));

    return pStream;
}

int32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(void* pData, int32 offset, int32 size)
{
    rw::Geometry* pGeom = (rw::Geometry*)pData;

    if (pGeom == NULL)
        return 0;

    const uint32 uiSize = sizeof(uint32) + pGeom->numVertices * 2 * sizeof(rw::RGBA);
    return uiSize;
}

rw::Stream* CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    rw::Geometry* pGeom = (rw::Geometry*)pData;
    CDNGeomExtension* pGeomExtension = DNGEOMEXTENSION(pGeom);

    uint32 trash;
    pStream->read8(&trash, sizeof(uint32));

    if (trash)
    {
        pGeomExtension->m_pNightColTable = (rw::RGBA*)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(rw::RGBA), 0);
        pGeomExtension->m_pDayColTable = (rw::RGBA*)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(rw::RGBA), 0);
        pGeomExtension->m_fCurrentDNValue = 1.0f;

        pStream->read8(pGeomExtension->m_pNightColTable, pGeom->numVertices * sizeof(rw::RGBA));

        const int32 tableSize = pGeom->numVertices;
        rw::RGBA* pColourTable = pGeom->colors;

        if (pColourTable)
        {
            rw::RGBA* pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
            rw::RGBA* pNightTable = pColourTable;

            for (int32 i = 0; i < tableSize; i++)
            {
                pDayTable[i].red = pNightTable[i].red;
                pDayTable[i].blue = pNightTable[i].blue;
                pDayTable[i].green = pNightTable[i].green;
                pDayTable[i].alpha = pNightTable[i].alpha;
            }
        }
    }

    return pStream;
}

uint8* CCustomBuildingDNPipeline::GetExtraVertColourPtr(rw::Geometry* pGeom)
{
    return (uint8*)DNGEOMNIGHTCOLTABLE(pGeom);
}

void CCustomBuildingDNPipeline::SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture)
{
    CustomEnvMapPipeMaterialData* pData = CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    rw::Texture* pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        pTexture->setAddressU(rw::Texture::WRAP);
        pTexture->setAddressV(rw::Texture::WRAP);
        pTexture->setFilter(rw::Texture::LINEAR);
    }
}

rw::Texture* CCustomBuildingDNPipeline::GetFxEnvTexture(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

rw::bool32 CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

rw::Material* CCustomBuildingDNPipeline::CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__)
{
    CBMATFX_SET_PASS_CFG(pMaterial, 0);

    const uint32 effects = rw::MatFX::getEffects(pMaterial);
    if (effects == rw::MatFX::ENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f && GetFxEnvTexture(pMaterial))
        passMask |= CBMATFX_ENVMAP_PASS_BIT;

    uint32 matPassMask = CBMATFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CBMATFX_PASS_BITS;
    matPassMask |= passMask;
    CBMATFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

rw::Atomic* CCustomBuildingDNPipeline::CustomPipeAtomicSetup(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (rw::int32 i_ = 0; i_ < pGeometry->matList.numMaterials; i_++)
        if (!CustomPipeMaterialSetup(pGeometry->matList.materials[i_], NULL))
            break;
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_DN_PIPE_ID);

    return pAtomic;
}

// takes a share of the atomics each frame, chosen by their address, or them all at once when the balance moved further
void nvc(rw::Atomic* pAtomic, rw::bool32 bForce)
{
    if (pAtomic == NULL || CCustomBuildingDNPipeline::ObjPipeline != pAtomic->pipeline)
        return;

    float fCurrent = DNGEOMEXTENSION(pAtomic->geometry)->m_fCurrentDNValue;
    float fDifference = fabs(fCurrent - CCustomBuildingDNPipeline::m_fDNBalanceParam);

    if (fDifference > 0.01f || bForce)
    {
        if ((((uintptr_t)pAtomic / sizeof(rw::Atomic)) & 0xF) == CCustomBuildingDNPipeline::m_bCameraChange || CCustomBuildingDNPipeline::m_AtmDNWorkingIndex || bForce ||
            fDifference > 0.3f)
            UpdateAtomicPrelitColours(pAtomic, CCustomBuildingDNPipeline::m_fDNBalanceParam);
    }
}

static rw::Atomic* nvcCB(rw::Atomic* pAtomic, void* pData)
{
    nvc(pAtomic, *(rw::bool32*)pData);
    return pAtomic;
}

void nvcClump(rw::Clump* pClump, rw::bool32 bForce)
{
    FORLIST(lnk, pClump->atomics) if (!nvcCB(rw::Atomic::fromClump(lnk), &bForce)) break;
}

rw::bool32 CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset = -1;

    ms_extraVertColourPluginOffset =
        rw::Geometry::registerPlugin(sizeof(CDNGeomExtension), rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset != -1)
    {
        if (rw::Geometry::registerPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB, pluginExtraVertColourStreamWriteCB,
                                               pluginExtraVertColourStreamGetSizeCB) < 0)
            ms_extraVertColourPluginOffset = -1;
    }

    return ms_extraVertColourPluginOffset != -1;
}
