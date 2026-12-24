// the gpu culled buildings and objects (vulkan, the GPU Culling setting): the scan does the lods, distances, frustum
// and streaming as before, the plain ones on screen it would draw batched are candidates instead. the gpu culls them
// against the hi-z and writes their batched draws (rw::vk::sceneDispatch), CRenderer draws those in its passes. what
// the gpu saw lately is prerendered and lit as the visible ones are
#pragma once

#include "../../Core/_types.h"

class CEntity;

// the draws' groups, where CRenderer draws them
enum eGpuSceneGroup
{
    GPU_SCENE_ROADS,
    GPU_SCENE_MAIN,
    GPU_SCENE_LODS,
};

class CGpuScene
{
public:
    // whether it's on this frame, before the scan
    static void BeginScan();
    // after the scan: the cameras' and the hi-z's culling
    static void EndScan();
    // the entity's left to the gpu this frame: IsEntityCulled doesn't cull it, AddEntityToRenderList hands it to Add
    static bool IsCandidate(CEntity* pEntity);
    // false if the cpu draws it after all
    static bool Add(CEntity* pEntity);
    // the candidates' as the visible ones'
    static void PreRender();
    // the candidates culled, before the first pass. what can't be is drawn by the cpu
    static void Dispatch();
    static void Draw(eGpuSceneGroup group);
    // its slot's free again
    static void Remove(CEntity* pEntity);
    static int32 GetNumCandidates();
};
