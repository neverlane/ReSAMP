#include "Fluff.h"

#include "../Collision/ColModel.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Network/NetGame.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/PointLights.h"
#include "../Vehicles/HandlingMgr.h"
#include "Camera/Camera.h"
#include "Entity/Entity.h"
#include "Entity/Physical.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Weather/Clock.h"
#include "Weather/TimeCycle.h"
#include "Weather/Weather.h"
#include "World.h"

#include <tracy/Tracy.hpp>

// nothing reads it
uint8 ScrollCharSet[295] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x00, 0x09, 0x1f, 0x12, 0x00,
                            0x18, 0x18, 0x00, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00, 0x18, 0x00, 0x00,
                            0x15, 0x04, 0x1f, 0x04, 0x15, 0x00, 0x04, 0x0e, 0x04, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x04, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                            0x00, 0x00, 0x00, 0x00, 0x00, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x01, 0x09, 0x1f, 0x01, 0x01, 0x03, 0x15, 0x15, 0x15, 0x09, 0x11, 0x11, 0x15, 0x15, 0x0a,
                            0x02, 0x06, 0x0a, 0x1f, 0x02, 0x1d, 0x15, 0x15, 0x15, 0x12, 0x0e, 0x15, 0x15, 0x15, 0x12, 0x18, 0x10, 0x13, 0x14, 0x18, 0x0a, 0x15, 0x15, 0x15, 0x0a,
                            0x08, 0x15, 0x15, 0x15, 0x0e, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x18, 0x18, 0x00, 0x03, 0x03, 0x04, 0x08, 0x1f, 0x08, 0x04, 0x00, 0x0a, 0x0a, 0x0a, 0x00,
                            0x04, 0x02, 0x1f, 0x02, 0x04, 0x10, 0x10, 0x15, 0x14, 0x1d, 0x00, 0x1c, 0x14, 0x1c, 0x00, 0x0f, 0x12, 0x12, 0x12, 0x0f, 0x1f, 0x15, 0x15, 0x15, 0x0a,
                            0x0e, 0x11, 0x11, 0x11, 0x0a, 0x1f, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x15, 0x15, 0x11, 0x11, 0x1f, 0x14, 0x14, 0x10, 0x10, 0x0e, 0x11, 0x15, 0x15, 0x06,
                            0x1f, 0x04, 0x04, 0x04, 0x1f, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x02, 0x01, 0x01, 0x01, 0x1e, 0x1f, 0x04, 0x0c, 0x12, 0x01, 0x1f, 0x01, 0x01, 0x01, 0x01,
                            0x1f, 0x08, 0x06, 0x08, 0x1f, 0x1f, 0x08, 0x04, 0x02, 0x1f, 0x0e, 0x11, 0x11, 0x11, 0x0e, 0x1f, 0x12, 0x12, 0x12, 0x0c, 0x0c, 0x12, 0x12, 0x13, 0x0d,
                            0x1f, 0x14, 0x14, 0x16, 0x09, 0x09, 0x15, 0x15, 0x15, 0x02, 0x10, 0x10, 0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x01, 0x1e, 0x1c, 0x02, 0x01, 0x02, 0x1c,
                            0x1e, 0x01, 0x06, 0x01, 0x1e, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x18, 0x04, 0x03, 0x04, 0x18, 0x11, 0x13, 0x15, 0x19, 0x11};

uint16 TrailIndices[NUM_PLANE_TRAIL_POINTS * 2] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16};

CEscalator CEscalators::aArray[NUM_ESCALATORS];
std::vector<CObject*> CEscalators::ms_stepsToRemove;
CPlaneTrail CPlaneTrails::aArray[NUM_PLANE_TRAILS];
bool deletingEscalator;

void CMovingThings::Init()
{
    CPlaneTrails::Init();
    CPointLights::Init();
    CEscalators::Init();
}

void CMovingThings::Shutdown()
{
    CEscalators::Shutdown();
}

void CMovingThings::Update()
{
    ZoneScopedN("CMovingThings::Update");
    CPlaneTrails::Update();
    CEscalators::Update();
}

void CMovingThings::Render_BeforeClouds()
{
    CRenderZone zone("CMovingThings::Render_BeforeClouds");
    CPlaneTrails::Render();
}

void CPlaneTrail::Init()
{
    int32 Point;

    for (Point = 0; Point < NUM_PLANE_TRAIL_POINTS; Point++)
        aTimeWhenAdded[Point] = 0;
}

