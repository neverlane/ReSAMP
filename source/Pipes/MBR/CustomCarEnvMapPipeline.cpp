#include "CustomCarEnvMapPipeline.h"

#include "../../Core/Camera.h"
#include "../../Core/Timer.h"
#include "../../Effects/fx.h"
#include "../../Maths/Vector.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/RtShadows.h"
#include "../../Renderer/clouds.h"
#include "../../Renderer/weather.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../RwStuff/VisibilityPlugins.h"
#include "../../RwStuff/lights.h"
#include "CustomPipelinesCommon.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <string.h>

rw::bool32 IsEnvirinmentMappingSupprted();

// the screen space reflections' strength: what the least shiny reflects, the shiniest all of it
static const float SSR_MIN_STRENGTH = 0.5f;
// the shininess of the second env map's materials, which have none of their own
static const float SSR_ENVMAP2_SHININESS = 0.5f;
// the fresnel's head on reflectance: a clear coat's, and how much more the shiniest have
static const float SSR_F0 = 0.06f;
static const float SSR_F0_SHININESS = 0.1f;
// how much of the reflection the dirtiest body takes away
static const float SSR_DIRT_FADE = 0.85f;
// the body dirt's highest level (CVehicle::GetBodyDirtLevelUInt8)
static const float SSR_MAX_DIRT = 15.0f;
// the ray traced reflections' fade, further than anything's drawn: they don't fade out
static const float RT_NO_FADE = 100000.0f;
// with the ray traced wet surfaces the wet paint is glossier, as if the dirt were washed off: how much of what it
// lacks to the full strength it gets, and the water film's head on reflectance on top, when it's all wet
static const float RT_WET_GLOSS = 0.6f;
static const float RT_WET_F0 = 0.02f;

// the body dirt of the vehicle being drawn, 0 for the rest the pipeline draws
static uint32 s_nDirtLevel;

// a material's slot in the specular map plugin
#define SPECMAPPIPEDATAPTRPTR(_material) ((CustomSpecMapPipeMaterialData**)((uint8*)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))
// the specular map plugin's data itself
#define SPECMAPPIPEDATAPTR(_material) (*SPECMAPPIPEDATAPTRPTR(_material))

int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
CustomSpecMapPipeMaterialDataPool* CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool* CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
CustomEnvMapPipeMaterialDataPool* CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
rwpipe::ObjPipeline* CCustomCarEnvMapPipeline::ObjPipeline;
CustomEnvMapPipeMaterialData CCustomCarEnvMapPipeline::fakeEnvMapPipeMatData;

CCustomCarEnvMapPipeline::CCustomCarEnvMapPipeline() {}

CCustomCarEnvMapPipeline::~CCustomCarEnvMapPipeline() {}

rw::Material* CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__)
{
    CARFX_SET_PASS_CFG(pMaterial, 0);

    const uint32 effects = rw::MatFX::getEffects(pMaterial);
    if (effects == rw::MatFX::ENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f)
    {
        rw::Texture* pEnvMapTex = GetFxEnvTexture(pMaterial);
        if (pEnvMapTex)
        {
            if (IsTextureUsingEnvMap2FX(GetFxEnvTexture(pMaterial)))
                passMask = CARFX_ENVMAP2_PASS_BIT;
            else
                passMask = CARFX_ENVMAP1_PASS_BIT;
        }
    }

    if (GetFxSpecSpecularity(pMaterial) != 0.0f && GetFxSpecTexture(pMaterial))
        passMask |= CARFX_SPECMAP_PASS_BIT;

    uint32 matPassMask = CARFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CARFX_PASS_BITS;
    matPassMask |= passMask;
    CARFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

rw::Atomic* CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(rw::Atomic* pAtomic)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    for (rw::int32 i_ = 0; i_ < pGeometry->matList.numMaterials; i_++)
        if (!CustomPipeMaterialSetup(pGeometry->matList.materials[i_], NULL))
            break;
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_CAR_ENVMAP_PIPE_ID);

    return pAtomic;
}

