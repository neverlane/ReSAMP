#include "Coronas.h"

#include "../../Collision/ColPoint.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/2dEffect.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Game.h"
#include "../../World/Objects/Object.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../Draw.h"
#include "../RenderZone.h"
#include "../RwStuff/Setup.h"
#include "../RwStuff/TxdStore.h"
#include "../ScreenScale.h"
#include "../Sprite.h"
#include "CloudLayer.h"
#include "PointLights.h"
#include "RtShadows.h"
#include "Shadows.h"

#include <tracy/Tracy.hpp>

// ray traced lights: how far round it a light with only a pool on the ground lights, by the pool's size
static const float RT_POOL_LIGHT_RANGE = 1.5f;
// a light with only a corona: how far round it it lights by the corona's size, how bright, and how near the camera,
// fading out over the last stretch, so the nearest lights picked from too many of them don't pop
static const float RT_CORONA_LIGHT_RANGE = 5.0f;
static const float RT_CORONA_LIGHT_BRIGHTNESS = 0.5f;
static const float RT_CORONA_LIGHT_DIST = 60.0f;
static const float RT_CORONA_LIGHT_FADE = 20.0f;

static char aCoronaSpriteNames[NUM_CORONA_TEXTURES][CORONA_SPRITE_NAME_LEN] = {
    "coronastar", "coronastar", "coronamoon", "coronareflect", "coronaheadlightline", "", "", "", "", "coronaringb",
};
static char aCoronaSpriteNamesm[NUM_CORONA_TEXTURES][CORONA_SPRITE_NAME_LEN] = {
    "", "", "", "coronareflectm", "", "", "", "", "", "",
};

float CCoronas::LightsMult = 1.0f;
int32 CCoronas::NumCoronas;
int32 CCoronas::bChangeBrightnessImmediately;
bool CCoronas::SunBlockedByClouds;
float CCoronas::SunScreenY;
float CCoronas::SunScreenX;
uint32 CCoronas::MoonSize = 3;

rw::Texture* gpCoronaTexture[NUM_CORONA_TEXTURES];
CRegisteredCorona CCoronas::aCoronas[MAX_NUM_CORONAS];

CFlareDefinition SunFlareDef[MAX_NUM_FLARE_DEFINITIONS] = {
    {4.0f, 8.0f, 36, 30, 24, 200, 4},    {3.0f, 11.2f, 24, 18, 15, 200, 4},  {2.0f, 8.0f, 24, 12, 12, 200, 4},        {1.5f, 9.6f, 54, 54, 48, 200, 4},
    {1.25f, 8.0f, 24, 24, 18, 200, 4},   {0.8f, 22.4f, 36, 30, 24, 200, 4},  {0.6f, 6.4f, 24, 15, 12, 200, 4},        {0.25f, 16.0f, 36, 30, 30, 200, 4},
    {0.1f, 9.6f, 18, 18, 18, 200, 4},    {0.05f, 22.4f, 36, 30, 24, 200, 4}, {-0.03f, 4.8f, 18, 18, 18, 200, 4},      {-0.1f, 9.6f, 42, 42, 42, 200, 4},
    {-0.3f, 8.0f, 18, 6, 6, 200, 4},     {-0.4f, 96.0f, 18, 12, 9, 200, 4},  {-0.55f, 6.4f, 18, 18, 12, 200, 4},      {-0.75f, 22.4f, 42, 24, 18, 200, 4},
    {-0.9f, 8.32f, 21, 12, 18, 200, 4},  {-1.0f, 17.6f, 42, 13, 18, 200, 4}, {-1.2f, 5.6f, 21, 12, 12, 200, 4},       {-1.35f, 14.400001f, 42, 42, 24, 200, 4},
    {-1.7f, 86.88f, 21, 15, 15, 200, 4}, {-2.0f, 8.0f, 48, 30, 30, 200, 4},  {-2.5f, 7.2000003f, 21, 15, 12, 200, 4}, {-3.0f, 22.4f, 42, 30, 24, 200, 4},
    {-6.0f, 38.4f, 42, 42, 30, 200, 4},  {-9.0f, 22.4f, 42, 30, 36, 200, 4}, {0.0f, 0.0f, 255, 255, 255, 255, 0},
};
CFlareDefinition HeadLightsFlareDef[MAX_NUM_FLARE_DEFINITIONS] = {
    {4.0f, 5.0f, 60, 60, 60, 200, 4},   {3.0f, 7.0f, 40, 40, 40, 200, 4},    {2.0f, 5.0f, 40, 40, 40, 200, 4},    {1.5f, 6.0f, 90, 90, 90, 200, 4},
    {1.25f, 5.0f, 40, 40, 40, 200, 4},  {0.8f, 14.0f, 60, 60, 60, 200, 4},   {0.6f, 4.0f, 40, 40, 40, 200, 4},    {0.25f, 1e+01f, 60, 60, 60, 200, 4},
    {0.1f, 6.0f, 30, 30, 30, 200, 4},   {0.05f, 14.0f, 50, 50, 50, 200, 4},  {-0.03f, 3.0f, 30, 30, 30, 200, 4},  {-0.1f, 6.0f, 60, 60, 60, 200, 4},
    {-0.3f, 5.0f, 30, 30, 30, 200, 4},  {-0.4f, 6e+01f, 30, 30, 30, 200, 4}, {-0.55f, 4.0f, 40, 40, 40, 200, 4},  {-0.75f, 14.0f, 50, 50, 50, 200, 4},
    {-0.9f, 5.2f, 35, 35, 35, 200, 4},  {-1.0f, 11.0f, 55, 55, 55, 200, 4},  {-1.2f, 3.5f, 35, 35, 35, 200, 4},   {-1.35f, 9.0f, 50, 50, 50, 200, 4},
    {-1.7f, 54.3f, 35, 35, 35, 200, 4}, {-2.0f, 5.0f, 50, 50, 50, 200, 4},   {-2.5f, 4.5f, 35, 35, 35, 200, 4},   {-3.0f, 14.0f, 50, 50, 50, 200, 4},
    {-6.0f, 24.0f, 70, 70, 70, 200, 4}, {-9.0f, 14.0f, 70, 50, 70, 200, 4},  {0.0f, 0.0f, 255, 255, 255, 255, 0},
};

void CCoronas::Init()
{
    uint16 CoronaNum, C;

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    for (CoronaNum = 0; CoronaNum < NUM_CORONA_TEXTURES; CoronaNum++)
    {
        if (!gpCoronaTexture[CoronaNum])
        {
            if (aCoronaSpriteNames[CoronaNum][0])
                gpCoronaTexture[CoronaNum] = rw::Texture::read(aCoronaSpriteNames[CoronaNum], aCoronaSpriteNamesm[CoronaNum]);
        }
    }

    CTxdStore::PopCurrentTxd();

    for (C = 0; C < MAX_NUM_CORONAS; C++)
        aCoronas[C].Identifier = 0;

    NumCoronas = 0;
}

