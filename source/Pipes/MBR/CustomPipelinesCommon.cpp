// the render code the three custom pipelines share: their render callbacks call CustomPipeRender. The shader does
// the original's d3d9 fixed-function material, extra specular light and env map texture stages per vertex and pixel
#include "CustomPipelinesCommon.h"

#ifdef RW_METAL
#include "../../Core/ExtraSettings.h"
#include "../../RwStuff/WindPlugin.h"
#include <cmath>
#include <vector>

static float BuildingLightFactor(rw::Light* light, const rw::V3d& normal, const rw::V3d& position)
{
    const auto* frame = light->getFrame()->getLTM();
    if (light->getType() == rw::Light::DIRECTIONAL)
        return fmaxf(0.0f, -rw::dot(normal, frame->at));

    auto dir = rw::sub(position, frame->pos);
    const float distance = rw::length(dir);
    if (distance <= 0.0f || distance >= light->radius)
        return 0.0f;
    dir = rw::scale(dir, 1.0f / distance);
    float factor = fmaxf(0.0f, -rw::dot(normal, dir)) * (1.0f - distance / light->radius);
    if (light->getType() != rw::Light::POINT)
    {
        const float cone = rw::dot(dir, frame->at) + light->minusCosAngle;
        if (cone < 0.0f)
            return 0.0f;
        if (light->getType() == rw::Light::SOFTSPOT && light->minusCosAngle > -1.0f)
            factor *= cone / (1.0f + light->minusCosAngle);
    }
    return factor;
}

void CustomPipeRenderBuilding(rw::ObjPipeline*, rw::Atomic* atomic)
{
    CustomPipeRenderLit(atomic, nullptr);
}

void CustomPipeRenderLit(rw::Atomic* atomic, rw::metal::EnvironmentCallback environment)
{
    auto* geom = atomic ? atomic->geometry : nullptr;
    if (!geom || !atomic->getFrame() || geom->numVertices <= 0 || geom->numVertices > 65536 ||
        !geom->morphTargets || geom->numMorphTargets < 1 || !geom->morphTargets[0].vertices)
        return;

    const auto flags = geom->flags;
    auto* colors = geom->colors;
    const bool prelit = (flags & rw::Geometry::PRELIT) && colors;
    const bool lighting = flags & rw::Geometry::LIGHT;
    const bool wind = !environment && CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) && IsAtomicWindShaded(atomic);
    const bool textured = (lighting || prelit) && (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2));
    const bool modulate = environment || ((lighting || prelit) && (flags & rw::Geometry::MODULATE));
    auto& materials = geom->matList;
    static thread_local std::vector<rw::RGBA> shaded;
    if (lighting || !prelit || wind)
    {
        rw::WorldLights lights{};
        rw::Light* directionals[8];
        rw::Light* locals[8];
        if (lighting && rw::engine->currentWorld)
        {
            lights.directionals = directionals;
            lights.locals = locals;
            lights.numDirectionals = lights.numLocals = 8;
            ((rw::World*)rw::engine->currentWorld)->enumerateLights(atomic, &lights);
        }

        shaded.resize(geom->numVertices);
        const auto& target = geom->morphTargets[0];
        const auto* world = atomic->getFrame()->getLTM();
        auto shade = [&](int32 i, rw::Material* material) {
            if (i < 0 || i >= geom->numVertices)
                return;
            auto& color = shaded[i];
            color = prelit ? colors[i] : rw::RGBA{0, 0, 0, 255};
            if (wind)
                color.alpha = 255;
            if (!lighting || !material)
                return;
            const auto& surface = material->surfaceProps;
            rw::RGBAf light = lights.ambient;
            light.red *= surface.ambient;
            light.green *= surface.ambient;
            light.blue *= surface.ambient;
            if (target.normals && (lights.numDirectionals || lights.numLocals))
            {
                rw::V3d normal, position{};
                rw::V3d::transformVectors(&normal, &target.normals[i], 1, world);
                if (lights.numLocals)
                    rw::V3d::transformPoints(&position, &target.vertices[i], 1, world);
                const float lengthSq = rw::dot(normal, normal);
                if (lengthSq > 0.0f)
                    normal = rw::scale(normal, 1.0f / sqrtf(lengthSq));
                for (int32 j = 0; j < 8 && j < lights.numDirectionals + lights.numLocals; j++)
                {
                    auto* source = j < lights.numDirectionals ? directionals[j] : locals[j - lights.numDirectionals];
                    const float factor = BuildingLightFactor(source, normal, position) * surface.diffuse;
                    light.red += source->color.red * factor;
                    light.green += source->color.green * factor;
                    light.blue += source->color.blue * factor;
                }
            }
            auto channel = [](uint8 base, float add) {
                return (uint8)fminf(255.0f, fmaxf(0.0f, base + 255.0f * add + 0.5f));
            };
            color.red = channel(color.red, light.red);
            color.green = channel(color.green, light.green);
            color.blue = channel(color.blue, light.blue);
        };

        auto* header = geom->meshHeader;
        auto* first = materials.numMaterials ? materials.materials[0] : nullptr;
        bool uniform = true;
        for (int32 i = 1; lighting && i < materials.numMaterials; i++)
        {
            auto* next = materials.materials[i];
            if (!first || !next || first->surfaceProps.ambient != next->surfaceProps.ambient ||
                first->surfaceProps.diffuse != next->surfaceProps.diffuse)
            {
                uniform = false;
                break;
            }
        }
        static thread_local std::vector<rw::Material*> owners;
        if (!uniform)
        {
            owners.assign(geom->numVertices, first);
            if ((!header || (header->flags & rw::MeshHeader::TRISTRIP)) && geom->triangles && geom->numTriangles > 0)
            {
                for (int32 i = 0; i < geom->numTriangles; i++)
                {
                    const auto& tri = geom->triangles[i];
                    if ((uint32)tri.matId < (uint32)materials.numMaterials)
                        for (auto index : tri.v)
                            if (index < owners.size())
                                owners[index] = materials.materials[tri.matId];
                }
            }
            else if (header)
            {
                auto* mesh = header->getMeshes();
                for (int32 i = 0; i < header->numMeshes; i++, mesh++)
                    for (uint32 j = 0; mesh->indices && j < mesh->numIndices; j++)
                        if (mesh->indices[j] < owners.size())
                            owners[mesh->indices[j]] = mesh->material;
            }
        }
        for (int32 i = 0; i < geom->numVertices; i++)
            shade(i, uniform ? first : owners[i]);
        geom->colors = shaded.data();
        geom->flags |= rw::Geometry::PRELIT;
    }

    struct SavedMaterial
    {
        rw::Material* material;
        rw::RGBA color;
        rw::Texture* texture;
    };
    static thread_local std::vector<SavedMaterial> saved;
    saved.clear();
    if (!modulate || !textured)
    {
        for (int32 i = 0; i < materials.numMaterials; i++)
        {
            auto* material = materials.materials[i];
            if (!material)
                continue;
            saved.push_back({material, material->color, material->texture});
            if (!modulate)
                material->color = {255, 255, 255, 255};
            if (!textured)
                material->texture = nullptr;
        }
    }
    rw::metal::renderEnvironment(atomic, environment);
    for (auto it = saved.rbegin(); it != saved.rend(); ++it)
    {
        it->material->color = it->color;
        it->material->texture = it->texture;
    }
    geom->flags = flags;
    geom->colors = colors;
}

