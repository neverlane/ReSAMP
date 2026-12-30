// the render code the three custom pipelines share: their render callbacks call CustomPipeRender. The shader does
// the original's d3d9 fixed-function material, extra specular light and env map texture stages per vertex and pixel
#include "CustomPipelinesCommon.h"

#include "../../Core/Timer.h"
#include "../RenderZone.h"
#include "../RwStuff/RenderEnv.h"
#include "../RwStuff/Setup.h"
#include "../RwStuff/TexDb.h"
#include "../RwStuff/WindPlugin.h"
#include "CustomBuildingDNPipeline.h"
#include "CustomBuildingPipeline.h"
#include "CustomCarEnvMapPipeline.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <vector>

// lighting goes through librw's lights (u_ambLight and the dynamic lights), not d3d9's fixed function
// built from shaders/vk/pipe.vert and shaders/vk/pipe.frag by shaders/gen.py
#include "../shaders/vk/spv/gpuscene_comp.spv.inc"
#include "../shaders/vk/spv/pipe_batch_car_frag.spv.inc"
#include "../shaders/vk/spv/pipe_batch_car_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_batch_car_vert.spv.inc"
#include "../shaders/vk/spv/pipe_batch_depth_frag.spv.inc"
#include "../shaders/vk/spv/pipe_batch_depth_vert.spv.inc"
#include "../shaders/vk/spv/pipe_batch_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_batch_vert.spv.inc"
#include "../shaders/vk/spv/pipe_frag.spv.inc"
#include "../shaders/vk/spv/pipe_fullLight_vert.spv.inc"
#include "../shaders/vk/spv/pipe_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_rt_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_rt_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_rt_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_rt_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_ssr_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_ssr_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_ssr_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_ssr_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_pixel_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_rt_frag.spv.inc"
#include "../shaders/vk/spv/pipe_rt_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_rt_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_rt_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_ssr_frag.spv.inc"
#include "../shaders/vk/spv/pipe_ssr_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_ssr_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_ssr_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_stochastic_frag.spv.inc"
#include "../shaders/vk/spv/pipe_stochastic_noAT_frag.spv.inc"
#include "../shaders/vk/spv/pipe_tesc.spv.inc"
#include "../shaders/vk/spv/pipe_tese.spv.inc"
#include "../shaders/vk/spv/pipe_vert.spv.inc"
#include "../shaders/vk/spv/pipe_wind_fullLight_vert.spv.inc"
#include "../shaders/vk/spv/pipe_wind_vert.spv.inc"

// the shaders' reflections: the env maps, the screen space ones, the ray traced ones (with ray queries only)
enum
{
    PIPE_REFLECT_ENV,
    PIPE_REFLECT_SSR,
    PIPE_REFLECT_RT,
    NUM_PIPE_REFLECTS
};
// by reflections, wind, all lights, stochastic sampling and alpha test
static rwpipe::Shader* s_pipeShaders[NUM_PIPE_REFLECTS][2][2][2][2];
static const int32 NUM_PIPE_SHADERS = sizeof(s_pipeShaders) / sizeof(rwpipe::Shader*);
static bool s_bRtShaders;
// the cars' curved triangles (the tessellation setting) by reflections, all lights, stochastic sampling and alpha
// test, with tessellation only
static rwpipe::Shader* s_pipeTessShaders[NUM_PIPE_REFLECTS][2][2][2];
static const int32 NUM_PIPE_TESS_SHADERS = sizeof(s_pipeTessShaders) / sizeof(rwpipe::Shader*);
static bool s_bTessShaders;
// the batched opaque meshes' (rw::vk::batchBegin), with ray queries
static rwpipe::Shader* s_pBatchShader;
static rwpipe::Shader* s_pBatchDepthShader;
// the vehicles', the second tests the alpha
static rwpipe::Shader* s_pCarBatchShaders[2];

// a blended mesh of a vehicle, its record's drawn in its order
struct SCarBlended
{
    rw::vk::BatchRecord record;
    int32 alphaRef;
    int32 zWrite;
    int32 cullMode;
};
static thread_local std::vector<SCarBlended> s_carBlended;
static thread_local bool s_bCarBatching;
static bool s_bBatching;
static bool s_bBatchStochastic;
static bool s_bBatchWind;
static bool s_bBatchTrace;
static CustomPipeMeshParamsCB s_batchGetParams;
// the buildings' pipelines' getParams, for the scene's models
static CustomPipeMeshParamsCB s_buildingParams;
static CustomPipeMeshParamsCB s_buildingDNParams;
// what CustomPipeSceneBegin chose with
static bool s_bSceneOn;
static bool s_bSceneStochastic;
static bool s_bSceneWind;
static bool s_bSceneTrace;
static int32 s_pipeOpenCount;

static int32 u_pipeEnv = -1;
static int32 u_pipeEnvFactor = -1;
static int32 u_pipeEnvXform = -1;
static int32 u_pipeSpec = -1;
static int32 u_pipeSpecDir = -1;
static int32 u_pipeCamNormal = -1;
static int32 u_pipeWind = -1;
static int32 u_pipeSsrViewProj = -1;
static int32 u_pipeSsrCamPos = -1;
static int32 u_pipeSkyTop = -1;
static int32 u_pipeSkyBottom = -1;
static int32 u_pipeRtFade = -1;

// the wind's noise position, moving with the wind as skygfx extended's does. The shader's noise repeats every
// WIND_PERIOD units, so the offsets are kept below it without a jump
static float s_windPos[2];
static const float WIND_PERIOD = 256.0f;
// the sway fades out between these distances from the camera, past them the noise isn't worked out
static const float WIND_FADE_START = 150.0f;
static const float WIND_FADE_END = 200.0f;

// the buildings' glass traces its reflections between these distances from the camera, the env map further away
static const float RT_GLASS_FADE_START = 80.0f;
static const float RT_GLASS_RANGE = 100.0f;
// its strength by its env map's shininess, at most 1, and its fresnel's head on reflectance, more the shinier
static const float RT_GLASS_STRENGTH = 1.5f;
static const float RT_GLASS_F0 = 0.08f;
static const float RT_GLASS_F0_SHININESS = 0.25f;

// the curved triangles: a curved edge near the camera is cut in up to TESS_MAX_FACTOR segments, as many as keep
// them about TESS_ERROR_PIXELS off the curve on the screen, and they fade out to the flat triangles between these
// distances from the camera
static const float TESS_MAX_FACTOR = 16.0f;
static const float TESS_ERROR_PIXELS = 0.3f;
static const float TESS_FADE_START = 40.0f;
static const float TESS_FADE_END = 60.0f;

