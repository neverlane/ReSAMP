#include "Boat.h"

#include "../Audio/Entities/AEVehicleAudioEntity.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Events/EventGroup.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Weapons/Explosion.h"
#include "../World/Camera/Camera.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/World.h"
#include "Heli.h"
#include "Planes.h"

#include <stdio.h>
#include <string.h>

// gpWaterRaster, the water's raster
#include "../World/Water/WaterLevel.h"

// Beyond this distance from the player an abandoned or wrecked boat stops dead
static const float SECOND_LOD_DISTANCE = 150.0f;

float CBoat::MIN_WAKE_INTERVAL = 2.0f;
float CBoat::WAKE_LIFETIME = 150.0f;

CBoat* CBoat::apFrameWakeGeneratingBoats[MAX_WAKE_GENERATING_BOATS];
static uint16 KeepWaterOutIndices[6];
static rw::RWDEVICE::Im3DVertex KeepWaterOutVertices[4];

rw::Object* GetBoatAtomicObjectCB(rw::Object* pObject, void* data)
{
    if (pObject->flags & rw::Atomic::RENDER)
        *(rw::Atomic**)data = (rw::Atomic*)pObject;

    return pObject;
}

CBoat::CBoat(int nModelIndex, uint8 CreatedBy) : CVehicle(CreatedBy)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_BOAT;
    nPadNum = 0;
    m_fScan = 0.0f;
    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    pBoatHandling = mod_HandlingManager.GetBoatPointer(nHandlingIndex);

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass * 0.5f;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.1f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    fSteer = 0.0f;

    fPrevVolume = 7.0f;

    m_nBoatFlags.bBoatInWater = true;

    m_nPhysicalFlags.bForceFullWaterCheck = true;

    TimeOfLastParticle = 0;

    m_nBoatFlags.bBoatEngineInWater = true;
    m_nBoatFlags.bLockedToXY = true;
    fLockedHeading = BOAT_NO_LOCKED_HEADING;

    m_nPhysicalFlags.bIsInWater = true;
    m_BlowUpTimer = 0.0f;
    pEntityThatSetUsOnFire = NULL;

    m_nNumWakeCoords = 0;
    for (uint16 i = 0; i < NUM_BOAT_WAKE_POINTS; i++)
        m_fWakePtCounters[i] = 0.0f;

    AmmoInClip = 20;

    if (GetModelIndex() == MODEL_MARQUIS)
        BoatDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, 0);
    else
        BoatDoor.Init(PI * 0.2f, -PI * 0.2f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, 0);

    m_VehicleAudioEntity.Initialise(this);

    m_fxSysProp[0] = m_fxSysProp[1] = NULL;
}

CBoat::~CBoat()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    for (int32 i = 0; i < 2; i++)
    {
        if (m_fxSysProp[i])
        {
            m_fxSysProp[i]->Kill();
            m_fxSysProp[i] = NULL;
        }
    }

    m_VehicleAudioEntity.Terminate();
}

