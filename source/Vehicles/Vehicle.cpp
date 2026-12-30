#include "Vehicle.h"

#include "../Animation/AnimBlendNode.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/VehiclePool.h"
#include "../Peds/Clothes/Clothes.h"
#include "../Peds/Events/Events.h"
#include "../Peds/IK/IKChain.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Renderer/Pipes/CarFXRenderer.h"
#include "../Renderer/Pipes/CustomCarEnvMapPipeline.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Ropes.h"
#include "../World/Scene/Coronas.h"
#include "../World/Scene/CustomCarPlateMgr.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/FxManager.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/FxUtils.h"
#include "../World/Scene/Effects/Skidmarks.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "Automobile.h"
#include "Bike.h"
#include "Boat.h"
#include "Floater.h"
#include "Heli.h"
#include "Planes.h"
#include "Trailer.h"
#include "Train.h"
#include "VehicleAnimGroupData.h"

#include <tracy/Tracy.hpp>

#include <new>

static const float VEHICLE_BILLS_EXTENSION_LIMIT = 1.0f;
static const float PLANE_STALL_ANGLE = 20.0f * PI / 180.0f;
static const float ROTOR_TURN_SPEED = 0.2f;
static const float ROTOR_DISGUARD_MULT = 0.3f;
static const float ROTOR_COL_ELASTICITY = 1.0f;
static const float ROTOR_COL_TURNMULT = -0.0005f;
static const float ROTOR_DEFAULT_DAMAGE = 100.0f;
static const float ROTOR_AUDIO_IMPACT_MAG = 0.15f;
static const float ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET = 4.0f;
static const float SEAPLANE_UDOWN_MULT = 0.03f;
static const float SEAPLANE_H_BUOY_LIMIT = 0.4f;
static const float SEAPLANE_H_ANGLE_LIMIT = -0.5f;
static const float SEAPLANE_H_SPEED_LIMIT = -0.15f;
static const float SEAPLANE_H_TURN_MULT = -0.00017f;
static const float SEAPLANE_H_FWD_MULT = -0.5f;
static const float SEAPLANE_ENDO_TIME = 300.0f;
static const float BOAT_COLLISION_TURFORCEMULT = 0.4f;
static const float fSeaPlaneWaterResistance = 30.0f;
static const float BOAT_SPLASH_FORCE_MULT = 0.075f;
static const float BOAT_SPLASH_FORCE_CAP = 1.0f;
static const float SEAPLANE_SPLASH_FORCE_MULT = 3.0f;
static const float SEAPLANE_SPLASH_FORCE_CAP = 0.5f;
static const float TOW_TRAILER_MAX_POS_DIFF = 1.0f;
static const float TOW_TRAILER_APPLY_DIST_TO_VEL = 0.3f;
static const float TOW_TRACTOR_APPLY_VEL_RATIO = 0.5f;
static const float TOW_TRACTOR_APPLY_DIST_TO_VEL = 0.1f;
static const float s_HunterAutoAimAngle = 25.0f;
static const float s_SeaSparrowAutoAimAngle = 10.0f;
static const float s_MustangAutoAimAngle = 15.0f;
static const float s_HarrierAutoAimAngle = 15.0f;
static const float s_TornadoAutoAimAngle = 15.0f;
static const float s_MaverickAutoAimAngle = 15.0f;
static const float s_PoliceMaverickAutoAimAngle = 15.0f;
static const float s_CargoBobAutoAimAngle = 15.0f;
static const float s_RcTigerAutoAimAngle = 20.0f;
static const float s_RcBaronAutoAimAngle = 30.0f;
static const float HEADLIGHT_ZR350_ANGLE = 40.0f * PI / 180.0f;
static const float HEADLIGHT_ZR350_RATE = 0.01f;

CColModel CVehicle::m_aSpecialColModel[NUM_SPECIAL_COL_MODELS];
static const CVector s_TornadoGunPos(0.0f, 0.0f, 0.0f);
static const CVector s_SeaSparrowOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_TornadoOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_RCBaronOrdnancePos(0.0f, 0.0f, 0.0f);
static uint32 ROTOR_LAST_COL_TIME;
bool CVehicle::s_bPlaneGunsEjectShellCasings;
bool CVehicle::ms_forceVehicleLightsOff;
CVehicle* CVehicle::m_aSpecialColVehicle[NUM_SPECIAL_COL_MODELS];
int CVehicle::m_nLastControlInput;
bool CVehicle::m_bEnableMouseFlying;
bool CVehicle::m_bEnableMouseSteering;
tHydraulicData CVehicle::m_aSpecialHydraulicData[NUM_SPECIAL_COL_MODELS];
static rw::Clump* gpClumpToAddTo;

float CVehicle::ms_fRailTrackResistance = 0.003f;

static const float fBurstTyreMod = 0.13f;
static const float fBurstSpeedMax = 0.3f;
static const float WS_TRAC_FRAC_LIMIT = 0.3f;
static const float WS_ALREADY_SPINNING_LOSS = 0.2f;

static const float fBurstBikeTyreMod = 0.05f;
static const float fBurstBikeSpeedMax = 0.12f;
static const float fTweakBikeWheelTurnForce = 2.0f;

static const float AUTOGYRO_ROTORSPIN_MULT = 0.006f;
static const float AUTOGYRO_ROTORSPIN_MULTLIMIT = 0.25f;
static const float AUTOGYRO_ROTORSPIN_DAMP = 0.997f;
static const float AUTOGYRO_ROTORLIFT_MULT = 4.5f;
static const float AUTOGYRO_ROTORLIFT_FALLOFF = 0.75f;
static const float AUTOGYRO_ROTORTILT_ANGLE = 0.25f;

static const float ROTOR_SEMI_THICKNESS = 0.05f;
static const int32 ROTOR_AUDIO_IMPACT_TIME_MIN = 150;
static const int32 ROTOR_AUDIO_IMPACT_TIME_MAX = 250;

AnimationId aDriveAnimIdsLow[4] = {ANIM_STD_CAR_SIT_LO, ANIM_STD_CAR_DRIVE_LEFT_LO, ANIM_STD_CAR_DRIVE_RIGHT_LO, ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsBoat[4] = {ANIM_STD_BOAT_DRIVE, ANIM_STD_BOAT_DRIVE_LEFT, ANIM_STD_BOAT_DRIVE_RIGHT, ANIM_STD_BOAT_LOOKBEHIND};
AnimationId aDriveAnimIdsBad[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD, ANIM_STD_CAR_DRIVE_RIGHT_BAD, ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsBadSlow[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD_SLOW, ANIM_STD_CAR_DRIVE_RIGHT_BAD_SLOW, ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsStd[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT, ANIM_STD_CAR_DRIVE_RIGHT, ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsStdSlow[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT_SLOW, ANIM_STD_CAR_DRIVE_RIGHT_SLOW, ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsPro[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO, ANIM_STD_CAR_DRIVE_RIGHT_PRO, ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsProSlow[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO_SLOW, ANIM_STD_CAR_DRIVE_RIGHT_PRO_SLOW, ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsTruck[4] = {ANIM_STD_CAR_SIT_TRUCK, ANIM_STD_CAR_DRIVE_LEFT_TRUCK, ANIM_STD_CAR_DRIVE_RIGHT_TRUCK, ANIM_STD_CAR_LOOKBEHIND_TRUCK};
AnimationId aDriveAnimIdsKart[4] = {ANIM_STD_CAR_SIT_KART, ANIM_STD_CAR_DRIVE_LEFT_KART, ANIM_STD_CAR_DRIVE_RIGHT_KART, ANIM_STD_CAR_LOOKBEHIND_KART};

bool IsVehiclePointerValid_NotInWorld(CVehicle* pVehicle);

static const CVector s_HunterGunPos(0.0f, 4.41f, -1.27f);
static const CVector s_MaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_PoliceMaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_SeaSparrowGunPos(-0.5f, 2.4f, -0.785f);
static const CVector s_CargoBobGunPos(0.0f, 6.87f, -1.65f);
static const CVector s_MustangGunPos1(2.19f, 1.5f, -0.58f);
static const CVector s_MustangGunOffset(0.2f, 0.0f, 0.0f);
static const CVector s_HarrierGunPos(1.48f, 0.44f, -0.52f);
static const CVector s_RCBaronGunPos(0.0f, 0.45f, 0.0f);

static const CVector s_HunterOrdnancePos(2.17f, 1.0f, -0.8f);
static const CVector s_MustangOrdnancePos(2.19f, 1.5f, -0.58f);
static const CVector s_HarrierOrdnancePos1(3.7f, 0.98f, -1.02f);
static const CVector s_HarrierOrdnancePos2(3.92f, 0.98f, -1.02f);

static CColModel TestBladeCol;
static CCollisionData TestBladeColData;
static CColSphere TestBladeColSphere;

// a random value from lo to hi in steps of 1/10000
#define RANDOM_IN_RANGE(lo, hi) (((rand() % 10000) * 0.0001f) * ((hi) - (lo)) + (lo))

CRideAnimData::CRideAnimData()
{
    m_animGroup = ANIM_STD_PED;
    m_fBarSteerAngle = 0.0f;
    m_fLeanAngle = 0.0f;
    m_fDesiredLeanAngle = 0.0f;
    m_fLeanFwd = 0.0f;
    m_fAnimLeanLeft = 0.0f;
    m_fAnimLeanFwd = 0.0f;
}

CRideAnimData::~CRideAnimData() {}

CVehicle::CVehicle(uint8 CreatedBy) : CPhysical()
{
    int32 i;

    fSteer = 0.0f;

    m_fSteerAngle = 0.0f;
    m_f2ndSteerAngle = 0.0f;

    m_nCurrentGear = 1;
    m_fGearChangeCount = 0.0f;
    m_fWheelSpinForAudio = 0.0f;

    SetTypeVehicle();
    m_nFlags.bHasPreRenderEffects = true;

    VehicleCreatedBy = CreatedBy;
    ForcedRandomSeed = 0;

    m_nVehicleFlags.bIsLawEnforcer = false;
    m_nVehicleFlags.bIsAmbulanceOnDuty = false;
    m_nVehicleFlags.bIsFireTruckOnDuty = false;
    m_nVehicleFlags.bIsLocked = false;
    m_nVehicleFlags.bEngineOn = true;
    m_nVehicleFlags.bIsHandbrakeOn = true;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bFreebies = true;
    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;
    m_nVehicleFlags.bComedyControls = false;
    m_nVehicleFlags.bCraneMessageDone = false;
    m_nVehicleFlags.bTakeLessDamage = false;
    m_nVehicleFlags.bIsDamaged = false;
    m_nVehicleFlags.bHasBeenOwnedByPlayer = false;
    m_nVehicleFlags.bFadeOut = false;
    m_nVehicleFlags.bIsBeingCarJacked = false;
    m_nVehicleFlags.bCreateRoadBlockPeds = false;
    m_nVehicleFlags.bCanBeDamaged = true;
    m_nVehicleFlags.bOccupantsHaveBeenGenerated = false;
    m_nVehicleFlags.bGunSwitchedOff = false;
    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bIsCarParkVehicle = false;
    m_nVehicleFlags.bHasAlreadyBeenRecorded = false;
    m_nVehicleFlags.bPartOfConvoy = false;
    m_nVehicleFlags.bHeliMinimumTilt = false;
    m_nVehicleFlags.bAudioChangingGear = false;
    m_nVehicleFlags.bIsDrowning = false;
    m_nVehicleFlags.bTyresDontBurst = false;
    m_nVehicleFlags.bCreatedAsPoliceVehicle = false;
    m_nVehicleFlags.bRestingOnPhysical = false;
    m_nVehicleFlags.bParking = false;
    m_nVehicleFlags.bCanPark = CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.0f ? 1 : 0;
    m_nVehicleFlags.bFireGun = false;
    m_nVehicleFlags.bDriverLastFrame = false;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;
    m_nVehicleFlags.bIsRCVehicle = false;
    m_nVehicleFlags.bAlwaysSkidMarks = false;
    m_nVehicleFlags.bEngineBroken = false;
    m_nVehicleFlags.bVehicleCanBeTargetted = false;
    m_nVehicleFlags.bPartOfAttackWave = false;
    m_nVehicleFlags.bWinchCanPickMeUp = true;
    m_nVehicleFlags.bImpounded = false;
    m_nVehicleFlags.bVehicleCanBeTargettedByHS = true;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nVehicleFlags.bHasGangLeaningOn = false;
    m_nVehicleFlags.bGangMembersForRoadBlock = false;
    m_nVehicleFlags.bDoesProvideCover = true;
    m_nVehicleFlags.bMadDriver = false;
    m_nVehicleFlags.bUpgradedStereo = false;
    m_nVehicleFlags.bConsideredByPlayer = true;
    m_nVehicleFlags.bPetrolTankIsWeakPoint = true;
    m_nVehicleFlags.bDisableParticles = false;
    m_nVehicleFlags.bHasBeenResprayed = false;
    m_nVehicleFlags.bUseCarCheats = false;
    m_nVehicleFlags.bDontSetColourWhenRemapping = false;

    m_nHealth = VEHICLE_HEALTH_FULL;
    pDriver = NULL;
    m_nNumPassengers = 0;
    m_nGettingInFlags = 0;
    m_nGettingOutFlags = 0;
    m_nMaxPassengers = MAX_PASSENGERS;
    for (i = 0; i < m_nMaxPassengers; i++)
        pPassengers[i] = NULL;

    DelayedExplosion = 0;
    pDelayedExplosionInflictor = NULL;
    PacMansCollected = 0;
    m_pFire = NULL;
    TimeOfLastShotFired = 0;
    GetOutOfCarTimer = 0;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_cHorn = 0;
    m_nHornDownTime = 0;
    m_nHornFrame = 0;
    m_bHornWasDown = false;

    m_GunsCycleIndex = 0;
    m_OrdnanceCycleIndex = 0;

    NumOilSpillsToDo = 0;

    m_pTowingVehicle = NULL;
    m_pVehicleBeingTowed = NULL;

    BombOnBoard = CARBOMB_NONE;
    pBombOwner = NULL;

    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;

    CarAlarmState = 0;

    m_eDoorLockState = CARLOCK_UNLOCKED;

    m_LastTimePrimaryFired = 0;
    m_LastTimeSecondaryFired = 0;

    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;

    SetUsesCollisionRecords(true);

    LastFrontHeight = LastRearHeight = 0.0f;

    m_nSpecialColModel = -1;

    m_nRainHitCount = 0;

    ComedyControlsState = 0;

    StoredCollPolys[0].bValidPolyStored = false;
    StoredCollPolys[1].bValidPolyStored = false;

    pHandling = NULL;
    hFlagsLocal = 0;

    m_newRemapTxdIndex = -1;
    m_remapTxdIndex = -1;
    m_pRemapTexture = NULL;

    m_fxSysEngOverheat = NULL;
    m_fxSysEngFire = NULL;
    m_fxSysHeliDust = NULL;

    pCustomPlateTexture = NULL;

    for (i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        m_upgrades[i] = -1;
    m_wheelScale = 1.0f;
    m_nNitroBoosts = 0;

    m_SelectedWeapon = SELECTEDWEAPON_NONE;

    WinchType = WINCHTYPE_NONE;

    SetBodyDirtLevel((float)(CGeneral::GetRandomNumber() % 15));

    SetCollisionLighting(COL_LIGHTING_DEFAULT);
}

CVehicle::~CVehicle()
{
    uint16 passenger_loop;

    CarAlarmState = 0;

    CVehicle::DeleteRwObject();

    CRadar::ClearBlipForEntity(BLIPTYPE_CAR, CPools::GetVehiclePool().GetIndex(this));

    if (pDriver)
    {
        pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (passenger_loop = 0; passenger_loop < m_nMaxPassengers; passenger_loop++)
    {
        if (pPassengers[passenger_loop])
        {
            pPassengers[passenger_loop]->FlagToDestroyWhenNextProcessed();
        }
    }

    if (m_pFire)
    {
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    if (m_nSpecialColModel > -1)
    {
        m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
        m_nSpecialColModel = -1;
    }

    if (m_fxSysEngOverheat)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngOverheat);
        m_fxSysEngOverheat = NULL;
    }

    if (m_fxSysEngFire)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngFire);
        m_fxSysEngFire = NULL;
    }

    if (m_fxSysHeliDust)
    {
        g_fxMan.DestroyFxSystem(m_fxSysHeliDust);
        m_fxSysHeliDust = NULL;
    }

    CustomCarPlate_TextureDestroy();

    int32 RopeIndex = CRopes::FindRope((uintptr_t)this + 29);
    if (RopeIndex >= 0)
    {
        CRopes::aRopes[RopeIndex].Remove();
    }
}

void CVehicle::Shutdown()
{
    int32 i;
    for (i = 0; i < NUM_SPECIAL_COL_MODELS; i++)
    {
        if (m_aSpecialColModel[i].GetCollisionData())
            m_aSpecialColModel[i].RemoveCollisionVolumes();
    }
}

void* CVehicle::operator new(size_t nSize)
{
    return CPools::GetVehiclePool().New();
}
void* CVehicle::operator new(size_t nSize, int32 index)
{
    return CPools::GetVehiclePool().New(index);
}

void CVehicle::operator delete(void* pVoid)
{
    CPools::GetVehiclePool().Delete((CVehicle*)pVoid);
}

void CVehicle::operator delete(void* pVoid, int32 index)
{
    CPools::GetVehiclePool().Delete((CVehicle*)pVoid);
}

void CVehicle::DeleteRwObject()
{
    SetRemapTexDictionary(-1);
    RemoveAllUpgrades();
    CEntity::DeleteRwObject();
}

int32 CVehicle::GetRemapIndex()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    for (int32 i = 0; i < pModelInfo->GetNumRemaps(); i++)
    {
        if (pModelInfo->GetRemapTxdIndex(i) == m_remapTxdIndex)
            return i;
    }

    return -1;
}

void CVehicle::SetRemapTexDictionary(int32 index)
{
    if (index != m_remapTxdIndex)
    {
        if (index == -1)
        {
            m_pRemapTexture = NULL;
            CTxdStore::RemoveRef(m_remapTxdIndex);
            m_remapTxdIndex = index;
        }
        m_newRemapTxdIndex = index;
    }
}

void CVehicle::SetRemap(int32 index)
{
    int32 txdName;

    if (index == -1)
        SetRemapTexDictionary(-1);
    else
    {
        txdName = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetRemapTxdIndex(index);
        SetRemapTexDictionary(txdName);
    }
}

void CVehicle::SetCollisionLighting(uint8 light)
{
    for (int32 i = 0; i < 4; i++)
        m_storedCollisionLighting[i] = light;
}

void CVehicle::CalculateLightingFromCollision()
{
    float lighting = 0.0f;
    float wheelLighting;
    for (int32 i = 0; i < 4; i++)
    {
        wheelLighting = CColTriangle::CalculateLighting(m_storedCollisionLighting[i], 0.5f);
        lighting += wheelLighting;
    }
    m_lightingFromCollision = lighting * 0.25f;
}

void CVehicle::PreRender()
{
    ZoneScopedN("CVehicle::PreRender");
    if (m_baseVehicleType != VEHICLE_TYPE_TRAIN)
    {
        ZoneScopedN("veh lighting from col");
        CalculateLightingFromCollision();
    }

    {
        ZoneScopedN("veh prerender occupants");
        PreRenderDriverAndPassengers();
    }

    CBaseModelInfo* pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pBaseModel->GetNum2dEffects() != 0)
    {
        ZoneScopedN("veh 2dfx lights");
        ProcessLightsForEntity();
    }

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    float envMapCoeff = GetLightingFromCol(false) * 0.4f;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    pModelInfo->SetEnvMapCoeff(envMapCoeff);
}

void CVehicle::UpdateRemapTexture()
{
    if (m_newRemapTxdIndex >= 0)
    {
        if (CStreaming::HasModelLoaded(m_newRemapTxdIndex + RESOURCE_ID_TXD))
        {
            if (m_pRemapTexture)
            {
                m_pRemapTexture = NULL;
                CTxdStore::RemoveRef(m_remapTxdIndex);
            }
            m_remapTxdIndex = m_newRemapTxdIndex;
            m_newRemapTxdIndex = -1;
            CTxdStore::AddRef(m_remapTxdIndex);
            m_pRemapTexture = GetFirstTexture(CTxdStore::GetTxd(m_remapTxdIndex));
            if (!m_nVehicleFlags.bDontSetColourWhenRemapping)
                m_colour1 = 1;
        }
        else
            CStreaming::RequestModel(m_newRemapTxdIndex + RESOURCE_ID_TXD, STRFLAG_FORCE_LOAD);
    }
    else
    {
        m_nVehicleFlags.bDontSetColourWhenRemapping = false;
    }
}

void CVehicle::SetupRender()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);

    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    // silentpatch: bikes have plates too
    if (pCustomPlateTexture)
        CVehicleModelInfo::SetPlateTextures(pCustomPlateTexture, CCustomCarPlateMgr::GetPlatebackTexture(m_nPlateDesign));

    // a worker's was updated before (CRenderer::PrepareParts)
    if (!rw::vk::inPart())
        UpdateRemapTexture();

    pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);
    CVehicleModelInfo::SetupLightFlags(this);
    CVehicleModelInfo::SetRemapTexture(m_pRemapTexture);
    pModelInfo->SetEditableMaterials();
}

void CVehicle::ResetAfterRender()
{
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);

    CVehicleModelInfo::ResetEditableMaterials();
    CCustomCarEnvMapPipeline::SetDirtLevel(0);
}

void CVehicle::Render()
{
    CVehicleModelInfo::SetDirtTexture(CCarFXRenderer::GetDirtTexture(GetBodyDirtLevelUInt8()));
    CCustomCarEnvMapPipeline::SetDirtLevel(GetBodyDirtLevelUInt8() & 0xf);
    CEntity::Render();
}

void CVehicle::SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol)
{
    if (pPhysical->GetIsTypePed() && ((CPed*)pPhysical)->m_nPedFlags.bKnockedOffBike && ((CPed*)pPhysical)->m_pMyVehicle == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER && pPhysical->DoesNotCollideWithFlyers())
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical)
    {
        bSkipCol = true;
    }
    else if (pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_nPhysicalFlags.bInfiniteMass && pPhysical->m_nPhysicalFlags.bInfiniteMass)
    {
        bSkipTestEntirely = true;
    }
    else if (GetIsStuck() && pPhysical->GetIsTypeVehicle() && pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics || pPhysical->m_nPhysicalFlags.bHangingPhysics || pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject* pObject = (CObject*)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipTestEntirely = true;
            pObject->m_pNOCollisionVehicle = this;
        }
        else if (pObject->GetModelIndex() >= MODELID_CAR_DOOR && pObject->GetModelIndex() <= MODELID_BODYPART_2)
        {
            bSkipTestEntirely = true;
        }
        else if (pObject->ObjectCreatedBy == TEMP_OBJECT || pObject->m_nObjectFlags.bHasExploded || !pObject->GetIsStatic())
        {
            if (GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_FORKLIFT)
            {
                if (GetIsStuck() || pObject->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (pObject->m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY && GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            {
                CColModel& objCol = pObject->GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f && objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = pObject->GetMatrix() * vecCentre;
                    if (GetPosition().z > vecCentre.z)
                        bSkipCol = true;
                    else
                    {
                        matInv = Invert(GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                            bSkipCol = true;
                    }
                }
            }
        }

        if (!bSkipCol && !bSkipTestEntirely && !bForceSoftCol && pObject->GetIsStuck())
            bForceBuildingCol = true;
    }
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCTIGER || pPhysical->GetModelIndex() == MODEL_RCCAM ||
             ((GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCTIGER || GetModelIndex() == MODEL_RCCAM) &&
              (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed())))
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical == m_pTowingVehicle || pPhysical == m_pVehicleBeingTowed)
    {
        m_nPhysicalFlags.bSkipLineCol = true;
        bForceSoftCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }
}

uint8 CVehicle::SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    if (m_nPhysicalFlags.bInfiniteMass)
        return nNumChecks;

    float fStepDistSqr;
    if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= 0.4f * 0.4f)
    {
        float fStepDist = CMaths::Sqrt(fStepDistSqr);
        if (TreatAsPlayerForCollisions())
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                nNumChecks = CMaths::Ceil(fStepDist / 0.15f);
            else
                nNumChecks = CMaths::Ceil(fStepDist / 0.2f);
        }
        else if (fStepDistSqr > 2.0f * 0.4f * 0.4f)
            nNumChecks = CMaths::Ceil(fStepDist / 0.3f);
        else
            nNumChecks = CMaths::Ceil(fStepDist / 0.4f);

        {
            CColModel& CarCol = GetColModel();
            float fDivisor = CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetForward())) / (CarCol.GetBoundBoxMax().y - CarCol.GetBoundBoxMin().y);
            fDivisor = MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetRight())) / (CarCol.GetBoundBoxMax().x - CarCol.GetBoundBoxMin().x));
            fDivisor = MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetUp())) / (CarCol.GetBoundBoxMax().z - CarCol.GetBoundBoxMin().z));

            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDivisor *= 1.5f;

            if (fDivisor < 1.0f)
                bDoPreCheckAtFullSpeed = true;
            else if (fDivisor < 2.0f)
                bDoPreCheckAtHalfSpeed = true;
        }
    }
    return nNumChecks;
}

eVehicleAppearance CVehicle::GetVehicleAppearance() const
{
    switch (pHandling->mFlags & (MF_IS_BIKE | MF_IS_HELI | MF_IS_PLANE | MF_IS_BOAT))
    {
        case 0:
            return APR_CAR;
        case MF_IS_BIKE:
            return APR_BIKE;
        case MF_IS_HELI:
            return APR_HELI;
        case MF_IS_PLANE:
            return APR_PLANE;
        case MF_IS_BOAT:
            return APR_BOAT;
    }
    return APR_UNKNOWN;
}

void CVehicle::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(index);

    CustomCarPlate_TextureCreate(pModelInfo);
    CVehicleModelInfo::GetComponentsUsed(m_comp1, m_comp2);

    m_nMaxPassengers = CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(index);

    switch (GetModelIndex())
    {
        case MODEL_RCBANDIT:
        case MODEL_RCBARON:
        case MODEL_RCRAIDER:
        case MODEL_RCGOBLIN:
        case MODEL_RCTIGER:
            m_nVehicleFlags.bIsRCVehicle = true;
            break;
        default:
            m_nVehicleFlags.bIsRCVehicle = false;
            break;
    }

    switch (GetModelIndex())
    {
        case MODEL_RUSTLER:
        case MODEL_STUNT:
            m_SelectedWeapon = SELECTEDWEAPON_GUNS;
            break;
        case MODEL_BEAGLE:
            m_SelectedWeapon = SELECTEDWEAPON_BOMBS;
            break;
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
            break;
    }
}

