#include "TrafficLights.h"

#include "PathFind.h"
// for MIN_HORIZONTAL_ACCEL
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/RtShadows.h"
#include "../Renderer/World/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "2dEffect.h"
#include "Camera/Camera.h"
#include "Entity/Entity.h"
#include "Weather/TimeCycle.h"
#include "Weather/Weather.h"

#define LIGHT_GREEN 0
#define LIGHT_YELLOW 1
#define LIGHT_RED 2
#define LIGHT_OFF 3

#define DIR_NORTH_SOUTH 1
#define DIR_WEST_EAST 2

// the light cycle: the phase ends are in the divided timer, not milliseconds
#define CYCLE_TIMER_DIVISOR 2
#define CYCLE_LENGTH 16384
#define CARS1_GREEN_END 5000
#define CARS1_YELLOW_END 6000
#define CARS2_GREEN_END 11000
#define CARS2_YELLOW_END 12000
#define PED_YELLOW_DURATION 1000

uint8 aTrafficLightColoursR[3] = {0, 255, 255};
uint8 aTrafficLightColoursG[3] = {255, 128, 0};
uint8 aTrafficLightColoursB[3] = {0, 0, 0};

uint8 CTrafficLights::LightForCars1()
{
    uint32 Time;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS1_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

uint8 CTrafficLights::LightForCars2()
{
    uint32 Time;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_YELLOW_END)
        return LIGHT_RED;
    if (Time < CARS2_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS2_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

uint8 CTrafficLights::LightForCars1_Visual()
{
    return LightForCars1();
}

uint8 CTrafficLights::LightForCars2_Visual()
{
    return LightForCars2();
}

uint8 CTrafficLights::LightForPeds()
{
    uint32 Time;
    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);

    if (Time < CARS2_YELLOW_END)
        return LIGHT_RED;
    if (Time < CYCLE_LENGTH - PED_YELLOW_DURATION)
        return LIGHT_GREEN;
    return LIGHT_YELLOW;
}

void CTrafficLights::DisplayActualLight(CEntity* pEntity)
{
    uint32 LightState;
    int32 BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN;

    if (pEntity->GetMatrix().GetUp().z < TRAFFIC_LIGHT_MIN_UP_Z)
        return;
    if (pEntity->m_nFlags.bRenderDamaged)
        return;

    if (pEntity->GetModelIndex() == MODEL_CJ_TRAFFIC_LIGHT3 || pEntity->GetModelIndex() == MODEL_CJ_TRAFFIC_LIGHT4 || pEntity->GetModelIndex() == MODEL_CJ_TRAFFIC_LIGHT5 ||
        pEntity->GetModelIndex() == MODEL_GAY_TRAFFIC_LIGHT || pEntity->GetModelIndex() == MODEL_MTRAFFIC1)
        BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN_SMALL;

    if (FindTrafficLightType(pEntity) == DIR_NORTH_SOUTH)
        LightState = LightForCars1_Visual();
    else
        LightState = LightForCars2_Visual();

    CBaseModelInfo* pBaseModel;
    pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    uint32 ThisLight;
    bool bObjectOrientationToCam = DotProduct(TheCamera.GetMatrix().GetForward(), pEntity->GetMatrix().GetForward()) > 0.0f;
    int32 NumEffects = pBaseModel->GetNum2dEffects();
    CVector CentralCoors(0.0f, 0.0f, 0.0f);

    for (int32 C = 0; C < NumEffects; C++)
    {
        C2dEffect* pEffect = pBaseModel->Get2dEffect(C);

        if (pEffect->m_type == ET_LIGHT)
        {
            CVector LightCoors = pEntity->GetMatrix() * pEffect->m_posn;
            CentralCoors += LightCoors;

            if (pEffect->attr.l.m_colour.red > TRAFFIC_LIGHT_RED_MIN_RED)
            {
                if (pEffect->attr.l.m_colour.green > TRAFFIC_LIGHT_YELLOW_MIN_GREEN)
                    ThisLight = LIGHT_YELLOW;
                else
                    ThisLight = LIGHT_RED;
            }
            else
                ThisLight = LIGHT_GREEN;

            bool bFacingCam = pEffect->m_posn.y > 0.0f;
            if (bFacingCam ^ bObjectOrientationToCam)
            {
                if (ThisLight == LightState)
                {
                    CCoronas::RegisterCorona((uintptr_t)pEntity + C, NULL, aTrafficLightColoursR[ThisLight] * (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS),
                                             aTrafficLightColoursG[ThisLight] * (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS),
                                             aTrafficLightColoursB[ThisLight] * (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS), 255, LightCoors,
                                             CTimeCycle::GetSpriteSize() * TRAFFIC_LIGHT_CORONA_SIZE_MULT, TRAFFIC_LIGHT_CORONA_RANGE, CCoronas::CORONATYPE_SHINYSTAR,
                                             CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, false, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                             CORONA_DEFAULT_FADE_SPEED, false, false);
                    CBrightLights::RegisterOne(LightCoors, pEntity->GetMatrix().GetUp(), pEntity->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 0.0f), LightState + BrightLightBase,
                                               0, 0, 0);
                }
            }
        }
    }

    if (NumEffects)
    {
        CentralCoors /= NumEffects;

        if (LightState < LIGHT_OFF)
        {
            if (CWeather::TrafficLightsBrightness > TRAFFIC_LIGHT_POINTLIGHT_MIN_BRIGHTNESS)
            {
                static float lightMult = 0.4f / 255.0f;
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, CentralCoors, CVector(0.0f, 0.0f, 0.0f), TRAFFIC_LIGHT_POINTLIGHT_RANGE,
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursR[LightState]),
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursG[LightState]),
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursB[LightState]), CPointLights::FOGEFF_ON, true, NULL);
            }
            // ray traced lights: as dim as the pool on the ground they replace while the lights fade in and out
            else if (CWeather::TrafficLightsBrightness > TRAFFIC_LIGHT_SHADOW_MIN_BRIGHTNESS && AreRtLightsEnabled())
            {
                float lightMult = 0.4f / 255.0f * CWeather::TrafficLightsBrightness / TRAFFIC_LIGHT_POINTLIGHT_MIN_BRIGHTNESS;
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, CentralCoors, CVector(0.0f, 0.0f, 0.0f), TRAFFIC_LIGHT_POINTLIGHT_RANGE,
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursR[LightState]),
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursG[LightState]),
                                       lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursB[LightState]), CPointLights::FOGEFF_OFF, true, NULL);
            }

            // ray traced lights light the ground themselves
            if (CWeather::TrafficLightsBrightness > TRAFFIC_LIGHT_SHADOW_MIN_BRIGHTNESS && !AreRtLightsEnabled())
            {
                CShadows::StoreStaticShadow(
                    (uintptr_t)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &CentralCoors, TRAFFIC_LIGHT_SHADOW_SIZE, 0.0f, 0.0f, -TRAFFIC_LIGHT_SHADOW_SIZE,
                    TRAFFIC_LIGHT_SHADOW_INTENSITY,
                    aTrafficLightColoursR[LightState] * CWeather::TrafficLightsBrightness * CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    aTrafficLightColoursG[LightState] * CWeather::TrafficLightsBrightness * CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    aTrafficLightColoursB[LightState] * CWeather::TrafficLightsBrightness * CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    TRAFFIC_LIGHT_SHADOW_DEPTH, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
            }
        }
    }

    CVector V1, V2;
    bool bPedLights = false;

    if (pEntity->GetModelIndex() == MODEL_CJ_TRAFFIC_LIGHT4 || pEntity->GetModelIndex() == MODEL_GAY_TRAFFIC_LIGHT)
    {
        V1 = CVector(-0.141f, -0.157f, 1.607f);
        V2 = CVector(0.189f, -0.157f, 1.848f);
        bPedLights = true;
    }
    else if (pEntity->GetModelIndex() == MODEL_CJ_TRAFFIC_LIGHT5)
    {
        static CVector tV1(-0.044f, -0.261f, 1.561f);
        static CVector tV2(0.222f, -0.261f, 1.867f);
        V1 = tV1;
        V2 = tV2;
        bPedLights = true;
    }
    else if (pEntity->GetModelIndex() == MODEL_TRAFFICLIGHT1)
    {
        static CVector ttV1(2.673f, 1.262f, -0.539f);
        static CVector ttV2(2.673f, 0.713f, -0.127f);
        V1 = ttV1;
        V2 = ttV2;
        bPedLights = true;
    }

    if (bPedLights)
    {
        LightState = LightForPeds();
        if (LightState == LIGHT_RED)
        {
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector(V1.x, V1.y, V2.z), pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V2.z),
                                     pEntity->GetMatrix() * CVector(V1.x, V1.y, V1.z), pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V1.z), 0.5f, 0.0f,
                                     0.0f, 0.0f, 0.5f, 1.0f, 0.0f, 1.0f, CShinyText::HANDMAN, 255, 0, 0, TRAFFIC_LIGHT_PED_SIGN_RANGE);
        }
        else
        {
            // yellow: the walk sign flashes, drawn as green's every other 256 ms
            if (LightState != LIGHT_GREEN && !(CTimer::GetTimeInMilliseconds() & TRAFFIC_LIGHT_PED_FLASH_BIT))
                return;
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V2.z), pEntity->GetMatrix() * CVector(V2.x, V2.y, V2.z),
                                     pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V1.z), pEntity->GetMatrix() * CVector(V2.x, V2.y, V1.z), 1.0f, 0.0f,
                                     0.5f, 0.0f, 1.0f, 1.0f, 0.5f, 1.0f, CShinyText::HANDMAN, 255, 255, 255, TRAFFIC_LIGHT_PED_SIGN_RANGE);
        }
    }
}

