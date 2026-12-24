#include "WaterCannon.h"

#include "../../../Collision/ColPoint.h"
#include "../../../Core/General.h"
#include "../../../Core/Maths/Maths.h"
#include "../../../Core/Timer.h"
#include "../../../ModelInfo/ModelIds.h"
#include "../../../Peds/Events/Events.h"
#include "../../../Peds/Input/Pad.h"
#include "../../../Peds/Ped.h"
#include "../../../Peds/PedIntelligence.h"
#include "../../../Peds/Player.h"
#include "../../../Peds/PlayerPed.h"
#include "../../../Vehicles/Automobile.h"
#include "../../../World/Camera/Camera.h"
#include "../../../World/Fire.h"
#include "../../../World/Pools.h"
#include "../../../World/World.h"
#include "../../RenderZone.h"
#include "Fx.h"
#include "FxSystem.h"
#include "FxUtils.h"

#include <tracy/Tracy.hpp>

CWaterCannon CWaterCannons::aCannons[NUM_WATERCANNONS];
static uint16 WaterCannonIndexList[NUM_WATERCANNON_QUADS * 6];
static rw::RWDEVICE::Im3DVertex WaterCannonVertices[NUM_WATERCANNON_QUADS * 4];

void CWaterCannon::Init()
{
    ID = 0;
    PointClosestToOrigin = 0;
    LastTimeElementStored = CTimer::GetTimeInMilliseconds();

    for (int16 i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        aPointsUsed[i] = false;
    }

    for (int32 i = 0; i < NUM_WATERCANNON_QUADS; i++)
    {
        int32 indexOff = i * 6;
        int32 vertexOff = i * 4;

        WaterCannonIndexList[indexOff + 0] = vertexOff + 0;
        WaterCannonIndexList[indexOff + 1] = vertexOff + 1;
        WaterCannonIndexList[indexOff + 2] = vertexOff + 2;
        WaterCannonIndexList[indexOff + 3] = vertexOff + 1;
        WaterCannonIndexList[indexOff + 4] = vertexOff + 3;
        WaterCannonIndexList[indexOff + 5] = vertexOff + 2;
    }

    m_AEWaterCannonAudioEntity.Initialise(this);
}

void CWaterCannon::Update_OncePerFrame(int16 StreamNumber)
{
    int16 i, Point;

    // the jet advances a point per 30 Hz tick, not per frame, so it is as long at any frame rate as at
    // 30 fps
    if (CTimer::GetTimeInMilliseconds() > LastTimeElementStored + WATERCANNON_POINT_INTERVAL && CTimer::GetTicks30())
    {
        PointClosestToOrigin = (PointClosestToOrigin + 1) % NUM_WATERCANNON_POINTS;
        aPointsUsed[PointClosestToOrigin] = false;
    }

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            aSpeed[i].z -= CTimer::ms_fTimeStep * WATERCANNON_GRAVITY;
            aPoints[i] += aSpeed[i] * CTimer::ms_fTimeStep;
        }
    }

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            gFireManager.ExtinguishPointWithWater(aPoints[i], WATERCANNON_EXTINGUISH_RADIUS, WATERCANNON_EXTINGUISH_STRENGTH);
        }
    }

    // 30 Hz ticks, to push at any frame rate as at 30 fps
    if (CTimer::GetTicks30() && ((CTimer::m_FrameCounter30 + StreamNumber) & WATERCANNON_PUSH_FRAME_MASK) == 0)
    {
        PushPeds();
    }

    for (Point = 0; Point < NUM_WATERCANNON_POINTS; Point++)
    {
        if (aPointsUsed[Point])
            return;
    }

    ID = 0;
    // render, which clears the splash each frame, skips a free cannon
    m_AEWaterCannonAudioEntity.ClearSplashInfo();
}

void CWaterCannon::Update_NewInput(CVector* pCoors, CVector* pSpeed)
{
    aPoints[PointClosestToOrigin] = *pCoors;
    aSpeed[PointClosestToOrigin] = *pSpeed;
    aPointsUsed[PointClosestToOrigin] = true;
}

