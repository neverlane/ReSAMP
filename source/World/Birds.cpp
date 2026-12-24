#include "Birds.h"

#include "../Collision/ColLine.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Timer.h"
#include "../Renderer/RenderZone.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Clouds.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "Camera/Camera.h"
#include "Game.h"
#include "Water/WaterLevel.h"
#include "Weather/Clock.h"
#include "Weather/Weather.h"
#include "World.h"

#include <tracy/Tracy.hpp>

CBird CBirds::aBirds[MAX_NUM_BIRDS];
int32 CBirds::NumberOfBirds;
bool CBirds::bHasBirdBeenShot;
CVector CBirds::BirdShotAt;

// each bird's offset from the flock's creation point, by its place in the flock
static float BirdOffsetInFlockX[MAX_NUM_BIRDS] = {0.0f, -1.0f, 2.0f, -3.0f, 1.0f, -2.0f};
static float BirdOffsetInFlockY[MAX_NUM_BIRDS] = {0.0f, -1.0f, -2.0f, 1.0f, 1.0f, -2.0f};
static float BirdOffsetInFlockZ[MAX_NUM_BIRDS] = {0.0f, 0.5f, 1.0f, 0.7f, 2.0f, 1.2f};

void CBirds::Init()
{
    int32 C;

    for (C = 0; C < MAX_NUM_BIRDS; C++)
        aBirds[C].bActive = false;

    NumberOfBirds = 0;
    bHasBirdBeenShot = false;
}

void CBirds::CreateNumberOfBirds(CVector CreationCoors, CVector TargetCoors, int32 NumBirdsToBeCreated, int32 Type, bool bLineTest)
{
    int32 FreeSlot;
    float Range;

    switch (Type)
    {
        case SEAGULL:
            Range = BIRD_RANGE_SEAGULL;
            break;
        case VULTURE:
            Range = BIRD_RANGE_VULTURE;
            break;
        default:
            Range = BIRD_RANGE_PIGEON;
            break;
    }

    for (int32 NumBird = 0; NumBird < NumBirdsToBeCreated; NumBird++)
    {
        FreeSlot = 0;
        while (FreeSlot < MAX_NUM_BIRDS && aBirds[FreeSlot].bActive)
            FreeSlot++;

        if (FreeSlot < MAX_NUM_BIRDS)
        {
            CBird* pBird = &aBirds[FreeSlot];
            pBird->Coors = CreationCoors;

            CVector FlightDir = TargetCoors - pBird->Coors;
            FlightDir.Normalise();
            TargetCoors = pBird->Coors + FlightDir * Range * 2.4f;

            // with bLineTest, a bird whose flight path is blocked isn't created

            // sa-mp: objects block the flight path too
            if (!bLineTest || CWorld::GetIsLineOfSightClear(pBird->Coors, TargetCoors, true, false, false, true, false, false, false))
            {
                int32 RandomSpeed = CGeneral::GetRandomNumber() % 31;
                pBird->bActive = true;
                pBird->Activity = CACT_FLYAWAYATRANDOM;
                pBird->Orientation = CMaths::ATan2(FlightDir.x, FlightDir.y);
                pBird->FlapTime = 1000 - 12 * RandomSpeed;
                pBird->StartMovementTime = 0;
                pBird->Coors.x += BirdOffsetInFlockX[NumBird];
                pBird->Coors.y += BirdOffsetInFlockY[NumBird];
                pBird->Coors.z += BirdOffsetInFlockZ[NumBird];
                pBird->bCircle = false;
                pBird->Range = Range;

                switch (Type)
                {
                    case SEAGULL:
                        pBird->Speed = pBird->DesiredSpeed = FlightDir * (4.0f + RandomSpeed * 0.02f);
                        pBird->R = pBird->G = pBird->B = 80 + (CGeneral::GetRandomNumber() & 63);
                        pBird->WingR = pBird->WingG = pBird->WingB = 180 + (CGeneral::GetRandomNumber() & 63);
                        pBird->Scale = CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                        pBird->FlapTime = 1000 - 12 * RandomSpeed;
                        break;
                    case VULTURE:
                        pBird->Speed = pBird->DesiredSpeed = FlightDir * (3.0f + RandomSpeed * 0.02f);
                        pBird->R = 30;
                        pBird->G = 15;
                        pBird->B = 10;
                        pBird->WingR = 80;
                        pBird->WingG = 15;
                        pBird->WingB = 10;
                        pBird->Scale = CGeneral::GetRandomNumberInRange(2.0f, 2.5f);
                        pBird->FlapTime = 1500 - 12 * RandomSpeed;
                        // about half the vultures glide (one flap every 1000 seconds), and about half circle
                        if (CGeneral::GetRandomNumber() & 4)
                            pBird->FlapTime = BIRD_GLIDE_FLAP_TIME;
                        if (CGeneral::GetRandomNumber() & 8)
                            pBird->bCircle = true;
                        break;
                    case PIGEON:
                        pBird->Speed = pBird->DesiredSpeed = FlightDir * (5.0f + RandomSpeed * 0.02f);
                        // 128 to 255
                        pBird->R = pBird->G = pBird->B = 128 + (CGeneral::GetRandomNumber() & 127);
                        pBird->WingR = pBird->WingG = pBird->WingB = 128 + (CGeneral::GetRandomNumber() & 127);
                        pBird->Scale = CGeneral::GetRandomNumberInRange(0.5f, 0.6f);
                        pBird->FlapTime = 500 - 6 * RandomSpeed;
                        break;
                }

                NumberOfBirds++;
            }
        }
    }
}

