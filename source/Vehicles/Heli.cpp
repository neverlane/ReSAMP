#include "Heli.h"

#include "../Audio/Entities/AEVehicleAudioEntity.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskGoTo.h"
#include "../Renderer/Pipes/CustomBuildingDNPipeline.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/RtShadows.h"
#include "../Renderer/World/Shadows.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Water/WaterLevel.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/Weather.h"
#include "../World/Weather/WindModifiers.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"

#include <tracy/Tracy.hpp>

#include <new>

bool CHeli::bHeliControlsCheat = false;
uint32 CHeli::NumberOfSearchLights;
HeliSearchLight CHeli::HeliSearchLights[MAX_HELI_SEARCHLIGHTS];

CHeli::CHeli(int nModelIndex, uint8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, true)
{
    m_vehicleType = VEHICLE_TYPE_HELI;

    m_fYawControl = 0.0f;
    m_fPitchControl = 0.0f;
    m_fRollControl = 0.0f;
    m_fThrottleControl = 0.0f;
    m_fEngineSpeed = 0.0f;
    m_fMainRotorAngle = 0.0f;
    m_fRearRotorAngle = 0.0f;

    m_LightBrightness = 0.0f;

    m_nPhysicalFlags.bFlyer = true;

    if (nModelIndex == MODEL_HUNTER)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.3f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
    }

    m_LastSearchLightSample = CTimer::GetTimeInMilliseconds();

    for (int32 C = 0; C < NUM_HELI_SEARCHLIGHT_SAMPLES; C++)
    {
        m_OldSearchLightX[C] = 0.0f;
        m_OldSearchLightY[C] = 0.0f;
    }

    m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

    m_GunflashFxPtrs = NULL;
    m_FiringRateMultiplier = 16;

    m_bSearchLightOn = false;

    m_crashAndBurnTurnSpeed = CGeneral::GetRandomNumberInRange(2.0f, 8.0f);
}

