#include "SpecialFX.h"

#include "../../../App/Skeleton.h"
#include "../../../Core/General.h"
#include "../../../Core/Maths/Rect.h"
#include "../../../Core/Timer.h"
#include "../../../World/Weather/TimeCycle.h"
#include "../../Sprite.h"
#include "../PostEffects.h"
#include "../Shadows.h"
// ahead of Vehicle.h's HandlingMgr.h
#include "../../../Audio/AudioEngine.h"
#include "../../../Audio/GameAudioEvents.h"
#include "../../../Collision/ColPoint.h"
#include "../../../Collision/ColStore.h"
#include "../../../FrontEnd/HudColour.h"
#include "../../../ModelInfo/ModelInfo.h"
#include "../../../ModelInfo/VehicleModelInfo.h"
#include "../../../Peds/Player.h"
#include "../../../Peds/PlayerPed.h"
#include "../../../Vehicles/Vehicle.h"
#include "../../../World/Camera/Camera.h"
#include "../../../World/Streaming/Streaming.h"
#include "../../../World/Water/WaterLevel.h"
#include "../../../World/World.h"
#include "../../../World/ZoneCull.h"
#include "../../RenderZone.h"
#include "../../RwStuff/Handy.h"
#include "../../RwStuff/Lights.h"
#include "../../RwStuff/Setup.h"
#include "../../RwStuff/TxdStore.h"
#include "../VisibilityPlugins.h"
#include "Fx.h"

#include <tracy/Tracy.hpp>

#include <math.h>

CBulletTrace CBulletTraces::aTraces[MAX_NUM_BULLET_TRACES];
CRegisteredMotionBlurStreak CMotionBlurStreaks::aStreaks[MAX_NUM_MOTIONBLUR_STREAKS];
CBrightLight CBrightLights::aBrightLights[MAX_NUM_BRIGHTLIGHTS];
CShinyText CShinyTexts::aShinyTexts[MAX_NUM_SHINYTEXTS];
C3dMarker C3dMarkers::m_aMarkerArray[MAX_NUM_3DMARKERS];
CCheckpoint CCheckpoints::m_aCheckPtArray[MAX_NUM_CHECKPOINTS];

bool bFudgeNow;
bool CMirrors::d3dRestored;
bool CMirrors::bRenderingReflection;
int32 CMirrors::TypeOfMirror;
rw::Raster* CMirrors::pZBuffer;
rw::Raster* CMirrors::pBuffer;
rw::Texture* gpFinishFlagTex;
bool C3dMarkers::IgnoreRenderLimit;
rw::RGBA C3dMarkers::m_colDiamond = {255, 255, 255, 255};
float C3dMarkers::m_angleDiamond;
int32 CBrightLights::NumBrightLights;
int32 CShinyTexts::NumShinyTexts;
rw::Clump* C3dMarkers::m_pRpClumpArray[MARKER3D_NUM];
int32 C3dMarkers::NumActiveMarkers;
int32 CCheckpoints::NumActiveCPts;
static uint16 StreakIndexList[12];
static rw::RWDEVICE::Im3DVertex StreakVertices[4];
rw::RGBA C3dMarkers::m_user3dMarkerColor;
float CMirrors::MirrorV;
uint32 CMirrors::MirrorFlags;
static rw::RWDEVICE::Im2DVertex MirrorVertex[4];

#include "../Frame.h"
#include "../StencilShadows.h"

C3dMarkers::user3dMarkers C3dMarkers::ms_user3dMarkers[MAX_NUM_USER_3DMARKERS];

float TrafficLightsSide[6] = {-0.09f, 0.09f, 0.162f, 0.09f, -0.09f, -0.162f};
float TrafficLightsUp[6] = {0.162f, 0.162f, 0.0f, -0.162f, -0.162f, 0.0f};
uint16 TrafficLightIndices[12] = {0, 1, 5, 1, 2, 3, 1, 3, 4, 1, 4, 5};

CScreenDefinition Screens8Track[2] = {{-1333.453f, -221.898f, 1079.141f, -1333.453f, -189.898f, 1079.141f, -1333.453f, -189.898f, 1067.141f, -1333.453f, -221.898f, 1067.141f},
                                      {-1477.845f, -189.969f, 1079.141f, -1477.845f, -221.969f, 1079.141f, -1477.845f, -221.969f, 1067.141f, -1477.845f, -189.969f, 1067.141f}};

static uint16 MirrorIndex[6] = {0, 1, 2, 0, 2, 3};

int32 C3dMarkers::User3dMarkerFindFirstFreeSlot()
{
    for (int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (!ms_user3dMarkers[i].bActive)
            return i;
    }
    return -1;
}

void C3dMarkers::User3dMarkerDeleteAll()
{
    for (int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
        ms_user3dMarkers[i].bActive = false;
}

void C3dMarkers::User3dMarkersDraw()
{
    float fSize = 0.8f; // 0.8f, unused

    bool bRenderStatesWereChanged = false;

    for (int32 i = 0; i < MAX_NUM_USER_3DMARKERS; i++)
    {
        if (ms_user3dMarkers[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                CPostEffects::ms_imf.cullMode = (rw::CullMode)rw::GetRenderState(rw::CULLMODE);
                CPostEffects::ms_imf.bZTest = rw::GetRenderState(rw::ZTESTENABLE);
                CPostEffects::ms_imf.bZWrite = rw::GetRenderState(rw::ZWRITEENABLE);

                rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
                rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);

                bRenderStatesWereChanged = true;
            }

            rw::Clump* pClump = m_pRpClumpArray[MARKER3D_CONE];

            rw::V3d pos = ms_user3dMarkers[i].pos;
            rw::Frame* pFrame = pClump->getFrame();

            pos.z += 0.25f * CMaths::Sin(DEGTORAD(m_angleDiamond));

            pFrame->matrix.setIdentity();
            pFrame->updateObjects();
            pFrame->translate(&pos, rw::COMBINEREPLACE);

            m_user3dMarkerColor.red = ms_user3dMarkers[i].r;
            m_user3dMarkerColor.green = ms_user3dMarkers[i].g;
            m_user3dMarkerColor.blue = ms_user3dMarkers[i].b;
            m_user3dMarkerColor.alpha = 255;

            FORLIST(lnk, pClump->atomics) if (!User3dMarkerAtomicCB(rw::Atomic::fromClump(lnk), NULL)) break;

            pClump->render();
        }
    }

    if (bRenderStatesWereChanged)
    {
        rw::SetRenderState(rw::CULLMODE, CPostEffects::ms_imf.cullMode);
        rw::SetRenderState(rw::ZTESTENABLE, CPostEffects::ms_imf.bZTest);
        rw::SetRenderState(rw::ZWRITEENABLE, CPostEffects::ms_imf.bZWrite);
    }
}

rw::Atomic* C3dMarkers::User3dMarkerAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    rw::Geometry* pGeometry = pAtomic->geometry;

    rw::Material* pMaterial = pGeometry->matList.materials[0];

    pMaterial->color = m_user3dMarkerColor;

    return NULL;
}

C3dMarkers::directionArrows C3dMarkers::ms_directionArrows[MAX_NUM_DIRECTION_ARROWS];

