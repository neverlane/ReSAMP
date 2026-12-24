#include "QuadBike.h"

#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../World/Camera/Camera.h"
#include "Bike.h"
#include "HandlingMgr.h"

CQuadBike::CQuadBike(int nModelIndex, uint8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, false)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);

    RideAnimData.m_animGroup = ANIM_QUAD_PED;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    pBikeHandling = mod_HandlingManager.GetBikePointer(nHandlingIndex);

    m_vehicleType = VEHICLE_TYPE_QUADBIKE;

    m_fForkYOffset = 0.0f;
    m_fForkZOffset = 0.0f;
    m_fSteerAngleTan = 0.0f;

    SetupSuspensionLines();

    m_fSteerAngle = 0.0f;
    bWheelieForCamera = false;
}

CQuadBike::~CQuadBike() {}

void CQuadBike::SetupSuspensionLines()
{
    m_fSwingArmLength = 1.0f;

    CAutomobile::SetupSuspensionLines();
}

void CQuadBike::ResetSuspension()
{
    CAutomobile::ResetSuspension();
}

CVector vecQuadResistance(0.995f, 0.995f, 1.0f);

bool bDoQuadDamping = true;

static const float QUAD_RESISTANCE_INAIR_X = 0.995f;
static const float QUAD_SPEED_DAMP_X = 0.5f;
static const float QUAD_SPEED_DAMP_Y = 1.0f;
static const float QUAD_SPEED_DAMPEXTRA_Y = 1.0f;

void CQuadBike::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && bDoQuadDamping)
    {
        float fSpeedMultX = QUAD_SPEED_DAMP_X;
        float fSpeedMultY = QUAD_SPEED_DAMP_Y;
        CVector TurnResistance = vecQuadResistance;
        CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

        if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = QUAD_RESISTANCE_INAIR_X;

            if ((m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f) && GetMatrix().GetForward().z > 0.0f)
            {
                TurnResistance.x -= MIN(0.07f, 0.25f * CMaths::Abs(pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z));
            }
            else
            {
                fSpeedMultY = QUAD_SPEED_DAMPEXTRA_Y;
                TurnResistance.x = QUAD_RESISTANCE_INAIR_X;
            }
        }
        else if (m_aWheelCounts[REAR_LEFT_WHEEL] == 1.0f && m_aWheelCounts[REAR_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = QUAD_RESISTANCE_INAIR_X;

            if (GetMatrix().GetForward().z < 0.0f)
            {
                TurnResistance.x *= MIN(0.1f, 0.3f * CMaths::Abs(pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z)) + 0.9f;
            }
        }

        TurnResistance.x = TurnResistance.x / (1.0f + m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x * fSpeedMultX);
        TurnResistance.y = TurnResistance.y / (1.0f + m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y * fSpeedMultY);

        TurnResistance.x = CMaths::Pow(TurnResistance.x, CTimer::GetTimeStep());
        TurnResistance.y = CMaths::Pow(TurnResistance.y, CTimer::GetTimeStep());

        float fTempTurnForceX = m_vecTurnSpeedTemp.x * TurnResistance.x - m_vecTurnSpeedTemp.x;
        float fTempTurnForceY = m_vecTurnSpeedTemp.y * TurnResistance.y - m_vecTurnSpeedTemp.y;

        TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass;
        CVector TurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        TurnResistance = GetMatrix().GetUp() * fTempTurnForceX * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);
    }

    CAutomobile::ProcessControl();
}

static const float QUAD_INAIR_ROTF = 0.0015f;
static const float QUAD_INAIR_ROTLIM = 0.03f;
static const float QUAD_INAIR_MOUSE_MULT = 0.01f;

static const float QUAD_MOUSE_STEER_MULT = -0.0035f;
static const float QUAD_MOUSE_STEER_RETURN_LIMIT = 0.35f;
static const float QUAD_MOUSE_STEER_RETURN_RATE = 0.98f;

void CQuadBike::ProcessControlInputs(uint8 CtrlNum)
{
    CAutomobile::ProcessControlInputs(CtrlNum);

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f || CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y != 0.0f ||
            (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 && CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0 &&
             CPad::GetPad(CtrlNum)->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                RideAnimData.m_fLeanFwd += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * QUAD_MOUSE_STEER_MULT;
            }

            if (CMaths::Abs(RideAnimData.m_fLeanFwd) < QUAD_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                RideAnimData.m_fLeanFwd *= CMaths::Pow(QUAD_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
            }
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringUpDown() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            RideAnimData.m_fLeanFwd += (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() * (1.0f / PAD_STICK_RANGE) - RideAnimData.m_fLeanFwd) * 0.2f * CTimer::GetTimeStep();
        }
    }
    else
    {
        RideAnimData.m_fLeanFwd += (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() * (1.0f / PAD_STICK_RANGE) - RideAnimData.m_fLeanFwd) * 0.2f * CTimer::GetTimeStep();
    }

    RideAnimData.m_fLeanFwd = MIN(MAX(RideAnimData.m_fLeanFwd, -1.0f), 1.0f);

    if (CPad::GetPad(CtrlNum)->DisablePlayerControls)
    {
        RideAnimData.m_fLeanFwd = 0.0f;
    }
}

void CQuadBike::ProcessSuspension()
{
    CAutomobile::ProcessSuspension();
}

void CQuadBike::ProcessDrivingAnims(CPed* pPed, bool playRadioAnim)
{
    if (!m_nFlags.bOffscreen)
    {
        CBike::ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
    }
}

