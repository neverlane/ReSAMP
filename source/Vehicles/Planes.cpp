#include "Planes.h"

#include "../Collision/ColBox.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/Maths/Quaternion.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Weapons/Explosion.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/FxManager.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/FxUtils.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Scene/VisibilityPlugins.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "Heli.h"

#include <new>

static const float PLANE_RETRACT_GEAR_RATE = 0.02f;            // m_fLGearAngle's change per time step
static const float PLANE_MOUSE_CONTROL_MULT = 0.0015f;
static const float PLANE_MOUSE_CONTROL_RETURN_LIMIT = 0.15f;
static const float PLANE_MOUSE_CONTROL_RETURN_RATE = 0.99f;
// the control surfaces' full deflections, in degrees
static const float PLANE_RUDDER_ANGLE = 40.0f;
static const float PLANE_ELEVATOR_ANGLE = 25.0f;
static const float PLANE_AILERON_ANGLE = -30.0f;
static const float PLANE_FLAPS_LENGTH_MULT = 0.5f;
static const float PLANE_FLAPS_ANGLE_MULT = 0.3f;
static const float PLANE_FLAPS_MOVE_FLAP_DIST = 0.03f;
static const float MUSTANG_UNDERCARRIGE_ANGLE = 85.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE = -90.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE_F1 = -80.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE_F2 = 130.0f * PI / 180.0f;
static const float ANDROM_UNDERCARRIGE_ANGLE = 130.0f * PI / 180.0f;
static const float NEVADA_UNDERCARRIGE_ANGLE = 75.0f * PI / 180.0f;

CPlane::CPlane(int nModelIndex, uint8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, true)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_PLANE;

    m_fYawControl = 0.0f;
    m_fPitchControl = 0.0f;
    m_fRollControl = 0.0f;
    m_fThrottleControl = 0.0f;

    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;
    m_fLGearAngle = 0.0f;
    m_nStallCounter = 0;

    if (GetModelIndex() != MODEL_VORTEX)
        m_nPhysicalFlags.bFlyer = true;

    m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
    m_nVehicleFlags.bIsBig = true;

    if (nModelIndex == MODEL_HYDRA || nModelIndex == MODEL_RUSTLER || nModelIndex == MODEL_CROPDUST)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
    }
    else if (nModelIndex == MODEL_SHAMAL)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.75f, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        rw::Object* pRwObject;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        pRwObject->flags = 0;
    }
    else if (nModelIndex == MODEL_NEVADA)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else if (nModelIndex == MODEL_VORTEX)
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(21, 1, -0.25f);
    }
    else if (nModelIndex == MODEL_STUNT)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        rw::Object* pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]);
        pRwObject->flags = 0;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]);
        pRwObject->flags = 0;
    }

    for (int i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn1, posn2;
        pModelInfo->GetWheelPosn(i, posn1, false);
        pModelInfo->GetWheelPosn(i, posn2, true);
        m_aWheelSuspensionHeights[i] = m_aWheelSuspensionHeights[i] - posn1.z + posn2.z;
    }

    m_nDamageControlWaveCounter = 0;
    m_GunflashFxPtrs = NULL;
    m_FiringRateMultiplier = 16;
    m_FireMissilePressedTime = 0;
    m_pLastMissileTarget = NULL;

    for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
        m_fxSysNozzle[i] = NULL;
    m_fxSysFire = NULL;

    if (GetModelIndex() == MODEL_HYDRA)
        m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;

    m_fxActive = false;
}

CPlane::~CPlane()
{
    if (m_GunflashFxPtrs)
    {
        for (int i = 0; i < GetPlaneNumGuns(); i++)
        {
            if (m_GunflashFxPtrs[i])
            {
                m_GunflashFxPtrs[i]->Kill();
                g_fxMan.DestroyFxSystem(m_GunflashFxPtrs[i]);
            }
        }

        delete[] m_GunflashFxPtrs;
        m_GunflashFxPtrs = NULL;
    }

    for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
    {
        if (m_fxSysNozzle[i])
        {
            m_fxSysNozzle[i]->Kill();
            m_fxSysNozzle[i] = NULL;
        }
    }

    if (m_fxSysFire)
    {
        m_fxSysFire->Kill();
        m_fxSysFire = NULL;
    }

    m_VehicleAudioEntity.Terminate();
}

void CPlane::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_CROPDUST || GetModelIndex() == MODEL_STUNT))
    {
        CPad* pPad = GetDriverPad();

        if (pPad->ShockButtonRJustDown())
            m_fxActive = !m_fxActive;
    }

    if (m_fxActive)
    {
        if (!m_nVehicleFlags.bEngineOn || m_nVehicleFlags.bIsDrowning || pDriver == NULL)
            m_fxActive = false;
    }

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        for (int i = 0; i < MAX_WHEELS; i++)
            Damage.SetWheelStatus(i, DT_WHEEL_MISSING);
    }

    CAutomobile::ProcessControl();

    if (m_nStallCounter > 0)
    {
        m_VehicleAudioEntity.m_nStallCounter = m_nStallCounter;
        m_nStallCounter = 0;
    }
    else
        m_VehicleAudioEntity.m_nStallCounter = m_nStallCounter;

    ProcessWeapons();

    if (GetModelIndex() == MODEL_VORTEX)
    {
        for (int i = 0; i < MAX_WHEELS; i++)
            m_aWheelState[i] = WS_ROLLING;
    }

    if (m_fxSysFire)
    {
        m_fireTime -= CTimer::GetTimeElapsedInMilliseconds();

        rw::Matrix fireMat;
        m_fxSysFire->GetCompositeMatrix(&fireMat);
        rw::V3d* pFirePos = &fireMat.pos;

        CVector vel = -m_vecMoveSpeed * 5.0f;

        FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, 0.1f);
        // on 30 Hz ticks, see FxWheelEmitTimeStep, as the smoke below
        if (CTimer::GetTicks30())
        {
            g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.05f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }

        if (m_fireTime <= 0 || m_nVehicleFlags.bIsDrowning)
        {
            m_fxSysFire->Kill();
            m_fxSysFire = NULL;
        }
    }
}

static const float HARRIER_NOZZLE_ROTATERATE = 25.0f;
// nothing reads it
CVector vecRCBaronGunPos(0.0f, 0.45f, 0.0f);

