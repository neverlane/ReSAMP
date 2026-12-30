#include "Automobile.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/Pools/VehiclePool.h"
#include "../Peds/Events/EventGroup.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Renderer/Color.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Weapons/Explosion.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Garages.h"
#include "../World/Glass.h"
#include "../World/Objects/DummyObject.h"
#include "../World/Pools.h"
#include "../World/Scene/Coronas.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/FxManager.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/FxUtils.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "Bike.h"
#include "Floater.h"
#include "HandlingMgr.h"
#include "Heli.h"
#include "MonsterTruck.h"
#include "Planes.h"

#include <tracy/Tracy.hpp>

static const float BRAKE_TO_REVERSE_DURATION = 20.0f;
static const float DAMAGED_DOOR_MAX_ANGLE = 0.15f;
static const float MAX_RESTING_SPEED = 0.02f;
static const float MAX_LOWER_SPEED = 0.01f;
static const int32 CRAWL_COUNTER = 20;
static const int32 ACTIVE_COUNTER = 60;
static const int32 JACKED_COUNTER = 500;
static const float HYDRAULIC_CRAWL_LENGTH_MULT = 0.7f;
static const float HYDRAULIC_MIN_OVERLAP = 0.1f;
static const float HYDRAULIC_MIN_JACKED_OVERLAP = 0.0f;
static const float HYDRAULIC_STICK_CONTROL_MULT = 1.5f;
static const float HYDRAULIC_DAMPING = 0.1f;
static const float HYDRAULIC_FORCE_MULT = 1.0f;
static const float HYDRAULIC_JACKED_MOVE_DIFF = 0.2f;
static const float LOWRIDER_HYDRAULIC_FORCE_MULT = 1.5f;
static const float LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF = 0.4f;
static const float DEFAULT_COLLISION_MOVERATE = 10.0f;
static const float PACKER_COL_ANGLEMULT = -0.0001f;
static const float DOZER_COL_ANGLEMULT = 0.0002f;
static const float FORKLIFT_MOVE_MULT = 0.0006f;
static const float FORKLIFT_COLLISION_MOVERATE = -10.0f;
static const float FORKLIFT_COLLISION_RETURNRATE = -20.0f;
static const float CAR_DEBRIS_TOWARDCAM_MULT = 5.0f;
static const float BURNOUT_STEER_MULT = -0.002f;
static const float GEARCHANGE_MULT = -0.008f;
static const uint32 GEARCHANGE_INTERVAL = 1000;
static const float SAND_WHEEL_MOVERES_MULT = 0.005f;
static const float SAND_WHEEL_BOGDOWN_LIMIT = 0.3f;
static const float CAR_INAIR_ROTF = 0.0007f;
static const float MTRUCK_INAIR_ROTF = 0.0025f;
static const float CAR_INAIR_ROTLIM = 0.02f;
static const float CAR_INAIR_MOUSE_MULT = 0.02f;
static const float PLAYERCAR_WHEELTILT_MULT = -1.0f;
static const float PLAYERCAR_WHEELSTEER_MULT = 0.6f;
static const float KART_WHEEL_WIDTH_MULT = 3.0f;
static const float CEMENT_TILT_ANGLE = -0.17453294f;
static const float CEMENT_ROT_SPEED_MULT = 0.02f;
static const float CAR_STEER_SMOOTH_RATE = 0.2f;
static const float CAR_MOUSE_STEER_MULT = -0.0035f;
static const float CAR_MOUSE_STEER_RETURN_LIMIT = 0.7f;
static const float CAR_MOUSE_STEER_RETURN_RATE = 0.975f;
static const float TANK_GUN_ELEVATION = 0.2617994f;
static const float TANK_ROTATE_RATE = 0.015f;
static const float TANK_ELEVATE_RATE = 0.005f;
// DEGTORAD(35.0f) and DEGTORAD(-7.0f) written out, as the macro is defined further down
static const float TANK_ELEVATE_MAX = 35.0f * PI / 180.0f;
static const float TANK_ELEVATE_MIN = -7.0f * PI / 180.0f;
static const float TANK_ELEVATE_MIN_REVERSE = -0.05235988f;
static const float TANK_RECOIL_FORCE_MULT = -0.1f;
static const float NOS_USE_RATE = 0.001f;
static const float NOS_COOL_RATE = 0.001f;
static const float TOWTRUCK_HOIST_SPEED_DOWN = 6.0f;
static const float TOWTRUCK_HOIST_SPEED_UP = 2.0f;
static const float TOWTRUCK_PICKUP_LIMIT_XY = 0.5f;
static const float TOWTRUCK_PICKUP_LIMIT_Z = 1.0f;
static const float CAR_TOWBAR_OFFSET_Y = -0.5f;
static const float TOWTRUCK_OFFSET_Y = -1.05f;
extern const float TOWTRUCK_OFFSET_Z;
const float TOWTRUCK_OFFSET_Z = 1.0f;
static const float TRACTOR_OFFSET_Y = -0.6f;
static const float TRACTOR_OFFSET_Z = 0.5f;
static const float WHEEL_RATIO_BURST_MULT = 0.25f;
static const float WHEEL_RATIO_SINK_IN_SAND = 0.3f;
static const float WHEEL_RATIO_SINK_IN_SAND_OA1 = 0.2f;
static const float WHEEL_RATIO_SINK_IN_SAND_OA2 = 0.15f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_MULT = 0.3f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_DIST = 1.5f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED = 0.3f;
static const float KART_WHEEL_SKID_MULT = 1.5f;
// ray traced lights: the nitro's flames' light while it burns, one between the exhausts, how far behind them, its range
// and its colour at full throttle
static const float RT_NITRO_LIGHT_BACK = 0.6f;
static const float RT_NITRO_LIGHT_RANGE = 5.0f;
static const float RT_NITRO_LIGHT_COLOUR[3] = {1.2f, 0.9f, 1.4f};

static const float CAR_BALANCE_MULT = 0.08f;
static const uint32 TOWTRUCK_HOIST_UP_LIMIT = 10000;
static const float TOWTRUCK_ROT_ANGLE = 0.4f;
static const float TOWTRUCK_WIRE_LENGTH = 1.0f;
static const int16 DEFAULT_COLLISION_EXTENDLIMIT = 2500;
static const float FRONT_DAMAGE_MAG_MIN_BONNET = 0.3f;
static const float FRONT_DAMAGE_MAG_MIN_WSCREEN = 0.2f;
static const float FRONT_DAMAGE_MAG_MIN_WING = 0.35f;
static const float fBurstForceMult = 0.03f;
static const float ROLL_ONTO_WHEELS_FORCE = 0.0025f;

bool CAutomobile::m_sAllTaxiLights;

CVector PACKER_COL_PIVOT(0.0f, 0.0f, 2.0f);
CVector DOZER_COL_PIVOT(0.0f, 1.0f, -0.5f);

CColPoint aAutomobileColPoints[RHINO_NUM_SUSPENSION_LINES];

static const CVector vecTURRET_CENTRE(0.0f, -1.394f, 2.296f);
static const CVector vecBARREL_END(0.0f, 2.95f, 2.97f);
static const CVector vecTURBAR = vecBARREL_END - vecTURRET_CENTRE;

static const uint8 nNumWheels = 4;

rw::Object* GetCurrentAtomicObjectCB(rw::Object* pObject, void* data)
{
    if (pObject->flags & rw::Atomic::RENDER)
        *(rw::Atomic**)data = (rw::Atomic*)pObject;

    return pObject;
}

CAutomobile::CAutomobile(int nModelIndex, uint8 CreatedBy, uint8 DoSuspensionLines) : CVehicle(CreatedBy)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_CAR;
    m_BlowUpTimer = 0.0f;
    nBrakesOn = 0;

    if (m_sAllTaxiLights)
        m_nAutomobileFlags.bTaxiLight = true;
    else
        m_nAutomobileFlags.bTaxiLight = false;
    m_nAutomobileFlags.bShouldNotChangeColour = false;
    m_nAutomobileFlags.bWaterTight = false;
    m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
    m_nAutomobileFlags.bCanBeVisiblyDamaged = true;
    m_nAutomobileFlags.bTankExplodesCars = true;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nAutomobileFlags.bIsMonsterTruck = false;

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    if ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (CGeneral::GetRandomNumber() & 3) == 0)
    {
        AddVehicleUpgrade(MODEL_HYDRALICS);
    }

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    m_fGasPedalAudioRevs = 0.0f;
    m_fEngineRevs = 0.0f;
    m_fEngineForce = 0.0f;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;

    if (pHandling->mFlags & MF_IS_VAN)
        m_nVehicleFlags.bIsVan = true;
    if (pHandling->mFlags & MF_IS_BIG)
        m_nVehicleFlags.bIsBig = true;
    if (pHandling->mFlags & MF_IS_BUS)
        m_nVehicleFlags.bIsBus = true;
    if (pHandling->mFlags & MF_IS_LOW)
        m_nVehicleFlags.bLowVehicle = true;

    if (m_nVehicleFlags.bIsBus)
    {
        Door[FRONT_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);

        rw::Object* pRwObject;

        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]);
        pRwObject->flags = 0;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]);
        pRwObject->flags = 0;
    }
    else if (m_nVehicleFlags.bIsVan)
    {
        Door[REAR_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_POS_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[REAR_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (pHandling->mFlags & MF_REVERSE_BONNET)
        Door[BONNET].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);
    else
        Door[BONNET].Init(PI * 0.3f, 0.0f, DOOR_DIRN_POS_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);

    if (pHandling->mFlags & MF_HANGING_BOOT)
        Door[BOOT].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else if (pHandling->mFlags & MF_TAILGATE_BOOT)
        Door[BOOT].Init(HALFPI, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else
        Door[BOOT].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_LATCHES);

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    for (int i = 0; i < MAX_DOORS; i++)
        DoorRotation[i] = CGeneral::GetRandomNumberInRange(-DAMAGED_DOOR_MAX_ANGLE, DAMAGED_DOOR_MAX_ANGLE);

    if (GetModelIndex() == MODEL_TOWTRUCK && m_aCarNodes[CAR_MISC_B])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_MISC_B, 2, 1.0f);
    }
    else if (GetModelIndex() == MODEL_TRACTOR && m_aCarNodes[CAR_BOOT])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_BOOT, 1, 1.0f);
    }

    if (hFlagsLocal & HF_SWINGING_CHASSIS)
    {
        ChassisDoor.m_nDoorState = 1;

        float fMaxAngle = 0.02f;
        if (GetModelIndex() == MODEL_COPCARVG || GetModelIndex() == MODEL_ESPERANT)
            fMaxAngle = 0.03f;
        else if (GetModelIndex() == MODEL_STRETCH)
            fMaxAngle = 0.01f;

        ChassisDoor.Init(fMaxAngle * PI, fMaxAngle * -PI, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_SPRING | DOOR_FLAG_KEEP_STATE);
    }
    else if (GetModelIndex() == MODEL_FIRELA)
    {
        ChassisDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_KEEP_STATE | DOOR_FLAG_SLOW);
        ChassisDoor.m_nDoorState = 1;
    }

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    ZRot = ZRotSpeed = 0.0f;

    m_nBusDoorTimer = 0;
    m_nBusDoorStart = 0;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    pEntityThatSetUsOnFire = NULL;

    m_fGasPedalAudioRevs = 0.0f;

    fPrevSpeed = 0.0f;
    m_nSuspensionHydraulics = 0;
    m_nOldSuspensionHydraulics = 0;
    m_fMovingStepCarry = 0.0f;

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aGroundPhysicalPtrs[i] = NULL;
        m_aGroundOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        m_aWheelRatios[i] = 1.0f;
        m_aRatioHistory[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelAngularVelocity[i] = 0.0f;
        m_aWheelLongitudinalSlip[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;

        aWheelSkidmarkType[i] = SKIDMARKTYPE_DEFAULT;
        bWheelBloody[i] = false;
    }

    nNoOfContactWheels = 0;
    m_nDriveWheelsOnGround = 0;
    m_nDriveWheelsOnGroundLastFrame = 0;
    m_fHeightAboveRoad = 0.0f;
    m_fRearHeightAboveRoad = 0.0f;
    m_fExtraTractionMult = 1.0f;
    m_fTyreTemp = 1.0f;

    if (DoSuspensionLines)
        SetupSuspensionLines();

    SetStatus(STATUS_SIMPLE);
    m_nNumPassengers = 0;

    if (m_eDoorLockState == CARLOCK_UNLOCKED)
    {
        if (IsLawEnforcementVehicle())
            m_eDoorLockState = CARLOCK_LOCKED_INITIALLY;
    }

    GunOrientation = 0.0f;
    GunElevation = 0.05f;
    PropRotate = 0.0f;
    HeliRequestedOrientation = -1.0f;
    m_HarvesterTimer = 0;
    RightDoorOpenForDriveBys = 0.0f;
    LeftDoorOpenForDriveBys = 0.0f;

    // model -2 isn't a real model, so this test is dead code
    if (m_nModelIndex == -2)
    {
        rw::Object* pWheel = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        pWheel->flags = 0;

        if (m_nModelIndex == -2)
        {
            CMatrix matrix;
            matrix.Attach((&m_aCarNodes[CAR_WHEEL_RF]->matrix), false);
            CMatrix mat2((&m_aCarNodes[CAR_WHEEL_LF]->matrix), false);
            CVector vecFLeft = mat2.GetTranslate();
            vecFLeft.y = 0.0f;
            vecFLeft.x += 0.1f;
            matrix.SetTranslate(vecFLeft);
            matrix.UpdateRW();
        }
    }
    else if (m_nModelIndex == MODEL_RHINO)
    {
        m_nPhysicalFlags.bNotDamagedByBullets = true;
        m_nPhysicalFlags.bIgnoresExplosions = true;
    }

    m_pFxSysNitro1 = NULL;
    m_pFxSysNitro2 = NULL;

    m_VehicleAudioEntity.Initialise(this);

    m_heliDustRatio = 0.0f;
    m_statusWhenEngineBlown = 0;
}

CAutomobile::~CAutomobile()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    StopNitroEffect();

    m_VehicleAudioEntity.Terminate();
}

void CAutomobile::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CAutomobile::SetupModelNodes()
{
    for (int32 i = 0; i < MAX_CAR_NODES; i++)
        m_aCarNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((rw::Clump*)m_pRwObject, m_aCarNodes);
}

void CAutomobile::SetupSuspensionLines()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    bool bFirstTime = false;
    if (pColData->m_pLineArray == NULL)
    {
        if (GetModelIndex() == MODEL_RHINO)
            pColData->m_nNoOfLines = RHINO_NUM_SUSPENSION_LINES;
        else
            pColData->m_nNoOfLines = MAX_WHEELS;

        pColData->m_pLineArray = (CColLine*)CMemoryMgr::Malloc(pColData->m_nNoOfLines * sizeof(CColLine), 0);
        bFirstTime = true;
    }

    int16 i;
    for (i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            if (posn.x > 0.0f)
                posn.x += 0.15f;
            else
                posn.x -= 0.15f;
        }

        m_aWheelSuspensionHeights[i] = posn.z;

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;
        posn.z += -pHandling->fSuspensionUpperLimit + pHandling->fSuspensionLowerLimit - pModelInfo->GetWheelScale(i == 0 || i == 2) * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[FRONT_LEFT_WHEEL];
    fLength *= 1.0f - 1.0f / (4.0f * pHandling->fSuspensionForce);
    m_fHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(true) * 0.5f;
    fStart = pColData->m_pLineArray[3].m_vecStart.z;
    fLength = m_fSuspensionLength[REAR_RIGHT_WHEEL];
    fLength *= 1.0f - 1.0f / (4.0f * pHandling->fSuspensionForce);
    m_fRearHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(false) * 0.5f;

    for (i = 0; i < MAX_WHEELS; i++)
        m_aWheelSuspensionHeights[i] = -m_fHeightAboveRoad + pModelInfo->GetWheelScale(i == 0 || i == 2) * 0.5f;

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fMaxDist)
        colModel.GetBoundSphere().m_fRadius = fMaxDist;

    if (m_nModelIndex == MODEL_RCBANDIT)
    {
        colModel.GetBoundSphere().m_fRadius = 2.0f;
        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
            pColData->m_pSphereArray[i].m_fRadius = 0.3f;
    }

    if ((pHandling->mFlags & MF_FORCE_GRND_CLEARANCE) && bFirstTime)
    {
        float MIN_CLEARANCE_ON_MODEL = 0.25f;
        if (GetModelIndex() == MODEL_KART)
            MIN_CLEARANCE_ON_MODEL = 0.12f;

        float fMinPos = MIN_CLEARANCE_ON_MODEL - m_fHeightAboveRoad;
        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fMinPos)
            {
                if (pColData->m_pSphereArray[i].m_fRadius > 0.4f)
                    pColData->m_pSphereArray[i].m_fRadius = CMaths::Max(0.4f, pColData->m_pSphereArray[i].m_vecCentre.z - fMinPos);

                pColData->m_pSphereArray[i].m_vecCentre.z = fMinPos + pColData->m_pSphereArray[i].m_fRadius;
            }
        }
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        for (int nSide = 0; nSide < 2; nSide++)
        {
            for (int nLine = 0; nLine < MAX_WHEELS; nLine++)
            {
                float fMaxMult = 1.0f - (nLine + 1) * 0.2f;
                float fMinMult = (nLine + 1) * 0.2f;
                pColData->m_pLineArray[4 + nSide * 4 + nLine].m_vecStart =
                    fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecStart + fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecStart;
                pColData->m_pLineArray[4 + nSide * 4 + nLine].m_vecEnd =
                    fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecEnd + fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecEnd;
            }
        }
    }
}

void CAutomobile::HydraulicControl()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    float fWheelRad = pModelInfo->m_wheelScale * 0.5f;
    float aWheelColPts[MAX_WHEELS];

    if (GetStatus() != STATUS_PLAYER)
    {
        if (GetStatus() != STATUS_PHYSICS || m_nSpecialColModel < 0)
            return;
    }

    if (hFlagsLocal & HF_HYDRAULICS_NOT_AVAILABLE)
        return;

    float fStdUpper, fStdLower, fStdLength;
    float fJackedUpper, fJackedLower, fJackedLength;
    uint16 i;
    CVector posn;

    CPlayerPed* pPlayerPed = NULL;
    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver && pDriver->IsPlayer())
            pPlayerPed = (CPlayerPed*)pDriver;

        if (CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
            return;
    }

    if (!GetSpecialColModel())
        return;

    CColModel& colModel = CVehicle::m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData* pColData = colModel.GetCollisionData();

    if (m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper >= 100.0f)
    {
        float fLowestSphereZ = 0.0f;
        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fLowestSphereZ)
                fLowestSphereZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
        }

        pModelInfo->GetWheelPosn(0, posn, false);
        fLowestSphereZ -= posn.z;

        fStdUpper = pHandling->fSuspensionUpperLimit;
        fStdLower = pHandling->fSuspensionLowerLimit;
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
            fStdLength = (fStdUpper - fStdLower) * LOWRIDER_HYDRAULIC_FORCE_MULT;
        else
            fStdLength = (fStdUpper - fStdLower) * HYDRAULIC_FORCE_MULT;

        fStdUpper = fStdLower + fStdLength;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper = fStdUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower = fStdLower;

        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            fJackedUpper = fStdUpper - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
        }
        else
        {
            fJackedUpper = fStdUpper - HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - HYDRAULIC_JACKED_MOVE_DIFF;
        }

        {
            float fMinJacked = fLowestSphereZ + HYDRAULIC_MIN_JACKED_OVERLAP;
            if (fJackedUpper < fMinJacked)
                fJackedUpper = fMinJacked;
        }
        fJackedLength = fJackedUpper - fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper = fJackedUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower = fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper = fStdUpper - (1.0f - HYDRAULIC_CRAWL_LENGTH_MULT) * fStdLength * 0.5f;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower = fStdLower + (1.0f - HYDRAULIC_CRAWL_LENGTH_MULT) * fStdLength * 0.5f;

        fLowestSphereZ = fWheelRad + fLowestSphereZ;
        if (m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower > fLowestSphereZ - HYDRAULIC_MIN_OVERLAP)
        {
            float fMoveDown = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower - (fLowestSphereZ - HYDRAULIC_MIN_OVERLAP);
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper -= fMoveDown;
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower -= fMoveDown;
        }
    }
    else
    {
        fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper;
        fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower;
        fStdLength = fStdUpper - fStdLower;
        fJackedUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper;
        fJackedLower = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower;
        fJackedLength = fJackedUpper - fJackedLower;
    }

    bool bResetHistory = false;
    if (m_nSuspensionHydraulics < CRAWL_COUNTER && fPrevSpeed > MAX_RESTING_SPEED && GetGasPedal() != 0.0f)
    {
        if (m_nSuspensionHydraulics == 0)
        {
            m_nSuspensionHydraulics = CRAWL_COUNTER;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_ON, 0.0f);
            bResetHistory = true;
        }
        else
            // the counters count 30 fps frames, not frames (a parked car dropped at once at high fps); as
            // at 30 fps
            m_nSuspensionHydraulics = MIN(CRAWL_COUNTER, m_nSuspensionHydraulics + (int32)CTimer::GetTicks30());
    }
    else if (m_nSuspensionHydraulics > 0 && m_nSuspensionHydraulics < ACTIVE_COUNTER + 1 && fPrevSpeed < MAX_LOWER_SPEED)
    {
        m_nSuspensionHydraulics -= MIN((int32)m_nSuspensionHydraulics, (int32)CTimer::GetTicks30());
        if (m_nSuspensionHydraulics == 0)
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_OFF, 0.0f);
    }

    if (pPlayerPed && pPlayerPed->GetPadFromPlayer()->HornJustDown())
    {
        if (m_nSuspensionHydraulics < JACKED_COUNTER)
            m_nSuspensionHydraulics = JACKED_COUNTER;
        else
            m_nSuspensionHydraulics = ACTIVE_COUNTER;

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fJackedUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fJackedLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fJackedLength;
                m_fLineLength[i] = fWheelRad + fJackedLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            bResetHistory = true;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
        }
        else
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fStdUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fStdLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fStdLength;
                m_fLineLength[i] = fWheelRad + fStdLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }
    else
    {
        float fControlArray[MAX_WHEELS] = {1.0f, 1.0f, 1.0f, 1.0f};
        float fNewUpper, fNewLength;
        float fOldLowerPos;
        float fMaxLineEndDelta = 0.0f;

        if (GetStatus() == STATUS_PHYSICS)
        {
            fControlArray[0] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0];
            fControlArray[1] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1];
            fControlArray[2] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2];
            fControlArray[3] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3];
        }
        else if (pPlayerPed && !pPlayerPed->GetPadFromPlayer()->GetHydraulicJump())
        {
            float fGunLR = pPlayerPed->GetPadFromPlayer()->GetCarGunLeftRight();
            float fGunUD = pPlayerPed->GetPadFromPlayer()->GetCarGunUpDown();

            float fStickMag = CMaths::Sqrt(fGunLR * fGunLR + fGunUD * fGunUD) * HYDRAULIC_STICK_CONTROL_MULT / PAD_STICK_RANGE;
            static float HYDRAULIC_STICK_ROTATE_ANGLE = -PI / 4.0f;
            float fStickAngle = CMaths::ATan2(fGunLR, fGunUD) + HYDRAULIC_STICK_ROTATE_ANGLE;

            float fControl_3_0 = CMaths::Cos(fStickAngle) * fStickMag;
            float fControl_2_1 = CMaths::Sin(fStickAngle) * fStickMag;

            fControlArray[0] = CMaths::Max(0.0f, -fControl_3_0);
            fControlArray[1] = CMaths::Max(0.0f, -fControl_2_1);
            fControlArray[2] = CMaths::Max(0.0f, fControl_2_1);
            fControlArray[3] = CMaths::Max(0.0f, fControl_3_0);
        }

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            // as the counters above, 30 fps frames
            if (m_nSuspensionHydraulics < JACKED_COUNTER + 4)
                m_nSuspensionHydraulics = MIN(JACKED_COUNTER + 4, m_nSuspensionHydraulics + (int32)CTimer::GetTicks30());

            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fJackedUpper + (fStdUpper - fJackedUpper) * fControlArray[i];
                fNewLength = fJackedLength + (fStdLength - fJackedLength) * fControlArray[i];

                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }
        else
        {
            if (fControlArray[0] != 0.0f || fControlArray[1] != 0.0f || fControlArray[2] != 0.0f || fControlArray[3] != 0.0f)
            {
                if (m_nSuspensionHydraulics == 0)
                {
                    fControlArray[3] = 0.0f;
                    fControlArray[2] = 0.0f;
                    fControlArray[1] = 0.0f;
                    fControlArray[0] = 0.0f;
                }
                m_nSuspensionHydraulics = ACTIVE_COUNTER;
            }
            else if (m_nSuspensionHydraulics == 0)
            {
                fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper;
                fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower;
                fStdLength = fStdUpper - fStdLower;
            }

            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fStdUpper + (fJackedUpper - fStdUpper) * fControlArray[i];
                fNewLength = fStdLength + (fJackedLength - fStdLength) * fControlArray[i];

                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - (m_aWheelRatios[i] * m_fLineLength[i]);

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }

        if (fJackedLower - fStdLower != 0.0f && CMaths::Abs(fMaxLineEndDelta / (fJackedLower - fStdLower)) > 0.01)
        {
            fOldLowerPos = (fMaxLineEndDelta + (fJackedLower - fStdLower)) * 0.5f / (fJackedLower - fStdLower);
            if (fOldLowerPos < 0.0f)
                fOldLowerPos = 0.0f;
            else if (fOldLowerPos > 1.0f)
                fOldLowerPos = 1.0f;

            if (fOldLowerPos < 0.4f || fOldLowerPos > 0.6f)
                bResetHistory = true;

            static const float TRIGGER_MOVEMENT_DOWN = 0.05f;
            static const float TRIGGER_MOVEMENT_UP = 0.05f;
            static const float TRIGGER_MOVEMENT_UP_SLOW = 0.025f;
            if (fOldLowerPos < 0.5f - CTimer::GetTimeStep() * TRIGGER_MOVEMENT_DOWN)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP_SLOW + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }

    if (bResetHistory)
    {
        for (i = 0; i < MAX_WHEELS; i++)
        {
            float tempRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            m_aRatioHistory[i] = (m_aWheelRatios[i] - tempRatio) / (1.0f - tempRatio);
        }
    }

    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3] = 0.0f;
}

// the moving parts' step is truncated to whole units each frame, so they move slower at high fps and not at
// all at very high fps: a 30 fps frame's whole step, shared out over the frame's share of it with the fraction carried,
// as at 30 fps
int16 CAutomobile::TakeMovingStep(float fStepPerTimeStep)
{
    if (CTimer::GetTimeStep() >= TIMER_STEP_AT_30FPS)
        return (int16)(CTimer::GetTimeStep() * fStepPerTimeStep);

    m_fMovingStepCarry += (int16)(TIMER_STEP_AT_30FPS * fStepPerTimeStep) * CTimer::GetTimeStepRatio30();
    int16 nStep = (int16)m_fMovingStepCarry;
    m_fMovingStepCarry -= nStep;
    return nStep;
}