bool CVehicle::CustomCarPlate_TextureCreate(CVehicleModelInfo* pModelInfo)
{
    pCustomPlateTexture = NULL;
    m_nPlateDesign = CVehicleModelInfo::GetMapRegionPlateDesign();
    if (!pModelInfo->CustomCarPlatingAvailable())
        return false;

    // silentpatch: a plate of its own, every car of a model without a script's text shared the model's
    char plateText[CARPLATE_NUM_CHARS + 1];
    if (const char* pPlateText = pModelInfo->GetCustomCarPlateText())
        strncpy(plateText, pPlateText, CARPLATE_NUM_CHARS);
    else
        CCustomCarPlateMgr::GeneratePlateText(plateText, CARPLATE_NUM_CHARS);
    plateText[CARPLATE_NUM_CHARS] = '\0';

    // the script's design, else the region's but now and then another region's car
    if (pModelInfo->GetCustomCarPlateDesign() != CARPLATE_DESIGN_DEFAULT)
        m_nPlateDesign = pModelInfo->GetCustomCarPlateDesign();
    else if (!IsLawEnforcementVehicle() && CGeneral::GetRandomNumberInRange(0, 20) == 0)
        m_nPlateDesign = CGeneral::GetRandomNumberInRange(0, CARPLATEMGR_PLATEDESIGN_NUM);

    // a server's vehicle has sa-mp's default plate until SetVehicleNumberPlate
    pCustomPlateTexture = pNetGame ? CCustomCarPlateMgr::CreatePlateTexture("") : CCustomCarPlateMgr::CreatePlateTexture(plateText, m_nPlateDesign);
    pModelInfo->SetCustomCarPlateText(NULL);
    pModelInfo->SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);
    return true;
}

void CVehicle::CustomCarPlate_TextureDestroy()
{
    if (pCustomPlateTexture)
    {
        pCustomPlateTexture->destroy();
        pCustomPlateTexture = NULL;
    }
}

// sa-mp: every vehicle is a mission one (CreateCarForScript) or a permanent train, neither ever deletable
bool CVehicle::CanBeDeleted() const
{
    return false;
}

float CVehicle::ProcessWheelRotation(tWheelState WheelState, const CVector& vecForward, const CVector& WheelSpeed, float fRadius)
{
    float WheelPitchIncrement;

    switch (WheelState)
    {
        case WS_SPINNING:
            WheelPitchIncrement = -1.1f;
            break;
        case WS_LOCKED:
            WheelPitchIncrement = 0.0f;
            break;
        default:
            WheelPitchIncrement = -DotProduct(WheelSpeed, vecForward) / fRadius;
            break;
    }

    return WheelPitchIncrement;
}

void CVehicle::ProcessWheel(CVector& vecForward, CVector& vecRight, CVector& vecSpeed, CVector& vecOffset, int32 nNoOfContactWheels, float fDriveAcceleration,
                            float fDriveDeceleration, float fAdhesiveLimit, char WheelNum, float* pWheelPitchIncrement, tWheelState* pWheelState, uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    if (bBraking)
        bDriving = false;
    else
        bDriving = fDriveAcceleration != 0.0f;

    fAdhesiveLimit *= CTimer::GetTimeStep();

    if (*pWheelState != WS_ROLLING)
    {
        bAlreadySkidding = true;
        fAdhesiveLimit *= pHandling->fTractionLoss;
        if (*pWheelState == WS_SPINNING && GetStatus() == STATUS_PLAYER)
        {
            fAdhesiveLimit *= (1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS);
        }
    }

    *pWheelState = WS_ROLLING;

    float fSpeedAlongRight = DotProduct(vecSpeed, vecRight);
    if (fSpeedAlongRight != 0.0f)
    {
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstSpeedMax) * CGeneral::GetRandomNumberInRange(fBurstTyreMod * -1.0f, fBurstTyreMod);
    }

    // a stop speed cancels the slip in one frame, but the limit has the time step in it, so a high fps
    // frame would judge a wheel skidding that a 30 fps frame keeps rolling: judged on the stop speeds as a 30 fps frame
    // has them (the slip parts by the frame's share, the drive and limits as they are)
    float fJudgedAlongForward = 0.0f;
    float fJudgedAlongRight = fStopSpeedAlongRight * CTimer::GetTimeStepRatio30();

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
        fJudgedAlongForward = fStopSpeedAlongForward;
        fJudgedAlongRight = CMaths::Clamp(fJudgedAlongRight, -fAdhesiveLimit, fAdhesiveLimit);
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels;

        if (!bBraking && CMaths::Abs(GetGasPedal()) < 0.01f)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
                fDriveDeceleration = 0.0f;
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.1f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
            // the rolling friction is per frame with no time step in it; per second as at 30 fps
            fDriveDeceleration *= CTimer::GetTimeStepRatio30();
        }

        fJudgedAlongForward = fStopSpeedAlongForward * CTimer::GetTimeStepRatio30();
        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
            fJudgedAlongForward = CMaths::Clamp(fJudgedAlongForward, -fDriveDeceleration, fDriveDeceleration);
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fJudgedAlongRight) + CMaths::Sqr(fJudgedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            float fSpinupLimit = WS_TRAC_FRAC_LIMIT;
            if (fSpeedAlongForward > 0.15f && (WheelNum == FRONT_LEFT_WHEEL || WheelNum == FRONT_RIGHT_WHEEL))
                fSpinupLimit *= 2.0f;

            if (bDriving && CMaths::Abs(fStopSpeedAlongForward) > fAdhesiveLimit * fSpinupLimit)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;
        else if (*pWheelState == WS_SPINNING && GetStatus() == STATUS_PLAYER)
            fPercentageUsed *= 1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward = fJudgedAlongForward * fMagnitude;
        fStopSpeedAlongRight = fJudgedAlongRight * fMagnitude;
    }
    else
    {
        // a rolling wheel cancels its slip at up to the frame's limit, as much per second as at 30 fps
        float fStopSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);
        if (fStopSqr > fAdhesiveLimitSqr)
        {
            float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fStopSqr);
            fStopSpeedAlongForward *= fMagnitude;
            fStopSpeedAlongRight *= fMagnitude;
        }
    }

    if (fStopSpeedAlongForward != 0.0f || fStopSpeedAlongRight != 0.0f)
    {
        CVector vecStopSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecRotSpeed = vecStopSpeed;
        bool bUseAltRotSpeed = false;

        if (pHandling->fSuspensionAntiDive > 0.0f)
        {
            if (bBraking)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * pHandling->fSuspensionAntiDive);
            }
            else if (bDriving)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * (pHandling->fSuspensionAntiDive * 0.5f));
            }
        }

        CVector vecNormalisedSpeed = vecStopSpeed;
        CVector vecNormalisedRotSpeed = vecRotSpeed;

        float fSpeedAlongNormal = vecStopSpeed.Magnitude();
        float fRotSpeedAlongNormal = fSpeedAlongNormal;
        if (bUseAltRotSpeed)
            fRotSpeedAlongNormal = vecRotSpeed.Magnitude();

        if (fSpeedAlongNormal <= 0.0f)
            vecNormalisedSpeed.x = 1.0f;
        else
            vecNormalisedSpeed = vecNormalisedSpeed / fSpeedAlongNormal;

        if (!bUseAltRotSpeed)
            vecNormalisedRotSpeed = vecNormalisedSpeed;
        else if (fRotSpeedAlongNormal <= 0.0f)
            vecNormalisedRotSpeed.x = 1.0f;
        else
            vecNormalisedRotSpeed = vecNormalisedRotSpeed / fRotSpeedAlongNormal;

        float fMass = m_fMass;
        float fMassRot = 1.0f / (1.0f / m_fMass + CrossProduct(vecOffset, vecNormalisedRotSpeed).MagnitudeSqr() / m_fTurnMass);

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fRotSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedRotSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);
        ApplyTurnForce(vecForceRot, vecOffset);
    }
}

void CVehicle::ProcessBikeWheel(CVector& vecForward, CVector& vecRight, CVector& vecSpeed, CVector& vecOffset, int32 nNoOfContactWheels, float fDriveAcceleration,
                                float fDriveDeceleration, float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum, float* pWheelPitchIncrement, tWheelState* pWheelState,
                                eBikeWheelSpecial WheelSp, uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    static bool bReversing = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    if (bBraking)
    {
        bDriving = false;
        bReversing = false;
    }
    else
    {
        bDriving = fDriveAcceleration != 0.0f;
        bReversing = fDriveAcceleration < 0.0f;
    }

    if (*pWheelState != WS_ROLLING)
        bAlreadySkidding = true;

    *pWheelState = WS_ROLLING;

    fAdhesiveLimit *= CTimer::GetTimeStep();
    if (bAlreadySkidding)
        fAdhesiveLimit *= pHandling->fTractionLoss;

    float fSpeedAlongRight;
    if (WheelSp == BIKE_WHEEL_F_SLIP || WheelSp == BIKE_WHEEL_R_SLIP)
        fSpeedAlongRight = 0.0f;
    else
        fSpeedAlongRight = DotProduct(vecSpeed, vecRight);

    if (fSpeedAlongRight != 0.0f)
    {
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstBikeSpeedMax) * CGeneral::GetRandomNumberInRange(fBurstBikeTyreMod * -1.0f, fBurstBikeTyreMod);
    }

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels;

        if (!bBraking && ABS(GetGasPedal()) < 0.01f)
        {
            if (GetVehicleType() == VEHICLE_TYPE_BMX)
            {
                if (fStopSpeedAlongForward > -0.05f && fStopSpeedAlongForward < 0.05f)
                    fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.5f / (pHandling->fMass + 200.0f);
            }
            else if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
            // the rolling friction is per frame with no time step in it; per second as at 30 fps
            fDriveDeceleration *= CTimer::GetTimeStepRatio30();
        }

        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            if (bDriving && fSpeedAlongForward < 0.1f)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward *= fMagnitude;
        fStopSpeedAlongRight *= fMagnitude;

        if (fSideAdhesiveMult < 1.0f)
            fStopSpeedAlongRight *= fSideAdhesiveMult;
    }
    else if (fSideAdhesiveMult < 1.0f)
    {
        if (!bAlreadySkidding)
            fSideAdhesiveMult *= pHandling->fTractionLoss;

        if (fMagnitudeSqr > fAdhesiveLimitSqr * fSideAdhesiveMult * fSideAdhesiveMult)
        {
            float fMagnitude = fAdhesiveLimit * fSideAdhesiveMult / CMaths::Sqrt(fMagnitudeSqr);
            fStopSpeedAlongRight *= fMagnitude;
        }
    }

    if (fStopSpeedAlongForward != 0.0f || fStopSpeedAlongRight != 0.0f)
    {
        CVector vecStopSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecNormalisedSpeed = vecStopSpeed;
        vecNormalisedSpeed.Normalise();

        float fSpeedAlongNormal = vecStopSpeed.Magnitude();

        float fMass = m_fMass;
        float fMassRot = 1.0f / (1.0f / m_fMass + (CrossProduct(vecOffset, vecNormalisedSpeed).MagnitudeSqr() / m_fTurnMass));

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);

        float fRightForce = DotProduct(vecForceRot, GetMatrix().GetRight());
        float fRightOffset = DotProduct(GetMatrix().GetRight(), vecOffset);
        float fForwardOffset = DotProduct(vecOffset, GetMatrix().GetForward());

        if (WheelNum != 1 || (!bBraking && !bReversing))
            ApplyTurnForce(fTweakBikeWheelTurnForce * (vecForceRot - fRightForce * GetMatrix().GetRight()), vecOffset - fRightOffset * GetMatrix().GetRight());

        ApplyTurnForce(fRightForce * GetMatrix().GetRight(), fForwardOffset * GetMatrix().GetForward());
    }
}

uint32 CVehicle::FindTyreNearestPoint(float PointX, float PointY)
{
    uint32 ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
    CVector Diff;
    float DotFront, DotRight;
    Diff.x = PointX - GetPosition().x;
    Diff.y = PointY - GetPosition().y;
    Diff.z = 0.0f;

    DotFront = DotProduct(Diff, GetMatrix().GetForward());
    DotRight = DotProduct(Diff, GetMatrix().GetRight());

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (DotFront > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_REARLEFTWHEEL;
    }
    else if (DotFront > 0.0f)
    {
        if (DotRight > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_FRONTRIGHTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
    }
    else
    {
        if (DotRight > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_REARRIGHTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_REARLEFTWHEEL;
    }
    return ReturnVal - COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
}

bool CVehicle::CanVehicleBeDamaged(CEntity* pInflictor, eWeaponType WeaponUsed, bool* pBeingShotAt)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return false;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer && pInflictor != FindPlayerPed() && pInflictor != FindPlayerVehicle())
        return false;

    if (FindPlayerPed() && pInflictor == FindPlayerPed() && FindPlayerPed()->m_pAttachToEntity == this)
        return false;

    *pBeingShotAt = false;
    if (!CanPhysicalBeDamaged(WeaponUsed, pBeingShotAt))
        return false;

    if (*pBeingShotAt && GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return false;

    return true;
}

void CVehicle::InflictDamage(CEntity* pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos)
{
    bool bBeingShotAt = false;
    float OldHealth;

    // sa-mp vehicle friendly fire
    if (CNetVehiclePool::BlockVehicleDamage(this, pInflictor))
        return;
    if (!CanVehicleBeDamaged(pInflictor, WeaponUsed, &bBeingShotAt))
        return;

    if (pInflictor && pInflictor->GetIsTypePed() && (GetBaseVehicleType() == VEHICLE_TYPE_CAR || GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
    {
        int32 nHitTyreChance = 0;
        switch (WeaponUsed)
        {
            case WEAPONTYPE_PISTOL:
            case WEAPONTYPE_PISTOL_SILENCED:
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_MICRO_UZI:
            case WEAPONTYPE_MP5:
            case WEAPONTYPE_TEC9:
            case WEAPONTYPE_UZI_DRIVEBY:
                nHitTyreChance = 5;
                break;
            case WEAPONTYPE_DESERT_EAGLE:
                nHitTyreChance = 64;
                break;
            case WEAPONTYPE_AK47:
            case WEAPONTYPE_M4:
                nHitTyreChance = 10;
                break;
        }

        if (((CPed*)pInflictor)->IsPlayer())
            nHitTyreChance = 0;

        if (((CPed*)pInflictor)->m_pMyVehicle && ((CPed*)pInflictor)->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (nHitTyreChance > 1)
                nHitTyreChance = 1;
        }
        else if (GetModelIndex() == MODEL_COPBIKE && pDriver && pDriver->GetPedType() == PEDTYPE_COP)
        {
            nHitTyreChance = 0;
        }

        if (nHitTyreChance != 0 && !m_nVehicleFlags.bTyresDontBurst && (CGeneral::GetRandomNumber() & 127) < nHitTyreChance)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, false);
            }
            else if (GetVehicleAppearance() == APR_CAR)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, true);
            }
        }
    }

    if (m_nVehicleFlags.bPetrolTankIsWeakPoint)
    {
        if (bBeingShotAt && pInflictor && pInflictor->GetIsTypePed() && ((CPed*)pInflictor)->IsPlayer())
        {
            CVector petrolCapPosL = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_PETROLCAP_POSN);

            if (petrolCapPosL != CVector(0.0f, 0.0f, 0.0f))
            {
                CVector petrolCapPosW;
                petrolCapPosW = GetMatrix() * petrolCapPosL;
                CVector diff;
                diff = Pos - petrolCapPosW;

                if (diff.Magnitude() < 0.25f)
                    damage = CMaths::Min(m_nHealth, 1100.0f);
            }
        }
    }

    if ((GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE) && !m_nVehicleFlags.bIsRCVehicle)
    {
        if (WeaponUsed != WEAPONTYPE_EXPLOSION && WeaponUsed != WEAPONTYPE_GRENADE && WeaponUsed != WEAPONTYPE_ROCKET && WeaponUsed != WEAPONTYPE_ROCKET_HS)
            damage *= 0.4f;
    }

    if (m_nHealth > 0.0f)
    {
        LastDamagedWeaponType = WeaponUsed;
        if (pInflictor)
        {
            pLastDamageEntity = pInflictor;
            REGISTER_REFERENCE(pInflictor, &pLastDamageEntity);
        }

        if (m_nHealth > damage)
        {
            OldHealth = m_nHealth;
            m_nHealth -= damage;

            if (OldHealth >= VEHICLE_HEALTH_ON_FIRE && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile*)this)->Damage.SetEngineStatus(225);
                    ((CAutomobile*)this)->pEntityThatSetUsOnFire = pInflictor;
                    if (pInflictor)
                        REGISTER_REFERENCE(pInflictor, &((CAutomobile*)this)->pEntityThatSetUsOnFire);
                }
            }
        }
        else
        {
            m_nHealth = 0.0f;

            if (WeaponUsed == WEAPONTYPE_EXPLOSION)
            {
                DelayedExplosion = 1000 + (CGeneral::GetRandomNumber() & 2047);
                pDelayedExplosionInflictor = pInflictor;
                if (pInflictor)
                    pInflictor->RegisterReference(&pDelayedExplosionInflictor);
            }
            else
            {
                BlowUpCar(pInflictor, false);
            }
        }
    }
}

void CVehicle::ProcessDelayedExplosion()
{
    if (DelayedExplosion)
    {
        uint32 TimeExpired = CTimer::GetTimeStep() * (1000.0f / 60.0f);
        // truncated each frame, the fuse runs slower at high fps and stops above about 600 fps: a 30 fps
        // frame's whole count, shared out over the frame's share of it with the fraction carried, as at 30 fps
        if (CTimer::GetTimeStep() < TIMER_STEP_AT_30FPS)
        {
            static uint32 nCarryFrame = 0;
            static uint32 nFrameTimeExpired = 0;
            static float fCarry = 0.0f;
            if (nCarryFrame != CTimer::m_FrameCounter)
            {
                nCarryFrame = CTimer::m_FrameCounter;
                fCarry += (uint32)(TIMER_STEP_AT_30FPS * (1000.0f / 60.0f)) * CTimer::GetTimeStepRatio30();
                nFrameTimeExpired = (uint32)fCarry;
                fCarry -= nFrameTimeExpired;
            }
            TimeExpired = nFrameTimeExpired;
        }

        if (DelayedExplosion <= TimeExpired)
        {
            DelayedExplosion = 0;
        }
        else
        {
            DelayedExplosion -= TimeExpired;
        }

        if (DelayedExplosion <= 0)
        {
            BlowUpCar(pDelayedExplosionInflictor, false);
        }
    }
}

bool CVehicle::AddPassenger(CPed* pPed)
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass, pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    for (int i = 0; i < m_nMaxPassengers; i++)
    {
        if (pPassengers[i] == NULL)
        {
            pPassengers[i] = pPed;
            REGISTER_REFERENCE(pPassengers[i], (CEntity**)&pPassengers[i]);
            m_nNumPassengers++;
            return true;
        }
    }
    return false;
}

bool CVehicle::AddPassenger(CPed* pPed, uint8 nSeat)
{
    if (m_nVehicleFlags.bIsBus)
        return AddPassenger(pPed);

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass, pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    if (nSeat < m_nMaxPassengers && pPassengers[nSeat] == NULL)
    {
        pPassengers[nSeat] = pPed;
        REGISTER_REFERENCE(pPassengers[nSeat], (CEntity**)&pPassengers[nSeat]);
        m_nNumPassengers++;
        return true;
    }
    return false;
}

void CVehicle::RemovePassenger(CPed* pPed)
{
    if (pPed == NULL)
        return;

    if (GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        for (int i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i] == pPed)
            {
                if (pPassengers[i])
                    pPassengers[i]->CleanUpOldReference((CEntity**)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
    else
    {
        for (int i = 0; i < m_nMaxPassengers; i++)
        {
            if (pPassengers[i] == pPed)
            {
                if (pPassengers[i])
                    pPassengers[i]->CleanUpOldReference((CEntity**)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
}

void CVehicle::SetDriver(CPed* pPed)
{
    CLEAR_REFERENCE(pDriver);
    pDriver = pPed;
    REGISTER_REFERENCE(pDriver, (CEntity**)&pDriver);

    // no freebies (cash, health, armour, weapons) for getting in
    if (m_nVehicleFlags.bFreebies && pPed == FindPlayerPed())
        m_nVehicleFlags.bFreebies = false;

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyMoveForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.02f * pPed->m_fMass, pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);
}

void CVehicle::RemoveDriver(bool bDontTurnOffEngine)
{
    // silentpatch: a driver leaving a wreck set it back to abandoned and it exploded again
    if (GetStatus() != STATUS_WRECKED)
        SetStatus(STATUS_ABANDONED);
    if (!bDontTurnOffEngine)
    {
        if (pDriver == NULL || !pDriver->IsPlayer())
            m_nVehicleFlags.bEngineOn = false;
    }

    if (pDriver == FindPlayerPed())
    {
        switch (GetModelIndex())
        {
            case MODEL_COPCARLA:
            case MODEL_COPCARSF:
            case MODEL_COPCARVG:
            case MODEL_COPCARRU:
                if (CStreaming::HasModelLoaded(MODEL_CHROMEGUN))
                {
                    if (m_nVehicleFlags.bFreebies)
                    {
                        if (((CPlayerPed*)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_SHOTGUN, true))
                            pDriver->GiveWeapon(WEAPONTYPE_SHOTGUN, 5, true);
                        else
                            pDriver->GrantAmmo(WEAPONTYPE_SHOTGUN, 5);
                        m_nVehicleFlags.bFreebies = false;
                    }
                    CStreaming::SetModelIsDeletable(MODEL_CHROMEGUN);
                }
                break;
            case MODEL_CADDY:
                if (CStreaming::HasModelLoaded(MODEL_GOLFCLUB))
                {
                    if (((CPlayerPed*)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_GOLFCLUB, true))
                        pDriver->GiveWeapon(WEAPONTYPE_GOLFCLUB, 1, true);
                    CStreaming::SetModelIsDeletable(MODEL_GOLFCLUB);
                }
                break;
        }
    }

    CLEAR_REFERENCE(pDriver);
    pDriver = NULL;
}

bool CVehicle::IsPassenger(const CPed* pPed) const
{
    int i;

    if (pPed == NULL)
        return false;

    for (i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] == pPed)
            return true;
    }
    return false;
}

bool CVehicle::IsPassenger(int iModelIndex) const
{
    int i;

    for (i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && (int32)pPassengers[i]->GetModelIndex() == iModelIndex)
            return true;
    }
    return false;
}

bool CVehicle::HasRemoteDriver() const
{
    return pDriver && pDriver->IsRemotePlayer();
}

// the pad its driver steers with: ours, a remote player's own one, or pad 0 with nobody or not a player in the seat
CPad* CVehicle::GetDriverPad()
{
    CPad* pPad = pDriver && pDriver->IsPlayer() ? ((CPlayerPed*)pDriver)->GetPadFromPlayer() : NULL;
    return pPad ? pPad : CPad::GetPad(0);
}

bool CVehicle::IsDriver(const CPed* pPed) const
{
    if (pPed == NULL)
        return false;
    return pPed == pDriver ? true : false;
}

bool CVehicle::IsDriver(int iModelIndex) const
{
    if (pDriver && (int32)pDriver->GetModelIndex() == iModelIndex)
        return true;
    return false;
}

void CVehicle::KillPedsInVehicle()
{
    if (pDriver)
    {
        CEventVehicleDied event(this);
        pDriver->GetPedIntelligence()->AddEvent(event, false);
    }

    for (int32 Pass = 0; Pass < m_nMaxPassengers; Pass++)
    {
        if (pPassengers[Pass])
        {
            CEventVehicleDied event(this);
            pPassengers[Pass]->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CVehicle::KillPedsGettingInVehicle()
{
    CPedPool& pool = CPools::GetPedPool();
    int i = pool.GetSize();

    while (i--)
    {
        CPed* pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (!pPed->m_nPedFlags.bInVehicle && !pPed->GetUsesCollision())
            {
                CVehicle* pVehicle = NULL;
                CTask* pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                if (pTask)
                {
                    CTaskComplexEnterCarAsDriver* pTaskEnterCar = (CTaskComplexEnterCarAsDriver*)pTask;
                    pVehicle = pTaskEnterCar->GetTargetVehicle();
                }
                else
                {
                    pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pTask)
                    {
                        CTaskComplexEnterCarAsPassenger* pTaskEnterCar = (CTaskComplexEnterCarAsPassenger*)pTask;
                        pVehicle = pTaskEnterCar->GetTargetVehicle();
                    }
                }

                if (pVehicle == this)
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pPed, 1000.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, false);
                    CEventDamage event(pPed, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
                    if (event.AffectsPed(pPed))
                        damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                    else
                        event.m_pedDamageResponse.SetDamageCalculated();
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                }
            }
        }
    }
}

bool CVehicle::UsesSiren() const
{
    switch (GetModelIndex())
    {
        case MODEL_FIRETRUK:
        case MODEL_AMBULAN:
        case MODEL_MRWHOOP:
            return true;
        case MODEL_RHINO:
            return false;
    }
    return IsLawEnforcementVehicle();
}

bool CVehicle::IsUpsideDown() const
{
    CVector vCarUp;

    vCarUp = GetMatrix().GetUp();
    if (vCarUp.z <= -0.9f)
        return true;
    return false;
}

bool CVehicle::IsOnItsSide() const
{
    CVector vCarUp;
    CVector vCarRight;

    vCarRight = m_pMat->GetRight();
    if (vCarRight.z >= 0.8f || vCarRight.z <= -0.8f)
        return true;
    return false;
}

bool CVehicle::CanPedOpenLocks(const CPed* pEnteringPed) const
{
    if (m_eDoorLockState == CARLOCK_LOCKED || m_eDoorLockState == CARLOCK_LOCKED_INITIALLY || m_eDoorLockState == CARLOCK_LOCKED_PLAYER_INSIDE ||
        m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return false;
    if (pEnteringPed->IsPlayer() && m_eDoorLockState == CARLOCK_LOCKOUT_PLAYER_ONLY)
        return false;
    return true;
}

bool CVehicle::CanDoorsBeDamaged() const
{
    if (m_eDoorLockState == CARLOCK_NONE || m_eDoorLockState == CARLOCK_UNLOCKED || m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return true;
    return false;
}

bool CVehicle::CanPedStepOutCar(bool bIgnoreSpeedCheck) const
{
    CVector vecCarUp = GetMatrix().GetUp();
    if (vecCarUp.z <= 0.1f && vecCarUp.z >= -0.1f)
    {
        if (CMaths::Abs(m_vecMoveSpeed.z) > 0.05f || m_vecMoveSpeed.Magnitude2D() > 0.01f || m_vecTurnSpeed.MagnitudeSqr() > 0.02f * 0.02f)
            return false;
        return true;
    }
    if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return true;
    if (!bIgnoreSpeedCheck && (m_vecMoveSpeed.Magnitude2D() > 0.01f || CMaths::Abs(m_vecMoveSpeed.z) > 0.05f))
        return false;
    if (m_vecTurnSpeed.MagnitudeSqr() > 0.02f * 0.02f)
        return false;
    return true;
}

bool CVehicle::CanPedJumpOutCar(CPed* pPed) const
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (pPassengers[0] && pPed != pPassengers[0])
            return false;

        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (!(fSpeedSqr < 0.07f))
            return true;
        return false;
    }
    else
    {
        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI ||
            (GetBaseVehicleType() == VEHICLE_TYPE_CAR && GetMatrix().GetUp().z < 0.3f && m_LastCollisionTime > CTimer::GetTimeInMilliseconds() - 1000))
        {
            if (fSpeedSqr < 0.1f)
            {
                if (!CanPedStepOutCar(false))
                {
                    // the braking while a ped waits to jump out is per frame, and the speed test has a
                    // frame's gravity in it: both as at 30 fps
                    ((CVehicle*)this)->m_vecTurnSpeed *= CMaths::Pow(0.9f, CTimer::GetTimeStepRatio30());
                    float fTempVelMagSqr = m_vecMoveSpeed.MagnitudeSqr();
                    if (0.01f * fTempVelMagSqr > PHYSICAL_GRAVITY * PHYSICAL_GRAVITY * TIMER_STEP_AT_30FPS * TIMER_STEP_AT_30FPS)
                    {
                        ((CVehicle*)this)->m_vecMoveSpeed *= CMaths::Pow(0.9f, CTimer::GetTimeStepRatio30());
                        return false;
                    }
                    float fTempVelMag = CMaths::Sqrt(fTempVelMagSqr);
                    ((CVehicle*)this)->m_vecMoveSpeed *= CMaths::Max(0.0f, 1.0f - 0.016f * CTimer::GetTimeStep() / fTempVelMag);
                }
                return false;
            }
            return true;
        }

        if (!(fSpeedSqr < 0.1f || fSpeedSqr > 0.5f))
            return true;
    }
    return false;
}

void CVehicle::ProcessCarAlarm()
{
    if (CarAlarmState == 0 || CarAlarmState == CAR_ALARM_FITTED)
        return;

    if (CarAlarmState < CTimer::GetTimeElapsedInMilliseconds())
    {
        CarAlarmState = 0;
        m_cHorn = 0;
    }
    else
        CarAlarmState -= CTimer::GetTimeElapsedInMilliseconds();
}

bool CVehicle::IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius)
{
    CVector Delta;
    float RelCoor;

    Delta.x = CenterX - GetPosition().x;
    Delta.y = CenterY - GetPosition().y;
    Delta.z = CenterZ - GetPosition().z;

    CColModel& colModel = GetColModel();

    RelCoor = DotProduct(Delta, GetMatrix().GetRight());
    if (RelCoor < colModel.GetBoundBoxMin().x - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.x + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetForward());
    if (RelCoor < colModel.GetBoundBoxMin().y - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.y + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetUp());
    if (RelCoor < colModel.GetBoundBoxMin().z - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.z + Radius)
        return false;

    return true;
}

