#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

// forward declared, so the audio headers stay out of the precompiled header; Weather.cpp includes the header
class CAEWeatherAudioEntity;

// the weather types (indices into timecyc.dat's columns)
enum eWeatherType
{
    WEATHER_EXTRASUNNY_LA,
    WEATHER_SUNNY_LA,
    WEATHER_EXTRASUNNY_SMOG_LA,
    WEATHER_SUNNY_SMOG_LA,
    WEATHER_CLOUDY_LA,
    WEATHER_SUNNY_SF,
    WEATHER_EXTRASUNNY_SF,
    WEATHER_CLOUDY_SF,
    WEATHER_RAINY_SF,
    WEATHER_FOGGY_SF,
    WEATHER_SUNNY_VEGAS,
    WEATHER_EXTRASUNNY_VEGAS,
    WEATHER_CLOUDY_VEGAS,
    WEATHER_EXTRASUNNY_COUNTRYSIDE,
    WEATHER_SUNNY_COUNTRYSIDE,
    WEATHER_CLOUDY_COUNTRYSIDE,
    WEATHER_RAINY_COUNTRYSIDE,
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_SUNNY_DESERT,
    WEATHER_SANDSTORM_DESERT,
    WEATHER_UNDERWATER,
    WEATHER_EXTRACOLOURS_1,
    WEATHER_EXTRACOLOURS_2,
    WEATHER_LAST,
};

// CWeather::WeatherRegion
enum eWeatherRegion
{
    WEATHERREGION_DEFAULT,
    WEATHERREGION_LA,
    WEATHERREGION_SF,
    WEATHERREGION_VEGAS,
    WEATHERREGION_DESERT,
};

// CWeather::Update: the weather region is looked up every WEATHER_REGION_FRAME_MASK + 1 frames; above World.h's
// WORLD_INTERIOR_MIN_Z the weather list doesn't move on, and above WEATHER_NO_RAIN_HEIGHT no rain falls; rain and
// sand storms change by WEATHER_RAIN_CHANGE_RATE per time step
#define WEATHER_REGION_FRAME_MASK 15
#define WEATHER_NO_RAIN_HEIGHT 900.0f
#define WEATHER_RAIN_CHANGE_RATE 0.005f
// a lightning flash switches on or off at most every LIGHTNING_FLASH_CHANGE_TIME ms, and its thunder is heard
// LIGHTNING_SOUND_DELAY_PER_FRAME ms later for every frame the burst falls short of 20
#define LIGHTNING_FLASH_CHANGE_TIME 50
#define LIGHTNING_SOUND_DELAY_PER_FRAME 150
// the wind's variations (Update's WindVariation and DyingDown tables)
#define NUM_WIND_VARIATIONS 16
// wind above this blows a sand storm's particles (AddRain)
#define WEATHER_SANDSTORM_MIN_WIND 1.01f
// AddRain: how many calls the streams after rain keep going
#define WEATHER_STREAM_AFTER_RAIN_TIME 800
// RenderRainStreaks: a streak further than RAIN_STREAK_MAX_DIST from the camera starts again RAIN_STREAK_AHEAD_DIST
// ahead of it, up to RAIN_STREAK_SCATTER off each way
#define RAIN_STREAK_MAX_DIST 8.0f
#define RAIN_STREAK_AHEAD_DIST 6.0f
#define RAIN_STREAK_SCATTER 2.5f
// UpdateInTunnelness: a tunnel's light at its ends is seen from this far, and InTunnelness changes this much per time
// step
#define TUNNEL_LIGHT_DIST 100.0f
#define TUNNEL_CHANGE_RATE 0.01f

class CWeather
{
public:
    static short WeatherRegion;
    static int16 OldWeatherType;
    static int16 NewWeatherType;
    static float CloudCoverage;
    static float Foggyness;
    static float ExtraSunnyness;
    static float Rainbow;
    static float InterpolationValue;
    static float InTunnelness;
    static bool bScriptsForceRain;
    static float UnderWaterness;
    static float Wind;
    static float SunGlare;
    static float HeadLightsSpectrum;
    static bool LightningFlash;
    static float Foggyness_SF;
    static CVector WindDir;
    static float Rain;
    static float Sandstorm;
    static float WetRoads;
    static uint32 LightningDuration;
    static int16 ForcedWeatherType;
    static int32 WeatherTypeInList;
    static float WaterDepth;
    static float WindClipped;
    static float Wavyness;
    static float HeatHaze;
    static float HeatHazeFXControl;
    static float WaterFogFXControl;
    static bool LightningBurst;
    static uint32 LightningStart;
    static uint32 WhenToPlayLightningSound;
    static uint32 LightningFlashLastChange;
    static int32 LightningStartX;
    static int32 LightningStartY;
    static int32 CurrentRainParticleStrength;
    static float Earthquake;
    static int32 StreamAfterRainTimer;
    static float TrafficLightsBrightness;

private:
    static CAEWeatherAudioEntity m_WeatherAudioEntity;

public:
    static void Init();
    static void Update();
    static void UpdateWeatherRegion(CVector* pCoors);
    static void UpdateInTunnelness();
    static void ForceWeather(int16 Type);
    static void ForceWeatherNow(int16 Type);
    static void ReleaseWeather();
    static int8* FindWeatherTypesList();
    static void SetWeatherToAppropriateTypeNow();
    static void AddSandStormParticles();
    static void AddRain();
    static void RenderRainStreaks();
    static bool ForecastWeather(int32 WeatherType, int32 HoursAhead);
    static bool IsRaining()
    {
        return Rain >= 0.2f;
    }
};

inline bool IsSunny(int16 WeatherType)
{
    return WeatherType == WEATHER_SUNNY_LA || WeatherType == WEATHER_SUNNY_SMOG_LA || WeatherType == WEATHER_SUNNY_COUNTRYSIDE || WeatherType == WEATHER_SUNNY_SF ||
           WeatherType == WEATHER_SUNNY_VEGAS || WeatherType == WEATHER_SUNNY_DESERT;
}

inline bool IsExtraSunny(int16 WeatherType)
{
    return WeatherType == WEATHER_EXTRASUNNY_LA || WeatherType == WEATHER_EXTRASUNNY_SMOG_LA || WeatherType == WEATHER_EXTRASUNNY_COUNTRYSIDE ||
           WeatherType == WEATHER_EXTRASUNNY_SF || WeatherType == WEATHER_EXTRASUNNY_VEGAS || WeatherType == WEATHER_EXTRASUNNY_DESERT;
}

inline bool IsCloudy(int16 WeatherType)
{
    return WeatherType == WEATHER_CLOUDY_LA || WeatherType == WEATHER_CLOUDY_COUNTRYSIDE || WeatherType == WEATHER_CLOUDY_VEGAS || WeatherType == WEATHER_CLOUDY_SF;
}

inline bool IsRainy(int16 WeatherType)
{
    return WeatherType == WEATHER_RAINY_COUNTRYSIDE || WeatherType == WEATHER_RAINY_SF;
}

inline bool IsFoggy(int16 WeatherType)
{
    return WeatherType == WEATHER_FOGGY_SF;
}