bool CAutomobile::UpdateMovingCollision(float fScriptControl)
{
    CPad* pPad = NULL;

    if (GetModelIndex() == MODEL_PACKER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_CEMENT ||
        GetModelIndex() == MODEL_ANDROM || GetModelIndex() == MODEL_FORKLIFT)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    if (GetStatus() != STATUS_PLAYER)
    {
        if (fScriptControl < 0.0f)
            return false;

        if (GetModelIndex() != MODEL_PACKER && GetModelIndex() != MODEL_DOZER && GetModelIndex() != MODEL_DUMPER && GetModelIndex() != MODEL_CEMENT &&
            GetModelIndex() != MODEL_ANDROM && GetModelIndex() != MODEL_FIRELA && GetModelIndex() != MODEL_FORKLIFT)
            return false;
    }
    else
    {
        if (pDriver == NULL || !pDriver->IsPlayer() || CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
            return false;

        pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
    }

    if (GetModelIndex() == MODEL_CEMENT || GetModelIndex() == MODEL_FIRELA)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else if (pPad)
        {
            if (pPad->GetCarGunUpDown() < -10.0f)
            {
                m_nSuspensionHydraulics =
                    CMaths::Min((float)DEFAULT_COLLISION_EXTENDLIMIT,
                                (float)(m_nSuspensionHydraulics - TakeMovingStep((2 * pPad->GetCarGunUpDown()) * DEFAULT_COLLISION_MOVERATE / PAD_STICK_RANGE)));
            }
            else if (m_nSuspensionHydraulics > 0)
            {
                m_nSuspensionHydraulics =
                    CMaths::Max(0.0f, (float)(m_nSuspensionHydraulics - TakeMovingStep((pPad->GetCarGunUpDown() + 100) * DEFAULT_COLLISION_MOVERATE / PAD_STICK_RANGE)));
            }
        }
        return false;
    }

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel& colModelDefault = pModelInfo->GetColModel();
    CCollisionData* pColDataDefault = colModelDefault.GetCollisionData();

    if (!GetSpecialColModel())
        return false;

    CColModel& colModel = m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData* pColData = colModel.GetCollisionData();

    int32 i;
    bool bMovedStuff = false;
    CVector vecTempVertex;
    CVector vecPivot;

    if (fScriptControl >= 0.0f || (pPad && CMaths::Abs(pPad->GetCarGunUpDown()) > 10.0f))
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else
        {
            float fMoveRate = DEFAULT_COLLISION_MOVERATE;
            if (GetModelIndex() == MODEL_FORKLIFT)
                fMoveRate = pPad->GetCarGunUpDown() < 0.0f ? FORKLIFT_COLLISION_MOVERATE : FORKLIFT_COLLISION_RETURNRATE;

            m_nSuspensionHydraulics = MAX(0, m_nSuspensionHydraulics + TakeMovingStep(pPad->GetCarGunUpDown() * fMoveRate / PAD_STICK_RANGE));
            if (m_nSuspensionHydraulics > DEFAULT_COLLISION_EXTENDLIMIT)
                m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT;
        }

        CMatrix matRot;

        if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_A]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_DUMPER && GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK && m_aCarNodes[CAR_MISC_C])
        {
            matRot.SetRotateX(CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_C]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            matRot.SetRotateX(CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_E]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_PACKER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_A]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetTranslate(0.0f, 0.0f, FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics);
            vecPivot = CVector(0.0f, 0.0f, 0.0f);
        }

        float fMaxMovedColZ = -1000.0f;
        float fMinMovedColZ = 1000.0f;

        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            if (pColData->m_pTriangleArray[i].m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                DecompressTranslationVector(vecTempVertex, pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex1]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex1], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(vecTempVertex, pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex2]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex2], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(vecTempVertex, pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex3]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex3], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }
            }
        }

        if (pColData->m_pTrianglePlaneArray)
        {
            for (i = 0; i < pColData->m_nNoOfTriangles; i++)
            {
                pColData->m_pTrianglePlaneArray[i].Set(pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i]);
            }
        }

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_data.m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                pColData->m_pSphereArray[i].m_vecCentre = matRot * (pColDataDefault->m_pSphereArray[i].m_vecCentre - vecPivot) + vecPivot;
                if (pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius > fMaxMovedColZ)
                {
                    fMaxMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius;
                }
                else if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fMinMovedColZ)
                {
                    fMinMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                }
            }
        }

        if (fMaxMovedColZ > colModelDefault.GetBoundBoxMax().z)
        {
            colModel.SetBoundBoxMax(CVector(colModel.GetBoundBoxMax().x, colModel.GetBoundBoxMax().y, fMaxMovedColZ));
        }
        if (fMinMovedColZ < colModelDefault.GetBoundBoxMin().z)
        {
            colModel.SetBoundBoxMin(CVector(colModel.GetBoundBoxMin().x, colModel.GetBoundBoxMin().y, fMinMovedColZ));
        }
        bMovedStuff = true;
    }
    else
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    return bMovedStuff;
}

CVector CAutomobile::AddMovingCollisionSpeed(CVector& vecOffset)
{
    CVector vecResult(0.0f, 0.0f, 0.0f);
    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_DISABLED || (m_nSuspensionHydraulics != 0 || m_nOldSuspensionHydraulics != 0))
    {
        float fAngleMult = 0.0f;
        float fAngleSpeed;
        CVector vecPivot(0.0f, 0.0f, 0.0f);

        if (m_nSuspensionHydraulics - m_nOldSuspensionHydraulics > 100 || m_nSuspensionHydraulics - m_nOldSuspensionHydraulics < -100)
        {
            return vecResult;
        }

        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
        {
            fAngleMult = CMonsterTruck::DUMPER_COL_ANGLEMULT;
            vecPivot = m_aCarNodes[CAR_MISC_C]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_PACKER)
        {
            fAngleMult = PACKER_COL_ANGLEMULT;
            vecPivot = PACKER_COL_PIVOT;
        }
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            fAngleMult = DOZER_COL_ANGLEMULT;
            vecPivot = m_aCarNodes[CAR_MISC_A]->matrix.pos;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            fAngleMult = CPlane::ANDROM_COL_ANGLE_MULT;
            vecPivot = m_aCarNodes[CAR_MISC_E]->matrix.pos;
        }

        if (GetModelIndex() == MODEL_FORKLIFT)
        {
            static const float TEST_FORKLIFT_VEL_MULT = 2.0f;
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed = fAngleSpeed / CTimer::GetTimeStep() * TEST_FORKLIFT_VEL_MULT * FORKLIFT_MOVE_MULT;
            vecResult = fAngleSpeed * GetMatrix().GetUp();
        }
        else if (fAngleMult != 0.0f)
        {
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed *= fAngleMult / CTimer::GetTimeStep();

            vecResult.x = fAngleSpeed;
            vecResult = Multiply3x3(GetMatrix(), vecResult);
            vecResult = CrossProduct(vecResult, vecOffset - Multiply3x3(GetMatrix(), vecPivot));
        }
    }
    return vecResult;
}

void CAutomobile::GetComponentWorldPosition(int32 component, CVector& posn)
{
    rw::Matrix* pMatrix;
    if (m_aCarNodes[component])
    {
        pMatrix = m_aCarNodes[component]->getLTM();
        posn = pMatrix->pos;
    }
}

bool CAutomobile::IsComponentPresent(int32 component) const
{
    return m_aCarNodes[component];
}

void CAutomobile::OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    CMatrix matrix((&m_aCarNodes[index]->matrix), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        FORLIST(lnk, m_aCarNodes[index]->objectList)
        if (!CVehicleModelInfo::ClearAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTCULL))
            break;
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            FORLIST(lnk, m_aCarNodes[index]->objectList)
            if (!CVehicleModelInfo::SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTCULL))
                break;

            if (bPlaySoundSample)
            {
                m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_OPEN), 0.0f);
            }
        }
    }
    else if (timeRatio == 0.0f)
    {
        if (Damage.GetDoorStatus(DoorID) == DT_DOOR_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_INTACT);
        }
        else if (Damage.GetDoorStatus(DoorID) == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        }

        if (bPlaySoundSample)
        {
            m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_CLOSE), 0.0f);
        }
    }

    orien[Door[DoorID].RetAxes()] = Door[DoorID].RetDoorAngle();
    matrix.SetRotate(orien[0], orien[1], orien[2]);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

float CAutomobile::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

bool CAutomobile::IsDoorReady(eDoors DoorID) const
{
    if (Door[DoorID].IsClosed() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorFullyOpen(eDoors DoorID) const
{
    if (Door[DoorID].IsFullyOpen() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorClosed(eDoors DoorID) const
{
    return Door[DoorID].IsClosed() ? true : false;
}

bool CAutomobile::IsDoorMissing(eDoors DoorID) const
{
    uint8 Status = Damage.GetDoorStatus(DoorID);
    if (Status == DT_DOOR_MISSING)
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsOpenTopCar() const
{
    if (GetModelIndex() == MODEL_COMET && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    if (GetModelIndex() == MODEL_STALLION && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    return false;
}

void CAutomobile::dmgDrawCarCollidingParticles(const CVector& DamagePosition, float fImpulse, eWeaponType weaponType)
{
    if (GetIsOnScreen())
    {
        int32 iImpulse = (int32)fImpulse;

        if (weaponType != WEAPONTYPE_UNARMED && weaponType != WEAPONTYPE_FLOWERS)
        {
            CVector sparkDir = m_vecMoveSpeed;
            float sparkSpeed = sparkDir.NormaliseAndMag();
            sparkSpeed *= -10.0f;
            CVector pos = DamagePosition;
            g_fx.AddSparks(pos, sparkDir, sparkSpeed, (iImpulse / 10 + 4) & 63, m_vecMoveSpeed, true, 0.3f, 1.0f);
            // ray traced lights: the sparks flash, a little over where it's struck
            RtShadowsAddSpark(pos, CVector(0.0f, 0.0f, 1.0f), this);
        }

        FxPrtMult_c fxMults(0.4f, 0.4f, 0.4f, 0.6f, 0.4f, 1.0f, 0.1f);

        CVector vel(0.0f, 0.0f, 0.0f);

        CVector carToDamage = DamagePosition - GetPosition();
        CVector pos = GetPosition() + carToDamage * 0.7f;

        CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
        float vehSpeed = moveVec.Magnitude();
        int32 numParticles = (int32)(vehSpeed * 4.0f);
        if (numParticles < 1)
        {
            numParticles = 1;
        }

        for (int32 i = 0; i < numParticles; i++)
        {
            CVector pos2;            // unused
            g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
        }

        if (m_vecMoveSpeed.MagnitudeSqr() > 0.25f * 0.25f)
        {
            rw::RGBA col = CVehicleModelInfo::GetVehicleColour(m_colour1);
            col.red = m_lightingFromCollision * col.red;
            col.green = m_lightingFromCollision * col.green;
            col.blue = m_lightingFromCollision * col.blue;
            g_fx.AddDebris(pos, col, 0.06f, iImpulse / 100 + 1);
        }
    }
}

void CAutomobile::ProcessCarOnFireAndExplode(bool forceExplode)
{
    uint8 EngineDamage = Damage.GetEngineStatus();

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() != STATUS_WRECKED && !m_nVehicleFlags.bIsDrowning)
    {
        int32 triggerFire = 0;            // 1: start the small "fire_car" effect, 2: the bigger "fire_large"

        if (m_fxSysEngFire == NULL && GetVehicleType() != VEHICLE_TYPE_PLANE && GetVehicleType() != VEHICLE_TYPE_HELI)
            triggerFire = 1;

        if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            // 1: blown on the ground (it burns out at full speed), 2: in the air (five times slower)
            if (m_statusWhenEngineBlown == 0)
            {
                if (IsInAir())
                    m_statusWhenEngineBlown = 2;
                else
                    m_statusWhenEngineBlown = 1;
            }

            if (forceExplode)
            {
                BlowUpCar(pEntityThatSetUsOnFire, false);
            }
            else
            {
                bool isRC = false;
                if (GetModelIndex() == MODEL_RCBARON || GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN || GetModelIndex() == MODEL_RCBANDIT ||
                    GetModelIndex() == MODEL_RCTIGER)
                    isRC = true;

                if (m_statusWhenEngineBlown == 1 || isRC)
                {
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                }
                else
                {
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds() * 0.2f;
                }

                if (!(m_BlowUpTimer > 5000.0f))
                {
                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);

                    if (isRC)
                    {
                        fxMults.m_alpha = 0.15f;
                        fxMults.m_size = 0.3f;
                        fxMults.m_life = 0.3f;
                    }

                    if (CTimer::IsTick30Period(2))
                    {
                        CVector pos = GetPosition();
                        CVector vel;

                        if (isRC)
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 0.4f);
                            pos.x += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                            pos.y += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                        }
                        else
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                            pos.x += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                            pos.y += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                        }

                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                    }
                }
                else
                {
                    BlowUpCar(pEntityThatSetUsOnFire, false);
                }

                if (GetStatus() == STATUS_PLAYER)
                {
                    if (m_fxSysEngFire == NULL && m_BlowUpTimer > 2500.0f)
                        triggerFire = 2;
                }
                else if (GetModelIndex() != MODEL_RCBARON && GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN && GetModelIndex() != MODEL_RCBANDIT &&
                         GetModelIndex() != MODEL_RCTIGER)
                {
                    if (CTimer::GetTicks30() && CGeneral::GetRandomNumberInRange(0, 250) < 3)
                    {
                        CExplosion::AddExplosion(this, pEntityThatSetUsOnFire, EXP_TYPE_ROCKET, GetPosition(), 0, true, -1.0f, false);
                    }
                }
            }
        }
        else
        {
            m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
            if (m_BlowUpTimer > 5000.0f)
                BlowUpCar(pEntityThatSetUsOnFire, false);
        }

        if (triggerFire)
        {
            CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
            rw::Matrix* pParentMat = GetRwMatrix();

            if (pParentMat)
            {
                if (triggerFire == 1)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &engineOffset, pParentMat, false);
                else if (triggerFire == 2)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_large", &engineOffset, pParentMat, false);
            }

            if (m_fxSysEngFire)
            {
                m_fxSysEngFire->Play();
            }
        }

        if (m_fxSysEngFire)
        {
            rw::V3d velAdd = GetMoveSpeed() * 50.0f;
            m_fxSysEngFire->SetVelAdd(&velAdd);
            AddRtEngineFireLight();
        }
    }
    else
    {
        m_BlowUpTimer = 0.0f;

        if (m_fxSysEngFire)
        {
            m_fxSysEngFire->Kill();
            m_fxSysEngFire = NULL;
        }
    }

    if (EngineDamage > DT_ENGINE_ON_FIRE && m_nHealth > VEHICLE_HEALTH_ON_FIRE)
    {
        m_nHealth -= 2.0f * CTimer::GetTimeStepRatio30();
    }

    ProcessDelayedExplosion();
}

void CAutomobile::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal, eWeaponType weaponType)
{
    float fPanelDamageMultiplier = 4.0f;
    float fAffectHealthMult = 0.333f;
    float fDamageThreshhold = 25.0f;

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (fImpulse == 0.0f)
    {
        fImpulse = GetDamageImpulseMagnitude();
        nPieceType = GetDamagedPieceType();

        fDamageThreshhold = (m_fMass / 1500.0f) * 25.0f;

        pDamageEntity = GetDamageEntity();

        fAffectHealthMult = 1.0f;

        pVecDamagePos = &m_vecDamagePos;
        pVecDamageNormal = &m_vecDamageNormal;

        if (GetMatrix().GetUp().z < 0.0f && this != FindPlayerVehicle())
        {
            if (m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown || m_nPhysicalFlags.bIsInWater)
                return;

            if (GetStatus() != STATUS_WRECKED)
                m_nHealth = MAX(0.0f, m_nHealth - 4.0f * CTimer::GetTimeStep());
        }

        if (fImpulse == 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            if (CBike::DamageKnockOffRider(this, GetDamageImpulseMagnitude(), GetDamagedPieceType(), GetDamageEntity(), *pVecDamagePos, *pVecDamageNormal))
                return;
        }

        static const float VEH_DAMAGE_TEMPACT_DOTLIM = 0.4f;
        float fDamageFwd = DotProduct(*pVecDamageNormal, GetMatrix().GetForward());

        if (CGame::currArea != AREA_MAIN_MAP && CMaths::Abs(fDamageFwd) > VEH_DAMAGE_TEMPACT_DOTLIM && pDamageEntity && pDamageEntity->GetIsTypeVehicle())
            fImpulse *= 0.333f;

        if (pDamageEntity && pDamageEntity->GetIsTypePed() && ((CPed*)pDamageEntity)->GetIsStanding())
        {
            CPed* pHitPed = (CPed*)pDamageEntity;
            float fPedVelAlongCol = DotProduct(pHitPed->m_extractedVelocity.y * pHitPed->GetMatrix().GetForward(), m_vecDamageNormal);
            if (fPedVelAlongCol < 0.0f)
                fImpulse = MAX(0.0f, fImpulse + fPedVelAlongCol * pHitPed->m_fMass);
        }
    }
    else
    {
        bool bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;
    }

    if (pDamageEntity && pDamageEntity->GetIsTypeBuilding() && DotProduct(*pVecDamageNormal, GetMatrix().GetUp()) > 0.6f)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pDamageEntity && pDamageEntity != FindPlayerPed() && pDamageEntity != FindPlayerVehicle())
            return;
    }

    CVector DamagePosition;
    uint32 LightDamage[MAX_LIGHTS];

    if (pDamageEntity && (pDamageEntity == m_pTowingVehicle || pDamageEntity == m_pVehicleBeingTowed))
        return;

    if (fImpulse > fDamageThreshhold && GetStatus() != STATUS_WRECKED)
    {
        if (GetStatus() == STATUS_PLAYER && fImpulse > 50.0f)
        {
            uint8 nFreq = MIN(250.0f, fImpulse / m_fMass * 800.0f + 100.0f);
            uint16 nLength = 40000 / nFreq;

            GetDriverPad()->StartShake(nLength, nFreq, 2000);
        }

        if (pDamageEntity)
        {
            if (pDamageEntity->GetIsTypeVehicle())
            {
                LastDamagedWeaponType = WEAPONTYPE_RAMMEDBYCAR;
                pLastDamageEntity = pDamageEntity;

                REGISTER_REFERENCE(pLastDamageEntity, &pLastDamageEntity);
            }
        }

        for (int32 iLight = 0; iLight < MAX_LIGHTS; iLight++)
        {
            LightDamage[iLight] = Damage.GetLightStatus((eLights)iLight);
        }

        if (GetStatus() == STATUS_PLAYER && !HasRemoteDriver())
        {
            CWorld::Players[CWorld::PlayerInFocus].vehicle_time_counter = CTimer::GetTimeInMilliseconds();
        }

        float speedSqr = m_vecMoveSpeed.MagnitudeSqr();

        if (speedSqr > 0.0004f)
        {
            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);
        }

        if (GetMatrix().GetUp().z > 0.0f || speedSqr > 0.3f)
        {
            // the front bumper's hit spreads to what's behind it, one bit each: 1 the bonnet, 2 the windscreen, 4 the
            // left wing, 8 the right wing (none set: only the piece hit takes damage)
            uint32 nDamageChoices = 0;
            float fSideForce = 0.0f;
            float fSideOffset = 0.0f;

            switch (nPieceType)
            {
                case COLPOINT_PIECETYPE_FRONTBUMPER:
                    Damage.ApplyDamage(this, CT_PANEL_FRONT_BUMPER, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);

                    fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                    fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight());
                    fSideOffset /= GetColModel().GetBoundBox().m_vecMax.x;

                    if (fSideOffset > 0.7f || (fSideOffset > 0.5f && fSideForce < -0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                        nDamageChoices = 8;
                    else if (fSideOffset < -0.7f || (fSideOffset < -0.5f && fSideForce > 0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                        nDamageChoices = 4;

                    if (Damage.GetPanelStatus(FRONT_BUMPER) >= DT_PANEL_BASHED &&
                        (fImpulse > FRONT_DAMAGE_MAG_MIN_BONNET * m_fMass || (weaponType < WEAPONTYPE_LAST_WEAPONTYPE && 0 == (CGeneral::GetRandomNumber() & 3))))
                        nDamageChoices |= 1;
                    if (Damage.GetPanelStatus(FRONT_BUMPER) >= DT_PANEL_BASHED2 && fImpulse > FRONT_DAMAGE_MAG_MIN_WSCREEN * m_fMass)
                        nDamageChoices |= 2;

                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_BONNET:
                    if (nDamageChoices == 0 || (nDamageChoices & 1))
                    {
                        Damage.ApplyDamage(this, CT_DOOR_BONNET, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_FRONTLEFTWING:
                    if (nDamageChoices == 0 || (nDamageChoices & 4))
                    {
                        Damage.ApplyDamage(this, CT_PANEL_FRONT_LEFT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_FRONTRIGHTWING:
                    if (nDamageChoices == 0 || (nDamageChoices & 8))
                    {
                        Damage.ApplyDamage(this, CT_PANEL_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_WINDSCREEN:
                    if (nDamageChoices == 0 || (nDamageChoices & 2))
                    {
                        Damage.ApplyDamage(this, CT_PANEL_WINDSCREEN, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    break;

                case COLPOINT_PIECETYPE_REARBUMPER:
                    Damage.ApplyDamage(this, CT_PANEL_REAR_BUMPER, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                    fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight());
                    fSideOffset /= GetColModel().GetBoundBox().m_vecMax.x;

                    // the rear bumper's spread: 0x10 the boot, 0x20 the rear left door, 0x40 the rear right door (vans)
                    if (m_nVehicleFlags.bIsVan && fSideOffset > 0.1f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                        nDamageChoices = 0x40;
                    else if (m_nVehicleFlags.bIsVan && fSideOffset < -0.1f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                        nDamageChoices = 0x20;

                    if (Damage.GetPanelStatus(REAR_BUMPER) < DT_PANEL_BASHED2)
                        nDamageChoices |= 0x10;

                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_TRUNK:
                    if (nDamageChoices == 0 || (nDamageChoices & 0x10))
                    {
                        Damage.ApplyDamage(this, CT_DOOR_BOOT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_REARLEFTDOOR:
                    if (nDamageChoices == 0 || (nDamageChoices & 0x20))
                    {
                        Damage.ApplyDamage(this, CT_DOOR_REAR_LEFT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    if (nDamageChoices == 0)
                        break;

                case COLPOINT_PIECETYPE_REARRIGHTDOOR:
                    if (nDamageChoices == 0 || (nDamageChoices & 0x40))
                    {
                        Damage.ApplyDamage(this, CT_DOOR_REAR_RIGHT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    }
                    break;

                case COLPOINT_PIECETYPE_FRONTLEFTDOOR:
                    Damage.ApplyDamage(this, CT_DOOR_FRONT_LEFT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    break;

                case COLPOINT_PIECETYPE_FRONTRIGHTDOOR:
                    Damage.ApplyDamage(this, CT_DOOR_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier, pHandling->fCollisionDamageMultiplier);
                    break;
            }
        }

        fImpulse -= fDamageThreshhold;
        fImpulse *= pHandling->fCollisionDamageMultiplier;
        fImpulse *= 0.6f;

        fImpulse = fAffectHealthMult * fImpulse;

        if (m_nModelIndex == MODEL_SECURICA)
        {
            if (GetDamageEntity() && GetDamageEntity()->GetStatus() == STATUS_PLAYER)
                fImpulse *= 7.0f;
        }

        if (m_nModelIndex == MODEL_RCRAIDER || m_nModelIndex == MODEL_RCGOBLIN || m_nModelIndex == MODEL_RCTIGER)
        {
            fImpulse *= 30.0f;
        }

        if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO)
            fImpulse *= 15.0f;

        if (fImpulse > 0.0f)
        {
            if (GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle() && ((CVehicle*)GetDamageEntity())->pDriver && pDriver && fImpulse > 5.0f)
            {
                CVehicle* pVehicle = (CVehicle*)GetDamageEntity();
                CVehicle* pOtherVehicle = this;
                CVector v;
                v.FromSubtract(pVehicle->m_vecMoveSpeed, m_vecMoveSpeed);

                if (DotProduct(m_vecDamageNormal, v) < 0.0f)
                {
                    pVehicle = this;
                    pOtherVehicle = (CVehicle*)GetDamageEntity();
                }

                ReactToVehicleDamage(pVehicle->pDriver);
            }

            int16 OldHealth;
            OldHealth = m_nHealth;

            if (this == FindPlayerVehicle())
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                    m_nHealth -= fImpulse / 2.0f;
                else
                    m_nHealth -= fImpulse / 6.0f;
            }
            else
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                {
                    if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle())
                        m_nHealth -= fImpulse / 1.5f;
                    else
                        m_nHealth -= fImpulse * 0.25f;
                }
                else
                {
                    m_nHealth -= fImpulse / 12.0f;
                }
            }

            if (m_nHealth <= 0 && OldHealth > 0)
            {
                m_nHealth = 1.0f;

                if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO && FindPlayerVehicle() != this)
                    BlowUpCar(GetDamageEntity(), false);
            }
        }

        for (int32 iLight = 0; iLight < MAX_LIGHTS; iLight++)
        {
            if (LightDamage[iLight] != DT_LIGHT_SMASHED && Damage.GetLightStatus((eLights)iLight) == DT_LIGHT_SMASHED)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_LIGHT_SMASH, 0.0f);
                break;
            }
        }
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        if (Damage.GetEngineStatus() < DT_ENGINE_ON_FIRE)
        {
            Damage.SetEngineStatus(DT_ENGINE_ON_FIRE);
            m_BlowUpTimer = 0.0f;

            pEntityThatSetUsOnFire = GetDamageEntity();
            if (pEntityThatSetUsOnFire)
                pEntityThatSetUsOnFire->RegisterReference(&pEntityThatSetUsOnFire);
        }
    }
    else if (m_nModelIndex == MODEL_BFINJECT)
    {
        if (m_nHealth < 400.0f)
            Damage.SetEngineStatus(DT_ENGINE_HEAVY_SMOKE);
        else if (m_nHealth < 600.0f)
            Damage.SetEngineStatus(DT_ENGINE_SMOKING);
    }
}

void CAutomobile::SetHeliOrientation(float Orientation)
{
    HeliRequestedOrientation = Orientation;
}

void CAutomobile::ClearHeliOrientation()
{
    HeliRequestedOrientation = -1.0f;
}

void CAutomobile::ProcessFlyingCarStuff() {}

void CAutomobile::SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);
    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    if (Status == DT_PANEL_BASHED2)
    {
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            return;
        }
        // 4, as in FixPanel
        for (int i = 0; i <= 3; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                BouncingPanels[i].SetPanel(index, 0, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                return;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                return;
            }
        }
    }
    else if (Status == DT_PANEL_BASHED)
    {
        SetComponentVisibility(m_aCarNodes[index], 2);
    }
    else if (Status == DT_PANEL_MISSING)
    {
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, 0);
        SetComponentVisibility(m_aCarNodes[index], 0);
    }
}

void CAutomobile::SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);

    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    if (Status == DT_PANEL_BASHED2)
    {
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            return;
        }
        // 4, as in FixPanel
        for (int i = 0; i <= 3; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                if (index != CAR_WINDSCREEN && index != CAR_WING_LF && index != CAR_WING_RF)
                {
                    BouncingPanels[i].SetPanel(index, 1, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                }
                break;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                break;
            }
        }
        SetComponentVisibility(m_aCarNodes[index], 2);
    }
    else if (Status == DT_PANEL_BASHED)
    {
        if (PanelID == WINDSCREEN_PANEL)
        {
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_WINDSCREEN_SHATTER, 0.0f);
        }
        SetComponentVisibility(m_aCarNodes[index], 2);
    }
    else if (Status == DT_PANEL_MISSING)
    {
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, CG_PANEL);
        else if (PanelID == WINDSCREEN_PANEL)
            CGlass::CarWindscreenShatters(this, false);
        SetComponentVisibility(m_aCarNodes[index], 0);
    }
}

void CAutomobile::SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(DoorID);

    int32 index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!CanDoorsBeDamaged() && Status > DT_DOOR_BASHED && DoorID != BONNET && DoorID != BOOT)
    {
        Door[DoorID].Open(0.0f);
        Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        return;
    }

    if (DoorID == BOOT && pHandling->bNoswingBoot)
    {
        if (Status == DT_DOOR_SWINGING_FREE)
        {
            if (((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
                Status = DT_DOOR_BASHED;
            else
                Status = DT_DOOR_MISSING;
        }
        else if (Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
            Status = DT_DOOR_MISSING;

        Damage.SetDoorStatus(BOOT, Status);
    }

    if (Status == DT_DOOR_BASHED)
    {
        if (((CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }

        if (Door[DoorID].m_fPrevAngle != 0.0f)
        {
            Door[DoorID].m_fAngle = 0.0f;
            Door[DoorID].m_fPrevAngle = 0.0f;
            Door[DoorID].m_fAngVel = 0.0f;

            CMatrix matrix((&m_aCarNodes[index]->matrix), false);
            CVector posn = matrix.GetTranslate();
            matrix.SetRotate(0.0f, 0.0f, 0.0f);
            matrix.Translate(posn);
            matrix.UpdateRW();

            m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(AUDIO_EVENT_CAR_BONNET_CLOSE + DoorID), 0.0f);
        }
    }
    else if (Status == DT_DOOR_MISSING)
    {
        if (!bDontSpawnStuff)
        {
            if (DoorID == BONNET)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, SpawnFlyingComponent(index, 3));
            }
            else if (DoorID == BOOT)
                SpawnFlyingComponent(index, CG_BOOT);
            else
                SpawnFlyingComponent(index, CG_DOOR);
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
    }
    else if (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
    {
        FORLIST(lnk, m_aCarNodes[index]->objectList)
        if (!CVehicleModelInfo::SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)1024 /* VEHICLE_ATOMIC_DONTCULL */))
            break;
        if (DoorID == BONNET)
            Door[DoorID].m_fAngVel = 0.2f;
    }
}

CPhysical* CAutomobile::SpawnFlyingComponent(int32 index, uint32 type)
{
    if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS)
        return NULL;

    if (m_aCarNodes[index] == NULL)
        return NULL;

    rw::Atomic* pCurrentAtomic = NULL;
    rw::Atomic** ppAtomicData = &pCurrentAtomic;

    FORLIST(lnk, m_aCarNodes[index]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
    if (pCurrentAtomic == NULL)
        return NULL;

    CObject* pComponent = new CObject();

    if (pComponent == NULL)
        return NULL;

    rw::Matrix* pMatrix = m_aCarNodes[index]->getLTM();

    if (index == CAR_WINDSCREEN)
    {
        pComponent->SetModelIndexNoCreate(MODELID_CAR_BONNET);
    }
    else
    {
        switch (type)
        {
            case CG_WHEEL:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_WHEEL);
                break;
            case CG_BONNET:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_BONNET);
                pComponent->SetCentreOfMass(0.0f, 0.4f, 0.0f);
                break;
            case CG_BOOT:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_BOOT);
                pComponent->SetCentreOfMass(0.0f, -0.3f, 0.0f);
                break;
            case CG_DOOR:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_DOOR);
                pComponent->SetCentreOfMass(0.0f, -0.5f, 0.0f);
                pComponent->m_nFlags.bDrawLast = true;
                break;
            case CG_BUMPER:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_BUMPER);
                {
                    CMatrix matBumperTemp(pMatrix, false);
                    float fSidePos = DotProduct(matBumperTemp.GetTranslate() - GetPosition(), GetMatrix().GetRight());
                    pComponent->SetCentreOfMass(-fSidePos, 0.0f, 0.0f);
                }
                break;
            default:
                pComponent->SetModelIndexNoCreate(MODELID_CAR_PANEL);
                break;
        }
    }

    pComponent->RefModelInfo(m_nModelIndex);

    rw::Frame* pFrame = rw::Frame::create();

    pCurrentAtomic = pCurrentAtomic->clone();
    *(&pFrame->matrix) = *pMatrix;
    pCurrentAtomic->setFrame(pFrame);

    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    pComponent->AttachToRwObject((rw::Object*)pCurrentAtomic, true);

    pComponent->m_nFlags.bDontStream = true;
    pComponent->SetMass(10.0f);
    pComponent->SetTurnMass(25.0f);
    pComponent->SetAirResistance(0.97f);
    pComponent->SetElasticity(0.1f);
    // 0.008f * 10.0f / 0.75f, folded one bit lower
    pComponent->SetBuoyancyConstant(0.10666668f);

    pComponent->ObjectCreatedBy = TEMP_OBJECT;
    pComponent->SetIsStatic(false);
    pComponent->m_nObjectFlags.bIsPickUp = false;
    pComponent->m_nObjectFlags.bParentIsACar = true;
    pComponent->m_colour1 = m_colour1;
    pComponent->m_colour2 = m_colour2;
    pComponent->m_dirtLevel = GetBodyDirtLevelUInt8();

    pComponent->SetRemapTexture(m_pRemapTexture, m_remapTxdIndex);

    CObject::nNoTempObjects++;
    if (CObject::nNoTempObjects > 20)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 4000;
    else if (CObject::nNoTempObjects > 10)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 10000;
    else
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000;

    pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
    if (pComponent->m_vecMoveSpeed.z > 0.0f)
        pComponent->m_vecMoveSpeed.z *= 1.5f;
    else if (GetMatrix().GetUp().z > 0.0 && (type == CG_BONNET || type == CG_BOOT || index == CAR_WINDSCREEN))
        pComponent->m_vecMoveSpeed.z = pComponent->m_vecMoveSpeed.z * -1.5f + 0.04f;
    else
        pComponent->m_vecMoveSpeed.z *= 0.25f;
    pComponent->m_vecMoveSpeed.x *= 0.75f;
    pComponent->m_vecMoveSpeed.y *= 0.75f;

    pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;

    CVector vecTemp = pComponent->GetPosition() - GetPosition();
    vecTemp.Normalise();

    if (type == CG_BONNET || type == CG_BOOT || index == CAR_WINDSCREEN)
    {
        vecTemp += GetMatrix().GetUp();
        if (GetMatrix().zz > 0.0f)
        {
            float fTemp = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
            pComponent->GetMatrix().Translate(fTemp * GetMatrix().GetUp());
        }
    }

    pComponent->ApplyMoveForce(vecTemp);

    if (type == CG_WHEEL)
    {
        pComponent->SetTurnMass(5.0f);
        pComponent->m_vecTurnSpeed.x = 0.5f;
        pComponent->SetAirResistance(0.99f);
    }

    if (GetStatus() == STATUS_WRECKED && IsVisible() && DotProduct(TheCamera.GetPosition() - GetPosition(), vecTemp) > -0.5f)
    {
        vecTemp = TheCamera.GetPosition() - GetPosition();
        vecTemp.Normalise();
        vecTemp.z += 0.3f;
        pComponent->ApplyMoveForce(CAR_DEBRIS_TOWARDCAM_MULT * vecTemp);
    }

    if (CCollision::ProcessColModels(pComponent->GetMatrix(), CModelInfo::GetColModel(pComponent->GetModelIndex()), GetMatrix(), GetColModel(), CWorld::m_aTempColPts, NULL, NULL,
                                     false) > 0)
    {
        pComponent->m_pNOCollisionVehicle = this;
    }

    if (m_nPhysicalFlags.bRenderScorched)
        pComponent->m_nPhysicalFlags.bRenderScorched = true;

    CWorld::Add(pComponent);

    return pComponent;
}

