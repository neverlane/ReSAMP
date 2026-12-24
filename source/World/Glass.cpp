#include "Glass.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/Maths/CompressedFloat.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Templates/Pool.h"
#include "../Core/Timer.h"
#include "../Renderer/Color.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "Camera/Camera.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Sector.h"
#include "Weather/TimeCycle.h"
#include "World.h"

#include <tracy/Tracy.hpp>

uint32 CGlass::NumGlassEntities;
CEntity* CGlass::apEntitiesToBeRendered[NUM_GLASS_ENTITIES];
CFallingGlassPane CGlass::aGlassPanes[NUM_GLASS_PANES];

static float CoorsWithTriangle[NUM_GLASS_PANE_TRIANGLES * 6] = {
    0.0f, 0.0f, 0.0f, 1.0f, 0.4f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f, 0.5f, 0.0f, 0.0f, 0.4f,
    0.5f, 0.7f, 0.0f, 0.7f, 0.0f, 0.4f, 0.5f, 1.0f, 1.0f, 0.7f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
};

float CentersWithTriangle[NUM_GLASS_PANE_TRIANGLES * 2];

int32 TempBufferIndicesStoredHiLight;
int32 TempBufferVerticesStoredHiLight;
int32 TempBufferIndicesStoredShattered;
int32 TempBufferVerticesStoredShattered;
int32 TempBufferIndicesStoredReflection;
int32 TempBufferVerticesStoredReflection;

void CGlass::Init()
{
    int32 C;
    uint32 Segment;
    float CenterX, CenterY;

    for (C = 0; C < NUM_GLASS_PANES; C++)
    {
        aGlassPanes[C].Active = false;
    }

    for (Segment = 0; Segment < NUM_GLASS_PANE_TRIANGLES; Segment++)
    {
        CenterX = (CoorsWithTriangle[Segment * 6] + CoorsWithTriangle[Segment * 6 + 2] + CoorsWithTriangle[Segment * 6 + 4]) / 3.0f;
        CenterY = (CoorsWithTriangle[Segment * 6 + 1] + CoorsWithTriangle[Segment * 6 + 3] + CoorsWithTriangle[Segment * 6 + 5]) / 3.0f;

        CentersWithTriangle[Segment * 2] = CenterX;
        CentersWithTriangle[Segment * 2 + 1] = CenterY;
    }
}

void CFallingGlassPane::Update()
{
    const float SLOMO = 1.0f;
    const float WINDSCREENSLOMO = 0.35f;

    if (CTimer::GetTimeInMilliseconds() >= TimeOfActivation)
    {
        if (bWindScreen)
        {
            Matrix.GetTranslate().x += CTimer::GetTimeStep() * MoveSpeed.x * WINDSCREENSLOMO;
            Matrix.GetTranslate().y += CTimer::GetTimeStep() * MoveSpeed.y * WINDSCREENSLOMO;
            Matrix.GetTranslate().z += CTimer::GetTimeStep() * MoveSpeed.z * WINDSCREENSLOMO;
            MoveSpeed.z -= GLASS_WINDSCREEN_PANE_GRAVITY * CTimer::GetTimeStep();
        }
        else
        {
            Matrix.GetTranslate().x += CTimer::GetTimeStep() * MoveSpeed.x * SLOMO;
            Matrix.GetTranslate().y += CTimer::GetTimeStep() * MoveSpeed.y * SLOMO;
            Matrix.GetTranslate().z += CTimer::GetTimeStep() * MoveSpeed.z * SLOMO;
            MoveSpeed.z -= GLASS_PANE_GRAVITY * CTimer::GetTimeStep();
        }

        // the spin is scaled by the step, to turn at any frame rate as at 30 fps
        float SpinScale = CTimer::GetTimeStepRatio30();
        CVector vec = CrossProduct(Spin, Matrix.GetRight()) * SpinScale;
        Matrix.xx += vec.x;
        Matrix.yx += vec.y;
        Matrix.zx += vec.z;
        vec = CrossProduct(Spin, Matrix.GetForward()) * SpinScale;
        Matrix.xy += vec.x;
        Matrix.yy += vec.y;
        Matrix.zy += vec.z;
        vec = CrossProduct(Spin, Matrix.GetUp()) * SpinScale;
        Matrix.xz += vec.x;
        Matrix.yz += vec.y;
        Matrix.zz += vec.z;

        if (Matrix.GetTranslate().z < GroundZ)
        {
            Active = false;

            CVector vecTemp(Matrix.GetTranslate().x, Matrix.GetTranslate().y, GroundZ);
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT_GROUND, vecTemp);

            if (!bWindScreen)
            {
                rw::RGBA colGlass = {255, 255, 255, 32};
                float size;

                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
                size = CGeneral::GetRandomNumberInRange(0.02f, 0.06f);
                g_fx.AddGlass(vecTemp, colGlass, size, 1);
            }
        }
    }
}