void CBoat::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CBoat::PreRender()
{
    CVehicle::PreRender();

    m_lightingFromCollision = 0.5f;

    CMatrix matrix;
    CVector posn;
    rw::Atomic* pRotorAtomic = NULL;
    rw::Atomic** ppAtomicData = &pRotorAtomic;

    SetComponentRotation(m_aBoatNodes[BOAT_RUDDER], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_LEFT], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_RIGHT], ROT_AXIS_Z, -m_fSteerAngle, true);

    int nPropAlpha = 255.0f * (1.0f - MIN(1.0f, 2.0f * m_fEngineSpeed / (PI / 8.0f)));
    int32 nCompStatic = BOAT_STATIC_PROP;
    int32 nCompMoving = BOAT_MOVING_PROP;
    float fRotationDirn = 1.0f;

    m_fPropellerAngle += m_fEngineSpeed * CTimer::GetTimeStep();
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    while (true)
    {
        if (m_aBoatNodes[nCompStatic])
        {
            SetComponentRotation(m_aBoatNodes[nCompStatic], ROT_AXIS_Y, 2.0f * fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            FORLIST(lnk, m_aBoatNodes[nCompStatic]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, nPropAlpha);
        }

        if (m_aBoatNodes[nCompMoving])
        {
            SetComponentRotation(m_aBoatNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            FORLIST(lnk, m_aBoatNodes[nCompMoving]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, MAX(0, 150 - nPropAlpha));
        }

        if (nCompStatic != BOAT_STATIC_PROP)
            break;

        nCompStatic = BOAT_STATIC_PROP2;
        nCompMoving = BOAT_MOVING_PROP2;
        fRotationDirn = -1.0f;
    }

    switch (GetModelIndex())
    {
        case MODEL_MARQUIS:
            if (m_aBoatNodes[BOAT_FLAP_LEFT])
            {
                matrix.Attach((&m_aBoatNodes[BOAT_FLAP_LEFT]->matrix), false);
                posn = matrix.GetTranslate();

                float orien[3] = {0.0f, 0.0f, 0.0f};
                CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
                BoatDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
                orien[BoatDoor.m_nAxis] = BoatDoor.RetDoorAngle();

                matrix.SetRotate(orien[0], orien[1], orien[2]);
                matrix.Translate(posn);
                matrix.UpdateRW();
            }
            break;
    }

    if (GetModelIndex() == MODEL_PREDATOR || GetModelIndex() == MODEL_REEFER || GetModelIndex() == MODEL_TROPIC)
    {
        if (m_aBoatNodes[BOAT_MOVING])
        {
            SetComponentRotation(m_aBoatNodes[BOAT_MOVING], ROT_AXIS_Z, m_fScan, true);
        }
        m_fScan += CTimer::GetTimeStep() * 0.02f;
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    float fVelMag = m_vecMoveSpeed.Magnitude();

    for (int32 i = 0; i < 2; i++)
    {
        rw::V3d propPos;
        rw::Matrix* pParentMat = GetRwMatrix();

        if (m_fxSysProp[i] == NULL && pParentMat)
        {
            if (m_aBoatNodes[i * 2 + BOAT_STATIC_PROP])
            {
                CVector offset(0.0f, 0.0f, 0.0f);

                propPos = m_aBoatNodes[i * 2 + BOAT_STATIC_PROP]->getLTM()->pos;

                pParentMat->pos.x = propPos.x;
                pParentMat->pos.y = propPos.y;
                pParentMat->pos.z = propPos.z;
                pParentMat->update();

                m_fxSysProp[i] = g_fxMan.CreateFxSystem("boat_prop", &offset, pParentMat, false);
                if (m_fxSysProp[i])
                {
                    m_fxSysProp[i]->Play();
                    m_fxSysProp[i]->SetLocalParticles(true);
                    m_fxSysProp[i]->CopyParentMatrix();
                }
            }
        }

        if (m_fxSysProp[i])
        {
            if (!m_nPhysicalFlags.bIsInWater)
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_PLAYING)
                    m_fxSysProp[i]->Stop();
            }
            else
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_STOPPED)
                    m_fxSysProp[i]->Play();

                propPos = m_aBoatNodes[i * 2 + BOAT_STATIC_PROP]->getLTM()->pos;

                pParentMat->pos.x = propPos.x;
                pParentMat->pos.y = propPos.y;
                pParentMat->pos.z = propPos.z;
                pParentMat->update();

                m_fxSysProp[i]->SetMatrix(pParentMat);
                m_fxSysProp[i]->SetConstTime(true, CMaths::Min(1.0f, 2.0f * fVelMag));
            }
        }
    }

    DoBoatSplashes(m_fxBuoyancyForce.Magnitude());
}

void CBoat::SetupModelNodes()
{
    for (int32 i = 0; i < MAX_BOAT_NODES; i++)
        m_aBoatNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((rw::Clump*)m_pRwObject, m_aBoatNodes);
}

void CBoat::GetComponentWorldPosition(int32 component, CVector& posn)
{
    rw::Matrix* pMatrix;
    pMatrix = m_aBoatNodes[component]->getLTM();
    posn = pMatrix->pos;
}