// as rw's _rpMatFXSyncEnvMap1Data
static rw::bool32 D3D9GetTransScaleVector(CustomEnvMapPipeMaterialData* pEnvMatData, rw::Atomic* pAtomic, rw::V2d* outVec)
{
    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;

    rw::Clump* currentClump = pAtomic->clump;
    const rw::Matrix* atomicLtm;

    if (currentClump)
        atomicLtm = currentClump->getFrame()->getLTM();
    else
        atomicLtm = pAtomic->getFrame()->getLTM();

    rw::V3d MapPos = atomicLtm->pos;

    float fInvWidth = 1.0f / WIDTH_OF_SECTOR;
    outVec->x = -((MapPos.x - WIDTH_OF_SECTOR * (int)(MapPos.x * fInvWidth)) * fInvWidth);
    float fInvDepth = 1.0f / DEPTH_OF_SECTOR;
    outVec->y = -((MapPos.y - DEPTH_OF_SECTOR * (int)(MapPos.y * fInvDepth)) * fInvDepth);

    return TRUE;
}

// slides the second environment map pass's map along as the vehicle moves
static bool CalculateEnvMapTransScale(rw::Atomic* pAtomic, CustomEnvMapPipeMaterialData* pEnvMatData, CustomEnvMapPipeAtomicData* pAtomicData, rw::V2d* outVec)
{
    rw::Clump* currentClump = pAtomic->clump;
    const rw::Matrix* atomicLtm;

    if (currentClump)
        atomicLtm = currentClump->getFrame()->getLTM();
    else
        atomicLtm = pAtomic->getFrame()->getLTM();

    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;
    rw::V3d MapPos = atomicLtm->pos;
    float fOffsetU = pAtomicData->fOffsetU;
    // the game's frame counter stands in for rw's render frame
    uint16 nFrame = (uint16)CTimer::m_FrameCounter;

    if (pEnvMatData->nCurrentRenderFrame != nFrame)
    {
        pEnvMatData->nCurrentRenderFrame = nFrame;

        int32 nSectorY = (1.0f / DEPTH_OF_SECTOR) * MapPos.y;
        int32 nSectorX = (1.0f / WIDTH_OF_SECTOR) * MapPos.x;

        // each sector's fraction counts up across an odd sector and down across an even one
        float fU = (nSectorX & 1) ? CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR));
        float fV = (nSectorY & 1) ? CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR));
        float fDist = fV + fU;

        float fPrevX = pAtomicData->fPrevMapPosX;
        float fPrevY = pAtomicData->fPrevMapPosY;

        int32 nPrevSectorY = (1.0f / DEPTH_OF_SECTOR) * fPrevY;
        int32 nPrevSectorX = (1.0f / WIDTH_OF_SECTOR) * fPrevX;

        fU = (nPrevSectorX & 1) ? CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR));
        fV = (nPrevSectorY & 1) ? CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR));
        float fPrevDist = fV + fU;

        CVector vecMove(MapPos.x - fPrevX, MapPos.y - fPrevY, 0.0f);

        bool bBackwards = false;
        if (vecMove.MagnitudeSqr() > 0.0f)
        {
            CVector vecForward(atomicLtm->up);

            vecMove.Normalise();
            vecForward.Normalise();

            if (DotProduct(vecForward, vecMove) < 0.0f)
                bBackwards = true;
        }

        if (bBackwards)
        {
            fOffsetU -= CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU < 0.0f)
                fOffsetU += 1.0f;
        }
        else
        {
            fOffsetU += CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU >= 1.0f)
                fOffsetU -= 1.0f;
        }

        pAtomicData->fOffsetU = fOffsetU;
        pAtomicData->fPrevMapPosX = MapPos.x;
        pAtomicData->fPrevMapPosY = MapPos.y;
    }

    rw::V3d vecAt = atomicLtm->at;
    float fV = vecAt.x + vecAt.y;

    fV = MIN(fV, 0.1f);
    fV = MAX(fV, 0.0f);

    if (vecAt.z < 0.0f)
        fV = 1.0f - fV;

    outVec->x = -fOffsetU;
    outVec->y = fV;

    return true;
}

// the passes of a mesh: an env map on the camera space normal (1) or on the second uv set (2), and the specular light
void CCustomCarEnvMapPipeline::SetDirtLevel(uint32 dirtLevel)
{
    s_nDirtLevel = dirtLevel;
}

