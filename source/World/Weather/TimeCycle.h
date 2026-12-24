#pragma once

#include "../../Collision/ColBox.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../../Renderer/Color.h"

class CTimeCycleBox
{
public:
    CBox m_bBox;
    int16 m_farClip;
    uint8 m_lodMult;
    int32 m_index;
    float m_percentage;
    float m_range;
};

class CColourSet
{
public:
    float m_fAmbientRed;
    float m_fAmbientGreen;
    float m_fAmbientBlue;
    float m_fAmbientRed_Obj;
    float m_fAmbientGreen_Obj;
    float m_fAmbientBlue_Obj;
    float m_fAmbientRed_BeforeBrightness;
    float m_fAmbientGreen_BeforeBrightness;
    float m_fAmbientBlue_BeforeBrightness;
    uint16 m_nSkyTopRed;
    uint16 m_nSkyTopGreen;
    uint16 m_nSkyTopBlue;
    uint16 m_nSkyBottomRed;
    uint16 m_nSkyBottomGreen;
    uint16 m_nSkyBottomBlue;
    uint16 m_nSunCoreRed;
    uint16 m_nSunCoreGreen;
    uint16 m_nSunCoreBlue;
    uint16 m_nSunCoronaRed;
    uint16 m_nSunCoronaGreen;
    uint16 m_nSunCoronaBlue;
    float m_fSunSize;
    float m_fSpriteSize;
    float m_fSpriteBrightness;
    int16 m_nShadowStrength;
    int16 m_nLightShadowStrength;
    int16 m_nPoleShadowStrength;
    float m_fFarClip;
    float m_fFogStart;
    float m_fLightsOnGroundBrightness;
    uint16 m_nLowCloudsRed;
    uint16 m_nLowCloudsGreen;
    uint16 m_nLowCloudsBlue;
    uint16 m_nFluffyCloudsBottomRed;
    uint16 m_nFluffyCloudsBottomGreen;
    uint16 m_nFluffyCloudsBottomBlue;
    float m_fWaterRed;
    float m_fWaterGreen;
    float m_fWaterBlue;
    float m_fWaterAlpha;
    float m_fPostFx1Red;
    float m_fPostFx1Green;
    float m_fPostFx1Blue;
    float m_fPostFx1Alpha;
    float m_fPostFx2Red;
    float m_fPostFx2Green;
    float m_fPostFx2Blue;
    float m_fPostFx2Alpha;
    float m_fCloudAlpha;
    uint16 m_nWaterFogAlpha;
    float m_fDirectionalLightMultiplier;
    float m_fLODMultiplier;
    CColourSet() {}
    CColourSet(int32 Time, int32 Weather);
    void Interpolate(CColourSet* pSet1, CColourSet* pSet2, float Mult1, float Mult2, bool bSkipSky);
};

// timecyc.dat's tables: a colour set for each of the day's time samples (aTimeSamples: midnight, 5, 6, 7, midday, 19,
// 20 and 22) and each weather type, eWeatherType's up to WEATHER_LAST (the extra colour sets', a time sample each,
// included)
#define NUM_TIMECYCLE_HOURS 8
#define NUM_TIMECYCLE_WEATHERS 23

