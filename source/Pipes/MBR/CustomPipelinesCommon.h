#pragma once

#include "../../Core/dma.h"

// the librw backend the custom pipelines are built on
#if defined(RW_METAL)
namespace rwpipe = rw;
#elif defined(RW_VULKAN)
#include <src/vk/rwvkpipe.h>
namespace rwpipe = rw::vk;
#else
namespace rwpipe = rw::gl3;
#endif

// the pass configuration is kept in the material's specular surface property: the passes CustomPipeMaterialSetup
// finds the material needs
#define CARFX_ENVMAP1_PASS_BIT 0x1 // an environment map
#define CARFX_ENVMAP2_PASS_BIT 0x2 // an environment map on a texture named "x..." (IsTextureUsingEnvMap2FX)
#define CARFX_SPECMAP_PASS_BIT 0x4 // a specular map
#define CARFX_PASS_BITS 0x7
#define CBMATFX_ENVMAP_PASS_BIT 0x1 // an environment map
#define CBMATFX_PASS_BITS 0x7

// an environment map's shininess (0 to 1) to the alpha of the texture factor its pass blends by (capped at 255)
#define ENVMAP_SHININESS_SCALE 254.0f

inline uint32 CARFX_GET_PASS_CFG(rw::Material* pMAT)
{
    const uint32 passMask = *(uint32*)&pMAT->surfaceProps.specular;
    return passMask;
}

inline void CARFX_SET_PASS_CFG(rw::Material* pMAT, uint32 passMask)
{
    *(uint32*)&pMAT->surfaceProps.specular = passMask;
}

inline uint32 CBMATFX_GET_PASS_CFG(rw::Material* pMAT)
{
    const uint32 passMask = *(uint32*)&pMAT->surfaceProps.specular;
    return passMask;
}

inline void CBMATFX_SET_PASS_CFG(rw::Material* pMAT, uint32 passMask)
{
    *(uint32*)&pMAT->surfaceProps.specular = passMask;
}

// the librw side the three custom pipelines share: one shader does the passes of the original's d3d9 texture stages
// and fixed-function material

// the second texture pass of a mesh
enum ePipeEnvMode
{
    PIPE_ENV_NONE = 0,
    PIPE_ENV_NORMAL = 1,       // camera space normal (buildings): colour += env * factor
    PIPE_ENV_NORMAL_XFORM = 2, // camera space normal, scaled, offset and projected (car env map 1): colour += env * factor
    PIPE_ENV_UV1_BLEND = 3,    // second uv set, offset (car env map 2): colour = lerp(colour, env, factor alpha)
    PIPE_ENV_SSR = 4,          // screen space reflections off the scene copy (CustomPipeGetSceneCopy): colour = lerp(colour,
                               // reflection, fresnel * factor r), factor g the fresnel's head on reflectance
    PIPE_ENV_RT = 5,           // ray traced reflections (CustomPipeCanTraceReflections): colour = lerp(colour, reflection,
                               // fresnel * rtStrength), fading out between rtFade's distances to the env map, as
                               // PIPE_ENV_NORMAL, if there's one
};

struct CPipeMeshParams
{
    ePipeEnvMode envMode;
    rw::Texture* pEnvTexture;
    float envFactor[4];    // rgba factor of the env pass
    bool envFactorDiffuse; // the factor is the lit vertex colour (d3d's D3DTA_DIFFUSE)
    float envXform[4];     // scale x, scale y, offset x, offset y
    float fSpecular;       // the specular light's material term, 0: off
    float fSpecPower;
    float rtStrength; // PIPE_ENV_RT's: how strong, the fresnel's head on reflectance, where it fades out
    float rtF0;
    float rtFade[2];
};