void C3dMarkers::DirectionArrowsInit()
{
    for (int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
        ms_directionArrows[i].bActive = false;
}

int32 C3dMarkers::DirectionArrowFindFirstFreeSlot()
{
    for (int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (!ms_directionArrows[i].bActive)
            return i;
    }
    return -1;
}

int32 C3dMarkers::User3dMarkerSet(float x, float y, float z, int32 colID)
{
    int32 n = User3dMarkerFindFirstFreeSlot();
    if (n == -1)
        return -1;

    ms_user3dMarkers[n].pos.x = x;
    ms_user3dMarkers[n].pos.y = y;
    ms_user3dMarkers[n].pos.z = z;

    ms_user3dMarkers[n].r = HudColour.GetRGBA(colID).red;
    ms_user3dMarkers[n].g = HudColour.GetRGBA(colID).green;
    ms_user3dMarkers[n].b = HudColour.GetRGBA(colID).blue;

    ms_user3dMarkers[n].bActive = true;

    return n;
}

void C3dMarkers::User3dMarkerDelete(int32 n)
{
    if (n < 0 || n > 4)
        return;

    ms_user3dMarkers[n].bActive = false;
}

void C3dMarkers::DirectionArrowSet(CVector pos, float fSize, int32 r, int32 g, int32 b, int32 a, float normalX, float normalY, float normalZ)
{
    int32 n = DirectionArrowFindFirstFreeSlot();
    if (n == -1)
        return;

    ms_directionArrows[n].pos.x = pos.x;
    ms_directionArrows[n].pos.y = pos.y;
    ms_directionArrows[n].pos.z = pos.z + 3.0f;

    ms_directionArrows[n].fSize = fSize;

    ms_directionArrows[n].normal.x = normalX;
    ms_directionArrows[n].normal.y = normalY;
    ms_directionArrows[n].normal.z = normalZ;

    ms_directionArrows[n].r = r;
    ms_directionArrows[n].g = g;
    ms_directionArrows[n].b = b;
    ms_directionArrows[n].a = a;

    ms_directionArrows[n].bActive = true;
}

void C3dMarkers::DirectionArrowsDraw()
{
    bool bRenderStatesWereChanged = false;

    for (int32 i = 0; i < MAX_NUM_DIRECTION_ARROWS; i++)
    {
        if (ms_directionArrows[i].bActive)
        {
            if (!bRenderStatesWereChanged)
            {
                CPostEffects::ms_imf.cullMode = (rw::CullMode)rw::GetRenderState(rw::CULLMODE);
                CPostEffects::ms_imf.bZTest = rw::GetRenderState(rw::ZTESTENABLE);
                CPostEffects::ms_imf.bZWrite = rw::GetRenderState(rw::ZWRITEENABLE);
                CPostEffects::ms_imf.bVertexAlpha = rw::GetRenderState(rw::VERTEXALPHA);

                rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
                rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
                rw::SetRenderState(rw::VERTEXALPHA, FALSE);

                bRenderStatesWereChanged = true;
            }

            rw::Clump* pClump = m_pRpClumpArray[MARKER3D_CONE];

            rw::V3d pos = ms_directionArrows[i].pos;
            rw::Frame* pFrame = pClump->getFrame();

            pFrame->matrix.setIdentity();
            pFrame->updateObjects();
            pFrame->translate(&pos, rw::COMBINEREPLACE);

            CVector norm;
            norm.x = ms_directionArrows[i].normal.x;
            norm.y = ms_directionArrows[i].normal.y;
            norm.z = ms_directionArrows[i].normal.z;

            CMatrix m_mat((&pFrame->matrix), false);
            m_mat.UpdateRW();

            CMatrix matrix;
            matrix.Attach(m_mat.m_pRwMat, false);

            CMatrix aMat;
            aMat.SetUnity();

            if (!(norm.x == 0.0f && norm.y == 0.0f && norm.z == 1.0f))
            {
                CVector vec, vec2, z_vec;
                z_vec.x = 0.0f;
                z_vec.y = 0.0f;
                z_vec.z = 1.0f;
                vec = CrossProduct(z_vec, norm);
                vec.Normalise();
                vec2 = CrossProduct(norm, vec);
                vec2.Normalise();

                aMat.xx = vec.x;
                aMat.xy = vec2.x;
                aMat.xz = norm.x;

                aMat.yx = vec.y;
                aMat.yy = vec2.y;
                aMat.yz = norm.y;

                aMat.zx = vec.z;
                aMat.zy = vec2.z;
                aMat.zz = norm.z;
            }

            matrix *= aMat;

            matrix.Scale(ms_directionArrows[i].fSize);

            matrix.UpdateRW();

            pFrame->updateObjects();

            m_user3dMarkerColor.red = 0;
            m_user3dMarkerColor.green = 0;
            m_user3dMarkerColor.blue = 0;
            m_user3dMarkerColor.alpha = 255;

            FORLIST(lnk, pClump->atomics) if (!User3dMarkerAtomicCB(rw::Atomic::fromClump(lnk), NULL)) break;

            pClump->render();

            matrix.Scale(0.8f);

            matrix.UpdateRW();
            pFrame->updateObjects();

            m_user3dMarkerColor.red = ms_directionArrows[i].r;
            m_user3dMarkerColor.green = ms_directionArrows[i].g;
            m_user3dMarkerColor.blue = ms_directionArrows[i].b;
            m_user3dMarkerColor.alpha = ms_directionArrows[i].a;

            FORLIST(lnk, pClump->atomics) if (!User3dMarkerAtomicCB(rw::Atomic::fromClump(lnk), NULL)) break;

            pClump->render();

            ms_directionArrows[i].bActive = false;
        }
    }

    if (bRenderStatesWereChanged)
    {
        rw::SetRenderState(rw::CULLMODE, CPostEffects::ms_imf.cullMode);
        rw::SetRenderState(rw::ZTESTENABLE, CPostEffects::ms_imf.bZTest);
        rw::SetRenderState(rw::ZWRITEENABLE, CPostEffects::ms_imf.bZWrite);
        rw::SetRenderState(rw::VERTEXALPHA, CPostEffects::ms_imf.bVertexAlpha);
    }
}

void CSpecialFX::Init()
{
    CBulletTraces::Init();

    C3dMarkers::User3dMarkerDeleteAll();
    C3dMarkers::DirectionArrowsInit();

    StreakIndexList[0] = 0;
    StreakIndexList[1] = 1;
    StreakIndexList[2] = 2;
    StreakIndexList[3] = 1;
    StreakIndexList[4] = 3;
    StreakIndexList[5] = 2;
    StreakIndexList[6] = 0;
    StreakIndexList[7] = 2;
    StreakIndexList[8] = 1;
    StreakIndexList[9] = 1;
    StreakIndexList[10] = 2;
    StreakIndexList[11] = 3;

    StreakVertices[0].setU(0.0f);
    StreakVertices[0].setV(0.0f);
    StreakVertices[1].setU(1.0f);
    StreakVertices[1].setV(0.0f);
    StreakVertices[2].setU(0.0f);
    StreakVertices[2].setV(0.0f);
    StreakVertices[3].setU(1.0f);
    StreakVertices[3].setV(0.0f);

    CMotionBlurStreaks::Init();
    CBrightLights::Init();
    CShinyTexts::Init();

    C3dMarkers::Init();
    CCheckpoints::Init();

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    if (!gpFinishFlagTex)
    {
        gpFinishFlagTex = rw::Texture::read("finishFlag", NULL);
    }
    CTxdStore::PopCurrentTxd();

    CMirrors::Init();
}

void CSpecialFX::Shutdown()
{
    C3dMarkers::Shutdown();

    if (gpFinishFlagTex)
    {
        gpFinishFlagTex->destroy();
        gpFinishFlagTex = NULL;
    }

    CMirrors::ShutDown();
}

void CSpecialFX::Update()
{
    ZoneScopedN("CSpecialFX::Update");
    CMotionBlurStreaks::Update();
    CBulletTraces::Update();
    CCheckpoints::Update();
    C3dMarkers::Update();
}

void CSpecialFX::Render()
{
    CRenderZone zone("CSpecialFX::Render");
    CMotionBlurStreaks::Render();
    CBulletTraces::Render();
    CBrightLights::Render();
    CShinyTexts::Render();
    C3dMarkers::Render();
    CCheckpoints::Render();
}

void CBulletTraces::Init()
{
    for (int32 C = 0; C < MAX_NUM_BULLET_TRACES; C++)
        aTraces[C].bIsUsed = false;
}

void CBulletTraces::AddTrace(CVector* pStart, CVector* pEnd, int32 WeaponType, CEntity* pFiredByEntity)
{
    if (pFiredByEntity == FindPlayerPed() || (FindPlayerVehicle() && FindPlayerVehicle() == pFiredByEntity))
    {
        // the first-person aiming camera modes
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
            TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON)
        {
            CVector Speed;
            if (FindPlayerVehicle())
                Speed = FindPlayerVehicle()->m_vecMoveSpeed;
            else
                Speed = FindPlayerPed()->m_vecMoveSpeed;

            if (Speed.Magnitude() < 0.05f)
                return;
        }
    }

    CVector shotVec = *pEnd - *pStart;
    float shotLength = shotVec.Magnitude();
    shotVec.Normalise();
    float startDist = CGeneral::GetRandomNumberInRange(0.0f, shotLength);
    CVector newStart = *pStart + shotVec * startDist;
    float traceLength = CGeneral::GetRandomNumberInRange(2.0f, 5.0f) < shotLength - startDist ? CGeneral::GetRandomNumberInRange(2.0f, 5.0f) : shotLength - startDist;
    CVector newEnd = newStart + shotVec * traceLength;
    float fShotSize = 0.01f;
    uint8 iShotOpacity = 70;

    AddTrace(&newStart, &newEnd, fShotSize, 300, iShotOpacity);
}

void CBulletTraces::AddTrace(CVector* pStart, CVector* pEnd, float SizeArg, uint32 LifeTimeArg, uint8 OpaquenessArg)
{
    int32 C;
    int32 NumUsed;

    NumUsed = 0;
    for (C = 0; C < MAX_NUM_BULLET_TRACES; C++)
    {
        if (aTraces[C].bIsUsed)
            NumUsed++;
    }

    if (NumUsed >= 10)
        LifeTimeArg *= 0.25f;
    else if (NumUsed >= 5)
        LifeTimeArg *= 0.5f;

    C = 0;
    while (C < MAX_NUM_BULLET_TRACES && aTraces[C].bIsUsed)
        C++;

    if (C < MAX_NUM_BULLET_TRACES)
    {
        aTraces[C].Start = *pStart;
        aTraces[C].End = *pEnd;
        aTraces[C].bIsUsed = true;
        aTraces[C].TimeCreated = CTimer::GetTimeInMilliseconds();
        aTraces[C].Opaqueness = OpaquenessArg;
        aTraces[C].Size = SizeArg;
        aTraces[C].LifeTime = LifeTimeArg;
    }

    {
        CVector Point1InCamSpace, Point2InCamSpace, IntersectionPoint;
        float Inter, Dist;
        float fLinearVolumeScalingFactor, fVolumeScalingFactorDB;

        Point1InCamSpace.x = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetRight());
        Point1InCamSpace.y = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetUp());
        Point1InCamSpace.z = DotProduct(*pStart - TheCamera.GetPosition(), TheCamera.GetMatrix().GetForward());
        Point2InCamSpace.x = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetRight());
        Point2InCamSpace.y = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetUp());
        Point2InCamSpace.z = DotProduct(*pEnd - TheCamera.GetPosition(), TheCamera.GetMatrix().GetForward());

        if (Point1InCamSpace.z * Point2InCamSpace.z < 0.0f)
        {
            Inter = ABS(Point1InCamSpace.z) / (ABS(Point1InCamSpace.z) + ABS(Point2InCamSpace.z));
            IntersectionPoint = Point1InCamSpace + Inter * (Point2InCamSpace - Point1InCamSpace);

            Dist = CMaths::Sqrt(IntersectionPoint.x * IntersectionPoint.x + IntersectionPoint.y * IntersectionPoint.y);

            if (Dist < 2.0f)
            {
                if (IntersectionPoint.x < 0.0f)
                {
                    fLinearVolumeScalingFactor = 1.0f - Dist * 0.5f;
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT, fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR, fVolumeScalingFactorDB, 1.0f);
                }
                else
                {
                    fLinearVolumeScalingFactor = 1.0f - Dist * 0.5f;
                    if (fLinearVolumeScalingFactor == 0.0f)
                        fVolumeScalingFactorDB = -100.0f;
                    else
                        fVolumeScalingFactorDB = 20.0f * CMaths::Log10(fLinearVolumeScalingFactor);

                    if (Point1InCamSpace.z > 0.0)
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT, fVolumeScalingFactorDB, 1.0f);
                    else
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR, fVolumeScalingFactorDB, 1.0f);
                }
            }
        }
    }
}

void CBulletTraces::Render()
{
    uint16 traceIndices[12] = {4, 1, 3, 1, 0, 3, 0, 2, 3, 3, 2, 5};
    rw::RWDEVICE::Im3DVertex traceVertices[6];

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

    for (int32 i = 0; i < MAX_NUM_BULLET_TRACES; i++)
    {
        if (aTraces[i].bIsUsed)
        {
            CVector camToStart = aTraces[i].Start - TheCamera.GetPosition();
            camToStart.Normalise();
            CVector traceVec = aTraces[i].End - aTraces[i].Start;
            float traceLength = traceVec.Magnitude();
            traceVec.Normalise();

            CVector offsetVec = CrossProduct(camToStart, traceVec);
            offsetVec.Normalise();

            uint32 lifeTime = CTimer::GetTimeInMilliseconds() - aTraces[i].TimeCreated;
            float lifeRatio = lifeTime / (float)aTraces[i].LifeTime;
            float invLifeRatio = 1.0f - lifeRatio;

            float traceAlpha = aTraces[i].Opaqueness * invLifeRatio;
            traceVertices[0].setColor(255, 255, 128, 0);
            traceVertices[1].setColor(255, 255, 128, 0);
            traceVertices[2].setColor(255, 255, 128, 0);
            traceVertices[3].setColor(255, 255, 128, (uint8)traceAlpha);
            traceVertices[4].setColor(255, 255, 128, 0);
            traceVertices[5].setColor(255, 255, 128, 0);

            float traceSize = aTraces[i].Size * invLifeRatio;
            CVector scaledOffsetVec = offsetVec * traceSize;

            CVector newStartPos = aTraces[i].End - traceVec * traceLength * invLifeRatio;

            traceVertices[0].setX(newStartPos.x);
            traceVertices[0].setY(newStartPos.y);
            traceVertices[0].setZ(newStartPos.z);
            traceVertices[1].setX(newStartPos.x + scaledOffsetVec.x);
            traceVertices[1].setY(newStartPos.y + scaledOffsetVec.y);
            traceVertices[1].setZ(newStartPos.z + scaledOffsetVec.z);
            traceVertices[2].setX(newStartPos.x - scaledOffsetVec.x);
            traceVertices[2].setY(newStartPos.y - scaledOffsetVec.y);
            traceVertices[2].setZ(newStartPos.z - scaledOffsetVec.z);
            traceVertices[3].setX(aTraces[i].End.x);
            traceVertices[3].setY(aTraces[i].End.y);
            traceVertices[3].setZ(aTraces[i].End.z);
            traceVertices[4].setX(aTraces[i].End.x + scaledOffsetVec.x);
            traceVertices[4].setY(aTraces[i].End.y + scaledOffsetVec.y);
            traceVertices[4].setZ(aTraces[i].End.z + scaledOffsetVec.z);
            traceVertices[5].setX(aTraces[i].End.x - scaledOffsetVec.x);
            traceVertices[5].setY(aTraces[i].End.y - scaledOffsetVec.y);
            traceVertices[5].setZ(aTraces[i].End.z - scaledOffsetVec.z);

            rw::im3d::Transform(traceVertices, 6, NULL, rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, traceIndices, 12);
                rw::im3d::End();
            }
        }
    }

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