void CPlaneTrail::Render(float WeatherAlpha)
{
    int32 Segment;
    int32 Alpha, Alpha2;
    uint32 Age;
    int32 PointsOnLine = 0;

    Alpha = WeatherAlpha * 110.0f;
    if (Alpha)
    {
        for (Segment = 0; Segment < NUM_PLANE_TRAIL_POINTS; Segment++)
        {
            Age = CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[Segment];
            if (Age > PLANE_TRAIL_POINT_LIFE)
                aTimeWhenAdded[Segment] = 0;
            else if (aTimeWhenAdded[Segment])
            {
                Alpha2 = Alpha * MIN(1.0f, (30000.0f - Age) / 10000.0f);
                TempVertexBuffer.m_3d[PointsOnLine].setColor(255, 255, 255, Alpha2);
                TempVertexBuffer.m_3d[PointsOnLine].setX(aPoints[Segment].x);
                TempVertexBuffer.m_3d[PointsOnLine].setY(aPoints[Segment].y);
                TempVertexBuffer.m_3d[PointsOnLine].setZ(aPoints[Segment].z);
                PointsOnLine++;
            }
        }

        if (PointsOnLine > 1)
        {
            rw::SetRenderState(rw::VERTEXALPHA, TRUE);
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
            rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

            rw::im3d::Transform(TempVertexBuffer.m_3d, PointsOnLine, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPELINELIST, TrailIndices, PointsOnLine * 2 - 2);
                rw::im3d::End();
            }
        }
    }
}

void CPlaneTrail::RegisterPoint(CVector Coors)
{
    bool bShifted = false;

    if (aTimeWhenAdded[0] && CTimer::GetTimeInMilliseconds() - aTimeWhenAdded[0] > PLANE_TRAIL_POINT_INTERVAL)
    {
        bShifted = true;
        for (int32 C = NUM_PLANE_TRAIL_POINTS - 1; C > 0; C--)
        {
            aPoints[C] = aPoints[C - 1];
            aTimeWhenAdded[C] = aTimeWhenAdded[C - 1];
        }
    }

    aPoints[0] = Coors;
    if (bShifted || aTimeWhenAdded[0] == 0)
        aTimeWhenAdded[0] = CTimer::GetTimeInMilliseconds();
}

void CPlaneTrails::Init()
{
    int32 Trail;
    for (Trail = 0; Trail < NUM_PLANE_TRAILS; Trail++)
        aArray[Trail].Init();
}

void CPlaneTrails::Render()
{
    int32 Trail;
    float WeatherAlpha;

    WeatherAlpha = MIN(1.0f - CWeather::CloudCoverage, 1.0f - CWeather::Foggyness);
    WeatherAlpha = MIN(WeatherAlpha, 1.0f - CWeather::Rain);
    WeatherAlpha =
        MIN(WeatherAlpha,
            MAX(MAX(CTimeCycle::m_CurrentColours.m_nSkyBottomRed, CTimeCycle::m_CurrentColours.m_nSkyBottomGreen), CTimeCycle::m_CurrentColours.m_nSkyBottomBlue) / 256.0f);

    if (WeatherAlpha > 0.0001f)
    {
        for (Trail = 0; Trail < NUM_PLANE_TRAILS; Trail++)
            aArray[Trail].Render(WeatherAlpha);
    }
}

void CPlaneTrails::RegisterPoint(CVector Coors, uint32 ID)
{
    aArray[ID].RegisterPoint(Coors);
}