void CWaterCannon::Render()
{
    int16 i, Index, NextIndex;
    float Wider, TextCo;
    bool bOffsetCalculated;
    CVector Offset[NUM_WATERCANNON_QUADS];

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
    rw::SetRenderState(rw::ALPHATESTREF, 0);

    TextCo = (CGeneral::GetRandomNumber() & 255) / 256.0f;

    Index = PointClosestToOrigin % NUM_WATERCANNON_POINTS;
    NextIndex = Index - 1;
    if (NextIndex < 0)
        NextIndex += NUM_WATERCANNON_POINTS;

    bOffsetCalculated = false;
    bool bFinished = false;

    m_AEWaterCannonAudioEntity.ClearSplashInfo();

    i = 0;
    while (i < NUM_WATERCANNON_POINTS - 1 && !bFinished)
    {
        if (aPointsUsed[Index] && aPointsUsed[NextIndex])
        {
            CVector Diff;
            Diff = aPoints[NextIndex] - aPoints[Index];
            if (Diff.MagnitudeSqr() < WATERCANNON_MAX_SEGMENT_LENGTH_SQR)
            {
                if (!bOffsetCalculated)
                {
                    float Length;

                    Diff = aPoints[NextIndex] - aPoints[Index];
                    Offset[0] = CrossProduct(Diff, TheCamera.GetMatrix().GetForward());
                    Length = Offset[0].Magnitude();
                    Offset[0] *= 0.05f / Length;
                    bOffsetCalculated = true;

                    Offset[1].x = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].y = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[1].Normalise();
                    Offset[1] *= 0.05f;

                    Offset[2].x = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].y = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    Offset[2].Normalise();
                    Offset[2] *= 0.05f;
                }

                Wider = i * i / 32.0f + 3.0f;

                int32 alpha = 64.0f - 64.0f * (i / 32.0f);

                for (int32 vtx = 0; vtx < NUM_WATERCANNON_QUADS * 4; vtx++)
                {
                    WaterCannonVertices[vtx].setColor(200, 200, 255, alpha);
                }

                for (int32 offId = 0; offId < NUM_WATERCANNON_QUADS; offId++)
                {
                    WaterCannonVertices[offId * 4 + 0].setX(aPoints[Index].x - Wider * Offset[offId].x);
                    WaterCannonVertices[offId * 4 + 0].setY(aPoints[Index].y - Wider * Offset[offId].y);
                    WaterCannonVertices[offId * 4 + 0].setZ(aPoints[Index].z - Wider * Offset[offId].z);
                    WaterCannonVertices[offId * 4 + 1].setX(aPoints[Index].x + Wider * Offset[offId].x);
                    WaterCannonVertices[offId * 4 + 1].setY(aPoints[Index].y + Wider * Offset[offId].y);
                    WaterCannonVertices[offId * 4 + 1].setZ(aPoints[Index].z + Wider * Offset[offId].z);
                    WaterCannonVertices[offId * 4 + 2].setX(aPoints[NextIndex].x - Wider * Offset[offId].x);
                    WaterCannonVertices[offId * 4 + 2].setY(aPoints[NextIndex].y - Wider * Offset[offId].y);
                    WaterCannonVertices[offId * 4 + 2].setZ(aPoints[NextIndex].z - Wider * Offset[offId].z);
                    WaterCannonVertices[offId * 4 + 3].setX(aPoints[NextIndex].x + Wider * Offset[offId].x);
                    WaterCannonVertices[offId * 4 + 3].setY(aPoints[NextIndex].y + Wider * Offset[offId].y);
                    WaterCannonVertices[offId * 4 + 3].setZ(aPoints[NextIndex].z + Wider * Offset[offId].z);
                }

                CColPoint testColPoint;
                CEntity* testEntity;
                if (CWorld::ProcessLineOfSight(aPoints[NextIndex], aPoints[Index], testColPoint, testEntity, true, true, false, false, false, false, false, false))
                {
                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.15f, 0.75f, 1.0f, 0.2f);

                    CVector vel = testColPoint.GetNormal() * 3.0f;
                    vel.x *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);
                    vel.y *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);
                    vel.z *= CGeneral::GetRandomNumberInRange(0.2f, 1.8f);

                    CVector vel2 = vel * 0.6f;

                    // the splashes are added once per 30 Hz tick, spread over a 30 fps frame, at any frame
                    // rate as at 30 fps (and no divide by a 0 ms frame)
                    for (int32 k = 0; k < 2 && CTimer::GetTicks30(); k++)
                    {
                        float timeSince = 1000.0f / 30.0f;
                        g_fx.m_fxSysWaterSplash->AddParticle(&testColPoint.GetPosition(), &vel, k / timeSince, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT,
                                                             false);
                        g_fx.m_fxSysSmoke2->AddParticle(&testColPoint.GetPosition(), &vel2, k / timeSince, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                    }

                    m_AEWaterCannonAudioEntity.SetSplashInfo(testColPoint.GetPosition(), vel.Magnitude());

                    bFinished = true;
                }

                rw::im3d::Transform(WaterCannonVertices, NUM_WATERCANNON_QUADS * 4, NULL, rw::im3d::VERTEXRGBA);
                {
                    rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, WaterCannonIndexList, NUM_WATERCANNON_QUADS * 6);
                    rw::im3d::End();
                }
            }
        }

        i++;

        Index = NextIndex;
        NextIndex = Index - 1;
        if (NextIndex < 0)
            NextIndex += NUM_WATERCANNON_POINTS;
    }

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
}