void CBulletTraces::Update()
{
    for (int32 C = 0; C < MAX_NUM_BULLET_TRACES; C++)
    {
        if (aTraces[C].bIsUsed)
            aTraces[C].Update();
    }
}

void CBulletTrace::Update()
{
    CVector Diff;
    uint32 TimeOnTheGo;
    TimeOnTheGo = CTimer::GetTimeInMilliseconds() - TimeCreated;

    if (TimeOnTheGo >= LifeTime)
    {
        bIsUsed = false;
    }
}

void CMotionBlurStreaks::Init()
{
    int32 i;
    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
        aStreaks[i].ID = 0;
}

void CMotionBlurStreaks::Update()
{
    int32 i;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID)
            aStreaks[i].Update();
    }
}

void CMotionBlurStreaks::Render()
{
    int32 i;
    bool bModeSetAllready = false;

    for (i = 0; i < MAX_NUM_MOTIONBLUR_STREAKS; i++)
    {
        if (aStreaks[i].ID)
        {
            if (!bModeSetAllready)
            {
                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
                rw::SetRenderState(rw::VERTEXALPHA, TRUE);
                rw::SetRenderState(rw::FOGENABLE, TRUE);
                rw::SetRenderState(rw::FOGCOLOR, RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed, CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                                            CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
                rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
                rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

                bModeSetAllready = true;
            }

            aStreaks[i].Render();
        }
    }

    if (bModeSetAllready)
    {
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    }
}

void CMotionBlurStreaks::RegisterStreak(uintptr_t ID, uint8 R, uint8 G, uint8 B, uint8 A, CVector FirstPoint, CVector SecondPoint)
{
    int32 i, C;

    for (C = 0; C < MAX_NUM_MOTIONBLUR_STREAKS; C++)
    {
        if (aStreaks[C].ID == ID)
        {
            aStreaks[C].R = R;
            aStreaks[C].G = G;
            aStreaks[C].B = B;
            aStreaks[C].A = A;
            aStreaks[C].FirstPoints[0] = FirstPoint;
            aStreaks[C].SecondPoints[0] = SecondPoint;
            aStreaks[C].bThisOneUsed[0] = true;
            return;
        }
    }

    for (C = 0; C < MAX_NUM_MOTIONBLUR_STREAKS; C++)
    {
        if (aStreaks[C].ID == 0)
        {
            aStreaks[C].ID = ID;
            aStreaks[C].R = R;
            aStreaks[C].G = G;
            aStreaks[C].B = B;
            aStreaks[C].A = A;
            aStreaks[C].FirstPoints[0] = FirstPoint;
            aStreaks[C].SecondPoints[0] = SecondPoint;
            aStreaks[C].bThisOneUsed[0] = true;
            for (i = 1; i < MOTIONBLUR_STREAK_POINTS; i++)
                aStreaks[C].bThisOneUsed[i] = false;
            return;
        }
    }
}

void CRegisteredMotionBlurStreak::Update()
{
    int32 i;
    bool bAnyThingUsed = false;

    for (i = 2; i > 0; i--)
    {
        FirstPoints[i] = FirstPoints[i - 1];
        SecondPoints[i] = SecondPoints[i - 1];
        bThisOneUsed[i] = bThisOneUsed[i - 1];
        bAnyThingUsed = bAnyThingUsed || bThisOneUsed[i];
    }
    bThisOneUsed[0] = false;

    if (!bAnyThingUsed)
    {
        ID = 0;
    }
}

void CRegisteredMotionBlurStreak::Render()
{
    int32 i, Intensity, IntensityNext;

    for (i = 0; i < 2; i++)
    {
        if (bThisOneUsed[i] && bThisOneUsed[i + 1])
        {
            Intensity = ((3 - i) * 85 / 3) * A / 255.0f;
            IntensityNext = ((2 - i) * 85 / 3) * A / 255.0f;
            StreakVertices[0].setColor(R, G, B, Intensity);
            StreakVertices[1].setColor(R, G, B, Intensity);
            StreakVertices[2].setColor(R, G, B, IntensityNext);
            StreakVertices[3].setColor(R, G, B, IntensityNext);
            StreakVertices[0].setX(FirstPoints[i].x);
            StreakVertices[0].setY(FirstPoints[i].y);
            StreakVertices[0].setZ(FirstPoints[i].z);
            StreakVertices[1].setX(SecondPoints[i].x);
            StreakVertices[1].setY(SecondPoints[i].y);
            StreakVertices[1].setZ(SecondPoints[i].z);
            StreakVertices[2].setX(FirstPoints[i + 1].x);
            StreakVertices[2].setY(FirstPoints[i + 1].y);
            StreakVertices[2].setZ(FirstPoints[i + 1].z);
            StreakVertices[3].setX(SecondPoints[i + 1].x);
            StreakVertices[3].setY(SecondPoints[i + 1].y);
            StreakVertices[3].setZ(SecondPoints[i + 1].z);

            rw::im3d::Transform(StreakVertices, 4, NULL, rw::im3d::VERTEXUV);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, StreakIndexList, 12);
                rw::im3d::End();
            }
        }
    }
}

void CBrightLights::Init()
{
    NumBrightLights = 0;
}

void CBrightLights::Render()
{
    uint8 CurrentType;
    uint8 Red, Green, Blue, Alpha;
    int32 CurrentLight, Vertex, Index;
    float FlickerMin;

    if (NumBrightLights == 0)
        return;

    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    for (CurrentLight = 0; CurrentLight < NumBrightLights; CurrentLight++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 40 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 40)
            RenderOutGeometryBuffer();

        // flickers per 30 Hz tick
        FlickerMin = (((CTimer::m_FrameCounter30 + CurrentLight * 7919u) * 2654435761u) >> 24) * 0.2f;
        CurrentType = aBrightLights[CurrentLight].Type;

        switch (CurrentType)
        {
            case CBrightLight::TRAFFICLIGHT_RED:
            case CBrightLight::TRAFFICLIGHT_RED_SMALL:
                Red = 255;
                Green = FlickerMin;
                Blue = FlickerMin;
                break;
            case CBrightLight::TRAFFICLIGHT_GREEN:
            case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
                Red = FlickerMin;
                Green = 255;
                Blue = FlickerMin;
                break;
            case CBrightLight::TRAFFICLIGHT_ORANGE:
            case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
                Red = 255;
                Green = 128;
                Blue = FlickerMin;
                break;
        }

        if (aBrightLights[CurrentLight].DistToCam < BRIGHTLIGHT_FULL_DIST)
            Alpha = 255;
        else
            Alpha = (1.0f - (aBrightLights[CurrentLight].DistToCam - BRIGHTLIGHT_FULL_DIST) * (1.0f / 15.0f)) * 255.0f;

        switch (CurrentType)
        {
            case CBrightLight::TRAFFICLIGHT_GREEN:
            case CBrightLight::TRAFFICLIGHT_ORANGE:
            case CBrightLight::TRAFFICLIGHT_RED:
                Alpha *= 0.5f;

                for (Vertex = 0; Vertex < 6; Vertex++)
                {
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setColor(Red, Green, Blue, Alpha);
                    (TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setX(aBrightLights[CurrentLight].Coors.x +
                                                                                   TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.x +
                                                                                   TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.x),
                     TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setY(aBrightLights[CurrentLight].Coors.y +
                                                                                   TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.y +
                                                                                   TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.y),
                     TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setZ(aBrightLights[CurrentLight].Coors.z +
                                                                                   TrafficLightsUp[Vertex] * aBrightLights[CurrentLight].Up.z +
                                                                                   TrafficLightsSide[Vertex] * aBrightLights[CurrentLight].Side.z));
                }

                for (Index = 0; Index < 12; Index++)
                    TempBufferRenderIndexList[TempBufferIndicesStored + Index] = TempBufferVerticesStored + TrafficLightIndices[Index];

                // the index count first
                TempBufferIndicesStored += 12;
                TempBufferVerticesStored += 6;
                break;
            case CBrightLight::TRAFFICLIGHT_GREEN_SMALL:
            case CBrightLight::TRAFFICLIGHT_ORANGE_SMALL:
            case CBrightLight::TRAFFICLIGHT_RED_SMALL:
            {
                static const float Size = 0.1f;

                for (Vertex = 0; Vertex < 8; Vertex++)
                {
                    float X = Size * (CMaths::Sin(Vertex * (PI / 4.0f)));
                    float Z = Size * CMaths::Cos(Vertex * (PI / 4.0f));
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setColor(Red, Green, Blue, Alpha);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setX(aBrightLights[CurrentLight].Coors.x + Z * aBrightLights[CurrentLight].Up.x +
                                                                                  X * aBrightLights[CurrentLight].Side.x);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setY(aBrightLights[CurrentLight].Coors.y + Z * aBrightLights[CurrentLight].Up.y +
                                                                                  X * aBrightLights[CurrentLight].Side.y);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + Vertex].setZ(aBrightLights[CurrentLight].Coors.z + Z * aBrightLights[CurrentLight].Up.z +
                                                                                  X * aBrightLights[CurrentLight].Side.z);
                }

                for (Index = 0; Index < 6; Index++)
                {
                    TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 0] = TempBufferVerticesStored;
                    TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 1] = TempBufferVerticesStored + Index + 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + Index * 3 + 2] = TempBufferVerticesStored + Index + 2;
                }

                TempBufferIndicesStored += 18;
                TempBufferVerticesStored += 8;
                break;
            }
        }
    }

    RenderOutGeometryBuffer();

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    NumBrightLights = 0;
}

void CBrightLights::RenderOutGeometryBuffer()
{
    if (TempBufferIndicesStored)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }

        TempBufferIndicesStored = TempBufferVerticesStored = 0;
    }
}

