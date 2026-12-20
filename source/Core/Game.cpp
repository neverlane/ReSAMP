#include "Game.h"

#include "../Animation/AnimManager.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/audiozones.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColAccel.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Collision/TempColModels.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Control/shopping.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/loadingscreen.h"
#include "../FrontEnd/menusystem.h"
#include "../IOP/cdstream/CdStream.h"
#include "../Interiors/InteriorManager.h"
#include "../Maths/Maths.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Network/netgame.h" // sa-mp
#include "../Objects/BreakObject.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Scripts/MoonLoader/MoonLoader.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Pipes/PC_GrassRenderer.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Ragdoll/BoneNode.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Draw.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/StencilShadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/birds.h"
#include "../Renderer/clouds.h"
#include "../Renderer/color.h"
#include "../Renderer/fluff.h"
#include "../Renderer/font.h"
#include "../Renderer/glass.h"
#include "../Renderer/mblur.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/watercannon.h"
#include "../Renderer/weather.h"
#include "../Renderer/windmodifiers.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/RwCam.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../Scripts/Native/CarMod.h"
#include "../Scripts/Native/World.h"
#include "../Scripts/script.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/VehicleAnimGroupData.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/WeaponInfo.h"
#include "../app/app.h"
#include "../skeleton/skeleton.h"
#include "Camera.h"
#include "Clock.h"
#include "Debug.h"
#include "FileLoader.h"
#include "FileMgr.h"
#include "Fire.h"
#include "General.h"
#include "Main.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "Placeable.h"
#include "Pools.h"
#include "PtrList.h"
#include "QuadTree.h"
#include "Renderer.h"
#include "Stats.h"
#include "SurfaceTable.h"
#include "TimeCycle.h"
#include "Timer.h"
#include "World.h"
#include "inifile.h"
#include "localisation.h"
#include "player.h"
#include "references.h"
#include "ropes.h"
#include "user.h"
#include "zones.h"

#include <tracy/Tracy.hpp>

#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

int32 CGame::currArea = 0;
int32 gameTxdSlot;
rw::Matrix* CGame::m_pWorkingMatrix1 = NULL;
rw::Matrix* CGame::m_pWorkingMatrix2 = NULL;

bool CGame::InitialiseOnceBeforeRW()
{
    CLocalisation::Initialise();
    CFileMgr::Initialise();
    CdStreamInit(GAME_NUM_CD_STREAM_CHANNELS);
    CPad::Initialise();
    return true;
}

void CGame::ShutdownRenderWare()
{
    m_pWorkingMatrix1->destroy();
    m_pWorkingMatrix2->destroy();

    CLoadingScreen::Shutdown(false);
    CHud::Shutdown();
    CFont::Shutdown();

    DestroyDebugFont();
    LightsDestroy(Scene.world);

    CVisibilityPlugins::Shutdown();

    Scene.world->removeCamera(Scene.camera);

    Scene.world->destroy();
    CameraDestroy(Scene.camera);
    Scene.world = NULL;
    Scene.camera = NULL;

    CPostEffects::Close();
}

void CGame::FinalShutdown()
{
    ThePaths.Shutdown();
    CTempColModels::Shutdown();
    CTxdStore::Shutdown();
    CPedStats::Shutdown();
    TheText.Unload();
    CdStreamShutdown();
}

bool CGame::Initialise(const char* pDatFile)
{
    Init1();

    CColAccel::startCache();

    CFileLoader::LoadLevel("DATA\\DEFAULT.DAT");
    CFileLoader::LoadLevel(pDatFile);

    CColAccel::endCache();

    Init2();

    CCarMod::Shutdown();

    InitUnknownRenderingSubsystem();

    CScriptWorld::Init();

    TheCamera.Process();

    Init3();

    return true;
}

void CGame::Process()
{
    ZoneScopedN("CGame::Process");
    CPad::UpdatePads();

    CStreaming::Update();
    CPed::ProcessPendingAnimations();

    // moonloader's spot: pads read, world not processed yet
    CMoonLoader::Process();

    if (!CTimer::m_CodePause)
        FrontEndMenuManager.Process();

    CTheZones::Update();
    CAudioZones::Update(false, TheCamera.GetPosition());

    CWindModifiers::Update();

    if (TIMER_NOT_PAUSED)
    {
        CSprite2d::InitPerFrame();
        CFont::InitPerFrame();

        CClock::Update();

        CWeather::Update();

        CTheScripts::Process();
        CScriptWorld::Process();
        CCarMod::Update();

        ThePaths.UpdateStreaming(false);

        CHeli::UpdateHelis();

        CSkidmarks::Update();

        CGlass::Update();
        CCreepingFire::Update();

        gFireManager.Update();

        CWorld::ManageObjectsAndDummies();

        CWeapon::UpdateWeapons();

        CClouds::Update();

        CMovingThings::Update();
        CWaterCannons::Update();

        CUserDisplay::Process();

        CWorld::Process();

        if (!CTimer::bSkipProcessThisFrame)
        {
            CPickups::Update();

            CGarages::Update();
            CEntryExitManager::Update();
            CBirds::Update();

            CSpecialFX::Update();
            CRopes::Update();
        }

        CPostEffects::Update();

        CTimeCycle::Update();

        TheCamera.Process();

        CCullZones::Update();

        CGameLogic::Update();

        CCoronas::DoSunAndMoon();
        CCoronas::Update();

        CShadows::UpdatePermanentShadows();

        CPlantMgr::Update(TheCamera.GetPosition());

        CCustomBuildingRenderer::Update();

        CVector vecShadowDir(CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue] * GAME_STENCIL_SHADOW_DIR_SCALE,
                             CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue] * GAME_STENCIL_SHADOW_DIR_SCALE, GAME_STENCIL_SHADOW_DIR_Z);
        SetStencilShadowLightDirection(vecShadowDir);

        CStencilShadows__Process(TheCamera.GetPosition());

        g_fx.Update(TheCamera.m_pRwCamera, CTimer::GetTimeStepInSeconds());

        g_breakMan.Update(CTimer::ms_fTimeStep);

        g_interiorMan.Update();

        g_waterCreatureMan.Update(CTimer::GetTimeStepInSeconds());
    }

    // sa-mp runs the network in place of Idle's RenderScene call, not while the menu is up, so the server
    // sees a paused player
    // here, before the render list is built, so entities the server deletes are not left in it
    // a faded out screen still runs it
    if (!FrontEndMenuManager.m_field5c)
        NetGameProcess();

    CWaterLevel::PreRenderWater();
}

rw::Geometry* MoveGeometryMemory(rw::Geometry* pGeom)
{
    rw::Geometry* pNewGeom = (rw::Geometry*)CMemoryMgr::MoveMemory(pGeom);
    s_native offset;

    if (pNewGeom != pGeom)
    {
        offset = (s_native)pNewGeom - (s_native)pGeom;

        if (pNewGeom->triangles)
            pNewGeom->triangles = (rw::Triangle*)((s_native)pNewGeom->triangles + offset);
        if (pNewGeom->colors)
            pNewGeom->colors = (rw::RGBA*)((s_native)pNewGeom->colors + offset);
        if (pNewGeom->texCoords[0])
            pNewGeom->texCoords[0] = (rw::TexCoords*)((s_native)pNewGeom->texCoords[0] + offset);
        if (pNewGeom->texCoords[1])
            pNewGeom->texCoords[1] = (rw::TexCoords*)((s_native)pNewGeom->texCoords[1] + offset);
        pNewGeom->morphTargets->parent = pNewGeom;
        return pNewGeom;
    }
    return NULL;
}

void CGame::DrasticTidyUpMemory(bool bWait)
{
    if (0)
        TidyUpMemory(false, false);
    // the original also frees its pooled d3d9 textures and index buffers here; gl3 has no such pools
}

void CGame::TidyUpMemory(bool bMoveTextures, bool bWait)
{
    if (0)
        CanSeeOutSideFromCurrArea();
}

bool CGame::CanSeeOutSideFromCurrArea()
{
    return currArea == AREA_MAIN_MAP;
}

bool CGame::CanSeeWaterFromCurrArea()
{
    return currArea == AREA_MAIN_MAP || currArea == AREA_STRIP_CLUB;
}

bool CGame::Shutdown()
{
    NetGameShutdown(); // sa-mp

    g_breakMan.Exit();
    g_interiorMan.Exit();
    g_waterCreatureMan.Exit();

    ShutdownStencilShadows();

    CPlantMgr::Shutdown();

    CRopes::Shutdown();

    CTrain::Shutdown();

    CBirds::Shutdown();

    CSpecialFX::Shutdown();
    CGarages::Shutdown();

    CMovingThings::Shutdown();

    CWeapon::ShutdownWeapons();

    for (int32 C = 0; C < WORLD_MAX_PLAYERS; C++)
    {
        if (CWorld::Players[C].pPed)
        {
            CWorld::Remove(CWorld::Players[C].pPed);
            delete CWorld::Players[C].pPed;
            CWorld::Players[C].pPed = NULL;
        }
        CWorld::Players[C].Clear();
    }

    CWorld::ShutDown();

    CEntryExitManager::Shutdown();

    g_fx.Exit();

    g_boneNodeMan.Exit();
    g_ikChainMan.Exit();

    g_realTimeShadowMan.Exit();

    CModelInfo::ShutDown();
    CAnimManager::Shutdown();
    CVehicleModelInfo::ShutdownEnvironmentMaps();
    CRadar::Shutdown();
    CStreaming::Shutdown();
    CTxdStore::GameShutdown();

    CCollision::Shutdown();

    CWaterLevel::Shutdown();

    CClouds::Shutdown();
    CShadows::Shutdown();
    CCoronas::Shutdown();
    CSkidmarks::Shutdown();
    CWeaponEffects::Shutdown();

    CTaskSequences::CleanUpForShutdown();

    CPools::ShutDown();

    CCarFXRenderer::Shutdown();

    CCustomBuildingRenderer::Shutdown();

    CVehicleModelInfo::ShutdownLightTexture();

    CVehicle::Shutdown();

    CCarFXRenderer::Shutdown();

    CCustomCarPlateMgr::Shutdown();
    CCustomRoadsignMgr::Shutdown();

    CHud::ReInitialise();

    CTxdStore::RemoveTxdSlot(gameTxdSlot);

    CTxdStore::RemoveTxdSlot(CTxdStore::FindTxdSlot("particle"));

    CTaskSimpleFight::Shutdown();
    CTaskSimpleClimb::Shutdown();
    CTheScripts::Shutdown();

    CMBlur::MotionBlurClose();
    CdStreamRemoveImages();
    return true;
}

// the hud's sprites and their masks
static sFilename WeaponFilenames[] = {
    {"fist", "fistm"}, {"siteM16", "siteM16m"}, {"siterocket", "siterocketm"}, {"radardisc", "radardiscA"}, {"radarRingPlane", "radarRingPlaneA"}, {"SkipIcon", "SkipIconA"},
};

rw::Camera* CameraCreate(int32 width, int32 height, rw::bool32 zBuffer);
rw::World* LightsCreate(rw::World* world);
void InitModelIndices();
extern bool gPlayerPedVisible;