// an atomic's meshes drawn opaque first, up to this many
static const int32 MAX_ORDERED_MESHES = 64;

// the specular light's direction (the original's specularLight, a D3DLIGHT9)
static float s_specularDir[4];

// the screen space reflections' scene copy, librw's raster as the pipe's second texture, its depth levels' as the
// third, and what it was seen with: the camera's gl view projection without its position, the position (w 1) and the
// sky's colours
static rw::Texture* s_pSceneCopy;
static rw::Texture* s_pSceneLevels;
// a car asked for it since the last copy
static bool s_bSceneCopyWanted;
// optimisation: the settings an atomic's meshes read, once for CustomPipeRender's atomic
static thread_local bool s_bAtomicCached;
static thread_local int32 s_nAtomicReflectMode;
static thread_local bool s_bAtomicTrace;

struct SSceneSeen
{
    bool bValid;
    float viewProj[16];
    float camPos[4];
    float skyTop[4];
    float skyBottom[4];
};
// the main thread's, and as it was for the part a worker draws
static SSceneSeen s_sceneSeen, s_partSceneSeen;

static const SSceneSeen& GetSceneSeen()
{
    return rw::vk::inPart() ? s_partSceneSeen : s_sceneSeen;
}

void CustomPipeRegisterUniforms()
{
    if (u_pipeEnv >= 0)
        return;

    u_pipeEnv = rwpipe::registerUniform("u_pipeEnv", rwpipe::UNIFORM_VEC4);
    u_pipeEnvFactor = rwpipe::registerUniform("u_pipeEnvFactor", rwpipe::UNIFORM_VEC4);
    u_pipeEnvXform = rwpipe::registerUniform("u_pipeEnvXform", rwpipe::UNIFORM_VEC4);
    u_pipeSpec = rwpipe::registerUniform("u_pipeSpec", rwpipe::UNIFORM_VEC4);
    u_pipeSpecDir = rwpipe::registerUniform("u_pipeSpecDir", rwpipe::UNIFORM_VEC4);
    u_pipeCamNormal = rwpipe::registerUniform("u_pipeCamNormal", rwpipe::UNIFORM_MAT4);
    u_pipeWind = rwpipe::registerUniform("u_pipeWind", rwpipe::UNIFORM_VEC4);
    u_pipeSsrViewProj = rwpipe::registerUniform("u_pipeSsrViewProj", rwpipe::UNIFORM_MAT4);
    u_pipeSsrCamPos = rwpipe::registerUniform("u_pipeSsrCamPos", rwpipe::UNIFORM_VEC4);
    u_pipeSkyTop = rwpipe::registerUniform("u_pipeSkyTop", rwpipe::UNIFORM_VEC4);
    u_pipeSkyBottom = rwpipe::registerUniform("u_pipeSkyBottom", rwpipe::UNIFORM_VEC4);
    u_pipeRtFade = rwpipe::registerUniform("u_pipeRtFade", rwpipe::UNIFORM_VEC4);
}

