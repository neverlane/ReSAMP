#include "Frame.h"

#include "../../App/Skeleton.h"
#include "../../Audio/AudioEngine.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Rect.h"
#include "../../Core/Threading/JobManager.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/OnscreenTimer.h"
#include "../../FrontEnd/Radar.h"
#include "../../GUI/Gui.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Color.h"
#include "../../Renderer/Draw.h"
#include "../../Renderer/Font.h"
#include "../../Renderer/Pipes/CustomCarEnvMapPipeline.h"
#include "../../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/Lights.h"
#include "../../Renderer/RwStuff/RenderEnv.h"
#include "../../Renderer/RwStuff/RwCam.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/ScreenScale.h"
#include "../../Renderer/Sprite2d.h"
#include "../../Scripts/Script.h"
#include "../../Vehicles/Heli.h"
#include "../../Weapons/WeaponEffects.h"
#include "../Birds.h"
#include "../Camera/Camera.h"
#include "../Fluff.h"
#include "../Game.h"
#include "../Garages.h"
#include "../Glass.h"
#include "../Objects/BreakObject.h"
#include "../Pickups.h"
#include "../Plants/PC_PlantsMgr.h"
#include "../Ropes.h"
#include "../Streaming/Streaming.h"
#include "../Water/WaterLevel.h"
#include "../Weather/Clock.h"
#include "../Weather/TimeCycle.h"
#include "../Weather/Weather.h"
#include "../ZoneCull.h"
#include "CloudLayer.h"
#include "Clouds.h"
#include "Coronas.h"
#include "DebugDraw.h"
#include "Effects/Fx.h"
#include "Effects/FxEmitter.h"
#include "Effects/FxManager.h"
#include "Effects/Skidmarks.h"
#include "Effects/SpecialFX.h"
#include "Effects/WaterCannon.h"
#include "FrameView.h"
#include "PointLights.h"
#include "PostEffects.h"
#include "RealSkybox.h"
#include "Renderer.h"
#include "RtShadows.h"
#include "Shadows.h"
#include "StencilShadows.h"
#include "VisibilityPlugins.h"

#include <atomic>
#include <tracy/Tracy.hpp>

// in 640x448 units from the screen's centre
#define SCOPE_CLEAR_HALF_WIDTH 210.0f
#define SNIPER_SCOPE_CLEAR_HALF_HEIGHT 210.0f
#define ROCKET_SCOPE_CLEAR_TOP 180.0f
#define ROCKET_SCOPE_CLEAR_BOTTOM 170.0f
#define FADE_RECT_MARGIN 5

bool DoRWStuffStartOfFrame(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha)
{
    CDraw::CalculateAspectRatio(FrontEndMenuManager.m_PrefsUseWideScreen, TheCamera.m_WideScreenOn);
    CRGBA ColourTop;
    CRGBA ColourBottom;

    CFont::SetAlphaFade(255.0f);

    ColourTop.red = TopRed;
    ColourTop.green = TopGreen;
    ColourTop.blue = TopBlue;
    ColourTop.alpha = alpha;
    ColourBottom.red = BottomRed;
    ColourBottom.green = BottomGreen;
    ColourBottom.blue = BottomBlue;
    ColourBottom.alpha = alpha;

    float ViewWindow = CMaths::Tan(CDraw::GetFOV() * (PI / 360.0f));

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    Scene.camera->clear((rw::RGBA*)&ColourTop, rw::Camera::CLEARZ);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    CSprite2d::InitPerFrame();

    if (alpha != 0)
    {
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), ColourBottom, ColourBottom, ColourTop, ColourTop);
    }

    return true;
}

// optimisation: the sky after the solid world, at the far plane where nothing's been drawn, it isn't shaded and
// written over the whole screen first. not under the volumetric layer, that's drawn before the world
static bool IsSkyDrawnLast()
{
    return !IsCloudLayerEnabled();
}

bool DoRWStuffStartOfFrame_Horizon(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha)
{
    CRenderZone zone("DoRWStuffStartOfFrame_Horizon");
    float ViewWindow = CMaths::Tan((g_view.fov * (PI / 360.0f)));

    CameraSize(Scene.camera, NULL, ViewWindow, g_view.aspectRatio);

    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);

    // the colour too, to the fog's that the world fades into, with a far clip nearer than the sky polys: the swapchain
    // image's last contents are undefined, and show (differently in each image, flickering) wherever nothing's drawn,
    // as with sa-mp's weathers past the table read at night (0 around 22:00). optimisation: else the sky polys cover it
    CRGBA ClearColour(BottomRed, BottomGreen, BottomBlue, 255);
    Scene.camera->clear((rw::RGBA*)&ClearColour, (CClouds::SkyPolysCoverView() ? 0 : rw::Camera::CLEARIMAGE) | rw::Camera::CLEARZ | rw::Camera::CLEARSTENCIL);

    if (!RsCameraBeginUpdate(Scene.camera))
        return false;

    DefinedState();
    TheCamera.UpdateViewMatrix();

    if (!IsSkyDrawnLast())
        CClouds::RenderSkyPolys();

    return true;
}