void DestroyVehicleAndDriverAndPassengers(CVehicle* pVehicle)
{
    int32 Passenger;

    if (pVehicle->pDriver)
    {
        pVehicle->pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (Passenger = 0; Passenger < pVehicle->m_nMaxPassengers; Passenger++)
    {
        if (pVehicle->pPassengers[Passenger])
        {
            pVehicle->pPassengers[Passenger]->FlagToDestroyWhenNextProcessed();
        }
    }

    CWorld::Remove(pVehicle);
    delete pVehicle;
}

bool IsVehiclePointerValid(CVehicle* pVeh)
{
    if (!IsVehiclePointerValid_NotInWorld(pVeh))
        return false;
    return pVeh->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE || pVeh->m_listEntryInfo.GetHeadPtr() != NULL;
}

bool IsVehiclePointerValid_NotInWorld(CVehicle* pVeh)
{
    return CPools::GetVehiclePool().IsValidPtr(pVeh);
}

void CVehicle::ChangeLawEnforcerState(bool NewState)
{
    if (NewState)
    {
        if (!m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = true;
        }
    }
    else
    {
        if (m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = false;
        }
    }
}

bool CVehicle::IsLawEnforcementVehicle() const
{
    switch (GetModelIndex())
    {
        case MODEL_ENFORCER:
        case MODEL_PREDATOR:
        case MODEL_RHINO:
        case MODEL_BARRACKS:
        case MODEL_FBIRANCH:
        case MODEL_COPBIKE:
        case MODEL_FBITRUCK:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
        case MODEL_SWATVAN:
            return true;
        default:
            return false;
    }
}

void CVehicle::ExtinguishCarFire()
{
    if (GetStatus() != STATUS_WRECKED)
        m_nHealth = MAX(m_nHealth, VEHICLE_HEALTH_EXTINGUISHED);

    if (m_pFire)
    {
        m_pFire->m_bCreatedByScript = false;
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (((CAutomobile*)this)->Damage.GetEngineStatus() >= 225)
            ((CAutomobile*)this)->Damage.SetEngineStatus(215);
        ((CAutomobile*)this)->m_BlowUpTimer = 0.0f;
    }
}

bool CVehicle::CarHasRoof() const
{
    if (pHandling->mFlags & MF_CONVERTIBLE)
    {
        return m_comp1 == 0 || m_comp2 == 0;
    }
    return true;
}

float CVehicle::HeightAboveCeiling(float Height, eFlightModel nType)
{
    if (nType == FLIGHTMODEL_RCPLANE || nType == FLIGHTMODEL_RCHELI)
    {
        if (Height < 500.0f)
            return -1.0f;
        else if (Height < 950.0f)
            return Height - 500.0f;
        else if (Height < 1500.0f)
            return -1.0f;
        else
            return Height - 1000.0f + 500.0f;
    }
    else
    {
        if (Height < 800.0f)
            return -1.0f;
        return Height - 800.0f;
    }
}

void CVehicle::FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl, float fThrottleControl)
{
    if (pFlyingHandling == NULL || CTimer::GetTimeStep() <= 0.0f)
        return;

    CPad* pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
        pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

    CVector vecAirSpeed(0.0f, 0.0f, 0.0f);
    vecAirSpeed += m_vecMoveSpeed;

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    switch (nType)
    {
        case FLIGHTMODEL_DODO:
        {
            float fAngleOfAttack = (-1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight())) / vecAirSpeed.Magnitude();

            CVector vecRudderArm = GetMatrix().GetForward();
            float fRudderForceMag = DotProduct(vecRudderArm, vecAirSpeed);
            fRudderForceMag = vecAirSpeed.MagnitudeSqr() * fRudderForceMag * fRudderForceMag;
            CVector vecRudderForce = GetMatrix().GetRight();
            vecRudderForce *= (fAngleOfAttack * 0.003 + m_fSteerAngle * 0.001) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
            vecRudderArm *= -4.0f;
            ApplyTurnForce(vecRudderForce, vecRudderArm);

            vecRudderForce = GetMatrix().GetRight();
            vecRudderForce *= fAngleOfAttack * 0.2f * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
            ApplyMoveForce(vecRudderForce);
            ApplyTurnForce(vecRudderForce, 2.0f * GetMatrix().GetUp());

            fAngleOfAttack = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetUp()) / vecAirSpeed.Magnitude();

            float fTailPlane = 0.0f;
            if (pPad)
                fTailPlane = pPad->GetSteeringUpDown() * -(1.0f / PAD_STICK_RANGE);
            vecRudderForce = GetMatrix().GetUp();
            vecRudderForce *= (fAngleOfAttack * 0.002f + fTailPlane * 0.001f) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
            ApplyTurnForce(vecRudderForce, vecRudderArm);

            fRudderForceMag = (fAngleOfAttack * 3.5 + 0.5) * 0.05 * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
            if (GetStatus() == STATUS_PLAYER && fRudderForceMag > CTimer::GetTimeStep() * PHYSICAL_GRAVITY * m_fMass && HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
                fRudderForceMag = 0.9 * PHYSICAL_GRAVITY * CTimer::GetTimeStep() * m_fMass;
            vecRudderForce = fRudderForceMag * GetMatrix().GetUp();
            vecRudderArm = 2.0f * GetMatrix().GetUp() + vecCOM;
            ApplyMoveForce(vecRudderForce);
            ApplyTurnForce(vecRudderForce, vecRudderArm);

            float fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
            m_vecTurnSpeed.y *= fPow;
            break;
        }
        case FLIGHTMODEL_RCPLANE:
        case FLIGHTMODEL_PLANE:
        case FLIGHTMODEL_PLANE_LOWPOWER:
        case FLIGHTMODEL_PLANE_GLIDER:
        {
            if (fYawControl == FLYING_CONTROL_FROM_PAD)
            {
                fYawControl = 0.0f;
                if (pPad)
                    fYawControl = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
            }
            if (fPitchControl == FLYING_CONTROL_FROM_PAD)
            {
                fPitchControl = 0.0f;
                if (pPad)
                {
                    fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
                    if (CMaths::Abs(pPad->GetCarGunUpDown()) > 1.0f)
                        fPitchControl = -pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
                }
            }

            float fJoyTheta = CMaths::ATan2(fPitchControl, fYawControl);
            float fMaxMag = 1.0f;
            if (fJoyTheta > -(PI / 4.0f) && fJoyTheta <= (PI / 4.0f))
                fMaxMag = 1.0f / CMaths::Cos(fJoyTheta);
            else if (fJoyTheta > (PI / 4.0f) && fJoyTheta <= (3.0f * PI / 4.0f))
                fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - HALFPI);
            else if (fJoyTheta > (3.0f * PI / 4.0f))
                fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - PI);
            else if (fJoyTheta <= -(3.0f * PI / 4.0f))
                fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + PI);
            else if (fJoyTheta > -(3.0f * PI / 4.0f) && fJoyTheta < -(PI / 4.0f))
                fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + HALFPI);
            fYawControl = fYawControl * fMaxMag;
            fPitchControl = -fPitchControl * fMaxMag;

            CVector vecRudderArm = GetMatrix().GetForward();
            CVector vecTailOffset = vecRudderArm * GetColModel().GetBoundBoxMin().y;
            float fForwardSpd = DotProduct(vecAirSpeed, vecRudderArm);
            float fForwardSpdSqr = fForwardSpd * fForwardSpd;

            if (nType == FLIGHTMODEL_RCPLANE)
                ApplyMoveForce(CVector(0.0f, 0.0f, 0.004f) * m_fMass * CTimer::GetTimeStep());

            if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
            {
                fThrottleControl = 0.0f;
                if (pPad)
                    fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
            }

            bool bInAir = false;
            if (GetBaseVehicleType() != VEHICLE_TYPE_CAR ||
                (GetModelIndex() != MODEL_VORTEX && ((CAutomobile*)this)->m_aWheelRatios[0] == 1.0f && ((CAutomobile*)this)->m_aWheelRatios[1] == 1.0f &&
                 ((CAutomobile*)this)->m_aWheelRatios[2] == 1.0f && ((CAutomobile*)this)->m_aWheelRatios[3] == 1.0f &&
                 (GetModelIndex() != MODEL_SKIMMER || !m_nPhysicalFlags.bIsInWater || fForwardSpd > 0.2f)))
                bInAir = true;

            if (bInAir || fThrottleControl > 0.0f)
            {
                if (GetModelIndex() == MODEL_VORTEX)
                    fThrottleControl = pFlyingHandling->fThrust * fThrottleControl;
                else
                    fThrottleControl = pFlyingHandling->fThrust * 0.5f * (fThrottleControl + 1.0f);
                if (fForwardSpd > 0.0f && pFlyingHandling->fThrustFallOff < 1.0f)
                {
                    if (pFlyingHandling->fThrustFallOff >= 0.0f)
                        fThrottleControl *= MAX(0.0f, 1.0f - (fForwardSpd - pFlyingHandling->fThrustFallOff) * (fForwardSpd - pFlyingHandling->fThrustFallOff) * 0.65f);
                    else
                        fThrottleControl *= MAX(0.0f, 1.0f - (fForwardSpd + pFlyingHandling->fThrustFallOff) * (fForwardSpd + pFlyingHandling->fThrustFallOff) * 3.0f);
                }
            }
            else if (fThrottleControl < 0.0f && DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed) < 0.02f)
                fThrottleControl = pFlyingHandling->fThrust * MIN(0.0f, fThrottleControl - 7.76f * fForwardSpd);
            else
                fThrottleControl = 0.0f;
            if (nType == FLIGHTMODEL_PLANE_LOWPOWER)
                fThrottleControl *= 0.3f;
            else if (nType == FLIGHTMODEL_PLANE_GLIDER)
                fThrottleControl *= 0.1f;

            CVector vecThrust = GetMatrix().GetForward();
            if (GetModelIndex() == MODEL_HYDRA)
            {
                float fNozzleAngle = ((CAutomobile*)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
                vecThrust = CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() + CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp();
            }
            ApplyMoveForce(fThrottleControl * (vecThrust * PHYSICAL_GRAVITY) * m_fMass * CTimer::GetTimeStep());

            float fSideSlipAngle = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight());
            CVector vecRudderForce = GetMatrix().GetRight();
            vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
            ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

            vecRudderForce = GetMatrix().GetRight();
            fSideSlipAngle = -1.0f * DotProduct(GetSpeed(vecTailOffset), GetMatrix().GetRight());
            if (GetModelIndex() == MODEL_VORTEX)
            {
                float fTempFwdSpd = MAX(fForwardSpd, fThrottleControl);
                if (fForwardSpd <= 0.0f)
                    fTempFwdSpd = MIN(fForwardSpd, fThrottleControl);
                vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fTempFwdSpd + pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                                  m_fTurnMass * CTimer::GetTimeStep();
            }
            else
                vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fForwardSpd + pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                                  m_fTurnMass * CTimer::GetTimeStep();
            ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

            vecRudderForce = GetMatrix().GetRight();
            if (fRollControl == FLYING_CONTROL_FROM_PAD)
                vecRudderForce *= fYawControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
            else
                vecRudderForce *= fRollControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
            ApplyTurnForce(vecRudderForce, GetMatrix().GetUp() + vecCOM);

            vecRudderForce = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
            float fRollOffset = 1.0f;
            if (GetMatrix().GetUp().z > 0.0f)
            {
                if (GetMatrix().GetRight().z > 0.0f)
                    fRollOffset = -1.0f;
            }
            else
            {
                vecRudderForce *= -1.0f;
                if (GetMatrix().GetRight().z > 0.0f)
                    fRollOffset = -1.0f;
            }
            fRollOffset *= 1.0f - DotProduct(GetMatrix().GetRight(), vecRudderForce);
            fRollOffset *= 1.0f - CMaths::Abs(GetMatrix().GetForward().z);
            ApplyTurnForce(pFlyingHandling->fRollStabilise * fRollOffset * m_fTurnMass * 0.5f * CTimer::GetTimeStep() * GetMatrix().GetRight(), GetMatrix().GetUp() + vecCOM);

            vecRudderForce = GetMatrix().GetUp();
            float fAngleOfAttack = -1.0f * DotProduct(GetSpeed(vecTailOffset), GetMatrix().GetUp());
            vecRudderForce *= (pFlyingHandling->fPitchMult * fPitchControl * fForwardSpd + pFlyingHandling->fPitchStabilise * fAngleOfAttack * CMaths::Abs(fAngleOfAttack)) *
                              m_fTurnMass * CTimer::GetTimeStep();
            ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

            fAngleOfAttack = DotProduct(vecAirSpeed, GetMatrix().GetUp()) / CMaths::Max(0.01f, vecAirSpeed.Magnitude());
            fAngleOfAttack = CMaths::ASin(CMaths::Max(-1.0f, CMaths::Min(1.0f, fAngleOfAttack)));
            fAngleOfAttack *= -1.0f;
            if (GetVehicleType() == VEHICLE_TYPE_PLANE && fAngleOfAttack > PLANE_STALL_ANGLE)
                ((CPlane*)this)->m_nStallCounter += CTimer::GetTimeElapsedInMilliseconds();

            float fFormLift = pFlyingHandling->fFormLiftMult;
            if (nType == FLIGHTMODEL_RCPLANE)
            {
                static const float LIMIT_RC_PLANE_FORM_LIFT = 0.5f;
                if (fFormLift * fForwardSpdSqr > LIMIT_RC_PLANE_FORM_LIFT * PHYSICAL_GRAVITY)
                    fFormLift = LIMIT_RC_PLANE_FORM_LIFT * PHYSICAL_GRAVITY / fForwardSpdSqr;
            }
            else if (GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane*)this)->m_fLGearAngle < 1.0f)
                fFormLift *= pFlyingHandling->fGearDownLiftMult;

            float fWingForce = (fFormLift + fAngleOfAttack * pFlyingHandling->fAttackLiftMult) * fForwardSpdSqr * m_fMass * CTimer::GetTimeStep();
            if (fWingForce > CTimer::GetTimeStep() * PHYSICAL_GRAVITY * m_fMass && HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
                fWingForce = MAX(0.0f, HeightAboveCeiling(GetPosition().z, nType) / -50.0f + 1.0f) * PHYSICAL_GRAVITY * CTimer::GetTimeStep() * m_fMass;
            vecRudderForce = fWingForce * GetMatrix().GetUp();
            ApplyMoveForce(vecRudderForce);
            break;
        }
        case FLIGHTMODEL_RCHELI:
        case FLIGHTMODEL_HELI:
        case FLIGHTMODEL_AUTOGYRO:
        {
            float fMoveResistance = CMaths::Pow(pFlyingHandling->fMoveRes, CTimer::GetTimeStep());
            m_vecMoveSpeed.x *= fMoveResistance;
            m_vecMoveSpeed.y *= fMoveResistance;
            m_vecMoveSpeed.z *= fMoveResistance;

            float fSpeedThroRotor, fThrottleMult;
            if (nType == FLIGHTMODEL_AUTOGYRO)
            {
                fSpeedThroRotor = DotProduct(vecAirSpeed, GetMatrix().GetForward());
                if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
                {
                    fThrottleControl = 0.0f;
                    if (pPad)
                        fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
                }
                if (fSpeedThroRotor > 0.0f || fThrottleControl > 0.0f)
                    fThrottleMult = pFlyingHandling->fThrust * (fThrottleControl - pFlyingHandling->fThrustFallOff * fSpeedThroRotor);
                else
                    fThrottleMult = pFlyingHandling->fThrust * MIN(0.0f, fThrottleControl - fSpeedThroRotor * pFlyingHandling->fThrustFallOff * 8.0f);
                ApplyMoveForce(GetMatrix().GetForward() * fThrottleMult * m_fMass * CTimer::GetTimeStep());

                CVector vecRotorUp = GetMatrix().GetUp() - AUTOGYRO_ROTORTILT_ANGLE * GetMatrix().GetForward();
                vecRotorUp.Normalise();
                fSpeedThroRotor = DotProduct(vecAirSpeed, vecRotorUp);
                float fRotorRotationSpeed = 0.22f;
                if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CAutomobile* pThisCar = (CAutomobile*)this;
                    fSpeedThroRotor = MIN(0.0f, MAX(-AUTOGYRO_ROTORSPIN_MULTLIMIT, fSpeedThroRotor));
                    pThisCar->m_aWheelAngularVelocity[1] -= AUTOGYRO_ROTORSPIN_MULT * fSpeedThroRotor * CTimer::GetTimeStep();
                    pThisCar->m_aWheelAngularVelocity[1] *= CMaths::Pow(AUTOGYRO_ROTORSPIN_DAMP, CTimer::GetTimeStep());
                    if (pThisCar->m_aWheelAngularVelocity[1] > 0.4f)
                        pThisCar->m_aWheelAngularVelocity[1] = 0.4f;
                    else if (pThisCar->m_aWheelAngularVelocity[1] < 0.08f)
                        pThisCar->m_aWheelAngularVelocity[1] = 0.08f;
                    fRotorRotationSpeed = pThisCar->m_aWheelAngularVelocity[1];
                }
                fRotorRotationSpeed *= AUTOGYRO_ROTORLIFT_MULT;
                fRotorRotationSpeed -= AUTOGYRO_ROTORLIFT_FALLOFF * fSpeedThroRotor;
                ApplyMoveForce(vecRotorUp * PHYSICAL_GRAVITY * fRotorRotationSpeed * m_fMass * CTimer::GetTimeStep());
            }
            else
            {
                CVector vecLift = GetMatrix().GetUp();
                if (m_nVehicleFlags.bHeliMinimumTilt)
                {
                    float fTempModLift = 4.0f;
                    vecLift.x = CMaths::Sin(CMaths::ASin(vecLift.x) * fTempModLift);
                    vecLift.y = CMaths::Sin(CMaths::ASin(vecLift.y) * fTempModLift);
                    vecLift.z = CMaths::Cos(CMaths::ACos(vecLift.z) * fTempModLift);
                }
                else if (GetModelIndex() == MODEL_HYDRA)
                {
                    float fNozzleAngle = ((CAutomobile*)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
                    vecLift = CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() + CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp();
                }

                fSpeedThroRotor = DotProduct(vecAirSpeed, vecLift);
                if (fSpeedThroRotor > 0.0f)
                    fSpeedThroRotor *= 2.0f;

                if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
                {
                    fThrottleControl = 0.0f;
                    if (pPad)
                    {
                        fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
                        if (CMaths::Abs(pPad->GetCarGunUpDown()) > 1.0f)
                            fThrottleControl = pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
                    }
                }

                fThrottleMult = fThrottleControl * pFlyingHandling->fThrust + 0.45f;
                ApplyMoveForce(CVector(0.0f, 0.0f, 1.0f) * (0.5f - m_vecMoveSpeed.z) * PHYSICAL_GRAVITY * m_fMass * CTimer::GetTimeStep());
                fThrottleMult -= fSpeedThroRotor * pFlyingHandling->fThrustFallOff;
                if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
                    fThrottleMult *= 10.0f / (HeightAboveCeiling(GetPosition().z, nType) + 10.0f);
                ApplyMoveForce(vecLift * PHYSICAL_GRAVITY * fThrottleMult * m_fMass * CTimer::GetTimeStep());
            }

            float fForceOffset = 0.0f;
            if (GetMatrix().GetUp().z > 0.0f)
            {
                CVector vecTempUp(0.0f, 0.0f, 1.0f);
                vecTempUp += pFlyingHandling->fWindMult * CWeather::WindDir;
                vecTempUp.Normalise();
                fForceOffset = -MIN(pFlyingHandling->fFormLiftMult, MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetRight(), vecTempUp)));
                ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() * GetMatrix().GetUp(), GetMatrix().GetRight() + vecCOM);
                fForceOffset = -MIN(pFlyingHandling->fFormLiftMult, MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetForward(), vecTempUp)));
                ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() * GetMatrix().GetUp(), GetMatrix().GetForward() + vecCOM);
            }
            else
            {
                fForceOffset = GetMatrix().GetRight().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
                ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() * GetMatrix().GetUp(), GetMatrix().GetRight() + vecCOM);
                fForceOffset = GetMatrix().GetForward().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
                ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() * GetMatrix().GetUp(), GetMatrix().GetForward() + vecCOM);
            }

            if (!CHeli::bHeliControlsCheat)
            {
                if (fPitchControl == FLYING_CONTROL_FROM_PAD)
                {
                    fPitchControl = 0.0f;
                    if (pPad)
                        fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
                }
                if (fRollControl == FLYING_CONTROL_FROM_PAD)
                {
                    fRollControl = 0.0f;
                    if (pPad)
                        fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
                }
                if (fYawControl == FLYING_CONTROL_FROM_PAD)
                {
                    fYawControl = 0.0f;
                    if (pPad)
                    {
                        fYawControl = pPad->GetLookRight();
                        if (pPad->GetLookLeft())
                            fYawControl = -1.0f;
                        float fCarGun = pPad->GetCarGunLeftRight();
                        if (CMaths::Abs(fCarGun) > 1.0f)
                            fYawControl = pPad->GetCarGunLeftRight() / PAD_STICK_RANGE;
                    }
                }
            }
            else
            {
                if (fPitchControl == FLYING_CONTROL_FROM_PAD)
                {
                    fPitchControl = 0.0f;
                    if (pPad)
                        fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
                }
                if (fRollControl == FLYING_CONTROL_FROM_PAD)
                {
                    fRollControl = 0.0f;
                    if (pPad)
                        fRollControl = pPad->GetLookLeft();
                }
                if (fYawControl == FLYING_CONTROL_FROM_PAD)
                {
                    fYawControl = 0.0f;
                    if (pPad)
                    {
                        if (pPad->GetLookRight())
                            fRollControl = -1.0f;
                        fYawControl = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
                    }
                }
            }

            if (m_nVehicleFlags.bHeliMinimumTilt)
            {
                float fTempAngle = CMaths::Sin(CMaths::ASin(pFlyingHandling->fPitchMult / pFlyingHandling->fAttackLiftMult) * 0.25f);
                float fControlRatio = pFlyingHandling->fAttackLiftMult * fTempAngle / pFlyingHandling->fPitchMult;
                fPitchControl *= fControlRatio;
                fRollControl *= fControlRatio;
            }

            ApplyTurnForce(fPitchControl * GetMatrix().GetUp() * pFlyingHandling->fPitchMult * m_fTurnMass * CTimer::GetTimeStep(), GetMatrix().GetForward() + vecCOM);
            ApplyTurnForce(fRollControl * GetMatrix().GetUp() * pFlyingHandling->fRollMult * m_fTurnMass * CTimer::GetTimeStep(), GetMatrix().GetRight() + vecCOM);

            float fSideSlipAngle = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight());
            CVector vecRudderForce = GetMatrix().GetRight();
            vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
            ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

            vecRudderForce = GetMatrix().GetRight();
            vecRudderForce *=
                (pFlyingHandling->fYawMult * fYawControl + pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) * m_fTurnMass * CTimer::GetTimeStep();
            ApplyTurnForce(vecRudderForce, -GetMatrix().GetForward() + vecCOM);
            ApplyTurnForce(fYawControl * GetMatrix().GetForward() * pFlyingHandling->fYawMult * m_fTurnMass * CTimer::GetTimeStep(), GetMatrix().GetRight() + vecCOM);
            break;
        }
    }

    CVector vecSpeedDampForce(0.0f, 0.0f, 0.0f);
    CVector vecResistance;
    vecResistance.x = CMaths::Pow(pFlyingHandling->vecTurnRes.x, CTimer::GetTimeStep());
    vecResistance.y = CMaths::Pow(pFlyingHandling->vecTurnRes.y, CTimer::GetTimeStep());
    vecResistance.z = CMaths::Pow(pFlyingHandling->vecTurnRes.z, CTimer::GetTimeStep());
    // the speed-dependent terms below raise this frame's resistance to the time step again, so it acts as
    // TurnRes to the time step squared (less damping per second at high fps): they take a 30 fps frame's, as at 30 fps
    CVector vecResistance30;
    vecResistance30.x = CMaths::Pow(pFlyingHandling->vecTurnRes.x, TIMER_STEP_AT_30FPS);
    vecResistance30.y = CMaths::Pow(pFlyingHandling->vecTurnRes.y, TIMER_STEP_AT_30FPS);
    vecResistance30.z = CMaths::Pow(pFlyingHandling->vecTurnRes.z, TIMER_STEP_AT_30FPS);

    CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

    float fSpeedDampingScale = 1.0f;
    if (nType == FLIGHTMODEL_PLANE || nType == FLIGHTMODEL_PLANE_LOWPOWER || nType == FLIGHTMODEL_PLANE_GLIDER)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 2.0f;
    else if (nType == FLIGHTMODEL_RCPLANE)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 6.0f;
    else if (nType == FLIGHTMODEL_HELI || nType == FLIGHTMODEL_AUTOGYRO)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() + 1.0f;

    if (pFlyingHandling->vecSpeedRes.x > 0.0f)
        vecSpeedDampForce.x =
            m_vecTurnSpeedTemp.x * CMaths::Pow(vecResistance30.x / (1.0f + pFlyingHandling->vecSpeedRes.x * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x), CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.x;
    else
        m_vecTurnSpeedTemp.x *= CMaths::Pow(vecResistance.x, fSpeedDampingScale);
    if (pFlyingHandling->vecSpeedRes.y > 0.0f)
        vecSpeedDampForce.y =
            m_vecTurnSpeedTemp.y * CMaths::Pow(vecResistance30.y / (1.0f + pFlyingHandling->vecSpeedRes.y * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y), CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.y;
    else
        m_vecTurnSpeedTemp.y *= CMaths::Pow(vecResistance.y, fSpeedDampingScale);
    if (pFlyingHandling->vecSpeedRes.z > 0.0f)
        vecSpeedDampForce.z =
            m_vecTurnSpeedTemp.z * CMaths::Pow(vecResistance30.z / (1.0f + pFlyingHandling->vecSpeedRes.z * m_vecTurnSpeedTemp.z * m_vecTurnSpeedTemp.z), CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.z;
    else
        m_vecTurnSpeedTemp.z *= CMaths::Pow(vecResistance.z, fSpeedDampingScale);

    m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeedTemp);
    vecSpeedDampForce *= fSpeedDampingScale;

    CVector TurnForce, TurnOffset;
    if (vecSpeedDampForce.x != 0.0f)
    {
        TurnForce = GetMatrix().GetForward() * -1.0f * vecSpeedDampForce.x * m_fTurnMass;
        TurnOffset = GetMatrix().GetUp() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.y != 0.0f)
    {
        TurnForce = GetMatrix().GetUp() * -1.0f * vecSpeedDampForce.y * m_fTurnMass;
        TurnOffset = GetMatrix().GetRight() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.z != 0.0f)
    {
        TurnForce = GetMatrix().GetRight() * -1.0f * vecSpeedDampForce.z * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }

    float fLimitSpeedVals = 0.0f;
    if ((fLimitSpeedVals = m_vecMoveSpeed.MagnitudeSqr()) > 2.25f)
        m_vecMoveSpeed = 1.5f * m_vecMoveSpeed / CMaths::Sqrt(fLimitSpeedVals);
    if ((fLimitSpeedVals = m_vecTurnSpeed.MagnitudeSqr()) > 0.04f)
        m_vecTurnSpeed = 0.2f * m_vecTurnSpeed / CMaths::Sqrt(fLimitSpeedVals);

    bool bDebug = false;
    if (bDebug)
        fLimitSpeedVals = m_vecMoveSpeed.x * 0.0f + m_vecMoveSpeed.x * 1.0f + m_vecMoveSpeed.x * 2.0f + m_vecMoveSpeed.x * 3.0f + m_vecMoveSpeed.x * 4.0f +
                          m_vecMoveSpeed.x * 5.0f + m_vecMoveSpeed.x * 6.0f + m_vecMoveSpeed.x * 7.0f;
}

bool CVehicle::DoBladeCollision(CVector vecPos, CMatrix& mat, int16 nAxisDirn, float fRadius, float fImpactMult)
{
    CVector vecMin(-fRadius, -fRadius, -fRadius);
    CVector vecMax(fRadius, fRadius, fRadius);

    switch (nAxisDirn)
    {
        case 1:
        case -1:
            vecMin.x = -ROTOR_SEMI_THICKNESS;
            vecMax.x = ROTOR_SEMI_THICKNESS;
            break;
        case 2:
        case -2:
            vecMin.y = -ROTOR_SEMI_THICKNESS;
            vecMax.y = ROTOR_SEMI_THICKNESS;
            break;
        case 3:
        case -3:
            vecMin.z = -ROTOR_SEMI_THICKNESS;
            vecMax.z = ROTOR_SEMI_THICKNESS;
            break;
    }

    vecMin += vecPos;
    vecMax += vecPos;

    TestBladeCol.GetBoundBox().Set(vecMin, vecMax);
    TestBladeCol.GetBoundSphere().Set(fRadius, vecPos);
    TestBladeCol.m_pColData = &TestBladeColData;

    TestBladeColSphere.Set(fRadius, vecPos, 0, 0, 255);
    TestBladeColData.m_pSphereArray = &TestBladeColSphere;
    TestBladeColData.m_nNoOfSpheres = 1;

    CVector vecCenterPos = mat * vecPos;

    bool bHitSomething = false;
    int32 nLeft = MAX((int32)CMaths::Floor((vecCenterPos.x - fRadius) / 50.0f + 60.0f), 0);
    int32 nBottom = MAX((int32)CMaths::Floor((vecCenterPos.y - fRadius) / 50.0f + 60.0f), 0);
    int32 nRight = MIN((int32)CMaths::Floor((vecCenterPos.x + fRadius) / 50.0f + 60.0f), NUM_SECTORS_X);
    int32 nTop = MIN((int32)CMaths::Floor((vecCenterPos.y + fRadius) / 50.0f + 60.0f), NUM_SECTORS_Y);

    CWorld::AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = CWorld::GetSector(x, y);
            CRepeatSector& rsector = CWorld::GetRepeatSector(x, y);

            if (BladeColSectorList(sector.GetOverlapBuildingPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapVehiclePtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapPedPtrList(), TestBladeCol, mat, nAxisDirn, 0.0f))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapObjectPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;
        }
    }

    TestBladeColData.m_pSphereArray = NULL;
    TestBladeColData.m_nNoOfSpheres = 0;
    TestBladeCol.m_pColData = NULL;

    return bHitSomething;
}

