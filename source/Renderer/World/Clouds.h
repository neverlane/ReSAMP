#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../Color.h"

// defined in Clouds.cpp
extern rw::Texture* gpMoonMask;

#define NUM_VOLUMETRIC_CLOUDS 180
#define NUM_VOLUMETRIC_CLOUD_VERTICES 18 // three crossed quads, two triangles (six vertices) each
#define NUM_MOVING_FOG 350               // MovingFogInit clears 350 bytes of bUsed
#define NUM_MOVING_FOG_VERTICES 6        // a quad, two triangles

// CClouds::Render's sky: the low clouds round the horizon, the star positions (NUM_STARS stars cycle through them),
// the rainbow's bands, and RenderBottomFromHeight's table of random values, its bottom clouds and its fluffy clouds
#define NUM_LOW_CLOUDS 12
#define NUM_STAR_POSITIONS 9
#define NUM_STARS 11
#define NUM_RAINBOW_BANDS 6
#define NUM_CLOUD_RANDOM_VALUES 80
#define NUM_BOTTOM_CLOUDS 28
#define NUM_FLUFFY_CLOUDS 30
// the moon's phases go round once every this many game days
#define MOON_CYCLE_DAYS 31.0f

// the volumetric clouds: drawn no further than VOLUMETRIC_CLOUD_MAX_DIST (or the far clip plane), faded over the last
// VOLUMETRIC_CLOUD_FADE_DIST, made VOLUMETRIC_CLOUD_CREATE_AHEAD beyond that, faded out at VOLUMETRIC_CLOUD_FADER_SPEED
// per time step below VOLUMETRIC_CLOUD_SWITCH_HEIGHT (with m_bVolumetricCloudHeightSwitch), and each made with an alpha
// from VOLUMETRIC_CLOUD_MIN_ALPHA to VOLUMETRIC_CLOUD_MAX_ALPHA
#define VOLUMETRIC_CLOUD_MAX_DIST 600.0f
#define VOLUMETRIC_CLOUD_FADE_DIST 100.0f
#define VOLUMETRIC_CLOUD_CREATE_AHEAD 200.0f
#define VOLUMETRIC_CLOUD_SWITCH_HEIGHT 220.0f
#define VOLUMETRIC_CLOUD_FADER_SPEED 4.0f
#define VOLUMETRIC_CLOUD_MIN_ALPHA 36
#define VOLUMETRIC_CLOUD_MAX_ALPHA 128

// the moving fog: its wind (x and y), how far round the camera a patch is made (MOVING_FOG_SPREAD across,
// MOVING_FOG_SPREAD_Z up and down), and how many time steps it takes to fade in or out
#define MOVING_FOG_WIND 0.06f
#define MOVING_FOG_SPREAD 58.0f
#define MOVING_FOG_SPREAD_Z 5.0f
#define MOVING_FOG_FADE_TIME 300.0f

extern rw::Texture* gpCloudTex[2];

class CClouds
{
public:
    enum
    {
        V_CLOUD_TEXTURE_1,
        V_CLOUD_TEXTURES_TOTAL
    };

    static float CloudRotation;
    static uint32 IndividualRotation;
    static float ms_cameraRoll;
    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static void SetUpOneSkyPoly(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, uint8 R_1and2, uint8 G_1and2, uint8 B_1and2, uint8 R_3and4, uint8 G_3and4,
                                uint8 B_3and4);
    static void RenderSkyPolys();
    static bool SkyPolysCoverView();
    static void RenderBottomFromHeight();
    static float m_fVolumetricCloudDensity;
    static int32 m_VolumetricCloudsUsedNum;
    static bool m_bVolumetricCloudHeightSwitch;
    static float m_fVolumetricCloudMaxDistance;
    static float m_fVolumetricCloudWindMoveFactor;
    struct volumeClouds
    {
        bool bUsed[NUM_VOLUMETRIC_CLOUDS];
        bool bJustCreated[NUM_VOLUMETRIC_CLOUDS];
        CVector pos[NUM_VOLUMETRIC_CLOUDS];
        CVector size[NUM_VOLUMETRIC_CLOUDS];
        int32 alpha[NUM_VOLUMETRIC_CLOUDS];
        rw::Texture* pTexture[V_CLOUD_TEXTURES_TOTAL];
        CVector quadNormal[3];
        float modelX[NUM_VOLUMETRIC_CLOUD_VERTICES];
        float modelY[NUM_VOLUMETRIC_CLOUD_VERTICES];
        float modelZ[NUM_VOLUMETRIC_CLOUD_VERTICES];
        float modelU[NUM_VOLUMETRIC_CLOUD_VERTICES];
        float modelV[NUM_VOLUMETRIC_CLOUD_VERTICES];
    };
    static CClouds::volumeClouds ms_vc;
    static void VolumetricCloudsInit();
    static int32 VolumetricClouds_GetFirstFreeSlot();
    static void VolumetricClouds_Delete(int32 id);
    static int32 VolumetricClouds_Create(CVector* pPos);
    static float VolumetricCloudsGetMaxDistance();
    static void VolumetricCloudsRender();
    struct movingFog
    {
        bool bUsed[NUM_MOVING_FOG];
        CVector pos[NUM_MOVING_FOG];
        float fSize[NUM_MOVING_FOG];
        float fAlpha[NUM_MOVING_FOG];
        float fAlphaMax[NUM_MOVING_FOG];
        CVector windVector;
        float fSpeedFactor[NUM_MOVING_FOG];
        float modelU[NUM_MOVING_FOG_VERTICES];
        float modelV[NUM_MOVING_FOG_VERTICES];
        int32 quadVT[NUM_MOVING_FOG_VERTICES];
    };
    static CClouds::movingFog ms_mf;
    static void MovingFogInit();
    static float MovingFog_GetFXIntensity();
    static CVector MovingFog_GetWind();
    static int32 MovingFog_GetFirstFreeSlot();
    static void MovingFog_Delete(int32 id);
    static void MovingFog_Create(CVector* pPos);
    static void MovingFog_Update();
    static void MovingFogRender();
};