static const int32 DUAL_PASS_ALPHA_REF = 128;

static void RenderSky()
{
    CRenderZone zone("RenderSky");
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);

    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
    {
        CMovingThings::Render_BeforeClouds();
        CClouds::Render();
        RealSkyboxRender();
        CloudLayerRender();
    }
}

static void RenderSkyBehindWorld()
{
    // the alpha test as the frame starts, the world's would drop the clouds' faint parts
    uint32 nAlphaRef = rw::GetRenderState(rw::ALPHATESTREF);
    rw::SetRenderState(rw::ALPHATESTREF, 2);
    rw::SetRenderState(rw::GSALPHATEST, FALSE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::vk::setFarDepth(TRUE);
    CClouds::RenderSkyPolys();
    RenderSky();
    rw::vk::setFarDepth(FALSE);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    rw::SetRenderState(rw::GSALPHATEST, TRUE);
    rw::SetRenderState(rw::GSALPHATESTREF, DUAL_PASS_ALPHA_REF);
    rw::SetRenderState(rw::ALPHATESTREF, nAlphaRef);
}

// the peds, the vehicles with all that's sorted, and the weapons: parts of the frame's draws workers build while the
// main thread draws the rest around them. what's sorted is by two, the peds with its far half, the weapons are by the
// one that's done last
enum
{
    SCENE_PART_PEDS,
    SCENE_PART_FAR_SOLID,
    SCENE_PART_NEAR_SOLID,
    SCENE_PART_FAR,
    SCENE_PART_NEAR,
    SCENE_PART_WEAPONS,
    NUM_SCENE_PARTS
};
static rw::vk::DrawPart* s_apParts[NUM_SCENE_PARTS];
// a job puts its entities in its list while the scene is built, then its parts are recorded from it as it's drawn
static CJobGroup s_collectGroup;
static CJobGroup s_partGroup;
static thread_local int32 s_nPartJob;
static std::atomic<int32> s_nPartJobsLeft;
static bool s_bCollectStarted;

int32 GetScenePartJob()
{
    return s_nPartJob;
}

static void RenderPart(int32 part)
{
    switch (part)
    {
        case SCENE_PART_PEDS:
            CRenderer::RenderDeferredPeds();
            break;
        case SCENE_PART_FAR_SOLID:
        case SCENE_PART_NEAR_SOLID:
            CRenderer::RenderFadingInVehiclesSolid(part - SCENE_PART_FAR_SOLID);
            break;
        case SCENE_PART_FAR:
        case SCENE_PART_NEAR:
            CRenderer::RenderFadingInEntities(part - SCENE_PART_FAR);
            break;
        case SCENE_PART_WEAPONS:
            for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
                CVisibilityPlugins::RenderSceneListWeapons(i);
            break;
    }
}

static void RecordPart(int32 part)
{
    rw::vk::beginPart(s_apParts[part]);
    RenderPart(part);
    rw::vk::endPart(s_apParts[part]);
}

static void BeginPartJob(int32 job)
{
    s_nPartJob = job;
    rw::Frame::syncAtOnce(TRUE);
    LightsBeginPart(job);
}

static void EndPartJob()
{
    LightsEndPart();
    rw::Frame::syncAtOnce(FALSE);
    s_nPartJob = 0;
}

static void RecordParts(int32 job, int32 set)
{
    ZoneScopedN("RecordParts");
    const int32 oldSet = CVisibilityPlugins::GetSceneSet();
    CVisibilityPlugins::SetSceneSet(set);
    if (job == 0)
        RecordPart(SCENE_PART_PEDS);
    RecordPart(SCENE_PART_FAR_SOLID + job);
    RecordPart(SCENE_PART_FAR + job);
    if (s_nPartJobsLeft.fetch_sub(1) == 1)
        RecordPart(SCENE_PART_WEAPONS);
    CVisibilityPlugins::SetSceneSet(oldSet);
}

static void CollectParts(int32 job)
{
    CVisibilityPlugins::BeginSceneList(job);
    if (job == 0)
        CRenderer::CollectDeferredPeds();
    CRenderer::CollectFadingInEntities(job);
    CVisibilityPlugins::CollectBoatAlphaAtomics();
    CVisibilityPlugins::EndSceneList();
}

static void StartCollectParts()
{
    CRenderer::SplitParts();
    for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
        CVisibilityPlugins::OpenSceneList(i, LightsGetPartWorld(i));
    for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
        CJobManager::RunJobLater(s_collectGroup, [i, set = CVisibilityPlugins::GetSceneSet()] {
            ZoneScopedN("CollectParts");
            const int32 oldSet = CVisibilityPlugins::GetSceneSet();
            CVisibilityPlugins::SetSceneSet(set);
            BeginPartJob(i);
            CollectParts(i);
            EndPartJob();
            CVisibilityPlugins::SetSceneSet(oldSet);
        });
    s_bCollectStarted = true;
}

static void SetSceneStates()
{
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);

    // dual pass alpha: the solid part with the depth written, then the soft edges blended over it without
    rw::SetRenderState(rw::GSALPHATEST, TRUE);
    rw::SetRenderState(rw::GSALPHATESTREF, DUAL_PASS_ALPHA_REF);
}