void CBirds::Shutdown()
{
    int32 Bird;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        if (aBirds[Bird].bActive)
            aBirds[Bird].bActive = false;
    }

    NumberOfBirds = 0;
}

void CBirds::Update()
{
    ZoneScopedN("CBirds::Update");
    CBird* pBird;
    const CVector CamPosn = TheCamera.GetPosition();
    int32 Type, Bird;

    // a new flock at most once every 512 frames, outside interiors and between 6:00 and 22:00
    if (CGame::currArea == AREA_MAIN_MAP && NumberOfBirds < MAX_NUM_BIRDS && CClock::ms_nGameClockHours < BIRDS_CREATION_END_HOUR &&
        CClock::ms_nGameClockHours > BIRDS_CREATION_START_HOUR && (CTimer::m_FrameCounter & BIRDS_CREATION_FRAME_MASK) == 6)
    {
        int32 NumBirdsToBeCreated, Random, Random2;
        float Range, HeightOffset, Angle;
        CVector FlightDir;

        NumBirdsToBeCreated = CGeneral::GetRandomNumberInRange(1, MAX_NUM_BIRDS + 1 - NumberOfBirds);

        if (TheCamera.DistanceToWater < BIRDS_SEAGULL_WATER_DIST)
            Type = SEAGULL;
        else if (CWeather::WeatherRegion == WEATHERREGION_DESERT)
            Type = VULTURE;
        else
            Type = PIGEON;

        // no more than three vultures in the sky
        if (Type == VULTURE)
            NumBirdsToBeCreated = MIN(NumBirdsToBeCreated, MAX_NUM_VULTURES - NumberOfBirds);

        if (NumBirdsToBeCreated > 0)
        {
            Random = CGeneral::GetRandomNumber();
            Random2 = CGeneral::GetRandomNumber();

            switch (Type)
            {
                case SEAGULL:
                    HeightOffset = CGeneral::GetRandomNumberInRange(4.0f, 13.0f);
                    Range = BIRD_RANGE_SEAGULL;
                    break;
                case VULTURE:
                    HeightOffset = CGeneral::GetRandomNumberInRange(15.0f, 25.0f);
                    Range = BIRD_RANGE_VULTURE;
                    break;
                default:
                    HeightOffset = CGeneral::GetRandomNumberInRange(2.0f, 10.0f);
                    Range = BIRD_RANGE_PIGEON;
                    break;
            }

            float CreationZ = CamPosn.z + HeightOffset;

            if (CreationZ > 5.0f)
            {
                if (CGeneral::GetRandomNumber() & 1)
                {
                    Angle = (CGeneral::GetRandomNumber() & 255) * 0.024531251f; // 6.28 / 256: any direction
                }
                else
                {
                    // ahead of the camera, within half a radian either side
                    CVector CamForward = TheCamera.GetMatrix().GetForward();
                    CamForward.z = 0.0f;
                    if (CamForward.x == 0.0f)
                        CamForward.x = 0.01f;
                    CamForward.Normalise();
                    float CamOrientation = CMaths::ATan2(CamForward.x, CamForward.y);
                    Angle = CamOrientation + ((CGeneral::GetRandomNumber() & 255) - 128) / 256.0f;
                }

                CVector CreationCoors;
                CreationCoors.x = CamPosn.x + Range * CMaths::Sin(Angle);
                CreationCoors.y = CamPosn.y + Range * CMaths::Cos(Angle);
                CreationCoors.z = CreationZ;
                float WaterZ;

                if (!CWaterLevel::GetWaterLevelNoWaves(CreationCoors.x, CreationCoors.y, CreationCoors.z, &WaterZ, NULL, NULL) || WaterZ + 4.0f < CreationZ)
                {
                    CVector FlightTarget = CamPosn;
                    CVector InFront = TheCamera.GetMatrix().GetForward();
                    InFront.z = 0.0f;
                    InFront.Normalise();
                    FlightTarget += InFront * 8.0f;
                    FlightTarget.z = CreationZ;

                    CreateNumberOfBirds(CreationCoors, FlightTarget, NumBirdsToBeCreated, Type, true);
                }
            }
        }
    }

    // one bird a frame is removed once it's out of its range of the camera
    int32 TestBird = CTimer::m_FrameCounter % MAX_NUM_BIRDS;
    if (aBirds[TestBird].bActive == true)
    {
        if ((aBirds[TestBird].Coors.x - CamPosn.x) * (aBirds[TestBird].Coors.x - CamPosn.x) + (aBirds[TestBird].Coors.y - CamPosn.y) * (aBirds[TestBird].Coors.y - CamPosn.y) >
            aBirds[TestBird].Range * aBirds[TestBird].Range)
        {
            aBirds[TestBird].bActive = false;
            NumberOfBirds--;
        }
    }

    CVector CamPos;
    CVector CandidateCoors, DesiredSpeed;
    float SpeedChange;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        pBird = &aBirds[Bird];

        if (pBird->bActive == true)
        {
            switch (pBird->Activity)
            {
                case CACT_FLYAWAYATRANDOM:
                    if (CTimer::GetTimeInMilliseconds() > pBird->StartMovementTime)
                    {
                        if (pBird->bCircle)
                        {
                            // a circling bird (some vultures) turns its desired heading a little every frame
                            float Rotation = CTimer::GetTimeStep() * 0.002f;
                            float OldSpeedX = pBird->DesiredSpeed.x;
                            float OldSpeedY = pBird->DesiredSpeed.y;
                            pBird->DesiredSpeed.x = OldSpeedX * CMaths::Cos(Rotation) + OldSpeedY * CMaths::Sin(Rotation);
                            pBird->DesiredSpeed.y = OldSpeedY * CMaths::Cos(Rotation) - OldSpeedX * CMaths::Sin(Rotation);
                        }

                        DesiredSpeed = pBird->DesiredSpeed;
                        SpeedChange = CMaths::Min(1.0f, CTimer::GetTimeStepInSeconds() * 0.5f);
                        pBird->Speed = pBird->Speed * (1.0f - SpeedChange) + DesiredSpeed * SpeedChange;
                        pBird->Coors += pBird->Speed * CTimer::GetTimeStepInSeconds();
                        pBird->Orientation = CMaths::ATan2(DesiredSpeed.x, DesiredSpeed.y);
                    }
                    break;
            }
        }
    }
}