#ifndef RW_METAL
static void CarPipeMeshParams(rw::Atomic* atomic, rwpipe::InstanceData* pInst, CPipeMeshParams* pParams, rw::RGBA* pColour)
{
    float fLightingMult = CCustomCarEnvMapPipeline::GetEnvMapLightingMult() * 1.85f;
    const uint32 geometryFlags = atomic->geometry->flags;
    const bool bNoExtraPasses = (CVisibilityPlugins::GetAtomicId(atomic) & (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES)) != 0;

    rw::Material* pMaterial = pInst->material;
    uint32 passMask = CARFX_GET_PASS_CFG(pMaterial);
    CustomEnvMapPipeMaterialData* pEnvMatData = ENVMAPPIPEDATAPTR(pMaterial);
    bool bEnvMap1 = (passMask & CARFX_ENVMAP1_PASS_BIT) && !bNoExtraPasses;
    bool bEnvMap2 = (passMask & CARFX_ENVMAP2_PASS_BIT) && !bNoExtraPasses && ((geometryFlags & rw::Geometry::TEXTURED2) ? true : false);
    bool bSpecMap;

    if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        bSpecMap = (passMask >> 2) & 1;
    else
        bSpecMap = (passMask & CARFX_SPECMAP_PASS_BIT) && !bNoExtraPasses;

    if (bSpecMap)
    {
        CustomSpecMapPipeMaterialData* pSpecMatData = SPECMAPPIPEDATAPTR(pMaterial);

        float fSpecular = fLightingMult * pSpecMatData->fSpecularity * 2.0f;
        if (fSpecular > 1.0f)
            fSpecular = 1.0f;

        pParams->fSpecular = fSpecular;
        pParams->fSpecPower = pSpecMatData->fSpecularity * 100.0f;
    }

    if (bEnvMap1)
    {
        rw::V2d transScale;
        transScale.x = 0.0f;
        transScale.y = 0.0f;

        D3D9GetTransScaleVector(pEnvMatData, atomic, &transScale);

        int32 shininess = pEnvMatData->GetfShininess() * fLightingMult * ENVMAP_SHININESS_SCALE;
        if (shininess > 255)
            shininess = 255;

        pParams->envMode = PIPE_ENV_NORMAL_XFORM;
        pParams->pEnvTexture = pEnvMatData->pEnvTexture;
        pParams->envXform[0] = pEnvMatData->GetfEnvScaleX();
        pParams->envXform[1] = pEnvMatData->GetfEnvScaleY();
        pParams->envXform[2] = transScale.x;
        pParams->envXform[3] = transScale.y;
        pParams->envFactor[0] = pParams->envFactor[1] = pParams->envFactor[2] = (uint8)shininess / 255.0f;
        pParams->envFactor[3] = 1.0f;
    }

    if (bEnvMap2)
    {
        rw::V2d transScale;
        transScale.x = 0.0f;
        transScale.y = 0.0f;

        CustomEnvMapPipeAtomicData* pAtomicData = CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(atomic);
        if (pAtomicData)
            CalculateEnvMapTransScale(atomic, pEnvMatData, pAtomicData, &transScale);

        int32 shininess = fLightingMult * 24.0f;
        if (shininess > 255)
            shininess = 255;

        pParams->envMode = PIPE_ENV_UV1_BLEND;
        pParams->pEnvTexture = pEnvMatData->pEnvTexture;
        pParams->envXform[0] = 1.0f;
        pParams->envXform[1] = 1.0f;
        pParams->envXform[2] = transScale.x;
        pParams->envXform[3] = transScale.y;
        pParams->envFactor[0] = pParams->envFactor[1] = pParams->envFactor[2] = 1.0f;
        pParams->envFactor[3] = (uint8)shininess / 255.0f;
    }

    // screen space or ray traced reflections take the place of the env maps, on what has them or a specular map.
    // optimisation: not the screen space ones on the lods and what has no extra passes, the specular map's kept there
    rw::Texture* pSceneCopy = (bEnvMap1 || bEnvMap2 || bSpecMap) && !bNoExtraPasses ? CustomPipeGetSceneCopy() : NULL;
    bool bTrace = (bEnvMap1 || bEnvMap2 || bSpecMap) && CustomPipeCanTraceReflections();
    if (pSceneCopy || bTrace)
    {
        float fShininess = 0.0f;
        if (bEnvMap1)
            fShininess = pEnvMatData->GetfShininess();
        else if (bEnvMap2)
            fShininess = SSR_ENVMAP2_SHININESS;
        if (bSpecMap)
            fShininess = MAX(fShininess, SPECMAPPIPEDATAPTR(pMaterial)->fSpecularity);
        fShininess = MIN(MAX(fShininess, 0.0f), 1.0f);

        float fStrength = (SSR_MIN_STRENGTH + (1.0f - SSR_MIN_STRENGTH) * fShininess) * (1.0f - s_nDirtLevel / SSR_MAX_DIRT * SSR_DIRT_FADE);
        float fF0 = SSR_F0 + SSR_F0_SHININESS * fShininess;
        if (bTrace)
        {
            // the same strength, the colour from a ray. it doesn't fade out, the far cars are small
            pParams->envMode = PIPE_ENV_RT;
            pParams->pEnvTexture = NULL;
            if (IsRtWetActive())
            {
                float fWet = MIN(CWeather::WetRoads, 1.0f);
                fStrength += (1.0f - fStrength) * fWet * RT_WET_GLOSS;
                fF0 += RT_WET_F0 * fWet;
            }
            pParams->rtStrength = fStrength;
            pParams->rtF0 = fF0;
            pParams->rtFade[0] = RT_NO_FADE;
            pParams->rtFade[1] = RT_NO_FADE * 2.0f;
            pParams->envFactor[0] = pParams->envFactor[1] = pParams->envFactor[2] = pParams->envFactor[3] = 0.0f;
        }
        else
        {
            pParams->envMode = PIPE_ENV_SSR;
            pParams->pEnvTexture = pSceneCopy;
            pParams->envFactor[0] = fStrength;
            pParams->envFactor[1] = fF0;
            pParams->envFactor[2] = 0.0f;
            pParams->envFactor[3] = 0.0f;
        }
    }

    // the colours the car paints stand in for
    switch (pColour->red | (pColour->green << 8) | (pColour->blue << 16))
    {
        case 0x3CFF:
        case 0xAFFF:
        case 0xFF3C:
        case 0xFFB9:
        case 0xAF00FF:
        case 0xC8FF00:
        case 0xFF00FF:
        case 0xFFFF00:
            pColour->red = pColour->green = pColour->blue = 0;
            break;
    }
}