void StartSceneCollect()
{
    ZoneScopedN("StartSceneCollect");
    s_bCollectStarted = false;
    // the mirror's scene is collected before
    if (CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE || !IsSkyDrawnLast() || CJobManager::GetNumThreads() <= 1)
        return;

    // the camera and the states as the scene will have them, the lists begin with these
    CameraSize(Scene.camera, NULL, CMaths::Tan(g_view.fov * (PI / 360.0f)), g_view.aspectRatio);
    Scene.camera->setFarPlane(g_view.colours.m_fFarClip);
    CVisibilityPlugins::SetRenderWareCamera(Scene.camera);
    DefinedState();
    SetSceneStates();
    CCustomCarEnvMapPipeline::UpdateSpecularLight();

    CRenderer::SortMovingEntities(true);
    CRenderer::PrepareParts();
    StartCollectParts();
}

static void RenderOrPutPart(int32 part)
{
    const int32 set = CVisibilityPlugins::GetSceneSet();
    rw::vk::later([part, set] {
        const int32 oldSet = CVisibilityPlugins::GetSceneSet();
        CVisibilityPlugins::SetSceneSet(set);
        if (s_apParts[part])
            rw::vk::putPart(s_apParts[part]);
        else
            RenderPart(part);
        CVisibilityPlugins::SetSceneSet(oldSet);
    });
}

// what a worker puts in a list of its own while the scene is built, drawn whole where it's its turn
struct SWorkerList
{
    rw::vk::DrawList* pDraws;
    CJobGroup group;
    bool bStarted;
};

template <class F>
static void StartWorkerList(SWorkerList& list, const F& function)
{
    if (!list.pDraws)
        list.pDraws = rw::vk::createDrawList();
    rw::vk::openList(list.pDraws);
    list.bStarted = true;
    CJobManager::RunJobLater(list.group, [pDraws = list.pDraws, function] {
        rw::vk::beginList(pDraws);
        function();
        rw::vk::endList(pDraws);
    });
}

// false when none was started
static bool DrawWorkerList(SWorkerList& list)
{
    if (!list.bStarted)
        return false;
    list.bStarted = false;
    rw::vk::later([pDraws = list.pDraws] { rw::vk::drawList(pDraws, 0, rw::vk::listLength(pDraws)); });
    return true;
}

static SWorkerList s_fxList;
static SWorkerList s_radarList;

static void StartFxList()
{
    StartWorkerList(s_fxList, [] {
        rw::SetRenderState(rw::GSALPHATEST, FALSE);
        rw::SetRenderState(rw::FOGENABLE, FALSE);
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
        g_fx.Render(TheCamera.m_pRwCamera, false);
    });
}

static void RenderFx()
{
    FxEmitterBP_c::WarmUpSoft(TheCamera.m_pRwCamera);

    if (!DrawWorkerList(s_fxList))
    {
        g_fx.Render(TheCamera.m_pRwCamera, false);
        return;
    }
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
}

static void StartRadarList()
{
    if (!CHud::IsRadarDrawn() || FrontEndMenuManager.m_bMenuActive)
        return;
    StartWorkerList(s_radarList, [] {
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        rw::SetRenderState(rw::GSALPHATEST, FALSE);
        CHud::SetStatesBefore();
        CHud::DrawRadar();
    });
}