void CBrightLights::RegisterOne(CVector Coors, CVector Up, CVector Side, CVector Front, uint8 Type, uint8 Red, uint8 Green, uint8 Blue)
{
    if (Type == CBrightLight::NONE)
        return;

    if (NumBrightLights >= MAX_NUM_BRIGHTLIGHTS)
        return;

    aBrightLights[NumBrightLights].DistToCam = (Coors - TheCamera.GetPosition()).Magnitude();

    aBrightLights[NumBrightLights].DistToCam /= TheCamera.LODDistMultiplier;

    if (aBrightLights[NumBrightLights].DistToCam <= BRIGHTLIGHT_MAX_DIST)
    {
        aBrightLights[NumBrightLights].Coors = Coors;
        aBrightLights[NumBrightLights].Up = Up;
        aBrightLights[NumBrightLights].Side = Side;
        aBrightLights[NumBrightLights].Front = Front;
        aBrightLights[NumBrightLights].Type = Type;
        aBrightLights[NumBrightLights].Red = Red;
        aBrightLights[NumBrightLights].Green = Green;
        aBrightLights[NumBrightLights].Blue = Blue;
        NumBrightLights++;
    }
}

void CShinyTexts::Init()
{
    NumShinyTexts = 0;
}

void CShinyTexts::Render()
{
    uint8 Red, Green, Blue;
    int32 CurrentText;
    rw::Texture* pCurrentTex = NULL;

    if (NumShinyTexts == 0)
        return;

    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    for (CurrentText = 0; CurrentText < NumShinyTexts; CurrentText++)
    {
        if (TempBufferIndicesStored > TEMPBUFFERINDEXSIZE - 64 || TempBufferVerticesStored > TEMPBUFFERVERTSIZE - 64)
            RenderOutGeometryBuffer();

        Red = aShinyTexts[CurrentText].Red;
        Green = aShinyTexts[CurrentText].Green;
        Blue = aShinyTexts[CurrentText].Blue;

        switch (aShinyTexts[CurrentText].Type)
        {
            case 1: // CShinyText::HANDMAN
                if (pCurrentTex != gpHandManTex)
                {
                    RenderOutGeometryBuffer();
                    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpHandManTex->raster);
                    pCurrentTex = gpHandManTex;
                }

                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(aShinyTexts[CurrentText].Coors1.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(aShinyTexts[CurrentText].Coors1.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(aShinyTexts[CurrentText].Coors1.z);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(aShinyTexts[CurrentText].Tex1U);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(aShinyTexts[CurrentText].Tex1V);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(aShinyTexts[CurrentText].Coors2.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(aShinyTexts[CurrentText].Coors2.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(aShinyTexts[CurrentText].Coors2.z);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(aShinyTexts[CurrentText].Tex2U);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(aShinyTexts[CurrentText].Tex2V);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(aShinyTexts[CurrentText].Coors3.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(aShinyTexts[CurrentText].Coors3.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(aShinyTexts[CurrentText].Coors3.z);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(aShinyTexts[CurrentText].Tex3U);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(aShinyTexts[CurrentText].Tex3V);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(Red, Green, Blue, 255);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(aShinyTexts[CurrentText].Coors4.x);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(aShinyTexts[CurrentText].Coors4.y);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(aShinyTexts[CurrentText].Coors4.z);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(aShinyTexts[CurrentText].Tex4U);
                TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(aShinyTexts[CurrentText].Tex4V);

                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;

                TempBufferIndicesStored += 6;
                TempBufferVerticesStored += 4;
                break;
        }
    }

    RenderOutGeometryBuffer();

    NumShinyTexts = 0;

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
}

void CShinyTexts::RenderOutGeometryBuffer()
{
    if (TempBufferIndicesStored)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }

        TempBufferIndicesStored = TempBufferVerticesStored = 0;
    }
}

void CShinyTexts::RegisterOne(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, float Tex1U, float Tex1V, float Tex2U, float Tex2V, float Tex3U, float Tex3V,
                              float Tex4U, float Tex4V, uint8 Type, uint8 Red, uint8 Green, uint8 Blue, float Range)
{
    float Multiplier;

    if (NumShinyTexts >= MAX_NUM_SHINYTEXTS)
        return;

    aShinyTexts[NumShinyTexts].DistToCam = (Coors1 - TheCamera.GetPosition()).Magnitude();

    if (aShinyTexts[NumShinyTexts].DistToCam <= Range)
    {
        aShinyTexts[NumShinyTexts].Coors1 = Coors1;
        aShinyTexts[NumShinyTexts].Coors2 = Coors2;
        aShinyTexts[NumShinyTexts].Coors3 = Coors3;
        aShinyTexts[NumShinyTexts].Coors4 = Coors4;
        aShinyTexts[NumShinyTexts].Tex1U = Tex1U;
        aShinyTexts[NumShinyTexts].Tex1V = Tex1V;
        aShinyTexts[NumShinyTexts].Tex2U = Tex2U;
        aShinyTexts[NumShinyTexts].Tex2V = Tex2V;
        aShinyTexts[NumShinyTexts].Tex3U = Tex3U;
        aShinyTexts[NumShinyTexts].Tex3V = Tex3V;
        aShinyTexts[NumShinyTexts].Tex4U = Tex4U;
        aShinyTexts[NumShinyTexts].Tex4V = Tex4V;
        aShinyTexts[NumShinyTexts].Type = Type;
        aShinyTexts[NumShinyTexts].Red = Red;
        aShinyTexts[NumShinyTexts].Green = Green;
        aShinyTexts[NumShinyTexts].Blue = Blue;
        if (aShinyTexts[NumShinyTexts].DistToCam > Range * 0.5f)
        {
            Multiplier = 1.0f - (aShinyTexts[NumShinyTexts].DistToCam - Range * 0.5f) / (Range * 0.5f);
            aShinyTexts[NumShinyTexts].Red *= Multiplier;
            aShinyTexts[NumShinyTexts].Green *= Multiplier;
            aShinyTexts[NumShinyTexts].Blue *= Multiplier;
        }

        NumShinyTexts++;
    }
}

rw::Atomic* MarkerAtomicCB(rw::Atomic* pAtomic, void* pData)
{
    *(rw::Atomic**)pData = pAtomic;
    return pAtomic;
}

bool C3dMarker::AddMarker(uintptr_t nIdentifier, uint16 nType, float fSize, uint8 setr, uint8 setg, uint8 setb, uint8 seta, uint16 nPeriod, float fPulseFrac, int16 nRotRate)
{
    m_nIdentifier = nIdentifier;

    m_mat.SetUnity();

    rw::Atomic* pLoadedAtomic = NULL;
    if (nType == MARKER3D_TUBE)
    {
        FORLIST(lnk, C3dMarkers::m_pRpClumpArray[MARKER3D_CYLINDER2]->atomics) if (!MarkerAtomicCB(rw::Atomic::fromClump(lnk), &pLoadedAtomic)) break;
    }
    else if (nType == MARKER3D_ARROW2)
    {
        FORLIST(lnk, C3dMarkers::m_pRpClumpArray[MARKER3D_ARROW]->atomics) if (!MarkerAtomicCB(rw::Atomic::fromClump(lnk), &pLoadedAtomic)) break;
    }
    else
    {
        FORLIST(lnk, C3dMarkers::m_pRpClumpArray[nType]->atomics) if (!MarkerAtomicCB(rw::Atomic::fromClump(lnk), &pLoadedAtomic)) break;
    }

    rw::Atomic* pCurrentAtomic = pLoadedAtomic->clone();
    rw::Frame* pFrame = rw::Frame::create();

    pCurrentAtomic->setFrame(pFrame);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    rw::Geometry* pGeom = pCurrentAtomic->geometry;

    pGeom->flags = pGeom->flags | rw::Geometry::MODULATE;

    m_pRwObject = (rw::Object*)pCurrentAtomic;
    m_mat.Attach((&pCurrentAtomic->getFrame()->matrix), false);
    m_pMaterial = pGeom->matList.materials[0];

    m_fStdSize = m_fSize = fSize;
    rwColour.red = setr;
    rwColour.green = setg;
    rwColour.blue = setb;
    rwColour.alpha = seta;
    m_nPulsePeriod = nPeriod;
    m_fPulseFraction = fPulseFrac;
    m_nRotateRate = nRotRate;
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_nType = nType;
    m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
    m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

    return m_pRwObject != NULL;
}

void C3dMarker::DeleteMarkerObject()
{
    m_nIdentifier = 0;
    m_nStartTime = 0;
    m_bIsUsed = false;
    m_bIsActive = false;
    m_nType = MARKER3D_FREE;

    rw::Frame* pFrame = ((rw::Atomic*)m_pRwObject)->getFrame();
    ((rw::Atomic*)m_pRwObject)->destroy();
    pFrame->destroy();
    m_pRwObject = NULL;
}

void C3dMarker::Render()
{
    // the alpha used last, which the next marker's is nudged away from
    static uint8 nLastMarkerAlpha = 255;

    if (m_pRwObject == NULL)
        return;

    if (m_nType == MARKER3D_CYLINDER2)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    }
    else
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    }

    m_mat.UpdateRW();

    CMatrix matrix;
    matrix.Attach(m_mat.m_pRwMat, false);

    if (m_nType == MARKER3D_TORUS || m_nType == MARKER3D_ARROW2)
    {
        CMatrix aMat;
        aMat.SetUnity();

        if (!(m_normal.x == 0.0f && m_normal.y == 0.0f && m_normal.z == 1.0f))
        {
            CVector vec, vec2, z_vec;
            z_vec.x = 0.0f;
            z_vec.y = 0.0f;
            z_vec.z = 1.0f;
            vec = CrossProduct(z_vec, m_normal);
            vec.Normalise();
            vec2 = CrossProduct(m_normal, vec);
            vec2.Normalise();

            aMat.xx = vec.x;
            aMat.xy = vec2.x;
            aMat.xz = m_normal.x;

            aMat.yx = vec.y;
            aMat.yy = vec2.y;
            aMat.yz = m_normal.y;

            aMat.zx = vec.z;
            aMat.zy = vec2.z;
            aMat.zz = m_normal.z;
        }

        matrix *= aMat;
    }

    matrix.Scale(m_fSize);
    if (m_nType == MARKER3D_TUBE)
        matrix.Scale(1.0f, 1.0f, 20.0f);

    matrix.UpdateRW();
    (((rw::Atomic*)m_pRwObject)->getFrame())->updateObjects();

    if (m_nType == MARKER3D_ARROW || m_nType == MARKER3D_CONE || m_nType == MARKER3D_CONE_NO_COLLISION)
    {
        rwColour.alpha = 255;
    }

    if (rwColour.alpha == nLastMarkerAlpha)
    {
        if (rwColour.alpha > 127)
            rwColour.alpha--;
        else
            rwColour.alpha++;
    }
    nLastMarkerAlpha = rwColour.alpha;

    m_pMaterial->color = rwColour;

    SetBrightMarkerColours(m_fBrightness);

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);

    if (m_nType == MARKER3D_ARROW2)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    }

    ((rw::Atomic*)m_pRwObject)->render();

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);

    ReSetAmbientAndDirectionalColours();
}