void CPlane::ProcessControlInputs(CPad* pPad)
{
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseFlying && !HasRemoteDriver())
    {
        if (pPad->GetAmountMouseMoved().x != 0.0f || pPad->GetAmountMouseMoved().y != 0.0f ||
            ((CMaths::Abs(m_fRollControl) > 0.0f || CMaths::Abs(m_fPitchControl) > 0.0f) && CVehicle::m_nLastControlInput == 2 && pPad->GetSteeringLeftRight() == 0 &&
             pPad->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!pPad->NewState.m_bVehicleMouseLook)
            {
                m_fRollControl += pPad->GetAmountMouseMoved().x * PLANE_MOUSE_CONTROL_MULT;
                m_fPitchControl += pPad->GetAmountMouseMoved().y * PLANE_MOUSE_CONTROL_MULT;
            }

            if (CMaths::Abs(m_fRollControl) < PLANE_MOUSE_CONTROL_RETURN_LIMIT)
                m_fRollControl *= CMaths::Pow(PLANE_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_fPitchControl) < PLANE_MOUSE_CONTROL_RETURN_LIMIT)
                m_fPitchControl *= CMaths::Pow(PLANE_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (pPad->GetSteeringLeftRight() != 0 || pPad->GetSteeringUpDown() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            m_fRollControl += CTimer::GetTimeStep() * (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fRollControl) * 0.2f;
            m_fPitchControl += CTimer::GetTimeStep() * (pPad->GetSteeringUpDown() / PAD_STICK_RANGE - m_fPitchControl) * 0.2f;
        }
    }
    else
    {
        if (!HasRemoteDriver())
            CVehicle::m_nLastControlInput = 0;
        m_fRollControl += CTimer::GetTimeStep() * (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fRollControl) * 0.2f;
        m_fPitchControl += CTimer::GetTimeStep() * (pPad->GetSteeringUpDown() / PAD_STICK_RANGE - m_fPitchControl) * 0.2f;
    }

    m_fRollControl = MIN(MAX(m_fRollControl, -1.0f), 1.0f);
    m_fPitchControl = MIN(MAX(m_fPitchControl, -1.0f), 1.0f);

    if (GetModelIndex() == MODEL_VORTEX)
    {
        m_fYawControl += CTimer::GetTimeStep() * (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fYawControl) * 0.2f;
        m_fYawControl = MIN(MAX(m_fYawControl, -1.0f), 1.0f);
    }
    else
    {
        float fYawControl = pPad->GetLookRight();
        if (pPad->GetLookLeft())
            fYawControl = -1.0f;
        m_fYawControl += (fYawControl - m_fYawControl) * CTimer::GetTimeStep() * 0.2f;
        m_fYawControl = MIN(MAX(m_fYawControl, -1.0f), 1.0f);
    }

    SetSteerAngle(m_fYawControl * -DEGTORAD(pHandling->fSteeringLock) * MAX(0.1f, 1.0f - fSpeed));

    if (GetModelIndex() == MODEL_VORTEX && pPad->GetHandBrake())
    {
        SetSteerAngle(GetSteerAngle() * 1.5f);
        m_fYawControl *= 1.5f;
    }

    m_fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;

    if (pPad->ShockButtonRJustDown() && m_aWheelRatios[0] == 1.0f && m_aWheelRatios[1] == 1.0f && m_aWheelRatios[2] == 1.0f && m_aWheelRatios[3] == 1.0f &&
        pFlyingHandling->fGearUpResMult < 1.0f && GetModelIndex() != MODEL_RCBARON)
    {
        if (m_fLGearAngle == 0.0f)
        {
            m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;

            Damage.m_Wheel[0] = DT_WHEEL_MISSING;
            Damage.m_Wheel[1] = DT_WHEEL_MISSING;
            Damage.m_Wheel[2] = DT_WHEEL_MISSING;
            Damage.m_Wheel[3] = DT_WHEEL_MISSING;
        }
        else if (m_fLGearAngle == 1.0f)
        {
            m_fLGearAngle = -1.0f + CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        }
        else
        {
            m_fLGearAngle *= -1.0f;
        }
    }
    else if (m_fLGearAngle < 0.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 0.0f)
            SetGearDown();
    }
    else if (m_fLGearAngle > 0.0f && m_fLGearAngle < 1.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 1.0f)
            SetGearUp();
    }

    if (GetModelIndex() == MODEL_HYDRA && CMaths::Abs(pPad->GetCarGunUpDown()) > 10.0f)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        m_nSuspensionHydraulics = MAX(0, m_nSuspensionHydraulics + TakeMovingStep(pPad->GetCarGunUpDown() * HARRIER_NOZZLE_ROTATERATE / PAD_STICK_RANGE));

        if (m_nSuspensionHydraulics > HARRIER_NOZZLE_ROTATE_LIMIT)
            m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;
    }

    SetIsHandbrakeOn(false);

    SetGasPedal(0.0f);

    if (fSpeed > 0.0f && pPad->GetBrake())
    {
        if (fSpeed > 0.35f)
            SetBrakePedal(pPad->GetBrake() * 0.5f / 255.0f);
        else
            SetBrakePedal(pPad->GetBrake() / 255.0f);
    }
    else if (m_vecMoveSpeed.Magnitude() < 0.1f && pPad->GetBrake() < 10 && pPad->GetAccelerate() < 10)
    {
        SetBrakePedal(0.5f);
    }
    else
    {
        SetBrakePedal(0.0f);
    }

    if (pPad->DisablePlayerControls)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
    }
}

static const float PLANE_DAMAGE_WAVE_COUNTER_VAR = 0.75f;

// a damaged part takes a share off its control every frame and the stick's easing (0.2 a step) brings it back, so the
// control settles where the two meet. per frame that was ever lower the shorter the frames: this is the share a part
// takes for it to settle where it does at 30 fps. nFirst to nLast are the control's parts, each takes its share
static float GetDamagedControlMult(CPlane* pPlane, int nFirst, int nLast)
{
    float fKept = 1.0f;
    int nDamaged = 0;
    for (int nComp = nFirst; nComp <= nLast; nComp++)
    {
        int nDamageLevel = pPlane->Damage.GetAeroplaneCompStatus(nComp);
        if (pPlane->m_aCarNodes[nComp] && nDamageLevel > 0)
        {
            fKept *= 1.0f - 0.2f * nDamageLevel;
            nDamaged++;
        }
    }
    if (nDamaged == 0)
        return 1.0f;

    const float fEase30 = 0.2f * TIMER_STEP_AT_30FPS;
    const float fEase = MIN(0.2f * CTimer::GetTimeStep(), 1.0f);
    if (fEase < fEase30)
    {
        float fSettled = fKept * fEase30 / (1.0f - fKept * (1.0f - fEase30));
        fKept = fSettled / (fEase + fSettled * (1.0f - fEase));
    }
    return CMaths::Pow(fKept, 1.0f / nDamaged);
}