bool DrawRadarList()
{
    if (!DrawWorkerList(s_radarList))
        return false;
    CHud::SetStatesAfterRadar();
    return true;
}

void WaitForSceneCollect()
{
    s_collectGroup.Wait();
    CStreaming::RenderEntitiesOfParts();
}

void WaitForSceneBuild()
{
    WaitForSceneCollect();
    s_fxList.group.Wait();
    s_radarList.group.Wait();
    s_fxList.bStarted = s_radarList.bStarted = false;
}

void EndSceneParts()
{
    s_partGroup.Wait();
    memset(s_apParts, 0, sizeof(s_apParts));
}

void RenderWeaponPeds()
{
    const int32 set = CVisibilityPlugins::GetSceneSet();
    rw::vk::later([set] {
        const int32 oldSet = CVisibilityPlugins::GetSceneSet();
        CVisibilityPlugins::SetSceneSet(set);
        if (s_apParts[SCENE_PART_WEAPONS])
        {
            rw::vk::putPart(s_apParts[SCENE_PART_WEAPONS]);
            CVisibilityPlugins::RenderSceneListWeapons(SCENE_LIST_MAIN);
        }
        else
            for (int32 i = 0; i < NUM_SCENE_LISTS; i++)
                CVisibilityPlugins::RenderSceneListWeapons(i);
        CVisibilityPlugins::SetSceneSet(oldSet);
    });
    CVisibilityPlugins::ResetWeaponPedsForPC();
}

static bool OpenParts()
{
    for (int32 i = 0; i < NUM_SCENE_PARTS; i++)
    {
        s_apParts[i] = rw::vk::openPart();
        // nothing is queued, it's so for all of them
        if (!s_apParts[i])
            return false;
    }
    return true;
}

static void StartParts(int32 set)
{
    CRenderer::PrepareRastersOfParts();
    if (!OpenParts())
    {
        // they're drawn from the lists here
        memset(s_apParts, 0, sizeof(s_apParts));
        return;
    }
    s_nPartJobsLeft.store(NUM_SCENE_PART_JOBS);
    for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
        CJobManager::RunJobLater(s_partGroup, [i, set] { RecordParts(i, set); });
}

static void CollectScene(bool bOnWorker, bool bDeferPeds)
{
    ZoneScopedN("CollectScene");
    const bool bStarted = s_bCollectStarted;
    s_bCollectStarted = false;
    if (!bStarted)
        CRenderer::SortMovingEntities(bDeferPeds);

    CVisibilityPlugins::OpenSceneList(SCENE_LIST_MAIN);
    CVisibilityPlugins::BeginSceneList(SCENE_LIST_MAIN);
    // the halves have only the blended ones left
    CRenderer::CollectSortedOpaqueMeshes();
    CVisibilityPlugins::EndSceneList();

    if (bOnWorker)
    {
        if (!bStarted)
        {
            CRenderer::PrepareParts();
            StartCollectParts();
            s_bCollectStarted = false;
        }
        rw::vk::later([set = CVisibilityPlugins::GetSceneSet()] { StartParts(set); });
        StartFxList();
        StartRadarList();
    }
    else
    {
        for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
            CVisibilityPlugins::OpenSceneList(i);
        for (int32 i = 0; i < NUM_SCENE_PART_JOBS; i++)
            CollectParts(i);
    }
    CVisibilityPlugins::BeginSceneList(SCENE_LIST_MAIN);
    CRenderer::CollectRoads();
    CRenderer::CollectEverythingBarRoads();
    CRenderer::CollectDeferredAlpha();
    CRenderer::CollectFadingInUnderwaterEntities();
    CVisibilityPlugins::CollectBoatAlphaAtomics();
    // a mirror has no RenderEffects
    if (!CMirrors::bRenderingReflection)
    {
        CVisibilityPlugins::CollectReallyDrawLastObjects();
        CRenderer::CollectFirstPersonVehicle();
    }
    CVisibilityPlugins::EndSceneList();
}