bool CVehicle::BladeColSectorList(CPtrList& list, CColModel& TestColModel, CMatrix& mat, int16 nAxis, float fImpactMult)
{
    CPtrNode* pNode = list.GetHeadPtr();
    CColPoint TempColPoint;
    CColModel* pColModel;
    int32 nNoOfCollisions;
    CVector vecRotorTurnSpeed(0.0f, 0.0f, 0.0f);
    CVector vecHubPos, vecAxis;

    switch (nAxis)
    {
        case 1:
            vecRotorTurnSpeed.x = ROTOR_TURN_SPEED;
            vecAxis = mat.GetRight();
            break;
        case -1:
            vecRotorTurnSpeed.x = -ROTOR_TURN_SPEED;
            vecAxis = -mat.GetRight();
            break;
        case 2:
            vecRotorTurnSpeed.y = ROTOR_TURN_SPEED;
            vecAxis = mat.GetForward();
            break;
        case -2:
            vecRotorTurnSpeed.y = -ROTOR_TURN_SPEED;
            vecAxis = -mat.GetForward();
            break;
        case 3:
            vecRotorTurnSpeed.z = ROTOR_TURN_SPEED;
            vecAxis = mat.GetUp();
            break;
        case -3:
            vecRotorTurnSpeed.z = -ROTOR_TURN_SPEED;
            vecAxis = -mat.GetUp();
            break;
    }

    vecRotorTurnSpeed = Multiply3x3(mat, vecRotorTurnSpeed);
    vecHubPos = TestColModel.GetBoundOffset();
    vecHubPos = mat * vecHubPos;

    while (pNode)
    {
        CEntity* pEntity8 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8 != this && pEntity8->GetUsesCollision() && pEntity8->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity8->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity8->GetIsTypePed())
                pColModel = ((CPedModelInfo*)CModelInfo::GetModelInfo(pEntity8->m_nModelIndex))->AnimatePedColModelSkinned((rw::Clump*)pEntity8->m_pRwObject);
            else
                pColModel = &pEntity8->GetColModel();

            if (pEntity8->GetIsTypeObject() && ((CObject*)pEntity8)->ObjectCreatedBy == TEMP_OBJECT)
                pColModel = NULL;

            if (pColModel)
            {
                nNoOfCollisions = CCollision::ProcessColModels(mat, TestColModel, pEntity8->GetMatrix(), *pColModel, CWorld::m_aTempColPts, NULL, NULL, false);

                if (nNoOfCollisions > 0 && pEntity8->GetIsTypePed())
                {
                    CPed* pPed = (CPed*)pEntity8;
                    CVector2D vec2DPedDist = GetPosition() - pPed->GetPosition();
                    vec2DPedDist.Normalise();
                    int32 dir = pPed->GetLocalDirection(vec2DPedDist);

                    if (pPed->m_pAttachToEntity == NULL)
                    {
                        pPed->SetIsStanding(false);
                        pPed->ApplyMoveForce(CVector(vec2DPedDist.x * -5.0f, vec2DPedDist.y * -5.0f, 5.0f));
                    }

                    CPedDamageResponseCalculator damageResponseCalculator(this, 1000.0f, WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST, false);
                    CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST, dir, false, false);
                    if (event.AffectsPed(pPed))
                        damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                    else
                        event.m_pedDamageResponse.SetDamageCalculated();
                    pPed->GetPedIntelligence()->AddEvent(event, false);

                    uint8 magBlood = 16;
                    CVector vecBloodVel;
                    vecBloodVel.x = vec2DPedDist.x * 0.01f;
                    vecBloodVel.y = vec2DPedDist.y * 0.01f;
                    vecBloodVel.z = 0.01f;

                    CVector vecBloodPos = pPed->GetPosition();
                    vecBloodPos.x += vec2DPedDist.x * 0.35f;
                    vecBloodPos.y += vec2DPedDist.y * 0.35f;
                    vecBloodPos.z += 0.6f;

                    if (pPed->GetIsOnScreen())
                        g_fx.AddBlood(vecBloodPos, vecBloodVel, magBlood, pPed->m_lightingFromCollision);
                }
                else if (nNoOfCollisions > 0 && pEntity8->GetModelIndex() != MODEL_MISSILE)
                {
                    float fUnwantedVertOffset, fUnwantedHorizOffset;
                    float fImpulseMag = 0.0f;
                    float fOrigElasticity = m_fElasticity;
                    bool bPlayCollisionSound = false;

                    m_fElasticity = ROTOR_COL_ELASTICITY;

                    CVector vecRotorTipVel, vecRotorColPos;
                    for (int16 i = 0; i < nNoOfCollisions; i++)
                    {
                        vecRotorColPos = CWorld::m_aTempColPts[i].GetPosition();

                        fUnwantedVertOffset = DotProduct(vecRotorColPos - vecHubPos, vecAxis);
                        fUnwantedHorizOffset = DotProduct(vecRotorColPos - vecHubPos, CWorld::m_aTempColPts[i].GetNormal());
                        if (CMaths::Abs(fUnwantedVertOffset) > 2.0f * ROTOR_SEMI_THICKNESS &&
                            CMaths::Abs(fUnwantedVertOffset) > CMaths::Abs(fUnwantedHorizOffset) * ROTOR_DISGUARD_MULT)
                            continue;

                        bPlayCollisionSound = true;
                        vecRotorColPos -= fUnwantedVertOffset * vecAxis;
                        vecRotorTipVel = vecRotorColPos - vecHubPos;
                        vecRotorTipVel = CrossProduct(vecRotorTurnSpeed, vecRotorTipVel);

                        CVector sparkDir = vecRotorTipVel + m_vecMoveSpeed;
                        float sparkSpeed = sparkDir.NormaliseAndMag() * 15.0f;
                        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
                        g_fx.AddSparks(vecRotorColPos, sparkDir, sparkSpeed, 16, vecMoveSpeed, true, 0.2f, 1.0f);

                        if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        {
                            CAutomobile* pCar = (CAutomobile*)this;
                            if (pCar->m_aWheelAngularVelocity[1] > 0.15f)
                            {
                                ApplySoftCollision(pEntity8, CWorld::m_aTempColPts[i], fImpulseMag);
                                ApplyTurnForce(vecRotorTipVel * (m_fTurnMass * ROTOR_COL_TURNMULT), vecRotorColPos - vecHubPos);
                                pCar->m_aWheelAngularVelocity[1] = 0.15f;
                            }
                            else if (pCar->m_aWheelAngularVelocity[1] < 0.075f && pCar->m_aWheelAngularVelocity[1] > 0.0f)
                            {
                                pCar->m_aWheelAngularVelocity[1] *= -1.0f;
                            }
                        }

                        SetDamagedPieceRecord(MAX(m_fMass * ROTOR_DEFAULT_DAMAGE / 3000.0f, fImpulseMag) * fImpactMult, pEntity8, CWorld::m_aTempColPts[i], 1.0f);
                    }

                    bool bDoSound = bPlayCollisionSound && !pEntity8->GetIsTypePed();
                    if (bDoSound)
                    {
                        if (CTimer::GetTimeInMilliseconds() > ROTOR_LAST_COL_TIME || CTimer::GetTimeInMilliseconds() < ROTOR_LAST_COL_TIME - 2000)
                        {
                            if (GetStatus() == STATUS_PLAYER)
                            {
                                vecRotorColPos = vecRotorColPos - *TheCamera.GetGameCamPosition();
                                vecRotorColPos.Normalise();
                                vecRotorColPos = *TheCamera.GetGameCamPosition() + vecRotorColPos * ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET;
                                AudioEngine.ReportCollision(this, pEntity8, SURFACE_TYPE_CAR_PANEL, SURFACE_TYPE_CAR, vecRotorColPos, NULL, ROTOR_AUDIO_IMPACT_MAG, 1.0f, false,
                                                            false);
                            }

                            ROTOR_LAST_COL_TIME = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(ROTOR_AUDIO_IMPACT_TIME_MIN, ROTOR_AUDIO_IMPACT_TIME_MAX);
                        }
                    }

                    m_fElasticity = fOrigElasticity;
                }
            }
        }
    }

    return false;
}

rw::Object* SetVehicleAtomicVisibilityCB(rw::Object* pObject, void* data)
{
    if (CVisibilityPlugins::GetAtomicId((rw::Atomic*)pObject) & VEHICLE_ATOMIC_MASK)
    {
        if ((CVisibilityPlugins::GetAtomicId((rw::Atomic*)pObject) & 3) == (int32)(uintptr_t)data)
            pObject->flags = rw::Atomic::RENDER;
        else
            pObject->flags = 0;
    }

    return pObject;
}

rw::Frame* SetVehicleAtomicVisibilityCB(rw::Frame* pFrame, void* data)
{
    FORLIST(lnk, pFrame->objectList) if (!SetVehicleAtomicVisibilityCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), data)) break;
    pFrame->forAllChildren(SetVehicleAtomicVisibilityCB, data);
    return pFrame;
}

void CVehicle::SetComponentVisibility(rw::Frame* pFrame, uint32 flag)
{
    if (pFrame == NULL)
        return;

    if (flag == VEHICLE_ATOMIC_DAMAGED)
        m_nVehicleFlags.bIsDamaged = true;

    FORLIST(lnk, pFrame->objectList) if (!SetVehicleAtomicVisibilityCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)(uintptr_t)flag)) break;
    pFrame->forAllChildren(SetVehicleAtomicVisibilityCB, (void*)(uintptr_t)flag);
}

void CVehicle::SetComponentRotation(rw::Frame* pFrame, int32 nAxis, float fAngle, bool bSetRotate)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach((&pFrame->matrix), false);
    posn = matrix.GetTranslate();

    if (bSetRotate)
    {
        if (nAxis == ROT_AXIS_Z)
            matrix.SetRotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.SetRotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.SetRotateX(fAngle);
    }
    else
    {
        matrix.Translate(-posn);
        if (nAxis == ROT_AXIS_Z)
            matrix.RotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.RotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.RotateX(fAngle);
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

void CVehicle::SetTransmissionRotation(rw::Frame* pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos, bool bFrontAxle)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach((&pFrame->matrix), false);
    posn = matrix.GetTranslate();

    float fAveWheelZ = (fHeightLeft + fHeightRight) * 0.5f;
    float fDiffWheelZ = fHeightLeft - fHeightRight;

    float fAngX = -CMaths::ATan2(fAveWheelZ - vecWheelPos.z, posn.y - vecWheelPos.y);
    float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(vecWheelPos.x));

    if (bFrontAxle)
        fAngX += PI;

    matrix.SetRotateX(fAngX);
    matrix.RotateY(fAngY);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

void CVehicle::ProcessBoatControl(tBoatHandlingData* pBoatHandling, float& fPrevVolume, bool bBoatHasHitWall, bool bBoatGrounded)
{
    CVector CentreOfBuoyancy(0.0f, 0.0f, 0.0f);
    CVector BuoyancyForce(0.0f, 0.0f, 0.0f);
    bool bBoatInWater = false;

    CBoat* pBoat = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_BOAT)
        pBoat = (CBoat*)this;

    if (mod_Buoyancy.ProcessBuoyancyBoat(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce, bBoatHasHitWall))
    {
        if (BuoyancyForce.z > m_fMass * 0.1f * PHYSICAL_GRAVITY * CTimer::GetTimeStep())
        {
            m_nPhysicalFlags.bIsInWater = true;
            bBoatInWater = true;

            if (GetMatrix().GetUp().z < -0.6f && CMaths::Abs(m_vecMoveSpeed.x) < 0.05 && CMaths::Abs(m_vecMoveSpeed.y) < 0.05)
            {
                m_nVehicleFlags.bIsDrowning = true;
                if (pDriver)
                {
                    pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;

                    if (pDriver->IsPlayer())
                        ((CPlayerPed*)pDriver)->HandlePlayerBreath(true, 1.0f);
                    else
                    {
                        CPedDamageResponseCalculator damageResponseCalculator(this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                        CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, 0, false, true);
                        if (event.AffectsPed(pDriver))
                            damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(), true);
                        else
                            event.GetDamageResponseData().SetDamageCalculated();
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
            }
            else
                m_nVehicleFlags.bIsDrowning = false;
        }
        else
        {
            bBoatInWater = false;
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }

        float fVolumeUnderWater = mod_Buoyancy.VolumeUnderWater;
        CVector vecCentreOfBuoyancy = CentreOfBuoyancy;

        if (GetModelIndex() == MODEL_SKIMMER && GetMatrix().GetUp().z < -0.5f && CMaths::Abs(m_vecMoveSpeed.x) < 0.2f && CMaths::Abs(m_vecMoveSpeed.y) < 0.2f)
            ApplyMoveForce(SEAPLANE_UDOWN_MULT * BuoyancyForce);
        else
            ApplyMoveForce(BuoyancyForce);

        if (bBoatHasHitWall)
            ApplyTurnForce(BOAT_COLLISION_TURFORCEMULT * BuoyancyForce, vecCentreOfBuoyancy);

        if (GetModelIndex() == MODEL_SKIMMER &&
            (m_f2ndSteerAngle != 0.0f || (GetMatrix().GetForward().z < SEAPLANE_H_ANGLE_LIMIT && GetMatrix().GetUp().z > -0.5f && m_vecMoveSpeed.z < SEAPLANE_H_SPEED_LIMIT &&
                                          BuoyancyForce.z > m_fMass * 0.01f * PHYSICAL_GRAVITY * CTimer::GetTimeStep() &&
                                          BuoyancyForce.z < m_fMass * SEAPLANE_H_BUOY_LIMIT * PHYSICAL_GRAVITY * CTimer::GetTimeStep())))
        {
            ApplyTurnForce(GetMatrix().GetForward() * (GetMatrix().GetForward().z * SEAPLANE_H_TURN_MULT * BuoyancyForce.z * m_fTurnMass * TIMER_STEP_AT_30FPS),
                           GetMatrix().GetUp());
            bBoatInWater = false;
            float fHitForwardSpeed = DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed);
            // takes half the forward speed each frame; per second as at 30 fps
            float fHitForwardMult = CMaths::Pow(1.0f + SEAPLANE_H_FWD_MULT, CTimer::GetTimeStepRatio30()) - 1.0f;
            ApplyMoveForce(m_fMass * (fHitForwardSpeed * fHitForwardMult) * GetMatrix().GetForward());

            // the Skimmer keeps the time its nose-over ends in m_f2ndSteerAngle
            if (m_f2ndSteerAngle == 0.0f)
                m_f2ndSteerAngle = CTimer::GetTimeInMilliseconds() + SEAPLANE_ENDO_TIME;
            else if (m_f2ndSteerAngle < CTimer::GetTimeInMilliseconds())
                m_f2ndSteerAngle = 0.0f;
        }

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            // the buoyancy force has the time step in it already, so a second one made the lift go with its
            // square (boats don't plane at high fps): a 30 fps frame's step, as at 30 fps
            float fAquaplaneForce = pBoatHandling->fAquaplaneForce * BuoyancyForce.z * m_vecMoveSpeed.MagnitudeSqr() * TIMER_STEP_AT_30FPS * 0.5f;

            if (GetModelIndex() == MODEL_SKIMMER)
                fAquaplaneForce *= m_fGasPedal + 1.0f;
            else if (GetGasPedal() > 0.05f)
                fAquaplaneForce *= GetGasPedal();
            else
                fAquaplaneForce = 0.0f;

            float fAquaplaneLimit = pBoatHandling->fAquaplaneLimit * PHYSICAL_GRAVITY * m_fMass * CTimer::GetTimeStep();
            if (fAquaplaneForce > fAquaplaneLimit)
                fAquaplaneForce = fAquaplaneLimit;

            CVector vecAquaplaneForce = fAquaplaneForce * GetMatrix().GetUp();

            ApplyMoveForce(vecAquaplaneForce);
            ApplyTurnForce(vecAquaplaneForce, CentreOfBuoyancy - pBoatHandling->fAquaplaneOffsetY * GetMatrix().GetForward());
        }

        CPad* pPad = NULL;
        if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
            pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

        float vec2DSpeed = 1.0f;
        if (GetMatrix().GetUp().z > -0.6f && (CMaths::Abs(GetGasPedal()) > 0.05f || (vec2DSpeed = m_vecMoveSpeed.Magnitude2D()) > 0.01f))
        {
            if (pBoat && bBoatInWater && vec2DSpeed > 0.05)
            {
                CVector boatPos = GetPosition();
                CVector boatForward = GetMatrix().GetForward();
                float maxY = GetColModel().GetBoundBoxMax().y;
                CVector wakePos = boatPos + maxY * boatForward;
                pBoat->AddWakePoint(boatPos);
            }

            float fSpeedSteerMod = 1.0f;
            if (GetStatus() == STATUS_PLAYER)
            {
                fSpeedSteerMod = pHandling->fTractionBias * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                if (pPad->GetHandBrake())
                    fSpeedSteerMod *= 0.5f;
                fSpeedSteerMod = 1.0f - fSpeedSteerMod;

                if (fSpeedSteerMod < 0.0f)
                    fSpeedSteerMod = 0.0f;
                else if (fSpeedSteerMod > 1.0f)
                    fSpeedSteerMod = 1.0f;
            }

            CVector vecThrustPos = GetColModel().GetBoundBoxMin();
            vecThrustPos.x = 0.0f;
            vecThrustPos.y *= pBoatHandling->fThrustOffsetY;
            vecThrustPos.z *= pBoatHandling->fThrustOffsetZ;

            vecThrustPos = Multiply3x3(GetMatrix(), vecThrustPos);

            CVector globalThrustPos = GetPosition() + vecThrustPos;

            const float fSin = CMaths::Sin(-(m_fSteerAngle * fSpeedSteerMod));
            const float fCos = CMaths::Cos(-(m_fSteerAngle * fSpeedSteerMod));

            float fTempHeight;
            CWaterLevel::GetWaterLevel(globalThrustPos.x, globalThrustPos.y, globalThrustPos.z, &fTempHeight, true, NULL);

            CVector vecForward;

            if (fTempHeight > globalThrustPos.z - 0.5f)
            {
                fTempHeight = fTempHeight - globalThrustPos.z + 0.5f;
                if (fTempHeight > 1.0f)
                    fTempHeight = 1.0f;
                else
                    fTempHeight *= fTempHeight;

                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = true;

                bool bDoRudderSteering = false;
                if (CMaths::Abs(m_fGasPedal) > 0.01f && GetModelIndex() != MODEL_SKIMMER)
                {
                    if (CMaths::Abs(GetGasPedal()) < 0.5f)
                        bDoRudderSteering = true;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, fCos, -1.0f * ABS(m_fSteerAngle))) * m_fGasPedal * 40.0f *
                                 pHandling->Transmission.m_fEngineAcceleration * m_fMass;

                    if (vecForward.z > 0.2f)
                        vecForward.z = (1.2f - vecForward.z) * (1.2f - vecForward.z) + 0.2f;

                    if (!bBoatGrounded)
                    {
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                        ApplyTurnForce(vecForward * CTimer::GetTimeStep(), vecThrustPos - pBoatHandling->fThrustAppOffsetZ * GetMatrix().GetUp());
                        float fRollHeight = DotProduct(GetMatrix().GetRight(), vecForward) * pHandling->fTractionMultiplier;
                        ApplyTurnForce(-fRollHeight * GetMatrix().GetRight() * CTimer::GetTimeStep(), GetMatrix().GetUp());
                    }
                    else
                    {
                        if (GetGasPedal() < 0.0f)
                        {
                            vecForward.x *= 5.0f;
                            vecForward.y *= 5.0f;
                        }
                        if (vecForward.z < 0.0f)
                            vecForward.z = 0.0f;
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    }
                    CVector vecWaterJet = vecForward;

                    if (m_fGasPedal > 0.0f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                        {
                            CVector vecWakeOffset = GetColModel().GetBoundBoxMin();
                            vecWakeOffset.x = 0.0f;
                            vecWakeOffset.z = 0.0f;
                            CVector posThrustJet = Multiply3x3(GetMatrix(), vecWakeOffset);
                            CVector posWake = GetPosition() + posThrustJet;
                            CVector speedWake = m_vecMoveSpeed;
                        }
                    }
                }
                else
                    bDoRudderSteering = true;

                if (!bBoatGrounded && bDoRudderSteering)
                {
                    float fRudderForce = pHandling->fTractionLoss * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                    if (fRudderForce > m_fTurnMass * 0.01f)
                        fRudderForce = m_fTurnMass * 0.01f;

                    if (CMaths::Abs(GetGasPedal()) > 0.01f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 2.6f;
                        else
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 5.0f;
                    }

                    if ((GetGasPedal() < 0.0f && fRudderForce > 0.0f) || (GetGasPedal() > 0.0f && fRudderForce < 0.0f))
                        fRudderForce *= -1.0f;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, 0.0f, 0.0f) * fRudderForce);
                    ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    ApplyTurnForce(vecForward * CTimer::GetTimeStep(), vecThrustPos);

                    fTempHeight = fSin * fRudderForce * -0.75f / fSpeedSteerMod * MAX(0.01f, CTimer::GetTimeStep());
                    ApplyTurnForce(fTempHeight * GetMatrix().GetRight(), GetMatrix().GetUp());
                }
            }
            else
            {
                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = false;
            }
        }

        if (pHandling->fSuspensionBias != 0.0f)
        {
            CVector vecFlatSide = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
            float fSideSpeed = DotProduct(m_vecMoveSpeed, vecFlatSide);
            float fSideForce = pHandling->fSuspensionBias * 0.1f * fVolumeUnderWater * m_fMass * fSideSpeed * CTimer::GetTimeStep();
            vecFlatSide += 0.3f * CVector(-vecFlatSide.y, vecFlatSide.x, 0.0f);
            ApplyMoveForce(-fSideForce * vecFlatSide);
        }

        if (GetStatus() == STATUS_PLAYER && pPad->GetHandBrake())
        {
            float fForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
            if (fForwardSpeed > 0.0f)
                ApplyMoveForce(GetMatrix().GetForward() * (fForwardSpeed * pHandling->fSuspensionLowerLimit * CTimer::GetTimeStep() * fVolumeUnderWater * m_fMass * -0.1f));
        }

        if (bBoatInWater && !bBoatGrounded && !bBoatHasHitWall)
            ApplyBoatWaterResistance(pBoatHandling, fVolumeUnderWater);

        if ((GetModelIndex() != MODEL_SKIMMER || m_f2ndSteerAngle == 0.0f) && !bBoatHasHitWall)
        {
            CVector TurnResistance;
            TurnResistance.x = CMaths::Pow(pBoatHandling->vecTurnResistance.x, CTimer::GetTimeStep());
            TurnResistance.y = CMaths::Pow(pBoatHandling->vecTurnResistance.y, CTimer::GetTimeStep());
            TurnResistance.z = CMaths::Pow(pBoatHandling->vecTurnResistance.z, CTimer::GetTimeStep());

            m_vecTurnSpeed = Multiply3x3(m_vecTurnSpeed, GetMatrix());

            // the pitch settle is per frame; per second as at 30 fps
            TurnResistance.x *= CMaths::Pow(1 / (1 + (1000 * m_vecTurnSpeed.x * m_vecTurnSpeed.x)), CTimer::GetTimeStepRatio30());
            float fTempTurnForce = ((m_vecTurnSpeed.x * TurnResistance.x) - m_vecTurnSpeed.x);

            m_vecTurnSpeed.y *= TurnResistance.y;
            m_vecTurnSpeed.z *= TurnResistance.z;
            m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeed);

            TurnResistance = fTempTurnForce * m_fTurnMass * GetMatrix().GetUp();

            CVector TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyTurnForce(TurnResistance, TurnOffset);
        }

        // the rise is per frame, so waves stop hitting at high fps: judged over 30 fps frames (the volume
        // kept from the last 30 Hz tick), as at 30 fps
        bool bWaveTick = CTimer::GetTicks30() != 0 || CTimer::GetTimeStepRatio30() >= 1.0f;
        int16 nWaveHit = 0;
        if (bWaveTick)
            nWaveHit = (fVolumeUnderWater - fPrevVolume) * 10000.0f;

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            if (nWaveHit * pBoatHandling->fWaveAudioMult > 200.0f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BOAT_HIT_WAVE, pBoatHandling->fWaveAudioMult * nWaveHit);

            if (nWaveHit > 200)
            {
                CVector vecTemp(0.0f, 0.0f, nWaveHit * 0.001f * m_vecMoveSpeed.MagnitudeSqr());
                if (m_vecMoveSpeed.z + vecTemp.z > pHandling->fBrakeDeceleration)
                    vecTemp.z = pHandling->fBrakeDeceleration - m_vecMoveSpeed.z;
                if (vecTemp.z < 0.0f)
                    vecTemp.z = 0.0f;
                vecTemp += nWaveHit * -0.01f * pHandling->fBrakeBias * GetMatrix().GetForward() * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                vecTemp *= m_fMass;

                ApplyMoveForce(vecTemp);
                ApplyTurnForce(vecTemp, CentreOfBuoyancy);
            }
        }

        // for the splashes: per 30 fps frame, the force is the step's and a remote's step isn't the frame's that draws them
        const float fStep30 = MAX(0.01f, CTimer::GetTimeStepRatio30());
        if (pBoat)
            pBoat->m_fxBuoyancyForce = BuoyancyForce / fStep30;
        else if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile*)this)->GunElevation = BuoyancyForce.Magnitude() / fStep30;            // the Vortex keeps it in GunElevation

        if (bWaveTick)
            fPrevVolume = fVolumeUnderWater;
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        bBoatInWater = false;
    }

    if (pBoat)
        pBoat->m_nBoatFlags.bBoatInWater = bBoatInWater;
}