// registers the shader's uniforms, before the engine opens (RegisterPlugin)
void CustomPipeRegisterUniforms();
// creates and destroys the shared shaders, with the gl context up (CreatePipe and DestroyPipe)
bool CustomPipeOpen();
void CustomPipeClose();
// the world space direction of the car pipeline's specular light (CClouds::RenderHorizon)
void CustomPipeSetSpecularLight(const rw::V3d& dir);
// a mesh's passes, filled in by each pipeline. The colour lighting uses can be changed through pColour
#ifndef RW_METAL
typedef void (*CustomPipeMeshParamsCB)(rw::Atomic* pAtomic, rwpipe::InstanceData* pInst, CPipeMeshParams* pParams, rw::RGBA* pColour);
// renders the atomic's meshes with the shared shader
void CustomPipeRender(rw::Atomic* pAtomic, rwpipe::InstanceDataHeader* pHeader, CustomPipeMeshParamsCB getParams);
#endif

// which of the atomics' meshes CustomPipeRender draws, the blended ones can wait for all that's solid
enum ePipeMeshes
{
    PIPE_MESHES_ALL,
    PIPE_MESHES_OPAQUE,
    PIPE_MESHES_ALPHA,
};
void CustomPipeSetMeshes(ePipeMeshes meshes);
// whether blended meshes were left out since CustomPipeSetMeshes
bool CustomPipeSkippedAlpha();
// the plain buildings' opaque meshes are drawn batched from here (the batched draws setting), at the end all at once
// with the render state then, the cull mode each one's
void CustomPipeBatchBegin();
void CustomPipeBatchEnd();
// the getParams a pipeline's atomics are batched with, the buildings' register theirs
#ifndef RW_METAL
void CustomPipeSetBatchParams(uint32 pipeId, CustomPipeMeshParamsCB getParams);
#endif
// the gpu culled draws (CGpuScene): whether they're on this frame, once before the scan
bool CustomPipeSceneBegin();
// an atomic's model as BatchAtomic batches it whole, -1 if it can't be
int32 CustomPipeSceneModel(rw::Atomic* pAtomic);
// the frame's culled draws of a group in the current pass
void CustomPipeSceneDraw(int32 group);
// a librw object pipeline with the default instancing and the render callback
#ifdef RW_METAL
rw::ObjPipeline* CustomPipeCreate(uint32 pipeId);
void CustomPipeRenderBuilding(rw::ObjPipeline*, rw::Atomic* atomic);
void CustomPipeRenderLit(rw::Atomic* atomic, rw::metal::EnvironmentCallback environment);
#else
rwpipe::ObjPipeline* CustomPipeCreate(uint32 pipeId, void (*renderCB)(rw::Atomic*, rwpipe::InstanceDataHeader*));
#endif
// moves the wind's noise along with the weather's wind, once a frame
void CustomPipeUpdateWind();
// the curved triangles of the tessellation setting near the main camera, the cars' and the peds', once a frame
void CustomPipeUpdateTessellation();
// the u_pipeWind an atomic is drawn with seen from camPos, false if it doesn't sway (the rt shadows sway it too)
bool CustomPipeGetWindParams(rw::Atomic* pAtomic, const rw::V3d& camPos, float* pParams);
// the material's matfx environment map texture
rw::Texture* GetFXMatEnvTexture(rw::Material* pMaterial);
// screen space reflections: the scene's copy that the next frame reflects, once a frame after the world and its
// effects are drawn and before the post effects (RenderEffects), with reflections on
void CustomPipeTakeSceneCopy();
// the scene's copy the current camera can reflect, NULL with reflections off or without one
rw::Texture* CustomPipeGetSceneCopy();
// the reflections in use: 0 off, 1 screen space, 2 ray traced (the setting's, ray traced only with ray tracing)
int32 CustomPipeGetReflectionMode();
// the current camera's meshes can trace their reflections this frame (PIPE_ENV_RT)
bool CustomPipeCanTraceReflections();
// a building's env mapped glass, its env map's params set, traces its reflections near the camera by its shininess
void CustomPipeTraceGlass(rw::Atomic* pAtomic, CPipeMeshParams* pParams, float fShininess);