bool CustomPipeOpen()
{
    if (s_pipeOpenCount++ > 0)
        return true;

    CustomPipeRegisterUniforms();

    struct Spirv
    {
        const rw::uint32* code;
        rw::uint32 size;
    };
    Spirv vs[2][2] = {
        {{pipe_vert_spv, sizeof(pipe_vert_spv)}, {pipe_fullLight_vert_spv, sizeof(pipe_fullLight_vert_spv)}},
        {{pipe_wind_vert_spv, sizeof(pipe_wind_vert_spv)}, {pipe_wind_fullLight_vert_spv, sizeof(pipe_wind_fullLight_vert_spv)}},
    };
    Spirv fs[NUM_PIPE_REFLECTS][2][2] = {
        {
            {{pipe_noAT_frag_spv, sizeof(pipe_noAT_frag_spv)}, {pipe_frag_spv, sizeof(pipe_frag_spv)}},
            {{pipe_stochastic_noAT_frag_spv, sizeof(pipe_stochastic_noAT_frag_spv)}, {pipe_stochastic_frag_spv, sizeof(pipe_stochastic_frag_spv)}},
        },
        {
            {{pipe_ssr_noAT_frag_spv, sizeof(pipe_ssr_noAT_frag_spv)}, {pipe_ssr_frag_spv, sizeof(pipe_ssr_frag_spv)}},
            {{pipe_ssr_stochastic_noAT_frag_spv, sizeof(pipe_ssr_stochastic_noAT_frag_spv)}, {pipe_ssr_stochastic_frag_spv, sizeof(pipe_ssr_stochastic_frag_spv)}},
        },
        {
            {{pipe_rt_noAT_frag_spv, sizeof(pipe_rt_noAT_frag_spv)}, {pipe_rt_frag_spv, sizeof(pipe_rt_frag_spv)}},
            {{pipe_rt_stochastic_noAT_frag_spv, sizeof(pipe_rt_stochastic_noAT_frag_spv)}, {pipe_rt_stochastic_frag_spv, sizeof(pipe_rt_stochastic_frag_spv)}},
        },
    };
    // the ray traced ones' ray queries need the device's
    s_bRtShaders = rw::vk::rtSupported();
    const int32 numReflects = s_bRtShaders ? NUM_PIPE_REFLECTS : PIPE_REFLECT_RT;
    for (int32 reflect = 0; reflect < numReflects; reflect++)
        for (int32 wind = 0; wind < 2; wind++)
            for (int32 light = 0; light < 2; light++)
                for (int32 stochastic = 0; stochastic < 2; stochastic++)
                    for (int32 alphaTest = 0; alphaTest < 2; alphaTest++)
                    {
                        const Spirv& frag = fs[reflect][stochastic][alphaTest];
                        rwpipe::Shader*& pShader = s_pipeShaders[reflect][wind][light][stochastic][alphaTest];
                        pShader = rwpipe::Shader::create(vs[wind][light].code, vs[wind][light].size, frag.code, frag.size);
                        if (!pShader && reflect == PIPE_REFLECT_RT)
                            s_bRtShaders = false;
                    }
    // the cars' curved triangles need the device's tessellation, the plain vertex shader feeds them. lit by pixel
    s_bTessShaders = false;
    if (rw::vk::tessellationSupported())
    {
        Spirv pixelFs[NUM_PIPE_REFLECTS][2][2] = {
            {
                {{pipe_pixel_noAT_frag_spv, sizeof(pipe_pixel_noAT_frag_spv)}, {pipe_pixel_frag_spv, sizeof(pipe_pixel_frag_spv)}},
                {{pipe_pixel_stochastic_noAT_frag_spv, sizeof(pipe_pixel_stochastic_noAT_frag_spv)}, {pipe_pixel_stochastic_frag_spv, sizeof(pipe_pixel_stochastic_frag_spv)}},
            },
            {
                {{pipe_pixel_ssr_noAT_frag_spv, sizeof(pipe_pixel_ssr_noAT_frag_spv)}, {pipe_pixel_ssr_frag_spv, sizeof(pipe_pixel_ssr_frag_spv)}},
                {{pipe_pixel_ssr_stochastic_noAT_frag_spv, sizeof(pipe_pixel_ssr_stochastic_noAT_frag_spv)},
                 {pipe_pixel_ssr_stochastic_frag_spv, sizeof(pipe_pixel_ssr_stochastic_frag_spv)}},
            },
            {
                {{pipe_pixel_rt_noAT_frag_spv, sizeof(pipe_pixel_rt_noAT_frag_spv)}, {pipe_pixel_rt_frag_spv, sizeof(pipe_pixel_rt_frag_spv)}},
                {{pipe_pixel_rt_stochastic_noAT_frag_spv, sizeof(pipe_pixel_rt_stochastic_noAT_frag_spv)},
                 {pipe_pixel_rt_stochastic_frag_spv, sizeof(pipe_pixel_rt_stochastic_frag_spv)}},
            },
        };
        s_bTessShaders = true;
        for (int32 reflect = 0; reflect < (s_bRtShaders ? NUM_PIPE_REFLECTS : PIPE_REFLECT_RT); reflect++)
            for (int32 light = 0; light < 2; light++)
                for (int32 stochastic = 0; stochastic < 2; stochastic++)
                    for (int32 alphaTest = 0; alphaTest < 2; alphaTest++)
                    {
                        const Spirv& frag = pixelFs[reflect][stochastic][alphaTest];
                        rwpipe::Shader*& pShader = s_pipeTessShaders[reflect][light][stochastic][alphaTest];
                        pShader = rwpipe::Shader::createTess(vs[0][light].code, vs[0][light].size, pipe_tesc_spv, sizeof(pipe_tesc_spv), pipe_tese_spv, sizeof(pipe_tese_spv),
                                                             frag.code, frag.size);
                        if (!pShader)
                            s_bTessShaders = false;
                    }
    }
    // the textures' set may come later, rw::vk::batchBegin waits for it
    if (rw::vk::batchSupported())
        s_pBatchShader = rwpipe::Shader::create(pipe_batch_vert_spv, sizeof(pipe_batch_vert_spv), pipe_batch_noAT_frag_spv, sizeof(pipe_batch_noAT_frag_spv));

    if (s_pBatchShader)
    {
        s_pBatchDepthShader = rwpipe::Shader::create(pipe_batch_depth_vert_spv, sizeof(pipe_batch_depth_vert_spv), pipe_batch_depth_frag_spv, sizeof(pipe_batch_depth_frag_spv));
        s_pCarBatchShaders[0] =
            rwpipe::Shader::create(pipe_batch_car_vert_spv, sizeof(pipe_batch_car_vert_spv), pipe_batch_car_noAT_frag_spv, sizeof(pipe_batch_car_noAT_frag_spv));
        s_pCarBatchShaders[1] = rwpipe::Shader::create(pipe_batch_car_vert_spv, sizeof(pipe_batch_car_vert_spv), pipe_batch_car_frag_spv, sizeof(pipe_batch_car_frag_spv));
    }

    // the env maps' are needed, and on vulkan the screen space reflections'
    rwpipe::Shader** ppShaders = &s_pipeShaders[0][0][0][0][0];
    const int32 numNeeded = NUM_PIPE_SHADERS / NUM_PIPE_REFLECTS * (PIPE_REFLECT_SSR + 1);
    for (int32 i = 0; i < numNeeded; i++)
    {
        if (!ppShaders[i])
            return false;
    }
    return true;
}

void CustomPipeClose()
{
    if (s_pipeOpenCount <= 0 || --s_pipeOpenCount > 0)
        return;

    // the rasters are librw's
    if (s_pSceneCopy)
    {
        s_pSceneCopy->raster = NULL;
        s_pSceneCopy->destroy();
        s_pSceneCopy = NULL;
    }
    if (s_pSceneLevels)
    {
        s_pSceneLevels->raster = NULL;
        s_pSceneLevels->destroy();
        s_pSceneLevels = NULL;
    }
    s_sceneSeen.bValid = false;

    rwpipe::Shader** ppShaders = &s_pipeShaders[0][0][0][0][0];
    for (int32 i = 0; i < NUM_PIPE_SHADERS; i++)
    {
        if (ppShaders[i])
        {
            ppShaders[i]->destroy();
            ppShaders[i] = NULL;
        }
    }
    s_bRtShaders = false;
    rwpipe::Shader** ppTessShaders = &s_pipeTessShaders[0][0][0][0];
    for (int32 i = 0; i < NUM_PIPE_TESS_SHADERS; i++)
    {
        if (ppTessShaders[i])
        {
            ppTessShaders[i]->destroy();
            ppTessShaders[i] = NULL;
        }
    }
    s_bTessShaders = false;
    if (s_pBatchShader)
    {
        s_pBatchShader->destroy();
        s_pBatchShader = NULL;
    }
    if (s_pBatchDepthShader)
    {
        s_pBatchDepthShader->destroy();
        s_pBatchDepthShader = NULL;
    }
    s_bBatching = false;
    // the camera may go with the engine
    rw::vk::setTessellation(NULL, TESS_MAX_FACTOR, TESS_ERROR_PIXELS, TESS_FADE_START, TESS_FADE_END);
}

void CustomPipeUpdateWind()
{
    ZoneScopedN("CustomPipeUpdateWind");
    const float freq = 0.01f;
    s_windPos[0] = fmodf(s_windPos[0] + (freq + freq * g_renderEnv.windDir.x) * CTimer::ms_fTimeStep, WIND_PERIOD);
    s_windPos[1] = fmodf(s_windPos[1] + (freq + freq * g_renderEnv.windDir.y) * CTimer::ms_fTimeStep, WIND_PERIOD);
}