rw::bool32 Initialise3D(void* param)
{
    if (RsRwInitialize(param))
    {
        return CGame::InitialiseRenderWare();
    }
    return FALSE;
}

static bool ValidateVersion()
{
    static constexpr char prefix[] = "grandtheftauto3";
    constexpr int32 prefixLength = sizeof(prefix) - 1;
    char buffer[prefixLength + sizeof(version_name)];
    s_native id = CFileMgr::OpenFile("models\\coll\\peds.col", "rb");
    if (!id)
        return false;

    size_t length = 0;
    while (length < sizeof(buffer))
    {
        if (CFileMgr::Seek(id, (length + 1) * 100, SEEK_SET) || CFileMgr::Read(id, &buffer[length], 1) != 1)
            break;
        buffer[length] -= 23;
        if (buffer[length] == '\0')
        {
            if (length <= prefixLength || memcmp(buffer, prefix, prefixLength) != 0)
                break;
            memcpy(version_name, buffer + prefixLength, length - prefixLength + 1);
            CFileMgr::CloseFile(id);
            return true;
        }
        length++;
    }
    CFileMgr::CloseFile(id);
    return false;
}

bool CGame::InitialiseRenderWare()
{
    rw::BBox bbox;

    if (!ValidateVersion())
    {
        LoadingScreen("Invalid version", NULL, NULL);
        return false;
    }
    CTxdStore::Initialise();
    CVisibilityPlugins::Initialise();

    Scene.camera = CameraCreate(RsGlobal.screenWidth, RsGlobal.screenHeight, TRUE);
    if (Scene.camera == NULL)
        return false;

    TheCamera.Init();
    TheCamera.SetRwCamera(Scene.camera);

    Scene.camera->setFarPlane(2000.0f);
    Scene.camera->setNearPlane(0.9f);

    CameraSize(Scene.camera, NULL, 0.7f, 4.0f / 3.0f);

    bbox.sup.x = bbox.sup.y = bbox.sup.z = 10000.0f;
    bbox.inf.x = bbox.inf.y = bbox.inf.z = -10000.0f;

    Scene.world = rw::World::create(&bbox);
    if (Scene.world == NULL)
    {
        CameraDestroy(Scene.camera);
        Scene.camera = NULL;
        return false;
    }

    Scene.world->addCamera(Scene.camera);

    LightsCreate(Scene.world);

    CreateDebugFont();

    CFont::Initialise();
    CHud::Initialise();

    CPostEffects::Initialise();

    m_pWorkingMatrix1 = rw::Matrix::create();
    m_pWorkingMatrix2 = rw::Matrix::create();

    // gl3 loses no device, so the original's d3d9 restore callback (which reinits the real time shadows,
    // the mirrors and sa-mp's device objects) has nothing to chain to

    return true;
}

bool CGame::InitialiseEssentialsAfterRW()
{
    TheText.Load();

    if (!CCarFXRenderer::Initialise())
        return false;
    if (!CGrassRenderer::Initialise())
        return false;
    if (!CCustomBuildingRenderer::Initialise())
        return false;

    CTimer::Initialise();
    return true;
}

bool CGame::Init1()
{
    CMaths::InitMathsTables();

    CPools::Initialise();

    CPlaceable::InitMatrixArray();

    CIniFile::LoadIniFile();
    currArea = AREA_MAIN_MAP;

    gameTxdSlot = CTxdStore::AddTxdSlot("generic");
    CTxdStore::Create(gameTxdSlot);
    CTxdStore::AddRef(gameTxdSlot);

    int32 txdSlot;
    txdSlot = CTxdStore::AddTxdSlot("particle");
    CTxdStore::LoadTxd(txdSlot, "MODELS\\PARTICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    CTxdStore::SetCurrentTxd(gameTxdSlot);

    CGameLogic::InitAtStartOfGame();

    CQuadTreeNode::InitPool();

    if (!CPlantMgr::Initialise())
        return false;

    if (!CCustomRoadsignMgr::Initialise())
        return false;

    CReferences::Init();

    CDebug::DebugInitTextBuffer();

    CWeather::Init();
    CCullZones::Init();
    COcclusion::Init();
    CCollision::Init();
    CBirds::Init();
    CEntryExitManager::Init();
    CTheZones::Init();
    CUserDisplay::Init();
    CMessages::Init();

    CMessages::ClearAllMessagesDisplayedByGame(false);

    CRestart::Initialise();

    CWorld::Initialise();

    CAnimManager::Initialise();

    InitModelIndices();
    CModelInfo::Initialise();

    CPickups::Init();

    CGarages::Init();
    CAudioZones::Init();

    CStreaming::InitImageList();
    CStreaming::ReadIniFile();

    ThePaths.Init();

    CTaskSimpleFight::LoadMeleeData();

    g_fx.Init();

    return true;
}

bool CGame::InitialiseCoreDataAfterRW()
{
    CTempColModels::Initialise();
    mod_HandlingManager.Initialise();
    g_surfaceInfos.Init();
    CPedStats::Initialise();
    CTimeCycle::Initialise(false);

    if (!AudioEngine.Initialise())
        return false;
    if (!g_breakMan.Init())
        return false;
    if (!g_boneNodeMan.Init())
        return false;
    // returns true only when the ik chain manager fails to initialise
    if (!g_ikChainMan.Init())
        return true;

    return false;
}

bool CGame::Init2()
{
    LoadingScreen("Loading the Game", "Add Particles", NULL);

    CEntryExitManager::PostEntryExitsCreation();

    for (int32 C = 0; C < WORLD_MAX_PLAYERS; C++)
    {
        CWorld::Players[C].Clear();
    }

    TestModelIndices();

    LoadingScreen("Loading the Game", "Setup water", NULL);

    CClothes::Init();
    CWaterLevel::WaterLevelInitialise();

    CDraw::SetFOV(INITIAL_FOV);
    CDraw::SetLODDistance(INITIAL_LOD_DISTANCE);

    if (!CCustomCarPlateMgr::Initialise())
        return false;

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialPeds();
    CStreaming::LoadAllRequestedModels(false);

    LoadingScreen("Loading the Game", "Load animations", NULL);
    CAnimManager::LoadAnimFiles();

    LoadingScreen("Loading the Game", "Setup streaming", NULL);
    CStreaming::LoadInitialWeapons();
    CStreaming::LoadAllRequestedModels(false);

    LoadingScreen("Loading the Game", "Ped Init", NULL);
    CPed::Initialise();

    LoadingScreen("Loading the Game", "Setup game variables", NULL);
    CRadar::Initialise();
    CRadar::LoadTextures();

    LoadingScreen(NULL, NULL, NULL);
    CWeapon::InitialiseWeapons();

    LoadingScreen(NULL, NULL, NULL);

    LoadingScreen(NULL, NULL, NULL);
    CWorld::PlayerInFocus = 0;
    CCoronas::Init();
    CShadows::Init();

    LoadingScreen(NULL, NULL, NULL);
    CWeaponEffects::Init();
    CSkidmarks::Init();

    CGlass::Init();
    CGarages::Init_AfterRestart();

    LoadingScreen("Loading the Game", "Init script state", NULL);

    CRadar::ms_bPlayerIsOffTheMap = false;
    CScriptWorld::SetStuntBonusEnabled(true);
    CTheScripts::Init();

    LoadingScreen("Loading the Game", "Setup game variables", NULL);

    CClock::Initialise(CLOCK_DEFAULT_MS_PER_GAME_MINUTE);
    CHeli::InitHelis();

    LoadingScreen(NULL, NULL, NULL);

    CMovingThings::Init();

    LoadingScreen(NULL, NULL, NULL);

    CStats::Init();

    CClouds::Init();
    CSpecialFX::Init();

    LoadingScreen(NULL, NULL, NULL);

    CRopes::Init();
    CWaterCannons::Init();

    LoadingScreen(NULL, NULL, NULL);

    CShopping::Init();
    LoadingScreen(NULL, NULL, NULL);

    return true;
}

bool CGame::Init3()
{
    LoadingScreen("Loading the Game", "Load scene", NULL);

    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);

    LoadingScreen("Loading the Game", "Procedural Interiors", NULL);
    g_interiorMan.Init();

    g_waterCreatureMan.Init();

    g_realTimeShadowMan.Init();

    return true;
}

rw::Camera* CameraCreate(int32 width, int32 height, rw::bool32 zBuffer)
{
    rw::Camera* camera;

    camera = rw::Camera::create();
    if (camera)
    {
        camera->setFrame(rw::Frame::create());
        camera->frameBuffer = rw::Raster::create(width, height, 0, rw::Raster::CAMERA);
        if (zBuffer)
            camera->zBuffer = rw::Raster::create(width, height, 0, rw::Raster::ZBUFFER);

        if (camera->getFrame() && camera->frameBuffer && camera->frameBuffer->parent && (!zBuffer || (camera->zBuffer && camera->zBuffer->parent)))
        {
            return camera;
        }
    }
    CameraDestroy(camera);
    return NULL;
}

rw::World* LightsCreate(rw::World* world)
{
    rw::Frame* frame;
    int16 ExtraDirNum;

    if (world)
    {
        rw::RGBAf color;
        rw::V3d axis;

        pAmbient = rw::Light::create(rw::Light::AMBIENT);
        pAmbient->setFlags(rw::Light::LIGHTATOMICS);
        color.red = 0.25f;
        color.green = 0.25f;
        color.blue = 0.2f;
        pAmbient->setColor(color.red, color.green, color.blue);

        pDirect = rw::Light::create(rw::Light::DIRECTIONAL);
        pDirect->setFlags(rw::Light::LIGHTATOMICS);
        color.red = 1.0f;
        color.green = 0.85f;
        color.blue = 0.45f;
        pDirect->setColor(color.red, color.green, color.blue);
        pDirect->radius = 2.0f;
        frame = rw::Frame::create();
        pDirect->setFrame(frame);
        axis.x = 1.0f;
        axis.y = 1.0f;
        axis.z = 0.0f;
        frame->rotate(&axis, 160.0f, rw::COMBINEPRECONCAT);

        world->addLight(pAmbient);
        world->addLight(pDirect);

        for (ExtraDirNum = 0; ExtraDirNum < 6; ExtraDirNum++)
        {
            pExtraDirectionals[ExtraDirNum] = rw::Light::create(rw::Light::DIRECTIONAL);
            pExtraDirectionals[ExtraDirNum]->setFlags(0);
            color.red = 1.0f;
            color.green = 0.5f;
            color.blue = 0.0f;
            pExtraDirectionals[ExtraDirNum]->setColor(color.red, color.green, color.blue);
            pExtraDirectionals[ExtraDirNum]->radius = 2.0f;
            frame = rw::Frame::create();
            pExtraDirectionals[ExtraDirNum]->setFrame(frame);
            world->addLight(pExtraDirectionals[ExtraDirNum]);
        }
        return world;
    }

    return NULL;
}