rw::ObjPipeline* CustomPipeCreate(uint32 pipeId)
{
    auto* driver = rw::engine->driver[rw::platform];
    if (!driver || !driver->defaultPipeline)
        return nullptr;

    auto* pipe = rw::ObjPipeline::create();
    if (!pipe)
        return nullptr;

    *pipe = *driver->defaultPipeline;
    pipe->pluginID = pipeId;
    pipe->pluginData = pipeId;
    return pipe;
}

void CustomPipeRegisterUniforms() {}
bool CustomPipeOpen() { return true; }
void CustomPipeClose() {}
void CustomPipeSetSpecularLight(const rw::V3d&) {}
void CustomPipeSetMeshes(ePipeMeshes) {}
bool CustomPipeSkippedAlpha() { return false; }
void CustomPipeBatchBegin() {}
void CustomPipeBatchEnd() {}
bool CustomPipeSceneBegin() { return false; }
int32 CustomPipeSceneModel(rw::Atomic*) { return -1; }
void CustomPipeSceneDraw(int32) {}
void CustomPipeUpdateWind() {}
void CustomPipeUpdateTessellation() {}
bool CustomPipeGetWindParams(rw::Atomic*, const rw::V3d&, float*) { return false; }
void CustomPipeTakeSceneCopy() {}
rw::Texture* CustomPipeGetSceneCopy() { return nullptr; }
int32 CustomPipeGetReflectionMode() { return 0; }
bool CustomPipeCanTraceReflections() { return false; }
void CustomPipeTraceGlass(rw::Atomic*, CPipeMeshParams*, float) {}
#else

