#include "Game.h"

#include "../Animation/AnimManager.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AudioZones.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Collision/TempColModels.h"
#include "../Core/CdStream.h"
#include "../Core/Exceptions.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Templates/QuadTree.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h" // sa-mp
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/IK/BoneNode.h"
#include "../Peds/IK/IKChain.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Respawn.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskJumpFall.h"
#include "../Plugins/PluginManager.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Font.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Pipes/PC_GrassRenderer.h"
#include "../Renderer/RwStuff/Lights.h"
#include "../Renderer/RwStuff/RwCam.h"
#include "../Renderer/RwStuff/Setup.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/Sprite2d.h"
#include "../Renderer/World/Clouds.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/Skidmarks.h"
#include "../Renderer/World/Effects/SpecialFX.h"
#include "../Renderer/World/Effects/WaterCannon.h"
#include "../Renderer/World/Occlusion.h"
#include "../Renderer/World/PostEffects.h"
#include "../Renderer/World/RealTimeShadow.h"
#include "../Renderer/World/Shadows.h"
#include "../Renderer/World/StencilShadows.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Scripts/Native/CarMod.h"
#include "../Scripts/Native/World.h"
#include "../Scripts/Script.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "Birds.h"
#include "Camera/Camera.h"
#include "Entity/Placeable.h"
#include "EntryExits.h"
#include "Fire.h"
#include "Fluff.h"
#include "Garages.h"
#include "Glass.h"
#include "Interiors/InteriorManager.h"
#include "Objects/BreakObject.h"
#include "PathFind.h"
#include "Pickups.h"
#include "Plants/PC_PlantsMgr.h"
#include "Pools.h"
#include "References.h"
#include "Ropes.h"
#include "Streaming/FileLoader.h"
#include "Streaming/Streaming.h"
#include "Water/WaterCreatures.h"
#include "Water/WaterLevel.h"
#include "Weather/Clock.h"
#include "Weather/TimeCycle.h"
#include "Weather/Weather.h"
#include "Weather/WindModifiers.h"
#include "World.h"
#include "ZoneCull.h"
#include "Zones.h"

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
    CdStream::Init(GAME_NUM_CD_STREAM_CHANNELS);
    CPad::Initialise();
    return true;
}

void CGame::ShutdownRenderWare()
{
    m_pWorkingMatrix1->destroy();
    m_pWorkingMatrix2->destroy();

    CHud::Shutdown();
    CFont::Shutdown();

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
    CdStream::Shutdown();
}

bool CGame::Initialise(const char* pDatFile)
{
    CLog::Print("* init: pools, streaming, models");
    if (!Init1())
        CLog::Print("! init: Init1 failed");

    CLog::Print("* init: loading DEFAULT.DAT");
    CFileLoader::LoadLevel("DATA\\DEFAULT.DAT");
    CLog::Print("* init: loading %s", pDatFile);
    CFileLoader::LoadLevel(pDatFile);

    CLog::Print("* init: world");
    if (!Init2())
        CLog::Print("! init: Init2 failed");

    CCarMod::Shutdown();

    InitUnknownRenderingSubsystem();

    CScriptWorld::Init();

    TheCamera.Process();

    CLog::Print("* init: streaming the world");
    Init3();

    return true;
}

void CGame::Process()
{
    ZoneScopedN("CGame::Process");
    CPad::UpdatePads();

    CStreaming::Update();
    CPed::ProcessPendingAnimations();

    // the plugins' spot: pads read, world not processed yet
    CPluginManager::Process();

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

        OnscreenTimer.Process();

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

        CRespawn::Update();

        CCoronas::DoSunAndMoon();
        CCoronas::Update();

        CShadows::UpdatePermanentShadows();

        CPlantMgr::Update(TheCamera.GetPosition());

        CCustomBuildingRenderer::Update(CClock::GetMinutesSinceMidnight());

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

    CdStream::RemoveImages();
    return true;
}

extern bool gPlayerPedVisible;

static void ValidateVersion()
{
    char buffer[128];
    const char* pGta3 = "grandtheftauto3";
    FILE* id = CFileMgr::OpenFile("models\\coll\\peds.col", "rb");
    int32 i = 0;

    if (id)
    {
        CFileMgr::Seek(id, 100, 0);

        while (i < 128)
        {
            CFileMgr::Read(id, &buffer[i], 1);
            buffer[i] -= 23;
            if (buffer[i] == 0)
                break;
            i++;
            CFileMgr::Seek(id, 99, 1);
        }

        if (strncmp(buffer, pGta3, 15) == 0)
        {
            CFileMgr::CloseFile(id);
            return;
        }
    }

    // fix: the original stopped in an endless loop
    FatalError("models\\coll\\peds.col is missing or wrong");
}