void CFont::Initialise()
{
    int32 fontTxdId = CTxdStore::AddTxdSlot("fonts");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\FONTS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);

    Sprite[0].SetTexture("font2", "font2m");
    Sprite[1].SetTexture("font1", "font1m");

    LoadFontValues();

    SetScale(1.0f, 1.0f);
    SetSlantRefPoint(RsGlobal.screenWidth, 0.0f);
    SetSlant(0.0f);
    SetColor(CRGBA(255, 255, 255, 0));
    SetOrientation(FO_LEFT);
    SetJustify(false);
    SetWrapx(RsGlobal.screenWidth);
    SetCentreSize(RsGlobal.screenWidth);
    SetBackground(false, false);
    SetBackgroundColor(CRGBA(128, 128, 128, 128));
    SetProportional(true);
    SetFontStyle(FO_FONT_STYLE_BANK);
    SetRightJustifyWrap(0.0f);
    SetAlphaFade(255.0f);
    SetDropShadowPosition(0);

    CTxdStore::PopCurrentTxd();

    fontTxdId = CTxdStore::AddTxdSlot("ps2btns");
    CTxdStore::LoadTxd(fontTxdId, "MODELS\\PCBTNS.TXD");
    CTxdStore::AddRef(fontTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(fontTxdId);
    PS2Sprite[1].SetTexture("up", "upA");
    PS2Sprite[2].SetTexture("down", "downA");
    PS2Sprite[3].SetTexture("left", "leftA");
    PS2Sprite[4].SetTexture("right", "rightA");
    CTxdStore::PopCurrentTxd();
}