CFallingGlassPane* CGlass::FindFreePane()
{
    for (int32 C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (!aGlassPanes[C].Active)
        {
            return &aGlassPanes[C];
        }
    }

    return NULL;
}

void CGlass::AskForObjectToBeRenderedInGlass(CEntity* pEntity)
{
    if (NumGlassEntities < NUM_GLASS_ENTITIES - 1)
    {
        apEntitiesToBeRendered[NumGlassEntities] = pEntity;
        NumGlassEntities++;
    }
}

uint8 CGlass::CalcAlphaWithNormal(CVector* pNormal)
{
    CVector LightDir;
    CVector CamForward;
    CVector LookDir;
    float DotProductToSun;
    float DotProductOnNormal;

    CamForward = TheCamera.m_cameraMatrix.GetForward();
    DotProductOnNormal = DotProduct(*pNormal, CamForward);
    LookDir = CamForward - *pNormal * (2.0f * DotProductOnNormal);
    LightDir = CVector(0.57f, 0.57f, -0.57f);
    DotProductToSun = DotProduct(LightDir, LookDir);

    return DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * DotProductToSun * 235.0f + 20.0f;
}

void CGlass::RenderHiLightPolys()
{
    if (TempBufferVerticesStoredHiLight)
    {
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, gpShadowExplosionTex->raster);

        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStoredHiLight, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStoredHiLight);
            rw::im3d::End();
        }

        TempBufferIndicesStoredHiLight = 0;
        TempBufferVerticesStoredHiLight = 0;
    }
}

void CGlass::RenderShatteredPolys()
{
    if (TempBufferVerticesStoredShattered != GLASS_SHATTERED_FIRST_VERTEX)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCrackedGlassTex->raster);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

        rw::im3d::Transform(&TempVertexBuffer.m_3d[GLASS_SHATTERED_FIRST_VERTEX], TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, &TempBufferRenderIndexList[GLASS_SHATTERED_FIRST_INDEX],
                                             TempBufferIndicesStoredShattered - GLASS_SHATTERED_FIRST_INDEX);
            rw::im3d::End();
        }

        TempBufferVerticesStoredShattered = GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferIndicesStoredShattered = GLASS_SHATTERED_FIRST_INDEX;
    }
}

void CGlass::RenderReflectionPolys()
{
    if (TempBufferVerticesStoredReflection != GLASS_REFLECTION_FIRST_VERTEX)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, gpShadowHeadLightsTex->raster);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

        rw::im3d::Transform(&TempVertexBuffer.m_3d[GLASS_REFLECTION_FIRST_VERTEX], TempBufferVerticesStoredReflection - GLASS_REFLECTION_FIRST_VERTEX, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, &TempBufferRenderIndexList[GLASS_REFLECTION_FIRST_INDEX],
                                             TempBufferIndicesStoredReflection - GLASS_REFLECTION_FIRST_INDEX);
            rw::im3d::End();
        }

        TempBufferVerticesStoredReflection = GLASS_REFLECTION_FIRST_VERTEX;
        TempBufferIndicesStoredReflection = GLASS_REFLECTION_FIRST_INDEX;
    }
}