CHeli::~CHeli()
{
    if (m_GunflashFxPtrs)
    {
        for (int32 i = 0; i < GetPlaneNumGuns(); i++)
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

    m_VehicleAudioEntity.Terminate();
}

void CHeli::ProcessControl()
{
    CAutomobile::ProcessControl();

    if (!m_nVehicleFlags.bEngineOn)
    {
        if (m_fxSysHeliDust)
        {
            m_fxSysHeliDust->Kill();
            m_fxSysHeliDust = NULL;
            m_heliDustRatio = 0.0f;
        }
    }

    CPad* pPad = CPad::GetPad(0);

    if (pPad->HornJustDown())
        m_bSearchLightOn = !m_bSearchLightOn;

    bool bDoSearchLight = false;

    if (!m_nPhysicalFlags.bRenderScorched && !CCullZones::PlayerNoRain())
    {
        if (GetStatus() == STATUS_PLAYER && GetModelIndex() == MODEL_POLMAV && m_bSearchLightOn)
            bDoSearchLight = true;

        if (m_nPhysicalFlags.bIsInWater)
            bDoSearchLight = false;

        m_bSearchLightOn = bDoSearchLight;

        if (bDoSearchLight)
        {
            int32 TimePassed;
            float Interp, LightDist;
            CVector TargetPos, TargetSpeed;

            TargetPos = GetPosition() + GetForward() * 10.0f + GetUp() * -30.0f;
            TargetSpeed = GetMoveSpeed();

            TimePassed = CTimer::GetTimeInMilliseconds() - m_LastSearchLightSample;
            while (TimePassed > HELI_SEARCHLIGHT_SAMPLE_TIME)
            {
                for (int32 C = NUM_HELI_SEARCHLIGHT_SAMPLES - 2; C >= 0; C--)
                {
                    m_OldSearchLightX[C + 1] = m_OldSearchLightX[C];
                    m_OldSearchLightY[C + 1] = m_OldSearchLightY[C];
                }

                m_OldSearchLightX[0] = TargetPos.x + TargetSpeed.x * 50.0f * 2.0f;
                m_OldSearchLightY[0] = TargetPos.y + TargetSpeed.y * 50.0f * 2.0f;
                TimePassed -= HELI_SEARCHLIGHT_SAMPLE_TIME;
                m_LastSearchLightSample += HELI_SEARCHLIGHT_SAMPLE_TIME;
            }

            Interp = TimePassed / 1000.0f;
            m_SearchLightX = m_OldSearchLightX[1] * Interp + m_OldSearchLightX[2] * (1.0f - Interp);
            m_SearchLightY = m_OldSearchLightY[1] * Interp + m_OldSearchLightY[2] * (1.0f - Interp);
            m_SearchLightZ = TargetPos.z;

            LightDist =
                CMaths::Sqrt((m_SearchLightX - GetPosition().x) * (m_SearchLightX - GetPosition().x) + (m_SearchLightY - GetPosition().y) * (m_SearchLightY - GetPosition().y));

            if (LightDist > HELI_SEARCHLIGHT_MAX_RANGE)
                m_LightBrightness = 0.0f;
            else if (LightDist < HELI_SEARCHLIGHT_FULL_RANGE)
                m_LightBrightness = 1.0f;
            else
                m_LightBrightness = 1.0f + (LightDist - HELI_SEARCHLIGHT_FULL_RANGE) / -20.0f;
        }
    }
    else
    {
        m_LightBrightness = 0.0f;
    }

    UpdateWinch();

    ProcessWeapons();
}

static const float HELI_MOUSE_CONTROL_MULT = 0.0025f;
static const float HELI_MOUSE_CONTROL_RETURN_LIMIT = 0.5f;
static const float HELI_MOUSE_CONTROL_RETURN_RATE = 0.98f;

// flies with the mouse, as CPlane::ProcessControlInputs does, and turns with the look buttons
void CHeli::ProcessControlInputs(uint8 CtrlNum)
{
    CPad* pPad = CPad::GetPad(CtrlNum);

    m_fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseFlying)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f || CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y != 0.0f ||
            ((CMaths::Abs(m_fRollControl) > 0.0f || CMaths::Abs(m_fPitchControl) > 0.0f) && CVehicle::m_nLastControlInput == 2 &&
             CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0 && CPad::GetPad(CtrlNum)->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                m_fRollControl -= CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * HELI_MOUSE_CONTROL_MULT;
                m_fPitchControl += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * HELI_MOUSE_CONTROL_MULT;
            }

            if (CMaths::Abs(m_fRollControl) < HELI_MOUSE_CONTROL_RETURN_LIMIT)
                m_fRollControl *= CMaths::Pow(HELI_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_fPitchControl) < HELI_MOUSE_CONTROL_RETURN_LIMIT)
                m_fPitchControl *= CMaths::Pow(HELI_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (pPad->GetSteeringLeftRight() != 0 || pPad->GetSteeringUpDown() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            m_fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
            m_fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
        }
    }
    else
    {
        CVehicle::m_nLastControlInput = 0;
        m_fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
        m_fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
    }

    m_fPitchControl = CMaths::Max(-1.0f, CMaths::Min(1.0f, m_fPitchControl));
    m_fRollControl = CMaths::Max(-1.0f, CMaths::Min(1.0f, m_fRollControl));

    m_fYawControl = pPad->GetLookRight();
    if (pPad->GetLookLeft())
        m_fYawControl = -1.0f;

    // the horn button hovers: pitch and roll steer against the heli's drift (clamped to +-2)
    if (pPad->GetHorn() && GetMatrix().GetUp().z > 0.0f)
    {
        m_fYawControl = 0.0f;

        CVector vecTemp = CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetRight());
        vecTemp.Normalise();
        m_fPitchControl = CLAMP(DotProduct(m_vecMoveSpeed, vecTemp) * pFlyingHandling->fPitchStabilise, -2.0f, 2.0f);

        vecTemp = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTemp.Normalise();
        m_fRollControl = CLAMP(DotProduct(m_vecMoveSpeed, vecTemp) * pFlyingHandling->fRollStabilise, -2.0f, 2.0f);
    }

    SetSteerAngle(0.0f);
    SetBrakePedal(1.0f);
    SetGasPedal(0.0f);
    SetIsHandbrakeOn(false);

    if (pPad->DisablePlayerControls)
    {
        float Speed = m_vecMoveSpeed.Magnitude();

        if (Speed > 0.28f)
        {
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
        }
    }

    // badly damaged: it sinks and spins
    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        m_fThrottleControl = -0.1f;
        m_fYawControl += 0.5f;
    }
}

