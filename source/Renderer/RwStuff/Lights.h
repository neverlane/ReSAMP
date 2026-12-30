#pragma once

#include "../../Core/_types.h"

#define NUM_SCENE_PART_JOBS 2            // the jobs that draw the scene's parts

// the thread's: a part of the frame's draws on a worker has lights of its own (LightsBeginPart)
extern thread_local rw::Light* pAmbient;
extern thread_local rw::Light* pDirect;
extern thread_local rw::Light* pExtraDirectionals[6];
extern rw::RGBAf AmbientLightColourForFrame;
extern rw::RGBAf AmbientLightColourForFrame_PedsCarsAndObjects;
extern rw::RGBAf DirectionalLightColourForFrame;

void SetLightsWithTimeOfDayColour(rw::World* world);
rw::World* LightsCreate(rw::World* world);
rw::World* LightsDestroy(rw::World* world);
// the world with a worker's lights, for rw::vk::setPartWorld, and around the draws on the worker, which is one of
// NUM_SCENE_PART_JOBS
rw::World* LightsGetPartWorld(int32 job);
void LightsBeginPart(int32 job);
void LightsEndPart();
void WorldReplaceNormalLightsWithScorched(rw::World* world, float Darkness);
void AddAnExtraDirectionalLight(rw::World* world, float DirX, float DirY, float DirZ, float R, float G, float B);
void RemoveExtraDirectionalLights(rw::World* world);
void SetBrightMarkerColours(float Mult);
void ReSetAmbientAndDirectionalColours();
void DeActivateDirectional();
void ActivateDirectional();
void SetAmbientColours();
void SetAmbientColours(rw::RGBAf* pRgba);
void SetDirectionalColours(rw::RGBAf* pRgba);
void SetLightColoursForPedsCarsAndObjects(float Mult);
void StoreAndSetLightsForInfraredVisionHeatObjects(const rw::RGBAf& colour);
void RestoreLightsForInfraredVisionHeatObjects();
void SetLightsForInfraredVisionDefaultObjects();
void SetLightsForNightVision();