// the fire's offsets are 1 lower, with 1 added after
void CBoat::ProcessControl()
{
    m_VehicleAudioEntity.Service();

    PruneWakeTrail();

    ProcessDelayedExplosion();

    if (m_nPhysicalFlags.bRenderScorched)
    {
        if (m_fBuoyancyConstant > m_fMass * PHYSICAL_GRAVITY * 100.0f / 125.0f)
            // sinks by a step a frame; per second as at 30 fps
            m_fBuoyancyConstant += m_fMass * -0.001f * PHYSICAL_GRAVITY * CTimer::GetTimeStepRatio30();
    }

    UpdateClumpAlpha();

    ProcessCarAlarm();
    switch (GetStatus())
    {
        case STATUS_PLAYER:
            m_nBoatFlags.bLockedToXY = false;
            fLockedHeading = BOAT_NO_LOCKED_HEADING;

            if (pDriver)
                ProcessControlInputs(pDriver->GetPedType());

            if (GetModelIndex() == MODEL_PREDATOR)
                DoFixedMachineGuns();

            DoDriveByShootings();
            break;
        case STATUS_PHYSICS:
            m_nBoatFlags.bLockedToXY = false;
            fLockedHeading = BOAT_NO_LOCKED_HEADING;

            CDriverlessControl::Process(this);
            break;
        case STATUS_ABANDONED:
        case STATUS_WRECKED:
        {
            m_nBoatFlags.bBoatInWater = true;
            m_nBoatFlags.bBoatEngineInWater = true;
            m_nPhysicalFlags.bIsInWater = true;

            SetSteerAngle(0.0f);
            SetIsHandbrakeOn(false);
            SetBrakePedal(0.5f);
            SetGasPedal(0.0f);

            CVector vecTemp = GetPosition() - FindPlayerCentreOfWorld_NoSniperShift(0);
            if (vecTemp.Magnitude() > SECOND_LOD_DISTANCE)
            {
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                return;
            }
            break;
        }
        default:
            break;
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS)
    {
        float fDesEngineSpeed = 0.0f;
        float fRateOfChange = CPlane::PLANE_ROC_PROP_SPEED;

        if (GetModelIndex() == MODEL_SKIMMER)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED;
        else if (m_fGasPedal != 0.0f)
            fRateOfChange = CPlane::PLANE_ROC_PROP_SPEED * 5.0f;

        if (m_fGasPedal > 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED + m_fGasPedal * (CPlane::PLANE_MAX_PROP_SPEED - CPlane::PLANE_STD_PROP_SPEED);
        else if (m_fGasPedal < 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED + m_fGasPedal * (CPlane::PLANE_STD_PROP_SPEED - CPlane::PLANE_MIN_PROP_SPEED);

        m_fEngineSpeed += (fDesEngineSpeed - m_fEngineSpeed) * CTimer::GetTimeStep() * fRateOfChange;
    }
    else if (m_fEngineSpeed > 0.0f)
    {
        m_fEngineSpeed *= 0.95f;
    }

    float fImpulse = GetDamageImpulseMagnitude() * pHandling->fCollisionDamageMultiplier;
    if (fImpulse > BOAT_DAMAGE_IMPULSE_MIN && GetStatus() != STATUS_WRECKED && m_nHealth >= VEHICLE_HEALTH_ON_FIRE)
    {
        float OldHealth = m_nHealth;

        if (this == FindPlayerVehicle())
        {
            if (!m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 2.0f;
            else
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 6.0f;
        }
        else
        {
            if (!m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 4.0f;
            else
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 12.0f;
        }

        if (m_nHealth <= 0.0f && OldHealth > 0.0f)
        {
            m_nHealth = 1.0f;
            pEntityThatSetUsOnFire = GetDamageEntity();
        }
    }

    if (m_nHealth <= BOAT_DAMAGE_SMOKE_HEALTH && GetStatus() != STATUS_WRECKED)
    {
        if (ABS(GetPosition().x - TheCamera.GetPosition().x) < BOAT_DAMAGE_FX_RANGE && ABS(GetPosition().y - TheCamera.GetPosition().y) < BOAT_DAMAGE_FX_RANGE)
        {
            CVector DamagePosition;

            switch (m_nModelIndex)
            {
                case MODEL_SPEEDER:
                    DamagePosition = CVector(0.4f, -2.4f, 0.8f);
                    break;
                case MODEL_REEFER:
                    DamagePosition = CVector(2.0f, -1.0f, 0.5f);
                    break;
                default:
                    DamagePosition = CVector(-1.5f, -0.5f, 1.2f);
                    break;
            }

            DamagePosition.z += 1.0f;

            if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (m_fxSysEngFire == NULL)
                {
                    rw::Matrix* pParentMat = GetRwMatrix();
                    if (pParentMat)
                    {
                        m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &DamagePosition, pParentMat, false);

                        if (m_fxSysEngFire)
                        {
                            m_fxSysEngFire->Play();
                        }
                    }
                }

                AddRtEngineFireLight();
                m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                if (m_BlowUpTimer > BOAT_BLOW_UP_TIME)
                    BlowUpCar(pEntityThatSetUsOnFire, false);
            }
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

    bool bBoatHasHitWall = GetHasHitWall();
    bool bBoatGrounded = false;
    if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
        bBoatGrounded = true;

    CPhysical::ProcessControl();

    ProcessBoatControl(pBoatHandling, fPrevVolume, bBoatHasHitWall, bBoatGrounded);

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        if (m_fEngineSpeed > CPlane::PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05)
            FlyingControl(FLIGHTMODEL_PLANE, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD);
    }

    if (m_nBoatFlags.bLockedToXY)
    {
        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;

        if (fLockedHeading == BOAT_NO_LOCKED_HEADING)
        {
            fLockedHeading = GetHeading();
        }
        else
        {
            float fHeadingDiff = fLockedHeading - GetHeading();
            CVector vecOldPos = GetPosition();
            GetMatrix().RotateZ(fHeadingDiff);
            GetMatrix().GetTranslate().x = vecOldPos.x;
            GetMatrix().GetTranslate().y = vecOldPos.y;
            GetMatrix().GetTranslate().z = vecOldPos.z;
        }
    }
}

bool CBoat::IsComponentPresent(int32 component) const
{
    return true;
}

void CBoat::Render()
{
    CVehicle::Render();

    if (GetModelIndex() == MODEL_SKIMMER)
        return;

    KeepWaterOutIndices[0] = 0;
    KeepWaterOutIndices[1] = 2;
    KeepWaterOutIndices[2] = 1;
    KeepWaterOutIndices[3] = 1;
    KeepWaterOutIndices[4] = 2;
    KeepWaterOutIndices[5] = 3;

    KeepWaterOutVertices[0].setColor(255, 255, 255, 255);
    KeepWaterOutVertices[1].setColor(255, 255, 255, 255);
    KeepWaterOutVertices[2].setColor(255, 255, 255, 255);
    KeepWaterOutVertices[3].setColor(255, 255, 255, 255);

    switch (m_nModelIndex)
    {
        case MODEL_SPEEDER:
            KeepWaterOutVertices[0].setX(-1.15f);
            KeepWaterOutVertices[0].setY(3.61f);
            KeepWaterOutVertices[0].setZ(1.03f);
            KeepWaterOutVertices[1].setX(1.15f);
            KeepWaterOutVertices[1].setY(3.61f);
            KeepWaterOutVertices[1].setZ(1.03f);
            KeepWaterOutVertices[2].setX(-1.15f);
            KeepWaterOutVertices[2].setY(0.06f);
            KeepWaterOutVertices[2].setZ(1.03f);
            KeepWaterOutVertices[3].setX(1.15f);
            KeepWaterOutVertices[3].setY(0.06f);
            KeepWaterOutVertices[3].setZ(1.03f);
            break;
        case MODEL_REEFER:
            KeepWaterOutVertices[2].setX(-1.9f);
            KeepWaterOutVertices[2].setY(2.83f);
            KeepWaterOutVertices[2].setZ(1.0f);
            KeepWaterOutVertices[3].setX(1.9f);
            KeepWaterOutVertices[3].setY(2.83f);
            KeepWaterOutVertices[3].setZ(1.0f);
            KeepWaterOutVertices[0].setX(-1.66f);
            KeepWaterOutVertices[0].setY(-4.48f);
            KeepWaterOutVertices[0].setZ(0.83f);
            KeepWaterOutVertices[1].setX(1.66f);
            KeepWaterOutVertices[1].setY(-4.48f);
            KeepWaterOutVertices[1].setZ(0.83f);
            break;
        case MODEL_PREDATOR:
            KeepWaterOutVertices[0].setX(-1.45f);
            KeepWaterOutVertices[0].setY(1.9f);
            KeepWaterOutVertices[0].setZ(0.96f);
            KeepWaterOutVertices[1].setX(1.45f);
            KeepWaterOutVertices[1].setY(1.9f);
            KeepWaterOutVertices[1].setZ(0.96f);
            KeepWaterOutVertices[2].setX(-1.45f);
            KeepWaterOutVertices[2].setY(-3.75f);
            KeepWaterOutVertices[2].setZ(0.96f);
            KeepWaterOutVertices[3].setX(1.45f);
            KeepWaterOutVertices[3].setY(-3.75f);
            KeepWaterOutVertices[3].setZ(0.96f);
            break;
        case MODEL_DINGHY:
            KeepWaterOutVertices[0].setX(-0.797f);
            KeepWaterOutVertices[0].setY(1.641f);
            KeepWaterOutVertices[0].setZ(0.573f);
            KeepWaterOutVertices[1].setX(0.797f);
            KeepWaterOutVertices[1].setY(1.641f);
            KeepWaterOutVertices[1].setZ(0.573f);
            KeepWaterOutVertices[2].setX(-0.865f);
            KeepWaterOutVertices[2].setY(-1.444f);
            KeepWaterOutVertices[2].setZ(0.509f);
            KeepWaterOutVertices[3].setX(0.865f);
            KeepWaterOutVertices[3].setY(-1.444f);
            KeepWaterOutVertices[3].setZ(0.509f);
            break;
        case MODEL_COASTG:
            KeepWaterOutVertices[0].setX(-0.663f);
            KeepWaterOutVertices[0].setY(3.565f);
            KeepWaterOutVertices[0].setZ(0.382f);
            KeepWaterOutVertices[1].setX(0.663f);
            KeepWaterOutVertices[1].setY(3.565f);
            KeepWaterOutVertices[1].setZ(0.382f);
            KeepWaterOutVertices[2].setX(-1.087f);
            KeepWaterOutVertices[2].setY(0.831f);
            KeepWaterOutVertices[2].setZ(0.381f);
            KeepWaterOutVertices[3].setX(1.087f);
            KeepWaterOutVertices[3].setY(0.831f);
            KeepWaterOutVertices[3].setZ(0.381f);
            break;
        case MODEL_SQUALO:
            KeepWaterOutVertices[0].setX(-1.222f);
            KeepWaterOutVertices[0].setY(2.004f);
            KeepWaterOutVertices[0].setZ(1.409f);
            KeepWaterOutVertices[1].setX(1.222f);
            KeepWaterOutVertices[1].setY(2.004f);
            KeepWaterOutVertices[1].setZ(1.409f);
            KeepWaterOutVertices[2].setX(-1.24f);
            KeepWaterOutVertices[2].setY(-1.367f);
            KeepWaterOutVertices[2].setZ(0.846f);
            KeepWaterOutVertices[3].setX(1.24f);
            KeepWaterOutVertices[3].setY(-1.367f);
            KeepWaterOutVertices[3].setZ(0.846f);
            break;
        case MODEL_MARQUIS:
            KeepWaterOutVertices[0].setX(-1.246f);
            KeepWaterOutVertices[0].setY(-1.373f);
            KeepWaterOutVertices[0].setZ(0.787f);
            KeepWaterOutVertices[1].setX(1.246f);
            KeepWaterOutVertices[1].setY(-1.373f);
            KeepWaterOutVertices[1].setZ(0.787f);
            KeepWaterOutVertices[2].setX(-1.023f);
            KeepWaterOutVertices[2].setY(-5.322f);
            KeepWaterOutVertices[2].setZ(0.787f);
            KeepWaterOutVertices[3].setX(1.023f);
            KeepWaterOutVertices[3].setY(-5.322f);
            KeepWaterOutVertices[3].setZ(0.787f);
            break;
        case MODEL_TROPIC:
            KeepWaterOutVertices[0].setX(-1.886f);
            KeepWaterOutVertices[0].setY(-2.347f);
            KeepWaterOutVertices[0].setZ(0.787f);
            KeepWaterOutVertices[1].setX(1.886f);
            KeepWaterOutVertices[1].setY(-2.347f);
            KeepWaterOutVertices[1].setZ(0.787f);
            KeepWaterOutVertices[2].setX(-1.886f);
            KeepWaterOutVertices[2].setY(-4.67f);
            KeepWaterOutVertices[2].setZ(0.842f);
            KeepWaterOutVertices[3].setX(1.886f);
            KeepWaterOutVertices[3].setY(-4.67f);
            KeepWaterOutVertices[3].setZ(0.842f);
            break;
        case MODEL_LAUNCH:
            KeepWaterOutVertices[0].setX(-1.0f);
            KeepWaterOutVertices[0].setY(2.5f);
            KeepWaterOutVertices[0].setZ(0.3f);
            KeepWaterOutVertices[1].setX(1.0f);
            KeepWaterOutVertices[1].setY(2.5f);
            KeepWaterOutVertices[1].setZ(0.3f);
            KeepWaterOutVertices[2].setX(-1.0f);
            KeepWaterOutVertices[2].setY(-5.4f);
            KeepWaterOutVertices[2].setZ(0.3f);
            KeepWaterOutVertices[3].setX(1.0f);
            KeepWaterOutVertices[3].setY(-5.4f);
            KeepWaterOutVertices[3].setZ(0.3f);
            break;
        default:
            return;
    }

    KeepWaterOutVertices[0].setU(0.0f);
    KeepWaterOutVertices[0].setV(0.0f);
    KeepWaterOutVertices[1].setU(1.0f);
    KeepWaterOutVertices[1].setV(0.0f);
    KeepWaterOutVertices[2].setU(0.0f);
    KeepWaterOutVertices[2].setV(1.0f);
    KeepWaterOutVertices[3].setU(1.0f);
    KeepWaterOutVertices[3].setV(1.0f);

    rw::SetRenderStatePtr(rw::TEXTURERASTER, gpWaterRaster);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);

    rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);

    rw::Matrix TempMat;
    GetMatrix().UpdateRwMatrix(&TempMat);
    rw::im3d::Transform(KeepWaterOutVertices, 4, &TempMat, rw::im3d::VERTEXUV);
    {
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, KeepWaterOutIndices, 6);
        rw::im3d::End();
    }

    switch (m_nModelIndex)
    {
        case MODEL_COASTG:
            KeepWaterOutVertices[0].setX(-1.087f);
            KeepWaterOutVertices[0].setY(0.831f);
            KeepWaterOutVertices[0].setZ(0.381f);
            KeepWaterOutVertices[1].setX(1.087f);
            KeepWaterOutVertices[1].setY(0.831f);
            KeepWaterOutVertices[1].setZ(0.381f);
            KeepWaterOutVertices[2].setX(-1.097f);
            KeepWaterOutVertices[2].setY(-2.977f);
            KeepWaterOutVertices[2].setZ(0.381f);
            KeepWaterOutVertices[3].setX(1.097f);
            KeepWaterOutVertices[3].setY(-2.977f);
            KeepWaterOutVertices[3].setZ(0.381f);

            KeepWaterOutVertices[0].setU(0.0f);
            KeepWaterOutVertices[0].setV(0.0f);
            KeepWaterOutVertices[1].setU(1.0f);
            KeepWaterOutVertices[1].setV(0.0f);
            KeepWaterOutVertices[2].setU(0.0f);
            KeepWaterOutVertices[2].setV(1.0f);
            KeepWaterOutVertices[3].setU(1.0f);
            KeepWaterOutVertices[3].setV(1.0f);

            rw::Matrix TempMat;
            GetMatrix().UpdateRwMatrix(&TempMat);
            rw::im3d::Transform(KeepWaterOutVertices, 4, &TempMat, rw::im3d::VERTEXUV);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, KeepWaterOutIndices, 6);
                rw::im3d::End();
            }
    }

    rw::SetRenderState(rw::FOGENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
}

