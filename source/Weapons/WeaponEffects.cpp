#include "WeaponEffects.h"

#include "../App/Skeleton.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Scene/FrameView.h"
#include "../World/World.h"
#include "Weapon.h"
#include "WeaponInfo.h"

CWeaponEffects gCrossHair[NUM_CROSSHAIRS];
rw::Texture* gpCrossHairTex;
rw::Texture* gpCrossHairTexFlight[2];

CWeaponEffects::CWeaponEffects() {}

CWeaponEffects::~CWeaponEffects() {}

void CWeaponEffects::Init()
{
    for (int32 C = 0; C < NUM_CROSSHAIRS; C++)
    {
        gCrossHair[C].m_bRender = false;
        gCrossHair[C].m_vecTargetPos = CVector(0.0f, 0.0f, 0.0f);
        gCrossHair[C].m_red = 255;
        gCrossHair[C].m_green = 0;
        gCrossHair[C].m_blue = 0;
        gCrossHair[C].m_alpha = 127;
        gCrossHair[C].m_fScale = 1.0f;
        gCrossHair[C].m_fRotate = 0.0f;
        gCrossHair[C].clearTargetTimer = 0;
        gCrossHair[C].m_type = TARGET_STANDARD;
        gCrossHair[C].m_bLockedOn = 0.0f;
    }
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));
    gpCrossHairTex = rw::Texture::read("target256", "target256m");
    gpCrossHairTexFlight[0] = rw::Texture::read("lockon", "lockonA");
    gpCrossHairTexFlight[1] = rw::Texture::read("lockonFire", "lockonFireA");
    CTxdStore::PopCurrentTxd();
}

void CWeaponEffects::Shutdown()
{
    gpCrossHairTexFlight[1]->destroy();
    gpCrossHairTexFlight[1] = NULL;
    gpCrossHairTexFlight[0]->destroy();
    gpCrossHairTexFlight[0] = NULL;
    gpCrossHairTex->destroy();
    gpCrossHairTex = NULL;
}

bool CWeaponEffects::IsLockedOn(int32 Index)
{
    return gCrossHair[Index].m_bLockedOn;
}

void CWeaponEffects::MarkTarget(int32 Index, CVector vecTargetPos, uint8 red, uint8 green, uint8 blue, uint8 alpha, float fScale, uint8 type)
{
    gCrossHair[Index].m_bRender = true;
    gCrossHair[Index].m_vecTargetPos = vecTargetPos;
    gCrossHair[Index].m_red = red;
    gCrossHair[Index].m_green = green;
    gCrossHair[Index].m_blue = blue;
    gCrossHair[Index].m_alpha = alpha;
    gCrossHair[Index].m_fScale = fScale;
    gCrossHair[Index].clearTargetTimer = (uint32)-1;
    gCrossHair[Index].m_type = type;
}

void CWeaponEffects::ClearCrossHair(int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() + CROSSHAIR_CLEAR_TIME;
}

void CWeaponEffects::ClearCrossHairs()
{
    for (int32 C = 0; C < NUM_CROSSHAIRS; C++)
        gCrossHair[C].m_bRender = false;
}

void CWeaponEffects::ClearCrossHairImmediately(int32 Index)
{
    gCrossHair[Index].clearTargetTimer = CTimer::GetTimeInMilliseconds() - 100;
    gCrossHair[Index].m_bRender = false;
}

