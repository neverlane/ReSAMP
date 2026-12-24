#include "Frame.h"

#include "../../App/Skeleton.h"
#include "../../Audio/AudioEngine.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Rect.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/OnscreenTimer.h"
#include "../../GUI/Gui.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Scripts/Script.h"
#include "../../Vehicles/Heli.h"
#include "../../Weapons/WeaponEffects.h"
#include "../../World/Birds.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Fluff.h"
#include "../../World/Game.h"
#include "../../World/Garages.h"
#include "../../World/Glass.h"
#include "../../World/Objects/BreakObject.h"
#include "../../World/Pickups.h"
#include "../../World/Plants/PC_PlantsMgr.h"
#include "../../World/Ropes.h"
#include "../../World/Water/WaterLevel.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/Weather/Weather.h"
#include "../Color.h"
#include "../Draw.h"
#include "../Font.h"
#include "../Pipes/CustomCarEnvMapPipeline.h"
#include "../Pipes/CustomPipelinesCommon.h"
#include "../RenderZone.h"
#include "../RwStuff/Handy.h"
#include "../RwStuff/RenderEnv.h"
#include "../RwStuff/RwCam.h"
#include "../RwStuff/Setup.h"
#include "../ScreenScale.h"
#include "../Sprite2d.h"
#include "CloudLayer.h"
#include "Clouds.h"
#include "Coronas.h"
#include "Effects/Fx.h"
#include "Effects/Skidmarks.h"
#include "Effects/SpecialFX.h"
#include "Effects/WaterCannon.h"
#include "Occlusion.h"
#include "PointLights.h"
#include "PostEffects.h"
#include "RealSkybox.h"
#include "Renderer.h"
#include "RtShadows.h"
#include "Shadows.h"
#include "StencilShadows.h"
#include "VisibilityPlugins.h"

// RenderScene's black borders around the sniper's and the rocket launcher's first-person scopes, in 640x448 units from
// the screen's centre: the clear area's half width, the sniper's half height, and the rocket's top and bottom
#define SCOPE_CLEAR_HALF_WIDTH 210.0f
#define SNIPER_SCOPE_CLEAR_HALF_HEIGHT 210.0f
#define ROCKET_SCOPE_CLEAR_TOP 180.0f
#define ROCKET_SCOPE_CLEAR_BOTTOM 170.0f
// DoFade: the fade rectangle's overlap past each screen edge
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
#ifdef RW_VULKAN
    return !IsCloudLayerEnabled();
#else
    return false;
#endif
}

bool DoRWStuffStartOfFrame_Horizon(int16 TopRed, int16 TopGreen, int16 TopBlue, int16 BottomRed, int16 BottomGreen, int16 BottomBlue, int16 alpha)
{
    CRenderZone zone("DoRWStuffStartOfFrame_Horizon");
    float ViewWindow = CMaths::Tan((CDraw::GetFOV() * (PI / 360.0f)));

    CDraw::CalculateAspectRatio(FrontEndMenuManager.m_PrefsUseWideScreen, TheCamera.m_WideScreenOn);

    CameraSize(Scene.camera, NULL, ViewWindow, CDraw::GetAspectRatio());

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

// the alpha the dual pass's solid part starts at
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

#ifdef RW_VULKAN
// the sky polys and what's over them, behind the solid world drawn before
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
#endif

void RenderScene()
{
    CRenderZone zone("RenderScene");
    bool bUnderWater = CWeather::UnderWaterness > 0.0f;
    // the main camera's, the mirror's has none
    const bool bSkyLast = !CMirrors::bRenderingReflection && IsSkyDrawnLast();

    static const float gBufferFixAmount = 2.0f;
    static float smallestZUnit = 1.0f / 16777216.0f;

    if (!bSkyLast)
        RenderSky();

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);

    // dual pass alpha: the solid part with the depth written, then the soft edges blended over it without
    rw::SetRenderState(rw::GSALPHATEST, TRUE);
    rw::SetRenderState(rw::GSALPHATESTREF, DUAL_PASS_ALPHA_REF);

    CCustomCarEnvMapPipeline::UpdateSpecularLight();

    CRenderer::RenderRoads();

    CCoronas::RenderReflections();

    // the ray traced wet surfaces go over the opaque world, the peds are drawn after them and stay dry, as does
    // what's sorted: the vehicles (their paint is glossier instead), what's fading and what's see through
    bool bWet = IsRtWetActive();
    // with the sky last the peds' soft edges are blended over it, not drawn over by it
    CRenderer::RenderEverythingBarRoads(bWet || bSkyLast);
    if (!CMirrors::bRenderingReflection)
        COcclusion::CaptureDepth();
#ifdef RW_VULKAN
    if (bSkyLast)
        RenderSkyBehindWorld();
#endif
    CRenderer::RenderDeferredAlpha();
    if (bWet)
        RtReflectionsRenderWet();
    if (bWet || bSkyLast)
        CRenderer::RenderDeferredPeds();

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

    CRenderer::RenderFadingInEntities();

    if (!CMirrors::bRenderingReflection)
    {
        float zFix = smallestZUnit * gBufferFixAmount;
        float clipNearOld = Scene.camera->nearPlane;
        float lookDownAmount = TheCamera.Cams[TheCamera.ActiveCam].Front.z;
        lookDownAmount = lookDownAmount > 0.0f ? 0.0f : -lookDownAmount;
        float n = (zFix + (zFix * 0.25f - zFix) * lookDownAmount) * (Scene.camera->farPlane - clipNearOld);

        Scene.camera->endUpdate();
        Scene.camera->setNearPlane(clipNearOld + n);
        Scene.camera->beginUpdate();

        CShadows::UpdateStaticShadows();
        CShadows::RenderStaticShadows();
        CShadows::RenderStoredShadows();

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

    g_fx.Render(TheCamera.m_pRwCamera, false);

    CWaterCannons::Render();

    CWaterLevel::RenderWaterFog();

    CClouds::MovingFogRender();
    CClouds::VolumetricCloudsRender();

    if (CHeli::GetNumberOfHeliSearchLights() || CTheScripts::GetNumberOfSearchLights())
    {
        CHeli::Pre_SearchLightCone();
        CHeli::RenderAllHeliSearchLights();
        CTheScripts::RenderAllSearchLights();
        CHeli::Post_SearchLightCone();
    }

    CWeaponEffects::Render();

    if (!CPad::GetPad(0)->IsDisabled())
        FindPlayerPed()->DrawTriangleForMouseRecruitPed();

    CSpecialFX::Render();

    CPointLights::RenderFogEffect();

    CRenderer::RenderFirstPersonVehicle();

    // the scene the cars reflect next frame, not graded or blurred twice
    CustomPipeTakeSceneCopy();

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
    if (FrontEndMenuManager.m_field5c)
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
    settings.bBatchDraws = CExtraSettings::Get(EXTRA_SETTING_BATCH_DRAWS) != 0;
    settings.bGpuCulling = CExtraSettings::Get(EXTRA_SETTING_GPU_CULLING) != 0;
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