#include "../../Core/Camera.h"
#include "../../Core/ExtraSettings.h"
#include "../../Core/TimeCycle.h"
#include "../../Core/Timer.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/weather.h"
#include "../../RwStuff/TexDb.h"
#include "../../RwStuff/WindPlugin.h"
#include "../../RwStuff/setup.h"
#include "CustomBuildingDNPipeline.h"
#include "CustomBuildingPipeline.h"
#include "CustomCarEnvMapPipeline.h"

#include <tracy/Tracy.hpp>

#include <math.h>

// lighting goes through librw's lights (u_ambLight and the dynamic lights), not d3d9's fixed function
#ifdef RW_VULKAN
// built from vk/pipe.vert and vk/pipe.frag by vk/gen.py
#include "vk/spv/gpuscene_comp.spv.inc"
#include "vk/spv/pipe_batch_noAT_frag.spv.inc"
#include "vk/spv/pipe_batch_vert.spv.inc"
#include "vk/spv/pipe_frag.spv.inc"
#include "vk/spv/pipe_fullLight_vert.spv.inc"
#include "vk/spv/pipe_noAT_frag.spv.inc"
#include "vk/spv/pipe_rt_frag.spv.inc"
#include "vk/spv/pipe_rt_noAT_frag.spv.inc"
#include "vk/spv/pipe_rt_stochastic_frag.spv.inc"
#include "vk/spv/pipe_rt_stochastic_noAT_frag.spv.inc"
#include "vk/spv/pipe_ssr_frag.spv.inc"
#include "vk/spv/pipe_ssr_noAT_frag.spv.inc"
#include "vk/spv/pipe_ssr_stochastic_frag.spv.inc"
#include "vk/spv/pipe_ssr_stochastic_noAT_frag.spv.inc"
#include "vk/spv/pipe_stochastic_frag.spv.inc"
#include "vk/spv/pipe_stochastic_noAT_frag.spv.inc"
#include "vk/spv/pipe_tesc.spv.inc"
#include "vk/spv/pipe_tese.spv.inc"
#include "vk/spv/pipe_vert.spv.inc"
#include "vk/spv/pipe_wind_fullLight_vert.spv.inc"
#include "vk/spv/pipe_wind_vert.spv.inc"
#else
// built from gl/pipe.vert and gl/pipe.frag by gl/gen.py
#include "../../Renderer/gl/inc/stochastic_glsl.inc"
#include "gl/inc/pipe_frag.inc"
#include "gl/inc/pipe_vert.inc"
#endif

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
#ifdef RW_VULKAN
// the cars' curved triangles (the tessellation setting) by reflections, all lights, stochastic sampling and alpha
// test, with tessellation only
static rwpipe::Shader* s_pipeTessShaders[NUM_PIPE_REFLECTS][2][2][2];
static const int32 NUM_PIPE_TESS_SHADERS = sizeof(s_pipeTessShaders) / sizeof(rwpipe::Shader*);
static bool s_bTessShaders;
// the batched opaque meshes' (rw::vk::batchBegin), with ray queries
static rwpipe::Shader* s_pBatchShader;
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
#endif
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
static const float TESS_MAX_FACTOR = 12.0f;
static const float TESS_ERROR_PIXELS = 0.5f;
static const float TESS_FADE_START = 20.0f;
static const float TESS_FADE_END = 35.0f;

// an atomic's meshes drawn opaque first, up to this many
static const int32 MAX_ORDERED_MESHES = 64;

// the specular light's direction (the original's specularLight, a D3DLIGHT9)
static float s_specularDir[4];

// the screen space reflections' scene copy, librw's raster as the pipe's second texture, its depth levels' as the
// third, and what it was seen with: the camera's gl view projection without its position, the position (w 1) and the
// sky's colours
static rw::Texture* s_pSceneCopy;
static rw::Texture* s_pSceneLevels;
static bool s_bSceneCopyValid;
// a car asked for it since the last copy
static bool s_bSceneCopyWanted;
// optimisation: the settings an atomic's meshes read, once for CustomPipeRender's atomic
static bool s_bAtomicCached;
static int32 s_nAtomicReflectMode;
static bool s_bAtomicTrace;
static float s_sceneViewProj[16];
static float s_sceneCamPos[4];
static float s_sceneSkyTop[4];
static float s_sceneSkyBottom[4];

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

