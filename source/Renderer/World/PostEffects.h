#pragma once

#include "../../Core/_types.h"

class CPed;

// the heat haze's particles (hpX, hpY and hpS: a scanned rectangle each)
#define NUM_HEAT_HAZE_PARTICLES 180
// the grain texture's width and height (Initialise fills it with random bytes)
#define GRAIN_RASTER_SIZE 256
// infrared vision: a dead ped's heat goes from red to blue over this many ms
#define INFRARED_DEATH_FADE_TIME 10000.0f

class CPostEffects
{
private:
    static float m_fWaterFXStartUnderWaterness;

public:
    static void ImmediateModeRenderStatesStore();
    static void ImmediateModeRenderStatesSet();
    static void ImmediateModeRenderStatesReStore();
    static float GetWaterFXStartUnderWaterness()
    {
        return m_fWaterFXStartUnderWaterness;
    }
    static bool m_bHeatHazeFX;
    static bool m_bNightVision;
    static bool m_bInfraredVision;
    static bool IsVisionFXActive();
    // stream.ini's pe_* settings (CStreaming::ReadIniFile)
    static float SCREEN_EXTRA_MULT_CHANGE_RATE;
    static float SCREEN_EXTRA_MULT_BASE_CAP;
    static float SCREEN_EXTRA_MULT_BASE_MULT;
    struct imf
    {
        float screenZ;
        float recipCameraZ;
        rw::Raster* pRasterDrawBuffer;
        int32 sizeDrawBufferX;
        int32 sizeDrawBufferY;
        float fFrontBufferU1;
        float fFrontBufferV1;
        float fFrontBufferU2;
        float fFrontBufferV2;
        rw::RWDEVICE::Im2DVertex quad[6];
        rw::BlendFunction blendSrc;
        rw::BlendFunction blendDst;
        rw::bool32 bFog;
        rw::CullMode cullMode;
        rw::bool32 bZTest;
        rw::bool32 bZWrite;
        rw::bool32 bVertexAlpha;
        rw::Texture::Addressing textureAddress;
        rw::Texture::FilterMode textureFilter;
    };
    static CPostEffects::imf ms_imf;
    static void FilterFX_StoreAndSetDayNightBalance();
    static void FilterFX_RestoreDayNightBalance();
    static void NightVisionSetLights();
    static void InfraredVisionSetLightsForDefaultObjects();
    static void DoScreenModeDependentInitializations();

    static void Initialise();
    static void Close();
    static void SetupBackBufferVertex();
    static void EffectsOff();
    static void ScriptNightVisionSwitch(bool n);
    static void ScriptInfraredVisionSwitch(bool n);
    static void ScriptHeatHazeFXSwitch(bool n);
    static void Render();
    static void ColourFilter(rw::RGBA col1, rw::RGBA col2);
    static void NightVision();
    static void InfraredVision(rw::RGBA colour, rw::RGBA colourMain);
    static void InfraredVisionStoreAndSetLightsForHeatObjects(CPed* pPed);
    static void InfraredVisionRestoreLightsForHeatObjects();
    static void HeatHazeFXInit();
    static void HeatHazeFX(float fIntensity, bool bAlphaMaskMode);
    static void SetFilterMainColour(rw::Raster* pRaster, rw::RGBA colour);
    static void Grain(int32 strengthMask);
    static void UnderWaterRipple(rw::RGBA col, float xoffset, float yoffset, float speed, float freq);
    static void Update();
    static void ImmediateModeFilterStuffInitialize();
    static void DrawQuad(float xPos, float yPos, float xSize, float ySize, uint8 r, uint8 g, uint8 b, uint8 a, rw::Raster* pRaster);
    static void DrawQuadSetUVs(float u1, float v1, float u2, float v2, float u3, float v3, float u4, float v4);
    static void DrawQuadSetDefaultUVs();
    static rw::Raster* RasterCreatePostEffects(rw::Rect rect);

    // set back to true every frame
    static bool m_bSpeedFXUserFlagCurrentFrame;
    static void SpeedFXDisableForThisFrame()
    {
        m_bSpeedFXUserFlagCurrentFrame = false;
    }
    static void SpeedFX(float speed);

private:
    static rw::Raster* pRasterFrontBuffer;
    // the grain texture Initialise makes and Close destroys
    static rw::Raster* m_pGrainRaster;
    static bool m_bRainEnable;
};