void CHeli::ProcessFlyingCarStuff()
{
    bool bDoRotorWooop = false;

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS)
    {
        if (m_aWheelAngularVelocity[1] < HELI_ROTOR_MAX_SPEED && !m_nPhysicalFlags.bIsInWater)
        {
            if (GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN)
                m_aWheelAngularVelocity[1] += HELI_RC_ROTOR_SPIN_UP;
            else
                m_aWheelAngularVelocity[1] += HELI_ROTOR_SPIN_UP;
        }

        if (m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED)
        {
            bool bSittingOnWater = false;
            if (m_nPhysicalFlags.bForceFullWaterCheck && (GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN))
                bSittingOnWater = true;

            if (m_nVehicleFlags.bIsRCVehicle)
            {
                FlyingControl(FLIGHTMODEL_RCHELI, m_fYawControl, m_fPitchControl, m_fRollControl, m_fThrottleControl);
            }
            else if (!(nNoOfContactWheels >= 4 || bSittingOnWater) || m_fThrottleControl > 0.0 || CMaths::Abs(m_vecMoveSpeed.x) > 0.02f || CMaths::Abs(m_vecMoveSpeed.y) > 0.02f ||
                     CMaths::Abs(m_vecMoveSpeed.z) > 0.02f)
            {
                FlyingControl(FLIGHTMODEL_HELI, m_fYawControl, m_fPitchControl, m_fRollControl, m_fThrottleControl);
            }
        }

        if (m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED * 0.1f && m_aCarNodes[HELI_STATIC_ROTOR])
        {
            float fRotorRadius = 0.0f;
            CMatrix matRotor;
            matRotor.Attach((&m_aCarNodes[HELI_STATIC_ROTOR]->matrix), false);

            rw::Atomic* pRotorAtomic = NULL;
            rw::Atomic** ppAtomicData = &pRotorAtomic;
            FORLIST(lnk, m_aCarNodes[HELI_STATIC_ROTOR]->objectList) if (!GetCurrentAtomicObjectCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), ppAtomicData)) break;
            if (pRotorAtomic)
            {
                fRotorRadius = pRotorAtomic->boundingSphere.radius;

                if (fRotorRadius > 0.1f)
                {
                    float fRotorImpactMult = 1.0f;
                    if (GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN)
                        fRotorImpactMult = 0.9f;
                    else if (GetModelIndex() == MODEL_SPARROW || GetModelIndex() == MODEL_SEASPAR)
                        fRotorImpactMult = 0.8f;
                    else if (GetModelIndex() == MODEL_HUNTER)
                        fRotorImpactMult = 0.5f;

                    if (GetStatus() == STATUS_PLAYER)
                    {
                        DoBladeCollision(matRotor.GetTranslate(), GetMatrix(), -3, fRotorRadius, fRotorImpactMult);
                    }
                }
            }

            if ((GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS) && m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED * 0.05f)
                CWindModifiers::RegisterOne(GetPosition(), CWindModifier::HELI, CMaths::Min(1.0f, m_aWheelAngularVelocity[1] / HELI_ROTOR_FLYING_SPEED));
        }

        if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN && m_aWheelAngularVelocity[1] < HELI_ROTOR_WOOOP_MAX &&
            m_aWheelAngularVelocity[1] > HELI_ROTOR_WOOOP_MIN)
            bDoRotorWooop = true;
    }
    else
    {
        if (pHandling->mFlags & MF_IS_HELI)
        {
            m_nVehicleFlags.bEngineOn = false;

            if (m_aWheelAngularVelocity[1] > CTimer::GetTimeStep() * HELI_ROTOR_SPIN_DOWN)
            {
                m_aWheelAngularVelocity[1] -= CTimer::GetTimeStep() * HELI_ROTOR_SPIN_DOWN;
                m_nNoOfStaticFrames = 0;
            }
            else
            {
                m_aWheelAngularVelocity[1] = 0.0f;
            }

            if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN && m_aWheelAngularVelocity[1] < HELI_ROTOR_WOOOP_MAX &&
                m_aWheelAngularVelocity[1] > HELI_ROTOR_WOOOP_MIN)
                bDoRotorWooop = true;
        }
    }

    if (bDoRotorWooop && m_aCarNodes[HELI_STATIC_ROTOR])
    {
        float fMag;
        CVector vecCameraOffset = TheCamera.GetPosition() - GetPosition();

        if (vecCameraOffset.MagnitudeSqr() < 400.0f && CMaths::Abs(PropRotate - m_aWheelPitchAngles[1]) > 0.5235988f)
        {
            CMatrix rotorMat, tempMat;
            rotorMat.Attach((&m_aCarNodes[HELI_STATIC_ROTOR]->matrix), false);

            CVector vecRotorRight = rotorMat.GetRight();
            vecRotorRight = Multiply3x3(GetMatrix(), vecRotorRight);

            fMag = CMaths::Sqrt(vecCameraOffset.MagnitudeSqr());
            vecCameraOffset /= MAX(0.01f, fMag);

            if (CMaths::Abs(DotProduct(vecCameraOffset, vecRotorRight)) > 0.95f)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_HELI_BLADE, 0.0f);
                PropRotate = m_aWheelPitchAngles[1];
            }
        }
    }
}

