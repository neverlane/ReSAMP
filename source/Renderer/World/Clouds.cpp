#include "Clouds.h"

#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/Weather/Weather.h"
#include "../../World/ZoneCull.h"
#include "../Draw.h"
#include "../RenderZone.h"
#include "../RwStuff/Setup.h"
#include "../RwStuff/TxdStore.h"
#include "../Sprite.h"
#include "CloudLayer.h"
#include "Coronas.h"
#include "Effects/Fx.h"
#include "Effects/SpecialFX.h"
#include "PostEffects.h"
#include "RealSkybox.h"
#include "RtShadows.h"

#include <tracy/Tracy.hpp>

#include <string.h>

static uint8 BowRed[NUM_RAINBOW_BANDS] = {30, 30, 30, 10, 0, 15};
static uint8 BowGreen[NUM_RAINBOW_BANDS] = {0, 15, 30, 30, 0, 0};
static uint8 BowBlue[NUM_RAINBOW_BANDS] = {0, 0, 0, 10, 30, 30};

float CClouds::m_fVolumetricCloudDensity = 1.0f;
bool CClouds::m_bVolumetricCloudHeightSwitch = true;
float CClouds::m_fVolumetricCloudWindMoveFactor = 0.1f;

rw::Texture* gpCloudTex[2];
rw::Texture* gpMoonMask;
float CClouds::CloudRotation;
uint32 CClouds::IndividualRotation;
float CClouds::ms_cameraRoll;
int32 CClouds::m_VolumetricCloudsUsedNum;
float CClouds::m_fVolumetricCloudMaxDistance;
CClouds::volumeClouds CClouds::ms_vc;
CClouds::movingFog CClouds::ms_mf;

static float LowCloudsX[NUM_LOW_CLOUDS] = {1.0f, 0.7f, 0.0f, -0.7f, -1.0f, -0.7f, 0.0f, 0.7f, 0.8f, -0.8f, 0.4f, -0.4f};
static float LowCloudsY[NUM_LOW_CLOUDS] = {0.0f, -0.7f, -1.0f, -0.7f, 0.0f, 0.7f, 1.0f, 0.7f, 0.4f, 0.4f, -0.8f, -0.8f};
static float LowCloudsZ[NUM_LOW_CLOUDS] = {0.0f, 1.0f, 0.5f, 0.0f, 1.0f, 0.3f, 0.9f, 0.4f, 1.3f, 1.4f, 1.2f, 1.7f};

static float StarCoorsX[NUM_STAR_POSITIONS] = {0.0f, 0.05f, 0.13f, 0.4f, 0.7f, 0.6f, 0.27f, 0.55f, 0.75f};
static float StarCoorsY[NUM_STAR_POSITIONS] = {0.0f, 0.45f, 0.9f, 1.0f, 0.85f, 0.52f, 0.48f, 0.35f, 0.2f};
static float StarSizes[NUM_STAR_POSITIONS] = {1.0f, 1.4f, 0.9f, 1.0f, 0.6f, 1.5f, 1.3f, 1.0f, 0.8f};
// the stars' twinkle, rolled on the 30 Hz ticks: rolled every frame they flickered at high frame rates. the last one
// is the bright star's
static float StarTwinkle[NUM_STARS + 1] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};

// only RenderBottomFromHeight's draft uses it so far
static float RandomArray[NUM_CLOUD_RANDOM_VALUES] = {0.36f, 0.12f, 0.94f, 0.34f, 0.83f, 0.75f, 0.28f, 0.1f,  0.03f, 0.85f, 0.52f, 0.92f, 0.36f, 0.83f, 0.09f, 0.26f,
                                                     0.43f, 0.27f, 0.95f, 0.02f, 0.64f, 0.23f, 0.49f, 0.55f, 0.3f,  0.88f, 0.37f, 0.94f, 0.58f, 0.67f, 0.21f, 0.47f,
                                                     0.38f, 0.03f, 0.26f, 0.96f, 0.74f, 0.66f, 0.99f, 0.11f, 0.85f, 0.29f, 0.58f, 0.3f,  0.3f,  0.36f, 0.39f, 0.08f,
                                                     0.58f, 0.33f, 0.16f, 0.76f, 0.34f, 0.96f, 0.69f, 0.71f, 0.75f, 0.39f, 0.48f, 0.9f,  0.8f,  0.76f, 0.69f, 0.28f,
                                                     0.23f, 0.29f, 0.75f, 0.72f, 0.14f, 0.73f, 0.59f, 0.35f, 0.9f,  0.18f, 0.77f, 0.04f, 0.48f, 0.37f, 0.81f, 0.67f};

static float fgMovingFogAlphaFader = 1.0f;

void CClouds::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));
    gpCloudTex[0] = rw::Texture::read("cloud1", NULL);
    gpCloudTex[1] = rw::Texture::read("cloudmasked", NULL);
    gpMoonMask = rw::Texture::read("lunar", "lunarm");
    ms_vc.pTexture[V_CLOUD_TEXTURE_1] = rw::Texture::read("cloudhigh", "cloudhighm");
    CTxdStore::PopCurrentTxd();
    CloudRotation = 0.0f;
    VolumetricCloudsInit();
    MovingFogInit();
}

void CClouds::Shutdown()
{
    gpCloudTex[0]->destroy();
    gpCloudTex[0] = NULL;
    gpCloudTex[1]->destroy();
    gpCloudTex[1] = NULL;
    ms_vc.pTexture[V_CLOUD_TEXTURE_1]->destroy();
    ms_vc.pTexture[V_CLOUD_TEXTURE_1] = NULL;
    RealSkyboxShutdown();
}

void CClouds::Update()
{
    ZoneScopedN("CClouds::Update");
    float AngleDiff = TheCamera.Orientation - 0.85f;

    CloudRotation += CMaths::Sin(AngleDiff) * 0.001f * CWeather::Wind;

    IndividualRotation += 60.0f * (CTimer::GetTimeStep() * CWeather::Wind * 0.5f + 0.3f);
}