void CAutomobile::ReduceHornCounter()
{
    if (m_cHorn > 0)
    {
        m_cHorn--;
    }
}

// the splash colour is computed and thrown away: only the CTimeCycle calls and the rand are left
void CAutomobile::ProcessBuoyancy()
{
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        if (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.z < -1.0f)
        {
            BlowUpCar(this, false);
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;

        float fBuoyancyFraction = BuoyancyForce.z / (m_fMass * PHYSICAL_GRAVITY * MAX(0.01f, CTimer::GetTimeStep()));

        if (m_fBuoyancyConstant < m_fMass * PHYSICAL_GRAVITY)
        {
            fBuoyancyFraction *= m_fMass * PHYSICAL_GRAVITY / m_fBuoyancyConstant * 1.05f;
        }

        if (m_nPhysicalFlags.bExtraHeavy)
            fBuoyancyFraction *= 1.5f;

        float fPow = CMaths::Pow(CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction), CTimer::GetTimeStep());

        if (GetModelIndex() == MODEL_VORTEX && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            // the vortex hovercraft keeps its speed on water
        }
        else
        {
            m_vecMoveSpeed *= fPow;
            m_vecTurnSpeed *= fPow;
        }

        bool bDoBigHeliSplash = false;
        // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15f, Heli.cpp)
        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.15f)
        {
            if (GetModelIndex() != MODEL_SEASPAR && GetModelIndex() != MODEL_LEVIATHN)
            {
                float fSuckDownMult = MAX(1.0f, 8.0f * fBuoyancyFraction);
                ApplyMoveForce(-2.0f * BuoyancyForce / fSuckDownMult);
                m_vecTurnSpeed *= fPow;

                if (fBuoyancyFraction > 0.9f)
                {
                    m_aWheelAngularVelocity[1] = 0.0f;
                    bDoBigHeliSplash = true;
                }
                else
                {
                    return;
                }
            }
            else if (fBuoyancyFraction > 3.0f)
            {
                m_aWheelAngularVelocity[1] = 0.0f;
                bDoBigHeliSplash = true;
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        CVector vecOldMoveSpeed;            // unused

        if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && fBuoyancyFraction < 3.0f && (GetMatrix().GetUp().z > -0.5f || fBuoyancyFraction < 0.6f))
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if (GetModelIndex() == MODEL_VORTEX && GetStatus() == STATUS_PLAYER && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if (bDoBigHeliSplash || fBuoyancyFraction >= 1.0f ||
                 (fBuoyancyFraction > 0.6f && (m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT ||
                                               m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)))
        {
            m_nPhysicalFlags.bIsInWater = true;
            m_nVehicleFlags.bIsDrowning = true;
            if (m_vecMoveSpeed.z < -0.1f)
                m_vecMoveSpeed.z = -0.1f;

            if (m_fBuoyancyConstant > m_fMass * PHYSICAL_GRAVITY * 100.0f / 125.0f)
                // sinks by a step a frame; per second as at 30 fps
                m_fBuoyancyConstant -= m_fMass * 0.001f * PHYSICAL_GRAVITY * CTimer::GetTimeStepRatio30();

            if (m_fBuoyancyConstant < m_fMass * PHYSICAL_GRAVITY)
                m_nVehicleFlags.bEngineOn = false;

            if (pDriver)
            {
                pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;
                if (pDriver->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                {
                    if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE && m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)
                    {
                        CVector vecNorm = -m_vecMoveSpeed;
                        vecNorm.Normalise();
                        CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm, m_fMass * m_vecMoveSpeed.Magnitude(), 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, false, false);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                        if (pDriver->IsPlayer())
                            ((CPlayerPed*)pDriver)->HandlePlayerBreath(true, 1.0f);
                        m_nVehicleFlags.bEngineOn = false;
                    }
                    else if (pDriver->IsPlayer())
                    {
                        ((CPlayerPed*)pDriver)->HandlePlayerBreath(true, 1.0f);
                    }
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

            for (int32 i = 0; i < m_nMaxPassengers; i++)
            {
                if (pPassengers[i])
                {
                    pPassengers[i]->m_nPhysicalFlags.bForceFullWaterCheck = true;
                    if (pPassengers[i]->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                    {
                        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE && m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT && m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)
                        {
                            CVector vecNorm = -m_vecMoveSpeed;
                            vecNorm.Normalise();
                            CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm, m_fMass * m_vecMoveSpeed.Magnitude(), 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, false, false);
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                            if (pPassengers[i]->IsPlayer())
                                ((CPlayerPed*)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else if (pPassengers[i]->IsPlayer())
                        {
                            ((CPlayerPed*)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else
                        {
                            CPedDamageResponseCalculator damageResponseCalculator(this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                            CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, 0, false, true);
                            if (event.AffectsPed(pPassengers[i]))
                                damageResponseCalculator.ComputeDamageResponse(pPassengers[i], event.GetDamageResponseData(), true);
                            else
                                event.GetDamageResponseData().SetDamageCalculated();
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }
        }
        else
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        m_nVehicleFlags.bIsDrowning = false;
        m_nPhysicalFlags.bForceFullWaterCheck = false;

        m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

        CVector vecWheelSpeed;
        CVector vecWheelPos;

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && g_surfaceInfos.IsWater(m_aWheelColPoints[i].GetSurfaceTypeB()))
            {
                vecWheelPos = m_aWheelColPoints[i].GetPosition() + 0.3f * GetMatrix().GetUp() - GetPosition();
                vecWheelSpeed = GetSpeed(vecWheelPos);
                {
                    CVector vecSplash(0.0f, 0.0f, 0.0f);
                }
            }
        }
    }
}

void CAutomobile::ProcessControl()
{
    ZoneScopedN("CAutomobile::ProcessControl");
    bool forceExplode = false;
    static float fThrust;
    float fDriveForce = 0.0f;
    float fFriction = 0.0f;
    // nCarFlags (ProcessAI's nProcContFlags): 1 extra grip and drive force (the car cheats, AI cars chasing a wanted
    // player, the rc bandit), 2 more of both (a chaser far behind), 8 bogged down in soft ground (no bump shakes),
    // 0x10 the taxi boost
    uint32 nCarFlags = 0;

    if (m_nVehicleFlags.bUseCarCheats)
        nCarFlags |= PROCCONT_EXTRA_GRIP;

    CColModel* pColModel = &GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();

    nBrakesOn = 0;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nVehicleFlags.bRestingOnPhysical = false;

    m_VehicleAudioEntity.Service();

    if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        if (DriverlessControl.Mission == CDriverlessControl::MISSION_PLANE_CRASH_AND_BURN || DriverlessControl.Mission == CDriverlessControl::MISSION_HELI_CRASH_AND_BURN ||
            (GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE && m_statusWhenEngineBlown == 2 /* in the air */))
        {
            if (GetStatus() != STATUS_WRECKED)
            {
                if ((GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.0f) || !IsInAir())
                {
                    if (m_vecMoveSpeed.z >= 0.0f || m_nPhysicalFlags.bIsInWater)
                        forceExplode = true;
                }
            }
        }
    }

    if (nCarFlags & PROCCONT_TAXI_BOOST)
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_nNitroBoosts = NITRO_INFINITE_BOOSTS;
    }

    if (m_nVehicleFlags.bIsBus)
        ProcessAutoBusDoors();

    ProcessCarAlarm();

    UpdateClumpAlpha();

    UpdatePassengerList();

    if (pDriver)
    {
        if (!m_nVehicleFlags.bDriverLastFrame && BombOnBoard == CARBOMB_ONIGNITION_ACTIVE)
        {
            DelayedExplosion = CARBOMB_ONIGNITION_FUSE;
            pDelayedExplosionInflictor = pBombOwner;
            if (pDelayedExplosionInflictor)
                pDelayedExplosionInflictor->RegisterReference(&pDelayedExplosionInflictor);
        }
        m_nVehicleFlags.bDriverLastFrame = true;
    }
    else
    {
        m_nVehicleFlags.bDriverLastFrame = false;
    }

    if (ProcessAI(nCarFlags))
        return;

    bool bSkipPhysics = false;

    if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
    {
        bool bForceStatic = false;
        if (m_nVehicleFlags.bVehicleColProcessed == false && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f && m_vecMoveSpeed.z == 0.0f &&
            !(m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f && m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f && m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f &&
              m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f))
            bForceStatic = true;

        float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            if (GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle())
                fMoveSpeedLimit = 0.003f;
            else
                fMoveSpeedLimit = 0.009f;
            fTurnSpeedLimit = 0.003f;
            fDistanceLimit = 0.1f;
        }
        else if (GetStatus() == STATUS_WRECKED)
        {
            fMoveSpeedLimit = 0.006f;
            fTurnSpeedLimit = 0.0015f;
            fDistanceLimit = 0.015f;
        }
        else
        {
            fMoveSpeedLimit = 0.003f;
            fTurnSpeedLimit = 0.003f * 0.3f;
            fDistanceLimit = 0.005f;
        }

        // the averages are per frame, the speed limits have the frame's step in them and the distance is
        // the frame's: averaged, limited and counted (30 fps frames still) as at 30 fps
        float fAverageShare = 1.0f - CMaths::Pow(0.5f, CTimer::GetTimeStepRatio30());
        m_vecAverageMoveSpeed += (m_vecMoveSpeed - m_vecAverageMoveSpeed) * fAverageShare;
        m_vecAverageTurnSpeed += (m_vecTurnSpeed - m_vecAverageTurnSpeed) * fAverageShare;
        if (((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * TIMER_STEP_AT_30FPS) &&
             (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * TIMER_STEP_AT_30FPS) &&
             GetDistanceTravelled() < fDistanceLimit * CTimer::GetTimeStepRatio30() &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()) &&
             !(m_nPhysicalFlags.bIsInWater && (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < 2500.0f)) ||
            bForceStatic)
        {
            m_nNoOfStaticFrames += (uint8)MIN(CTimer::GetTicks30(), 10u);
            if (m_nNoOfStaticFrames > 10 || bForceStatic)
            {
                if (!bForceStatic || m_nNoOfStaticFrames > 10)
                    m_nNoOfStaticFrames = 10 + 1;            // capped one past the limit, the counter grows by 30fps ticks and a frame with none has to stay static

                bSkipPhysics = true;
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }

        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && nNoOfContactWheels == 0 && GetDamageImpulseMagnitude() <= 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if (GetModelIndex() == MODEL_VORTEX)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
    }

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aGroundPhysicalPtrs[i])
        {
            m_nVehicleFlags.bRestingOnPhysical = true;
            if (!CWorld::bForceProcessControl && m_aGroundPhysicalPtrs[i]->GetIsInSafePosition())
            {
                SetWasPostponed(true);
                return;
            }
        }
    }

    // on a car that's about to sleep it counts its still frames too, they stop in the same frame
    eGroundMotion groundMotion = GetGroundMotion();
    if (groundMotion != GROUND_STILL)
        bSkipPhysics = false;
    if (groundMotion == GROUND_MOVING)
        m_nNoOfStaticFrames = 0;

    VehicleDamage(0.0f, 0, NULL, NULL, NULL, WEAPONTYPE_RAMMEDBYCAR);

    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_FIRETRUK || GetModelIndex() == MODEL_SWATVAN))
    {
        FireTruckControl(NULL);
    }
    else if (GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_RCTIGER)
    {
        TankControl();
    }
    else if (GetModelIndex() == MODEL_PACKER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_CEMENT ||
             GetModelIndex() == MODEL_ANDROM || GetModelIndex() == MODEL_FORKLIFT)
    {
        if (UpdateMovingCollision(-1.0f))
            bSkipPhysics = false;
    }
    else if (GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR)
    {
        TowTruckControl();
    }
    else if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
    {
        HydraulicControl();
    }
    // the taxi boost jumps too, and doesn't get hydraulics
    else if ((nCarFlags & PROCCONT_TAXI_BOOST) && GetStatus() == STATUS_PLAYER && m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
    {
        BoostJumpControl();
    }

    if (hFlagsLocal & HF_NOS_INSTALLED)
        NitrousControl(0);
    else
        StopNitroEffect();

    // the bomb button arms a fitted timed or ignition bomb
    if (FindPlayerVehicle() == this && CPad::GetPad(0)->CarGunJustDown())
    {
        if (BombOnBoard == CARBOMB_TIMED)
        {
            BombOnBoard = CARBOMB_TIMED_ACTIVE;
            DelayedExplosion = CARBOMB_TIMED_FUSE;
            pDelayedExplosionInflictor = FindPlayerPed();
            CGarages::TriggerMessage("GA_12", -1, 3000, -1);
        }
        else if (BombOnBoard == CARBOMB_ONIGNITION)
        {
            BombOnBoard = CARBOMB_ONIGNITION_ACTIVE;
            CGarages::TriggerMessage("GA_12", -1, 3000, -1);
        }
    }

    if (bSkipPhysics)
    {
        SkipPhysics();
        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_fTyreTemp = 1.0f;
    }
    else
    {
        if (!m_nVehicleFlags.bVehicleColProcessed)
            ProcessControlCollisionCheck(true);

        bool bPreviouslyInWater = m_nPhysicalFlags.bIsInWater;
        bool bHasHitWall = GetHasHitWall();
        bool bGrounded = false;
        if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
            bGrounded = true;

        CPhysical::ProcessControl();

        if (GetModelIndex() == MODEL_SKIMMER)
        {
            CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
            int32 nHandlingIndex = pModelInfo->m_handlingId;
            ProcessBoatControl(mod_HandlingManager.GetBoatPointer(nHandlingIndex), GunOrientation, bHasHitWall, bGrounded);
            if (m_nPhysicalFlags.bIsInWater)
                m_nPhysicalFlags.bForceFullWaterCheck = true;
            else
                m_nPhysicalFlags.bForceFullWaterCheck = false;
        }
        else
        {
            ProcessBuoyancy();
        }

        if (!bPreviouslyInWater && m_nPhysicalFlags.bIsInWater)
        {
            if (pDriver && pDriver->IsPlayer())
            {
                ((CPlayerPed*)pDriver)->ResetPlayerBreath();
            }
            else
            {
                for (int32 i = 0; i < m_nMaxPassengers; i++)
                {
                    if (pPassengers[i] && pPassengers[i]->IsPlayer())
                        ((CPlayerPed*)pPassengers[i])->ResetPlayerBreath();
                }
            }
        }

        if (GetModelIndex() == MODEL_RCBARON)
            ProcessFlyingCarStuff();

        float ratio;
        if (!m_nAutomobileFlags.bIsMonsterTruck)
        {
            int32 i = 0;
            do
            {
                ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                m_aWheelRatios[i] = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);
            }
            while (++i < 4);
        }

        CVector aWheelSpeeds[MAX_WHEELS];
        CVector aWheelOffsets[MAX_WHEELS];

        ProcessSuspension();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                bMoreSkidMarks[i] = false;
                aWheelSkidmarkType[i] = (eSkidmarkType)g_surfaceInfos.GetSkidmarkType(m_aWheelColPoints[i].GetSurfaceTypeB());
                if (aWheelSkidmarkType[i] == SKIDMARKTYPE_SANDY)
                    bMoreSkidMarks[i] = true;

                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            }
            else if (pColData->m_useDisksNotLines)
            {
                aWheelOffsets[i] = pColData->GetDisk(i).m_vecCentre;
                aWheelOffsets[i].z -= pColData->GetDisk(i).m_fRadius;
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
            }
            else
            {
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd);
            }
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
                m_aGroundPhysicalPtrs[i] = NULL;
            }
        }

        float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

        if (m_nVehicleFlags.bAudioChangingGear && GetGasPedal() > 0.4f && GetBrakePedal() < 0.1f && fSpeed > 0.15f && this == FindPlayerVehicle() &&
            TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_1STPERSON)
        {
            bool bOkToChange = false;
            if (GetStatus() == STATUS_PLAYER && !(pHandling->mFlags & MF_IS_BUS))
            {
                if (m_nBusDoorTimer > 0)
                {
                    if (m_nBusDoorTimer > CTimer::GetTimeElapsedInMilliseconds())
                        m_nBusDoorTimer -= CTimer::GetTimeElapsedInMilliseconds();
                    else
                        m_nBusDoorTimer = 0;
                }
                else
                {
                    bOkToChange = true;
                    m_nBusDoorTimer = GEARCHANGE_INTERVAL;            // the bus door timer doubles as the gear change timer
                }
            }

            if ((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT) &&
                (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT))
            {
                ApplyTurnForce(GEARCHANGE_MULT * CMaths::Min(m_fTurnMass, 2500.0f) * GetMatrix().GetUp(), -1.0f * GetMatrix().GetForward());
            }
        }

        fFriction = m_fBrakePedal * pHandling->fBrakeDeceleration * CTimer::GetTimeStep();

        nNoOfContactWheels = 0;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 0;

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                m_aWheelCounts[i] = 4.0f;
            else
                m_aWheelCounts[i] = MAX(m_aWheelCounts[i] - CTimer::GetTimeStep(), 0.0f);

            if (m_aWheelCounts[i] > 0.0f)
            {
                nNoOfContactWheels++;
                switch (pHandling->Transmission.m_nDriveType)
                {
                    case '4':
                        m_nDriveWheelsOnGround++;
                        break;
                    case 'F':
                        if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                            m_nDriveWheelsOnGround++;
                        break;
                    case 'R':
                        if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                            m_nDriveWheelsOnGround++;
                        break;
                }
            }
        }

        uint8 nDriveForceCheat = 0;
        if ((hFlagsLocal & HF_NOS_INSTALLED) && m_fTyreTemp < 0.0f)
            nDriveForceCheat = 2;
        else if (nCarFlags & PROCCONT_EXTRA_GRIP)
            nDriveForceCheat = 1;

        fDriveForce = 0.0f;
        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & (MF_IS_HELI | MF_IS_PLANE)))
        {
            fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(m_fGasPedal, m_nCurrentGear, m_fGearChangeCount, fSpeed, &m_fEngineRevs, &m_fEngineForce,
                                                                             m_nDriveWheelsOnGround, nDriveForceCheat);
            fDriveForce /= m_fMassMultiplier;
        }

        float fAdhesiveScalar;
        if (GetStatus() == STATUS_PHYSICS)
            fAdhesiveScalar = m_fExtraTractionMult * G_fGravity * pHandling->fTractionMultiplier;
        else
            fAdhesiveScalar = G_fGravity * pHandling->fTractionMultiplier;
        fAdhesiveScalar /= nNumWheels;
        fAdhesiveScalar /= m_fMassMultiplier;

        if (GetModelIndex() == MODEL_VORTEX && ((CPlane*)this)->m_fThrottleControl == 0.0)
            fAdhesiveScalar *= 4.0f;

        if (this != FindPlayerVehicle())
        {
            if (nCarFlags & PROCCONT_EXTRA_GRIP)
            {
                fAdhesiveScalar *= 1.2f;
                fDriveForce *= 1.4f;
                if (nCarFlags & PROCCONT_MORE_GRIP)
                {
                    fAdhesiveScalar *= 1.3f;
                    fDriveForce *= 1.4f;
                }
            }
        }

        static const float fDoSpeepSteerFrac = 4.0f;

        float fSteerLimitNotSkid;
        if (fSpeed > 0.01f && (m_aWheelCounts[FRONT_LEFT_WHEEL] > 0.0f || m_aWheelCounts[REAR_LEFT_WHEEL] > 0.0f) && GetStatus() == STATUS_PLAYER)
        {
            float fRightDotProd = DotProduct(m_vecMoveSpeed, GetMatrix().GetRight());

            CColPoint colTempPoint;
            colTempPoint.SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            colTempPoint.SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
            float fAdhesiveLimit = fAdhesiveScalar * fDoSpeepSteerFrac * 4.0f * g_surfaceInfos.GetAdhesiveLimit(colTempPoint);

            fSteerLimitNotSkid = CMaths::Min(1.0f, fAdhesiveLimit / (fSpeed * fSpeed));
            fSteerLimitNotSkid = CMaths::ASin(fSteerLimitNotSkid) / DEGTORAD(pHandling->fSteeringLock);

            if ((m_fSteerAngle < 0.0 && fRightDotProd > 0.05f) || (m_fSteerAngle > 0.0f && fRightDotProd < -0.05f) || GetIsHandbrakeOn())
                fSteerLimitNotSkid = 1.0f;

            fSteerLimitNotSkid = CMaths::Min(1.0f, fSteerLimitNotSkid);
        }
        else
            fSteerLimitNotSkid = 1.0f;
        m_fSteerAngle *= fSteerLimitNotSkid;

        bool bDoRearWheelsFirst = hFlagsLocal & HF_PROCESS_REARWHEEL_1ST;
        float fUseSteerAngle;
        if (!bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets, fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fUseSteerAngle = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fUseSteerAngle = m_f2ndSteerAngle;
        else
            fUseSteerAngle = -999.0f;

        ProcessCarWheelPair(REAR_LEFT_WHEEL, REAR_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets, fAdhesiveScalar, fDriveForce, fFriction, false);

        if (bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets, fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (GetStatus() == STATUS_PLAYER)
        {
            ProcessSirenAndHorn(!(hFlagsLocal & HF_HYDRAULICS_INSTALLED) && !(nCarFlags & PROCCONT_TAXI_BOOST));
        }
        else if (!IsAlarmActivated())
        {
            ReduceHornCounter();
        }

        if (GetModelIndex() != MODEL_RCBARON)
            ProcessFlyingCarStuff();
    }

    ProcessCarOnFireAndExplode(forceExplode);

    float fBumpShakePad = 0.0f;
    float fSurfaceShakePad = 0.0f;
    float fVelSqr = m_vecMoveSpeed.MagnitudeSqr();
    float fCountWheelSpin = 0.0f;
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        float fWheelRatioDiff;
        fWheelRatioDiff = m_aRatioHistory[i] - m_aWheelRatios[i];
        if (fWheelRatioDiff > 0.3f && !(nCarFlags & PROCCONT_SOFT_GROUND) && fVelSqr > 0.2f * 0.2f)
        {
            if (fWheelRatioDiff > fBumpShakePad)
                fBumpShakePad = fWheelRatioDiff;
        }

        if (m_aWheelRatios[i] < 1.0f && GetStatus() == STATUS_PLAYER)
        {
            float fShake = g_surfaceInfos.GetRoughness(m_aWheelColPoints[i].GetSurfaceTypeB()) * 0.1f;
            fSurfaceShakePad = CMaths::Max(fSurfaceShakePad, fShake);
        }

        if (m_aWheelCounts[i] <= 0.0f && (GetGasPedal() > 0.5f || GetGasPedal() < -0.5f) &&
            (((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) && mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID)) ||
             ((i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL) && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))))
            fCountWheelSpin += CVehicle::WHEELSPIN_INAIR_TARGET_RATE;
        else if (m_aWheelState[i] == WS_SPINNING)
            fCountWheelSpin += CVehicle::WHEELSPIN_TARGET_RATE;

        m_aRatioHistory[i] = m_aWheelRatios[i];
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    if (pHandling->Transmission.m_nDriveType == '4')
        fCountWheelSpin /= 4.0f;
    else
        fCountWheelSpin /= 2.0f;

    float fDampRate = 0.0f;
    if (fCountWheelSpin < m_fWheelSpinForAudio)
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_FALL_RATE, CTimer::GetTimeStep());
    else
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_RISE_RATE, CTimer::GetTimeStep());
    m_fWheelSpinForAudio = m_fWheelSpinForAudio * fDampRate + fCountWheelSpin * (1.0f - fDampRate);

    if ((CTimer::GetTimeInMilliseconds() & 2047) > 800)
    {
        if (fSurfaceShakePad >= 0.29f)
            fBumpShakePad = 0.0f;
        fSurfaceShakePad = 0.0f;
    }

    float fTempMoveSpeed = 0.0f;
    if (!(nCarFlags & PROCCONT_SOFT_GROUND) && (fBumpShakePad > 0.0f || fSurfaceShakePad > 0.0f) && GetStatus() == STATUS_PLAYER &&
        (fTempMoveSpeed = m_vecMoveSpeed.MagnitudeSqr()) > 0.1f * 0.1f)
    {
        fTempMoveSpeed = CMaths::Sqrt(fTempMoveSpeed);
        if (fBumpShakePad > 0.0f)
        {
            uint8 nFreq = MIN(250.0f, 100.0f + fBumpShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 20000.0f * CTimer::GetTimeStep() / nFreq;
            GetDriverPad()->StartShake(nLength, nFreq, 0);
        }
        else
        {
            uint8 nFreq = MIN(150.0f, 40.0f + fSurfaceShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 5000.0f * CTimer::GetTimeStep() / nFreq;
            GetDriverPad()->StartShake(nLength, nFreq, 0);
        }
    }

    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bAudioChangingGear = false;

    if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && m_vecMoveSpeed.Magnitude() < 0.2f)
    {
        bool bDoDamping = false;
        if (GetStatus() == STATUS_PHYSICS &&
            ((CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[0] > 0.5f && CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[1] > 0.5f) ||
             (CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[2] > 0.5f && CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[3] > 0.5f)))
        {
            bDoDamping = true;
        }
        else if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
        {
            CPad* pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
            if (CMaths::Abs(pPad->GetCarGunLeftRight()) > 50.0f && CMaths::Abs(pPad->GetCarGunUpDown()) < 50.0f)
                bDoDamping = true;
        }

        static const float HYDRAULIC_Y_ROTATION_DAMPING = 0.985f;
        static const float HYDRAULIC_Y_ROTATION_SPEED_DAMPING = 5.0f;
        if (bDoDamping)
        {
            float fYRotationResistance = CMaths::Pow(HYDRAULIC_Y_ROTATION_DAMPING, TIMER_STEP_AT_30FPS);
            float fYRotationSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
            float fYRotationDampForce = fYRotationResistance / (1.0f + HYDRAULIC_Y_ROTATION_SPEED_DAMPING * fYRotationSpeed * fYRotationSpeed);
            fYRotationDampForce = CMaths::Pow(fYRotationDampForce, CTimer::GetTimeStep());
            fYRotationDampForce = fYRotationSpeed * fYRotationDampForce - fYRotationSpeed;

            CVector vecTurnForce = -1.0f * GetMatrix().GetUp() * fYRotationDampForce * m_fTurnMass;
            CVector vecTurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyTurnForce(vecTurnForce, vecTurnOffset);
        }
    }

    if (m_pTowingVehicle)
    {
        if (GetStatus() == STATUS_TRAILER)
        {
            bool bApplyToTractor = false;
            if (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f ||
                m_vecMoveSpeed.MagnitudeSqr() > 0.1f * 0.1f)
            {
                bApplyToTractor = true;
                m_pTowingVehicle->UpdateTractorLink(false, false);
            }
            UpdateTrailerLink(false, false);

            if (m_pTowingVehicle && GetStatus() == STATUS_TRAILER)
            {
                if (bApplyToTractor)
                    m_pTowingVehicle->UpdateTractorLink(false, true);
                UpdateTrailerLink(false, true);
            }
        }
        else
        {
            BreakTowLink();
        }
    }
    else if (m_pVehicleBeingTowed)
    {
        if (m_pVehicleBeingTowed->GetStatus() != STATUS_TRAILER)
        {
            m_pVehicleBeingTowed->CleanUpOldReference((CEntity**)&m_pVehicleBeingTowed);
            m_pVehicleBeingTowed = NULL;
        }
        else if (m_pVehicleBeingTowed->m_pTowingVehicle == this)
        {
            RemoveFromMovingList();
            AddToMovingList();
        }
    }

    if (m_nPhysicalFlags.bInfiniteMass && m_nPhysicalFlags.bInfiniteMassFixed)
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
    // a frame's gravity is below a fixed limit at a high frame rate, the car would stop each frame and never settle
    else if (!bSkipPhysics && (GetGasPedal() == 0.0f || GetStatus() == STATUS_WRECKED) && CMaths::Abs(m_vecMoveSpeed.x) < 0.005f * CTimer::GetTimeStepRatio30() &&
             CMaths::Abs(m_vecMoveSpeed.y) < 0.005f * CTimer::GetTimeStepRatio30() && CMaths::Abs(m_vecMoveSpeed.z) < 0.005f * CTimer::GetTimeStepRatio30() &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() == FindPlayerPed()))
    {
        if (!(GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane*)this)->m_fThrottleControl != 0.0f) &&
            !(GetVehicleType() == VEHICLE_TYPE_HELI && ((CHeli*)this)->m_fThrottleControl != 0.0f))
        {
            if (m_nSuspensionHydraulics == 0.0f || m_nSuspensionHydraulics == m_nOldSuspensionHydraulics)
            {
                if (!m_nPhysicalFlags.bIsInWater)
                {
                    // a moving tractor skips the rest
                    if (m_pTowingVehicle &&
                        (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f))
                    {
                    }
                    else
                    {
                        if (m_aRatioHistory[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                            m_aRatioHistory[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
                        {
                            if (GetModelIndex() == MODEL_VORTEX)
                            {
                                m_nNoOfStaticFrames = 0;
                            }
                            else
                            {
                                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                                m_vecTurnSpeed.z = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }

    if (CWeather::Earthquake > 0.0f)
    {
        CVector EPos = GetPosition();
        EPos.z += CGeneral::GetRandomNumberInRange(0.0f, CWeather::Earthquake * 0.5f);
        SetPosition(EPos);
    }

    if (GetModelIndex() == MODEL_COMBINE)
        ProcessHarvester();

    if (GetModelIndex() == MODEL_RHINO &&
        (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f || m_vecTurnSpeed.x != 0.0f || m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f))
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

bool CAutomobile::ProcessAI(uint32& nProcContFlags)
{
    CColModel* pColModel = &GetColModel();

    if (GetModelIndex() == MODEL_RCBANDIT)
    {
        nProcContFlags |= PROCCONT_EXTRA_GRIP;
    }

    if (nProcContFlags & PROCCONT_EXTRA_GRIP)
    {
        m_vecCOM.z = -m_fHeightAboveRoad + 0.3f * m_fSuspensionLength[FRONT_LEFT_WHEEL];
    }
    else if (GetStatus() == STATUS_PHYSICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            if (DriverlessControl.Mission != CDriverlessControl::MISSION_NONE && pColModel->GetCollisionData() && pColModel->GetCollisionData()->m_nNoOfLines > 0)
            {
                m_vecCOM.y = 0.5f * (pColModel->GetCollisionData()->m_pLineArray[0].m_vecStart.y + pColModel->GetCollisionData()->m_pLineArray[1].m_vecStart.y);
                hFlagsLocal |= HF_NPC_NEUTRAL_HANDLING;
            }
            else
            {
                m_vecCOM = pHandling->CentreOfMass;
                hFlagsLocal &= ~HF_NPC_NEUTRAL_HANDLING;
            }
        }

        if (hFlagsLocal & HF_NPC_ANTI_ROLL)
            m_vecCOM.z = pHandling->CentreOfMass.z + (pColModel->GetBoundBoxMin().z - pHandling->CentreOfMass.z) * 0.4f;
    }
    else
    {
        m_vecCOM = pHandling->CentreOfMass;
    }

    if (GetStatus() != STATUS_ABANDONED && GetStatus() != STATUS_WRECKED && GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_DISABLED)
    {
        if (GetIsLawEnforcer())
            ScanForCrimes();
    }

    switch (GetStatus())
    {
        case STATUS_PLAYER:
        {
            if ((pDriver == NULL || pDriver->GetPedState() == PED_EXIT_CAR || pDriver->GetPedState() == PED_DRAGGED_FROM_CAR))
                break;

            CPad* pPad = NULL;
            if (pDriver)
                pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

            PruneReferences();

            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
            {
                ProcessControlInputs(GetDriverPad());
            }

            if (GetStatus() == STATUS_PLAYER && GetVehicleType() != VEHICLE_TYPE_HELI && (GetModelIndex() == MODEL_VORTEX || GetVehicleType() != VEHICLE_TYPE_PLANE) &&
                GetModelIndex() != MODEL_SWATVAN && GetModelIndex() != MODEL_RHINO)
            {
                DoDriveByShootings();
            }

            // sa-mp: only our own are counted
            const uint32 nLess3WheelCounter = HasRemoteDriver() ? 0 : CWorld::Players[CWorld::PlayerInFocus].nCarLess3WheelCounter;
            if (nLess3WheelCounter > 500 && GetVehicleType() != VEHICLE_TYPE_HELI && GetVehicleType() != VEHICLE_TYPE_PLANE)
            {
                float fCountScale = MIN(nLess3WheelCounter - 500, 1000) / 500.0f;
                if (GetMatrix().GetUp().z > -0.4f && pPad)
                {
                    if (!(GetMatrix().GetRight().z > 0.0f))
                        fCountScale *= -1.0f;

                    m_vecCOM.z = pHandling->CentreOfMass.z + fCountScale * CAR_BALANCE_MULT * (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE) * pColModel->GetBoundBoxMax().z;
                }
                else
                {
                    m_vecCOM.z = pHandling->CentreOfMass.z - 0.5f * CAR_BALANCE_MULT * pColModel->GetBoundBoxMax().z;
                }
            }
            else
            {
                m_vecCOM.z = pHandling->CentreOfMass.z;
            }

            if (nNoOfContactWheels == 0 && pPad && GetVehicleType() != VEHICLE_TYPE_HELI && GetVehicleType() != VEHICLE_TYPE_PLANE)
            {
                float fRotSpeed;
                float fRotForce = CAR_INAIR_ROTF;
                if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK)
                    fRotForce = MTRUCK_INAIR_ROTF;
                else
                    fRotForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CAR_INAIR_BALANCE);

                fRotForce *= CMaths::Min(1.0f, 3000.0f / m_fTurnMass);
                fRotForce *= m_fTurnMass;

                float fStickX = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
                float fStickY = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;

                // the mouse, silentpatch: only with steer with mouse on, the camera mouse spun it
                if (CVehicle::m_bEnableMouseSteering && !HasRemoteDriver() && CMaths::Abs(fStickX) < 0.05f && CMaths::Abs(fStickY) < 0.05f)
                {
                    // moved in a frame, as a 30 fps frame's
                    const float fMouseMult = CAR_INAIR_MOUSE_MULT / MAX(0.01f, CTimer::GetTimeStepRatio30());
                    fStickX = CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().x * fMouseMult));
                    fStickY = CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().y * fMouseMult));
                }

                if (pPad->GetHandBrake())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());
                    if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickX < 0.0f) || (fRotSpeed > -CAR_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(), m_vecCOM + GetMatrix().GetForward());
                    }
                }
                else if (!pPad->GetAccelerate())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
                    if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickX < 0.0f) || (fRotSpeed > -CAR_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(), m_vecCOM + GetMatrix().GetUp());
                    }
                }

                if (!pPad->GetAccelerate())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());
                    if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickY < 0.0f) || (fRotSpeed > -CAR_INAIR_ROTLIM && fStickY > 0.0f))
                    {
                        ApplyTurnForce((fRotForce * fStickY * CTimer::GetTimeStep()) * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
                    }
                }
            }

            DoSoftGroundResistance(nProcContFlags);
            break;
        }
        case STATUS_PHYSICS:
            CDriverlessControl::Process(this);

            if (m_nVehicleFlags.bIsBeingCarJacked)
            {
                SetGasPedal(0.0f);
                SetBrakePedal(1.0f);
                SetIsHandbrakeOn(true);
            }

            if ((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
                (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
                (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
                (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND))
            {
                if (GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_SANDKING && GetModelIndex() != MODEL_BFINJECT)
                {
                    m_nAutomobileFlags.bIsBoggedDownInSand = true;

                    if (CWeather::WetRoads > 0.0f)
                        ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * (1.0f - CWeather::WetRoads) * m_fMass * CTimer::GetTimeStep() * m_vecMoveSpeed);
                    else
                        ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * m_fMass * CTimer::GetTimeStep() * m_vecMoveSpeed);
                }
            }
            break;
        case STATUS_ABANDONED:
            for (int w = 0; w < MAX_WHEELS; w++)
            {
                if (m_aGroundPhysicalPtrs[w])
                    m_nVehicleFlags.bRestingOnPhysical = true;
            }

            if (GetVehicleType() == VEHICLE_TYPE_HELI || (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.MagnitudeSqr() < 0.1f))
                SetBrakePedal(1.0f);

            if (m_nVehicleFlags.bRestingOnPhysical)
            {
                SetBrakePedal(0.5f);
            }
            else
            {
                if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
                    SetBrakePedal(0.2f);
                else
                    SetBrakePedal(0.0f);
            }
            SetIsHandbrakeOn(false);
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);

            if (!IsAlarmActivated())
                m_cHorn = 0;

            if (m_nVehicleFlags.bIsBeingCarJacked)
            {
                SetGasPedal(0.0f);
                SetIsHandbrakeOn(true);
                SetBrakePedal(1.0f);
            }
            break;
        case STATUS_PLAYER_DISABLED:
            if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f || (pDriver && pDriver->IsPlayer() &&
                                                          (pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
                                                           pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
                                                           pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN))))
            {
                SetIsHandbrakeOn(true);
                SetBrakePedal(1.0f);
                SetGasPedal(0.0f);
            }
            else
            {
                SetBrakePedal(0.0f);
                SetIsHandbrakeOn(false);
            }
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);

            if (!IsAlarmActivated())
                m_cHorn = 0;
            return false;
        case STATUS_WRECKED:
            SetBrakePedal(0.05f);
            SetIsHandbrakeOn(true);
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);

            if (!IsAlarmActivated())
                m_cHorn = 0;
            break;
        case STATUS_TRAILER:
            SetBrakePedal(0.0f);
            SetIsHandbrakeOn(false);
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);

            if (m_pTowingVehicle == NULL)
                BreakTowLink();
            break;
    }

    return false;
}