void CGlass::WindowRespondsToSoftCollision(CEntity* pEntity, float ImpulsMagnitude)
{
    if (pEntity->GetUsesCollision())
    {
        if (ImpulsMagnitude > GLASS_SHATTER_SOFT_IMPULSE && !((CObject*)pEntity)->m_nObjectFlags.bGlassShattered)
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pEntity->GetPosition());

            ((CObject*)pEntity)->m_nObjectFlags.bGlassShattered = true;
        }
    }
}

void CGlass::Update()
{
    ZoneScopedN("CGlass::Update");
    int32 C;

    for (C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Update();
        }
    }
}

void CFallingGlassPane::Render()
{
    CVector Coors1, Coors2, Coors3;
    CVector Normal;
    uint8 Alpha;
    float AlphaMult, Dist;

    Dist = (TheCamera.GetPosition() - CVector(Matrix.tx, Matrix.ty, Matrix.tz)).Magnitude();

    Normal = Matrix.GetForward();
    Normal.Normalise();

    Alpha = CGlass::CalcAlphaWithNormal(&Normal);

    AlphaMult = MIN(500, MAX(0, (int32)CTimer::GetTimeInMilliseconds() - (int32)TimeOfActivation)) / 500.0f;

    Alpha = AlphaMult * Alpha;

    if (TempBufferIndicesStoredHiLight >= 2041 || TempBufferVerticesStoredHiLight >= 1020)
    {
        CGlass::RenderHiLightPolys();
    }

    if (bWindScreen)
    {
        Alpha = MAX(64, Alpha);
    }

    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setColor(Alpha, Alpha, Alpha, Alpha);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setColor(Alpha, Alpha, Alpha, Alpha);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setColor(Alpha, Alpha, Alpha, Alpha);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setU(0.5f);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setV(0.5f);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setU(0.5f);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setV(0.6f);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setU(0.6f);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setV(0.6f);

    Coors1 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 1] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors2 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 2] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 3] - CentersWithTriangle[TriangleType * 2 + 1]);
    Coors3 = Matrix * CVector(CoorsWithTriangle[TriangleType * 6 + 4] - CentersWithTriangle[TriangleType * 2], 0.0f,
                              CoorsWithTriangle[TriangleType * 6 + 5] - CentersWithTriangle[TriangleType * 2 + 1]);

    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setX(Coors1.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setY(Coors1.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight].setZ(Coors1.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setX(Coors2.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setY(Coors2.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 1].setZ(Coors2.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setX(Coors3.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setY(Coors3.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStoredHiLight + 2].setZ(Coors3.z);

    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 1] = TempBufferVerticesStoredHiLight + 1;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 2] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 3] = TempBufferVerticesStoredHiLight;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 4] = TempBufferVerticesStoredHiLight + 2;
    TempBufferRenderIndexList[TempBufferIndicesStoredHiLight + 5] = TempBufferVerticesStoredHiLight + 1;

    TempBufferIndicesStoredHiLight += 6;
    TempBufferVerticesStoredHiLight += 3;

    if (bShattered)
    {
        if (TempBufferIndicesStoredShattered >= 3065 || TempBufferVerticesStoredShattered >= 1532)
        {
            CGlass::RenderShatteredPolys();
        }

        Alpha = 140;

        if (Dist > 30.0f)
        {
            Alpha = (1.0f - (Dist - 30.0f) / 10.0f) * 140.0f;
        }

        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setColor(Alpha, Alpha, Alpha, Alpha);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setColor(Alpha, Alpha, Alpha, Alpha);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setColor(Alpha, Alpha, Alpha, Alpha);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setU(CoorsWithTriangle[TriangleType * 6] * ScaleShatteredTexture * 4.0f);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setV(CoorsWithTriangle[TriangleType * 6 + 1] * ScaleShatteredTexture * 4.0f);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setU(CoorsWithTriangle[TriangleType * 6 + 2] * ScaleShatteredTexture * 4.0f);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setV(CoorsWithTriangle[TriangleType * 6 + 3] * ScaleShatteredTexture * 4.0f);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setU(CoorsWithTriangle[TriangleType * 6 + 4] * ScaleShatteredTexture * 4.0f);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setV(CoorsWithTriangle[TriangleType * 6 + 5] * ScaleShatteredTexture * 4.0f);

        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setX(Coors1.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setY(Coors1.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered].setZ(Coors1.z);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setX(Coors2.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setY(Coors2.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 1].setZ(Coors2.z);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setX(Coors3.x);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setY(Coors3.y);
        TempVertexBuffer.m_3d[TempBufferVerticesStoredShattered + 2].setZ(Coors3.z);

        TempBufferRenderIndexList[TempBufferIndicesStoredShattered] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 1] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 1;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 2] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 3] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 4] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 2;
        TempBufferRenderIndexList[TempBufferIndicesStoredShattered + 5] = TempBufferVerticesStoredShattered - GLASS_SHATTERED_FIRST_VERTEX + 1;

        TempBufferIndicesStoredShattered += 6;
        TempBufferVerticesStoredShattered += 3;
    }
}

