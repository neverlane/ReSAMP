#include "Skidmarks.h"

#include "../../../Core/Timer.h"
#include "../../../World/Camera/Camera.h"
#include "../../Color.h"
#include "../../Pipes/CustomBuildingRenderer.h"
#include "../../RenderZone.h"
#include "../../RwStuff/TxdStore.h"
#include "../../Sprite.h"

#include <tracy/Tracy.hpp>

CActiveSkidmark CSkidmarks::aSkidmarks[NUM_SKIDMARKS];

rw::RGBA SKID_COLOR_DEFAULT = {0, 0, 0, 255};
rw::RGBA SKID_COLOR_SAND = {69, 69, 61, 255};
rw::RGBA SKID_COLOR_MUD = {45, 31, 4, 255};
rw::RGBA SKID_COLOR_BLOOD = {32, 0, 0, 255};

static rw::Texture* gpSkidTex;
static uint16 SkidmarkIndexList[NUM_SKIDMARK_POINTS * 6]; // two triangles per point

void CSkidmarks::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpSkidTex = rw::Texture::read("particleskid", NULL);

    CTxdStore::PopCurrentTxd();

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }

    for (int32 C = 0; C < NUM_SKIDMARK_POINTS; C++)
    {
        SkidmarkIndexList[C * 6 + 0] = C * 2;
        SkidmarkIndexList[C * 6 + 1] = C * 2 + 2;
        SkidmarkIndexList[C * 6 + 2] = C * 2 + 1;

        SkidmarkIndexList[C * 6 + 3] = C * 2 + 1;
        SkidmarkIndexList[C * 6 + 4] = C * 2 + 2;
        SkidmarkIndexList[C * 6 + 5] = C * 2 + 3;
    }
}

void CSkidmarks::Shutdown()
{
    gpSkidTex->destroy();
    gpSkidTex = NULL;
}