void RenderScene(bool bOnWorker)
{
    CRenderZone zone("RenderScene");
    bool bUnderWater = g_view.weather.UnderWaterness > 0.0f;
    // the main camera's, the mirror's has none
    const bool bSkyLast = !CMirrors::bRenderingReflection && IsSkyDrawnLast();

    static const float gBufferFixAmount = 2.0f;
    static float smallestZUnit = 1.0f / 16777216.0f;

    if (!bSkyLast)
        RenderSky();

    SetSceneStates();

    CCustomCarEnvMapPipeline::UpdateSpecularLight();

    // the ray traced wet surfaces go over the opaque world, the peds are drawn after them and stay dry, as does
    // what's sorted: the vehicles (their paint is glossier instead), what's fading and what's see through
    const bool bWet = IsRtWetActive();
    // with the sky last the peds' soft edges are blended over it, not drawn over by it. in a list of their own they
    // leave their mark for the shadows too
    const bool bDeferPeds = !CMirrors::bRenderingReflection;
    // the main thread can't wait for a part no other one builds
    CollectScene(bOnWorker && bSkyLast && CJobManager::GetNumThreads() > 1, bDeferPeds);

    CRenderer::RenderRoads();

    CCoronas::RenderReflections();

    CRenderer::RenderEverythingBarRoads();
    if (bSkyLast)
        RenderSkyBehindWorld();
    CRenderer::RenderDeferredAlpha();
    if (bWet)
        RtReflectionsRenderWet();
    if (bDeferPeds)
        RenderOrPutPart(SCENE_PART_PEDS);

    g_breakMan.Render(false);

    CRenderer::RenderFadingInUnderwaterEntities();

    if (!bUnderWater)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        CWaterLevel::RenderWater();
        rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
        // the water has drawn them on its surface when it drew any
        RtShadowsRender();
    }

    for (int32 i = SCENE_PART_FAR_SOLID; i <= SCENE_PART_NEAR; i++)
        RenderOrPutPart(i);
    DeActivateDirectional();
    SetAmbientColours();
    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    rw::SetRenderState(rw::ALPHATESTREF, g_view.area == AREA_MAIN_MAP ? 100 : 0);

    if (CRenderer::HasSortedBoats())
        WaitForSceneCollect();
    CVisibilityPlugins::RenderBoatAlphaAtomics();

    if (!CMirrors::bRenderingReflection)
    {
        float zFix = smallestZUnit * gBufferFixAmount;
        float clipNearOld = Scene.camera->nearPlane;
        float lookDownAmount = g_view.camFront.z;
        lookDownAmount = lookDownAmount > 0.0f ? 0.0f : -lookDownAmount;
        float n = (zFix + (zFix * 0.25f - zFix) * lookDownAmount) * (Scene.camera->farPlane - clipNearOld);

        Scene.camera->endUpdate();
        Scene.camera->setNearPlane(clipNearOld + n);
        Scene.camera->beginUpdate();

        rw::SetRenderState(rw::STENCILENABLE, TRUE);
        rw::SetRenderState(rw::STENCILFUNCTION, rw::STENCILEQUAL);
        rw::SetRenderState(rw::STENCILFUNCTIONREF, 0);
        rw::SetRenderState(rw::STENCILFUNCTIONMASK, STENCIL_PED_MARK);
        rw::SetRenderState(rw::STENCILPASS, rw::STENCILKEEP);
        CShadows::RenderStaticShadows();
        CShadows::RenderStoredShadows();
        rw::SetRenderState(rw::STENCILFUNCTIONMASK, 0xffffffff);
        rw::SetRenderState(rw::STENCILENABLE, FALSE);

        Scene.camera->endUpdate();
        Scene.camera->setNearPlane(clipNearOld);
        Scene.camera->beginUpdate();
    }

    g_breakMan.Render(true);

    CPlantMgr::Render();

    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    if (CMirrors::TypeOfMirror == CMirrors::MIRTYPE_NONE)
    {
        CClouds::RenderBottomFromHeight();
        CloudLayerRenderOverScene();
        CWeather::RenderRainStreaks();
        CCoronas::RenderSunReflection();
    }

    if (bUnderWater)
    {
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
        CWaterLevel::RenderWater();
        rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    }

    RenderStencilShadows();
    if (bUnderWater)
        RtShadowsRender();

    rw::SetRenderState(rw::GSALPHATEST, FALSE);
}

void RenderEffects()
{
    CRenderZone zone("RenderEffects");
    CBirds::Render();

    CSkidmarks::Render();

    CRopes::Render();

    CGlass::Render();

    CVisibilityPlugins::RenderReallyDrawLastObjects();

    CCoronas::Render();

    RenderFx();

    CWaterCannons::Render();

    CWaterLevel::RenderWaterFog();

    CClouds::MovingFogRender();
    CClouds::VolumetricCloudsRender();

    CHeli::RenderSearchLightCones();

    CWeaponEffects::Render();

    if (!CPad::GetPad(0)->IsDisabled())
        FindPlayerPed()->DrawTriangleForMouseRecruitPed();

    CSpecialFX::Render();

    CPointLights::RenderFogEffect();

    CRenderer::RenderFirstPersonVehicle();

    // the scene the cars reflect next frame, not graded or blurred twice
    rw::vk::later([] { CustomPipeTakeSceneCopy(); });

    // not in the scene's copy
    CDebugDraw::Render();

    // the heat haze is known then, and may draw them again
    s_fxList.group.Wait();
    CPostEffects::Render();
}