void C3dMarker::UpdateZCoordinate(CVector vecTempPlayerPos, float fSize)
{
    if (IsZCoordinateUpToDate())
        return;

    if ((vecTempPlayerPos.x - m_mat.tx) * (vecTempPlayerPos.x - m_mat.tx) + (vecTempPlayerPos.y - m_mat.ty) * (vecTempPlayerPos.y - m_mat.ty) < 10000.0f &&
        CColStore::HasCollisionLoaded(m_mat.GetTranslate(), 0))
    {
        bool bFoundGround;
        float GroundZ = CWorld::FindGroundZFor3DCoord(m_mat.tx, m_mat.ty, m_mat.tz + 1.0f, &bFoundGround, NULL);

        if (bFoundGround)
            m_mat.tz = GroundZ - fSize * 0.05f;

        m_LastMapReadX = m_mat.tx;
        m_LastMapReadY = m_mat.ty;
    }
}

void C3dMarker::SetZCoordinateIfNotUpToDate(float NewZ)
{
    if (!IsZCoordinateUpToDate())
    {
        m_mat.tz = NewZ;
    }
}

bool C3dMarker::IsZCoordinateUpToDate()
{
    if (m_LastMapReadX == (int16)m_mat.tx && m_LastMapReadY == (int16)m_mat.ty)
        return true;
    return false;
}

void C3dMarkers::Init()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        m_aMarkerArray[i].m_pRwObject = NULL;
        m_aMarkerArray[i].m_nType = MARKER3D_FREE;
        m_aMarkerArray[i].m_bIsUsed = false;
        m_aMarkerArray[i].m_bIsActive = false;
        m_aMarkerArray[i].m_nIdentifier = 0;
        m_aMarkerArray[i].rwColour.red = 255;
        m_aMarkerArray[i].rwColour.green = 255;
        m_aMarkerArray[i].rwColour.blue = 255;
        m_aMarkerArray[i].rwColour.alpha = 255;
        m_aMarkerArray[i].m_nPulsePeriod = 1024;
        m_aMarkerArray[i].m_nRotateRate = 5;
        m_aMarkerArray[i].m_nStartTime = 0;
        m_aMarkerArray[i].m_fPulseFraction = MARKER3D_DEFAULT_PULSE_FRACTION;
        m_aMarkerArray[i].m_fStdSize = 1.0f;
        m_aMarkerArray[i].m_fSize = 1.0f;
        m_aMarkerArray[i].m_fBrightness = 1.0f;
        m_aMarkerArray[i].m_fCameraRange = 0.0f;
        m_aMarkerArray[i].m_normal.x = 0.0f;
        m_aMarkerArray[i].m_normal.y = 0.0f;
        m_aMarkerArray[i].m_normal.z = 1.0f;
        m_aMarkerArray[i].m_LastMapReadX = 30000;
        m_aMarkerArray[i].m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
        m_aMarkerArray[i].m_lastPosition = CVector(0.0f, 0.0f, 0.0f);
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
        m_pRpClumpArray[i] = NULL;

    NumActiveMarkers = 0;

    m_angleDiamond = 0.0f;

    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    m_pRpClumpArray[MARKER3D_CYLINDER2] = LoadMarker("cylinder");

    m_pRpClumpArray[MARKER3D_TORUS] = LoadMarker("hoop");

    m_pRpClumpArray[MARKER3D_CONE] = m_pRpClumpArray[MARKER3D_CONE_NO_COLLISION] = m_pRpClumpArray[MARKER3D_ARROW] = LoadMarker("diamond_3");

    CTxdStore::PopCurrentTxd();
}

rw::Atomic* RemoveRefsCB(rw::Atomic* pAtomic, void* data)
{
    CVisibilityPlugins::GetModelInfo(pAtomic)->RemoveRef();
    return pAtomic;
}

void RemoveRefsForAtomic(rw::Clump* pClump)
{
    FORLIST(lnk, pClump->atomics) if (!RemoveRefsCB(rw::Atomic::fromClump(lnk), NULL)) break;
}

void C3dMarkers::Shutdown()
{
    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (m_aMarkerArray[i].m_pRwObject)
            m_aMarkerArray[i].DeleteMarkerObject();
    }

    for (int32 i = 0; i < MARKER3D_NUM; i++)
    {
        if (m_pRpClumpArray[i])
        {
            RemoveRefsForAtomic(m_pRpClumpArray[i]);

            m_pRpClumpArray[i]->destroy();

            for (int32 j = 0; j < MARKER3D_NUM; j++)
            {
                if (i != j && m_pRpClumpArray[j] == m_pRpClumpArray[i])
                    m_pRpClumpArray[j] = NULL;
            }

            m_pRpClumpArray[i] = NULL;
        }
    }
}

void C3dMarkers::Update()
{
    m_angleDiamond += 5.0f * CTimer::GetTimeStep();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker* pMarker = &m_aMarkerArray[i];
        if (pMarker->m_bIsUsed)
        {
            pMarker->m_mat.UpdateRW();
            ((rw::Frame*)pMarker->m_pRwObject->parent)->updateObjects();
            pMarker->m_bIsActive = true;
        }
    }
}

void C3dMarkers::Render()
{
    NumActiveMarkers = 0;

    ActivateDirectional();

    static rw::RGBAf AmbientL;
    static rw::RGBAf DirectL;

    SetAmbientColours(&AmbientL);
    SetDirectionalColours(&DirectL);

    User3dMarkersDraw();

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        C3dMarker* pMarker = &m_aMarkerArray[i];

        if (pMarker->m_bIsActive)
        {
            if ((pMarker->m_fCameraRange < MARKER3D_RENDER_RANGE || IgnoreRenderLimit || pMarker->m_nType == MARKER3D_TORUS) &&
                TheCamera.IsSphereVisible2d(pMarker->m_mat.GetTranslate(), 2.0f))
            {
                pMarker->Render();
            }

            pMarker->m_bIsUsed = false;
            pMarker->m_bIsActive = false;
            NumActiveMarkers++;
        }
        else if (pMarker->m_pRwObject)
        {
            pMarker->DeleteMarkerObject();
        }
    }

    DirectionArrowsDraw();
}

rw::Clump* C3dMarkers::LoadMarker(const char* name)
{
    rw::Atomic* pAtomic;
    rw::Clump* pClump;
    rw::Frame* pFrame;

    int index;
    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(name, &index);
    CStreaming::RequestModel(index, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    pAtomic = (rw::Atomic*)pModelInfo->CreateInstance();
    pModelInfo->AddRef();

    // silentpatch: coloured by its material, else the direction arrows came out white until a 3d marker set it on the
    // geometry they share
    pAtomic->geometry->flags |= rw::Geometry::MODULATE;

    pClump = rw::Clump::create();

    pFrame = pAtomic->getFrame();

    pFrame->matrix.setIdentity();
    pFrame->updateObjects();

    pClump->addAtomic(pAtomic);
    pClump->setFrame(pFrame);

    return pClump;
}

void C3dMarkers::ForceRender(bool value)
{
    IgnoreRenderLimit = value;
}

void C3dMarkers::PlaceMarkerCone(uintptr_t nIdentifier, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac, int16 nRotRate,
                                 bool useCollision)
{
    float minMarkerDistance = 1.6f;

    float distMarker = (vecPosition - TheCamera.GetPosition()).Magnitude();
    if (distMarker < minMarkerDistance)
        return;

    a = m_colDiamond.alpha;

    if (useCollision)
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0, 0.0f, 0.0f, 0.0f, false);
    }
    else
    {
        PlaceMarker(nIdentifier, MARKER3D_CONE_NO_COLLISION, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 0, 0.0f, 0.0f, 0.0f, false);
    }
}