#ifdef RW_VULKAN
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
    // the cars' curved triangles need the device's tessellation, the plain vertex shader feeds them
    s_bTessShaders = false;
    if (rw::vk::tessellationSupported())
    {
        s_bTessShaders = true;
        for (int32 reflect = 0; reflect < (s_bRtShaders ? NUM_PIPE_REFLECTS : PIPE_REFLECT_RT); reflect++)
            for (int32 light = 0; light < 2; light++)
                for (int32 stochastic = 0; stochastic < 2; stochastic++)
                    for (int32 alphaTest = 0; alphaTest < 2; alphaTest++)
                    {
                        const Spirv& frag = fs[reflect][stochastic][alphaTest];
                        rwpipe::Shader*& pShader = s_pipeTessShaders[reflect][light][stochastic][alphaTest];
                        pShader = rwpipe::Shader::createTess(vs[0][light].code, vs[0][light].size, pipe_tesc_spv, sizeof(pipe_tesc_spv), pipe_tese_spv, sizeof(pipe_tese_spv),
                                                             frag.code, frag.size);
                        if (!pShader)
                            s_bTessShaders = false;
                    }
    }
    // the textures' set may come later, rw::vk::batchBegin waits for it
    if (rw::vk::rtSupported())
        s_pBatchShader = rwpipe::Shader::create(pipe_batch_vert_spv, sizeof(pipe_batch_vert_spv), pipe_batch_noAT_frag_spv, sizeof(pipe_batch_noAT_frag_spv));
#else
    static const char* vsDefines[2][2] = {
        {"", "#define DIRECTIONALS\n#define POINTLIGHTS\n#define SPOTLIGHTS\n"},
        {"#define WIND\n", "#define WIND\n#define DIRECTIONALS\n#define POINTLIGHTS\n#define SPOTLIGHTS\n"},
    };
    static const char* fsDefines[2][2] = {
        {"#define NO_ALPHATEST\n", ""},
        {"#define STOCHASTIC\n#define NO_ALPHATEST\n", "#define STOCHASTIC\n"},
    };
    for (int32 wind = 0; wind < 2; wind++)
        for (int32 light = 0; light < 2; light++)
            for (int32 stochastic = 0; stochastic < 2; stochastic++)
                for (int32 alphaTest = 0; alphaTest < 2; alphaTest++)
                {
                    const char* vs[] = {rwpipe::shaderDecl, vsDefines[wind][light], rwpipe::header_vert_src, pipe_vert_src, NULL};
                    const char* fs[] = {rwpipe::shaderDecl, fsDefines[stochastic][alphaTest], rwpipe::header_frag_src, stochastic_glsl_src, pipe_frag_src, NULL};
                    s_pipeShaders[PIPE_REFLECT_ENV][wind][light][stochastic][alphaTest] = rwpipe::Shader::create(vs, fs);
                }
#endif

    // the env maps' are needed, and on vulkan the screen space reflections'
    rwpipe::Shader** ppShaders = &s_pipeShaders[0][0][0][0][0];
#ifdef RW_VULKAN
    const int32 numNeeded = NUM_PIPE_SHADERS / NUM_PIPE_REFLECTS * (PIPE_REFLECT_SSR + 1);
#else
    const int32 numNeeded = NUM_PIPE_SHADERS / NUM_PIPE_REFLECTS;
#endif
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
    s_bSceneCopyValid = false;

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
#ifdef RW_VULKAN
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
    s_bBatching = false;
    // the camera may go with the engine
    rw::vk::setTessellation(NULL, TESS_MAX_FACTOR, TESS_ERROR_PIXELS, TESS_FADE_START, TESS_FADE_END);
#endif
}

void CustomPipeUpdateWind()
{
    ZoneScopedN("CustomPipeUpdateWind");
    const float freq = 0.01f;
    s_windPos[0] = fmodf(s_windPos[0] + (freq + freq * CWeather::WindDir.x) * CTimer::ms_fTimeStep, WIND_PERIOD);
    s_windPos[1] = fmodf(s_windPos[1] + (freq + freq * CWeather::WindDir.y) * CTimer::ms_fTimeStep, WIND_PERIOD);
}

// the wind's uniform for an atomic: the noise offset by its position, so neighbours don't sway as one, and its
// strength faded with the distance from the camera, if there's one
static void GetWindParams(rw::Atomic* pAtomic, const rw::V3d* pCamPos, float* pParams)
{
    const rw::V3d& pos = pAtomic->getFrame()->getLTM()->pos;
    float strength = (2.0f + 1.5f * CWeather::Wind) * CExtraSettings::GetMultiplier(EXTRA_MULT_VEGETATION_SWAY);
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

static void SetWindParams(rw::Atomic* pAtomic)
{
    rw::Camera* pCamera = rw::engine->currentCamera;
    float params[4];
    GetWindParams(pAtomic, pCamera ? &pCamera->getFrame()->getLTM()->pos : NULL, params);
    rwpipe::setUniform(u_pipeWind, params);
#ifdef RW_VULKAN
    // the sway's last frame, for the motion vectors
    rw::vk::setMotionParams(params);
#endif
}

static bool IsAtomicSwaying(rw::Atomic* pAtomic)
{
    return CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) != 0 && IsAtomicWindShaded(pAtomic);
}