void CClouds::Render()
{
    CRenderZone zone("CClouds::Render");
    static uint16 LTrailIndices[2] = {0, 1};

    rw::V3d ScreenCoors;
    float ScaleX, ScaleY;

    if (!CGame::CanSeeOutSideFromCurrArea())
        return;

    CCoronas::SunBlockedByClouds = false;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);

    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

    CSprite::InitSpriteBuffer();

    int32 MoonBrightNess = ABS(CClock::GetMinutesSinceMidnight() - 220.0f);
    if (MoonBrightNess < 220)
    {
        MoonBrightNess = 220 - MoonBrightNess;
        MoonBrightNess *= (1.0f - MAX(CWeather::CloudCoverage, CWeather::Foggyness));

        if (MoonBrightNess > 0)
        {
            CVector Coors(0.0f, -100.0f, 15.0f);
            Coors += TheCamera.GetPosition();

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                float LunarCycle = CClock::GetGameClockDays() / MOON_CYCLE_DAYS;

                rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
                rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, CDraw::GetFarClipZ(), (4.0f + CCoronas::MoonSize * 2.0f) * ScaleX,
                                            (4.0f + CCoronas::MoonSize * 2.0f) * ScaleY, 0, 0, 0, 255, 1.0f / CDraw::GetFarClipZ(), 255, 0, 0);

                rw::SetRenderStatePtr(rw::TEXTURERASTER, gpMoonMask->raster);
                rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

                float ShadowTravelX = ScaleX * (4.0f + CCoronas::MoonSize * 2.0f) * 2.7f * 2.0f;
                LunarCycle = (LunarCycle - 0.5f) * ShadowTravelX;
                float ShadowTravelY = ScaleY * (4.0f + CCoronas::MoonSize * 2.0f) * 0.70000005f;

                CSprite::RenderOneXLUSprite(ScreenCoors.x + LunarCycle, ScreenCoors.y + ShadowTravelY, CDraw::GetFarClipZ(), ScaleX * (4.0f + CCoronas::MoonSize * 2.0f) * 1.7f,
                                            ScaleY * (4.0f + CCoronas::MoonSize * 2.0f) * 1.7f, 0, 0, 0, 0, 1.0f / CDraw::GetFarClipZ(), 255, 0, 0);

                rw::SetRenderState(rw::SRCBLEND, rw::BLENDDESTALPHA);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

                rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
                rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CCoronas::CORONATYPE_MOON]->raster);

                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, CDraw::GetFarClipZ(), (4.0f + CCoronas::MoonSize * 2.0f) * ScaleX,
                                            (4.0f + CCoronas::MoonSize * 2.0f) * ScaleY, MoonBrightNess, MoonBrightNess, MoonBrightNess * 0.85f, 255, 1.0f / CDraw::GetFarClipZ(),
                                            255, 0, 0);

                rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
            }
        }
    }

    int32 StarsBrightNess, ThisStarsBrightNess;
    if (CClock::ms_nGameClockHours >= 22 || CClock::ms_nGameClockHours <= 5)
    {
        if (CClock::ms_nGameClockHours > 22 || CClock::ms_nGameClockHours < 5)
            StarsBrightNess = 255;
        else if (CClock::ms_nGameClockHours == 22)
            StarsBrightNess = 255 * CClock::ms_nGameClockMinutes / 60;
        else
            StarsBrightNess = 255 * (60 - CClock::ms_nGameClockMinutes) / 60;

        // the skybox has its own
        if (StarsBrightNess && !IsRealSkyboxEnabled())
        {
            StarsBrightNess *= (1.0f - MAX(CWeather::CloudCoverage, CWeather::Foggyness));

            if (CTimer::GetTicks30())
            {
                for (int32 Stars = 0; Stars < NUM_STARS; Stars++)
                    StarTwinkle[Stars] = 1.0f - (CGeneral::GetRandomNumber() & 31) * 0.015f;
                StarTwinkle[NUM_STARS] = (CGeneral::GetRandomNumber() & 127) * 0.0015625f + 0.5f;
            }

            rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR]->raster);

            // eleven stars from nine positions: the last two mirror the first two to the other side
            for (int32 Stars = 0; Stars < NUM_STARS; Stars++)
            {
                CVector Coors(100.0f, 0.0f, 10.0f);
                if (Stars >= NUM_STAR_POSITIONS)
                    Coors.x = -100.0f;
                Coors += TheCamera.GetPosition();

                Coors.y += StarCoorsX[Stars % NUM_STAR_POSITIONS] * -90.0f;
                Coors.z += StarCoorsY[Stars % NUM_STAR_POSITIONS] * 80.0f;

                if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    const float RecipZ = 1.0f / ScreenCoors.z;
                    ThisStarsBrightNess = StarsBrightNess * StarTwinkle[Stars];
                    CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, StarSizes[Stars % NUM_STAR_POSITIONS] * 0.8f * ScaleX,
                                                        StarSizes[Stars % NUM_STAR_POSITIONS] * 0.8f * ScaleY, ThisStarsBrightNess, ThisStarsBrightNess, ThisStarsBrightNess, 255,
                                                        RecipZ, 255);
                }
            }

            CVector Coors(100.0f, -0.0f, 10.0f);
            Coors += TheCamera.GetPosition();
            Coors.y += -90.0f;
            Coors.z += 0.0f;

            ThisStarsBrightNess = StarsBrightNess * StarTwinkle[NUM_STARS];

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                const float RecipZ = 1.0f / ScreenCoors.z;
                CSprite::RenderOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * 5.0f, ScaleY * 5.0f, ThisStarsBrightNess, ThisStarsBrightNess,
                                            ThisStarsBrightNess, 255, RecipZ, 255, 0, 0);
            }

            CSprite::FlushSpriteBuffer();
        }
    }

    // the cloud layer or the skybox instead of the low clouds
    const float Cloudness = IsCloudLayerEnabled() || IsRealSkyboxEnabled() ? 0.0f : 1.0f - MAX(CWeather::ExtraSunnyness, MAX(CWeather::Foggyness, CWeather::CloudCoverage));
    const uint8 CloudRed = CTimeCycle::GetLowCloudsRed() * Cloudness;
    const uint8 CloudGreen = CTimeCycle::GetLowCloudsGreen() * Cloudness;
    const uint8 CloudBlue = CTimeCycle::GetLowCloudsBlue() * Cloudness;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCloudTex[0]->raster);

    ms_cameraRoll = TheCamera.GetRoll();

    for (int32 C = 0; C < NUM_LOW_CLOUDS; C++)
    {
        CVector Coors = TheCamera.GetPosition();
        Coors.x += 800.0f * LowCloudsX[C];
        Coors.y += 800.0f * LowCloudsY[C];
        Coors.z = LowCloudsZ[C] * 60.0f + 40.0f;

        if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
        {
            const float RecipZ = 1.0f / ScreenCoors.z;
            CSprite::RenderBufferedOneXLUSprite_Rotate_Dimension(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * 320.0f, ScaleY * 40.0f, CloudRed, CloudGreen, CloudBlue, 255,
                                                                 RecipZ, ms_cameraRoll, 255);
        }
    }
    CSprite::FlushSpriteBuffer();

    if (CWeather::Rainbow != 0.0f)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR]->raster);

        for (int32 Bit = 0; Bit < NUM_RAINBOW_BANDS; Bit++)
        {
            CVector Coors(Bit * 1.5f, 100.0f, 5.0f);
            Coors += TheCamera.GetPosition();

            if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
            {
                const float RecipZ = 1.0f / ScreenCoors.z;
                CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * 2.0f, ScaleY * 50.0f, BowRed[Bit] * CWeather::Rainbow,
                                                    BowGreen[Bit] * CWeather::Rainbow, BowBlue[Bit] * CWeather::Rainbow, 255, RecipZ, 255);
            }
        }
        CSprite::FlushSpriteBuffer();
    }

    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

    if (CClock::GetGameClockHours() < 5 && IsExtraSunny(CWeather::OldWeatherType) && IsExtraSunny(CWeather::NewWeatherType))
    {
        // a shooting star for 800 ms of every 8.192 s, its path picked by which period it is
        int32 StarTime = CTimer::GetTimeInMilliseconds() & 8191;
        int32 StarType = (CTimer::GetTimeInMilliseconds() >> 13) & 63;

        if (StarTime < 800)
        {
            CVector Coors = TheCamera.GetPosition();
            CVector Dir((StarType % 7 - 3) * 0.1f, (StarType % 8 - 4) * 0.1f, 1.0f);
            Dir.Normalise();
            CVector CoorsOffset(StarType % 9 - 5, StarType % 10 - 5, 0.1f);
            CoorsOffset.Normalise();
            Coors += CoorsOffset * 1000.0f;

            float AlongLine1 = (400 - StarTime) * 2.0f;
            float AlongLine2 = (400 - StarTime) * 2.0f + 50.0f;
            CVector Coors1 = Coors + AlongLine1 * Dir;
            CVector Coors2 = Coors + AlongLine2 * Dir;

            TempVertexBuffer.m_3d[0].setColor(255, 255, 255, 225);
            TempVertexBuffer.m_3d[0].setX(Coors1.x);
            TempVertexBuffer.m_3d[0].setY(Coors1.y);
            TempVertexBuffer.m_3d[0].setZ(Coors1.z);
            TempVertexBuffer.m_3d[1].setColor(255, 255, 255, 0);
            TempVertexBuffer.m_3d[1].setX(Coors2.x);
            TempVertexBuffer.m_3d[1].setY(Coors2.y);
            TempVertexBuffer.m_3d[1].setZ(Coors2.z);

            // silentpatch: still on the star's texture the trail came out black
            rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
            rw::im3d::Transform(TempVertexBuffer.m_3d, 2, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPEPOLYLINE, LTrailIndices, 2);
                rw::im3d::End();
            }
        }
    }
}