C3dMarker* C3dMarkers::PlaceMarker(uintptr_t nIdentifier, uint16 nType, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                   int16 nRotRate, float normalX, float normalY, float normalZ, bool zCheck)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    float fSizeMult = 0.0f;
    C3dMarker* pMarker = NULL;

    float fWaterLevel;
    bool bFoundWaterHeight = false;

    float fCamRange = (vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) + (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y);
    fCamRange = CMaths::Sqrt(fCamRange);

    if (nType == MARKER3D_TUBE)
        fCamRange *= 0.25f;

    if (nType != MARKER3D_ARROW && nType != MARKER3D_CYLINDER2 && nType != MARKER3D_TUBE && nType != MARKER3D_ARROW2 && nType != MARKER3D_TORUS && nType != MARKER3D_CONE &&
        nType != MARKER3D_CONE_NO_COLLISION)
        return NULL;

    for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
    {
        if (!m_aMarkerArray[i].m_bIsUsed && m_aMarkerArray[i].m_nIdentifier == nIdentifier)
        {
            pMarker = &m_aMarkerArray[i];
            break;
        }
    }

    if (pMarker == NULL)
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (m_aMarkerArray[i].m_nType == MARKER3D_FREE)
            {
                pMarker = &m_aMarkerArray[i];
                break;
            }
        }
    }

    if (pMarker == NULL && (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION))
    {
        for (int32 i = 0; i < MAX_NUM_3DMARKERS; i++)
        {
            if (fCamRange < m_aMarkerArray[i].m_fCameraRange && (m_aMarkerArray[i].m_nType == MARKER3D_ARROW || m_aMarkerArray[i].m_nType == MARKER3D_ARROW2 ||
                                                                 m_aMarkerArray[i].m_nType == MARKER3D_CONE || m_aMarkerArray[i].m_nType == MARKER3D_CONE_NO_COLLISION))
            {
                if (!pMarker || m_aMarkerArray[i].m_fCameraRange > pMarker->m_fCameraRange)
                    pMarker = &m_aMarkerArray[i];
            }
        }

        if (pMarker)
            pMarker->m_nType = MARKER3D_FREE;
    }

    if (pMarker == NULL)
        return pMarker;

    pMarker->m_fCameraRange = fCamRange;
    if (pMarker->m_nIdentifier == nIdentifier && pMarker->m_nType == nType)
    {
        if (nType == MARKER3D_ARROW || nType == MARKER3D_CONE)
        {
            float radius = ((rw::Atomic*)pMarker->m_pRwObject)->boundingSphere.radius;

            if (pMarker->m_lastPosition.MagnitudeSqr() < 0.0001f || CTimer::GetTimeInMilliseconds() - pMarker->m_OnScreenTestTime >= 2000)
            {
                pMarker->m_OnScreenTestTime = CTimer::GetTimeInMilliseconds();

                if (pMarker->m_lastPosition != vecPosition)
                {
                    pMarker->m_lastPosition = vecPosition;

                    CVector bottom = vecPosition - CVector(0.0f, 0.0f, 1.5f);
                    CVector top = vecPosition;
                    CColPoint cp;
                    CEntity* pEntity;

                    if (CWorld::ProcessLineOfSight(bottom, top, cp, pEntity, true, false, false, false, false, false, false, false))
                        pMarker->m_roofHeight = cp.GetPosition().z;
                    else
                        pMarker->m_roofHeight = MARKER3D_NO_ROOF_HEIGHT;
                }
            }

            if (pMarker->m_roofHeight < MARKER3D_NO_ROOF_HEIGHT)
            {
                fSize *= 0.5f;
                vecPosition.z = pMarker->m_roofHeight - radius * 0.1f;
            }
        }

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (pMarker->m_roofHeight < MARKER3D_NO_ROOF_HEIGHT)
                vecPosition.z += 0.15f * CMaths::Sin(DEGTORAD(m_angleDiamond));
            else
                vecPosition.z += 0.3f * CMaths::Sin(DEGTORAD(m_angleDiamond));
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < MARKER3D_SHRINK_FAR_RANGE)
            {
                if (fCamRange > MARKER3D_SHRINK_NEAR_RANGE)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (MARKER3D_SHRINK_FAR_RANGE - fCamRange) / (MARKER3D_SHRINK_FAR_RANGE - MARKER3D_SHRINK_NEAR_RANGE);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != MARKER3D_ARROW2)
        {
            if (fCamRange < fSize + MARKER3D_FADE_RANGE)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha = a * (1.0f - (1.0f - 0.65f) * (fSize + MARKER3D_FADE_RANGE - fCamRange) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }

        pMarker->m_fSize = pMarker->m_fStdSize - pMarker->m_fStdSize * fPulseFrac * CMaths::Sin(fSizeMult);

        if (pMarker->m_nRotateRate)
        {
            CVector vecBackUp = pMarker->m_mat.GetTranslate();
            pMarker->m_mat.RotateZ(DEGTORAD(CTimer::GetTimeStep() * pMarker->m_nRotateRate));
            pMarker->m_mat.tx = vecBackUp.x;
            pMarker->m_mat.ty = vecBackUp.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecBackUp.z);
        }

        if (nType == MARKER3D_ARROW || nType == MARKER3D_CYLINDER2 || nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            pMarker->SetZCoordinateIfNotUpToDate(vecPosition.z);
        }

        if (nType == MARKER3D_TORUS || nType == MARKER3D_TUBE)
        {
            pMarker->m_mat.tx = vecPosition.x;
            pMarker->m_mat.ty = vecPosition.y;
            if (nType == MARKER3D_TUBE && zCheck)
            {
                if (!pMarker->IsZCoordinateUpToDate())
                    pMarker->m_mat.tz = vecPosition.z;

                pMarker->UpdateZCoordinate(vecPosition, 10.0f);
            }
            else
            {
                pMarker->m_mat.tz = vecPosition.z;
            }
        }
        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz, &fWaterLevel, NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_normal.x = normalX;
        pMarker->m_normal.y = normalY;
        pMarker->m_normal.z = normalZ;
        pMarker->m_bIsUsed = true;
        return pMarker;
    }
    else
    {
        if (pMarker->m_nIdentifier)
            pMarker->DeleteMarkerObject();

        pMarker->m_LastMapReadX = 30000;

        if (nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
            vecPosition.z += 0.3f * CMaths::Sin(DEGTORAD(m_angleDiamond));

        pMarker->m_mat.SetTranslate(vecPosition);
        pMarker->AddMarker(nIdentifier, nType, fSize, r, g, b, a, nPeriod, fPulseFrac, nRotRate);

        if (nType == MARKER3D_CYLINDER2)
        {
            bFoundWaterHeight = false;
            if (CWaterLevel::GetWaterLevelNoWaves(pMarker->m_mat.tx, pMarker->m_mat.ty, pMarker->m_mat.tz, &fWaterLevel, NULL, NULL))
            {
                if (fWaterLevel >= pMarker->m_mat.tz)
                {
                    pMarker->m_mat.tz = fWaterLevel;
                    bFoundWaterHeight = true;
                }
            }

            if (!bFoundWaterHeight)
                pMarker->UpdateZCoordinate(vecTempPlayerPos, fSize);
        }

        pMarker->m_mat.UpdateRW();

        if (nType == MARKER3D_ARROW || nType == MARKER3D_ARROW2 || nType == MARKER3D_CONE || nType == MARKER3D_CONE_NO_COLLISION)
        {
            if (fCamRange < MARKER3D_SHRINK_FAR_RANGE)
            {
                if (fCamRange > MARKER3D_SHRINK_NEAR_RANGE)
                    pMarker->m_fStdSize = fSize - fSize * 0.3f * (MARKER3D_SHRINK_FAR_RANGE - fCamRange) / (MARKER3D_SHRINK_FAR_RANGE - MARKER3D_SHRINK_NEAR_RANGE);
                else
                    pMarker->m_fStdSize = fSize - fSize * 0.3f;
            }
            else
                pMarker->m_fStdSize = fSize;
        }

        if (nType != MARKER3D_ARROW2)
        {
            if (fCamRange < fSize + MARKER3D_FADE_RANGE)
            {
                if (fCamRange > fSize + 1.0f)
                    pMarker->rwColour.alpha = a * (1.0f - (1.0f - 0.65f) * (fSize + MARKER3D_FADE_RANGE - fCamRange) / 11.0f);
                else
                    pMarker->rwColour.alpha = a * 0.65f;
            }
            else
                pMarker->rwColour.alpha = a;
        }
    }

    pMarker->m_normal.x = normalX;
    pMarker->m_normal.y = normalY;
    pMarker->m_normal.z = normalZ;
    pMarker->m_bIsUsed = true;

    return pMarker;
}

C3dMarker* C3dMarkers::PlaceMarkerSet(uintptr_t nIdentifier, uint16 nType, CVector& vecPosition, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod, float fPulseFrac,
                                      int16 nRotRate)
{
    a = a / 3.0f;

    C3dMarker* pMarker = PlaceMarker(nIdentifier, nType, vecPosition, fSize, r, g, b, a, nPeriod, fPulseFrac, 1, 0.0f, 0.0f, 0.0f, false);

    return pMarker;
}

void CCheckpoint::Render()
{
    switch (m_nType)
    {
        case CHECKPOINT_TUBE:
        case CHECKPOINT_ENDTUBE:
        case CHECKPOINT_EMPTYTUBE:
        {
            float fWaterLevel;
            bool zCheck = true;

            if (CWaterLevel::GetWaterLevelNoWaves(m_pos.x, m_pos.y, m_pos.z, &fWaterLevel, NULL, NULL))
            {
                if (fWaterLevel >= m_pos.z)
                {
                    m_pos.z = fWaterLevel;
                    zCheck = false;
                }
            }

            int32 arrowRed = 255;
            int32 arrowGreen = 64;
            int32 arrowBlue = 64;
            int32 arrowAlpha = 255;

            int32 cylinderRed = rwColour.red;
            int32 cylinderGreen = rwColour.green;
            int32 cylinderBlue = rwColour.blue;
            int32 cylinderAlpha = 128;

            bool bRenderArrow = false;

            CVector aPos = m_pos;
            aPos.z += 3.0f;
            if (m_nType == CHECKPOINT_ENDTUBE)
            {
                rw::SetRenderStatePtr(rw::TEXTURERASTER, gpFinishFlagTex->raster);
                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
                rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                rw::SetRenderState(rw::VERTEXALPHA, TRUE);
                rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::WRAP);

                rw::V3d ScreenCoors;
                float ScaleX, ScaleY;

                if (CSprite::CalcScreenCoors(aPos, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, m_fSize * ScaleX * 0.5f, m_fSize * ScaleY * 0.5f, rwColour.red, rwColour.green,
                                                rwColour.blue, 255, 1.0f / ScreenCoors.z, rwColour.alpha, 0, 0);
                }

                rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
                rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
                rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                rw::SetRenderState(rw::VERTEXALPHA, FALSE);
            }
            else
            {
                bRenderArrow = true;
            }

            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TUBE, m_pos, m_fSize * 1.5f, cylinderRed, cylinderGreen, cylinderBlue, cylinderAlpha, m_nPulsePeriod, m_fPulseFraction,
                                    1, 0.0f, 0.0f, 0.0f, zCheck);

            if (bRenderArrow == true)
            {
                if (m_nType == CHECKPOINT_TUBE)
                {
                    C3dMarkers::DirectionArrowSet(m_pos, m_fSize * 0.625f, arrowRed, arrowGreen, arrowBlue, arrowAlpha, -m_pointDir.x, -m_pointDir.y, -m_pointDir.z);
                }
            }
            break;
        }
        case CHECKPOINT_TORUS:
            if ((FindPlayerCoors() - m_pos).Magnitude() >= 2.0f * m_fSize)
            {
                C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green, rwColour.blue, rwColour.alpha, m_nPulsePeriod,
                                        m_fPulseFraction, m_nRotateRate, m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
            }
            break;
        case CHECKPOINT_TORUSTHROUGH:
        {
            CVector pos;
            for (int32 i = 1; i < 4; i++)
            {
                pos = m_pos + (float)i * m_pointDir * m_multiSize;
                C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, pos, m_fSize, rwColour.red, rwColour.green, rwColour.blue, rwColour.alpha - 16 * i, m_nPulsePeriod,
                                        m_fPulseFraction, m_nRotateRate, m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
            }
        }
        case CHECKPOINT_TORUS_NOFADE:
        case CHECKPOINT_TORUSROT:
        case CHECKPOINT_TORUS_UPDOWN:
        case CHECKPOINT_TORUS_DOWN:
            C3dMarkers::PlaceMarker(m_nIdentifier, MARKER3D_TORUS, m_pos, m_fSize, rwColour.red, rwColour.green, rwColour.blue, rwColour.alpha, m_nPulsePeriod, m_fPulseFraction,
                                    m_nRotateRate, m_pointDir.x, m_pointDir.y, m_pointDir.z, false);
            break;
    }
}

void CCheckpoints::Init()
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        m_aCheckPtArray[i].m_nType = CHECKPOINT_FREE;
        m_aCheckPtArray[i].m_bIsUsed = false;
        m_aCheckPtArray[i].m_nIdentifier = 0;
        m_aCheckPtArray[i].rwColour.red = 255;
        m_aCheckPtArray[i].rwColour.green = 255;
        m_aCheckPtArray[i].rwColour.blue = 255;
        m_aCheckPtArray[i].rwColour.alpha = 255;
        m_aCheckPtArray[i].m_nPulsePeriod = 1024;
        m_aCheckPtArray[i].m_nRotateRate = 5;
        m_aCheckPtArray[i].m_pos.x = 0.0f;
        m_aCheckPtArray[i].m_pos.y = 0.0f;
        m_aCheckPtArray[i].m_pos.z = 0.0f;
        m_aCheckPtArray[i].m_pointDir.x = 0.0f;
        m_aCheckPtArray[i].m_pointDir.y = 0.0f;
        m_aCheckPtArray[i].m_pointDir.z = 0.0f;
        m_aCheckPtArray[i].m_fPulseFraction = MARKER3D_DEFAULT_PULSE_FRACTION;
        m_aCheckPtArray[i].m_fSize = 1.0f;
        m_aCheckPtArray[i].m_fCameraRange = 0.0f;
        m_aCheckPtArray[i].m_multiSize = 0.0f;
        m_aCheckPtArray[i].m_rotFlag = true;
    }

    NumActiveCPts = 0;
}