// the wind's uniform for an atomic: the noise offset by its position, so neighbours don't sway as one, and its
// strength faded with the distance from the camera, if there's one
static void GetWindParams(const rw::V3d& pos, const rw::V3d* pCamPos, float* pParams)
{
    float strength = (2.0f + 1.5f * g_renderEnv.wind) * g_renderSettings.vegetationSway;
    if (pCamPos)
    {
        const rw::V3d& cam = *pCamPos;
        float dist = sqrtf((pos.x - cam.x) * (pos.x - cam.x) + (pos.y - cam.y) * (pos.y - cam.y) + (pos.z - cam.z) * (pos.z - cam.z));
        if (dist >= WIND_FADE_END)
            strength = 0.0f;
        else if (dist > WIND_FADE_START)
            strength *= (WIND_FADE_END - dist) / (WIND_FADE_END - WIND_FADE_START);
    }
    pParams[0] = fmodf(s_windPos[0] + fmodf(pos.x, WIND_PERIOD) + WIND_PERIOD, WIND_PERIOD);
    pParams[1] = fmodf(s_windPos[1] + fmodf(pos.y, WIND_PERIOD) + WIND_PERIOD, WIND_PERIOD);
    pParams[2] = strength;
    pParams[3] = 0.0f;
}

static void SetWindParams(const rwpipe::DrawItem* pItem)
{
    rw::Camera* pCamera = rw::vk::currentCamera();
    float params[4];
    GetWindParams(pItem->world.pos, pCamera ? &pCamera->getFrame()->getLTM()->pos : NULL, params);
    rwpipe::setUniform(u_pipeWind, params);
}

static bool IsSwaying(const rwpipe::DrawItem* pItem)
{
    return g_renderSettings.bVegetationWind && (pItem->appFlags & PIPE_ITEM_WIND_SHADED);
}

void CustomPipeUpdateTessellation()
{
    ZoneScopedN("CustomPipeUpdateTessellation");
    // the main camera's only, the mirrors' and the shadows' stay flat
    const bool on = g_renderSettings.bTessellation;
    rw::vk::setTessellation(on ? Scene.camera : NULL, TESS_MAX_FACTOR, TESS_ERROR_PIXELS, TESS_FADE_START, TESS_FADE_END);
}

bool CustomPipeIsTessellated(float dist)
{
    // a vehicle's further end
    return g_renderSettings.bTessellation && dist < TESS_FADE_END + 10.0f;
}

bool CustomPipeGetWindParams(rw::Atomic* pAtomic, const rw::V3d& camPos, float* pParams)
{
    // only CustomPipeRender sways them, the pipes CustomPipeCreate made
    const rw::ObjPipeline* pPipe = pAtomic->pipeline;
    if (!g_renderSettings.bVegetationWind || !IsAtomicWindShaded(pAtomic) || pPipe == NULL ||
        (pPipe->pluginID != CUSTOM_BUILDING_PIPE_ID && pPipe->pluginID != CUSTOM_BUILDING_DN_PIPE_ID && pPipe->pluginID != CUSTOM_CAR_ENVMAP_PIPE_ID))
        return false;
    GetWindParams(pAtomic->getFrame()->getLTM()->pos, &camPos, pParams);
    return pParams[2] > 0.0f;
}

void CustomPipeSetSpecularLight(const rw::V3d& dir)
{
    s_specularDir[0] = dir.x;
    s_specularDir[1] = dir.y;
    s_specularDir[2] = dir.z;
    s_specularDir[3] = 0.0f;
}

// world normals to d3d's camera space: x = -right, y = up, z = at (rw's camera looks down at, its right points left)
static void SetCameraNormalMatrix()
{
    float m[16] = {0.0f};
    rw::Camera* pCamera = rw::vk::currentCamera();
    if (pCamera)
    {
        const rw::Matrix* pLtm = pCamera->getFrame()->getLTM();
        m[0] = -pLtm->right.x;
        m[4] = -pLtm->right.y;
        m[8] = -pLtm->right.z;
        m[1] = pLtm->up.x;
        m[5] = pLtm->up.y;
        m[9] = pLtm->up.z;
        m[2] = pLtm->at.x;
        m[6] = pLtm->at.y;
        m[10] = pLtm->at.z;
    }
    m[15] = 1.0f;
    rwpipe::setUniform(u_pipeCamNormal, m);
}

static thread_local ePipeMeshes s_meshes = PIPE_MESHES_ALL;
static thread_local bool s_bSkippedAlpha;

void CustomPipeSetMeshes(ePipeMeshes meshes)
{
    s_meshes = meshes;
    s_bSkippedAlpha = false;
}

bool CustomPipeSkippedAlpha()
{
    return s_bSkippedAlpha;
}

// blended, as the mesh loop below sets it up
static bool IsMeshAlpha(const rwpipe::InstanceData* pInst, const rwpipe::DrawMesh* pMesh, uint32 flags, bool noLighting, bool wind)
{
    if ((pInst->vertexAlpha && !wind) || pMesh->color.alpha != 0xFF)
        return true;
    rw::Texture* pTexture = pMesh->texture;
    return !noLighting && (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) && pTexture && pTexture->raster && rwpipe::rasterHasAlpha(pTexture->raster);
}

void CustomPipeTake(rw::Atomic* pAtomic, rwpipe::DrawItem* pItem)
{
    pItem->appFlags = s_meshes;
    if (IsAtomicWindShaded(pAtomic))
        pItem->appFlags |= PIPE_ITEM_WIND_SHADED;
    if (rw::vk::drawSwaps.numMaterials > 0)
        pItem->appFlags |= PIPE_ITEM_SWAPPED;

    const rwpipe::InstanceDataHeader* pHeader = pItem->header;
    if (s_meshes != PIPE_MESHES_OPAQUE || s_bSkippedAlpha || pHeader->numMeshes > MAX_ORDERED_MESHES)
        return;
    const bool noLighting = !(pItem->flags & (rw::Geometry::LIGHT | rw::Geometry::PRELIT));
    const bool wind = IsSwaying(pItem);
    for (uint32 i = 0; i < pHeader->numMeshes && !s_bSkippedAlpha; i++)
        s_bSkippedAlpha = IsMeshAlpha(&pHeader->inst[i], &pItem->meshes[i], pItem->flags, noLighting, wind);
}

void CustomPipeBatchBegin()
{
    s_bBatching = s_pBatchShader && rw::vk::batchBegin(s_pBatchShader);
    s_bBatchStochastic = g_renderSettings.bTextureVariation;
    s_bBatchWind = g_renderSettings.bVegetationWind;
    s_bBatchTrace = CustomPipeCanTraceReflections();
    if (s_bBatching)
        SetCameraNormalMatrix();
}

void CustomPipeBatchEnd()
{
    if (s_bBatching)
        rw::vk::batchEnd();
    s_bBatching = false;
}

