// the frame: its order, from the game's step to the present, and the app's events
#include "Frame.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioStream.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../GUI/Gui.h"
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
#include "../Renderer/RwStuff/RwPlugins.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../Renderer/Sprite2d.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "../Renderer/World/Frame.h"
#include "../Renderer/World/GpuScene.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/RealTimeShadow.h"
#include "../Renderer/World/Renderer.h"
#include "../Renderer/World/RtShadows.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../World/Camera/Camera.h"
#include "../World/Game.h"
#include "../World/Objects/ObjectMaterial.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "App.h"
#include "Skeleton.h"

#include <SDL3/SDL_timer.h>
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
    ZoneScopedN("DoRWStuffEndOfFrame");
    Scene.camera->endUpdate();

    // sa-mp's Present hook, so the menu's frames run it too
    uint64 netStart = SDL_GetTicksNS();
    NetGameProcessFrame();
    ScriptAudioStreamsProcess();
    s_netTime = SDL_GetTicksNS() - netStart;
    CPluginManager::Present();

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

    // no gamma ramp restore, brightness is a curve over the frame and the desktop's ramp is never changed
    RsRwTerminate();
}

void InitialiseGame()
{
    CGame::Initialise("DATA\\GTA.DAT");

    AudioEngine.Restart();
}

void Idle(void* param)
{
    ZoneScopedN("Idle");
    // no minimum frame time (sa-mp's 2 ms, the original's 14), the frame limiter in the menu caps instead

    uint64 frameStart = SDL_GetTicksNS();

#ifdef RW_VULKAN
    // nvidia reflex: the frame's markers, the device marks its submit and present
    rw::vk::reflexMarker(rw::vk::REFLEX_SIMULATION_START);
#endif

    CTimer::Update();

    // mod loader: the refresh asked for, before the world's processed and its render lists are built
    CModLoader::Process();

    UpdateRenderSettings();
    CustomPipeUpdateWind();
    CustomPipeUpdateTessellation();

    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();

    CPointLights::InitForFrame();

#ifdef RW_VULKAN
    // the pads take the pumped input first thing
    rw::vk::reflexMarker(rw::vk::REFLEX_INPUT_SAMPLE);
#endif
    CGame::Process();

    AudioEngine.Service();

    UpdateRenderEnv();
    SetLightsWithTimeOfDayColour(Scene.world);

#ifdef RW_VULKAN
    rw::vk::reflexMarker(rw::vk::REFLEX_SIMULATION_END);
#endif

    if (param == NULL)
        return;

    uint64 updated = SDL_GetTicksNS();

#ifdef RW_VULKAN
    // from here the frame is built and recorded, the present thread submits it
    rw::vk::reflexMarker(rw::vk::REFLEX_RENDERSUBMIT_START);
#endif

    if (!FrontEndMenuManager.m_field5c && TheCamera.GetScreenFadeStatus() != DARK_SCREEN)
    {
        rw::V2d pos;
        pos.x = RsGlobal.screenWidth * 0.5f;
        pos.y = RsGlobal.screenHeight * 0.5f;
        RsMouseSetPos(&pos);

        CRenderer::ConstructRenderList();

        CRenderer::PreRender();
        CWorld::ProcessPedsAfterPreRender();
        NetGameProcessPedsAfterPreRender();

        g_realTimeShadowMan.Update();

        // before the mirror's pass, it draws them too
        CGpuScene::Dispatch();

        CMirrors::BeforeMainRender();

        // samp: textdraw model previews render to texture before the main camera update
        GuiPreRender();
        ObjectMaterialsPreRender();

#ifdef RW_VULKAN
        // optimisation: before the camera's update, whose pass the build would otherwise end and begin again,
        // resolving its multisampled colour for nothing
        RtShadowsBuild();
#endif

        if (CWeather::LightningFlash)
        {
            CTimeCycle::SetFogRed(255);
            CTimeCycle::SetFogGreen(255);
            CTimeCycle::SetFogBlue(255);
            if (!DoRWStuffStartOfFrame_Horizon(255, 255, 255, 255, 255, 255, 255))
                return;
        }
        else
        {
            if (!DoRWStuffStartOfFrame_Horizon(CTimeCycle::m_CurrentColours.m_nSkyTopRed, CTimeCycle::m_CurrentColours.m_nSkyTopGreen, CTimeCycle::m_CurrentColours.m_nSkyTopBlue,
                                               CTimeCycle::m_CurrentColours.m_nSkyBottomRed, CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                               CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255))
                return;
        }

        DefinedState();

        Scene.camera->setFarPlane(CTimeCycle::GetFarClip());
        Scene.camera->fogPlane = CTimeCycle::GetFogStart();

        CMirrors::RenderMirrorBuffer();

        RenderScene();

        CVisibilityPlugins::RenderWeaponPedsForPC();
        CVisibilityPlugins::ResetWeaponPedsForPC();

        RenderEffects();

        if ((TheCamera.GetBlurType() == 0 || TheCamera.GetBlurType() == 2) && TheCamera.m_ScreenReductionPercentage > 0.0f)
            TheCamera.SetMotionBlurAlpha(150);

        TheCamera.RenderMotionBlur();

        Render2dStuff();
    }
    else
    {
        CDraw::CalculateAspectRatio(FrontEndMenuManager.m_PrefsUseWideScreen, TheCamera.m_WideScreenOn);
        CameraSize(Scene.camera, NULL, CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f)), CDraw::GetAspectRatio());
        CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
        Scene.camera->clear((rw::RGBA*)&gColourTop, rw::Camera::CLEARZ);
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
    }

    uint64 rendered = SDL_GetTicksNS();

    drawMenu();

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    DoFade();

    Render2dStuffAfterFade();

    // samp: the gui overlay of its d3d9 present hook, over the fade
    GuiRender();

    uint64 drawn = SDL_GetTicksNS();
    DoRWStuffEndOfFrame();
    uint64 frameEnd = SDL_GetTicksNS();

    s_frameTimings.update = updated - frameStart;
    s_frameTimings.scene = rendered - updated;
    s_frameTimings.ui = drawn - rendered;
    s_frameTimings.net = s_netTime;
    s_frameTimings.present = frameEnd - drawn - s_netTime;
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