void CVehicle::ApplyBoatWaterResistance(tBoatHandlingData* pBoatHandling, float fVolumeUnderWater)
{
    CVector vecDeltaV;

    float fWaterResistance = pHandling->fSuspensionForce * 0.001f * fVolumeUnderWater * fVolumeUnderWater * m_fMass;

    if (m_nModelIndex == MODEL_SKIMMER)
        fWaterResistance *= fSeaPlaneWaterResistance;

    float fDragDv = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    fDragDv = (fDragDv * fDragDv + 0.05f) * fWaterResistance;

    fDragDv = 1.0f / ABS(1.0f + fDragDv);

    vecDeltaV.x = CMaths::Pow(pBoatHandling->vecMoveResistance.x * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.y = CMaths::Pow(pBoatHandling->vecMoveResistance.y * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.z = CMaths::Pow(pBoatHandling->vecMoveResistance.z * fDragDv, 0.5f * CTimer::GetTimeStep());

    m_vecMoveSpeed = Multiply3x3(m_vecMoveSpeed, GetMatrix());
    m_vecMoveSpeed.x *= vecDeltaV.x;
    m_vecMoveSpeed.y *= vecDeltaV.y;
    m_vecMoveSpeed.z *= vecDeltaV.z;
    fDragDv = m_vecMoveSpeed.y * (vecDeltaV.y - 1.0f);
    m_vecMoveSpeed = Multiply3x3(GetMatrix(), m_vecMoveSpeed);

    ApplyTurnForce(fDragDv * m_fMass * GetMatrix().GetForward(), -1.0f * GetMatrix().GetUp());

    if (m_vecMoveSpeed.z > 0.0f)
        m_vecMoveSpeed.z *= vecDeltaV.z;
    else
    {
        float fTemp = 1.0f - vecDeltaV.z;
        m_vecMoveSpeed.z *= vecDeltaV.z + fTemp * 0.5;
    }
}

void CVehicle::DoBoatSplashes(float fForceMag)
{
    // on 30 Hz ticks, see FxWheelEmitTimeStep
    if (!CTimer::GetTicks30())
        return;
    // the force is the frame's push of the water, smaller the shorter the frame
    fForceMag /= MAX(0.01f, CTimer::GetTimeStepRatio30());

    float fMoveSpeed = m_vecMoveSpeed.MagnitudeSqr();

    if (fMoveSpeed > 0.05f * 0.05f && GetMatrix().GetUp().z > 0.0f && !TheCamera.GetLookingForwardFirstPerson() && IsVisible())
    {
        CVector camToBoat = GetPosition() - TheCamera.GetPosition();
        camToBoat.z = 0.0f;
        float distToBoat = camToBoat.Magnitude();

        if (distToBoat < 80.0f && CTimer::GetTicks30())            // see FxWheelEmitTimeStep
        {
            fForceMag *= CMaths::Sqrt(fMoveSpeed) * BOAT_SPLASH_FORCE_MULT;

            if (GetModelIndex() == MODEL_SKIMMER)
            {
                fForceMag *= SEAPLANE_SPLASH_FORCE_MULT;
                if (fForceMag > SEAPLANE_SPLASH_FORCE_CAP)
                    fForceMag = SEAPLANE_SPLASH_FORCE_CAP;
            }
            else
            {
                if (fForceMag > BOAT_SPLASH_FORCE_CAP)
                    fForceMag = BOAT_SPLASH_FORCE_CAP;
            }

            if (fForceMag > 0.15f)
            {
                float mult = fForceMag * 0.75f;

                uint8 alpha = mult * 128.0f;
                alpha = MIN(alpha, 64);
                float size = 0.75f + mult * 10.0f;
                float life = 0.3f + mult * 2.0f;
                life *= CGeneral::GetRandomNumberInRange(0.8f, 1.2f);

                if (distToBoat > 50.0f)
                {
                    float fade = (80.0f - distToBoat) / 30.0f;
                    alpha = alpha * fade;
                }

                FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f);
                fxMults.m_alpha = MIN(alpha / 255.0f, 1.0f);
                fxMults.m_size = MIN(size * 0.1f, 1.0f);
                fxMults.m_life = MIN(life * 0.2f, 1.0f);

                CVector bbMin = GetColModel().GetBoundBoxMin();
                CVector bbMax = GetColModel().GetBoundBoxMax();
                float fSidePosMultX = 0.7f;
                float fSidePosMultZ = 0.0f;
                if (GetModelIndex() == MODEL_SKIMMER)
                {
                    static const float SEAPLANE_SPLASH_SIDE_POS_MULT_X = 0.25f;
                    static const float SEAPLANE_SPLASH_SIDE_POS_MULT_Z = 0.85f;
                    fSidePosMultX = SEAPLANE_SPLASH_SIDE_POS_MULT_X;
                    fSidePosMultZ = SEAPLANE_SPLASH_SIDE_POS_MULT_Z;
                }

                CVector splashPosL(bbMin.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosL = GetMatrix() * splashPosL;

                CVector velL;
                velL = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL -= GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velL += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosL, &velL, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);

                CVector splashPosR(bbMax.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosR = GetMatrix() * splashPosR;

                CVector velR;
                velR = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR += GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velR += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosR, &velR, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}

void CVehicle::SetComponentAtomicAlpha(rw::Atomic* pAtomic, int32 nAlpha)
{
    CVisibilityPlugins::SetAtomicAlpha(pAtomic, nAlpha & 0xFF);
}

void CVehicle::UpdateClumpAlpha()
{
    int32 alpha = CVisibilityPlugins::GetClumpAlpha((rw::Clump*)GetRwObject());

    if (m_nVehicleFlags.bFadeOut)
    {
        alpha -= 8;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += 16;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((rw::Clump*)GetRwObject(), alpha);
}

void CVehicle::UpdatePassengerList()
{
    bool bHasPassenger = false;
    if (m_nNumPassengers > 0)
    {
        for (int i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i])
            {
                bHasPassenger = true;
                break;
            }
        }
    }
    if (!bHasPassenger)
        m_nNumPassengers = 0;
}

void CVehicle::AddDamagedVehicleParticles()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return;

    if (m_nHealth < VEHICLE_HEALTH_SMOKING)
    {
        bool bElectric = false;
        if (pHandling->Transmission.m_nEngineType == 'E')
            bElectric = true;

        if (!(m_nHealth < VEHICLE_HEALTH_ON_FIRE) && !m_nPhysicalFlags.bIsInWater)
        {
            rw::Matrix* pParentMat = GetRwMatrix();
            if (m_fxSysEngOverheat == NULL)
            {
                if (pParentMat)
                {
                    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
                    CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
                    if (bElectric)
                        m_fxSysEngOverheat = g_fxMan.CreateFxSystem("overheat_car_electric", (rw::V3d*)&engineOffset, pParentMat, false);
                    else
                        m_fxSysEngOverheat = g_fxMan.CreateFxSystem("overheat_car", (rw::V3d*)&engineOffset, pParentMat, false);
                    if (m_fxSysEngOverheat)
                        m_fxSysEngOverheat->Play();
                }
            }
            if (m_fxSysEngOverheat)
            {
                float ratio = 1.0f - (m_nHealth - VEHICLE_HEALTH_ON_FIRE) * (1.0f / 400.0f);
                m_fxSysEngOverheat->SetConstTime(true, ratio);
                rw::V3d velAdd = m_vecMoveSpeed * 50.0f;
                m_fxSysEngOverheat->SetVelAdd(&velAdd);
            }
            return;
        }
    }
    if (m_fxSysEngOverheat)
    {
        m_fxSysEngOverheat->Kill();
        m_fxSysEngOverheat = NULL;
    }
}

void CVehicle::MakeDirty(CColPoint& WheelColPoint)
{
    if (g_surfaceInfos.IsWater(WheelColPoint.GetSurfaceTypeB()) || CWeather::IsRaining())
    {
        if (nBodyDirtLevel > 1.0f)
            nBodyDirtLevel -= CTimer::GetTimeStep() * 0.01f;
    }
    else if (g_surfaceInfos.MakesCarDirty(WheelColPoint.GetSurfaceTypeB()))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.06f)
            nBodyDirtLevel = MIN(15.0f, nBodyDirtLevel + CTimer::GetTimeStep() * 0.003f);
    }
    else if (g_surfaceInfos.MakesCarClean(WheelColPoint.GetSurfaceTypeB()))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.04f)
        {
            if (nBodyDirtLevel > 4.0f)
                nBodyDirtLevel = MAX(4.0f, nBodyDirtLevel - CTimer::GetTimeStep() * 0.02f);
        }
    }
}

// the first spray returns at once
bool CVehicle::AddWheelDirtAndWater(CColPoint& WheelColPoint, bool bProduceWheelDrops, bool bWheelsSpinning, bool bWheelInWater)
{
    // what the caller does next: burning rubber smoke where this added no particles (or gravel's)
    enum
    {
        ADD_BURNING_RUBBER = 1,
        NO_BURNING_RUBBER = 0
    };

    if (bProduceWheelDrops || g_surfaceInfos.IsSand(WheelColPoint.GetSurfaceTypeB()))
    {
        if (bWheelInWater)
        {
            g_fx.AddWheelSpray(this, WheelColPoint.GetPosition(), bWheelsSpinning, true, m_lightingFromCollision);
            return NO_BURNING_RUBBER;
        }
        else if (g_surfaceInfos.CreatesWheelGrass(WheelColPoint.GetSurfaceTypeB()))
            g_fx.AddWheelGrass(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelGravel(WheelColPoint.GetSurfaceTypeB()))
        {
            g_fx.AddWheelGravel(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
            return ADD_BURNING_RUBBER;
        }
        else if (g_surfaceInfos.CreatesWheelMud(WheelColPoint.GetSurfaceTypeB()))
            g_fx.AddWheelMud(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelDust(WheelColPoint.GetSurfaceTypeB()))
        {
            if (!(CWeather::WetRoads > 0.0f) || !(CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) > 0.5f))
                g_fx.AddWheelDust(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSand(WheelColPoint.GetSurfaceTypeB()))
        {
            if (!(CWeather::WetRoads > 0.0f) || !(CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) > 0.5f))
                g_fx.AddWheelSand(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSpray(WheelColPoint.GetSurfaceTypeB()) && CWeather::WetRoads > 0.4f && !CCullZones::CamNoRain())
            g_fx.AddWheelSpray(this, WheelColPoint.GetPosition(), bWheelsSpinning, false, m_lightingFromCollision);
        else
            return ADD_BURNING_RUBBER;
    }
    return NO_BURNING_RUBBER;
}

// ray traced lights: a burning engine's light, over the flames, its range and colour
static const float RT_ENGINE_FIRE_LIGHT_HEIGHT = 1.0f;
static const float RT_ENGINE_FIRE_LIGHT_RANGE = 16.0f;
static const float RT_ENGINE_FIRE_LIGHT_COLOUR[3] = {2.2f, 1.07f, 0.27f};

void CVehicle::AddRtEngineFireLight()
{
    if (!m_fxSysEngFire || !AreRtLightsEnabled())
        return;
    rw::Matrix mat;
    m_fxSysEngFire->GetCompositeMatrix(&mat);
    CVector vecLight(mat.pos.x, mat.pos.y, mat.pos.z + RT_ENGINE_FIRE_LIGHT_HEIGHT);
    float fBrightness = RtShadowsFlicker((uint32)(uintptr_t)this);
    RtShadowsAddLight(vecLight, RT_ENGINE_FIRE_LIGHT_RANGE, RT_ENGINE_FIRE_LIGHT_COLOUR[0] * fBrightness, RT_ENGINE_FIRE_LIGHT_COLOUR[1] * fBrightness,
                      RT_ENGINE_FIRE_LIGHT_COLOUR[2] * fBrightness, 0.0f);
}

void CVehicle::AddWaterSplashParticles()
{
    // on 30 Hz ticks, see FxWheelEmitTimeStep: each frame they covered the car at a high frame rate
    if (!CTimer::GetTicks30())
        return;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    if (vec.MagnitudeSqr() > 100.0)
        return;

    CColModel* pColModel = &GetColModel();

    // no rain under bridges and roofs: the original only checked the no rain zones
    CVector roofPos = GetPosition();
    roofPos.z += pColModel->GetBoundBoxMax().z + 0.5f;
    if (!CWorld::GetIsLineOfSightClear(roofPos, roofPos + CVector(0.0f, 0.0f, 50.0f), true, false, false, true, false, false, false))
        return;
    CCollisionData* pColData = pColModel->GetCollisionData();
    int32 numTr = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < numTr; i++)
    {
        CVector v1, v2, v3;
        pColData->GetTrianglePoint(v1, pColData->m_pTriangleArray[i].m_nIndex1);
        CVector p1 = GetMatrix() * v1;
        pColData->GetTrianglePoint(v2, pColData->m_pTriangleArray[i].m_nIndex2);
        CVector p2 = GetMatrix() * v2;
        pColData->GetTrianglePoint(v3, pColData->m_pTriangleArray[i].m_nIndex3);
        CVector p3 = GetMatrix() * v3;

        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.02f, 0.0f, 0.03f);

        CVector p12 = p2 - p1;
        CVector p23 = p3 - p2;
        int32 splashCount = 1 + int32(CWeather::Rain * 2.0f);
        for (int32 j = 0; j < splashCount; j++)
        {
            float alpha = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            float beta = CGeneral::GetRandomNumberInRange(0.0f, alpha);
            CVector pos = p1 + alpha * p12 + beta * p23;
            rw::V3d zeroVec = {0.0f, 0.0f, 0.0f};
            g_fx.m_fxSysSplash->AddParticle(&pos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void CVehicle::AddExhaustParticles()
{
    static const float fDoExtraGasCar = 0.5f;
    static const float fDoExhaustLimitCar = 2.5f;

    // emitted per 30 Hz tick, as the wheel particles
    if (m_nFlags.bOffscreen || !CTimer::GetTicks30())
        return;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 256.0f)
        return;
    if (distSqr > 64.0f && !((CTimer::m_FrameCounter30 + GetModelIndex()) & 1))
        return;

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2 = exhaustPos;
    exhaustPos2.x *= -1.0f;
    CMatrix matrix(GetMatrix());

    bool bDoubleExhausts = (pHandling->mFlags & MF_DOUBLE_EXHAUST) != 0;

    if (GetVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)this)->CalculateLeanMatrix();
        matrix = ((CBike*)this)->m_LeanMatrix;

        if (GetModelIndex() == MODEL_FCR900)
        {
            if (m_comp1 == 1 || m_comp1 == 2)
                bDoubleExhausts = true;
        }
        else if (GetModelIndex() == MODEL_NRG500)
        {
            if (m_comp1 == 0 || m_comp1 == 1)
                exhaustPos2 = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
        }
        else if (GetModelIndex() == MODEL_BF400)
        {
            if (m_comp1 == 2)
                bDoubleExhausts = true;
        }
    }

    if (exhaustPos != CVector(0.0f, 0.0f, 0.0f))
    {
        CVector prtVel;
        prtVel.z = 0.0f;

        if (DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) < 0.05f)
        {
            float speed = CGeneral::GetRandomNumberInRange(-1.8f, -0.9f);
            prtVel.x = GetMatrix().GetForward().x * speed;
            prtVel.y = GetMatrix().GetForward().y * speed;
        }
        else
        {
            prtVel.x = m_vecMoveSpeed.x * 30.0f;
            prtVel.y = m_vecMoveSpeed.y * 30.0f;
        }

        CVector pos1 = matrix * exhaustPos;
        CVector pos2;

        bool inWater1 = false;
        bool inWater2 = false;
        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(pos1.x, pos1.y, pos1.z, &waterLevel, true, NULL))
            {
                if (waterLevel >= pos1.z)
                    inWater1 = true;
            }
        }

        if (bDoubleExhausts)
        {
            pos2 = matrix * exhaustPos2;
            if (m_nPhysicalFlags.bForceFullWaterCheck)
            {
                float waterLevel;
                if (CWaterLevel::GetWaterLevel(pos2.x, pos2.y, pos2.z, &waterLevel, true, NULL))
                {
                    if (waterLevel >= pos2.z)
                        inWater2 = true;
                }
            }
        }

        if ((GetGasPedal() + 1.1f) * CGeneral::GetRandomNumberInRange(1.0f, 3.0f) > fDoExhaustLimitCar)
        {
            float fSpeed = m_vecMoveSpeed.Magnitude();
            float alpha = MAX(0.0f, 0.25f - fSpeed * 0.5f);
            float life = MAX(0.0f, 0.2f - fSpeed * 0.5f);

            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, alpha, 0.2f, 1.0f, life);

            for (int i = 0; i < 2; i++)
            {
                if (inWater1)
                {
                    fxMults.m_alpha = alpha * 0.5f;
                    fxMults.m_size = 0.6f;
                    g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                }
                else
                    g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);

                if (bDoubleExhausts)
                {
                    if (inWater2)
                    {
                        fxMults.m_alpha = alpha * 0.5f;
                        fxMults.m_size = 0.6f;
                        g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                    else
                        g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                }

                if (GetGasPedal() > fDoExtraGasCar && m_nCurrentGear < 3)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                    {
                        if (inWater1)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                    else if (bDoubleExhausts)
                    {
                        if (inWater2)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                }
            }
        }
    }
}

uint32 CVehicle::AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed, CColPoint* pColPoint, CVector* pVecPos, float fOutsideVec,
                                         int32 nWheelIndex, uint32 nSkidmarkType, bool* pBloody, uint32 nOptionFlags)
{
    CVehicle* pPlayerVehicle = FindPlayerVehicle();

    if (m_nFlags.bOffscreen)
        return 0;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 625.0f && !m_nVehicleFlags.bAlwaysSkidMarks)
        return 0;

    // on 30 Hz ticks, see FxWheelEmitTimeStep
    const bool bEmitTick = CTimer::GetTicks30() != 0;
    bool doRubberParticles = bEmitTick;
    if (distSqr > 400.0f)
    {
        if ((CTimer::m_FrameCounter30 + GetModelIndex()) & 3)
            doRubberParticles = false;
    }
    else if (distSqr > 64.0f || !pPlayerVehicle)
    {
        if ((CTimer::m_FrameCounter30 + GetModelIndex()) & 1)
            doRubberParticles = false;
    }

    if (fSusRatio >= VEHICLE_BILLS_EXTENSION_LIMIT)
        return 0;

    bool wheelInWater = false;
    if (g_surfaceInfos.IsWater(pColPoint->GetSurfaceTypeB()))
        wheelInWater = true;
    else if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(pVecPos->x, pVecPos->y, pVecPos->z, &waterLevel, true, NULL))
        {
            if (waterLevel >= pVecPos->z)
                wheelInWater = true;
        }
    }

    bool bProduceWheelDrops = fSpeed < 1.0f;

    if (nWheelStatus == DT_WHEEL_BURST && (fSpeed > 0.1f || nWheelState == WS_SPINNING) && g_surfaceInfos.GetFrictionEffect(pColPoint->GetSurfaceTypeB()) == FRICTION_FX_SPARKS)
    {
        CVector sparkVel = m_vecMoveSpeed * -50.0f;
        sparkVel.z += 2.5f;
        float numParticles = fSpeed * 32.0f;
        if (nWheelState == WS_SPINNING && fSpeed < 0.2f)
        {
            sparkVel = GetMatrix().GetForward() * GetGasPedal() * -12.0f;
            sparkVel.z += 2.5f;
            numParticles = 10.0f;
        }
        CVector sparkDir = sparkVel;
        float sparkSpeed = sparkDir.NormaliseAndMag();
        if (bEmitTick)
            g_fx.AddSparks(*pVecPos, sparkDir, sparkSpeed, (int32)numParticles, m_vecMoveSpeed, true, 0.1f, 0.3f);
        // ray traced lights: the rim's sparks flash
        RtShadowsAddSpark(*pVecPos, pColPoint->GetNormal(), this);
        AudioEngine.ReportCollision(this, FindPlayerPed(0), pColPoint->GetSurfaceTypeA(), pColPoint->GetSurfaceTypeB(), *pVecPos, NULL, 1.0f, 1.0f, false, true);
    }

    // once a pair
    if (nWheelIndex < INNER_WHEEL_INDEX)
        MakeDirty(*pColPoint);

    switch (nWheelState)
    {
        case WS_SPINNING:
            if (AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, true, wheelInWater) && doRubberParticles)
            {
                FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 1.0f, 1.0f, 0.5f);
                if (m_vecMoveSpeed.Magnitude() > 0.15f)
                {
                    fxMults.m_alpha = 0.3f;
                    fxMults.m_size = 0.5f;
                }
                int32 vehicleType = GetVehicleType();
                if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
                    fxMults.m_size *= 0.5f;
                else if (vehicleType == VEHICLE_TYPE_BMX)
                {
                    fxMults.m_size *= 0.2f;
                    fxMults.m_life *= 0.3f;
                }
                float absGasPedal = CMaths::Abs(m_fGasPedal);
                rw::V3d vel;
                vel.x = CGeneral::GetRandomNumberInRange(0.0f, m_vecMoveSpeed.x * absGasPedal * -30.0f);
                vel.y = CGeneral::GetRandomNumberInRange(0.0f, m_vecMoveSpeed.y * absGasPedal * -30.0f);
                vel.z = RANDOM_IN_RANGE(0.0f, 0.8f);
                fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                g_fx.m_fxSysSmoke2->AddParticle(pVecPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
            }
            if (nWheelStatus != DT_WHEEL_BURST)
            {
                CVector wheelPos = *pVecPos;
                if (GetModelIndex() == MODEL_QUAD)
                {
                    if (nWheelIndex < 2)
                        wheelPos += GetMatrix().GetRight() * 0.15f;
                    else
                        wheelPos -= GetMatrix().GetRight() * 0.15f;
                }
                if (!wheelInWater)
                    CSkidmarks::RegisterOne((uintptr_t)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x, GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                            FindWheelWidth(nWheelIndex & 1));
            }
            break;
        case WS_SKIDDING:
            if (nOptionFlags & 4)
                break;
            if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) && doRubberParticles)
            {
                FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
                rw::V3d vel = {0.0f, 0.0f, 0.5f};
                float particlesPerMeter = 2.0f;
                int32 vehicleType = GetVehicleType();
                if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
                {
                    fxMults.m_size *= 0.5f;
                    particlesPerMeter = 3.0f;
                }
                else if (vehicleType == VEHICLE_TYPE_BMX)
                {
                    fxMults.m_size *= 0.2f;
                    fxMults.m_life *= 0.3f;
                    particlesPerMeter = 3.0f;
                }
                CVector moveVec = m_vecMoveSpeed * FxWheelEmitTimeStep();
                float vehSpeed = moveVec.Magnitude();
                int32 numParticles = MAX(1, (int32)(particlesPerMeter * vehSpeed));
                for (int32 i = 0; i < numParticles; i++)
                {
                    fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                    fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                    CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                }
            }
            if (nWheelStatus != DT_WHEEL_BURST)
            {
                CVector wheelPos = *pVecPos;
                if (GetModelIndex() == MODEL_QUAD)
                {
                    if (nWheelIndex < 2)
                        wheelPos += GetMatrix().GetRight() * 0.15f;
                    else
                        wheelPos -= GetMatrix().GetRight() * 0.15f;
                }
                if (!wheelInWater)
                    CSkidmarks::RegisterOne((uintptr_t)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x, GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                            FindWheelWidth(nWheelIndex & 1));
            }
            break;
        case WS_LOCKED:
            if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) && doRubberParticles)
            {
                FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
                rw::V3d vel = {0.0f, 0.0f, 0.5f};
                float particlesPerMeter = 2.0f;
                int32 vehicleType = GetVehicleType();
                if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
                {
                    fxMults.m_size *= 0.5f;
                    particlesPerMeter = 3.0f;
                }
                else if (vehicleType == VEHICLE_TYPE_BMX)
                {
                    fxMults.m_size *= 0.2f;
                    fxMults.m_life *= 0.3f;
                    particlesPerMeter = 3.0f;
                }
                CVector moveVec = m_vecMoveSpeed * FxWheelEmitTimeStep();
                float vehSpeed = moveVec.Magnitude();
                int32 numParticles = MAX(1, (int32)(particlesPerMeter * vehSpeed));
                for (int32 i = 0; i < numParticles; i++)
                {
                    fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                    fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                    CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, FX_NO_ZROT, m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                }
            }
            if (nWheelStatus != DT_WHEEL_BURST)
            {
                CVector wheelPos = *pVecPos;
                if (GetModelIndex() == MODEL_QUAD)
                {
                    if (nWheelIndex < 2)
                        wheelPos += GetMatrix().GetRight() * 0.15f;
                    else
                        wheelPos -= GetMatrix().GetRight() * 0.15f;
                }
                if (!wheelInWater)
                    CSkidmarks::RegisterOne((uintptr_t)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x, GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                            FindWheelWidth(nWheelIndex & 1));
            }
            break;
        default:
            if (fSpeed > 0.03f)
                AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater);
            if (((m_nVehicleFlags.bAlwaysSkidMarks && (nWheelIndex & 1) && m_vecMoveSpeed.Magnitude2D() > 0.04f) || *pBloody || (nOptionFlags & 2)) &&
                nWheelStatus != DT_WHEEL_BURST)
            {
                CVector wheelPos = *pVecPos;
                if (GetModelIndex() == MODEL_QUAD)
                {
                    if (nWheelIndex < 2)
                        wheelPos += GetMatrix().GetRight() * 0.15f;
                    else
                        wheelPos -= GetMatrix().GetRight() * 0.15f;
                }
                if (!wheelInWater)
                    CSkidmarks::RegisterOne((uintptr_t)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x, GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                            FindWheelWidth(nWheelIndex & 1));
            }
            break;
    }
    return 0;
}