void CHud::Initialise()
{
    int32 hudTxdId;
    hudTxdId = CTxdStore::AddTxdSlot("hud");
    CTxdStore::LoadTxd(hudTxdId, "MODELS\\HUD.TXD");
    CTxdStore::AddRef(hudTxdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(hudTxdId);

    for (uint8 Counter = 0; Counter < 6; Counter++)
    {
        Sprites[Counter].SetTexture(WeaponFilenames[Counter].pBitmapFileName, WeaponFilenames[Counter].pMaskFileName);
    }

    CTxdStore::PopCurrentTxd();
    ReInitialise();
}

void CTempColModels::Initialise()
{
    CCollisionData* pColData;

    ms_colModelBBox.GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBBox.GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelBBox.m_level = LEVEL_GENERIC;

    ms_colModelCutObj[0].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[0].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[0].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[1].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[1].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[1].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[2].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[2].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[2].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[3].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[3].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[3].m_level = LEVEL_GENERIC;

    ms_colModelCutObj[4].GetBoundSphere().Set(2.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelCutObj[4].GetBoundBox().Set(CVector(-2.0f, -2.0f, -2.0f), CVector(2.0f, 2.0f, 2.0f));
    ms_colModelCutObj[4].m_level = LEVEL_GENERIC;

    ms_colModelPed1.AllocateData(3, 0, 2, 0, 0, false);
    pColData = ms_colModelPed1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD, 255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed1.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed1.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.35f, 0.95f));
    ms_colModelPed1.m_level = LEVEL_GENERIC;

    ms_colModelPed2.AllocateData(9, 0, 2, 0, 0, false);
    pColData = ms_colModelPed2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(0.0f, 0.0f, 0.8f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_LEG, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.0f, 0.0f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_MID, 255);
    pColData->m_pSphereArray[2].Set(0.35f, CVector(0.0f, 0.0f, 1.6f - 1.0f), SURFACE_TYPE_PED, PED_COL_SPHERE_HEAD, 255);
    pColData->m_pSphereArray[3].Set(0.13f, CVector(0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[4].Set(0.13f, CVector(0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_R, 255);
    pColData->m_pSphereArray[5].Set(0.13f, CVector(-0.18f, 0.35f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[6].Set(0.13f, CVector(-0.18f, 0.5f, 0.75f), SURFACE_TYPE_PED, PED_SPHERE_UPPERARM_L, 255);
    pColData->m_pSphereArray[7].Set(0.2f, CVector(0.0f, 0.5f, 1.45f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_LEG_R, 255);
    pColData->m_pSphereArray[8].Set(0.35f, CVector(0.0f, 0.55f, 1.2f - 1.0f), SURFACE_TYPE_PED, PED_SPHERE_MIDSECTION, 255);
    pColData->m_pLineArray[0].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, -1.0f));
    pColData->m_pLineArray[1].Set(CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 1.0f));
    pColData->m_nNoOfLines = 0;
    ms_colModelPed2.GetBoundSphere().Set(1.0f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPed2.GetBoundBox().Set(CVector(-0.35f, -0.35f, -1.0f), CVector(0.35f, 0.9f, 0.95f));
    ms_colModelPed2.m_level = LEVEL_GENERIC;

    ms_colModelDoor1.AllocateData(3, 0, 0, 0, 0, false);
    pColData = ms_colModelDoor1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, -0.25f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.0f, -0.95f, -0.35f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.25f, CVector(0.0f, -0.6f, 0.25f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelDoor1.GetBoundSphere().Set(1.5f, CVector(0.0f, -0.6f, 0.0f));
    ms_colModelDoor1.GetBoundBox().Set(CVector(-0.3f, 0.0f, -0.6f), CVector(0.3f, -1.2f, 0.6f));
    ms_colModelDoor1.m_level = LEVEL_GENERIC;

    ms_colModelBumper1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBumper1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.4f, 0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.85f, -0.05f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBumper1.GetBoundSphere().Set(2.2f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelBumper1.GetBoundBox().Set(CVector(-1.2f, -0.3f, -0.2f), CVector(1.2f, 0.3f, 0.2f));
    ms_colModelBumper1.m_level = LEVEL_GENERIC;

    ms_colModelPanel1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelPanel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.15f, CVector(-0.15f, -0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.15f, CVector(-0.15f, 0.45f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelPanel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelPanel1.GetBoundBox().Set(CVector(-0.3f, -0.6f, -0.15f), CVector(0.3f, 0.6f, 0.15f));
    ms_colModelPanel1.m_level = LEVEL_GENERIC;

    ms_colModelBonnet1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBonnet1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, 0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, 0.9f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBonnet1.GetBoundSphere().Set(1.7f, CVector(0.0f, 0.5f, 0.0f));
    ms_colModelBonnet1.GetBoundBox().Set(CVector(-0.7f, -0.2f, -0.3f), CVector(0.7f, 1.2f, 0.3f));
    ms_colModelBonnet1.m_level = LEVEL_GENERIC;

    ms_colModelBoot1.AllocateData(4, 0, 0, 0, 0, false);
    pColData = ms_colModelBoot1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(-0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(-0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[2].Set(0.2f, CVector(0.4f, -0.1f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    pColData->m_pSphereArray[3].Set(0.2f, CVector(0.4f, -0.6f, 0.0f), SURFACE_TYPE_CAR_PANEL, 0, 255);
    ms_colModelBoot1.GetBoundSphere().Set(1.4f, CVector(0.0f, -0.4f, 0.0f));
    ms_colModelBoot1.GetBoundBox().Set(CVector(-0.7f, -0.9f, -0.3f), CVector(0.7f, 0.2f, 0.3f));
    ms_colModelBoot1.m_level = LEVEL_GENERIC;

    ms_colModelWheel1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelWheel1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.35f, CVector(-0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    pColData->m_pSphereArray[1].Set(0.35f, CVector(0.3f, 0.0f, 0.0f), SURFACE_TYPE_WHEELBASE, 0, 255);
    ms_colModelWheel1.GetBoundSphere().Set(1.4f, CVector(0.0f, 0.0f, 0.0f));
    ms_colModelWheel1.GetBoundBox().Set(CVector(-0.7f, -0.4f, -0.4f), CVector(0.7f, 0.4f, 0.4f));
    ms_colModelWheel1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart1.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart1.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.2f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.2f, CVector(0.8f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart1.GetBoundSphere().Set(0.7f, CVector(0.4f, 0.0f, 0.0f));
    ms_colModelBodyPart1.GetBoundBox().Set(CVector(-0.3f, -0.3f, -0.3f), CVector(1.1f, 0.3f, 0.3f));
    ms_colModelBodyPart1.m_level = LEVEL_GENERIC;

    ms_colModelBodyPart2.AllocateData(2, 0, 0, 0, 0, false);
    pColData = ms_colModelBodyPart2.GetCollisionData();
    pColData->m_pSphereArray[0].Set(0.15f, CVector(0.0f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    pColData->m_pSphereArray[1].Set(0.15f, CVector(0.5f, 0.0f, 0.0f), SURFACE_TYPE_PED, 0, 255);
    ms_colModelBodyPart2.GetBoundSphere().Set(0.5f, CVector(0.25f, 0.0f, 0.0f));
    ms_colModelBodyPart2.GetBoundBox().Set(CVector(-0.2f, -0.2f, -0.2f), CVector(0.7f, 0.2f, 0.2f));
    ms_colModelBodyPart2.m_level = LEVEL_GENERIC;

    ms_colModelWeapon.SetBoundRadius(0.25f);
    ms_colModelWeapon.SetBoundBoxMin(CVector(-0.25f, -0.25f, -0.25f));
    ms_colModelWeapon.SetBoundBoxMax(CVector(0.25f, 0.25f, 0.25f));
}

void cHandlingDataMgr::Initialise()
{
    LoadHandlingData();
    m_fWheelFriction = 0.9f;
    m_aResistanceTable[RT_AIR] = 1.0f;
    m_aResistanceTable[RT_WATER] = 0.8f;
    m_aResistanceTable[RT_ROLLING] = 0.98f;
}

void cHandlingDataMgr::LoadHandlingData()
{
    s_native fid;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\HANDLING.CFG", "HANDLING.CFG"), "rb");
    CFileMgr::SetDir("");

    int veh;
    char* pLine;
    tHandlingData* pHand = NULL;
    tBikeHandlingData* pBikeHand = NULL;
    tFlyingHandlingData* pFlyingHand = NULL;
    tBoatHandlingData* pBoatHand = NULL;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
        {
        }
        else if (pLine[0] == '!')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pBikeHand = &m_aBikeHandlingData[veh - VT_BIKE];
                        pBikeHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pBikeHand->fLeanFwdCOMMult = atof(token);
                        break;
                    case 3:
                        pBikeHand->fLeanFwdForceMult = atof(token);
                        break;
                    case 4:
                        pBikeHand->fLeanBakCOMMult = atof(token);
                        break;
                    case 5:
                        pBikeHand->fLeanBakForceMult = atof(token);
                        break;
                    case 6:
                        pBikeHand->fMaxBankAngle = atof(token);
                        break;
                    case 7:
                        pBikeHand->fFullAnimAngle = atof(token);
                        break;
                    case 8:
                        pBikeHand->fDesLeanReturnFrac = atof(token);
                        break;
                    case 9:
                        pBikeHand->fSpeedSteerFrac = atof(token);
                        break;
                    case 10:
                        pBikeHand->fSlippySpeedSteerMult = atof(token);
                        break;
                    case 11:
                        pBikeHand->fNoRiderCOMz = atof(token);
                        break;
                    case 12:
                        pBikeHand->fWheelieBalancePoint = atof(token);
                        break;
                    case 13:
                        pBikeHand->fStoppieBalancePoint = atof(token);
                        break;
                    case 14:
                        pBikeHand->fWheelieSteerMult = atof(token);
                        break;
                    case 15:
                        pBikeHand->fRearBalanceMult = atof(token);
                        break;
                    case 16:
                        pBikeHand->fFrontBalanceMult = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
            ConvertBikeDataToGameUnits(pBikeHand);
        }
        else if (pLine[0] == '$')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pFlyingHand = &m_aFlyingHandlingData[veh - VT_SEAPLANE];
                        pFlyingHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pFlyingHand->fThrust = atof(token);
                        break;
                    case 3:
                        pFlyingHand->fThrustFallOff = atof(token);
                        break;
                    case 4:
                        pFlyingHand->fYawMult = atof(token);
                        break;
                    case 5:
                        pFlyingHand->fYawStabilise = atof(token);
                        break;
                    case 6:
                        pFlyingHand->fSideSlipMult = atof(token);
                        break;
                    case 7:
                        pFlyingHand->fRollMult = atof(token);
                        break;
                    case 8:
                        pFlyingHand->fRollStabilise = atof(token);
                        break;
                    case 9:
                        pFlyingHand->fPitchMult = atof(token);
                        break;
                    case 10:
                        pFlyingHand->fPitchStabilise = atof(token);
                        break;
                    case 11:
                        pFlyingHand->fFormLiftMult = atof(token);
                        break;
                    case 12:
                        pFlyingHand->fAttackLiftMult = atof(token);
                        break;
                    case 13:
                        pFlyingHand->fGearUpResMult = atof(token);
                        break;
                    case 14:
                        pFlyingHand->fGearDownLiftMult = atof(token);
                        break;
                    case 15:
                        pFlyingHand->fWindMult = atof(token);
                        break;
                    case 16:
                        pFlyingHand->fMoveRes = atof(token);
                        break;
                    case 17:
                        pFlyingHand->vecTurnRes.x = atof(token);
                        break;
                    case 18:
                        pFlyingHand->vecTurnRes.y = atof(token);
                        break;
                    case 19:
                        pFlyingHand->vecTurnRes.z = atof(token);
                        break;
                    case 20:
                        pFlyingHand->vecSpeedRes.x = atof(token);
                        break;
                    case 21:
                        pFlyingHand->vecSpeedRes.y = atof(token);
                        break;
                    case 22:
                        pFlyingHand->vecSpeedRes.z = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
        }
        else if (pLine[0] == '%')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 1:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pBoatHand = GetBoatPointer(veh);
                        pBoatHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 2:
                        pBoatHand->fThrustOffsetY = atof(token);
                        break;
                    case 3:
                        pBoatHand->fThrustOffsetZ = atof(token);
                        break;
                    case 4:
                        pBoatHand->fThrustAppOffsetZ = atof(token);
                        break;
                    case 5:
                        pBoatHand->fAquaplaneForce = atof(token);
                        break;
                    case 6:
                        pBoatHand->fAquaplaneLimit = atof(token);
                        break;
                    case 7:
                        pBoatHand->fAquaplaneOffsetY = atof(token);
                        break;
                    case 8:
                        pBoatHand->fWaveAudioMult = atof(token);
                        break;
                    case 9:
                        pBoatHand->vecMoveResistance.x = atof(token);
                        break;
                    case 10:
                        pBoatHand->vecMoveResistance.y = atof(token);
                        break;
                    case 11:
                        pBoatHand->vecMoveResistance.z = atof(token);
                        break;
                    case 12:
                        pBoatHand->vecTurnResistance.x = atof(token);
                        break;
                    case 13:
                        pBoatHand->vecTurnResistance.y = atof(token);
                        break;
                    case 14:
                        pBoatHand->vecTurnResistance.z = atof(token);
                        break;
                    case 15:
                        pBoatHand->Look_L_R_CamHeight = atof(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
        }
        else if (pLine[0] == '^')
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            int index;
            int firstGroup;
            int secondGroup;
            int flags;
            int specialFlags;
            float criticalAnimTimes[CVehicleAnimGroup::MAX_INOUT];
            float processDoorStartTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];
            float processDoorStopTimes[CVehicleAnimGroup::MAX_DOOR_TIMES];

            token = strtok(pLine, seps);
            flags = 0;
            specialFlags = 0;
            do
            {
                switch (count)
                {
                    case 1:
                        index = atoi(token);
                        break;
                    case 2:
                        firstGroup = atoi(token);
                        break;
                    case 3:
                        secondGroup = atoi(token);
                        break;
                    case 4:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 0.0f);
                        break;
                    case 5:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 1.0f);
                        break;
                    case 6:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 2.0f);
                        break;
                    case 7:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 3.0f);
                        break;
                    case 8:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 4.0f);
                        break;
                    case 9:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 5.0f);
                        break;
                    case 10:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 6.0f);
                        break;
                    case 11:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 7.0f);
                        break;
                    case 12:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 8.0f);
                        break;
                    case 13:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 9.0f);
                        break;
                    case 14:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 10.0f);
                        break;
                    case 15:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 11.0f);
                        break;
                    case 16:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 12.0f);
                        break;
                    case 17:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 13.0f);
                        break;
                    case 18:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 14.0f);
                        break;
                    case 19:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 15.0f);
                        break;
                    case 20:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 16.0f);
                        break;
                    case 21:
                        if (atoi(token))
                            flags |= (int)CMaths::Pow(2.0f, 17.0f);
                        break;
                    case 22:
                        criticalAnimTimes[CVehicleAnimGroup::GET_IN] = atof(token);
                        break;
                    case 23:
                        criticalAnimTimes[CVehicleAnimGroup::JUMP_OUT] = atof(token);
                        break;
                    case 24:
                        criticalAnimTimes[CVehicleAnimGroup::GET_OUT] = atof(token);
                        break;
                    case 25:
                        criticalAnimTimes[CVehicleAnimGroup::JACKED_OUT] = atof(token);
                        break;
                    case 26:
                        criticalAnimTimes[CVehicleAnimGroup::FALL_OUT] = atof(token);
                        break;
                    case 27:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                        break;
                    case 28:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE] = atof(token);
                        break;
                    case 29:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                        break;
                    case 30:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE] = atof(token);
                        break;
                    case 31:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                        break;
                    case 32:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE] = atof(token);
                        break;
                    case 33:
                        processDoorStartTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                        break;
                    case 34:
                        processDoorStopTimes[CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE] = atof(token);
                        break;
                    case 35:
                        specialFlags = atoi(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);

            CVehicleAnimGroup v;
            v.Set(firstGroup + ANIM_VEH_STD, secondGroup + ANIM_VEH_STD, flags, specialFlags, criticalAnimTimes, processDoorStartTimes, processDoorStopTimes);
            CVehicleAnimGroupData::Set(index, v);
        }
        else
        {
            uint8 count = 0;
            char seps[] = " \t";
            char* token;

            token = strtok(pLine, seps);
            do
            {
                switch (count)
                {
                    case 0:
                        veh = FindExactWord(token, (char*)VehicleNames, MAX_KEYWORD_LENGTH, VT_MAX);
                        pHand = &m_aHandlingData[veh];
                        pHand->nVehicleID = (tVehicleType)veh;
                        break;
                    case 1:
                        pHand->fMass = atof(token);
                        break;
                    case 2:
                        pHand->fTurnMass = atof(token);
                        break;
                    case 3:
                        pHand->fDragCoeff = atof(token);
                        break;
                    case 4:
                        pHand->CentreOfMass.x = atof(token);
                        break;
                    case 5:
                        pHand->CentreOfMass.y = atof(token);
                        break;
                    case 6:
                        pHand->CentreOfMass.z = atof(token);
                        break;
                    case 7:
                        pHand->nPercentSubmerged = atoi(token);
                        break;
                    case 8:
                        pHand->fTractionMultiplier = atof(token);
                        break;
                    case 9:
                        pHand->fTractionLoss = atof(token);
                        break;
                    case 10:
                        pHand->fTractionBias = atof(token);
                        break;
                    case 11:
                        pHand->Transmission.m_nNumberOfGears = atoi(token);
                        break;
                    case 12:
                        pHand->Transmission.m_fMaxVelocity = atof(token);
                        break;
                    case 13:
                        pHand->Transmission.m_fEngineAcceleration = atof(token) * 0.4;
                        break;
                    case 14:
                        pHand->Transmission.m_fEngineInertia = atof(token);
                        break;
                    case 15:
                        pHand->Transmission.m_nDriveType = token[0];
                        break;
                    case 16:
                        pHand->Transmission.m_nEngineType = token[0];
                        break;
                    case 17:
                        pHand->fBrakeDeceleration = atof(token);
                        break;
                    case 18:
                        pHand->fBrakeBias = atof(token);
                        break;
                    case 19:
                        pHand->bABS = atoi(token);
                        break;
                    case 20:
                        pHand->fSteeringLock = atof(token);
                        break;
                    case 21:
                        pHand->fSuspensionForce = atof(token);
                        break;
                    case 22:
                        pHand->fSuspensionDamping = atof(token);
                        break;
                    case 23:
                        pHand->fSuspensionHighSpdComDamp = atof(token);
                        break;
                    case 24:
                        pHand->fSuspensionUpperLimit = atof(token);
                        break;
                    case 25:
                        pHand->fSuspensionLowerLimit = atof(token);
                        break;
                    case 26:
                        pHand->fSuspensionBias = atof(token);
                        break;
                    case 27:
                        pHand->fSuspensionAntiDive = atof(token);
                        break;
                    case 28:
                        pHand->fSeatOffsetDist = atof(token);
                        break;
                    case 29:
                        pHand->fCollisionDamageMultiplier = atof(token);
                        break;
                    case 30:
                        pHand->nMonetaryValue = atoi(token);
                        break;
                    case 31:
                        sscanf(token, "%x", &pHand->mFlags);
                        break;
                    case 32:
                        sscanf(token, "%x", &pHand->hFlags);
                        pHand->Transmission.m_nFlags = pHand->hFlags;
                        break;
                    case 33:
                        pHand->HeadLightType = atoi(token);
                        break;
                    case 34:
                        pHand->RearLightType = atoi(token);
                        break;
                    case 35:
                        pHand->AnimGroup = atoi(token);
                        break;
                }
                token = strtok(NULL, seps);
                count++;
            }
            while (token);
            ConvertDataToGameUnits(pHand);
        }
    }

    CFileMgr::CloseFile(fid);
}

void CPedStats::Initialise()
{
    ms_apPedStats = new CPedStats[PEDSTAT_NUM];

    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        ms_apPedStats[i].m_fMaxHeadingChange = 15.0f;
        ms_apPedStats[i].m_nTemper = 50;
        ms_apPedStats[i].m_fDefendMult = 1.0f;
    }

    LoadPedStats();
}

