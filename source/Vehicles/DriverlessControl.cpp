#include "DriverlessControl.h"

#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../World/PathFind.h"
#include "Automobile.h"
#include "Heli.h"
#include "Planes.h"
#include "Vehicle.h"

// the area whose path nodes have to be loaded before a new car takes the handbrake
#define NODES_LOADED_CHECK_RANGE 270.0f

// a car on its roof waits
#define UPSIDE_DOWN_UP_Z 0.7f // negated
#define UPSIDE_DOWN_WAIT_TIME 1000

// was CCarCtrl::SteerAICarWithPhysics: the STATUS_PHYSICS vehicles' controls
// parked cars no longer wait or brake for peds in front of them (ScanForPedDanger), they keep the handbrake
void CDriverlessControl::Process(CVehicle* pVehicle)
{
    CDriverlessControl& Control = pVehicle->DriverlessControl;
    float SteerAngle = 0.0f, GasPedal = 0.0f, BrakePedal = 0.0f;
    bool HandBrake = false;

    if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pVehicle->GetMatrix().zz < -UPSIDE_DOWN_UP_Z)
        Control.SetTempAction(TEMPACT_WAIT, UPSIDE_DOWN_WAIT_TIME);

    if (Control.bWaitForValidNodes)
    {
        // wait for the nodes around the car to be loaded
        BrakePedal = 0.2f;

        if (ThePaths.AreNodesLoadedForArea(pVehicle->GetPosition().x - NODES_LOADED_CHECK_RANGE, pVehicle->GetPosition().x + NODES_LOADED_CHECK_RANGE,
                                           pVehicle->GetPosition().y - NODES_LOADED_CHECK_RANGE, pVehicle->GetPosition().y + NODES_LOADED_CHECK_RANGE))
            Control.bWaitForValidNodes = false;
    }
    else
    {
        switch (Control.TempAction)
        {
            case TEMPACT_WAIT:
                BrakePedal = 0.2f;
                if (CTimer::GetTimeInMilliseconds() > Control.TempActionFinish)
                    Control.TempAction = TEMPACT_NONE;
                break;
            case TEMPACT_REVERSE:
                // reverse, braking first if still going forwards
                if (DotProduct(pVehicle->GetMoveSpeed(), pVehicle->GetMatrix().GetForward()) > 0.04f)
                {
                    GasPedal = 0.0f;
                    BrakePedal = 0.5f;
                }
                else
                {
                    GasPedal = -0.5f;
                    BrakePedal = 0.0f;
                }
                if (CTimer::GetTimeInMilliseconds() > Control.TempActionFinish)
                    Control.TempAction = TEMPACT_NONE;
                break;
            case TEMPACT_REVERSE_LEFT:
            case TEMPACT_REVERSE_RIGHT:
                GasPedal = -0.75f;
                SteerAngle = Control.TempAction == TEMPACT_REVERSE_LEFT ? FindMaxSteerAngle(pVehicle) : -FindMaxSteerAngle(pVehicle);
                if (CTimer::GetTimeInMilliseconds() > Control.TempActionFinish)
                    Control.TempAction = TEMPACT_NONE;
                break;
            case TEMPACT_HANDBRAKESTRAIGHT:
                HandBrake = true;
                if (CTimer::GetTimeInMilliseconds() > Control.TempActionFinish)
                    Control.TempAction = TEMPACT_NONE;
                break;
            default:
                SteerForMission(pVehicle, &GasPedal, &BrakePedal, &HandBrake);
                break;
        }
    }

    pVehicle->SetSteerAngle(SteerAngle);
    pVehicle->SetIsHandbrakeOn(HandBrake);
    pVehicle->SetGasPedal(GasPedal);
    pVehicle->SetBrakePedal(BrakePedal);

    if (pVehicle->GetModelIndex() == MODEL_VORTEX)
    {
        ((CPlane*)pVehicle)->m_fThrottleControl = GasPedal;
        ((CPlane*)pVehicle)->m_fYawControl = SteerAngle;
    }
}

// a parked car holds the handbrake; a blown up plane or heli spins down
void CDriverlessControl::SteerForMission(CVehicle* pVehicle, float* pGasPedal, float* pBrakePedal, bool* pHandBrake)
{
    switch (pVehicle->DriverlessControl.Mission)
    {
        case MISSION_NONE:
            *pGasPedal = 0.0f;
            *pHandBrake = true;
            *pBrakePedal = 0.5f;
            break;
        case MISSION_PLANE_CRASH_AND_BURN:
        {
            CPlane* pPlane = (CPlane*)pVehicle;
            pPlane->m_fPitchControl = -0.3f;
            pPlane->m_fYawControl = (pPlane->RandomSeed & 1) ? 1.0f : -1.0f;
            pPlane->m_fRollControl = (pPlane->RandomSeed & 1) ? 1.0f : -1.0f;
            pPlane->m_fThrottleControl = 0.0f;
            break;
        }
        case MISSION_HELI_CRASH_AND_BURN:
        {
            CHeli* pHeli = (CHeli*)pVehicle;
            pHeli->m_fPitchControl = -0.3f;
            pHeli->m_fYawControl = (pHeli->RandomSeed & 1) ? pHeli->m_crashAndBurnTurnSpeed : -pHeli->m_crashAndBurnTurnSpeed;
            pHeli->m_fRollControl = (pHeli->RandomSeed & 1) ? 1.0f : -1.0f;
            pHeli->m_fThrottleControl = -0.5f;
            break;
        }
    }
}

float CDriverlessControl::FindMaxSteerAngle(CVehicle* pVehicle)
{
    float Speed = pVehicle->GetMoveSpeed().Magnitude();
    float MaxForSpeed;

    if (Speed > 0.7f)
        MaxForSpeed = 0.2f;
    else
        MaxForSpeed = 0.9f - Speed;

    return MIN(0.7f, MaxForSpeed);
}