void Render2dStuff()
{
    CRenderZone zone("Render2dStuff");
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);

    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    CPickups::RenderPickUpText();

    if (TheCamera.m_WideScreenOn && !FrontEndMenuManager.m_PrefsUseWideScreen)
    {
        TheCamera.DrawBordersForWideScreen();
    }

    eWeaponType weaponType = WEAPONTYPE_UNARMED;
    CPed* pPed = FindPlayerPed();
    if (pPed)
        weaponType = pPed->GetWeapon()->m_eWeaponType;

    int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
    bool bFirstPersonWeapon = false;
    if (mode == CCam::MODE_SNIPER || mode == CCam::MODE_SNIPER_RUNABOUT || mode == CCam::MODE_ROCKETLAUNCHER || mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        mode == CCam::MODE_CAMERA || mode == CCam::MODE_HELICANNON_1STPERSON)
        bFirstPersonWeapon = true;

    if ((weaponType == WEAPONTYPE_SNIPERRIFLE || weaponType == WEAPONTYPE_ROCKET) && bFirstPersonWeapon)
    {
        // the scope's black surround matches the hud's round scope sprite
        CRGBA black(0, 0, 0, 255);

        if (weaponType == WEAPONTYPE_ROCKET)
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight / 2 - ScreenSizeY(ROCKET_SCOPE_CLEAR_TOP)), black);
            CSprite2d::DrawRect(CRect(0.0f, RsGlobal.screenHeight / 2 + ScreenSizeY(ROCKET_SCOPE_CLEAR_BOTTOM), RsGlobal.screenWidth, RsGlobal.screenHeight), black);
        }
        else
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight / 2 - ScreenSizeY(SNIPER_SCOPE_CLEAR_HALF_HEIGHT)), black);
            CSprite2d::DrawRect(CRect(0.0f, RsGlobal.screenHeight / 2 + ScreenSizeY(SNIPER_SCOPE_CLEAR_HALF_HEIGHT), RsGlobal.screenWidth, RsGlobal.screenHeight), black);
        }
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth / 2 - HUD_SCALE_SQUARE(SCOPE_CLEAR_HALF_WIDTH), RsGlobal.screenHeight), black);
        CSprite2d::DrawRect(CRect(RsGlobal.screenWidth / 2 + HUD_SCALE_SQUARE(SCOPE_CLEAR_HALF_WIDTH), 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), black);
    }

    AudioEngine.DisplayRadioStationName();

    CHud::Draw();

    OnscreenTimer.ProcessForDisplay();
    CMessages::Display(true);
    CGarages::PrintMessages();
    RenderFontBuffer();

    // samp: input enabling and the textdraws on top of the hud
    GuiRender2d();
}

void drawMenu()
{
    CRenderZone zone("drawMenu");
    if (FrontEndMenuManager.m_bMenuActive)
        FrontEndMenuManager.DrawFrontEnd();
}

void Render2dStuffAfterFade()
{
    CRenderZone zone("Render2dStuffAfterFade");
    CHud::DrawAfterFade();

    CMessages::Display(false);
    RenderFontBuffer();
}

void DoFade()
{
    if (TIMER_PAUSED)
        return;

    if (CDraw::FadeValue != 0)
    {
        CRGBA FadeColour;
        int32 FadeVal32 = CDraw::FadeValue;
        CRect ScreenRect;

        if (TheCamera.m_FadeTargetIsSplashScreen)
            FadeVal32 = 0;

        if (FadeVal32 == 0)
        {
            FadeColour.alpha = 0;
            FadeColour.blue = 0;
            FadeColour.green = 0;
            FadeColour.red = 0;
        }
        else
        {
            FadeColour.red = CDraw::FadeRed * FadeVal32 / FadeVal32;
            FadeColour.green = CDraw::FadeGreen * FadeVal32 / FadeVal32;
            FadeColour.blue = CDraw::FadeBlue * FadeVal32 / FadeVal32;
            FadeColour.alpha = FadeVal32 < 0 ? 0 : FadeVal32;
        }

        ScreenRect.left = -FADE_RECT_MARGIN;
        ScreenRect.right = RsGlobal.screenWidth + FADE_RECT_MARGIN;
        ScreenRect.top = -FADE_RECT_MARGIN;
        ScreenRect.bottom = RsGlobal.screenHeight + FADE_RECT_MARGIN;

        CSprite2d::DrawRect(ScreenRect, FadeColour);
    }
}

