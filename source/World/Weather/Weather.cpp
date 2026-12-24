#include "Weather.h"

#include "../../Audio/Entities/AEWeatherAudioEntity.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/Collision.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Tasks/Task.h"
#include "../../Peds/Tasks/TaskTypes.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/Sprite.h"
#include "../../Renderer/World/Effects/Fx.h"
#include "../../Renderer/World/Effects/FxSystem.h"
#include "../../Renderer/World/Effects/FxUtils.h"
#include "../../Renderer/World/Effects/SpecialFX.h"
#include "../../Renderer/World/PointLights.h"
#include "../../Renderer/World/RtShadows.h"
#include "../../Vehicles/Vehicle.h"
#include "../Camera/Camera.h"
#include "../Game.h"
#include "../World.h"
#include "../ZoneCull.h"
#include "Clock.h"
#include "TimeCycle.h"

#include <tracy/Tracy.hpp>

#include <new>

#define WEATHER_LIST_LENGTH 64 // a region's weather list: one entry per game hour, so a cycle of 64 hours
#define NUM_RAIN_STREAKS 32
// the heat haze: the hours it's on and how much it fades a game minute
#define HEAT_HAZE_HOUR_START 10
#define HEAT_HAZE_HOUR_END 19
#define HEAT_HAZE_FADE_SPEED 0.05f
#define HEAT_HAZE_FADE_SPEED_INSIDE 0.5f

float Windyness[WEATHER_LAST] = {0.0f, 0.25f, 0.0f, 0.2f, 0.7f, 0.25f, 0.0f, 0.7f, 1.0f, 0.0f, 0.2f, 0.0f, 0.4f, 0.0f, 0.3f, 0.7f, 1.0f, 0.0f, 0.3f, 1.5f, 0.0f, 0.0f, 0.0f};

CAEWeatherAudioEntity CWeather::m_WeatherAudioEntity;
int16 CWeather::OldWeatherType;
int16 CWeather::NewWeatherType;
int16 CWeather::ForcedWeatherType;
short CWeather::WeatherRegion;
int32 CWeather::WeatherTypeInList;
float CWeather::InterpolationValue;
float CWeather::WetRoads;
float CWeather::CloudCoverage;
float CWeather::Foggyness;
float CWeather::Foggyness_SF;
float CWeather::ExtraSunnyness;
float CWeather::Rain = 0.0f;
static bool pPrevRain = FALSE;
float CWeather::UnderWaterness = 0.0f;
float CWeather::WaterDepth = 0.0f;
float CWeather::InTunnelness = 0.0f;
float CWeather::Sandstorm;
float CWeather::Wind;
CVector CWeather::WindDir;
float CWeather::WindClipped;
float CWeather::Wavyness;
float CWeather::Rainbow;
float CWeather::SunGlare;
float CWeather::HeatHaze;
float CWeather::HeatHazeFXControl;
float CWeather::WaterFogFXControl = 0.0f;
float CWeather::HeadLightsSpectrum;
bool CWeather::LightningBurst;
bool CWeather::LightningFlash;
uint32 CWeather::LightningStart;
uint32 CWeather::LightningDuration;
uint32 CWeather::WhenToPlayLightningSound;
uint32 CWeather::LightningFlashLastChange;
int32 CWeather::LightningStartX;
int32 CWeather::LightningStartY;
int32 CWeather::CurrentRainParticleStrength;
float CWeather::Earthquake = 0.0f;
int32 CWeather::StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
bool CWeather::bScriptsForceRain;
float CWeather::TrafficLightsBrightness;

// ray traced lights: lightning lights from high in the sky, off to a side each burst turns to so its shadows slant,
// over the ground round the camera, with an afterglow when it goes out. how high, how far to the side, the turn
// per burst in radians, its range, colour and how long the afterglow fades over
static const float RT_LIGHTNING_HEIGHT = 200.0f;
static const float RT_LIGHTNING_SIDE = 120.0f;
static const float RT_LIGHTNING_TURN = 2.4f;
static const float RT_LIGHTNING_RANGE = 450.0f;
static const float RT_LIGHTNING_COLOUR[3] = {1.2f, 1.3f, 1.5f};
static const uint32 RT_LIGHTNING_AFTERGLOW_TIME = 120;
// the lightning flashed in the last update, where it was
static bool s_bRtLightningLit;
static CVector s_vecRtLightning;

// the extra settings' Rain Effects: more splashes near the camera on the ground under them, the rain streaks lit by
// the lights near them, and more streaks round those lights that glint in them. near splashes: the ground tests per
// 30 Hz tick at full rain, the splashes round each and how far they scatter from it, how far from the camera in front
// of it they are and the half angle (radians) off the view, how far over the camera a test starts and under it it
// ends, and how much the ground must face up
static const float RAIN_FX_SPLASH_TESTS = 4.0f;
static const int32 RAIN_FX_SPLASHES_PER_TEST = 6;
static const float RAIN_FX_SPLASH_SCATTER = 1.5f;
static const float RAIN_FX_SPLASH_NEAR = 1.5f;
static const float RAIN_FX_SPLASH_FAR = 16.0f;
static const float RAIN_FX_SPLASH_VIEW_ANGLE = 1.0f;
static const float RAIN_FX_SPLASH_TEST_HEIGHT = 30.0f;
static const float RAIN_FX_SPLASH_TEST_DEPTH = 30.0f;
static const float RAIN_FX_SPLASH_MIN_UP = 0.7f;
// the lit streaks' lights: the nearest point lights and headlights within RAIN_LIT_LIGHT_DIST of the camera that the
// rain reaches (nothing within RAIN_LIT_COVER_HEIGHT over them), the dimmest colour that counts
static const int32 RAIN_LIT_MAX_LIGHTS = 6;
static const float RAIN_LIT_LIGHT_DIST = 35.0f;
static const float RAIN_LIT_COVER_HEIGHT = 30.0f;
static const float RAIN_LIT_MIN_COLOUR = 0.05f;
// a headlight's (a directional light's) cone: dark outside the first cosine, full inside the second
static const float RAIN_LIT_SPOT_COS_LOW = 0.8f;
static const float RAIN_LIT_SPOT_COS_HIGH = 0.95f;
// how bright a light's colour lights them, and how much brighter the original streaks get in full light
static const float RAIN_LIT_GAIN = 2.0f;
static const float RAIN_LIT_STREAK_BOOST = 2.0f;
// the streaks round the lights: how many, how fast they fall (m/s), how fast the wind blows them, how long they are,
// how bright at full rain and light (alpha), how long they fade in over (s), and how little light they go out at
static const int32 RAIN_LIT_NUM_STREAKS = 160;
static const float RAIN_LIT_FALL_SPEED = 9.0f;
static const float RAIN_LIT_WIND_SPEED = 4.0f;
static const float RAIN_LIT_LENGTH = 0.4f;
static const float RAIN_LIT_ALPHA = 200.0f;
static const float RAIN_LIT_FADE_IN = 0.15f;
static const float RAIN_LIT_MIN_LIGHT = 0.02f;
// CurrentRainParticleStrength at full rain in the clear (RenderRainStreaks' Rain * 110)
static const float RAIN_LIT_FULL_STRENGTH = 110.0f;
// where they start round a point light: how far to the sides at most and by its range, how far over it and how far
// under it they fall, by that spread. round a headlight: how far along it, to its sides by that, over and under it,
// and how far under it they fall
static const float RAIN_LIT_POINT_SPREAD = 3.5f;
static const float RAIN_LIT_POINT_RANGE_SHARE = 0.6f;
static const float RAIN_LIT_POINT_ABOVE = 1.0f;
static const float RAIN_LIT_POINT_FALL = 1.5f;
static const float RAIN_LIT_SPOT_NEAR = 2.5f;
static const float RAIN_LIT_SPOT_FAR = 14.0f;
static const float RAIN_LIT_SPOT_SIDE = 0.3f;
static const float RAIN_LIT_SPOT_ABOVE = 1.8f;
static const float RAIN_LIT_SPOT_BELOW = 0.4f;
static const float RAIN_LIT_SPOT_FALL = 1.0f;