// the mouse turns the quad in the air when it's on for the camera
bool CQuadBike::ProcessAI(uint32& nProcContFlags)
{
    if (GetStatus() != STATUS_PLAYER)
    {
        return CAutomobile::ProcessAI(nProcContFlags);
    }

    m_vecCOM = pHandling->CentreOfMass;

    if (pDriver && pDriver->IsPlayer())
    {
        PruneReferences();

        if (pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT))
        {
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
            SetGasPedal(0.0f);
        }
        else
        {
            CPad* pPad = NULL;

            if (pDriver && pDriver->IsPlayer())
            {
                ProcessControlInputs(((CPlayerPed*)pDriver)->m_nPedType);
                pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
            }

            float fLeanForce = 0.0f;
            float fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());

            if (RideAnimData.m_fLeanFwd < 0.0f && fRotSpeed < pBikeHandling->fLeanBakCOMMult)
            {
                if (nNoOfContactWheels == 0)
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * QUAD_INAIR_ROTF;
                }
                else if (GetBrakePedal() == 0.0f && !GetIsHandbrakeOn())
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanBakForceMult * MIN(0.1f, m_vecMoveSpeed.Magnitude());
                }

                ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
            }
            else if (RideAnimData.m_fLeanFwd > 0.0f && fRotSpeed > -pBikeHandling->fLeanFwdCOMMult)
            {
                if (nNoOfContactWheels == 0)
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * QUAD_INAIR_ROTF;
                }
                else if (GetBrakePedal() > 0.0f)
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanFwdForceMult * MIN(0.1f, m_vecMoveSpeed.Magnitude());
                }

                ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
            }

            if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f &&
                m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f && pPad)
            {
                float fStickX = pPad->GetSteeringLeftRight() * (1.0f / PAD_STICK_RANGE);

                // silentpatch: only with steer with mouse on, the camera mouse spun it
                if (CVehicle::m_bEnableMouseSteering && CMaths::Abs(fStickX) < 0.05f)
                {
                    fStickX = CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().x * QUAD_INAIR_MOUSE_MULT));
                }

                if (GetIsHandbrakeOn())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());

                    if ((fRotSpeed < QUAD_INAIR_ROTLIM && fStickX < 0.0f) || (fRotSpeed > -QUAD_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce((CTimer::GetTimeStep() * m_fTurnMass * QUAD_INAIR_ROTF * fStickX) * GetMatrix().GetRight(), m_vecCOM + GetMatrix().GetForward());
                    }
                }
                else if (!pPad->GetAccelerate())
                {
                    fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());

                    if ((fRotSpeed < QUAD_INAIR_ROTLIM && fStickX < 0.0f) || (fRotSpeed > -QUAD_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce((CTimer::GetTimeStep() * m_fTurnMass * QUAD_INAIR_ROTF * fStickX) * GetMatrix().GetRight(), m_vecCOM + GetMatrix().GetUp());
                    }
                }
            }

            float fLeanRateOfChange = CMaths::Pow(pBikeHandling->fDesLeanReturnFrac, CTimer::GetTimeStep());
            RideAnimData.m_fLeanAngle =
                fLeanRateOfChange * RideAnimData.m_fLeanAngle - (1.0f - fLeanRateOfChange) * (pBikeHandling->fFullAnimAngle * m_fSteerAngle / DEGTORAD(pHandling->fSteeringLock));

            DoDriveByShootings();
        }
    }

    return false;
}

float QUAD_HBSTEER_ANIM_MULT = -0.4f;

void CQuadBike::PreRender()
{
    CAutomobile::PreRender();

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    float fDiffWheelZ;
    float fAngY;
    CMatrix matrix;
    CVector wheelPosn, posn;

    pModelInfo->GetWheelPosn(REAR_LEFT_WHEEL, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[QUAD_REAR_AXLE], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL], m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], wheelPosn, false);

    pModelInfo->GetWheelPosn(FRONT_LEFT_WHEEL, wheelPosn, false);

    if (m_aCarNodes[QUAD_SUSPENSION_LF])
    {
        matrix.Attach((&m_aCarNodes[QUAD_SUSPENSION_LF]->matrix), false);
        posn = matrix.GetTranslate();

        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_SUSPENSION_RF])
    {
        matrix.Attach((&m_aCarNodes[QUAD_SUSPENSION_RF]->matrix), false);
        posn = matrix.GetTranslate();

        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(-fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_HANDLEBARS])
    {
        matrix.Attach((&m_aCarNodes[QUAD_HANDLEBARS]->matrix), false);
        posn = matrix.GetTranslate();

        matrix.SetRotateZ(QUAD_HBSTEER_ANIM_MULT * RideAnimData.m_fAnimLeanLeft);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

void CQuadBike::Fix()
{
    Damage.ResetDamageStatus();

    Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);

    m_nVehicleFlags.bIsDamaged = false;

    FORLIST(lnk, ((rw::Clump*)m_pRwObject)->atomics) if (!CVehicleModelInfo::HideAllComponentsAtomicCB(rw::Atomic::fromClump(lnk), (void*)VEHICLE_ATOMIC_DAMAGED)) break;

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);
}

void CQuadBike::SetupDamageAfterLoad()
{
    if (m_aCarNodes[QUAD_BODY_F])
    {
        SetBumperDamage(FRONT_BUMPER, false);
    }

    if (m_aCarNodes[QUAD_BODY_R])
    {
        SetDoorDamage(BONNET, false);
    }
}