static TweakFloat WATER_CANNON_SPEED_FRACTION = 0.1f;
static TweakFloat WATER_CANNON_PUSH_FRACTION = 0.1f;

void CWaterCannon::PushPeds()
{
    int32 i, Point;
    float MinX = 10000.0f, MaxX = -10000.0f, MinY = 10000.0f, MaxY = -10000.0f, MinZ = 10000.0f, MaxZ = -10000.0f;
    float DistSqr;

    for (i = 0; i < NUM_WATERCANNON_POINTS; i++)
    {
        if (aPointsUsed[i])
        {
            MinX = MIN(MinX, aPoints[i].x);
            MaxX = MAX(MaxX, aPoints[i].x);
            MinY = MIN(MinY, aPoints[i].y);
            MaxY = MAX(MaxY, aPoints[i].y);
            MinZ = MIN(MinZ, aPoints[i].z);
            MaxZ = MAX(MaxZ, aPoints[i].z);
        }
    }

    CPedPool& PedPool = CPools::GetPedPool();
    CPed* pPed;

    i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed && pPed->GetUsesCollision())
        {
            if (pPed->GetPosition().x > MinX && pPed->GetPosition().x < MaxX && pPed->GetPosition().y > MinY && pPed->GetPosition().y < MaxY && pPed->GetPosition().z > MinZ &&
                pPed->GetPosition().z < MaxZ)
            {
                for (Point = 0; Point < NUM_WATERCANNON_POINTS; Point++)
                {
                    if (aPointsUsed[Point])
                    {
                        DistSqr = (aPoints[Point].x - pPed->GetPosition().x) * (aPoints[Point].x - pPed->GetPosition().x) +
                                  (aPoints[Point].y - pPed->GetPosition().y) * (aPoints[Point].y - pPed->GetPosition().y) +
                                  (aPoints[Point].z - pPed->GetPosition().z) * (aPoints[Point].z - pPed->GetPosition().z);

                        if (DistSqr < WATERCANNON_PUSH_DIST_SQR)
                        {
                            const CVector& vWaterSpeed = aSpeed[Point];
                            const CVector& vWaterPos = aPoints[Point];
                            CEventHitByWaterCannon event(vWaterPos, vWaterSpeed);
                            pPed->GetPedIntelligence()->AddEvent(event, false);

                            pPed->SetIsStanding(false);
                            pPed->SetWasStanding(false);

                            pPed->ApplyMoveForce(CVector(0.0f, 0.0f, CTimer::GetTimeStep()));

                            float fPush = WATER_CANNON_PUSH_FRACTION * (WATER_CANNON_SPEED_FRACTION * aSpeed[Point].x - pPed->m_vecMoveSpeed.x);
                            if (fPush * aSpeed[Point].x > 0.0f)
                                pPed->m_vecMoveSpeed.x += fPush;

                            fPush = WATER_CANNON_PUSH_FRACTION * (WATER_CANNON_SPEED_FRACTION * aSpeed[Point].y - pPed->m_vecMoveSpeed.y);
                            if (fPush * aSpeed[Point].y > 0.0f)
                                pPed->m_vecMoveSpeed.y += fPush;

                            rw::V3d pos = pPed->GetPosition();
                            rw::V3d vel1 = 0.3f * pPed->m_vecMoveSpeed;
                            rw::V3d vel2 = CVector(0.0f, 0.0f, 0.5f) + -0.3f * pPed->m_vecMoveSpeed;

                            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.6f, 0.75f, 0.0f, 0.2f);

                            g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel1, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                            g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel2, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);

                            Point = NUM_WATERCANNON_POINTS; // pushed once: stop
                        }
                    }
                }
            }
        }
    }
}