void CPlane::ProcessFlyingCarStuff()
{
    if (CTimer::GetTimeStep() <= 0.0f)
        return;

    CVector vecSmokePosn;
    m_nDamageControlWaveCounter +=
        (uint32)(CTimer::GetTimeElapsedInMilliseconds() * CGeneral::GetRandomNumberInRange(1.0f - PLANE_DAMAGE_WAVE_COUNTER_VAR, 1.0 + PLANE_DAMAGE_WAVE_COUNTER_VAR) + 0.5f);
    float fDamageControlSpeed = MIN(1.0f, m_vecMoveSpeed.Magnitude() * 3.0f);

    float fApplyYawControl = m_fYawControl;
    float fApplyPitchControl = m_fPitchControl;
    float fApplyRollControl = m_fRollControl;

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() == STATUS_PLAYER)
    {
        Damage.SetAeroplaneCompStatus(PLANE_STATIC_PROP, DT_PLANE_MISSING);
        Damage.SetAeroplaneCompStatus(PLANE_MOVING_PROP, DT_PLANE_MISSING);

        fApplyYawControl += 0.5f;
        if (CMaths::Abs(GetRoll()) < 3.0f * PI / 4.0f)
            fApplyRollControl += 0.75f;
        if (CMaths::Abs(GetRoll()) > PI / 2.0f)
            fApplyPitchControl += 0.5f;
    }

    if (GetModelIndex() != MODEL_RCBARON)
    {
        for (int nComp = PLANE_STATIC_PROP; nComp < MAX_PLANE_NODES; nComp++)
        {
            float fDamageRatio = 0.0f;
            int nDamageLevel = Damage.GetAeroplaneCompStatus(nComp);

            if (m_aCarNodes[nComp] && nDamageLevel > 0)
            {
                int nBounceIndex = -1;
                for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
                {
                    if (BouncingPanels[i].m_nComponentIndex == nComp)
                    {
                        nBounceIndex = i;
                        break;
                    }
                }

                switch (nComp)
                {
                    case PLANE_STATIC_PROP:
                    case PLANE_MOVING_PROP:
                    case PLANE_STATIC_PROP2:
                    case PLANE_MOVING_PROP2:
                    {
                        static const float PLANE_THROTTLE_DAMAGE_MULT = 0.2f;
                        static const float PLANE_THROTTLE_DAMAGE_VAR = 0.8f;
                        static const uint32 PLANE_THROTTLE_WAVE_PERIOD = 2500;

                        if (m_fThrottleControl > 0.0f)
                        {
                            m_fThrottleControl += PLANE_THROTTLE_DAMAGE_MULT * nDamageLevel * nDamageLevel * TIMER_STEP_AT_30FPS *
                                                  CGeneral::GetRandomNumberInRange(1.0f - PLANE_THROTTLE_DAMAGE_VAR, 1.0f + PLANE_THROTTLE_DAMAGE_VAR) *
                                                  (CMaths::Sin(m_nDamageControlWaveCounter * TWOPI / PLANE_THROTTLE_WAVE_PERIOD) - 1.0f);
                        }

                        fDamageRatio = 0.5f * nDamageLevel;
                        break;
                    }
                    case PLANE_RUDDER:
                    {
                        static const float PLANE_YAW_DAMAGE_VAR = 0.05f;
                        static const float PLANE_YAW_DAMAGE_BOUNCEVAR = 0.002f;
                        static const float PLANE_YAW_DAMAGE_BOUNCEMULT = 10.0f;

                        m_fYawControl *= GetDamagedControlMult(this, PLANE_RUDDER, PLANE_RUDDER);
                        m_fYawControl += nDamageLevel * nDamageLevel * fDamageControlSpeed * CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_VAR, PLANE_YAW_DAMAGE_VAR) *
                                         CTimer::GetTimeStep();
                        fApplyYawControl = m_fYawControl;

                        if (nBounceIndex >= 0)
                        {
                            BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                                                                   CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_BOUNCEVAR, PLANE_YAW_DAMAGE_BOUNCEVAR) *
                                                                                   CTimer::GetTimeStep();

                            if (nComp == PLANE_AILERON_L)
                                fApplyYawControl += PLANE_YAW_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                            else
                                fApplyYawControl -= PLANE_YAW_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        }

                        fDamageRatio = 0.2f * nDamageLevel;
                        break;
                    }
                    case PLANE_ELEVATOR_L:
                    case PLANE_ELEVATOR_R:
                    {
                        static const float PLANE_PITCH_DAMAGE_VAR = 0.05f;
                        static const float PLANE_PITCH_DAMAGE_BOUNCEVAR = 0.002f;
                        static const float PLANE_PITCH_DAMAGE_BOUNCEMULT = 10.0f;

                        m_fPitchControl *= GetDamagedControlMult(this, PLANE_ELEVATOR_L, PLANE_ELEVATOR_R);
                        m_fPitchControl += nDamageLevel * nDamageLevel * fDamageControlSpeed * CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_VAR, PLANE_PITCH_DAMAGE_VAR) *
                                           CTimer::GetTimeStep();
                        fApplyPitchControl = m_fPitchControl;

                        if (nBounceIndex >= 0)
                        {
                            BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                                                                   CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_BOUNCEVAR, PLANE_PITCH_DAMAGE_BOUNCEVAR) *
                                                                                   CTimer::GetTimeStep();

                            if (nComp == PLANE_AILERON_L)
                                fApplyPitchControl += PLANE_PITCH_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                            else
                                fApplyPitchControl -= PLANE_PITCH_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        }

                        fDamageRatio = 0.15f * nDamageLevel;
                        break;
                    }
                    case PLANE_AILERON_L:
                    case PLANE_AILERON_R:
                    {
                        static const float PLANE_ROLL_DAMAGE_VAR = 0.05f;
                        static const float PLANE_ROLL_DAMAGE_BOUNCEVAR = 0.002f;
                        static const float PLANE_ROLL_DAMAGE_BOUNCEMULT = 10.0f;

                        m_fRollControl *= GetDamagedControlMult(this, PLANE_AILERON_L, PLANE_AILERON_R);
                        m_fRollControl += nDamageLevel * nDamageLevel * fDamageControlSpeed * CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_VAR, PLANE_ROLL_DAMAGE_VAR) *
                                          CTimer::GetTimeStep();
                        fApplyRollControl = m_fRollControl;

                        if (nBounceIndex >= 0)
                        {
                            BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                                                                   CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_BOUNCEVAR, PLANE_ROLL_DAMAGE_BOUNCEVAR) *
                                                                                   CTimer::GetTimeStep();

                            if (nComp == PLANE_AILERON_L)
                                fApplyRollControl += PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                            else
                                fApplyRollControl -= PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        }

                        fDamageRatio = 0.25f * nDamageLevel;
                        break;
                    }
                }
            }

            if (fDamageRatio > 0.0f && CTimer::GetTicks30() && !m_nVehicleFlags.bIsDrowning && (fDamageControlSpeed > 0.3f || (CGeneral::GetRandomNumber() & 7) == 0))
            {
                CVector camToVeh = GetPosition() - TheCamera.GetPosition();
                float distToVehSqr = camToVeh.MagnitudeSqr();

                if ((distToVehSqr < 6400.0f || GetStatus() == STATUS_PLAYER) && m_aCarNodes[nComp])
                {
                    vecSmokePosn = CVector(m_aCarNodes[nComp]->matrix.pos);
                    vecSmokePosn = GetMatrix() * vecSmokePosn;

                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, fDamageRatio);
                    rw::V3d velAdd = 0.25f * m_vecMoveSpeed * 50.0f;
                    velAdd.x *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.y *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.z *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    fxMults.m_life = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    vecSmokePosn.x += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.y += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.z += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    g_fx.m_fxSysSmokeHuge->AddParticle(&vecSmokePosn, &velAdd, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                }
            }
        }
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS)
    {
        float fDesEngineSpeed = PLANE_STD_PROP_SPEED;
        if (m_fThrottleControl > 0.0f)
            fDesEngineSpeed = PLANE_STD_PROP_SPEED + m_fThrottleControl * (PLANE_MAX_PROP_SPEED - PLANE_STD_PROP_SPEED);
        else if (m_fThrottleControl < 0.0f)
            fDesEngineSpeed = PLANE_STD_PROP_SPEED + m_fThrottleControl * (PLANE_STD_PROP_SPEED - PLANE_MIN_PROP_SPEED);

        if (GetStatus() == STATUS_PLAYER)
        {
            eFlightModel nType = m_nModelIndex == MODEL_RCBARON ? FLIGHTMODEL_RCPLANE : FLIGHTMODEL_PLANE;
            if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            {
                fDesEngineSpeed *= CMaths::Max(0.0f, HeightAboveCeiling(GetPosition().z, nType) / 50.0f);
                m_fThrottleControl = CMaths::Max(-1.0f, m_fThrottleControl - HeightAboveCeiling(GetPosition().z, nType) / 25.0f);
            }
        }

        m_fEngineSpeed += (fDesEngineSpeed - m_fEngineSpeed) * PLANE_ROC_PROP_SPEED * CTimer::GetTimeStep();

        if (m_nVehicleFlags.bIsDrowning)
        {
            m_fEngineSpeed = 0.0f;
            m_fThrottleControl = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }

        if (m_nModelIndex == MODEL_RCBARON)
        {
            if (!m_nVehicleFlags.bIsDrowning && m_nVehicleFlags.bEngineOn)
                FlyingControl(FLIGHTMODEL_RCPLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl, m_fThrottleControl);
        }
        else if (m_nVehicleFlags.bEngineOn && (m_fEngineSpeed > PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05))
        {
            if (GetModelIndex() == MODEL_HYDRA && GetStatus() == STATUS_PLAYER && m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
            {
                tFlyingHandlingData* pPlaneHandling = pFlyingHandling;
                CVehicleModelInfo* pHeliModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(MODEL_HUNTER);
                pFlyingHandling = mod_HandlingManager.GetFlyingPointer(pHeliModelInfo->m_handlingId);

                static const float HARRIER_HOVER_THRUST_MULT = 0.25f;
                if (m_fThrottleControl > 0.0 || !(nNoOfContactWheels >= 4 || m_nPhysicalFlags.bForceFullWaterCheck))
                    FlyingControl(FLIGHTMODEL_HELI, fApplyYawControl, fApplyPitchControl, -fApplyRollControl, HARRIER_HOVER_THRUST_MULT * m_fThrottleControl);

                pFlyingHandling = pPlaneHandling;
            }
            else
                FlyingControl(FLIGHTMODEL_PLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl, m_fThrottleControl);
        }
    }
    else
    {
        if (m_fEngineSpeed > 0.001f * CTimer::GetTimeStep())
        {
            if (m_fEngineSpeed > PLANE_STD_PROP_SPEED)
                m_fEngineSpeed -= 0.003f * CTimer::GetTimeStep();
            else
                m_fEngineSpeed -= 0.001f * CTimer::GetTimeStep();

            m_nNoOfStaticFrames = 0;
        }
        else
        {
            m_fEngineSpeed = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }
    }
}