void CustomPipeUpdateTessellation()
{
#ifdef RW_VULKAN
    ZoneScopedN("CustomPipeUpdateTessellation");
    // the main camera's only, the mirrors' and the shadows' stay flat
    const bool on = CExtraSettings::Get(EXTRA_SETTING_TESSELLATION) != 0;
    rw::vk::setTessellation(on ? Scene.camera : NULL, TESS_MAX_FACTOR, TESS_ERROR_PIXELS, TESS_FADE_START, TESS_FADE_END);
#endif
}

bool CustomPipeGetWindParams(rw::Atomic* pAtomic, const rw::V3d& camPos, float* pParams)
{
    // only CustomPipeRender sways them, the pipes CustomPipeCreate made
    const rw::ObjPipeline* pPipe = pAtomic->pipeline;
    if (!IsAtomicSwaying(pAtomic) || pPipe == NULL ||
        (pPipe->pluginID != CUSTOM_BUILDING_PIPE_ID && pPipe->pluginID != CUSTOM_BUILDING_DN_PIPE_ID && pPipe->pluginID != CUSTOM_CAR_ENVMAP_PIPE_ID))
        return false;
    GetWindParams(pAtomic, &camPos, pParams);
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
    rw::Camera* pCamera = rw::engine->currentCamera;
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

static ePipeMeshes s_meshes = PIPE_MESHES_ALL;
static bool s_bSkippedAlpha;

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
static bool IsMeshAlpha(const rwpipe::InstanceData* pInst, uint32 flags, bool noLighting, bool wind)
{
    const rw::Material* pMaterial = pInst->material;
    if ((pInst->vertexAlpha && !wind) || pMaterial->color.alpha != 0xFF)
        return true;
    rw::Texture* pTexture = pMaterial->texture;
    return !noLighting && (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) && pTexture && pTexture->raster && rwpipe::rasterHasAlpha(pTexture->raster);
}

void CustomPipeBatchBegin()
{
#ifdef RW_VULKAN
    s_bBatching = s_pBatchShader && CExtraSettings::Get(EXTRA_SETTING_BATCH_DRAWS) != 0 && rw::vk::batchBegin(s_pBatchShader);
    s_bBatchStochastic = CExtraSettings::Get(EXTRA_SETTING_TEXTURE_VARIATION) != 0;
    s_bBatchWind = CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) != 0;
    s_bBatchTrace = CustomPipeCanTraceReflections();
    if (s_bBatching)
        SetCameraNormalMatrix();
#endif
}

void CustomPipeBatchEnd()
{
#ifdef RW_VULKAN
    if (s_bBatching)
        rw::vk::batchEnd();
    s_bBatching = false;
#endif
}

#ifdef RW_VULKAN
// pipe_batch.frag's record flags
#define BATCH_STOCHASTIC 1

// how a building's mesh is batched: the blended ones wait, what has specular light or another env map than
// PIPE_ENV_NORMAL isn't batched. nor are env maps when glass near the camera is traced, it's by distance
static int32 BatchMeshCB(rw::Atomic* pAtomic, rwpipe::InstanceDataHeader* pHeader, rwpipe::InstanceData* pInst, rwpipe::BatchMesh* pMesh)
{
    static const rw::RGBA white = {255, 255, 255, 255};

    const uint32 flags = pAtomic->geometry->flags;
    if (IsMeshAlpha(pInst, flags, false, false))
        return rwpipe::BATCH_MESH_SKIP;
    rw::Material* pMaterial = pInst->material;

    CPipeMeshParams params;
    memset(&params, 0, sizeof(params));
    s_batchGetParams(pAtomic, pInst, &params, &pMesh->color);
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
    pMesh->texture = (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) ? pMaterial->texture : NULL;
    if (s_bBatchStochastic && IsTextureStochastic(pMaterial->texture))
        pMesh->flags = BATCH_STOCHASTIC;
    return rwpipe::BATCH_MESH_DRAW;
}