void CPedStats::LoadPedStats()
{
    char* pLine;
    s_native fid;
    char aString[32];
    int32 nFear, nTemper, nLawfulness, nSexiness, nFlags;
    float fFleeDist, fHeadingRate, fAttackMult, fDefendMult;

    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\PEDSTATS.DAT"), "r");

    uint32 i = 0;
    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        sscanf(pLine, "%31s %f %f %d %d %d %d %f %f %d", aString, &fFleeDist, &fHeadingRate, &nFear, &nTemper, &nLawfulness, &nSexiness, &fAttackMult, &fDefendMult, &nFlags);

        StrCopy(ms_apPedStats[i].m_sPedStatName, aString);
        ms_apPedStats[i].m_fMaxHeadingChange = fHeadingRate;
        ms_apPedStats[i].m_nTemper = nTemper;
        ms_apPedStats[i].m_fDefendMult = fDefendMult;

        i++;
    }

    CFileMgr::CloseFile(fid);
}

// the values on a timecyc.dat line
#define TIMECYC_LINE_VALUES 52

// no colorcycle.dat part; the sun's direction is worked out from two angles
void CTimeCycle::Initialise(bool bPalFile)
{
    int32 nAmbR, nAmbG, nAmbB, nAmbR_Obj, nAmbG_Obj, nAmbB_Obj, nSkyTopR, nSkyTopG, nSkyTopB, nSkyBotR, nSkyBotG, nSkyBotB;
    int32 nDirR, nDirG, nDirB, nSunCoreR, nSunCoreG, nSunCoreB, nSunCoronaR, nSunCoronaG, nSunCoronaB;
    float fSunSize, fSpriteSize, fSpriteBrightness, fFarClip, fFogStart, fLightsOnGroundBrightness;
    int32 nShadowStrength, nLightShadowStrength, nPoleShadowStrength, nCloudR, nCloudG, nCloudB;
    int32 nFluffBotR, nFluffBotG, nFluffBotB, nHighLightMinIntensity, nWaterFogAlpha;
    float fWaterRed, fWaterGreen, fWaterBlue, fWaterAlpha;
    float fPostFx1Red, fPostFx1Green, fPostFx1Blue, fPostFx1Alpha;
    float fPostFx2Red, fPostFx2Green, fPostFx2Blue, fPostFx2Alpha;
    float fCloudAlpha;
    float fDirLightMult;
    int32 nLastAmbR = 0, nLastAmbG = 0, nLastAmbB = 0;
    s_native fid;
    int16 i;
    int16 Weathers;
    const char* pLine;

    CFileMgr::SetDir("DATA");
    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\TIMECYC.DAT", "TIMECYC.DAT"), "rb");
    CFileMgr::SetDir("");
    static constexpr const char* fallback[NUM_TIMECYCLE_HOURS] = {
        "20 24 38 32 36 50 255 255 255 6 10 26 28 36 60 175 190 220 130 155 200 1 1 1 20 60 20 1000 500 1 "
        "32 40 60 24 30 48 10 24 44 160 0 0 0 0 0 0 0 0 128 220 0 0.18",
        "28 32 48 40 44 58 255 255 255 14 22 50 76 72 102 220 180 158 210 140 120 1 1 1 25 60 24 1000 500 1 "
        "64 68 94 52 50 78 16 34 58 160 0 0 0 0 0 0 0 0 128 220 0 0.25",
        "62 54 62 76 68 72 255 255 255 48 68 118 245 154 106 255 202 142 255 134 76 1 1 1 45 60 36 1000 500 1 "
        "212 158 142 154 112 108 42 60 86 160 0 0 0 0 0 0 0 0 128 220 0 0.5",
        "88 86 94 98 94 96 255 255 255 72 112 176 248 208 172 255 232 186 255 190 132 1 1 1 65 60 48 1000 500 1 "
        "230 208 194 182 166 162 48 82 110 160 0 0 0 0 0 0 0 0 128 220 0 0.8",
        "100 105 115 110 110 110 255 255 255 65 130 210 185 210 235 255 250 220 255 240 200 1 1 1 80 60 60 1000 500 1 "
        "210 220 230 180 190 205 40 95 130 160 0 0 0 0 0 0 0 0 128 220 0 1",
        "92 76 72 104 86 82 255 255 255 74 94 158 255 162 96 255 210 132 255 140 70 1 1 1 58 60 44 1000 500 1 "
        "244 175 130 184 118 104 56 74 100 160 0 0 0 0 0 0 0 0 128 220 0 0.7",
        "52 44 62 64 54 74 255 255 255 34 40 90 170 88 102 252 158 110 230 96 72 1 1 1 34 60 30 1000 500 1 "
        "144 94 116 96 68 98 34 44 72 160 0 0 0 0 0 0 0 0 128 220 0 0.38",
        "24 28 44 36 40 54 255 255 255 10 16 36 42 46 76 180 188 218 144 152 194 1 1 1 22 60 22 1000 500 1 "
        "44 48 72 32 36 56 12 28 50 160 0 0 0 0 0 0 0 0 128 220 0 0.2",
    };

    for (i = 0; i < NUM_TIMECYCLE_WEATHERS; i++)
    {
        for (Weathers = 0; Weathers < NUM_TIMECYCLE_HOURS; Weathers++)
        {
            pLine = nullptr;
            if (fid)
            {
                do
                {
                    pLine = CFileLoader::LoadLine(fid);
                } while (pLine && (pLine[0] == '/' || pLine[0] == '\0'));
            }
            if (!pLine)
                pLine = fallback[Weathers];

            // silentpatch: the pc file has no directional multiplier
            fDirLightMult = 1.0f;

            int32 nParsed =
                sscanf(pLine,
                       "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                       "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                       &nAmbR, &nAmbG, &nAmbB, &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR, &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB,
                       &nSunCoreR, &nSunCoreG, &nSunCoreB, &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness, &nShadowStrength,
                       &nLightShadowStrength, &nPoleShadowStrength, &fFarClip, &fFogStart, &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG,
                       &nFluffBotB, &fWaterRed, &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green, &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red,
                       &fPostFx2Green, &fPostFx2Blue, &fCloudAlpha, &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);

            // silentpatch: the pc file's rainy countryside line misses its first two values and has the third corrupted, it's read past them with
            // the ambient of the last good line
            if (nParsed <= TIMECYC_LINE_VALUES - 3)
            {
                sscanf(pLine,
                       "%*d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f %f %f %d %d %d %f %f %f %d %d %d "
                       "%d %d %d %f %f %f %f  %f %f %f %f  %f %f %f %f %f %d %d %f",
                       &nAmbR_Obj, &nAmbG_Obj, &nAmbB_Obj, &nDirR, &nDirG, &nDirB, &nSkyTopR, &nSkyTopG, &nSkyTopB, &nSkyBotR, &nSkyBotG, &nSkyBotB, &nSunCoreR, &nSunCoreG,
                       &nSunCoreB, &nSunCoronaR, &nSunCoronaG, &nSunCoronaB, &fSunSize, &fSpriteSize, &fSpriteBrightness, &nShadowStrength, &nLightShadowStrength,
                       &nPoleShadowStrength, &fFarClip, &fFogStart, &fLightsOnGroundBrightness, &nCloudR, &nCloudG, &nCloudB, &nFluffBotR, &nFluffBotG, &nFluffBotB, &fWaterRed,
                       &fWaterGreen, &fWaterBlue, &fWaterAlpha, &fPostFx1Alpha, &fPostFx1Red, &fPostFx1Green, &fPostFx1Blue, &fPostFx2Alpha, &fPostFx2Red, &fPostFx2Green,
                       &fPostFx2Blue, &fCloudAlpha, &nHighLightMinIntensity, &nWaterFogAlpha, &fDirLightMult);
                nAmbR = nLastAmbR;
                nAmbG = nLastAmbG;
                nAmbB = nLastAmbB;
            }
            else
            {
                nLastAmbR = nAmbR;
                nLastAmbG = nAmbG;
                nLastAmbB = nAmbB;
            }

            m_nAmbientRed[Weathers][i] = nAmbR;
            m_nAmbientGreen[Weathers][i] = nAmbG;
            m_nAmbientBlue[Weathers][i] = nAmbB;
            m_nAmbientRed_Obj[Weathers][i] = nAmbR_Obj;
            m_nAmbientGreen_Obj[Weathers][i] = nAmbG_Obj;
            m_nAmbientBlue_Obj[Weathers][i] = nAmbB_Obj;
            m_nSkyTopRed[Weathers][i] = nSkyTopR;
            m_nSkyTopGreen[Weathers][i] = nSkyTopG;
            m_nSkyTopBlue[Weathers][i] = nSkyTopB;
            m_nSkyBottomRed[Weathers][i] = nSkyBotR;
            m_nSkyBottomGreen[Weathers][i] = nSkyBotG;
            m_nSkyBottomBlue[Weathers][i] = nSkyBotB;
            m_nSunCoreRed[Weathers][i] = nSunCoreR;
            m_nSunCoreGreen[Weathers][i] = nSunCoreG;
            m_nSunCoreBlue[Weathers][i] = nSunCoreB;
            m_nSunCoronaRed[Weathers][i] = nSunCoronaR;
            m_nSunCoronaGreen[Weathers][i] = nSunCoronaG;
            m_nSunCoronaBlue[Weathers][i] = nSunCoronaB;
            m_fSunSize[Weathers][i] = fSunSize * 10.0f + 0.5f;
            m_fSpriteSize[Weathers][i] = fSpriteSize * 10.0f + 0.5f;
            m_fSpriteBrightness[Weathers][i] = fSpriteBrightness * 10.0f + 0.5f;
            m_nShadowStrength[Weathers][i] = nShadowStrength;
            m_nLightShadowStrength[Weathers][i] = nLightShadowStrength;
            m_nPoleShadowStrength[Weathers][i] = nPoleShadowStrength;
            m_fFarClip[Weathers][i] = fFarClip;
            m_fFogStart[Weathers][i] = fFogStart;
            m_fLightsOnGroundBrightness[Weathers][i] = fLightsOnGroundBrightness * 10.0f + 0.5f;
            m_nLowCloudsRed[Weathers][i] = nCloudR;
            m_nLowCloudsGreen[Weathers][i] = nCloudG;
            m_nLowCloudsBlue[Weathers][i] = nCloudB;
            m_nFluffyCloudsBottomRed[Weathers][i] = nFluffBotR;
            m_nFluffyCloudsBottomGreen[Weathers][i] = nFluffBotG;
            m_nFluffyCloudsBottomBlue[Weathers][i] = nFluffBotB;
            m_fWaterRed[Weathers][i] = fWaterRed;
            m_fWaterGreen[Weathers][i] = fWaterGreen;
            m_fWaterBlue[Weathers][i] = fWaterBlue;
            m_fWaterAlpha[Weathers][i] = fWaterAlpha;
            m_fPostFx1Red[Weathers][i] = fPostFx1Red;
            m_fPostFx1Green[Weathers][i] = fPostFx1Green;
            m_fPostFx1Blue[Weathers][i] = fPostFx1Blue;
            m_fPostFx2Red[Weathers][i] = fPostFx2Red;
            m_fPostFx2Green[Weathers][i] = fPostFx2Green;
            m_fPostFx2Blue[Weathers][i] = fPostFx2Blue;
            m_fPostFx1Alpha[Weathers][i] = fPostFx1Alpha * 2.0f;
            m_fPostFx2Alpha[Weathers][i] = fPostFx2Alpha * 2.0f;
            m_fCloudAlpha[Weathers][i] = fCloudAlpha;
            m_nHighLightMinIntensity[Weathers][i] = nHighLightMinIntensity;
            m_nWaterFogAlpha[Weathers][i] = nWaterFogAlpha;
            // silentpatch: scaled before it's stored, the byte truncated it to 0 or 1 first
            m_nDirectionalMult[Weathers][i] = fDirLightMult * 100.0f;
        }
    }

    if (fid)
        CFileMgr::CloseFile(fid);

    // -3 * PI / 4 rounded to float
    m_vecDirnLightToSun.x = cos(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.y = sin(-2.3561945f) * cos(PI / 4.0f);
    m_vecDirnLightToSun.z = sin(PI / 4.0f);
    m_vecDirnLightToSun.Normalise();

    m_FogReduction = 0;

    m_bExtraColourOn = false;
}

void CCamera::Init()
{
    memset((uint8*)this + sizeof(CPlaceable), 0, sizeof(CCamera) - sizeof(CPlaceable));
    m_pRwCamera = NULL;

    TheCamera.InitialiseScriptableComponents();

    m_bPlayerWasOnBike = false;
    Cams[0].Init();
    Cams[1].Init();
    Cams[2].Init();
    Cams[0].Mode = CCam::MODE_FOLLOWPED;
    Cams[1].Mode = CCam::MODE_FOLLOWPED;
    m_bEnable1rstPersonCamCntrlsScript = false;
    m_bAllow1rstPersonWeaponsCamera = false;

    Cams[0].m_fTargetZoomGroundOne = -0.55f;
    Cams[0].m_fTargetZoomGroundTwo = 1.5f;
    Cams[0].m_fTargetZoomGroundThree = 3.6f;
    Cams[0].m_fTargetZoomOneZExtra = 0.06f;
    Cams[0].m_fTargetZoomTwoZExtra = -0.1f;
    Cams[0].m_fTargetZoomTwoInteriorZExtra = 0.0f;
    Cams[0].m_fTargetZoomThreeZExtra = -0.07f;

    m_bMoveCamToAvoidGeom = false;
    ClearPlayerWeaponMode();
    m_bInATunnelAndABigVehicle = false;

    Cams[0].CamTargetEntity = NULL;
    Cams[1].CamTargetEntity = NULL;
    Cams[2].CamTargetEntity = NULL;
    Cams[0].m_bCamLookingAtVector = false;
    Cams[1].m_bCamLookingAtVector = false;
    Cams[2].m_bCamLookingAtVector = false;

    m_bHeadBob = false;
    m_fFractionInterToStopMoving = 0.25f;
    m_fFractionInterToStopCatchUp = 0.75f;
    m_fGaitSwayBuffer = 0.85f;

    m_bScriptParametersSetForInterPol = false;

    m_uiCamShakeStart = 0;
    m_fCamShakeForce = 0.0f;
    m_iModeObbeCamIsInForCar = NOT_IN_OBBE_MODE_YET;
    m_bIgnoreFadingStuffForMusic = false;
    m_bWaitForInterpolToFinish = false;
    pToGarageWeAreIn = NULL;
    pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    m_bPlayerIsInGarage = false;
    m_bJustCameOutOfGarage = false;
    m_fNearClipScript = 0.9f;
    m_bUseNearClipScript = false;

    m_vecDoingSpecialInterPolation = false;

    m_WideScreenOn = false;
    m_bRestoreByJumpCut = false;
    m_nCarZoom = ZOOM_TWO;
    m_nPedZoom = ZOOM_TWO;
    m_fCarZoomBase = m_fCarZoomTotal = m_fCarZoomSmoothed = 0.0f;
    m_fPedZoomBase = m_fPedZoomTotal = m_fPedZoomSmoothed = 0.0f;
    pTargetEntity = NULL;
    if (!FindPlayerVehicle())
    {
        pTargetEntity = CWorld::Players[CWorld::PlayerInFocus].pPed;
    }
    else
    {
        pTargetEntity = FindPlayerVehicle();
    }

    if (pTargetEntity)
    {
        REGISTER_REFERENCE(pTargetEntity, &pTargetEntity);
    }

    m_ScreenReductionPercentage = 0.0f;
    m_WideScreenOn = false;
    m_bWantsToSwitchWidescreenOff = false;
    WorldViewerBeingUsed = false;
    PlayerExhaustion = 1.0f;

    m_PedOrientForBehindOrInFront = 0.0f;

    {
        m_bFading = false;
        CDraw::FadeValue = 0;
        m_fFloatingFade = 0.0f;
        m_bMusicFading = false;
        m_fTimeToFadeMusic = 0.0f;
        m_fFloatingFadeMusic = 0.0f;
        m_fMouseAccelVertical = 0.0015f;
    }

    m_iTypeOfSwitch = TRANS_INTERPOLATION;
    m_bUseScriptZoomValuePed = false;
    m_bUseScriptZoomValueCar = false;
    m_fPedZoomValueScript = 0.0f;
    m_fCarZoomValueScript = 0.0f;

    m_bUseSpecialFovTrain = false;
    m_fFovForTrain = 70.0f;

    m_iModeToGoTo = CCam::MODE_FOLLOWPED;
    m_bJust_Switched = false;
    m_bUseTransitionBeta = false;

    GetMatrix().SetScale(1.0f);
    m_bTargetJustBeenOnTrain = false;
    m_uiTimeLastChange = 0;

    m_bIdleOn = false;

    LODDistMultiplier = 1.0f;
    // SetCamDirectlyBehind written out
    m_bCamDirectlyBehind = false;
    m_bCamDirectlyInFront = false;

    m_motionBlur = 0;
    m_bGarageFixedCamPositionSet = false;
    SetMotionBlur(255, 255, 255, 0, 0);

    m_bCullZoneChecksOn = false;
    m_bFailedCullZoneTestPreviously = false;
    m_iCheckCullZoneThisNumFrames = 6;
    m_iZoneCullFrameNumWereAt = 0;

    m_CameraAverageSpeed = 0.0f;
    m_CameraSpeedSoFar = 0.0f;

    m_PreviousCameraPosition = CVector(0.0f, 0.0f, 0.0f);
    m_iWorkOutSpeedThisNumFrames = 4;
    m_iNumFramesSoFar = 0;
    m_bJustInitalised = true;
    m_uiTransitionState = 0;
    m_uiTimeTransitionStart = 0;
    m_bLookingAtPlayer = true;
    m_bLookingAtVector = false;

    m_f3rdPersonCHairMultX = 0.53f;
    m_f3rdPersonCHairMultY = 0.4f;

    m_fAvoidTheGeometryProbsTimer = 0.0f;
    m_nAvoidTheGeometryProbsDirn = 0;

    gPlayerPedVisible = true;
    m_bResetOldMatrix = true;
}

void CAnimManager::Initialise()
{
    ms_numAnimations = 0;
    ms_numAnimBlocks = 0;
    ms_numAnimAssocDefinitions = 118;
    ms_animCache.Init(50);
    ReadAnimAssociationDefinitions();
    RegisterAnimBlock("ped");
}

void CAnimManager::ReadAnimAssociationDefinitions()
{
    bool loadingAnims = false;
    char* pLine;
    s_native fid;
    char name[32];
    char file[32];
    char type[32];
    int32 numAnims;
    CAnimManager::AnimAssocDefinition* pDef;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\ANIMGRP.DAT"), "rb");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!loadingAnims)
        {
            sscanf(pLine, "%31s %31s %31s %d", name, file, type, &numAnims);
            pDef = AddAnimAssocDefinition(name, file, 7, numAnims, aStdAnimDescs);
            loadingAnims = true;
        }
        else
        {
            if (sscanf(pLine, "%31s", name) == 1)
            {
                if (!strcmp(name, "end"))
                    loadingAnims = false;
                else
                    AddAnimToAssocDefinition(pDef, name);
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

void InitModelIndices()
{
    MI_TRAFFICLIGHTS = -1;
    MI_TRAFFICLIGHTS_VERTICAL = -1;
    MI_TRAFFICLIGHTS_MIAMI = -1;
    MI_TRAFFICLIGHTS_VEGAS = -1;
    MI_TRAFFICLIGHTS_TWOVERTICAL = -1;
    miLamppost1 = -1;
    miLamppost2 = -1;
    miLamppost3 = -1;
    miDoublestreetlight1 = -1;
    miStreetlamp1 = -1;
    miStreetlamp2 = -1;
    miDocCraneCab0 = -1;
    miDocCraneCab01 = -1;
    miDocCraneCab02 = -1;
    miDocCraneCab03 = -1;
    miBoatcraneleg0 = -1;
    miLODnetopa0 = -1;
    MI_PARKINGMETER = -1;
    miParkingmeterG = -1;
    miMallFans = -1;
    miHtlFanRotateNt = -1;
    miHtlFanRotateDy = -1;
    miHotroomfan = -1;
    MI_PHONEBOOTH1 = -1;
    miWastebin = -1;
    miBin1 = -1;
    miPostbox1 = -1;
    miNewsstand1 = -1;
    miTrafficcone = -1;
    miDump1 = -1;
    MI_ROADWORKBARRIER1 = -1;
    MI_ROADBLOCKFUCKEDCAR1 = -1;
    MI_ROADBLOCKFUCKEDCAR2 = -1;
    miBussign1 = -1;
    miNoparkingsign = -1;
    miPhonesign = -1;
    miFireHydrant = -1;
    MI_COLLECTABLE1 = -1;
    MI_MONEY = -1;
    MI_CARMINE = -1;
    MI_NAUTICALMINE = -1;
    MI_TELLY = -1;
    MI_BRIEFCASE = -1;
    MI_GLASS1 = -1;
    MI_GLASS8 = -1;
    MI_EXPLODINGBARREL = -1;
    MI_PICKUP_ADRENALINE = -1;
    MI_PICKUP_BODYARMOUR = -1;
    MI_PICKUP_INFO = -1;
    MI_PICKUP_HEALTH = -1;
    MI_PICKUP_PROPERTY = -1;
    MI_PICKUP_PROPERTY_FORSALE = -1;
    MI_PICKUP_BONUS = -1;
    MI_PICKUP_BRIBE = -1;
    MI_PICKUP_KILLFRENZY = -1;
    MI_PICKUP_CAMERA = -1;
    miGunPara = -1;
    MI_PICKUP_REVENUE = -1;
    MI_PICKUP_SAVEGAME = -1;
    MI_PICKUP_CLOTHES = -1;
    MI_PICKUP_2P_KILLFRENZY = -1;
    mi2player = -1;
    miBollardlight = -1;
    miParaPack = -1;
    MI_OYSTER = -1;
    MI_HORSESHOE = -1;
    miLamppost1_1 = -1;
    miMlamppost = -1;
    miRoadworkbarrier = -1;
    miLittlehaPolice = -1;
    miTelgrphpole02 = -1;
    miTrafficlight1_0 = -1;
    MI_PARKBENCH = -1;
    miOdLightbeam = -1;
    miApRadar101 = -1;
    miRcbomb = -1;
    MI_BEACHBALL = -1;
    miSandcastle1 = -1;
    miSandcastle2 = -1;
    MI_JELLYFISH = -1;
    MI_JELLYFISH01 = -1;
    miFish1single = -1;
    miFish1s = -1;
    miFish2single = -1;
    miFish2s = -1;
    miFish3single = -1;
    miFish3s = -1;
    miTurtle = -1;
    miDolphin = -1;
    miShark = -1;
    miSubmarine = -1;
    MI_ESCALATORSTEP = -1;
    MI_ESCALATORSTEP8 = -1;
    miLoungeWoodUp = -1;
    miLoungeTowelUp = -1;
    miLoungeWoodDn = -1;
    miLotion = -1;
    MI_BEACHTOWEL01 = -1;
    miBeachtowel02 = -1;
    miBeachtowel03 = -1;
    MI_BEACHTOWEL04 = -1;
    miBlimpNight = -1;
    miBlimpDay = -1;
    miYtMainBody = -1;
    miYtMainBody2 = -1;
    MI_TRAFFICLIGHTS_3 = -1;
    MI_TRAFFICLIGHTS_4 = -1;
    MI_TRAFFICLIGHTS_5 = -1;
    MI_TRAFFICLIGHTS_GAY = -1;
    miImySmashWall = -1;
    MI_HYDRAULICS = -1;
    MI_STEREO_UPGRADE = -1;
    miBballCol = -1;
    MI_POOL_CUE_BALL = -1;
    miPunchbagnu = -1;
    miImyBbox = -1;
}

void CStreaming::ReadIniFile()
{
    char* pLine;
    char* pToken1;
    char* pToken2;
    bool memFound = false;

    s_native fid = CFileMgr::OpenFile(CModData::GetPath("stream.ini"), "r");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        pToken1 = strtok(pLine, " ,\t");
        pToken2 = strtok(NULL, " ,\t");
        if (!CGeneral::faststricmp(pToken1, "memory") && !memFound)
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
        }
        else if (!CGeneral::faststricmp(pToken1, "devkit_memory"))
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
            memFound = true;
        }
        else if (!CGeneral::faststricmp(pToken1, "vehicles"))
        {
            desiredNumVehiclesLoaded = atoi(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightchangerate"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightingbasecap"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_lightingbasemult"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = atof(pToken2);
        }
        else if (!CGeneral::faststricmp(pToken1, "pe_bRadiosity"))
        {
            CPostEffects::m_bRadiosity = atoi(pToken2) != 0;
        }
        else if (!CGeneral::faststricmp(pToken1, "def_brightness_pal"))
        {
            FrontEndMenuManager.m_field3c = atoi(pToken2);
        }
    }

    CFileMgr::CloseFile(fid);
}

void CWeaponInfo::Initialise()
{
    for (int32 i = 0; i < NUM_WEAPON_INFOS; i++)
    {
        aWeaponInfo[i].m_eFireType = FIRETYPE_MELEE;
        aWeaponInfo[i].m_fTargetRange = 0.0f;
        aWeaponInfo[i].m_fWeaponRange = 0.0f;
        aWeaponInfo[i].m_modelId = -1;
        aWeaponInfo[i].m_modelId2 = -1;
        aWeaponInfo[i].m_nWeaponSlot = -1;
        aWeaponInfo[i].m_animGroup = ANIM_STD_PED;
        aWeaponInfo[i].m_nAmmo = 0;
        aWeaponInfo[i].m_nDamage = 0;
        aWeaponInfo[i].m_vecFireOffset = CVector(0.0f, 0.0f, 0.0f);
        aWeaponInfo[i].m_SkillLevel = WEAPONSKILL_STD;
        aWeaponInfo[i].m_nReqStatLevel = 0;
        aWeaponInfo[i].m_fAccuracy = 1.0f;
        aWeaponInfo[i].m_fMoveSpeed = 1.0f;
        aWeaponInfo[i].m_animLoopStart = 0.0f;
        aWeaponInfo[i].m_animLoopEnd = 0.0f;
        aWeaponInfo[i].m_animFireTime = 0.0f;
        aWeaponInfo[i].m_anim2LoopStart = 0.0f;
        aWeaponInfo[i].m_anim2LoopEnd = 0.0f;
        aWeaponInfo[i].m_anim2FireTime = 0.0f;
        aWeaponInfo[i].m_animBreakoutTime = 0.0f;
        aWeaponInfo[i].m_fSpeed = 0.0f;
        aWeaponInfo[i].m_fRadius = 0.0f;
        aWeaponInfo[i].m_fLifeSpan = 0.0f;
        aWeaponInfo[i].m_fSpread = 0.0f;
        aWeaponInfo[i].m_nAimOffsetIndex = 0;
        aWeaponInfo[i].m_nFlags = 0;
        aWeaponInfo[i].m_defaultCombo = MCOMBO_UNARMED_1;
    }

    for (int32 i = 0; i < NUM_WEAPON_AIM_OFFSETS; i++)
    {
        ms_aWeaponAimOffsets[i].fAimFromX = 0.0f;
        ms_aWeaponAimOffsets[i].fAimFromZ = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimX = 0.0f;
        ms_aWeaponAimOffsets[i].fDuckAimZ = 0.0f;
        ms_aWeaponAimOffsets[i].nReloadSampleA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleB = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedA = 0;
        ms_aWeaponAimOffsets[i].nReloadSampleCrouchedB = 0;
    }

    LoadWeaponData();
}

void CWeaponInfo::LoadWeaponData()
{
    eWeaponType WeaponType;
    int16 WeaponTypeSlot;
    char* pLine;
    bool bAssocWeaponModel = false;
    char aIdent[8];
    char aWeaponName[32], aFireType[32];
    float fRange1, fRange2;
    int32 nModelId, nModelId2;
    int32 nRSampleA, nRSampleB;
    int32 nRSampleCrouchedA, nRSampleCrouchedB;
    int32 nSlot;
    char aComboName[32];
    int32 nNumCombos;
    char aAnimGroupName[32];
    int32 nAmmo, nDamage;
    CVector vecFireOffset;
    int32 nSkillLevel, nReqStatLevel;
    float fSkillAccuracy, fSkillMoveSpeed;
    int32 nLoopStart, nLoopEnd, nFireTime;
    int32 nLoopStart2, nLoopEnd2, nFireTime2;
    int32 nBreakTime;
    int32 nFlags;
    float fSpeed, fRadius, fLifeSpan, fSpread;

    s_native fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\WEAPON.DAT"), "rb");

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        aWeaponName[0] = '\0';
        aFireType[0] = '\0';
        aComboName[0] = '\0';
        aAnimGroupName[0] = '\0';

        if (*pLine == '\xa3')
        {
            sscanf(pLine, "%7s %31s %31s %f %f %d %d %d %31s %d %x %31s", aIdent, aWeaponName, aFireType, &fRange1, &fRange2, &nModelId, &nModelId2, &nSlot, aComboName,
                   &nNumCombos, &nFlags, aAnimGroupName);

            WeaponType = FindWeaponType(aWeaponName);

            aWeaponInfo[WeaponType].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponType].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponType].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponType].m_modelId = nModelId;
            aWeaponInfo[WeaponType].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponType].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponType].m_defaultCombo = CTaskSimpleFight::GetComboType(aComboName);

            aWeaponInfo[WeaponType].m_nFlags = nFlags;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponType].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }
            bAssocWeaponModel = true;
        }
        else if (*pLine == '$')
        {
            fSpeed = fRadius = fLifeSpan = fSpread = 0.0f;

            sscanf(pLine, "%7s %31s %31s %f %f %d %d %d %31s %d %d %f %f %f %d %d %f %f %d %d %d %d %d %d %d %x %f %f %f %f", aIdent, aWeaponName, aFireType, &fRange1, &fRange2,
                   &nModelId, &nModelId2, &nSlot, aAnimGroupName, &nAmmo, &nDamage, &vecFireOffset.x, &vecFireOffset.y, &vecFireOffset.z, &nSkillLevel, &nReqStatLevel,
                   &fSkillAccuracy, &fSkillMoveSpeed, &nLoopStart, &nLoopEnd, &nFireTime, &nLoopStart2, &nLoopEnd2, &nFireTime2, &nBreakTime, &nFlags, &fSpeed, &fRadius,
                   &fLifeSpan, &fSpread);

            WeaponType = FindWeaponType(aWeaponName);
            if (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_TEC9)
            {
                if (nSkillLevel == WEAPONSKILL_POOR)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL;
                else if (nSkillLevel == WEAPONSKILL_STD)
                    WeaponTypeSlot = WeaponType;
                else if (nSkillLevel == WEAPONSKILL_PRO)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + NUM_WEAPON_TYPES_WITH_SKILL;
                else if (nSkillLevel == WEAPONSKILL_SPECIAL)
                    WeaponTypeSlot = WeaponType + WEAPONTYPE_LAST_WEAPONTYPE - WEAPONTYPE_PISTOL + 2 * NUM_WEAPON_TYPES_WITH_SKILL;
            }
            else
            {
                WeaponTypeSlot = WeaponType;
                nSkillLevel = WEAPONSKILL_STD;
            }

            aWeaponInfo[WeaponTypeSlot].m_eFireType = FindWeaponFireType(aFireType);
            aWeaponInfo[WeaponTypeSlot].m_fTargetRange = fRange1;
            aWeaponInfo[WeaponTypeSlot].m_fWeaponRange = fRange2;
            aWeaponInfo[WeaponTypeSlot].m_modelId = nModelId;
            aWeaponInfo[WeaponTypeSlot].m_modelId2 = nModelId2;
            aWeaponInfo[WeaponTypeSlot].m_nWeaponSlot = nSlot;

            aWeaponInfo[WeaponTypeSlot].m_nAmmo = nAmmo;
            aWeaponInfo[WeaponTypeSlot].m_nDamage = nDamage;
            aWeaponInfo[WeaponTypeSlot].m_vecFireOffset = vecFireOffset;
            aWeaponInfo[WeaponTypeSlot].m_SkillLevel = (eWeaponSkill)nSkillLevel;
            aWeaponInfo[WeaponTypeSlot].m_nReqStatLevel = nReqStatLevel;
            aWeaponInfo[WeaponTypeSlot].m_fAccuracy = fSkillAccuracy;
            aWeaponInfo[WeaponTypeSlot].m_fMoveSpeed = fSkillMoveSpeed;
            aWeaponInfo[WeaponTypeSlot].m_animLoopStart = nLoopStart * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = nLoopEnd * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_animFireTime = nFireTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart = nLoopStart2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = nLoopEnd2 * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_anim2FireTime = nFireTime2 * (1.0f / 30.0f);

            aWeaponInfo[WeaponTypeSlot].m_animBreakoutTime = nBreakTime * (1.0f / 30.0f);
            aWeaponInfo[WeaponTypeSlot].m_nFlags = nFlags;

            aWeaponInfo[WeaponTypeSlot].m_fSpeed = fSpeed;
            aWeaponInfo[WeaponTypeSlot].m_fRadius = fRadius;
            aWeaponInfo[WeaponTypeSlot].m_fLifeSpan = fLifeSpan;
            aWeaponInfo[WeaponTypeSlot].m_fSpread = fSpread;

            if (strncmp(aAnimGroupName, "null", 4))
            {
                for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                {
                    if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                    {
                        aWeaponInfo[WeaponTypeSlot].m_animGroup = (AssocGroupId)i;
                        break;
                    }
                }
            }

            if (aWeaponInfo[WeaponTypeSlot].m_animGroup >= ANIM_ATTACK_PYTHON && aWeaponInfo[WeaponTypeSlot].m_animGroup <= ANIM_ATTACK_SPRAYCAN)
                aWeaponInfo[WeaponTypeSlot].m_nAimOffsetIndex = aWeaponInfo[WeaponTypeSlot].m_animGroup - ANIM_ATTACK_PYTHON;

            // a weapon's model takes the entry of the standard skill
            if (nSkillLevel == WEAPONSKILL_STD && WeaponType != WEAPONTYPE_DETONATOR)
            {
                bAssocWeaponModel = true;
            }
            else
            {
                bAssocWeaponModel = false;
            }

            // the loops' lengths, snapped to whole frames of BASE_FRAME and then shortened a little
            float BASE_FRAME = 0.02f;
            float fLoopLength = aWeaponInfo[WeaponTypeSlot].m_animLoopEnd - aWeaponInfo[WeaponTypeSlot].m_animLoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_animLoopEnd = aWeaponInfo[WeaponTypeSlot].m_animLoopStart + fLoopLength;

            fLoopLength = aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd - aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart;
            fLoopLength = CMaths::Floor(fLoopLength / BASE_FRAME + 0.1f) * BASE_FRAME;
            fLoopLength -= 0.006f;
            aWeaponInfo[WeaponTypeSlot].m_anim2LoopEnd = aWeaponInfo[WeaponTypeSlot].m_anim2LoopStart + fLoopLength;
        }
        else if (*pLine == '%')
        {
            sscanf(pLine, "%7s %31s %f %f %f %f %d %d %d %d", aIdent, aAnimGroupName, &vecFireOffset.x, &vecFireOffset.z, &fRange1, &fRange2, &nRSampleA, &nRSampleB,
                   &nRSampleCrouchedA, &nRSampleCrouchedB);
            int32 nFindAnimGroup;
            for (nFindAnimGroup = 0; nFindAnimGroup < CAnimManager::GetNumAnimAssocDefinitions(); nFindAnimGroup++)
            {
                if (!strcmp(aAnimGroupName, CAnimManager::GetAnimGroupName((AssocGroupId)nFindAnimGroup)))
                    break;
            }
            nFindAnimGroup -= ANIM_ATTACK_PYTHON;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromX = vecFireOffset.x;
            ms_aWeaponAimOffsets[nFindAnimGroup].fAimFromZ = vecFireOffset.z;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimX = fRange1;
            ms_aWeaponAimOffsets[nFindAnimGroup].fDuckAimZ = fRange2;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleA = nRSampleA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleB = nRSampleB;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedA = nRSampleCrouchedA;
            ms_aWeaponAimOffsets[nFindAnimGroup].nReloadSampleCrouchedB = nRSampleCrouchedB;
        }
        else
        {
            sscanf(pLine, "%31s", aWeaponName);
            if (!strncmp(aWeaponName, "ENDWEAPONDATA", 13))
                break;
        }

        if (bAssocWeaponModel && nModelId > 0)
        {
            CWeaponModelInfo* pModelInfo = (CWeaponModelInfo*)CModelInfo::GetModelInfo(nModelId);
            pModelInfo->SetWeaponInfo(WeaponType);
        }
        bAssocWeaponModel = false;
    }

    CFileMgr::CloseFile(fid);
}