// a light the streaks are lit by, this frame's
struct CRainLight
{
    CVector vecPos;
    CVector vecDir;
    float fRange;
    float fColour[3];
    bool bDirectional;
};
static CRainLight s_aRainLights[RAIN_LIT_MAX_LIGHTS];
static int32 s_nRainLights;

// a streak round the lights, falling till it's under fFloor
struct CRainLitStreak
{
    CVector vecPos;
    float fFloor;
    float fAge;
    bool bLive;
};
static CRainLitStreak s_aRainLitStreaks[RAIN_LIT_NUM_STREAKS];

// Each region's weather (WEATHER_* types) for each hour of the cycle
int8 WeatherTypesListDefault[WEATHER_LIST_LENGTH] = {
    13, 13, 13, 13, 13, 13, 13, 13, 14, 15, 9, 9,  15, 14, 13, 14, 14, 13, 13, 13, 13, 14, 14, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 14, 14, 14, 14, 14, 14, 15, 9,  9, 15, 16, 16, 16, 16, 15, 14, 14, 14, 14, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
};

int8 WeatherTypesListLA[WEATHER_LIST_LENGTH] = {
    2, 2, 0, 0, 0, 2, 2, 2, 3, 0, 3, 2, 0, 0, 3,  3, 3, 4, 4, 0, 0, 1, 1, 0, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 3, 3, 3, 3, 3, 3, 2, 2, 3, 3, 0, 0, 16, 0, 4, 1, 1, 1, 1, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 2,
};

int8 WeatherTypesListSF[WEATHER_LIST_LENGTH] = {
    5, 5, 5, 5, 5, 7, 7, 9, 9, 7, 5, 5, 5, 5, 5, 7, 7, 7, 8, 8, 7, 7, 5, 5, 5, 5, 6, 6, 5, 7, 9, 9,
    7, 5, 5, 7, 5, 5, 6, 6, 5, 5, 5, 7, 7, 8, 8, 7, 7, 9, 9, 5, 5, 6, 6, 6, 5, 5, 6, 7, 7, 6, 6, 5,
};

int8 WeatherTypesListVegas[WEATHER_LIST_LENGTH] = {
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 10, 11, 11, 11, 11, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 12, 12, 10, 12, 10, 10,
};

int8 WeatherTypesListDesert[WEATHER_LIST_LENGTH] = {
    17, 17, 17, 19, 19, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 18, 18, 18, 18, 18, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 19, 19, 19, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 18, 18, 18, 17, 17, 17, 17, 17, 17, 17, 19, 19, 19, 17,
};

void CWeather::Init()
{
    NewWeatherType = 0;
    OldWeatherType = 0;
    WeatherRegion = WEATHERREGION_DEFAULT;
    InterpolationValue = 0.0f;
    WeatherTypeInList = 0;
    ForcedWeatherType = -1; // none: the region's list decides
    WhenToPlayLightningSound = 0;

    bScriptsForceRain = false;
    Rain = 0.0f;
    Sandstorm = 0.0f;
    CurrentRainParticleStrength = 0;
    InTunnelness = 0.0f;

    LightningStartX = 0;
    LightningStartY = 0;
    StreamAfterRainTimer = 0;
}