// pipe_batch.frag's record flags
#define BATCH_STOCHASTIC 1
// a vehicle's env map mode from this bit
#define BATCH_ENV_SHIFT 1

// how a building's mesh is batched: the blended ones wait, what has specular light or another env map than
// PIPE_ENV_NORMAL isn't batched. nor are env maps when glass near the camera is traced, it's by distance
static int32 BatchMeshCB(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* pHeader, rwpipe::InstanceData* pInst, rwpipe::BatchMesh* pMesh)
{
    static const rw::RGBA white = {255, 255, 255, 255};

    const uint32 flags = pItem->flags;
    const rwpipe::DrawMesh* pDrawn = rwpipe::drawMesh(pItem, pHeader, pInst);
    if (IsMeshAlpha(pInst, pDrawn, flags, false, false))
        return rwpipe::BATCH_MESH_SKIP;

    CPipeMeshParams params;
    memset(&params, 0, sizeof(params));
    s_batchGetParams(pItem, pInst, &params, &pMesh->color);
    if ((flags & rw::Geometry::LIGHT) && params.fSpecular > 0.0f)
        return rwpipe::BATCH_MESH_NONE;
    if (params.envMode != PIPE_ENV_NONE)
    {
        if (params.envMode != PIPE_ENV_NORMAL || s_bBatchTrace)
            return rwpipe::BATCH_MESH_NONE;
        pMesh->envTexture = params.pEnvTexture;
        pMesh->envFactor[0] = params.envFactor[0];
        pMesh->envFactor[1] = params.envFactor[1];
        pMesh->envFactor[2] = params.envFactor[2];
        pMesh->envFactor[3] = params.envFactorDiffuse ? 1.0f : 0.0f;
    }

    if (!(flags & rw::Geometry::MODULATE))
        pMesh->color = white;
    pMesh->texture = (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) ? pDrawn->texture : NULL;
    if (s_bBatchStochastic && IsTextureStochastic(pDrawn->texture))
        pMesh->flags = BATCH_STOCHASTIC;
    return rwpipe::BATCH_MESH_DRAW;
}

// optimisation: a plain building's opaque meshes as records of an indirect draw, made once for its geometry, without
// the uniforms and textures CustomPipeRender sets for each. what sways or BatchMeshCB turns down is drawn as usual
static bool BatchItem(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams)
{
    const uint32 pipeId = pItem->pipeline->pluginID;
    if (pipeId != CUSTOM_BUILDING_PIPE_ID && pipeId != CUSTOM_BUILDING_DN_PIPE_ID)
        return false;
    // its blended meshes aren't left out then
    if (pHeader->numMeshes > MAX_ORDERED_MESHES)
        return false;
    // the geometry's cache is its scene model's too, an object's own materials aren't for it
    if (s_bSceneOn && (pItem->appFlags & PIPE_ITEM_SWAPPED))
        return false;
    // unlit ones are black
    if (!(pItem->flags & (rw::Geometry::LIGHT | rw::Geometry::PRELIT)) || (s_bBatchWind && (pItem->appFlags & PIPE_ITEM_WIND_SHADED)))
        return false;
    rwpipe::lightingCB(pItem);
    s_batchGetParams = getParams;
    // what BatchMeshCB chose with
    const uint32 gen = (s_bBatchStochastic ? 1 : 0) | (s_bBatchTrace ? 2 : 0);
    rw::bool32 bSkippedAlpha = FALSE;
    return rw::vk::batchAtomic(pItem, pHeader, BatchMeshCB, gen, &bSkippedAlpha) != FALSE;
}

bool CustomPipeCarBatchBegin()
{
    s_carBlended.clear();
    // the reflections that need more than a record's
    if (!s_pCarBatchShaders[0] || !s_pCarBatchShaders[1] || CustomPipeGetReflectionMode() != 0 || !rw::vk::batchBegin(s_pCarBatchShaders[0]))
        return false;
    SetCameraNormalMatrix();
    rwpipe::setUniform(u_pipeSpecDir, s_specularDir);
    s_bCarBatching = true;
    return true;
}

void CustomPipeCarBatchEnd()
{
    s_bCarBatching = false;
    rw::vk::batchEnd();
}

int32 CustomPipeGetNumCarBlended()
{
    return (int32)s_carBlended.size();
}

void CustomPipeRenderCarBlended(int32 first, int32 last)
{
    if (first >= last)
        return;
    const int32 alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
    const int32 zWrite = rw::GetRenderState(rw::ZWRITEENABLE);
    const int32 cullMode = rw::GetRenderState(rw::CULLMODE);
    for (int32 i = first; i < last; i++)
    {
        const SCarBlended& mesh = s_carBlended[i];
        rw::SetRenderState(rw::ALPHATESTREF, mesh.alphaRef);
        rw::SetRenderState(rw::ZWRITEENABLE, mesh.zWrite);
        rw::SetRenderState(rw::CULLMODE, mesh.cullMode);
        rw::vk::batchDrawRecord(s_pCarBatchShaders[1], &mesh.record);
    }
    rw::SetRenderState(rw::ALPHATESTREF, alphaRef);
    rw::SetRenderState(rw::ZWRITEENABLE, zWrite);
    rw::SetRenderState(rw::CULLMODE, cullMode);
}