void CCustomCarEnvMapPipeline::CustomPipeRenderCB(rw::Atomic* atomic, rwpipe::InstanceDataHeader* header)
{
    ZoneScopedN("CarEnvMapRender");
    CustomPipeRender(atomic, header, CarPipeMeshParams);
}

#endif

rwpipe::ObjPipeline* CCustomCarEnvMapPipeline::CreateCustomObjPipe()
{
#ifdef RW_METAL
    auto* pipe = CustomPipeCreate(CUSTOM_CAR_ENVMAP_PIPE_ID);
    if (!pipe)
        return nullptr;
    pipe->impl.render = [](rw::ObjPipeline*, rw::Atomic* atomic) {
        CustomPipeRenderLit(atomic, [](rw::Atomic* object, rw::Material* material) -> rw::metal::Environment {
            if (CVisibilityPlugins::GetAtomicId(object) & (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES))
                return {};
            const uint32 mask = CARFX_GET_PASS_CFG(material);
            auto* data = ENVMAPPIPEDATAPTR(material);
            if (!(mask & (CARFX_ENVMAP1_PASS_BIT | CARFX_ENVMAP2_PASS_BIT)) || !data || !data->pEnvTexture)
                return {};
            rw::V2d offset{};
            const float light = GetEnvMapLightingMult() * 1.85f;
            if (mask & CARFX_ENVMAP2_PASS_BIT) {
                if (auto* state = AllocEnvMapPipeAtomicData(object))
                    CalculateEnvMapTransScale(object, data, state, &offset);
                return {data->pEnvTexture->raster, 1, 1, offset.x, offset.y, fminf(1.f, light * (24.f / 255.f)), true};
            }
            D3D9GetTransScaleVector(data, object, &offset);
            float strength = data->GetfShininess() * light * ENVMAP_SHININESS_SCALE / 255.f;
            return {data->pEnvTexture->raster, data->GetfEnvScaleX(), data->GetfEnvScaleY(), offset.x, offset.y, fminf(1.f, strength), false};
        });
    };
    return pipe;
#else
    return CustomPipeCreate(CUSTOM_CAR_ENVMAP_PIPE_ID, CustomPipeRenderCB);
#endif
}