void CAutomobile::ProcessControlCollisionCheck(bool bDoMovement)
{
    CMatrix matOld(GetMatrix());

    SetIsStuck(false);

    SkipPhysics();

    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;

    for (int i = 0; i < MAX_WHEELS; i++)
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;

    if (bDoMovement)
    {
        ApplyMoveSpeed();
        ApplyTurnSpeed();

        uint16 nCounter = 0;
        while (CheckCollision() && nCounter++ < 5)
        {
            GetMatrix() = matOld;
            ApplyMoveSpeed();
            ApplyTurnSpeed();
        }
    }
    else
    {
        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        CheckCollision();
        SetUsesCollision(bUsesCollision);
    }

    SetIsInSafePosition(true);
    SetIsStuck(false);
}

void CAutomobile::ProcessHarvester()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    // make sure the harvester's body parts are streamed in
    CStreaming::m_bStreamHarvesterModelsThisFrame = true;

    CMatrix& mat = GetMatrix();
    if (m_vecMoveSpeed.Magnitude2D() > 0.01f)
    {
        if (CTimer::m_FrameCounter & 1)
        {
            CPedPool& pool = CPools::GetPedPool();
            CPed* pPed;
            int32 i = pool.GetSize();

            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed && !pPed->IsPlayer())
                {
                    // is the ped in front of the blades?
                    CVector RelCoors = pPed->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pPed->FlagToDestroyWhenNextProcessed();
                                m_HarvesterTimer = 20;
                                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BODY_HARVEST, 0.0f);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            CObjectPool& pool = CPools::GetObjectPool();
            CObject* pObject;
            int32 i = pool.GetSize();

            while (i--)
            {
                pObject = pool.GetSlot(i);
                if (pObject && (pObject->GetModelIndex() == MODEL_GRASSHOUSE || pObject->GetModelIndex() == MODEL_GRASSPLANT) && pObject->m_nFlags.bIsVisible &&
                    !pObject->m_nFlags.bRenderDamaged)
                {
                    CVector RelCoors = pObject->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pObject->ObjectDamage(99999.0f, NULL, NULL, this, WEAPONTYPE_RUNOVERBYCAR);
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_HarvesterTimer)
    {
        int32 MI = -1;

        CVector ObjectCoors = mat * CVector(-1.2f, -3.8f, 1.5f);
        CVector ObjectSpeed = mat.GetForward() * -0.1f;
        ObjectSpeed.x += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
        ObjectSpeed.y += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);

        switch (m_HarvesterTimer)
        {
            case 1:
                MI = MODEL_KMB_DEADARM;
                break;
            case 2:
                MI = MODEL_KMB_DEADLEG;
                break;
            case 3:
                MI = MODEL_KMB_DEADHEAD;
                break;
            case 4:
                MI = MODEL_KMB_DEADLEG;
                break;
            case 6:
                MI = MODEL_KMB_DEADTORSO;
                break;
            case 7:
                MI = MODEL_KMB_DEADARM;
                break;
        }

        if (MI >= 0)
        {
            CObject* pObj = new CObject(MI, true);
            pObj->SetMatrix(mat);
            pObj->SetPosition(ObjectCoors);
            pObj->SetMoveSpeed(ObjectSpeed);
            pObj->SetTurnSpeed(CGeneral::GetRandomNumberInRange(-0.04f, 0.04f), CGeneral::GetRandomNumberInRange(-0.04f, 0.04f), CGeneral::GetRandomNumberInRange(-0.04f, 0.04f));
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->UpdateRwMatrix();
            pObj->UpdateRwFrame();
            pObj->SetIsStatic(false);

            CObject::nNoTempObjects++;

            CWorld::Add(pObj);
        }
        m_HarvesterTimer--;

        if ((m_HarvesterTimer % 3) == 0)
        {
            FxPrtMult_c fxMults;
            fxMults.SetUp(0.15f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);

            g_fx.m_fxSysSmoke2->AddParticle(&ObjectCoors, &ObjectSpeed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void CAutomobile::Teleport(CVector NewCoors, bool bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);

    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);

    ResetSuspension();
    CWorld::Add(this);
}

void CAutomobile::ProcessSwingingDoor(int32 index, eDoors DoorID)
{
    static const float BONNET_DRAG_MULT = 0.05f;

    uint8 Status = Damage.GetDoorStatus(DoorID);

    if (m_aCarNodes[index] &&
        (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE ||
         (Status < DT_DOOR_BASHED_AND_SWINGING_FREE && GetDamageImpulseMagnitude() > 100.0f && DoorID >= BOOT && (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS))))
    {
        CMatrix matrix((&m_aCarNodes[index]->matrix), false);
        CVector posn(matrix.GetTranslate());

        if ((Status == DT_DOOR_INTACT || Status == DT_DOOR_BASHED) && CanDoorsBeDamaged())
        {
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].ProcessImpact(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset))
            {
                Status++;
                Damage.SetDoorStatus(DoorID, Status);
            }
        }

        if (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            float orien[3];
            orien[0] = 0.0f;
            orien[1] = 0.0f;
            orien[2] = 0.0f;

            if (DoorID == BONNET && (Door[BONNET].m_nDirn & DOOR_DIRN_MASK) == DOOR_DIRN_POS_Y)
            {
                Door[BONNET].m_fAngVel +=
                    CTimer::GetTimeStepRatio30() * DotProduct(m_vecMoveSpeed, BONNET_DRAG_MULT * (0.1f + CMaths::Sin(Door[BONNET].m_fAngle)) * GetMatrix().GetForward());
            }

            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset))
            {
                Status--;
                Damage.SetDoorStatus(DoorID, Status);

                m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_CLOSE), 0.0f);
            }

            orien[Door[DoorID].RetAxes()] = Door[DoorID].RetDoorAngle();
            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();

            if (DoorID == BONNET && Door[BONNET].m_nDoorState == 1 && DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) > 0.4f)
            {
                CPhysical* pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

                SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
                Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);

                if (pBonnet)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed + 0.1f * GetMatrix().GetRight() + 0.5f * GetMatrix().GetUp());
                    else
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed - 0.1f * GetMatrix().GetRight() + 0.5f * GetMatrix().GetUp());
                    pBonnet->ApplyTurnForce(10.0f * GetMatrix().GetUp(), GetMatrix().GetForward());
                }
            }
        }
    }
}

CPhysical* CAutomobile::RemoveBonnetInPedCollision()
{
    if (m_aCarNodes[CAR_BONNET] && (Damage.GetDoorStatus(BONNET) == DT_DOOR_SWINGING_FREE || Damage.GetDoorStatus(BONNET) == DT_DOOR_BASHED_AND_SWINGING_FREE))
    {
        if (Door[BONNET].RetDoorAngle() > Door[BONNET].RetAngleWhenOpen() * 0.4f)
        {
            CPhysical* pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

            SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
            Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);
            return pBonnet;
        }
    }

    return NULL;
}

void CAutomobile::ResetSuspension()
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelRatios[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
    }
}