bool CVehicle::GetSpecialColModel()
{
    int32 i;

    if (m_nSpecialColModel > -1 && m_aSpecialColVehicle[m_nSpecialColModel] == this)
        return true;

    for (i = 0; i < NUM_SPECIAL_COL_MODELS; i++)
    {
        if (m_aSpecialColVehicle[i] == NULL)
        {
            m_nSpecialColModel = i;
            m_nPhysicalFlags.bUsingSpecialColModel = true;
            m_aSpecialColVehicle[i] = this;
            RegisterReference((CEntity**)&m_aSpecialColVehicle[i]);
            CCollision::RemoveTrianglePlanes(&m_aSpecialColModel[i]);
            if (m_aSpecialColModel[i].GetCollisionData() == NULL)
                m_aSpecialColModel[i].AllocateData();
            m_aSpecialColModel[i] = CModelInfo::GetColModel(m_nModelIndex);
            m_aSpecialHydraulicData[i].fJackedUpper = 100.0f;
            m_aSpecialHydraulicData[i].aScriptControl[0] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[1] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[2] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[3] = 0.0f;
            return true;
        }
    }
    return false;
}

// silentpatch: the radio change animation on the right arm and head only, the rest of the body kept to the vehicle's
// sitting animation
static void LimitRadioAnimToRightArm(CAnimBlendAssociation* pAnim, bool bNotPartial)
{
    if (!pAnim)
        return;

    for (int32 i = 0; i < pAnim->GetNumNodes(); i++)
    {
        CAnimBlendNode* pNode = pAnim->GetNode(i);
        CAnimBlendSequence* pSequence = pNode->GetSequence();
        if (!pSequence || !pSequence->HasBoneTag())
            continue;

        switch (pSequence->GetBoneTag())
        {
            case BONETAG_HEAD:
            case BONETAG_R_CLAVICLE:
            case BONETAG_R_UPPERARM:
            case BONETAG_R_FOREARM:
            case BONETAG_R_HAND:
            case BONETAG_R_FINGERS:
            case BONETAG_R_FINGER01:
            case BONETAG_R_BREAST:
                break;
            default:
                pNode->SetSequence(NULL);
                break;
        }
    }

    if (bNotPartial)
        pAnim->ClearFlag(ABA_FLAG_ISPARTIAL);
}

void CVehicle::ProcessDrivingAnims(CPed* pPed, bool playRadioAnim)
{
    if (m_nFlags.bOffscreen)
        return;

    if (!pPed->IsPlayer())
        return;

    CAnimBlendAssociation* pAnimRadio = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_RADIO);
    // silentpatch: no reaching for a radio from the kart
    if (playRadioAnim && !RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_SIT_KART))
    {
        pAnimRadio = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_RADIO, 4.0f);
        // standing at a boat's wheel it's not added on top, so the hand doesn't reach as far
        LimitRadioAnimToRightArm(pAnimRadio, RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_BOAT_DRIVE) != NULL);
    }

    if (pAnimRadio)
        return;

    float vehSpeed = m_vecMoveSpeed.Magnitude();

    AnimationId* pAnimIds;
    if (m_nVehicleFlags.bLowVehicle)
        pAnimIds = aDriveAnimIdsLow;
    else if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT && !(pHandling->mFlags & MF_SIT_IN_BOAT))
        pAnimIds = aDriveAnimIdsBoat;
    else if (CVehicleAnimGroupData::UseKartDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsKart;
    else if (CVehicleAnimGroupData::UseTruckDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsTruck;
    else if (CStats::GetStatValue(DRIVING_SKILL) >= 100.0f)
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsPro;
        else
            pAnimIds = aDriveAnimIdsProSlow;
    }
    else if (CStats::GetStatValue(DRIVING_SKILL) >= 50.0f)
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsStd;
        else
            pAnimIds = aDriveAnimIdsStdSlow;
    }
    else
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsBad;
        else
            pAnimIds = aDriveAnimIdsBadSlow;
    }

    CAnimBlendAssociation* pAnimDrive;
    CAnimBlendAssociation* pAnimLeft;
    CAnimBlendAssociation* pAnimRight;
    CAnimBlendAssociation* pAnimRev;
    CAnimBlendAssociation* pAnimDriveBy;
    float fBlendAmount;

    pAnimDrive = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, pAnimIds[0]);
    pAnimLeft = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, pAnimIds[1]);
    pAnimRight = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, pAnimIds[2]);
    pAnimRev = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, pAnimIds[3]);

    if (pAnimDrive == NULL)
    {
        if (RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_SIT))
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[0], 4.0f);
        return;
    }

    if (pAnimDrive->GetBlendAmount() < 1.0f)
        return;

    const SPlayerAim aim = pPed->GetAim();
    if (pAnimRev && aim.nMode == CCam::MODE_1STPERSON && aim.nLookDirection == LOOKING_LEFT)
        pAnimRev->SetBlendDelta(-1000.0f);

    pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT_LO);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT_LO);

    if (!m_nVehicleFlags.bLowVehicle && m_fGasPedal < 0.0f && !pAnimDriveBy && GetVehicleAppearance() != APR_HELI && GetVehicleAppearance() != APR_PLANE)
    {
        if (aim.nMode == CCam::MODE_1STPERSON && aim.nLookDirection == LOOKING_LEFT)
            return;

        if (pAnimRev == NULL || (pAnimRev->GetBlendAmount() < 1.0f && pAnimRev->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[3], 4.0f);
    }
    else
    {
        if (m_fSteerAngle == 0.0f || pAnimDriveBy)
        {
            if (pAnimLeft)
                pAnimLeft->SetBlendDelta(-4.0f);
            if (pAnimRight)
                pAnimRight->SetBlendDelta(-4.0f);
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else if (m_fSteerAngle > 0.0f)
        {
            fBlendAmount = m_fSteerAngle / 0.61f;
            if (fBlendAmount < 0.0f)
                fBlendAmount = 0.0f;
            else if (fBlendAmount > 1.0f)
                fBlendAmount = 1.0f;
            if (pAnimRight)
            {
                pAnimRight->SetBlendAmount(0.0f);
                pAnimRight->SetBlendDelta(0.0f);
            }
            if (pAnimLeft == NULL)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[1], 4.0f);
            else
            {
                pAnimLeft->SetBlendAmount(fBlendAmount);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else
        {
            fBlendAmount = m_fSteerAngle / -0.61f;
            if (fBlendAmount < 0.0f)
                fBlendAmount = 0.0f;
            else if (fBlendAmount > 1.0f)
                fBlendAmount = 1.0f;
            if (pAnimLeft)
            {
                pAnimLeft->SetBlendAmount(0.0f);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            if (pAnimRight == NULL)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[2], 4.0f);
            else
            {
                pAnimRight->SetBlendAmount(fBlendAmount);
                pAnimRight->SetBlendDelta(0.0f);
            }
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
    }
}

void CVehicle::SetGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags |= nGettingIn;
}

void CVehicle::SetGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags |= nGettingOut;
}

void CVehicle::ClearGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags &= ~nGettingIn;
}

void CVehicle::ClearGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags &= ~nGettingOut;
}

void CVehicle::SetWindowOpenFlag(uint8 nDoor)
{
    rw::Frame* pFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, nDoor);
    if (pFrame)
        FORLIST(lnk, pFrame->objectList) if (!CVehicleModelInfo::SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTRENDERALPHA)) break;
}

void CVehicle::ClearWindowOpenFlag(uint8 nDoor)
{
    rw::Frame* pFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, nDoor);
    if (pFrame)
        FORLIST(lnk, pFrame->objectList) if (!CVehicleModelInfo::ClearAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTRENDERALPHA)) break;
}

int32 CVehicle::AddVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId);
    int32 replacing = -1;

    if (!SetVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId(), replacing))
    {
        int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
        int32 id = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
        {
            replacing = GetReplacementUpgrade(id);
            AddReplacementUpgrade(modelId, id);
            if (id == 2)
            {
                CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
                m_wheelScale = pVehicleModelInfo->m_wheelScale;
                AddReplacementUpgrade(modelId, CAR_WHEEL_LF);
                AddReplacementUpgrade(modelId, CAR_WHEEL_RR);
                AddReplacementUpgrade(modelId, CAR_WHEEL_LR);
                // 6-wheelers' middle axle too, not the rhino, its middle wheels are hidden
                if (GetModelIndex() != MODEL_RHINO)
                {
                    if (CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, CAR_WHEEL_RM))
                        AddReplacementUpgrade(modelId, CAR_WHEEL_RM);
                    if (CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, CAR_WHEEL_LM))
                        AddReplacementUpgrade(modelId, CAR_WHEEL_LM);
                }
                if (GetVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CAutomobile* pCar = (CAutomobile*)this;
                    if (modelId == MODEL_WHEEL_OR1)
                        pCar->hFlagsLocal |= HF_OFFROAD_ABILITIES;
                    else if (!(pCar->pHandling->hFlags & HF_OFFROAD_ABILITIES))
                        pCar->hFlagsLocal &= ~HF_OFFROAD_ABILITIES;
                }
            }
        }
        else
        {
            replacing = GetUpgrade(id);
            AddUpgrade(modelId, id);
        }
        if (modelId2 != -1)
        {
            pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId2);
            id = pUpgradeInfo->GetUpgradeId();
            if (pUpgradeInfo->GetIsReplacementUpgrade())
                AddReplacementUpgrade(modelId2, id);
            else
                AddUpgrade(modelId2, id);
        }
    }

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        if (m_upgrades[i] == replacing)
            m_upgrades[i] = -1;
        if (m_upgrades[i] == -1)
        {
            m_upgrades[i] = modelId;
            modelId = -1;
        }
    }
    return replacing;
}

void CVehicle::RemoveVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId);

    if (ClearVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId()))
        return;

    int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
    int32 id = pUpgradeInfo->GetUpgradeId();
    if (pUpgradeInfo->GetIsReplacementUpgrade())
    {
        RemoveReplacementUpgrade(id);
        if (id == CAR_WHEEL_RF)
        {
            m_wheelScale = 1.0f;
            RemoveReplacementUpgrade(CAR_WHEEL_LF);
            RemoveReplacementUpgrade(CAR_WHEEL_RR);
            RemoveReplacementUpgrade(CAR_WHEEL_LR);
            if (GetModelIndex() != MODEL_RHINO)
            {
                if (CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, CAR_WHEEL_RM))
                    RemoveReplacementUpgrade(CAR_WHEEL_RM);
                if (CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, CAR_WHEEL_LM))
                    RemoveReplacementUpgrade(CAR_WHEEL_LM);
            }
        }
    }
    else
        RemoveUpgrade(id);
    if (modelId2 != -1)
    {
        pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId2);
        id = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
            RemoveReplacementUpgrade(id);
        else
            RemoveUpgrade(id);
    }

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        if (m_upgrades[i] == modelId)
            m_upgrades[i] = -1;
    }
}

bool CVehicle::SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32& replacing)
{
    if (upgrade == VEH_UPGRADE_HYDRAULICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            replacing = modelId;
        hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
        m_nNoOfStaticFrames = 0;
        m_vecMoveSpeed.z = 0.0f;
        return true;
    }
    if (upgrade == VEH_UPGRADE_STEREO)
    {
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == 0 && !m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 1)
                return true;
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 0)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 1;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 2)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 0;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = true;
        }
        else
            replacing = modelId;
        return true;
    }
    if (upgrade == VEH_UPGRADE_NITRO && GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        int8 nBoosts = 2;
        if (modelId == MODEL_NTO_B_L)
            nBoosts = 5;
        else if (modelId == MODEL_NTO_B_TW)
            nBoosts = 10;
        if (hFlagsLocal & HF_NOS_INSTALLED)
            replacing = MODEL_NTO_B_S;
        ((CAutomobile*)this)->NitrousControl(nBoosts);
        CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
        UpgradePosnDesc* pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
        if (pUpgradeDesc->parentCompId < 0)
            return true;
    }
    return false;
}

bool CVehicle::ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade)
{
    if (upgrade == VEH_UPGRADE_HYDRAULICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED && m_nSpecialColModel > -1)
        {
            m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
            m_nSpecialColModel = -1;
            SetupSuspensionLines();
            m_nNoOfStaticFrames = 0;
            m_vecMoveSpeed.z = 0.02f;
        }
        hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
        return true;
    }
    if (upgrade == VEH_UPGRADE_STEREO)
    {
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == 0 && m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 0)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 2;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 1)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 0;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = false;
        }
        return true;
    }
    if (upgrade == VEH_UPGRADE_NITRO && GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        ((CAutomobile*)this)->NitrousControl(-1);
        CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
        UpgradePosnDesc* pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
        if (pUpgradeDesc->parentCompId < 0)
            return true;
    }
    return false;
}

rw::Atomic* RemoveUpgradeCB(rw::Atomic* pAtomic, void* data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if ((int32)(intptr_t)data == upgrade && !pUpgradeInfo->GetIsReplacementUpgrade())
        {
            CBaseModelInfo* pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            rw::Frame* pFrame = pAtomic->getFrame();
            pAtomic->clump->removeAtomic(pAtomic);
            pAtomic->destroy();
            pFrame->destroy();
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pAtomic;
}

rw::Atomic* FindUpgradeCB(rw::Atomic* pAtomic, void* data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        RwObjectIdAssoc* pAssoc = (RwObjectIdAssoc*)data;
        CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if (pAssoc->id == upgrade)
        {
            pAssoc->pObject = (rw::Object*)pAtomic;
            return NULL;
        }
    }
    return pAtomic;
}

rw::Object* RemoveObjectsCB(rw::Object* pObject, void* pData)
{
    if (pObject->type == rw::Atomic::ID)
    {
        rw::Atomic* pAtomic = (rw::Atomic*)pObject;
        *(int32*)pData = CVisibilityPlugins::GetAtomicId(pAtomic);
        if (!(*(int32*)pData & VEHICLE_ATOMIC_UPGRADE))
        {
            CBaseModelInfo* pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            rw::Frame* pFrame = pAtomic->getFrame();
            pAtomic->clump->removeAtomic(pAtomic);
            pAtomic->destroy();
            if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0)
                pFrame->destroy();
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pObject;
}

rw::Frame* RemoveObjectsCB(rw::Frame* pFrame, void* pData)
{
    FORLIST(lnk, pFrame->objectList) if (!RemoveObjectsCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pData)) break;
    pFrame->forAllChildren(RemoveObjectsCB, pData);
    return pFrame;
}

rw::Object* CopyObjectsCB(rw::Object* pObject, void* pData)
{
    if (pObject->type == rw::Atomic::ID)
    {
        rw::Atomic* pAtomic = ((rw::Atomic*)pObject)->clone();
        rw::Frame* pFrame = (rw::Frame*)pData;
        gpClumpToAddTo->addAtomic(pAtomic);
        pAtomic->setFrame(pFrame);
    }
    return pObject;
}

rw::Object* FindReplacementUpgradeCB(rw::Object* pObject, void* data)
{
    if (pObject->type == rw::Atomic::ID)
    {
        rw::Atomic* pAtomic = (rw::Atomic*)pObject;
        if (!(CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE))
        {
            RwObjectIdAssoc* pAssoc = (RwObjectIdAssoc*)data;

            if (CVisibilityPlugins::GetModelInfoIndex(pAtomic) != -1)
            {
                pAssoc->pObject = pObject;
                return NULL;
            }
        }
    }
    return pObject;
}

rw::Atomic* RemoveAllUpgradesCB(rw::Atomic* pAtomic, void* pData)
{
    CBaseModelInfo* pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
    if (pModel)
    {
        pAtomic->clump->removeAtomic(pAtomic);
        pAtomic->destroy();
        pModel->RemoveRef();
    }
    return pAtomic;
}

rw::Atomic* CVehicle::CreateUpgradeAtomic(CBaseModelInfo* pUpgradeModel, const UpgradePosnDesc* pUpgradeDesc, rw::Frame* pParentFrame, bool bDamaged)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    rw::Atomic* pAtomic = (rw::Atomic*)pUpgradeModel->CreateInstance();
    rw::Frame* pFrame = pAtomic->getFrame();
    rw::Matrix* pMatrix = (&pFrame->matrix);
    pUpgradeDesc->quat.Get(pMatrix);
    pMatrix->pos = *(const rw::V3d*)&pUpgradeDesc->posn;
    pMatrix->update();
    ((rw::Clump*)m_pRwObject)->addAtomic(pAtomic);
    pParentFrame->addChild(pFrame);
    pUpgradeModel->AddRef();
    if (!bDamaged)
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_OK);
    else
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_UPGRADE);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DONTCULL);
    bool hasAlpha = false;
    for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        if (!CVehicleModelInfo::HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
            break;
    if (hasAlpha)
    {
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_ALPHA);
    }
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddUpgrade(int32 modelId, int32 upgrade)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CBaseModelInfo* pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    UpgradePosnDesc* pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor((VehicleUpgradePosn)upgrade);
    rw::Frame* pParentFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, pUpgradeDesc->parentCompId);

    RemoveUpgrade(upgrade);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, false);

    if (pUpgradeDesc->parentCompId == 1)
        return;

    if (upgrade == VEH_UPGRADE_BONNET && pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_LEFT && pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_RIGHT && pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_SPOILER && pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED);
    else if (upgrade == VEH_UPGRADE_FRONTLIGHTS && pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, true);

    if (pParentFrame)
        SetComponentVisibility(pParentFrame, 1);

    CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade((rw::Clump*)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->GetUsedCarPlateDesign());
}

void CVehicle::RemoveUpgrade(int32 upgrade)
{
    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!RemoveUpgradeCB(rw::Atomic::fromClump(lnk), (void*)(intptr_t)upgrade)) break;
}

int32 CVehicle::GetUpgrade(int32 upgrade)
{
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = upgrade;
    upgradeAssoc.pObject = NULL;
    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!FindUpgradeCB(rw::Atomic::fromClump(lnk), &upgradeAssoc)) break;
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((rw::Atomic*)upgradeAssoc.pObject);
    switch (upgrade)
    {
        case VEH_UPGRADE_HYDRAULICS:
            if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
                return MODEL_HYDRALICS;
            break;
        case VEH_UPGRADE_STEREO:
            if (m_nVehicleFlags.bUpgradedStereo)
                return MODEL_STEREO;
            break;
        case VEH_UPGRADE_NITRO:
            if (hFlagsLocal & HF_NOS_INSTALLED)
                return MODEL_NTO_B_S;
            break;
    }
    return -1;
}

rw::Atomic* CVehicle::CreateReplacementAtomic(CBaseModelInfo* pUpgradeModel, rw::Frame* pParentFrame, int32 flags, bool bDamaged, bool bCreateFrame)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    rw::Atomic* pAtomic = (rw::Atomic*)pUpgradeModel->CreateInstance();
    pUpgradeModel->AddRef();
    rw::Frame* pFrame = pAtomic->getFrame();
    ((rw::Clump*)m_pRwObject)->addAtomic(pAtomic);
    if (bCreateFrame)
    {
        rw::Matrix* pMatrix = (&pFrame->matrix);
        pMatrix->setIdentity();
        pMatrix->update();
        CVisibilityPlugins::SetFrameHierarchyId(pFrame, 0);
        pParentFrame->addChild(pFrame);
    }
    else
    {
        pAtomic->setFrame(pParentFrame);
        pFrame->destroy();
    }
    CVisibilityPlugins::SetAtomicId(pAtomic, flags & ~VEHICLE_ATOMIC_MASK);
    if (bDamaged)
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    else
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);
    bool hasAlpha = false;
    for (rw::int32 i_ = 0; i_ < pAtomic->geometry->matList.numMaterials; i_++)
        if (!CVehicleModelInfo::HasAlphaMaterialCB(pAtomic->geometry->matList.materials[i_], &hasAlpha))
            break;
    if (hasAlpha)
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddReplacementUpgrade(int32 modelId, int32 component)
{
    rw::Frame* pParentFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CBaseModelInfo* pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, false);
    if (component == CAR_EXHAUST)
    {
        if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
        {
            rw::Atomic* pExtraAtomic = CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, true);
            rw::Frame* pFrame = pExtraAtomic->getFrame();
            rw::Matrix* pMatrix = (&pFrame->matrix);
            float xOffset = pParentFrame->matrix.pos.x;
            pMatrix->pos.x = xOffset * -2.0f;
            pMatrix->update();
        }
    }
    else if (component == CAR_BUMPFRONT || component == CAR_BUMPREAR)            // the number plates
    {
        CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
        CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade((rw::Clump*)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->GetUsedCarPlateDesign());
    }
    if (pUpgradeModel->AsDamageAtomicModelInfoPtr())
    {
        CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, true, false);
        if (pParentFrame)
            SetComponentVisibility(pParentFrame, VEHICLE_ATOMIC_OK);
    }
}

void CVehicle::RemoveReplacementUpgrade(int32 component)
{
    rw::Frame* pParentFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    rw::Frame* pOrigFrame = CClumpModelInfo::GetFrameFromId(pModelInfo->GetClump(), component);
    gpClumpToAddTo = (rw::Clump*)m_pRwObject;
    FORLIST(lnk, pOrigFrame->objectList) if (!CopyObjectsCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pParentFrame)) break;
}

int32 CVehicle::GetReplacementUpgrade(int32 component)
{
    rw::Frame* pParentFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)m_pRwObject, component);
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = component;
    upgradeAssoc.pObject = NULL;
    FORLIST(lnk, pParentFrame->objectList) if (!FindReplacementUpgradeCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), &upgradeAssoc)) break;
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((rw::Atomic*)upgradeAssoc.pObject);
    return -1;
}

void CVehicle::RemoveAllUpgrades()
{
    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!RemoveAllUpgradesCB(rw::Atomic::fromClump(lnk), NULL)) break;
    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        m_upgrades[i] = -1;
}

void CVehicle::DeleteRwObjectForRefresh(CModRefresh& saved)
{
    saved.remapTxdIndex = m_newRemapTxdIndex != -1 ? m_newRemapTxdIndex : m_remapTxdIndex;
    memcpy(saved.upgrades, m_upgrades, sizeof(saved.upgrades));
    saved.pPlateTexture = pCustomPlateTexture;
    pCustomPlateTexture = NULL;
    DeleteRwObject();
}

void CVehicle::CreateRwObjectAfterRefresh(const CModRefresh& saved)
{
    // a hidden vehicle's clump is made all the same, its nodes need one
    bool bVisible = m_nFlags.bIsVisible;
    m_nFlags.bIsVisible = true;
    SetModelIndex(m_nModelIndex);
    m_nFlags.bIsVisible = bVisible;

    // the plate it had, not the model's new one
    CustomCarPlate_TextureDestroy();
    pCustomPlateTexture = saved.pPlateTexture;
    SetupSuspensionLines();

    // PreRender takes the remap again once it's loaded, the colour stays
    if (saved.remapTxdIndex != -1)
    {
        m_nVehicleFlags.bDontSetColourWhenRemapping = true;
        SetRemapTexDictionary(saved.remapTxdIndex);
    }

    memcpy(m_upgrades, saved.upgrades, sizeof(m_upgrades));
    SetupUpgradesAfterLoad();
}

void CVehicle::SetupUpgradesAfterLoad()
{
    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        int16 upgrade = m_upgrades[i];
        if (upgrade != -1)
        {
            m_upgrades[i] = -1;
            AddVehicleUpgrade(upgrade);
        }
    }
}

void CVehicle::UpdateWinch()
{
    if (WinchType == WINCHTYPE_NONE)
        return;

    uintptr_t RopeID = (uintptr_t)this + 29;
    uint32 FixedAtNode = 0;

    float RopeZOffset;
    if (WinchType == WINCHTYPE_RCHELI)
        RopeZOffset = -0.2f;
    else
        RopeZOffset = -0.6f;

    int32 RopeIndex = CRopes::FindRope(RopeID);
    if (RopeIndex >= 0)
    {
        RopeZOffset += CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                       (float)((int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f)) * CRopes::aRopes[RopeIndex].m_SegmentLength;
        FixedAtNode = (uint32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f);
    }
    CVector RopeBase = GetMatrix() * CVector(0.0f, 0.0f, RopeZOffset);
    CRopes::RegisterRope(RopeID, WinchType, RopeBase, false, FixedAtNode, true, this, 20000);
}

void CVehicle::ReleasePickedUpEntityWithWinch()
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this + 29);
    if (RopeIndex >= 0)
        CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}

CPhysical* CVehicle::QueryPickedUpEntityWithWinch()
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this + 29);
    return RopeIndex >= 0 ? CRopes::aRopes[RopeIndex].m_pWinchCarriedObject : NULL;
}

bool CVehicle::GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y + 1.0f;
        vecResult.z = 0.0f;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    return false;
}

bool CVehicle::GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y - 1.0f;
        vecResult.z = 0.0f;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    return false;
}

void CVehicle::UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

    if (m_pTowingVehicle == NULL || GetStatus() != STATUS_TRAILER || !GetTowHitchPos(vecTowHitchPos, true, m_pTowingVehicle) ||
        !m_pTowingVehicle->GetTowBarPos(vecTowBarPos, true, this))
    {
        BreakTowLink();
        return;
    }

    CVector vecDelta = vecTowBarPos - vecTowHitchPos;

    if (vecDelta.Magnitude() > TOW_TRAILER_MAX_POS_DIFF * CMaths::Max(CTimer::GetTimeStep(), 0.7f) ||
        DotProduct(m_pTowingVehicle->GetMatrix().GetForward(), GetMatrix().GetForward()) < -0.3f || DotProduct(m_pTowingVehicle->GetMatrix().GetUp(), GetMatrix().GetUp()) < 0.0f)
    {
        BreakTowLink();
        return;
    }

    if ((m_pTowingVehicle->GetModelIndex() == MODEL_TOWTRUCK || m_pTowingVehicle->GetModelIndex() == MODEL_TRACTOR) &&
        ((CAutomobile*)m_pTowingVehicle)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= GetPosition();
    vecTowBarPos -= m_pTowingVehicle->GetPosition();

    CVector vecTowHitchVel = GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = m_pTowingVehicle->GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowBarVel - vecTowHitchVel;
    if (!bApplyFullVelocityAtHookUp && bApplyDistToSpeed)
        vecDeltaV = TOW_TRAILER_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());

    if (GetVehicleType() == VEHICLE_TYPE_TRAILER && ((CTrailer*)this)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, GetMatrix().GetUp()) * GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass = 1.0f / (1.0f / m_fMass + CrossProduct(vecTowHitchPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowHitchPos, true);
}