rw::bool32 CCustomCarEnvMapPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    if (!IsEnvirinmentMappingSupprted())
        return FALSE;

    m_gEnvMapPipeMatDataPool = new CustomEnvMapPipeMaterialDataPool(NUM_ENVMAP_PIPE_MATERIAL_DATA, "CustomEnvMapPipeMatDataPool");
    m_gEnvMapPipeAtmDataPool = new CustomEnvMapPipeAtomicDataPool(NUM_ENVMAP_PIPE_ATOMIC_DATA, "CustomEnvMapPipeAtmDataPool");
    m_gSpecMapPipeMatDataPool = new CustomSpecMapPipeMaterialDataPool(NUM_SPECMAP_PIPE_MATERIAL_DATA, "CustomSpecMapPipeMaterialDataPool");

    return TRUE;
}

void CCustomCarEnvMapPipeline::DestroyPipe()
{
    delete m_gEnvMapPipeMatDataPool;
    m_gEnvMapPipeMatDataPool = NULL;

    delete m_gEnvMapPipeAtmDataPool;
    m_gEnvMapPipeAtmDataPool = NULL;

    delete m_gSpecMapPipeMatDataPool;
    m_gSpecMapPipeMatDataPool = NULL;

    if (ObjPipeline)
    {
        ObjPipeline->destroy();
        ObjPipeline = NULL;
        CustomPipeClose();
    }
}

// the car pipeline's specular light follows the sun's directional light
void CClouds::RenderHorizon()
{
    rw::Matrix* pMatrix = (&pDirect->getFrame()->matrix);
    CVector dir = pMatrix->at;
    dir.Normalise();
    CustomPipeSetSpecularLight(dir);
}

// gl3 has all the d3d9 caps the original checks for
rw::bool32 IsEnvirinmentMappingSupprted()
{
    return TRUE;
}

void CCustomCarEnvMapPipeline::SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture)
{
    CustomEnvMapPipeMaterialData* pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (!fxTexture)
    {
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

        if ((pData->pEnvTexture == NULL || pData->GetfShininess() == 0.0f) == true)
        {
            m_gEnvMapPipeMatDataPool->Delete(pData);
            CustomEnvMapPipeMaterialData** ppData = ENVMAPPIPEDATAPTRPTR(pMaterial);
            *ppData = &fakeEnvMapPipeMatData;
            pData = *ppData;
        }
    }
    else
    {
        pData->pEnvTexture = fxTexture;
    }

    rw::Texture* pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        pTexture->setAddressU(rw::Texture::WRAP);
        pTexture->setAddressV(rw::Texture::WRAP);
        pTexture->setFilter(rw::Texture::LINEAR);
    }
}

rw::Texture* CCustomCarEnvMapPipeline::GetFxEnvTexture(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

// materials with the default settings share fakeEnvMapPipeMatData: one about to change gets its own copy from the
// pool first (and keeps the shared one if the pool is full)
CustomEnvMapPipeMaterialData* CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData** ppData)
{
    CustomEnvMapPipeMaterialData* pData = *ppData;

    if (pData == &fakeEnvMapPipeMatData)
    {
        *ppData = m_gEnvMapPipeMatDataPool->New();
        if (!*ppData)
            return NULL;
        pData = *ppData;
        *pData = fakeEnvMapPipeMatData;
    }

    return pData;
}