void CGlass::GeneratePanesForWindow(uint32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec, CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce,
                                    bool bShattered, bool bExplosion, int32 NumberMultiplier, bool bArgWindScreen)
{
    float UpLength, SideLength, OurGroundZ;
    float SideScale, UpScale;
    float UpAlongVector, SideAlongVector;
    uint32 UpRepetitions, SideRepetitions;
    uint32 UpIndex, SideIndex;
    uint32 Segment;
    CVector Temp, Temp2;
    CFallingGlassPane* pNewPane;
    bool bGround;

    UpLength = UpVec.Magnitude();
    SideLength = SideVec.Magnitude();

    UpRepetitions = MAX(1.0f, UpLength + 0.75f);
    SideRepetitions = MAX(1.0f, SideLength + 0.75f);

    UpRepetitions *= NumberMultiplier;
    SideRepetitions *= NumberMultiplier;

    UpRepetitions = MIN(GLASS_MAX_PANE_REPETITIONS, UpRepetitions);
    SideRepetitions = MIN(GLASS_MAX_PANE_REPETITIONS, SideRepetitions);

    if (bExplosion)
    {
        UpRepetitions = MIN(1, UpRepetitions);
        SideRepetitions = MIN(1, SideRepetitions);
    }

    UpScale = UpLength / UpRepetitions;
    SideScale = SideLength / SideRepetitions;

    OurGroundZ = CWorld::FindGroundZFor3DCoord(BaseCoors.x, BaseCoors.y, BaseCoors.z, &bGround, NULL);

    if (!bGround)
    {
        OurGroundZ = BaseCoors.z - 2.0f;
    }

    for (UpIndex = 0; UpIndex < UpRepetitions; UpIndex++)
    {
        for (SideIndex = 0; SideIndex < SideRepetitions; SideIndex++)
        {
            UpAlongVector = UpLength * UpIndex / UpRepetitions;
            SideAlongVector = SideIndex * SideLength / SideRepetitions;

            for (Segment = 0; Segment < NUM_GLASS_PANE_TRIANGLES; Segment++)
            {
                pNewPane = FindFreePane();

                if (pNewPane)
                {
                    pNewPane->TriangleType = Segment;

                    pNewPane->Matrix.xx = SideVec.x * SideScale / SideLength;
                    pNewPane->Matrix.yx = SideVec.y * SideScale / SideLength;
                    pNewPane->Matrix.zx = SideVec.z * SideScale / SideLength;

                    pNewPane->Matrix.xz = UpVec.x * UpScale / UpLength;
                    pNewPane->Matrix.yz = UpVec.y * UpScale / UpLength;
                    pNewPane->Matrix.zz = UpVec.z * UpScale / UpLength;

                    Temp = CrossProduct(pNewPane->Matrix.GetRight(), pNewPane->Matrix.GetUp());
                    Temp.Normalise();

                    pNewPane->Matrix.xy = Temp.x;
                    pNewPane->Matrix.yy = Temp.y;
                    pNewPane->Matrix.zy = Temp.z;

                    pNewPane->Matrix.tx = (UpVec.x / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                                          (SideVec.x / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) + BaseCoors.x;
                    pNewPane->Matrix.ty = (UpVec.y / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                                          (SideVec.y / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) + BaseCoors.y;
                    pNewPane->Matrix.tz = (UpVec.z / UpLength) * (UpAlongVector + UpScale * CentersWithTriangle[Segment * 2 + 1]) +
                                          (SideVec.z / SideLength) * (SideAlongVector + SideScale * CentersWithTriangle[Segment * 2]) + BaseCoors.z;

                    pNewPane->MoveSpeed = InitialSpeed + CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f, ((CGeneral::GetRandomNumber() & 127) - 64) * 0.0015f, 0.0f);

                    if (ExplodingForce != 0.0f)
                    {
                        Temp2 = pNewPane->Matrix.GetTranslate() - CollisionPoint;
                        Temp2.Normalise();
                        pNewPane->MoveSpeed += Temp2 * ExplodingForce;
                    }

                    pNewPane->Spin = CVector(((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f, ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f,
                                             ((CGeneral::GetRandomNumber() & 127) - 64) * 0.002f);

                    switch (TypeOfAccident)
                    {
                        case ALL_AT_ONCE:
                        case SMASH_CAR_WINDSCREEN:
                            pNewPane->TimeOfActivation = CTimer::GetTimeInMilliseconds();
                            break;

                        case SLOWLY_FROM_POINT:
                            pNewPane->TimeOfActivation =
                                CTimer::GetTimeInMilliseconds() + (pNewPane->Matrix.GetTranslate() - CollisionPoint).Magnitude() * GLASS_PANE_DELAY_PER_UNIT;
                            break;
                    }

                    pNewPane->GroundZ = OurGroundZ;
                    pNewPane->bShattered = bShattered;
                    pNewPane->ScaleShatteredTexture = UpLength / UpRepetitions;
                    pNewPane->bWindScreen = bArgWindScreen;
                    pNewPane->Active = true;
                }
            }
        }
    }
}

void CGlass::WindowRespondsToCollision(CEntity* pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed, CVector CollisionCoors, bool bExplosion)
{
    CVector aVec[4];
    CVector Coors1, Coors2, Coors3, Coors4;
    float MinZ, MaxZ;
    CObject* pObject = (CObject*)pEntity;

    if (pObject->m_nObjectFlags.bGlassBrokenAltogether)
    {
        return;
    }

    pObject->m_nObjectFlags.bGlassShattered = true;

    CColModel& colModel = CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData* pColData = colModel.GetCollisionData();

    if (pColData && pColData->m_nNoOfTriangles == 2)
    {
        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

        int32 OtherPoint = 1;
        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

        for (int32 C = 2; C <= 3; C++)
        {
            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

            if (Dist > OtherPointDist)
            {
                OtherPointDist = Dist;
                OtherPoint = C;
            }
        }

        CVector Base = pEntity->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
        CVector Point1 = pEntity->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

        if (ImpulsMagnitude > GLASS_BREAK_ALL_AT_ONCE_IMPULSE)
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(ALL_AT_ONCE, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base, OtherGuysSpeed, CollisionCoors, 0.1f,
                                   pObject->m_nObjectFlags.bGlassShattered, bExplosion, 1, false);
        }
        else
        {
            AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pEntity->GetPosition());

            GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base, OtherGuysSpeed, CollisionCoors, 0.1f,
                                   pObject->m_nObjectFlags.bGlassShattered, bExplosion, 1, false);
        }
    }

    pObject->m_nObjectFlags.bGlassBrokenAltogether = true;
    pEntity->m_nFlags.bUsesCollision = false;
    pEntity->m_nFlags.bIsVisible = false;
}

