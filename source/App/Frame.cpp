#include "Frame.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioStream.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Threading/JobManager.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Radar.h"
#include "../GUI/Gui.h"
#include "../GUI/Menu/ImGuiMenu.h"
#include "../GUI/Screenshot.h"
#include "../ModLoader/ModLoader.h"
#include "../Network/NetGame.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Input/PadState.h"
#include "../Plugins/PluginManager.h"
#include "../Renderer/Color.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Font.h"
#include "../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/Lights.h"
#include "../Renderer/RwStuff/RwCam.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../Renderer/Sprite2d.h"
#include "../Vehicles/Heli.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "../World/Objects/ObjectMaterial.h"
#include "../World/Scene/Coronas.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/Effects/WaterCannon.h"
#include "../World/Scene/Frame.h"
#include "../World/Scene/FrameView.h"
#include "../World/Scene/GpuScene.h"
#include "../World/Scene/Occlusion.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/PostEffects.h"
#include "../World/Scene/RealTimeShadow.h"
#include "../World/Scene/Renderer.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Scene/StencilShadows.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/StreamingThread.h"
#include "../World/World.h"
#include "App.h"
#include "RwPlugins.h"
#include "Skeleton.h"

#include <SDL3/SDL.h>
#include <tracy/Tracy.hpp>

static CRGBA gColourTop;

static FrameTimings s_frameTimings;
static uint64 s_netTime;

const FrameTimings& GetFrameTimings()
{
    return s_frameTimings;
}

void DoRWStuffEndOfFrame()
{
    ASSERT(!rw::vk::inList(), "nothing can be presented while a frame is built");
    ZoneScopedN("DoRWStuffEndOfFrame");
    Scene.camera->endUpdate();
    RsCameraShowRaster(Scene.camera);
    FrameMark;
}

static rw::bool32 Initialise3D(void* param)
{
    if (RsRwInitialize(param))
    {
        return CGame::InitialiseRenderWare();
    }
    return FALSE;
}

static void Terminate3D(void* param)
{
    CGame::ShutdownRenderWare();

    RsRwTerminate();
}

void InitialiseGame()
{
    CGame::Initialise("DATA\\GTA.DAT");

    AudioEngine.Restart();
}

// what sa-mp did in the d3d device's Present, the menu's frames run it too
static void ProcessPresentHook()
{
    uint64 netStart = SDL_GetTicksNS();
    NetGameProcessFrame();
    ScriptAudioStreamsProcess();
    s_netTime = SDL_GetTicksNS() - netStart;
}

static bool IsSceneSeen()
{
    return !FrontEndMenuManager.m_bMenuActive && TheCamera.GetScreenFadeStatus() != DARK_SCREEN;
}

static void ProcessGame(bool bDrawn)
{
    rw::vk::reflexMarker(rw::vk::REFLEX_SIMULATION_START);

    CTimer::Update();

    // mod loader: the refresh asked for, before the world's processed and its render lists are built
    CModLoader::Process();

    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();

    CPointLights::InitForFrame();

    rw::vk::reflexMarker(rw::vk::REFLEX_INPUT_SAMPLE);
    CGame::Process();

    if (bDrawn)
    {
        ProcessPresentHook();
        const bool bScene = IsSceneSeen();
        if (bScene)
        {
            rw::V2d pos = {RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f};
            RsMouseSetPos(&pos);
        }
        GuiProcess(bScene);
    }

    AudioEngine.Service();

    rw::vk::reflexMarker(rw::vk::REFLEX_SIMULATION_END);
}

static int32 GetAntialiasing()
{
    return FrontEndMenuManager.m_PrefsAntiAliasingLevel > 0 ? FrontEndMenuManager.m_PrefsAntiAliasingMode : ANTIALIASING_MSAA;
}

static void BuildScene()
{
    CRenderer::ConstructRenderList();

    CRenderer::PreRender();

    CWorld::ProcessPedsAfterPreRender();
    NetGameProcessPedsAfterPreRender();

    g_realTimeShadowMan.Update();

    // from here on the scene's drawing reads this, not the game's
    TakeFrameView();

    // before the mirror's pass, it draws them too
    CPointLights::BeforeRender();
    CGpuScene::Dispatch();
    COcclusion::CaptureDepth();

    ObjectMaterialsPreRender();
    rw::vk::trackMotion(GetAntialiasing() == ANTIALIASING_TAA);
    StartSceneCollect();

    CCoronas::BeforeRender();
    CWaterCannons::BeforeRender();
    CShadows::BeforeRender();
    StencilShadowsBeforeRender();
    // after the coronas and the shadows, it gives them the next frame's
    CHeli::BeforeRender();
    CSpecialFX::BeforeRender();
    g_fx.BeforeRender();
    CPostEffects::BeforeRender();
    CHud::BeforeRender();
    CRadar::BeforeRender();
    GuiBeforeRender();
}

