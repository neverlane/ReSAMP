#pragma once

#include "../../Core/_types.h"

extern rw::Light* pAmbient;
extern rw::Light* pDirect;
extern rw::Light* pExtraDirectionals[6];
extern rw::RGBAf AmbientLightColourForFrame;
extern rw::RGBAf AmbientLightColourForFrame_PedsCarsAndObjects;
extern rw::RGBAf DirectionalLightColourForFrame;

void SetLightsWithTimeOfDayColour(rw::World* world);
rw::World* LightsCreate(rw::World* world);
rw::World* LightsDestroy(rw::World* world);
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