void CWaterCannons::Init()
{
    for (int16 i = 0; i < NUM_WATERCANNONS; i++)
    {
        aCannons[i].Init();
    }
}

void CWaterCannons::UpdateOne(uint32 ID, CVector* pCoors, CVector* pSpeed)
{
    int16 i = 0;

    while (i < NUM_WATERCANNONS && aCannons[i].ID != ID)
        i++;

    if (i < NUM_WATERCANNONS)
    {
        aCannons[i].Update_NewInput(pCoors, pSpeed);
        return;
    }

    i = 0;
    while (i < NUM_WATERCANNONS && aCannons[i].ID != 0)
        i++;

    if (i < NUM_WATERCANNONS)
    {
        aCannons[i].Init();
        aCannons[i].ID = ID;
        aCannons[i].Update_NewInput(pCoors, pSpeed);
    }
}

void CWaterCannons::Update()
{
    ZoneScopedN("CWaterCannons::Update");
    int16 i;
    for (i = 0; i < NUM_WATERCANNONS; i++)
    {
        aCannons[i].m_AEWaterCannonAudioEntity.Service();

        if (aCannons[i].ID)
        {
            aCannons[i].Update_OncePerFrame(i);
        }
    }
}

void CWaterCannons::Render()
{
    CRenderZone zone("CWaterCannons::Render");
    int16 i;
    for (i = 0; i < NUM_WATERCANNONS; i++)
    {
        if (aCannons[i].ID)
        {
            aCannons[i].Render();
        }
    }
}

static TweakFloat PLAYER_FIRETRUCK_ELEVATION_MAX = DEGTORAD(20.0f);
static TweakFloat PLAYER_FIRETRUCK_ELEVATION_MIN = DEGTORAD(-20.0f);
static TweakFloat PLAYER_FIRETRUCK_GUN_ELEVATION = DEGTORAD(15.0f);

static TweakFloat PLAYER_SWATVAN_ELEVATION_MAX = DEGTORAD(35.0f);
static TweakFloat PLAYER_SWATVAN_ELEVATION_MIN = DEGTORAD(-10.0f);
static TweakFloat PLAYER_SWATVAN_GUN_ELEVATION = DEGTORAD(22.0f);

static TweakFloat PLAYER_FIRETRUCK_ROTATE_RATE = 0.05f;
static TweakFloat PLAYER_FIRETRUCK_ELEVATE_RATE = 0.02f;

static TweakFloat FIRETRUCK_NOZZLE_LENGTH = 1.2f;
static TweakFloat SWATVAN_NOZZLE_LENGTH = 2.0f;

static TweakFloat FIRETRUCK_JET_SPEED = 0.5f;
static TweakFloat SWATVAN_JET_SPEED = 0.4f;