void CClouds::SetUpOneSkyPoly(CVector Coors1, CVector Coors2, CVector Coors3, CVector Coors4, uint8 R_1and2, uint8 G_1and2, uint8 B_1and2, uint8 R_3and4, uint8 G_3and4,
                              uint8 B_3and4)
{
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(R_1and2, G_1and2, B_1and2, 255);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(Coors1.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(Coors1.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(Coors1.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(0.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(0.0f);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(R_1and2, G_1and2, B_1and2, 255);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(Coors2.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(Coors2.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(Coors2.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(0.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(0.0f);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(R_3and4, G_3and4, B_3and4, 255);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(Coors3.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(Coors3.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(Coors3.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(0.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(0.0f);

    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(R_3and4, G_3and4, B_3and4, 255);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(Coors4.x);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(Coors4.y);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(Coors4.z);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(0.0f);
    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(0.0f);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 3;

    TempBufferIndicesStored += 6;
    TempBufferVerticesStored += 4;
}

// the sky gradient is dithered (as skygrad), the 8-bit gradients between close colours band
#if defined(RW_GL3) || defined(RW_VULKAN)
#ifdef RW_VULKAN
// built from shaders/vk/sky.frag and librw's im3d.vert by shaders/gen.py
#include "../shaders/vk/spv/im3d_vert.spv.inc"
#include "../shaders/vk/spv/sky_frag.spv.inc"
namespace rwsky = rw::vk;
#else
namespace rwsky = rw::gl3;
// built from shaders/gl/im3d.vert and shaders/gl/sky.frag by shaders/gen.py
#include "../shaders/gl/inc/im3d_vert.inc"
#include "../shaders/gl/inc/sky_frag.inc"
#endif

static rwsky::Shader* GetSkyShader()
{
    static rwsky::Shader* s_pSkyShader;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
#ifdef RW_VULKAN
        s_pSkyShader = rwsky::Shader::create(im3d_vert_spv, sizeof(im3d_vert_spv), sky_frag_spv, sizeof(sky_frag_spv));
#else
        const char* vs[] = {rwsky::shaderDecl, rwsky::header_vert_src, im3d_vert_src, NULL};
        const char* fs[] = {rwsky::shaderDecl, rwsky::header_frag_src, sky_frag_src, NULL};
        s_pSkyShader = rwsky::Shader::create(vs, fs);
#endif
    }
    return s_pSkyShader;
}

// the sun's glow, skyatmo.frag's over the sky polys above the horizon
// how bright the haze's halo round the sun is in its middle, by the weather's haze (GetRtScatterWeather) and the sun's
// brightness
static const float SKY_HALO = 0.3f;
// how bright the low sun's glow along the horizon is, and how much of it the weather's haze scales
static const float SKY_GLOW = 0.4f;
static const float SKY_GLOW_HAZE = 0.5f;
// the sun's heights: the glow's whole under SKY_GLOW_LOW and gone over SKY_GLOW_HIGH, the sun lights the air from
// SKY_TWILIGHT_END under the horizon, fully from SKY_GLOW_LOW
static const float SKY_GLOW_LOW = 0.05f;
static const float SKY_GLOW_HIGH = 0.35f;
static const float SKY_TWILIGHT_END = -0.2f;

#ifdef RW_VULKAN
// built from shaders/vk/skyatmo.vert and shaders/vk/skyatmo.frag by shaders/gen.py
#include "../shaders/vk/spv/skyatmo_frag.spv.inc"
#include "../shaders/vk/spv/skyatmo_vert.spv.inc"
#else
// built from shaders/gl/skyatmo.vert and shaders/gl/skyatmo.frag by shaders/gen.py
#include "../shaders/gl/inc/skyatmo_frag.inc"
#include "../shaders/gl/inc/skyatmo_vert.inc"
#endif

static float SkySmoothStep(float fEdge0, float fEdge1, float fValue)
{
    float t = (fValue - fEdge0) / (fEdge1 - fEdge0);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

static rwsky::Shader* GetSkyAtmosphereShader()
{
    static rwsky::Shader* s_pShader;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
#ifdef RW_VULKAN
        s_pShader = rwsky::Shader::create(skyatmo_vert_spv, sizeof(skyatmo_vert_spv), skyatmo_frag_spv, sizeof(skyatmo_frag_spv));
#else
        const char* vs[] = {rwsky::shaderDecl, rwsky::header_vert_src, skyatmo_vert_src, NULL};
        const char* fs[] = {rwsky::shaderDecl, rwsky::header_frag_src, skyatmo_frag_src, NULL};
        s_pShader = rwsky::Shader::create(vs, fs);
#endif
    }
    return s_pShader;
}

// optimisation: the sky polys drawn once with their glow, not again over the screen added. their vertices carry the
// frame's sun, see skyatmo.vert. the shader to draw them with, the plain sky's without a glow
static rwsky::Shader* SetUpSkyAtmosphere(int32 nVertices)
{
    rwsky::Shader* pShader = GetSkyAtmosphereShader();
    if (pShader == NULL)
        return GetSkyShader();

    CVector vecToSun = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    vecToSun.Normalise();
    float fDay = SkySmoothStep(SKY_TWILIGHT_END, SKY_GLOW_LOW, vecToSun.z);
    float fHaze = GetRtScatterWeather();
    float fSunBrightness = CMaths::Max(CTimeCycle::GetSunCoreRed(), CMaths::Max(CTimeCycle::GetSunCoreGreen(), CTimeCycle::GetSunCoreBlue())) / 255.0f;
    float fHalo = SKY_HALO * CExtraSettings::GetMultiplier(EXTRA_MULT_SUN_HALO) * fHaze * fSunBrightness * fDay;
    float fGlow = SKY_GLOW * CExtraSettings::GetMultiplier(EXTRA_MULT_HORIZON_GLOW) * (1.0f + (fHaze - 1.0f) * SKY_GLOW_HAZE) * fDay *
                  (1.0f - SkySmoothStep(SKY_GLOW_LOW, SKY_GLOW_HIGH, vecToSun.z));
    if (fHalo <= 0.0f && fGlow <= 0.0f)
        return GetSkyShader();

    for (int32 i = 0; i < nVertices; i++)
    {
        rw::RWDEVICE::Im3DVertex& vertex = TempVertexBuffer.m_3d[i];
        vertex.setNormalX(vecToSun.x);
        vertex.setNormalY(vecToSun.y);
        vertex.setNormalZ(vecToSun.z);
        vertex.setU(fHalo);
        vertex.setV(fGlow);
    }
    return pShader;
}
#endif

// as skygrad, wide enough for the fov and aspect ratio (and the camera's roll), never narrower than the original's 1.4
static float GetSkyPolysWidth()
{
    return CMaths::Max(1.4f, CMaths::Tan(DEGTORAD(CDraw::GetFOV() * 0.5f)) * 1.25f * (CDraw::GetAspectRatio() / (4.0f / 3.0f)));
}

bool CClouds::SkyPolysCoverView()
{
    // the farthest corners, 30 away along the forward and the width, half of it up
    float fWidth = GetSkyPolysWidth();
    return Scene.camera->farPlane > 30.0f * CMaths::Sqrt(1.25f + fWidth * fWidth);
}

void CClouds::RenderSkyPolys()
{
    // no downConst, and the last poly is always drawn
    CVector VertexCoors;
    CVector Forward = TheCamera.GetForward();
    Forward.z = 0.0f;
    Forward.Normalise();
    CVector Right(Forward.y, -Forward.x, 0.0f);
    CVector Center = TheCamera.GetPosition();
    float fWidth = GetSkyPolysWidth();

    CRGBA InterpolatedGreyColour;
    float I = CMaths::Max(0.0f, CMaths::Min(1.0f, (TheCamera.GetPosition().z - 25.0f) / 80.0f));
    I = CMaths::Max(I, CWeather::Foggyness);
    InterpolatedGreyColour.red = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyRed(), (1.0f - I)) + CMaths::MultNorm(CTimeCycle::GetFogRed(), I);
    InterpolatedGreyColour.green = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyGreen(), (1.0f - I)) + CMaths::MultNorm(CTimeCycle::GetFogGreen(), I);
    InterpolatedGreyColour.blue = CMaths::MultNorm(CTimeCycle::GetBelowHorizonGreyBlue(), (1.0f - I)) + CMaths::MultNorm(CTimeCycle::GetFogBlue(), I);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    SetUpOneSkyPoly(Center + (Forward - Right * fWidth + CVector(0.0f, 0.0f, 0.5f)) * 30.0f, Center + (Right * fWidth + Forward + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (Forward - Right * fWidth) * 30.0f, Center + (Right * fWidth + Forward) * 30.0f, CTimeCycle::GetSkyTopRed(), CTimeCycle::GetSkyTopGreen(),
                    CTimeCycle::GetSkyTopBlue(), CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * fWidth) * 30.0f, Center + (Right * fWidth + Forward) * 30.0f,
                    Center + (Forward - Right * fWidth - CVector(0.0f, 0.0f, 0.1f)) * 30.0f, Center + (Right * fWidth + Forward - CVector(0.0f, 0.0f, 0.1f)) * 30.0f,
                    CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue(), CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * fWidth - CVector(0.0f, 0.0f, 0.1f)) * 30.0f, Center + (Right * fWidth + Forward - CVector(0.0f, 0.0f, 0.1f)) * 30.0f,
                    Center + (Forward - Right * fWidth - CVector(0.0f, 0.0f, 0.3f)) * 30.0f, Center + (Right * fWidth + Forward - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    CTimeCycle::GetFogRed(), CTimeCycle::GetFogGreen(), CTimeCycle::GetFogBlue(), InterpolatedGreyColour.red, InterpolatedGreyColour.green,
                    InterpolatedGreyColour.blue);

    SetUpOneSkyPoly(Center + (Forward - Right * fWidth + CVector(0.0f, 0.0f, 0.5f)) * 30.0f, Center + (Right * fWidth + Forward + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    Center + (-Forward - Right * fWidth + CVector(0.0f, 0.0f, 0.5f)) * 30.0f, Center + (-Forward + Right * fWidth + CVector(0.0f, 0.0f, 0.5f)) * 30.0f,
                    CTimeCycle::GetSkyTopRed(), CTimeCycle::GetSkyTopGreen(), CTimeCycle::GetSkyTopBlue(), CTimeCycle::GetSkyTopRed(), CTimeCycle::GetSkyTopGreen(),
                    CTimeCycle::GetSkyTopBlue());

    SetUpOneSkyPoly(Center + (Forward - Right * fWidth - CVector(0.0f, 0.0f, 0.3f)) * 30.0f, Center + (Right * fWidth + Forward - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    Center + (-Forward - Right * fWidth - CVector(0.0f, 0.0f, 0.3f)) * 30.0f, Center + (-Forward + Right * fWidth - CVector(0.0f, 0.0f, 0.3f)) * 30.0f,
                    InterpolatedGreyColour.red, InterpolatedGreyColour.green, InterpolatedGreyColour.blue, InterpolatedGreyColour.red, InterpolatedGreyColour.green,
                    InterpolatedGreyColour.blue);

    CRenderZone zone("RenderSkyPolys");
#if defined(RW_GL3) || defined(RW_VULKAN)
    rwsky::im3dOverrideShader = SetUpSkyAtmosphere(TempBufferVerticesStored);
#endif
#ifdef RW_VULKAN
    // optimisation: the gradient and the glow are smooth, shaded 2x2 pixels at a time
    rw::vk::setCoarseShading(TRUE);
#endif
    CBrightLights::RenderOutGeometryBuffer();
#ifdef RW_VULKAN
    rw::vk::setCoarseShading(FALSE);
#endif
#if defined(RW_GL3) || defined(RW_VULKAN)
    rwsky::im3dOverrideShader = NULL;
#endif
}

void CClouds::RenderBottomFromHeight()
{
    CRenderZone zone("CClouds::RenderBottomFromHeight");
    if (IsCloudLayerEnabled() || IsRealSkyboxEnabled())
        return;
    int32 i, Alpha2;
    float OurWindShift, HeightDiff, Distance, VecToY, VecToX, CloudSize;
    CVector Offset1, Offset2, Coors;

    int32 CloudsR = CTimeCycle::GetFluffyCloudsBottomRed();
    int32 CloudsG = CTimeCycle::GetFluffyCloudsBottomGreen();
    int32 CloudsB = CTimeCycle::GetFluffyCloudsBottomBlue();

    int32 CloudsR_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomRed() * 2.0f + 20.0f);
    int32 CloudsG_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomGreen() * 1.5f);
    int32 CloudsB_Highlight = MIN(255.0f, CTimeCycle::GetFluffyCloudsBottomBlue() * 1.5f);

    if (TheCamera.GetPosition().z < -90.0f)
        return;

    float LayerLowerHeight = 160.0f;
    float LayerTopHeight = 190.0f;

    float HeightLift = (TheCamera.GetPosition().z - LayerTopHeight - 10.0f) * 0.3f;
    if (HeightLift > 0.0f)
    {
        LayerLowerHeight += HeightLift;
        LayerTopHeight += HeightLift;
    }

    static float WindShift;
    WindShift += CWeather::Wind * CTimer::GetTimeStep() * 0.25f;

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpCloudTex[1]->raster);

    int32 Alpha;

    Alpha2 = CTimeCycle::GetCloudAlpha();

    if (Alpha2 != 0)
    {
        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;

        for (i = 0; i < NUM_BOTTOM_CLOUDS; i++)
        {
            OurWindShift = WindShift * (RandomArray[(i + 6) % NUM_CLOUD_RANDOM_VALUES] * 0.5f + 1.0f);

            VecToX = RandomArray[i % NUM_CLOUD_RANDOM_VALUES] * 512.0f + OurWindShift - TheCamera.GetPosition().x;
            VecToY = RandomArray[(i + 1) % NUM_CLOUD_RANDOM_VALUES] * 512.0f + OurWindShift - TheCamera.GetPosition().y;

            VecToX -= ((int32)VecToX & ~511) + 256;
            VecToY -= ((int32)VecToY & ~511) + 256;

            Coors = CVector(TheCamera.GetPosition().x + VecToX, TheCamera.GetPosition().y + VecToY,
                            LayerLowerHeight + (LayerTopHeight - LayerLowerHeight) * RandomArray[(i + 2) % NUM_CLOUD_RANDOM_VALUES]);

            HeightDiff = Coors.z - TheCamera.GetPosition().z;
            if (HeightDiff > 0.0f)
                Alpha = (1.0f - HeightDiff / 250.0f) * Alpha2;
            else
                Alpha = Alpha2;

            if (Alpha > 0)
            {
                Distance = MAX(ABS(TheCamera.GetPosition().x - Coors.x), ABS(TheCamera.GetPosition().y - Coors.y));
                Distance = Distance / 256.0f;

                if (Distance > 0.75f)
                {
                    Alpha = (1.0f - (Distance - 0.75f) * 4.0f) * Alpha;
                }
                if (Alpha > 0)
                {
                    Offset1 = CVector(RandomArray[(i + 3) % NUM_CLOUD_RANDOM_VALUES] * 100.0f + 60.0f, 0.0f, 0.0f);
                    Offset2 = CVector(0.0f, RandomArray[(i + 4) % NUM_CLOUD_RANDOM_VALUES] * 100.0f + 60.0f, 0.0f);

                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 0;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 1;

                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setColor(CloudsR_Highlight, CloudsG_Highlight, CloudsB_Highlight, Alpha);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setX(Coors.x - Offset1.x + Offset2.x);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setY(Coors.y - Offset1.y + Offset2.y);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setZ(Coors.z);

                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setColor(CloudsR, CloudsG, CloudsB, Alpha);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(Coors.x + Offset1.x + Offset2.x);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(Coors.y + Offset1.y + Offset2.y);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(Coors.z);

                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setColor(CloudsR, CloudsG, CloudsB, Alpha);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setX(Coors.x - Offset1.x - Offset2.x);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setY(Coors.y - Offset1.y - Offset2.y);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setZ(Coors.z);

                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setColor(CloudsR, CloudsG, CloudsB, Alpha);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setX(Coors.x + Offset1.x - Offset2.x);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setY(Coors.y + Offset1.y - Offset2.y);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setZ(Coors.z);

                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setU(0.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 0].setV(0.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setU(0.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setV(1.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setU(1.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 2].setV(0.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setU(1.0f);
                    TempVertexBuffer.m_3d[TempBufferVerticesStored + 3].setV(1.0f);

                    TempBufferIndicesStored += 6;
                    TempBufferVerticesStored += 4;
                }
            }
        }

        if (TempBufferIndicesStored != 0)
        {
            rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXUV | rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                rw::im3d::End();
            }
        }

        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;
    }

    CSprite::InitSpriteBuffer();

    if (Alpha2 > 0)
    {
        static float FluffyCloudsY[NUM_FLUFFY_CLOUDS] = {54.0f,  105.0f, 203.0f, 65.0f,  213.0f, 154.0f, 169.0f, 54.0f,  76.0f, 10.0f,  119.0f, 204.0f, 176.0f, 154.0f, 132.0f,
                                                         190.0f, 200.0f, 37.0f,  193.0f, 154.0f, 71.0f,  111.0f, 234.0f, 12.0f, 195.0f, 165.0f, 104.0f, 94.0f,  23.0f,  222.0f};
        static float FluffyCloudsX[NUM_FLUFFY_CLOUDS] = {100.0f, 50.0f,  156.0f, 123.0f, 232.0f, 12.0f,  76.0f, 203.0f, 164.0f, 120.0f, 64.0f,  164.0f, 94.0f,  195.0f, 125.0f,
                                                         71.0f,  243.0f, 123.0f, 176.0f, 65.0f,  132.0f, 54.0f, 94.0f,  12.0f,  234.0f, 167.0f, 165.0f, 200.0f, 100.0f, 40.0f};

        for (int32 C = 0; C < NUM_FLUFFY_CLOUDS; C++)
        {
            VecToX = FluffyCloudsX[C] + WindShift * 0.5f - TheCamera.GetPosition().x;
            VecToY = FluffyCloudsY[C] + WindShift * 0.5f - TheCamera.GetPosition().y;

            VecToX -= ((int32)VecToX & ~255) + 128;
            VecToY -= ((int32)VecToY & ~255) + 128;

            Coors.x = TheCamera.GetPosition().x + VecToX;
            Coors.y = TheCamera.GetPosition().y + VecToY;
            Coors.z = LayerLowerHeight + (LayerTopHeight - LayerLowerHeight) * RandomArray[C % NUM_CLOUD_RANDOM_VALUES];

            Alpha = (1.0f - ABS(TheCamera.GetPosition().z - Coors.z) / 250.0f) * Alpha2;
            if (Alpha > 0)
            {
                CloudSize = (RandomArray[(C + 1) % NUM_CLOUD_RANDOM_VALUES] + 1.0f) * 12.0f;

                Distance = MAX(ABS(TheCamera.GetPosition().x - Coors.x), ABS(TheCamera.GetPosition().y - Coors.y));
                Distance = Distance / 128.0f;
                Distance = MIN(Distance, 1.0f);
                if (Distance > 0.75f)
                    Alpha = (1.0f - (Distance - 0.75f) * 4.0f) * Alpha;

                if (Distance > 0.05f)
                {
                    if (Distance < 0.1f)
                        Alpha = (Distance - 0.05f) * 20.0f * Alpha;

                    CVector ScreenCoors;
                    float ScaleX, ScaleY;
                    if (CSprite::CalcScreenCoors(Coors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                    {
                        const float RecipZ = 1.0f / ScreenCoors.z;
                        CSprite::RenderBufferedOneXLUSprite(ScreenCoors.x, ScreenCoors.y, ScreenCoors.z, ScaleX * CloudSize, ScaleY * CloudSize, CloudsR, CloudsG, CloudsB, 256,
                                                            RecipZ, Alpha);
                    }
                }
            }
        }
    }
    CSprite::FlushSpriteBuffer();

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
}

void CClouds::VolumetricCloudsInit()
{
    float sizeX = 1.0f;
    float sizeY = 1.0f;
    float sizeZ = 1.0f;

    float halfSizeX = sizeX * 0.5f;
    float halfSizeY = sizeY * 0.5f;
    float halfSizeZ = sizeZ * 0.5f;

    int32 n = 0;

    // quad facing y
    ms_vc.quadNormal[0].x = 0.0f;
    ms_vc.quadNormal[0].y = 1.0f;
    ms_vc.quadNormal[0].z = 0.0f;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = 0.0f;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    // quad facing z
    ms_vc.quadNormal[1].x = 0.0f;
    ms_vc.quadNormal[1].y = 0.0f;
    ms_vc.quadNormal[1].z = 1.0f;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = -halfSizeX;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = 0.0f;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    // quad facing x
    ms_vc.quadNormal[2].x = 1.0f;
    ms_vc.quadNormal[2].y = 0.0f;
    ms_vc.quadNormal[2].z = 0.0f;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 0.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 1.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    ms_vc.modelX[n] = 0.0f;
    ms_vc.modelY[n] = -halfSizeY;
    ms_vc.modelZ[n] = -halfSizeZ;
    ms_vc.modelU[n] = 0.0f;
    ms_vc.modelV[n] = 1.0f;
    n++;

    for (int32 i = 0; i < NUM_VOLUMETRIC_CLOUDS; i++)
    {
        ms_vc.bUsed[i] = false;
        ms_vc.bJustCreated[i] = false;
    }
}

int32 CClouds::VolumetricClouds_GetFirstFreeSlot()
{
    for (int32 i = 0; i < m_VolumetricCloudsUsedNum; i++)
    {
        if (!ms_vc.bUsed[i])
            return i;
    }
    return -1;
}

void CClouds::VolumetricClouds_Delete(int32 id)
{
    if (id < 0)
        id = 0;
    if (id > NUM_VOLUMETRIC_CLOUDS - 1)
        id = NUM_VOLUMETRIC_CLOUDS - 1;

    ms_vc.bUsed[id] = false;
    ms_vc.bJustCreated[id] = false;
}

int32 CClouds::VolumetricClouds_Create(CVector* pPos)
{
    float fSizeFactor = CGeneral::GetRandomNumberInRange(1.0f, 5.0f);

    float minRandomSizeX = 20.0f * fSizeFactor;
    float maxRandomSizeX = 100.0f * fSizeFactor;

    float minRandomSizeY = 20.0f * fSizeFactor;
    float maxRandomSizeY = 100.0f * fSizeFactor;

    float minRandomSizeZ = 20.0f * fSizeFactor;
    float maxRandomSizeZ = 40.0f * fSizeFactor;

    if (pPos)
    {
        CVector pos = *pPos;
        int32 numCloudModelsPerCloud = 5;
        int32 randomPositionShift = fSizeFactor * 3.0f;

        for (int32 n = 0; n < numCloudModelsPerCloud; n++)
        {
            int32 i = VolumetricClouds_GetFirstFreeSlot();
            if (i == -1)
                return -1;

            ms_vc.bUsed[i] = true;
            ms_vc.bJustCreated[i] = true;

            ms_vc.alpha[i] = CGeneral::GetRandomNumberInRange(VOLUMETRIC_CLOUD_MIN_ALPHA, VOLUMETRIC_CLOUD_MAX_ALPHA);

            ms_vc.size[i].x = CGeneral::GetRandomNumberInRange(minRandomSizeX, maxRandomSizeX);
            ms_vc.size[i].y = CGeneral::GetRandomNumberInRange(minRandomSizeY, maxRandomSizeY);
            ms_vc.size[i].z = CGeneral::GetRandomNumberInRange(minRandomSizeZ, maxRandomSizeZ);

            ms_vc.pos[i].x = pos.x + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);
            ms_vc.pos[i].y = pos.y + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);
            ms_vc.pos[i].z = pos.z + CGeneral::GetRandomNumberInRange(-randomPositionShift, randomPositionShift);

            pos.x = ms_vc.pos[i].x;
            pos.y = ms_vc.pos[i].y;
            pos.z = ms_vc.pos[i].z;
        }
    }
    else
    {
        float maxRandomDistanceX = m_fVolumetricCloudMaxDistance;
        float maxRandomDistanceY = m_fVolumetricCloudMaxDistance;
        float maxRandomDistanceZ = m_fVolumetricCloudMaxDistance * 0.25f;

        CVector posMain = TheCamera.GetPosition();

        for (int32 i = 0; i < NUM_VOLUMETRIC_CLOUDS; i++)
        {
            ms_vc.bUsed[i] = true;
            ms_vc.bJustCreated[i] = true;

            ms_vc.alpha[i] = CGeneral::GetRandomNumberInRange(VOLUMETRIC_CLOUD_MIN_ALPHA, VOLUMETRIC_CLOUD_MAX_ALPHA);

            ms_vc.size[i].x = CGeneral::GetRandomNumberInRange(minRandomSizeX, maxRandomSizeX);
            ms_vc.size[i].y = CGeneral::GetRandomNumberInRange(minRandomSizeY, maxRandomSizeY);
            ms_vc.size[i].z = CGeneral::GetRandomNumberInRange(minRandomSizeZ, maxRandomSizeZ);

            ms_vc.pos[i].x = posMain.x + CGeneral::GetRandomNumberInRange(-maxRandomDistanceX, maxRandomDistanceX);
            ms_vc.pos[i].y = posMain.y + CGeneral::GetRandomNumberInRange(-maxRandomDistanceY, maxRandomDistanceY);
            ms_vc.pos[i].z = posMain.z + CGeneral::GetRandomNumberInRange(-maxRandomDistanceZ, maxRandomDistanceZ);
        }
    }

    return -1;
}

float CClouds::VolumetricCloudsGetMaxDistance()
{
    float maxDistance = VOLUMETRIC_CLOUD_MAX_DIST;
    float farPlane = Scene.camera->farPlane;

    if (farPlane < maxDistance)
        maxDistance = farPlane;

    return maxDistance;
}

void CClouds::VolumetricCloudsRender()
{
    CRenderZone zone("CClouds::VolumetricCloudsRender");
    if (IsCloudLayerEnabled() || IsRealSkyboxEnabled())
        return;
    if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
        return;

    FxQuality_e fxq = g_fx.GetFxQuality();

    m_fVolumetricCloudDensity = 1.0f;
    if (fxq == FX_QUALITY_MEDIUM)
        m_fVolumetricCloudDensity = 0.66f;
    if (fxq == FX_QUALITY_LOW)
        m_fVolumetricCloudDensity = 0.5f;

    m_VolumetricCloudsUsedNum = m_fVolumetricCloudDensity * NUM_VOLUMETRIC_CLOUDS;
    if (m_VolumetricCloudsUsedNum <= 0)
        return;
    if (m_VolumetricCloudsUsedNum > NUM_VOLUMETRIC_CLOUDS)
        m_VolumetricCloudsUsedNum = NUM_VOLUMETRIC_CLOUDS;

    m_fVolumetricCloudMaxDistance = VolumetricCloudsGetMaxDistance();

    CVector posCamera = TheCamera.GetPosition();
    static CVector gPosLastCamera;

    static float gfVolumetricCloudFader = 0.0f;

    if (m_bVolumetricCloudHeightSwitch)
    {
        if (posCamera.z < VOLUMETRIC_CLOUD_SWITCH_HEIGHT)
        {
            gfVolumetricCloudFader += CTimer::GetTimeStep() * VOLUMETRIC_CLOUD_FADER_SPEED;
            if (gfVolumetricCloudFader >= 255.0f)
            {
                gfVolumetricCloudFader = 255.0f;
                return;
            }
        }
        else
        {
            gfVolumetricCloudFader -= CTimer::GetTimeStep() * VOLUMETRIC_CLOUD_FADER_SPEED;
            if (gfVolumetricCloudFader < 0.0f)
                gfVolumetricCloudFader = 0.0f;
        }
    }
    else
    {
        gfVolumetricCloudFader = 0.0f;
    }

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);

    rw::Texture* pTexture = ms_vc.pTexture[V_CLOUD_TEXTURE_1];
    rw::Raster* pRaster = pTexture->raster;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, pRaster);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    uint32 transformFlags = rw::im3d::VERTEXUV | rw::im3d::VERTEXXYZ;

    float x, y, z;
    float sx, sy, sz;

    CVehicle* pVehicle = FindPlayerVehicle();

    CVector posPlayer = FindPlayerCoors();
    static CVector gPosLastPlayer;

    bool bCreateCloud = false;

    if (posCamera != gPosLastCamera)
        bCreateCloud = true;
    if (posPlayer != gPosLastPlayer)
        bCreateCloud = true;

    gPosLastCamera = posCamera;
    gPosLastPlayer = posPlayer;

    if (bCreateCloud)
    {
        CVector posCreate;

        if (pVehicle)
        {
            posCreate = pVehicle->GetMatrix().GetForward() * (m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD);
            posCreate += pVehicle->GetPosition();
        }
        else
        {
            posCreate = TheCamera.m_cameraMatrix.GetForward() * (m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD);
            posCreate += posCamera;
        }

        float createRandomX = 200.0f;
        float createRandomY = 200.0f;
        float createRandomZ = 50.0f;

        posCreate.x += CGeneral::GetRandomNumberInRange(-createRandomX, createRandomX);
        posCreate.y += CGeneral::GetRandomNumberInRange(-createRandomY, createRandomY);
        posCreate.z += CGeneral::GetRandomNumberInRange(-createRandomZ, createRandomZ);

        VolumetricClouds_Create(&posCreate);
    }

    int32 intensity = (CTimeCycle::GetSkyTopRed() + CTimeCycle::GetSkyTopGreen() + CTimeCycle::GetSkyTopBlue() + CTimeCycle::GetSkyBottomRed() + CTimeCycle::GetSkyBottomGreen() +
                       CTimeCycle::GetSkyBottomBlue()) /
                      6;

    int32 rgb = intensity + 64;
    if (rgb > 255)
        rgb = 255;

    const int32 r = rgb;
    const int32 g = rgb;
    const int32 b = rgb;

    int32 n = 0;

    int32 maxImmediateModeVerticesAvailable = 2034;

    for (int32 c = 0; c < m_VolumetricCloudsUsedNum; c++)
    {
        if (ms_vc.bUsed[c])
        {
            float fCloudDistance = (ms_vc.pos[c] - posCamera).Magnitude();

            ms_vc.pos[c].x += CWeather::WindDir.x * m_fVolumetricCloudWindMoveFactor;
            ms_vc.pos[c].y += CWeather::WindDir.y * m_fVolumetricCloudWindMoveFactor;

            if (!ms_vc.bJustCreated[c] && fCloudDistance > m_fVolumetricCloudMaxDistance)
            {
                VolumetricClouds_Delete(c);
                continue;
            }

            if (fCloudDistance < m_fVolumetricCloudMaxDistance || fCloudDistance > m_fVolumetricCloudMaxDistance + VOLUMETRIC_CLOUD_CREATE_AHEAD)
                ms_vc.bJustCreated[c] = false;

            int32 alphaCloud = ms_vc.alpha[c];
            alphaCloud -= (int32)gfVolumetricCloudFader;
            if (alphaCloud < 0)
                alphaCloud = 0;

            float fDist = m_fVolumetricCloudMaxDistance - VOLUMETRIC_CLOUD_FADE_DIST;
            if (fCloudDistance > fDist)
            {
                int32 iAlphaOriginal = alphaCloud;
                float fAlpha = alphaCloud;

                if (alphaCloud == 0 || fCloudDistance > m_fVolumetricCloudMaxDistance)
                {
                    alphaCloud = 0;
                }
                else
                {
                    float fTemp = fCloudDistance - fDist;
                    fTemp = (m_fVolumetricCloudMaxDistance - fDist) - fTemp;
                    fAlpha = (int32)(fTemp * fAlpha / (m_fVolumetricCloudMaxDistance - fDist));

                    alphaCloud = fAlpha;
                    if (alphaCloud < 0)
                        alphaCloud = 0;
                    if (alphaCloud > iAlphaOriginal)
                        alphaCloud = iAlphaOriginal;
                }

                if (alphaCloud == 0)
                    continue;
            }

            sx = ms_vc.size[c].x;
            sy = ms_vc.size[c].y;
            sz = ms_vc.size[c].z;
            x = ms_vc.pos[c].x;
            y = ms_vc.pos[c].y;
            z = ms_vc.pos[c].z;

            CVector cloudPos(x, y, z);

            int32 colorIndex = 0;
            int32 colorIndexCount = 0;

            int32 alpha[3];

            for (int32 a = 0; a < 3; a++)
            {
                CVector vect = cloudPos - posCamera;
                if (vect.x != 0.0f || vect.y != 0.0f || vect.z != 0.0f)
                    vect.Normalise();
                CVector norm = ms_vc.quadNormal[a];
                float dot = DotProduct(vect, norm);

                alpha[a] = CMaths::Abs(dot) * alphaCloud;
            }

            const rw::uint8 r8 = (rw::uint8)r, g8 = (rw::uint8)g, b8 = (rw::uint8)b;
            rw::RGBA color[3] = {{r8, g8, b8, (rw::uint8)alpha[0]}, {r8, g8, b8, (rw::uint8)alpha[1]}, {r8, g8, b8, (rw::uint8)alpha[2]}};

            for (int32 i = 0; i < NUM_VOLUMETRIC_CLOUD_VERTICES; i++)
            {
                TempVertexBuffer.m_3d[n].setX(x + sx * ms_vc.modelX[i]);
                TempVertexBuffer.m_3d[n].setY(y + sy * ms_vc.modelY[i]);
                TempVertexBuffer.m_3d[n].setZ(z + sz * ms_vc.modelZ[i]);
                TempVertexBuffer.m_3d[n].setColor(color[colorIndex].red, color[colorIndex].green, color[colorIndex].blue, color[colorIndex].alpha);

                colorIndexCount++;
                if (colorIndexCount == 6)
                {
                    colorIndex++;
                    colorIndexCount = 0;
                }

                TempVertexBuffer.m_3d[n].setU(ms_vc.modelU[i]);
                TempVertexBuffer.m_3d[n].setV(ms_vc.modelV[i]);

                n++;

                if (n == maxImmediateModeVerticesAvailable)
                {
                    rw::im3d::Transform(TempVertexBuffer.m_3d, n, NULL, transformFlags);
                    {
                        rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
                        rw::im3d::End();
                    }
                    n = 0;
                }
            }
        }
    }

    if (n > 0)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, n, NULL, transformFlags);
        rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
        rw::im3d::End();
    }

    CPostEffects::ImmediateModeRenderStatesReStore();
}

void CClouds::MovingFogInit()
{
    ms_mf.quadVT[0] = 0;
    ms_mf.quadVT[1] = 1;
    ms_mf.quadVT[2] = 2;
    ms_mf.quadVT[3] = 0;
    ms_mf.quadVT[4] = 2;
    ms_mf.quadVT[5] = 3;

    for (int32 i = 0; i < NUM_MOVING_FOG; i++)
        ms_mf.bUsed[i] = false;

    ms_mf.windVector.x = MOVING_FOG_WIND;
    ms_mf.windVector.y = MOVING_FOG_WIND;
    ms_mf.windVector.z = 0.0f;
}

float CClouds::MovingFog_GetFXIntensity()
{
    return CWeather::Foggyness_SF;
}

CVector CClouds::MovingFog_GetWind()
{
    return ms_mf.windVector;
}

int32 CClouds::MovingFog_GetFirstFreeSlot()
{
    for (int32 i = 0; i < NUM_MOVING_FOG; i++)
    {
        if (!ms_mf.bUsed[i])
            return i;
    }
    return -1;
}

void CClouds::MovingFog_Delete(int32 id)
{
    if (id < 0)
        id = 0;
    if (id > NUM_MOVING_FOG - 1)
        id = NUM_MOVING_FOG - 1;

    ms_mf.bUsed[id] = false;
}

void CClouds::MovingFog_Create(CVector* pPos)
{
    int32 i = MovingFog_GetFirstFreeSlot();
    if (i == -1)
        return;

    CVector posCreation = *pPos;

    ms_mf.pos[i].x = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD, MOVING_FOG_SPREAD);
    ms_mf.pos[i].y = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD, MOVING_FOG_SPREAD);
    ms_mf.pos[i].z = CGeneral::GetRandomNumberInRange(-MOVING_FOG_SPREAD_Z, MOVING_FOG_SPREAD_Z);
    ms_mf.pos[i] += posCreation;

    ms_mf.fSize[i] = CGeneral::GetRandomNumberInRange(4.0f, 10.0f);
    ms_mf.fAlpha[i] = 1.0f;
    ms_mf.fAlphaMax[i] = CGeneral::GetRandomNumberInRange(8.0f, 20.0f);
    ms_mf.fSpeedFactor[i] = CGeneral::GetRandomNumberInRange(0.5f, 1.2f);

    ms_mf.bUsed[i] = true;
}

void CClouds::MovingFog_Update()
{
    if (MovingFog_GetFXIntensity() == 0.0f)
        return;

    CVector posCamera = TheCamera.GetPosition();

    float fDistanceMax = 60.0f;

    CVector wind = MovingFog_GetWind();

    for (int32 i = 0; i < NUM_MOVING_FOG; i++)
    {
        float fDistance = (ms_mf.pos[i] - posCamera).Magnitude();

        if (ms_mf.bUsed[i])
        {
            ms_mf.pos[i].x += wind.x * ms_mf.fSpeedFactor[i];
            ms_mf.pos[i].y += wind.y * ms_mf.fSpeedFactor[i];

            if (fDistance > fDistanceMax)
            {
                ms_mf.fAlpha[i] -= CTimer::GetTimeStep();
                if (ms_mf.fAlpha[i] <= 0.0f)
                    MovingFog_Delete(i);
            }
            else
            {
                ms_mf.fAlpha[i] += CTimer::GetTimeStep();
                if (ms_mf.fAlpha[i] > ms_mf.fAlphaMax[i])
                    ms_mf.fAlpha[i] = ms_mf.fAlphaMax[i];
            }
        }
        else
        {
            MovingFog_Create(&posCamera);
        }
    }
}

void CClouds::MovingFogRender()
{
    CRenderZone zone("CClouds::MovingFogRender");
    if (MovingFog_GetFXIntensity() == 0.0f)
        return;

    if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
        return;

    float fadeSpeedFactor = 1.0f / MOVING_FOG_FADE_TIME;
    float fadeValue = CTimer::GetTimeStep() * fadeSpeedFactor;

    if (!CCullZones::CamNoRain() || !CCullZones::PlayerNoRain())
    {
        fgMovingFogAlphaFader += fadeValue;
        if (fgMovingFogAlphaFader > 1.0f)
            fgMovingFogAlphaFader = 1.0f;
    }
    else
    {
        fgMovingFogAlphaFader -= fadeValue;
        if (fgMovingFogAlphaFader < 0.0f)
            fgMovingFogAlphaFader = 0.0f;
    }

    if (CWeather::UnderWaterness >= CPostEffects::GetWaterFXStartUnderWaterness())
        fgMovingFogAlphaFader = 0.0f;

    if (fgMovingFogAlphaFader == 0.0f)
        return;

    CVector posCamera = TheCamera.GetPosition();

    CVector camUp = TheCamera.GetUp();
    CVector camRight = TheCamera.GetRight();

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);

    rw::Texture* pTexture = gpCloudTex[1];
    rw::Raster* pRaster = pTexture->raster;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, pRaster);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    uint32 transformFlags = rw::im3d::VERTEXUV | rw::im3d::VERTEXXYZ;

    float x, y, z;
    float u, v;
    float s;

    int32 n = 0;

    int32 maxImmediateModeVerticesAvailable = 2046;

    const int32 intensity = 132;
    int32 r = CTimeCycle::GetFogRed() + intensity;
    if (r > 255)
        r = 255;
    int32 g = CTimeCycle::GetFogGreen() + intensity;
    if (g > 255)
        g = 255;
    int32 b = CTimeCycle::GetFogBlue() + intensity;
    if (b > 255)
        b = 255;

    for (int32 c = 0; c < NUM_MOVING_FOG; c++)
    {
        if (ms_mf.bUsed[c])
        {
            s = ms_mf.fSize[c];
            x = ms_mf.pos[c].x;
            y = ms_mf.pos[c].y;
            z = ms_mf.pos[c].z;

            CVector up, right;

            float width;
            float height;

            width = s * 0.5f;
            height = s * 0.5f;

            up.x = camUp.x * height;
            up.y = camUp.y * height;
            up.z = camUp.z * height;

            right.x = camRight.x * width;
            right.y = camRight.y * width;
            right.z = camRight.z * width;

            const int32 a = ms_mf.fAlpha[c] * MovingFog_GetFXIntensity() * fgMovingFogAlphaFader;

            for (int32 i = 0; i < NUM_MOVING_FOG_VERTICES; i++)
            {
                float vx, vy, vz;

                if (ms_mf.quadVT[i] == 0)
                {
                    vx = x + right.x + up.x;
                    vy = y + right.y + up.y;
                    vz = z + right.z + up.z;
                    u = 0.0f;
                    v = 0.0f;
                }
                else if (ms_mf.quadVT[i] == 1)
                {
                    vx = x + right.x - up.x;
                    vy = y + right.y - up.y;
                    vz = z + right.z - up.z;
                    u = 1.0f;
                    v = 0.0f;
                }
                else if (ms_mf.quadVT[i] == 2)
                {
                    vx = x - right.x - up.x;
                    vy = y - right.y - up.y;
                    vz = z - right.z - up.z;
                    u = 1.0f;
                    v = 1.0f;
                }
                else if (ms_mf.quadVT[i] == 3)
                {
                    vx = x - right.x + up.x;
                    vy = y - right.y + up.y;
                    vz = z - right.z + up.z;
                    u = 0.0f;
                    v = 1.0f;
                }

                TempVertexBuffer.m_3d[n].setX(vx);
                TempVertexBuffer.m_3d[n].setY(vy);
                TempVertexBuffer.m_3d[n].setZ(vz);
                TempVertexBuffer.m_3d[n].setColor(r, g, b, a);
                TempVertexBuffer.m_3d[n].setU(u);
                TempVertexBuffer.m_3d[n].setV(v);
                n++;

                if (n == maxImmediateModeVerticesAvailable)
                {
                    rw::im3d::Transform(TempVertexBuffer.m_3d, n, NULL, transformFlags);
                    {
                        rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
                        rw::im3d::End();
                    }
                    n = 0;
                }
            }
        }
    }

    if (n > 0)
    {
        rw::im3d::Transform(TempVertexBuffer.m_3d, n, NULL, transformFlags);
        {
            rw::im3d::RenderPrimitive(rw::PRIMTYPETRILIST);
            rw::im3d::End();
        }
    }

    CPostEffects::ImmediateModeRenderStatesReStore();

    MovingFog_Update();
}
