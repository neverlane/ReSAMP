// marched through at half resolution, replaces the low clouds, the fluffy clouds and the volumetric cloud sprites
#pragma once

bool IsCloudLayerEnabled();
// after the sky, in the main camera's pass only: sets the layer up for the frame, they shadow the sun's ray traced
// shadow, and draws it when the camera's under it, the scene then goes over it
void CloudLayerRender();
// after the scene, before what's blended over it: draws the layer when the camera's in or over it, over what's
// beyond it
void CloudLayerRenderOverScene();
float CloudLayerSunVisibility();            // how much of the sun gets through the layer as last drawn, 1 without it