void CSkidmarks::Clear()
{
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Update()
{
    ZoneScopedN("CSkidmarks::Update");
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark* pSkidmark = &aSkidmarks[C];

        switch (aSkidmarks[C].Status)
        {
            case CActiveSkidmark::ACTIVE:
                if (!aSkidmarks[C].bUpdatedThisFrame)
                {
                    aSkidmarks[C].Status = CActiveSkidmark::INACTIVE;

                    if (aSkidmarks[C].NumPoints < SKIDMARK_SHORT_POINTS)
                    {
                        aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_FADE_TIME;
                        aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_REMOVE_TIME;
                    }
                    else if (pSkidmark->NumPoints < SKIDMARK_MEDIUM_POINTS)
                    {
                        aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_FADE_TIME;
                        aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_REMOVE_TIME;
                    }
                    else
                    {
                        aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                        aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                    }
                }
                break;
            case CActiveSkidmark::INACTIVE:
                if (CTimer::GetTimeInMilliseconds() > aSkidmarks[C].RemoveTime)
                {
                    aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
                }
                break;
        }

        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

// the cases are bloody, muddy, sandy, default; the alpha is stored back into the int16 Brightness before packing
void CSkidmarks::Render()
{
    CRenderZone zone("CSkidmarks::Render");
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, TRUE);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpSkidTex->raster);

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark* pSkidmark = &aSkidmarks[C];

        if (pSkidmark->Status != CActiveSkidmark::EMPTY && pSkidmark->NumPoints >= 1)
        {
            rw::RGBA skidColor = {0, 0, 0, 255};

            switch (pSkidmark->Type)
            {
                case SKIDMARKTYPE_BLOODY:
                    skidColor = SKID_COLOR_BLOOD;
                    break;
                case SKIDMARKTYPE_MUDDY:
                    skidColor = SKID_COLOR_MUD;
                    break;
                case SKIDMARKTYPE_SANDY:
                    skidColor = SKID_COLOR_SAND;
                    break;
                case SKIDMARKTYPE_DEFAULT:
                    skidColor = SKID_COLOR_DEFAULT;
                    break;
            }

            float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
            dayNightLightingMult = dayNightLightingMult * 0.6f + 0.4f;

            float colMult = dayNightLightingMult;

            skidColor.red = skidColor.red * colMult;
            skidColor.green = skidColor.green * colMult;
            skidColor.blue = skidColor.blue * colMult;

            int16 OverAllI;

            if (pSkidmark->Status == CActiveSkidmark::ACTIVE || CTimer::GetTimeInMilliseconds() < pSkidmark->FadeOutTime)
            {
                OverAllI = 255;
            }
            else
            {
                OverAllI = 255 * (pSkidmark->RemoveTime - CTimer::GetTimeInMilliseconds()) / (pSkidmark->RemoveTime - aSkidmarks[C].FadeOutTime);
            }

            const int32 numPoints = pSkidmark->NumPoints;

            for (int32 Point = 0; Point <= numPoints; Point++)
            {
                int16 Brightness = 128;

                if (Point == 0 || (Point == pSkidmark->NumPoints && pSkidmark->Status == CActiveSkidmark::INACTIVE))
                    Brightness = 0;

                Brightness = (Brightness * OverAllI) >> 8;

                rw::RWDEVICE::Im3DVertex* vert = &TempVertexBuffer.m_3d[Point * 2];

                vert->setColor(skidColor.red, skidColor.green, skidColor.blue, Brightness);
                vert->setX(pSkidmark->aPoints[Point].x + pSkidmark->SidesX[Point]);
                vert->setY(pSkidmark->aPoints[Point].y + pSkidmark->SidesY[Point]);
                vert->setZ(pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND);
                vert->setU(0.0f);
                vert->setV(Point * SKIDMARK_V_PER_POINT);

                // vert moves on to the second vertex
                vert = &TempVertexBuffer.m_3d[Point * 2 + 1];
                vert->setColor(skidColor.red, skidColor.green, skidColor.blue, Brightness);
                vert->setX(pSkidmark->aPoints[Point].x - pSkidmark->SidesX[Point]);
                vert->setY(pSkidmark->aPoints[Point].y - pSkidmark->SidesY[Point]);
                vert->setZ(pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND);
                vert->setU(1.0f);
                vert->setV(Point * SKIDMARK_V_PER_POINT);
            }

            rw::im3d::Transform(TempVertexBuffer.m_3d, pSkidmark->NumPoints * 2 + 2, NULL, rw::im3d::VERTEXUV);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, SkidmarkIndexList, pSkidmark->NumPoints * 6);
                rw::im3d::End();
            }
        }
    }

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
}

void CSkidmarks::RegisterOne(uint32 ID, const CVector& Coors, float CarFrontX, float CarFrontY, bool* pMuddy, bool* pBloody, float Width)
{
    eSkidmarkType type = SKIDMARKTYPE_DEFAULT;

    if (*pBloody)
        type = SKIDMARKTYPE_BLOODY;
    else if (*pMuddy)
        type = SKIDMARKTYPE_MUDDY;

    RegisterOne(ID, Coors, CarFrontX, CarFrontY, type, pBloody, Width);
}