void CBirds::Render()
{
    CRenderZone zone("CBirds::Render");
    int32 Bird;
    CVector SpriteCoors;
    float ScaleX, ScaleY, Scale;

    if (NumberOfBirds == 0)
        return;

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        CBird* pBird = &aBirds[Bird];

        if (pBird->bActive)
        {
            CMatrix BirdMat;
            BirdMat.SetTranslate(pBird->Coors);

            // flying birds bob up and down once a flap
            if (pBird->Activity == CACT_FLYAWAYATRANDOM || pBird->Activity == CACT_FLYTOWARDSCAM)
                BirdMat.tz += 0.1f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Bird * 100) % (pBird->FlapTime)) * (6.28f / (pBird->FlapTime)));

            rw::V3d ScreenCoors;
            if (CSprite::CalcScreenCoors(BirdMat.GetTranslate(), &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                float DisplayOrientation = pBird->Orientation;
                BirdMat.xz = 0.0f;
                BirdMat.yz = 0.0f;
                BirdMat.zz = pBird->Scale;
                BirdMat.xx = pBird->Scale * CMaths::Cos(DisplayOrientation);
                BirdMat.yx = -pBird->Scale * CMaths::Sin(DisplayOrientation);
                BirdMat.zx = 0.0f;
                BirdMat.xy = pBird->Scale * CMaths::Sin(DisplayOrientation);
                BirdMat.yy = pBird->Scale * CMaths::Cos(DisplayOrientation);
                BirdMat.zy = 0.0f;

                if (pBird->Activity == CACT_FLYAWAYATRANDOM || pBird->Activity == CACT_FLYTOWARDSCAM)
                {
                    // each bird is two mirrored halves of 8 vertices (body and wing, Vertex 0-7 below) and 10
                    // triangles each: 16 vertices and 60 indices
                    static uint32 BirdIndices[BIRD_INDICES_PER_HALF] = {0, 3, 1, 0, 2, 3, 2, 4, 5, 2, 5, 3, 0, 1, 3, 0, 3, 2, 2, 5, 4, 2, 3, 5, 0, 6, 7, 0, 7, 6};

                    for (int32 C = 0; C < BIRD_INDICES_PER_HALF; C++)
                    {
                        TempBufferRenderIndexList[TempBufferIndicesStored + C] = TempBufferVerticesStored + BirdIndices[C];
                        TempBufferRenderIndexList[TempBufferIndicesStored + C + BIRD_INDICES_PER_HALF] = TempBufferVerticesStored + BIRD_VERTICES_PER_HALF + BirdIndices[C];
                    }

                    Scale = 0.5f;

                    // the wing's two segments flap a sixth of a flap apart, and birds bigger than scale 1 flap less far
                    float Angle1 = -CMaths::Sin((((CTimer::GetTimeInMilliseconds() + Bird * 100) + (pBird->FlapTime / 6)) % (pBird->FlapTime)) * (6.28f / (pBird->FlapTime)));
                    float Angle2 = -CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Bird * 100) % (pBird->FlapTime)) * (6.28f / (pBird->FlapTime)));

                    Angle1 /= MAX(1.0f, pBird->Scale);
                    Angle2 /= MAX(1.0f, pBird->Scale);

                    float Segment1X = Scale * CMaths::Cos(Angle1);
                    float Segment1Z = Scale * CMaths::Sin(Angle1);
                    float Segment2X = Scale * CMaths::Cos(Angle2);
                    float Segment2Z = Scale * CMaths::Sin(Angle2);

                    static float YCoors[BIRD_VERTICES_PER_HALF] = {0.25f, -0.25f, 0.25f, -0.25f, 0.0f, -0.25f, -0.35f, -0.35f};
                    static float UCoors[BIRD_VERTICES_PER_HALF] = {0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.5f};
                    static float VCoors[BIRD_VERTICES_PER_HALF] = {0.5f, 0.5f, 0.75f, 0.75f, 1.0f, 1.0f, 1.0f, 0.5f};

                    CVector Diff = pBird->Coors - TheCamera.GetPosition();
                    float Dist = Diff.Magnitude();
                    uint32 Opaqueness = 255;

                    // fades out over the last 30% of the bird's range
                    if (Dist > pBird->Range * 0.7f)
                        Opaqueness = CMaths::Max(0.0f, (1.0f - (Dist - pBird->Range * 0.7f) / (pBird->Range * 0.3f))) * 255.0f;

                    for (int32 Vertex = 0; Vertex < BIRD_VERTICES_PER_HALF; Vertex++)
                    {
                        CVector VtxCoorsOrg, VtxCoors;
                        uint8 VertR, VertG, VertB;

                        switch (Vertex)
                        {
                            case 0:
                            case 1:
                            case 7:
                                VtxCoorsOrg.x = 0.0f;
                                VtxCoorsOrg.z = 0.0f;
                                VertR = pBird->R;
                                VertG = pBird->G;
                                VertB = pBird->B;
                                break;
                            case 6:
                                VtxCoorsOrg.x = 0.1f;
                                VtxCoorsOrg.z = 0.0f;
                                VertR = pBird->R;
                                VertG = pBird->G;
                                VertB = pBird->B;
                                break;
                            case 2:
                            case 3:
                                VtxCoorsOrg.x = Segment1X;
                                VtxCoorsOrg.z = Segment1Z;
                                VertR = pBird->R;
                                VertG = pBird->G;
                                VertB = pBird->B;
                                break;
                            case 4:
                            case 5:
                                VtxCoorsOrg.x = Segment1X + Segment2X;
                                VtxCoorsOrg.z = Segment1Z + Segment2Z;
                                VertR = pBird->WingR;
                                VertG = pBird->WingG;
                                VertB = pBird->WingB;
                                break;
                        }

                        VtxCoorsOrg.y = YCoors[Vertex];
                        VtxCoors = BirdMat * VtxCoorsOrg;

                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setColor(VertR, VertG, VertB, Opaqueness);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setX(VtxCoors.x);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setY(VtxCoors.y);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setZ(VtxCoors.z);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setU(UCoors[Vertex]);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setV(VCoors[Vertex]);

                        // the other half: mirrored and a little darker
                        VtxCoorsOrg.x = -VtxCoorsOrg.x;
                        VtxCoors = BirdMat * VtxCoorsOrg;
                        VertR *= 0.8f;
                        VertG *= 0.8f;
                        VertB *= 0.8f;

                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setColor(VertR, VertG, VertB, Opaqueness);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setX(VtxCoors.x);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setY(VtxCoors.y);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setZ(VtxCoors.z);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setU(UCoors[Vertex]);
                        TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex + BIRD_VERTICES_PER_HALF].setV(VCoors[Vertex]);
                    }

                    TempBufferIndicesStored += 2 * BIRD_INDICES_PER_HALF;
                    TempBufferVerticesStored += 2 * BIRD_VERTICES_PER_HALF;
                }
            }
        }
    }

    if (TempBufferIndicesStored)
    {
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::Raster* pRaster = gpCloudTex[1]->raster;
        rw::SetRenderStatePtr(rw::TEXTURERASTER, pRaster);

        CBrightLights::RenderOutGeometryBuffer();
    }
}

void CBirds::HandleGunShot(const CVector* pShotStart, const CVector* pShotEnd)
{
    int32 Bird;

    for (Bird = 0; Bird < MAX_NUM_BIRDS; Bird++)
    {
        if (aBirds[Bird].bActive)
        {
            CColLine ShotLine(*pShotStart, *pShotEnd);
            CColSphere BirdSphere;
            BirdSphere.m_vecCentre = aBirds[Bird].Coors;
            BirdSphere.m_fRadius = BIRD_SHOT_RADIUS;

            if (CCollision::TestLineSphere(ShotLine, BirdSphere))
            {
                bHasBirdBeenShot = true;
                BirdShotAt = aBirds[Bird].Coors;
                aBirds[Bird].bActive = false;
                NumberOfBirds--;
            }
        }
    }
}