static void BuildMenu()
{
    CHud::BeforeRender();
    GuiBeforeRender();
}

static void RenderScenePasses()
{
    CMirrors::BeforeMainRender();

    const int32 antialiasing = GetAntialiasing();
    const int32 quality = FrontEndMenuManager.m_PrefsAntiAliasingLevel - 1;
    if (antialiasing == ANTIALIASING_TAA)
        rw::vk::later([quality] { rw::vk::taaBegin(quality); });

    if (g_view.weather.LightningFlash)
    {
        g_view.colours.m_nSkyBottomRed = g_view.colours.m_nSkyBottomGreen = g_view.colours.m_nSkyBottomBlue = 255;
        DoRWStuffStartOfFrame_Horizon(255, 255, 255, 255, 255, 255, 255);
    }
    else
        DoRWStuffStartOfFrame_Horizon(g_view.colours.m_nSkyTopRed, g_view.colours.m_nSkyTopGreen, g_view.colours.m_nSkyTopBlue, g_view.colours.m_nSkyBottomRed,
                                      g_view.colours.m_nSkyBottomGreen, g_view.colours.m_nSkyBottomBlue, 255);

    DefinedState();

    Scene.camera->setFarPlane(g_view.colours.m_fFarClip);
    Scene.camera->fogPlane = g_view.colours.m_fFogStart;

    CMirrors::RenderMirrorBuffer();

    RenderScene(true);
    RenderWeaponPeds();

    RenderEffects();

    if ((TheCamera.GetBlurType() == 0 || TheCamera.GetBlurType() == 2) && TheCamera.m_ScreenReductionPercentage > 0.0f)
        TheCamera.SetMotionBlurAlpha(150);

    TheCamera.RenderMotionBlur();

    if (antialiasing == ANTIALIASING_CMAA2)
        rw::vk::later([quality] { rw::vk::cmaa(quality); });
    else if (antialiasing == ANTIALIASING_TAA)
        rw::vk::later([] { rw::vk::taa(); });

    Render2dStuff();
}

static void RenderMenuBackground()
{
    CDraw::CalculateAspectRatio(FrontEndMenuManager.m_PrefsUseWideScreen, TheCamera.m_WideScreenOn);
    CameraSize(Scene.camera, NULL, CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f)), CDraw::GetAspectRatio());
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
    Scene.camera->clear((rw::RGBA*)&gColourTop, rw::Camera::CLEARZ);
    RsCameraBeginUpdate(Scene.camera);
}

static void RenderOverlays()
{
    drawMenu();

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    DoFade();

    Render2dStuffAfterFade();

    // the gui changes the world
    WaitForSceneBuild();

    GuiRender();
    CPluginManager::Present();
    // samp's cursor is d3d9's hardware one, over all that's drawn: the plugins' windows too
    GuiRenderCursor();
}

// all that a frame draws, in its order. it's put in here while the world stands still, and drawn from here alone
static rw::vk::FrameList* s_pFrameList;

static void BuildFrame()
{
    ZoneScopedN("BuildFrame");
    // the drawing reads these as they are, it's done with the last frame's
    UpdateRenderSettings();
    CustomPipeUpdateWind();
    CustomPipeUpdateTessellation();
    UpdateRenderEnv();
    SetLightsWithTimeOfDayColour(Scene.world);

    const bool bScene = IsSceneSeen();
    if (bScene)
    {
        BuildScene();
        // samp: textdraw model previews render to texture before the main camera update
        GuiPreRender();
        if (AreRtShadowsEnabled() || AreRtReflectionsEnabled())
            WaitForSceneCollect();
        RtShadowsBuild();
    }
    else
        BuildMenu();

    if (!s_pFrameList)
        s_pFrameList = rw::vk::createFrameList();
    rw::vk::beginFrameList(s_pFrameList);
    if (bScene)
        RenderScenePasses();
    else
        RenderMenuBackground();
    RenderOverlays();
    Scene.camera->endUpdate();
    rw::vk::endFrameList(s_pFrameList);

    CImGuiMenu::Frame();
    if (!IsScreenshotRequested())
        ClientProcessScreenshot();
}

static void DrawFrame(bool bScreenshot)
{
    ZoneScopedN("DrawFrame");
    const uint64 start = SDL_GetTicksNS();
    rw::vk::setDrawThread(TRUE);
    rw::vk::drawFrameList(s_pFrameList);
    EndSceneParts();
    const uint64 drawn = SDL_GetTicksNS();
    if (bScreenshot)
        ClientProcessScreenshot();
    Scene.camera->showRaster(0);
    rw::vk::setDrawThread(FALSE);
    FrameMark;
    s_frameTimings.draw = drawn - start;
    s_frameTimings.present = SDL_GetTicksNS() - drawn;
}