void CCoronas::Shutdown()
{
    for (int32 i = 0; i < NUM_CORONA_TEXTURES; i++)
    {
        if (gpCoronaTexture[i])
        {
            gpCoronaTexture[i]->destroy();
            gpCoronaTexture[i] = NULL;
        }
    }
}

float GetDayNightBalance()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    if (minutes < DAYNIGHT_NIGHT_END_MINUTES)
        fBDN = 1.0f;
    else if (minutes < DAYNIGHT_DAY_START_MINUTES)
        fBDN = (DAYNIGHT_DAY_START_MINUTES - minutes) / 60.0f;
    else if (minutes < DAYNIGHT_DAY_END_MINUTES)
        fBDN = 0.0f;
    else if (minutes < DAYNIGHT_NIGHT_START_MINUTES)
        fBDN = 1.0f - (DAYNIGHT_NIGHT_START_MINUTES - minutes) / 60.0f;
    else
        fBDN = 1.0f;

    return fBDN;
}

void CRegisteredCorona::Update()
{
    if (!RegisteredThisFrame)
        Intensity = 0;

    if (bIsAttachedToEntity && !pEntityAttachedTo)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
        return;
    }

    // the sun's corona is drawn over the geometry, so peds, vehicles and objects block it too. glass doesn't
    // optimisation: off the screen first, it fades the same without the line of sight
    const bool bSun = Identifier == SPECIALCORONA_SUNCORONA;
    if (OffScreen || (OnlyFromBelow && TheCamera.GetPosition().z > Coordinates.z) ||
        (LOSCheck &&
         ((CCoronas::SunBlockedByClouds && bSun) || !CWorld::GetIsLineOfSightClear(Coordinates, CVector(TheCamera.GetPosition()), true, bSun, bSun, bSun, false, bSun, false))))
    {
        FadedIntensity = CMaths::Max(0.0f, FadedIntensity - CTimer::GetTimeStep() * FadeSpeed);
    }
    else
    {
        if (Intensity > FadedIntensity)
        {
            FadedIntensity = MIN((float)Intensity, FadedIntensity + CTimer::GetTimeStep() * FadeSpeed);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }
        else if (Intensity < FadedIntensity)
        {
            FadedIntensity = MAX((float)Intensity, FadedIntensity - CTimer::GetTimeStep() * FadeSpeed);
            if (CCoronas::bChangeBrightnessImmediately)
                FadedIntensity = Intensity;
        }

        if (Identifier == SPECIALCORONA_SUNCORONA)
            CCoronas::LightsMult = MAX(CORONA_LIGHTSMULT_MIN, CCoronas::LightsMult - CTimer::GetTimeStep() * CORONA_LIGHTSMULT_DIM_RATE);
    }

    if (FadedIntensity == 0 && !JustCreated)
    {
        Identifier = 0;
        CCoronas::NumCoronas--;
    }

    JustCreated = false;
    RegisteredThisFrame = false;
}

void CCoronas::Update()
{
    ZoneScopedN("CCoronas::Update");
    int32 Index;
    static int32 LastCamLook = 0;
    int32 CamLook;

    LightsMult = MIN(1.0f, LightsMult + CTimer::GetTimeStep() * CORONA_LIGHTSMULT_RECOVER_RATE);

    CamLook = 0;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft)
        CamLook |= CORONA_CAMLOOK_LEFT;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
        CamLook |= CORONA_CAMLOOK_RIGHT;
    if (TheCamera.Cams[TheCamera.ActiveCam].LookingBehind)
        CamLook |= CORONA_CAMLOOK_BEHIND;
    if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        CamLook |= CORONA_CAMLOOK_BEHIND_DIRECTION;

    if (CamLook != LastCamLook)
        bChangeBrightnessImmediately = CORONA_BRIGHTNESS_CHANGE_FRAMES;
    else
        bChangeBrightnessImmediately = MAX(0, bChangeBrightnessImmediately - 1);

    LastCamLook = CamLook;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier)
            aCoronas[Index].Update();
    }
}