void CAutomobile::UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags)
{
    if (m_aCarNodes[nWheelIndex] == NULL)
        return;

    bool bFrontWheel = false;
    bool bRearWheel = false;
    int32 nWheelNumber;
    float fRhsWheel;
    float fAckermanSteer = 0.0f;
    CMatrix matrix;
    CVector posn, pos;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    switch (nWheelIndex)
    {
        case CAR_WHEEL_LF:
            nWheelNumber = FRONT_LEFT_WHEEL;
            fRhsWheel = -1.0f;
            bFrontWheel = true;
            if (!(hFlagsLocal & HF_STEER_REARWHEELS))
                fAckermanSteer = m_fSteerAngle;
            break;
        case CAR_WHEEL_RF:
            nWheelNumber = FRONT_RIGHT_WHEEL;
            fRhsWheel = 1.0f;
            bFrontWheel = true;
            if (!(hFlagsLocal & HF_STEER_REARWHEELS))
                fAckermanSteer = m_fSteerAngle;
            break;
        case CAR_WHEEL_LM:
        case CAR_WHEEL_LR:
            nWheelNumber = REAR_LEFT_WHEEL;
            fRhsWheel = -1.0f;
            bRearWheel = true;
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fAckermanSteer = -m_fSteerAngle;
            else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
                fAckermanSteer = m_f2ndSteerAngle;
            break;
        case CAR_WHEEL_RM:
        case CAR_WHEEL_RR:
            nWheelNumber = REAR_RIGHT_WHEEL;
            fRhsWheel = 1.0f;
            bRearWheel = true;
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fAckermanSteer = -m_fSteerAngle;
            else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
                fAckermanSteer = m_f2ndSteerAngle;
            break;
        default:
            return;
    }

    if (fAckermanSteer != 0.0f && !(nOptionFlags & WHEELMATRIX_NO_STEER))
    {
        if (fRhsWheel < 0.0f)
        {
            if (bRearWheel)
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }

            fAckermanSteer += PI;
        }
        else
        {
            if (bRearWheel)
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
        }
    }
    else
    {
        if (fRhsWheel < 0.0f)
            fAckermanSteer = PI;
        else
            fAckermanSteer = 0.0f;
    }

    matrix.Attach((&m_aCarNodes[nWheelIndex]->matrix), false);
    posn = matrix.GetTranslate();
    posn.z = m_aWheelSuspensionHeights[nWheelNumber];

    float fScale = m_wheelScale;
    float fWidth = 1.0f;
    if (pModelInfo->GetWheelModelId() == -1)
    {
        if (bRearWheel)
            fScale *= pModelInfo->m_wheelScaleRear / pModelInfo->m_wheelScale;

        fWidth = pModelInfo->m_wheelScale / (m_wheelScale * 0.7f);
    }
    else
    {
        if (bRearWheel)
            fScale = pModelInfo->m_wheelScaleRear;
        else
            fScale = pModelInfo->m_wheelScale;
    }

    if (GetModelIndex() == MODEL_COMBINE && (nWheelIndex == CAR_WHEEL_LM || nWheelIndex == CAR_WHEEL_RM))
    {
        static const float COMBINE_MIDDLE_WHEEL_SIZE = 1.7f;
        static const float COMBINE_MIDDLE_WHEEL_POS = 0.45f;

        fScale = COMBINE_MIDDLE_WHEEL_SIZE / pModelInfo->m_wheelScale;
        posn.z += (COMBINE_MIDDLE_WHEEL_SIZE - pModelInfo->m_wheelScaleRear) * COMBINE_MIDDLE_WHEEL_POS;
        if (fRhsWheel < 0.0f)
            fAckermanSteer -= PI;
        fAckermanSteer *= 0.5f;
        if (fRhsWheel < 0.0f)
            fAckermanSteer += PI;
    }
    else if (GetModelIndex() == MODEL_STUNT && nWheelIndex == CAR_WHEEL_LF)
        fAckermanSteer = 0.0f;

    if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fWidth = 1.0f;
    else if (bRearWheel && (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (bFrontWheel && (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (GetModelIndex() == MODEL_KART)
        fWidth *= KART_WHEEL_WIDTH_MULT;

    matrix.SetScale(fScale * fWidth, fScale, fScale);

    if (GetVehicleType() == VEHICLE_TYPE_HELI)
        matrix.Rotate(0.0f, 0.0f, fAckermanSteer);
    else if (Damage.GetWheelStatus(nWheelNumber) == DT_WHEEL_BURST)
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f, fAckermanSteer + 0.3f * CMaths::Sin(fRhsWheel * m_aWheelPitchAngles[nWheelNumber]));
    else
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f, fAckermanSteer);

    if (m_nAutomobileFlags.bIsMonsterTruck ||
        ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) || ((pHandling->mFlags & MF_AXLE_F_SOLID) && bFrontWheel) || ((pHandling->mFlags & MF_AXLE_R_SOLID) && bRearWheel)))
    {
        int32 nOppositeWheel;
        if (nWheelNumber > 1)
            nOppositeWheel = nWheelNumber - 2;
        else
            nOppositeWheel = nWheelNumber + 2;

        // the solid axles' tilt, with a -1.0f of its own (PLAYERCAR_WHEELTILT_MULT is for the other axles)
        float fTiltAngle = CMaths::ATan2((m_aWheelSuspensionHeights[nWheelNumber] - m_aWheelSuspensionHeights[nOppositeWheel]) * fRhsWheel * -1.0f, 2.0f * CMaths::Abs(posn.y));
        matrix.RotateY(fTiltAngle);
    }
    else if (GetModelIndex() == MODEL_VORTEX && m_aRatioHistory[nWheelNumber] < BILLS_EXTENSION_LIMIT && !m_nVehicleFlags.bIsDrowning)
    {
        if (!(nOptionFlags & WHEELMATRIX_NO_HOVER_TILT))
            matrix.RotateY(fRhsWheel * -HALFPI);

        if (!(nOptionFlags & WHEELMATRIX_NO_HOVER_SPRAY) && CTimer::GetTicks30())            // see FxWheelEmitTimeStep
        {
            FxPrtMult_c fxMultsWater(1.0f, 1.0f, 1.0f, 0.2f, 0.5f, 0.0f, 0.05f);

            pos = m_aWheelColPoints[nWheelNumber].GetPosition();
            CVector vel = 0.5f * m_vecMoveSpeed + fRhsWheel * GetMatrix().GetRight();

            if (g_surfaceInfos.IsWater(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                if (CTimer::IsTick30Period(2, 1))
                {
                    vel.z += 2.0f;
                    g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                }
                else
                {
                    g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                }
            }
            else if (g_surfaceInfos.IsSand(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                FxPrtMult_c fxMultsSand(0.81f, 0.67f, 0.57f, 0.35f, 0.5f, 0.0f, 0.05f);

                g_fx.m_fxSysSand->AddParticle(&pos, &vel, 0.0f, &fxMultsSand, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
    else if (!(nOptionFlags & WHEELMATRIX_NO_TILT) && !(bFrontWheel && (pHandling->mFlags & MF_AXLE_F_NOTILT)) && !(bRearWheel && (pHandling->mFlags & MF_AXLE_R_NOTILT)))
    {
        float fNewOffset = m_fHeightAboveRoad + posn.z - 0.5f * pModelInfo->GetWheelScale(bFrontWheel);

        if ((bFrontWheel && (pHandling->mFlags & MF_AXLE_F_REVERSETILT)) || (bRearWheel && (pHandling->mFlags & MF_AXLE_R_REVERSETILT)))
            matrix.RotateY(-CMaths::ASin(MIN(1.0f, MAX(-1.0f, fNewOffset * PLAYERCAR_WHEELTILT_MULT * fRhsWheel))));
        else
            matrix.RotateY(CMaths::ASin(MIN(1.0f, MAX(-1.0f, fNewOffset * PLAYERCAR_WHEELTILT_MULT * fRhsWheel))));
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

CVector CAutomobile::GetInnerWheelOffset(int32 nWheel)
{
    rw::Frame* pWheel = m_aCarNodes[nWheel == REAR_LEFT_WHEEL ? CAR_WHEEL_LR : CAR_WHEEL_RR];
    if (pWheel == NULL)
        return CVector(0.0f, 0.0f, 0.0f);
    // the wheel's frame has its size and width as the scale
    float fOffset = DOUBLE_WHEEL_OFFSET * CVector(pWheel->matrix.right).Magnitude();
    return GetMatrix().GetRight() * (nWheel == REAR_LEFT_WHEEL ? fOffset : -fOffset);
}

void CAutomobile::PreRender()
{
    ZoneScopedN("CAutomobile::PreRender");
    CVector SirenCoors, SirenCoorsL, SirenCoorsR;
    uint8 SirenNum, SirenState;
    uint8 Red1, Green1, Blue1, Red2, Green2, Blue2;

    CVehicle::PreRender();

    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed && GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            float fHeight = pColData->m_pLineArray[i].m_vecStart.z;
            if (ratio > 0.0f)
                fHeight -= m_fSuspensionLength[i] * ratio;

            if (m_aWheelRatios[i] < 1.0f && fHeight > m_aWheelSuspensionHeights[i])
            {
                m_aWheelSuspensionHeights[i] = fHeight;
            }
            else
            {
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;
            }
        }
    }

    {
        float fAutomobileSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / GAME_VELOCITY_CONST;
        float fTempSpeed = m_vecMoveSpeed.Magnitude();

        // no model has index -2
        if (GetModelIndex() != -2 && GetModelIndex() != MODEL_VORTEX && GetModelIndex() != MODEL_RCBANDIT)
        {
            if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_PLAYBACKFROMBUFFER)
            {
                // true while a rear wheel skids; otherwise the front wheels get flag 4 (no skid smoke or marks while
                // they skid)
                bool bDoFrontSkidSmoke = false;
                if (m_aWheelState[REAR_LEFT_WHEEL] == WS_SKIDDING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SKIDDING)
                    bDoFrontSkidSmoke = true;

                float fOutsideVector = 1.0f;
                uint32 nWheelParticleFlags;

                // AddSingleWheelParticles' flags: 1 the wheel is bloody, 2 skid marks even while it grips, 4 no skid
                // smoke or marks while it skids
                for (int32 i = 0; i < MAX_WHEELS; i++)
                {
                    nWheelParticleFlags = 0;
                    if ((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) && bDoFrontSkidSmoke == false)
                        nWheelParticleFlags |= 4;

                    if (bWheelBloody[i])
                        nWheelParticleFlags += 1;

                    if (bMoreSkidMarks[i])
                        nWheelParticleFlags += 2;

                    if (i == FRONT_LEFT_WHEEL || i == REAR_LEFT_WHEEL)
                        fOutsideVector = -1.0f;
                    else
                        fOutsideVector = 1.0f;

                    AddSingleWheelParticles((tWheelState)m_aWheelState[i], Damage.GetWheelStatus(i), m_aRatioHistory[i], fTempSpeed, &m_aWheelColPoints[i],
                                            &m_aWheelColPoints[i].GetPosition(), fOutsideVector, i, aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);

                    // double rear wheels: the inner wheel leaves its own smoke and marks
                    if ((i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL) && (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS))
                    {
                        CColPoint colInner = m_aWheelColPoints[i];
                        colInner.SetPosition(colInner.GetPosition() + GetInnerWheelOffset(i));
                        AddSingleWheelParticles((tWheelState)m_aWheelState[i], Damage.GetWheelStatus(i), m_aRatioHistory[i], fTempSpeed, &colInner, &colInner.GetPosition(),
                                                fOutsideVector, i + INNER_WHEEL_INDEX, aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
                    }
                }
            }
        }

        if (m_aCarNodes[CAR_WHEEL_RM])
        {
            uint32 nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_LEFT_WHEEL])
                nWheelParticleFlags += 1;
            if (bMoreSkidMarks[REAR_LEFT_WHEEL])
                nWheelParticleFlags += 2;

            CVector vecColPosition = m_aWheelColPoints[REAR_LEFT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_LEFT_WHEEL], Damage.GetWheelStatus(REAR_LEFT_WHEEL), m_aRatioHistory[REAR_LEFT_WHEEL], fTempSpeed,
                                    &m_aWheelColPoints[REAR_LEFT_WHEEL], &vecColPosition, 1.0f, 5, aWheelSkidmarkType[REAR_LEFT_WHEEL], &bWheelBloody[REAR_LEFT_WHEEL],
                                    nWheelParticleFlags);
            if (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS)
            {
                CColPoint colInner = m_aWheelColPoints[REAR_LEFT_WHEEL];
                colInner.SetPosition(vecColPosition + GetInnerWheelOffset(REAR_LEFT_WHEEL));
                AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_LEFT_WHEEL], Damage.GetWheelStatus(REAR_LEFT_WHEEL), m_aRatioHistory[REAR_LEFT_WHEEL], fTempSpeed,
                                        &colInner, &colInner.GetPosition(), 1.0f, 5 + INNER_WHEEL_INDEX, aWheelSkidmarkType[REAR_LEFT_WHEEL], &bWheelBloody[REAR_LEFT_WHEEL],
                                        nWheelParticleFlags);
            }

            nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_RIGHT_WHEEL])
                nWheelParticleFlags += 1;
            if (bMoreSkidMarks[REAR_RIGHT_WHEEL])
                nWheelParticleFlags += 2;

            vecColPosition = m_aWheelColPoints[REAR_RIGHT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_RIGHT_WHEEL], Damage.GetWheelStatus(REAR_RIGHT_WHEEL), m_aRatioHistory[REAR_RIGHT_WHEEL], fTempSpeed,
                                    &m_aWheelColPoints[REAR_RIGHT_WHEEL], &vecColPosition, 1.0f, 6, aWheelSkidmarkType[REAR_RIGHT_WHEEL], &bWheelBloody[REAR_RIGHT_WHEEL],
                                    nWheelParticleFlags);
            if (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS)
            {
                CColPoint colInner = m_aWheelColPoints[REAR_RIGHT_WHEEL];
                colInner.SetPosition(vecColPosition + GetInnerWheelOffset(REAR_RIGHT_WHEEL));
                AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_RIGHT_WHEEL], Damage.GetWheelStatus(REAR_RIGHT_WHEEL), m_aRatioHistory[REAR_RIGHT_WHEEL], fTempSpeed,
                                        &colInner, &colInner.GetPosition(), 1.0f, 6 + INNER_WHEEL_INDEX, aWheelSkidmarkType[REAR_RIGHT_WHEEL], &bWheelBloody[REAR_RIGHT_WHEEL],
                                        nWheelParticleFlags);
            }
        }

        if (!CCullZones::CamNoRain() && !CCullZones::PlayerNoRain())
        {
            if (CMaths::Abs(fAutomobileSpeed) < 20.0f && CWeather::Rain > 0.02f && CGame::currArea == AREA_MAIN_MAP)
                AddWaterSplashParticles();
        }

        const float SPEED_LIMIT_NO_EXHAUSTS = 130.0f;
        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & MF_NO_EXHAUST) && fAutomobileSpeed < SPEED_LIMIT_NO_EXHAUSTS && !m_nVehicleFlags.bIsDrowning &&
            !m_nVehicleFlags.bDisableParticles)
        {
            AddExhaustParticles();
        }
    }

    {
        ZoneScopedN("car damage particles");
        AddDamagedVehicleParticles();
    }

    switch (GetModelIndex())
    {
        case MODEL_FIRETRUK:
        case MODEL_AMBULAN:
        case MODEL_ENFORCER:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            if (m_nVehicleFlags.bSirenOrAlarm)
            {
                Red1 = Green1 = Blue1 = Red2 = Green2 = Blue2 = 0;
                // SirenCoorsL is the one at +x
                switch (GetModelIndex())
                {
                    case MODEL_COPCARRU:
                        SirenCoorsL = CVector(0.7f, -0.1f, 1.2f);
                        SirenCoorsR = CVector(-0.7f, -0.1f, 1.2f);
                        Red1 = 255;
                        Blue2 = 255;
                        break;
                    case MODEL_COPCARLA:
                    case MODEL_COPCARSF:
                    case MODEL_COPCARVG:
                        SirenCoorsL = CVector(0.7f, -0.4f, 1.0f);
                        SirenCoorsR = CVector(-0.7f, -0.4f, 1.0f);
                        Red1 = 255;
                        Blue2 = 255;
                        break;
                    case MODEL_ENFORCER:
                        SirenCoorsL = CVector(0.55f, 1.1f, 1.4f);
                        SirenCoorsR = CVector(-0.55f, 1.1f, 1.4f);
                        Red1 = 255;
                        Blue2 = 255;
                        break;
                    case MODEL_AMBULAN:
                        SirenCoorsL = CVector(0.6f, 0.9f, 1.2f);
                        SirenCoorsR = CVector(-0.6f, 0.9f, 1.2f);
                        Red1 = 255;
                        Green1 = 0;
                        Blue1 = 0;
                        Red2 = 255;
                        Green2 = 255;
                        Blue2 = 255;
                        break;
                    case MODEL_FIRETRUK:
                        SirenCoorsL = CVector(0.9f, 3.2f, 1.3f);
                        SirenCoorsR = CVector(-0.9f, 3.2f, 1.3f);
                        Red1 = 255;
                        Green1 = 0;
                        Blue1 = 0;
                        Red2 = 255;
                        Green2 = 255;
                        Blue2 = 0;
                        break;
                }

                {
                    uint32 TimeVal;
                    uint8 Red, Green, Blue;

                    TimeVal = CTimer::GetTimeInMilliseconds() & 1023;
                    if (TimeVal < 512)
                    {
                        Red = Red1 / 6;
                        Green = Green1 / 6;
                        Blue = Blue1 / 6;
                    }
                    else
                    {
                        Red = Red2 / 6;
                        Green = Green2 / 6;
                        Blue = Blue2 / 6;
                    }

                    TimeVal = TimeVal & 511;
                    if (TimeVal < 100)
                    {
                        Red *= TimeVal / 100.0f;
                        Green *= TimeVal / 100.0f;
                        Blue *= TimeVal / 100.0f;
                    }
                    else if (TimeVal > 412)
                    {
                        Red *= (512 - TimeVal) / 100.0f;
                        Green *= (512 - TimeVal) / 100.0f;
                        Blue *= (512 - TimeVal) / 100.0f;
                    }

                    CVector Temp = GetPosition();

                    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp + 2.0f * GetMatrix().GetUp(), CVector(0.0f, 0.0f, 0.0f), 10.0f, Red / 200.0f, Green / 200.0f,
                                           Blue / 200.0f, CPointLights::FOGEFF_OFF, true, NULL);

                    Red1 = Red1 * CTimeCycle::GetSpriteBrightness();
                    Green1 = Green1 * CTimeCycle::GetSpriteBrightness();
                    Blue1 = Blue1 * CTimeCycle::GetSpriteBrightness();
                    Red2 = Red2 * CTimeCycle::GetSpriteBrightness();
                    Green2 = Green2 * CTimeCycle::GetSpriteBrightness();
                    Blue2 = Blue2 * CTimeCycle::GetSpriteBrightness();

                    for (SirenNum = 0; SirenNum < 4; SirenNum++)
                    {
                        SirenState = ((CTimer::GetTimeInMilliseconds() + SirenNum * 64) >> 8) & 3;

                        SirenCoors = (SirenCoorsL * SirenNum + SirenCoorsR * (3.0f - SirenNum)) * (1.0f / 3.0f);
                        switch (SirenState)
                        {
                            case 0:
                                CCoronas::RegisterCorona((uintptr_t)this + 21 + SirenNum, this, Red1, Green1, Blue1, 255, SirenCoors, 0.4f, TheCamera.LODDistMultiplier * 150.0f,
                                                         CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                                         CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, true);
                                break;
                            case 2:
                                CCoronas::RegisterCorona((uintptr_t)this + 21 + SirenNum, this, Red2, Green2, Blue2, 255, SirenCoors, 0.4f, TheCamera.LODDistMultiplier * 150.0f,
                                                         CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                                         CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, true);
                                break;
                        }
                    }
                }
            }
            break;
        case MODEL_TAXI:
            if (m_nAutomobileFlags.bTaxiLight)
            {
                CVector offset(0.0f, -0.4f, 0.95f);
                CVector posWld = GetMatrix() * offset;
                CCoronas::RegisterCorona((uintptr_t)this + 17, this, CTimeCycle::GetSpriteBrightness() * 100.0f, CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                         TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE,
                                         CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, true);
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f, 0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
            }
            break;
        case MODEL_CABBIE:
            if (m_nAutomobileFlags.bTaxiLight)
            {
                CVector offset(0.0f, 0.0f, 0.85f);
                CVector posWld = GetMatrix() * offset;
                CCoronas::RegisterCorona((uintptr_t)this + 17, this, CTimeCycle::GetSpriteBrightness() * 100.0f, CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                         TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE,
                                         CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, true);
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f, 0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
            }
            break;
        case MODEL_FBIRANCH:
            if (m_nVehicleFlags.bSirenOrAlarm)
            {
                CVector offset(0.0f, 1.2f, 0.5f);
                // ray traced lights: the light behind the windscreen lights round the car as it flashes, from wherever it's seen
                if ((CTimer::GetTimeInMilliseconds() & 256) && AreRtLightsEnabled())
                    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, GetMatrix() * offset, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.0f, 0.0f, 255.0f / 200.0f,
                                           CPointLights::FOGEFF_OFF, true, NULL);
                if ((CTimer::GetTimeInMilliseconds() & 256) && DotProduct(GetMatrix().GetForward(), TheCamera.GetForward()) < 0.0f)
                {
                    CCoronas::RegisterCorona((uintptr_t)this + 21, this, 0, 0, 255, 255, offset, 0.4f, TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_SHINYSTAR,
                                             CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                             CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, true);
                }
            }
            break;
    }

    // silentpatch: the rhino has working lights, its exclusion was left over from iii/vc
    if (GetModelIndex() != MODEL_RCBANDIT && !m_nVehicleFlags.bIsRCVehicle && GetVehicleAppearance() != APR_HELI)
    {
        ZoneScopedN("car lights");
        if (GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_QUAD)
            DoVehicleLights(GetMatrix(), 0);
        else
            DoVehicleLights(GetMatrix(), 3);
    }

    if (this != FindPlayerVehicle() || !TheCamera.GetLookingForwardFirstPerson())
    {
        ZoneScopedN("car shadow");
        if (m_nVehicleFlags.bIsRCVehicle && GetVehicleType() != VEHICLE_TYPE_CAR)
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_RCBARON);
        else
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    }

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    if (GetModelIndex() == MODEL_RHINO)
        SetComponentRotation(m_aCarNodes[CAR_BONNET], ROT_AXIS_Z, GunOrientation, true);

    bool bIgnoreRearWheels = false;
    if (pHandling->mFlags & MF_IS_HELI)
        bIgnoreRearWheels = true;

    CVector vecFrontForward = Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (hFlagsLocal & HF_STEER_REARWHEELS)
    {
        vecFrontForward = GetMatrix().GetForward();
        vecRearForward = Multiply3x3(GetMatrix(), CVector(CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    }
    else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER && m_f2ndSteerAngle != 0.0f)
    {
        vecRearForward = Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_f2ndSteerAngle), CMaths::Cos(m_f2ndSteerAngle), 0.0f));
    }

    for (uint16 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelCounts[i] > 0.0f && (!bIgnoreRearWheels || i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL))
        {
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                m_aWheelAngularVelocity[i] = ProcessWheelRotation((tWheelState)m_aWheelState[i], vecFrontForward, aWheelSpeeds[i],
                                                                  pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);
            else
                m_aWheelAngularVelocity[i] = ProcessWheelRotation((tWheelState)m_aWheelState[i], vecRearForward, aWheelSpeeds[i],
                                                                  pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);

            m_aWheelPitchAngles[i] += m_aWheelAngularVelocity[i] * CTimer::GetTimeStep();
        }
    }

    int nFlags = 0;
    if (GetModelIndex() == MODEL_RHINO)
        nFlags = WHEELMATRIX_NO_TILT | WHEELMATRIX_NO_STEER | WHEELMATRIX_NO_HOVER_TILT;

    UpdateWheelMatrix(CAR_WHEEL_RF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_RR, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LR, nFlags);

    if (m_aCarNodes[CAR_WHEEL_RM])
        UpdateWheelMatrix(CAR_WHEEL_RM, nFlags);

    if (m_aCarNodes[CAR_WHEEL_LM])
        UpdateWheelMatrix(CAR_WHEEL_LM, nFlags);

    if (GetModelIndex() != MODEL_RHINO)
    {
        ZoneScopedN("car doors and panels");
        ProcessSwingingDoor(CAR_DOOR_LF, FRONT_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RF, FRONT_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_LR, REAR_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RR, REAR_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_BONNET, BONNET);
        ProcessSwingingDoor(CAR_BOOT, BOOT);

        for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
        {
            if (BouncingPanels[i].GetCompIndex() > -1)
            {
                BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed, m_vecOldTurnSpeed, -1.0f, -1.0f);
            }
        }

        // the frame that swings (model 544 swings its CAR_MISC_B)
        uint32 nChassisComponent = CAR_CHASSIS;
        if (GetModelIndex() == MODEL_FIRELA)
            nChassisComponent = CAR_MISC_B;

        // state 1 is set by the constructor (HF_SWINGING_CHASSIS cars, model 544) and a script command, not by Process
        // (DOOR_FLAG_KEEP_STATE)
        if (ChassisDoor.m_nDoorState == 1 && m_aCarNodes[nChassisComponent])
        {
            matrix.Attach((&m_aCarNodes[nChassisComponent]->matrix), false);
            posn = matrix.GetTranslate();

            float orien[3] = {0.0f, 0.0f, 0.0f};
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            ChassisDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
            orien[ChassisDoor.RetAxes()] = ChassisDoor.RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);

            if (GetModelIndex() == MODEL_FIRELA)
                matrix.RotateX(PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics);

            matrix.Translate(posn);
            matrix.UpdateRW();
        }
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    if (GetModelIndex() == MODEL_BFINJECT)
    {
        float fRotSpeed = 0.0f;
        if (CMaths::Abs(GetGasPedal()) > 0.0f)
            fRotSpeed = CTimer::GetTimeStep() * 0.5f;
        else
            fRotSpeed = CTimer::GetTimeStep() * 0.3f;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fRotSpeed, false);
        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, fRotSpeed * 1.5f, false);

        // the table is {CAR_MISC_B, CAR_NULL, CAR_MISC_C}, walked for all three wheels' lines with the empty entry
        // skipped, and the transmission is CAR_MISC_D's
        static uint32 aBuggySuspensionComponents[3] = {CAR_MISC_B, CAR_NULL, CAR_MISC_C};
        for (int i = 0; i < 3; i++)
        {
            if (aBuggySuspensionComponents[i] != CAR_NULL && m_aCarNodes[aBuggySuspensionComponents[i]])
            {
                matrix.Attach((&m_aCarNodes[aBuggySuspensionComponents[i]]->matrix), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i].m_vecStart.y - posn.y;
                float fSuspensionHeight = m_aWheelSuspensionHeights[i] - (pColData->m_pLineArray[i].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetForward().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_D], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL], m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }
    else if (GetModelIndex() == MODEL_DOZER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics, true);
    }
    else if (GetModelIndex() == MODEL_CEMENT)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, CEMENT_TILT_ANGLE, true);

            PropRotate += (0.5f + m_nSuspensionHydraulics / (float)DEFAULT_COLLISION_EXTENDLIMIT) * CEMENT_ROT_SPEED_MULT * CTimer::GetTimeStep();
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, PropRotate, true);
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, CEMENT_TILT_ANGLE, false);
        }
    }
    else if (GetModelIndex() == MODEL_PACKER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics, true);
    }
    else if (GetModelIndex() == MODEL_TOWTRUCK)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
        if (m_pVehicleBeingTowed)
        {
            fRotAngle *= -1.0f;

            CVector vecDelta, vecTemp;
            if (m_pVehicleBeingTowed->GetTowHitchPos(vecDelta, true, this) && GetTowBarPos(vecTemp, true, m_pVehicleBeingTowed))
            {
                vecDelta -= vecTemp;

                float fTempDist = DotProduct(vecDelta, GetMatrix().GetForward());
                fRotAngle += CMaths::ASin(fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotAngle, true);

                fTempDist = DotProduct(vecDelta, GetMatrix().GetRight());
                fRotAngle = CMaths::ASin(-fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, fRotAngle, false);
            }
        }
        else
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, -fRotAngle, true);
            if (BouncingPanels[0].GetCompIndex() == CAR_MISC_B)
            {
                matrix.Attach((&m_aCarNodes[CAR_MISC_B]->matrix), false);
                matrix.GetUp().y += BouncingPanels[0].m_vecBounceAngle.x;
                matrix.GetUp().x += BouncingPanels[0].m_vecBounceAngle.y;
                matrix.UpdateRW();
            }
        }
    }
    else if (GetModelIndex() == MODEL_TRACTOR)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
    }
    else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
    {
        rw::Frame* pTempFrame = CClumpModelInfo::GetFrameFromId((rw::Clump*)pModelInfo->GetRwObject(), CAR_MISC_A);
        CVector vecMovedPos(pTempFrame->matrix.pos);
        vecMovedPos.z += FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics;

        matrix.Attach((&m_aCarNodes[CAR_MISC_A]->matrix), false);
        matrix.SetTranslateOnly(vecMovedPos);
        matrix.UpdateRW();
    }
    else if (GetModelIndex() == MODEL_COMBINE)
    {
        float fRotCarbAngle = 0.0f;
        if (PropRotate > TWOPI)
            PropRotate -= TWOPI;

        fRotCarbAngle = PropRotate = PropRotate - CLAMP(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()), 0.0f, 0.1f) * CTimer::GetTimeStep();
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotCarbAngle, true);

        CVector wheelPosn;
        pModelInfo->GetWheelPosn(0, wheelPosn, false);
        matrix.Attach((&m_aCarNodes[CAR_MISC_A]->matrix), false);
        posn = matrix.GetTranslate();

        float fAveWheelZ = (m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] + m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL]) * 0.5f;
        float fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL];

        float fAngX = -CMaths::ATan2(fAveWheelZ - wheelPosn.z, posn.y - wheelPosn.y);
        float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(wheelPosn.x));

        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fAngX + PI, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fAngY, false);

        float fChassisRollAngle = 0.0f;
        if (GetMatrix().GetUp().z > 0.0f && !m_nGettingInFlags && !m_nGettingOutFlags)
        {
            fChassisRollAngle = CMaths::ASin(GetMatrix().GetRight().z);
            static float COMBINE_CHASSIS_ROLL_LIMIT = PI / 6.0f;
            if (fChassisRollAngle > COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = COMBINE_CHASSIS_ROLL_LIMIT;
            else if (fChassisRollAngle < -COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = -COMBINE_CHASSIS_ROLL_LIMIT;
        }

        static const float COMBINE_CHASSIS_ROLL_SPEED = 0.95f;
        float fRate = CMaths::Pow(COMBINE_CHASSIS_ROLL_SPEED, CTimer::GetTimeStep());
        GunOrientation = fRate * GunOrientation + fChassisRollAngle * (1.0f - fRate);

        SetComponentRotation(m_aCarNodes[CAR_CHASSIS], ROT_AXIS_Y, GunOrientation, true);
    }
    else if (GetModelIndex() == MODEL_BANDITO || GetModelIndex() == MODEL_HOTKNIFE)
    {
        static uint32 aBanditoSuspensionComponents[4] = {CAR_MISC_A, CAR_MISC_C, CAR_MISC_B, CAR_MISC_D};
        for (int i = 0; i < 4; i++)
        {
            if (m_aCarNodes[aBanditoSuspensionComponents[i]])
            {
                matrix.Attach((&m_aCarNodes[aBanditoSuspensionComponents[i]]->matrix), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i].m_vecStart.x - posn.x;
                float fSuspensionHeight = m_aWheelSuspensionHeights[i] - (pColData->m_pLineArray[i].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetRight().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        float fRotSpeed = 0.0f;
        if (CMaths::Abs(GetGasPedal()) > 0.0f)
            fRotSpeed = CTimer::GetTimeStep() * 0.5f;
        else
            fRotSpeed = CTimer::GetTimeStep() * 0.3f;

        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, fRotSpeed, false);
    }
    else if (GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_SWATVAN)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, GunElevation, true);
    }
    else if (GetModelIndex() == MODEL_FIRETRUK)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, GunElevation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, false);
    }
    else if (GetModelIndex() == MODEL_ZR350)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PropRotate, true);
    }

    if (GetModelIndex() == MODEL_SANDKING || ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (hFlagsLocal & HF_HYDRAULICS_INSTALLED) && GetVehicleType() == VEHICLE_TYPE_CAR))
    {
        pModelInfo->GetWheelPosn(0, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_A], m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL], m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL], posn, true);
        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_B], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL], m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }
}