void UpdateRenderSettings()
{
    SRenderSettings& settings = g_renderSettings;
    settings.bTessellation = CExtraSettings::Get(EXTRA_SETTING_TESSELLATION) != 0;
    settings.bTextureVariation = CExtraSettings::Get(EXTRA_SETTING_TEXTURE_VARIATION) != 0;
    settings.bVegetationWind = CExtraSettings::Get(EXTRA_SETTING_VEGETATION_WIND) != 0;
    settings.reflections = CExtraSettings::Get(EXTRA_SETTING_REFLECTIONS);
    settings.vegetationSway = CExtraSettings::GetMultiplier(EXTRA_MULT_VEGETATION_SWAY);
    settings.glassReflections = CExtraSettings::GetMultiplier(EXTRA_MULT_GLASS_REFLECTIONS);
}

void UpdateRenderEnv()
{
    SRenderEnv& env = g_renderEnv;
    env.ambient.red = CMaths::MultNorm(CTimeCycle::GetAmbientRed(), CCoronas::LightsMult);
    env.ambient.green = CMaths::MultNorm(CTimeCycle::GetAmbientGreen(), CCoronas::LightsMult);
    env.ambient.blue = CMaths::MultNorm(CTimeCycle::GetAmbientBlue(), CCoronas::LightsMult);
    env.ambientObjects.red = CMaths::MultNorm(CTimeCycle::GetAmbientRed_Obj(), CCoronas::LightsMult);
    env.ambientObjects.green = CMaths::MultNorm(CTimeCycle::GetAmbientGreen_Obj(), CCoronas::LightsMult);
    env.ambientObjects.blue = CMaths::MultNorm(CTimeCycle::GetAmbientBlue_Obj(), CCoronas::LightsMult);
    env.directional.red = CMaths::MultNorm(CTimeCycle::GetDirectionalRed(), CCoronas::LightsMult);
    env.directional.green = CMaths::MultNorm(CTimeCycle::GetDirectionalGreen(), CCoronas::LightsMult);
    env.directional.blue = CMaths::MultNorm(CTimeCycle::GetDirectionalBlue(), CCoronas::LightsMult);
    if (CWeather::LightningFlash)
        env.ambient = env.ambientObjects = {1.0f, 1.0f, 1.0f, 1.0f};
    env.ambientAdded.red = CTimeCycle::m_BrightnessAddedToAmbientRed;
    env.ambientAdded.green = CTimeCycle::m_BrightnessAddedToAmbientGreen;
    env.ambientAdded.blue = CTimeCycle::m_BrightnessAddedToAmbientBlue;
    env.vecToSun = CTimeCycle::m_vecDirnLightToSun;

    const CColourSet& colours = CTimeCycle::m_CurrentColours;
    env.skyTop[0] = colours.m_nSkyTopRed;
    env.skyTop[1] = colours.m_nSkyTopGreen;
    env.skyTop[2] = colours.m_nSkyTopBlue;
    env.skyBottom[0] = colours.m_nSkyBottomRed;
    env.skyBottom[1] = colours.m_nSkyBottomGreen;
    env.skyBottom[2] = colours.m_nSkyBottomBlue;

    env.windDir = CWeather::WindDir;
    env.wind = CWeather::Wind;
    env.wetRoads = CWeather::WetRoads;
    env.bInterior = CGame::currArea != AREA_MAIN_MAP;
}

void TakeFrameViewCamera()
{
    SFrameView& view = g_view;
    view.camMatrix = TheCamera.GetMatrix();
    view.camInverse = TheCamera.GetInverseMatrix();
    view.frustumLeft = TheCamera.GetLeftFrustumNormal();
    view.frustumRight = TheCamera.GetRightFrustumNormal();
    view.frustumBottom = TheCamera.GetBottomFrustumNormal();
    view.frustumTop = TheCamera.GetTopFrustumNormal();
    view.camRoll = TheCamera.GetRoll();
}