void CVehicle::UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    if (m_pVehicleBeingTowed == NULL)
        return;

    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);
    if (!m_pVehicleBeingTowed->GetTowHitchPos(vecTowHitchPos, true, this))
        return;
    if (!GetTowBarPos(vecTowBarPos, true, m_pVehicleBeingTowed))
        return;

    CVector vecDelta = vecTowHitchPos - vecTowBarPos;

    if ((GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR) && ((CAutomobile*)this)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= m_pVehicleBeingTowed->GetPosition();
    vecTowBarPos -= GetPosition();

    CVector vecTowHitchVel = m_pVehicleBeingTowed->GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowHitchVel - vecTowBarVel;
    if (!bApplyFullVelocityAtHookUp)
    {
        vecDeltaV *= TOW_TRACTOR_APPLY_VEL_RATIO * (1.0f - m_fMass / (m_fMass + m_pVehicleBeingTowed->m_fMass));
        if (bApplyDistToSpeed)
            vecDeltaV = TOW_TRACTOR_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());
    }

    if (m_pVehicleBeingTowed->GetVehicleType() == VEHICLE_TYPE_TRAILER && ((CTrailer*)m_pVehicleBeingTowed)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, m_pVehicleBeingTowed->GetMatrix().GetUp()) * m_pVehicleBeingTowed->GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass = 1.0f / (1.0f / m_fMass + CrossProduct(vecTowBarPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowBarPos, true);

    m_nNoOfStaticFrames = 0;
}

float CVehicle::FindWheelWidth(bool bRear)
{
    return 0.25f;
}

void CVehicle::RenderDriverAndPassengers()
{
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->Render();

    for (int32 i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->Render();
    }
}

void CVehicle::PreRenderDriverAndPassengers()
{
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->PreRenderAfterTest();

    for (int32 i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->PreRenderAfterTest();
    }
}

void CVehicle::ProcessWeapons()
{
    CEntity* pTarget = NULL;

    if (m_vehicleType == VEHICLE_TYPE_PLANE && this == FindPlayerVehicle())
    {
        if (((CPlane*)this)->m_FireMissilePressedTime == 0)
            CWeaponEffects::ClearCrossHairImmediately(0);
    }

    if (m_nPhysicalFlags.bRenderScorched)
        return;

    bool bFireGun = false;
    eOrdnanceType iFireOrdnance = ORDNANCE_TYPE_NONE;

    if (GetStatus() == STATUS_PLAYER)
    {
        pTarget = GetPlaneWeaponFiringStatus(bFireGun, iFireOrdnance);
        SelectPlaneWeapon(bFireGun, iFireOrdnance);
    }
    else if (m_nVehicleFlags.bFireGun)
    {
        bFireGun = true;
        iFireOrdnance = ORDNANCE_TYPE_PRIMARY;

        if (GetModelIndex() == MODEL_HYDRA && m_SelectedWeapon == SELECTEDWEAPON_HSMISSILES)
        {
            iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
        }
    }

    switch (m_SelectedWeapon)
    {
        case SELECTEDWEAPON_GUNS:
            if (bFireGun)
            {
                FirePlaneGuns();
            }
            break;
        case SELECTEDWEAPON_BOMBS:
            if (iFireOrdnance != ORDNANCE_TYPE_NONE)
            {
                PossiblyDropFreeFallBombForPlayer(iFireOrdnance, true);
            }
            break;
        case SELECTEDWEAPON_HSMISSILES:
            if (iFireOrdnance != ORDNANCE_TYPE_NONE)
            {
                if (GetStatus() != STATUS_PLAYER)
                {
                    pTarget = NULL;            // sa-mp: nothing aims for an ai
                }
                if (pTarget)
                {
                    FireHeatSeakingMissile(pTarget, iFireOrdnance, true);
                }
            }
            break;
        case SELECTEDWEAPON_MISSILES:
            if (iFireOrdnance != ORDNANCE_TYPE_NONE)
            {
                FireUnguidedMissile(iFireOrdnance, true);
            }
            break;
    }

    FxSystem_c** pGunflashFxPtrs = NULL;
    if (m_vehicleType == VEHICLE_TYPE_HELI)
        pGunflashFxPtrs = ((CHeli*)this)->m_GunflashFxPtrs;
    else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        pGunflashFxPtrs = ((CPlane*)this)->m_GunflashFxPtrs;

    if (pGunflashFxPtrs)
    {
        int numGuns = GetPlaneNumGuns();
        for (int i = 0; i < numGuns; i++)
        {
            if (pGunflashFxPtrs[i])
                pGunflashFxPtrs[i]->SetMatrix(GetRwMatrix());
        }
    }
}

float CVehicle::GetPlaneGunsAutoAimAngle()
{
    switch (GetModelIndex())
    {
        case MODEL_HUNTER:
            return s_HunterAutoAimAngle;
        case MODEL_SEASPAR:
            return s_SeaSparrowAutoAimAngle;
        case MODEL_RUSTLER:
            return s_MustangAutoAimAngle;
        case MODEL_HYDRA:
            return s_HarrierAutoAimAngle;
        case MODEL_TORNADO:
            return s_TornadoAutoAimAngle;
        case MODEL_MAVERICK:
            return s_MaverickAutoAimAngle;
        case MODEL_POLMAV:
            return s_PoliceMaverickAutoAimAngle;
        case MODEL_CARGOBOB:
            return s_CargoBobAutoAimAngle;
        case MODEL_RCTIGER:
            return s_RcTigerAutoAimAngle;
        case MODEL_RCBARON:
            return s_RcBaronAutoAimAngle;
        default:
            return 0.0f;
    }
}

int CVehicle::GetPlaneNumGuns()
{
    switch (GetModelIndex())
    {
        case MODEL_HUNTER:
        case MODEL_SEASPAR:
        case MODEL_RCBARON:
        case MODEL_MAVERICK:
        case MODEL_POLMAV:
        case MODEL_CARGOBOB:
            return 1;
        case MODEL_RUSTLER:
            return 6;
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            return 2;
        default:
            return 0;
    }
}

float CVehicle::GetFiringRateMultiplier()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return ((CPlane*)this)->m_FiringRateMultiplier / 16.0f;
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
        return ((CHeli*)this)->m_FiringRateMultiplier / 16.0f;
    return 1.0f;
}

uint32 CVehicle::GetPlaneGunsRateOfFire()
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    switch (GetModelIndex())
    {
        default:
            iMillisecs = 60;
            break;
        case MODEL_HUNTER:
            iMillisecs = 60;
            break;
        case MODEL_SEASPAR:
            iMillisecs = 40;
            break;
        case MODEL_RUSTLER:
            iMillisecs = 80;
            break;
        case MODEL_HYDRA:
            iMillisecs = 17;
            break;
        case MODEL_RCBARON:
            iMillisecs = 40;
            break;
        case MODEL_TORNADO:
            iMillisecs = 45;
            break;
        case MODEL_MAVERICK:
            iMillisecs = 60;
            break;
        case MODEL_POLMAV:
            iMillisecs = 60;
            break;
        case MODEL_CARGOBOB:
            iMillisecs = 100;
            break;
    }
    return CTimer::GetIntervalAt30((uint32)(iMillisecs / fMultiplier));
}

CVector CVehicle::GetPlaneGunsPosition(int num)
{
    CVehicleModelInfo* mi = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
            case MODEL_HUNTER:
                pos = s_HunterGunPos;
                break;
            case MODEL_MAVERICK:
                pos = s_MaverickGunPos;
                break;
            case MODEL_POLMAV:
                pos = s_PoliceMaverickGunPos;
                break;
            case MODEL_CARGOBOB:
                pos = s_CargoBobGunPos;
                break;
            case MODEL_SEASPAR:
                pos = s_SeaSparrowGunPos;
                break;
            case MODEL_RUSTLER:
                pos = s_MustangGunPos1;
                break;
            case MODEL_HYDRA:
                pos = s_HarrierGunPos;
                break;
            case MODEL_TORNADO:
                pos = s_TornadoGunPos;
                break;
            case MODEL_RCBARON:
                pos = s_RCBaronGunPos;
                break;
            default:
                pos = CVector(0.0f, 0.0f, 0.0f);
                break;
        }
    }

    if (GetModelIndex() == MODEL_RUSTLER)
        pos += s_MustangGunOffset * (float)(num - 1);
    return pos;
}

uint32 CVehicle::GetPlaneOrdnanceRateOfFire(eOrdnanceType iType)
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    switch (GetModelIndex())
    {
        case MODEL_HUNTER:
            iMillisecs = 500;
            break;
        case MODEL_SEASPAR:
        case MODEL_RUSTLER:
            iMillisecs = 1000;
            break;
        case MODEL_HYDRA:
            iMillisecs = iType == ORDNANCE_TYPE_PRIMARY ? 500 : 1000;
            break;
        default:
            iMillisecs = 350;
            break;
    }
    return CTimer::GetIntervalAt30((uint32)(iMillisecs / fMultiplier));
}

CVector CVehicle::GetPlaneOrdnancePosition(eOrdnanceType iType)
{
    CVehicleModelInfo* mi = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
            case MODEL_HUNTER:
                pos = s_HunterOrdnancePos;
                break;
            case MODEL_SEASPAR:
                pos = s_SeaSparrowOrdnancePos;
                break;
            case MODEL_RUSTLER:
                pos = s_MustangOrdnancePos;
                break;
            case MODEL_HYDRA:
                if (iType == ORDNANCE_TYPE_PRIMARY)
                    pos = s_HarrierOrdnancePos1;
                else if (iType == ORDNANCE_TYPE_SECONDARY)
                    pos = s_HarrierOrdnancePos2;
                break;
            case MODEL_TORNADO:
                pos = s_TornadoOrdnancePos;
                break;
            case MODEL_RCBARON:
                pos = s_RCBaronOrdnancePos;
                break;
            default:
                pos = CVector(0.0f, 0.0f, 0.0f);
                break;
        }
    }
    return pos;
}

void CVehicle::SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance)
{
    switch (GetModelIndex())
    {
        case MODEL_HUNTER:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
            break;
        case MODEL_RUSTLER:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_BOMBS : m_SelectedWeapon;
            break;
        case MODEL_HYDRA:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            switch (iFireOrdnance)
            {
                case ORDNANCE_TYPE_PRIMARY:
                    m_SelectedWeapon = SELECTEDWEAPON_MISSILES;
                    break;
                case ORDNANCE_TYPE_SECONDARY:
                    m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
                    break;
            }
            break;
        case MODEL_TORNADO:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
            break;
        case MODEL_SEASPAR:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            break;
        case MODEL_RCBARON:
            m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
            break;
    }
}

// the Hunter and the Tornado fire rockets on the gun's just-down state 1, the Hydra its flares on 1 and its missiles on
// 2, and the remote detonation goes by the mouse camera
CEntity* CVehicle::GetPlaneWeaponFiringStatus(bool& bFireGun, eOrdnanceType& iFireOrdnance)
{
    CPad* pad = GetDriverPad();

    switch (GetModelIndex())
    {
        case MODEL_RUSTLER:
            if (pad->GetCarGunFired() == 2)
                bFireGun = true;
            iFireOrdnance = ORDNANCE_TYPE_NONE;
            break;
        case MODEL_HUNTER:
        case MODEL_TORNADO:
            if (pad->GetCarGunFired() == 2)
            {
                bFireGun = true;
                return NULL;
            }
            if (pad->CarGunJustDown() == 1)
            {
                iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
                return NULL;
            }
            bFireGun = false;
            iFireOrdnance = ORDNANCE_TYPE_NONE;
            break;
        case MODEL_HYDRA:
        {
            iFireOrdnance = ORDNANCE_TYPE_NONE;
            uint32 time_ms = CTimer::GetTimeInMilliseconds();
            CPlane* plane = (CPlane*)this;

            if (pad->CarGunJustDown() == 1 && CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + 2000)
            {
                CVector vecFirePos = GetPosition();
                CVector vecOffset;
                vecOffset = GetMatrix().GetForward() * -2.5f;
                vecOffset += GetMatrix().GetUp() * -1.0f;
                vecFirePos += vecOffset;
                CProjectileInfo::AddProjectile(this, WEAPONTYPE_FLARE, vecFirePos, 0.0f, &GetMatrix().GetForward(), NULL);
                TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
            }

            if (pad->CarGunJustDown() == 2)
            {
                // the crosshair is ours, a remote pilot's lock-on goes by the time it has been held
                if ((HasRemoteDriver() || CWeaponEffects::IsLockedOn(0)) && plane->m_FireMissilePressedTime)
                {
                    CEntity* pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
                    uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
                    if (pTarget && pTarget == plane->m_pLastMissileTarget && delta_ms > 1500)
                    {
                        iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
                        if (!HasRemoteDriver())
                        {
                            gCrossHair[0].m_red = 255;
                            gCrossHair[0].m_green = 0;
                            gCrossHair[0].m_blue = 0;
                            gCrossHair[0].m_bLockedOn = 1.0f;
                            gCrossHair[0].clearTargetTimer = 0;
                        }
                        return pTarget;
                    }
                }
                iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
                return NULL;
            }

            if (pad->TargetJustDown())
            {
                plane->m_FireMissilePressedTime = time_ms;
                plane->m_pLastMissileTarget = NULL;
            }
            else if (pad->GetTarget())
            {
                if (plane->m_FireMissilePressedTime == 0)
                    plane->m_FireMissilePressedTime = time_ms;

                CEntity* pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
                if (pTarget == NULL || pTarget != plane->m_pLastMissileTarget)
                    plane->m_FireMissilePressedTime = time_ms;

                uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
                if (delta_ms > 1500 && !HasRemoteDriver())
                {
                    gCrossHair[0].m_red = 255;
                    gCrossHair[0].m_green = 0;
                    gCrossHair[0].m_blue = 0;
                    gCrossHair[0].m_bLockedOn = 1.0f;
                    gCrossHair[0].clearTargetTimer = 0;
                }
                else if (!HasRemoteDriver())
                {
                    gCrossHair[0].m_red = 255;
                    gCrossHair[0].m_green = 255;
                    gCrossHair[0].m_blue = 255;
                    gCrossHair[0].m_bLockedOn = 0.0f;
                    gCrossHair[0].clearTargetTimer = 0;
                }
                plane->m_pLastMissileTarget = pTarget;
            }
            else
            {
                plane->m_FireMissilePressedTime = 0;
                plane->m_pLastMissileTarget = NULL;
            }
            break;
        }
        case MODEL_SEASPAR:
        case MODEL_RCBARON:
        case MODEL_MAVERICK:
        case MODEL_POLMAV:
        case MODEL_CARGOBOB:
            if (pad->GetCarGunFired() == 2)
                bFireGun = true;
            iFireOrdnance = ORDNANCE_TYPE_NONE;
            break;
        default:
            bFireGun = false;
            iFireOrdnance = ORDNANCE_TYPE_NONE;
            break;
    }
    return NULL;
}

void CVehicle::DoPlaneGunFireFX(CWeapon* weapon, CVector& gunOffset, CVector& wsFirePos, int fxIndex)
{
    CVector offset(0.0f, 0.0f, 0.0f);

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        CPlane* plane = (CPlane*)this;
        if (!plane->m_GunflashFxPtrs)
        {
            plane->m_GunflashFxPtrs = new FxSystem_c*[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                plane->m_GunflashFxPtrs[i] = NULL;
        }
        if (plane->m_GunflashFxPtrs)
        {
            if (!plane->m_GunflashFxPtrs[fxIndex])
                plane->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (plane->m_GunflashFxPtrs[fxIndex])
            {
                plane->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                plane->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        CHeli* heli = (CHeli*)this;
        if (!heli->m_GunflashFxPtrs)
        {
            heli->m_GunflashFxPtrs = new FxSystem_c*[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                heli->m_GunflashFxPtrs[i] = NULL;
        }
        if (heli->m_GunflashFxPtrs)
        {
            if (!heli->m_GunflashFxPtrs[fxIndex])
                heli->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (heli->m_GunflashFxPtrs[fxIndex])
            {
                heli->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                heli->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else
        return;

    if (s_bPlaneGunsEjectShellCasings)
        weapon->AddGunshell(this, wsFirePos, CVector2D(0.0f, 0.1f), 0.5f);

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, wsFirePos, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.5f, 0.4f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);
}

void CVehicle::FirePlaneGuns()
{
    const uint32 nInterval = GetPlaneGunsRateOfFire();
    if (GetPlaneNumGuns() != 0 && CTimer::GetTimeInMilliseconds() >= TimeOfLastShotFired + nInterval)
    {
        eWeaponType iWeaponType;
        bool bDualCannons;
        int iShakeFreq;

        switch (GetModelIndex())
        {
            case MODEL_HUNTER:
            case MODEL_CARGOBOB:
                bDualCannons = false;
                iShakeFreq = 160;
                iWeaponType = WEAPONTYPE_MINIGUN;
                break;
            case MODEL_SEASPAR:
            case MODEL_RCBARON:
            case MODEL_MAVERICK:
            case MODEL_POLMAV:
                iWeaponType = WEAPONTYPE_M4;
                bDualCannons = false;
                iShakeFreq = 92;
                break;
            case MODEL_RUSTLER:
                iWeaponType = WEAPONTYPE_M4;
                bDualCannons = true;
                iShakeFreq = 224;
                m_GunsCycleIndex++;
                if (m_GunsCycleIndex > 2)
                    m_GunsCycleIndex = 0;
                break;
            case MODEL_HYDRA:
            case MODEL_TORNADO:
                bDualCannons = true;
                iShakeFreq = 128;
                iWeaponType = WEAPONTYPE_MINIGUN;
                break;
            default:
                return;
        }

        CMatrix& mat = GetMatrix();
        CWeapon tempWeapon(iWeaponType, 5000);
        CVector gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
        CVector vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
        tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

        if (bDualCannons)
        {
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2);

            gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
            gunOffset.x = -gunOffset.x;

            vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
            tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2 + 1);
        }
        else
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex);

        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                GetDriverPad()->StartShake(240, iShakeFreq, 0);
        }

        if (iWeaponType == WEAPONTYPE_MINIGUN)
            iWeaponType = WEAPONTYPE_M4;

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, iWeaponType, this);

        // a burst keeps its rate: the part of a frame a shot was late by counts for the next one
        if (CTimer::GetTimeInMilliseconds() - TimeOfLastShotFired < 2 * nInterval)
            TimeOfLastShotFired += nInterval;
        else
            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;

    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() >= iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        eWeaponType iWeaponType = WEAPONTYPE_ROCKETLAUNCHER;
        // bDualCannons doesn't start false
        bool bDualCannons;
        int iShakeFreq = 160;

        switch (GetModelIndex())
        {
            case MODEL_HUNTER:
            case MODEL_HYDRA:
            case MODEL_TORNADO:
                bDualCannons = true;
                break;
            default:
                return;
        }

        CWeapon tempWeapon(iWeaponType, 5000);
        CVector vecFirePos = GetPlaneOrdnancePosition(iType);

        vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) * GetMatrix().GetForward() * CTimer::GetTimeStep();
        tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);

        if (bDualCannons)
        {
            vecFirePos = GetPlaneOrdnancePosition(iType);
            vecFirePos.x = -vecFirePos.x;

            vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) * GetMatrix().GetForward() * CTimer::GetTimeStep();
            tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);
        }

        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                GetDriverPad()->StartShake(240, iShakeFreq, 0);
        }

        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

CEntity* CVehicle::ScanAndMarkTargetForHeatSeekingMissile(CEntity* pPreferredExistingTarget)
{
    CEntity* pTarget = CWeapon::PickTargetForHeatSeekingMissile(GetPosition(), GetMatrix().GetForward(), 1.2f, this, true, pPreferredExistingTarget);
    uint32 iLastLosTime;
    CPlane* plane = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        plane = (CPlane*)this;
        iLastLosTime = plane->m_LastHSMissileLOSTime < 1;
    }
    else
        iLastLosTime = 0;
    bool bLOS = true;
    if (pTarget && CTimer::GetTimeInMilliseconds() - iLastLosTime > 1000)
    {
        bool bThisUsesCollision = m_nFlags.bUsesCollision;
        bool bTargetUsesCollision = pTarget->m_nFlags.bUsesCollision;
        m_nFlags.bUsesCollision = false;
        pTarget->m_nFlags.bUsesCollision = false;
        bLOS = CWorld::GetIsLineOfSightClear(GetPosition(), pTarget->GetPosition(), true, true, false, true, false, true, false);
        m_nFlags.bUsesCollision = bThisUsesCollision;
        pTarget->m_nFlags.bUsesCollision = bTargetUsesCollision;
        if (plane)
        {
            plane->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;
            plane->m_bLastHSMissileLOS = bLOS;
        }
    }
    else
    {
        if (plane)
            bLOS = plane->m_bLastHSMissileLOS;
    }

    if (!bLOS)
        pTarget = NULL;

    if (HasRemoteDriver())
        return pTarget;

    if (pTarget && GetStatus() == STATUS_PLAYER)
    {
        CWeaponEffects::MarkTarget(0, pTarget->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);
    }
    else
    {
        CWeaponEffects::ClearCrossHairImmediately(0);
    }
    return pTarget;
}

void CVehicle::FireHeatSeakingMissile(CEntity* pTarget, eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() >= iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecOffset += MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) * GetMatrix().GetForward() * CTimer::GetTimeStep();
        vecFirePos += vecOffset;
        CVector fireDir = GetMatrix().GetForward();
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_ROCKET_HS, vecFirePos, 0.0f, &fireDir, pTarget);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                GetDriverPad()->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() >= iLastTime + GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecFirePos += vecOffset;
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_FREEFALL_BOMB, vecFirePos, 0.0f, &GetMatrix().GetForward(), NULL);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                GetDriverPad()->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

bool CVehicle::CanBeDriven() const
{
    if (GetVehicleType() == VEHICLE_TYPE_TRAILER)
        return false;
    if (GetVehicleType() == VEHICLE_TYPE_TRAIN && ((CTrain*)this)->TrainType != TTYPE_MAIN)
        return false;
    if (m_nVehicleFlags.bIsRCVehicle)
        return false;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    const CVector vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    return vecLocalSeatPosition.MagnitudeSqr() > 0.0f;
}

void CVehicle::ReactToVehicleDamage(CPed* pInflictor)
{
    int32 time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pDriver)
    {
        if (pPassengers[0])
        {
            if (CGeneral::GetRandomTrueFalse())
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pPassengers[0], time, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                    LOOK_AT_DEFAULT_PRIORITY, false);
            else
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                    LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                false);
    }
    time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pPassengers[0])
    {
        if (CGeneral::GetRandomTrueFalse())
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pDriver, time, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                LOOK_AT_DEFAULT_PRIORITY, false);
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pInflictor, time, BONETAG_HEAD, NULL, false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME,
                                LOOK_AT_DEFAULT_PRIORITY, false);
    }
}

// released this frame, held the frame before and not five frames ago. Held for three frames, it's the horn
void CVehicle::ProcessSirenAndHorn(bool bHornAvailable)
{
    if (UsesSiren() || CNetVehiclePool::VehicleHasSiren(this))
    {
        // the original reads the pad's 5-frame horn history (a tap of up to 3 frames toggles the siren, a
        // hold of 3 frames sounds the horn), too short to tap in at high fps: the same in time, as at 30 fps
        static const uint32 SIREN_TAP_MAX_TIME = 117;            // 3.5 frames at 30 fps
        static const uint32 SIREN_HORN_MIN_TIME = 50;            // 1.5 frames at 30 fps
        if (m_nHornFrame + 1 != GetTickFrame())
            m_bHornWasDown = false;
        m_nHornFrame = GetTickFrame();

        bool bHornDown = GetDriverPad()->GetHorn();
        uint32 nHornHeldTime = CTimer::GetTimeInMilliseconds() - m_nHornDownTime;
        if (bHornDown && !m_bHornWasDown)
        {
            m_nHornDownTime = CTimer::GetTimeInMilliseconds();
            nHornHeldTime = 0;
        }
        bool bReleased = !bHornDown && m_bHornWasDown;
        m_bHornWasDown = bHornDown;

        if (bReleased)
        {
            // a remote driver's siren comes with their sync
            if (nHornHeldTime < SIREN_TAP_MAX_TIME && !HasRemoteDriver())
            {
                m_cHorn = 0;
                // another player's comes with their sync
                if (!pNetGame || pDriver == FindPlayerPed())
                    m_nVehicleFlags.bSirenOrAlarm = !m_nVehicleFlags.bSirenOrAlarm;
                return;
            }
        }
        else if (bHornDown && nHornHeldTime >= SIREN_HORN_MIN_TIME)
        {
            m_cHorn = 1;
            return;
        }
        m_cHorn = 0;
    }
    else if (bHornAvailable)
    {
        if (!IsAlarmActivated())
            m_cHorn = GetDriverPad()->GetHorn() != false;
    }
}

bool CVehicle::GetVehicleLightsStatus()
{
    bool lightsOn = false;
    if (CClock::GetGameClockHours() > 20 || (CClock::GetGameClockHours() > 19 && CClock::GetGameClockMinutes() > (RandomSeed & 63)) || CClock::GetGameClockHours() < 6 ||
        (CClock::GetGameClockHours() < 7 && CClock::GetGameClockMinutes() < (RandomSeed & 63)) || CWeather::Foggyness > RandomSeed / 50000.0f ||
        CWeather::WetRoads > RandomSeed / 50000.0f)
        lightsOn = true;
    if (m_lightingFromCollision < 0.05f && CCullZones::CamNoRain())
        lightsOn = true;
    return lightsOn;
}

bool CVehicle::DoHeadLightEffect(int32 lightId, CMatrix& matVehicle, bool isRight, bool forcedOff)
{
    CVector lightPosLcl = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;

    CVector lightPos = lightPosLcl + GetForward() * 0.05f;
    if (!isRight)
        lightPos.x -= lightPosLcl.x * 2.0f;

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    uintptr_t lightFxId1 = (uintptr_t)this + lightId * 2 + isRight + 4;
    uintptr_t lightFxId2 = (uintptr_t)this + lightId * 2 + isRight;

    if (!forcedOff && dotProd > 0.0f && !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && this == FindPlayerVehicle()))
    {
        int32 colR, colG, colB;
        dotProd = CMaths::Sqrt(dotProd);

        float dotProdTest = 0.9f;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
            dotProdTest = 0.85f;

        if (dotProd > dotProdTest && lightToCamDist < 40.0f)
        {
            if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
            {
                colR = colG = 150;
                colB = 195;
            }
            else
            {
                colR = colG = 160;
                colB = 140;
            }
            float lightSize = 0.075f;
            if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
                lightSize = 0.3f;
            CCoronas::RegisterCorona(lightFxId1, this, colR, colG, colB, 255, lightPos, lightSize, 150.0f * TheCamera.LODDistMultiplier, 4, 0, 0, 0, 0, dotProd, false, 0.3f, false,
                                     CORONA_DEFAULT_FADE_SPEED, false, false);
        }

        float lightIntensity = 0.3f + dotProd * 0.5f;
        static float lightSizeMult = 0.4f;
        float lightSize = (1.0f - lightToCamDist / 150.0f) * lightSizeMult * dotProd;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(1.0f, lightIntensity * 2.0f);
            lightSize *= 4.0f;
        }
        if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
        {
            colR = colG = lightIntensity * 190.0f;
            colB = lightIntensity * 255.0f;
        }
        else
        {
            colR = colG = lightIntensity * 210.0f;
            colB = lightIntensity * 195.0f;
        }
        CCoronas::RegisterCorona(lightFxId2, this, colR, colG, colB, 128, lightPos, lightSize, 150.0f * TheCamera.LODDistMultiplier, 1, 0, 1, 0, 0, dotProd, false, 0.5f, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);
    }
    return !forcedOff;
}