void CSkidmarks::RegisterOne(uint32 ID, const CVector& Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type, bool* pBloody, float Width)
{
    int32 C;

    C = 0;
    while (C < NUM_SKIDMARKS && !(aSkidmarks[C].Status == CActiveSkidmark::ACTIVE && aSkidmarks[C].ID == ID))
        C++;

    if (C < NUM_SKIDMARKS)
    {
        CActiveSkidmark* pSkidmark = &aSkidmarks[C];

        if ((pSkidmark->Type == SKIDMARKTYPE_BLOODY) != *pBloody)
        {
            pSkidmark->Status = CActiveSkidmark::INACTIVE;
            pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
            pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
        }
        else
        {
            pSkidmark->bUpdatedThisFrame = true;

            if (CTimer::GetTimeInMilliseconds() - pSkidmark->LastPointStoredTime > SKIDMARK_POINT_INTERVAL)
            {
                pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();

                if (pSkidmark->NumPoints < NUM_SKIDMARK_POINTS - 1)
                {
                    pSkidmark->NumPoints++;
                    pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;

                    float SideX = pSkidmark->aPoints[pSkidmark->NumPoints].y - pSkidmark->aPoints[pSkidmark->NumPoints - 1].y;
                    float SideY = -pSkidmark->aPoints[pSkidmark->NumPoints].x + pSkidmark->aPoints[pSkidmark->NumPoints - 1].x;

                    float Length = CMaths::Sqrt(SideX * SideX + SideY * SideY);

                    if (Length <= 0.0f)
                    {
                        SideX = 1.0f;
                    }
                    else
                    {
                        SideX /= Length;
                        SideY /= Length;
                    }

                    Length = CMaths::Sqrt(CarFrontX * CarFrontX + CarFrontY * CarFrontY);

                    if (Length <= 0.0f)
                    {
                        CarFrontX = 1.0f;
                    }
                    else
                    {
                        CarFrontX /= Length;
                        CarFrontY /= Length;
                    }

                    float Dot = CMaths::Abs(SideX * CarFrontX + SideY * CarFrontY);
                    SideX *= (1.0f + Dot);
                    SideY *= (1.0f + Dot);

                    SideX *= Width;
                    SideY *= Width;

                    pSkidmark->SidesX[pSkidmark->NumPoints] = 0.5f * SideX;
                    pSkidmark->SidesY[pSkidmark->NumPoints] = 0.5f * SideY;

                    if (pSkidmark->NumPoints == 1)
                    {
                        pSkidmark->SidesX[0] = pSkidmark->SidesX[1];
                        pSkidmark->SidesY[0] = pSkidmark->SidesY[1];
                    }

                    if (pSkidmark->NumPoints > 8)
                        *pBloody = false;
                }
                else
                {
                    pSkidmark->Status = CActiveSkidmark::INACTIVE;
                    pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                    *pBloody = false;
                }
            }
            else
            {
                pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;
            }
        }
    }
    else
    {
        int32 C = 0;

        while (C < NUM_SKIDMARKS && aSkidmarks[C].Status != CActiveSkidmark::EMPTY)
        {
            C++;
        }

        if (C >= NUM_SKIDMARKS)
        {
            int32 Test, BestTest = -1;
            uint32 BestTime = 0xFFFFFFFF;

            for (Test = 0; Test < NUM_SKIDMARKS; Test++)
            {
                if (!aSkidmarks[Test].bUpdatedThisFrame)
                {
                    if (aSkidmarks[Test].LastPointStoredTime < BestTime)
                    {
                        CVector Center = (aSkidmarks[Test].aPoints[0] + aSkidmarks[Test].aPoints[aSkidmarks[Test].NumPoints]) * 0.5f;
                        float Radius = (aSkidmarks[Test].aPoints[0] - Center).Magnitude();

                        if (!TheCamera.IsSphereVisible(Center, Radius))
                        {
                            BestTime = aSkidmarks[Test].LastPointStoredTime;
                            BestTest = Test;
                        }
                    }
                }
            }

            if (BestTest >= 0)
                C = BestTest;
        }

        if (C < NUM_SKIDMARKS)
        {
            CActiveSkidmark* pSkidmark = &aSkidmarks[C];

            pSkidmark->Status = CActiveSkidmark::ACTIVE;
            pSkidmark->ID = ID;
            pSkidmark->aPoints[0] = Coors;
            pSkidmark->SidesX[0] = 0.0f;
            pSkidmark->SidesY[0] = 0.0f;
            pSkidmark->bUpdatedThisFrame = true;
            pSkidmark->NumPoints = 0;
            pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds() - 1000;

            if (*pBloody)
                pSkidmark->Type = SKIDMARKTYPE_BLOODY;
            else
                pSkidmark->Type = Type;
        }
        else
        {
            *pBloody = false;
        }
    }
}