static const float PLANE_DAMAGE_THRESHHOLD = 500.0f;
static const float PLANE_DAMAGE_SCALE_MASS = 10000.0f;
static const float PLANE_DAMAGE_DESTROY_THRESHHOLD = 5000.0f;

void CPlane::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal, eWeaponType weaponType)
{
    bool bExplosion = false;
    float fAffectHealthMult = 0.333f;
    float fDamageThreshhold = PLANE_DAMAGE_THRESHHOLD;
    float fDestroyThreshhold = PLANE_DAMAGE_DESTROY_THRESHHOLD;

    if (GetModelIndex() == MODEL_VORTEX)
    {
        CAutomobile::VehicleDamage(fImpulse, nPieceType, pDamageEntity, pVecDamagePos, pVecDamageNormal, weaponType);
        return;
    }

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer && GetDamageEntity() != FindPlayerPed() && GetDamageEntity() != FindPlayerVehicle())
        return;

    if (!fImpulse)
    {
        fImpulse = GetDamageImpulseMagnitude();
        fAffectHealthMult = 1.0f;
        fDamageThreshhold *= CMaths::Max(1.0f, m_fMass / PLANE_DAMAGE_SCALE_MASS);
        fDestroyThreshhold *= m_fMass / PLANE_DAMAGE_SCALE_MASS;

        pDamageEntity = GetDamageEntity();
        pVecDamagePos = &m_vecDamagePos;

        if (fImpulse <= 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (pDamageEntity && pDamageEntity->GetIsTypePed())
            return;
    }
    else
    {
        bool bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;

        if (weaponType != WEAPONTYPE_ROCKET && weaponType != WEAPONTYPE_ROCKET_HS && weaponType != WEAPONTYPE_FREEFALL_BOMB && weaponType != WEAPONTYPE_EXPLOSION)
            return;

        bExplosion = true;
        fImpulse = 0.0f;
    }

    float fOldHealth = m_nHealth;
    float fHealthImpulse = fImpulse * pHandling->fCollisionDamageMultiplier;

    if (this == FindPlayerVehicle())
    {
        if (!m_nVehicleFlags.bTakeLessDamage)
            m_nHealth -= fHealthImpulse / 2.0f;
        else
            m_nHealth -= fHealthImpulse / 6.0f;
    }
    else if (!m_nVehicleFlags.bTakeLessDamage)
    {
        if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle())
            m_nHealth -= fHealthImpulse / 1.5f;
        else
            m_nHealth -= fHealthImpulse / 4.0f;
    }
    else
    {
        m_nHealth -= fHealthImpulse / 12.0f;
    }

    if (m_nHealth <= 0.0f && fOldHealth > 0.0f)
        m_nHealth = 1.0f;

    if (fImpulse > fDestroyThreshhold || (m_nHealth <= 1.0f && fOldHealth > 0.0f))
    {
        BlowUpCar(this, false);
        return;
    }

    if ((fImpulse > fDamageThreshhold || bExplosion) && GetStatus() != STATUS_WRECKED && m_fMass > 1000.0f)
    {
        CVector vecDamageLocal = *pVecDamagePos - GetPosition();
        vecDamageLocal = Multiply3x3(vecDamageLocal, GetMatrix());
        CVector vecComponentPos;
        float fComponentDist;
        float fClosestDist = 1000.0f;
        int nClosestComponent = -1;
        for (int i = PLANE_STATIC_PROP; i < MAX_PLANE_NODES; i++)
        {
            if (m_aCarNodes[i])
            {
                vecComponentPos = CVector(m_aCarNodes[i]->matrix.pos);
                fComponentDist = (vecComponentPos - vecDamageLocal).MagnitudeSqr();
                if (fComponentDist < fClosestDist * fClosestDist)
                {
                    fClosestDist = CMaths::Sqrt(fComponentDist);
                    nClosestComponent = i;
                }
            }
        }

        if (nClosestComponent > -1)
        {
            if (nClosestComponent == PLANE_RUDDER && CGeneral::GetRandomNumber() & 1)
            {
                if (m_aCarNodes[PLANE_ELEVATOR_L] && CGeneral::GetRandomNumber() & 1)
                    nClosestComponent = PLANE_ELEVATOR_L;
                else if (m_aCarNodes[PLANE_ELEVATOR_R])
                    nClosestComponent = PLANE_ELEVATOR_R;
            }

            if (Damage.ProgressAeroplaneDamage(nClosestComponent))
            {
                if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_BASHED && nClosestComponent >= PLANE_RUDDER && nClosestComponent <= PLANE_GEAR_R)
                {
                    // the original walks four panels: the fourth reads past BouncingPanels into ChassisDoor
                    for (int i = 0; i <= 3; i++)
                    {
                        if (BouncingPanels[i].GetCompIndex() == -1)
                        {
                            BouncingPanels[i].SetPanel(nClosestComponent, 0, -0.02f);
                            break;
                        }
                        else if (BouncingPanels[i].GetCompIndex() == nClosestComponent)
                        {
                            break;
                        }
                    }
                }
                else if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_MISSING)
                {
                    SetComponentVisibility(m_aCarNodes[nClosestComponent], VEHICLE_ATOMIC_DAMAGED);
                }
            }

            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);

            vecComponentPos = CVector(m_aCarNodes[nClosestComponent]->matrix.pos);

            if (m_fxSysFire)
            {
                m_fxSysFire->Kill();
                m_fxSysFire = NULL;
            }

            rw::Matrix* pParentMat = GetRwMatrix();
            if (pParentMat)
            {
                m_fxSysFire = g_fxMan.CreateFxSystem("fire_med", &vecComponentPos, pParentMat, false);

                if (m_fxSysFire)
                {
                    m_fxSysFire->Play();
                    rw::V3d velAdd = -m_vecMoveSpeed * 5.0f;
                    m_fxSysFire->SetVelAdd(&velAdd);
                    m_fxSysFire->SetLocalParticles(true);
                    m_fireTime = CGeneral::GetRandomNumberInRange(PLANE_FIRE_MIN_TIME, PLANE_FIRE_MAX_TIME);
                }
            }
        }
    }
}