int32 CTrafficLights::FindTrafficLightTypeFromOrientation(float Orientation)
{
    if ((Orientation > TRAFFIC_LIGHT_NS_MIN_ANGLE1 && Orientation < TRAFFIC_LIGHT_NS_MAX_ANGLE1) ||
        (Orientation > TRAFFIC_LIGHT_NS_MIN_ANGLE2 && Orientation < TRAFFIC_LIGHT_NS_MAX_ANGLE2))
        return DIR_NORTH_SOUTH;
    return DIR_WEST_EAST;
}

float CTrafficLights::FindOrientationForTrafficLightType(CEntity* pEntity)
{
    return ((180.0f / PI) * (CGeneral::GetATanOfXY(pEntity->GetMatrix().GetForward().x, pEntity->GetMatrix().GetForward().y)));
}

int32 CTrafficLights::FindTrafficLightType(CEntity* pEntity)
{
    return FindTrafficLightTypeFromOrientation(FindOrientationForTrafficLightType(pEntity));
}

bool CTrafficLights::IsMITrafficLight(int32 MI)
{
    if (MI == MODEL_TRAFFICLIGHT1 || MI == MODEL_MTRAFFIC4 || MI == MODEL_MTRAFFIC1 || MI == MODEL_VGSSTRIPTLIGHTS1 || MI == MODEL_MTRAFFIC2 || MI == MODEL_CJ_TRAFFIC_LIGHT3 ||
        MI == MODEL_CJ_TRAFFIC_LIGHT4 || MI == MODEL_GAY_TRAFFIC_LIGHT || MI == MODEL_CJ_TRAFFIC_LIGHT5)
        return true;
    return false;
}