void TakeFrameView()
{
    ZoneScopedN("TakeFrameView");
    SFrameView& view = g_view;
    TakeFrameViewCamera();
    view.bMirror = TheCamera.m_bMirrorActive;
    if (view.bMirror)
        view.mirrorInverse = TheCamera.GetMirrorInverseMatrix();
    view.vecCamOld = TheCamera.GetOldMatrix().GetTranslate();
    const CCam& cam = TheCamera.Cams[TheCamera.ActiveCam];
    view.camFront = cam.Front;
    view.camMode = cam.Mode;
    view.camLooking = cam.DirectionWasLooking;
    view.camLookDirection = TheCamera.GetLookDirection();
    view.camOrientation = TheCamera.Orientation;
    view.bWideScreen = TheCamera.m_WideScreenOn;
    view.fov = CDraw::GetFOV();
    view.nearClip = CDraw::GetNearClipZ();
    view.farClip = CDraw::GetFarClipZ();
    g_renderEnv.fov = view.fov;
    g_renderEnv.nearClip = view.nearClip;
    g_renderEnv.farClip = view.farClip;
    view.aspectRatio = CDraw::CalculateAspectRatio(FrontEndMenuManager.m_PrefsUseWideScreen, TheCamera.m_WideScreenOn);

    view.time = CTimer::GetTimeInMilliseconds();
    view.timeStep = CTimer::GetTimeStep();
    view.ticks30 = CTimer::GetTicks30();
    view.frameCounter = CTimer::m_FrameCounter;
    view.frameCounter30 = CTimer::m_FrameCounter30;
    view.bCodePause = CTimer::m_CodePause;

    view.clockMonths = CClock::GetGameClockMonths();
    view.clockDays = CClock::GetGameClockDays();
    view.clockHours = CClock::GetGameClockHours();
    view.clockMinutes = CClock::GetGameClockMinutes();
    view.minutesSinceMidnight = CClock::GetMinutesSinceMidnight();
    view.dayNightBalance = GetDayNightBalance();

    view.colours = CTimeCycle::m_CurrentColours;
    view.belowHorizonGrey = CTimeCycle::m_BelowHorizonGrey;
    view.vecToSun = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
    view.vecDirnLightToSun = CTimeCycle::m_vecDirnLightToSun;
    view.fogReduction = CTimeCycle::m_FogReduction;
    view.bExtraColour = CTimeCycle::m_bExtraColourOn;

    view.weather.OldWeatherType = CWeather::OldWeatherType;
    view.weather.NewWeatherType = CWeather::NewWeatherType;
    view.weather.ForcedWeatherType = CWeather::ForcedWeatherType;
    view.weather.WeatherRegion = CWeather::WeatherRegion;
    view.weather.InterpolationValue = CWeather::InterpolationValue;
    view.weather.CloudCoverage = CWeather::CloudCoverage;
    view.weather.Foggyness = CWeather::Foggyness;
    view.weather.Foggyness_SF = CWeather::Foggyness_SF;
    view.weather.ExtraSunnyness = CWeather::ExtraSunnyness;
    view.weather.Rainbow = CWeather::Rainbow;
    view.weather.Rain = CWeather::Rain;
    view.weather.UnderWaterness = CWeather::UnderWaterness;
    view.weather.WaterDepth = CWeather::WaterDepth;
    view.weather.Wind = CWeather::Wind;
    view.weather.WindDir = CWeather::WindDir;
    view.weather.WindClipped = CWeather::WindClipped;
    view.weather.Wavyness = CWeather::Wavyness;
    view.weather.SunGlare = CWeather::SunGlare;
    view.weather.HeatHaze = CWeather::HeatHaze;
    view.weather.HeatHazeFXControl = CWeather::HeatHazeFXControl;
    view.weather.WaterFogFXControl = CWeather::WaterFogFXControl;
    view.weather.HeadLightsSpectrum = CWeather::HeadLightsSpectrum;
    view.weather.WetRoads = CWeather::WetRoads;
    view.weather.LightningFlash = CWeather::LightningFlash;

    view.area = CGame::currArea;
    view.bWaterSeen = CGame::CanSeeWaterFromCurrArea();
    view.bCamNoRain = CCullZones::CamNoRain();
    view.bPlayerNoRain = CCullZones::PlayerNoRain();

    CPlayerPed* pPlayer = FindPlayerPed();
    view.bPlayer = pPlayer != NULL;
    if (pPlayer)
    {
        view.playerArea = pPlayer->GetAreaCode();
        view.playerLighting = pPlayer->GetLightingFromCol(false);
        view.vecPlayer = FindPlayerCoors();
    }
    CVehicle* pVehicle = FindPlayerVehicle();
    view.bPlayerInVehicle = pVehicle != NULL;
    if (pVehicle)
    {
        view.playerVehicleFront = pVehicle->GetMatrix().GetForward();
        view.vecPlayerVehicle = pVehicle->GetPosition();
    }
}