// optimisation: a vehicle's meshes as records, the opaque ones of all of them are a few indirect draws then. as
// CustomPipeRender draws them, false if one can't be. the ones before it are drawn twice then, the same
static bool BatchCar(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams)
{
    static const rw::RGBA black = {0, 0, 0, 255}, white = {255, 255, 255, 255};

    const uint32 flags = pItem->flags;
    const bool lighting = (flags & rw::Geometry::LIGHT) != 0;
    const bool noLighting = !lighting && !(flags & rw::Geometry::PRELIT);
    rwpipe::lightingCB(pItem);

    // the solid ones or the blended ones only, as CustomPipeRender's order below has them
    uint32 meshes = pItem->appFlags & PIPE_ITEM_MESHES;
    if (pHeader->numMeshes > MAX_ORDERED_MESHES)
    {
        if (meshes == PIPE_MESHES_ALPHA)
            return true;
        meshes = PIPE_MESHES_ALL;
    }

    const size_t firstBlended = s_carBlended.size();
    for (int32 i = 0; i < (int32)pHeader->numMeshes; i++)
    {
        rwpipe::InstanceData* pInst = &pHeader->inst[i];
        const rwpipe::DrawMesh* pDrawn = &pItem->meshes[i];
        const bool bBlended = IsMeshAlpha(pInst, pDrawn, flags, noLighting, false);
        if (meshes != PIPE_MESHES_ALL && bBlended != (meshes == PIPE_MESHES_ALPHA))
            continue;
        CPipeMeshParams params;
        memset(&params, 0, sizeof(params));
        rw::RGBA colour = pDrawn->color;
        getParams(pItem, pInst, &params, &colour);

        rwpipe::BatchMesh mesh = {};
        mesh.color = (flags & rw::Geometry::MODULATE) ? colour : white;
        if (lighting)
        {
            mesh.specular = params.fSpecular;
            mesh.specularPower = params.fSpecPower;
        }
        if (noLighting)
            mesh.color = black;
        else
        {
            if (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2))
                mesh.texture = pDrawn->texture;
            mesh.envTexture = params.envMode != PIPE_ENV_NONE ? params.pEnvTexture : NULL;
            memcpy(mesh.envFactor, params.envFactor, sizeof(mesh.envFactor));
            memcpy(mesh.envXform, params.envXform, sizeof(mesh.envXform));
            mesh.flags = params.envMode << BATCH_ENV_SHIFT;
            if (g_renderSettings.bTextureVariation && IsTextureStochastic(mesh.texture))
                mesh.flags |= BATCH_STOCHASTIC;
        }

        SCarBlended blended;
        if (!rw::vk::batchMesh(pItem, pHeader, pInst, &mesh, bBlended ? &blended.record : NULL))
        {
            s_carBlended.resize(firstBlended);
            return false;
        }
        if (bBlended)
        {
            blended.alphaRef = rw::GetRenderState(rw::ALPHATESTREF);
            blended.zWrite = rw::GetRenderState(rw::ZWRITEENABLE);
            blended.cullMode = rw::GetRenderState(rw::CULLMODE);
            s_carBlended.push_back(blended);
        }
    }
    return true;
}

void CustomPipeSetBatchParams(uint32 pipeId, CustomPipeMeshParamsCB getParams)
{
    if (pipeId == CUSTOM_BUILDING_PIPE_ID)
        s_buildingParams = getParams;
    else if (pipeId == CUSTOM_BUILDING_DN_PIPE_ID)
        s_buildingDNParams = getParams;
}

bool CustomPipeSceneBegin()
{
    s_bSceneOn = false;
    if (!s_pBatchShader)
        return false;
    if (!rw::vk::sceneInit(gpuscene_comp_spv, sizeof(gpuscene_comp_spv)))
        return false;
    // as the main camera's CustomPipeBatchBegin chooses
    s_bSceneStochastic = g_renderSettings.bTextureVariation;
    s_bSceneWind = g_renderSettings.bVegetationWind;
    s_bSceneTrace = s_bRtShaders && CustomPipeGetReflectionMode() == 2 && rw::vk::rtReflectionsReady();
    s_bSceneOn = true;
    return true;
}

int32 CustomPipeSceneModel(rw::Atomic* pAtomic)
{
    return CustomPipeSceneModel(pAtomic, NULL);
}

int32 CustomPipeSceneModel(rw::Atomic* pAtomic, rw::vk::BatchCache** ppCache)
{
    if (!s_bSceneOn || !pAtomic->pipeline || !pAtomic->geometry)
        return -1;
    const uint32 pipeId = pAtomic->pipeline->pluginID;
    CustomPipeMeshParamsCB getParams = pipeId == CUSTOM_BUILDING_PIPE_ID ? s_buildingParams : pipeId == CUSTOM_BUILDING_DN_PIPE_ID ? s_buildingDNParams : NULL;
    if (!getParams)
        return -1;
    // as BatchItem's
    const uint32 flags = rw::vk::drawFlags(pAtomic->geometry);
    if (!(flags & (rw::Geometry::LIGHT | rw::Geometry::PRELIT)) || (flags & rw::Geometry::NATIVE) || (s_bSceneWind && IsAtomicWindShaded(pAtomic)))
        return -1;
    rwpipe::InstanceDataHeader* pHeader = (rwpipe::InstanceDataHeader*)pAtomic->geometry->instData;
    if (!pHeader)
        return -1;
    const bool bStochastic = s_bBatchStochastic, bTrace = s_bBatchTrace;
    const CustomPipeMeshParamsCB oldParams = s_batchGetParams;
    s_bBatchStochastic = s_bSceneStochastic;
    s_bBatchTrace = s_bSceneTrace;
    s_batchGetParams = getParams;
    const uint32 gen = (s_bSceneStochastic ? 1 : 0) | (s_bSceneTrace ? 2 : 0);
    const int32 model = ppCache ? rw::vk::sceneModel(pAtomic, pHeader, BatchMeshCB, gen, ppCache) : rw::vk::sceneModel(pAtomic, pHeader, BatchMeshCB, gen);
    s_bBatchStochastic = bStochastic;
    s_bBatchTrace = bTrace;
    s_batchGetParams = oldParams;
    return model;
}

void CustomPipeSceneDraw(int32 group)
{
    if (!s_bSceneOn || !s_pBatchShader)
        return;
    SetCameraNormalMatrix();
    rw::vk::sceneDraw(group, s_pBatchShader);
}

void CustomPipeSceneDrawDepth(int32 group)
{
    if (s_bSceneOn && s_pBatchDepthShader)
        rw::vk::sceneDraw(group, s_pBatchDepthShader);
}

