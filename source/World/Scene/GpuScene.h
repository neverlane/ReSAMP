// the gpu culls the plain buildings and objects against the hi-z and writes their draws, the rest is the cpu's
#pragma once

#include "../../Core/_types.h"

class CEntity;

enum eGpuSceneGroup
{
    GPU_SCENE_ROADS,
    GPU_SCENE_MAIN,
    GPU_SCENE_LODS,
};

class CGpuScene
{
public:
    static void BeginScan();
    static void EndScan();
    // the entity's left to the gpu this frame: IsEntityCulled doesn't cull it, AddEntityToRenderList hands it to Add
    static bool IsCandidate(CEntity* pEntity);
    static bool Add(CEntity* pEntity);            // false if the cpu draws it after all
    static void PreRender();
    static void Dispatch();            // the candidates culled, before the first pass. what can't be is drawn by the cpu
    static void Draw(eGpuSceneGroup group);
    static void DrawDepth(eGpuSceneGroup group);            // only their depth, for COcclusion
    static void Remove(CEntity* pEntity);
    static void MaterialsChanged(CEntity* pEntity);            // the server's materials on it aren't what they were
    static bool IsEnabled();                                   // whether it's on this frame, from the scan on
    static void AddTest(CEntity* pEntity);                     // what's on screen and isn't a candidate, tested in the frame's dispatch
    // the gpu found it hidden in the last dispatches it's done, and neither it nor the camera got out of what those
    // tested. false if that isn't known
    static bool IsTestHidden(CEntity* pEntity);
    static int32 GetNumCandidates();
};
