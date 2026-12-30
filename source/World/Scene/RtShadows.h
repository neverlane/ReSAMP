// ray traced sun shadows, ambient occlusion and lights (vulkan, with the device's ray queries): every frame the casters
// around the camera go into librw's acceleration structure, and after the opaque scene rays towards the sun and short
// ones around darken the screen where the stencil shadows did, and rays towards the lights light it. They replace the
// stencil, real-time and blob shadows
#pragma once

#include "../../Core/Maths/Vector.h"

bool AreRtShadowsEnabled();            // true when the sun's shadows are ray traced, the old shadows aren't stored or drawn then
// true when the reflections are ray traced (the extra graphics settings' Reflections, Ray Traced): the cars' and the
// near glass's rays go into the same acceleration structure, and the ground mirrors what's round it in the rain
bool AreRtReflectionsEnabled();
// true when the lights are too (Ray Traced Lights, with Ray Tracing): they light all they reach, the light pools on the
// ground aren't stored and the point lights don't light the peds and vehicles as they're drawn
bool AreRtLightsEnabled();
void RtShadowsAddHeadLight(const CVector& vecPos, const CVector& vecDir);            // a vehicle's headlight, a spot light along its forward, before RtShadowsBuild
// a vehicle's tail light, red, brighter as a brake light, along its back
void RtShadowsAddTailLight(const CVector& vecPos, const CVector& vecDir, bool bBrake);
// a searchlight from its source to where it lands, its cone's radius over its length, before RtShadowsBuild
void RtShadowsAddSearchLight(const CVector& vecSource, const CVector& vecTarget, float fTanCone, float fBrightness);
// a point light for the next build, like a point light's but its shadow rays stop fClear short of it: what's nearer
// doesn't shadow it, its own model round it (0 for the least). the air glows round it moved by vecHaze
void RtShadowsAddLight(const CVector& vecPos, float fRange, float fRed, float fGreen, float fBlue, float fClear, const CVector& vecHaze = CVector(0.0f, 0.0f, 0.0f));
// a flash, a shot's or a camera's: a point light that fades out over nTime ms of game time, it lasts as long at any frame
// rate where a point light lasted a frame. fClear as RtShadowsAddLight's
void RtShadowsAddFlash(const CVector& vecPos, float fRange, float fRed, float fGreen, float fBlue, uint32 nTime, float fClear = 0.0f,
                       const CVector& vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f));
// what a muzzle flashes with ray traced lights, a gun's and a big gun's (a tank's, a rocket launcher's). it moves with who shoots
void RtShadowsAddMuzzleFlash(const CVector& vecPos, const CVector& vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f));
void RtShadowsAddBigMuzzleFlash(const CVector& vecPos);
// an explosion's first flash, lighting far round it even by day: a big one's (a car's, a heli's, a rocket's) or a
// small one's
void RtShadowsAddExplosionFlash(const CVector& vecPos, bool bBig);
// a flame's flicker for the ray traced lights, about 0.7 to 1, smooth over game time where a light random each frame
// strobes at a high frame rate. nSeed sets the flames apart
float RtShadowsFlicker(uint32 nSeed);
// a spark's short flash, a little out along vecOut from where it's struck. at most one every so often from each
// pSource (a scraping vehicle's, NULL for the bullets'), so a long scrape doesn't fill the flashes
void RtShadowsAddSpark(const CVector& vecPos, const CVector& vecOut, const void* pSource);

void RtShadowsBuild();                  // the frame's casters and sun, after the peds' bones are set (CRenderer::PreRender) and before the scene is drawn
float GetRtScatterWeather();            // how much more the air scatters in the current weather, the hazier the more, between the old and the new weather's

// darkens the shadowed and occluded pixels, after the opaque scene where the stencil shadows are drawn. nothing when
// the water has done it. without ray tracing the ambient occlusion is screen space
void RtShadowsRender();

void RtReflectionsRenderWet();            // the wet surfaces' ray traced reflections and darkening, after the opaque world. nothing when they're off or it's dry
// they're drawn in this pass, the coronas' fake ones on the wet roads aren't, the peds wait for it and the cars'
// paint is glossier
bool IsRtWetActive();

// around the water's surface: it writes depth for the shadows, which then go on it, and what's under it is drawn
// after as before. false when there are no shadows to draw
bool RtShadowsBeginWater();
void RtShadowsEndWater();
