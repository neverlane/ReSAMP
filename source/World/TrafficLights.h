#pragma once

#include "../Core/_types.h"

class CEntity;
class CVehicle;

// CTrafficLights's tuning
// FindTrafficLightTypeFromOrientation: the headings (in degrees) of the north-south lights
#define TRAFFIC_LIGHT_NS_MIN_ANGLE1 60.0f
#define TRAFFIC_LIGHT_NS_MAX_ANGLE1 150.0f
#define TRAFFIC_LIGHT_NS_MIN_ANGLE2 240.0f
#define TRAFFIC_LIGHT_NS_MAX_ANGLE2 330.0f
// DisplayActualLight: the least up z of a pole that is lit, the 2D effects' colours that tell red and yellow lights,
// the coronas' brightness, size and range, the point light's least weather brightness, range and least colour, the
// ground shadow's least brightness, size, intensity, colour divisor and depth, and the walk sign's flash bit (of the
// time in ms) and range. The coronas' pull and fade speed and the shadow's range are Coronas.h's and Shadows.h's
// usual ones
#define TRAFFIC_LIGHT_MIN_UP_Z 0.96f
#define TRAFFIC_LIGHT_RED_MIN_RED 200
#define TRAFFIC_LIGHT_YELLOW_MIN_GREEN 100
#define TRAFFIC_LIGHT_CORONA_BRIGHTNESS 0.7f
#define TRAFFIC_LIGHT_CORONA_SIZE_MULT 1.75f
#define TRAFFIC_LIGHT_CORONA_RANGE 50.0f
#define TRAFFIC_LIGHT_POINTLIGHT_MIN_BRIGHTNESS 0.5f
#define TRAFFIC_LIGHT_POINTLIGHT_RANGE 14.0f
#define TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR 50
#define TRAFFIC_LIGHT_SHADOW_MIN_BRIGHTNESS 0.05f
#define TRAFFIC_LIGHT_SHADOW_SIZE 8.0f
#define TRAFFIC_LIGHT_SHADOW_INTENSITY 128
#define TRAFFIC_LIGHT_SHADOW_COLOUR_DIV 8.0f
#define TRAFFIC_LIGHT_SHADOW_DEPTH 12.0f
#define TRAFFIC_LIGHT_PED_FLASH_BIT 0x100
#define TRAFFIC_LIGHT_PED_SIGN_RANGE 60.0f

class CTrafficLights
{
public:
    static uint8 LightForCars1();
    static uint8 LightForCars2();
    static uint8 LightForCars1_Visual();
    static uint8 LightForCars2_Visual();
    static uint8 LightForPeds();
    static void DisplayActualLight(CEntity* pEntity);
    static int32 FindTrafficLightTypeFromOrientation(float Orientation);
    static float FindOrientationForTrafficLightType(CEntity* pEntity);
    static int32 FindTrafficLightType(CEntity* pEntity);
    static bool IsMITrafficLight(int32 MI);
};