static const float BOAT_STEER_SMOOTH_RATE = 0.2f;
// mouse steering tuning
static const float BOAT_MOUSE_STEER_MULT = -0.0035f;
static const float BOAT_MOUSE_STEER_RETURN_LIMIT = 0.5f;
static const float BOAT_MOUSE_STEER_RETURN_RATE = 0.985f;

// steers with the mouse, as CAutomobile::ProcessControlInputs does; the steering angle goes with the square of
// fSteer, and the pad number is clamped after it is stored
void CBoat::ProcessControlInputs(uint8 CtrlNum)
{
    nPadNum = CtrlNum;
    if (CtrlNum > 3)
        nPadNum = 3;

    m_fBrakePedal += (CPad::GetPad(CtrlNum)->GetBrake() / 255.0f - m_fBrakePedal) * 0.1f;
    m_fBrakePedal = MIN(MAX(m_fBrakePedal, 0.0f), 1.0f);

    if (m_fBrakePedal < 0.05f)
    {
        m_fBrakePedal = 0.0f;
        m_fGasPedal = CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f;
    }
    else
    {
        m_fGasPedal = -0.3f * m_fBrakePedal;
    }

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 && CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0))
        {
            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * BOAT_MOUSE_STEER_MULT;

            CVehicle::m_nLastControlInput = 2;

            if (CMaths::Abs(fSteer) < BOAT_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer *= CMaths::Pow(BOAT_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) * BOAT_STEER_SMOOTH_RATE * CTimer::GetTimeStep();
            CVehicle::m_nLastControlInput = 0;
        }
    }
    else
    {
        fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) * BOAT_STEER_SMOOTH_RATE * CTimer::GetTimeStep();
        CVehicle::m_nLastControlInput = 0;
    }

    fSteer = CMaths::Max(-1.0f, CMaths::Min(1.0f, fSteer));

    float fSteerSquared = fSteer >= 0.0f ? fSteer * fSteer : -(fSteer * fSteer);
    SetSteerAngle(fSteerSquared * DEGTORAD(pHandling->fSteeringLock));
}