// optimisation: a plain building's opaque meshes as records of an indirect draw, made once for its geometry, without
// the uniforms and textures CustomPipeRender sets for each. what sways or BatchMeshCB turns down is drawn as usual
static bool BatchAtomic(rw::Atomic* pAtomic, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams)
{
    const uint32 pipeId = pAtomic->pipeline->pluginID;
    if (pipeId != CUSTOM_BUILDING_PIPE_ID && pipeId != CUSTOM_BUILDING_DN_PIPE_ID)
        return false;
    // unlit ones are black
    const uint32 flags = pAtomic->geometry->flags;
    if (!(flags & (rw::Geometry::LIGHT | rw::Geometry::PRELIT)) || (s_bBatchWind && IsAtomicWindShaded(pAtomic)))
        return false;
    rwpipe::lightingCB(pAtomic);
    s_batchGetParams = getParams;
    // what BatchMeshCB chose with
    const uint32 gen = (s_bBatchStochastic ? 1 : 0) | (s_bBatchTrace ? 2 : 0);
    rw::bool32 bSkippedAlpha = FALSE;
    if (!rw::vk::batchAtomic(pAtomic, pHeader, BatchMeshCB, gen, &bSkippedAlpha))
        return false;
    s_bSkippedAlpha |= bSkippedAlpha != FALSE;
    return true;
}
#endif

void CustomPipeSetBatchParams(uint32 pipeId, CustomPipeMeshParamsCB getParams)
{
#ifdef RW_VULKAN
    if (pipeId == CUSTOM_BUILDING_PIPE_ID)
        s_buildingParams = getParams;
    else if (pipeId == CUSTOM_BUILDING_DN_PIPE_ID)
        s_buildingDNParams = getParams;
#endif
}

bool CustomPipeSceneBegin()
{
#ifdef RW_VULKAN
    s_bSceneOn = false;
    if (!s_pBatchShader || !CExtraSettings::Get(EXTRA_SETTING_BATCH_DRAWS) || !CExtraSettings::Get(EXTRA_SETTING_GPU_CULLING) ||
        !CExtraSettings::IsAvailable(EXTRA_SETTING_GPU_CULLING))
        return false;
    if (!rw::vk::sceneInit(gpuscene_comp_spv, sizeof(gpuscene_comp_spv)))
        return false;
    // as the main camera's CustomPipeBatchBegin chooses
    s_bSceneStochastic = CExtraSettings::Get(EXTRA_SETTING_TEXTURE_VARIATION) != 0;
    s_bSceneWind = CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) != 0;
    s_bSceneTrace = s_bRtShaders && CustomPipeGetReflectionMode() == 2 && rw::vk::rtReflectionsReady();
    s_bSceneOn = true;
    return true;
#else
    return false;
#endif
}

int32 CustomPipeSceneModel(rw::Atomic* pAtomic)
{
#ifdef RW_VULKAN
    if (!s_bSceneOn || !pAtomic->pipeline || !pAtomic->geometry)
        return -1;
    const uint32 pipeId = pAtomic->pipeline->pluginID;
    CustomPipeMeshParamsCB getParams = pipeId == CUSTOM_BUILDING_PIPE_ID ? s_buildingParams : pipeId == CUSTOM_BUILDING_DN_PIPE_ID ? s_buildingDNParams : NULL;
    if (!getParams)
        return -1;
    // as BatchAtomic's
    const uint32 flags = pAtomic->geometry->flags;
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
    const int32 model = rw::vk::sceneModel(pAtomic, pHeader, BatchMeshCB, gen);
    s_bBatchStochastic = bStochastic;
    s_bBatchTrace = bTrace;
    s_batchGetParams = oldParams;
    return model;
#else
    return -1;
#endif
}

void CustomPipeSceneDraw(int32 group)
{
#ifdef RW_VULKAN
    if (!s_bSceneOn || !s_pBatchShader)
        return;
    SetCameraNormalMatrix();
    rw::vk::sceneDraw(group, s_pBatchShader);
#endif
}