void CGlass::WasGlassHitByBullet(CEntity* pEntity, CVector CoorsOfImpact)
{
    if (IsObjectGlass(pEntity) && pEntity->GetUsesCollision())
    {
        if (!((CObject*)pEntity)->m_nObjectFlags.bGlassShattered)
        {
            ((CObject*)pEntity)->m_nObjectFlags.bGlassShattered = true;
        }
        else if ((CGeneral::GetRandomNumber() & 3) == 2)
        {
            WindowRespondsToCollision(pEntity, 0.0f, CVector(0.0f, 0.0f, 0.0f), CoorsOfImpact, false);
        }
    }
}

void CGlass::WindowRespondsToExplosion(CEntity* pEntity, CVector CoorsOfExplosion)
{
    CVector DeltaVector;
    float Distance;

    if (!pEntity->GetUsesCollision())
    {
        return;
    }

    DeltaVector = pEntity->GetPosition() - CoorsOfExplosion;
    Distance = DeltaVector.Magnitude();

    if (Distance < GLASS_EXPLOSION_BREAK_DIST)
    {
        DeltaVector *= 0.3f / Distance;
        WindowRespondsToCollision(pEntity, GLASS_EXPLOSION_BREAK_IMPULSE, DeltaVector, pEntity->GetPosition(), true);
    }
    else if (Distance < GLASS_EXPLOSION_SHATTER_DIST)
    {
        ((CObject*)pEntity)->m_nObjectFlags.bGlassShattered = true;
    }
}