void CBoat::Teleport(CVector NewCoors, bool bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

void CBoat::BlowUpCar(CEntity* pCulprit, bool bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((rw::Clump*)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    m_nHealth = 0.0f;
    DelayedExplosion = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;

    ChangeLawEnforcerState(false);

    CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_BOAT, GetPosition(), 0, true, -1.0f, bInACutscene);

    if (m_aBoatNodes[BOAT_MOVING])
    {
        rw::Atomic* pCurrentAtomic = NULL;
        rw::Atomic** ppAtomicData = &pCurrentAtomic;

        FORLIST(lnk, m_aBoatNodes[BOAT_MOVING]->objectList) if (!GetBoatAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
        if (pCurrentAtomic == NULL)
            return;

        CObject* pComponent = new CObject();

        if (pComponent == NULL)
            return;

        pComponent->SetModelIndexNoCreate(MODELID_CAR_WHEEL);

        pComponent->RefModelInfo(m_nModelIndex);

        rw::Matrix* pMatrix = m_aBoatNodes[BOAT_MOVING]->getLTM();
        rw::Frame* pFrame = rw::Frame::create();

        pCurrentAtomic = pCurrentAtomic->clone();
        *(&pFrame->matrix) = *pMatrix;
        pCurrentAtomic->setFrame(pFrame);

        CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

        pComponent->AttachToRwObject((rw::Object*)pCurrentAtomic, true);
        pComponent->m_nFlags.bDontStream = true;

        pComponent->SetMass(10.0f);
        pComponent->SetTurnMass(25.0f);
        pComponent->SetAirResistance(0.99f);
        pComponent->SetElasticity(0.1f);
        // 0.008f * 10.0f / 0.75f, folded one bit lower
        pComponent->SetBuoyancyConstant(0.10666668f);

        CObject::nNoTempObjects++;
        pComponent->ObjectCreatedBy = TEMP_OBJECT;
        pComponent->SetIsStatic(false);
        pComponent->m_nObjectFlags.bIsPickUp = false;

        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000;

        pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
        if (GetMatrix().zz > 0.0f)
            pComponent->m_vecMoveSpeed.z = 0.3f;
        else
            pComponent->m_vecMoveSpeed.z = 0.0f;

        pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;
        pComponent->m_vecTurnSpeed.x = 0.5f;

        CVector vecTemp = pComponent->GetPosition() - GetPosition();
        vecTemp.Normalise();
        if (GetMatrix().zz > 0.0f)
            vecTemp += GetMatrix().GetUp();
        pComponent->GetMatrix().Translate(vecTemp);

        CWorld::Add(pComponent);

        pCurrentAtomic = NULL;
        FORLIST(lnk, m_aBoatNodes[BOAT_MOVING]->objectList) if (!GetBoatAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
        if (pCurrentAtomic)
            pCurrentAtomic->setFlags(0);
    }
}

void CBoat::PruneWakeTrail()
{
    for (uint16 i = 0; i < NUM_BOAT_WAKE_POINTS; i++)
    {
        if (m_fWakePtCounters[i] > 0.0f)
        {
            if (m_fWakePtCounters[i] > CTimer::GetTimeStep())
            {
                m_fWakePtCounters[i] -= CTimer::GetTimeStep();
            }
            else
            {
                m_fWakePtCounters[i] = 0.0f;
                m_nNumWakeCoords = i;
                return;
            }
        }
        else
        {
            m_nNumWakeCoords = i;
            return;
        }
    }
}

void CBoat::AddWakePoint(CVector pos)
{
    uint8 boatSpeed = m_vecMoveSpeed.Magnitude() * 100.0f;

    if (m_fWakePtCounters[0] <= 0.0f)
    {
        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakeBoatSpeed[0] = boatSpeed;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_nNumWakeCoords = 1;
    }
    else if ((GetPosition().x - m_vecWakeCoords[0].x) * (GetPosition().x - m_vecWakeCoords[0].x) +
                 (GetPosition().y - m_vecWakeCoords[0].y) * (GetPosition().y - m_vecWakeCoords[0].y) >
             MIN_WAKE_INTERVAL * MIN_WAKE_INTERVAL)
    {
        uint16 i;
        if (GetStatus() == STATUS_PLAYER)
            i = MIN(m_nNumWakeCoords, NUM_BOAT_WAKE_POINTS - 1);
        else
            i = MIN(m_nNumWakeCoords, BOAT_MISSION_LAST_WAKE_POINT);

        while (i > 0)
        {
            m_vecWakeCoords[i] = m_vecWakeCoords[i - 1];
            m_fWakePtCounters[i] = m_fWakePtCounters[i - 1];
            m_fWakeBoatSpeed[i] = m_fWakeBoatSpeed[i - 1];
            i--;
        }

        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_fWakeBoatSpeed[0] = boatSpeed;

        if (m_nNumWakeCoords < NUM_BOAT_WAKE_POINTS)
            m_nNumWakeCoords++;
    }
}

void CBoat::FillBoatList()
{
    int16 nBoats = 0;

    memset(apFrameWakeGeneratingBoats, 0, sizeof(apFrameWakeGeneratingBoats));

    float fBoatCamDistSqr, fBoatOffsetX, fBoatOffsetY, fBoatCamDotProd;
    float fCamX = TheCamera.GetPosition().x;
    float fCamY = TheCamera.GetPosition().y;

    float fCamForwardX = TheCamera.m_cameraMatrix.GetForward().x;
    float fCamForwardY = TheCamera.m_cameraMatrix.GetForward().y;
    float fCamForwardMag = CMaths::Sqrt(fCamForwardX * fCamForwardX + fCamForwardY * fCamForwardY);
    if (fCamForwardMag > 0.0f)
    {
        fCamForwardX /= fCamForwardMag;
        fCamForwardY /= fCamForwardMag;
    }

    CVehiclePool& VehPool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && ((CBoat*)pVehicle)->m_nNumWakeCoords > 0)
        {
            fBoatOffsetX = pVehicle->GetPosition().x - fCamX;
            fBoatOffsetY = pVehicle->GetPosition().y - fCamY;
            fBoatCamDotProd = fCamForwardX * fBoatOffsetX + fCamForwardY * fBoatOffsetY;
            if (!(fBoatCamDotProd > 100.0f) && !(fBoatCamDotProd < -15.0f) && !((fBoatCamDistSqr = fBoatOffsetX * fBoatOffsetX + fBoatOffsetY * fBoatOffsetY) > 6400.0f))
            {
                if (nBoats < MAX_WAKE_GENERATING_BOATS)
                {
                    apFrameWakeGeneratingBoats[nBoats] = (CBoat*)pVehicle;
                    nBoats++;
                }
                else
                {
                    int16 nClosestBoat = -1;
                    float fClosestBoatDistSqr = 999999.9f;
                    float fBoatDistSqr;
                    float fTestBoatOffsetX, fTestBoatOffsetY;

                    for (int16 j = 0; j < MAX_WAKE_GENERATING_BOATS; j++)
                    {
                        fTestBoatOffsetX = apFrameWakeGeneratingBoats[j]->GetPosition().x - fCamX;
                        fTestBoatOffsetY = apFrameWakeGeneratingBoats[j]->GetPosition().y - fCamY;
                        if ((fBoatDistSqr = fTestBoatOffsetX * fTestBoatOffsetX + fTestBoatOffsetY * fTestBoatOffsetY) < fClosestBoatDistSqr)
                        {
                            fClosestBoatDistSqr = fBoatDistSqr;
                            nClosestBoat = j;
                        }
                    }

                    if (nClosestBoat != -1 && (fBoatCamDistSqr < fClosestBoatDistSqr || pVehicle->GetStatus() == STATUS_PLAYER))
                        apFrameWakeGeneratingBoats[nClosestBoat] = (CBoat*)pVehicle;
                }
            }
        }
    }
}