void CWeather::Update()
{
    ZoneScopedN("CWeather::Update");
    float NewInterpolationValue;
    float DesiredRain, DesiredSandstorm, NewWindyness, OldWindyness;

    if (!(CTimer::m_FrameCounter & WEATHER_REGION_FRAME_MASK))
        UpdateWeatherRegion(NULL);

    NewInterpolationValue = (CClock::GetGameClockMinutes() + CClock::GetGameClockSeconds() / 60.0f) / 60.0f;

    if (NewInterpolationValue < InterpolationValue)
    {
        UpdateWeatherRegion(NULL);

        OldWeatherType = NewWeatherType;

        if (ForcedWeatherType < 0)
        {
            if (TheCamera.GetPosition().z < WORLD_INTERIOR_MIN_Z)
            {
                WeatherTypeInList = (WeatherTypeInList + 1) % WEATHER_LIST_LENGTH;

                int8* pWeatherList = FindWeatherTypesList();
                NewWeatherType = pWeatherList[WeatherTypeInList];
            }
        }
        else
        {
            NewWeatherType = ForcedWeatherType;
        }
    }

    InterpolationValue = NewInterpolationValue;

    if (IsRainy(NewWeatherType) && IsRainy(OldWeatherType) && !CCullZones::CamNoRain() && !(CCullZones::PlayerNoRain()) && UnderWaterness <= 0.0f &&
        CGame::currArea == AREA_MAIN_MAP)
    {
        // the rolls are made only on 30 Hz ticks and the burst counts them, so storms flash at any frame
        // rate as at 30 fps
        if (CTimer::GetTicks30())
        {
            if (LightningBurst)
            {
                if ((CGeneral::GetRandomNumber() & 255) < 24)
                {
                    LightningBurst = false;
                    LightningDuration = MIN(20u, CTimer::m_FrameCounter30 - LightningStart);
                    WhenToPlayLightningSound = CTimer::GetTimeInMilliseconds() + (20 - LightningDuration) * LIGHTNING_SOUND_DELAY_PER_FRAME;
                    LightningFlash = false;
                }
                else
                {
                    if (CTimer::GetTimeInMilliseconds() - LightningFlashLastChange > LIGHTNING_FLASH_CHANGE_TIME)
                    {
                        bool OldLightingFlash = LightningFlash;
                        LightningFlash = CGeneral::GetRandomNumber() & 1;
                        if (OldLightingFlash != LightningFlash)
                            LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
                    }
                }
            }
            else
            {
                if ((CGeneral::GetRandomNumber() & 0xffff) < 200)
                {
                    LightningBurst = true;
                    LightningStart = CTimer::m_FrameCounter30;
                    LightningFlash = true;
                    LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
                }
                else
                {
                    LightningFlash = false;
                }
            }
        }
    }
    else
    {
        LightningBurst = LightningFlash = false;
    }

    // ray traced lights: the lightning's light from the sky while it flashes, the timecycle whitens the sky, the fog
    // and the peds' and vehicles' ambient then
    if (AreRtLightsEnabled() && LightningFlash)
    {
        float fAngle = LightningStart * RT_LIGHTNING_TURN;
        s_vecRtLightning = TheCamera.GetPosition() + CVector(CMaths::Cos(fAngle) * RT_LIGHTNING_SIDE, CMaths::Sin(fAngle) * RT_LIGHTNING_SIDE, RT_LIGHTNING_HEIGHT);
        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, s_vecRtLightning, CVector(0.0f, 0.0f, 0.0f), RT_LIGHTNING_RANGE, RT_LIGHTNING_COLOUR[0], RT_LIGHTNING_COLOUR[1],
                               RT_LIGHTNING_COLOUR[2], CPointLights::FOGEFF_OFF, true, NULL);
    }
    else if (s_bRtLightningLit)
        RtShadowsAddFlash(s_vecRtLightning, RT_LIGHTNING_RANGE, RT_LIGHTNING_COLOUR[0], RT_LIGHTNING_COLOUR[1], RT_LIGHTNING_COLOUR[2], RT_LIGHTNING_AFTERGLOW_TIME);
    s_bRtLightningLit = AreRtLightsEnabled() && LightningFlash;

    if (WhenToPlayLightningSound != 0 && CTimer::GetTimeInMilliseconds() > WhenToPlayLightningSound)
    {
        m_WeatherAudioEntity.AddAudioEvent(AUDIO_EVENT_THUNDER);

        CPad::GetPad(0)->StartShake(40 * LightningDuration + 100, 2 * LightningDuration + 80, 0);

        WhenToPlayLightningSound = 0;
    }

    if (IsRainy(OldWeatherType))
    {
        if (IsRainy(NewWeatherType))
            WetRoads = 1.0f;
        else
            WetRoads = 1.0f - InterpolationValue;
    }
    else
    {
        if (IsRainy(NewWeatherType))
            WetRoads = InterpolationValue;
        else
            WetRoads = 0.0f;
    }

    DesiredRain = 0.0f;
    if (IsRainy(NewWeatherType))
        DesiredRain = InterpolationValue;
    if (IsRainy(OldWeatherType))
        DesiredRain += 1.0f - InterpolationValue;

    DesiredRain *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxRainChange = CTimer::GetTimeStep() * WEATHER_RAIN_CHANGE_RATE;
    float Diff = DesiredRain - Rain;
    if (CMaths::Abs(Diff) < MaxRainChange)
        Rain = DesiredRain;
    else if (Diff > 0.0f)
        Rain += MaxRainChange;
    else
        Rain -= MaxRainChange;

    DesiredSandstorm = 0.0f;
    if (NewWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm = InterpolationValue;
    if (OldWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm += 1.0f - InterpolationValue;

    DesiredSandstorm *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxSandstormChange = CTimer::GetTimeStep() * WEATHER_RAIN_CHANGE_RATE;
    Diff = DesiredSandstorm - Sandstorm;
    if (CMaths::Abs(Diff) < MaxSandstormChange)
        Sandstorm = DesiredSandstorm;
    else if (Diff > 0.0f)
        Sandstorm += MaxSandstormChange;
    else
        Sandstorm -= MaxSandstormChange;

    if (IsSunny(OldWeatherType) || IsExtraSunny(OldWeatherType))
        CloudCoverage = 0.0f;
    else
        CloudCoverage = 1.0f - InterpolationValue;
    if (!IsSunny(NewWeatherType) && !IsExtraSunny(NewWeatherType))
        CloudCoverage += InterpolationValue;

    if (OldWeatherType == WEATHER_FOGGY_SF || OldWeatherType == WEATHER_SANDSTORM_DESERT)
        Foggyness = 1.0f - InterpolationValue;
    else
        Foggyness = 0.0f;
    if (NewWeatherType == WEATHER_FOGGY_SF || NewWeatherType == WEATHER_SANDSTORM_DESERT)
        Foggyness += InterpolationValue;

    if (!IsFoggy(OldWeatherType))
        Foggyness_SF = 0.0f;
    else
        Foggyness_SF = 1.0f - InterpolationValue;
    if (IsFoggy(NewWeatherType))
        Foggyness_SF += InterpolationValue;

    if (!IsExtraSunny(OldWeatherType))
        ExtraSunnyness = 0.0f;
    else
        ExtraSunnyness = 1.0f - InterpolationValue;
    if (IsExtraSunny(NewWeatherType))
        ExtraSunnyness += InterpolationValue;

    if (IsCloudy(OldWeatherType) && IsSunny(NewWeatherType) && InterpolationValue < 0.5f && CClock::GetGameClockHours() > 6 && CClock::GetGameClockHours() < 21)
        Rainbow = 1.0f - ABS(InterpolationValue - 0.25f) * 4.0f;
    else
        Rainbow = 0.0f;

    if (IsExtraSunny(OldWeatherType) || IsSunny(OldWeatherType))
        SunGlare = 1.0f - InterpolationValue;
    else
        SunGlare = 0.0f;
    if (IsExtraSunny(NewWeatherType) || IsSunny(NewWeatherType))
        SunGlare += InterpolationValue;

    if (SunGlare > 0.0f)
    {
        float SunHeight = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z;
        SunGlare *= MIN(1.0f, SunHeight * 7.0f);
        SunGlare = MIN(1.0f, MAX(0.0f, SunGlare));

        // flickers per 30 Hz tick
        SunGlare *= 1.0f - ((CTimer::m_FrameCounter30 * 2654435761u) >> 27) * 0.007f;
    }

    int32 hhw01 = WEATHER_SUNNY_DESERT;
    int32 hhw02 = WEATHER_EXTRASUNNY_DESERT;
    int32 hhw03 = WEATHER_EXTRASUNNY_VEGAS;
    int32 hhw04 = WEATHER_EXTRASUNNY_LA;

    if (OldWeatherType == hhw01 || OldWeatherType == hhw02 || OldWeatherType == hhw03 || OldWeatherType == hhw04)
        HeatHaze = 1.0f - InterpolationValue;
    else
        HeatHaze = 0.0f;
    if (NewWeatherType == hhw01 || NewWeatherType == hhw02 || NewWeatherType == hhw03 || NewWeatherType == hhw04)
        HeatHaze += InterpolationValue;

    if (HeatHaze > 0.0f)
    {
        int32 hStart = HEAT_HAZE_HOUR_START;
        int32 hEnd = HEAT_HAZE_HOUR_END;

        int32 hCurrent = CClock::ms_nGameClockHours;
        int32 mCurrent = CClock::ms_nGameClockMinutes;
        static int32 mLast = -1;

        static float fHeatHaze;

        bool bMinuteUpdate = false;
        if (mCurrent != mLast)
            bMinuteUpdate = true;

        HeatHazeFXControl = 0.0f;

        bool bFadeIn = false;
        bool bFadeOut = false;
        float fFadeSpeed = HEAT_HAZE_FADE_SPEED;

        if (hCurrent >= hStart && hCurrent < hEnd)
            bFadeIn = true;
        if (hCurrent >= hEnd)
            bFadeOut = true;

        if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP || CCullZones::CamNoRain() || CCullZones::PlayerNoRain())
        {
            bFadeIn = false;
            bFadeOut = true;
            fFadeSpeed = HEAT_HAZE_FADE_SPEED_INSIDE;
        }

        if (bFadeIn)
        {
            if (bMinuteUpdate)
                fHeatHaze += fFadeSpeed;
            if (fHeatHaze > 1.0f)
                fHeatHaze = 1.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        if (bFadeOut)
        {
            if (bMinuteUpdate)
                fHeatHaze -= fFadeSpeed;
            if (fHeatHaze < 0.0f)
                fHeatHaze = 0.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        HeatHazeFXControl *= HeatHaze;

        mLast = mCurrent;
    }

    static bool bMaximumWaterFogIntensityReached;
    static float fWaterFogProcessed;
    float fWaterFogCurrent = CTimeCycle::GetWaterFogIntensityPercent() / 100.0f;

    if (CTimeCycle::GetWaterFogIntensityPercent() == 0)
        fWaterFogProcessed = 0.0f;
    if (CTimeCycle::GetWaterFogIntensityPercent() >= 95)
        bMaximumWaterFogIntensityReached = true;

    if (!bMaximumWaterFogIntensityReached)
    {
        if (fWaterFogCurrent > fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
    }
    else
    {
        if (fWaterFogCurrent < fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
        if (fWaterFogProcessed <= 0.0f)
            bMaximumWaterFogIntensityReached = false;
    }

    WaterFogFXControl = fWaterFogProcessed * 1.4f;

    if (WaterFogFXControl < 0.0f)
        WaterFogFXControl = 0.0f;
    if (WaterFogFXControl > 1.0f)
        WaterFogFXControl = 1.0f;

    // servers set weather ids past WEATHER_LAST, the original read past the table
    OldWindyness = (OldWeatherType >= 0 && OldWeatherType < WEATHER_LAST) ? Windyness[OldWeatherType] : 0.0f;
    NewWindyness = (NewWeatherType >= 0 && NewWeatherType < WEATHER_LAST) ? Windyness[NewWeatherType] : 0.0f;
    Wind = (1.0f - InterpolationValue) * OldWindyness + InterpolationValue * NewWindyness;

    WindClipped = MIN(1.0f, Wind);

    static float WindVariation[NUM_WIND_VARIATIONS] = {0.5f, -0.3f, 0.8f, 0.0f, -0.4f, -0.8f, 0.3f, -0.1f, -0.9f, -0.5f, 0.7f, 0.7f, 0.3f, 0.7f, 0.0f, -0.5f};
    static float DyingDown[NUM_WIND_VARIATIONS] = {1.0f, 0.5f, 1.0f, 0.2f, 0.4f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f, 0.0f, 1.0f, 1.0f, 0.7f, 1.0f, 1.0f};

    WindDir.x = WindClipped * 0.7f;
    WindDir.y = WindClipped * 0.7f;
    WindDir.z = 0.0f;

    // the remainder is unsigned (VarIndex is unsigned)
    uint32 VarIndex;
    float VarInterp, Erratic;

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 10) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 1023) / 1024.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir.x += WindClipped * 0.4f * (WindVariation[VarIndex] * (1.0f - VarInterp) + WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.y += WindClipped * 0.4f * (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) + WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.z += WindClipped * 0.2f * (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) + WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);

    Erratic = (WindClipped - 0.5f) * 0.4f;
    if (Erratic > 0.0f)
    {
        VarIndex = (CTimer::GetTimeInMilliseconds() >> 8) % NUM_WIND_VARIATIONS;
        VarInterp = (CTimer::GetTimeInMilliseconds() & 255) / 256.0f;
        WindDir.x += Erratic * (WindVariation[VarIndex] * (1.0f - VarInterp) + WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.y += Erratic * (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) + WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.z += Erratic * (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) + WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);
    }

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 11) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 2047) / 2048.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir *= DyingDown[VarIndex] * (1.0f - VarInterp) + DyingDown[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp;

    Wavyness = MIN(1.0f, WindClipped + 0.3f);

    Rain = MIN(Rain, 1.0f - UnderWaterness);

    if (CClock::GetGameClockHours() > 20)
        TrafficLightsBrightness = 1.0f;
    else if (CClock::GetGameClockHours() > 19)
        TrafficLightsBrightness = CClock::GetGameClockMinutes() / 60.0f;
    else if (CClock::GetGameClockHours() > 6)
        TrafficLightsBrightness = 0.0f;
    else if (CClock::GetGameClockHours() > 5)
        TrafficLightsBrightness = 1.0f - CClock::GetGameClockMinutes() / 60.0f;
    else
        TrafficLightsBrightness = 1.0f;

    HeadLightsSpectrum = MIN(1.0f, MAX(Foggyness, Rain));

    TrafficLightsBrightness = MAX(TrafficLightsBrightness, WetRoads);
    TrafficLightsBrightness = MAX(TrafficLightsBrightness, Foggyness);
    TrafficLightsBrightness = MAX(TrafficLightsBrightness, Rain);

    AddRain();

    UpdateInTunnelness();

    m_WeatherAudioEntity.Service();
}

void CWeather::UpdateWeatherRegion(CVector* pCoors)
{
    CVector Coors = TheCamera.GetPosition();
    if (pCoors)
        Coors = *pCoors;

    if (Coors.x > 1000.0f && Coors.y > 910.0f)
        WeatherRegion = WEATHERREGION_VEGAS;
    else if (Coors.x > -850.0f && Coors.x < 1000.0f && Coors.y > 1280.0f)
        WeatherRegion = WEATHERREGION_DESERT;
    else if (Coors.x < -1430.0f && Coors.y > -580.0f && Coors.y < 1430.0f)
        WeatherRegion = WEATHERREGION_SF;
    else if (Coors.x > 250.0f && Coors.x < 3000.0f && Coors.y > -3000.0f && Coors.y < -850.0f)
        WeatherRegion = WEATHERREGION_LA;
    else
        WeatherRegion = WEATHERREGION_DEFAULT;
}

void CWeather::ForceWeather(int16 Type)
{
    ForcedWeatherType = Type;
}

void CWeather::ForceWeatherNow(int16 Type)
{
    ForcedWeatherType = Type;
    NewWeatherType = OldWeatherType = Type;
}

void CWeather::SetWeatherToAppropriateTypeNow()
{
    int8* pWeatherList;

    CVector Coors = FindPlayerCoors();
    UpdateWeatherRegion(&Coors);

    pWeatherList = FindWeatherTypesList();

    ForcedWeatherType = -1;
    NewWeatherType = OldWeatherType = pWeatherList[0];
}

void CWeather::ReleaseWeather()
{
    ForcedWeatherType = -1;
}

int8* CWeather::FindWeatherTypesList()
{
    switch (WeatherRegion)
    {
        case WEATHERREGION_LA:
            return WeatherTypesListLA;
        case WEATHERREGION_SF:
            return WeatherTypesListSF;
        case WEATHERREGION_VEGAS:
            return WeatherTypesListVegas;
        case WEATHERREGION_DESERT:
            return WeatherTypesListDesert;
        case WEATHERREGION_DEFAULT:
            return WeatherTypesListDefault;
        default:
            return WeatherTypesListDefault;
    }
}

void CWeather::AddSandStormParticles()
{
    FxPrtMult_c fxMults(0.67f, 0.65f, 0.55f, 0.25f, 1.0f, 0.0f, 0.2f);
    CVector RoughPos, Pos;

    RoughPos = TheCamera.GetPosition();
    RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
    RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

    {
        Pos = RoughPos;
        Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

        CVector vel;
        vel = WindDir * 25.0f;

        g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
    }
}

// Rain Effects: splashes on the ground in front of the camera, a few round each test of where it is. the first thing
// a test meets from above is what the rain falls on, a roof over the camera has them
static void AddNearRainSplashes()
{
    ZoneScopedN("AddNearRainSplashes");
    const CVector& vecCam = TheCamera.GetPosition();
    CVector vecAhead = TheCamera.GetMatrix().GetForward();
    vecAhead.z = 0.0f;
    float fLength = vecAhead.Magnitude();
    if (fLength < 0.01f)
        vecAhead = CVector(0.0f, 1.0f, 0.0f);
    else
        vecAhead /= fLength;

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.25f, 0.02f, 0.0f, 0.03f);
    rw::V3d zeroVec = {0.0f, 0.0f, 0.0f};
    int32 nTests = (int32)(CWeather::Rain * RAIN_FX_SPLASH_TESTS * CExtraSettings::GetMultiplier(EXTRA_MULT_RAIN_SPLASHES) + 0.5f);
    for (int32 i = 0; i < nTests; i++)
    {
        float fAngle = CGeneral::GetRandomNumberInRange(-RAIN_FX_SPLASH_VIEW_ANGLE, RAIN_FX_SPLASH_VIEW_ANGLE);
        float fDist = CGeneral::GetRandomNumberInRange(RAIN_FX_SPLASH_NEAR, RAIN_FX_SPLASH_FAR);
        float fSin = CMaths::Sin(fAngle);
        float fCos = CMaths::Cos(fAngle);
        CVector vecTest(vecCam.x + (vecAhead.x * fCos - vecAhead.y * fSin) * fDist, vecCam.y + (vecAhead.x * fSin + vecAhead.y * fCos) * fDist,
                        vecCam.z + RAIN_FX_SPLASH_TEST_HEIGHT);
        CColPoint colPoint;
        CEntity* pEntity;
        if (!CWorld::ProcessVerticalLine(vecTest, vecCam.z - RAIN_FX_SPLASH_TEST_DEPTH, colPoint, pEntity, true, false, false, false, true, false, NULL))
            continue;
        if (colPoint.GetNormal().z < RAIN_FX_SPLASH_MIN_UP)
            continue;
        float fGround = colPoint.GetPosition().z + 0.1f;
        for (int32 j = 0; j < RAIN_FX_SPLASHES_PER_TEST; j++)
        {
            CVector vecSplash(vecTest.x + CGeneral::GetRandomNumberInRange(-RAIN_FX_SPLASH_SCATTER, RAIN_FX_SPLASH_SCATTER),
                              vecTest.y + CGeneral::GetRandomNumberInRange(-RAIN_FX_SPLASH_SCATTER, RAIN_FX_SPLASH_SCATTER), fGround);
            g_fx.m_fxSysSplash->AddParticle(&vecSplash, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
        }
    }
}

static float RainSmoothStep(float fEdge0, float fEdge1, float fValue)
{
    float t = (fValue - fEdge0) / (fEdge1 - fEdge0);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

// Rain Effects: this frame's lights for the lit streaks, the nearest point lights and headlights (the vehicles'
// directional lights) that the rain falls round
static void FindRainLights()
{
    ZoneScopedN("FindRainLights");
    s_nRainLights = 0;
    const CVector& vecCam = TheCamera.GetPosition();
    float aDist[RAIN_LIT_MAX_LIGHTS];
    for (int32 i = 0; i < CPointLights::NumLights; i++)
    {
        const CRegisteredPointLight& light = CPointLights::aLights[i];
        if (light.Type != CPointLights::PLTYPE_POINTLIGHT && light.Type != CPointLights::PLTYPE_DIRECTIONAL)
            continue;
        if (light.Red + light.Green + light.Blue < RAIN_LIT_MIN_COLOUR || light.Range <= 0.0f)
            continue;
        float fDist = (light.Coors - vecCam).Magnitude();
        if (fDist > RAIN_LIT_LIGHT_DIST)
            continue;
        // the nearest first
        int32 nAt = s_nRainLights;
        while (nAt > 0 && aDist[nAt - 1] > fDist)
            nAt--;
        if (nAt >= RAIN_LIT_MAX_LIGHTS)
            continue;
        int32 nLast = s_nRainLights < RAIN_LIT_MAX_LIGHTS ? s_nRainLights : RAIN_LIT_MAX_LIGHTS - 1;
        for (int32 j = nLast; j > nAt; j--)
        {
            s_aRainLights[j] = s_aRainLights[j - 1];
            aDist[j] = aDist[j - 1];
        }
        CRainLight& rain = s_aRainLights[nAt];
        rain.vecPos = light.Coors;
        rain.vecDir = light.Dir;
        rain.fRange = light.Range;
        rain.fColour[0] = light.Red;
        rain.fColour[1] = light.Green;
        rain.fColour[2] = light.Blue;
        rain.bDirectional = light.Type == CPointLights::PLTYPE_DIRECTIONAL;
        aDist[nAt] = fDist;
        if (s_nRainLights < RAIN_LIT_MAX_LIGHTS)
            s_nRainLights++;
    }
    // the covered ones go: a roof, a bridge over them keeps the rain off. buildings only, the light's own lamp or
    // vehicle isn't one
    int32 nKept = 0;
    for (int32 i = 0; i < s_nRainLights; i++)
    {
        const CRainLight& rain = s_aRainLights[i];
        if (CWorld::GetIsLineOfSightClear(rain.vecPos, rain.vecPos + CVector(0.0f, 0.0f, RAIN_LIT_COVER_HEIGHT), true, false, false, false, false, false, false))
            s_aRainLights[nKept++] = rain;
    }
    s_nRainLights = nKept;
}

// how the lights light the rain at vecPos, by their colours
static CVector GetRainLight(const CVector& vecPos)
{
    CVector vecLight(0.0f, 0.0f, 0.0f);
    for (int32 i = 0; i < s_nRainLights; i++)
    {
        const CRainLight& rain = s_aRainLights[i];
        CVector vecTo = vecPos - rain.vecPos;
        float fDistSqr = vecTo.MagnitudeSqr();
        if (fDistSqr >= rain.fRange * rain.fRange)
            continue;
        float fDist = CMaths::Sqrt(fDistSqr);
        float fFade = 1.0f - fDist / rain.fRange;
        fFade *= fFade;
        if (rain.bDirectional)
        {
            if (fDist < 0.01f)
                continue;
            fFade *= RainSmoothStep(RAIN_LIT_SPOT_COS_LOW, RAIN_LIT_SPOT_COS_HIGH, DotProduct(vecTo, rain.vecDir) / fDist);
        }
        vecLight.x += rain.fColour[0] * fFade * RAIN_LIT_GAIN;
        vecLight.y += rain.fColour[1] * fFade * RAIN_LIT_GAIN;
        vecLight.z += rain.fColour[2] * fFade * RAIN_LIT_GAIN;
    }
    return vecLight;
}

// a streak starts again round a light: in its range round a point light, in front of a headlight
static void SpawnRainLitStreak(CRainLitStreak& streak, const CRainLight& rain)
{
    if (rain.bDirectional)
    {
        float fFar = rain.fRange < RAIN_LIT_SPOT_FAR ? rain.fRange : RAIN_LIT_SPOT_FAR;
        float fAlong = CGeneral::GetRandomNumberInRange(RAIN_LIT_SPOT_NEAR, fFar);
        CVector vecSide(rain.vecDir.y, -rain.vecDir.x, 0.0f);
        float fSide = CGeneral::GetRandomNumberInRange(-RAIN_LIT_SPOT_SIDE, RAIN_LIT_SPOT_SIDE) * fAlong;
        streak.vecPos = rain.vecPos + rain.vecDir * fAlong + vecSide * fSide;
        streak.vecPos.z = rain.vecPos.z + CGeneral::GetRandomNumberInRange(-RAIN_LIT_SPOT_BELOW, RAIN_LIT_SPOT_ABOVE);
        streak.fFloor = rain.vecPos.z - RAIN_LIT_SPOT_FALL;
    }
    else
    {
        float fSpread = rain.fRange * RAIN_LIT_POINT_RANGE_SHARE;
        if (fSpread > RAIN_LIT_POINT_SPREAD)
            fSpread = RAIN_LIT_POINT_SPREAD;
        streak.vecPos.x = rain.vecPos.x + CGeneral::GetRandomNumberInRange(-fSpread, fSpread);
        streak.vecPos.y = rain.vecPos.y + CGeneral::GetRandomNumberInRange(-fSpread, fSpread);
        streak.vecPos.z = rain.vecPos.z + CGeneral::GetRandomNumberInRange(0.0f, RAIN_LIT_POINT_ABOVE * fSpread);
        streak.fFloor = rain.vecPos.z - RAIN_LIT_POINT_FALL * fSpread;
    }
    streak.fAge = 0.0f;
    streak.bLive = true;
}

// Rain Effects: the streaks round the lights fall with the wind, glinting in their colours, added over the scene.
// they start again round the lights when they've fallen, gone dark or the camera's left them. fStrength is the
// rain's, 0 to 1
static void RenderRainLitStreaks(float fStrength)
{
    CRenderZone zone("RenderRainLitStreaks");
    float fStep = CTimer::GetTimeStepInSeconds();
    CVector vecFall = CWeather::WindDir * (CWeather::Wind * RAIN_LIT_WIND_SPEED) - CVector(0.0f, 0.0f, RAIN_LIT_FALL_SPEED);
    CVector vecTail = vecFall;
    vecTail.Normalise();
    vecTail *= -RAIN_LIT_LENGTH;
    const CVector& vecCam = TheCamera.GetPosition();

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
    for (int32 i = 0; i < RAIN_LIT_NUM_STREAKS; i++)
    {
        CRainLitStreak& streak = s_aRainLitStreaks[i];
        if (streak.bLive)
        {
            streak.vecPos += vecFall * fStep;
            streak.fAge += fStep;
            if (streak.vecPos.z < streak.fFloor || (streak.vecPos - vecCam).Magnitude() > RAIN_LIT_LIGHT_DIST + RAIN_LIT_SPOT_FAR)
                streak.bLive = false;
        }
        if (!streak.bLive)
        {
            if (s_nRainLights == 0)
                continue;
            SpawnRainLitStreak(streak, s_aRainLights[i % s_nRainLights]);
        }

        CVector vecLight = GetRainLight(streak.vecPos);
        float fMax = MAX(vecLight.x, MAX(vecLight.y, vecLight.z));
        if (fMax < RAIN_LIT_MIN_LIGHT)
        {
            streak.bLive = false;
            continue;
        }
        float fAlpha = MIN(fMax, 1.0f) * RAIN_LIT_ALPHA * fStrength * MIN(streak.fAge / RAIN_LIT_FADE_IN, 1.0f);
        fAlpha *= MIN((streak.vecPos.z - streak.fFloor) / RAIN_LIT_LENGTH, 1.0f);
        uint8 nRed = (uint8)(vecLight.x / fMax * 255.0f);
        uint8 nGreen = (uint8)(vecLight.y / fMax * 255.0f);
        uint8 nBlue = (uint8)(vecLight.z / fMax * 255.0f);

        CVector vecTop = streak.vecPos + vecTail;
        TempBufferRenderIndexList[TempBufferIndicesStored++] = TempBufferVerticesStored;
        TempBufferRenderIndexList[TempBufferIndicesStored++] = TempBufferVerticesStored + 1;
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor(nRed, nGreen, nBlue, (uint8)fAlpha);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(streak.vecPos.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(streak.vecPos.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(streak.vecPos.z);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(nRed, nGreen, nBlue, 0);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(vecTop.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(vecTop.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(vecTop.z);
        TempBufferVerticesStored += 2;
    }

    if (TempBufferIndicesStored)
    {
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXXYZ);
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, TempBufferRenderIndexList, TempBufferIndicesStored);
        rw::im3d::End();

        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    }
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void CWeather::AddRain()
{
    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f || CGame::currArea != AREA_MAIN_MAP ||
        (FindPlayerPed() && FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP))
        return;

    if (TheCamera.GetPosition().z > WEATHER_NO_RAIN_HEIGHT)
        return;

    if (TheCamera.GetLookingLRBFirstPerson())
    {
        CVehicle* vehicle = FindPlayerVehicle();
        if (vehicle && vehicle->CarHasRoof())
            return;
    }

    if (Rain > 0.0f)
    {
        StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
        pPrevRain = true;
    }
    else if (pPrevRain)
    {
        if (StreamAfterRainTimer > 0)
        {
            StreamAfterRainTimer -= CTimer::GetTicks30(); // 30 Hz ticks, at any frame rate as at 30 fps
        }
        else
        {
            StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
            pPrevRain = false;
        }
    }

    // the particles are added and the haze fades once per 30 Hz tick, at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if (Wind > WEATHER_SANDSTORM_MIN_WIND && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() && UnderWaterness <= 0.0f)
            AddSandStormParticles();

        static float rainAlpha;

        if (Rain > 0.1f || rainAlpha != 0.0f)
        {
            const int32 NumOfRainDrop = Rain * 5.0f;
            const float range = MAX(40.0f, Rain * 10.0f);
            const int32 Splash_Num = 15 + (int32)(CWeather::Rain * 2.0f);
            int32 i, j;
            int16 Random;
            float Distance, Angle;
            CVector Pos, Speed, SplashPos;
            CColPoint TestColPoint;
            CEntity* TestEntity;

            for (i = 0; i < NumOfRainDrop; i++)
            {
                FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.25f, 0.02f, 0.0f, 0.03f);
                rw::V3d zeroVec = {0.0f, 0.0f, 0.0f};

                Distance = CGeneral::GetRandomNumberInRange(0.0f, range * 0.5f);

                Random = CGeneral::GetRandomNumber();
                if (Random & 1)
                    Angle = (CGeneral::GetRandomNumber() & 255) * (6.28f / 256.0f);
                else
                    Angle = ((Random & 255) - 128) * 0.00625f + TheCamera.Orientation;

                Pos.x = TheCamera.GetPosition().x + Distance * CMaths::Sin(Angle);
                Pos.y = TheCamera.GetPosition().y + Distance * CMaths::Cos(Angle);
                Pos.z = 0.0f;

                if (CWorld::ProcessVerticalLine(Pos + CVector(0.0f, 0.0f, 40.0f), -40.0f, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
                {
                    Pos.z = TestColPoint.GetPosition().z + 0.1f;

                    for (j = 0; j < Splash_Num; j++)
                    {
                        SplashPos = Pos;
                        SplashPos.x += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                        SplashPos.y += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                        if (CGeneral::GetRandomNumber() & 1)
                            g_fx.m_fxSysSplash->AddParticle(&SplashPos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                        else
                            g_fx.m_fxSysSplash->AddParticle(&SplashPos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                    }
                }
            }

            if (Rain > 0.1f && CExtraSettings::Get(EXTRA_SETTING_RAIN_EFFECTS) != 0)
                AddNearRainSplashes();

            {
                if (rainAlpha < Rain * 0.2f)
                    rainAlpha += 0.0025f;
                if (rainAlpha > Rain * 0.2f)
                    rainAlpha -= 0.0025f;
                rainAlpha = MAX(0.0f, rainAlpha);

                static const float rainAlphaMult = 1.0f;
                rainAlpha = MIN(1.0f, rainAlpha * rainAlphaMult);

                FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, rainAlpha, 1.0f, 0.0f, 0.2f);

                CVector vel;
                CVector RoughPos;
                RoughPos = TheCamera.GetPosition();
                RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
                RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

                Pos = RoughPos;
                Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
                Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
                Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

                vel = WindDir * 15.0f;

                g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
            }
        }
    }
}

void CWeather::RenderRainStreaks()
{
    int32 RainStrength = Rain * 110.0f;

    if (CTimer::m_CodePause)
        return;

    RainStrength = (64.0f - CTimeCycle::m_FogReduction) / 64.0f * RainStrength;

    // a step per 30 Hz tick, at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if (CurrentRainParticleStrength < RainStrength)
            CurrentRainParticleStrength++;
        if (CurrentRainParticleStrength > RainStrength)
            CurrentRainParticleStrength--;
    }
    CurrentRainParticleStrength = MAX(0, CurrentRainParticleStrength);
    if (CurrentRainParticleStrength == 0)
        return;

    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f || CGame::currArea != AREA_MAIN_MAP || TheCamera.GetPosition().z > WEATHER_NO_RAIN_HEIGHT)
        return;
    CRenderZone zone("RenderRainStreaks");

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    // Rain Effects: the streaks are lit by the lights near them
    bool bRainEffects = CExtraSettings::Get(EXTRA_SETTING_RAIN_EFFECTS) != 0;
    if (bRainEffects)
        FindRainLights();
    else
        s_nRainLights = 0;

    static int32* yCoor = NULL;
    static int32* xCoor = NULL;
    static int32* zCoor = NULL;
    static uint8* rainAlpha = NULL;
    int32 i;

    if (xCoor == NULL)
    {
        yCoor = new int32[NUM_RAIN_STREAKS];
        xCoor = new int32[NUM_RAIN_STREAKS];
        zCoor = new int32[NUM_RAIN_STREAKS];
        rainAlpha = new uint8[NUM_RAIN_STREAKS];

        for (i = 0; i < NUM_RAIN_STREAKS; i++)
        {
            yCoor[i] = 0;
            xCoor[i] = 0;
            zCoor[i] = 0;
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }
    }

    float x, z, y;
    float ySize;

    CVector vec;

    for (i = 0; i < NUM_RAIN_STREAKS; i++)
    {
        vec.x = xCoor[i] - TheCamera.GetPosition().x;
        vec.y = yCoor[i] - TheCamera.GetPosition().y;
        vec.z = zCoor[i] - TheCamera.GetPosition().z;
        if (rainAlpha[i] <= 0 || zCoor[i] <= 0.0f || vec.Magnitude() > RAIN_STREAK_MAX_DIST)
        {
            xCoor[i] = TheCamera.GetPosition().x + TheCamera.GetMatrix().GetForward().x * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            yCoor[i] = TheCamera.GetPosition().y + TheCamera.GetMatrix().GetForward().y * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            zCoor[i] = TheCamera.GetPosition().z + TheCamera.GetMatrix().GetForward().z * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }

        if (i & 1)
        {
            x = xCoor[i] - Wind * WindDir.x * 0.1f;
            y = yCoor[i] - Wind * WindDir.y * 0.1f;
            z = zCoor[i] - Wind * WindDir.z * 0.1f;
        }
        else
        {
            x = xCoor[i] - Wind * WindDir.x * Rain * 0.1f;
            y = yCoor[i] - Wind * WindDir.y * Rain * 0.1f;
            z = zCoor[i] - Wind * WindDir.z * Rain * 0.1f;
        }

        ySize = CGeneral::GetRandomNumberInRange(0.1f, 0.5f);

        TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;

        CVector ShiftRandom;
        ShiftRandom.x = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.y = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.z = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);

        uint8 aColour[3] = {210, 210, 230};
        int32 nAlpha = rainAlpha[i];
        if (s_nRainLights > 0)
        {
            // towards the lights' colour and brighter, by how much they light it
            CVector vecLight = GetRainLight(CVector((float)xCoor[i], (float)yCoor[i], (float)zCoor[i]));
            float fMax = MAX(vecLight.x, MAX(vecLight.y, vecLight.z));
            if (fMax > RAIN_LIT_MIN_LIGHT)
            {
                float fLit = MIN(fMax, 1.0f);
                float aLight[3] = {vecLight.x / fMax, vecLight.y / fMax, vecLight.z / fMax};
                for (int32 c = 0; c < 3; c++)
                    aColour[c] = (uint8)(aColour[c] + (aLight[c] * 255.0f - aColour[c]) * fLit);
                nAlpha = MIN((int32)(nAlpha * (1.0f + RAIN_LIT_STREAK_BOOST * fLit)), 255);
            }
        }

        TempVertexBuffer.m_3d[TempBufferVerticesStored].setColor(aColour[0], aColour[1], aColour[2], nAlpha);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(ShiftRandom.x + xCoor[i]);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(ShiftRandom.y + yCoor[i]);
        TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(ShiftRandom.z + zCoor[i]);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(aColour[0], aColour[1], aColour[2], nAlpha / 2);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(x + ShiftRandom.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(y + ShiftRandom.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(z + ySize + ShiftRandom.z);

        TempBufferVerticesStored += 2;
        TempBufferIndicesStored += 2;

        // the streaks fall and fade per 30 Hz tick, at any frame rate as at 30 fps
        for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
        {
            zCoor[i] -= CGeneral::GetRandomNumberInRange(0.01f, 0.1f);

            int32 alphaSub = CGeneral::GetRandomNumberInRange(2, 5);
            if (rainAlpha[i] <= alphaSub)
                rainAlpha[i] = 0;
            else
                rainAlpha[i] -= alphaSub;
        }
    }

    if (TempBufferIndicesStored)
    {
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXXYZ);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }

        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    }

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    if (bRainEffects)
        RenderRainLitStreaks(MIN(CurrentRainParticleStrength / RAIN_LIT_FULL_STRENGTH, 1.0f));
}

bool CWeather::ForecastWeather(int32 WeatherType, int32 HoursAhead)
{
    for (int32 C = 0; C <= HoursAhead; C++)
    {
        int32 Index = (WeatherTypeInList + C) % WEATHER_LIST_LENGTH;
        int8* pWeatherList = FindWeatherTypesList();
        int32 PredictedWeatherType = pWeatherList[Index];
        if (PredictedWeatherType == WeatherType)
            return true;
    }

    return false;
}

void CWeather::UpdateInTunnelness()
{
    float RequestedInTunnelness = 0.0f;

    if (CCullZones::CurrentFlags_Camera & ATTRZONE_INTUNNELNESS)
    {
        RequestedInTunnelness = 1.0f;
        float DistFromTheLight = TUNNEL_LIGHT_DIST;
        CVector LineStart = TheCamera.GetPosition();
        LineStart.z = 0.0f;
        CVector LineEnd = TheCamera.GetForward();
        LineEnd.z = 0.0f;
        LineEnd.Normalise();
        LineEnd *= TUNNEL_LIGHT_DIST;
        LineEnd += LineStart;

        static CVector TunnelEnd1(85.0f, -1020.0f, 0.0f);
        static CVector TunnelEnd2(1683.0f, -1956.0f, 0.0f);

        DistFromTheLight = CMaths::Min(DistFromTheLight, CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd1));
        DistFromTheLight = CMaths::Min(DistFromTheLight, CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd2));

        RequestedInTunnelness = CMaths::Min(RequestedInTunnelness, DistFromTheLight / TUNNEL_LIGHT_DIST);
    }

    float Diff = RequestedInTunnelness - InTunnelness;
    float MaxChange = CTimer::GetTimeStep() * TUNNEL_CHANGE_RATE;

    if (CMaths::Abs(Diff) < MaxChange)
        InTunnelness = RequestedInTunnelness;
    else if (Diff < 0.0f)
        InTunnelness -= MaxChange;
    else
        InTunnelness += MaxChange;
}