float CCustomCarEnvMapPipeline::GetFxEnvShininess(rw::Material* pMaterial)
{
    CustomEnvMapPipeMaterialData* pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

rw::Texture* CCustomCarEnvMapPipeline::GetFxSpecTexture(rw::Material* pMaterial)
{
    CustomSpecMapPipeMaterialData* pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pSpecularTexture;
}

float CCustomCarEnvMapPipeline::GetFxSpecSpecularity(rw::Material* pMaterial)
{
    CustomSpecMapPipeMaterialData* pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->fSpecularity;
}

rw::bool32 CCustomCarEnvMapPipeline::RegisterPlugin()
{
    ms_envMapPluginOffset = rw::Material::registerPlugin(sizeof(CustomEnvMapPipeMaterialData*), rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatConstructorCB, pluginEnvMatDestructorCB,
                                                         pluginEnvMatCopyConstructorCB);
    if (ms_envMapPluginOffset < 0)
        return FALSE;

    // the shader's uniforms go in before the engine makes its own shaders
    CustomPipeRegisterUniforms();

    if (rw::Material::registerPluginStream(rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatStreamReadCB, pluginEnvMatStreamWriteCB, pluginEnvMatStreamGetSizeCB) < 0)
    {
        ms_envMapPluginOffset = -1;
        return FALSE;
    }

    SetCustomEnvMapPipeMaterialDataDefaults(&fakeEnvMapPipeMatData);

    ms_envMapAtmPluginOffset = rw::Atomic::registerPlugin(sizeof(CustomEnvMapPipeAtomicData*), rwID_CUSTOMENVMAPATMPLUGIN, pluginEnvAtmConstructorCB, pluginEnvAtmDestructorCB,
                                                          pluginEnvAtmCopyConstructorCB);
    if (ms_envMapAtmPluginOffset < 0)
        return FALSE;

    ms_specularMapPluginOffset = rw::Material::registerPlugin(sizeof(CustomSpecMapPipeMaterialData*), rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatConstructorCB,
                                                              pluginSpecMatDestructorCB, pluginSpecMatCopyConstructorCB);
    if (ms_specularMapPluginOffset < 0)
        return FALSE;

    if (rw::Material::registerPluginStream(rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatStreamReadCB, pluginSpecMatStreamWriteCB, pluginSpecMatStreamGetSizeCB) < 0)
    {
        ms_specularMapPluginOffset = -1;
        return FALSE;
    }

    return TRUE;
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData* pData)
{
    pData->SetfEnvScaleX(1.0f);
    pData->SetfEnvScaleY(1.0f);
    pData->SetfEnvTransSclX(1.0f);
    pData->SetfEnvTransSclY(1.0f);
    pData->SetfShininess(1.0f);
    pData->pEnvTexture = NULL;
    pData->nCurrentRenderFrame = 0;
}

void* CCustomCarEnvMapPipeline::pluginEnvMatConstructorCB(void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeMaterialData** ppData = (CustomEnvMapPipeMaterialData**)((uint8*)object + offsetInObject);
    *ppData = &fakeEnvMapPipeMatData;
    return object;
}

void* CCustomCarEnvMapPipeline::pluginEnvMatDestructorCB(void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeMaterialData** ppData = (CustomEnvMapPipeMaterialData**)((uint8*)object + offsetInObject);
    CustomEnvMapPipeMaterialData* pData = *ppData;

    if (pData != &fakeEnvMapPipeMatData && pData)
    {
        m_gEnvMapPipeMatDataPool->Delete(pData);
        *ppData = NULL;
        return object;
    }

    return object;
}

void* CCustomCarEnvMapPipeline::pluginEnvMatCopyConstructorCB(void* dstObject, void* srcObject, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeMaterialData* pSrcData = *(CustomEnvMapPipeMaterialData**)((uint8*)srcObject + offsetInObject);
    CustomEnvMapPipeMaterialData** ppDstData = (CustomEnvMapPipeMaterialData**)((uint8*)dstObject + offsetInObject);

    // the shared fake stays shared, it's never written
    if (!pSrcData || pSrcData == &fakeEnvMapPipeMatData)
        return dstObject;

    CustomEnvMapPipeMaterialData* pDstData = *ppDstData;
    if (!pDstData || pDstData == &fakeEnvMapPipeMatData)
    {
        pDstData = m_gEnvMapPipeMatDataPool->New();
        if (!pDstData)
            return dstObject;
        *ppDstData = pDstData;
    }

    *pDstData = *pSrcData;
    return dstObject;
}

void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData* pDiskData, CustomEnvMapPipeMaterialData* pMemData)
{
    pMemData->SetfEnvScaleX(pDiskData->fEnvScaleX);
    pMemData->SetfEnvScaleY(pDiskData->fEnvScaleY);
    pMemData->SetfEnvTransSclX(pDiskData->fEnvTransSclX);
    pMemData->SetfEnvTransSclY(pDiskData->fEnvTransSclY);
    pMemData->SetfShininess(pDiskData->fShininess);
    pMemData->pEnvTexture = (rw::Texture*)(uintptr_t)pDiskData->pEnvTexture;
    pMemData->nCurrentRenderFrame = 0;
}