void CGlass::CarWindscreenShatters(CVehicle* pVehicle, bool bExplosion)
{
    CVector Coors[6];
    CVector vecColNormal, vecUp, vecSide;
    float fUpDotProd[6];
    float fSideDotProd[6];

    CColModel& colModel = pVehicle->GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    if (pColData == NULL || pColData->m_nNoOfTriangles < 2)
    {
        return;
    }

    CColTriangle *pTri1 = NULL, *pTri2 = NULL;
    int16 nTriIndex1 = -1;

    for (int i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (g_surfaceInfos.IsGlass(pColData->m_pTriangleArray[i].m_nSurfaceType))
        {
            if (pTri1 == NULL)
            {
                pTri1 = &pColData->m_pTriangleArray[i];
                nTriIndex1 = i;
            }
            else
            {
                pTri2 = &pColData->m_pTriangleArray[i];
                break;
            }
        }
    }

    if (pTri2 == NULL)
    {
        return;
    }

    CCollision::CalculateTrianglePlanes(&colModel);

    if (pColData->m_pTrianglePlaneArray == NULL)
    {
        return;
    }

    pColData->m_pTrianglePlaneArray[nTriIndex1].GetNormal(vecColNormal);
    vecColNormal = Multiply3x3(pVehicle->GetMatrix(), vecColNormal);

    vecUp = CrossProduct(pVehicle->GetMatrix().GetRight(), vecColNormal);
    vecUp.Normalise();
    vecSide = CrossProduct(vecColNormal, pVehicle->GetMatrix().GetUp());
    vecSide.Normalise();

    DecompressTranslationVector(Coors[0], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex1]);
    DecompressTranslationVector(Coors[1], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex2]);
    DecompressTranslationVector(Coors[2], pColData->m_pTriCompressedVectorArray[pTri1->m_nIndex3]);
    DecompressTranslationVector(Coors[3], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex1]);
    DecompressTranslationVector(Coors[4], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex2]);
    DecompressTranslationVector(Coors[5], pColData->m_pTriCompressedVectorArray[pTri2->m_nIndex3]);

    Coors[0] = pVehicle->GetMatrix() * Coors[0];
    Coors[1] = pVehicle->GetMatrix() * Coors[1];
    Coors[2] = pVehicle->GetMatrix() * Coors[2];
    Coors[3] = pVehicle->GetMatrix() * Coors[3];
    Coors[4] = pVehicle->GetMatrix() * Coors[4];
    Coors[5] = pVehicle->GetMatrix() * Coors[5];

    fUpDotProd[0] = DotProduct(Coors[0], vecUp);
    fSideDotProd[0] = DotProduct(Coors[0], vecSide);
    fUpDotProd[1] = DotProduct(Coors[1], vecUp);
    fSideDotProd[1] = DotProduct(Coors[1], vecSide);
    fUpDotProd[2] = DotProduct(Coors[2], vecUp);
    fSideDotProd[2] = DotProduct(Coors[2], vecSide);
    fUpDotProd[3] = DotProduct(Coors[3], vecUp);
    fSideDotProd[3] = DotProduct(Coors[3], vecSide);
    fUpDotProd[4] = DotProduct(Coors[4], vecUp);
    fSideDotProd[4] = DotProduct(Coors[4], vecSide);
    fUpDotProd[5] = DotProduct(Coors[5], vecUp);
    fSideDotProd[5] = DotProduct(Coors[5], vecSide);

    float fMinDotProdTotal = fUpDotProd[0] + fSideDotProd[0];
    float fMaxUpDotProd = fUpDotProd[0];
    float fMaxSideDotProd = fSideDotProd[0];
    int16 nMinDotProdIndex = 0;

    for (int16 i = 1; i < 6; i++)
    {
        if (fUpDotProd[i] + fSideDotProd[i] < fMinDotProdTotal)
        {
            fMinDotProdTotal = fUpDotProd[i] + fSideDotProd[i];
            nMinDotProdIndex = i;
        }

        fMaxUpDotProd = MAX(fUpDotProd[i], fMaxUpDotProd);
        fMaxSideDotProd = MAX(fSideDotProd[i], fMaxSideDotProd);
    }

    fMaxUpDotProd -= fUpDotProd[nMinDotProdIndex];
    fMaxSideDotProd -= fSideDotProd[nMinDotProdIndex];

    AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pVehicle->GetPosition());

    GeneratePanesForWindow(SMASH_CAR_WINDSCREEN, Coors[nMinDotProdIndex], vecUp * fMaxUpDotProd, vecSide * fMaxSideDotProd, pVehicle->m_vecMoveSpeed,
                           Coors[nMinDotProdIndex] + vecUp * (fMaxUpDotProd * 0.5f) + vecSide * (fMaxSideDotProd * 0.5f), 0.1f, false, false, 2, true);
}

