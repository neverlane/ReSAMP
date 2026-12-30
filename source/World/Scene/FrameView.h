// what drawing the scene needs of the game's state, taken once a frame after PreRender (TakeFrameView). it's never
// written while the scene's drawn, except for the camera's part around the mirror's pass, so the next frame's
// processing can go on beside the drawing
#pragma once

#include "../../Core/Maths/Matrix.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../Core/_types.h"
#include "../Weather/TimeCycle.h"

struct SFrameView
{
    // the camera's: the mirror's while its pass is drawn
    CMatrix camMatrix;
    CMatrix camInverse;
    CMatrix mirrorInverse;
    CVector frustumLeft;
    CVector frustumRight;
    CVector frustumBottom;
    CVector frustumTop;
    float camRoll;
    float camOrientation;
    bool bMirror;            // whether there's a mirror's view this frame

    CVector vecCamOld;            // the last frame's
    CVector camFront;
    int16 camMode;
    int32 camLooking;                  // the camera's LOOKING_
    int32 camLookDirection;            // CCamera::GetLookDirection, forward in the modes that can't look around
    bool bWideScreen;                  // the script's borders
    float fov = 45.0f;
    float nearClip;
    float farClip;
    float aspectRatio;

    uint32 time;
    float timeStep;
    uint32 ticks30;
    uint32 frameCounter;
    uint32 frameCounter30;
    bool bCodePause;

    uint8 clockMonths;
    uint8 clockDays;
    uint8 clockHours;
    uint8 clockMinutes;
    float minutesSinceMidnight;
    float dayNightBalance;

    CColourSet colours;            // the fog is white in a lightning's flash
    CRGBA belowHorizonGrey;
    CVector vecToSun;
    CVector vecDirnLightToSun;
    int32 fogReduction;
    bool bExtraColour;

    struct
    {
        int16 OldWeatherType;
        int16 NewWeatherType;
        int16 ForcedWeatherType;
        int16 WeatherRegion;
        float InterpolationValue;
        float CloudCoverage;
        float Foggyness;
        float Foggyness_SF;
        float ExtraSunnyness;
        float Rainbow;
        float Rain;
        float UnderWaterness;
        float WaterDepth;
        float Wind;
        CVector WindDir;
        float WindClipped;
        float Wavyness;
        float SunGlare;
        float HeatHaze;
        float HeatHazeFXControl;
        float WaterFogFXControl;
        float HeadLightsSpectrum;
        float WetRoads;
        bool LightningFlash;
    } weather;

    int32 area;
    bool bWaterSeen;
    bool bCamNoRain;
    bool bPlayerNoRain;

    bool bPlayer;
    int32 playerArea;
    float playerLighting;
    CVector vecPlayer;            // his vehicle's in one
    bool bPlayerInVehicle;
    CVector playerVehicleFront;
    CVector vecPlayerVehicle;

    const CVector& GetCamPosition() const
    {
        return camMatrix.GetTranslate();
    }
    float GetTimeAngle(float fRadiansPerMs) const
    {
        return CTimer::GetAngleAt(time, fRadiansPerMs);
    }
    bool IsSphereVisible(const CVector& posn, float radius, const CMatrix& inverse) const
    {
        const CVector vecCentre = inverse * posn;
        return vecCentre.y + radius >= nearClip && vecCentre.y - radius <= farClip && vecCentre.x * frustumLeft.x + vecCentre.y * frustumLeft.y <= radius &&
               vecCentre.x * frustumRight.x + vecCentre.y * frustumRight.y <= radius && vecCentre.y * frustumBottom.y + vecCentre.z * frustumBottom.z <= radius &&
               vecCentre.y * frustumTop.y + vecCentre.z * frustumTop.z <= radius;
    }
    bool IsSphereVisible(const CVector& posn, float radius) const
    {
        return IsSphereVisible(posn, radius, camInverse) || (bMirror && IsSphereVisible(posn, radius, mirrorInverse));
    }
    bool IsSphereVisible2d(const CVector& posn, float radius) const
    {
        return IsSphereVisible(posn, radius, camInverse);
    }
};

inline SFrameView g_view;

void TakeFrameView();
void TakeFrameViewCamera();            // the camera's part again, when the mirror's pass begins and ends