void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData* pMemData, CustomEnvMapPipeMaterialDiskData* pDiskData)
{
    pDiskData->fEnvScaleX = pMemData->GetfEnvScaleX();
    pDiskData->fEnvScaleY = pMemData->GetfEnvScaleY();
    pDiskData->fEnvTransSclX = pMemData->GetfEnvTransSclX();
    pDiskData->fEnvTransSclY = pMemData->GetfEnvTransSclY();
    pDiskData->fShininess = pMemData->GetfShininess();
    pDiskData->pEnvTexture = (uint32)(uintptr_t)pMemData->pEnvTexture;
}

rw::Stream* CCustomCarEnvMapPipeline::pluginEnvMatStreamReadCB(rw::Stream* stream, int32 binaryLength, void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeMaterialDiskData tempDiskData;

    stream->read8(&tempDiskData, binaryLength);

    CustomEnvMapPipeMaterialData** ppData = (CustomEnvMapPipeMaterialData**)((uint8*)object + offsetInObject);

    CustomEnvMapPipeMaterialData tempData;
    CopyCustomEnvMapPipeMaterialDataDiskToMem(&tempDiskData, &tempData);

    if (IsCustomEnvMapPipeMaterialDataDefault(&tempData))
    {
        *ppData = &fakeEnvMapPipeMatData;
    }
    else
    {
        CustomEnvMapPipeMaterialData* pData = m_gEnvMapPipeMatDataPool->New();
        *ppData = pData;
        if (pData == NULL)
        {
            *ppData = &fakeEnvMapPipeMatData;
            return stream;
        }
        *pData = tempData;
    }

    return stream;
}

rw::Stream* CCustomCarEnvMapPipeline::pluginEnvMatStreamWriteCB(rw::Stream* stream, int32 binaryLength, void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeMaterialData** ppData = (CustomEnvMapPipeMaterialData**)((uint8*)object + offsetInObject);
    CustomEnvMapPipeMaterialData* pData = *ppData;
    CustomEnvMapPipeMaterialDiskData diskData;

    if (pData)
    {
        CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
        stream->write8(&diskData, binaryLength);
        return stream;
    }

    CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
    stream->write8(&diskData, binaryLength);
    return stream;
}

int32 CCustomCarEnvMapPipeline::pluginEnvMatStreamGetSizeCB(void* object, int32 offsetInObject, int32 sizeInObject)
{
    if (!object)
        return 0;

    return sizeof(CustomEnvMapPipeMaterialDiskData);
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData* pData)
{
    pData->fOffsetU = 0.0f;
    pData->fPrevMapPosY = 0.0f;
    pData->fPrevMapPosX = 0.0f;
}

CustomEnvMapPipeAtomicData* CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(rw::Atomic* pAtomic)
{
    CustomEnvMapPipeAtomicData** ppData = (CustomEnvMapPipeAtomicData**)((uint8*)pAtomic + ms_envMapAtmPluginOffset);
    CustomEnvMapPipeAtomicData* pData = *ppData;

    if (pData == NULL)
    {
        *ppData = m_gEnvMapPipeAtmDataPool->New();
        if (*ppData == NULL)
            return NULL;
        pData = *ppData;
        SetCustomEnvMapPipeAtomicDataDefaults(pData);
    }

    return pData;
}

void* CCustomCarEnvMapPipeline::pluginEnvAtmConstructorCB(void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeAtomicData** ppData = (CustomEnvMapPipeAtomicData**)((uint8*)object + offsetInObject);
    *ppData = NULL;
    return object;
}

