#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

// what the low level renderer needs of the world. it never asks the game itself, the game fills this in once a frame
// after the world is processed (UpdateRenderEnv)
struct SRenderEnv
{
    // with the sun's glare and the lightning in
    rw::RGBAf ambient;
    rw::RGBAf ambientObjects;            // the peds', cars' and objects'
    rw::RGBAf directional;
    rw::RGBAf ambientAdded;            // what the brightness setting adds to the objects' ambient
    CVector vecToSun;

    uint16 skyTop[3];
    uint16 skyBottom[3];            // the fog's too

    CVector windDir;
    float wind;
    float wetRoads;

    bool bInterior;

    // the camera's, taken with the frame's view (TakeFrameView)
    float fov = 45.0f;
    float nearClip;
    float farClip;
};

inline SRenderEnv g_renderEnv;

// the graphics settings it needs, those that can't be used are off
struct SRenderSettings
{
    bool bHighQuality;            // the visual fx quality is high or very high, kept by Fx_c::SetFxQuality

    // the rest once a frame, before anything's drawn (UpdateRenderSettings)
    bool bTessellation;
    bool bTextureVariation;
    bool bVegetationWind;
    int32 reflections;            // 0 off, 1 screen space, 2 ray traced
    float vegetationSway;
    float glassReflections;
};

inline SRenderSettings g_renderSettings;