void CPlaneTrails::Update()
{
    CVector Coors;

    Coors = CVector(2590.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    2200.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 550.0f);
    RegisterPoint(Coors, 0);
    if (CClock::ms_nGameClockHours > 22 || CClock::ms_nGameClockHours < 7)
    {
        if (CTimer::GetTimeInMilliseconds() & 0x200)
            CCoronas::RegisterCorona(101, NULL, 255, 0, 0, 255, Coors, 5.0f, 2000.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(101, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2000.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    -2600.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 500.0f);
    RegisterPoint(Coors, 1);
    if (CClock::ms_nGameClockHours > 21 || CClock::ms_nGameClockHours < 7)
    {
        if ((CTimer::GetTimeInMilliseconds() + 350) & 0x200)
            CCoronas::RegisterCorona(102, NULL, 255, 255, 128, 255, Coors, 5.0f, 2000.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(102, Coors, 2000.0f, 0.0f);
    }

    Coors = CVector(2100.0f * CMaths::Cos((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)),
                    1300.0f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 0x1ffff) * (TWOPI / 0x20000)), 600.0f);
    RegisterPoint(Coors, 2);
    if (CClock::ms_nGameClockHours > 20 || CClock::ms_nGameClockHours < 6)
    {
        if ((CTimer::GetTimeInMilliseconds() + 200) & 0x200)
            CCoronas::RegisterCorona(103, NULL, 255, 255, 255, 255, Coors, 5.0f, 2000.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        else
            CCoronas::UpdateCoronaCoors(103, Coors, 2000.0f, 0.0f);
    }
}

void CEscalators::Init()
{
    Shutdown();
    for (int32 C = 0; C < NUM_ESCALATORS; C++)
        aArray[C].SwitchOff();
}

void CEntity::RemoveEscalatorsForEntity()
{
    for (int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        if (CEscalators::aArray[C].bUsed && CEscalators::aArray[C].pOwnerEntity == this)
        {
            // silentpatch: the owner can go while the world's iterating its lists, the steps are removed on the next update
            CEscalators::aArray[C].SwitchOff(true);
            CEscalators::aArray[C].bUsed = false;
        }
    }
}

void CEscalators::RemoveDeferredSteps()
{
    for (CObject* pStep : ms_stepsToRemove)
    {
        CWorld::Remove(pStep);
        deletingEscalator = true;
        delete pStep;
        deletingEscalator = false;
    }
    ms_stepsToRemove.clear();
}

void CEscalators::Update()
{
    int32 C;

    RemoveDeferredSteps();

    for (C = 0; C < NUM_ESCALATORS; C++)
    {
        if (aArray[C].bUsed)
            aArray[C].Update();
    }
}

void CEscalators::Shutdown()
{
    RemoveDeferredSteps();
    for (int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        aArray[C].SwitchOff();
        aArray[C].bUsed = false;
    }
}

void CEscalators::AddOne(const CVector& Point1, const CVector& Point2, const CVector& Point3, const CVector& Point4, bool ArgGoingDown, CEntity* pOwner)
{
    for (int32 Slot = 0; Slot < NUM_ESCALATORS; Slot++)
    {
        if (!aArray[Slot].bUsed)
        {
            aArray[Slot].AddThisOne(Point1, Point2, Point3, Point4, ArgGoingDown, pOwner);
            return;
        }
    }
}

void CEscalator::AddThisOne(const CVector& ArgPoint1, const CVector& ArgPoint2, const CVector& ArgPoint3, const CVector& ArgPoint4, bool ArgGoingDown, CEntity* pOwner)
{
    float ZShift, LengthA, LengthB, LengthC;
    CVector Forward;

    bUsed = true;

    Point1 = ArgPoint1;
    Point2 = ArgPoint2;
    Point3 = ArgPoint3;
    Point4 = ArgPoint4;

    ZShift = CModelInfo::GetColModel(MODEL_ESC_STEP).GetBoundBoxMax().z;
    Point1.z -= ZShift;
    Point2.z -= ZShift;
    Point3.z -= ZShift;
    Point4.z -= ZShift;

    LengthA = (Point1 - Point2).Magnitude();
    LengthB = (Point2 - Point3).Magnitude();
    LengthC = (Point3 - Point4).Magnitude();

    NumNormalStepsNeeded = 1 + LengthB / ESCALATOR_STEP_LENGTH;
    NumBiggerStepsNeeded1 = 1 + (int32)(LengthA / ESCALATOR_BIG_STEP_LENGTH);
    NumBiggerStepsNeeded2 = 1 + (int32)(LengthC / ESCALATOR_BIG_STEP_LENGTH);

    Forward = ArgPoint1 - ArgPoint2;
    Forward.z = 0.0f;
    Forward.Normalise();

    StepMatrix.xz = 0.0f;
    StepMatrix.yz = 0.0f;
    StepMatrix.zz = 1.0f;

    StepMatrix.xy = Forward.x;
    StepMatrix.yy = Forward.y;
    StepMatrix.zy = 0.0f;

    StepMatrix.xx = Forward.y;
    StepMatrix.yx = -Forward.x;
    StepMatrix.zx = 0.0f;

    StepMatrix.tx = StepMatrix.ty = StepMatrix.tz = 0.0f;

    bGoingDown = ArgGoingDown;

    SpriteCenter = (Point1 + Point4) * 0.5f;
    SpriteSize = (Point1 - SpriteCenter).Magnitude();

    pOwnerEntity = pOwner;
    REGISTER_REFERENCE(pOwner, &pOwnerEntity);
}

void CEscalator::Update()
{
    int32 C;
    // sa-mp: steps spawn within 40 and go past 50 in a net game
    float ActivateDist = pNetGame ? 40.0f : ESCALATOR_ACTIVATE_DIST;
    float DeactivateDist = pNetGame ? 50.0f : ESCALATOR_DEACTIVATE_DIST;

    if (!bActive)
    {
        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() < SpriteSize + ActivateDist)
        {
            if (CPools::GetObjectPool().GetNoOfFreeSpaces() > NumBiggerStepsNeeded1 + NumNormalStepsNeeded + NumBiggerStepsNeeded2 + ESCALATOR_FREE_OBJECTS)
            {
                bActive = true;
                StepShift = 0.0f;
                for (C = 0; C < NumNormalStepsNeeded; C++)
                {
                    pSteps[C] = new CObject(MODEL_ESC_STEP, true);
                    if (pSteps[C])
                    {
                        pSteps[C]->SetPosition(Point2.x, Point2.y, Point2.z);
                        CWorld::Add(pSteps[C]);
                        pSteps[C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
                for (C = 0; C < NumBiggerStepsNeeded2 + NumBiggerStepsNeeded1; C++)
                {
                    pSteps[NumNormalStepsNeeded + C] = new CObject(MODEL_ESC_STEP8, true);
                    if (pSteps[NumNormalStepsNeeded + C])
                    {
                        pSteps[NumNormalStepsNeeded + C]->SetPosition(Point2.x, Point2.y, Point2.z);
                        CWorld::Add(pSteps[NumNormalStepsNeeded + C]);
                        pSteps[NumNormalStepsNeeded + C]->ObjectCreatedBy = GAME_OBJECT;
                    }
                }
            }
        }
    }

    if (bActive)
    {
        float StepShiftSpeed = ESCALATOR_STEP_SHIFT_SPEED;
        float StepShiftChange = CTimer::GetTimeStep() * StepShiftSpeed;

        if (bGoingDown)
        {
            float NewStepShift = StepShift - StepShiftChange + 1.0f;
            StepShift = NewStepShift - (int32)NewStepShift;
        }
        else
        {
            float NewStepShift = StepShift + StepShiftChange;
            StepShift = NewStepShift - (int32)NewStepShift;
        }

        for (C = 0; C < NumNormalStepsNeeded; C++)
        {
            CVector Coors, MoveSpeed;
            CVector Diff = Point3 - Point2;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[C])
            {
                Coors = Point3 - Diff * (((float)C - StepShift + 1.0f) * ESCALATOR_STEP_LENGTH);
                pSteps[C]->GetMatrix() = StepMatrix;
                pSteps[C]->GetMatrix().tx = Coors.x;
                pSteps[C]->GetMatrix().ty = Coors.y;
                pSteps[C]->GetMatrix().tz = Coors.z;
                pSteps[C]->SetMoveSpeed(MoveSpeed);
                pSteps[C]->UpdateRwMatrix();
                pSteps[C]->UpdateRwFrame();
                pSteps[C]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded1; C++)
        {
            CVector Coors, MoveSpeed;
            int32 StepC = NumNormalStepsNeeded + C;
            CVector Diff = Point2 - Point1;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point1 + Diff * ((C * 8 + 4) * ESCALATOR_STEP_LENGTH + StepShift * ESCALATOR_STEP_LENGTH);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        for (C = 0; C < NumBiggerStepsNeeded2; C++)
        {
            CVector Coors, MoveSpeed;
            int32 StepC = NumNormalStepsNeeded + NumBiggerStepsNeeded1 + C;
            CVector Diff = Point4 - Point3;
            Diff.Normalise();
            MoveSpeed = Diff * ESCALATOR_STEP_SPEED;
            if (bGoingDown)
                MoveSpeed = -MoveSpeed;

            if (pSteps[StepC])
            {
                Coors = Point3 + Diff * ((C * 8 + 4) * ESCALATOR_STEP_LENGTH + StepShift * ESCALATOR_STEP_LENGTH);
                pSteps[StepC]->GetMatrix() = StepMatrix;
                pSteps[StepC]->GetMatrix().tx = Coors.x;
                pSteps[StepC]->GetMatrix().ty = Coors.y;
                pSteps[StepC]->GetMatrix().tz = Coors.z;
                pSteps[StepC]->SetMoveSpeed(MoveSpeed);
                pSteps[StepC]->UpdateRwMatrix();
                pSteps[StepC]->UpdateRwFrame();
                pSteps[StepC]->RemoveAndAdd();
            }
        }

        if ((TheCamera.GetPosition() - SpriteCenter).Magnitude() > SpriteSize + DeactivateDist)
            SwitchOff();
    }
}

void CEscalator::SwitchOff(bool bDeferRemoval)
{
    if (bActive)
    {
        for (int32 C = 0; C < NumNormalStepsNeeded + NumBiggerStepsNeeded1 + NumBiggerStepsNeeded2; C++)
        {
            if (pSteps[C] && bDeferRemoval)
            {
                CEscalators::ms_stepsToRemove.push_back(pSteps[C]);
                pSteps[C] = NULL;
            }
            else if (pSteps[C])
            {
                CWorld::Remove(pSteps[C]);
                deletingEscalator = true;
                delete pSteps[C];
                deletingEscalator = false;
                pSteps[C] = NULL;
            }
        }
        bActive = false;
    }
}