void CAutomobile::Render()
{
    uint32 alphaTestRef = 1;
    alphaTestRef = rw::GetRenderState(rw::ALPHATESTREF);
    rw::SetRenderState(rw::ALPHATESTREF, 1);

    CVehicle::Render();

    if (GetModelIndex() == MODEL_RHINO)
    {
        CColModel& rhinoCol = GetColModel();
        CCollisionData* pRhinoColData = rhinoCol.GetCollisionData();

        float aLineRatios[RHINO_NUM_SUSPENSION_LINES];
        Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aLineRatios[4], aLineRatios[5], aLineRatios[6], aLineRatios[7]);
        Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aLineRatios[8], aLineRatios[9], aLineRatios[10], aLineRatios[11]);

        for (int nExtraWheel = MAX_WHEELS; nExtraWheel < RHINO_NUM_SUSPENSION_LINES; nExtraWheel++)
        {
            float ratio = CMaths::Max(0.0f, aLineRatios[nExtraWheel] - (m_fLineLength[FRONT_LEFT_WHEEL] - m_fSuspensionLength[FRONT_LEFT_WHEEL]) / m_fLineLength[FRONT_LEFT_WHEEL]);
            CVector vecTempWheelOffset = ratio * pRhinoColData->m_pLineArray[nExtraWheel].m_vecEnd + (1.0f - ratio) * pRhinoColData->m_pLineArray[nExtraWheel].m_vecStart;

            if (nExtraWheel < 8)
            {
                vecTempWheelOffset -= CVector(m_aCarNodes[CAR_WHEEL_LR]->matrix.pos);
                m_aCarNodes[CAR_WHEEL_LR]->matrix.translate(&vecTempWheelOffset, rw::COMBINEPOSTCONCAT);
                m_aCarNodes[CAR_WHEEL_LR]->updateObjects();
                ((rw::Atomic*)GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]))->render();
                vecTempWheelOffset *= -1.0f;
                m_aCarNodes[CAR_WHEEL_LR]->matrix.translate(&vecTempWheelOffset, rw::COMBINEPOSTCONCAT);
            }
            else
            {
                vecTempWheelOffset -= CVector(m_aCarNodes[CAR_WHEEL_RR]->matrix.pos);
                m_aCarNodes[CAR_WHEEL_RR]->matrix.translate(&vecTempWheelOffset, rw::COMBINEPOSTCONCAT);
                m_aCarNodes[CAR_WHEEL_RR]->updateObjects();
                ((rw::Atomic*)GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]))->render();
                vecTempWheelOffset *= -1.0f;
                m_aCarNodes[CAR_WHEEL_RR]->matrix.translate(&vecTempWheelOffset, rw::COMBINEPOSTCONCAT);
            }
        }
    }

    rw::SetRenderState(rw::ALPHATESTREF, alphaTestRef);

    if (GetModelIndex() != MODEL_RCBANDIT && !m_nVehicleFlags.bIsRCVehicle && GetVehicleAppearance() != APR_HELI)
    {
        if (m_bLightOnFR)
        {
            DoHeadLightBeam(0, GetMatrix(), true);
        }

        if (m_bLightOnFL)
        {
            DoHeadLightBeam(0, GetMatrix(), false);
        }
    }
}

int32 CAutomobile::ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints)
{
    if (CNetVehiclePool::BlockVehicleCollision(this, pEntity))            // sa-mp: /DisableVehicleCollisions
        return 0;

    m_nVehicleFlags.bVehicleColProcessed = true;

    {
        CColModel& ColModel = GetColModel();

        CColModelView view(ColModel);
        CColModelView otherView(pEntity->GetColModel());
        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions = 0;

        float aWheelRatios[RHINO_NUM_SUSPENSION_LINES];
        float aOldWheelRatios[RHINO_NUM_SUSPENSION_LINES];
        for (int i = 0; i < MAX_WHEELS; i++)
        {
            aWheelRatios[i] = m_aWheelRatios[i];
            aOldWheelRatios[i] = m_aWheelRatios[i];
        }

        if (GetModelIndex() == MODEL_RHINO)
        {
            Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aWheelRatios[4], aWheelRatios[5], aWheelRatios[6], aWheelRatios[7]);
            Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aWheelRatios[8], aWheelRatios[9], aWheelRatios[10], aWheelRatios[11]);
            for (int e = MAX_WHEELS; e < RHINO_NUM_SUSPENSION_LINES; e++)
            {
                aOldWheelRatios[e] = aWheelRatios[e];
            }
        }

        if (m_nPhysicalFlags.bHalfSpeedCollision || m_nPhysicalFlags.bSkipLineCol || pEntity->GetIsTypePed() || (m_nModelIndex == -2 && pEntity->GetIsTypeVehicle()))
        {
            view.m_nNoOfLines = 0;
        }

        if (m_pTowingVehicle == pEntity || m_pVehicleBeingTowed == pEntity)
        {
            view.m_nNoOfTriangles = 0;
            otherView.m_nNoOfTriangles = 0;
        }

        nNoOfCollisions = CCollision::ProcessColModels(GetMatrix(), view, pEntity->GetMatrix(), otherView, aColPoints, aAutomobileColPoints, aWheelRatios, false);

        if (view.m_nNoOfLines != 0)
        {
            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT && aWheelRatios[i] < m_aWheelRatios[i])
                {
                    m_aWheelRatios[i] = aWheelRatios[i];
                    m_aWheelColPoints[i] = aAutomobileColPoints[i];
                    nNoOfWheelCollisions++;

                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical*)pEntity;
                        REGISTER_REFERENCE(pEntity, (CEntity**)&m_aGroundPhysicalPtrs[i]);
                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                        {
                            m_storedCollisionLighting[i] = ((CVehicle*)pEntity)->m_storedCollisionLighting[i];
                        }
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }

            if (GetModelIndex() == MODEL_RHINO)
            {
                for (int f = MAX_WHEELS; f < RHINO_NUM_SUSPENSION_LINES; f++)
                {
                    aWheelRatios[f] = CMaths::Min(aWheelRatios[f], aOldWheelRatios[f]);
                }
                Door[REAR_LEFT_DOOR].SetExtraWheelPositions(aWheelRatios[4], aWheelRatios[5], aWheelRatios[6], aWheelRatios[7]);
                Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(aWheelRatios[8], aWheelRatios[9], aWheelRatios[10], aWheelRatios[11]);
            }
        }

        if (GetModelIndex() == MODEL_FORKLIFT && nNoOfCollisions > 0 && (pEntity->GetIsTypeObject() && m_nSuspensionHydraulics == 0 && m_nOldSuspensionHydraulics == 0))
        {
            for (int i = 0; i < nNoOfCollisions; i++)
            {
                if (aColPoints[i].GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
                {
                    if (i < nNoOfCollisions - 1)
                    {
                        for (int j = i; j < nNoOfCollisions - 1; j++)
                        {
                            aColPoints[j] = aColPoints[j + 1];
                        }
                        i--;
                    }
                    nNoOfCollisions--;
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);
            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical*)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() || (pEntity->GetIsTypeObject() && ((CPhysical*)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        if (nNoOfWheelCollisions > 0 && pEntity->GetIsTypeBuilding() && pHandling->fSuspensionHighSpdComDamp > 0.0f)
        {
            // TEST_CAR_LINE_COL_SUB_CHANGE is zero: nothing writes it
            static const float TEST_CAR_LINE_COL_MIN_CHANGE = 0.1f;
            static float TEST_CAR_LINE_COL_SUB_CHANGE;
            static const float TEST_CAR_LINE_COL_MAX_CHANGE = 0.2f;

            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                float oldRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                oldRatio = oldRatio + (1.0f - oldRatio) * m_aRatioHistory[i];
                oldRatio = MIN(aOldWheelRatios[i], oldRatio);

                if ((oldRatio - m_aWheelRatios[i]) * m_fLineLength[i] > TEST_CAR_LINE_COL_MIN_CHANGE && Damage.GetWheelStatus(i) == DT_WHEEL_INTACT &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) != ADHESION_GROUP_SAND &&
                    m_aWheelColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_RAILTRACK)
                {
                    aColPoints[nNoOfCollisions] = m_aWheelColPoints[i];

                    float fChange = MIN(TEST_CAR_LINE_COL_MAX_CHANGE, (oldRatio - m_aWheelRatios[i]) * m_fLineLength[i] - TEST_CAR_LINE_COL_SUB_CHANGE);
                    fChange *= CMaths::Abs(DotProduct(aColPoints[nNoOfCollisions].GetNormal(), GetMatrix().GetUp())) *
                               MIN(0.3f, CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()))) / 0.3f;
                    aColPoints[nNoOfCollisions].SetDepth(1.0f * pHandling->fSuspensionHighSpdComDamp * fChange);

                    if (i == FRONT_LEFT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTLEFTWHEEL);
                    else if (i == REAR_LEFT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARLEFTWHEEL);
                    else if (i == FRONT_RIGHT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTRIGHTWHEEL);
                    else
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARRIGHTWHEEL);

                    aColPoints[nNoOfCollisions].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                    aColPoints[nNoOfCollisions].SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);

                    // aColPoints holds 32 (CPhysical::ProcessCollisionSectorList's static array)
                    if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        nNoOfCollisions++;
                    }
                }
            }
        }

        return nNoOfCollisions;
    }
}

// steers with the mouse when it's on for cars, squaring the steering (keeping its sign) before scaling it by the lock
void CAutomobile::ProcessControlInputs(CPad* pPad)
{
    // the steering's square, kept with its sign
    static float fSteerSquared;
    float Forwardness;
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    bool bForceBrake = false;

    if (pDriver && !pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT) &&
        (pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) || pPad->GetExitVehicle()))
    {
        SetIsHandbrakeOn(true);
        bForceBrake = true;
    }
    else
    {
        SetIsHandbrakeOn(pPad->GetHandBrake() != 0);
    }

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering && !HasRemoteDriver())
    {
        if (pPad->GetAmountMouseMoved().x != 0.0f || (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 && pPad->GetSteeringLeftRight() == 0))
        {
            if (!pPad->NewState.m_bVehicleMouseLook)
                fSteer += pPad->GetAmountMouseMoved().x * CAR_MOUSE_STEER_MULT;

            CVehicle::m_nLastControlInput = 2;

            // the steering comes back to the middle when the mouse is still, or looks around
            if (CMaths::Abs(fSteer) < CAR_MOUSE_STEER_RETURN_LIMIT || pPad->NewState.m_bVehicleMouseLook)
                fSteer *= CMaths::Pow(CAR_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (pPad->GetSteeringLeftRight() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            fSteer += (CTimer::GetTimeStep() * (-pPad->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer)) * CAR_STEER_SMOOTH_RATE;
            CVehicle::m_nLastControlInput = 0;
        }
    }
    else
    {
        fSteer += (-pPad->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) * CAR_STEER_SMOOTH_RATE * CTimer::GetTimeStep();
        if (!HasRemoteDriver())
            CVehicle::m_nLastControlInput = 0;
    }

    fSteer = CMaths::Max(-1.0f, CMaths::Min(1.0f, fSteer));

    Forwardness = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;

    if (Forwardness == 0.0f && pDriver && pDriver->GetPedIntelligence()->GetTaskActiveSimplest() &&
        pDriver->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY && pDriver->GetAim().nMode == CCam::MODE_AIMWEAPON_FROMCAR)
    {
        Forwardness = (pPad->GetRightShoulder2() - pPad->GetLeftShoulder2()) / 255.0f;
    }

    if (m_nModelIndex == -2 && Forwardness < 0.0f)
    {
        Forwardness *= 0.3f;
    }

    if (!m_nVehicleFlags.bEngineOn && m_nVehicleFlags.bIsDrowning)
    {
        Forwardness = 0.0f;
    }

    if (bForceBrake)
    {
        SetBrakePedal(1.0f);
        SetGasPedal(0.0f);
    }
    else if (ABS(fSpeed) < 0.01f)
    {
        if (pPad->GetAccelerate() > 150.0f && pPad->GetBrake() > 150.0f)
        {
            SetGasPedal(pPad->GetAccelerate() / 255.0f);
            SetBrakePedal(pPad->GetBrake() / 255.0f);
            nBrakesOn = 1;
        }
        else
        {
            SetGasPedal(Forwardness);
            SetBrakePedal(0.0f);
        }
    }
    else
    {
        if (fSpeed >= 0.0f)
        {
            if (Forwardness >= 0.0f)
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
            else
            {
                SetGasPedal(0.0f);
                SetBrakePedal(-Forwardness);
            }
        }
        else
        {
            if (Forwardness >= 0.0f)
            {
                if (GetGasPedal() > 0.5f && fSpeed > -0.15f)
                {
                    SetGasPedal(Forwardness);
                    SetBrakePedal(0.0f);
                }
                else
                {
                    SetGasPedal(0.0f);
                    SetBrakePedal(Forwardness);
                }
            }
            else
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
        }
    }

    fSteerSquared = fSteer >= 0.0f ? fSteer * fSteer : -(fSteer * fSteer);

    SetSteerAngle(fSteerSquared * DEGTORAD(pHandling->fSteeringLock));

    if (pHandling->hFlags & HF_HANDBRAKE_REARWHEELSTEER)
    {
        static const float HB_REARSTEER_TURN_FRAC = 0.9f;
        static const float HB_REARSTEER_RETURN_FRAC = 0.9f;

        const float fTurnFrac = CMaths::Pow(HB_REARSTEER_TURN_FRAC, CTimer::GetTimeStepRatio30());
        if (GetIsHandbrakeOn())
            Set2ndSteerAngle(fTurnFrac * Get2ndSteerAngle() - (1.0f - fTurnFrac) * GetSteerAngle());
        else
            Set2ndSteerAngle(CMaths::Pow(HB_REARSTEER_RETURN_FRAC, CTimer::GetTimeStepRatio30()) * Get2ndSteerAngle());
    }

    if (m_nVehicleFlags.bComedyControls)
    {
        uint16 RandNum = CGeneral::GetRandomNumber() % 10;

        // 0 normal, 1 drifting one way (the steering angle creeps up), 2 the other; each step can switch at random
        switch (ComedyControlsState)
        {
            case 0:
                if (RandNum < 2)
                {
                    ComedyControlsState = 1;
                }
                else if (RandNum < 4)
                {
                    ComedyControlsState = 2;
                }
                break;
            case 1:
                m_fSteerAngle += 0.05f;
                if (RandNum < 2)
                {
                    ComedyControlsState = 0;
                }
                break;
            case 2:
                m_fSteerAngle -= 0.05f;
                if (RandNum < 2)
                {
                    ComedyControlsState = 0;
                }
                break;
        }
    }
    else
    {
        ComedyControlsState = 0;
    }

    if (pPad->DisablePlayerControls || pPad->bApplyBrakes)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
        {
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
        }
    }

    if (m_nVehicleFlags.bEngineBroken)
    {
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(false);
        SetGasPedal(0.0f);
    }
}

// silentpatch: the static rotor fades into the blurred one as it spins up, the pc only ever showed the static one.
// fSpeedRatio is 1 at the speed the blur takes over
void CAutomobile::SetRotorAlpha(int32 nStaticNode, int32 nMovingNode, float fSpeedRatio)
{
    float fSpeed = CMaths::Clamp(1.7f * fSpeedRatio, 0.0f, 1.5f);
    float fMovingSpeed = CMaths::Max(fSpeed - 0.4f, 0.0f);
    bool bHasMoving = m_aCarNodes[nMovingNode] != NULL;

    rw::Atomic* pAtomic = NULL;
    if (m_aCarNodes[nStaticNode])
    {
        FORLIST(lnk, m_aCarNodes[nStaticNode]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), &pAtomic)) break;
        if (pAtomic)
            SetComponentAtomicAlpha(pAtomic, bHasMoving ? (int32)CMaths::Min((1.5f - fSpeed) * 255.0f, 255.0f) : 255);
    }

    pAtomic = NULL;
    if (bHasMoving)
    {
        FORLIST(lnk, m_aCarNodes[nMovingNode]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), &pAtomic)) break;
        if (pAtomic)
            SetComponentAtomicAlpha(pAtomic, (int32)CMaths::Min(fMovingSpeed * 175.0f, 175.0f));
    }
}

// silentpatch: hides the wheels the damage manager lost, the front left one was always the one gone instead
void CAutomobile::LoseMissingWheels(bool bSpawn)
{
    // the rear ones take the middle wheel with them
    static const int32 aWheelNodes[MAX_WHEELS][2] = {
        {CAR_WHEEL_LF, -1},
        {CAR_WHEEL_LM, CAR_WHEEL_LR},
        {CAR_WHEEL_RF, -1},
        {CAR_WHEEL_RM, CAR_WHEEL_RR},
    };

    for (int32 nWheel = 0; nWheel < MAX_WHEELS; nWheel++)
    {
        if (Damage.GetWheelStatus(nWheel) != DT_WHEEL_MISSING)
            continue;

        for (int32 nNode : aWheelNodes[nWheel])
        {
            if (nNode < 0 || !m_aCarNodes[nNode])
                continue;

            rw::Atomic* pAtomic = NULL;
            FORLIST(lnk, m_aCarNodes[nNode]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), &pAtomic)) break;
            if (!pAtomic)
                continue;

            if (bSpawn)
                SpawnFlyingComponent(nNode, CG_WHEEL);
            pAtomic->setFlags(0);
        }
    }
}

void CAutomobile::BlowUpCar(CEntity* pCulprit, bool bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((rw::Clump*)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCTIGER && m_nModelIndex != MODEL_RCBANDIT)
    {
        SetBumperDamage(FRONT_BUMPER, false);
        SetBumperDamage(REAR_BUMPER, false);

        SetDoorDamage(BONNET, false);
        SetDoorDamage(BOOT, false);

        SetDoorDamage(FRONT_LEFT_DOOR, false);
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
        SetDoorDamage(REAR_LEFT_DOOR, false);
        SetDoorDamage(REAR_RIGHT_DOOR, false);

        LoseMissingWheels(true);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = CARBOMB_NONE;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;            // unused

    KillPedsInVehicle();
    KillPedsGettingInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);

    CVector vecExplosionPos = GetPosition();
    float fOffsetRange = 0.1f;
    if (GetVehicleType() == VEHICLE_TYPE_CAR || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fOffsetRange = 0.75f;

    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) * GetColModel().GetBoundBoxMax().x * GetMatrix().GetRight();
    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) * GetColModel().GetBoundBoxMax().y * GetMatrix().GetForward();
    vecExplosionPos.z -= CGeneral::GetRandomNumberInRange(0.5f, 1.5f) * GetColModel().GetBoundBoxMax().z;

    if (m_nModelIndex == MODEL_RCTIGER || m_nModelIndex == MODEL_RCBANDIT)
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR_QUICK, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
    else
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
}

void CAutomobile::BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion, bool bMakeSound)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    if (!bNoExplosion)
    {
        m_vecMoveSpeed.z += 0.13f;
    }

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((rw::Clump*)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    if (bNoExplosion)
    {
        Damage.FuckCarCompletely(true);
    }
    else
    {
        Damage.FuckCarCompletely(false);
    }

    if (m_nModelIndex != MODEL_RCBANDIT)
    {
        SetBumperDamage(FRONT_BUMPER, bDontSpawnStuff);
        SetBumperDamage(REAR_BUMPER, bDontSpawnStuff);

        SetDoorDamage(BONNET, bDontSpawnStuff);
        SetDoorDamage(BOOT, bDontSpawnStuff);

        SetDoorDamage(FRONT_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(FRONT_RIGHT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_RIGHT_DOOR, bDontSpawnStuff);

        if (!bNoExplosion)
            LoseMissingWheels(!bDontSpawnStuff);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = CARBOMB_NONE;

    if (!bDontShakeCam)
    {
        TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);
    }

    CVector Temp = GetPosition();            // unused

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    ChangeLawEnforcerState(false);

    if (!bNoExplosion)
    {
        gFireManager.StartFire(this, NULL, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);
        CExplosion::AddExplosion(this, NULL, EXP_TYPE_MOLOTOV, GetPosition(), 0, bMakeSound, -1.0f, false);
    }
}

void CAutomobile::RemoveRefsToVehicle(CEntity* pEntity)
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aGroundPhysicalPtrs[i] == pEntity)
        {
            m_aGroundPhysicalPtrs[i] = NULL;
        }
    }
}

bool CAutomobile::SetUpWheelColModel(CColModel* pColModel)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel& colModel = GetColModel();
    CCollisionData* pColData2 = pColModel->GetCollisionData();

    if (GetModelIndex() == MODEL_TRACTOR || GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_KART)
    {
        return false;
    }

    pColModel->GetBoundSphere() = colModel.GetBoundSphere();
    pColModel->GetBoundBox() = colModel.GetBoundBox();

    CMatrix matrix;

    matrix.Attach((&m_aCarNodes[CAR_WHEEL_LF]->matrix), false);
    pColData2->m_pSphereArray[0].Set(0.5f * pModelInfo->GetWheelScale(true), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_FRONTLEFTWHEEL, 255);

    matrix.Attach((&m_aCarNodes[CAR_WHEEL_LR]->matrix), false);
    pColData2->m_pSphereArray[1].Set(0.5f * pModelInfo->GetWheelScale(false), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL, 255);

    matrix.Attach((&m_aCarNodes[CAR_WHEEL_RF]->matrix), false);
    pColData2->m_pSphereArray[2].Set(0.5f * pModelInfo->GetWheelScale(true), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_FRONTRIGHTWHEEL, 255);

    matrix.Attach((&m_aCarNodes[CAR_WHEEL_RR]->matrix), false);
    pColData2->m_pSphereArray[3].Set(0.5f * pModelInfo->GetWheelScale(false), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARRIGHTWHEEL, 255);

    if (m_aCarNodes[CAR_WHEEL_LM] && m_aCarNodes[CAR_WHEEL_RM])
    {
        matrix.Attach((&m_aCarNodes[CAR_WHEEL_LM]->matrix), false);
        pColData2->m_pSphereArray[4].Set(0.5f * pModelInfo->GetWheelScale(false), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL, 255);

        matrix.Attach((&m_aCarNodes[CAR_WHEEL_RM]->matrix), false);
        pColData2->m_pSphereArray[5].Set(0.5f * pModelInfo->GetWheelScale(false), matrix.GetTranslate(), SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARRIGHTWHEEL, 255);

        pColData2->m_nNoOfSpheres = 6;
    }
    else
    {
        pColData2->m_nNoOfSpheres = 4;
    }

    return true;
}

bool CAutomobile::BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
{
    if (GetModelIndex() == MODEL_RHINO)
        return false;

    if (m_nVehicleFlags.bTyresDontBurst || m_nPhysicalFlags.bRenderScorched)
        return false;

    switch (nWheelPieceType)
    {
        case COLPOINT_PIECETYPE_FRONTLEFTWHEEL:
            nWheelPieceType = FRONT_LEFT_WHEEL;
            break;
        case COLPOINT_PIECETYPE_REARLEFTWHEEL:
            nWheelPieceType = REAR_LEFT_WHEEL;
            break;
        case COLPOINT_PIECETYPE_FRONTRIGHTWHEEL:
            nWheelPieceType = FRONT_RIGHT_WHEEL;
            break;
        case COLPOINT_PIECETYPE_REARRIGHTWHEEL:
            nWheelPieceType = REAR_RIGHT_WHEEL;
            break;
    }

    if (Damage.GetWheelStatus(nWheelPieceType) == DT_WHEEL_INTACT)
    {
        Damage.SetWheelStatus(nWheelPieceType, DT_WHEEL_BURST);

        m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TYRE_BURST, 0.0f);

        if (bApplyForce)
        {
            ApplyMoveForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fMass * GetMatrix().GetRight());
            ApplyTurnForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fTurnMass * GetMatrix().GetRight(), GetMatrix().GetForward());
            m_nNoOfStaticFrames = 0;
        }
        return true;
    }

    return false;
}