void CustomPipeRender(const rwpipe::DrawItem* pItem, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams)
{
    ZoneScopedN("CustomPipeRender");
    static const rw::RGBA black = {0, 0, 0, 255};

    // only what waits for the blended ones, all that's solid
    const bool bCar = pItem->pipeline->pluginID == CUSTOM_CAR_ENVMAP_PIPE_ID;
    if (s_bCarBatching && bCar && BatchCar(pItem, pHeader, getParams))
        return;
    const uint32 meshes = pItem->appFlags & PIPE_ITEM_MESHES;
    // a part's go where it is, the batch is the main thread's
    if (!rw::vk::inPart() && s_bBatching && meshes == PIPE_MESHES_OPAQUE && BatchItem(pItem, pHeader, getParams))
        return;

    const uint32 flags = pItem->flags;
    rwpipe::setWorldMatrix(&pItem->world);
    const int32 vsBits = rwpipe::lightingCB(pItem);
    const bool bStochasticOn = g_renderSettings.bTextureVariation;
    s_nAtomicReflectMode = CustomPipeGetReflectionMode();
    s_bAtomicTrace = CustomPipeCanTraceReflections();
    s_bAtomicCached = true;
    // the original reads d3d's lighting state, which rw's lighting callback turns on for geometry with normals and lights
    const bool lighting = (flags & rw::Geometry::LIGHT) != 0;
    const bool noLighting = !lighting && !(flags & rw::Geometry::PRELIT);

    SetCameraNormalMatrix();
    rwpipe::setUniform(u_pipeSpecDir, s_specularDir);

    const bool wind = IsSwaying(pItem);
    if (wind)
        SetWindParams(pItem);

    // the cars' curved triangles near the camera
    const bool tess = s_bTessShaders && !wind && bCar && rw::vk::setupTessellation(pItem, pHeader);

    rwpipe::setupVertexInput(pHeader);

    // optimisation: the opaque meshes first, then the blended ones, so the shader and blend change once at most
    const int32 numMeshes = pHeader->numMeshes;
    int32 order[MAX_ORDERED_MESHES];
    bool alpha[MAX_ORDERED_MESHES];
    const bool bOrdered = numMeshes <= MAX_ORDERED_MESHES;
    int32 numOpaque = 0;
    if (bOrdered)
    {
        for (int32 i = 0; i < numMeshes; i++)
        {
            alpha[i] = IsMeshAlpha(&pHeader->inst[i], &pItem->meshes[i], flags, noLighting, wind);
            if (!alpha[i])
                order[numOpaque++] = i;
        }
        for (int32 i = 0, j = numOpaque; i < numMeshes; i++)
        {
            if (alpha[i])
                order[j++] = i;
        }
    }

    // all of them past the order's room
    int32 first = 0, last = numMeshes;
    if (bOrdered && meshes == PIPE_MESHES_OPAQUE)
        last = numOpaque;
    else if (meshes == PIPE_MESHES_ALPHA)
        first = bOrdered ? numOpaque : numMeshes;

    for (int32 k = first; k < last; k++)
    {
        rwpipe::InstanceData* pInst = &pHeader->inst[bOrdered ? order[k] : k];
        const rwpipe::DrawMesh* pDrawn = rwpipe::drawMesh(pItem, pHeader, pInst);

        CPipeMeshParams params;
        memset(&params, 0, sizeof(params));
        rw::Texture* pTexture = pDrawn->texture;
        rw::RGBA colour = pDrawn->color;
        const bool bMaterialAlpha = colour.alpha != 0xFF;
        getParams(pItem, pInst, &params, &colour);

        if (!lighting)
        {
            params.fSpecular = 0.0f;
            params.fSpecPower = 0.0f;
        }

        if (noLighting)
        {
            // the original draws these black, with no texture
            rwpipe::setMaterial(black, pDrawn->surfaceProps);
            rwpipe::setTexture(0, NULL);
            params.envMode = PIPE_ENV_NONE;
        }
        else
        {
            rwpipe::setMaterial(flags, colour, pDrawn->surfaceProps);
            rwpipe::setTexture(0, (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) ? pTexture : NULL);
        }

        float env[4] = {(float)params.envMode, params.envFactorDiffuse ? 1.0f : 0.0f, params.rtStrength, params.rtF0};
        float spec[4] = {params.fSpecular, params.fSpecPower, 0.0f, 0.0f};
        rwpipe::setUniform(u_pipeEnv, env);
        rwpipe::setUniform(u_pipeEnvFactor, params.envFactor);
        rwpipe::setUniform(u_pipeEnvXform, params.envXform);
        rwpipe::setUniform(u_pipeSpec, spec);
        if (params.envMode == PIPE_ENV_SSR)
        {
            const SSceneSeen& seen = GetSceneSeen();
            rwpipe::setUniform(u_pipeSsrViewProj, seen.viewProj);
            rwpipe::setUniform(u_pipeSsrCamPos, seen.camPos);
            rwpipe::setUniform(u_pipeSkyTop, seen.skyTop);
            rwpipe::setUniform(u_pipeSkyBottom, seen.skyBottom);
            rwpipe::setTexture(2, s_pSceneLevels);
        }
        if (params.envMode == PIPE_ENV_RT)
        {
            float fade[4] = {params.rtFade[0], params.rtFade[1], params.pEnvTexture ? 1.0f : 0.0f, 0.0f};
            rwpipe::setUniform(u_pipeRtFade, fade);
        }
        if (params.envMode != PIPE_ENV_NONE)
        {
            rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::WRAP);
            rwpipe::setTexture(1, params.pEnvTexture);
        }

        // a wind atomic's vertex alpha is its sway mask
        rw::SetRenderState(rw::VERTEXALPHA, (pInst->vertexAlpha && !wind) || bMaterialAlpha);

        // the specular light is a directional, so it needs the shader with all lights
        const bool fullLight = (vsBits & rwpipe::VSLIGHT_MASK) != 0 || params.fSpecular > 0.0f;
        const bool stochastic = bStochasticOn && IsTextureStochastic(pTexture);
        const int32 alphaTest = rwpipe::getAlphaTest() ? 1 : 0;
        const int32 reflect = params.envMode == PIPE_ENV_RT ? PIPE_REFLECT_RT : params.envMode == PIPE_ENV_SSR ? PIPE_REFLECT_SSR : PIPE_REFLECT_ENV;
        if (tess)
        {
            s_pipeTessShaders[reflect][fullLight][stochastic][alphaTest]->use();
            rw::vk::drawInstTess(pHeader, pInst);
        }
        else
        {
            s_pipeShaders[reflect][wind][fullLight][stochastic][alphaTest]->use();
            rwpipe::drawInst(pHeader, pInst);
        }

        if (params.envMode != PIPE_ENV_NONE)
            rwpipe::setTexture(1, NULL);
        if (params.envMode == PIPE_ENV_SSR)
            rwpipe::setTexture(2, NULL);
    }

    rwpipe::teardownVertexInput(pHeader);
    s_bAtomicCached = false;
}

rwpipe::ObjPipeline* CustomPipeCreate(uint32 pipeId, void (*renderCB)(const rwpipe::DrawItem*, rwpipe::InstanceDataHeader*), void (*takeCB)(rw::Atomic*, rwpipe::DrawItem*))
{
    if (!CustomPipeOpen())
        return NULL;

    rwpipe::ObjPipeline* pipe = rwpipe::ObjPipeline::create();
    if (!pipe)
        return NULL;

    pipe->instanceCB = rwpipe::defaultInstanceCB;
    pipe->uninstanceCB = rwpipe::defaultUninstanceCB;
    pipe->renderCB = renderCB;
    pipe->takeCB = takeCB;
    pipe->pluginID = pipeId;
    pipe->pluginData = pipeId;
    return pipe;
}