void* CCustomCarEnvMapPipeline::pluginEnvAtmDestructorCB(void* object, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeAtomicData** ppData = (CustomEnvMapPipeAtomicData**)((uint8*)object + offsetInObject);
    CustomEnvMapPipeAtomicData* pData = *ppData;

    if (pData)
    {
        m_gEnvMapPipeAtmDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

void* CCustomCarEnvMapPipeline::pluginEnvAtmCopyConstructorCB(void* dstObject, void* srcObject, int32 offsetInObject, int32 sizeInObject)
{
    CustomEnvMapPipeAtomicData** ppSrcData = (CustomEnvMapPipeAtomicData**)((uint8*)srcObject + offsetInObject);
    CustomEnvMapPipeAtomicData** ppDstData = (CustomEnvMapPipeAtomicData**)((uint8*)dstObject + offsetInObject);

    CustomEnvMapPipeAtomicData* pSrcData = *ppSrcData;
    CustomEnvMapPipeAtomicData* pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        CustomEnvMapPipeAtomicData* pNew = m_gEnvMapPipeAtmDataPool->New();
        *ppDstData = pNew;
        if (!pNew)
            return dstObject;
        pDstData = pNew;
    }

    *pDstData = *pSrcData;
    return dstObject;
}

void* CCustomCarEnvMapPipeline::pluginSpecMatConstructorCB(void* object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData** ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    *ppExtData = NULL;
    return object;
}

void* CCustomCarEnvMapPipeline::pluginSpecMatDestructorCB(void* object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData** ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    CustomSpecMapPipeMaterialData* pExtData = *ppExtData;

    if (pExtData)
    {
        if (pExtData->pSpecularTexture)
        {
            pExtData->pSpecularTexture->destroy();
            pExtData->pSpecularTexture = NULL;
        }

        m_gSpecMapPipeMatDataPool->Delete(pExtData);
        *ppExtData = NULL;
    }

    return object;
}

void* CCustomCarEnvMapPipeline::pluginSpecMatCopyConstructorCB(void* dstObject, void* srcObject, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData* pSrcData = SPECMAPPIPEDATAPTR(srcObject);
    CustomSpecMapPipeMaterialData** ppDstData = SPECMAPPIPEDATAPTRPTR(dstObject);
    CustomSpecMapPipeMaterialData* pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
        {
            pDstData = m_gSpecMapPipeMatDataPool->New();
            *ppDstData = pDstData;
            if (!pDstData)
                return dstObject;
        }

        pDstData->fSpecularity = pSrcData->fSpecularity;
        pDstData->pSpecularTexture = pSrcData->pSpecularTexture;
        if (pDstData->pSpecularTexture)
            pDstData->pSpecularTexture->addRef();
    }

    return dstObject;
}

rw::Stream* CCustomCarEnvMapPipeline::pluginSpecMatStreamReadCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    CustomSpecMapPipeMaterialData** ppExtData = SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialData* pExtData;

    CustomSpecMapPipeMaterialDiskData diskData;
    pStream->read8(&diskData, len);

    if (diskData.fSpecularity != 0.0f)
    {
        rw::Texture* specTex = rw::Texture::read(diskData.cName, NULL);
        if (specTex)
        {
            pExtData = m_gSpecMapPipeMatDataPool->New();
            *ppExtData = pExtData;
            if (pExtData)
            {
                pExtData->pSpecularTexture = specTex;
                pExtData->fSpecularity = diskData.fSpecularity;
            }
            return pStream;
        }
        return pStream;
    }

    return pStream;
}

rw::Stream* CCustomCarEnvMapPipeline::pluginSpecMatStreamWriteCB(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    CustomSpecMapPipeMaterialData* pExtData = SPECMAPPIPEDATAPTR(pData);
    CustomSpecMapPipeMaterialDiskData diskData = {0.0f};

    if (pExtData)
    {
        diskData.fSpecularity = pExtData->fSpecularity;
        if (pExtData->pSpecularTexture)
            strncpy(diskData.cName, pExtData->pSpecularTexture->name, sizeof(diskData.cName));
    }

    pStream->write8(&diskData, len);

    return pStream;
}

int32 CCustomCarEnvMapPipeline::pluginSpecMatStreamGetSizeCB(void* pData, int32 offset, int32 size)
{
    if (ms_specularMapPluginOffset != -1)
        return sizeof(CustomSpecMapPipeMaterialDiskData);
    else
        return -1;
}