void CAutomobile::Fix()
{
    Damage.ResetDamageStatus();

    if (pHandling->bNoDoors)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    m_nVehicleFlags.bIsDamaged = false;

    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!CVehicleModelInfo::HideAllComponentsAtomicCB(rw::Atomic::fromClump(lnk), (void*)VEHICLE_ATOMIC_DAMAGED)) break;

    // silentpatch: back to the model's frames, zeroing the rotation broke the parts modelled rotated (the bandito's misc ones)
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    rw::Clump* pModelClump = (rw::Clump*)pModelInfo->GetRwObject();
    for (int32 i = CAR_DOOR_RF; i < MAX_CAR_NODES; i++)
    {
        if (m_aCarNodes[i])
        {
            rw::Frame* pModelFrame = pModelClump ? CClumpModelInfo::GetFrameFromId(pModelClump, i) : NULL;
            if (pModelFrame)
            {
                m_aCarNodes[i]->matrix = pModelFrame->matrix;
                m_aCarNodes[i]->updateObjects();
            }
            else
            {
                CMatrix matrix((&m_aCarNodes[i]->matrix), false);
                matrix.SetTranslate(matrix.GetTranslate());
                matrix.UpdateRW();
            }
        }
    }

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);

    // silentpatch: the towtruck's hook and the tractor's boot swing on the first panel for good
    bool bKeepFirstPanel = (GetModelIndex() == MODEL_TOWTRUCK && m_aCarNodes[CAR_MISC_B]) || (GetModelIndex() == MODEL_TRACTOR && m_aCarNodes[CAR_BOOT]);
    for (int i = bKeepFirstPanel ? 1 : 0; i < NUM_BOUNCING_PANELS; i++)
    {
        BouncingPanels[i].m_nComponentIndex = -1;
    }

    // silentpatch: showing the intact atomics showed the rhino's hidden middle wheels too
    if (GetModelIndex() == MODEL_RHINO)
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);

        if (m_aCarNodes[CAR_WHEEL_LM])
            GetFirstObject(m_aCarNodes[CAR_WHEEL_LM])->flags = 0;
        if (m_aCarNodes[CAR_WHEEL_RM])
            GetFirstObject(m_aCarNodes[CAR_WHEEL_RM])->flags = 0;
    }
}

void CAutomobile::FixTyre(eWheels tyre)
{
    Damage.SetWheelStatus(tyre, DT_WHEEL_INTACT);
}

void CAutomobile::FixDoor(int32 index, eDoors iDoor)
{
    if (pHandling->bNoDoors)
    {
        return;
    }

    Door[iDoor].Open(0.0f);
    Damage.SetDoorStatus(iDoor, DT_DOOR_INTACT);

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix((&m_aCarNodes[index]->matrix), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(iDoor);

    if (Status == DT_DOOR_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with eDoors values
        switch (index)
        {
            case BOOT:
                SpawnFlyingComponent(index, CG_BOOT);
                break;
            case BONNET:
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, SpawnFlyingComponent(index, CG_BONNET));
                break;
            default:
                SpawnFlyingComponent(index, CG_DOOR);
                break;
        }
    }

    Damage.SetDoorStatus(iDoor, DT_DOOR_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}

void CAutomobile::FixPanel(int32 index, ePanels iPanel)
{
    Damage.SetPanelStatus(iPanel, DT_PANEL_INTACT);

    for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
    {
        if (BouncingPanels[i].m_nComponentIndex == index)
        {
            BouncingPanels[i].m_nComponentIndex = -1;
        }
    }

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix((&m_aCarNodes[index]->matrix), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(iPanel);

    if (Status == DT_PANEL_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with ePanels values
        if (index >= FRONT_BUMPER && index <= REAR_BUMPER)
        {
            SpawnFlyingComponent(index, CG_BUMPER);
        }
        else
        {
            SpawnFlyingComponent(index, CG_PANEL);
        }
    }

    Damage.SetPanelStatus(iPanel, DT_PANEL_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}

void CAutomobile::SetupDamageAfterLoad()
{
    if (m_aCarNodes[CAR_BUMPFRONT])
        SetBumperDamage(FRONT_BUMPER, false);
    if (m_aCarNodes[CAR_BONNET])
        SetDoorDamage(BONNET, false);
    if (m_aCarNodes[CAR_BUMPREAR])
        SetBumperDamage(REAR_BUMPER, false);
    if (m_aCarNodes[CAR_BOOT])
        SetDoorDamage(BOOT, false);
    if (m_aCarNodes[CAR_DOOR_LF])
        SetDoorDamage(FRONT_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RF])
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_LR])
        SetDoorDamage(REAR_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RR])
        SetDoorDamage(REAR_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_WING_LF])
        SetPanelDamage(FRONT_LEFT_PANEL, false);
    if (m_aCarNodes[CAR_WING_RF])
        SetPanelDamage(FRONT_RIGHT_PANEL, false);
}

void CAutomobile::SetTaxiLight(bool State)
{
    m_nAutomobileFlags.bTaxiLight = State;
}

void CAutomobile::ScanForCrimes()
{
    CVector vecEvent;

    if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (FindPlayerVehicle()->IsAlarmActivated())
        {
            CVector Dist;
            Dist = FindPlayerVehicle()->GetPosition() - GetPosition();
        }
    }
}

bool CAutomobile::IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset)
{
    return true;
}

void CPed::DeadPedMakesTyresBloody()
{
    float MinX, MinY, MaxX, MaxY;
    int32 nLeft, nTop, nRight, nBottom;
    int32 LoopX, LoopY;

    MinX = GetPosition().x - 2.0f;
    MaxX = GetPosition().x + 2.0f;
    MinY = GetPosition().y - 2.0f;
    MaxY = GetPosition().y + 2.0f;

    nLeft = MAX((int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector& rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            MakeTyresMuddySectorList(rsector.GetOverlapVehiclePtrList());
        }
    }
}

void CPed::MakeTyresMuddySectorList(CPtrList& list)
{
    CPtrNode* pNode = list.GetHeadPtr();
    CEntity* pEntity;
    CVehicle* pVehicle;
    CAutomobile* pCar = NULL;
    CBike* pBike = NULL;
    CVector WheelOffset, WheelOffsetXFormed;
    int32 i;
    float DistSqr;

    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pVehicle = (CVehicle*)pEntity;
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (ABS(GetPosition().x - pVehicle->GetPosition().x) < 10.0f && ABS(GetPosition().y - pVehicle->GetPosition().y) < 10.0f)
            {
                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    pCar = (CAutomobile*)pEntity;
                    pBike = NULL;
                }
                else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    pCar = NULL;
                    pBike = (CBike*)pEntity;
                }

                if (pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x + pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y > 0.05f)
                {
                    if (pCar)
                    {
                        for (i = 0; i < MAX_WHEELS; i++)
                        {
                            if (!pCar->bWheelBloody[i])
                            {
                                if (pCar->m_aWheelRatios[i] < 1.0f)
                                {
                                    switch (i)
                                    {
                                        case FRONT_LEFT_WHEEL:
                                            WheelOffset = CVector(-CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                                                  CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                            break;
                                        case REAR_LEFT_WHEEL:
                                            WheelOffset = CVector(-CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                                                  CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                            break;
                                        case FRONT_RIGHT_WHEEL:
                                            WheelOffset = CVector(CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                                                  CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                            break;
                                        case REAR_RIGHT_WHEEL:
                                            WheelOffset = CVector(CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                                                  CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                            break;
                                    }

                                    WheelOffsetXFormed = pCar->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) * (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) * (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            pCar->bWheelBloody[i] = true;
                                            pCar->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER, 0.0f);

                                            if (pCar->m_fMass > 500.0f)
                                            {
                                                pCar->ApplyMoveForce(0.0f, 0.0f, MIN(1.0f, m_fMass / 1000.0f) * 50.0f);
                                                pCar->ApplyTurnForce(0.0f, 0.0f, MIN(1.0f, m_fTurnMass / 2000.0f) * 50.0f, WheelOffsetXFormed.x - pCar->GetPosition().x,
                                                                     WheelOffsetXFormed.y - pCar->GetPosition().y, WheelOffsetXFormed.z - pCar->GetPosition().z);

                                                if (pCar == FindPlayerVehicle())
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (pBike)
                    {
                        for (i = 0; i < 2; i++)
                        {
                            if (!pBike->bWheelBloody[i])
                            {
                                if (pBike->m_aWheelRatios[i * 2] < 1.0f)
                                {
                                    switch (i)
                                    {
                                        case 0:
                                            WheelOffset = CVector(0.0f, CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMax().y * 0.8f, 0.0f);
                                            break;
                                        case 1:
                                            WheelOffset = CVector(0.0f, CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMin().y * 0.8f, 0.0f);
                                            break;
                                    }

                                    WheelOffsetXFormed = pBike->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) * (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) * (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            pBike->bWheelBloody[i] = true;
                                            pBike->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER, 0.0f);

                                            if (pBike->m_fMass > 100.0f)
                                            {
                                                pBike->ApplyMoveForce(0.0f, 0.0f, 10.0f);
                                                pBike->ApplyTurnForce(0.0f, 0.0f, 10.0f, WheelOffsetXFormed.x - pBike->GetPosition().x,
                                                                      WheelOffsetXFormed.y - pBike->GetPosition().y, WheelOffsetXFormed.z - pBike->GetPosition().z);

                                                if (pBike == FindPlayerVehicle())
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CAutomobile::ProcessAutoBusDoors()
{
    if (m_nBusDoorTimer > CTimer::GetTimeInMilliseconds())
    {
        float fRatioOpen;

        if (m_nBusDoorTimer > 0 && CTimer::GetTimeInMilliseconds() > m_nBusDoorTimer - 500)
        {
            if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & 1))
            {
                if (!IsDoorClosed(FRONT_LEFT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() - m_nBusDoorTimer + 500) / 500.0f;
                else
                {
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                    fRatioOpen = 0.0f;
                }

                OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, fRatioOpen, true);
            }

            if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & 4))
            {
                if (!IsDoorClosed(FRONT_RIGHT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() - m_nBusDoorTimer + 500) / 500.0f;
                else
                {
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                    fRatioOpen = 0.0f;
                }

                OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, fRatioOpen, true);
            }
        }
    }
    else
    {
        if (m_nBusDoorStart)
        {
            if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & 1))
                OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);
            if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & 4))
                OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

            m_nBusDoorStart = 0;
            m_nBusDoorTimer = 0;
        }
    }
}

void CAutomobile::TankControl()
{
    if (GetStatus() == STATUS_PLAYER && GetModelIndex() == MODEL_RHINO && CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
    {
        if (pDriver && pDriver->IsPlayer())
        {
            CPad* pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
            if (pPad == NULL)
                return;

            const SPlayerAim aim = pDriver->GetAim();
            if (aim.nMode == CCam::MODE_CAM_ON_A_STRING)
            {
                CVector vecForward = aim.vecFront;
                vecForward = Multiply3x3(vecForward, GetMatrix());

                float fDesGunOrientation = CMaths::ATan2(-vecForward.x, vecForward.y);
                float fDesGunElevation = CMaths::ATan2(vecForward.z, vecForward.Magnitude2D()) + TANK_GUN_ELEVATION;

                if (fDesGunOrientation > GunOrientation + PI)
                    fDesGunOrientation -= TWOPI;
                else if (fDesGunOrientation < GunOrientation - PI)
                    fDesGunOrientation += TWOPI;

                float fMove = fDesGunOrientation - GunOrientation;
                if (fMove > TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation += TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation -= TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else
                    GunOrientation = fDesGunOrientation;

                fMove = fDesGunElevation - GunElevation;
                if (fMove > TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation -= TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else
                    GunElevation = fDesGunElevation;
            }
            else
            {
                GunOrientation += -TANK_ROTATE_RATE * CTimer::GetTimeStep() * pPad->GetCarGunLeftRight() / PAD_STICK_RANGE;
                GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep() * pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
            }

            if (GunOrientation < -PI)
                GunOrientation += TWOPI;
            else if (GunOrientation > PI)
                GunOrientation -= TWOPI;

            if (GunElevation > TANK_ELEVATE_MAX)
                GunElevation = TANK_ELEVATE_MAX;
            else if (GunOrientation > HALFPI || GunOrientation < -HALFPI)
            {
                float fSmoothRearMin = TANK_ELEVATE_MIN - (TANK_ELEVATE_MIN_REVERSE - TANK_ELEVATE_MIN) * CMaths::Max(-1.0f, CMaths::Cos(GunOrientation) * 1.3f);
                if (GunElevation < fSmoothRearMin)
                    GunElevation = fSmoothRearMin;
            }
            else if (GunElevation < TANK_ELEVATE_MIN)
                GunElevation = TANK_ELEVATE_MIN;

            if (pPad->CarGunJustDown())
            {
                CPlayerInfo* pInfo = ((CPlayerPed*)pDriver)->GetPlayerInfoForThisPlayerPed();
                if (pInfo && CTimer::GetTimeInMilliseconds() > pInfo->LastTimeBigGunFired + 800)
                {
                    pInfo->LastTimeBigGunFired = CTimer::GetTimeInMilliseconds();

                    CVector ShotVector(CMaths::Sin(-GunOrientation), CMaths::Cos(GunOrientation), CMaths::Sin(GunElevation));
                    ShotVector = Multiply3x3(GetMatrix(), ShotVector);

                    CVector ShotOrigin;
                    CVector Offset;
                    if (m_aCarNodes[CAR_MISC_C])
                    {
                        ShotOrigin = m_aCarNodes[CAR_MISC_C]->getLTM()->pos;

                        Offset = ShotOrigin - GetPosition();
                        Offset = GetSpeed(Offset);
                        ShotOrigin += Offset * CTimer::GetTimeStep();
                    }
                    else
                    {
                        const float sinx = CMaths::Sin(GunOrientation);
                        const float cosx = CMaths::Cos(GunOrientation);
                        Offset.x = cosx * vecTURBAR.x - sinx * vecTURBAR.y;
                        Offset.y = sinx * vecTURBAR.x + cosx * vecTURBAR.y;
                        Offset.z = vecTURBAR.z - 1.0f;
                        Offset += vecTURRET_CENTRE;
                        ShotOrigin = GetMatrix() * Offset;
                    }

                    Offset = ShotOrigin - GetPosition();
                    ApplyForce(TANK_RECOIL_FORCE_MULT * m_fMass * ShotVector, Offset, true);

                    CVector ShotTarget = ShotOrigin + ShotVector * 60.0f;

                    CWeapon::DoTankDoomAiming(this, pDriver, &ShotOrigin, &ShotTarget);

                    CColPoint colPoint;
                    CEntity* pHitEntity = NULL;
                    CWorld::pIgnoreEntity = this;
                    CWorld::ProcessLineOfSight(ShotOrigin, ShotTarget, colPoint, pHitEntity, true, true, true, true, true, true, false, false);
                    CWorld::pIgnoreEntity = NULL;

                    if (pHitEntity)
                    {
                        ShotTarget = colPoint.GetPosition();
                        ShotTarget -= (ShotTarget - ShotOrigin) * 0.04f;
                        CExplosion::AddExplosion(NULL, pDriver, EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true, -1.0f, false);
                    }
                    else
                    {
                        CExplosion::AddExplosion(NULL, pDriver, EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true, -1.0f, false);
                    }

                    CVector fireDir = ShotTarget - ShotOrigin;
                    g_fx.TriggerTankFire(ShotOrigin, fireDir);
                    // ray traced lights: the cannon's flash
                    RtShadowsAddBigMuzzleFlash(ShotOrigin);
                }
            }
        }
    }
}

void CAutomobile::BoostJumpControl()
{
    if (pDriver && pDriver->IsPlayer() && ((CPlayerPed*)pDriver)->GetPadFromPlayer() && ((CPlayerPed*)pDriver)->GetPadFromPlayer()->HornJustDown())
    {
        if (m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
            m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
        {
            ApplyMoveForce(m_fMass * 0.15f * CVector(0.0f, 0.0f, 1.0f));
            ApplyTurnForce(m_fTurnMass * 0.01f * GetMatrix().GetUp(), 1.0f * GetMatrix().GetForward());
        }
    }
}

void CAutomobile::DoNitroEffect(float keyframeTime)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2;
    bool inWater1 = false;
    bool inWater2 = false;

    if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        CVector exhaustPosWld = GetMatrix() * exhaustPos;
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(exhaustPosWld.x, exhaustPosWld.y, exhaustPosWld.z, &waterLevel, true, NULL))
        {
            if (waterLevel >= exhaustPosWld.z)
                inWater1 = true;
        }
    }

    if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
    {
        exhaustPos2 = exhaustPos;
        exhaustPos2.x *= -1.0f;

        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            CVector exhaustPos2Wld = GetMatrix() * exhaustPos2;
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(exhaustPos2Wld.x, exhaustPos2Wld.y, exhaustPos2Wld.z, &waterLevel, true, NULL))
            {
                if (waterLevel >= exhaustPos2Wld.z)
                    inWater2 = true;
            }
        }
    }

    rw::Matrix* pParentMat = GetRwMatrix();

    if (m_pFxSysNitro1 == NULL && !inWater1 && pParentMat)
    {
        m_pFxSysNitro1 = g_fxMan.CreateFxSystem("nitro", &exhaustPos, pParentMat, true);
        if (m_pFxSysNitro1)
        {
            m_pFxSysNitro1->SetLocalParticles(true);
            m_pFxSysNitro1->Play();
        }
    }
    else if (m_pFxSysNitro1)
    {
        m_pFxSysNitro1->SetConstTime(true, CMaths::Abs(keyframeTime));

        if (m_pFxSysNitro1->GetPlayStatus() == 0 && inWater1)
            m_pFxSysNitro1->Stop();
        else if (m_pFxSysNitro1->GetPlayStatus() == 1 && !inWater1)
            m_pFxSysNitro1->Play();
    }

    if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
    {
        if (m_pFxSysNitro2 == NULL && !inWater1 && pParentMat)
        {
            m_pFxSysNitro2 = g_fxMan.CreateFxSystem("nitro", &exhaustPos2, pParentMat, true);
            if (m_pFxSysNitro2)
            {
                m_pFxSysNitro2->SetLocalParticles(true);
                m_pFxSysNitro2->Play();
            }
        }
        else if (m_pFxSysNitro2)
        {
            m_pFxSysNitro2->SetConstTime(true, CMaths::Abs(keyframeTime));

            if (m_pFxSysNitro2->GetPlayStatus() == 0 && inWater2)
                m_pFxSysNitro2->Stop();
            else if (m_pFxSysNitro2->GetPlayStatus() == 1 && !inWater2)
                m_pFxSysNitro2->Play();
        }
    }

    // ray traced lights: while the nitro burns (cooling down, it's called too), brighter with the flames
    if (AreRtLightsEnabled() && m_fTyreTemp < 0.0f && !inWater1)
    {
        CVector vecLight = exhaustPos;
        if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
            vecLight.x = 0.0f;
        vecLight = GetMatrix() * vecLight - GetMatrix().GetForward() * RT_NITRO_LIGHT_BACK;
        float fBrightness = CMaths::Abs(keyframeTime) * RtShadowsFlicker((uint32)(uintptr_t)this);
        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecLight, CVector(0.0f, 0.0f, 0.0f), RT_NITRO_LIGHT_RANGE, RT_NITRO_LIGHT_COLOUR[0] * fBrightness,
                               RT_NITRO_LIGHT_COLOUR[1] * fBrightness, RT_NITRO_LIGHT_COLOUR[2] * fBrightness, CPointLights::FOGEFF_OFF, true, NULL);
    }
}

void CAutomobile::StopNitroEffect()
{
    if (m_pFxSysNitro1)
    {
        m_pFxSysNitro1->Kill();
        m_pFxSysNitro1 = NULL;
    }
    if (m_pFxSysNitro2)
    {
        m_pFxSysNitro2->Kill();
        m_pFxSysNitro2 = NULL;
    }
}

void CAutomobile::NitrousControl(int8 nGiveBoosts)
{
    CPad* pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver->IsPlayer())
        pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

    bool killNitroEffect = false;

    if (nGiveBoosts > 0)
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = nGiveBoosts;
        killNitroEffect = true;
    }
    else if (nGiveBoosts < 0)
    {
        hFlagsLocal &= ~HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = 0;
        killNitroEffect = true;
    }
    else if (m_fTyreTemp == 1.0f && m_nNitroBoosts > 0)
    {
        if (GetStatus() == STATUS_PHYSICS || (pPad && pPad->GetCarGunFired() && !pPad->GetLookLeft() && !pPad->GetLookRight() && !pPad->GetLookBehindForCar()))
        {
            m_fTyreTemp = -0.000001f;
            if (m_nNitroBoosts < NITRO_INFINITE_BOOSTS)
                m_nNitroBoosts--;
        }
        killNitroEffect = true;
    }
    else if (m_fTyreTemp < 0.0)
    {
        m_fTyreTemp -= CTimer::GetTimeStep() * NOS_USE_RATE;

        if (m_fTyreTemp < -1.0f)
        {
            m_fTyreTemp = 0.000001f;

            if (m_nNitroBoosts == 0)
            {
                hFlagsLocal &= ~HF_NOS_INSTALLED;
                RemoveUpgrade(VEH_UPGRADE_NITRO);
                m_fTyreTemp = 1.0f;
            }
        }

        if (m_fGasPedal > 0.0f)
        {
            float keyTime = (CMaths::Abs(m_fGasPedal) * 0.5f) + 0.5f;
            DoNitroEffect(keyTime);
        }
        else
        {
            DoNitroEffect(0.5f);
        }
    }
    else
    {
        // silentpatch: reversing (a negative gas pedal) cooled it faster than idling
        float fCooling = CMaths::Max(0.25f, 1.0f - CMaths::Max(m_fGasPedal, 0.0f));
        m_fTyreTemp += CTimer::GetTimeStep() * NOS_COOL_RATE * fCooling;
        if (m_fTyreTemp > 1.0f)
            m_fTyreTemp = 1.0f;

        DoNitroEffect((1.0f - m_fTyreTemp) * 0.5f);
    }

    if (killNitroEffect)
        StopNitroEffect();
}

void CAutomobile::TowTruckControl()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    CPad* pPad;
    if (pDriver && pDriver->IsPlayer() && (pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer()) != NULL)
    {
        if (CMaths::Abs(pPad->GetCarGunUpDown()) > 10.0f)
        {
            uint16 nMinHeight = 0;
            if (m_pVehicleBeingTowed)
                nMinHeight = TOWTRUCK_HOIST_UP_LIMIT;

            if (pPad->GetCarGunUpDown() > 0.0f)
            {
                m_nSuspensionHydraulics = MAX(nMinHeight, m_nSuspensionHydraulics - TakeMovingStep(pPad->GetCarGunUpDown() * TOWTRUCK_HOIST_SPEED_UP));
            }
            else if (m_nSuspensionHydraulics < TOWTRUCK_HOIST_DOWN_LIMIT)
            {
                m_nSuspensionHydraulics = MIN(TOWTRUCK_HOIST_DOWN_LIMIT, m_nSuspensionHydraulics - TakeMovingStep(pPad->GetCarGunUpDown() * TOWTRUCK_HOIST_SPEED_DOWN));
            }
        }

        if (m_nSuspensionHydraulics == TOWTRUCK_HOIST_DOWN_LIMIT && m_pVehicleBeingTowed == NULL)
        {
            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (GetTowBarPos(vecTowBarPos, false, this))
            {
                CEntity* ppResults[16];
                int16 nNum, i;
                CWorld::FindObjectsInRange(vecTowBarPos, 10.0f, true, &nNum, 16, ppResults, false, true, false, false, false);

                CVehicle* pVehicle;
                for (i = 0; i < nNum; i++)
                {
                    pVehicle = (CVehicle*)ppResults[i];
                    if (pVehicle != this && pVehicle->GetTowHitchPos(vecTowHitchPos, true, this) && !pVehicle->m_nVehicleFlags.bIsLocked)
                    {
                        CVector vecDiff = vecTowHitchPos - vecTowBarPos;
                        if (vecDiff.Magnitude2D() < TOWTRUCK_PICKUP_LIMIT_XY && CMaths::Abs(vecDiff.z) < TOWTRUCK_PICKUP_LIMIT_Z)
                        {
                            pVehicle->SetTowLink(this, false);
                            m_nSuspensionHydraulics -= 100;
                            return;
                        }
                    }
                }
            }
        }
    }
}

bool CAutomobile::GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y - 0.5f;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;
        return true;
    }

    return false;
}

bool CAutomobile::GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh)
{
    if (GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR)
    {
        float fOffsetY = TOWTRUCK_OFFSET_Y;
        if (GetModelIndex() == MODEL_TRACTOR)
        {
            if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER && pVeh->GetModelIndex() != MODEL_FARMTR1)
                return false;
            fOffsetY = TRACTOR_OFFSET_Y;
        }
        else if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER)
            return false;

        vecResult.x = 0.0f;
        vecResult.y = fOffsetY + CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
        vecResult.z = TRACTOR_OFFSET_Z * (1.0f - (float)m_nSuspensionHydraulics / (float)TOWTRUCK_HOIST_DOWN_LIMIT) + 0.5f - m_fHeightAboveRoad;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    else
    {
        bool bUseMiscA = false;
        if (GetModelIndex() == MODEL_PETRO || GetModelIndex() == MODEL_RDTRAIN || GetModelIndex() == MODEL_LINERUN || GetModelIndex() == MODEL_ARTICT3)
            bUseMiscA = true;
        else if (GetModelIndex() == MODEL_UTILITY && pVeh && pVeh->GetModelIndex() == MODEL_UTILTR1)
            bUseMiscA = true;
        else if (GetModelIndex() == MODEL_BAGGAGE || GetModelIndex() == MODEL_TUG || GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
        {
            if (pVeh && (pVeh->GetModelIndex() == MODEL_BAGBOXA || pVeh->GetModelIndex() == MODEL_BAGBOXB || pVeh->GetModelIndex() == MODEL_TUGSTAIR))
                bUseMiscA = true;
        }

        if (bUseMiscA && m_aCarNodes[CAR_MISC_A])
        {
            vecResult = m_aCarNodes[CAR_MISC_A]->getLTM()->pos;
            return true;
        }

        if (bGenericPosOk)
        {
            vecResult.x = 0.0f;
            vecResult.y = CAR_TOWBAR_OFFSET_Y + CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
            vecResult.z = 0.5f - m_fHeightAboveRoad;
            vecResult = GetMatrix() * vecResult;
            return true;
        }
    }

    return false;
}

bool CAutomobile::SetTowLink(CVehicle* pTractor, bool bWarpPosition)
{
    if (pTractor == NULL || m_pTowingVehicle)
        return false;

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_ABANDONED)
    {
        SetStatus(STATUS_TRAILER);
        m_pTowingVehicle = pTractor;
        REGISTER_REFERENCE(pTractor, (CEntity**)&m_pTowingVehicle);

        pTractor->m_pVehicleBeingTowed = this;
        RegisterReference((CEntity**)&pTractor->m_pVehicleBeingTowed);

        RemoveFromMovingList();
        m_pTowingVehicle->RemoveFromMovingList();

        AddToMovingList();
        m_pTowingVehicle->AddToMovingList();

        if (bWarpPosition)
        {
            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (pTractor->GetModelIndex() == MODEL_TOWTRUCK || pTractor->GetModelIndex() == MODEL_TRACTOR)
                ((CAutomobile*)m_pTowingVehicle)->m_nSuspensionHydraulics = TOWTRUCK_HOIST_UP_LIMIT;

            SetHeading(pTractor->GetHeading());

            if (!GetTowHitchPos(vecTowHitchPos, true, this))
                return false;

            if (!pTractor->GetTowBarPos(vecTowBarPos, true, this))
                return false;

            vecTowHitchPos -= GetPosition();
            SetPosition(vecTowBarPos - vecTowHitchPos);

            PlaceOnRoadProperly();
        }
        else
        {
            UpdateTrailerLink(true, false);
        }

        return true;
    }

    return false;
}