eFireType CWeaponInfo::FindWeaponFireType(const char* pString)
{
    if (!strcmp(pString, "MELEE"))
        return FIRETYPE_MELEE;
    else if (!strcmp(pString, "INSTANT_HIT"))
        return FIRETYPE_INSTANT_HIT;
    else if (!strcmp(pString, "PROJECTILE"))
        return FIRETYPE_PROJECTILE;
    else if (!strcmp(pString, "AREA_EFFECT"))
        return FIRETYPE_AREA_EFFECT;
    else if (!strcmp(pString, "CAMERA"))
        return FIRETYPE_CAMERA;
    else if (!strcmp(pString, "USE"))
        return FIRETYPE_USE;

    return FIRETYPE_INSTANT_HIT;
}

void CTaskSimpleFight::LoadMeleeData()
{
    for (int32 i = 0; i < MCOMBO_NUM - MCOMBO_UNARMED_1; i++)
    {
        m_aComboData[i].nAnimGroup = ANIM_MELEE_UNARMED_1;
        m_aComboData[i].fGroupRange = 1.5f;
        for (int32 j = 0; j < 5; j++)
        {
            m_aComboData[i].aFireTime[j] = 100.0f;
            m_aComboData[i].aComboTime[j] = 100.0f;
            m_aComboData[i].aRadius[j] = 1.0f;
            m_aComboData[i].aHitLevel[j] = MHIT_LEVEL_NUM;
            m_aComboData[i].aDamage[j] = 0;

            m_aComboData[i].aHitSound[j] = 0;
            m_aComboData[i].aAltHitSound[j] = 0;
        }
        m_aComboData[i].aGroundLoopStart = 0.0f;
        m_aComboData[i].aBlockLoopStart = 100.0f;
        m_aComboData[i].aBlockLoopEnd = 100.0f;
        m_aComboData[i].nFlags = 0;
    }

    for (int32 i = 0; i < 7; i++)
    {
        m_aHitOffset[i] = CVector(0.0f, 0.75f, 0.0f);
    }

    uint8 lineNo = 0;

    char aDataType[32], aTempName[32];
    float fRange;
    float fHitTime, fChainTime, fRadius;
    int32 nDamage, nFlags;
    int32 nHitSound, nAltHitSound;
    float fGroundLoop;
    CVector vecHitLevel;

    s_native fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\melee.dat"), "rb");
    char* pLine;

    int32 nCurrentCombo = 0;
    int32 nCurrentLine = 0;
    int32 nCurrentAttack = 0;
    bool bReadingCombo = false;
    bool bReadingLevels = false;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!strncmp(pLine, "END_MELEE_DATA", 14))
            break;

        if (bReadingCombo || bReadingLevels)
        {
            if (!strncmp(pLine, "END_COMBO", 9))
            {
                if (bReadingCombo)
                    nCurrentCombo++;
                nCurrentLine = 0;
                bReadingCombo = false;
                bReadingLevels = false;
            }
            else if (bReadingLevels)
            {
                sscanf(pLine, "%31s %f %f %f", aDataType, &vecHitLevel.x, &vecHitLevel.y, &vecHitLevel.z);
                m_aHitOffset[nCurrentLine] = vecHitLevel;
                nCurrentLine++;
            }
            else
            {
                nCurrentLine++;
                switch (nCurrentLine)
                {
                    case 1:
                        sscanf(pLine, "%31s %31s", aDataType, aTempName);
                        for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                        {
                            if (!strcmp(aTempName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                            {
                                m_aComboData[nCurrentCombo].nAnimGroup = (AssocGroupId)i;
                                break;
                            }
                        }
                        break;
                    case 2:
                        sscanf(pLine, "%31s %f", aDataType, &fRange);
                        m_aComboData[nCurrentCombo].fGroupRange = fRange;
                        break;
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                        fGroundLoop = 0.0f;
                        sscanf(pLine, "%31s %f %f %f %31s %d %d %d %f", aDataType, &fHitTime, &fChainTime, &fRadius, aTempName, &nDamage, &nHitSound, &nAltHitSound, &fGroundLoop);
                        switch (nCurrentLine)
                        {
                            case 3:
                                nCurrentAttack = 0;
                                break;
                            case 4:
                                nCurrentAttack = 1;
                                break;
                            case 5:
                                nCurrentAttack = 2;
                                break;
                            case 6:
                                nCurrentAttack = 3;
                                break;
                            case 7:
                                nCurrentAttack = 4;
                                break;
                        }

                        m_aComboData[nCurrentCombo].aFireTime[nCurrentAttack] = fHitTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aComboTime[nCurrentAttack] = fChainTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aRadius[nCurrentAttack] = fRadius;
                        m_aComboData[nCurrentCombo].aHitLevel[nCurrentAttack] = GetHitLevel(aTempName);
                        m_aComboData[nCurrentCombo].aDamage[nCurrentAttack] = nDamage;
                        m_aComboData[nCurrentCombo].aHitSound[nCurrentAttack] = GetHitSound(nHitSound);
                        m_aComboData[nCurrentCombo].aAltHitSound[nCurrentAttack] = GetHitSound(nAltHitSound);

                        if (fGroundLoop > 0.0f)
                        {
                            m_aComboData[nCurrentCombo].aGroundLoopStart = fGroundLoop * (1.0f / 30.0f);
                        }
                        break;
                    case 8:
                        sscanf(pLine, "%31s %f %f", aDataType, &fHitTime, &fChainTime);
                        m_aComboData[nCurrentCombo].aBlockLoopStart = fHitTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aBlockLoopEnd = fChainTime * (1.0f / 30.0f);
                        break;
                    case 9:
                        sscanf(pLine, "%31s %x", aDataType, &nFlags);
                        m_aComboData[nCurrentCombo].nFlags = nFlags;
                        break;
                }
            }
        }
        else
        {
            if (!strncmp(pLine, "START_COMBO", 11))
                bReadingCombo = true;
            else if (!strncmp(pLine, "START_LEVELS", 12))
                bReadingLevels = true;
        }

        lineNo++;
    }

    CFileMgr::CloseFile(fid);
}