// the tables as the original lays them out, lowest address first: weathers past the last one read on into the
// tables after (CColourSet::CColourSet)
struct CTimeCycleTables
{
    uint8 m_nDirectionalMult[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nWaterFogAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nHighLightMinIntensity[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fCloudAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx2Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx2Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx2Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx2Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx1Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx1Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx1Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fPostFx1Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fWaterAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fWaterBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fWaterGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fWaterRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nFluffyCloudsBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nFluffyCloudsBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nFluffyCloudsBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nLowCloudsBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nLowCloudsGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nLowCloudsRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_fLightsOnGroundBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    int16 m_fFogStart[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    int16 m_fFarClip[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nPoleShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nLightShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    int8 m_fSpriteBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    int8 m_fSpriteSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    int8 m_fSunSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoronaBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoronaGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoronaRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoreBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoreGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSunCoreRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyTopBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyTopGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nSkyTopRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientBlue_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientGreen_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientRed_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    uint8 m_nAmbientRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
};

// the riots dimmed the ambient light with it
extern float gfLaRiotsLightMult;

class CTimeCycle
{
public:
    static CTimeCycleTables ms_Tables;
    static uint8 (&m_nAmbientRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nAmbientGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nAmbientBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nAmbientRed_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nAmbientGreen_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nAmbientBlue_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyTopRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyTopGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyTopBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyBottomRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyBottomGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSkyBottomBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoreRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoreGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoreBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoronaRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoronaGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nSunCoronaBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static int8 (&m_fSunSize)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static int8 (&m_fSpriteSize)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static int8 (&m_fSpriteBrightness)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nLightShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nPoleShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static int16 (&m_fFarClip)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static int16 (&m_fFogStart)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fLightsOnGroundBrightness)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nLowCloudsRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nLowCloudsGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nLowCloudsBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nFluffyCloudsBottomRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nFluffyCloudsBottomGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nFluffyCloudsBottomBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fWaterRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fWaterGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fWaterBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fWaterAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx1Red)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx1Green)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx1Blue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx1Alpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx2Red)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx2Green)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx2Blue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fPostFx2Alpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_fCloudAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nHighLightMinIntensity)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nWaterFogAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 (&m_nDirectionalMult)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static CColourSet m_CurrentColours;
    static int16 GetShadowStrength()
    {
        return m_CurrentColours.m_nShadowStrength;
    }
    static float GetWaterRed()
    {
        return m_CurrentColours.m_fWaterRed;
    }
    static float GetWaterGreen()
    {
        return m_CurrentColours.m_fWaterGreen;
    }
    static float GetWaterBlue()
    {
        return m_CurrentColours.m_fWaterBlue;
    }
    static float GetWaterAlpha()
    {
        return m_CurrentColours.m_fWaterAlpha;
    }
    static CTimeCycleBox m_aBoxes[32];
    static int32 m_NumBoxes;
    static int32 m_FogReduction;
    static int32 m_ExtraColour;
    static int32 m_ExtraColourWeatherType;
    static bool m_bExtraColourOn;
    static float m_ExtraColourInter;
    static CVector m_vecDirnLightToSun;
    static CRGBA m_BelowHorizonGrey;
    static float m_BrightnessAddedToAmbientRed;
    static float m_BrightnessAddedToAmbientGreen;
    static float m_BrightnessAddedToAmbientBlue;
    static uint32 m_CurrentStoredValue;
    static CVector m_VectorToSun[16];
    static float m_fShadowFrontX[16];
    static float m_fShadowFrontY[16];
    static float m_fShadowSideX[16];
    static float m_fShadowSideY[16];
    static float m_fShadowDisplacementX[16];
    static float m_fShadowDisplacementY[16];

    static uint16 GetSkyTopRed()
    {
        return m_CurrentColours.m_nSkyTopRed;
    }
    static uint16 GetSkyTopGreen()
    {
        return m_CurrentColours.m_nSkyTopGreen;
    }
    static uint16 GetSkyTopBlue()
    {
        return m_CurrentColours.m_nSkyTopBlue;
    }
    static uint16 GetSkyBottomRed()
    {
        return m_CurrentColours.m_nSkyBottomRed;
    }
    static uint16 GetSkyBottomGreen()
    {
        return m_CurrentColours.m_nSkyBottomGreen;
    }
    static uint16 GetSkyBottomBlue()
    {
        return m_CurrentColours.m_nSkyBottomBlue;
    }
    static uint16 GetFogRed()
    {
        return m_CurrentColours.m_nSkyBottomRed;
    }
    static uint16 GetFogGreen()
    {
        return m_CurrentColours.m_nSkyBottomGreen;
    }
    static uint16 GetFogBlue()
    {
        return m_CurrentColours.m_nSkyBottomBlue;
    }
    static uint16 GetLowCloudsRed()
    {
        return m_CurrentColours.m_nLowCloudsRed;
    }
    static uint16 GetLowCloudsGreen()
    {
        return m_CurrentColours.m_nLowCloudsGreen;
    }
    static uint16 GetLowCloudsBlue()
    {
        return m_CurrentColours.m_nLowCloudsBlue;
    }
    static uint16 GetFluffyCloudsBottomRed()
    {
        return m_CurrentColours.m_nFluffyCloudsBottomRed;
    }
    static uint16 GetFluffyCloudsBottomGreen()
    {
        return m_CurrentColours.m_nFluffyCloudsBottomGreen;
    }
    static uint16 GetFluffyCloudsBottomBlue()
    {
        return m_CurrentColours.m_nFluffyCloudsBottomBlue;
    }
    static float GetCloudAlpha()
    {
        return m_CurrentColours.m_fCloudAlpha;
    }
    static float GetPostFx1Red()
    {
        return m_CurrentColours.m_fPostFx1Red;
    }
    static float GetPostFx1Green()
    {
        return m_CurrentColours.m_fPostFx1Green;
    }
    static float GetPostFx1Blue()
    {
        return m_CurrentColours.m_fPostFx1Blue;
    }
    static float GetPostFx1Alpha()
    {
        return m_CurrentColours.m_fPostFx1Alpha;
    }
    static float GetPostFx2Red()
    {
        return m_CurrentColours.m_fPostFx2Red;
    }
    static float GetPostFx2Green()
    {
        return m_CurrentColours.m_fPostFx2Green;
    }
    static float GetPostFx2Blue()
    {
        return m_CurrentColours.m_fPostFx2Blue;
    }
    static float GetPostFx2Alpha()
    {
        return m_CurrentColours.m_fPostFx2Alpha;
    }
    static uint8 GetBelowHorizonGreyRed()
    {
        return m_BelowHorizonGrey.red;
    }
    static uint8 GetBelowHorizonGreyGreen()
    {
        return m_BelowHorizonGrey.green;
    }
    static uint8 GetBelowHorizonGreyBlue()
    {
        return m_BelowHorizonGrey.blue;
    }
    static void Initialise(bool bPalFile);
    static void Update();
    static void CalcColoursForPoint(CVector Coors, CColourSet* pResult);
    static float FindFarClipForCoors(CVector Coors);
    static void StartExtraColour(int32 ExtraColour, bool bFade);
    static void StopExtraColour(bool bFade);
    static void AddOne(CBox& bBox, int16 farClip, int32 index, float percentage, float range, float LODMult);
    static void FindTimeCycleBox(CVector vec, CTimeCycleBox** ppCurrentTCB, float* pBoxStrength, bool bLOD, bool bFarClip, CTimeCycleBox* pAlreadyFoundBox);
    static void SetConstantParametersForPostFX();

    static uint16 GetWaterFogIntensityPercent()
    {
        return m_CurrentColours.m_nWaterFogAlpha;
    }
    static float GetDirectionalRed()
    {
        return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f);
    }
    static float GetDirectionalGreen()
    {
        return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f);
    }
    static float GetDirectionalBlue()
    {
        return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f);
    }
    static float GetAmbientRed();
    static float GetAmbientGreen();
    static float GetAmbientBlue();
    static float GetAmbientRed_Obj();
    static float GetAmbientGreen_Obj();
    static float GetAmbientBlue_Obj();
    static uint16 GetSunCoreRed()
    {
        return m_CurrentColours.m_nSunCoreRed;
    }
    static uint16 GetSunCoreGreen()
    {
        return m_CurrentColours.m_nSunCoreGreen;
    }
    static uint16 GetSunCoreBlue()
    {
        return m_CurrentColours.m_nSunCoreBlue;
    }
    static uint16 GetSunCoronaRed()
    {
        return m_CurrentColours.m_nSunCoronaRed;
    }
    static uint16 GetSunCoronaGreen()
    {
        return m_CurrentColours.m_nSunCoronaGreen;
    }
    static uint16 GetSunCoronaBlue()
    {
        return m_CurrentColours.m_nSunCoronaBlue;
    }
    static float GetSunSize()
    {
        return m_CurrentColours.m_fSunSize / 10.0f;
    }
    static float GetLODMultiplier()
    {
        return m_CurrentColours.m_fLODMultiplier;
    }
    static float GetSpriteSize()
    {
        return m_CurrentColours.m_fSpriteSize / 10.0f;
    }
    static float GetSpriteBrightness()
    {
        return m_CurrentColours.m_fSpriteBrightness / 10.0f;
    }
    static float GetLightsOnGroundBrightness()
    {
        return m_CurrentColours.m_fLightsOnGroundBrightness / 10.0f;
    }
    static float GetAmbientGreen_BeforeBrightness();
    static float GetAmbientRed_BeforeBrightness();
    static float GetAmbientBlue_BeforeBrightness();
    static int16 GetLightShadowStrength()
    {
        return m_CurrentColours.m_nLightShadowStrength;
    }
    static int16 GetPoleShadowStrength()
    {
        return m_CurrentColours.m_nPoleShadowStrength;
    }
    static float GetFarClip()
    {
        return m_CurrentColours.m_fFarClip;
    }
    static float GetFogStart()
    {
        return m_CurrentColours.m_fFogStart;
    }
    static void SetFogRed(uint16 Fog)
    {
        m_CurrentColours.m_nSkyBottomRed = Fog;
    }
    static void SetFogGreen(uint16 Fog)
    {
        m_CurrentColours.m_nSkyBottomGreen = Fog;
    }
    static void SetFogBlue(uint16 Fog)
    {
        m_CurrentColours.m_nSkyBottomBlue = Fog;
    }
};
