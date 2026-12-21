#include "CustomBuildingPipeline.h"

#include "../../RwStuff/PipelinePlugin.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"

rwpipe::ObjPipeline* CCustomBuildingPipeline::ObjPipeline;

CCustomBuildingPipeline::CCustomBuildingPipeline() {}

CCustomBuildingPipeline::~CCustomBuildingPipeline() {}

rw::bool32 CCustomBuildingPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        ObjPipeline->destroy();
        ObjPipeline = NULL;
        CustomPipeClose();
    }
}

rw::Material* CCustomBuildingPipeline::CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__)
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

rw::Atomic* CCustomBuildingPipeline::CustomPipeAtomicSetup(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (rw::int32 i_ = 0; i_ < pGeometry->matList.numMaterials; i_++)
        if (!CustomPipeMaterialSetup(pGeometry->matList.materials[i_], NULL))
            break;
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_PIPE_ID);

    return pAtomic;
}

// the env map pass: the camera space normal map, times the shininess, added
#ifndef RW_METAL
static void BuildingPipeMeshParams(rw::Atomic* pAtomic, rwpipe::InstanceData* pInst, CPipeMeshParams* pParams, rw::RGBA* pColour)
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
    pParams->envFactorDiffuse = false;
    // the glass reflects what's really around it near the camera
    CustomPipeTraceGlass(pAtomic, pParams, (uint8)shininess / 255.0f);
}

void CCustomBuildingPipeline::CustomPipeRenderCB(rw::Atomic* atomic, rwpipe::InstanceDataHeader* header)
{
    CustomPipeRender(atomic, header, BuildingPipeMeshParams);
}

#endif

rwpipe::ObjPipeline* CCustomBuildingPipeline::CreateCustomObjPipe()
{
#ifdef RW_METAL
    auto* pipe = CustomPipeCreate(CUSTOM_BUILDING_PIPE_ID);
    if (pipe)
        pipe->impl.render = CustomPipeRenderBuilding;
    return pipe;
#else
    CustomPipeSetBatchParams(CUSTOM_BUILDING_PIPE_ID, BuildingPipeMeshParams);
    return CustomPipeCreate(CUSTOM_BUILDING_PIPE_ID, CustomPipeRenderCB);
#endif
}

void CCustomBuildingPipeline::SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture)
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

rw::Texture* CCustomBuildingPipeline::GetFxEnvTexture(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

float CCustomBuildingPipeline::GetFxEnvShininess(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}