void CustomPipeTakeSceneCopy()
{
    s_sceneSeen.bValid = false;
    rw::Camera* pCamera = rw::vk::currentCamera();
    if (CustomPipeGetReflectionMode() != 1 || pCamera == NULL || !rw::vk::isCurrentCamera(Scene.camera))
        return;
    // optimisation: none when no car was drawn to reflect it this frame, one coming into view has its env map a frame
    const bool bWanted = s_bSceneCopyWanted;
    s_bSceneCopyWanted = false;
    if (!bWanted)
        return;
    CRenderZone zone("CustomPipeTakeSceneCopy");

    rw::Raster* pRaster = rw::vk::sceneCopy();
    if (!s_pSceneCopy && pRaster)
    {
        s_pSceneCopy = rw::Texture::create(NULL);
        if (!s_pSceneCopy)
            return;
        s_pSceneCopy->setFilter(rw::Texture::LINEAR);
        s_pSceneCopy->setAddressU(rw::Texture::CLAMP);
        s_pSceneCopy->setAddressV(rw::Texture::CLAMP);
    }
    if (s_pSceneCopy)
        s_pSceneCopy->raster = pRaster;
    if (!pRaster)
        return;
    // fetched, not filtered
    if (!s_pSceneLevels)
    {
        s_pSceneLevels = rw::Texture::create(NULL);
        if (!s_pSceneLevels)
            return;
        s_pSceneLevels->setFilter(rw::Texture::NEAREST);
        s_pSceneLevels->setAddressU(rw::Texture::CLAMP);
        s_pSceneLevels->setAddressV(rw::Texture::CLAMP);
    }
    s_pSceneLevels->raster = rw::vk::sceneCopyLevels();

    // the world relative to the camera to its gl clip space, as the shader's u_proj * u_view without the position
    const float* proj = (const float*)&pCamera->devProj;
    float view[16];
    memcpy(view, &pCamera->devView, sizeof(view));
    view[12] = view[13] = view[14] = 0.0f;
    for (int32 c = 0; c < 4; c++)
    {
        for (int32 r = 0; r < 4; r++)
        {
            float sum = 0.0f;
            for (int32 k = 0; k < 4; k++)
                sum += proj[k * 4 + r] * view[c * 4 + k];
            s_sceneSeen.viewProj[c * 4 + r] = sum;
        }
    }
    const rw::V3d& pos = pCamera->getFrame()->getLTM()->pos;
    s_sceneSeen.camPos[0] = pos.x;
    s_sceneSeen.camPos[1] = pos.y;
    s_sceneSeen.camPos[2] = pos.z;
    s_sceneSeen.camPos[3] = 1.0f;
    s_sceneSeen.skyTop[0] = g_renderEnv.skyTop[0] / 255.0f;
    s_sceneSeen.skyTop[1] = g_renderEnv.skyTop[1] / 255.0f;
    s_sceneSeen.skyTop[2] = g_renderEnv.skyTop[2] / 255.0f;
    s_sceneSeen.skyTop[3] = 1.0f;
    s_sceneSeen.skyBottom[0] = g_renderEnv.skyBottom[0] / 255.0f;
    s_sceneSeen.skyBottom[1] = g_renderEnv.skyBottom[1] / 255.0f;
    s_sceneSeen.skyBottom[2] = g_renderEnv.skyBottom[2] / 255.0f;
    s_sceneSeen.skyBottom[3] = 1.0f;
    s_sceneSeen.bValid = true;
}

void CustomPipePreparePart()
{
    s_partSceneSeen = s_sceneSeen;
    if (CustomPipeGetReflectionMode() != 1)
        return;
    s_bSceneCopyWanted = true;
    if (s_sceneSeen.bValid)
    {
        rw::vk::preparePartRaster(s_pSceneCopy->raster);
        rw::vk::preparePartRaster(s_pSceneLevels->raster);
    }
}

rw::Texture* CustomPipeGetSceneCopy()
{
    // other cameras (the mirrors', the model previews') don't see what the copy saw
    const int32 mode = s_bAtomicCached ? s_nAtomicReflectMode : CustomPipeGetReflectionMode();
    if (!rw::vk::isCurrentCamera(Scene.camera) || mode != 1)
        return NULL;
    // CustomPipePreparePart asks for it for a part
    if (!rw::vk::inPart())
        s_bSceneCopyWanted = true;
    if (!GetSceneSeen().bValid)
        return NULL;
    return s_pSceneCopy;
}

int32 CustomPipeGetReflectionMode()
{
    return g_renderSettings.reflections;
}

bool CustomPipeCanTraceReflections()
{
    if (s_bAtomicCached)
        return s_bAtomicTrace;
    // the other cameras (the mirrors', the model previews') come before the build or aren't the world's
    return s_bRtShaders && CustomPipeGetReflectionMode() == 2 && rw::vk::isCurrentCamera(Scene.camera) && rw::vk::rtReflectionsReady();
}

void CustomPipeTraceGlass(const rwpipe::DrawItem* pItem, CPipeMeshParams* pParams, float fShininess)
{
    if (!CustomPipeCanTraceReflections())
        return;
    // optimisation: what's all further keeps the env map's shader
    const rw::Sphere* pSphere = &pItem->sphere;
    const rw::V3d& cam = rw::vk::currentCamera()->getFrame()->getLTM()->pos;
    rw::V3d dist = {pSphere->center.x - cam.x, pSphere->center.y - cam.y, pSphere->center.z - cam.z};
    if (sqrtf(dist.x * dist.x + dist.y * dist.y + dist.z * dist.z) - pSphere->radius >= RT_GLASS_RANGE)
        return;
    pParams->envMode = PIPE_ENV_RT;
    pParams->rtStrength = MIN(fShininess * RT_GLASS_STRENGTH * g_renderSettings.glassReflections, 1.0f);
    pParams->rtF0 = RT_GLASS_F0 + RT_GLASS_F0_SHININESS * fShininess;
    pParams->rtFade[0] = RT_GLASS_FADE_START;
    pParams->rtFade[1] = RT_GLASS_RANGE;
}

rw::Texture* GetFXMatEnvTexture(rw::Material* pMaterial)
{
    if (!pMaterial)
        return NULL;

    rw::MatFX* pMatFX = rw::MatFX::get(pMaterial);
    if (!pMatFX)
        return NULL;

    return pMatFX->getEnvTexture();
}