uint8 CTaskSimpleFight::GetHitLevel(const char* pString)
{
    if (pString[0] == 'H')
        return MHIT_LEVEL_HIGH;
    else if (pString[0] == 'L')
        return MHIT_LEVEL_LOW;
    else if (pString[0] == 'G')
        return MHIT_LEVEL_GROUND;
    else if (pString[0] == 'B')
        return MHIT_LEVEL_BEHIND;
    // the original's HL, LL and GL never matched (multi-character constants), so no move has the long levels: kept,
    // they'd give those moves more reach than other sa-mp clients

    return MHIT_LEVEL_NUM;
}

int16 CTaskSimpleFight::GetHitSound(const int32 nHitSound)
{
    tAudioEvent AudioEvent;
    switch (nHitSound)
    {
        case 1:
            AudioEvent = AUDIO_EVENT_PED_HIT_HIGH;
            break;
        case 2:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
            break;
        case 3:
            AudioEvent = AUDIO_EVENT_PED_HIT_GROUND;
            break;
        case 4:
            AudioEvent = AUDIO_EVENT_PED_HIT_GROUND_KICK;
            break;
        case 5:
            AudioEvent = AUDIO_EVENT_PED_HIT_HIGH_UNARMED;
            break;
        case 6:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW_UNARMED;
            break;
        case 7:
            AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH;
            break;
        case 8:
            AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_KICK;
            break;
        default:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
            break;
    }

    return AudioEvent;
}
