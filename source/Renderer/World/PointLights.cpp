#include "PointLights.h"

#include "../../Collision/ColPoint.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../RenderZone.h"
#include "../RwStuff/Lights.h"
#include "../RwStuff/Setup.h"
#include "../Sprite.h"
#include "Clouds.h"
#include "RtShadows.h"

CRegisteredPointLight CPointLights::aLights[NUM_POINTLIGHTS_RT];
CVector CPointLights::aCachedMapReads[NUM_CACHED_MAP_READS];
int32 CPointLights::NextCachedValue;
int32 CPointLights::NumLights;
float CPointLights::aCachedMapReadResults[NUM_CACHED_MAP_READS];

float FogSizes[8] = {1.3f, 2.0f, 1.7f, 2.0f, 1.4f, 2.1f, 1.5f, 2.3f};

void CPointLights::Init()
{
    int32 C;

    NextCachedValue = 0;

    for (C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        aCachedMapReads[C] = CVector(0.0f, 0.0f, 0.0f);
        aCachedMapReadResults[C] = 0.0f;
    }
}

void CPointLights::AddLight(uint8 Type, CVector Coors, CVector Dir, float Range, float Red, float Green, float Blue, uint8 FogEffect, bool bCastsShadowFromPlayerCarAndPed,
                            CEntity* pArgCastingEntity)
{
    float DiffX, DiffY, Distance, Mult;

    DiffX = Coors.x - TheCamera.GetPosition().x;
    if (DiffX < Range + POINTLIGHT_CAMERA_MARGIN && DiffX > -(Range + POINTLIGHT_CAMERA_MARGIN))
    {
        DiffY = Coors.y - TheCamera.GetPosition().y;
        if (DiffY < Range + POINTLIGHT_CAMERA_MARGIN && DiffY > -(Range + POINTLIGHT_CAMERA_MARGIN))
        {
            if (NumLights < (AreRtLightsEnabled() ? NUM_POINTLIGHTS_RT : NUM_POINTLIGHTS))
            {
                Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY + (Coors.z - TheCamera.GetPosition().z) * (Coors.z - TheCamera.GetPosition().z));
                if (Distance < Range + POINTLIGHT_CAMERA_MARGIN)
                {
                    aLights[NumLights].Type = Type;
                    aLights[NumLights].FogEffect = FogEffect;
                    aLights[NumLights].Coors = Coors;
                    aLights[NumLights].Dir = Dir;
                    aLights[NumLights].Range = Range;
                    aLights[NumLights].bCastsShadowFromPlayerCarAndPed = bCastsShadowFromPlayerCarAndPed;
                    aLights[NumLights].pCastingEntity = pArgCastingEntity;

                    if (Distance < 0.75f * (Range + POINTLIGHT_CAMERA_MARGIN))
                    {
                        aLights[NumLights].Red = Red;
                        aLights[NumLights].Green = Green;
                        aLights[NumLights].Blue = Blue;
                    }
                    else
                    {
                        Mult = 1.0f - (Distance / (Range + POINTLIGHT_CAMERA_MARGIN) - 0.75f) * 4.0f;
                        aLights[NumLights].Red = Mult * Red;
                        aLights[NumLights].Green = Mult * Green;
                        aLights[NumLights].Blue = Mult * Blue;
                    }
                    NumLights++;
                }
            }
        }
    }
}

