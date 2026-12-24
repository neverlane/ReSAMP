#include "TimeCycle.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../Renderer/World/Coronas.h"
#include "../../Renderer/World/PostEffects.h"
#include "../../Renderer/World/Shadows.h"
#include "../Camera/Camera.h"
#include "../ZoneCull.h"
#include "Clock.h"
#include "Weather.h"
// for handling.cfg's units
#include "../../Core/FileMgr.h"
#include "../../ModLoader/DataMerge.h"
#include "../../Vehicles/HandlingMgr.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

float gfLaRiotsLightMult = 1.0f;

CTimeCycleTables CTimeCycle::ms_Tables;
static_assert(sizeof(CTimeCycleTables) == 0x24a8, "the tables lie back to back, as the original's do");
bool CTimeCycle::m_bExtraColourOn;
int32 CTimeCycle::m_NumBoxes;
CColourSet CTimeCycle::m_CurrentColours;
uint8 (&CTimeCycle::m_nAmbientRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientRed;
uint8 (&CTimeCycle::m_nAmbientGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientGreen;
uint8 (&CTimeCycle::m_nAmbientBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientBlue;
uint8 (&CTimeCycle::m_nAmbientRed_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientRed_Obj;
uint8 (&CTimeCycle::m_nAmbientGreen_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientGreen_Obj;
uint8 (&CTimeCycle::m_nAmbientBlue_Obj)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nAmbientBlue_Obj;
uint8 (&CTimeCycle::m_nSkyTopRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyTopRed;
uint8 (&CTimeCycle::m_nSkyTopGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyTopGreen;
uint8 (&CTimeCycle::m_nSkyTopBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyTopBlue;
uint8 (&CTimeCycle::m_nSkyBottomRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyBottomRed;
uint8 (&CTimeCycle::m_nSkyBottomGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyBottomGreen;
uint8 (&CTimeCycle::m_nSkyBottomBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSkyBottomBlue;
uint8 (&CTimeCycle::m_nSunCoreRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoreRed;
uint8 (&CTimeCycle::m_nSunCoreGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoreGreen;
uint8 (&CTimeCycle::m_nSunCoreBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoreBlue;
uint8 (&CTimeCycle::m_nSunCoronaRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoronaRed;
uint8 (&CTimeCycle::m_nSunCoronaGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoronaGreen;
uint8 (&CTimeCycle::m_nSunCoronaBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nSunCoronaBlue;
int8 (&CTimeCycle::m_fSunSize)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fSunSize;
int8 (&CTimeCycle::m_fSpriteSize)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fSpriteSize;
int8 (&CTimeCycle::m_fSpriteBrightness)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fSpriteBrightness;
uint8 (&CTimeCycle::m_nShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nShadowStrength;
uint8 (&CTimeCycle::m_nLightShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nLightShadowStrength;
uint8 (&CTimeCycle::m_nPoleShadowStrength)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nPoleShadowStrength;
int16 (&CTimeCycle::m_fFarClip)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fFarClip;
int16 (&CTimeCycle::m_fFogStart)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fFogStart;
uint8 (&CTimeCycle::m_fLightsOnGroundBrightness)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fLightsOnGroundBrightness;
uint8 (&CTimeCycle::m_nLowCloudsRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nLowCloudsRed;
uint8 (&CTimeCycle::m_nLowCloudsGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nLowCloudsGreen;
uint8 (&CTimeCycle::m_nLowCloudsBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nLowCloudsBlue;
uint8 (&CTimeCycle::m_nFluffyCloudsBottomRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nFluffyCloudsBottomRed;
uint8 (&CTimeCycle::m_nFluffyCloudsBottomGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nFluffyCloudsBottomGreen;
uint8 (&CTimeCycle::m_nFluffyCloudsBottomBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nFluffyCloudsBottomBlue;
uint8 (&CTimeCycle::m_fWaterRed)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fWaterRed;
uint8 (&CTimeCycle::m_fWaterGreen)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fWaterGreen;
uint8 (&CTimeCycle::m_fWaterBlue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fWaterBlue;
uint8 (&CTimeCycle::m_fWaterAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fWaterAlpha;
uint8 (&CTimeCycle::m_fPostFx1Red)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx1Red;
uint8 (&CTimeCycle::m_fPostFx1Green)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx1Green;
uint8 (&CTimeCycle::m_fPostFx1Blue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx1Blue;
uint8 (&CTimeCycle::m_fPostFx1Alpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx1Alpha;
uint8 (&CTimeCycle::m_fPostFx2Red)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx2Red;
uint8 (&CTimeCycle::m_fPostFx2Green)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx2Green;
uint8 (&CTimeCycle::m_fPostFx2Blue)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx2Blue;
uint8 (&CTimeCycle::m_fPostFx2Alpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fPostFx2Alpha;
uint8 (&CTimeCycle::m_fCloudAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_fCloudAlpha;
uint8 (&CTimeCycle::m_nHighLightMinIntensity)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nHighLightMinIntensity;
uint8 (&CTimeCycle::m_nWaterFogAlpha)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nWaterFogAlpha;
uint8 (&CTimeCycle::m_nDirectionalMult)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS] = CTimeCycle::ms_Tables.m_nDirectionalMult;
CTimeCycleBox CTimeCycle::m_aBoxes[32];
uint32 CTimeCycle::m_CurrentStoredValue;
CVector CTimeCycle::m_VectorToSun[16];
float CTimeCycle::m_fShadowFrontX[16];
float CTimeCycle::m_fShadowFrontY[16];
float CTimeCycle::m_fShadowSideX[16];
float CTimeCycle::m_fShadowSideY[16];
float CTimeCycle::m_fShadowDisplacementX[16];
float CTimeCycle::m_fShadowDisplacementY[16];
int32 CTimeCycle::m_FogReduction;
int32 CTimeCycle::m_ExtraColour;
int32 CTimeCycle::m_ExtraColourWeatherType;
float CTimeCycle::m_ExtraColourInter;
CRGBA CTimeCycle::m_BelowHorizonGrey(70, 70, 70, 255);
CVector CTimeCycle::m_vecDirnLightToSun;
float CTimeCycle::m_BrightnessAddedToAmbientRed;
float CTimeCycle::m_BrightnessAddedToAmbientGreen;
float CTimeCycle::m_BrightnessAddedToAmbientBlue;

// copies of the current weather types; nothing else reads them
static int16 oldWeather = CWeather::OldWeatherType, newWeather = CWeather::NewWeatherType;

static uint8 aTimeSamples[NUM_TIMECYCLE_HOURS + 1] = {0, 5, 6, 7, 12, 19, 20, 22, 24};

// a table's value as the original reads it: weathers past the last one (sa-mp servers can set up to 255) run on
// into the tables after it, past all of them it's 0
template <typename T>
static T ReadTable(const T (&table)[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS], int32 Time, int32 Weather)
{
    const uint8* pTables = (const uint8*)&CTimeCycle::ms_Tables;
    const size_t offset = ((const uint8*)table - pTables) + (size_t)(Time * NUM_TIMECYCLE_WEATHERS + Weather) * sizeof(T);
    T value = 0;
    if (Weather >= 0 && offset + sizeof(T) <= sizeof(CTimeCycle::ms_Tables))
        memcpy(&value, pTables + offset, sizeof(T));
    return value;
}

CColourSet::CColourSet(int32 Time, int32 Weather)
{
    m_fAmbientRed = ReadTable(CTimeCycle::m_nAmbientRed, Time, Weather);
    m_fAmbientGreen = ReadTable(CTimeCycle::m_nAmbientGreen, Time, Weather);
    m_fAmbientBlue = ReadTable(CTimeCycle::m_nAmbientBlue, Time, Weather);

    m_fAmbientRed_Obj = ReadTable(CTimeCycle::m_nAmbientRed_Obj, Time, Weather);
    m_fAmbientGreen_Obj = ReadTable(CTimeCycle::m_nAmbientGreen_Obj, Time, Weather);
    m_fAmbientBlue_Obj = ReadTable(CTimeCycle::m_nAmbientBlue_Obj, Time, Weather);

    m_nSkyTopRed = ReadTable(CTimeCycle::m_nSkyTopRed, Time, Weather);
    m_nSkyTopGreen = ReadTable(CTimeCycle::m_nSkyTopGreen, Time, Weather);
    m_nSkyTopBlue = ReadTable(CTimeCycle::m_nSkyTopBlue, Time, Weather);

    m_nSkyBottomRed = ReadTable(CTimeCycle::m_nSkyBottomRed, Time, Weather);
    m_nSkyBottomGreen = ReadTable(CTimeCycle::m_nSkyBottomGreen, Time, Weather);
    m_nSkyBottomBlue = ReadTable(CTimeCycle::m_nSkyBottomBlue, Time, Weather);

    m_nSunCoreRed = ReadTable(CTimeCycle::m_nSunCoreRed, Time, Weather);
    m_nSunCoreGreen = ReadTable(CTimeCycle::m_nSunCoreGreen, Time, Weather);
    m_nSunCoreBlue = ReadTable(CTimeCycle::m_nSunCoreBlue, Time, Weather);

    m_nSunCoronaRed = ReadTable(CTimeCycle::m_nSunCoronaRed, Time, Weather);
    m_nSunCoronaGreen = ReadTable(CTimeCycle::m_nSunCoronaGreen, Time, Weather);
    m_nSunCoronaBlue = ReadTable(CTimeCycle::m_nSunCoronaBlue, Time, Weather);

    m_fSunSize = ReadTable(CTimeCycle::m_fSunSize, Time, Weather);
    m_fSpriteSize = ReadTable(CTimeCycle::m_fSpriteSize, Time, Weather);
    m_fSpriteBrightness = ReadTable(CTimeCycle::m_fSpriteBrightness, Time, Weather);
    m_nShadowStrength = ReadTable(CTimeCycle::m_nShadowStrength, Time, Weather);
    m_nLightShadowStrength = ReadTable(CTimeCycle::m_nLightShadowStrength, Time, Weather);
    m_nPoleShadowStrength = ReadTable(CTimeCycle::m_nPoleShadowStrength, Time, Weather);

    m_fFarClip = ReadTable(CTimeCycle::m_fFarClip, Time, Weather);
    m_fFogStart = ReadTable(CTimeCycle::m_fFogStart, Time, Weather);

    m_fLightsOnGroundBrightness = ReadTable(CTimeCycle::m_fLightsOnGroundBrightness, Time, Weather);

    m_nLowCloudsRed = ReadTable(CTimeCycle::m_nLowCloudsRed, Time, Weather);
    m_nLowCloudsGreen = ReadTable(CTimeCycle::m_nLowCloudsGreen, Time, Weather);
    m_nLowCloudsBlue = ReadTable(CTimeCycle::m_nLowCloudsBlue, Time, Weather);

    m_nFluffyCloudsBottomRed = ReadTable(CTimeCycle::m_nFluffyCloudsBottomRed, Time, Weather);
    m_nFluffyCloudsBottomGreen = ReadTable(CTimeCycle::m_nFluffyCloudsBottomGreen, Time, Weather);
    m_nFluffyCloudsBottomBlue = ReadTable(CTimeCycle::m_nFluffyCloudsBottomBlue, Time, Weather);

    m_fWaterRed = ReadTable(CTimeCycle::m_fWaterRed, Time, Weather);
    m_fWaterGreen = ReadTable(CTimeCycle::m_fWaterGreen, Time, Weather);
    m_fWaterBlue = ReadTable(CTimeCycle::m_fWaterBlue, Time, Weather);
    m_fWaterAlpha = ReadTable(CTimeCycle::m_fWaterAlpha, Time, Weather);

    m_fPostFx1Red = ReadTable(CTimeCycle::m_fPostFx1Red, Time, Weather);
    m_fPostFx1Green = ReadTable(CTimeCycle::m_fPostFx1Green, Time, Weather);
    m_fPostFx1Blue = ReadTable(CTimeCycle::m_fPostFx1Blue, Time, Weather);
    m_fPostFx1Alpha = ReadTable(CTimeCycle::m_fPostFx1Alpha, Time, Weather);

    m_fPostFx2Red = ReadTable(CTimeCycle::m_fPostFx2Red, Time, Weather);
    m_fPostFx2Green = ReadTable(CTimeCycle::m_fPostFx2Green, Time, Weather);
    m_fPostFx2Blue = ReadTable(CTimeCycle::m_fPostFx2Blue, Time, Weather);
    m_fPostFx2Alpha = ReadTable(CTimeCycle::m_fPostFx2Alpha, Time, Weather);

    m_fCloudAlpha = ReadTable(CTimeCycle::m_fCloudAlpha, Time, Weather);
    m_nWaterFogAlpha = ReadTable(CTimeCycle::m_nWaterFogAlpha, Time, Weather);

    m_fDirectionalLightMultiplier = ReadTable(CTimeCycle::m_nDirectionalMult, Time, Weather) / 100.0f;
    m_fLODMultiplier = 1.0f;
}

float InterpColorFloat(float val1, float mult1, float val2, float mult2)
{
    float color = val1 * mult1 + val2 * mult2;
    return color;
}

float InterpValFloat(float val1, float mult1, float val2, float mult2)
{
    const float f = (val1 * mult1) + (val2 * mult2);
    return f;
}

int InterpValInt(int val1, float mult1, int val2, float mult2)
{
    float f = (val1 * mult1) + (val2 * mult2);
    return f;
}

int InterpColorInt(int val1, float mult1, int val2, float mult2)
{
    float color = val1 * mult1 + val2 * mult2;
    return color;
}

void CColourSet::Interpolate(CColourSet* pSet1, CColourSet* pSet2, float Mult1, float Mult2, bool bSkipSky)
{
    if (!bSkipSky)
    {
        m_nSkyTopRed = InterpValInt(pSet1->m_nSkyTopRed, Mult1, pSet2->m_nSkyTopRed, Mult2);
        m_nSkyTopGreen = InterpValInt(pSet1->m_nSkyTopGreen, Mult1, pSet2->m_nSkyTopGreen, Mult2);
        m_nSkyTopBlue = InterpValInt(pSet1->m_nSkyTopBlue, Mult1, pSet2->m_nSkyTopBlue, Mult2);

        m_nSkyBottomRed = InterpValInt(pSet1->m_nSkyBottomRed, Mult1, pSet2->m_nSkyBottomRed, Mult2);
        m_nSkyBottomGreen = InterpValInt(pSet1->m_nSkyBottomGreen, Mult1, pSet2->m_nSkyBottomGreen, Mult2);
        m_nSkyBottomBlue = InterpValInt(pSet1->m_nSkyBottomBlue, Mult1, pSet2->m_nSkyBottomBlue, Mult2);

        m_nSunCoreRed = InterpValInt(pSet1->m_nSunCoreRed, Mult1, pSet2->m_nSunCoreRed, Mult2);
        m_nSunCoreGreen = InterpValInt(pSet1->m_nSunCoreGreen, Mult1, pSet2->m_nSunCoreGreen, Mult2);
        m_nSunCoreBlue = InterpValInt(pSet1->m_nSunCoreBlue, Mult1, pSet2->m_nSunCoreBlue, Mult2);

        m_nSunCoronaRed = InterpValInt(pSet1->m_nSunCoronaRed, Mult1, pSet2->m_nSunCoronaRed, Mult2);
        m_nSunCoronaGreen = InterpValInt(pSet1->m_nSunCoronaGreen, Mult1, pSet2->m_nSunCoronaGreen, Mult2);
        m_nSunCoronaBlue = InterpValInt(pSet1->m_nSunCoronaBlue, Mult1, pSet2->m_nSunCoronaBlue, Mult2);

        m_fSunSize = InterpValFloat(pSet1->m_fSunSize, Mult1, pSet2->m_fSunSize, Mult2);

        m_nLowCloudsRed = InterpValInt(pSet1->m_nLowCloudsRed, Mult1, pSet2->m_nLowCloudsRed, Mult2);
        m_nLowCloudsGreen = InterpValInt(pSet1->m_nLowCloudsGreen, Mult1, pSet2->m_nLowCloudsGreen, Mult2);
        m_nLowCloudsBlue = InterpValInt(pSet1->m_nLowCloudsBlue, Mult1, pSet2->m_nLowCloudsBlue, Mult2);

        m_nFluffyCloudsBottomRed = InterpValInt(pSet1->m_nFluffyCloudsBottomRed, Mult1, pSet2->m_nFluffyCloudsBottomRed, Mult2);
        m_nFluffyCloudsBottomGreen = InterpValInt(pSet1->m_nFluffyCloudsBottomGreen, Mult1, pSet2->m_nFluffyCloudsBottomGreen, Mult2);
        m_nFluffyCloudsBottomBlue = InterpValInt(pSet1->m_nFluffyCloudsBottomBlue, Mult1, pSet2->m_nFluffyCloudsBottomBlue, Mult2);
    }

    m_fAmbientRed = InterpColorFloat(pSet1->m_fAmbientRed, Mult1, pSet2->m_fAmbientRed, Mult2);
    m_fAmbientGreen = InterpColorFloat(pSet1->m_fAmbientGreen, Mult1, pSet2->m_fAmbientGreen, Mult2);
    m_fAmbientBlue = InterpColorFloat(pSet1->m_fAmbientBlue, Mult1, pSet2->m_fAmbientBlue, Mult2);

    m_fAmbientRed_Obj = InterpColorFloat(pSet1->m_fAmbientRed_Obj, Mult1, pSet2->m_fAmbientRed_Obj, Mult2);
    m_fAmbientGreen_Obj = InterpColorFloat(pSet1->m_fAmbientGreen_Obj, Mult1, pSet2->m_fAmbientGreen_Obj, Mult2);
    m_fAmbientBlue_Obj = InterpColorFloat(pSet1->m_fAmbientBlue_Obj, Mult1, pSet2->m_fAmbientBlue_Obj, Mult2);

    m_fSpriteSize = InterpValFloat(pSet1->m_fSpriteSize, Mult1, pSet2->m_fSpriteSize, Mult2);
    m_fSpriteBrightness = InterpValFloat(pSet1->m_fSpriteBrightness, Mult1, pSet2->m_fSpriteBrightness, Mult2);

    m_nShadowStrength = InterpValInt(pSet1->m_nShadowStrength, Mult1, pSet2->m_nShadowStrength, Mult2);
    m_nLightShadowStrength = InterpValInt(pSet1->m_nLightShadowStrength, Mult1, pSet2->m_nLightShadowStrength, Mult2);
    m_nPoleShadowStrength = InterpValInt(pSet1->m_nPoleShadowStrength, Mult1, pSet2->m_nPoleShadowStrength, Mult2);

    m_fFarClip = InterpValFloat(pSet1->m_fFarClip, Mult1, pSet2->m_fFarClip, Mult2);

    m_fFogStart = InterpValFloat(pSet1->m_fFogStart, Mult1, pSet2->m_fFogStart, Mult2);

    m_fPostFx1Red = InterpColorFloat(pSet1->m_fPostFx1Red, Mult1, pSet2->m_fPostFx1Red, Mult2);
    m_fPostFx1Green = InterpColorFloat(pSet1->m_fPostFx1Green, Mult1, pSet2->m_fPostFx1Green, Mult2);
    m_fPostFx1Blue = InterpColorFloat(pSet1->m_fPostFx1Blue, Mult1, pSet2->m_fPostFx1Blue, Mult2);
    m_fPostFx1Alpha = InterpColorFloat(pSet1->m_fPostFx1Alpha, Mult1, pSet2->m_fPostFx1Alpha, Mult2);

    m_fPostFx2Red = InterpColorFloat(pSet1->m_fPostFx2Red, Mult1, pSet2->m_fPostFx2Red, Mult2);
    m_fPostFx2Green = InterpColorFloat(pSet1->m_fPostFx2Green, Mult1, pSet2->m_fPostFx2Green, Mult2);
    m_fPostFx2Blue = InterpColorFloat(pSet1->m_fPostFx2Blue, Mult1, pSet2->m_fPostFx2Blue, Mult2);
    m_fPostFx2Alpha = InterpColorFloat(pSet1->m_fPostFx2Alpha, Mult1, pSet2->m_fPostFx2Alpha, Mult2);

    m_fLightsOnGroundBrightness = InterpValFloat(pSet1->m_fLightsOnGroundBrightness, Mult1, pSet2->m_fLightsOnGroundBrightness, Mult2);
    m_fCloudAlpha = InterpColorFloat(pSet1->m_fCloudAlpha, Mult1, pSet2->m_fCloudAlpha, Mult2);
    m_nWaterFogAlpha = InterpColorInt(pSet1->m_nWaterFogAlpha, Mult1, pSet2->m_nWaterFogAlpha, Mult2);

    m_fDirectionalLightMultiplier = InterpValFloat(pSet1->m_fDirectionalLightMultiplier, Mult1, pSet2->m_fDirectionalLightMultiplier, Mult2);
    m_fLODMultiplier = InterpValFloat(pSet1->m_fLODMultiplier, Mult1, pSet2->m_fLODMultiplier, Mult2);

    m_fWaterRed = InterpColorFloat(pSet1->m_fWaterRed, Mult1, pSet2->m_fWaterRed, Mult2);
    m_fWaterGreen = InterpColorFloat(pSet1->m_fWaterGreen, Mult1, pSet2->m_fWaterGreen, Mult2);
    m_fWaterBlue = InterpColorFloat(pSet1->m_fWaterBlue, Mult1, pSet2->m_fWaterBlue, Mult2);
    m_fWaterAlpha = InterpColorFloat(pSet1->m_fWaterAlpha, Mult1, pSet2->m_fWaterAlpha, Mult2);
}

// the values on a timecyc.dat line
#define TIMECYC_LINE_VALUES 52

// no colorcycle.dat part; the sun's direction is worked out from two angles
void CTimeCycle::Initialise(bool bPalFile)
{
    int32 nAmbR, nAmbG, nAmbB, nAmbR_Obj, nAmbG_Obj, nAmbB_Obj, nSkyTopR, nSkyTopG, nSkyTopB, nSkyBotR, nSkyBotG, nSkyBotB;
    int32 nDirR, nDirG, nDirB, nSunCoreR, nSunCoreG, nSunCoreB, nSunCoronaR, nSunCoronaG, nSunCoronaB;
    float fSunSize, fSpriteSize, fSpriteBrightness, fFarClip, fFogStart, fLightsOnGroundBrightness;
    int32 nShadowStrength, nLightShadowStrength, nPoleShadowStrength, nCloudR, nCloudG, nCloudB;
    int32 nFluffBotR, nFluffBotG, nFluffBotB, nHighLightMinIntensity, nWaterFogAlpha;
    float fWaterRed, fWaterGreen, fWaterBlue, fWaterAlpha;
    float fPostFx1Red, fPostFx1Green, fPostFx1Blue, fPostFx1Alpha;
    float fPostFx2Red, fPostFx2Green, fPostFx2Blue, fPostFx2Alpha;
    float fCloudAlpha;
    float fDirLightMult;
    int32 nLastAmbR = 0, nLastAmbG = 0, nLastAmbB = 0;
    FILE* fid;
    int16 i;
    int16 Weathers;
    const char* pLine;

    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\TIMECYC.DAT"), "rb");
    static constexpr const char* fallback[NUM_TIMECYCLE_HOURS] = {
        "20 24 38 32 36 50 255 255 255 6 10 26 28 36 60 175 190 220 130 155 200 1 1 1 20 60 20 1000 500 1 "
        "32 40 60 24 30 48 10 24 44 160 0 0 0 0 0 0 0 0 128 220 0 0.18",
        "28 32 48 40 44 58 255 255 255 14 22 50 76 72 102 220 180 158 210 140 120 1 1 1 25 60 24 1000 500 1 "
        "64 68 94 52 50 78 16 34 58 160 0 0 0 0 0 0 0 0 128 220 0 0.25",
        "62 54 62 76 68 72 255 255 255 48 68 118 245 154 106 255 202 142 255 134 76 1 1 1 45 60 36 1000 500 1 "
        "212 158 142 154 112 108 42 60 86 160 0 0 0 0 0 0 0 0 128 220 0 0.5",
        "88 86 94 98 94 96 255 255 255 72 112 176 248 208 172 255 232 186 255 190 132 1 1 1 65 60 48 1000 500 1 "
        "230 208 194 182 166 162 48 82 110 160 0 0 0 0 0 0 0 0 128 220 0 0.8",
        "100 105 115 110 110 110 255 255 255 65 130 210 185 210 235 255 250 220 255 240 200 1 1 1 80 60 60 1000 500 1 "
        "210 220 230 180 190 205 40 95 130 160 0 0 0 0 0 0 0 0 128 220 0 1",
        "92 76 72 104 86 82 255 255 255 74 94 158 255 162 96 255 210 132 255 140 70 1 1 1 58 60 44 1000 500 1 "
        "244 175 130 184 118 104 56 74 100 160 0 0 0 0 0 0 0 0 128 220 0 0.7",
        "52 44 62 64 54 74 255 255 255 34 40 90 170 88 102 252 158 110 230 96 72 1 1 1 34 60 30 1000 500 1 "
        "144 94 116 96 68 98 34 44 72 160 0 0 0 0 0 0 0 0 128 220 0 0.38",
        "24 28 44 36 40 54 255 255 255 10 16 36 42 46 76 180 188 218 144 152 194 1 1 1 22 60 22 1000 500 1 "
        "44 48 72 32 36 56 12 28 50 160 0 0 0 0 0 0 0 0 128 220 0 0.2",
    };

    for (i = 0; i < NUM_TIMECYCLE_WEATHERS; i++)
    {
        for (Weathers = 0; Weathers < NUM_TIMECYCLE_HOURS; Weathers++)
        {
            pLine = nullptr;
            if (fid)
            {
                do
                {
                    pLine = CFileMgr::LoadLine(fid);
                } while (pLine && (pLine[0] == '/' || pLine[0] == '\0'));
            }
            if (!pLine)
                pLine = fallback[Weathers];

            // silentpatch: the pc file has no directional multiplier
            fDirLightMult = 1.0f;

            int32 nParsed =
                sscanf(pLine,
                       "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                       "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                       &nAmbR, &nAmbG, &nAmbB, &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR, &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB,
                       &nSunCoreR, &nSunCoreG, &nSunCoreB, &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness, &nShadowStrength,
                       &nLightShadowStrength, &nPoleShadowStrength, &fFarClip, &fFogStart, &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG,
                       &nFluffBotB, &fWaterRed, &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green, &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red,
                       &fPostFx2Green, &fPostFx2Blue, &fCloudAlpha, &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);

            // silentpatch: the pc file's rainy countryside line misses its first two values and has the third corrupted, it's read past them with
            // the ambient of the last good line
            if (nParsed <= TIMECYC_LINE_VALUES - 3)
            {
                sscanf(pLine,
                       "%*d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                       "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                       &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR, &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB, &nSunCoreR, &nSunCoreG,
                       &nSunCoreB, &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness, &nShadowStrength, &nLightShadowStrength,
                       &nPoleShadowStrength, &fFarClip, &fFogStart, &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG, &nFluffBotB, &fWaterRed,
                       &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green, &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red, &fPostFx2Green,
                       &fPostFx2Blue, &fCloudAlpha, &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);
                nAmbR = nLastAmbR;
                nAmbG = nLastAmbG;
                nAmbB = nLastAmbB;
            }
            else
            {
                nLastAmbR = nAmbR;
                nLastAmbG = nAmbG;
                nLastAmbB = nAmbB;
            }

            m_nAmbientRed[Weathers][i] = nAmbR;
            m_nAmbientGreen[Weathers][i] = nAmbG;
            m_nAmbientBlue[Weathers][i] = nAmbB;
            m_nAmbientRed_Obj[Weathers][i] = nAmbR_Obj;
            m_nAmbientGreen_Obj[Weathers][i] = nAmbG_Obj;
            m_nAmbientBlue_Obj[Weathers][i] = nAmbB_Obj;
            m_nSkyTopRed[Weathers][i] = nSkyTopR;
            m_nSkyTopGreen[Weathers][i] = nSkyTopG;
            m_nSkyTopBlue[Weathers][i] = nSkyTopB;
            m_nSkyBottomRed[Weathers][i] = nSkyBotR;
            m_nSkyBottomGreen[Weathers][i] = nSkyBotG;
            m_nSkyBottomBlue[Weathers][i] = nSkyBotB;
            m_nSunCoreRed[Weathers][i] = nSunCoreR;
            m_nSunCoreGreen[Weathers][i] = nSunCoreG;
            m_nSunCoreBlue[Weathers][i] = nSunCoreB;
            m_nSunCoronaRed[Weathers][i] = nSunCoronaR;
            m_nSunCoronaGreen[Weathers][i] = nSunCoronaG;
            m_nSunCoronaBlue[Weathers][i] = nSunCoronaB;
            m_fSunSize[Weathers][i] = fSunSize * 10.0f + 0.5f;
            m_fSpriteSize[Weathers][i] = fSpriteSize * 10.0f + 0.5f;
            m_fSpriteBrightness[Weathers][i] = fSpriteBrightness * 10.0f + 0.5f;
            m_nShadowStrength[Weathers][i] = nShadowStrength;
            m_nLightShadowStrength[Weathers][i] = nLightShadowStrength;
            m_nPoleShadowStrength[Weathers][i] = nPoleShadowStrength;
            m_fFarClip[Weathers][i] = fFarClip;
            m_fFogStart[Weathers][i] = fFogStart;
            m_fLightsOnGroundBrightness[Weathers][i] = fLightsOnGroundBrightness * 10.0f + 0.5f;
            m_nLowCloudsRed[Weathers][i] = nCloudR;
            m_nLowCloudsGreen[Weathers][i] = nCloudG;
            m_nLowCloudsBlue[Weathers][i] = nCloudB;
            m_nFluffyCloudsBottomRed[Weathers][i] = nFluffBotR;
            m_nFluffyCloudsBottomGreen[Weathers][i] = nFluffBotG;
            m_nFluffyCloudsBottomBlue[Weathers][i] = nFluffBotB;
            m_fWaterRed[Weathers][i] = fWaterRed;
            m_fWaterGreen[Weathers][i] = fWaterGreen;
            m_fWaterBlue[Weathers][i] = fWaterBlue;
            m_fWaterAlpha[Weathers][i] = fWaterAlpha;
            m_fPostFx1Red[Weathers][i] = fPostFx1Red;
            m_fPostFx1Green[Weathers][i] = fPostFx1Green;
            m_fPostFx1Blue[Weathers][i] = fPostFx1Blue;
            m_fPostFx2Red[Weathers][i] = fPostFx2Red;
            m_fPostFx2Green[Weathers][i] = fPostFx2Green;
            m_fPostFx2Blue[Weathers][i] = fPostFx2Blue;
            m_fPostFx1Alpha[Weathers][i] = fPostFx1Alpha * 2.0f;
            m_fPostFx2Alpha[Weathers][i] = fPostFx2Alpha * 2.0f;
            m_fCloudAlpha[Weathers][i] = fCloudAlpha;
            m_nHighLightMinIntensity[Weathers][i] = nHighLightMinIntensity;
            m_nWaterFogAlpha[Weathers][i] = nWaterFogAlpha;
            // silentpatch: scaled before it's stored, the byte truncated it to 0 or 1 first
            m_nDirectionalMult[Weathers][i] = fDirLightMult * 100.0f;
        }
    }

    if (fid)
        CFileMgr::CloseFile(fid);

    // -3 * PI / 4 rounded to float
    m_vecDirnLightToSun.x = cos(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.y = sin(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.z = sin(PI / 4.0f);
    m_vecDirnLightToSun.Normalise();

    m_FogReduction = 0;

    m_bExtraColourOn = false;
}

void CTimeCycle::StartExtraColour(int32 ExtraColour, bool bFade)
{
    m_ExtraColour = ExtraColour % NUM_TIMECYCLE_HOURS;
    m_ExtraColourWeatherType = ExtraColour / NUM_TIMECYCLE_HOURS + WEATHER_EXTRACOLOURS_1;
    m_bExtraColourOn = true;
    if (bFade)
        m_ExtraColourInter = 0.0f;
    else
        m_ExtraColourInter = 1.0f;
}

void CTimeCycle::StopExtraColour(bool bFade)
{
    m_bExtraColourOn = false;
    if (!bFade)
        m_ExtraColourInter = 0.0f;
}

void CTimeCycle::AddOne(CBox& bBox, int16 farClip, int32 index, float percentage, float range, float LODMult)
{
    m_aBoxes[m_NumBoxes].m_bBox = bBox;
    m_aBoxes[m_NumBoxes].m_farClip = farClip;
    m_aBoxes[m_NumBoxes].m_index = index;
    m_aBoxes[m_NumBoxes].m_percentage = percentage * 0.01f;
    m_aBoxes[m_NumBoxes].m_range = range;
    if (LODMult > 4.0f)
        LODMult = 4.0f;
    m_aBoxes[m_NumBoxes].m_lodMult = LODMult * 32.0f;
    m_NumBoxes++;
}

void CTimeCycle::FindTimeCycleBox(CVector vec, CTimeCycleBox** ppCurrentTCB, float* pBoxStrength, bool bLOD, bool bFarClip, CTimeCycleBox* pAlreadyFoundBox)
{
    *ppCurrentTCB = NULL;
    *pBoxStrength = 0.0f;

    for (int32 i = 0; i < m_NumBoxes; i++)
    {
        CTimeCycleBox* pTestTCBox = &m_aBoxes[i];

        // the original tests the box's address
        if (pTestTCBox == NULL)
            continue;
        if (bLOD && pTestTCBox->m_lodMult == 32.0f)
            continue;
        if (bFarClip && pTestTCBox->m_farClip == 0)
            continue;
        if (pTestTCBox != pAlreadyFoundBox)
        {
            float range = pTestTCBox->m_range;
            if (pTestTCBox->m_bBox.m_vecMin.x - range <= vec.x && pTestTCBox->m_bBox.m_vecMin.y - range <= vec.y && pTestTCBox->m_bBox.m_vecMin.z - range / 3.0f <= vec.z &&
                pTestTCBox->m_bBox.m_vecMax.x + range >= vec.x && pTestTCBox->m_bBox.m_vecMax.y + range >= vec.y && pTestTCBox->m_bBox.m_vecMax.z + range / 3.0f >= vec.z)
            {
                float DistX, DistY, DistZ;
                if (vec.x > pTestTCBox->m_bBox.m_vecMax.x)
                    DistX = vec.x - pTestTCBox->m_bBox.m_vecMax.x;
                else if (vec.x < pTestTCBox->m_bBox.m_vecMin.x)
                    DistX = pTestTCBox->m_bBox.m_vecMin.x - vec.x;
                else
                    DistX = 0.0f;
                if (vec.y > pTestTCBox->m_bBox.m_vecMax.y)
                    DistY = vec.y - pTestTCBox->m_bBox.m_vecMax.y;
                else if (vec.y < pTestTCBox->m_bBox.m_vecMin.y)
                    DistY = pTestTCBox->m_bBox.m_vecMin.y - vec.y;
                else
                    DistY = 0.0f;
                if (vec.z > pTestTCBox->m_bBox.m_vecMax.z)
                    DistZ = vec.z - pTestTCBox->m_bBox.m_vecMax.z;
                else if (vec.z < pTestTCBox->m_bBox.m_vecMin.z)
                    DistZ = pTestTCBox->m_bBox.m_vecMin.z - vec.z;
                else
                    DistZ = 0.0f;
                DistZ *= 3.0f;

                float Distance = CMaths::Sqrt(DistX * DistX + DistY * DistY + DistZ * DistZ);
                if (Distance <= 0.0f)
                {
                    *ppCurrentTCB = pTestTCBox;
                    *pBoxStrength = 1.0f;
                }
                else
                {
                    float Strength = 1.0f - Distance / range;
                    if (Strength > *pBoxStrength)
                    {
                        *ppCurrentTCB = pTestTCBox;
                        *pBoxStrength = Strength;
                    }
                }
            }
        }
    }
}

void CTimeCycle::SetConstantParametersForPostFX()
{
    if (CPostEffects::IsVisionFXActive())
    {
        if (CPostEffects::m_bNightVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.4f;
            m_CurrentColours.m_fAmbientBlue = 0.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.4f;
            m_CurrentColours.m_fAmbientBlue_Obj = 0.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 128;
            m_CurrentColours.m_nSkyTopBlue = 0;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 128;
            m_CurrentColours.m_nSkyBottomBlue = 0;
        }
        if (CPostEffects::m_bInfraredVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fLightsOnGroundBrightness = 0.0f;
            m_CurrentColours.m_nWaterFogAlpha = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.0f;
            m_CurrentColours.m_fAmbientBlue = 1.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.0f;
            m_CurrentColours.m_fAmbientBlue_Obj = 1.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 0;
            m_CurrentColours.m_nSkyTopBlue = 128;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 0;
            m_CurrentColours.m_nSkyBottomBlue = 128;
        }
    }
}

float CTimeCycle::GetAmbientRed()
{
    return m_CurrentColours.m_fAmbientRed * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen()
{
    return m_CurrentColours.m_fAmbientGreen * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue()
{
    return m_CurrentColours.m_fAmbientBlue * gfLaRiotsLightMult;
}

float CTimeCycle::GetAmbientRed_Obj()
{
    return m_CurrentColours.m_fAmbientRed_Obj;
}
float CTimeCycle::GetAmbientGreen_Obj()
{
    return m_CurrentColours.m_fAmbientGreen_Obj;
}
float CTimeCycle::GetAmbientBlue_Obj()
{
    return m_CurrentColours.m_fAmbientBlue_Obj;
}

float CTimeCycle::GetAmbientRed_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientRed_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientGreen_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientBlue_BeforeBrightness * gfLaRiotsLightMult;
}

// the underwater colours' sky and ambient members are multiplied by DarknessMult, a constant 1.0f
void CTimeCycle::CalcColoursForPoint(CVector Coors, CColourSet* pResult)
{
    float TimeInt, TimeInt2, WInt, WInt2;
    float BoxStrength, BoxStrengthLOD, BoxStrengthFarClip[2];
    CTimeCycleBox *currentTCB, *currentTCBLOD, *currentTCBFarClip[2];
    int16 extraWeather;
    int32 extraSample;

    FindTimeCycleBox(Coors, &currentTCBLOD, &BoxStrengthLOD, true, false, NULL);
    FindTimeCycleBox(Coors, &currentTCBFarClip[0], &BoxStrengthFarClip[0], false, true, NULL);
    if (currentTCBFarClip[0])
    {
        FindTimeCycleBox(Coors, &currentTCBFarClip[1], &BoxStrengthFarClip[1], false, true, currentTCBFarClip[0]);
        if (currentTCBFarClip[1])
        {
            if (currentTCBFarClip[0]->m_bBox.m_vecMax.x - currentTCBFarClip[0]->m_bBox.m_vecMin.x <
                currentTCBFarClip[1]->m_bBox.m_vecMax.x - currentTCBFarClip[1]->m_bBox.m_vecMin.x)
            {
                CTimeCycleBox* pTemp = currentTCBFarClip[0];
                currentTCBFarClip[0] = currentTCBFarClip[1];
                currentTCBFarClip[1] = pTemp;
                float Temp = BoxStrengthFarClip[0];
                BoxStrengthFarClip[0] = BoxStrengthFarClip[1];
                BoxStrengthFarClip[1] = Temp;
            }
        }
    }
    else
        currentTCBFarClip[1] = NULL;

    FindTimeCycleBox(Coors, &currentTCB, &BoxStrength, false, false, NULL);

    float TimeFloat = CMaths::Min(CClock::GetGameClockHours() + CClock::GetGameClockMinutes() / 60.0f + CClock::GetGameClockSeconds() / 3600.0f, 23.999f);

    int32 nSample1, nSample2;
    for (nSample1 = 0; TimeFloat >= aTimeSamples[nSample1 + 1]; nSample1++)
        ;

    nSample2 = (nSample1 + 1) % NUM_TIMECYCLE_HOURS;

    TimeInt2 = (TimeFloat - aTimeSamples[nSample1]) / (aTimeSamples[nSample1 + 1] - aTimeSamples[nSample1]);
    TimeInt = 1.0f - TimeInt2;

    WInt = CWeather::InterpolationValue;

    oldWeather = CWeather::OldWeatherType;
    newWeather = CWeather::NewWeatherType;

    if (currentTCB)
    {
        if (currentTCB->m_index < NUM_TIMECYCLE_HOURS)
            extraWeather = WEATHER_EXTRACOLOURS_1;
        else
            extraWeather = WEATHER_EXTRACOLOURS_2;
        extraSample = currentTCB->m_index % NUM_TIMECYCLE_HOURS;
    }

    WInt2 = 1.0f - WInt;

    CColourSet OldWeather, NewWeather;
    CColourSet OldWeatherOldTime(nSample1, CWeather::OldWeatherType);
    CColourSet OldWeatherNewTime(nSample2, CWeather::OldWeatherType);
    CColourSet NewWeatherOldTime(nSample1, CWeather::NewWeatherType);
    CColourSet NewWeatherNewTime(nSample2, CWeather::NewWeatherType);

    float SmogReduction = CMaths::Min(1.0f, CMaths::Max(0.0f, (TheCamera.GetPosition().z - 20.0f) / 200.0f));
    if (SmogReduction > 0.0f)
    {
        float SmogReduction2 = 1.0f - SmogReduction;
        switch (CWeather::OldWeatherType)
        {
            case WEATHER_EXTRASUNNY_SMOG_LA:
            {
                CColourSet Temp1(nSample1, WEATHER_EXTRASUNNY_LA);
                OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp1, SmogReduction2, SmogReduction, false);
                CColourSet Temp2(nSample2, WEATHER_EXTRASUNNY_LA);
                OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp2, SmogReduction2, SmogReduction, false);
                break;
            }
            case WEATHER_SUNNY_SMOG_LA:
            {
                CColourSet Temp3(nSample1, WEATHER_SUNNY_LA);
                OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp3, SmogReduction2, SmogReduction, false);
                CColourSet Temp4(nSample2, WEATHER_SUNNY_LA);
                OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp4, SmogReduction2, SmogReduction, false);
                break;
            }
        }

        switch (CWeather::NewWeatherType)
        {
            case WEATHER_EXTRASUNNY_SMOG_LA:
            {
                CColourSet Temp5(nSample1, WEATHER_EXTRASUNNY_LA);
                NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp5, SmogReduction2, SmogReduction, false);
                CColourSet Temp6(nSample2, WEATHER_EXTRASUNNY_LA);
                NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp6, SmogReduction2, SmogReduction, false);
                break;
            }
            case WEATHER_SUNNY_SMOG_LA:
            {
                CColourSet Temp7(nSample1, WEATHER_SUNNY_LA);
                NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp7, SmogReduction2, SmogReduction, false);
                CColourSet Temp8(nSample2, WEATHER_SUNNY_LA);
                NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp8, SmogReduction2, SmogReduction, false);
                break;
            }
        }
    }

    OldWeather.Interpolate(&OldWeatherOldTime, &OldWeatherNewTime, TimeInt, TimeInt2, false);
    NewWeather.Interpolate(&NewWeatherOldTime, &NewWeatherNewTime, TimeInt, TimeInt2, false);
    pResult->Interpolate(&OldWeather, &NewWeather, WInt2, WInt, false);

    const float SkyLightsMult = (1.0f / CCoronas::LightsMult + 3.0f) * 0.25f;
    pResult->m_nSkyTopRed = SkyLightsMult * pResult->m_nSkyTopRed;
    pResult->m_nSkyTopGreen = SkyLightsMult * pResult->m_nSkyTopGreen;
    pResult->m_nSkyTopBlue = SkyLightsMult * pResult->m_nSkyTopBlue;
    pResult->m_nSkyBottomRed = SkyLightsMult * pResult->m_nSkyBottomRed;
    pResult->m_nSkyBottomGreen = SkyLightsMult * pResult->m_nSkyBottomGreen;
    pResult->m_nSkyBottomBlue = SkyLightsMult * pResult->m_nSkyBottomBlue;
    pResult->m_nSkyTopRed = MIN(pResult->m_nSkyTopRed, 255);
    pResult->m_nSkyTopGreen = MIN(pResult->m_nSkyTopGreen, 255);
    pResult->m_nSkyTopBlue = MIN(pResult->m_nSkyTopBlue, 255);
    pResult->m_nSkyBottomRed = MIN(pResult->m_nSkyBottomRed, 255);
    pResult->m_nSkyBottomGreen = MIN(pResult->m_nSkyBottomGreen, 255);
    pResult->m_nSkyBottomBlue = MIN(pResult->m_nSkyBottomBlue, 255);

    if (m_FogReduction)
        pResult->m_fFarClip = CMaths::Max(pResult->m_fFarClip, m_FogReduction * 10.15625f);

    m_CurrentStoredValue = (m_CurrentStoredValue + 1) & 15;
    {
        const float Angle = CClock::GetMinutesSinceMidnight() * (6.2831855f / 1440.0f);
        m_VectorToSun[m_CurrentStoredValue] = CVector(0.7f + CMaths::Sin(Angle), -0.7f, 0.2f - CMaths::Cos(Angle));
    }
    m_VectorToSun[m_CurrentStoredValue].Normalise();

    if (currentTCB && currentTCB->m_index >= 0)
    {
        float Inter = currentTCB->m_percentage * BoxStrength;
        float InterOld = 1.0f - Inter;

        // each group's first channel interpolates the table's value first and the others the result's
        if (m_nSkyTopRed[extraSample][extraWeather] != -1)
        {
            pResult->m_nSkyTopRed = InterpColorInt(pResult->m_nSkyTopRed, InterOld, m_nSkyTopRed[extraSample][extraWeather], Inter);
            pResult->m_nSkyTopGreen = InterpColorInt(pResult->m_nSkyTopGreen, InterOld, m_nSkyTopGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyTopBlue = InterpColorInt(pResult->m_nSkyTopBlue, InterOld, m_nSkyTopBlue[extraSample][extraWeather], Inter);
        }
        if (m_nSkyBottomRed[extraSample][extraWeather] != -1)
        {
            pResult->m_nSkyBottomRed = InterpColorInt(m_nSkyBottomRed[extraSample][extraWeather], Inter, pResult->m_nSkyBottomRed, InterOld);
            pResult->m_nSkyBottomGreen = InterpColorInt(pResult->m_nSkyBottomGreen, InterOld, m_nSkyBottomGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyBottomBlue = InterpColorInt(pResult->m_nSkyBottomBlue, InterOld, m_nSkyBottomBlue[extraSample][extraWeather], Inter);
        }
        if (m_fWaterRed[extraSample][extraWeather] != -1)
        {
            pResult->m_fWaterRed = InterpColorFloat(m_fWaterRed[extraSample][extraWeather], Inter, pResult->m_fWaterRed, InterOld);
            pResult->m_fWaterGreen = InterpColorFloat(pResult->m_fWaterGreen, InterOld, m_fWaterGreen[extraSample][extraWeather], Inter);
            pResult->m_fWaterBlue = InterpColorFloat(pResult->m_fWaterBlue, InterOld, m_fWaterBlue[extraSample][extraWeather], Inter);
            pResult->m_fWaterAlpha = InterpColorFloat(pResult->m_fWaterAlpha, InterOld, m_fWaterAlpha[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed[extraSample][extraWeather] != -1)
        {
            pResult->m_fAmbientRed = InterpColorFloat(m_nAmbientRed[extraSample][extraWeather], Inter, pResult->m_fAmbientRed, InterOld);
            pResult->m_fAmbientGreen = InterpColorFloat(pResult->m_fAmbientGreen, InterOld, m_nAmbientGreen[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue = InterpColorFloat(pResult->m_fAmbientBlue, InterOld, m_nAmbientBlue[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed_Obj[extraSample][extraWeather] != -1)
        {
            pResult->m_fAmbientRed_Obj = InterpColorFloat(m_nAmbientRed_Obj[extraSample][extraWeather], Inter, pResult->m_fAmbientRed_Obj, InterOld);
            pResult->m_fAmbientGreen_Obj = InterpColorFloat(pResult->m_fAmbientGreen_Obj, InterOld, m_nAmbientGreen_Obj[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue_Obj = InterpColorFloat(pResult->m_fAmbientBlue_Obj, InterOld, m_nAmbientBlue_Obj[extraSample][extraWeather], Inter);
        }
        if (m_fFarClip[extraSample][extraWeather] != -1)
        {
            pResult->m_fFarClip = InterpValFloat(pResult->m_fFarClip > m_fFarClip[extraSample][extraWeather] ? m_fFarClip[extraSample][extraWeather] : pResult->m_fFarClip, Inter,
                                                 pResult->m_fFarClip, InterOld);
        }
        if (m_fFogStart[extraSample][extraWeather] != -1)
        {
            pResult->m_fFogStart = InterpValFloat(m_fFogStart[extraSample][extraWeather], Inter, pResult->m_fFogStart, InterOld);
        }
        if (m_fPostFx1Red[extraSample][extraWeather] != -1)
        {
            pResult->m_fPostFx1Red = InterpColorFloat(m_fPostFx1Red[extraSample][extraWeather], Inter, pResult->m_fPostFx1Red, InterOld);
            pResult->m_fPostFx1Green = InterpColorFloat(pResult->m_fPostFx1Green, InterOld, m_fPostFx1Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Blue = InterpColorFloat(pResult->m_fPostFx1Blue, InterOld, m_fPostFx1Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Alpha = InterpColorFloat(pResult->m_fPostFx1Alpha, InterOld, m_fPostFx1Alpha[extraSample][extraWeather], Inter);
        }
        if (m_fPostFx2Red[extraSample][extraWeather] != -1)
        {
            pResult->m_fPostFx2Red = InterpColorFloat(m_fPostFx2Red[extraSample][extraWeather], Inter, pResult->m_fPostFx2Red, InterOld);
            pResult->m_fPostFx2Green = InterpColorFloat(pResult->m_fPostFx2Green, InterOld, m_fPostFx2Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Blue = InterpColorFloat(pResult->m_fPostFx2Blue, InterOld, m_fPostFx2Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Alpha = InterpColorFloat(pResult->m_fPostFx2Alpha, InterOld, m_fPostFx2Alpha[extraSample][extraWeather], Inter);
        }
    }

    if (currentTCBLOD)
    {
        float LODMult = currentTCBLOD->m_lodMult / 32.0f;
        pResult->m_fLODMultiplier = InterpValFloat(LODMult, BoxStrengthLOD, pResult->m_fLODMultiplier, 1.0f - BoxStrengthLOD);
    }

    for (int32 Box = 0; Box < 2; Box++)
    {
        if (currentTCBFarClip[Box])
            pResult->m_fFarClip =
                InterpValFloat(pResult->m_fFarClip, 1.0f - BoxStrengthFarClip[Box],
                               pResult->m_fFarClip > currentTCBFarClip[Box]->m_farClip ? currentTCBFarClip[Box]->m_farClip : pResult->m_fFarClip, BoxStrengthFarClip[Box]);
    }

    if (m_bExtraColourOn)
    {
        m_ExtraColourInter = MIN(1.0f, m_ExtraColourInter + CTimer::GetTimeStep() / 120.0f);
    }
    else
    {
        m_ExtraColourInter = MAX(0.0f, m_ExtraColourInter - CTimer::GetTimeStep() / 120.0f);
    }

    if (m_ExtraColourInter > 0.0f)
    {
        const float Inter = 1.0f - m_ExtraColourInter;
        CColourSet Temp(m_ExtraColour, m_ExtraColourWeatherType);
        pResult->Interpolate(pResult, &Temp, Inter, m_ExtraColourInter,
                             !(m_nSkyTopRed[m_ExtraColour][m_ExtraColourWeatherType] || m_nSkyTopGreen[m_ExtraColour][m_ExtraColourWeatherType] ||
                               m_nSkyTopBlue[m_ExtraColour][m_ExtraColourWeatherType]));
    }

    if (CWeather::UnderWaterness > 0.0f)
    {
        CColourSet UnderWater1(nSample1, WEATHER_UNDERWATER);
        CColourSet UnderWater2(nSample2, WEATHER_UNDERWATER);
        CColourSet UnderWater;
        UnderWater.Interpolate(&UnderWater1, &UnderWater2, TimeInt, TimeInt2, false);
        const float DarknessMult = 1.0f;
        UnderWater.m_nSkyTopRed *= DarknessMult;
        UnderWater.m_nSkyTopGreen *= DarknessMult;
        UnderWater.m_nSkyTopBlue *= DarknessMult;
        UnderWater.m_nSkyBottomRed *= DarknessMult;
        UnderWater.m_nSkyBottomGreen *= DarknessMult;
        UnderWater.m_nSkyBottomBlue *= DarknessMult;
        UnderWater.m_fAmbientRed *= DarknessMult;
        UnderWater.m_fAmbientGreen *= DarknessMult;
        UnderWater.m_fAmbientBlue *= DarknessMult;
        UnderWater.m_fAmbientRed_Obj *= DarknessMult;
        UnderWater.m_fAmbientGreen_Obj *= DarknessMult;
        UnderWater.m_fAmbientBlue_Obj *= DarknessMult;
        pResult->Interpolate(pResult, &UnderWater, 1.0f - CWeather::UnderWaterness, CWeather::UnderWaterness, false);
    }

    static const int32 TUNNEL_EXTRA_COLOUR = 9;
    if (CWeather::InTunnelness > 0.0f)
    {
        const float Inter = 1.0f - CWeather::InTunnelness;
        int32 ExtraColour = TUNNEL_EXTRA_COLOUR % NUM_TIMECYCLE_HOURS;
        int32 ExtraColourWeather = TUNNEL_EXTRA_COLOUR / NUM_TIMECYCLE_HOURS + WEATHER_EXTRACOLOURS_1;
        CColourSet Temp(ExtraColour, ExtraColourWeather);
        pResult->Interpolate(pResult, &Temp, Inter, CWeather::InTunnelness,
                             !(m_nSkyTopRed[ExtraColour][ExtraColourWeather] || m_nSkyTopGreen[ExtraColour][ExtraColourWeather] || m_nSkyTopBlue[ExtraColour][ExtraColourWeather]));
    }

    pResult->m_fAmbientRed = (int32)pResult->m_fAmbientRed / 255.0f;
    pResult->m_fAmbientGreen = (int32)pResult->m_fAmbientGreen / 255.0f;
    pResult->m_fAmbientBlue = (int32)pResult->m_fAmbientBlue / 255.0f;
    pResult->m_fAmbientRed_Obj = (int32)pResult->m_fAmbientRed_Obj / 255.0f;
    pResult->m_fAmbientGreen_Obj = (int32)pResult->m_fAmbientGreen_Obj / 255.0f;
    pResult->m_fAmbientBlue_Obj = (int32)pResult->m_fAmbientBlue_Obj / 255.0f;

    CShadows::CalcPedShadowValues(m_VectorToSun[m_CurrentStoredValue], &m_fShadowFrontX[m_CurrentStoredValue], &m_fShadowFrontY[m_CurrentStoredValue],
                                  &m_fShadowSideX[m_CurrentStoredValue], &m_fShadowSideY[m_CurrentStoredValue], &m_fShadowDisplacementX[m_CurrentStoredValue],
                                  &m_fShadowDisplacementY[m_CurrentStoredValue]);

    if (TheCamera.m_cameraMatrix.GetForward().z < -0.9f || (!CWeather::bScriptsForceRain && (CCullZones::PlayerNoRain() || CCullZones::CamNoRain())))
    {
        m_FogReduction = MIN(m_FogReduction + 1, 64);
    }
    else
    {
        m_FogReduction = MAX(m_FogReduction - 1, 0);
    }

    const float CamZ = TheCamera.GetPosition().z;
    if (!(CamZ < 200.0f))
    {
        if (CamZ > 500.0f)
            pResult->m_fFarClip = CMaths::Min(pResult->m_fFarClip, 1000.0f);
        else if (pResult->m_fFarClip > 1000.0f)
        {
            const float Interp = (CamZ - 200.0f) / 300.0f;
            pResult->m_fFarClip = Interp * 1000.0f + (1.0f - Interp) * pResult->m_fFarClip;
        }
    }

    static uint8 GreyValuesDuringDay[NUM_TIMECYCLE_HOURS] = {30, 30, 30, 50, 60, 60, 50, 35};
    const uint8 bhg = InterpValInt(GreyValuesDuringDay[nSample1], TimeInt, GreyValuesDuringDay[nSample2], TimeInt2);
    m_BelowHorizonGrey.red = InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogRed(), CWeather::UnderWaterness);
    m_BelowHorizonGrey.green = InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogGreen(), CWeather::UnderWaterness);
    m_BelowHorizonGrey.blue = InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogBlue(), CWeather::UnderWaterness);

    pResult->m_fAmbientRed_BeforeBrightness = pResult->m_fAmbientRed;
    pResult->m_fAmbientGreen_BeforeBrightness = pResult->m_fAmbientGreen;
    pResult->m_fAmbientBlue_BeforeBrightness = pResult->m_fAmbientBlue;

    float AmbientMult = 1.0f;
    float brightnessSetting = FrontEndMenuManager.m_field3c;
    if (brightnessSetting < 256.0f)
    {
        float Fraction = brightnessSetting / 256.0f;
        AmbientMult = Fraction * 0.8f + 0.2f;
        pResult->m_fAmbientRed *= AmbientMult;
        pResult->m_fAmbientGreen *= AmbientMult;
        pResult->m_fAmbientBlue *= AmbientMult;
    }
    else
    {
        AmbientMult = (brightnessSetting - 256.0f) / 128.0f + 1.0f;
        float HighestColour = CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float ToAdd = HighestColour * AmbientMult - HighestColour;
        pResult->m_fAmbientRed += ToAdd;
        pResult->m_fAmbientGreen += ToAdd;
        pResult->m_fAmbientBlue += ToAdd;
    }

    if (AmbientMult > 1.0f)
    {
        float MinAmbientVal = (AmbientMult - 1.0f) * 0.12f * 0.5f;
        float MaxColour = CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float OldAmbientRed = pResult->m_fAmbientRed;
        float OldAmbientGreen = pResult->m_fAmbientGreen;
        float OldAmbientBlue = pResult->m_fAmbientBlue;
        if (MaxColour == 0.0f)
        {
            pResult->m_fAmbientRed = pResult->m_fAmbientGreen = pResult->m_fAmbientBlue = 0.001f;
            MaxColour = 0.001f;
        }
        if (MinAmbientVal > MaxColour)
        {
            float Mult = MinAmbientVal / MaxColour;
            pResult->m_fAmbientRed *= Mult;
            pResult->m_fAmbientGreen *= Mult;
            pResult->m_fAmbientBlue *= Mult;
        }
        m_BrightnessAddedToAmbientRed = pResult->m_fAmbientRed - OldAmbientRed;
        m_BrightnessAddedToAmbientGreen = pResult->m_fAmbientGreen - OldAmbientGreen;
        m_BrightnessAddedToAmbientBlue = pResult->m_fAmbientBlue - OldAmbientBlue;
    }

    float DistToMap = 0.0f;
    if (Coors.x < -3000.0f)
        DistToMap = -3000.0f - Coors.x;
    else if (Coors.x > 3000.0f)
        DistToMap = Coors.x - 3000.0f;
    if (Coors.y < -3000.0f)
        DistToMap -= Coors.y + 3000.0f;
    else if (Coors.y > 3000.0f)
        DistToMap += Coors.y - 3000.0f;

    if (DistToMap >= 1000.0f)
        pResult->m_fLODMultiplier *= 2.0f;
    else if (DistToMap >= 0.0f)
        pResult->m_fLODMultiplier *= DistToMap / 1000.0f + 1.0f;

    SetConstantParametersForPostFX();
}

float CTimeCycle::FindFarClipForCoors(CVector Coors)
{
    CColourSet Temp;
    bool bExtraCol = m_bExtraColourOn;
    m_bExtraColourOn = false;
    float fExtraColourInter = m_ExtraColourInter;
    m_ExtraColourInter = 0.0f;
    CalcColoursForPoint(Coors, &Temp);
    m_bExtraColourOn = bExtraCol;
    m_ExtraColourInter = fExtraColourInter;
    return Temp.m_fFarClip;
}

void CTimeCycle::Update()
{
    ZoneScopedN("CTimeCycle::Update");
    CalcColoursForPoint(TheCamera.GetPosition(), &m_CurrentColours);
}