void CAutomobile::FireTruckControl(CFire* pFire)
{
    bool bFireWaterCannon = false;

    if (this == FindPlayerVehicle())
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
        {
            CVector vecForward = TheCamera.Cams[TheCamera.ActiveCam].Front;
            vecForward = Multiply3x3(vecForward, GetMatrix());

            float fDesGunOrientation = CMaths::ATan2(-vecForward.x, vecForward.y);
            float fDesGunElevation = CMaths::ATan2(vecForward.z, vecForward.Magnitude2D());

            fDesGunElevation += (GetModelIndex() == MODEL_SWATVAN ? PLAYER_SWATVAN_GUN_ELEVATION : PLAYER_FIRETRUCK_GUN_ELEVATION);

            if (fDesGunOrientation > GunOrientation + PI)
                fDesGunOrientation -= TWOPI;
            else if (fDesGunOrientation < GunOrientation - PI)
                fDesGunOrientation += TWOPI;

            float fMove = fDesGunOrientation - GunOrientation;
            float fMaxMove = CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ROTATE_RATE;
            if (fMove > fMaxMove)
                GunOrientation += fMaxMove;
            else if (fMove < -fMaxMove)
                GunOrientation -= fMaxMove;
            else
                GunOrientation = fDesGunOrientation;

            fMove = fDesGunElevation - GunElevation;
            fMaxMove = CTimer::GetTimeStep() * PLAYER_FIRETRUCK_ELEVATE_RATE;
            if (fMove > fMaxMove)
                GunElevation += fMaxMove;
            else if (fMove < -fMaxMove)
                GunElevation -= fMaxMove;
            else
                GunElevation = fDesGunElevation;
        }
        else
        {
            GunOrientation -= CPad::GetPad(0)->GetCarGunLeftRight() * CTimer::ms_fTimeStep * PLAYER_FIRETRUCK_ROTATE_RATE / PAD_STICK_RANGE;
            GunElevation += CPad::GetPad(0)->GetCarGunUpDown() * CTimer::ms_fTimeStep * PLAYER_FIRETRUCK_ELEVATE_RATE / PAD_STICK_RANGE;
        }

        if (GunOrientation < -PI)
            GunOrientation += TWOPI;
        else if (GunOrientation > PI)
            GunOrientation -= TWOPI;

        float fMin = PLAYER_FIRETRUCK_ELEVATION_MIN;
        float fMax = PLAYER_FIRETRUCK_ELEVATION_MAX;
        if (GetModelIndex() == MODEL_SWATVAN)
        {
            fMin = PLAYER_SWATVAN_ELEVATION_MIN;
            fMax = PLAYER_SWATVAN_ELEVATION_MAX;
        }

        if (GunElevation < fMin)
            GunElevation = fMin;
        else if (GunElevation > fMax)
            GunElevation = fMax;

        if (CPad::GetPad(0)->GetCarGunFired())
            bFireWaterCannon = true;
    }
    else
    {
        if (GetStatus() == STATUS_PHYSICS && pFire)
        {
            float fHeadingToFire = CMaths::ATan2(-(pFire->m_vLocation.x - GetPosition().x), pFire->m_vLocation.y - GetPosition().y);
            float fHeadingOfTruck = GetHeading();

            if (fHeadingToFire > fHeadingOfTruck + PI)
                fHeadingToFire -= TWOPI;
            else if (fHeadingToFire < fHeadingOfTruck - PI)
                fHeadingToFire += TWOPI;

            float fDesiredOrientation = fHeadingToFire - fHeadingOfTruck;

            if (fDesiredOrientation > GunOrientation + PI)
                fDesiredOrientation -= TWOPI;
            else if (fDesiredOrientation < GunOrientation - PI)
                fDesiredOrientation += TWOPI;

            float fDiff = fDesiredOrientation - GunOrientation;
            float fMaxChange = CTimer::GetTimeStep() * 0.01f;

            if (CMaths::Abs(fDiff) < fMaxChange)
                GunOrientation = fDesiredOrientation;
            else if (fDiff > 0.0f)
                GunOrientation += fMaxChange;
            else
                GunOrientation -= fMaxChange;

            GunElevation = CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * 6.28f / 4096.0f) * 0.15f + 0.0f;

            bFireWaterCannon = true;
        }
    }

    if (bFireWaterCannon)
    {
        CVector Offset, XFormed, Speed;

        if (m_aCarNodes[CAR_MISC_A])
        {
            XFormed = m_aCarNodes[CAR_MISC_A]->getLTM()->pos;
        }
        else
        {
            Offset = CVector(0.0f, 1.5f, 1.8f);
            XFormed = GetMatrix() * Offset;
        }

        Offset = CVector(-CMaths::Sin(GunOrientation) * CMaths::Cos(GunElevation), CMaths::Cos(GunOrientation) * CMaths::Cos(GunElevation), CMaths::Sin(GunElevation));
        Speed = Multiply3x3(GetMatrix(), Offset);

        if (m_aCarNodes[CAR_MISC_A])
        {
            if (GetModelIndex() == MODEL_SWATVAN)
                XFormed += SWATVAN_NOZZLE_LENGTH * Speed;
            else
                XFormed += FIRETRUCK_NOZZLE_LENGTH * Speed;

            Offset = XFormed - GetPosition();
            Offset = GetSpeed(Offset);
            XFormed += Offset * CTimer::GetTimeStep();
        }

        Speed.z += (CGeneral::GetRandomNumber() & 15) * 0.001f;
        Speed *= (GetModelIndex() == MODEL_SWATVAN ? SWATVAN_JET_SPEED : FIRETRUCK_JET_SPEED);

        CVector vehSpeed = m_vecMoveSpeed;
        vehSpeed.z *= 0.3f;
        Speed += vehSpeed;

        CWaterCannons::UpdateOne((uint32)(uintptr_t)this, &XFormed, &Speed);
    }
}