void CVehicle::DoHeadLightBeam(int32 lightId, CMatrix& matVehicle, bool isRight)
{
    CVector lightPosLcl = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return;

    CVector lightPos = matVehicle * lightPosLcl;
    if (!isRight)
        lightPos -= 2.0f * lightPosLcl.x * matVehicle.GetRight();

    CVector lightToCam = TheCamera.GetPosition() - lightPos;
    lightToCam.Normalise();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    // put back at the end: the original left backface culling on, and the car's glass drawn after it lost its far side
    const uint32 cullMode = rw::GetRenderState(rw::CULLMODE);

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);

    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
    rw::SetRenderState(rw::ALPHATESTREF, 0);

    uint8 col = 32.0f * (1.0f - CMaths::Abs(dotProd));

    float tilt = 0.15f;
    if (GetModelIndex() == MODEL_FORKLIFT)
        tilt = 0.5f;

    CVector lightForward = matVehicle.GetForward() - tilt * matVehicle.GetUp();
    lightForward.Normalise();
    CVector lightUpVec = CrossProduct(lightForward, lightToCam);
    lightUpVec.Normalise();

    lightPos -= matVehicle.GetForward() * 0.1f;

    CVector verts[5];
    verts[0] = lightPos - lightUpVec * 0.05f;
    verts[1] = lightPos + lightUpVec * 0.05f;
    verts[2] = lightPos + lightForward * 3.0f - lightUpVec * 0.5f;
    verts[3] = lightPos + lightForward * 3.0f + lightUpVec * 0.5f;
    verts[4] = lightPos + lightForward * 0.2f;

    // its own, vehicles are drawn by several threads
    static uint16 s_aIndices[12] = {0, 1, 4, 1, 3, 4, 2, 3, 4, 0, 2, 4};
    rw::RWDEVICE::Im3DVertex aVertices[5];

    for (int32 i = 0; i < 5; i++)
    {
        uint8 alpha = col;
        if (i == 2 || i == 3)
            alpha = 0;
        aVertices[i].setX(verts[i].x);
        aVertices[i].setY(verts[i].y);
        aVertices[i].setZ(verts[i].z);
        aVertices[i].setColor(255, 255, 255, alpha);
    }

    rw::im3d::Transform(aVertices, 5, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
    {
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, s_aIndices, 12);
        rw::im3d::End();
    }

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::CULLMODE, cullMode);
}

void CVehicle::DoHeadLightReflectionSingle(CMatrix& matVehicle, bool isRight)
{
    CVector lightPos = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    if (!isRight)
        lightPos.x = -lightPos.x;

    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float rightX = matVehicle.GetRight().x;
    float rightY = matVehicle.GetRight().y;
    lengthR = rightX * rightX + rightY * rightY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    rightX *= lengthR;
    rightY *= lengthR;

    float lightWidth, lightDepth, lightShift;
    rw::Texture* pTexture = gpShadowHeadLightsTex2;
    lightWidth = CMaths::Abs(lightPos.x) * 4.0f;
    if (GetVehicleType() == VEHICLE_TYPE_BIKE || GetModelIndex() == MODEL_QUAD)
        lightWidth = 1.25f;
    lightDepth = lightWidth * 2.0f;
    lightShift = lightDepth + 1.0f;

    groundPos.x += (lightPos.y + lightShift) * frontX;
    groundPos.y += (lightPos.y + lightShift) * frontY;
    groundPos.z += 2.0f;
    groundPos.x += lightPos.x * rightX;
    groundPos.y += lightPos.x * rightY;

    CShadows::StoreCarLightShadow(this, (uintptr_t)this + 22, pTexture, &groundPos, frontX * lightDepth, frontY * lightDepth, frontY * lightWidth, -lightWidth * frontX, 45, 45, 45,
                                  7.0f);
}

void CVehicle::DoHeadLightReflectionTwin(CMatrix& matVehicle)
{
    CVector lightPosFront = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float lightWidth = lightPosFront.x * 4.0f, lightDepth = lightWidth * 2.0f, lightShift = lightDepth + 1.0f;
    rw::Texture* pTexture = gpShadowHeadLightsTex;

    groundPos.x += (lightPosFront.y + lightShift) * frontX;
    groundPos.y += (lightPosFront.y + lightShift) * frontY;
    groundPos.z += 2.0f;

    CShadows::StoreCarLightShadow(this, (uintptr_t)this + 22, pTexture, &groundPos, frontX * lightDepth, frontY * lightDepth, lightWidth * frontY, -lightWidth * frontX, 45, 45, 45,
                                  7.0f);
}

void CVehicle::DoHeadLightReflection(CMatrix& matVehicle, uint32 nLightFlags, bool doLeft, bool doRight)
{
    // ray traced lights: the headlights light what they reach, aimed a little down, instead of their pools on the ground
    if (AreRtLightsEnabled())
    {
        CVector lightPos = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
        CVector dir = matVehicle.GetForward() - 0.08f * matVehicle.GetUp();
        dir.Normalise();
        bool bOne = CMaths::Abs(lightPos.x) < 0.1f;
        if (doRight || bOne)
            RtShadowsAddHeadLight(matVehicle * lightPos, dir);
        if (doLeft && !bOne)
            RtShadowsAddHeadLight(matVehicle * CVector(-lightPos.x, lightPos.y, lightPos.z), dir);
        return;
    }

    if (nLightFlags & VEHICLE_LIGHTS_TWIN)
    {
        if (doLeft && doRight)
            DoHeadLightReflectionTwin(matVehicle);
        else if (doLeft)
            DoHeadLightReflectionSingle(matVehicle, false);
        else if (doRight)
            DoHeadLightReflectionSingle(matVehicle, true);
    }
    else
    {
        if (GetModelIndex() == MODEL_COMBINE)
            DoHeadLightReflectionTwin(matVehicle);
        else
            DoHeadLightReflectionSingle(matVehicle, true);
    }
}

bool CVehicle::DoTailLightEffect(int32 lightId, CMatrix& matVehicle, bool isRight, bool forcedOff, uint32 nLightFlags, bool lightsOn)
{
    bool isLightOn = false;
    if (GetModelIndex() == MODEL_STALLION || GetModelIndex() == MODEL_SABRE)
    {
        CAutomobile* pAuto = (CAutomobile*)this;
        if (pAuto->Damage.GetPanelStatus(REAR_BUMPER) != DT_PANEL_INTACT)
            return false;
    }

    CVector lightPosLcl = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_TAILLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;

    CVector lightPos = lightPosLcl;
    if (!isRight)
        lightPos.x -= lightPos.x * 2.0f;

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();
    float dotProd = DotProduct(lightToCam, -matVehicle.GetForward());
    uintptr_t lightFxId = (uintptr_t)this + lightId * 2 + isRight + 8;
    if (!forcedOff && dotProd > 0.0f && !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && this == FindPlayerVehicle()))
    {
        int32 colR, colG, colB;
        float lightIntensity = 0.2f + dotProd * 0.5f;
        static float lightSizeMult = 0.2f;
        float lightSize = (1.0f - lightToCamDist / 150.0f) * lightSizeMult * dotProd;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(1.0f, lightIntensity * 3.0f);
            lightSize *= 4.0f;
        }
        dotProd = CMaths::Sqrt(dotProd);
        colR = colG = colB = 0;
        if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
        {
            colR = 128 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        else if (lightsOn)
        {
            colR = 96 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        CCoronas::RegisterCorona(lightFxId, this, colR, colG, colB, 128, lightPos, lightSize, 150.0f * TheCamera.LODDistMultiplier, 1, 0, 1, 0, 0, dotProd, false, 0.5f, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);
    }
    return isLightOn && !forcedOff;
}

void CVehicle::DoVehicleLights(CMatrix& matVehicle, uint32 nLightFlags)
{
    if (ms_forceVehicleLightsOff)
        return;

    bool lightsShouldBeOn = GetVehicleLightsStatus();

    if (lightsShouldBeOn != m_nVehicleFlags.bLightsOn)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            if (GetStatus() != STATUS_ABANDONED || GetVehicleType() == VEHICLE_TYPE_TRAIN)
            {
                m_nVehicleFlags.bLightsOn = lightsShouldBeOn;
            }
            else if (m_nVehicleFlags.bLightsOn && ABS(TheCamera.GetPosition().x - GetPosition().x) + ABS(TheCamera.GetPosition().y - GetPosition().y) > 100.0f)
            {
                m_nVehicleFlags.bLightsOn = false;
            }
        }
    }

    bool bForcedOn = false, bForcedOff = false;
    if (OverrideLights != NO_CAR_LIGHT_OVERRIDE)
    {
        if (OverrideLights == FORCE_CAR_LIGHTS_OFF)
            m_nVehicleFlags.bLightsOn = false;
        if (OverrideLights == FORCE_CAR_LIGHTS_ON)
            bForcedOn = true;
    }

    if (IsAlarmActivated())
    {
        if (CTimer::GetTimeInMilliseconds() & 256)
            bForcedOn = true;
        else
        {
            bForcedOff = true;
            bForcedOn = false;
        }
    }

    // sa-mp: with manual engine and lights the lights no longer depend on the engine, nor does the zr350's pop-up
    bool bManual = pNetGame && pNetGame->GetSettings()->bManualVehicleEngineAndLight;

    if (GetModelIndex() == MODEL_ZR350 && GetStatus() != STATUS_WRECKED && (m_nVehicleFlags.bEngineOn || bManual))
    {
        if (m_nVehicleFlags.bLightsOn || bForcedOn || IsAlarmActivated())
        {
            ((CAutomobile*)this)->PropRotate = CMaths::Min(HEADLIGHT_ZR350_ANGLE, ((CAutomobile*)this)->PropRotate + HEADLIGHT_ZR350_RATE * CTimer::GetTimeStep());
            if (((CAutomobile*)this)->PropRotate < HEADLIGHT_ZR350_ANGLE)
                return;
        }
        else if (((CAutomobile*)this)->PropRotate > 0.0f)
        {
            ((CAutomobile*)this)->PropRotate = CMaths::Max(0.0f, ((CAutomobile*)this)->PropRotate - HEADLIGHT_ZR350_RATE * CTimer::GetTimeStep());
        }
    }

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    CAutomobile* pCar = NULL;
    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        pCar = (CAutomobile*)this;

    bool bUseFR = (nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) || (pCar && pCar->Damage.GetLightStatus(RIGHT_HEADLIGHT) == DT_LIGHT_OK);
    bool bUseFL = (nLightFlags & VEHICLE_LIGHTS_TWIN) && ((nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) || (pCar && pCar->Damage.GetLightStatus(LEFT_HEADLIGHT) == DT_LIGHT_OK));
    bool bUseRR = (nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) || (pCar && pCar->Damage.GetLightStatus(RIGHT_TAIL_LIGHT) == DT_LIGHT_OK);
    // silentpatch: the rear left light tested the right tail light's damage
    bool bUseRL = (nLightFlags & VEHICLE_LIGHTS_TWIN) && ((nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) || (pCar && pCar->Damage.GetLightStatus(LEFT_TAIL_LIGHT) == DT_LIGHT_OK));

    // sa-mp: manual mode drops the disable-front flag too
    if ((nLightFlags & VEHICLE_LIGHTS_DISABLE_FRONT) && !bManual)
    {
        bUseFL = false;
        bUseFR = false;
    }

    if (nLightFlags & VEHICLE_LIGHTS_DISABLE_REAR)
    {
        bUseRL = false;
        bUseRR = false;
    }

    if (!m_nVehicleFlags.bEngineOn && !bManual)
        return;

    // ray traced lights: the tail lights light what's behind, brighter as brake lights, whichever way they're seen from
    if (AreRtLightsEnabled() && !bForcedOff && (bUseRR || bUseRL))
    {
        bool bBrake = m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver;
        bool bBumperGone = (GetModelIndex() == MODEL_STALLION || GetModelIndex() == MODEL_SABRE) && pCar && pCar->Damage.GetPanelStatus(REAR_BUMPER) != DT_PANEL_INTACT;
        if ((bBrake || m_nVehicleFlags.bLightsOn || bForcedOn) && !bBumperGone)
        {
            CVector lightPos = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_TAILLIGHTS_POSN);
            CVector dir = -matVehicle.GetForward();
            bool bOne = CMaths::Abs(lightPos.x) < 0.1f;
            if (bUseRR || bOne)
                RtShadowsAddTailLight(matVehicle * lightPos, dir, bBrake);
            if (bUseRL && !bOne)
                RtShadowsAddTailLight(matVehicle * CVector(-lightPos.x, lightPos.y, lightPos.z), dir, bBrake);
        }
    }

    if (m_nVehicleFlags.bLightsOn || bForcedOn || bForcedOff)
    {
        m_bLightOnFR = DoHeadLightEffect(0, matVehicle, true, bForcedOff || !bUseFR);
        m_bLightOnFL = DoHeadLightEffect(0, matVehicle, false, bForcedOff || !bUseFL);

        if (m_bLightOnFR)
            DoHeadLightEffect(1, matVehicle, true, bForcedOff || !bUseFR);

        if (m_bLightOnFL)
            DoHeadLightEffect(1, matVehicle, false, bForcedOff || !bUseFL);

        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);

        if (nLightFlags & VEHICLE_LIGHTS_TWIN)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
        }

        // a train's headlights have no pool on the ground, ray traced they light what they reach
        if ((GetVehicleType() != VEHICLE_TYPE_TRAIN || AreRtLightsEnabled()) && !bForcedOff)
            DoHeadLightReflection(matVehicle, nLightFlags, bUseFL, bUseFR);

        if (!bForcedOff)
        {
            if (bUseFR || bUseFL)
            {
                if (m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y < 0.45f * 0.45f)
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(), 20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_ON, false, NULL);
                else
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(), 20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_OFF, false,
                                           NULL);
            }

            CVector lightPos = GetPosition() - 4.0f * matVehicle.GetForward();
            if (bUseRR || bUseRL)
            {
                if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
                {
                    static const float redLight = 0.1f;
                    static const float greenLight = 0.02f;
                    static const float blueLight = 0.02f;
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, lightPos, -matVehicle.GetForward(), 10.0f, redLight, greenLight, blueLight, CPointLights::FOGEFF_OFF,
                                           false, this);
                }
            }
        }
    }
    else
    {
        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, false);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, false);

        if (nLightFlags & VEHICLE_LIGHTS_TWIN)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, false);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, false);
        }
    }
}

float CVehicle::GetDooorAngleOpenRatio(const eDoors doorId) const
{
    return 0.0f;
}

void CVehicle::ProcessOpenDoor(CPed* pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId, float fCurrTime)
{
    eDoors DoorId;
    switch (nDoor)
    {
        case CAR_DOOR_LF:
            DoorId = FRONT_LEFT_DOOR;
            break;
        case CAR_DOOR_LR:
            DoorId = REAR_LEFT_DOOR;
            break;
        case CAR_DOOR_RF:
            DoorId = FRONT_RIGHT_DOOR;
            break;
        case CAR_DOOR_RR:
            DoorId = REAR_RIGHT_DOOR;
            break;
        default:
            return;            // the windscreen has no door to move
    }

    if (IsDoorMissing(DoorId))
        return;

    float fTimeToBeginOpenDoor;
    float fTimeToEndOpenDoor;
    float fTimeToBeginCloseDoor;
    float fTimeToEndCloseDoor;
    float fDurationCloseDoor;
    float fTimeRatio;

    switch (nAnimId)
    {
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
        case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
            CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE, fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
            if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
            {
                fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
                if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            else if (fCurrTime < fTimeToBeginOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, false);
            break;
        case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
            CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE, fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
            if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
            {
                fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
                fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
                if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndCloseDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            else if (fCurrTime < fTimeToBeginCloseDoor)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            break;
        case ANIM_VEH_GETOUT_FRONT_LHS:
        case ANIM_VEH_GETOUT_FRONT_RHS:
        case ANIM_VEH_GETOUT_REAR_LHS:
        case ANIM_VEH_GETOUT_REAR_RHS:
            CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE, fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
            if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
            {
                fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
                if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            else if (fCurrTime < fTimeToBeginOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            break;
        case ANIM_VEH_JACKED_LHS:
        case ANIM_VEH_JACKED_RHS:
            if (fCurrTime > 0.1f && fCurrTime < 0.4f)
            {
                fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > 0.4f)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            else if (fCurrTime < 0.1f)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            break;
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
        case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
            CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE, fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
            if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
            {
                fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
                fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndCloseDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            else if (fCurrTime < fTimeToBeginCloseDoor)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            break;
        case ANIM_VEH_PULLOUT_LHS:
        case ANIM_VEH_PULLOUT_RHS:
        case ANIM_VEH_PULLOUT_WINDOW:
            switch (nAnimGroupId)
            {
                case ANIM_VEH_STD:
                case ANIM_VEH_LOW:
                case ANIM_VEH_TRK:
                case ANIM_VEH_COACH:
                case ANIM_VEH_BUS:
                case ANIM_VEH_CONVERTIBLE:
                case ANIM_VEH_MTRUCK:
                case ANIM_VEH_STD_HIGH:
                case ANIM_VEH_BFINJ:
                    OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
                    break;
            }
            break;
        case ANIM_VEH_JUMPOUT_LHS:
        case ANIM_VEH_JUMPOUT_RHS:
            switch (nAnimGroupId)
            {
                case ANIM_VEH_STD:
                case ANIM_VEH_LOW:
                case ANIM_VEH_TRK:
                case ANIM_VEH_RUSTLER:
                case ANIM_VEH_COACH:
                case ANIM_VEH_CONVERTIBLE:
                case ANIM_VEH_MTRUCK:
                case ANIM_VEH_STD_HIGH:
                case ANIM_VEH_BFINJ:
                default:
                    fTimeToBeginOpenDoor = 0.01f;
                    fTimeToEndOpenDoor = 0.1f;
                    break;
            }
            if ((fCurrTime > fTimeToBeginOpenDoor) && fCurrTime < fTimeToEndOpenDoor)
            {
                fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
                if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            else if (fCurrTime < fTimeToBeginOpenDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            break;
        case ANIM_VEH_CLOSE_DOOR_ROLLING:
            switch (nAnimGroupId)
            {
                case ANIM_VEH_STD:
                case ANIM_VEH_LOW:
                case ANIM_VEH_TRK:
                case ANIM_VEH_RUSTLER:
                case ANIM_VEH_COACH:
                case ANIM_VEH_CONVERTIBLE:
                case ANIM_VEH_MTRUCK:
                case ANIM_VEH_STD_HIGH:
                case ANIM_VEH_BFINJ:
                default:
                    fTimeToBeginOpenDoor = 0.05f;
                    fTimeToEndOpenDoor = 0.2f;
                    fTimeToBeginCloseDoor = 0.3f;
                    fTimeToEndCloseDoor = 0.475f;
                    break;
            }
            if ((fCurrTime < fTimeToBeginCloseDoor) && fCurrTime > fTimeToBeginOpenDoor)
            {
                fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
                if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
            {
                fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / (fTimeToEndCloseDoor - fTimeToBeginCloseDoor);
                if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                    OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > fTimeToEndCloseDoor)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            break;
        case ANIM_VEH_FALL_OUT_LHS:
        case ANIM_VEH_FALL_OUT_RHS:
            if (fCurrTime > 0.1f && fCurrTime < 0.4f)
            {
                fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
            }
            else if (fCurrTime > 0.4f)
                OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            else if (fCurrTime < 0.1f)
                OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
            break;
    }
}

bool CVehicle::CanPedLeanOut(CPed* pPed) const
{
    const int AnimGroup = pHandling->AnimGroup + ANIM_VEH_STD;
    if (AnimGroup == ANIM_VEH_VAN)
        return pPed == pPassengers[0] || pPed == pDriver;
    if (AnimGroup == ANIM_VEH_RUSTLER || AnimGroup == ANIM_VEH_COACH || AnimGroup == ANIM_VEH_BUS || AnimGroup == ANIM_VEH_DOZER || AnimGroup == ANIM_VEH_KART)
        return false;
    if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_TRAIN || GetVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    return true;
}

// a car's or a bike's wheels' ground
static CPhysical** GetGroundPhysicals(CVehicle* pVehicle, int32& nNum, CVector*& pOffsets, CColPoint*& pColPoints)
{
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        nNum = MAX_WHEELS;
        pOffsets = ((CAutomobile*)pVehicle)->m_aGroundOffsets;
        pColPoints = ((CAutomobile*)pVehicle)->m_aWheelColPoints;
        return ((CAutomobile*)pVehicle)->m_aGroundPhysicalPtrs;
    }
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        nNum = NUM_BIKE_WHEEL_LINES;
        pOffsets = ((CBike*)pVehicle)->m_aGroundOffsets;
        pColPoints = ((CBike*)pVehicle)->m_aWheelColPoints;
        return ((CBike*)pVehicle)->m_aGroundPhysicalPtrs;
    }
    nNum = 0;
    return NULL;
}

// optimisation: an object the server placed stays where it is, what rests on it sleeps as on the map's ground. one
// that moves or is attached keeps it awake, the object pool wakes it when the object's placed elsewhere or deleted.
// a car on an empty car sleeps when that one does, a heap goes to sleep from the bottom up
CVehicle::eGroundMotion CVehicle::GetGroundMotion()
{
    static const float GROUND_MOVED_DISTANCE = 0.05f;
    if (!m_nVehicleFlags.bRestingOnPhysical)
        return GROUND_STILL;
    int32 nNum;
    CVector* pOffsets;
    CColPoint* pColPoints;
    CPhysical** apGround = GetGroundPhysicals(this, nNum, pOffsets, pColPoints);
    if (!apGround)
        return GROUND_MOVING;
    eGroundMotion motion = GROUND_STILL;
    for (int32 i = 0; i < nNum; i++)
    {
        const CPhysical* pGround = apGround[i];
        if (!pGround)
            continue;
        if (pGround->GetIsTypeVehicle())
        {
            if ((pGround->GetStatus() != STATUS_ABANDONED && pGround->GetStatus() != STATUS_WRECKED) || pGround->m_nNoOfStaticFrames == 0)
                return GROUND_MOVING;
            // placed elsewhere, by the server or the player who syncs it
            if ((pGround->GetPosition() + pOffsets[i] - pColPoints[i].GetPosition()).MagnitudeSqr() > CMaths::Sqr(GROUND_MOVED_DISTANCE))
                return GROUND_MOVING;
            if (pGround->m_nNoOfStaticFrames <= PHYSICAL_MAX_STATIC_FRAMES)
                motion = GROUND_SETTLING;
            continue;
        }
        if (!pGround->GetIsTypeObject() || pGround->m_wNetPoolID == 0xFFFF || pGround->m_pAttachToEntity)
            return GROUND_MOVING;
        const CVector& vecMove = pGround->m_vecMoveSpeed;
        const CVector& vecTurn = pGround->m_vecTurnSpeed;
        if (vecMove.x != 0.0f || vecMove.y != 0.0f || vecMove.z != 0.0f || vecTurn.x != 0.0f || vecTurn.y != 0.0f || vecTurn.z != 0.0f)
            return GROUND_MOVING;
    }
    return motion;
}

// the lowest point of an entity's box as it lies
static float GetLowestPoint(CEntity* pEntity)
{
    const CVector& vecMin = pEntity->GetColModel().GetBoundBoxMin();
    const CVector& vecMax = pEntity->GetColModel().GetBoundBoxMax();
    const CMatrix& matrix = pEntity->GetMatrix();
    const CVector vecHalf = (vecMax - vecMin) * 0.5f;
    CVector vecCentre;
    pEntity->TransformIntoWorldSpace(vecCentre, (vecMin + vecMax) * 0.5f);
    return vecCentre.z - CMaths::Abs(matrix.GetRight().z) * vecHalf.x - CMaths::Abs(matrix.GetForward().z) * vecHalf.y - CMaths::Abs(matrix.GetUp().z) * vecHalf.z;
}

// a car can sleep on it with its body, wedged on a truck: its wheels don't know of it then. one beside it stands as low as
// it does and stays asleep
static bool MayLieOn(CVehicle* pVehicle, CEntity* pEntity, float fLowestPoint)
{
    static const float LYING_HEIGHT = 0.3f;
    if (pVehicle == pEntity || pVehicle->m_nNoOfStaticFrames <= PHYSICAL_MAX_STATIC_FRAMES)
        return false;

    // its sphere against the other one's box
    CVector vecCentre;
    pVehicle->TransformIntoWorldSpace(vecCentre, pVehicle->GetColModel().GetBoundOffset());
    const CMatrix& matrix = pEntity->GetMatrix();
    const CVector vecAway = vecCentre - pEntity->GetPosition();
    const CVector vecLocal(DotProduct(vecAway, matrix.GetRight()), DotProduct(vecAway, matrix.GetForward()), DotProduct(vecAway, matrix.GetUp()));
    const CVector& vecMin = pEntity->GetColModel().GetBoundBoxMin();
    const CVector& vecMax = pEntity->GetColModel().GetBoundBoxMax();
    const CVector vecNearest(CMaths::Clamp(vecLocal.x, vecMin.x, vecMax.x), CMaths::Clamp(vecLocal.y, vecMin.y, vecMax.y), CMaths::Clamp(vecLocal.z, vecMin.z, vecMax.z));
    if ((vecLocal - vecNearest).MagnitudeSqr() > CMaths::Sqr(pVehicle->GetColModel().GetBoundRadius()))
        return false;
    return GetLowestPoint(pVehicle) > fLowestPoint + LYING_HEIGHT;
}

void CVehicle::WakeOnObject(CEntity* pObject)
{
    CVehiclePool& VehPool = CPools::GetVehiclePool();
    // peds go through here too, no car lies on one
    const bool bCarries = pObject->GetIsTypeVehicle() || pObject->GetIsTypeObject();
    const float fLowestPoint = bCarries ? GetLowestPoint(pObject) : 0.0f;
    for (int32 i = VehPool.GetSize() - 1; i >= 0; i--)
    {
        CVehicle* pVehicle = VehPool.GetSlot(i);
        if (!pVehicle)
            continue;
        int32 nNum;
        CVector* pOffsets;
        CColPoint* pColPoints;
        CPhysical** apGround = GetGroundPhysicals(pVehicle, nNum, pOffsets, pColPoints);
        bool bOnIt = false;
        for (int32 w = 0; w < nNum && !bOnIt; w++)
            bOnIt = apGround[w] == pObject;
        if (bOnIt || (bCarries && MayLieOn(pVehicle, pObject, fLowestPoint)))
        {
            pVehicle->m_nNoOfStaticFrames = 0;
            // else it's put to sleep at once, as one whose collision wasn't needed
            pVehicle->m_nVehicleFlags.bVehicleColProcessed = true;
        }
    }
}