// ray traced lights: the Harrier's nozzles' flames, a light each side between its two nozzles, how far down the jet,
// its range and colour at full thrust, and how much of it idling
static const CVector RT_HARRIER_NOZZLE_CENTRE[2] = {CVector(-0.06f, -0.45f, 0.05f), CVector(-0.06f, -0.45f, 0.07f)};
static const float RT_HARRIER_LIGHT_BACK = 1.5f;
static const float RT_HARRIER_LIGHT_RANGE = 22.0f;
static const float RT_HARRIER_LIGHT_COLOUR[3] = {2.8f, 1.8f, 0.87f};
static const float RT_HARRIER_LIGHT_IDLE = 0.3f;

static const float PLANE_PROP_BLUR_SPEED = 0.31f;

void CPlane::PreRender()
{
    CQuaternion quat;
    CMatrix matrix;
    CVector posn;
    CVector vecDirn;
    CVector vecDamageSkewDirn;
    CVector vecDamageSkewPos;
    float fAngle;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel& colModel = GetColModel();

    CVehicle::PreRender();

    if (GetModelIndex() == MODEL_VORTEX)
        DoHoverSuspensionRatios();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            float wheelRatio = m_aWheelRatios[i];
            ratio = (wheelRatio - ratio) / (1.0f - ratio);

            pModelInfo->GetWheelPosn(i, posn, true);
            float fHeight = posn.z + pHandling->fSuspensionUpperLimit;

            if (ratio > 0.0f)
                fHeight -= ratio * m_fSuspensionLength[i];

            if (fHeight > m_aWheelSuspensionHeights[i] || (m_nPhysicalFlags.bUsingSpecialColModel && (hFlagsLocal & HF_HYDRAULICS_INSTALLED)))
                m_aWheelSuspensionHeights[i] = fHeight;
            else
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;

            if (GetModelIndex() == MODEL_ANDROM)
            {
                if (m_aWheelRatios[i] < 1.0f)
                {
                    float fGroundNormalFwd = DotProduct(m_aWheelColPoints[i].GetNormal(), GetMatrix().GetForward());
                    float fPitch = CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
                    m_aWheelPitchAngles[i] = -fPitch;
                }
                else
                    m_aWheelPitchAngles[i] *= 0.95f;
            }
        }
    }

    int nWheelOptions = 1;
    UpdateWheelMatrix(CAR_WHEEL_RR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_RF, nWheelOptions);
    if (GetModelIndex() == MODEL_HYDRA)
        nWheelOptions = 3;
    UpdateWheelMatrix(CAR_WHEEL_LF, nWheelOptions);

    float fPropStep = m_fEngineSpeed * CTimer::GetTimeStep();
    m_fPropellerAngle += fPropStep;
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    if (GetStatus() <= STATUS_PHYSICS)
    {
        if (m_aCarNodes[PLANE_RUDDER])
        {
            matrix.Attach((&m_aCarNodes[PLANE_RUDDER]->matrix), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.z = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            quat.Set((rw::V3d*)&vecDirn, m_fYawControl * (PLANE_RUDDER_ANGLE * PI / 180.0f));
            quat.Get(matrix.GetRwMatrix());

            if (GetModelIndex() == MODEL_VORTEX && m_aCarNodes[PLANE_MISC_B])
            {
                matrix.Attach((&m_aCarNodes[PLANE_MISC_B]->matrix), false);
                matrix.UpdateRW();
                quat.Get(matrix.GetRwMatrix());
            }
        }

        if (m_aCarNodes[PLANE_AILERON_R])
        {
            float fExtendFlapsMult = 1.0f;
            float fExtendFlapAngle = 0.0f;
            float fGearDownLiftMult = pFlyingHandling->fGearDownLiftMult;
            if (fGearDownLiftMult > 1.0f && CMaths::Abs(m_fLGearAngle) < 1.0f && (m_aCarNodes[PLANE_GEAR_L] || m_aCarNodes[PLANE_GEAR_R]))
            {
                fExtendFlapsMult = 1.0f + PLANE_FLAPS_LENGTH_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
                fExtendFlapAngle = PLANE_FLAPS_ANGLE_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
            }

            matrix.Attach((&m_aCarNodes[PLANE_AILERON_R]->matrix), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_HOOKUP_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            quat.Set((rw::V3d*)&vecDirn, fExtendFlapAngle + m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f));
            quat.Get(matrix.GetRwMatrix());
            if (fExtendFlapsMult > 1.0f)
            {
                matrix.Update();
                if (vecDirn.x == 1.0f)
                    matrix.GetForward().y *= fExtendFlapsMult;
                else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_R))
                {
                    posn.y += PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                    matrix.SetTranslateOnly(posn);
                }
                matrix.UpdateRW();
            }

            if (m_aCarNodes[PLANE_AILERON_L])
            {
                matrix.Attach((&m_aCarNodes[PLANE_AILERON_L]->matrix), false);
                matrix.UpdateRW();

                vecDirn.x *= -1.0f;

                quat.Set((rw::V3d*)&vecDirn, m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f) - fExtendFlapAngle);
                quat.Get(matrix.GetRwMatrix());
                if (fExtendFlapsMult > 1.0f)
                {
                    matrix.Update();
                    if (vecDirn.x == -1.0f)
                        matrix.GetForward().y *= fExtendFlapsMult;
                    else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_L))
                    {
                        posn.y += PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                        matrix.SetTranslateOnly(posn);
                    }
                    matrix.UpdateRW();
                }
            }
        }

        if (m_aCarNodes[PLANE_ELEVATOR_R])
        {
            matrix.Attach((&m_aCarNodes[PLANE_ELEVATOR_R]->matrix), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            fAngle = m_fPitchControl * -(PLANE_ELEVATOR_ANGLE * PI / 180.0f);

            quat.Set((rw::V3d*)&vecDirn, fAngle);
            quat.Get(matrix.GetRwMatrix());

            if (m_aCarNodes[PLANE_ELEVATOR_L])
            {
                matrix.Attach((&m_aCarNodes[PLANE_ELEVATOR_L]->matrix), false);
                matrix.UpdateRW();

                fAngle = m_fPitchControl * (PLANE_ELEVATOR_ANGLE * PI / 180.0f);

                vecDirn.x *= -1.0f;
                quat.Set((rw::V3d*)&vecDirn, fAngle);
                quat.Get(matrix.GetRwMatrix());
            }
        }
    }

    int32 nCompStatic = PLANE_STATIC_PROP;
    int32 nCompMoving = PLANE_MOVING_PROP;
    float fRotationDirn = 1.0f;
    while (true)
    {
        if (m_aCarNodes[nCompStatic])
        {
            SetComponentRotation(m_aCarNodes[nCompStatic], ROT_AXIS_Y, (fRotationDirn * m_fPropellerAngle) * 2.0f, true);
        }

        if (m_aCarNodes[nCompMoving])
        {
            SetComponentRotation(m_aCarNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);
        }

        SetRotorAlpha(nCompStatic, nCompMoving, m_fEngineSpeed / PLANE_PROP_BLUR_SPEED);

        if (nCompStatic != PLANE_STATIC_PROP)
            break;

        nCompStatic = PLANE_STATIC_PROP2;
        nCompMoving = PLANE_MOVING_PROP2;
        fRotationDirn = -1.0f;
    }

    int nMainGearAxis = -1;
    int nSecondaryGearAxis = -1;
    float fRetractAngleL = 0.0f;
    float fRetractAngleR = 0.0f;
    float fSecondRetractAngleL = 0.0f;
    float fSecondRetractAngleR = 0.0f;
    int32 nModelIndex = GetModelIndex();
    switch (nModelIndex)
    {
        case MODEL_RUSTLER:
            nMainGearAxis = ROT_AXIS_Y;
            fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
            fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
            break;
        case MODEL_SHAMAL:
        case MODEL_AT400:
            nMainGearAxis = ROT_AXIS_Y;
            fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
            fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
            nSecondaryGearAxis = ROT_AXIS_X;
            fSecondRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE_F2;
            break;
        case MODEL_HYDRA:
            nMainGearAxis = ROT_AXIS_X;
            fRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE;
            fRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE;
            nSecondaryGearAxis = ROT_AXIS_X;
            fSecondRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE_F1;
            fSecondRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE_F2;
            break;
        case MODEL_ANDROM:
            nMainGearAxis = ROT_AXIS_X;
            fRetractAngleL = ANDROM_UNDERCARRIGE_ANGLE;
            fRetractAngleR = ANDROM_UNDERCARRIGE_ANGLE;
            nSecondaryGearAxis = ROT_AXIS_X;
            fSecondRetractAngleL = -ANDROM_UNDERCARRIGE_ANGLE;
            break;
        case MODEL_NEVADA:
            nMainGearAxis = ROT_AXIS_X;
            fRetractAngleL = NEVADA_UNDERCARRIGE_ANGLE;
            fRetractAngleR = NEVADA_UNDERCARRIGE_ANGLE;
            break;
    }

    if (nMainGearAxis > -1)
    {
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_L], nMainGearAxis, fRetractAngleL * CMaths::Abs(m_fLGearAngle), true);
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_R], nMainGearAxis, fRetractAngleR * CMaths::Abs(m_fLGearAngle), true);
    }
    if (nSecondaryGearAxis > -1)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_A], nSecondaryGearAxis, fSecondRetractAngleL * CMaths::Abs(m_fLGearAngle), true);
        if (fSecondRetractAngleR > 0.0)
            SetComponentRotation(m_aCarNodes[PLANE_MISC_B], nSecondaryGearAxis, fSecondRetractAngleR * CMaths::Abs(m_fLGearAngle), true);
    }

    if (GetModelIndex() == MODEL_ANDROM)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_B], ROT_AXIS_X, ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics, true);
    }
    else if (GetModelIndex() == MODEL_HYDRA)
    {
        float fNozzleAngle = HALFPI * m_nSuspensionHydraulics / HARRIER_NOZZLE_ROTATE_LIMIT;

        // the Harrier's nozzles are its middle-wheel frames
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_LM], ROT_AXIS_X, fNozzleAngle, true);
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_RM], ROT_AXIS_X, fNozzleAngle, true);

        if (m_nVehicleFlags.bEngineOn)
        {
            float fThrottle = m_fThrottleControl + 1.0f;
            float thrust = fThrottle * 0.5f;

            if (m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
                DoHeliDustEffect(thrust, 2.0f);
            else
            {
                if (m_fxSysHeliDust)
                {
                    m_fxSysHeliDust->Kill();
                    m_fxSysHeliDust = NULL;
                    m_heliDustRatio = 0.0f;
                }
            }

            rw::Matrix* pNozzleMat1 = (&m_aCarNodes[CAR_WHEEL_LM]->matrix);
            rw::Matrix* pNozzleMat2 = (&m_aCarNodes[CAR_WHEEL_RM]->matrix);

            for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
            {
                rw::Matrix* pParentMat = GetRwMatrix();
                if (pParentMat && m_fxSysNozzle[i] == NULL)
                {
                    CVector offset(0.0f, 0.0f, 0.0f);
                    m_fxSysNozzle[i] = g_fxMan.CreateFxSystem("jetthrust", (rw::V3d*)&offset, pParentMat, false);
                    if (m_fxSysNozzle[i])
                    {
                        m_fxSysNozzle[i]->Play();
                        m_fxSysNozzle[i]->SetLocalParticles(true);
                        m_fxSysNozzle[i]->CopyParentMatrix();
                    }
                }
            }

            if (m_fxSysNozzle[0])
            {
                CVector offset0(0.7f, -0.45f, 0.05f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix*)pNozzleMat1;
                m_fxSysNozzle[0]->SetMatrix((rw::Matrix*)&nozzleMat);
                m_fxSysNozzle[0]->SetOffsetPos((rw::V3d*)&offset0);
                m_fxSysNozzle[0]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[1])
            {
                CVector offset1(-0.82f, -0.45f, 0.05f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix*)pNozzleMat1;
                m_fxSysNozzle[1]->SetMatrix((rw::Matrix*)&nozzleMat);
                m_fxSysNozzle[1]->SetOffsetPos((rw::V3d*)&offset1);
                m_fxSysNozzle[1]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[2])
            {
                CVector offset2(0.63f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix*)pNozzleMat2;
                m_fxSysNozzle[2]->SetMatrix((rw::Matrix*)&nozzleMat);
                m_fxSysNozzle[2]->SetOffsetPos((rw::V3d*)&offset2);
                m_fxSysNozzle[2]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[3])
            {
                CVector offset3(-0.75f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix*)pNozzleMat2;
                m_fxSysNozzle[3]->SetMatrix((rw::Matrix*)&nozzleMat);
                m_fxSysNozzle[3]->SetOffsetPos((rw::V3d*)&offset3);
                m_fxSysNozzle[3]->SetConstTime(true, thrust);
            }

            // ray traced lights: the jets light what they blow on, down the way they point
            if (AreRtLightsEnabled())
            {
                CVector vecJet = -(CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() + CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp());
                float fBrightness =
                    (RT_HARRIER_LIGHT_IDLE + (1.0f - RT_HARRIER_LIGHT_IDLE) * CMaths::Min(1.0f, CMaths::Max(0.0f, thrust))) * RtShadowsFlicker((uint32)(uintptr_t)this);
                for (int32 i = 0; i < 2; i++)
                {
                    CMatrix nozzleMat = GetMatrix() * *(CMatrix*)(i == 0 ? pNozzleMat1 : pNozzleMat2);
                    CVector vecPos = nozzleMat * RT_HARRIER_NOZZLE_CENTRE[i] + vecJet * RT_HARRIER_LIGHT_BACK;
                    // the air glows round the nozzle, not under it where the light is
                    RtShadowsAddLight(vecPos, RT_HARRIER_LIGHT_RANGE, RT_HARRIER_LIGHT_COLOUR[0] * fBrightness, RT_HARRIER_LIGHT_COLOUR[1] * fBrightness,
                                      RT_HARRIER_LIGHT_COLOUR[2] * fBrightness, 0.0f, vecJet * -RT_HARRIER_LIGHT_BACK);
                }
            }
        }
        else
        {
            for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
            {
                if (m_fxSysNozzle[i])
                {
                    m_fxSysNozzle[i]->Kill();
                    m_fxSysNozzle[i] = NULL;
                }
            }

            if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }
        }
    }
    else if (GetModelIndex() == MODEL_VORTEX)
    {
        if (m_aCarNodes[PLANE_MISC_A])
        {
            CCollisionData* pColData = colModel.GetCollisionData();

            CVector wheelPosn;
            pModelInfo->GetWheelPosn(0, wheelPosn, false);
            matrix.Attach((&m_aCarNodes[PLANE_MISC_A]->matrix), false);

            static const float SKIRT_DRAG_SHEAR_MULT = 2.0f;
            static const float SKIRT_DRAG_SHEAR_LIMIT = 0.3f;
            matrix.GetUp().y = CLAMP(SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()), -SKIRT_DRAG_SHEAR_LIMIT, SKIRT_DRAG_SHEAR_LIMIT);
            matrix.GetUp().x = CLAMP(SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetRight()), -SKIRT_DRAG_SHEAR_LIMIT, SKIRT_DRAG_SHEAR_LIMIT);

            static const float SKIRT_LEAN_BLEND_RATE = 0.9f;
            float fRate = CMaths::Pow(SKIRT_LEAN_BLEND_RATE, CTimer::GetTimeStep());

            float fAveFwdDiffZ = ((m_aWheelSuspensionHeights[0] - m_aWheelSuspensionHeights[1]) + (m_aWheelSuspensionHeights[2] - m_aWheelSuspensionHeights[3])) * 0.5f;
            fAveFwdDiffZ /= pColData->m_pLineArray[0].m_vecStart.y - pColData->m_pLineArray[1].m_vecStart.y;

            static const float SKIRT_LEAN_SHEAR_FWD_LIMIT = 0.1f;
            if (fAveFwdDiffZ > SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = SKIRT_LEAN_SHEAR_FWD_LIMIT;
            else if (fAveFwdDiffZ < -SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = -SKIRT_LEAN_SHEAR_FWD_LIMIT;

            matrix.GetForward().z = fRate * matrix.GetForward().z + (1.0f - fRate) * fAveFwdDiffZ;

            float fAveRightDiffZ = ((m_aWheelSuspensionHeights[2] - m_aWheelSuspensionHeights[0]) + (m_aWheelSuspensionHeights[3] - m_aWheelSuspensionHeights[1])) * 0.5f;
            fAveRightDiffZ /= pColData->m_pLineArray[3].m_vecStart.x - pColData->m_pLineArray[1].m_vecStart.x;

            static const float SKIRT_LEAN_SHEAR_SIDE_LIMIT = 0.1f;
            if (fAveRightDiffZ > SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = SKIRT_LEAN_SHEAR_SIDE_LIMIT;
            else if (fAveRightDiffZ < -SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = -SKIRT_LEAN_SHEAR_SIDE_LIMIT;

            matrix.GetRight().z = fRate * matrix.GetRight().z + (1.0f - fRate) * fAveRightDiffZ;

            float fAveWheelZ = (((m_aWheelSuspensionHeights[3] + m_aWheelSuspensionHeights[1]) + m_aWheelSuspensionHeights[2]) + m_aWheelSuspensionHeights[0]) * 0.25f;
            fAveWheelZ = 1.0f - (fAveWheelZ - wheelPosn.z) / (0.5f * pModelInfo->m_wheelScale);

            static const float SKIRT_SCALE_Z_MAX_LIMIT = 1.3f;
            if (fAveWheelZ > SKIRT_SCALE_Z_MAX_LIMIT)
                fAveWheelZ = SKIRT_SCALE_Z_MAX_LIMIT;

            matrix.GetUp().z = fRate * matrix.GetUp().z + (1.0f - fRate) * fAveWheelZ;

            matrix.UpdateRW();
        }
    }

    static const float PLANE_BOUNCE_PANEL_RETURN_MULT = 0.03f;
    static const float PLANE_BOUNCE_PANEL_DAMP_MULT = 0.98f;
    for (int i = 0; i < 3; i++)
    {
        if (BouncingPanels[i].GetCompIndex() > -1)
            BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed, m_vecOldTurnSpeed, PLANE_BOUNCE_PANEL_RETURN_MULT,
                                           PLANE_BOUNCE_PANEL_DAMP_MULT);
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    if (GetModelIndex() == MODEL_VORTEX)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    else if (GetModelIndex() == MODEL_AT400 || GetModelIndex() == MODEL_ANDROM)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_HUGEPLANE);
    else
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_PLANE);

    if (!m_nVehicleFlags.bIsDrowning && GetModelIndex() != MODEL_VORTEX && GetModelIndex() != MODEL_RCBARON)
    {
        float fUpSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetUp());
        float dotProd = fUpSpeed * pFlyingHandling->fAttackLiftMult * 6400.0f;
        float fAbsDotProd = CMaths::Abs(dotProd);
        dotProd = fAbsDotProd - 32.0f;
        float fStreakAlpha = MAX(0.0f, dotProd);
        uint8 alpha = fStreakAlpha;

        CVector wingOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_D_POSN);
        CVector wingOffset2 = wingOffset;
        wingOffset2.x -= 0.1f;

        CVector wingPos1 = GetMatrix() * wingOffset;
        CVector wingPos2 = GetMatrix() * wingOffset2;
        uintptr_t nStreakId = (uintptr_t)this;
        CMotionBlurStreaks::RegisterStreak(nStreakId, 255, 255, 255, alpha, wingPos1, wingPos2);

        wingOffset.x = -wingOffset.x;
        wingOffset2.x = -wingOffset2.x;
        wingPos1 = GetMatrix() * wingOffset;
        wingPos2 = GetMatrix() * wingOffset2;
        CMotionBlurStreaks::RegisterStreak((uintptr_t)this + 1, 255, 255, 255, alpha, wingPos1, wingPos2);
    }

    if (m_fxActive && CTimer::GetTicks30())
    {
        if (GetModelIndex() == MODEL_CROPDUST)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 1.0f, 1.0f, 0.2f);
            CVector cropSprayOffset(0.0f, -0.5f, -0.5f);
            CVector pos = GetMatrix() * cropSprayOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            vel.z -= 3.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((rw::V3d*)&pos, (rw::V3d*)&vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
        else if (GetModelIndex() == MODEL_STUNT)
        {
            FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);
            CVector smokeOffset(0.0f, -5.0f, 0.0f);
            CVector pos = GetMatrix() * smokeOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((rw::V3d*)&pos, (rw::V3d*)&vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }

    if (GetModelIndex() == MODEL_SKIMMER && m_nPhysicalFlags.bIsInWater)
        DoBoatSplashes(GunElevation);
}