void CCoronas::Render()
{
    CRenderZone zone("CCoronas::Render");
    int16 Index, Intensity16;
    rw::V3d ShinyDudeScreen;
    float ScaleX, ScaleY;
    float RecipZ;
    float Intensity;
    rw::Raster* frameBuffer;
    int32 ScreenWidth, ScreenHeight;
    int32 HalfScreenWidth, HalfScreenHeight;
    bool bCurrentZTest;

    frameBuffer = Scene.camera->frameBuffer;
    ScreenWidth = frameBuffer->width;
    ScreenHeight = frameBuffer->height;
    HalfScreenWidth = ScreenWidth / 2;
    HalfScreenHeight = ScreenHeight / 2;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    bCurrentZTest = true;

    for (Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity > 0 || aCoronas[Index].Intensity > 0))
        {
            CVector coronaCoords;
            if (aCoronas[Index].pEntityAttachedTo)
            {
                if (aCoronas[Index].pEntityAttachedTo->GetIsTypeVehicle() && ((CVehicle*)aCoronas[Index].pEntityAttachedTo)->GetVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    coronaCoords = ((CBike*)aCoronas[Index].pEntityAttachedTo)->m_LeanMatrix * aCoronas[Index].Coordinates;
                }
                else
                {
                    coronaCoords = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
            }
            else
            {
                coronaCoords = aCoronas[Index].Coordinates;
            }

            if (CSprite::CalcScreenCoors(coronaCoords, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
            {
                aCoronas[Index].OffScreen = false;

                if (ShinyDudeScreen.x < 0.0f || ShinyDudeScreen.y < 0.0f || ShinyDudeScreen.x > ScreenWidth || ShinyDudeScreen.y > ScreenHeight)
                {
                    aCoronas[Index].OffScreen = true;
                }

                if (aCoronas[Index].FadedIntensity > 0)
                {
                    if (ShinyDudeScreen.z < aCoronas[Index].Range)
                    {
                        RecipZ = 1.0f / ShinyDudeScreen.z;

                        if (ShinyDudeScreen.z < aCoronas[Index].Range * 0.5f)
                        {
                            Intensity = 1.0f;
                        }
                        else
                        {
                            Intensity = 1.0f - (ShinyDudeScreen.z - aCoronas[Index].Range * 0.5f) / (aCoronas[Index].Range * 0.5f);
                        }

                        Intensity16 = Intensity * aCoronas[Index].FadedIntensity;

                        switch (aCoronas[Index].LOSCheck)
                        {
                            case LOSCHECK_OFF:
                                if (!bCurrentZTest)
                                {
                                    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                                    bCurrentZTest = true;
                                }
                                break;
                            case LOSCHECK_ON:
                                if (bCurrentZTest)
                                {
                                    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
                                    bCurrentZTest = false;
                                }
                                break;
                        }

                        if (aCoronas[Index].pTex)
                        {
                            float FogEffect = CWeather::Foggyness * MIN(ShinyDudeScreen.z, 40.0f) / 40.0f + 1.0f;

                            if (aCoronas[Index].Identifier == SPECIALCORONA_SUNCORE)
                                ShinyDudeScreen.z = Scene.camera->farPlane * 0.95f;

                            // the los check state above is kept, so the sun's corona glows over the geometry in front of it as on ps2
                            rw::SetRenderStatePtr(rw::TEXTURERASTER, aCoronas[Index].pTex->raster);

                            CVector Coordinates = coronaCoords;
                            CVector PullBack = Coordinates - TheCamera.GetPosition();
                            PullBack.Normalise();
                            Coordinates -= PullBack * aCoronas[Index].PullTowardsCam;

                            if (CSprite::CalcScreenCoors(Coordinates, &ShinyDudeScreen, &ScaleX, &ScaleY, true, true))
                            {
                                float SizeY = aCoronas[Index].Size * ScaleY * FogEffect;
                                CSprite::RenderOneXLUSprite_Rotate_Aspect(ShinyDudeScreen.x, ShinyDudeScreen.y, ShinyDudeScreen.z, aCoronas[Index].Size * ScaleX, SizeY,
                                                                          aCoronas[Index].Red / FogEffect, aCoronas[Index].Green / FogEffect, aCoronas[Index].Blue / FogEffect,
                                                                          Intensity16, RecipZ, 20.0f * RecipZ, 255); // silentpatch: rotation as on ps2
                            }
                        }

                        if (aCoronas[Index].FlareType)
                        {
                            CFlareDefinition* pFlareDef;

                            switch (aCoronas[Index].FlareType)
                            {
                                case FLARETYPE_SUN:
                                    pFlareDef = SunFlareDef;
                                    break;
                                case FLARETYPE_HEADLIGHTS:
                                    pFlareDef = HeadLightsFlareDef;
                                    break;
                            }

                            rw::SetRenderState(rw::ZTESTENABLE, FALSE);
                            float Mult = aCoronas[Index].FadedIntensity * CGeneral::GetRandomNumberInRange(0.7f, 1.0f) / 65536.0f;
                            rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CORONATYPE_SHINYSTAR]->raster);

                            // optimisation: the line of sight is the same for every sprite of the flare, test it once
                            CColPoint colPoint;
                            CEntity* pHitEntity;
                            bool bFlareVisible =
                                !CWorld::ProcessLineOfSight(coronaCoords, TheCamera.GetPosition(), colPoint, pHitEntity, false, true, true, false, false, false, false, true);

                            while (pFlareDef->Sprite)
                            {
                                rw::RGBA TempCol;
                                TempCol.red = aCoronas[Index].Red * pFlareDef->RedMult * Mult;
                                TempCol.green = aCoronas[Index].Green * pFlareDef->GreenMult * Mult;
                                TempCol.blue = aCoronas[Index].Blue * pFlareDef->BlueMult * Mult;
                                TempCol.alpha = 255;

                                if (bFlareVisible)
                                {
                                    CSprite::RenderBufferedOneXLUSprite2D(pFlareDef->Position * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                                                          pFlareDef->Position * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                                                          SCREEN_SCALE_X(pFlareDef->Size * 4.0f), SCREEN_SCALE_Y(pFlareDef->Size * 4.0f), TempCol, 255, 255);
                                }

                                pFlareDef++;
                            }

                            rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                            bCurrentZTest = true;

                            if (aCoronas[Index].FlareType == FLARETYPE_HEADLIGHTS && CWeather::HeadLightsSpectrum != 0.0f && CGame::currArea == AREA_MAIN_MAP)
                            {
                                pFlareDef = HeadLightsFlareDef;
                                while (pFlareDef->Sprite)
                                {
                                    rw::RGBA TempCol;
                                    TempCol.red = CWeather::HeadLightsSpectrum * (aCoronas[Index].Red * pFlareDef->RedMult) / 256.0f;
                                    TempCol.green = 0;
                                    TempCol.blue = 0;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D((pFlareDef->Position + 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                                                          (pFlareDef->Position + 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                                                          SCREEN_SCALE_X(pFlareDef->Size), SCREEN_SCALE_Y(pFlareDef->Size), TempCol,
                                                                          (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    TempCol.red = 0;
                                    TempCol.green = 0;
                                    TempCol.blue = CWeather::HeadLightsSpectrum * (aCoronas[Index].Blue * pFlareDef->BlueMult) / 256.0f;
                                    TempCol.alpha = 255;

                                    CSprite::RenderBufferedOneXLUSprite2D((pFlareDef->Position - 0.05f) * (ShinyDudeScreen.x - HalfScreenWidth) + HalfScreenWidth,
                                                                          (pFlareDef->Position - 0.05f) * (ShinyDudeScreen.y - HalfScreenHeight) + HalfScreenHeight,
                                                                          SCREEN_SCALE_X(pFlareDef->Size), SCREEN_SCALE_Y(pFlareDef->Size), TempCol,
                                                                          (pFlareDef->IntensityMult * Intensity16) >> 8, 255);

                                    pFlareDef++;
                                }
                            }

                            // silentpatch: flush with the flare raster, the next corona changes it
                            CSprite::FlushSpriteBuffer();
                        }
                    }
                }
            }
            else
            {
                aCoronas[Index].OffScreen = true;
            }
        }
    }

    CSprite::FlushSpriteBuffer();
}

void CCoronas::RenderReflections()
{
    CRenderZone zone("CCoronas::RenderReflections");
    int16 ReflBrightness;
    rw::V3d ShinyDudeScreenR;
    float ScaleRX, ScaleRY;
    float HeightAboveRoad, Intensity;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    float RangeDist;

    // the ray traced reflections are drawn instead
    if (CWeather::WetRoads <= 0.0f || IsRtWetActive())
    {
        for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
        {
            aCoronas[Index].bHasValidHeightAboveGround = false;
        }
        return;
    }

    CSprite::InitSpriteBuffer();

    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CORONATYPE_REFLECTION]->raster);

    for (int32 Index = 0; Index < MAX_NUM_CORONAS; Index++)
    {
        if (aCoronas[Index].Identifier && (aCoronas[Index].FadedIntensity > 0 || aCoronas[Index].Intensity > 0))
        {
            if (aCoronas[Index].ReflectionType)
            {
                CVector Coordinates;
                if (aCoronas[Index].pEntityAttachedTo)
                {
                    Coordinates = aCoronas[Index].pEntityAttachedTo->GetMatrix() * aCoronas[Index].Coordinates;
                }
                else
                {
                    Coordinates = aCoronas[Index].Coordinates;
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    if (((CTimer::m_FrameCounter + Index) & 15) == 0)
                    {
                        if (CWorld::ProcessVerticalLine(Coordinates, CORONA_GROUND_TEST_DEPTH, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
                        {
                            aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        }
                    }
                }
                else
                {
                    if (CWorld::ProcessVerticalLine(Coordinates, CORONA_GROUND_TEST_DEPTH, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
                    {
                        aCoronas[Index].HeightAboveGround = Coordinates.z - TestColPoint.GetPosition().z;
                        aCoronas[Index].bHasValidHeightAboveGround = true;
                    }
                }

                if (aCoronas[Index].bHasValidHeightAboveGround)
                {
                    HeightAboveRoad = aCoronas[Index].HeightAboveGround;

                    if (HeightAboveRoad < CORONA_REFLECTION_MAX_HEIGHT)
                    {
                        if (TheCamera.GetPosition().z >= Coordinates.z - HeightAboveRoad)
                        {
                            CVector TempVec = Coordinates;
                            TempVec.z -= 2.0f * HeightAboveRoad;

                            if (CSprite::CalcScreenCoors(TempVec, &ShinyDudeScreenR, &ScaleRX, &ScaleRY, true, true))
                            {
                                RangeDist = MIN(CORONA_REFLECTION_MAX_RANGE, aCoronas[Index].Range * 0.75f);
                                if (ShinyDudeScreenR.z < RangeDist)
                                {
                                    if (ShinyDudeScreenR.z < RangeDist * 0.5f)
                                    {
                                        Intensity = 1.0f;
                                    }
                                    else
                                    {
                                        Intensity = 1.0f - (ShinyDudeScreenR.z - RangeDist * 0.5f) / (RangeDist * 0.5f);
                                        Intensity = MIN(1.0f, Intensity);
                                        Intensity = MAX(0.0f, Intensity);
                                    }

                                    Intensity *= CWeather::WetRoads;

                                    ReflBrightness = (Intensity * (CORONA_REFLECTION_MAX_HEIGHT - HeightAboveRoad) * CORONA_REFLECTION_BRIGHTNESS) / CORONA_REFLECTION_MAX_HEIGHT;

                                    // at the reflection's distance: the near z is 0 on d3d and vulkan, the sprite's depth divides by it and
                                    // it wasn't drawn
                                    CSprite::RenderBufferedOneXLUSprite(ShinyDudeScreenR.x, ShinyDudeScreenR.y, ShinyDudeScreenR.z, aCoronas[Index].Size * ScaleRX * 0.75f,
                                                                        aCoronas[Index].Size * 2.0f * ScaleRY, (aCoronas[Index].Red * ReflBrightness) >> 8,
                                                                        (aCoronas[Index].Green * ReflBrightness) >> 8, (aCoronas[Index].Blue * ReflBrightness) >> 8, 128,
                                                                        1.0f / Scene.camera->nearPlane, 255);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    CSprite::FlushSpriteBuffer();

    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
}

float FadeVectorLocation(CVector Location, float Range)
{
    float Dist = (TheCamera.GetPosition() - Location).Magnitude2D();

    if (Dist < Range + SUN_REFLECTION_FADE_DIST)
    {
        if (Dist <= Range)
            return 0.0f;

        return (Dist - Range) / SUN_REFLECTION_FADE_DIST;
    }

    return 1.0f;
}

void CCoronas::RenderSunReflection()
{
    CRenderZone zone("CCoronas::RenderSunReflection");
    if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.05f)
    {
        CVector CamFront, CamRight;
        float Distance, SideDistance;
        uint8 Red, Green, Blue;
        float Strength = (0.3f - ABS(CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z - 0.25f)) * 3.333f;
        int32 Segment;

        Strength *= 1.0f - CWeather::CloudCoverage;
        Strength *= 1.0f - CWeather::Foggyness;
        Strength *= 1.0f - CWeather::Wind;
        Strength *= CloudLayerSunVisibility();

        if (Strength > 0.0f)
        {
            Strength *= FadeVectorLocation(CVector(611.0f, 875.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-929.0f, 2364.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(-1034.0f, 2640.0f, 0.0f), 250.0f);
            Strength *= FadeVectorLocation(CVector(2372.0f, -1854.0f, 0.0f), 350.0f);
            Strength *= FadeVectorLocation(CVector(-1633.0f, 106.0f, 0.0f), 250.0f);

            Strength *= 0.25f;
            Red = Strength * (CTimeCycle::GetSunCoronaRed() + CTimeCycle::GetSunCoreRed());
            Green = Strength * (CTimeCycle::GetSunCoronaGreen() + CTimeCycle::GetSunCoreGreen());
            Blue = Strength * (CTimeCycle::GetSunCoronaBlue() + CTimeCycle::GetSunCoreBlue());

            CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            SunOffset *= SUN_REFLECTION_DIST;
            SunOffset += TheCamera.GetPosition();
            SunOffset.z = CWeather::Wind * 0.5f + 0.1f;

            CamFront = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
            CamFront.z = 0.0f;
            CamFront.Normalise();

            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 1;

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(Red, Green, Blue, 255);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(SunOffset.x + 30.0f * CamFront.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(SunOffset.y - 30.0f * CamFront.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(SunOffset.z);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(Red, Green, Blue, 255);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(SunOffset.x - 30.0f * CamFront.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(SunOffset.y + 30.0f * CamFront.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(SunOffset.z);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(Red, Green, Blue, 255);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(SunOffset.x + 60.0f * CamFront.x + 30.0f * CamFront.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(SunOffset.y + 60.0f * CamFront.y - 30.0f * CamFront.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(SunOffset.z);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(Red, Green, Blue, 255);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(SunOffset.x + 60.0f * CamFront.x - 30.0f * CamFront.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(SunOffset.y + 60.0f * CamFront.y + 30.0f * CamFront.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(SunOffset.z);

            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(0.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(1.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(1.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(1.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(0.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(0.5f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(1.0f);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(0.5f);

            TempBufferIndicesStored += 6;
            TempBufferVerticesStored += 4;

            for (Segment = 0; Segment < NUM_SUN_REFLECTION_SEGMENTS; Segment++)
            {
                Distance = 60 + 1440 * Segment / NUM_SUN_REFLECTION_SEGMENTS;
                SideDistance = 30 + 970 * Segment / NUM_SUN_REFLECTION_SEGMENTS;
                SideDistance += 10.0f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Segment * 900) & 2047) * (TWOPI / 2048.0f));

                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored - 1;

                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(SunOffset.x + Distance * CamFront.x + SideDistance * CamFront.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(SunOffset.y + Distance * CamFront.y - SideDistance * CamFront.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(SunOffset.z);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(SunOffset.x + Distance * CamFront.x - SideDistance * CamFront.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(SunOffset.y + Distance * CamFront.y + SideDistance * CamFront.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(SunOffset.z);

                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(0.0f);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(0.5f);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(1.0f);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(0.5f);
                TempBufferIndicesStored += 6;
                TempBufferVerticesStored += 2;
            }

            rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
            rw::SetRenderState(rw::ZTESTENABLE, TRUE);
            rw::SetRenderState(rw::FOGENABLE, FALSE);
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
            rw::SetRenderState(rw::VERTEXALPHA, TRUE);
            rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CORONATYPE_HEADLIGHTLINE]->raster);

            rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXUV);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                rw::im3d::End();
            }

            rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
            rw::SetRenderState(rw::ZTESTENABLE, TRUE);
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
            rw::SetRenderState(rw::FOGENABLE, FALSE);
            rw::SetRenderState(rw::VERTEXALPHA, FALSE);

            TempBufferIndicesStored = 0;
            TempBufferVerticesStored = 0;
        }
    }
}

void CCoronas::RegisterCorona(uintptr_t ID, CEntity* pAttachedToEntity, uint8 R, uint8 G, uint8 B, uint8 Intensity, const CVector& Coors, float Size, float Range, uint8 CoronaType,
                              uint8 FlareType, uint8 ReflType, uint8 LOSCheck, uint8 UsesTrails, float fNormalAngle, bool bNeonFade, float ArgPullTowardsCam,
                              bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow, bool bWhiteCore)
{
    RegisterCorona(ID, pAttachedToEntity, R, G, B, Intensity, Coors, Size, Range, gpCoronaTexture[CoronaType], FlareType, ReflType, LOSCheck, UsesTrails, fNormalAngle, bNeonFade,
                   ArgPullTowardsCam, bFullBrightAtStart, FadeSpeed, bOnlyFromBelow, bWhiteCore);
}

void CCoronas::RegisterCorona(uintptr_t ID, CEntity* pAttachedToEntity, uint8 R, uint8 G, uint8 B, uint8 Intensity, const CVector& Coors, float Size, float Range,
                              rw::Texture* pCoronaTex, uint8 FlareType, uint8 ReflType, uint8 LOSCheck, uint8 UsesTrails, float fNormalAngle, bool bNeonFade,
                              float ArgPullTowardsCam, bool bFullBrightAtStart, float FadeSpeed, bool bOnlyFromBelow, bool bWhiteCore)
{
    uint16 Index;
    CVector coronaPos;

    if (pAttachedToEntity)
        coronaPos = pAttachedToEntity->GetMatrix() * Coors;
    else
        coronaPos = Coors;

    if ((TheCamera.GetPosition().x - coronaPos.x) * (TheCamera.GetPosition().x - coronaPos.x) +
            (TheCamera.GetPosition().y - coronaPos.y) * (TheCamera.GetPosition().y - coronaPos.y) >
        Range * Range)
        return;

    if (bNeonFade)
    {
        float Dist = (TheCamera.GetPosition() - coronaPos).Magnitude();

        if (Dist < CORONA_NEON_FADE_NEAR_DIST)
            return;

        if (Dist < CORONA_NEON_FADE_FAR_DIST)
            Intensity = (Dist - CORONA_NEON_FADE_NEAR_DIST) / 15.0f * Intensity;
    }

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index == MAX_NUM_CORONAS)
    {
        if (Intensity == 0)
            return;

        Index = 0;
        while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier)
            Index++;

        if (Index == MAX_NUM_CORONAS)
            return;

        if (!bFullBrightAtStart)
            aCoronas[Index].FadedIntensity = 0;
        else
            aCoronas[Index].FadedIntensity = 255;
        aCoronas[Index].OffScreen = true;
        aCoronas[Index].JustCreated = true;
        aCoronas[Index].bHasValidHeightAboveGround = false;
        aCoronas[Index].Identifier = ID;
        NumCoronas++;
    }
    else
    {
        if (aCoronas[Index].FadedIntensity == 0 && Intensity == 0)
        {
            aCoronas[Index].Identifier = 0;
            NumCoronas--;
            return;
        }
    }

    aCoronas[Index].Red = R;
    aCoronas[Index].Green = G;
    aCoronas[Index].Blue = B;
    aCoronas[Index].Intensity = Intensity;
    aCoronas[Index].Coordinates = Coors;
    aCoronas[Index].Size = Size;
    aCoronas[Index].NormalAngle = fNormalAngle;
    aCoronas[Index].RegisteredThisFrame = true;
    aCoronas[Index].Range = Range;
    aCoronas[Index].pTex = pCoronaTex;
    aCoronas[Index].FlareType = FlareType;
    aCoronas[Index].ReflectionType = ReflType;
    aCoronas[Index].LOSCheck = LOSCheck;
    aCoronas[Index].NeonFade = bNeonFade;
    aCoronas[Index].PullTowardsCam = ArgPullTowardsCam;
    aCoronas[Index].FadeSpeed = FadeSpeed;
    aCoronas[Index].OnlyFromBelow = bOnlyFromBelow;
    aCoronas[Index].WhiteCore = bWhiteCore;

    if (pAttachedToEntity)
    {
        aCoronas[Index].bIsAttachedToEntity = true;
        aCoronas[Index].pEntityAttachedTo = pAttachedToEntity;
        REGISTER_REFERENCE(pAttachedToEntity, &aCoronas[Index].pEntityAttachedTo);
    }
    else
    {
        aCoronas[Index].bIsAttachedToEntity = false;
        aCoronas[Index].pEntityAttachedTo = NULL;
    }
}

void CCoronas::UpdateCoronaCoors(uintptr_t ID, const CVector& Coors, float Range, float fNormalAngle)
{
    uint16 Index;

    if ((TheCamera.GetPosition().x - Coors.x) * (TheCamera.GetPosition().x - Coors.x) + (TheCamera.GetPosition().y - Coors.y) * (TheCamera.GetPosition().y - Coors.y) >
        Range * Range)
        return;

    Index = 0;
    while (Index < MAX_NUM_CORONAS && aCoronas[Index].Identifier != ID)
        Index++;

    if (Index != MAX_NUM_CORONAS)
    {
        aCoronas[Index].Coordinates = Coors;
        aCoronas[Index].NormalAngle = fNormalAngle;
    }
}

void CCoronas::DoSunAndMoon()
{
    ZoneScopedN("CCoronas::DoSunAndMoon");
    float ScaleX, ScaleY;
    rw::V3d DudeOnScreen;

    CVector SunOffset = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    SunOffset *= MIN(CDraw::GetFarClipZ(), SUN_MAX_FARCLIP) * SUN_DIST_FARCLIP_MULT;
    SunOffset += TheCamera.GetPosition();

    if (CGame::CanSeeOutSideFromCurrArea())
    {
        if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > -0.1f)
        {
            // dimmed behind the volumetric clouds
            const uint8 SunAlpha = (uint8)(255.0f * CloudLayerSunVisibility());
            RegisterCorona(SPECIALCORONA_SUNCORE, NULL, CTimeCycle::GetSunCoreRed(), CTimeCycle::GetSunCoreGreen(), CTimeCycle::GetSunCoreBlue(), SunAlpha, SunOffset,
                           CTimeCycle::GetSunSize() * SUN_CORE_SIZE_MULT, SUN_CORONA_RANGE, CORONATYPE_SHINYSTAR, FLARETYPE_NONE, CORREFL_NONE, LOSCHECK_OFF, TRAIL_OFF, 0.0f,
                           false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);

            if (CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z > 0.0f && !CGame::currArea)
            {
                RegisterCorona(SPECIALCORONA_SUNCORONA, NULL, CTimeCycle::GetSunCoronaRed(), CTimeCycle::GetSunCoronaGreen(), CTimeCycle::GetSunCoronaBlue(), SunAlpha, SunOffset,
                               CTimeCycle::GetSunSize() * SUN_CORONA_SIZE_MULT, SUN_CORONA_RANGE, CORONATYPE_SHINYSTAR, FLARETYPE_SUN, CORREFL_NONE, LOSCHECK_ON, TRAIL_OFF, 0.0f,
                               false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }

        if (CSprite::CalcScreenCoors(SunOffset, &DudeOnScreen, &ScaleX, &ScaleY, true, true))
        {
            SunScreenX = DudeOnScreen.x;
            SunScreenY = DudeOnScreen.y;
        }
        else
        {
            SunScreenX = SunScreenY = SUN_SCREEN_OFFSCREEN;
        }
    }
}

void CEntity::ProcessLightsForEntity()
{
    int32 C;
    bool ApplyLight;
    bool ApplyOnVersion;
    bool ApplyOffVersion;
    bool UpdateCoors;
    // a directional light's corona is seen only from in front, what it lights doesn't depend on the camera
    bool bLightOn;
    float SizeMult;
    float TimeFade = GetDayNightBalance();
    float LightFade;

    if (m_nFlags.bRenderDamaged || !m_nFlags.bIsVisible)
        return;

    if (!GetIsTypeVehicle() && m_pMat && m_pMat->GetUp().z < 0.96f)
        return;
    if (GetIsTypeVehicle() && ((CVehicle*)this)->m_nPhysicalFlags.bRenderScorched)
        return;

    CBaseModelInfo* pBaseModel;

    pBaseModel = CModelInfo::GetModelInfo(GetModelIndex());

    for (C = 0; C < pBaseModel->GetNum2dEffects(); C++)
    {
        CVector Pos;
        C2dEffect* pEffect = pBaseModel->Get2dEffect(C);
        float ColourMult = 1.0f;

        static uint16 RandomSeedRandomiser[8] = {0, 27034, 43861, 52326, 64495, 38437, 21930, 39117};

        uint16 LocalRandomSeed = RandomSeed;
        LocalRandomSeed ^= RandomSeedRandomiser[C & 7];

        switch (pEffect->m_type)
        {
            case ET_LIGHT:

                TransformIntoWorldSpace(Pos, pEffect->m_posn);

                ApplyOnVersion = false;
                ApplyOffVersion = false;
                ApplyLight = false;
                UpdateCoors = false;
                LightFade = 1.0f;

                if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_DAY) != 0 && (pEffect->attr.l.m_flags & LIGHT_FLAG_AT_NIGHT) != 0)
                {
                    ApplyLight = true;
                }
                else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_DAY) != 0 && TimeFade < 1.0f)
                {
                    ApplyLight = true;
                    LightFade = 1.0f - TimeFade;
                }
                else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_AT_NIGHT) && TimeFade > 0.0f)
                {
                    ApplyLight = true;
                    LightFade = TimeFade;
                }

                if (pEffect->attr.l.m_flashiness == FL_RANDOM_OVERRIDE_IF_WET)
                {
                    if (CWeather::WetRoads > 0.5f)
                    {
                        ApplyLight = true;
                    }
                }

                if (ApplyLight)
                {
                    switch (pEffect->attr.l.m_flashiness)
                    {
                        case FL_CONSTANT:
                            ApplyOnVersion = true;
                            break;
                        case FL_RANDOM:
                        case FL_RANDOM_OVERRIDE_IF_WET:
                            if ((CTimer::GetTimeInMilliseconds() ^ LocalRandomSeed) & 0x60)
                            {
                                ApplyOnVersion = true;
                            }
                            else
                            {
                                ApplyOffVersion = true;
                            }

                            if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                                ApplyOnVersion = true;
                            break;
                        case FL_ONCE_SECOND:
                            if ((CTimer::GetTimeInMilliseconds() + C * 128) & 512)
                            {
                                ApplyOnVersion = true;
                            }
                            else
                            {
                                UpdateCoors = true;
                            }
                            break;
                        case FL_TWICE_SECOND:
                            if ((CTimer::GetTimeInMilliseconds() + C * 256) & 1024)
                            {
                                ApplyOnVersion = true;
                            }
                            else
                            {
                                UpdateCoors = true;
                            }
                            break;
                        case FL_FIVE_SECOND:
                            if ((CTimer::GetTimeInMilliseconds() + C * 512) & 2048)
                            {
                                ApplyOnVersion = true;
                            }
                            else
                            {
                                UpdateCoors = true;
                            }
                            break;
                        case FL_RANDOM_FLASHINESS:
                            if ((LocalRandomSeed & 0xff) <= 16)
                            {
                                if ((CTimer::GetTimeInMilliseconds() ^ (LocalRandomSeed << 3)) & 0x60)
                                {
                                    ApplyOnVersion = true;
                                }
                                else
                                {
                                    ApplyOffVersion = true;
                                }

                                if ((CTimer::GetTimeInMilliseconds() >> 11 ^ LocalRandomSeed) & 3)
                                    ApplyOnVersion = true;
                            }
                            else
                            {
                                ApplyOnVersion = true;
                            }
                            break;
                        case FL_OFF:
                            break;
                        case FL_RED_LIGHTS_FOR_BRIDGE:
                            if (GetIsTypeObject())
                            {
                                CObject* pObj = (CObject*)this;
                                if (pObj->m_nObjectFlags.bTrainNearby)
                                {
                                    if ((CTimer::GetTimeInMilliseconds() >> 10) & 1)
                                    {
                                        ApplyOnVersion = true;
                                    }

                                    if (C & 1)
                                    {
                                        ApplyOnVersion = !ApplyOnVersion;
                                    }
                                }
                            }
                            if (C >= 4)
                                ApplyOnVersion = false;
                            break;
                        case FL_ALARM:
                            break;
                        case FL_ON_WHEN_RAINING:
                            if (CWeather::Rain > 0.0001f)
                            {
                                ColourMult = CWeather::Rain;
                                ApplyOnVersion = true;
                            }
                            break;
                        case FL_CYCLE_1:
                        case FL_CYCLE_2:
                        case FL_CYCLE_3:
                            int32 TimeInCycle = CTimer::GetTimeInMilliseconds();
                            TimeInCycle += (pEffect->attr.l.m_flashiness - FL_CYCLE_1) * 3333;
                            TimeInCycle += GetPosition().x * 20.0f;
                            TimeInCycle += GetPosition().y * 10.0f;
                            TimeInCycle = TimeInCycle % 10000;
                            int32 Zone = TimeInCycle * 9 / 10000;
                            float ValueWithinZone = (TimeInCycle - Zone * 1111) / 1111.0f;
                            ApplyOnVersion = true;
                            switch (Zone)
                            {
                                case 0:
                                    ColourMult = ValueWithinZone;
                                    break;
                                case 1:
                                case 2:
                                    ColourMult = 1.0f;
                                    break;
                                case 3:
                                    ColourMult = 1.0f - ValueWithinZone;
                                    break;
                                default:
                                    ApplyOnVersion = false;
                                    break;
                            }
                            break;
                    }
                }

                bLightOn = ApplyOnVersion;
                if (ApplyOnVersion && (pEffect->attr.l.m_flags & LIGHT_FLAG_DIRECTIONAL))
                {
                    CVector Dir(pEffect->attr.l.m_lightDirX, pEffect->attr.l.m_lightDirY, pEffect->attr.l.m_lightDirZ);
                    CVector DirR = Multiply3x3(GetMatrix(), Dir);

                    if (DotProduct(TheCamera.GetPosition() - Pos, DirR) < 0.0f)
                    {
                        ApplyOnVersion = false;
                        UpdateCoors = true;
                    }
                }

                SizeMult = 1.0f;
                if (bLightOn)
                {
                    if (pEffect->attr.l.m_flags & LIGHT_FLAG_FLICKER)
                        ColourMult *= 1.0f - ((((CTimer::m_FrameCounter30 + LocalRandomSeed) * 2654435761u) >> 24) & 31) * 0.012f;

                    if (pEffect->attr.l.m_flags & LIGHT_FLAG_BLINK_FAST)
                    {
                        if ((CTimer::m_FrameCounter30 + LocalRandomSeed) & 3)
                            ColourMult = 0.0f;
                    }

                    if (pEffect->attr.l.m_flags & LIGHT_FLAG_BLINK_SLOW)
                    {
                        int32 F = (CTimer::m_FrameCounter30 + LocalRandomSeed) & 63;
                        switch (F)
                        {
                            case 0:
                                break;
                            case 1:
                                ColourMult *= 0.5f;
                                break;
                            default:
                                ColourMult = 0.0f;
                                break;
                        }
                    }

                    if (GetModelIndex() == MODEL_RCBARON)
                    {
                        ColourMult *= 1.9f;
                        SizeMult = 2.0f;
                    }

                    ColourMult *= CTimeCycle::GetSpriteBrightness();
                }

                if (ApplyOnVersion)
                {
                    CCoronas::RegisterCorona((uintptr_t)this + C, NULL, ColourMult * pEffect->attr.l.m_colour.red, ColourMult * pEffect->attr.l.m_colour.green,
                                             ColourMult * pEffect->attr.l.m_colour.blue, LightFade * 255.0f, Pos, SizeMult * pEffect->attr.l.m_coronaSize,
                                             pEffect->attr.l.m_lodDistance, pEffect->attr.l.m_pCoronaTex, pEffect->attr.l.m_lensFlareType, pEffect->attr.l.m_reflectionType,
                                             pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_LOS_CHECK, CCoronas::TRAIL_OFF, 0.0f,
                                             (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_NEON_FADE) != 0, 0.8f, false, CORONA_DEFAULT_FADE_SPEED,
                                             (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_ONLY_FROM_BELOW) != 0, (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_WHITE_CORE) != 0);
                }
                else if (ApplyOffVersion)
                {
                    CCoronas::RegisterCorona(
                        (uintptr_t)this + C, NULL, 0, 0, 0, 255, Pos, pEffect->attr.l.m_coronaSize, pEffect->attr.l.m_lodDistance, pEffect->attr.l.m_pCoronaTex,
                        pEffect->attr.l.m_lensFlareType, pEffect->attr.l.m_reflectionType, pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_LOS_CHECK, CCoronas::TRAIL_OFF, 0.0f,
                        (pEffect->attr.l.m_flags & LIGHT_FLAG_CORONA_NEON_FADE) != 0, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                }
                else if (UpdateCoors)
                {
                    CCoronas::UpdateCoronaCoors((uintptr_t)this + C, Pos, pEffect->attr.l.m_lodDistance, 0.0f);
                }

                {
                    bool bFogEffectDone = false;

                    if (pEffect->attr.l.m_size != 0.0f && bLightOn)
                    {
                        if (pEffect->attr.l.m_colour.red || pEffect->attr.l.m_colour.green || pEffect->attr.l.m_colour.blue)
                        {
                            float ColourMultL = LightFade * ColourMult / 256.0f;
                            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Pos, CVector(0.0f, 0.0f, 0.0f), pEffect->attr.l.m_size,
                                                   ColourMultL * pEffect->attr.l.m_colour.red, ColourMultL * pEffect->attr.l.m_colour.green,
                                                   ColourMultL * pEffect->attr.l.m_colour.blue, (pEffect->attr.l.m_flags >> LIGHT_FLAG_FOG_SHIFT) & LIGHT_FLAG_FOG_MASK, true,
                                                   NULL);
                            bFogEffectDone = true;
                        }
                        else
                        {
                            CPointLights::AddLight(CPointLights::PLTYPE_ANTILIGHT, Pos, CVector(0.0f, 0.0f, 0.0f), pEffect->attr.l.m_size, 0.0f, 0.0f, 0.0f,
                                                   CPointLights::FOGEFF_OFF, true, NULL);
                        }
                    }

                    if (!bFogEffectDone)
                    {
                        if (pEffect->attr.l.m_flags & LIGHT_FLAG_FOG_ALWAYS)
                        {
                            CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT_ALWAYS, Pos, CVector(0.0f, 0.0f, 0.0f), 0.0f, pEffect->attr.l.m_colour.red / 256.0f,
                                                   pEffect->attr.l.m_colour.green / 256.0f, pEffect->attr.l.m_colour.blue / 256.0f, CPointLights::FOGEFF_ALWAYS, true, NULL);
                        }
                        else if ((pEffect->attr.l.m_flags & LIGHT_FLAG_FOG_ON) && ApplyOnVersion && pEffect->attr.l.m_size == 0.0f)
                        {
                            CPointLights::AddLight(CPointLights::PLTYPE_ONLYFOGEFFECT, Pos, CVector(0.0f, 0.0f, 0.0f), 0.0f, pEffect->attr.l.m_colour.red / 256.0f,
                                                   pEffect->attr.l.m_colour.green / 256.0f, pEffect->attr.l.m_colour.blue / 256.0f, CPointLights::FOGEFF_ON, true, NULL);
                        }
                    }
                }

                // ray traced lights: a light with only a corona lights round it too, dimly, near the camera. not the
                // flickering or blinking ones, a light that changes each frame strobes
                if (AreRtLightsEnabled() && bLightOn && pEffect->attr.l.m_size == 0.0f && pEffect->attr.l.m_shadowSize == 0.0f && pEffect->attr.l.m_coronaSize > 0.0f &&
                    !(pEffect->attr.l.m_flags & (LIGHT_FLAG_FLICKER | LIGHT_FLAG_BLINK_FAST | LIGHT_FLAG_BLINK_SLOW)))
                {
                    float fDist = (Pos - TheCamera.GetPosition()).Magnitude();
                    if (fDist < RT_CORONA_LIGHT_DIST)
                    {
                        float fFade = MIN(1.0f, (RT_CORONA_LIGHT_DIST - fDist) / RT_CORONA_LIGHT_FADE);
                        float ColourMultL = LightFade * ColourMult * fFade * RT_CORONA_LIGHT_BRIGHTNESS / 256.0f;
                        if (ColourMultL > 0.0f && (pEffect->attr.l.m_colour.red || pEffect->attr.l.m_colour.green || pEffect->attr.l.m_colour.blue))
                        {
                            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Pos, CVector(0.0f, 0.0f, 0.0f), pEffect->attr.l.m_coronaSize * SizeMult * RT_CORONA_LIGHT_RANGE,
                                                   ColourMultL * pEffect->attr.l.m_colour.red, ColourMultL * pEffect->attr.l.m_colour.green,
                                                   ColourMultL * pEffect->attr.l.m_colour.blue, CPointLights::FOGEFF_OFF, true, NULL);
                        }
                    }
                }

                // ray traced lights light the ground themselves, a light with only a pool on the ground lights round it
                if (pEffect->attr.l.m_shadowSize != 0.0f && AreRtLightsEnabled())
                {
                    if (pEffect->attr.l.m_size == 0.0f && bLightOn)
                    {
                        float ColourMultL = LightFade * ColourMult * pEffect->attr.l.m_shadowAlpha / (256.0f * 256.0f);
                        if (ColourMultL > 0.0f && (pEffect->attr.l.m_colour.red || pEffect->attr.l.m_colour.green || pEffect->attr.l.m_colour.blue))
                        {
                            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Pos, CVector(0.0f, 0.0f, 0.0f), pEffect->attr.l.m_shadowSize * RT_POOL_LIGHT_RANGE,
                                                   ColourMultL * pEffect->attr.l.m_colour.red, ColourMultL * pEffect->attr.l.m_colour.green,
                                                   ColourMultL * pEffect->attr.l.m_colour.blue, CPointLights::FOGEFF_OFF, true, NULL);
                        }
                    }
                }
                else if (pEffect->attr.l.m_shadowSize != 0.0f)
                {
                    float ShadowDepth = SHADOW_DEFAULT_DEPTH;
                    if (pEffect->attr.l.m_shadowDepth)
                        ShadowDepth = pEffect->attr.l.m_shadowDepth;

                    if (bLightOn)
                    {
                        CShadows::StoreStaticShadow((uintptr_t)this + C, SHAD_TYPE_ADDITIVE, pEffect->attr.l.m_pShadowTex, &Pos, pEffect->attr.l.m_shadowSize, 0.0f, 0.0f,
                                                    -pEffect->attr.l.m_shadowSize, 128, pEffect->attr.l.m_colour.red * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f,
                                                    pEffect->attr.l.m_colour.green * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f,
                                                    pEffect->attr.l.m_colour.blue * (float)pEffect->attr.l.m_shadowAlpha * ColourMult / 256.0f, ShadowDepth, 1.0f,
                                                    STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
                    }
                    else if (ApplyOffVersion)
                    {
                        CShadows::StoreStaticShadow((uintptr_t)this + C, SHAD_TYPE_ADDITIVE, pEffect->attr.l.m_pShadowTex, &Pos, pEffect->attr.l.m_shadowSize, 0.0f, 0.0f,
                                                    -pEffect->attr.l.m_shadowSize, 0, 0, 0, 0, ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
                    }
                }
                break;

            case ET_SUNGLARE:
                if (CWeather::SunGlare >= 0.0f)
                {
                    TransformIntoWorldSpace(Pos, pEffect->m_posn);

                    CVector OutVec = Pos - GetPosition();
                    OutVec.Normalise();

                    CVector ToCamVector = TheCamera.GetPosition() - Pos;
                    float DistToPoint = ToCamVector.Magnitude();
                    ToCamVector *= (2.0f / DistToPoint);
                    OutVec += ToCamVector;
                    OutVec.Normalise();

                    float DotP = -DotProduct(OutVec, CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue]);
                    if (DotP > 0.0f)
                    {
                        DotP = CMaths::Sqrt(DotP);

                        DotP *= CWeather::SunGlare;

                        Pos += ToCamVector;
                        uint8 ColourR = DotP * (510 + CTimeCycle::GetSunCoreRed()) / 3.0f;
                        uint8 ColourG = DotP * (510 + CTimeCycle::GetSunCoreGreen()) / 3.0f;
                        uint8 ColourB = DotP * (510 + CTimeCycle::GetSunCoreBlue()) / 3.0f;

                        CCoronas::RegisterCorona((uintptr_t)this + C + 33, NULL, ColourR, ColourG, ColourB, 255, Pos, CWeather::SunGlare * 0.5f * CMaths::Sqrt(DistToPoint), 120.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                    }
                }
                break;
        }
    }
}