// no MultNorm, the total takes a third of each colour, and the falloff is flat up to half the range
float CPointLights::GenerateLightsAffectingObject(const CVector* pCoors, float* pPointLightsTotal, CEntity* pEntity)
{
    float Range, DeltaX, DeltaY, DeltaZ, Distance, Multiplier;
    float LightMult, DistScaled, RDistance, DirX, DirY, DirZ, DotPr;
    int16 Light;

    LightMult = 1.0f;
    // ray traced lights light the peds and vehicles as all else, after they're drawn
    bool bRtLights = AreRtLightsEnabled();

    for (Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].Type != PLTYPE_ONLYFOGEFFECT_ALWAYS && aLights[Light].Type != PLTYPE_ONLYFOGEFFECT)
        {
            Range = aLights[Light].Range;
            DeltaX = aLights[Light].Coors.x - pCoors->x;
            if (DeltaX > -Range && DeltaX < Range)
            {
                DeltaY = aLights[Light].Coors.y - pCoors->y;
                if (DeltaY > -Range && DeltaY < Range)
                {
                    DeltaZ = aLights[Light].Coors.z - pCoors->z;
                    if (DeltaZ > -Range && DeltaZ < Range)
                    {
                        Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);
                        if (Distance < Range)
                        {
                            if (aLights[Light].Type == PLTYPE_ANTILIGHT)
                            {
                                LightMult = CMaths::MultNorm(LightMult, Distance / Range);
                            }
                            else
                            {
                                DistScaled = Distance / Range;
                                if (pPointLightsTotal)
                                {
                                    Multiplier = 1.0f - DistScaled;
                                    *pPointLightsTotal += Multiplier * aLights[Light].Red * (1.0f / 3.0f);
                                    *pPointLightsTotal += Multiplier * aLights[Light].Green * (1.0f / 3.0f);
                                    *pPointLightsTotal += Multiplier * aLights[Light].Blue * (1.0f / 3.0f);
                                }

                                if (DistScaled < 0.5f)
                                    Multiplier = 1.0f;
                                else
                                    Multiplier = 1.0f - (DistScaled - 0.5f) * 2.0f;

                                if (Distance != 0.0f)
                                {
                                    RDistance = 1.0f / Distance;
                                    DirX = CMaths::MultNorm(DeltaX, RDistance);
                                    DirY = CMaths::MultNorm(DeltaY, RDistance);
                                    DirZ = CMaths::MultNorm(DeltaZ, RDistance);

                                    if (aLights[Light].Type == PLTYPE_DIRECTIONAL && aLights[Light].pCastingEntity != pEntity)
                                    {
                                        DotPr = -(CMaths::MultNorm(DirX, aLights[Light].Dir.x) + CMaths::MultNorm(DirY, aLights[Light].Dir.y) +
                                                  CMaths::MultNorm(DirZ, aLights[Light].Dir.z));
                                        Multiplier = CMaths::MultNorm(Multiplier, CMaths::Max(0.0f, CMaths::MultNorm(DotPr - 0.5f, 2.0f)));
                                    }

                                    if (Multiplier > 0.0f && !bRtLights)
                                    {
                                        AddAnExtraDirectionalLight(Scene.world, DirX, DirY, DirZ, CMaths::MultNorm(aLights[Light].Red, Multiplier),
                                                                   CMaths::MultNorm(aLights[Light].Green, Multiplier), CMaths::MultNorm(aLights[Light].Blue, Multiplier));
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return LightMult;
}

void CPointLights::RemoveLightsAffectingObject()
{
    RemoveExtraDirectionalLights(Scene.world);
}

void CPointLights::RenderFogEffect()
{
    CRenderZone zone("CPointLights::RenderFogEffect");
    CVector EndPoint, ScreenCoors;
    float MinX, MaxX, MinY, MaxY;
    float RelX, RelY, RelZ, Dot, I, Dist;
    float LengthRelSqr, LengthSideSqr, LengthRel;
    float CamDist;
    float OurFoggyness;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    float EFFECTSIZERADIUS;

    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCloudTex[0]->raster);

    CSprite::InitSpriteBuffer();

    for (int32 Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].FogEffect == FOGEFF_ON || aLights[Light].FogEffect == FOGEFF_ALWAYS)
        {
            if (aLights[Light].FogEffect == FOGEFF_ON)
            {
                OurFoggyness = CWeather::Foggyness;
                EFFECTSIZERADIUS = POINTLIGHT_FOG_RADIUS;
            }
            else
            {
                OurFoggyness = POINTLIGHT_FOG_ALWAYS_FOGGYNESS;
                EFFECTSIZERADIUS = POINTLIGHT_FOG_ALWAYS_RADIUS;
            }

            if (OurFoggyness != 0.0f)
            {
                if (aLights[Light].Type == PLTYPE_DIRECTIONAL)
                {
                    EndPoint = aLights[Light].Coors + aLights[Light].Dir * POINTLIGHT_DIRECTIONAL_FOG_LENGTH;

                    if (EndPoint.x < aLights[Light].Coors.x)
                    {
                        MinX = EndPoint.x;
                        MaxX = aLights[Light].Coors.x;
                    }
                    else
                    {
                        MinX = aLights[Light].Coors.x;
                        MaxX = EndPoint.x;
                    }
                    if (EndPoint.y < aLights[Light].Coors.y)
                    {
                        MinY = EndPoint.y;
                        MaxY = aLights[Light].Coors.y;
                    }
                    else
                    {
                        MinY = aLights[Light].Coors.y;
                        MaxY = EndPoint.y;
                    }

                    MinX -= 5.0f;
                    MaxX += 5.0f;
                    MinY -= 5.0f;
                    MaxY += 5.0f;

                    for (int32 LoopX = (int16)MinX - (int16)MinX % POINTLIGHT_DIRECTIONAL_FOG_GRID; LoopX <= (int16)MaxX + POINTLIGHT_DIRECTIONAL_FOG_GRID;
                         LoopX += POINTLIGHT_DIRECTIONAL_FOG_GRID)
                    {
                        for (int32 LoopY = (int16)MinY - (int16)MinY % POINTLIGHT_DIRECTIONAL_FOG_GRID; LoopY <= (int16)MaxY + POINTLIGHT_DIRECTIONAL_FOG_GRID;
                             LoopY += POINTLIGHT_DIRECTIONAL_FOG_GRID)
                        {
                            int16 RandomKey = ((LoopX >> 2) ^ (LoopY >> 2)) & 15;
                            if (RandomKey & 1)
                            {
                                RandomKey >>= 1;

                                RelX = LoopX - aLights[Light].Coors.x;
                                RelY = LoopY - aLights[Light].Coors.y;
                                Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y;
                                if (Dot > 0.0f && Dot < POINTLIGHT_DIRECTIONAL_FOG_LENGTH && RelX * RelX + RelY * RelY - Dot * Dot < 25.0f)
                                {
                                    CVector WorldCoors(LoopX, LoopY, aLights[Light].Coors.z + 10.0f);
                                    if (CWorld::ProcessVerticalLine(WorldCoors, WorldCoors.z - POINTLIGHT_GROUND_TEST_DEPTH, TestColPoint, TestEntity, true, false, false, false,
                                                                    true, false, NULL))
                                    {
                                        WorldCoors.z = TestColPoint.GetPosition().z + 1.3f;

                                        RelX = LoopX - aLights[Light].Coors.x;
                                        RelY = LoopY - aLights[Light].Coors.y;
                                        RelZ = WorldCoors.z - aLights[Light].Coors.z;
                                        Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y + RelZ * aLights[Light].Dir.z;
                                        if (Dot > 0.0f && Dot < POINTLIGHT_DIRECTIONAL_FOG_LENGTH)
                                        {
                                            LengthRelSqr = RelX * RelX + RelY * RelY + RelZ * RelZ;
                                            LengthSideSqr = LengthRelSqr - Dot * Dot;

                                            if (LengthSideSqr < 25.0f)
                                            {
                                                LengthRel = CMaths::Sqrt(LengthRelSqr);
                                                I = Dot / LengthRel * OurFoggyness * 50.0f;
                                                I *= 1.0f - (Dot / POINTLIGHT_DIRECTIONAL_FOG_LENGTH) * (Dot / POINTLIGHT_DIRECTIONAL_FOG_LENGTH);
                                                I *= 1.0f - (CMaths::Sqrt(LengthSideSqr) / 5.0f) * (CMaths::Sqrt(LengthSideSqr) / 5.0f);

                                                float ScaleX, ScaleY;
                                                if (CSprite::CalcScreenCoors(CVector(LoopX, LoopY, WorldCoors.z), &ScreenCoors, &ScaleX, &ScaleY, true, true))
                                                {
                                                    const float RecipZ = 1.0f / ScreenCoors.z;
                                                    CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, FogSizes[RandomKey] * ScaleX,
                                                                                                      FogSizes[RandomKey] * ScaleY, I * aLights[Light].Red,
                                                                                                      I * aLights[Light].Green, I * aLights[Light].Blue, I, RecipZ,
                                                                                                      (CTimer::GetTimeInMilliseconds() & 8191) * (6.28 / 8192.0), 255);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                else if (aLights[Light].Type == PLTYPE_POINTLIGHT || aLights[Light].Type == PLTYPE_ONLYFOGEFFECT || aLights[Light].Type == PLTYPE_ONLYFOGEFFECT_ALWAYS)
                {
                    float ZVal;
                    if (ProcessVerticalLineUsingCache(aLights[Light].Coors, &ZVal))
                    {
                        MinX = aLights[Light].Coors.x - EFFECTSIZERADIUS;
                        MaxX = EFFECTSIZERADIUS + aLights[Light].Coors.x;
                        MinY = aLights[Light].Coors.y - EFFECTSIZERADIUS;
                        MaxY = EFFECTSIZERADIUS + aLights[Light].Coors.y;

                        for (int32 LoopX = (int16)MinX - (int16)MinX % POINTLIGHT_FOG_GRID; LoopX <= (int16)MaxX + POINTLIGHT_FOG_GRID; LoopX += POINTLIGHT_FOG_GRID)
                        {
                            for (int32 LoopY = (int16)MinY - (int16)MinY % POINTLIGHT_FOG_GRID; LoopY <= (int16)MaxY + POINTLIGHT_FOG_GRID; LoopY += POINTLIGHT_FOG_GRID)
                            {
                                int16 RandomKey = ((LoopX / POINTLIGHT_FOG_GRID) ^ (LoopY / POINTLIGHT_FOG_GRID)) & 15;
                                if (RandomKey & 1)
                                {
                                    RandomKey >>= 1;

                                    Dist = CMaths::Sqrt((LoopX - aLights[Light].Coors.x) * (LoopX - aLights[Light].Coors.x) +
                                                        (LoopY - aLights[Light].Coors.y) * (LoopY - aLights[Light].Coors.y));
                                    if (Dist < EFFECTSIZERADIUS)
                                    {
                                        CamDist = CMaths::Sqrt((LoopX - TheCamera.GetPosition().x) * (LoopX - TheCamera.GetPosition().x) +
                                                               (LoopY - TheCamera.GetPosition().y) * (LoopY - TheCamera.GetPosition().y));
                                        if (CamDist < POINTLIGHT_FOG_CAMERA_DIST)
                                        {
                                            if (CamDist < POINTLIGHT_FOG_FULL_CAMERA_DIST)
                                                I = 1.0f;
                                            else
                                                I = 1.0f - (CamDist - POINTLIGHT_FOG_FULL_CAMERA_DIST) / POINTLIGHT_FOG_FULL_CAMERA_DIST;

                                            I *= OurFoggyness * 37.0f * (1.0f - (Dist / EFFECTSIZERADIUS) * (Dist / EFFECTSIZERADIUS));

                                            float ScaleX, ScaleY;
                                            if (CSprite::CalcScreenCoors(CVector(LoopX, LoopY, ZVal + 1.6f), &ScreenCoors, &ScaleX, &ScaleY, true, true))
                                            {
                                                const float RecipZ = 1.0f / ScreenCoors.z;
                                                CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(
                                                    ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, FogSizes[RandomKey] * ScaleX, FogSizes[RandomKey] * ScaleY * 0.7f,
                                                    I * aLights[Light].Red, I * aLights[Light].Green, I * aLights[Light].Blue, I, RecipZ,
                                                    ((CTimer::GetTimeInMilliseconds() + RandomKey * 2300) & 32767) * (6.28 / 32768.0), 255);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    CSprite::FlushSpriteBuffer();
}

bool CPointLights::ProcessVerticalLineUsingCache(CVector Coors, float* pResult)
{
    for (int32 C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        if (aCachedMapReads[C] == Coors)
        {
            *pResult = aCachedMapReadResults[C];
            return true;
        }
    }

    CColPoint TestColPoint;
    CEntity* TestEntity;

    if (CWorld::ProcessVerticalLine(Coors, Coors.z - POINTLIGHT_GROUND_TEST_DEPTH, TestColPoint, TestEntity, true, false, false, false, true, false, NULL))
    {
        aCachedMapReads[NextCachedValue] = Coors;
        aCachedMapReadResults[NextCachedValue] = TestColPoint.GetPosition().z;
        NextCachedValue = (NextCachedValue + 1) % NUM_CACHED_MAP_READS;
        *pResult = TestColPoint.GetPosition().z;
        return true;
    }

    return false;
}