void CPlane::Render()
{
    CVehicle::Render();
}

void CPlane::Fix()
{
    Damage.ResetDamageStatus();

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);

        // keep the door the constructor gave these planes (the hydra's canopy), fixing one lost it
        int32 mi = GetModelIndex();
        if (mi == MODEL_HYDRA || mi == MODEL_RUSTLER || mi == MODEL_CROPDUST || mi == MODEL_SHAMAL || mi == MODEL_NEVADA || mi == MODEL_STUNT)
            Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
    }

    // silentpatch: the damaged props kept bouncing after a fix, the vortex's exhaust flap stays
    for (int i = GetModelIndex() == MODEL_VORTEX ? 1 : 0; i < NUM_BOUNCING_PANELS; i++)
        BouncingPanels[i].m_nComponentIndex = -1;

    m_nVehicleFlags.bIsDamaged = false;
}

void CPlane::SetupDamageAfterLoad()
{
    m_nVehicleFlags.bIsDamaged = false;
}

void CPlane::SetGearUp()
{
    m_fLGearAngle = 1.0f;
    m_fAirResistance = pFlyingHandling->fGearUpResMult * (pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f);

    Damage.m_Wheel[0] = DT_WHEEL_MISSING;
    Damage.m_Wheel[1] = DT_WHEEL_MISSING;
    Damage.m_Wheel[2] = DT_WHEEL_MISSING;
    Damage.m_Wheel[3] = DT_WHEEL_MISSING;
}