bool CAutomobile::BreakTowLink()
{
    if (CNetVehiclePool::BlockBreakTowLink(this))            // sa-mp
        return false;
    if (m_pTowingVehicle)
    {
        if (m_pTowingVehicle->m_pVehicleBeingTowed)
        {
            m_pTowingVehicle->m_pVehicleBeingTowed->CleanUpOldReference((CEntity**)&m_pTowingVehicle->m_pVehicleBeingTowed);
            m_pTowingVehicle->m_pVehicleBeingTowed = NULL;
        }
        m_pTowingVehicle->CleanUpOldReference((CEntity**)&m_pTowingVehicle);
        m_pTowingVehicle = NULL;
    }

    if (GetStatus() == STATUS_TRAILER)
    {
        if (pDriver)
        {
            if (pDriver->IsPlayer())
                SetStatus(STATUS_PLAYER);
            else
                SetStatus(STATUS_PHYSICS);
        }
        else if (m_nHealth < 1.0f)
            SetStatus(STATUS_WRECKED);
        else
            SetStatus(STATUS_ABANDONED);

        return true;
    }

    return false;
}

void CAutomobile::PlaceOnRoadProperly()
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    CVector Up;
    bool bHeightFound;
    float HeightFound = 0.0f;
    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    float CarLengthFront = pColData->m_pLineArray[FRONT_LEFT_WHEEL].m_vecStart.y;
    float CarLengthRear = -pColData->m_pLineArray[REAR_RIGHT_WHEEL].m_vecStart.y;

    VecAlongLength = GetMatrix().GetForward();

    RearPoint.x = GetPosition().x - CarLengthRear * VecAlongLength.x;
    RearPoint.y = GetPosition().y - CarLengthRear * VecAlongLength.y;

    FrontPoint.x = GetPosition().x + CarLengthFront * VecAlongLength.x;
    FrontPoint.y = GetPosition().y + CarLengthFront * VecAlongLength.y;

    FrontPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false, false, false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false, false, false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(FrontPoint.z - HeightFound) > CMaths::Abs(FrontPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            HeightFound = TestColPoint.GetPosition().z;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
        bHeightFound = true;
    }

    if (bHeightFound)
    {
        FrontPoint.z = HeightFound;
        StoredCollPolys[0].lighting = TestColPoint.GetLightingB();
    }

    RearPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false, false, false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false, false, false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(RearPoint.z - HeightFound) > CMaths::Abs(RearPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            HeightFound = TestColPoint.GetPosition().z;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
        bHeightFound = true;
    }

    if (bHeightFound)
    {
        RearPoint.z = HeightFound;
        StoredCollPolys[1].lighting = TestColPoint.GetLightingB();
    }

    FrontPoint.z += GetHeightAboveRoad();
    RearPoint.z += GetRearHeightAboveRoad();

    GetMatrix().GetRight().x = (FrontPoint.y - RearPoint.y) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().y = -(FrontPoint.x - RearPoint.x) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().z = 0.0f;

    CVector FrontVec = FrontPoint - RearPoint;
    FrontVec.Normalise();
    GetMatrix().GetForward().x = FrontVec.x;
    GetMatrix().GetForward().y = FrontVec.y;
    GetMatrix().GetForward().z = FrontVec.z;

    Up = CrossProduct(GetMatrix().GetRight(), GetMatrix().GetForward());
    GetMatrix().GetUp().x = Up.x;
    GetMatrix().GetUp().y = Up.y;
    GetMatrix().GetUp().z = Up.z;

    ResultCoors = (FrontPoint * CarLengthRear + RearPoint * CarLengthFront) / (CarLengthFront + CarLengthRear);
    SetPosition(ResultCoors);
}

void CAutomobile::PopBoot()
{
    switch (Damage.GetDoorStatus(BOOT))
    {
        case DT_DOOR_INTACT:
        case DT_DOOR_BASHED:
        {
            Door[BOOT].m_fAngle = Door[BOOT].m_fOpenAngle;

            CMatrix matrix((&m_aCarNodes[CAR_BOOT]->matrix), false);
            CVector posn = matrix.GetTranslate();
            float orien[3] = {0.0f, 0.0f, 0.0f};

            orien[Door[BOOT].RetAxes()] = Door[BOOT].RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();
            break;
        }
    }
}

void CAutomobile::CloseAllDoors()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsDoorMissing(FRONT_LEFT_DOOR))
        OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);

    if (pModelInfo->GetNumberOfDoors() > 1)
    {
        if (!IsDoorMissing(FRONT_RIGHT_DOOR))
            OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

        if (pModelInfo->GetNumberOfDoors() > 2)
        {
            if (!IsDoorMissing(REAR_LEFT_DOOR))
                OpenDoor(NULL, CAR_DOOR_LR, REAR_LEFT_DOOR, 0.0f, true);

            if (!IsDoorMissing(REAR_RIGHT_DOOR))
                OpenDoor(NULL, CAR_DOOR_RR, REAR_RIGHT_DOOR, 0.0f, true);
        }
    }
}

void CAutomobile::DoHoverSuspensionRatios()
{
    if (GetMatrix().GetUp().z < 0.3f || m_nVehicleFlags.bIsDrowning)
        return;

    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    CVector vecLineStartPos, vecLineEndPos;
    float fWaterLevel, fGroundLevel;

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        vecLineStartPos = GetMatrix() * pColData->m_pLineArray[i].m_vecStart;
        vecLineEndPos = GetMatrix() * pColData->m_pLineArray[i].m_vecEnd;

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            fGroundLevel = m_aWheelColPoints[i].GetPosition().z;
        else
            fGroundLevel = -100.0f;

        if (CWaterLevel::GetWaterLevel(vecLineEndPos.x, vecLineEndPos.y, vecLineEndPos.z, &fWaterLevel, false, NULL) && fWaterLevel > fGroundLevel &&
            fWaterLevel > vecLineEndPos.z - 1.0f)
        {
            if (fWaterLevel <= vecLineEndPos.z)
                m_aWheelRatios[i] = 0.99999f;
            else if (fWaterLevel > vecLineStartPos.z)
                m_aWheelRatios[i] = 0.0f;
            else
                m_aWheelRatios[i] = (vecLineStartPos.z - fWaterLevel) / (vecLineStartPos.z - vecLineEndPos.z);

            vecLineEndPos = vecLineStartPos + m_aWheelRatios[i] * (vecLineEndPos - vecLineStartPos);
            vecLineEndPos.z = fWaterLevel;
            m_aWheelColPoints[i].SetPosition(vecLineEndPos);
            m_aWheelColPoints[i].SetNormal(0.0f, 0.0f, 1.0f);
            m_aWheelColPoints[i].SetSurfaceTypeB(SURFACE_TYPE_WATER_SHALLOW);
        }
    }
}

void CAutomobile::DoBurstAndSoftGroundRatios()
{
    // once a turn, the ratios are the last one's till then
    if (m_tick.bWaits)
        return;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (Damage.GetWheelStatus(i) == DT_WHEEL_MISSING)
        {
            m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
        {
            if (CGeneral::GetRandomNumberInRange(0, 98 + (uint16)(40.0f * fForwardSpeed)) < 100)
            {
                m_aWheelRatios[i] += (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * WHEEL_RATIO_BURST_MULT;
                if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                    m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
            }
        }
        else if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) == ADHESION_GROUP_SAND &&
                 GetModelIndex() != MODEL_RHINO)
        {
            float fSinkRatio = WHEEL_RATIO_SINK_IN_SAND;
            if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA2;
            else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA1;

            m_aWheelRatios[i] += (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * fSinkRatio *
                                 MAX(0.4f, 1.0f - fForwardSpeed / SAND_WHEEL_BOGDOWN_LIMIT * 0.7f - CWeather::WetRoads * 0.7f);
            if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (m_aWheelRatios[i] < 1.0f && m_aWheelColPoints[i].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)
        {
            float fBumpAngle = WHEEL_RATIO_RAILTRACK_BUMP_DIST / (pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);
            if (fForwardSpeed > WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED)
                fBumpAngle *= (fForwardSpeed / WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED);

            float fWheelAngleFrac = m_aWheelPitchAngles[i] / fBumpAngle;
            fWheelAngleFrac -= CMaths::Floor(fWheelAngleFrac);

            float fNewWheelAngleFrac = (m_aWheelPitchAngles[i] + m_aWheelAngularVelocity[i] * CTimer::GetTimeStep()) / fBumpAngle;
            fNewWheelAngleFrac -= CMaths::Floor(fNewWheelAngleFrac);

            if ((m_aWheelAngularVelocity[i] > 0.0f && fNewWheelAngleFrac < fWheelAngleFrac) || (m_aWheelAngularVelocity[i] < 0.0f && fNewWheelAngleFrac > fWheelAngleFrac))
            {
                float fWheelRatioAdd = (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * WHEEL_RATIO_RAILTRACK_BUMP_MULT;

                m_aWheelRatios[i] = CMaths::Max(m_aWheelRatios[i] - fWheelRatioAdd, 0.2f);
            }
        }
    }
}

void CAutomobile::DoSoftGroundResistance(uint32& nProcContFlags)
{
    if (((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND)) &&
        GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RHINO)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();
        float fSpeedDampingMult = vecThisSpeed.MagnitudeSqr();
        if (fSpeedDampingMult > SAND_WHEEL_BOGDOWN_LIMIT * SAND_WHEEL_BOGDOWN_LIMIT)
        {
            fSpeedDampingMult = CMaths::Sqrt(fSpeedDampingMult);
            vecThisSpeed = SAND_WHEEL_BOGDOWN_LIMIT * vecThisSpeed / fSpeedDampingMult;
            fSpeedDampingMult = SAND_WHEEL_MOVERES_MULT * MAX(0.2f, 1.0f - 2.0f * fSpeedDampingMult);
        }
        else
        {
            m_nAutomobileFlags.bIsBoggedDownInSand = true;
            fSpeedDampingMult = SAND_WHEEL_MOVERES_MULT;
        }

        if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
            fSpeedDampingMult *= 0.3f;
        else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
            fSpeedDampingMult *= 0.6f;

        if (CWeather::WetRoads > 0.2f)
            fSpeedDampingMult *= 1.2f - CWeather::WetRoads;

        ApplyMoveForce(-fSpeedDampingMult * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);

        nProcContFlags |= PROCCONT_SOFT_GROUND;
    }
    else if (((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)) &&
             GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RHINO)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();

        ApplyMoveForce(-CVehicle::ms_fRailTrackResistance * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
}

void CAutomobile::ProcessSuspension()
{
    float aWheelSpringForces[MAX_WHEELS] = {0.0f, 0.0f, 0.0f, 0.0f};
    float aWheelRatios[MAX_WHEELS] = {m_aWheelRatios[FRONT_LEFT_WHEEL], m_aWheelRatios[REAR_LEFT_WHEEL], m_aWheelRatios[FRONT_RIGHT_WHEEL], m_aWheelRatios[REAR_RIGHT_WHEEL]};
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    int32 nLoops = 1;
    // the rhino runs the suspension three times, the second and third with its middle wheels (the rear doors' extra
    // wheel positions and collision lines 5-10, below)
    // not during a replay
    if (GetModelIndex() == MODEL_RHINO)
        nLoops = 3;

    while (nLoops > 0)
    {
        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

            // fix: the original took the corner wheel's last point for a middle wheel even if the corner one touches nothing: it's
            // from long ago or was never set, and threw the rhino away. the middle one's own, from below, stays then
            if (aWheelRatios[i] >= BILLS_EXTENSION_LIMIT)
                aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
            else if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                float fSusBias = pHandling->fSuspensionBias;
                if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                    fSusBias = 1.0f - fSusBias;

                if ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (hFlagsLocal & HF_HYDRAULICS_INSTALLED) && (hFlagsLocal & HF_NPC_NEUTRAL_HANDLING) && GetStatus() == STATUS_PHYSICS)
                    fSusBias = 0.5f;

                float fSusForce = pHandling->fSuspensionForce;
                if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && CMaths::Abs(fForwardSpeed) < 0.15f)
                {
                    if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
                        fSusForce *= LOWRIDER_HYDRAULIC_FORCE_MULT;
                    else
                        fSusForce *= HYDRAULIC_FORCE_MULT;
                }
                else if (GetModelIndex() == MODEL_VORTEX)
                {
                    fSusForce *= 1.0f + 0.25f * CMaths::Abs(((CPlane*)this)->m_fThrottleControl);
                }

                if (GetModelIndex() == MODEL_VORTEX)
                    ApplySpringCollision(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias, aWheelSpringForces[i]);
                else
                {
                    // it may turn the point's round
                    CVector vecUp = GetMatrix().GetUp();
                    CVector& vecNormal = m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT ? m_aWheelColPoints[i].GetNormal() : vecUp;
                    ApplySpringCollisionAlt(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias, vecNormal, aWheelSpringForces[i]);
                }
            }
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
            }

            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
                aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float fSusDamping = pHandling->fSuspensionDamping;
            if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && HYDRAULIC_DAMPING < fSusDamping && CMaths::Abs(fForwardSpeed) < 0.15f)
                fSusDamping = HYDRAULIC_DAMPING;

            if (aWheelRatios[i] < 0.99999f && !m_nAutomobileFlags.bIsMonsterTruck)
                ApplySpringDampening(fSusDamping, aWheelSpringForces[i], aWheelDirections[i], aWheelOffsets[i], aWheelSpeeds[i]);
        }

        nLoops--;

        if (GetModelIndex() == MODEL_RHINO && nLoops > 0)
        {
            CColModel& colModel = GetColModel();
            CCollisionData* pColData = colModel.GetCollisionData();
            float fDummy1, fDummy2;
            int nLineIndex[4] = {4, 7, 8, 11};

            if (nLoops == 2)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aWheelRatios[0], fDummy1, fDummy2, aWheelRatios[1]);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aWheelRatios[2], fDummy1, fDummy2, aWheelRatios[3]);
            }
            else if (nLoops == 1)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[0], aWheelRatios[1], fDummy2);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[2], aWheelRatios[3], fDummy2);
                nLineIndex[0] = 5;
                nLineIndex[1] = 6;
                nLineIndex[2] = 9;
                nLineIndex[3] = 10;
            }
            else
                continue;

            for (int i = 0; i < MAX_WHEELS; i++)
            {
                aWheelOffsets[i] = pColData->m_pLineArray[nLineIndex[i]].m_vecStart + CVector(0.0f, 0.0f, -aWheelRatios[i] * m_fLineLength[i]);
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
                fDummy1 = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                aWheelRatios[i] = (aWheelRatios[i] - fDummy1) / (1.0f - fDummy1);
            }
        }
    }

    float fRoll = -1111.1f;
    float fSpeedLimit = 0.02f;
    // applied each frame, so per 30 fps frame
    float fRollForce = ROLL_ONTO_WHEELS_FORCE * CTimer::GetTimeStepRatio30();
    if (GetStatus() != STATUS_PLAYER)
    {
        fSpeedLimit = 0.04f;
        fRollForce *= 2.0f;
    }

    // roll a car stuck on its side (only one side's wheels touching, nearly stopped) back onto its wheels
    if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f &&
        (m_aWheelRatios[FRONT_RIGHT_WHEEL] < 1.0f || m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f))
    {
        fRoll = 1.0f;
    }
    else if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f && m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f &&
             (m_aWheelRatios[FRONT_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f))
    {
        fRoll = -1.0f;
    }

    if (fRoll != -1111.1f)
    {
        CVector vecTempRight = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        float fDot;
        {
            const CVector& v1 = GetMatrix().GetRight();
            const CVector& v2 = vecTempRight;
            fDot = v1.x * v2.x + v1.y * v2.y + v1.z * v2.z;
        }
        if (CMaths::Abs(fDot) < 0.6f)
        {
            CVector vecRollForce = fRollForce * fRoll * m_fTurnMass * GetMatrix().GetUp();
            CVector vecRollPoint = CModelInfo::GetBoundingBox(GetModelIndex()).GetBoundBoxMax().x * GetMatrix().GetRight();
            ApplyTurnForce(vecRollForce, vecRollPoint);
            vecRollForce = fRollForce * fRoll * m_fMass * CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetForward());
            ApplyMoveForce(vecRollForce);
        }
    }
}
#pragma optimize("", off)
void CAutomobile::ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector* aWheelSpeeds, CVector* aWheelOffsets, float fAdhesiveScalar, float fDriveForce,
                                      float fFrictionForce, bool bFrontWheels)
{
    bool bDriveWheels = false;
    if (bFrontWheels && mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;
    else if (!bFrontWheels && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;

    float fTempSuspensionBias = 2.0f * pHandling->fSuspensionBias;
    if (!bFrontWheels)
        fTempSuspensionBias = 2.0f - fTempSuspensionBias;

    if (!bFrontWheels)
    {
        if (GetIsHandbrakeOn() && !(hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER))
        {
            fFrictionForce = 20000.0f;
        }
        else if (bDriveWheels && nBrakesOn)
        {
            fFrictionForce = 0.0f;
            fAdhesiveScalar = 0.0f;
            float fBurnoutRotForce = BURNOUT_STEER_MULT * m_fTurnMass * CMaths::Min(1.0f, 3000.0f / m_fTurnMass);
            // the burnout's turn is applied each frame with no time step in it; per second as at 30 fps
            fBurnoutRotForce *= CTimer::GetTimeStepRatio30();
            // the force and the point are swapped (kept as the original has them)
            ApplyTurnForce(aWheelOffsets[nWheel1], m_fSteerAngle * fBurnoutRotForce * GetMatrix().GetRight());
        }
        else if (!(hFlagsLocal & HF_NOS_INSTALLED) && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        {
            fAdhesiveScalar *= m_fTyreTemp;
        }
    }

    if (m_aWheelCounts[nWheel1] > 0.0f || m_aWheelCounts[nWheel2] > 0.0f)
    {
        float fSin = 0.0f, fCos = 1.0f;
        float fThrust, fAdhesiveLimit;
        float BRAKE_BIAS, TRACTION_BIAS;
        CVector vecForward, vecRight, vecTempStore;
        bool bSteeringWheels = false;
        tWheelState fTempWheelState;

        // a steering angle of -100 or less: these wheels don't steer (ProcessControl passes one for the fixed pair)
        if (fSteerAngle > -100.0f)
        {
            bSteeringWheels = true;
            fSin = CMaths::Sin(fSteerAngle);
            fCos = CMaths::Cos(fSteerAngle);
        }

        bool bNeutralHandling = GetStatus() != STATUS_PLAYER && (hFlagsLocal & HF_NPC_NEUTRAL_HANDLING);
        if (bFrontWheels)
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fTractionBias;
        }
        else
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fTractionBias;
        }

        if (m_aWheelCounts[nWheel1] > 0.0f)
        {
            if (bDriveWheels)
                fThrust = fDriveForce;
            else
                fThrust = 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel1].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels && GetModelIndex() != MODEL_HYDRA)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel1].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel1]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel1].GetSurfaceTypeB());
                fAdhesiveLimit *= CMaths::Min(2.0f, fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel1]) * pHandling->fSuspensionForce));

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) && g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) && g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = (tWheelState)m_aWheelState[nWheel1];

            if (Damage.GetWheelStatus(nWheel1) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels, fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel1, &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels, fThrust, fFrictionForce * BRAKE_BIAS,
                             fAdhesiveLimit * TRACTION_BIAS, nWheel1, &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel1] = WS_ROLLING;
            else
                m_aWheelState[nWheel1] = fTempWheelState;
        }

        if (m_aWheelCounts[nWheel2] > 0.0f)
        {
            if (bDriveWheels)
                fThrust = fDriveForce;
            else
                fThrust = 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel2].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel2].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel2]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel2].GetSurfaceTypeB());
                fAdhesiveLimit *= MIN(2.0f, fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel2]) * pHandling->fSuspensionForce));

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) && g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) && g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = (tWheelState)m_aWheelState[nWheel2];

            if (Damage.GetWheelStatus(nWheel2) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels, fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel2, &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels, fThrust, fFrictionForce * BRAKE_BIAS,
                             fAdhesiveLimit * TRACTION_BIAS, nWheel2, &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel2] = WS_ROLLING;
            else
                m_aWheelState[nWheel2] = fTempWheelState;
        }
    }

    // without nitro, m_fTyreTemp is the rear tyres' heat: a burnout (brakes on, drive wheels spinning) raises it up
    // to 3, and it falls back to 1 (it scales the rear drive wheels' grip, above)
    if (!bFrontWheels && !(hFlagsLocal & HF_NOS_INSTALLED))
    {
        if (nBrakesOn && bDriveWheels && (m_aWheelState[REAR_LEFT_WHEEL] == WS_SPINNING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SPINNING))
        {
            m_fTyreTemp += 0.001f * CTimer::GetTimeStep();
            if (m_fTyreTemp > 3.0f)
                m_fTyreTemp = 3.0f;
        }
        else if (m_fTyreTemp > 1.0f)
        {
            m_fTyreTemp = (m_fTyreTemp - 1.0f) * CMaths::Pow(0.995f, CTimer::GetTimeStep()) + 1.0f;
        }
    }

    if (!(pHandling->mFlags & MF_IS_HELI))
    {
        if (m_aWheelCounts[nWheel1] <= 0.0f)
        {
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    // the airborne wheel's spin steps and decay are per frame; per second as at 30 fps
                    if (m_aWheelAngularVelocity[nWheel1] < 1.0f)
                        m_aWheelAngularVelocity[nWheel1] -= 0.1f * CTimer::GetTimeStepRatio30();
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel1] > -1.0f)
                        m_aWheelAngularVelocity[nWheel1] += 0.05f * CTimer::GetTimeStepRatio30();
                }
                m_aWheelPitchAngles[nWheel1] += m_aWheelAngularVelocity[nWheel1] * CTimer::GetTimeStep();
            }
            else
            {
                m_aWheelAngularVelocity[nWheel1] *= CMaths::Pow(0.95f, CTimer::GetTimeStepRatio30());
                m_aWheelPitchAngles[nWheel1] += m_aWheelAngularVelocity[nWheel1] * CTimer::GetTimeStep();
            }
        }

        if (m_aWheelCounts[nWheel2] <= 0.0f)
        {
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    // the airborne wheel's spin steps and decay are per frame; per second as at 30 fps
                    if (m_aWheelAngularVelocity[nWheel2] < 1.0f)
                        m_aWheelAngularVelocity[nWheel2] -= 0.1f * CTimer::GetTimeStepRatio30();
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel2] > -1.0f)
                        m_aWheelAngularVelocity[nWheel2] += 0.05f * CTimer::GetTimeStepRatio30();
                }
                m_aWheelPitchAngles[nWheel2] += m_aWheelAngularVelocity[nWheel2] * CTimer::GetTimeStep();
            }
            else
            {
                m_aWheelAngularVelocity[nWheel2] *= CMaths::Pow(0.95f, CTimer::GetTimeStepRatio30());
                m_aWheelPitchAngles[nWheel2] += m_aWheelAngularVelocity[nWheel2] * CTimer::GetTimeStep();
            }
        }
    }
}
#pragma optimize("", on)

float CAutomobile::GetCarRoll()
{
    float fRoll = GetMatrix().GetRight().Magnitude2D();

    if (GetMatrix().GetUp().z < 0.0f)
        fRoll *= -1.0f;

    fRoll = CMaths::ATan2(GetMatrix().GetRight().z, fRoll);
    fRoll = RADTODEG(fRoll);

    return fRoll;
}

float CAutomobile::FindWheelWidth(bool bRear)
{
    float fWidth = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex))->GetWheelScale(!bRear) / 0.7f * 0.25f;

    if (bRear && (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (!bRear && (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (m_nModelIndex == MODEL_KART)
        fWidth *= KART_WHEEL_SKID_MULT;

    return fWidth;
}

void CAutomobile::DoHeliDustEffect(float power, float radiusMult)
{
    // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15): the dust starts at three quarters
    // of that
    if ((GetVehicleType() == VEHICLE_TYPE_HELI && m_aWheelAngularVelocity[1] > 0.15f * 0.75f) || GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        float waterlevel = -1000.0f;

        CColPoint testColPoint;
        CEntity* testEntity;
        // the col point was read unset with no ground below
        float landlevel = -1000.0f;
        bool isSand = false;
        if (CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, testColPoint, testEntity, true, false, false, false, false, false, NULL))
        {
            landlevel = testColPoint.GetPosition().z;
            isSand = g_surfaceInfos.IsSand(testColPoint.GetSurfaceTypeB());
        }

        bool isWater = false;
        if (CWaterLevel::GetWaterLevel(GetPosition().x, GetPosition().y, GetPosition().z, &waterlevel, false, NULL))
        {
            if (waterlevel > landlevel)
            {
                landlevel = waterlevel;
                isWater = true;
            }
        }

        float fRadius = 30.0f;
        if (GetModelIndex() == MODEL_RCGOBLIN || GetModelIndex() == MODEL_RCRAIDER)
            fRadius = 3.0f;

        fRadius *= radiusMult;

        float distToCamSqr = (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
        if (distToCamSqr < 50.0f * 50.0f && GetPosition().z - landlevel < fRadius)
        {
            if (m_fxSysHeliDust == NULL)
            {
                CVector offsetPos(0.0f, 0.0f, 0.0f);
                m_fxSysHeliDust = g_fxMan.CreateFxSystem("heli_dust", &offsetPos, NULL, true);
                if (m_fxSysHeliDust)
                {
                    m_fxSysHeliDust->SetLocalParticles(true);
                    m_fxSysHeliDust->Play();
                }
            }

            if (m_fxSysHeliDust)
            {
                float playTime = (fRadius - (GetPosition().z - landlevel)) / fRadius;
                playTime *= power;
                playTime = playTime * playTime;

                if (playTime > m_heliDustRatio)
                    m_heliDustRatio = MIN(m_heliDustRatio + 0.04f, playTime);
                else if (playTime < m_heliDustRatio)
                    m_heliDustRatio = MAX(m_heliDustRatio - 0.04f, playTime);

                m_fxSysHeliDust->SetConstTime(true, m_heliDustRatio);

                CVector effectPos = GetPosition();
                effectPos.z = landlevel;

                m_fxSysHeliDust->SetOffsetPos(&effectPos);

                // heli_dust's three prims: 0 dust, 1 sand, 2 spray
                if (isWater)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, true);
                }
                else if (isSand)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, true);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
                else
                {
                    m_fxSysHeliDust->EnablePrim(0, true);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
            }
        }
        else
        {
            if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }
        }
    }
    else
    {
        if (m_fxSysHeliDust)
        {
            m_fxSysHeliDust->Kill();
            m_fxSysHeliDust = NULL;
            m_heliDustRatio = 0.0f;
        }
    }
}

bool CAutomobile::IsInAir()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript)
        return true;

    if (m_nPhysicalFlags.bIsInWater || m_aWheelRatios[FRONT_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f || m_aWheelRatios[FRONT_RIGHT_WHEEL] < 1.0f ||
        m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f || (GetMoveSpeed().x == 0.0f && GetMoveSpeed().y == 0.0f && GetMoveSpeed().z == 0.0f))
        return false;

    return true;
}

float CAutomobile::GetCarPitch()
{
    float fPitch = GetMatrix().GetForward().Magnitude2D();

    if (GetMatrix().GetUp().z < 0.0f)
        fPitch *= -1.0f;

    return CMaths::ATan2(GetMatrix().GetForward().z, fPitch);
}

float CAutomobile::GetMovingCollisionOffset()
{
    if (m_nSuspensionHydraulics > 0)
    {
        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
            return CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        else if (GetModelIndex() == MODEL_PACKER)
            return PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
            return DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
            return CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics;
        else if (GetModelIndex() == MODEL_FORKLIFT)
            return FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics;
    }
    return 0.0f;
}
