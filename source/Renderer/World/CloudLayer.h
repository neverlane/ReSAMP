// a layer of volumetric clouds (vulkan): marched through at half resolution, from under them over the sky before the
// scene is drawn, from in or over them after it. covering more of the sky the cloudier the weather, lit by the sun or
// the moon and the sky's colours, drifting with the wind. They replace the low cloud sprites, the fluffy clouds and
// the volumetric cloud sprites
#pragma once

// the Volumetric Clouds setting is on and the device can
bool IsCloudLayerEnabled();
// after the sky, in the main camera's pass only: sets the layer up for the frame, they shadow the sun's ray traced
// shadow, and draws it when the camera's under it, the scene then goes over it
void CloudLayerRender();
// after the scene, before what's blended over it: draws the layer when the camera's in or over it, over what's
// beyond it
void CloudLayerRenderOverScene();
// how much of the sun gets through the layer as last drawn, 1 without it
float CloudLayerSunVisibility();