void CHeli::PreRender()
{
    CVehicle::PreRender();

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    CMatrix matrix;
    CVector posn;

    if (m_bSearchLightOn && m_LightBrightness > 0.0f)
    {
        if (CClock::GetIsTimeInRange(HELI_SEARCHLIGHT_ON_HOUR, HELI_SEARCHLIGHT_OFF_HOUR))
        {
            CVector offsetVec(0.0f, 3.5f, -0.3f);
            AddHeliSearchLight(GetMatrix() * offsetVec, CVector(m_SearchLightX, m_SearchLightY, m_SearchLightZ), 20.0f, m_LightBrightness, (uintptr_t)this + 11, true, true);
        }
    }

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            pModelInfo->GetWheelPosn(i, posn, true);
            float fHeight = posn.z + pHandling->fSuspensionUpperLimit;

            if (ratio > 0.0f)
                fHeight -= ratio * m_fSuspensionLength[i];

            if (fHeight > m_aWheelSuspensionHeights[i] || (m_nPhysicalFlags.bUsingSpecialColModel && (hFlagsLocal & HF_HYDRAULICS_INSTALLED)))
                m_aWheelSuspensionHeights[i] = fHeight;
            else
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;
        }
    }

    int nWheelOptions = 1;
    UpdateWheelMatrix(CAR_WHEEL_RR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_RF, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LF, nWheelOptions);

    if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN)
    {
        DoHeliDustEffect(1.0f, 1.0f);
    }

    static const float EXTRA_HELI_ROTOR_SPIN_SPEED_MULT = 1.66f;
    if (GetModelIndex() == MODEL_SPARROW || GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_MAVERICK || GetModelIndex() == MODEL_VCNMAV ||
        GetModelIndex() == MODEL_POLMAV)
        m_fMainRotorAngle -= m_aWheelAngularVelocity[1] * EXTRA_HELI_ROTOR_SPIN_SPEED_MULT * CTimer::GetTimeStep();
    else
        m_fMainRotorAngle -= m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    while (m_fMainRotorAngle < -2.0f * PI)
        m_fMainRotorAngle += 2.0f * PI;

    if (GetModelIndex() == MODEL_LEVIATHN)
        m_fRearRotorAngle -= CTimer::GetTimeStep() * m_aWheelAngularVelocity[1] * 2.0f;
    else
        m_fRearRotorAngle -= CTimer::GetTimeStep() * m_aWheelAngularVelocity[1] * 2.3f;
    while (m_fRearRotorAngle > 2.0f * PI)
        m_fRearRotorAngle -= 2.0f * PI;

    if (m_aCarNodes[HELI_STATIC_ROTOR])
    {
        matrix.Attach((&m_aCarNodes[HELI_STATIC_ROTOR]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateZ(m_fMainRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_MOVING_ROTOR])
    {
        matrix.Attach((&m_aCarNodes[HELI_MOVING_ROTOR]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateZ(m_fMainRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_STATIC_ROTOR2])
    {
        matrix.Attach((&m_aCarNodes[HELI_STATIC_ROTOR2]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateX(m_fRearRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_MOVING_ROTOR2])
    {
        matrix.Attach((&m_aCarNodes[HELI_MOVING_ROTOR2]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateX(m_fRearRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_HELI);
}

void CHeli::Render()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);

    pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);

    float fRotorSpeedRatio = m_aWheelAngularVelocity[1] / HELI_ROTOR_MAX_SPEED;
    SetRotorAlpha(HELI_STATIC_ROTOR, HELI_MOVING_ROTOR, fRotorSpeedRatio);
    SetRotorAlpha(HELI_STATIC_ROTOR2, HELI_MOVING_ROTOR2, fRotorSpeedRatio);

    CEntity::Render();
}

void CHeli::Fix()
{
    Damage.ResetDamageStatus();
    m_nVehicleFlags.bIsDamaged = false;
}

void CHeli::SetupDamageAfterLoad()
{
    m_nVehicleFlags.bIsDamaged = false;
}

void CHeli::InitHelis()
{
    int32 C;

    for (C = 0; C < 2; C++)
    {
        HeliSearchLights[C].vecSourcePosition.Set(0.0f, 0.0f, 0.0f);
        HeliSearchLights[C].vecTargetPosition.Set(0.0f, 0.0f, 0.0f);
        HeliSearchLights[C].radius = 0.0f;
        HeliSearchLights[C].brightness = 0.0f;
    }

    NumberOfSearchLights = 0;
}

// random police/news helis removed, only the per-frame search light reset is left
void CHeli::UpdateHelis()
{
    ZoneScopedN("CHeli::UpdateHelis");
    NumberOfSearchLights = 0;
}

void CHeli::AddHeliSearchLight(const CVector& vecSource, const CVector& vecDest, const float radius, const float brightness, uint32 UniqueID, bool clipIfColliding,
                               bool bRenderGroundLight)
{
    HeliSearchLights[NumberOfSearchLights].vecSourcePosition.Set(vecSource.x, vecSource.y, vecSource.z);
    HeliSearchLights[NumberOfSearchLights].vecTargetPosition.Set(vecDest.x, vecDest.y, vecDest.z);
    HeliSearchLights[NumberOfSearchLights].radius = radius;
    HeliSearchLights[NumberOfSearchLights].brightness = brightness;
    HeliSearchLights[NumberOfSearchLights].UniqueID = UniqueID;
    HeliSearchLights[NumberOfSearchLights].ClipIfColliding = clipIfColliding;
    HeliSearchLights[NumberOfSearchLights].bRenderGroundLight = bRenderGroundLight;

    // ray traced lights: the light lights what it reaches instead of its pool on the ground, the cone's radius is at 100
    if (bRenderGroundLight && AreRtLightsEnabled())
        RtShadowsAddSearchLight(vecSource, vecDest, radius / 100.0f, brightness);

    NumberOfSearchLights++;
}

void CHeli::RenderAllHeliSearchLights()
{
    uint8 loop;

    for (loop = 0; loop < NumberOfSearchLights; loop++)
    {
        SearchLightCone(HeliSearchLights[loop].UniqueID, HeliSearchLights[loop].vecSourcePosition, HeliSearchLights[loop].vecTargetPosition, HeliSearchLights[loop].radius,
                        HeliSearchLights[loop].brightness, HeliSearchLights[loop].ClipIfColliding, HeliSearchLights[loop].bRenderGroundLight,
                        &HeliSearchLights[loop].vecEllipseCentre, &HeliSearchLights[loop].vecEllipseForward, &HeliSearchLights[loop].vecEllipseSide, false, 0.05f, 0.0f, 0.0f,
                        1.0f);
    }
}

void CHeli::SearchLightCone(int32 UniqueID, CVector position, CVector targetPos, float radius, float brightness, bool clipIfColliding, bool doGroundLight,
                            CVector* pVecEllipseCentre, CVector* pVecEllipseForward, CVector* pVecEllipseSide, bool bFromScript, float topRadius, float normalX, float normalY,
                            float normalZ)
{
    CVector cornerVertices[4];
    float vertexAlphas[82];
    float vertexAlphaMults[82];

    {
        CVector targetVec;
        targetVec = targetPos - position;
        targetVec.Normalise();
        targetPos += targetVec * 3.0f;

        CVector fakePos = position + targetVec * 100.0f;

        CVector lightToCam = TheCamera.GetPosition() - position;
        lightToCam.Normalise();

        float dotBrightness = DotProduct(targetVec, lightToCam);
        if (dotBrightness < 0.0f)
            dotBrightness = 0.0f;
        dotBrightness = dotBrightness * dotBrightness * dotBrightness * dotBrightness * dotBrightness * dotBrightness;

        // the corona is at the light itself
        CCoronas::RegisterCorona(UniqueID, NULL, 200, 200, 255, (uint8)(dotBrightness * 255.0f), position, dotBrightness * 20.0f, 100.0f, CCoronas::CORONATYPE_SHINYSTAR,
                                 CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM,
                                 false, CORONA_DEFAULT_FADE_SPEED, false, false);

        // optimisation: no cone, its ground light or its line of sight when they're off the screen. the cone ends 100
        // from its top at most, the ground light at the target, as wide as 120 at most
        const float length = (targetPos - position).Magnitude();
        if (!TheCamera.IsSphereVisible(position, MAX(100.0f + topRadius, length + 120.0f)))
            return;

        CColPoint colPoint;
        CEntity* pEntity;
        if (CWorld::ProcessLineOfSight(position, targetPos, colPoint, pEntity, true, false, false, false, false, false, false, false))
            targetPos = colPoint.GetPosition();

        float maxAlphaMult = 0.0f;

        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;

        for (int32 i = 0; i <= 40; i++)
        {
            CVector vecZ(0.0f, 0.0f, 1.0f);
            CVector vecRight = CrossProduct(targetVec, vecZ);
            vecRight.Normalise();
            CVector vecUp = CrossProduct(vecRight, targetVec);
            vecUp.Normalise();

            float offsetRight = CMaths::Sin(i * (PI / 20.0f));
            float offsetUp = CMaths::Cos(i * (PI / 20.0f));

            CVector posTop = position + vecRight * offsetRight * topRadius;
            posTop += vecUp * offsetUp * topRadius;

            CVector posBot = fakePos + vecRight * offsetRight * radius;
            posBot += vecUp * offsetUp * radius;

            float ratio = (posTop.z - targetPos.z) / (posTop.z - posBot.z);
            CVector topToBot = posBot - posTop;
            posBot = posTop + topToBot * ratio;

            if (i == 0)
                cornerVertices[0] = posBot;
            else if (i == 10)
                cornerVertices[1] = posBot;
            else if (i == 20)
                cornerVertices[2] = posBot;
            else if (i == 30)
                cornerVertices[3] = posBot;

            float lightLength = (posBot - posTop).Magnitude();
            if (lightLength > 100.0f)
            {
                CVector topToBot = posBot - posTop;
                topToBot.Normalise();
                posBot = posTop + topToBot * 100.0f;
            }

            TempVertexBuffer.m_3d[TempBufferVerticesStored].setX(posTop.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored].setY(posTop.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored].setZ(posTop.z);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setX(posBot.x);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setY(posBot.y);
            TempVertexBuffer.m_3d[TempBufferVerticesStored + 1].setZ(posBot.z);

            float alphaTop = (0.1f + CCustomBuildingDNPipeline::GetDNBalanceParam() * 0.15f);
            float alphaBot = 0.0f;

            CVector stripVec = posTop - position;
            stripVec.Normalise();

            float dotProd = DotProduct(lightToCam, stripVec);
            dotProd = ABS(dotProd);
            dotProd = dotProd * dotProd;

            maxAlphaMult = MAX(dotProd, maxAlphaMult);

            vertexAlphas[TempBufferVerticesStored] = alphaTop;
            vertexAlphaMults[TempBufferVerticesStored] = dotProd;
            vertexAlphas[TempBufferVerticesStored + 1] = alphaBot;
            vertexAlphaMults[TempBufferVerticesStored + 1] = dotProd;

            if (i != 40)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 3;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;

                TempBufferIndicesStored += 3;

                if (topRadius > 0.0f)
                {
                    TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 3;

                    TempBufferIndicesStored += 3;
                }
            }

            TempBufferVerticesStored += 2;
        }

        for (int32 i = 0; i < TempBufferVerticesStored; i++)
        {
            float colMult = vertexAlphas[i] * vertexAlphaMults[i] / maxAlphaMult;
            TempVertexBuffer.m_3d[i].setColor((uint8)(colMult * 200.0f), (uint8)(colMult * 200.0f), (uint8)(colMult * 255.0f), 0);
        }

        if (TempBufferIndicesStored > 0)
        {
            rw::im3d::Transform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rw::im3d::VERTEXXYZ | rw::im3d::VERTEXRGBA);
            {
                rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                rw::im3d::End();
            }
        }

        CVector shadowPos = targetPos;
        CVector forward = cornerVertices[2] - shadowPos;
        CVector side = cornerVertices[3] - shadowPos;

        *pVecEllipseCentre = shadowPos;
        *pVecEllipseForward = forward;
        *pVecEllipseSide = side;

        // ray traced lights light the ground themselves, added with the light before the frame's build
        if (doGroundLight && !AreRtLightsEnabled())
        {
            shadowPos.z += 5.0f;
            forward *= 1.2f;
            side *= 1.2f;

            if (forward.Magnitude2D() < 100.0f && side.Magnitude2D() < 100.0f)
            {
                CVector camToLight = targetPos - TheCamera.GetPosition();
                camToLight.z = 0.0f;
                float distToCam = camToLight.Magnitude();

                if (distToCam > 25.0f)
                    return;
                else
                {
                    brightness *= 1.0f - distToCam * 0.04f;
                    brightness *= 0.5f;
                    CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &shadowPos, forward.x, forward.y, side.x, side.y, (int16)(brightness * 128.0f),
                                                      (uint8)(brightness * 200.0f), (uint8)(brightness * 200.0f), (uint8)(brightness * 255.0f), SHADOW_DEFAULT_DEPTH, true, 1.0f,
                                                      NULL, false);
                }
            }
        }
    }
}

void CHeli::Pre_SearchLightCone()
{
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::FOGENABLE, FALSE);

    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATEREQUAL);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
}

void CHeli::Post_SearchLightCone()
{
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::CULLMODE, 2);

    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
    rw::SetRenderState(rw::ALPHATESTREF, 2);
}

void CHeli::BlowUpCar(CEntity* pCulprit, bool bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER && DriverlessControl.Mission != CDriverlessControl::MISSION_HELI_CRASH_AND_BURN && GetModelIndex() != MODEL_RCRAIDER &&
        GetModelIndex() != MODEL_RCGOBLIN)
    {
        DriverlessControl.Mission = CDriverlessControl::MISSION_HELI_CRASH_AND_BURN;
        m_nHealth = 0.0f;
        return;
    }

    if (GetStatus() == STATUS_PLAYER)
    {
        m_nFlags.bUsesCollision = false;
        m_nFlags.bIsVisible = false;
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((rw::Clump*)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCRAIDER && m_nModelIndex != MODEL_RCGOBLIN)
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

    CVector Temp; // unused

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);

    if (m_nModelIndex == MODEL_RCRAIDER || m_nModelIndex == MODEL_RCGOBLIN)
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_TINY, GetPosition(), 0, true, -1.0f, false);
    else
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_HELI, GetPosition(), 0, true, -1.0f, false);
}