void CPlane::SetGearDown()
{
    m_fLGearAngle = 0.0f;
    m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;

    Damage.m_Wheel[0] = DT_WHEEL_INTACT;
    Damage.m_Wheel[1] = DT_WHEEL_INTACT;
    Damage.m_Wheel[2] = DT_WHEEL_INTACT;
    Damage.m_Wheel[3] = DT_WHEEL_INTACT;
}

void CPlane::OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    CAutomobile::OpenDoor(pPed, index, DoorID, timeRatio, bPlaySoundSample);

    // nothing writes it
    static bool TEST_SLIDE_DOOR_CODE;

    if (GetModelIndex() == MODEL_STUNT && TEST_SLIDE_DOOR_CODE)
    {
        CMatrix matrix((&m_aCarNodes[index]->matrix), false);
        CVector posn = matrix.GetTranslate();
        posn.y += Door[DoorID].m_fAngle - Door[DoorID].m_fPrevAngle;
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

void CPlane::BlowUpCar(CEntity* pCulprit, bool bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (DriverlessControl.Mission != CDriverlessControl::MISSION_PLANE_CRASH_AND_BURN && GetModelIndex() != MODEL_RCBARON)
        {
            DriverlessControl.Mission = CDriverlessControl::MISSION_PLANE_CRASH_AND_BURN;
            m_nHealth = 0.0f;
            return;
        }
    }

    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver)
            pDriver->m_nPedFlags.bDontRender = true;

        for (int32 i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i])
                pPassengers[i]->m_nPedFlags.bDontRender = true;
        }

        m_nFlags.bUsesCollision = false;
        m_nFlags.bIsVisible = false;
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }

    SetStatus(STATUS_WRECKED);

    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((rw::Clump*)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCBARON)
    {
        SetBumperDamage(FRONT_BUMPER, false);
        SetBumperDamage(REAR_BUMPER, false);

        SetDoorDamage(BONNET, false);
        SetDoorDamage(BOOT, false);

        SetDoorDamage(FRONT_LEFT_DOOR, false);
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
        SetDoorDamage(REAR_LEFT_DOOR, false);
        SetDoorDamage(REAR_RIGHT_DOOR, false);

        // a raised gear reads as four missing wheels
        if (m_fLGearAngle == 0.0f)
            LoseMissingWheels(true);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = CARBOMB_NONE;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;
    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    m_fxActive = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);

    if (GetModelIndex() == MODEL_RCBARON)
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_TINY, GetPosition(), 0, true, -1.0f, false);
    else
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_HELI, GetPosition(), 0, true, -1.0f, false);
}