void CCheckpoints::UpdatePos(uint32 nIdentifier, CVector& newPos)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            m_aCheckPtArray[i].m_pos.x = newPos.x;
            m_aCheckPtArray[i].m_pos.y = newPos.y;
            if (m_aCheckPtArray[i].m_nType == 7)
                m_aCheckPtArray[i].m_pos.z = newPos.z + m_aCheckPtArray[i].m_multiSize;
            else if (m_aCheckPtArray[i].m_nType != 8)
                m_aCheckPtArray[i].m_pos.z = newPos.z;
            return;
        }
    }
}

void CCheckpoints::SetHeading(uint32 nIdentifier, float fHeading)
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            CVector* pVec = &m_aCheckPtArray[i].m_pointDir;

            pVec->x = cos(DEGTORAD(fHeading));
            pVec->y = sin(DEGTORAD(fHeading));
            pVec->Normalise();

            return;
        }
    }
}

void CCheckpoints::Update()
{
    CVector playerPos = FindPlayerCoors();

    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUSROT)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.5f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < -0.5f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            if (m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_multiSize = 0.1f;
            else
                m_aCheckPtArray[i].m_multiSize = -0.1f;

            m_aCheckPtArray[i].m_pointDir.x += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.y += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.z += m_aCheckPtArray[i].m_multiSize;
            m_aCheckPtArray[i].m_pointDir.Normalise();
        }

        if (m_aCheckPtArray[i].m_nType == CHECKPOINT_TORUSTHROUGH)
        {
            if (m_aCheckPtArray[i].m_multiSize > 0.75f && m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = false;
            if (m_aCheckPtArray[i].m_multiSize < 0.0f && !m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_rotFlag = true;
            if (m_aCheckPtArray[i].m_rotFlag)
                m_aCheckPtArray[i].m_multiSize += 0.01f;
            else
                m_aCheckPtArray[i].m_multiSize -= 0.01f;

            if (m_aCheckPtArray[i].m_multiSize < 0.0f)
                m_aCheckPtArray[i].m_nType = CHECKPOINT_FREE;
        }
        if (m_aCheckPtArray[i].m_nType == 7)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            if (x < 0.0f)
                x *= -1.0f;
            if (y < 0.0f)
                y *= -1.0f;
            if ((x * x + y * y) <= (m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize))
            {
                m_aCheckPtArray[i].m_nType = 8;
                m_aCheckPtArray[i].m_multiSize = -0.1f;
            }
            else
            {
                if (m_aCheckPtArray[i].m_multiSize > 0.2f && m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = false;
                if (m_aCheckPtArray[i].m_multiSize < -0.2f && !m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_rotFlag = true;
                if (m_aCheckPtArray[i].m_rotFlag)
                    m_aCheckPtArray[i].m_multiSize += 0.02f;
                else
                    m_aCheckPtArray[i].m_multiSize -= 0.02f;

                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
            }
        }
        if (m_aCheckPtArray[i].m_nType == 8)
        {
            float x = playerPos.x - m_aCheckPtArray[i].m_pos.x;
            float y = playerPos.y - m_aCheckPtArray[i].m_pos.y;
            if (x < 0.0f)
                x *= -1.0f;
            if (y < 0.0f)
                y *= -1.0f;
            if ((x * x + y * y) > (m_aCheckPtArray[i].m_fSize * m_aCheckPtArray[i].m_fSize))
            {
                m_aCheckPtArray[i].m_nType = 7;
                m_aCheckPtArray[i].m_rotFlag = true;
                m_aCheckPtArray[i].m_multiSize = 0.02f;
            }

            if (m_aCheckPtArray[i].m_pos.z > (playerPos.z - 0.75f))
                m_aCheckPtArray[i].m_pos.z += m_aCheckPtArray[i].m_multiSize;
        }
    }
}

void CCheckpoints::Render()
{
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed)
        {
            m_aCheckPtArray[i].Render();
        }
    }

    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

CCheckpoint* CCheckpoints::PlaceMarker(uint32 nIdentifier, uint16 nType, CVector& vecPosition, CVector& pointDir, float fSize, uint8 r, uint8 g, uint8 b, uint8 a, uint16 nPeriod,
                                       float fPulseFrac, int16 nRotRate)
{
    const CVector vecTempPlayerPos = FindPlayerCentreOfWorld(0);
    CCheckpoint* pCP = NULL;
    float dist;
    int32 i;

    float fCamRange = (vecPosition.x - vecTempPlayerPos.x) * (vecPosition.x - vecTempPlayerPos.x) + (vecPosition.y - vecTempPlayerPos.y) * (vecPosition.y - vecTempPlayerPos.y);
    fCamRange = CMaths::Sqrt(fCamRange);

    for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        if (m_aCheckPtArray[i].m_bIsUsed && m_aCheckPtArray[i].m_nIdentifier == nIdentifier)
        {
            pCP = &m_aCheckPtArray[i];

            if (nType == CHECKPOINT_TORUS || nType == CHECKPOINT_TORUSROT || nType == CHECKPOINT_TORUS_UPDOWN)
            {
                dist =
                    (vecPosition.x - FindPlayerCoors().x) * (vecPosition.x - FindPlayerCoors().x) + (vecPosition.y - FindPlayerCoors().y) * (vecPosition.y - FindPlayerCoors().y);
                dist = CMaths::Sqrt(dist);

                if (dist < 2.0f)
                {
                    if (nType == CHECKPOINT_TORUS_UPDOWN)
                        nType = CHECKPOINT_TORUS_DOWN;
                    else
                        nType = CHECKPOINT_TORUSTHROUGH;
                }
            }
            break;
        }
    }

    if (pCP == NULL)
    {
        for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
        {
            if (m_aCheckPtArray[i].m_nType == CHECKPOINT_FREE)
            {
                pCP = &m_aCheckPtArray[i];
                break;
            }
        }

        if (pCP == NULL)
        {
            for (i = 0; i < MAX_NUM_CHECKPOINTS; i++)
            {
                if (fCamRange < m_aCheckPtArray[i].m_fCameraRange)
                {
                    if (!pCP || m_aCheckPtArray[i].m_fCameraRange > pCP->m_fCameraRange)
                        pCP = &m_aCheckPtArray[i];
                }
            }

            if (pCP != NULL)
                pCP->m_nType = CHECKPOINT_FREE;
        }
    }

    if (pCP != NULL)
    {
        pCP->m_fCameraRange = fCamRange;
        pCP->m_fSize = fSize;
        pCP->rwColour.red = r;
        pCP->rwColour.green = g;
        pCP->rwColour.blue = b;
        pCP->rwColour.alpha = a;
        pCP->m_nRotateRate = nRotRate;
        pCP->m_pos = vecPosition;
        pCP->m_pointDir = pointDir;
        pCP->m_bIsUsed = true;
        pCP->m_nIdentifier = nIdentifier;
        pCP->m_nType = nType;
        pCP->m_nPulsePeriod = nPeriod;
        pCP->m_fPulseFraction = fPulseFrac;
        pCP->m_pointDir -= pCP->m_pos;
        pCP->m_pointDir.Normalise();
    }

    return pCP;
}

void CCheckpoints::DeleteCP(uint32 nIdentifier, uint16 nType)
{
    CCheckpoint* pCP;
    for (int32 i = 0; i < MAX_NUM_CHECKPOINTS; i++)
    {
        pCP = &m_aCheckPtArray[i];
        if (pCP->m_bIsUsed)
        {
            if (pCP->m_nIdentifier == nIdentifier && pCP->m_nType == nType)
            {
                pCP->m_bIsUsed = false;
                pCP->m_nType = CHECKPOINT_FREE;
                pCP->m_nIdentifier = 0;
            }
        }
    }
}

CVector CMirrors::MirrorNormal;

void CMirrors::ShutDown()
{
    if (pBuffer)
    {
        pBuffer->destroy();
        pBuffer = NULL;
    }
    if (pZBuffer)
    {
        pZBuffer->destroy();
        pZBuffer = NULL;
    }

    TypeOfMirror = MIRTYPE_NONE;
    MirrorFlags = MIRROR_FLAGS_NONE;
}

void CMirrors::Init()
{
    ShutDown();
}

void CMirrors::BeforeConstructRenderList()
{
    ZoneScopedN("CMirrors::BeforeConstructRenderList");
    bool bMirrorsGoingOn = false;
    CMirrorAttributeZone* pMirrorZone;

    if (d3dRestored)
    {
        d3dRestored = false;
        Init();
    }

    CVehicle* pPlayerVehicle = FindPlayerVehicle();

    if (pPlayerVehicle && (pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pPlayerVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
    {
        pMirrorZone = NULL;
    }
    else
    {
        pMirrorZone = CCullZones::FindMirrorAttributesForCoors(TheCamera.GetPosition());
    }

    if (pMirrorZone)
    {
        bMirrorsGoingOn = true;
        if (pMirrorZone->Flags & 2)
        {
            bMirrorsGoingOn = false;
            for (int32 S = 0; S < 2; S++)
            {
                TheCamera.m_bMirrorActive = false;
                if (TheCamera.IsSphereVisible(CVector((Screens8Track[S].x1 + Screens8Track[S].x2 + Screens8Track[S].x3 + Screens8Track[S].x4) * 0.25f,
                                                      (Screens8Track[S].y1 + Screens8Track[S].y2 + Screens8Track[S].y3 + Screens8Track[S].y4) * 0.25f,
                                                      (Screens8Track[S].z1 + Screens8Track[S].z2 + Screens8Track[S].z3 + Screens8Track[S].z4) * 0.25f),
                                              8.0f))
                {
                    bMirrorsGoingOn = true;
                }
            }
        }
    }

    if (bMirrorsGoingOn)
    {
        MirrorV = pMirrorZone->MirrorV;
        MirrorNormal = CVector(pMirrorZone->MirrorNormalX / 100.0f, pMirrorZone->MirrorNormalY / 100.0f, pMirrorZone->MirrorNormalZ / 100.0f);
        MirrorFlags = pMirrorZone->Flags;

        if (ABS(MirrorNormal.z) > 0.7f)
            TypeOfMirror = MIRTYPE_FLOOR;
        else
            TypeOfMirror = MIRTYPE_WALL;

        CreateBuffer();
    }
    else
    {
        TypeOfMirror = MIRTYPE_NONE;
        Init();
    }

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        CMatrix CamMatrix;
        BuildCameraMatrixForScreens(&CamMatrix);
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, &CamMatrix);
    }
    else
    {
        TheCamera.DealWithMirrorBeforeConstructRenderList(bMirrorsGoingOn, MirrorNormal, MirrorV, NULL);
    }
}