void CustomPipeRender(rw::Atomic* pAtomic, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams)
{
    ZoneScopedN("CustomPipeRender");
    static const rw::RGBA black = {0, 0, 0, 255};

#ifdef RW_VULKAN
    // only what waits for the blended ones, all that's solid
    if (s_bBatching && s_meshes == PIPE_MESHES_OPAQUE && BatchAtomic(pAtomic, pHeader, getParams))
        return;
#endif

    const uint32 flags = pAtomic->geometry->flags;
    rwpipe::setWorldMatrix(pAtomic->getFrame()->getLTM());
    const int32 vsBits = rwpipe::lightingCB(pAtomic);
    const bool bStochasticOn = CExtraSettings::Get(EXTRA_SETTING_TEXTURE_VARIATION) != 0;
    s_nAtomicReflectMode = CustomPipeGetReflectionMode();
    s_bAtomicTrace = CustomPipeCanTraceReflections();
    s_bAtomicCached = true;
    // the original reads d3d's lighting state, which rw's lighting callback turns on for geometry with normals and lights
    const bool lighting = (flags & rw::Geometry::LIGHT) != 0;
    const bool noLighting = !lighting && !(flags & rw::Geometry::PRELIT);

    SetCameraNormalMatrix();
    rwpipe::setUniform(u_pipeSpecDir, s_specularDir);

    const bool wind = IsAtomicSwaying(pAtomic);
    if (wind)
        SetWindParams(pAtomic);

#ifdef RW_VULKAN
    // the cars' curved triangles near the camera
    const bool tess = s_bTessShaders && !wind && pAtomic->pipeline && pAtomic->pipeline->pluginID == CUSTOM_CAR_ENVMAP_PIPE_ID && rw::vk::setupTessellation(pAtomic, pHeader);
#endif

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
            alpha[i] = IsMeshAlpha(&pHeader->inst[i], flags, noLighting, wind);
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
    if (bOrdered && s_meshes == PIPE_MESHES_OPAQUE)
    {
        last = numOpaque;
        s_bSkippedAlpha |= numOpaque < numMeshes;
    }
    else if (s_meshes == PIPE_MESHES_ALPHA)
        first = bOrdered ? numOpaque : numMeshes;

    for (int32 k = first; k < last; k++)
    {
        rwpipe::InstanceData* pInst = &pHeader->inst[bOrdered ? order[k] : k];
        rw::Material* pMaterial = pInst->material;

        CPipeMeshParams params;
        memset(&params, 0, sizeof(params));
        rw::RGBA colour = pMaterial->color;
        getParams(pAtomic, pInst, &params, &colour);

        if (!lighting)
        {
            params.fSpecular = 0.0f;
            params.fSpecPower = 0.0f;
        }

        if (noLighting)
        {
            // the original draws these black, with no texture
            rwpipe::setMaterial(black, pMaterial->surfaceProps);
            rwpipe::setTexture(0, NULL);
            params.envMode = PIPE_ENV_NONE;
        }
        else
        {
            rwpipe::setMaterial(flags, colour, pMaterial->surfaceProps);
            rwpipe::setTexture(0, (flags & (rw::Geometry::TEXTURED | rw::Geometry::TEXTURED2)) ? pMaterial->texture : NULL);
        }

        float env[4] = {(float)params.envMode, params.envFactorDiffuse ? 1.0f : 0.0f, params.rtStrength, params.rtF0};
        float spec[4] = {params.fSpecular, params.fSpecPower, 0.0f, 0.0f};
        rwpipe::setUniform(u_pipeEnv, env);
        rwpipe::setUniform(u_pipeEnvFactor, params.envFactor);
        rwpipe::setUniform(u_pipeEnvXform, params.envXform);
        rwpipe::setUniform(u_pipeSpec, spec);
        if (params.envMode == PIPE_ENV_SSR)
        {
            rwpipe::setUniform(u_pipeSsrViewProj, s_sceneViewProj);
            rwpipe::setUniform(u_pipeSsrCamPos, s_sceneCamPos);
            rwpipe::setUniform(u_pipeSkyTop, s_sceneSkyTop);
            rwpipe::setUniform(u_pipeSkyBottom, s_sceneSkyBottom);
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
        rw::SetRenderState(rw::VERTEXALPHA, (pInst->vertexAlpha && !wind) || pMaterial->color.alpha != 0xFF);

        // the specular light is a directional, so it needs the shader with all lights
        const bool fullLight = (vsBits & rwpipe::VSLIGHT_MASK) != 0 || params.fSpecular > 0.0f;
        const bool stochastic = bStochasticOn && IsTextureStochastic(pMaterial->texture);
        const int32 alphaTest = rwpipe::getAlphaTest() ? 1 : 0;
        const int32 reflect = params.envMode == PIPE_ENV_RT ? PIPE_REFLECT_RT : params.envMode == PIPE_ENV_SSR ? PIPE_REFLECT_SSR : PIPE_REFLECT_ENV;
#ifdef RW_VULKAN
        if (tess)
        {
            s_pipeTessShaders[reflect][fullLight][stochastic][alphaTest]->use();
            rw::vk::drawInstTess(pHeader, pInst);
        }
        else
#endif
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

rwpipe::ObjPipeline* CustomPipeCreate(uint32 pipeId, void (*renderCB)(rw::Atomic*, rwpipe::InstanceDataHeader*))
{
    if (!CustomPipeOpen())
        return NULL;

    rwpipe::ObjPipeline* pipe = rwpipe::ObjPipeline::create();
    if (!pipe)
        return NULL;

    pipe->instanceCB = rwpipe::defaultInstanceCB;
    pipe->uninstanceCB = rwpipe::defaultUninstanceCB;
    pipe->renderCB = renderCB;
    pipe->pluginID = pipeId;
    pipe->pluginData = pipeId;
    return pipe;
}

void CustomPipeTakeSceneCopy()
{
    s_bSceneCopyValid = false;
#ifdef RW_VULKAN
    rw::Camera* pCamera = rw::engine->currentCamera;
    if (CustomPipeGetReflectionMode() != 1 || pCamera == NULL || pCamera != Scene.camera)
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
            s_sceneViewProj[c * 4 + r] = sum;
        }
    }
    const rw::V3d& pos = pCamera->getFrame()->getLTM()->pos;
    s_sceneCamPos[0] = pos.x;
    s_sceneCamPos[1] = pos.y;
    s_sceneCamPos[2] = pos.z;
    s_sceneCamPos[3] = 1.0f;
    s_sceneSkyTop[0] = CTimeCycle::m_CurrentColours.m_nSkyTopRed / 255.0f;
    s_sceneSkyTop[1] = CTimeCycle::m_CurrentColours.m_nSkyTopGreen / 255.0f;
    s_sceneSkyTop[2] = CTimeCycle::m_CurrentColours.m_nSkyTopBlue / 255.0f;
    s_sceneSkyTop[3] = 1.0f;
    s_sceneSkyBottom[0] = CTimeCycle::m_CurrentColours.m_nSkyBottomRed / 255.0f;
    s_sceneSkyBottom[1] = CTimeCycle::m_CurrentColours.m_nSkyBottomGreen / 255.0f;
    s_sceneSkyBottom[2] = CTimeCycle::m_CurrentColours.m_nSkyBottomBlue / 255.0f;
    s_sceneSkyBottom[3] = 1.0f;
    s_bSceneCopyValid = true;
#endif
}

rw::Texture* CustomPipeGetSceneCopy()
{
    // other cameras (the mirrors', the model previews') don't see what the copy saw
    const int32 mode = s_bAtomicCached ? s_nAtomicReflectMode : CustomPipeGetReflectionMode();
    if (rw::engine->currentCamera != Scene.camera || mode != 1)
        return NULL;
    s_bSceneCopyWanted = true;
    if (!s_bSceneCopyValid)
        return NULL;
    return s_pSceneCopy;
}

int32 CustomPipeGetReflectionMode()
{
    return CExtraSettings::Get(EXTRA_SETTING_REFLECTIONS);
}

bool CustomPipeCanTraceReflections()
{
#ifdef RW_VULKAN
    if (s_bAtomicCached)
        return s_bAtomicTrace;
    // the other cameras (the mirrors', the model previews') come before the build or aren't the world's
    return s_bRtShaders && CustomPipeGetReflectionMode() == 2 && rw::engine->currentCamera == Scene.camera && rw::vk::rtReflectionsReady();
#else
    return false;
#endif
}

void CustomPipeTraceGlass(rw::Atomic* pAtomic, CPipeMeshParams* pParams, float fShininess)
{
    if (!CustomPipeCanTraceReflections())
        return;
    // optimisation: what's all further keeps the env map's shader
    const rw::Sphere* pSphere = pAtomic->getWorldBoundingSphere();
    const rw::V3d& cam = rw::engine->currentCamera->getFrame()->getLTM()->pos;
    rw::V3d dist = {pSphere->center.x - cam.x, pSphere->center.y - cam.y, pSphere->center.z - cam.z};
    if (sqrtf(dist.x * dist.x + dist.y * dist.y + dist.z * dist.z) - pSphere->radius >= RT_GLASS_RANGE)
        return;
    pParams->envMode = PIPE_ENV_RT;
    pParams->rtStrength = MIN(fShininess * RT_GLASS_STRENGTH * CExtraSettings::GetMultiplier(EXTRA_MULT_GLASS_REFLECTIONS), 1.0f);
    pParams->rtF0 = RT_GLASS_F0 + RT_GLASS_F0_SHININESS * fShininess;
    pParams->rtFade[0] = RT_GLASS_FADE_START;
    pParams->rtFade[1] = RT_GLASS_RANGE;
}

#endif

rw::Texture* GetFXMatEnvTexture(rw::Material* pMaterial)
{
    if (!pMaterial)
        return NULL;

    rw::MatFX* pMatFX = rw::MatFX::get(pMaterial);
    if (!pMatFX)
        return NULL;

    return pMatFX->getEnvTexture();
}