bool CGame::InitialiseRenderWare()
{
    rw::BBox bbox;

    ValidateVersion();
    CTxdStore::Initialise([](int32 txd) { CStreaming::RemoveModel(txd + RESOURCE_ID_TXD); });
    CVisibilityPlugins::Initialise();

    Scene.camera = CameraCreate(RsGlobal.screenWidth, RsGlobal.screenHeight, TRUE);
    if (Scene.camera == NULL)
    {
        CLog::Print("! renderware: the main camera couldn't be created");
        return false;
    }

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
        CLog::Print("! renderware: the world couldn't be created");
        CameraDestroy(Scene.camera);
        Scene.camera = NULL;
        return false;
    }

    Scene.world->addCamera(Scene.camera);

    LightsCreate(Scene.world);

    CSprite::SetViewMatrix(&TheCamera.GetViewMatrix());
    CHud::InitialiseFont();
    CHud::Initialise();

    CPostEffects::Initialise();

    m_pWorkingMatrix1 = rw::Matrix::create();
    m_pWorkingMatrix2 = rw::Matrix::create();

    // gl3 loses no device, so the original's d3d9 restore callback (which reinits the real time shadows,
    // the mirrors and sa-mp's device objects) has nothing to chain to

    return true;
}

static bool HasNoExtraPasses(rw::Atomic* pAtomic)
{
    return (CVisibilityPlugins::GetAtomicId(pAtomic) & (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES)) != 0;
}

bool CGame::InitialiseEssentialsAfterRW()
{
    TheText.Load();

    if (!CCarFXRenderer::Initialise(HasNoExtraPasses))
    {
        CLog::Print("! init: CCarFXRenderer failed");
        return false;
    }
    if (!CGrassRenderer::Initialise())
    {
        CLog::Print("! init: CGrassRenderer failed");
        return false;
    }
    if (!CCustomBuildingRenderer::Initialise())
    {
        CLog::Print("! init: CCustomBuildingRenderer failed");
        return false;
    }

    CTimer::Initialise();
    return true;
}

bool CGame::Init1()
{
    CMaths::InitMathsTables();

    CPools::Initialise();

    CPlaceable::InitMatrixArray();

    currArea = AREA_MAIN_MAP;

    gameTxdSlot = CTxdStore::AddTxdSlot("generic");
    CTxdStore::Create(gameTxdSlot);
    CTxdStore::AddRef(gameTxdSlot);

    int32 txdSlot;
    txdSlot = CTxdStore::AddTxdSlot("particle");
    CTxdStore::LoadTxd(txdSlot, "MODELS\\PARTICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    CTxdStore::SetCurrentTxd(gameTxdSlot);

    CQuadTreeNode::InitPool();

    if (!CPlantMgr::Initialise())
    {
        CLog::Print("! init: CPlantMgr failed");
        return false;
    }

    if (!CCustomRoadsignMgr::Initialise())
    {
        CLog::Print("! init: CCustomRoadsignMgr failed");
        return false;
    }

    CReferences::Init();

    CWeather::Init();
    CCullZones::Init();
    COcclusion::Init();
    CCollision::Init();
    CBirds::Init();
    CEntryExitManager::Init();
    CTheZones::Init();
    OnscreenTimer.Init();
    CMessages::Init();

    CMessages::ClearAllMessagesDisplayedByGame(false);

    CWorld::Initialise();

    CAnimManager::Initialise();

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
    {
        CLog::Print("! init: audio engine failed");
        return false;
    }
    if (!g_breakMan.Init())
    {
        CLog::Print("! init: break manager failed");
        return false;
    }
    if (!g_boneNodeMan.Init())
    {
        CLog::Print("! init: bone node manager failed");
        return false;
    }
    // returns true only when the ik chain manager fails to initialise
    if (!g_ikChainMan.Init())
    {
        CLog::Print("! init: ik chain manager failed");
        return true;
    }

    return false;
}

bool CGame::Init2()
{
    CEntryExitManager::PostEntryExitsCreation();

    for (int32 C = 0; C < WORLD_MAX_PLAYERS; C++)
    {
        CWorld::Players[C].Clear();
    }

    CClothes::Init();
    CWaterLevel::WaterLevelInitialise();

    CDraw::SetFOV(INITIAL_FOV);
    CDraw::SetLODDistance(INITIAL_LOD_DISTANCE);

    if (!CCustomCarPlateMgr::Initialise())
    {
        CLog::Print("! init: CCustomCarPlateMgr failed");
        return false;
    }

    CStreaming::LoadInitialPeds();
    CStreaming::LoadAllRequestedModels(false);

    CAnimManager::LoadAnimFiles();

    CStreaming::LoadInitialWeapons();
    CStreaming::LoadAllRequestedModels(false);

    CPed::Initialise();

    CRadar::Initialise();
    CRadar::LoadTextures();

    CWeapon::InitialiseWeapons();

    CWorld::PlayerInFocus = 0;
    CCoronas::Init();
    CShadows::Init();

    CWeaponEffects::Init();
    CSkidmarks::Init();

    CGlass::Init();
    CGarages::Init_AfterRestart();

    CRadar::ms_bPlayerIsOffTheMap = false;
    CScriptWorld::SetStuntBonusEnabled(true);
    CTheScripts::Init();

    CClock::Initialise(CLOCK_DEFAULT_MS_PER_GAME_MINUTE);
    CHeli::InitHelis();

    CMovingThings::Init();

    CStats::Init();

    CClouds::Init();
    CSpecialFX::Init();

    CRopes::Init();
    CWaterCannons::Init();

    return true;
}

bool CGame::Init3()
{
    CPad::GetPad(0)->Clear(true, true);
    CPad::GetPad(1)->Clear(true, true);

    g_interiorMan.Init();

    g_waterCreatureMan.Init();

    g_realTimeShadowMan.Init();

    return true;
}