void CMirrors::BeforeMainRender()
{
    ZoneScopedN("CMirrors::BeforeMainRender");
    if (TypeOfMirror)
    {
        rw::Raster* OldRaster = Scene.camera->frameBuffer;
        rw::Raster* OldZRaster = Scene.camera->zBuffer;
        Scene.camera->frameBuffer = pBuffer;
        Scene.camera->zBuffer = pZBuffer;

        TheCamera.SetCameraUpForMirror();

        rw::RGBA ClearColor = {0, 0, 0, 255};

        if (AreStencilShadowsEnabled())
            Scene.camera->clear(&ClearColor, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ | rw::Camera::CLEARSTENCIL);
        else
            Scene.camera->clear(&ClearColor, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);

        if (!RsCameraBeginUpdate(Scene.camera))
            return;
        {
            bRenderingReflection = true;
            DefinedState();

            RenderScene();

            CVisibilityPlugins::RenderWeaponPedsForPC();
            CVisibilityPlugins::ResetWeaponPedsForPC();

            bRenderingReflection = false;

            Scene.camera->endUpdate();

            Scene.camera->frameBuffer = OldRaster;
            Scene.camera->zBuffer = OldZRaster;

            TheCamera.RestoreCameraAfterMirror();
        }
    }
}

void CMirrors::CreateBuffer()
{
    if (pBuffer == NULL)
    {
        int32 depth = Scene.camera->frameBuffer->depth;

        bool bBuffersAllocated = false;

        if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            pBuffer = rw::Raster::create(1024, 512, depth, rw::Raster::CAMERATEXTURE);
            if (pBuffer)
            {
                pZBuffer = rw::Raster::create(1024, 512, depth, rw::Raster::ZBUFFER);
                if (pZBuffer)
                {
                    bBuffersAllocated = true;
                }
                else
                {
                    pBuffer->destroy();
                    pBuffer = NULL;
                }
            }
        }

        if (!bBuffersAllocated)
        {
            pBuffer = rw::Raster::create(512, 256, depth, rw::Raster::CAMERATEXTURE);
            pZBuffer = rw::Raster::create(512, 256, depth, rw::Raster::ZBUFFER);
        }
    }
}

void CMirrors::RenderMirrorBuffer()
{
    CRenderZone zone("CMirrors::RenderMirrorBuffer");
    if (TypeOfMirror == MIRTYPE_NONE)
        return;

    float ScreenWidth = Scene.camera->frameBuffer->width;
    float ScreenHeight = Scene.camera->frameBuffer->height;

    DefinedState();

    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, pBuffer);

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);

    if (MirrorFlags & MIRROR_FLAGS_SCREENS_1 || bFudgeNow)
    {
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
        rw::SetRenderState(rw::FOGENABLE, TRUE);

        int32 NumScreens = 2;
        CScreenDefinition* pScreenDefs = Screens8Track;

        for (int32 Screen = 0; Screen < NumScreens; Screen++, pScreenDefs++)
        {
            TempVertexBuffer.m_3d[0].setX(pScreenDefs->x1);
            TempVertexBuffer.m_3d[0].setY(pScreenDefs->y1);
            TempVertexBuffer.m_3d[0].setZ(pScreenDefs->z1);
            TempVertexBuffer.m_3d[1].setX(pScreenDefs->x2);
            TempVertexBuffer.m_3d[1].setY(pScreenDefs->y2);
            TempVertexBuffer.m_3d[1].setZ(pScreenDefs->z2);
            TempVertexBuffer.m_3d[2].setX(pScreenDefs->x3);
            TempVertexBuffer.m_3d[2].setY(pScreenDefs->y3);
            TempVertexBuffer.m_3d[2].setZ(pScreenDefs->z3);
            TempVertexBuffer.m_3d[3].setX(pScreenDefs->x4);
            TempVertexBuffer.m_3d[3].setY(pScreenDefs->y4);
            TempVertexBuffer.m_3d[3].setZ(pScreenDefs->z4);
            TempVertexBuffer.m_3d[0].setColor(255, 255, 255, 255);
            TempVertexBuffer.m_3d[1].setColor(255, 255, 255, 255);
            TempVertexBuffer.m_3d[2].setColor(255, 255, 255, 255);
            TempVertexBuffer.m_3d[3].setColor(255, 255, 255, 255);
            TempVertexBuffer.m_3d[0].setU(0.0f);
            TempVertexBuffer.m_3d[0].setV(0.0f);
            TempVertexBuffer.m_3d[1].setU(1.0f);
            TempVertexBuffer.m_3d[1].setV(0.0f);
            TempVertexBuffer.m_3d[2].setU(1.0f);
            TempVertexBuffer.m_3d[2].setV(1.0f);
            TempVertexBuffer.m_3d[3].setU(0.0f);
            TempVertexBuffer.m_3d[3].setV(1.0f);
            for (int32 C = 0; C < 3; C++)
            {
                TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
                TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
            }
            TempBufferIndicesStored = 6;
            TempBufferVerticesStored = 4;
            rw::im3d::Transform(TempVertexBuffer.m_3d, 4, NULL, rw::im3d::VERTEXUV);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                rw::im3d::End();
            }
        }
    }
    else
    {
        MirrorVertex[0].setScreenX(0.0f);
        MirrorVertex[0].setScreenY(0.0f);
        MirrorVertex[0].setScreenZ(rw::im2d::GetNearZ());
        MirrorVertex[0].setRecipCameraZ(1.0f / Scene.camera->nearPlane);
        MirrorVertex[0].setU(1.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[0].setV(0.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[0].setColor(255, 255, 255, 255);

        MirrorVertex[1].setScreenX(0.0f);
        MirrorVertex[1].setScreenY(ScreenHeight);
        MirrorVertex[1].setScreenZ(rw::im2d::GetNearZ());
        MirrorVertex[1].setRecipCameraZ(1.0f / Scene.camera->nearPlane);
        MirrorVertex[1].setU(1.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[1].setV(1.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[1].setColor(255, 255, 255, 255);

        MirrorVertex[2].setScreenX(ScreenWidth);
        MirrorVertex[2].setScreenY(ScreenHeight);
        MirrorVertex[2].setScreenZ(rw::im2d::GetNearZ());
        MirrorVertex[2].setRecipCameraZ(1.0f / Scene.camera->nearPlane);
        MirrorVertex[2].setU(0.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[2].setV(1.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[2].setColor(255, 255, 255, 255);

        MirrorVertex[3].setScreenX(ScreenWidth);
        MirrorVertex[3].setScreenY(0.0f);
        MirrorVertex[3].setScreenZ(rw::im2d::GetNearZ());
        MirrorVertex[3].setRecipCameraZ(1.0f / Scene.camera->nearPlane);
        MirrorVertex[3].setU(0.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[3].setV(0.0f, 1.0f / Scene.camera->nearPlane);
        MirrorVertex[3].setColor(255, 255, 255, 255);

        rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, MirrorVertex, 4, MirrorIndex, 6);
    }

    if ((TheCamera.GetPosition() - CVector(216.0f, -42.0f, 1003.0f)).Magnitude() < 50.0f)
    {
        rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

        TempVertexBuffer.m_3d[0].setX(216.0f);
        TempVertexBuffer.m_3d[0].setY(-45.0f);
        TempVertexBuffer.m_3d[0].setZ(1000.0f);
        TempVertexBuffer.m_3d[1].setX(216.0f);
        TempVertexBuffer.m_3d[1].setY(-45.0f);
        TempVertexBuffer.m_3d[1].setZ(1006.0f);
        TempVertexBuffer.m_3d[2].setX(216.0f);
        TempVertexBuffer.m_3d[2].setY(-39.0f);
        TempVertexBuffer.m_3d[2].setZ(1006.0f);
        TempVertexBuffer.m_3d[3].setX(216.0f);
        TempVertexBuffer.m_3d[3].setY(-39.0f);
        TempVertexBuffer.m_3d[3].setZ(1000.0f);
        TempVertexBuffer.m_3d[0].setColor(255, 255, 255, 255);
        TempVertexBuffer.m_3d[1].setColor(255, 255, 255, 255);
        TempVertexBuffer.m_3d[2].setColor(255, 255, 255, 255);
        TempVertexBuffer.m_3d[3].setColor(255, 255, 255, 255);
        TempVertexBuffer.m_3d[0].setU(0.0f);
        TempVertexBuffer.m_3d[0].setV(0.0f);
        TempVertexBuffer.m_3d[1].setU(1.0f);
        TempVertexBuffer.m_3d[1].setV(0.0f);
        TempVertexBuffer.m_3d[2].setU(1.0f);
        TempVertexBuffer.m_3d[2].setV(1.0f);
        TempVertexBuffer.m_3d[3].setU(0.0f);
        TempVertexBuffer.m_3d[3].setV(1.0f);
        for (int32 C = 0; C < 3; C++)
        {
            TempBufferRenderIndexList[C * 2] = MirrorIndex[C * 2];
            TempBufferRenderIndexList[C * 2 + 1] = MirrorIndex[C * 2 + 1];
        }
        TempBufferIndicesStored = 6;
        TempBufferVerticesStored = 4;
        rw::im3d::Transform(TempVertexBuffer.m_3d, 4, NULL, rw::im3d::VERTEXUV);
        {
            rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            rw::im3d::End();
        }
    }

    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
}

void CMirrors::BuildCameraMatrixForScreens(CMatrix* pCamMatrix)
{
    int32 TimeVal = (CTimer::GetTimeInMilliseconds() / 1000) % 32;
    int32 TimeValSmall = CTimer::GetTimeInMilliseconds() % 1000;
    float Slide;

    switch (TimeVal)
    {
        case 0:
        case 1:
        case 2:
        case 3:
            Slide = TimeVal + (TimeValSmall / 1000.0f);
            BuildCamMatrix(pCamMatrix, CVector(-1249.3f + Slide * 6.0f, -224.5f, 1064.2f), CVector(-1265.4f, -207.5f, 1053.2f));
            break;
        case 10:
        case 11:
        case 12:
        case 13:
            BuildCamMatrix(pCamMatrix, CVector(-1406.4f, -135.3f, 1045.65f), CVector(-1402.5f, -146.8f, 1043.1f));
            break;
        case 22:
        case 23:
        case 24:
        case 25:
            Slide = TimeVal - 22 + (TimeValSmall / 1000.0f);
            BuildCamMatrix(pCamMatrix, CVector(-1479.0f, -290.5f, 1099.54f), CVector(-1428.0f, -256.7f, 1057.3f + Slide * 3.0f));
            break;
        default:
            pCamMatrix->SetRotateZOnly((CTimer::GetTimeInMilliseconds() & 16383) * (TWOPI / 16384.0f));
            pCamMatrix->SetTranslateOnly(-1397.0f, -219.0f, 1054.0f);
            break;
    }
}

void CMirrors::BuildCamMatrix(CMatrix* pCamMatrix, CVector Source, CVector Dest)
{
    pCamMatrix->SetTranslateOnly(Source);
    pCamMatrix->GetForward() = Dest - Source;
    pCamMatrix->GetForward().Normalise();
    pCamMatrix->GetUp() = CVector(0.0f, 0.0f, 1.0f);

    pCamMatrix->GetRight() = CrossProduct(pCamMatrix->GetUp(), pCamMatrix->GetForward());
    pCamMatrix->GetRight().Normalise();
    pCamMatrix->GetUp() = CrossProduct(pCamMatrix->GetForward(), pCamMatrix->GetRight());
}