void CWeaponEffects::Render()
{
    CRenderZone zone("CWeaponEffects::Render");
    if (g_view.bWideScreen)
        return;

    rw::V3d ScreenCoords;
    CVector2D triPts[3], centre;
    float ScaleX, ScaleY;
    static uint32 TimeEntityFound;
    static float increment[2];
    static bool increFlag[2] = {true, true};

    for (int32 C = 0; C < NUM_CROSSHAIRS; C++)
    {
        if (gCrossHair[C].clearTargetTimer && gCrossHair[C].clearTargetTimer < g_view.time)
        {
            gCrossHair[C].m_bRender = false;
            gCrossHair[C].clearTargetTimer = 0;
            increment[C] = 0.0f;
        }
        if (gCrossHair[C].clearTargetTimer != (uint32)-1)
            increment[C] = 0.0f;
        if (!CWorld::Players[C].pPed)
            gCrossHair[C].m_bRender = false;
        if (gCrossHair[C].m_bRender)
        {
            if (gCrossHair[C].m_type == TARGET_FLIGHT)
            {
                CVector targetPos3d = gCrossHair[C].m_vecTargetPos;
                if (CSprite::CalcScreenCoors(targetPos3d, &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    float Mult = 20.0f / ScaleY;
                    if (Mult > 1.0f)
                    {
                        ScaleX *= Mult;
                        ScaleY *= Mult;
                    }
                    // silentpatch: sizes scaled to the resolution
                    float SizeMult = 1.8f;
                    rw::SetRenderState(rw::ZWRITEENABLE, false);
                    rw::SetRenderState(rw::ZTESTENABLE, false);
                    rw::SetRenderState(rw::VERTEXALPHA, true);
                    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
                    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCrossHairTexFlight[0]->raster);
                    int32 i;
                    float faBorderMult[2] = {0.95f, 1.05f};
                    for (i = 0; i < 2; i++)
                    {
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(ScreenCoords.x, ScreenCoords.y, ScreenCoords.z,
                                                                  SizeMult * SCREEN_SCALE_X(CMaths::Min(28.0f, ScaleX)) * faBorderMult[i],
                                                                  SizeMult * SCREEN_SCALE_Y(CMaths::Min(20.0f, ScaleY)) * faBorderMult[i], 0, 0, 0, 255, 0.01f, 0.0f, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(ScreenCoords.x, ScreenCoords.y, ScreenCoords.z, SizeMult * SCREEN_SCALE_X(CMaths::Min(28.0f, ScaleX)),
                                                              SizeMult * SCREEN_SCALE_Y(CMaths::Min(20.0f, ScaleY)), gCrossHair[C].m_red, gCrossHair[C].m_green,
                                                              gCrossHair[C].m_blue, 255, 0.01f, 0.0f, gCrossHair[C].m_alpha);

                    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCrossHairTexFlight[1]->raster);
                    static float newx, newy;
                    float rotate = (g_view.time % 1024) * (TWOPI / 1024.0f);
                    gCrossHair[C].m_fRadius -= rotate * 20.0f;
                    if (gCrossHair[C].m_fRadius < 0.0f)
                        gCrossHair[C].m_fRadius = 0.0f;
                    if (gCrossHair[C].m_fRadius == 0.0f)
                        gCrossHair[C].m_bLockedOn = 1.0f;
                    else
                        gCrossHair[C].m_bLockedOn = 0.0f;
                    newx = CMaths::Sin(rotate) * gCrossHair[C].m_fRadius;
                    newy = CMaths::Cos(rotate) * gCrossHair[C].m_fRadius;
                    SizeMult = 0.8f;
                    for (i = 0; i < 2; i++)
                    {
                        CSprite::RenderOneXLUSprite_Rotate_Aspect(ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z,
                                                                  SizeMult * SCREEN_SCALE_X(CMaths::Min(28.0f, ScaleX)) * faBorderMult[i],
                                                                  SizeMult * SCREEN_SCALE_Y(CMaths::Min(20.0f, ScaleY)) * faBorderMult[i], 0, 0, 0, 255, 0.01f, rotate, 255);
                    }
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(ScreenCoords.x - newx, ScreenCoords.y - newy, ScreenCoords.z, SizeMult * SCREEN_SCALE_X(CMaths::Min(28.0f, ScaleX)),
                                                              SizeMult * SCREEN_SCALE_Y(CMaths::Min(20.0f, ScaleY)), gCrossHair[C].m_red, gCrossHair[C].m_green,
                                                              gCrossHair[C].m_blue, gCrossHair[C].m_alpha, 0.01f, rotate, 255);
                }
                rw::SetRenderState(rw::ZWRITEENABLE, true);
                rw::SetRenderState(rw::ZTESTENABLE, true);
            }
            else
            {
                rw::SetRenderState(rw::ZWRITEENABLE, false);
                rw::SetRenderState(rw::ZTESTENABLE, false);
                rw::SetRenderState(rw::VERTEXALPHA, true);
                rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
                CSprite::CalcScreenCoors(gCrossHair[C].m_vecTargetPos, &ScreenCoords, &ScaleX, &ScaleY, false, false);
                if (!(ScreenCoords.x > RsGlobal.screenWidth || ScreenCoords.x < 0.0f || ScreenCoords.y > RsGlobal.screenHeight || ScreenCoords.y < 0.0f))
                {
                    gCrossHair[C].m_fScale = CMaths::Min(gCrossHair[C].m_fScale, 1.2f);
                    gCrossHair[C].m_fScale = CMaths::Max(gCrossHair[C].m_fScale, 0.3f);
                    // silentpatch: sizes scaled to the screen height
                    const float fSizeScale = SCREEN_SCALE_Y(1.0f);
                    float fInnerRadius = gCrossHair[C].m_fScale * 5.0f * fSizeScale;
                    float fOuterRadius = gCrossHair[C].m_fScale * 25.0f * fSizeScale;
                    if (ScreenCoords.z < 2.5f)
                        ScreenCoords.z = 2.5f;
                    float fTargetSizeMult = CWorld::Players[C].pPed->GetWeaponRadiusOnScreen();
                    if (fTargetSizeMult > 0.0f)
                    {
                        static const float TARGET_AIM_RADIUS_MULT = 30.0f;
                        fInnerRadius = fTargetSizeMult * TARGET_AIM_RADIUS_MULT * fSizeScale;
                        fOuterRadius = fInnerRadius + gCrossHair[C].m_fScale * 20.0f * fSizeScale;
                    }
                    rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
                    rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
                    for (int32 i = 0; i < 3; i++)
                    {
                        triPts[0].x = -(fInnerRadius + increment[C]) * CMaths::Sin(DEGTORAD(i * 120.0f) + gCrossHair[C].m_fRotate);
                        triPts[0].y = -(fInnerRadius + increment[C]) * CMaths::Cos(DEGTORAD(i * 120.0f) + gCrossHair[C].m_fRotate);
                        triPts[1].x = -(fOuterRadius + increment[C]) * CMaths::Sin(DEGTORAD(i * 120.0f + 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[1].y = -(fOuterRadius + increment[C]) * CMaths::Cos(DEGTORAD(i * 120.0f + 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[2].x = -(fOuterRadius + increment[C]) * CMaths::Sin(DEGTORAD(i * 120.0f - 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[2].y = -(fOuterRadius + increment[C]) * CMaths::Cos(DEGTORAD(i * 120.0f - 15.0f) + gCrossHair[C].m_fRotate);
                        triPts[0].x += ScreenCoords.x;
                        triPts[0].y += ScreenCoords.y;
                        triPts[1].x += ScreenCoords.x;
                        triPts[1].y += ScreenCoords.y;
                        triPts[2].x += ScreenCoords.x;
                        triPts[2].y += ScreenCoords.y;
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y, triPts[2].x, triPts[2].y, ScreenCoords.z, 0, 0, 0, 255, 1.0f,
                                                             gCrossHair[C].m_alpha);
                        centre.x = (triPts[0].x + triPts[1].x + triPts[2].x) / 3.0f;
                        centre.y = (triPts[0].y + triPts[1].y + triPts[2].y) / 3.0f;
                        triPts[0].x = (triPts[0].x - centre.x) * 0.75f + centre.x;
                        triPts[0].y = (triPts[0].y - centre.y) * 0.75f + centre.y;
                        triPts[1].x = (triPts[1].x - centre.x) * 0.75f + centre.x;
                        triPts[1].y = (triPts[1].y - centre.y) * 0.75f + centre.y;
                        triPts[2].x = (triPts[2].x - centre.x) * 0.75f + centre.x;
                        triPts[2].y = (triPts[2].y - centre.y) * 0.75f + centre.y;
                        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
                        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
                        CSprite::RenderOneXLUSprite_Triangle(triPts[0].x, triPts[0].y, triPts[1].x, triPts[1].y, triPts[2].x, triPts[2].y, ScreenCoords.z, gCrossHair[C].m_red,
                                                             gCrossHair[C].m_green, gCrossHair[C].m_blue, 255, 1.0f, gCrossHair[C].m_alpha);
                    }
                    const float fRatio30 = CTimer::GetTimeStepRatio30();
                    if (gCrossHair[C].clearTargetTimer > 0 && gCrossHair[C].clearTargetTimer != (uint32)-1)
                    {
                        gCrossHair[C].m_fRotate += 0.75f * fRatio30;
                        increment[C] += 2.0f * fRatio30;
                        gCrossHair[C].m_fScale *= CMaths::Pow(0.9f, fRatio30);
                    }
                    else
                        gCrossHair[C].m_fRotate += 0.05f * fRatio30;
                    if (gCrossHair[C].m_fRotate > TWOPI)
                        gCrossHair[C].m_fRotate = 0.0f;
                    if (gCrossHair[C].clearTargetTimer == 0)
                    {
                        if (increFlag[C])
                        {
                            increment[C] += 2.0f * gCrossHair[C].m_fScale * fRatio30;
                            if (increment[C] > gCrossHair[C].m_fScale * 20.0f)
                                increFlag[C] = false;
                        }
                        else
                        {
                            increment[C] -= 2.0f * fRatio30;
                            if (increment[C] < 0.0f)
                                increFlag[C] = true;
                        }
                    }
                }
                rw::SetRenderState(rw::VERTEXALPHA, false);
                rw::SetRenderState(rw::ZWRITEENABLE, true);
                rw::SetRenderState(rw::ZTESTENABLE, true);
            }
        }
    }
}