void CGlass::Render()
{
    CRenderZone zone("CGlass::Render");
    // the temporary buffers in three parts: the highlights from vertex 0 (index 0), the shattered panes from vertex
    // 1024 (index 2048) and the reflections from vertex 1536 (index 3072)
    TempBufferVerticesStoredHiLight = 0;
    TempBufferIndicesStoredHiLight = 0;
    TempBufferVerticesStoredShattered = GLASS_SHATTERED_FIRST_VERTEX;
    TempBufferIndicesStoredShattered = GLASS_SHATTERED_FIRST_INDEX;
    TempBufferVerticesStoredReflection = GLASS_REFLECTION_FIRST_VERTEX;
    TempBufferIndicesStoredReflection = GLASS_REFLECTION_FIRST_INDEX;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(
        rw::FOGCOLOR, RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed, CTimeCycle::m_CurrentColours.m_nSkyBottomGreen, CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);

    for (int32 C = 0; C < NUM_GLASS_PANES; C++)
    {
        if (aGlassPanes[C].Active)
        {
            aGlassPanes[C].Render();
        }
    }

    RenderHiLightPolys();
    RenderShatteredPolys();
    RenderReflectionPolys();

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
}

void CGlass::BreakGlassPhysically(CVector Coors, float Radius)
{
    static uint32 LastTimeGlassBroken;
    CObjectPool& ObjPool = CPools::GetObjectPool();
    CObject* pObject;
    int32 i = ObjPool.GetSize();
    bool bGlassHit;
    CColSphere Sphere;
    CVector RelCoors;

    if (CTimer::GetTimeInMilliseconds() < LastTimeGlassBroken + GLASS_BREAK_PHYSICALLY_INTERVAL && CTimer::GetTimeInMilliseconds() >= LastTimeGlassBroken)
    {
        return;
    }

    Sphere.m_fRadius = Radius;
    Sphere.m_data.m_nSurfaceType = Sphere.m_data.m_nPieceType = 0;

    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && IsObjectGlass(pObject) && pObject->GetUsesCollision())
        {
            CColModel& colModel = CModelInfo::GetColModel(pObject->GetModelIndex());
            CCollisionData* pColData = colModel.GetCollisionData();

            if (pColData && pColData->m_nNoOfTriangles >= 2)
            {
                bGlassHit = false;

                RelCoors = Coors - pObject->GetPosition();

                Sphere.m_vecCentre.x = DotProduct(RelCoors, pObject->GetMatrix().GetRight());
                Sphere.m_vecCentre.y = DotProduct(RelCoors, pObject->GetMatrix().GetForward());
                Sphere.m_vecCentre.z = DotProduct(RelCoors, pObject->GetMatrix().GetUp());

                CCollision::CalculateTrianglePlanes(&colModel);

                for (int32 C = 0; C < pColData->m_nNoOfTriangles; C++)
                {
                    if (CCollision::TestSphereTriangle(Sphere, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[C], pColData->m_pTrianglePlaneArray[C]))
                    {
                        bGlassHit = true;
                    }
                }

                if (bGlassHit)
                {
                    LastTimeGlassBroken = CTimer::GetTimeInMilliseconds();

                    if (pObject->m_nObjectFlags.bGlassShattered)
                    {
                        CVector Coors1, Coors2, Coors3, Coors4;
                        float MinZ, MaxZ;
                        CVector aVec[4];

                        DecompressTranslationVector(aVec[0], pColData->m_pTriCompressedVectorArray[0]);
                        DecompressTranslationVector(aVec[1], pColData->m_pTriCompressedVectorArray[1]);
                        DecompressTranslationVector(aVec[2], pColData->m_pTriCompressedVectorArray[2]);
                        DecompressTranslationVector(aVec[3], pColData->m_pTriCompressedVectorArray[3]);

                        MinZ = CMaths::Min(CMaths::Min(aVec[0].z, aVec[1].z), CMaths::Min(aVec[2].z, aVec[3].z));
                        MaxZ = CMaths::Max(CMaths::Max(aVec[0].z, aVec[1].z), CMaths::Max(aVec[2].z, aVec[3].z));

                        int32 OtherPoint = 1;
                        float OtherPointDist = (aVec[1] - aVec[0]).Magnitude2D();

                        for (int32 C = 2; C <= 3; C++)
                        {
                            float Dist = (aVec[C] - aVec[0]).Magnitude2D();

                            if (Dist > OtherPointDist)
                            {
                                OtherPointDist = Dist;
                                OtherPoint = C;
                            }
                        }

                        CVector Base = pObject->GetMatrix() * CVector(aVec[0].x, aVec[0].y, MinZ);
                        CVector Point1 = pObject->GetMatrix() * CVector(aVec[OtherPoint].x, aVec[OtherPoint].y, MinZ);

                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_FAST, pObject->GetPosition());

                        GeneratePanesForWindow(SLOWLY_FROM_POINT, Base, CVector(0.0f, 0.0f, MaxZ - MinZ), Point1 - Base, CVector(0.0f, 0.0f, 0.0f), Coors, 0.1f,
                                               pObject->m_nObjectFlags.bGlassShattered, false, 1, false);

                        pObject->m_nObjectFlags.bGlassBrokenAltogether = true;
                        pObject->m_nFlags.bUsesCollision = false;
                        pObject->m_nFlags.bIsVisible = false;
                    }
                    else
                    {
                        AudioEngine.ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT, pObject->GetPosition());

                        pObject->m_nObjectFlags.bGlassShattered = true;
                    }
                }
            }
        }
    }
}