// the render thread draws a frame's list and shows it while the game goes on with the next frame's world. the game waits
// for it before it builds that one, so all that a frame is drawn from is there once
static SDL_Thread* s_pRenderThread;
static SDL_Semaphore* s_pFrameBuilt;
static SDL_Semaphore* s_pFrameDrawn;
static bool s_bFrameGiven;
static bool s_bRenderStops;

static int RenderMain(void* pData)
{
    CJobManager::AttachRenderThread();
    for (;;)
    {
        SDL_WaitSemaphore(s_pFrameBuilt);
        if (s_bRenderStops)
            return 0;
        DrawFrame(false);
        SDL_SignalSemaphore(s_pFrameDrawn);
    }
}

void WaitForDrawing()
{
    if (!s_bFrameGiven)
        return;
    ZoneScopedN("WaitForDrawing");
    ASSERT(SDL_IsMainThread(), "only the game's thread touches the gpu besides the render's");
    SDL_WaitSemaphore(s_pFrameDrawn);
    s_bFrameGiven = false;
    rw::vk::lendStates(FALSE);
}

static void GiveFrame()
{
    if (IsScreenshotRequested())
    {
        DrawFrame(true);
        return;
    }
    if (!s_pRenderThread)
    {
        s_pFrameBuilt = SDL_CreateSemaphore(0);
        s_pFrameDrawn = SDL_CreateSemaphore(0);
        s_bRenderStops = false;
        s_pRenderThread = SDL_CreateThread(RenderMain, "Render", NULL);
        rw::vk::setDrawWait(WaitForDrawing);
    }
    if (!s_pRenderThread)
    {
        DrawFrame(false);
        return;
    }
    rw::vk::lendStates(TRUE);
    s_bFrameGiven = true;
    SDL_SignalSemaphore(s_pFrameBuilt);
}

void StopDrawing()
{
    WaitForDrawing();
    // it queues its textures' uploads
    CStreamingThread::Stop();
    // nothing is drawn any more, what's destroyed goes at once
    rw::vk::queueGpuWork(FALSE);
    if (!s_pRenderThread)
        return;
    rw::vk::setDrawWait(NULL);
    s_bRenderStops = true;
    SDL_SignalSemaphore(s_pFrameBuilt);
    SDL_WaitThread(s_pRenderThread, NULL);
    s_pRenderThread = NULL;
    SDL_DestroySemaphore(s_pFrameBuilt);
    SDL_DestroySemaphore(s_pFrameDrawn);
}

void Idle(void* param)
{
    ZoneScopedN("Idle");
    // no minimum frame time (sa-mp's 2 ms, the original's 14), the frame limiter in the menu caps instead

    const bool bDrawn = param != NULL;
    const uint64 frameStart = SDL_GetTicksNS();
    rw::vk::queueGpuWork(TRUE);
    CStreamingThread::Start();
    ProcessGame(bDrawn);
    const uint64 updated = SDL_GetTicksNS();

    WaitForDrawing();
    rw::vk::deleteDrawn();
    if (!bDrawn)
    {
        rw::vk::flushGpuWork();
        return;
    }
    const uint64 waited = SDL_GetTicksNS();

    rw::vk::reflexMarker(rw::vk::REFLEX_RENDERSUBMIT_START);

    // before the build's own, the overlay shows the last frame's
    s_frameTimings.update = updated - frameStart - s_netTime;
    s_frameTimings.net = s_netTime;
    s_frameTimings.wait = waited - updated;

    BuildFrame();
    GiveFrame();
    s_frameTimings.build = SDL_GetTicksNS() - waited;
}

RsEventStatus AppEventHandler(RsEvent event, void* param)
{
    switch (event)
    {
        case rsINITIALIZE:
            CGame::InitialiseOnceBeforeRW();
            return RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR;

        case rsCAMERASIZE:
        {
            WaitForDrawing();
            float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));
            CameraSize(Scene.camera, (rw::Rect*)param, ViewWindow, 4.0f / 3.0f);
            return rsEVENTPROCESSED;
        }

        case rsRWINITIALIZE:
        {
            rw::bool32 rt = Initialise3D(param);
            return rt ? rsEVENTPROCESSED : rsEVENTERROR;
        }

        case rsRWTERMINATE:
            Terminate3D(param);
            return rsEVENTPROCESSED;

        case rsTERMINATE:
            CGame::FinalShutdown();
            return rsEVENTPROCESSED;

        case rsPLUGINATTACH:
            return PluginAttach() ? rsEVENTPROCESSED : rsEVENTERROR;

        case rsINPUTDEVICEATTACH:
            AttachInputDevices();
            return rsEVENTPROCESSED;

        case rsIDLE:
            Idle(param);
            return rsEVENTPROCESSED;

        default:
            return rsEVENTNOTPROCESSED;
    }
}
